// Lets ImGui draw icon sheets the game itself has loaded. Nothing is copied, and texture packs show up in the icons.
//
// With KatLib 1.2.0 or newer, KatLib loads and registers the sheets, once for all mods. Otherwise it is done here in
// two steps: the game thread asks the game's resource manager for the file, then the drawing thread registers it with
// ImGui (Forge's list of textures has no lock). The reference is never given back, because the host reads a registered
// texture every frame. If all this fails, the mod decodes the sheets itself (monster_sheets.h, item_icons.h).
//
// The sheets have no text on them, so the English ones are right for every language.
#pragma once

#include "forge_api.h"
#include "katlib.h"
#include "game_memory.h"
#include "plugin_state.h"

namespace {

struct GameTexture {
    const char* path; // in the game's own form: no extension, backslashes
    u32 stock_w,
        stock_h; // size without texture packs; a pack's sheet is the same picture, a whole number of times larger
    u64 id;      // ImTextureID
    volatile int ready; // set after id, because the drawing thread reads both
    int tries;          // frames waited; past the limit the mod decodes the sheet itself
    u32 resource;
    volatile u32 nvn; // the GPU texture object, set once the sheet is loaded and checked
    u32 wrapper, w, h;
    int katlib_handle; // KatLib's handle + 1, 0 = not asked yet
};

// How many frames to wait. KatLib loads nothing before game frame 300 and has a time limit of its own.
constexpr int kLoadFrames = 600;
constexpr int kKatLibFrames = 3600;
int opt_game_textures = 1;                  // ini game_textures: 0 = always decode the sheets ourselves
constexpr u32 kResourceManager = 0x2126A64; // pointer to the game's resource manager
constexpr u32 kTextureType = 0x21255D0;     // the game's type record for textures ("rTexture"), its name at +4
constexpr u32 kTextureVtable = 0x17936DC, kTextureWrapperVtable = 0x17914A8;
constexpr u32 kCodeEnd = 0x13F1DEC, kImageEnd = 0x2147000;

GameTexture g_monster_sheets[2] = {
    {"eng\\GUI\\99_texture\\HD_cmn_micon00_BM_MQ_NOMIP", 512, 1024, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {"eng\\GUI\\99_texture\\HD_cmn_micon01_BM_MQ_NOMIP", 512, 512, 0, 0, 0, 0, 0, 0, 0, 0, 0}};
GameTexture g_item_sheet = {"eng\\GUI\\99_texture\\HD_cmn_icon_GSM_NOMIP", 512, 1024, 0, 0, 0, 0, 0, 0, 0, 0, 0};

// Definitive Edition brings its own sheet for the monsters it adds, with the same grid.
GameTexture g_definitive_sheet = {"mhgu_de\\micon_hd", 512, 512, 0, 0, 0, 0, 0, 0, 0, 0, 0};
// Is Definitive Edition installed? Found out by opening its file: asking the game for a missing one would abort it.
// The path has to start with "app:/". Opening "rom:/", which is not mounted here, aborts the game too. Game thread
// only.
inline bool HasDefinitiveEdition() {
    static int de = -1;
    if (de >= 0) return de != 0;
    nn::fs::FileHandle h;
    de = nn::fs::OpenFile(&h, "app:/nativeNX/mhgu_de/micon_hd.tex", 1) == 0;
    if (de) nn::fs::CloseFile(h);
    LogInfo("Definitive Edition icons: %s", de ? "found" : "not installed");
    return de != 0;
}

// Does this HUD sprite show Definitive Edition's sheet? It marks its sprites at +0x100, and the texture's path starts
// with "mhgu_de\". Either one counts.
inline bool IsDefinitiveSprite(u32 sprite, u32 entry) {
    if (!HasDefinitiveEdition()) return false;
    const bool tag = (ReadU32(sprite + 0x100) & 0xFFFFFF00u) == 0x4D480000u;
    const u32 texture = IsPointer(entry) ? ReadU32(entry + 0x28) : 0;
    const u32 p0 = IsPointer(texture) ? ReadU32(texture + 8) : 0, p1 = IsPointer(texture) ? ReadU32(texture + 12) : 0;
    const bool path = p0 == 0x7567686Du && p1 == 0x5C65645Fu;
    static bool logged;
    if ((tag || path) && !logged) {
        logged = true;
        LogInfo("HUD icon is on DE's sheet (tag %d, path %d, path words %08x %08x)", tag, path, p0, p1);
    }
    return tag || path;
}

inline bool IsReady(const GameTexture& t) { return opt_game_textures && t.ready; }
// For the drawing thread. 0 = not in use.
inline u64 TextureId(const GameTexture& t) {
    if (!IsReady(t)) return 0;
    __sync_synchronize();
    return t.id;
}

// Still waiting for the game's texture? Until this is over, nothing is decoded.
inline bool IsPending(const GameTexture& t) {
    return opt_game_textures && (katlib_texture || forge_graphics_registerTexture) && !t.ready &&
           t.tries <= (katlib_texture ? kKatLibFrames : kLoadFrames);
}

// One log line whenever a sheet's source changes, so that a fallback does not go unnoticed. slot: 0, 1 = monster
// sheets, 2 = items, 3 = Definitive Edition. Drawing thread only.
inline void LogTextureSource(int slot, bool gpu) {
    static u8 last[4];
    const u8 now = gpu ? 1 : 2;
    if (last[slot] == now) return;
    last[slot] = now;
    static const char* const kName[4] = {"monster icons 00", "monster icons 01", "item icons", "DE monster icons"};
    LogInfo("%s drawn from %s", kName[slot], gpu ? "the game's texture" : "the mod's own decode (fallback)");
}

// Setting tries past both limits stops any further attempt.
void GiveUp(GameTexture& t, const char* why) {
    t.tries = kKatLibFrames + 1;
    LogWarn("game texture %s not used (%s): own decode instead", t.path, why);
}

// Game thread.
void LoadThroughKatLib(GameTexture& t) {
    if (!IsPending(t)) return;
    if (++t.tries > kKatLibFrames) {
        GiveUp(t, "KatLib did not deliver it in time");
        return;
    }
    if (!t.katlib_handle) {
        const int h = &t == &g_item_sheet      ? (int)KAT_TEX_ICONS
                      : katlib_texture_request ? katlib_texture_request(t.path, t.stock_w, t.stock_h)
                                               : -1;
        if (h < 0) {
            GiveUp(t, "KatLib refused the request");
            return;
        }
        t.katlib_handle = h + 1;
    }
    KatTex k{};
    k.size = sizeof k;
    const int state = katlib_texture(t.katlib_handle - 1, &k);
    if (state == KAT_RES_PENDING) return;
    if (state != KAT_RES_READY || !k.id) {
        GiveUp(t, k.why ? k.why : "KatLib failed");
        return;
    }
    t.id = k.id;
    t.w = k.w;
    t.h = k.h;
    __sync_synchronize();
    t.ready = 1;
    LogInfo("game texture %s: %ux%u from KatLib -> id %08x%08x", t.path, t.w, t.h, (u32)(t.id >> 32), (u32)t.id);
}

// Game thread. One step per frame until the sheet is there.
void LoadStep(GameTexture& t) {
    if (katlib_texture) {
        LoadThroughKatLib(t);
        return;
    }
    if (!IsPending(t) || t.nvn) return;
    if (++t.tries > kLoadFrames) {
        GiveUp(t, "not loaded in time");
        return;
    }
    if (!t.resource) {
        const u32 manager = ReadU32(g_main + kResourceManager);
        if (!IsPointer(manager) || !IsPointer(ReadU32(manager))) return;
        const u32 load = ReadU32(ReadU32(manager) + 48);
        if (load < g_main || load >= g_main + kCodeEnd) {
            GiveUp(t, "resource manager has an unexpected layout");
            return;
        }
        const u32 type = g_main + kTextureType, name = IsPointer(type + 4) ? ReadU32(type + 4) : 0;
        // Before handing the type to the game, check that it calls itself "rTexture". (The text is not 4-byte
        // aligned.)
        if (name < g_main || name >= g_main + kImageEnd - 8 || ReadU32(name) != 0x78655472u ||
            ReadU32(name + 4) != 0x65727574u) {
            GiveUp(t, "rTexture type not where expected");
            return;
        }
        t.resource = ((u32(*)(u32, u32, const char*, u32))(unsigned long)load)(manager, type, t.path, 1);
        if (!IsPointer(t.resource)) {
            t.resource = 0;
            GiveUp(t, "the game did not return it");
            return;
        }
    }
    if (ReadU32(t.resource) != g_main + kTextureVtable) {
        GiveUp(t, "returned object is not a texture");
        return;
    }
    const u32 wrapper = ReadU32(t.resource + 0xD0);
    if (!(ReadU32(t.resource + 0x50) & 1) || !IsPointer(wrapper) || ReadU32(wrapper) != g_main + kTextureWrapperVtable)
        return; // not loaded yet
    const u32 w = ReadU32(wrapper + 0x1E8), h = ReadU32(wrapper + 0x1EC), scale = w / t.stock_w;
    // On a Switch the first two words of a valid GPU texture are zero, on the PC port they are not. If they are, the
    // size it knows itself has to match.
    const bool no_object = !(ReadU32(wrapper + 0x40) | ReadU32(wrapper + 0x44)) &&
                           (ReadU32(wrapper + 0x5C) != w || ReadU32(wrapper + 0x60) != h);
    if (scale < 1 || scale > 8 || w != t.stock_w * scale || h != t.stock_h * scale || no_object) {
        LogWarn("game texture %s: %ux%u (resource says %ux%u) wrapper %08x nvn %08x %08x", t.path, w, h,
                ReadU32(t.resource + 0xDC), ReadU32(t.resource + 0xE0), wrapper, ReadU32(wrapper + 0x40),
                ReadU32(wrapper + 0x44));
        GiveUp(t, "size or GPU object looks wrong");
        return;
    }
    t.wrapper = wrapper;
    t.w = w;
    t.h = h;
    __sync_synchronize();
    t.nvn = wrapper + 0x40;
}

// Drawing thread.
void RegisterWithImGui(GameTexture& t) {
    if (!IsPending(t) || !t.nvn) return;
    __sync_synchronize();
    t.id = forge_graphics_registerTexture((const void*)(unsigned long)t.nvn, 0);
    if (!t.id) {
        GiveUp(t, "registration refused");
        return;
    }
    __sync_synchronize();
    t.ready = 1;
    LogInfo("game texture %s: %ux%u res %08x wrapper %08x -> id %08x%08x", t.path, t.w, t.h, t.resource, t.wrapper,
            (u32)(t.id >> 32), (u32)t.id);
}

// Drawing thread, once per frame.
void RegisterGameTextures() {
    RegisterWithImGui(g_monster_sheets[0]);
    RegisterWithImGui(g_monster_sheets[1]);
    RegisterWithImGui(g_item_sheet);
    RegisterWithImGui(g_definitive_sheet);
}

// Game thread, once per frame in a quest.
void LoadGameTextures() {
    LoadStep(g_monster_sheets[0]);
    LoadStep(g_monster_sheets[1]);
    LoadStep(g_item_sheet);
    if (HasDefinitiveEdition()) LoadStep(g_definitive_sheet);
}

} // namespace
