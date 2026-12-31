// Decides which icon a marker shows.
#pragma once

#include "forge_api.h"
#include "game_memory.h"
#include "plugin_state.h"
#include "options.h"
#include "map_state.h"
#include "monster_sheets.h"

namespace {

// The tile for monster k, and in *style how to draw it. -1 = no icon can be drawn, *why says the reason.
int IconTileFor(u32 k, int* style = 0, const char** why = 0) {
    static int unused_style;
    static const char* unused_reason;
    if (!style) style = &unused_style;
    if (!why) why = &unused_reason;
    bool unmet = !(k < (u32)g_monster_count ? g_monster_met[k] : g_target_ever_revealed);
    *style = (unmet && opt_question_mark_until_met) ? kStyleQuestionMark
             : (unmet && opt_silhouette_until_met)  ? kStyleSilhouette
                                                    : kStyleColoured;
    if (!g_target_sprite) {
        *why = "no target icon sprite known yet (HUD panel not drawn)";
        return -1;
    }
    int idx;
    if (*style == kStyleQuestionMark) idx = kQuestionMarkTile;
    // No monster found for this marker, or one without an icon: "?" instead.
    else if (k >= (u32)g_monster_count || g_monster_tile[k] < 0) {
        *style = kStyleQuestionMark;
        idx = kQuestionMarkTile;
        *why = k >= (u32)g_monster_count ? "no monster found by the enemy scan: ? icon instead"
                                         : "monster has no icon tile in the table: ? icon instead";
    } else
        idx = g_monster_tile[k];
    // The first two tiles of Definitive Edition's sheet only show a "?". Use our own.
    if (idx == kDefinitiveTile || idx == kDefinitiveTile + 1) {
        *style = kStyleQuestionMark;
        idx = kQuestionMarkTile;
    }
    if (idx >= kDefinitiveTile) {
        if (!UsesGameTexture(2)) {
            *style = kStyleQuestionMark;
            idx = kQuestionMarkTile;
            *why = "Definitive Edition icon sheet not loaded: ? icon instead";
        }
    } else if (idx >= kTilesPerSheet && !(UsesGameTexture(1) || (g_sheet1_texture && IsSheetReady(1)))) {
        *style = kStyleQuestionMark;
        idx = kQuestionMarkTile;
        *why = "second icon atlas (micon01) not decoded yet: ? icon instead";
    }
    if (!(UsesGameTexture(0) || (g_sheet0_texture && IsSheetReady(0)))) {
        *why = "icon atlas (micon00) texture not known / decoded yet";
        return -1;
    }
    return idx;
}

int AnyIconDrawable() {
    for (int k = 0; k < (g_monster_count ? g_monster_count : 1); k++)
        if (IconTileFor((u32)k) >= 0) return 1;
    return 0;
}

} // namespace
