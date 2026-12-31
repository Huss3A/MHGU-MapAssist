// The game's sheets of monster icons: 512 pixels wide, tiles of 72 x 72, seven in a row. Sheet 0 (micon00) is 1024
// high, sheet 1 (micon01) 512, and sheet 2 is Definitive Edition's.
//
// Normally ImGui draws the game's own texture (game_textures.h). This file also has the fallback for sheets 0 and 1:
// it finds the sheet in memory through the HUD's target icon and decodes it into an ImGui texture. The pixels are BC3
// (DXT5) compressed and stored in the Switch GPU's block-linear order: "GOBs" of 64 bytes x 8 rows, stacked into
// blocks.
#pragma once

#include <cimgui.h>
#include "forge_api.h"
#include "game_memory.h"
#include "save_files.h"
#include "game_textures.h"

namespace {

constexpr int kSheetWidth = 512, kTileSize = 72, kTilesPerRow = 7;
inline int SheetHeight(int sheet) { return sheet ? 512 : 1024; }

struct DecodedSheet {
    ImTextureData* texture; // made once and kept until the game closes
    u32 source;             // the pixels it was decoded from; the HUD gets new ones every quest
    u32 sum;                // checksum, for the log
    bool ready;
};
DecodedSheet g_decoded_sheets[2];

// Where the byte byte_x of block row y is in a block-linear image. Based on gob_offset in MHGURecomp's tegra.c (MIT
// License, LICENSE-MHGURecomp-MIT.txt).
inline u32 TegraBlockOffset(u32 byte_x, u32 y, u32 width_gobs, u32 bh_log2) {
    u32 gob_x = byte_x >> 6, gob_y = y >> 3;
    u32 block_y = gob_y >> bh_log2, gob_in_block_y = gob_y & ((1u << bh_log2) - 1);
    u32 block_size = 512u << bh_log2;
    u32 off = block_y * width_gobs * block_size + gob_x * block_size + gob_in_block_y * 512;
    u32 xi = byte_x & 63, yi = y & 7;
    return off + (((xi >> 5) << 8) | ((yi >> 1) << 6) | (((xi >> 4) & 1) << 5) | ((yi & 1) << 4) | (xi & 0x0F));
}

// 16-bit colour to RGBA8, red in the low byte.
inline u32 Rgb565(u32 c, u32 a) {
    u32 r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    r = (r << 3) | (r >> 2);
    g = (g << 2) | (g >> 4);
    b = (b << 3) | (b >> 2);
    return r | (g << 8) | (b << 16) | (a << 24);
}

// One block of 16 bytes to 4 x 4 pixels. pitch = pixels from one row to the next.
void DecodeBc3Block(const u8* p, u32* dst, u32 pitch) {
    u32 a0 = p[0], a1 = p[1], al[8];
    al[0] = a0;
    al[1] = a1;
    if (a0 > a1)
        for (u32 i = 1; i < 7; ++i) al[1 + i] = ((7 - i) * a0 + i * a1) / 7;
    else {
        for (u32 i = 1; i < 5; ++i) al[1 + i] = ((5 - i) * a0 + i * a1) / 5;
        al[6] = 0;
        al[7] = 255;
    }
    u64 ab = 0;
    for (int i = 5; i >= 0; --i) ab = (ab << 8) | p[2 + i];
    u32 c0 = p[8] | (p[9] << 8), c1 = p[10] | (p[11] << 8);
    u32 r0 = (c0 >> 11) & 31, g0 = (c0 >> 5) & 63, b0 = c0 & 31, r1 = (c1 >> 11) & 31, g1 = (c1 >> 5) & 63,
        b1 = c1 & 31;
    u32 col[4];
    col[0] = Rgb565(c0, 0);
    col[1] = Rgb565(c1, 0);
    u32 r2 = (2 * r0 + r1) / 3, g2 = (2 * g0 + g1) / 3, b2 = (2 * b0 + b1) / 3;
    u32 r3 = (r0 + 2 * r1) / 3, g3 = (g0 + 2 * g1) / 3, b3 = (b0 + 2 * b1) / 3;
    col[2] = Rgb565((r2 << 11) | (g2 << 5) | b2, 0);
    col[3] = Rgb565((r3 << 11) | (g3 << 5) | b3, 0);
    u32 ci = p[12] | (p[13] << 8) | (p[14] << 16) | ((u32)p[15] << 24);
    for (u32 y = 0; y < 4; ++y)
        for (u32 x = 0; x < 4; ++x) {
            u32 k = y * 4 + x;
            dst[y * pitch + x] = col[(ci >> (2 * k)) & 3] | (al[(u32)(ab >> (3 * k)) & 7] << 24);
        }
}

// The whole image, w x h pixels.
void DecodeSheet(const u8* src, u32 w, u32 h, u32* out) {
    u32 blocks_w = w / 4, blocks_h = h / 4;
    u32 gobs = (blocks_h + 7) / 8, block_height_log2 = 0;
    while ((1u << block_height_log2) < gobs && block_height_log2 < 4) ++block_height_log2;
    u32 width_gobs = (blocks_w * 16 + 63) / 64;
    for (u32 block_y = 0; block_y < blocks_h; ++block_y)
        for (u32 block_x = 0; block_x < blocks_w; ++block_x)
            DecodeBc3Block(src + TegraBlockOffset(block_x * 16, block_y, width_gobs, block_height_log2),
                           out + (block_y * 4) * w + block_x * 4, w);
}

// One pixel (tx, ty) of a block. Much cheaper than the whole block when a large sheet is scaled down.
inline u32 DecodeBc3Texel(const u8* p, u32 tx, u32 ty) {
    u32 k = ty * 4 + tx;
    u32 a0 = p[0], a1 = p[1];
    u64 ab = 0;
    for (int i = 5; i >= 0; --i) ab = (ab << 8) | p[2 + i];
    u32 ai = (u32)(ab >> (3 * k)) & 7, a;
    if (ai == 0)
        a = a0;
    else if (ai == 1)
        a = a1;
    else if (a0 > a1)
        a = ((8 - ai) * a0 + (ai - 1) * a1) / 7;
    else
        a = ai == 6 ? 0 : ai == 7 ? 255 : ((6 - ai) * a0 + (ai - 1) * a1) / 5;
    u32 c0 = p[8] | (p[9] << 8), c1 = p[10] | (p[11] << 8);
    u32 ci = p[12] | (p[13] << 8) | (p[14] << 16) | ((u32)p[15] << 24), s = (ci >> (2 * k)) & 3;
    if (s == 0) return Rgb565(c0, a);
    if (s == 1) return Rgb565(c1, a);
    u32 r0 = (c0 >> 11) & 31, g0 = (c0 >> 5) & 63, b0 = c0 & 31, r1 = (c1 >> 11) & 31, g1 = (c1 >> 5) & 63,
        b1 = c1 & 31, r, g, b;
    if (s == 2) {
        r = (2 * r0 + r1) / 3;
        g = (2 * g0 + g1) / 3;
        b = (2 * b0 + b1) / 3;
    } else {
        r = (r0 + 2 * r1) / 3;
        g = (g0 + 2 * g1) / 3;
        b = (b0 + 2 * b1) / 3;
    }
    return Rgb565((r << 11) | (g << 5) | b, a);
}

// A texture pack's sheet, scale times too large: take the pixel in the middle of each square. At the size of a map
// icon nothing visible is lost.
void DecodeSheetReduced(const u8* src, u32 w, u32 h, u32 scale, u32* out) {
    u32 blocks_w = w / 4, blocks_h = h / 4;
    u32 gobs = (blocks_h + 7) / 8, block_height_log2 = 0;
    while ((1u << block_height_log2) < gobs && block_height_log2 < 4) ++block_height_log2;
    u32 width_gobs = (blocks_w * 16 + 63) / 64;
    u32 out_w = w / scale, out_h = h / scale;
    for (u32 y = 0; y < out_h; ++y) {
        u32 sy = y * scale + scale / 2, block_y = sy >> 2, ty = sy & 3;
        for (u32 x = 0; x < out_w; ++x) {
            u32 sx = x * scale + scale / 2, block_x = sx >> 2;
            out[y * out_w + x] = DecodeBc3Texel(
                src + TegraBlockOffset(block_x * 16, block_y, width_gobs, block_height_log2), sx & 3, ty);
        }
    }
}

const GameTexture& SheetTexture(int sheet) { return sheet == 2 ? g_definitive_sheet : g_monster_sheets[sheet == 1]; }
bool UsesGameTexture(int sheet) { return sheet >= 0 && sheet <= 2 && IsReady(SheetTexture(sheet)); }
bool IsSheetReady(int sheet) {
    return UsesGameTexture(sheet) || (sheet >= 0 && sheet < 2 && g_decoded_sheets[sheet].ready);
}

const u32* SheetPixels(int sheet) {
    return sheet >= 0 && sheet < 2 && g_decoded_sheets[sheet].ready
               ? (const u32*)ImTextureData_GetPixels(g_decoded_sheets[sheet].texture)
               : 0;
}

// What ImGui needs to draw from a sheet.
ImTextureRef_c SheetTextureRef(int sheet) {
    ImTextureRef_c r;
    const u64 id = sheet >= 0 && sheet <= 2 ? TextureId(SheetTexture(sheet)) : 0;
    const bool gpu = id != 0;
    r._TexData = !gpu && sheet < 2 && IsSheetReady(sheet) ? g_decoded_sheets[sheet].texture : 0;
    r._TexID = id;
    if (sheet >= 0 && sheet <= 2 && (gpu || r._TexData)) LogTextureSource(sheet == 2 ? 3 : sheet, gpu);
    return r;
}

// Texture coordinates of a tile: left, top, right, bottom.
void TileUv(int sheet, int tile, float* uv) {
    int column = tile % kTilesPerRow, row = tile / kTilesPerRow;
    uv[0] = (float)(column * kTileSize) / kSheetWidth;
    uv[1] = (float)(row * kTileSize) / (float)SheetHeight(sheet);
    uv[2] = (float)(column * kTileSize + kTileSize) / kSheetWidth;
    uv[3] = (float)(row * kTileSize + kTileSize) / (float)SheetHeight(sheet);
}

// The fallback. entry = the texture entry of the HUD's target icon sprite.
bool DecodeMonsterSheet(u32 entry, int sheet) {
    if (sheet < 0 || sheet > 1 || !IsPointer(entry)) return false;
    u32 resource = ReadU32(entry + 0x28);
    if (!IsPointer(resource)) return false;
    u32 wrapper = ReadU32(resource + 0xD0);
    if (!IsPointer(wrapper)) return false;
    u32 info = wrapper + 0x1C0;
    u32 pixels = ReadU32(info + 4), size = ReadU32(info + 0x10), w = ReadU32(info + 0x28), h = ReadU32(info + 0x2C),
        format = ReadU32(wrapper + 0x30);
    DecodedSheet& s = g_decoded_sheets[sheet];
    if (s.ready && s.source == pixels) return true;
    u32 scale = w / (u32)kSheetWidth;
    // 0x44 = BC3. If anything is unexpected, the game's own markers stay as they are.
    if (format != 0x44 || scale < 1 || scale > 8 || w != (u32)kSheetWidth * scale ||
        h != (u32)SheetHeight(sheet) * scale || size < w * h || !IsPointer(pixels) || !CanAccess(pixels, w * h, 1)) {
        static u32 once[2];
        if (once[sheet] != pixels) {
            once[sheet] = pixels;
            LogWarn("atlas %d: unusable source (pix %08x size %x %ux%u fmt %x): the game's own markers stay visible",
                    sheet, pixels, size, w, h, format);
        }
        return false;
    }
    bool fresh = !s.texture;
    if (fresh) {
        s.texture = ImTextureData_ImTextureData();
        if (!s.texture) {
            LogWarn("atlas %d: ImTextureData_ImTextureData returned 0", sheet);
            return false;
        }
        ImTextureData_Create(s.texture, ImTextureFormat_RGBA32, kSheetWidth, SheetHeight(sheet));
    }
    u32* out = (u32*)ImTextureData_GetPixels(s.texture);
    if (!out) {
        LogWarn("atlas %d: no pixel buffer", sheet);
        return false;
    }
    if (scale == 1)
        DecodeSheet((const u8*)(unsigned long)pixels, w, h, out);
    else
        DecodeSheetReduced((const u8*)(unsigned long)pixels, w, h, scale, out);
    u32 sum = 2166136261u;
    for (u32 i = 0; i < (u32)(kSheetWidth * SheetHeight(sheet)); ++i) sum = (sum ^ out[i]) * 16777619u;
    if (fresh) {
        igRegisterUserTexture(s.texture);
    } else {
        // Same texture, new pixels: have all of it sent to the GPU again.
        s.texture->UpdateRect.x = 0;
        s.texture->UpdateRect.y = 0;
        s.texture->UpdateRect.w = (unsigned short)kSheetWidth;
        s.texture->UpdateRect.h = (unsigned short)SheetHeight(sheet);
        ImTextureData_SetStatus(s.texture, ImTextureStatus_WantUpdates);
    }
    s.source = pixels;
    s.sum = sum;
    s.ready = true;
    LogInfo("atlas %d built from %08x: %ux%u fmt 0x%x (BC3) %u bytes -> RGBA8 (HD scale x%u), checksum %08x%s", sheet,
            pixels, w, h, format, size, scale, sum, fresh ? "" : " (rebuilt)");
    return true;
}

// Drawing thread, every frame. True = the sheet can be drawn.
bool PrepareMonsterSheet(u32 tex, int sheet) {
    if (sheet < 0 || sheet > 1) return false;
    if (UsesGameTexture(sheet)) return true;
    if (IsPending(g_monster_sheets[sheet])) return false;
    return DecodeMonsterSheet(tex, sheet);
}

// For the Developer section of the menu: writes a decoded sheet to the save data as a TGA picture.
bool DumpSheet(int sheet, const char* file) {
    const u32* px = SheetPixels(sheet);
    if (!px) return false;
    u8 hd[18] = {0};
    hd[2] = 2;
    hd[12] = kSheetWidth & 255;
    hd[13] = kSheetWidth >> 8;
    hd[14] = (u8)(SheetHeight(sheet) & 255);
    hd[15] = (u8)(SheetHeight(sheet) >> 8);
    hd[16] = 32;
    hd[17] = 0x28;
    static u8 chunk[16384];
    char path[96];
    if (!MountSavePath(path, sizeof path, file)) return false;
    nn::fs::DeleteFile(path);
    nn::fs::FileHandle h;
    u32 total = 18 + kSheetWidth * SheetHeight(sheet) * 4;
    bool ok = nn::fs::CreateFile(path, (s64)total) == 0 && nn::fs::OpenFile(&h, path, 2) == 0;
    if (ok) {
        nn::fs::WriteOption wo;
        wo.flags = 1;
        ok = nn::fs::WriteFile(h, 0, hd, 18, wo) == 0;
        u32 off = 18, n = kSheetWidth * SheetHeight(sheet);
        for (u32 i = 0; ok && i < n;) {
            u32 m = 0;
            for (; m < 4096 && i < n; ++m, ++i) {
                u32 p = px[i];
                chunk[m * 4 + 0] = (u8)(p >> 16);
                chunk[m * 4 + 1] = (u8)(p >> 8);
                chunk[m * 4 + 2] = (u8)p;
                chunk[m * 4 + 3] = (u8)(p >> 24);
            }
            ok = nn::fs::WriteFile(h, (s64)off, chunk, m * 4, wo) == 0;
            off += m * 4;
        }
        nn::fs::CloseFile(h);
        nn::fs::CommitSaveData(forge_fs_getSaveDataMountPoint());
    }
    forge_fs_unmountSaveData();
    forge_log(ok ? 1 : 2, "[MapAssist] atlas %d dump -> %s: %s", sheet, file, ok ? "ok" : "FAILED");
    return ok;
}

} // namespace
