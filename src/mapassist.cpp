// Map Assist: a Forge plugin for Monster Hunter Generations Ultimate 1.4.0. This file has the functions Forge calls.
//
// - Always see monster, always visible map: two questions the map code asks the game get the answer "yes".
// - Monster icons: the game's own monster marker is shrunk until it can't be seen. Where it would have been drawn is written
//   down, and ImGui draws the monster's icon there.
// - Collectables: the game's own functions turn the places of gathering spots into places on the map. ImGui draws the items.
//
// The hooks other mods need too (GUI drawing) belong to KatLib. Without it the first point still works.
//
// The plugin is one translation unit: the headers below hold the code, in this order. README.md says what is in which.

#define CIMGUI_DEFINE_ENUMS_AND_STRUCTS
#include <stdarg.h>
#include <cimgui.h>

#include "forge_api.h"
#include "katlib.h"
#include "purplelib.h"
#include "runtime.h"
#include "game_memory.h"
#include "text.h"
#include "save_files.h"
#include "plugin_state.h"
#include "game_textures.h"
#include "monster_sheets.h"
#include "options.h"
#include "map_state.h"
#include "monster_tiles.h"
#include "settings_file.h"
#include "map_layouts.h"
#include "marker_sprites.h"
#include "marker_icon_choice.h"
#include "marker_entries.h"
#include "marker_matching.h"
#include "hud_target_icon.h"
#include "inflate.h"
#include "game_archive.h"
#include "gui_layout_file.h"
#include "texel_blocks.h"
#include "item_icons.h"
#include "collectables.h"
#include "marker_hooks.h"
#include "marker_positions.h"
#include "map_overlay.h"
#include "monsters.h"
#include "settings_menu.h"
#include "quest.h"
#include "mod_options_page.h"

namespace {

void InstallHook(u32 offset, void* detour, GameFunction* original, int& fails) {
    Hook h = forge_hook_create((void*)(unsigned long)(g_main + offset), detour, (void**)original);
    if (!h.target || !*original) {
        ++fails;
        LogError("hook at main+0x%x failed", offset);
    }
}

} // namespace

PLUGIN_EXPORT void forge_onLoad(PluginInitParam* p) {
    p->major = 1;
    p->minor = 0;
    p->patch = 0;
    const char* n = "Map Assist";
    int i = 0;
    for (; n[i]; ++i) p->name[i] = n[i];
    p->name[i] = 0;
}

PLUGIN_EXPORT void forge_onInit(void) {
    g_main = forge_mem_getMainTextAddr();
    InitSettings();
    int fails = 0;
    InstallHook(kFlagQueryFunction, (void*)Hook_FlagQuery, &g_orig_flag_query, fails);
    InstallHook(kSettingQueryFunction, (void*)Hook_SettingQuery, &g_orig_setting_query, fails);
    InstallHook(kDrawSpriteFunction, (void*)Hook_DrawSprite, &g_orig_draw_sprite, fails);
    InstallHook(kMarkerHandlerA, (void*)Hook_MarkerHandlerA, &g_orig_marker_handler_a, fails);
    InstallHook(kMarkerHandlerB, (void*)Hook_MarkerHandlerB, &g_orig_marker_handler_b, fails);
    InstallHook(kMarkerHandlerC, (void*)Hook_MarkerHandlerC, &g_orig_marker_handler_c, fails);
    // If only these fail, only the collectables are lost.
    int converter_fails = 0;
    InstallHook(kAreaMapConverter, (void*)Hook_AreaConverter, &g_orig_area_converter, converter_fails);
    InstallHook(kStageMapConverter, (void*)Hook_StageConverter, &g_orig_stage_converter, converter_fails);
    g_converters_hooked = !converter_fails;
    int registered = 0;
    if (!katlib_register_hook || !katlib_state) {
        LogWarn("KatLib missing, monster icon disabled");
    } else {
        g_katlib_state = katlib_state();
        KatHookReg r;
        // The shared hooks: a layout starts to draw, and a sprite's matrix is about to be copied for the GPU.
        r.size = sizeof(r);
        r.pre = KatLib_BeforeDraw;
        r.post = 0;
        r.wrap = 0;
        r.user = 0;
        r.priority = 200;
        r.flags = KAT_REG_ROOT_ONLY;
        registered += katlib_register_hook(KAT_HOOK_DRAW, &r) == 0;
        r.pre = KatLib_BeforeUpload;
        r.priority = 50;
        r.flags = 0;
        registered += katlib_register_hook(KAT_HOOK_UPLOAD, &r) == 0;
        if (registered != 2) LogError("KatLib registration failed: monster icon incomplete");
    }
    forge_log(fails || (katlib_register_hook && registered != 2) ? 3 : 1,
              "[MapAssist] ready (own hooks: flag query, setting query, sprite draw %s; KatLib %s)",
              fails ? "FAILED, see above" : "ok", registered == 2 ? "draw+upload callbacks registered" : "NOT linked");
}

PLUGIN_EXPORT void forge_onUpdate(float) {
    ++g_frame;
    OnGameFrame();
}

// Purple-lib (optional) looks this up by name and calls it once. Without Purple-lib nobody does.
PLUGIN_EXPORT void purplelib_on_register(const PurpleLibApi* api) { mod_options_page::Register(api); }

PLUGIN_EXPORT void forge_onUnload(void) { OnUnload(); }

PLUGIN_EXPORT void forge_onImGuiRender(void) { SettingsMenu(); }
PLUGIN_EXPORT void forge_onImGuiFreeRender(void) { DrawMapIcons(); }
