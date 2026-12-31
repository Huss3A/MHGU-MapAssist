// Tells which GUI layout the game is drawing: the HUD panel with the target's icon, a map, or a loading screen. Also
// finds the target's icon sprite before the game shows it.
#pragma once

#include "forge_api.h"
#include "game_memory.h"
#include "plugin_state.h"
#include "options.h"
#include "map_state.h"

namespace {

// Called when a layout starts to draw. The path of its file says what it is.
void ClassifyLayout(u32 gui) {
    char path[96];
    ReadText(gui + 8, path, sizeof path);
    g_in_hud_panel = ContainsIgnoreCase(path, "custom_panel");
    {
        // The map of a stage is called "map..", that of a single area "m01a07..": m, stage, a, area.
        int last = -1;
        for (int i = 0; path[i]; ++i)
            if (path[i] == '\\' || path[i] == '/') last = i;
        const char* name = path + last + 1;
        g_in_map = ContainsIgnoreCase(path, "quest") && ToLower(name[0]) == 'm' && ToLower(name[1]) == 'a' &&
                   ToLower(name[2]) == 'p';
        g_in_area_view = ContainsIgnoreCase(path, "quest") && ToLower(name[0]) == 'm' && name[1] >= '0' &&
                         name[1] <= '9' && name[2] >= '0' && name[2] <= '9' && ToLower(name[3]) == 'a' &&
                         name[4] >= '0' && name[4] <= '9' && name[5] >= '0' && name[5] <= '9';
        if (g_in_area_view) g_in_map = true;
    }
    if (ContainsIgnoreCase(path, "\\load\\load") || ContainsIgnoreCase(path, "/load/load"))
        g_loading_screen_frame = g_frame;
}

// Is v an address where the game keeps its vtables? Then what holds it is one of the game's objects.
inline bool IsGameVtable(u32 v) { return v >= g_main + 0x1000000u && v < g_main + 0x1900000u; }
// The sprite is there from the start of the quest, but hidden until the monster is found. Searching the layout for it
// means the icons don't have to wait. It follows everything that looks like a pointer to an object, starting at the
// layout's root.
void FindTargetSprite(u32 root) {
    static u32 queue[2048], seen[8192], sstamp[8192], stamp;
    u32 head = 0, tail = 0, words[72];
    // (a new stamp empties the table of visited objects)
    ++stamp;
    queue[tail++] = root;
    while (head < tail) {
        u32 object = queue[head++];
        if (object != root && !(IsPointer(object) && IsGameVtable(ReadU32(object)))) continue;
        CopyFromGame(words, object, sizeof(words));
        if (words[0] == g_main + kSpriteVtable) {
            u32 tex = ReadU32(object + kSpriteTexture);
            if (ReadFloat(object + kSpriteWidth) == 36.0f && ReadFloat(object + kSpriteHeight) == 36.0f &&
                ReadFloat(object + kSpriteRect + 8) - ReadFloat(object + kSpriteRect) == 72.0f &&
                ReadFloat(object + kSpriteRect + 12) - ReadFloat(object + kSpriteRect + 4) == 72.0f && tex) {
                g_target_sprite = object;
                // A guess. The first such sprite the game really draws replaces it.
                g_target_sprite_confirmed = false;
                NoteTargetLayout();
                if (!(g_monster_count > 0 && g_monster_tile[0] >= kTilesPerSheet) && !IsDefinitiveSprite(object, tex))
                    g_sheet0_texture = tex;
                LogInfo("found the target icon sprite in the panel layout (%u frames after the quest was noticed)",
                        g_frame - g_quest_start_frame);
                return;
            }
        }
        for (u32 i = 1; i < 72; i++) {
            u32 value = words[i];
            if (value < 0x08000000u || value >= 0xA8000000u || (value & 3) || tail >= 2048) continue;
            u32 slot = (value >> 2) * 2654435761u >> 19;
            while (sstamp[slot & 8191] == stamp && seen[slot & 8191] != value) slot++;
            if (sstamp[slot & 8191] == stamp && seen[slot & 8191] == value) continue;
            sstamp[slot & 8191] = stamp;
            seen[slot & 8191] = value;
            queue[tail++] = value;
        }
    }
}

} // namespace
