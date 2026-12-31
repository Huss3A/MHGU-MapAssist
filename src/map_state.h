// What is known about the current quest: its monsters, the HUD icon of the target, and the icons to draw on the map.
#pragma once

#include "forge_api.h"
#include "game_memory.h"
#include "plugin_state.h"
#include "options.h"

namespace {

// Everything that exists once per map view is indexed with 0 = the whole stage and 1 = the area the hunter is in. The log
// calls them "mini" and "zoom".
enum { kStyleQuestionMark = 0, kStyleSilhouette = 1, kStyleColoured = 2 }; // how a monster is shown

// The game's sQuest and sEnemy objects.
u32 g_quest_singleton = 0, g_enemy_singleton = 0;
// What the GUI layout being drawn now is. The area view also counts as a map.
bool g_in_hud_panel = false, g_in_map = false, g_in_area_view = false;
u32 g_quest_start_frame;    // when the quest was noticed
u32 g_loading_screen_frame; // when a loading screen was last drawn
inline bool IsLoadingScreen() { return g_loading_screen_frame && g_frame - g_loading_screen_frame <= 3; }
u32 g_layout = 0; // the GUI layout being drawn now
// The HUD shows the target's icon. Its sprite tells where the icon sheets are in memory.
u32 g_sheet0_texture = 0, g_sheet1_texture = 0, g_target_texture = 0, g_target_sprite = 0;
// Has the game revealed the target's icon, now / at any time in this quest? This is what "met" means when no monster
// is known.
int g_target_revealed = 0, g_target_ever_revealed = 0;
int g_last_slot = 0; // the marker MatchByMovement was last asked about
// (in marker_positions.h)
void MarkAsMet(int j, const char* why);
// One monster icon to draw. The game thread fills it in when the game draws the marker; the drawing thread turns it
// into window pixels. It is only drawn for a few frames, so the icons vanish together with the map. Positions and
// sizes are in the 1280 x 720 space of the HUD.
struct MarkerIcon {
    u32 frame; // when the marker was last drawn, 0 = never
    // origin = the marker's own position, layer = its depth: the PC port uses them to decide where a piece goes on a wide
    // screen
    float origin_x, origin_y, center_x, center_y, width, height, layer;
    int tile, style, draw_index;
    u32 key;
    int capturable;
};
MarkerIcon g_marker_icons[2][8];
u32 g_icon_log_frame;
bool g_in_quest;                // nothing is drawn or changed outside a quest
u32 g_target_layout;            // the layout the target's sprite belongs to
bool g_target_sprite_confirmed; // seen while the game drew it, not only guessed by FindTargetSprite
int g_tile_check_count = -1;    // number of monsters when the tiles were last compared with the HUD
// Width of the game's HUD canvas. 1280 = the HUD stays in the middle 16:9. The PC port makes it wider to move the HUD
// out.
u32 g_hud_canvas_width = 0;
// Forget the target's sprite and the sheets found through it.
void DropTargetSprite(const char* why) {
    if (g_target_sprite || g_sheet0_texture || g_sheet1_texture) LogInfo("target icon sprite dropped: %s", why);
    g_target_sprite = 0;
    g_sheet0_texture = g_sheet1_texture = 0;
    g_target_texture = 0;
    g_target_layout = 0;
    g_target_sprite_confirmed = false;
}

void NoteTargetLayout() { g_target_layout = g_layout; }

// The large monsters of the quest, up to 8.
int g_monster_capturable[8];
int g_monster_hp_band[8]; // HP in tenths, for the log
void ClearCaptureBands() {
    for (int i = 0; i < 8; i++) g_monster_hp_band[i] = 0;
}

int g_monster_met[8];                                             // stays set until the quest ends
int g_monster_species[8], g_monster_tile[8], g_monster_count = 0; // species = id * 100 + variant
u32 g_monster_key[8]; // the game's identity key: id in bits 0-7, variant 8-11, small monster 12
u32 g_monster_object[8];
// The game's 24 x 24 marker is shrunk to this. It can't be seen any more, but still shows where the icon belongs.
constexpr float kShrunkMarkerSize = 0.24f;

} // namespace
