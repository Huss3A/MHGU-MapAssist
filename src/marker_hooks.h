// The hooks on the marker handlers and the two questions, and the callbacks KatLib calls for the shared hooks.
#pragma once

#include "forge_api.h"
#include "game_memory.h"
#include "plugin_state.h"
#include "options.h"
#include "map_state.h"
#include "map_layouts.h"
#include "marker_entries.h"
#include "hud_target_icon.h"

namespace {

GameFunction g_orig_marker_handler_a, g_orig_marker_handler_b, g_orig_marker_handler_c;
// These update a map marker: r0 = panel, r1 = table entry, r2 = pane number.
constexpr u32 kMarkerHandlerA = 0x61A218, kMarkerHandlerB = 0x61A064, kMarkerHandlerC = 0x61A4C8;
__attribute__((noinline)) u32 Hook_MarkerHandlerA(u32 a, u32 b, u32 c, u32 d) {
    NoteMarkerEntry(kMarkerHandlerA, a, b, c);
    return g_orig_marker_handler_a(a, b, c, d);
}

__attribute__((noinline)) u32 Hook_MarkerHandlerB(u32 a, u32 b, u32 c, u32 d) {
    NoteMarkerEntry(kMarkerHandlerB, a, b, c);
    return g_orig_marker_handler_b(a, b, c, d);
}

__attribute__((noinline)) u32 Hook_MarkerHandlerC(u32 a, u32 b, u32 c, u32 d) {
    NoteMarkerEntry(kMarkerHandlerC, a, b, c);
    return g_orig_marker_handler_c(a, b, c, d);
}

GameFunction g_orig_flag_query, g_orig_setting_query, g_orig_draw_sprite;

// "Is this monster marked?", if the monster marker code asks. noinline: the caller's return address has to be right.
__attribute__((noinline)) u32 Hook_FlagQuery(u32 a, u32 b, u32 c, u32 d) {
    u32 caller = (u32)(unsigned long)__builtin_return_address(0);
    if (opt_always_see_monster && caller == g_main + kMarkMonsterCaller) {
        static bool logged;
        if (!logged) {
            logged = true;
            LogInfo("always see monster: call site matched");
        }
        return 1;
    }
    return g_orig_flag_query(a, b, c, d);
}

// "Is the map shown?", if the map code asks.
__attribute__((noinline)) u32 Hook_SettingQuery(u32 a, u32 b, u32 c, u32 d) {
    u32 caller = (u32)(unsigned long)__builtin_return_address(0);
    u32 r = g_orig_setting_query(a, b, c, d);
    if (opt_always_show_map && caller == g_main + kShowMapCaller && (s32)r <= 0) {
        static bool logged;
        if (!logged) {
            logged = true;
            LogInfo("show map: call site matched");
        }
        r = 1;
    }
    return r;
}

// A GUI layout starts to draw.
void OnLayoutStart(u32 root) {
    {
        if (root >= 0x10000u && !(root & 3) && ReadU32(root) == g_main + kLayoutRootVtable) {
            g_layout = 0;
            u32 child = ReadU32(root + 0x60);
            if (child >= 0x10000u) g_layout = ReadU32(child + 0x70);
            if (g_layout >= 0x10000u)
                ClassifyLayout(g_layout);
            else
                g_layout = 0, g_in_hud_panel = g_in_map = g_in_area_view = false;
            if (g_in_hud_panel && g_target_sprite) {
                if (g_target_layout && g_layout != g_target_layout)
                    DropTargetSprite("the panel layout instance changed");
            }
            if (g_in_quest && !g_sheet0_texture && g_layout && g_in_hud_panel) {
                static int tries;
                // The search takes a while, so not every time.
                if ((tries++ % 8) == 0) FindTargetSprite(root);
            }
        }
    }
}

void KatLib_BeforeDraw(KatCall* c, void*) { OnLayoutStart(c->arg[0]); }
void KatLib_BeforeUpload(KatCall* c, void*) { BeforeSpriteUpload(c->piece); }

} // namespace
