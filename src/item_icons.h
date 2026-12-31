// The game's item icons for ImGui, taken from the game's own files, so texture packs and changed items work.
//
// - resident.arc, table\itemData: icon and colour number of every item (records of 44 bytes: id +0, icon +16, colour +17)
// - common_eng.arc, shop_menu: where the icons are on the sheet
// - the sheet itself: the game's texture, or as a fallback resident_eng.arc, decoded here. Sheets of 1, 2 and 4 times the
//   normal size work; at most twice the size is kept.
// - the colours: a table in the game's memory
//
// All of this happens once, in small steps, one per frame. The icons on the sheet are grey and get their colour when
// drawn.
#pragma once

#include <cimgui.h>
#include "forge_api.h"
#include "game_memory.h"
#include "plugin_state.h"
#include "game_textures.h"
#include "monster_sheets.h"
#include "inflate.h"
#include "game_archive.h"
#include "gui_layout_file.h"
#include "texel_blocks.h"

namespace {

constexpr u32 kTexelsPerFrame = 8192; // decoded per frame, at most
constexpr u32 kMaxItems = 6000;       // the game has 2991
// Size of the item icon sheet without texture packs.
constexpr u32 kStockSheetWidth = 512, kStockSheetHeight = 1024;
// Pointer to the game's table of item colours.
constexpr u32 kItemColoursPointer = 0x183F1B4u;
constexpr int kItemColours = 17;
constexpr u16 kNoIcon = 0xFFFF;
u32 g_texel_rows[2048 * 4]; // four rows of pixels
u16 g_item_icon[kMaxItems]; // per item: icon number | colour << 8
u32 g_item_colour[kItemColours];
bool g_item_colours_read;

// The steps, in this order.
enum {
    kOpenItems,
    kReadItems,
    kOpenLayout,
    kReadLayout,
    kOpenSheet,
    kReadSheetHeader,
    kReadBand,
    kDecodeBand,
    kMakeGreyCopy,
    kIconsReady,
    kIconsFailed
};

struct ItemIcons {
    int step;
    u32 frames;
    // The grid of icons, in pixels of the normal sheet.
    u32 grid_y, cell, cols, rows, max_icon, items;
    // The sheet being decoded. A band is one row of its memory blocks: band_bytes long, band_rows pixels high.
    u32 sheet_w, sheet_h, format, block_size, block_bytes, gobs_wide, block_height_log2, texels_offset, band_bytes,
        band_rows;
    u32 scale, shrink, kept_scale; // sheet size / normal size, how much of that is given up, and what is kept
    u32 first_row, end_row;        // the rows of the sheet with icons
    u32 band, row;                 // where decoding is
    u32 kept_w, kept_h;
    u32 opaque, coloured, grey_done; // pixel counts: does the sheet have colours of its own?
    ImTextureData* texture;
    ImTextureData* grey_texture; // only for a sheet with colours: used-up spots need a grey icon
};
ItemIcons g_item_icons;

void FailItemIcons(const char* what, const char* why) {
    CloseArchive();
    g_item_icons.step = kIconsFailed;
    LogWarn("item icons unavailable: %s: %s", what, why);
}

ImTextureData* NewIconTexture(u32 w, u32 h) {
    ImTextureData* t = ImTextureData_ImTextureData();
    if (!t) return 0;
    ImTextureData_Create(t, ImTextureFormat_RGBA32, (int)w, (int)h);
    return ImTextureData_GetPixels(t) ? t : 0;
}

// The game fills the table after the start. Until then every frame tries again.
void ReadItemColours() {
    const u32 p = ReadU32(g_main + kItemColoursPointer);
    if (!IsPointer(p)) return;
    u32 v[kItemColours];
    for (int i = 0; i < kItemColours; ++i) {
        v[i] = ReadU32(p + 4u * (u32)i);
        if ((v[i] >> 24) != 0xFFu) return;
    }
    for (int i = 0; i < kItemColours; ++i) g_item_colour[i] = v[i];
    g_item_colours_read = true;
}

void FinishItemIcons() {
    igRegisterUserTexture(g_item_icons.texture);
    if (g_item_icons.grey_texture) igRegisterUserTexture(g_item_icons.grey_texture);
    g_item_icons.step = kIconsReady;
    LogInfo(
        "item icons ready: %u items, %u cols x %u rows of %u px from y %u, sheet %ux%u fmt %u, kept %ux%u%s, colour "
        "table %s, %u frames",
        g_item_icons.items, g_item_icons.cols, g_item_icons.rows, g_item_icons.cell, g_item_icons.grid_y,
        g_item_icons.sheet_w, g_item_icons.sheet_h, g_item_icons.format, g_item_icons.kept_w, g_item_icons.kept_h,
        g_item_icons.grey_texture ? " + grey copy (coloured sheet)" : "",
        g_item_colours_read ? "ok" : "not readable yet", g_item_icons.frames);
}

// The header of a .tex file. Formats: 7 = RGBA8, 19 and 20 = BC1, 23 = BC3.
bool ReadSheetHeader() {
    const u8* b = g_work;
    if (b[0] != 'T' || b[1] != 'E' || b[2] != 'X' || b[3] != 0 || (LoadU32(b + 4) & 0xFFFF) != 0x80A0) return false;
    const u32 w2 = LoadU32(b + 8), lv = w2 & 63;
    g_item_icons.sheet_w = (w2 >> 6) & 0x1FFF;
    g_item_icons.sheet_h = (w2 >> 19) & 0x1FFF;
    g_item_icons.format = (LoadU32(b + 12) >> 8) & 0xFF;
    if (g_item_icons.format == 7) {
        g_item_icons.block_size = 1;
        g_item_icons.block_bytes = 4;
    } else if (g_item_icons.format == 19 || g_item_icons.format == 20) {
        g_item_icons.block_size = 4;
        g_item_icons.block_bytes = 8;
    } else if (g_item_icons.format == 23) {
        g_item_icons.block_size = 4;
        g_item_icons.block_bytes = 16;
    } else
        return false;
    g_item_icons.scale = g_item_icons.sheet_w / kStockSheetWidth;
    if ((g_item_icons.scale != 1 && g_item_icons.scale != 2 && g_item_icons.scale != 4) ||
        g_item_icons.sheet_w != kStockSheetWidth * g_item_icons.scale ||
        g_item_icons.sheet_h != kStockSheetHeight * g_item_icons.scale)
        return false;
    const u32 wb = g_item_icons.sheet_w / g_item_icons.block_size, hb = g_item_icons.sheet_h / g_item_icons.block_size;
    g_item_icons.gobs_wide = (wb * g_item_icons.block_bytes + 63) >> 6;
    const u32 g = hb >> 3;
    g_item_icons.block_height_log2 = g >= 16 ? 4 : g >= 8 ? 3 : g >= 4 ? 2 : g >= 2 ? 1 : 0;
    g_item_icons.band_bytes = (g_item_icons.gobs_wide << g_item_icons.block_height_log2) * 512u;
    g_item_icons.band_rows = (8u << g_item_icons.block_height_log2) * g_item_icons.block_size;
    g_item_icons.texels_offset = 0x14 + 4 * lv;
    return g_item_icons.band_bytes <= kMaxBandBytes && g_item_icons.texels_offset < 256;
}

// Decodes the next four rows. at = where the current band starts in g_work.
void DecodeRows(u32 at) {
    const u32 ly = (g_item_icons.row - g_item_icons.band * g_item_icons.band_rows) / g_item_icons.block_size;
    u32 blk[16];
    const u8* pay = g_work + at;
    for (u32 r = 0; r < 4; r += g_item_icons.block_size)
        for (u32 bx = 0; bx < g_item_icons.sheet_w / g_item_icons.block_size; ++bx) {
            const u8* p = pay + TegraBlockOffset(bx * g_item_icons.block_bytes, ly + r / g_item_icons.block_size,
                                                 g_item_icons.gobs_wide, g_item_icons.block_height_log2);
            if (g_item_icons.format == 7) {
                g_texel_rows[r * g_item_icons.sheet_w + bx] = LoadU32(p);
                continue;
            }
            if (g_item_icons.format == 23)
                DecodeBc3Texels(p, blk);
            else
                DecodeBc1Texels(p, blk, true);
            for (u32 i = 0; i < 16; ++i) g_texel_rows[(i >> 2) * g_item_icons.sheet_w + bx * 4 + (i & 3)] = blk[i];
        }
    u32* out = (u32*)ImTextureData_GetPixels(g_item_icons.texture) +
               ((g_item_icons.row - g_item_icons.first_row) / g_item_icons.shrink) * g_item_icons.kept_w;
    for (u32 y = 0; y < 4; y += g_item_icons.shrink, out += g_item_icons.kept_w)
        for (u32 x = 0; x < g_item_icons.kept_w; ++x) {
            const u32 p = AverageTexels(g_texel_rows + y * g_item_icons.sheet_w + x * g_item_icons.shrink,
                                        g_item_icons.sheet_w, g_item_icons.shrink);
            out[x] = p;
            if ((p >> 24) > 64) {
                const u32 cr = p & 255, cg = (p >> 8) & 255, cb = (p >> 16) & 255;
                u32 hi = cr > cg ? cr : cg, lo = cr < cg ? cr : cg;
                if (cb > hi) hi = cb;
                if (cb < lo) lo = cb;
                ++g_item_icons.opaque;
                if (hi - lo > 48) ++g_item_icons.coloured;
            }
        }
    g_item_icons.row += 4;
}

// Drawing thread, once per frame.
void LoadItemIcons() {
    if (!g_item_colours_read) ReadItemColours();
    // The player switched the game's texture off: make our own copy.
    if (g_item_icons.step == kIconsReady && !g_item_icons.texture && !IsReady(g_item_sheet)) g_item_icons = ItemIcons{};
    if (g_item_icons.step >= kIconsReady) return;
    ++g_item_icons.frames;
    switch (g_item_icons.step) {
    case kOpenItems: {
        const char* e = OpenArchiveMember("nativeNX/loc/arc/resident.arc", "table\\itemData");
        if (e) {
            FailItemIcons("table\\itemData", e);
            return;
        }
        if (g_stream.total < 8 || g_stream.total > kMaxBandBytes) {
            FailItemIcons("table\\itemData", "unexpected size");
            return;
        }
        g_item_icons.step = kReadItems;
        return;
    }
    case kReadItems: {
        const int r = ReadUntil(g_stream.total, kInflateBytesPerFrame);
        if (r == 0) return;
        if (r < 0) {
            FailItemIcons("table\\itemData", "read / inflate failed");
            return;
        }
        const u32 c = LoadU32(g_work + 4);
        if (c > kMaxBandBytes / 44 || g_stream.total != 8u + c * 44u) {
            FailItemIcons("table\\itemData", "size is not 8 + count * 44");
            return;
        }
        for (u32 i = 0; i < kMaxItems; ++i) g_item_icon[i] = kNoIcon;
        u32 dropped = 0;
        for (u32 i = 0; i < c; ++i) {
            const u8* rec = g_work + 8 + 44 * i;
            const u32 id = LoadU32(rec);
            if (id >= kMaxItems) {
                ++dropped;
                continue;
            }
            g_item_icon[id] = (u16)(rec[16] | (rec[17] << 8));
            if (rec[16] > g_item_icons.max_icon) g_item_icons.max_icon = rec[16];
            ++g_item_icons.items;
        }
        if (dropped) LogWarn("item icons: %u item records have ids >= %u and get no icon", dropped, kMaxItems);
        CloseArchive();
        g_item_icons.step = kOpenLayout;
        return;
    }
    case kOpenLayout: {
        const char* e =
            OpenArchiveMember("nativeNX/eng/arc/village/common_eng.arc", "eng\\GUI\\04_lobby\\shop\\shop_menu");
        if (e) {
            FailItemIcons("shop_menu layout", e);
            return;
        }
        if (g_stream.total > kMaxBandBytes) {
            FailItemIcons("shop_menu layout", "too big");
            return;
        }
        g_item_icons.step = kReadLayout;
        return;
    }
    case kReadLayout: {
        const int r = ReadUntil(g_stream.total, kInflateBytesPerFrame);
        if (r == 0) return;
        if (r < 0) {
            FailItemIcons("shop_menu layout", "read / inflate failed");
            return;
        }
        LayoutRect t;
        if (!FindTextureRect(g_work, g_stream.total, "Tex_icon", "cmn_icon", &t)) {
            FailItemIcons("shop_menu layout", "Tex_icon not found");
            return;
        }
        const int cell = t.x1 - t.x0;
        if (t.x0 != 0 || t.y0 < 0 || cell < 16 || cell > 128 || t.y1 - t.y0 != cell ||
            (u32)(t.y0 + cell) > kStockSheetHeight) {
            FailItemIcons("shop_menu layout", "Tex_icon grid unusable");
            return;
        }
        g_item_icons.grid_y = (u32)t.y0;
        g_item_icons.cell = (u32)cell;
        g_item_icons.cols = kStockSheetWidth / g_item_icons.cell;
        g_item_icons.rows = g_item_icons.max_icon / g_item_icons.cols + 1;
        if (g_item_icons.rows > (kStockSheetHeight - g_item_icons.grid_y) / g_item_icons.cell)
            g_item_icons.rows = (kStockSheetHeight - g_item_icons.grid_y) / g_item_icons.cell;
        CloseArchive();
        g_item_icons.step = kOpenSheet;
        return;
    }
    case kOpenSheet: {
        if (IsPending(g_item_sheet)) return;
        // With the game's own texture only the grid is needed.
        if (IsReady(g_item_sheet)) {
            g_item_icons.step = kIconsReady;
            LogInfo("item icons ready (game texture): %u items, %u cols x %u rows of %u px from y %u, %u frames",
                    g_item_icons.items, g_item_icons.cols, g_item_icons.rows, g_item_icons.cell, g_item_icons.grid_y,
                    g_item_icons.frames);
            return;
        }
        const char* e =
            OpenArchiveMember("nativeNX/eng/arc/resident_eng.arc", "eng\\GUI\\99_texture\\HD_cmn_icon_GSM_NOMIP");
        if (e) {
            FailItemIcons("icon sheet", e);
            return;
        }
        g_item_icons.step = kReadSheetHeader;
        return;
    }
    case kReadSheetHeader: {
        const int r = ReadUntil(256, kInflateBytesPerFrame);
        if (r == 0) return;
        if (r < 0 || g_stream.total < 256) {
            FailItemIcons("icon sheet", "read / inflate failed");
            return;
        }
        if (!ReadSheetHeader()) {
            FailItemIcons("icon sheet", "unsupported texture (need RGBA8 / BC1 / BC3 TEX, 512x1024 times 1, 2 or 4)");
            return;
        }
        g_item_icons.shrink = g_item_icons.scale <= 2 ? 1 : g_item_icons.scale / 2;
        g_item_icons.kept_scale = g_item_icons.scale / g_item_icons.shrink;
        g_item_icons.first_row = (g_item_icons.grid_y * g_item_icons.scale) & ~3u;
        g_item_icons.end_row =
            ((g_item_icons.grid_y + g_item_icons.rows * g_item_icons.cell) * g_item_icons.scale + 3u) & ~3u;
        if (g_item_icons.end_row > g_item_icons.sheet_h) g_item_icons.end_row = g_item_icons.sheet_h;
        g_item_icons.kept_w = g_item_icons.sheet_w / g_item_icons.shrink;
        g_item_icons.kept_h = (g_item_icons.end_row - g_item_icons.first_row) / g_item_icons.shrink;
        g_item_icons.texture = NewIconTexture(g_item_icons.kept_w, g_item_icons.kept_h);
        if (!g_item_icons.texture) {
            FailItemIcons("icon sheet", "ImTextureData could not be created");
            return;
        }
        g_item_icons.band = 0;
        g_item_icons.row = g_item_icons.first_row;
        g_item_icons.step = kReadBand;
        return;
    }
    case kReadBand: {
        const u32 end = g_item_icons.texels_offset + (g_item_icons.band + 1) * g_item_icons.band_bytes;
        if (end > g_stream.total) {
            FailItemIcons("icon sheet", "texture data too short");
            return;
        }
        const int r = ReadUntil(end - g_stream.base, kInflateBytesPerFrame);
        if (r == 0) return;
        if (r < 0) {
            FailItemIcons("icon sheet", "read / inflate failed");
            return;
        }
        // Above the icons: skip it.
        if ((g_item_icons.band + 1) * g_item_icons.band_rows <= g_item_icons.row) {
            ++g_item_icons.band;
            DropBefore(g_item_icons.texels_offset + g_item_icons.band * g_item_icons.band_bytes);
            return;
        }
        g_item_icons.step = kDecodeBand;
        return;
    }
    case kDecodeBand: {
        const u32 at = g_item_icons.texels_offset + g_item_icons.band * g_item_icons.band_bytes - g_stream.base;
        const u32 bandEnd = (g_item_icons.band + 1) * g_item_icons.band_rows;
        for (u32 used = 0;
             used < kTexelsPerFrame && g_item_icons.row < g_item_icons.end_row && g_item_icons.row < bandEnd;
             used += 4 * g_item_icons.sheet_w)
            DecodeRows(at);
        if (g_item_icons.row >= g_item_icons.end_row) {
            CloseArchive();
            if (g_item_icons.coloured > g_item_icons.opaque / 50) {
                g_item_icons.grey_texture = NewIconTexture(g_item_icons.kept_w, g_item_icons.kept_h);
                if (!g_item_icons.grey_texture)
                    LogWarn("item icons: no grey copy (ImTextureData): greyed icons keep the sheet's own colours");
                else {
                    g_item_icons.grey_done = 0;
                    g_item_icons.step = kMakeGreyCopy;
                    return;
                }
            }
            FinishItemIcons();
            return;
        }
        if (g_item_icons.row >= bandEnd) {
            ++g_item_icons.band;
            DropBefore(g_item_icons.texels_offset + g_item_icons.band * g_item_icons.band_bytes);
            g_item_icons.step = kReadBand;
        }
        return;
    }
    default: {
        const u32* src = (const u32*)ImTextureData_GetPixels(g_item_icons.texture);
        u32* dst = (u32*)ImTextureData_GetPixels(g_item_icons.grey_texture);
        const u32 n = g_item_icons.kept_w * g_item_icons.kept_h;
        for (u32 used = 0; used < 2 * kTexelsPerFrame && g_item_icons.grey_done < n; ++used, ++g_item_icons.grey_done)
            dst[g_item_icons.grey_done] =
                (src[g_item_icons.grey_done] & 0xFF000000u) | Luminance(src[g_item_icons.grey_done]) * 0x010101u;
        if (g_item_icons.grey_done >= n) FinishItemIcons();
        return;
    }
    }
}

ImVec2_c Vec2(float x, float y) {
    ImVec2_c v;
    v.x = x;
    v.y = y;
    return v;
}

// False = not ready yet, or an unknown item. grey = a used-up spot.
bool DrawItemIcon(ImDrawList* dl, u32 itemId, float x0, float y0, float x1, float y1, bool grey) {
    if (g_item_icons.step != kIconsReady || !dl || itemId >= kMaxItems || g_item_icon[itemId] == kNoIcon) return false;
    const u32 icon = g_item_icon[itemId] & 255u, col = g_item_icon[itemId] >> 8;
    if (icon >= g_item_icons.cols * g_item_icons.rows) return false;
    u32 tint = g_item_colours_read && col < (u32)kItemColours ? g_item_colour[col] : 0xFFFFFFFFu;
    if (grey) tint = 0xD8000000u | (40u + Luminance(tint) * 3u / 8u) * 0x010101u;
    ImTextureRef_c r;
    // One pixel is left out all around, so that the neighbours do not shine through.
    if (const u64 gid = TextureId(g_item_sheet)) {
        const float ux = (float)((icon % g_item_icons.cols) * g_item_icons.cell + 1),
                    uy = (float)(g_item_icons.grid_y + (icon / g_item_icons.cols) * g_item_icons.cell + 1),
                    us = (float)(g_item_icons.cell - 2);
        r._TexData = 0;
        r._TexID = gid;
        LogTextureSource(2, true);
        ImDrawList_AddImage(dl, r, Vec2(x0, y0), Vec2(x1, y1),
                            Vec2(ux / (float)kStockSheetWidth, uy / (float)kStockSheetHeight),
                            Vec2((ux + us) / (float)kStockSheetWidth, (uy + us) / (float)kStockSheetHeight), tint);
        return true;
    }
    if (!g_item_icons.texture) return false;
    const u32 c = g_item_icons.cell * g_item_icons.kept_scale;
    const float sx = (float)((icon % g_item_icons.cols) * c + g_item_icons.kept_scale);
    const float sy = (float)((g_item_icons.grid_y * g_item_icons.scale - g_item_icons.first_row) / g_item_icons.shrink +
                             (icon / g_item_icons.cols) * c + g_item_icons.kept_scale);
    const float s = (float)(c - 2 * g_item_icons.kept_scale), W = (float)g_item_icons.kept_w,
                H = (float)g_item_icons.kept_h;
    r._TexData = grey && g_item_icons.grey_texture ? g_item_icons.grey_texture : g_item_icons.texture;
    r._TexID = 0;
    LogTextureSource(2, false);
    ImDrawList_AddImage(dl, r, Vec2(x0, y0), Vec2(x1, y1), Vec2(sx / W, sy / H), Vec2((sx + s) / W, (sy + s) / H),
                        tint);
    return true;
}

} // namespace
