// KatLib public API (version 1). Copy this header into a consumer plugin.
//
// KatLib (mod folder 00_KatLib, plugin "KatLib") OWNS every game hook that more than one mod needs, because the host can
// never hook one function from two plugins. It exports plain C symbols from katlib.nro; consumers are loaded LATER (the
// folder name 00_ sorts first) and import them WEAK, so that a missing KatLib leaves them 0:
//     if (!katlib_register_hook) { forge_log(2, "[Mod] KatLib missing, <feature> disabled"); ... }
// Main offsets (MHGU 1.4.0): pad poll 0x86D34C; draw tree 0xA34070; anim 0xA39300; uploads 0xA3E3B0 and 0xA4EB9C.
#pragma once
typedef unsigned int u32;
typedef unsigned long long u64;

#define KATLIB_API_VERSION 1

// katlib_host() results. The export exists from KatLib 1.1.0: it is 0 (null) with an older KatLib, so null-test it:
//     if (katlib_host) { bool emu = katlib_host() == KAT_HOST_FORGE; }
enum { KAT_HOST_RECOMP = 0,   // MHGURecomp (PC port)
       KAT_HOST_FORGE = 1 };  // real Forge (Switch emulator / console)

#ifdef KATLIB_IMPL
#define KAT_API extern "C" __attribute__((visibility("default"), used))
#else
#define KAT_API extern "C" __attribute__((weak, visibility("default")))
#endif

// ------------------------------------------------------------------ pad poll filters
// Run in ascending priority (equal: registration order) on the engine key words after every poll. Max 8.
// Convention: 0..99 observers (read phys*, leave w*), 100..199 remaps, 200+ late fixes.
// phys0/phys1 = the physical input (read-only); w0/w1 = working words handed from filter to filter (the game gets the final ones).
struct KatPadWords {
    u32 phys0, phys1;
    u32 w0, w1;
};
typedef void (*katlib_pad_filter_fn)(KatPadWords* words, void* user);

// ------------------------------------------------------------------ draw-tree / anim / upload hook points
enum { KAT_HOOK_DRAW = 0,   // 0xA34070 draw children: arg0 = node, arg1 = ctx. pre runs before the node is pushed on the draw stack,
                            //   post after it was popped. flags & KAT_CALL_ROOT: node is a layout root (stack and anim count were just reset); gui = its layout.
       KAT_HOOK_ANIM = 1,   // 0xA39300 anim draw: arg0 = anim instance / object. pre before the push on the anim stack, post after the pop.
       KAT_HOOK_UPLOAD = 2, // 0xA3E3B0 (variant 0) and 0xA4EB9C (variant 1): arg0 = ctx, arg1 = piece + 0x10 (call.ctx, call.piece are decoded).
                            //   post runs after the game copied the piece's matrix into the constant-buffer slot [[ctx+4]+0x18BC].
       KAT_HOOK_COUNT = 3 };
enum { KAT_CALL_ROOT = 1 };
enum { KAT_REG_ROOT_ONLY = 1 }; // KatHookReg.flags: draw hook, call pre/post/wrap only for layout roots

struct KatCall {
    u32 arg[4];   // the game function's r0..r3
    u32 ret;      // result (valid in post, and after next() in a wrap)
    u32 point;    // KAT_HOOK_*
    u32 variant;  // upload: 0 / 1
    u32 flags;    // KAT_CALL_*
    u32 ctx;      // draw: arg1; upload: arg0
    u32 piece;    // upload: arg1 - 0x10
    u32 gui;      // draw: layout (rGUI) the node belongs to, 0 if unknown
    int wrap_i;   // (internal)
};
typedef u32 (*KatNextFn)(KatCall* call);                           // runs the next inner wrap, finally the game's function
typedef void (*KatPreFn)(KatCall* call, void* user);               // before the original
typedef void (*KatPostFn)(KatCall* call, void* user);              // after the original (call->ret)
typedef u32 (*KatWrapFn)(KatCall* call, void* user, KatNextFn next); // around the original: return next(call) (or skip it)

// Fill size = sizeof(KatHookReg); set any of pre / post / wrap. Lower priority runs first (pre and post alike; wraps: lower = outer).
struct KatHookReg {
    u32 size;
    KatPreFn pre;
    KatPostFn post;
    KatWrapFn wrap;
    void* user;
    int priority;
    u32 flags;
};

// Shared state, read-only for consumers (KatLib writes it from the game's draw thread; one draw thread assumed).
struct KatDrawEntry { u32 node, gui; };
struct KatState {
    u32 version;           // KATLIB_API_VERSION
    u32 main;              // main text base
    u32 root_vptr;         // InstRoot vtable (main + 0x178F470)
    int dn;                // draw stack depth
    KatDrawEntry dl[16];   // draw stack: node, layout of each level
    int in;                // anim nesting counter: counts every nested anim draw (also past the array); pushes / pops are balanced
    u32 inst[16];          // anim stack: whatever 0xA39300 was called with
    volatile int overlay;  // nonzero while a mod draws its own overlay sprite (see katlib_set_overlay)
};

KAT_API u32 katlib_version(void);                                                                // 1
KAT_API u32 katlib_host(void);                                                                   // KAT_HOST_*; since 1.1.0
KAT_API int katlib_register_pad_filter(katlib_pad_filter_fn fn, void* user, int priority);       // 0 ok, -1 full (8) / bad arg
KAT_API int katlib_register_hook(u32 point, const KatHookReg* reg);                              // 0 ok, -1 bad arg / full (8 per point)
KAT_API const KatState* katlib_state(void);                                                      // never 0 once KatLib is loaded
KAT_API void katlib_set_overlay(int on);                                                         // MapAssist: its own icon draw is running
KAT_API int katlib_in_overlay(void);                                                             // UIScale: skip the slot edit while set

