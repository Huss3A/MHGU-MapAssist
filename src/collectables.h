// Gathering, mining, bug and fishing spots on the map.
//
// The game has a list of the spots with items in them. A used-up spot leaves the list, so every spot seen in the quest
// is remembered and drawn grey once it is gone.
//
// The game also has two functions that turn a place in the world into a place on the map, one per view. It calls them
// for the hunter's arrow. Right after that they are called again for each spot. The spots are then relative to the map
// picture, and when the game draws the picture, its matrix gives their place on the screen.
#pragma once

#include <cimgui.h>
#include "forge_api.h"
#include "game_memory.h"
#include "plugin_state.h"
#include "options.h"
#include "map_state.h"
#include "text.h"

namespace {

// Pointer to the manager of the spots.
constexpr u32 kPointManager = 0x1889EC0;
// A spot: position +4, next +0x2C, item +0x38 or +0x52, uses +0x4E, area +0x55, state +0x5C, type +0x64, kind +0x68,
// flags +0x70.
constexpr u32 kPointVtable = 0x17523E0;
constexpr u32 kStagePointer = 0x188CA48;    // stage id at +0x48
constexpr u32 kStageMapPointer = 0x18977A0; // its table of areas at +0x3BC
// World to map: (map object, position, result, area).
constexpr u32 kAreaMapConverter = 0x61CACC, kStageMapConverter = 0x61BDE8;
constexpr u32 kHunterArrowCaller = 0x619DB8; // returns here when it is for the hunter's arrow
constexpr u32 kSpotGathering = 0, kSpotMining = 2, kSpotBugs = 3, kSpotFishing = 4, kSpotDummy = 254;
constexpr int kMaxSpots = 192;

// A fishing spot has no item. Item 363 (Sushifish) lends it an icon.
constexpr u32 kFishingIconItem = 363;

// finite = can be used up, seen = in the game's list this time, missed = how often it was not.
struct Spot {
    u32 type;
    float pos[3];
    u16 item;
    u8 area, kind, finite, used, seen, missed;
};
Spot g_spots[kMaxSpots];
int g_spot_count;
u32 g_spot_set; // the game's list the spots are from; a new one = start again
u32 g_spot_stage = ~0u;
bool g_converters_hooked;

// The spots of a view, relative to the middle of the map picture. matched = the picture was drawn.
struct MapSpot {
    float x, y;
    u16 item;
    u8 used;
};

constexpr int kMaxSpotsPerView = 160;
struct MapView {
    u32 frame;
    int count, matched;
    MapSpot spots[kMaxSpotsPerView];
};
MapView g_map_views[2];
// The same on the 1280 x 720 HUD, for the drawing thread.
struct SpotDraw {
    float center_x, center_y;
    u16 item;
    u8 used;
};

struct SpotFrame {
    u32 frame;
    float origin_x, origin_y, layer, scale;
    int count;
    SpotDraw spots[kMaxSpotsPerView];
};
SpotFrame g_spot_frames[2];

inline int SpotCategory(u32 type) {
    return type == kSpotMining ? 1 : type == kSpotBugs ? 2 : type == kSpotFishing ? 3 : 0;
}

// The kind of a gathering spot decides its group (kGatherGroupName in options.h).
inline int GatherGroup(u32 kind) {
    switch (kind) {
    case 0: return 0;
    case 1:
    case 2: return 1;
    case 3:
    case 4: return 2;
    case 5:
    case 6: return 3;
    case 7:
    case 8: return 4;
    case 9: return 5;
    case 10: return 6;
    case 11:
    case 12: return 7;
    case 17:
    case 18: return 8;
    case 20: return 9;
    default: return 10;
    }
}

inline bool IsSpotWanted(const Spot& s) {
    return opt_collect_category[SpotCategory(s.type)] &&
           (s.type != kSpotGathering || opt_gather_group[GatherGroup(s.kind)]);
}

void ResetCollectables() {
    g_spot_count = 0;
    g_spot_set = 0;
    g_spot_stage = ~0u;
    memset(g_map_views, 0, sizeof(g_map_views));
    memset(g_spot_frames, 0, sizeof(g_spot_frames));
}

// Game thread, in a quest.
void ScanCollectables() {
    u32 manager = ReadU32(g_main + kPointManager), stage_object = ReadU32(g_main + kStagePointer);
    if (!IsPointer(manager) || !IsPointer(stage_object)) return;
    u32 head = ReadU32(manager + 0x5C), set = ReadU32(manager + 0x1C), stage = ReadU8(stage_object + 0x48);
    // An empty list means the stage is loading, not that everything is used up.
    if (!IsPointer(head) || ReadU32(head) != g_main + kPointVtable) return;
    if (set != g_spot_set || stage != g_spot_stage) {
        ResetCollectables();
        g_spot_set = set;
        g_spot_stage = stage;
        LogInfo("gather: stage %u, point set %08x", stage, set);
    }
    for (int i = 0; i < g_spot_count; i++) g_spots[i].seen = 0;
    int walked = 0;
    u32 list_end = head;
    for (u32 point = head; IsPointer(point) && walked < 128 && ReadU32(point) == g_main + kPointVtable;
         point = ReadU32(point + 0x2C), ++walked, list_end = point) {
        u32 type = ReadU32(point + 0x64);
        if (type == kSpotDummy) continue;
        float pos[3] = {ReadFloat(point + 4), ReadFloat(point + 8), ReadFloat(point + 12)};
        u8 area = ReadU8(point + 0x55);
        int uses = (int)(short)(ReadU32(point + 0x4C) >> 16);
        u32 entry = ReadU32(point + 0x38);
        u32 item = entry >= 0x10000u && entry < 0xF0000000u && !(entry & 1)
                       ? (u32)(ReadU8(entry + 2) | (ReadU8(entry + 3) << 8))
                       : ReadU32(point + 0x50) >> 16;
        int index = 0;
        for (; index < g_spot_count; index++) {
            const Spot& s = g_spots[index];
            if (!s.seen && s.area == area && s.type == type && Abs(s.pos[0] - pos[0]) < 20.0f &&
                Abs(s.pos[2] - pos[2]) < 20.0f)
                break;
        }
        if (index == g_spot_count) {
            if (g_spot_count >= kMaxSpots) continue;
            ++g_spot_count;
            g_spots[index].item = 0;
            g_spots[index].used = 0;
        }
        Spot& s = g_spots[index];
        s.type = type;
        s.kind = (u8)ReadU32(point + 0x68);
        s.area = area;
        s.pos[0] = pos[0];
        s.pos[1] = pos[1];
        s.pos[2] = pos[2];
        // An empty spot keeps the item it had.
        if (item && item != 0xFFFF) s.item = (u16)item;
        s.finite = uses >= 0;
        s.used = ReadU32(point + 0x5C) != 0 || uses == 0 || (ReadU8(point + 0x70) & 4) != 0;
        s.seen = 1;
        s.missed = 0;
    }
    // Only if the end of the list was reached can a spot be missing from it.
    const bool complete = !list_end;
    int kept = 0;
    for (int i = 0; i < g_spot_count; i++) {
        // Missing twice in a row = used up.
        if (!g_spots[i].seen && complete && (g_spots[i].missed >= 2 || ++g_spots[i].missed >= 2)) {
            // One without a limit just went away, like a shadow in the water: forget it.
            if (!g_spots[i].finite) continue;
            if (!g_spots[i].used)
                LogInfo("gather: spot used up (area %u type %u item %u)", g_spots[i].area, g_spots[i].type,
                        g_spots[i].item);
            g_spots[i].used = 1;
        }
        g_spots[kept++] = g_spots[i];
    }
    g_spot_count = kept;
}

GameFunction g_orig_area_converter, g_orig_stage_converter;
// Right after the game has placed the hunter's arrow.
void ConvertSpots(int view, GameFunction conv, u32 ui, u32 caller) {
    if (!g_in_quest || !opt_collectables || !opt_collect_in_view[view] || caller != g_main + kHunterArrowCaller ||
        !IsPointer(ui))
        return;
    MapView& v = g_map_views[view];
    if (v.frame && g_frame - v.frame > 3) v.matched = 0;
    u8 shown = ReadU8(ui + 0x68);
    u32 mgr = ReadU32(g_main + kStageMapPointer), table = IsPointer(mgr) ? ReadU32(mgr + 0x3BC) : 0;
    // The function for the whole stage does not check the area. One past the end of the table would crash.
    const u32 areas = IsPointer(table) && IsPointer(ReadU32(table + 0x6C)) ? ReadU32(table + 0x64) : 0;
    int count = 0;
    for (int i = 0; i < g_spot_count && count < kMaxSpotsPerView; i++) {
        const Spot& s = g_spots[i];
        // The whole-stage view adds each area's place on the map. The area view only knows the area it shows.
        if ((s.area != shown && (view || !opt_collect_other_areas)) || !IsSpotWanted(s) ||
            (s.used && opt_collect_hide_used) || (!s.item && s.type != kSpotFishing))
            continue;
        if (!view && s.area >= areas) continue;
        static float in[4], res[4];
        in[0] = s.pos[0];
        in[1] = s.pos[1];
        in[2] = s.pos[2];
        in[3] = 0.0f;
        conv(ui, (u32)(unsigned long)in, (u32)(unsigned long)res, s.area);
        // The map picture is 256 x 256.
        if (!IsFinite(res[0]) || !IsFinite(res[1]) || Abs(res[0]) > 128.0f || Abs(res[1]) > 128.0f) continue;
        v.spots[count].x = res[0];
        v.spots[count].y = res[1];
        v.spots[count].item = s.item ? s.item : (u16)kFishingIconItem;
        v.spots[count].used = s.used;
        ++count;
    }
    v.count = count;
    v.frame = g_frame;
    static u32 warned[2];
    if (!v.matched)
        ++warned[view];
    else
        warned[view] = 0;
    if (warned[view] == 90)
        LogInfo("gather: %s map converts positions but no 256 x 256 map picture was drawn (area %u, %d spots)",
                view ? "zoom" : "mini", shown, count);
}

__attribute__((noinline)) u32 Hook_AreaConverter(u32 a, u32 b, u32 c, u32 d) {
    u32 caller = (u32)(unsigned long)__builtin_return_address(0);
    u32 r = g_orig_area_converter(a, b, c, d);
    ConvertSpots(1, g_orig_area_converter, a, caller);
    return r;
}

__attribute__((noinline)) u32 Hook_StageConverter(u32 a, u32 b, u32 c, u32 d) {
    u32 caller = (u32)(unsigned long)__builtin_return_address(0);
    u32 r = g_orig_stage_converter(a, b, c, d);
    ConvertSpots(0, g_orig_stage_converter, a, caller);
    return r;
}

// After a sprite is drawn: if it is the map picture, place the spots on it.
void PlaceSpots(u32 sprite, u32 ctx) {
    if (!g_in_quest || !opt_collectables || !g_layout || !(g_in_map || g_in_area_view) || g_katlib_state->in <= 0)
        return;
    const int view = g_in_area_view ? 1 : 0;
    MapView& v = g_map_views[view];
    if (!v.frame || g_frame - v.frame > 3 || ReadU32(sprite) != g_main + kSpriteVtable) return;
    if (ReadFloat(sprite + kSpriteWidth) != 256.0f || ReadFloat(sprite + kSpriteHeight) != 256.0f) return;
    u32 anim = CurrentAnim();
    if (!IsPointer(anim) || ReadFloat(anim + 0x90) != 0.0f || ReadFloat(anim + 0x94) != 0.0f) return;
    v.matched = 1;
    float game_matrix[16], drawn_matrix[16];
    CopyFromGame(game_matrix, sprite + 0x10, 64);
    for (int i = 0; i < 16; i++) drawn_matrix[i] = game_matrix[i];
    u32 renderer = ReadU32(ctx + 4);
    if (IsPointer(renderer)) {
        u32 constants = ReadU32(renderer + 0x18BC);
        if (IsPointer(constants)) CopyFromGame(drawn_matrix, constants, 64);
    }
    if (IsLoadingScreen())
        for (int i = 0; i < 16; i++) drawn_matrix[i] = game_matrix[i];
    float scale = SquareRoot(drawn_matrix[0] * drawn_matrix[0] + drawn_matrix[1] * drawn_matrix[1]);
    if (scale < 0.1f || scale > 10.0f) return;
    SpotFrame& f = g_spot_frames[view];
    f.origin_x = drawn_matrix[12];
    f.origin_y = drawn_matrix[13];
    f.layer = drawn_matrix[14];
    f.scale = scale;
    for (int i = 0; i < v.count; i++) {
        f.spots[i].center_x = drawn_matrix[12] + drawn_matrix[0] * v.spots[i].x + drawn_matrix[4] * v.spots[i].y;
        f.spots[i].center_y = drawn_matrix[13] + drawn_matrix[1] * v.spots[i].x + drawn_matrix[5] * v.spots[i].y;
        f.spots[i].item = v.spots[i].item;
        f.spots[i].used = v.spots[i].used;
    }
    f.count = v.count;
    f.frame = g_frame;
    static int logged[2];
    if (logged[view] != v.count + 1) {
        logged[view] = v.count + 1;
        LogInfo("gather: %s map shows %d spots (of %d in the quest), scale %d/100, picture canvas %d,%d z %d",
                view ? "zoom" : "mini", v.count, g_spot_count, (int)(scale * 100.0f), (int)drawn_matrix[12],
                (int)drawn_matrix[13], (int)drawn_matrix[14]);
    }
}

} // namespace
