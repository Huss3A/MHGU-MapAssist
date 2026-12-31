// Runs before the game hands a sprite's matrix to the GPU. In the HUD panel it reads the target's icon. On a map it
// shrinks the monster markers.
#pragma once

#include "forge_api.h"
#include "game_memory.h"
#include "plugin_state.h"
#include "options.h"
#include "map_state.h"
#include "monster_tiles.h"
#include "marker_sprites.h"
#include "marker_icon_choice.h"

namespace {

// Never when no icon can be drawn, or the monster would not be on the map at all. The log then says why.
void ShrinkMarker(u32 sprite) {
    if (AnyIconDrawable()) {
        NoteShrunkLayout();
        WriteFloat(sprite + kSpriteWidth, kShrunkMarkerSize);
        WriteFloat(sprite + kSpriteHeight, kShrunkMarkerSize);
        return;
    }
    static u32 last;
    static u32 lastgui;
    static int n;
    if (g_layout != lastgui || g_frame - last > 1800) {
        last = g_frame;
        lastgui = g_layout;
        if (n++ < 20) {
            const char* w = "?";
            IconTileFor(0, 0, &w);
            LogInfo("marker %08x left full size (layout %08x): no icon drawable now (%s)", sprite, g_layout, w);
        }
    }
}

void BeforeSpriteUpload(u32 sprite) {
    if (!g_layout) return;
    if (ReadU32(sprite) != g_main + kSpriteVtable) return;
    float width = ReadFloat(sprite + kSpriteWidth), height = ReadFloat(sprite + kSpriteHeight);
    if (g_in_hud_panel) {
        if (!g_in_quest) return;
        // The target's icon is 36 x 36 and shows a tile of 72 x 72.
        if (width != 36.0f || height != 36.0f) return;
        float rect[4];
        for (int i = 0; i < 4; i++) rect[i] = ReadFloat(sprite + kSpriteRect + 4 * (u32)i);
        if (rect[2] - rect[0] != 72.0f || rect[3] - rect[1] != 72.0f) return;
        u32 texture = ReadU32(sprite + kSpriteTexture);
        if (!texture) return;
        // Stay with one sprite until its layout is gone. Only a guess is replaced.
        if (g_target_sprite && sprite != g_target_sprite && g_target_sprite_confirmed) return;
        const bool definitive = IsDefinitiveSprite(sprite, texture);
        const int first_tile = definitive ? kDefinitiveTile : 0;
        {
            // Tile 0 can mean "hidden" or the monster with tile 0. It counts as revealed once such a monster has been
            // met.
            bool revealed = !(rect[0] == 0.0f && rect[1] == 0.0f);
            if (!revealed)
                for (int j = 0; j < g_monster_count; j++)
                    if (g_monster_met[j] && g_monster_tile[j] >= 0 && g_monster_tile[j] % kTilesPerSheet == 0)
                        revealed = true;
            g_target_revealed = revealed;
        }
        if (g_target_revealed && (!g_target_ever_revealed || g_tile_check_count != g_monster_count)) {
            g_tile_check_count = g_monster_count;
            if (!g_target_ever_revealed)
                LogInfo("HUD target icon revealed: panel tile x %d y %d (nem %d tile0 %d)", (int)rect[0], (int)rect[1],
                        g_monster_count, g_monster_count ? g_monster_tile[0] : -9);
            // The HUD knows the exact icon, of a deviant for example. If there is only one monster of that species,
            // take it.
            int p0 = first_tile + (int)(rect[1] / 72.0f) * 7 + (int)(rect[0] / 72.0f);
            for (int c = 0; c < (definitive ? 1 : 2); c++) {
                int p = p0 + c * kTilesPerSheet;
                for (int j = 0; j < g_monster_count; j++) {
                    int id = g_monster_species[j] / 100, hit = 0, cnt = 0;
                    for (int v = 0; v < 10 && !hit; v++) hit = TileOf(id, v) == p;
                    for (int v = 0; v < g_monster_count; v++) cnt += g_monster_species[v] / 100 == id;
                    if (hit && cnt == 1 && g_monster_tile[j] != p) {
                        LogInfo("monster %d: tile %d -> %d (HUD target icon)", j, g_monster_tile[j], p);
                        g_monster_tile[j] = p;
                    }
                }
            }
            {
                // Without the monster's own sign (OnGameFrame in quest.h): the target was met if exactly one monster
                // has this tile.
                int hits = 0, which = -1;
                for (int j = 0; j < g_monster_count; j++)
                    if (g_monster_tile[j] == p0 || g_monster_tile[j] == p0 + kTilesPerSheet) ++hits, which = j;
                if (hits == 1)
                    MarkAsMet(which, "HUD target icon (fallback, single match)");
                else
                    LogInfo(
                        "HUD target icon revealed but %d monsters show that tile: not attributed, waiting for the "
                        "monsters' own combat flag",
                        hits);
            }
        }
        // No monster was found in memory, but the HUD still tells the target's icon.
        if (g_target_revealed && g_monster_count == 0 && !g_target_ever_revealed) {
            int p0 = first_tile + (int)(rect[1] / 72.0f) * 7 + (int)(rect[0] / 72.0f);
            g_monster_species[0] = 0;
            g_monster_key[0] = 0;
            g_monster_object[0] = 0;
            g_monster_tile[0] = p0;
            g_monster_count = 1;
            g_monster_met[0] = 0;
            MarkAsMet(0, "HUD target icon (placeholder monster)");
            LogInfo("scan found no monster: using the HUD target icon tile %d as the (only) monster", p0);
        }
        if (g_target_revealed) g_target_ever_revealed = 1;
        g_target_sprite = sprite;
        g_target_sprite_confirmed = true;
        NoteTargetLayout();
        // Which sheet is this? The one with the tile of a monster we know.
        if (!definitive) {
            int hp0 = (int)(rect[1] / 72.0f) * 7 + (int)(rect[0] / 72.0f), atlas = 0;
            if (g_target_revealed) {
                for (int j = 0; j < g_monster_count; j++) {
                    if (g_monster_tile[j] < 0) continue;
                    int in_atlas =
                        g_monster_tile[j] >= kTilesPerSheet ? g_monster_tile[j] - kTilesPerSheet : g_monster_tile[j];
                    if (in_atlas == hp0) {
                        atlas = g_monster_tile[j] >= kTilesPerSheet;
                        break;
                    }
                }
                if (atlas)
                    g_sheet1_texture = texture;
                else
                    g_sheet0_texture = texture;
            } else if (!g_sheet0_texture)
                g_sheet0_texture = texture;
        }
        if (texture != g_target_texture) {
            g_target_texture = texture;
            LogInfo("target icon: texture %08x tile x %d y %d seen %d", texture, (int)rect[0], (int)rect[1],
                    g_target_ever_revealed);
        }
        return;
    }
    if (!g_in_map || g_katlib_state->in <= 0) return;
    u32 anim = CurrentAnim();
    // Put a marker back to its size: icons were switched off, or this is not a monster's marker.
    if (width == kShrunkMarkerSize && height == kShrunkMarkerSize && LayoutHasShrunkMarker() &&
        (!opt_monster_icon || !IsMonsterMarker(sprite, anim) || !AnyIconDrawable())) {
        WriteFloat(sprite + kSpriteWidth, 24.0f);
        WriteFloat(sprite + kSpriteHeight, 24.0f);
        return;
    }
    if (!g_in_quest) return;
    if (width == height && width >= 8.0f && width <= 64.0f) LogMapSprite(sprite, anim, IsMonsterMarker(sprite, anim));
    if (opt_monster_icon && IsMonsterMarker(sprite, anim) && width == height && width != 24.0f &&
        width != kShrunkMarkerSize && width >= 4.0f && width <= 64.0f) {
        // A marker of another size is left alone, but logged.
        static float seen_sz[6];
        static int nseen;
        int q = 0;
        for (; q < nseen && seen_sz[q] != width; ++q) {
        }
        if (q == nseen && nseen < 6) {
            seen_sz[nseen++] = width;
            LogInfo("marker instance (anim id %u) has a %dx%d sprite (piece %08x), not shrunk: only 24x24 is",
                    ReadU32(anim + 4), (int)width, (int)height, sprite);
        }
    }
    if (opt_monster_icon && width == 24.0f && height == 24.0f) {
        if (!IsMonsterMarker(sprite, anim)) return;
        ShrinkMarker(sprite);
    }
}

} // namespace
