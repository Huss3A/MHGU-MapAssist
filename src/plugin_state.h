// What the whole plugin shares: where the game is loaded, the frame counter and the state KatLib keeps for us.
#pragma once

#include "forge_api.h"
#include "katlib.h"

namespace {

// Any game function we hook or call: up to four arguments in registers, one result.
typedef u32 (*GameFunction)(u32, u32, u32, u32);
// The vtable of a GUI layout's root node.
constexpr u32 kLayoutRootVtable = 0x178F470;
// Where the game's code starts. Every game address in this source is an offset from it (version 1.4.0).
u32 g_main;
// Game frames since the start. The game thread counts, the drawing thread reads.
volatile u32 g_frame = 1;

// KatLib keeps the stack of GUI animations being drawn: in = how deep, inst = the animation objects. Without KatLib
// this empty one is used, and the icon code finds nothing to do.
static KatState g_empty_katlib_state;
const KatState* g_katlib_state = &g_empty_katlib_state;
// The animation the game is drawing now, 0 if none.
inline u32 CurrentAnim() {
    return g_katlib_state->in > 0 ? g_katlib_state->inst[(g_katlib_state->in < 16 ? g_katlib_state->in : 16) - 1] : 0;
}

} // namespace
