// Which icon tile belongs to which monster. The game's own monsters and Definitive Edition's are listed here; the
// player can add to or change the list with mapassist_icons.ini in the save data.
#pragma once

#include "forge_api.h"
#include "options.h"
#include "text.h"
#include "save_files.h"
#include "game_textures.h"

namespace {

// variant 255 = any variant without an entry of its own.
struct IconTile {
    int species, variant, tile;
};

// The centre of a sprite of size w x h in its own coordinates. It depends on the sprite's alignment (+0xA0) and on
// whether it is drawn upside down (+0x56, bit 0x40).
void SpriteCentre(u32 sprite, float w, float h, float* cx, float* cy) {
    u32 alignment = ReadU32(sprite + 0xA0);
    float signed_h = (ReadU8(sprite + 0x56) & 0x40) ? -h : h;
    float x0 = (alignment & 3) == 1 ? -w * 0.5f : (alignment & 3) == 2 ? -w : 0.0f;
    float y0 = (alignment & 0xC) == 4 ? -signed_h * 0.5f : (alignment & 0xC) == 8 ? -signed_h : 0.0f;
    *cx = x0 + w * 0.5f;
    *cy = y0 + signed_h * 0.5f;
}

const IconTile kStockTiles[] = {
    {1, 255, 0},    {1, 2, 1},      {1, 4, 2},     {2, 255, 3},    {2, 2, 4},     {2, 4, 5},      {3, 255, 6},
    {4, 255, 119},  {5, 255, 120},  {7, 255, 121}, {7, 4, 132},    {8, 255, 7},   {9, 255, 8},    {10, 255, 9},
    {11, 255, 10},  {12, 255, 122}, {13, 255, 41}, {13, 1, 41},    {13, 2, 41},   {14, 255, 11},  {15, 255, 12},
    {16, 255, 13},  {17, 255, 14},  {18, 255, 15}, {18, 4, 16},    {19, 255, 17}, {19, 1, 18},    {20, 255, 19},
    {20, 4, 136},   {21, 255, 123}, {22, 255, 20}, {23, 255, 21},  {23, 5, 22},   {24, 255, 23},  {25, 255, 24},
    {27, 255, 25},  {30, 255, 26},  {32, 255, 27}, {32, 4, 28},    {33, 255, 29}, {34, 255, 124}, {36, 255, 30},
    {37, 255, 31},  {37, 4, 32},    {38, 255, 33}, {42, 255, 125}, {43, 255, 34}, {43, 5, 35},    {44, 255, 126},
    {45, 255, 36},  {45, 4, 37},    {46, 255, 38}, {47, 255, 39},  {49, 255, 40}, {50, 255, 41},  {55, 255, 42},
    {56, 255, 43},  {57, 255, 44},  {57, 4, 45},   {58, 255, 46},  {60, 255, 47}, {60, 4, 48},    {61, 255, 49},
    {61, 4, 50},    {62, 255, 51},  {63, 255, 52}, {63, 5, 127},   {65, 255, 53}, {66, 255, 54},  {66, 4, 55},
    {67, 255, 56},  {68, 255, 57},  {69, 255, 58}, {70, 255, 128}, {71, 255, 59}, {71, 5, 129},   {72, 255, 60},
    {76, 255, 61},  {77, 255, 62},  {79, 255, 63}, {79, 4, 137},   {80, 255, 64}, {80, 4, 65},    {81, 255, 66},
    {81, 4, 133},   {82, 255, 67},  {82, 4, 135},  {83, 255, 68},  {83, 4, 134},  {84, 255, 69},  {85, 255, 70},
    {86, 255, 140}, {87, 255, 138}, {88, 255, 139}};
constexpr int kStockTileCount = (int)(sizeof(kStockTiles) / sizeof(kStockTiles[0]));
IconTile g_tile_overrides[160];
int g_tile_override_count = 0;

int FindTile(const IconTile* tiles, int n, int species, int variant) {
    for (int i = 0; i < n; ++i)
        if (tiles[i].species == species && tiles[i].variant == variant) return tiles[i].tile;
    return -1;
}

// The monsters Definitive Edition adds, with the tile on its sheet. The list was sent in by a user. 91 is the tail of
// the Dalamadurs, which have a second marker.
const IconTile kDefinitiveTiles[] = {
    {1, 1, 18}, {2, 1, 19},  {3, 1, 16},  {5, 1, 8},   {7, 1, 9},   {7, 2, 14},  {7, 5, 28},  {8, 1, 15},
    {9, 1, 17}, {11, 1, 27}, {13, 6, 0},  {19, 1, 26}, {21, 1, 21}, {24, 1, 24}, {32, 1, 29}, {32, 2, 30},
    {57, 1, 7}, {65, 1, 25}, {66, 1, 22}, {67, 1, 2},  {68, 1, 10}, {69, 1, 13}, {70, 1, 11}, {76, 1, 12},
    {89, 0, 1}, {90, 0, 3},  {90, 1, 4},  {91, 0, 5},  {91, 1, 6},  {92, 0, 23}, {93, 0, 31},
};

// -1 = this monster has no icon.
int TileOf(int species, int variant) {
    int tile = FindTile(g_tile_overrides, g_tile_override_count, species, variant);
    if (tile < 0 && HasDefinitiveEdition()) {
        const int cell =
            FindTile(kDefinitiveTiles, (int)(sizeof(kDefinitiveTiles) / sizeof(kDefinitiveTiles[0])), species, variant);
        if (cell >= 0) tile = kDefinitiveTile + cell;
    }
    if (tile < 0) tile = FindTile(kStockTiles, kStockTileCount, species, variant);
    if (tile < 0) tile = FindTile(g_tile_overrides, g_tile_override_count, species, 255);
    if (tile < 0) tile = FindTile(kStockTiles, kStockTileCount, species, 255);
    return tile;
}

// mapassist_icons.ini has lines like "85 = 70" (monster 85) or "1_02 = 1" (monster 1, variant 2).
void LoadTileOverrides() {
    if (ReadSaveFile("mapassist_icons.ini") != 1) return;
    const char* p = g_file_text;
    while (*p) {
        const char* line = p;
        while (*p && *p != '\n') ++p;
        const char* end = p;
        if (*p) ++p;
        if (line == end || *line == ';' || *line == '[' || *line == '#') continue;
        int species = 0, variant = 255, tile = 0, digits = 0;
        const char* q = line;
        while (q < end && *q >= '0' && *q <= '9') species = species * 10 + (*q++ - '0'), ++digits;
        if (!digits) continue;
        if (q < end && *q == '_') {
            ++q;
            variant = 0;
            while (q < end && *q >= '0' && *q <= '9') variant = variant * 10 + (*q++ - '0');
        }
        while (q < end && (*q == ' ' || *q == '\t')) ++q;
        if (q >= end || *q != '=') continue;
        ++q;
        while (q < end && *q == ' ') ++q;
        digits = 0;
        while (q < end && *q >= '0' && *q <= '9') tile = tile * 10 + (*q++ - '0'), ++digits;
        if (!digits) continue;
        int i = 0;
        for (; i < g_tile_override_count; ++i)
            if (g_tile_overrides[i].species == species && g_tile_overrides[i].variant == variant) break;
        if (i == g_tile_override_count) {
            if (g_tile_override_count >= 160) continue;
            ++g_tile_override_count;
        }
        g_tile_overrides[i].species = species;
        g_tile_overrides[i].variant = variant;
        g_tile_overrides[i].tile = tile;
    }
    LogInfo("icon overrides: %d entries", g_tile_override_count);
}

} // namespace
