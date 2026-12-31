// Decodes the pixel formats an item icon sheet can have, and scales pixels down.
#pragma once

#include "forge_api.h"
#include "game_archive.h"
#include "monster_sheets.h"

namespace {

// One block to 16 pixels. dxt1 = the format in which a block can have transparent pixels.
void DecodeBc1Texels(const u8* b, u32* px, bool dxt1) {
    const u32 c0 = LoadU16(b), c1 = LoadU16(b + 2);
    u32 col[4];
    col[0] = Rgb565(c0, 255);
    col[1] = Rgb565(c1, 255);
    const bool four = c0 > c1 || !dxt1;
    u32 m2 = 0xFF000000u, m3 = four ? 0xFF000000u : 0u;
    for (u32 sh = 0; sh < 24; sh += 8) {
        const u32 a = (col[0] >> sh) & 255, c = (col[1] >> sh) & 255;
        m2 |= (four ? (2 * a + c) / 3 : (a + c) / 2) << sh;
        if (four) m3 |= ((a + 2 * c) / 3) << sh;
    }
    col[2] = m2;
    col[3] = m3;
    const u32 idx = LoadU32(b + 4);
    for (u32 i = 0; i < 16; ++i) px[i] = col[(idx >> (2 * i)) & 3];
}

void DecodeBc3Texels(const u8* b, u32* px) {
    DecodeBc1Texels(b + 8, px, false);
    const u32 a0 = b[0], a1 = b[1];
    u32 al[8];
    al[0] = a0;
    al[1] = a1;
    if (a0 > a1) {
        for (u32 i = 1; i < 7; ++i) al[1 + i] = ((7 - i) * a0 + i * a1) / 7;
    } else {
        for (u32 i = 1; i < 5; ++i) al[1 + i] = ((5 - i) * a0 + i * a1) / 5;
        al[6] = 0;
        al[7] = 255;
    }
    const u32 lo = LoadU32(b + 2), hi = LoadU16(b + 6);
    for (u32 i = 0; i < 16; ++i) {
        const u32 at = 3 * i;
        const u32 v = at < 30 ? lo >> at : at == 30 ? (lo >> 30) | (hi << 2) : hi >> (at - 32);
        px[i] = (px[i] & 0x00FFFFFFu) | (al[v & 7] << 24);
    }
}

// Average of f x f pixels. Transparent ones do not count for the colour.
u32 AverageTexels(const u32* src, u32 stride, u32 f) {
    if (f == 1) return (src[0] >> 24) ? src[0] : 0;
    u32 sa = 0, sr = 0, sg = 0, sb = 0;
    for (u32 j = 0; j < f; ++j)
        for (u32 i = 0; i < f; ++i) {
            const u32 p = src[j * stride + i], a = p >> 24;
            sa += a;
            sr += (p & 255) * a;
            sg += ((p >> 8) & 255) * a;
            sb += ((p >> 16) & 255) * a;
        }
    if (!sa) return 0;
    return ((sa / (f * f)) << 24) | ((sb / sa) << 16) | ((sg / sa) << 8) | (sr / sa);
}

inline u32 Luminance(u32 p) { return ((p & 255) * 77 + ((p >> 8) & 255) * 150 + ((p >> 16) & 255) * 29) >> 8; }

} // namespace
