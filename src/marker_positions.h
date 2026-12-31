// Runs after the game has drawn a sprite. If it was a shrunk monster marker, its place and its icon are written down
// for the drawing thread.
#pragma once

#include "forge_api.h"
#include "game_memory.h"
#include "plugin_state.h"
#include "options.h"
#include "map_state.h"
#include "monster_tiles.h"
#include "marker_sprites.h"
#include "marker_icon_choice.h"
#include "marker_matching.h"

namespace {

// From now on the monster shows its real icon.
void MarkAsMet(int j, const char* why) {
    if (j < 0 || j >= g_monster_count || g_monster_met[j]) return;
    g_monster_met[j] = 1;
    LogInfo("SEEN latched: monster %d (em %d, key %08x, tile %d, object %08x) by %s", j, g_monster_species[j],
            g_monster_key[j], g_monster_tile[j], g_monster_object[j], why);
}

// Logs why a marker got no icon: twice per reason, then about every 30 seconds.
void LogNoIcon(int n, u32 sprite, const char* why) {
    static int c[16];
    static u32 last[16];
    if (n < 0 || n >= 16) return;
    ++c[n];
    if (c[n] > 2 && g_frame - last[n] < 1800) return;
    last[n] = g_frame;
    LogInfo(
        "overlay bail %d (x%d, %u frames into the quest): %s | piece %08x panel piece %08x anim depth %d seen %d nem "
        "%d tile0 %d tex00 %08x tex01 %08x",
        n, c[n], g_frame - g_quest_start_frame, why, sprite, g_target_sprite, g_katlib_state->in,
        g_target_ever_revealed, g_monster_count, g_monster_count ? g_monster_tile[0] : -9, g_sheet0_texture,
        g_sheet1_texture);
}

// What was last logged for each marker, so that only changes are logged.
int g_logged_icon[8];
void AfterSpriteDraw(u32 sprite, u32 ctx) {
    u32 target = g_target_sprite;
    if (!g_in_quest || !opt_monster_icon || !g_layout || sprite == target || g_katlib_state->in <= 0 || !g_in_map ||
        !LayoutHasShrunkMarker())
        return;
    if (ReadU32(sprite) != g_main + kSpriteVtable) return;
    // The HUD's sprite can be gone by now.
    if (target && (!IsPointer(target) || ReadU32(target) != g_main + kSpriteVtable ||
                   ReadFloat(target + kSpriteWidth) != 36.0f || ReadFloat(target + kSpriteHeight) != 36.0f)) {
        DropTargetSprite("template sprite is no longer a 36x36 sprite");
        return;
    }
    if (ReadFloat(sprite + kSpriteWidth) != kShrunkMarkerSize ||
        ReadFloat(sprite + kSpriteHeight) != kShrunkMarkerSize) {
        if (ReadFloat(sprite + kSpriteWidth) == 24.0f && IsMonsterMarker(sprite, CurrentAnim())) {
            const char* w = "?";
            IconTileFor(0, 0, &w);
            LogNoIcon(11, sprite, w);
        }
        return;
    }
    if (!target) {
        LogNoIcon(12, sprite, "no target icon sprite known yet");
        return;
    }
    u32 anim = CurrentAnim();
    if (!IsMonsterMarker(sprite, anim)) {
        LogNoIcon(2, sprite, "not a monster marker");
        return;
    }
    float panel_matrix[16], game_matrix[16], drawn_matrix[16], scale_x = 1.0f, scale_y = 1.0f, layer = 0.0f;
    CopyFromGame(panel_matrix, target + 0x10, 64);
    CopyFromGame(game_matrix, sprite + 0x10, 64);
    int draw_index = SpriteDrawIndex(sprite);
    u32 key = sprite + (u32)draw_index;
    u32 monster = (u32)MonsterForMarker(key, anim, game_matrix[12], game_matrix[13]);
    // Only one monster is known and there is only one marker: it must be that one. With more markers, the others are
    // monsters that were not found, and must not get this icon.
    if (!g_matched_by_entry && monster >= (u32)g_monster_count && g_monster_count == 1) {
        int active_count = 0;
        for (int q = 0; q < 8; q++)
            if (VIEW_MARKERS[q].key && g_frame - VIEW_MARKERS[q].frame < kMarkerTimeout) ++active_count;
        if (active_count <= 1) monster = 0;
    }
    // Definitive Edition's Dalamadurs have two markers for one monster: the first is the head (tiles 3, 4), the second
    // the tail (tiles 5, 6).
    const bool dalamadur =
        g_monster_count == 1 && g_monster_tile[0] >= kDefinitiveTile + 3 && g_monster_tile[0] <= kDefinitiveTile + 6;
    if (dalamadur && (g_last_slot & 7) <= 1) monster = 0;
    const int slot = g_last_slot & 7, view = g_in_area_view ? 1 : 0;
    {
        static u32 last_key[2][8];
        static int last_monster[2][8];
        if (last_key[view][slot] != key || last_monster[view][slot] != (int)monster) {
            last_key[view][slot] = key;
            last_monster[view][slot] = (int)monster;
            LogInfo(
                "marker draw: %s slot %d piece %08x ord %d inst %08x (anim id %u) -> monster %d of %d (em %d key %08x "
                "tile %d)",
                view ? "zoom" : "mini", slot, sprite, draw_index, anim, ReadU32(anim + 4), (int)monster,
                g_monster_count, monster < (u32)g_monster_count ? g_monster_species[monster] : -1,
                monster < (u32)g_monster_count ? g_monster_key[monster] : 0,
                monster < (u32)g_monster_count ? g_monster_tile[monster] : -1);
        }
    }
    int style = kStyleColoured;
    const char* reason = "?";
    int tile = IconTileFor(monster, &style, &reason);
    if (tile < 0) {
        LogNoIcon(4, sprite, reason);
        return;
    }
    if (dalamadur && (g_last_slot & 7) <= 1 && tile >= kDefinitiveTile + 3 && tile <= kDefinitiveTile + 6)
        tile = kDefinitiveTile + 3 + ((tile - kDefinitiveTile - 3) & 1) + 2 * (g_last_slot & 7);
    {
        // The matrix the GPU gets can differ from the sprite's own: another mod or the PC port may have moved the map.
        int ix = 0, iy = 1;
        for (int i = 0; i < 16; i++) drawn_matrix[i] = game_matrix[i];
        u32 renderer = ReadU32(ctx + 4);
        if (IsPointer(renderer)) {
            u32 constants = ReadU32(renderer + 0x18BC);
            if (IsPointer(constants)) CopyFromGame(drawn_matrix, constants, 64);
        }
        for (int j = 4; j <= 8; j += 4) {
            if (Abs(game_matrix[j]) > Abs(game_matrix[ix])) ix = j;
            if (Abs(game_matrix[j + 1]) > Abs(game_matrix[iy])) iy = j + 1;
        }
        if (Abs(game_matrix[ix]) > 1e-4f) scale_x = drawn_matrix[ix] / game_matrix[ix];
        if (Abs(game_matrix[iy]) > 1e-4f) scale_y = drawn_matrix[iy] / game_matrix[iy];
        if (scale_x < 0.1f || scale_x > 10.0f) scale_x = 1.0f;
        if (scale_y < 0.1f || scale_y > 10.0f) scale_y = 1.0f;
        layer = drawn_matrix[14];
        // On a loading screen the map stays where the game put it.
        if (IsLoadingScreen()) {
            for (int i = 0; i < 16; i++) drawn_matrix[i] = game_matrix[i];
            scale_x = scale_y = 1.0f;
        }
    }
    float quad_x, quad_y;
    // The icon goes to the middle of the full-size marker.
    SpriteCentre(sprite, 24.0f, 24.0f, &quad_x, &quad_y);
    float panel_w = Abs(panel_matrix[0]) < 1e-3f ? 1.0f : Abs(panel_matrix[0]),
          panel_h = Abs(panel_matrix[5]) < 1e-3f ? 1.0f : Abs(panel_matrix[5]);
    if (panel_w > 4.0f || panel_h > 4.0f) panel_w = panel_h = 1.0f;
    float size = (float)opt_icon_size;
    MarkerIcon& e = g_marker_icons[view][slot];
    e.origin_x = drawn_matrix[12];
    e.origin_y = drawn_matrix[13];
    e.center_x = drawn_matrix[12] + drawn_matrix[0] * quad_x + drawn_matrix[4] * quad_y + (float)opt_icon_offset[0];
    e.center_y = drawn_matrix[13] + drawn_matrix[1] * quad_x + drawn_matrix[5] * quad_y + (float)opt_icon_offset[1];
    e.width = size * panel_w * Abs(scale_x);
    e.height = size * panel_h * Abs(scale_y);
    e.layer = layer;
    e.tile = tile;
    e.style = style;
    e.draw_index = draw_index;
    e.key = key;
    e.capturable = monster < (u32)g_monster_count && g_monster_capturable[monster];
    e.frame = g_frame;
    int shown = (int)monster * 1000 + style * 500 + tile + 1;
    if (g_logged_icon[slot + (view ? 4 : 0)] != shown) {
        g_logged_icon[slot + (view ? 4 : 0)] = shown;
        LogInfo("%s marker slot %d (piece %08x, anim id %u) -> monster %d (em %d) draws: %s, tile %d, met %d",
                view ? "zoom" : "mini", slot, sprite, ReadU32(anim + 4), (int)monster,
                monster < (u32)g_monster_count ? g_monster_species[monster] : -1,
                style == kStyleQuestionMark ? "? icon + outline"
                : style == kStyleSilhouette ? "black silhouette only"
                                            : "coloured icon + outline",
                tile, monster < (u32)g_monster_count ? g_monster_met[monster] : g_target_ever_revealed);
    }
    {
        static int log_count[2][8];
        static u32 last_log[2][8];
        if (log_count[view][slot] < 3 || g_frame - last_log[view][slot] > 1800) {
            ++log_count[view][slot];
            last_log[view][slot] = g_frame;
            LogInfo(
                "marker pos: %s slot %d anim id %u%s: game matrix %d,%d uploaded %d,%d z %d (game z %d) scale %d/1000, "
                "quad centre %d,%d, icon centre %d,%d size %d x %d (panel scale %d,%d /100), offset %d,%d",
                view ? "zoom" : "mini", slot, ReadU32(anim + 4), IsLoadingScreen() ? " [full map / loading]" : "",
                (int)game_matrix[12], (int)game_matrix[13], (int)drawn_matrix[12], (int)drawn_matrix[13], (int)layer,
                (int)game_matrix[14], (int)(scale_x * 1000.0f), (int)quad_x, (int)quad_y, (int)e.center_x,
                (int)e.center_y, (int)e.width, (int)e.height, (int)(panel_w * 100.0f), (int)(panel_h * 100.0f),
                opt_icon_offset[0], opt_icon_offset[1]);
        }
    }
}

} // namespace
