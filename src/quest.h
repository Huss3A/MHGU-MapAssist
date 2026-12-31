// The work of every game frame: loading and saving the settings, noticing the start and end of a quest, watching its
// monsters.
#pragma once

#include "forge_api.h"
#include "game_memory.h"
#include "plugin_state.h"
#include "options.h"
#include "map_state.h"
#include "settings_file.h"
#include "game_textures.h"
#include "monster_sheets.h"
#include "marker_entries.h"
#include "marker_matching.h"
#include "collectables.h"
#include "marker_positions.h"
#include "monsters.h"

namespace {

// Nothing survives the end of a quest: the monsters, the HUD and its textures are all made anew.
void ResetQuest(const char* why) {
    DropTargetSprite(why);
    g_target_revealed = 0;
    g_target_ever_revealed = 0;
    g_monster_count = 0;
    g_quest_start_frame = g_frame;
    memset(g_monster_met, 0, sizeof(g_monster_met));
    memset(g_monster_capturable, 0, sizeof(g_monster_capturable));
    ClearCaptureBands();
    memset(g_monster_key, 0, sizeof(g_monster_key));
    memset(g_monster_species, 0, sizeof(g_monster_species));
    memset(g_monster_tile, 0, sizeof(g_monster_tile));
    memset(g_monster_object, 0, sizeof(g_monster_object));
    memset(g_markers, 0, sizeof(g_markers));
    memset(g_logged_icon, 0, sizeof(g_logged_icon));
    g_loading_screen_frame = 0;
    g_enemy_scans = 0;
    g_last_slot = 0;
    g_tile_check_count = -1;
    g_logged_sprite_count = 0;
    memset(g_shrunk_layouts, 0, sizeof(g_shrunk_layouts));
    memset(g_marker_icons, 0, sizeof(g_marker_icons));
    memset(g_sprite_uses, 0, sizeof(g_sprite_uses));
    ResetMarkerEntries();
    ResetCollectables();
    for (int w = 0; w < 2; w++) g_decoded_sheets[w].ready = false;
    LogInfo("quest state reset (%s)", why);
}

bool g_was_in_quest;
void InitSettings() {
    opt_marker_ids[0] = 18;
    opt_marker_id_count = 1;
}

// The game's own test, which it uses for the skill Capture Guru: are the monster's HP at or below its capture limit?
// The limit comes from the monster's data. The function checks no pointers and says yes for a dead monster, so that is
// done here.
constexpr u32 kIsCapturableFunction = 0x81B2C, kIsOutOfPlayFunction = 0x7FFB8, kCaptureRecordFunction = 0xBEE80,
              kQuestPointer = 0x188AD90;
void UpdateCapturable(int j) {
    const u32 enemy = g_monster_object[j];
    int capturable = 0, hp = 0, max = 0, threshold = -100, tranqs = -1;
    u32 status = 0;
    if (enemy && IsPointer(ReadU32(g_main + kQuestPointer))) {
        status = ReadU32(enemy + 0x1428);
        if (IsPointer(status) && IsPointer(ReadU32(enemy + 0x75EC))) {
            hp = (int)ReadU32(status + 0x370);
            max = (int)ReadU32(status + 0x374);
            tranqs = (int16_t)(ReadU32(status + 0x5D6C) & 0xFFFF);
            if (hp > 0 && max > 0 && (ReadU8(enemy + 0x15E8) & 1) &&
                !((u32(*)(u32))(unsigned long)(g_main + kIsOutOfPlayFunction))(enemy)) {
                const u32 record = ((u32(*)(u32))(unsigned long)(g_main + kCaptureRecordFunction))(enemy);
                if (IsPointer(record)) threshold = (int8_t)ReadU8(record + 1);
                capturable = (((u32(*)(u32))(unsigned long)(g_main + kIsCapturableFunction))(enemy) & 0xFF) != 0;
            }
        }
    }
    const int band = max > 0 && hp > 0 ? (int)((long long)hp * 10 / max) : 0;
    // Logged when the answer changes and every 10% of HP.
    if (capturable != g_monster_capturable[j] || band != g_monster_hp_band[j])
        LogInfo("capture: monster %d (em %d) %s | hp %d/%d threshold %d%% tranqs %d action %d flags15e8 %02x", j,
                g_monster_species[j], capturable ? "CAPTURABLE" : "not capturable", hp, max, threshold, tranqs,
                enemy ? ReadU8(enemy + 0x73E0) : 0, enemy ? ReadU8(enemy + 0x15E8) : 0);
    g_monster_capturable[j] = capturable;
    g_monster_hp_band[j] = band;
}

// The game's HUD canvas is 1280 x 720. The PC port widens it when its setting UIAnchor moves the HUD away from the
// middle.
void ReadHudCanvasWidth() {
    static u32 render, last;
    if (!render) render = (u32)(unsigned long)forge_singleton_getInstanceByName("sFestaRender");
    if (!render) return;
    const u32 w = ReadU32(render + 0x44BAC8), h = ReadU32(render + 0x44BACC);
    g_hud_canvas_width = (h == 720 && w >= 1280 && w <= 5760) ? w : 0;
    if (g_hud_canvas_width != last) {
        last = g_hud_canvas_width;
        LogInfo("HUD canvas %u x %u -> anchored %s", w, h,
                g_hud_canvas_width > 1280 ? "past 16:9"
                : g_hud_canvas_width      ? "in the middle 16:9"
                                          : "in the middle 16:9 (not readable)");
    }
}

// Game thread, once per frame.
void OnGameFrame() {
    if (!g_settings_loaded && g_frame >= g_next_load_frame) {
        if (LoadSettings() >= 0)
            g_settings_loaded = true;
        else
            g_next_load_frame = g_frame + 600;
    }
    if (g_settings_loaded && g_settings_changed && g_frame - g_settings_changed_frame > 60) SaveSettings();
    if (!g_quest_singleton) g_quest_singleton = (u32)(unsigned long)forge_singleton_getInstanceByName("sQuest");
    if (!g_enemy_singleton) g_enemy_singleton = (u32)(unsigned long)forge_singleton_getInstanceByName("sEnemy");
    if (!g_quest_singleton) return;
    g_in_quest = ReadU32(g_quest_singleton + 0xd0) != 0;
    if (!g_in_quest) {
        g_quest_announced = false;
        if (g_was_in_quest || g_target_texture || g_monster_count || g_target_sprite || g_target_ever_revealed) {
            g_was_in_quest = false;
            ResetQuest("quest ended");
        }
        return;
    }
    if (!g_quest_announced) {
        g_quest_announced = true;
        g_was_in_quest = true;
        ResetQuest("quest started");
        LogInfo("in a quest: sQuest %08x sEnemy %08x", g_quest_singleton, g_enemy_singleton);
    }
    LoadGameTextures();
    if ((g_frame % 30) == 1 || !g_hud_canvas_width) ReadHudCanvasWidth();
    if (opt_collectables && (g_frame % 10) == 3) ScanCollectables();
    if (g_enemy_singleton && (g_frame % (g_monster_count ? 120 : 60)) == 1) ScanEnemies();
    // A monster has been met when its own combat flag is set (status block +0x2C0).
    if ((g_frame % 6) == 0) {
        for (int j = 0; j < g_monster_count; j++) {
            // The monster is gone, or its memory is used for something else.
            if (g_monster_object[j] &&
                (!IsPointer(g_monster_object[j]) || (ReadU32(g_monster_object[j]) - g_main) >= 0x1900000u ||
                 ReadU32(g_monster_object[j] + 0xB5F0) != g_monster_key[j])) {
                LogInfo("monster %d (em %d, key %08x): object %08x is gone", j, g_monster_species[j], g_monster_key[j],
                        g_monster_object[j]);
                g_monster_object[j] = 0;
                g_monster_capturable[j] = 0;
                continue;
            }
            if (opt_capture_skull && g_monster_object[j]) UpdateCapturable(j);
            if (g_monster_met[j] || !g_monster_object[j]) continue;
            u32 inf = ReadU32(g_monster_object[j] + 0x1428);
            if (IsPointer(inf) && ReadU8(inf + 0x2C0)) {
                char w[48];
                w[0] = 0;
                AppendText(w, sizeof w, "own combat flag = ");
                AppendNumber(w, sizeof w, ReadU8(inf + 0x2C0));
                MarkAsMet(j, w);
            }
        }
    }
}

void OnUnload() {
    if (g_settings_loaded && g_settings_changed) SaveSettings();
}

} // namespace