// ================================================================== since KatLib 1.2.0
// Everything below is WEAK like the rest: with an older KatLib the functions are null, so null-test before calling and
// keep your own path (or hide the icons):   if (katlib_texture) { ... }
// States returned by katlib_texture / katlib_glyph: poll every frame while pending, never block.
enum { KAT_RES_FAILED = -1,  // will not become available this session
       KAT_RES_PENDING = 0,  // not there yet (nothing is loaded before game frame 300)
       KAT_RES_READY = 1 };

// ------------------------------------------------------------------ game textures
// KatLib loads each game texture once (game thread) and registers it once with ImGui (draw thread) for all mods. Built-ins:
enum { KAT_TEX_BUTTONS = 0, // GUI\02_common\font\button_festa_00_ID          vanilla  256x256  (glyph sheet, see katlib_glyph)
       KAT_TEX_FRAME = 1,   // eng\GUI\99_texture\HD_window_BM_MQ_NOMIP       vanilla  512x512
       KAT_TEX_LOBBY = 2,   // eng\GUI\99_texture\HD_lobby00_BM_NOMIP         vanilla  512x512
       KAT_TEX_ICONS = 3,   // eng\GUI\99_texture\HD_cmn_icon_GSM_NOMIP       vanilla  512x1024
       KAT_TEX_BUILTIN_COUNT = 4 };
struct KatTex {
    u32 size;        // set to sizeof(KatTex) before the call
    u32 w, h;        // loaded size (bigger than vanilla with an HD texture pack)
    u32 vw, vh;      // vanilla size (what layout rects refer to); 0 if the requester gave none
    const char* why; // KatLib's text for pending / failed (never null)
    u64 id;          // ImTextureID ({_TexData = 0, _TexID = id} as ImTextureRef); 0 until ready
};
// CROPPING RULE: every crop is relative to its sheet. Keep rects in VANILLA pixels and divide by THAT sheet's vanilla size:
// u = x / vw, v = y / vh. Never divide by the loaded w / h, and never assume one scale for all sheets (an HD pack scales
// each differently: window 512 -> 2048, button font 256 -> 512, icons 512x1024 -> 1024x2048). Real pixels, if ever
// needed, are x * w / vw per sheet. A half-texel inset is 0.5 / w, 0.5 / h.
// Any other game texture by resource path (no extension, backslashes, e.g. "eng\\GUI\\99_texture\\..."). vw / vh = its vanilla
// size (used for the aspect check and returned in KatTex), 0 = unknown. Returns a handle for katlib_texture, -1 = bad
// argument / table full. The same path gives the same handle. Call from the GAME thread only (forge_onInit / onUpdate).
// THE FILE MUST EXIST in every install: asking the game for a missing RomFS file aborts it. Never probe.
KAT_API int katlib_texture_request(const char* path, u32 vw, u32 vh);
// State of a built-in (KAT_TEX_*) or requested handle, fills *out. The first call for a handle starts its load. Any thread.
KAT_API int katlib_texture(int handle, KatTex* out);

// ------------------------------------------------------------------ button / text glyphs
// Cells of the game's glyph table (GUI\02_common\font\button_festa) in the KAT_TEX_BUTTONS sheet. You draw them yourself.
enum { KAT_BTN_A = 0, KAT_BTN_B, KAT_BTN_X, KAT_BTN_Y, KAT_BTN_L3, KAT_BTN_R3, KAT_BTN_L, KAT_BTN_R, KAT_BTN_ZL, KAT_BTN_ZR,
       KAT_BTN_PLUS, KAT_BTN_MINUS, KAT_BTN_DPAD, KAT_BTN_LSTICK, KAT_BTN_RSTICK, KAT_BTN_COUNT }; // = pad bit order
struct KatGlyph {
    u32 size;             // set to sizeof(KatGlyph) before the call
    u32 x, y, w, h;       // cell in glyph-table units (NOT pixels of the loaded sheet)
    u32 sheet;            // the sheet's width and height in the same units (256, or a multiple with a retextured table)
    float u0, v0, u1, v1; // the cell as UVs of KAT_TEX_BUTTONS = x / sheet ..., right at any texture size (no inset; half a texel = 0.5 / KatTex.w)
};
// KAT_RES_*; FAILED also means "no such glyph". The first call starts reading the table.
KAT_API int katlib_button_glyph(u32 button, KatGlyph* out);
// Any character of the table: element glyphs "yz()[]{}!" (fire water thunder ice dragon poison paralysis sleep blast), note 'K'.
KAT_API int katlib_glyph(u32 ch, KatGlyph* out);

// ------------------------------------------------------------------ Menu Colors
#ifndef KATLIB_MENUCOLORS_DECLARED
#define KATLIB_MENUCOLORS_DECLARED
// The Menu Colors mod PUSHES its colours (on load and on every change); packing 0xRRGGBBAA, slot order: README.md.
// apply = its "Apply" switch. count up to 32. (null, 0) withdraws the push.
KAT_API void katlib_set_menu_colors(const u32* rgba, u32 count, int apply);
// Copies up to cap pushed colours, sets *apply; returns how many were copied, 0 = nothing pushed (keep your own source).
KAT_API u32 katlib_menu_colors(u32* rgba, u32 cap, int* apply);
#endif

