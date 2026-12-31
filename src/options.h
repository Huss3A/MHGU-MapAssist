// The game addresses the map code needs, and the settings with their defaults. settings_file.h loads and saves the
// settings, settings_menu.h and mod_options_page.h show them to the player.
#pragma once

#include "forge_api.h"

namespace {

// Two questions the game asks. Only the answer to one certain caller each is changed, recognised by its return
// address.
constexpr u32 kFlagQueryFunction = 0x2864C4;
constexpr u32 kMarkMonsterCaller = 0x61CC98;
constexpr u32 kSettingQueryFunction = 0x19C21C;
constexpr u32 kShowMapCaller = 0x61BACC;
// Draws one sprite: r0 = sprite, r1 = draw context.
constexpr u32 kDrawSpriteFunction = 0xA4FC9C;
// A plain textured sprite, and where its fields are.
constexpr u32 kSpriteVtable = 0x178FCC8;
constexpr u32 kLargeMonsterVtable = 0x179ACF8;
constexpr u32 kSpriteTexture = 0x104, kSpriteRect = 0x10C, kSpriteWidth = 0xB4, kSpriteHeight = 0xB8;
// Monster icons are numbered through all sheets: 0..97 on sheet 0, from 98 on sheet 1, from 196 on Definitive
// Edition's sheet.
constexpr int kTilesPerSheet = 98;
constexpr int kDefinitiveTile = 2 * kTilesPerSheet;
// The "?" icon, on sheet 0.
constexpr int kQuestionMarkTile = 41;
// Frames without a draw until a marker is forgotten.
constexpr u32 kMarkerTimeout = 180;

int opt_always_see_monster = 1, opt_always_show_map = 1, opt_monster_icon = 1;
// What a monster shows until it has been met: a "?" icon, a black silhouette, or (both 0) its normal icon. The "?"
// wins.
int opt_silhouette_until_met = 0, opt_question_mark_until_met = 0;
int opt_collectables = 1;
// The two views of the map: 0 = the whole stage, 1 = the area the hunter is in.
int opt_collect_in_view[2] = {1, 1};
int opt_collect_size[2] = {12, 18};         // in map units, about one pixel of the 1280 x 720 HUD
int opt_collect_category[4] = {1, 1, 1, 1}; // gathering, mining, bugs, fishing
int opt_collect_other_areas = 1;            // whole-stage view: spots of the other areas too
int opt_collect_hide_used = 0;              // used-up spots: 0 = grey, 1 = not drawn
int opt_capture_skull = 1;                  // a fading skull on the icon of a monster that can be captured
// The kinds of gathering spots, each with its own switch (GatherGroup in collectables.h).
constexpr int kGatherGroups = 11;
int opt_gather_group[kGatherGroups] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
const char* const kGatherGroupName[kGatherGroups] = {"Misc (stones, eggs, honey)",
                                                     "Berries and seeds",
                                                     "Herbs",
                                                     "Mushrooms",
                                                     "Bones",
                                                     "Stones",
                                                     "Charms",
                                                     "Honey",
                                                     "Ammo and supplies",
                                                     "Spider webs",
                                                     "Everything else"};
const char* const kGatherGroupKey[kGatherGroups] = {
    "gather_misc",   "gather_berries", "gather_herbs",    "gather_mushrooms", "gather_bones", "gather_stones",
    "gather_charms", "gather_honey",   "gather_supplies", "gather_webs",      "gather_other"};
int opt_icon_size = 28, opt_outline_percent = 16;
// Moves the icons. Only in the ini (offset_x, offset_y), normally not needed.
int opt_icon_offset[2];
// More animation ids that are monster markers, from the ini (marker_ids).
u32 opt_marker_ids[8], opt_marker_id_count;
int opt_debug_link = 0;       // ini debug_link: also log every call of the marker handlers
int opt_picture_aspect = 0;   // ini picture_aspect, in hundredths, 0 = as the window
int opt_ui_anchor_aspect = 0; // ini ui_anchor_aspect, in hundredths: 0 = automatic, 1 = the whole screen
// Changes are saved about a second after the last one. The save data can not be read right at the start.
bool g_settings_changed = false;
u32 g_settings_changed_frame = 0;
bool g_settings_loaded = false;
u32 g_next_load_frame = 240;

} // namespace
