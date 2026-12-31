// Recognises the monster markers among all the sprites of a map.
//
// A marker is known by the id of its animation: the game uses the area the monster stands in, 13 to 23 for areas 1 to
// 11. Some maps use other ids. So the picture of the first marker found this way is remembered, and every sprite of
// the same size with the same picture is a marker too.
#pragma once

#include "forge_api.h"
#include "game_memory.h"
#include "plugin_state.h"
#include "options.h"
#include "map_state.h"

namespace {

// 0 = this animation id belongs to monster markers, -1 = it does not.
int MarkerIdIndex(u32 anim) {
    u32 id = ReadU32(anim + 4), k;
    for (k = 0; k < opt_marker_id_count && opt_marker_ids[k] != id; ++k) {
    }
    if (k < opt_marker_id_count) return 0;
    return (id >= 13 && id <= 23) ? 0 : -1;
}

float g_marker_rect[4];
bool g_marker_rect_known;
bool HasMarkerRect(u32 sprite) {
    if (!g_marker_rect_known) return false;
    for (int i = 0; i < 4; i++)
        if (Abs(ReadFloat(sprite + kSpriteRect + 4 * (u32)i) - g_marker_rect[i]) > 0.01f) return false;
    return true;
}

bool IsMonsterMarker(u32 sprite, u32 anim) {
    float width = ReadFloat(sprite + kSpriteWidth), height = ReadFloat(sprite + kSpriteHeight);
    bool sized = (width == 24.0f && height == 24.0f) || (width == kShrunkMarkerSize && height == kShrunkMarkerSize);
    if (MarkerIdIndex(anim) >= 0) {
        if (!g_marker_rect_known && width == 24.0f && height == 24.0f) {
            for (int i = 0; i < 4; i++) g_marker_rect[i] = ReadFloat(sprite + kSpriteRect + 4 * (u32)i);
            g_marker_rect_known = true;
            LogInfo("marker rect learned from anim id %u: %d,%d,%d,%d (other maps' markers are matched by it)",
                    ReadU32(anim + 4), (int)g_marker_rect[0], (int)g_marker_rect[1], (int)g_marker_rect[2],
                    (int)g_marker_rect[3]);
        }
        return true;
    }
    return sized && HasMarkerRect(sprite);
}

// The layouts with a shrunk marker. Only there is the marker ever put back to its full size.
u32 g_shrunk_layouts[8];
void NoteShrunkLayout() {
    for (int i = 0; i < 8; i++) {
        if (g_shrunk_layouts[i] == g_layout) return;
    }
    for (int i = 0; i < 8; i++)
        if (!g_shrunk_layouts[i]) {
            g_shrunk_layouts[i] = g_layout;
            return;
        }
    g_shrunk_layouts[0] = g_layout;
}

bool LayoutHasShrunkMarker() {
    for (int i = 0; i < 8; i++)
        if (g_shrunk_layouts[i] == g_layout) return true;
    return false;
}

// Logs each kind of sprite a map draws once per quest, up to 24. This shows what is a marker on a map that does not
// work.
int g_logged_sprite_count;
u32 g_logged_sprites[24];
void LogMapSprite(u32 sprite, u32 anim, bool marker) {
    float width = ReadFloat(sprite + kSpriteWidth), height = ReadFloat(sprite + kSpriteHeight);
    u32 key = ReadU32(anim + 4) * 7919u + (u32)(width * 4.0f) * 131u + (u32)ReadFloat(sprite + kSpriteRect) * 17u +
              (u32)ReadFloat(sprite + kSpriteRect + 4) + 1u + (g_in_area_view ? 0x5bd1e995u : 0u);
    for (int i = 0; i < g_logged_sprite_count; i++)
        if (g_logged_sprites[i] == key) return;
    if (g_logged_sprite_count >= 24) return;
    g_logged_sprites[g_logged_sprite_count++] = key;
    char layout[64];
    ReadText(g_layout + 8, layout, sizeof layout);
    LogInfo("map sprite: layout %s anim id %u size %dx%d rect %d,%d,%d,%d tex %08x piece %08x -> %s", layout,
            ReadU32(anim + 4), (int)width, (int)height, (int)ReadFloat(sprite + kSpriteRect),
            (int)ReadFloat(sprite + kSpriteRect + 4), (int)ReadFloat(sprite + kSpriteRect + 8),
            (int)ReadFloat(sprite + kSpriteRect + 12), ReadU32(sprite + kSpriteTexture), sprite,
            marker ? "monster marker" : "not a marker");
}

} // namespace
