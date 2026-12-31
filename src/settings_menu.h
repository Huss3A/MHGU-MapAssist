// The settings in the Forge menu.
#pragma once

#include <cimgui.h>
#include "options.h"
#include "map_state.h"
#include "text.h"
#include "game_textures.h"
#include "monster_sheets.h"
#include "collectables.h"

namespace {

void CollectablesMenu(bool& changed) {
    bool b = opt_collectables != 0;
    if (igCheckbox("Collectables on the map", &b)) {
        opt_collectables = b;
        changed = true;
    }
    igBeginDisabled(!opt_collectables);
    igIndent(0.0f);
    const char* const kCategoryName[4] = {"Gathering (plants, bones, ...)", "Mining", "Bugs", "Fishing"};
    for (int i = 0; i < 4; i++) {
        b = opt_collect_category[i] != 0;
        if (igCheckbox(kCategoryName[i], &b)) {
            opt_collect_category[i] = b;
            changed = true;
        }
    }
    if (igTreeNode_Str("Gathering types")) {
        igBeginDisabled(!opt_collect_category[0]);
        for (int i = 0; i < kGatherGroups; i++) {
            b = opt_gather_group[i] != 0;
            if (igCheckbox(kGatherGroupName[i], &b)) {
                opt_gather_group[i] = b;
                changed = true;
            }
        }
        igEndDisabled();
        igTreePop();
    }
    b = opt_collect_other_areas != 0;
    if (igCheckbox("Whole-stage minimap: show other areas too", &b)) {
        opt_collect_other_areas = b;
        changed = true;
    }
    b = opt_collect_hide_used != 0;
    if (igCheckbox("Used-up spots disappear (instead of grey)", &b)) {
        opt_collect_hide_used = b;
        changed = true;
    }
    b = opt_collect_in_view[0] != 0;
    if (igCheckbox("Show on the whole-stage minimap", &b)) {
        opt_collect_in_view[0] = b;
        changed = true;
    }
    if (igSliderInt("Icon size: whole stage", &opt_collect_size[0], 4, 64, "%d", 0)) changed = true;
    b = opt_collect_in_view[1] != 0;
    if (igCheckbox("Show on the area view", &b)) {
        opt_collect_in_view[1] = b;
        changed = true;
    }
    if (igSliderInt("Icon size: area view", &opt_collect_size[1], 4, 64, "%d", 0)) changed = true;
    igTextDisabled("Used-up spots %s. Spots in this quest: %d", opt_collect_hide_used ? "are hidden" : "turn grey",
                   g_spot_count);
    if (!g_converters_hooked) igTextDisabled("Map converter hooks FAILED (see log).");
    igUnindent(0.0f);
    igEndDisabled();
}

void SettingsMenu() {
    if (!igCollapsingHeader_TreeNodeFlags("Map Assist", 0)) return;
    bool changed = false, b;
    b = opt_always_see_monster != 0;
    if (igCheckbox("Always see monster", &b)) {
        opt_always_see_monster = b;
        changed = true;
    }
    b = opt_always_show_map != 0;
    if (igCheckbox("Always visible map", &b)) {
        opt_always_show_map = b;
        changed = true;
    }
    b = opt_monster_icon != 0;
    if (igCheckbox("Monster icon", &b)) {
        opt_monster_icon = b;
        changed = true;
    }
    igBeginDisabled(!opt_monster_icon);
    igIndent(0.0f);
    b = opt_capture_skull != 0;
    if (igCheckbox("Skull when capturable", &b)) {
        opt_capture_skull = b;
        changed = true;
    }
    igTextDisabled("The icon always has a black outline. Before the monster is met:");
    b = opt_silhouette_until_met != 0;
    if (igCheckbox("Silhouette until met", &b)) {
        opt_silhouette_until_met = b;
        changed = true;
    }
    b = opt_question_mark_until_met != 0;
    if (igCheckbox("? icon until met (spoiler safe)", &b)) {
        opt_question_mark_until_met = b;
        changed = true;
    }
    igTextDisabled("Neither ticked: the full icon is always shown. Both ticked: the ? icon is used.");
    igTextDisabled("Once the monster is met the coloured icon is shown.");
    igUnindent(0.0f);
    igEndDisabled();
    CollectablesMenu(changed);
    if (igTreeNode_Str("Developer")) {
        b = opt_game_textures != 0;
        if (igCheckbox("Draw the game's own icon textures", &b)) {
            opt_game_textures = b;
            changed = true;
        }
        igTextDisabled("In use: monsters %s / %s, items %s. Off = the mod's own copy.",
                       UsesGameTexture(0) ? "yes" : "no", UsesGameTexture(1) ? "yes" : "no",
                       IsReady(g_item_sheet) ? "yes" : "no");
        igTextDisabled(
            "Atlas dump: needs a quest (HUD target icon seen). Writes mapassist_atlas0/1.tga to the save data.");
        for (int sheet = 0; sheet < 2; ++sheet) {
            u32 target_entry = g_target_sprite ? ReadU32(g_target_sprite + kSpriteTexture) : 0;
            u32 entry = sheet == 0 ? (g_sheet0_texture   ? g_sheet0_texture
                                      : g_target_texture ? g_target_texture
                                                         : target_entry)
                                   : g_sheet1_texture;
            char label[40];
            label[0] = 0;
            AppendText(label, sizeof label, sheet ? "Dump atlas micon01" : "Dump atlas micon00");
            if (igButton(label, ImVec2_c{0.0f, 0.0f})) {
                if (!DecodeMonsterSheet(entry, sheet))
                    LogError("atlas %d: build failed (tex %08x)", sheet, entry);
                else
                    DumpSheet(sheet, sheet ? "mapassist_atlas1.tga" : "mapassist_atlas0.tga");
            }
        }
        igTreePop();
    }
    if (changed) {
        g_settings_changed = true;
        g_settings_changed_frame = g_frame;
    }
}

} // namespace
