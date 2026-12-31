// Reads one thing from a GUI layout file (.gui) of the game: which part of a texture an object shows. This gives the
// grid of the item icon sheet, so it is not written down in the mod.
#pragma once

#include "forge_api.h"
#include "inflate.h"
#include "game_archive.h"

namespace {

struct LayoutRect {
    int x0, y0, x1, y1;
};

inline float LoadFloat(const u8* p) {
    union {
        u32 u;
        float f;
    } c;
    c.u = LoadU32(p);
    return c.f;
}

inline int RoundToPixel(float f) { return f >= 0.0f && f < 65536.0f ? (int)(f + 0.5f) : -1; }
// Is the text at this offset of the file's text table equal to text (whole), or does it contain it?
bool LayoutTextMatches(const u8* data, u32 size, u32 offset, const char* text, bool whole) {
    u32 i = LoadU32(data + 4 * 65) + offset;
    for (; i < size; ++i) {
        u32 j = 0;
        while (text[j] && i + j < size && data[i + j] == (u8)text[j]) ++j;
        if (!text[j] && (!whole || (i + j < size && !data[i + j]))) return true;
        if (whole || !data[i]) break;
    }
    return false;
}

// The largest mTextureRect among the Texture objects called nm that show a texture with texSub in its path.
bool FindTextureRect(const u8* d, u32 n, const char* nm, const char* texSub, LayoutRect* out) {
    if (n < 4 * 73 || d[0] != 'G' || d[1] != 'U' || d[2] != 'I') return false;
    const u32 no = LoadU32(d + 4 * 12), oo = LoadU32(d + 4 * 43), io = LoadU32(d + 4 * 45), k128 = LoadU32(d + 4 * 69),
              k32 = LoadU32(d + 4 * 68);
    const u32 tn = LoadU32(d + 4 * 28), to = LoadU32(d + 4 * 58);
    if (no >= 8192 || oo >= n || oo + 36u * no > n || LoadU32(d + 4 * 65) >= n || io >= n || k128 >= n || k32 >= n ||
        tn > 256 || to >= n || to + 64u * tn > n)
        return false;
    bool have = false;
    float bestA = -1.0f;
    for (u32 k = 0; k < no; ++k) {
        const u32 o = oo + 36 * k;
        // 459477923 = the type "Texture object"
        if (LoadU32(d + o + 20) != 459477923u || !LayoutTextMatches(d, n, LoadU32(d + o + 16), nm, true)) continue;
        const u32 initnum = d[o + 4], ii = LoadU32(d + o + 24);
        if (ii > n / 20) continue;
        bool texOk = false, haveRect = false;
        LayoutRect r = {0, 0, 0, 0};
        for (u32 j = 0; j < initnum; ++j) {
            const u32 ir = io + 20 * (ii + j);
            if (ir + 20 > n) continue;
            const u32 typ = d[ir + 4], voff = LoadU32(d + ir + 16);
            if (typ == 4 && LayoutTextMatches(d, n, LoadU32(d + ir + 12), "mTextureRect", true)) {
                const u32 fp = k128 + voff;
                if (voff >= n || fp + 16 > n) continue;
                r.x0 = RoundToPixel(LoadFloat(d + fp));
                r.y0 = RoundToPixel(LoadFloat(d + fp + 4));
                r.x1 = RoundToPixel(LoadFloat(d + fp + 8));
                r.y1 = RoundToPixel(LoadFloat(d + fp + 12));
                haveRect = true;
            } else if (LayoutTextMatches(d, n, LoadU32(d + ir + 12), "Texture", true)) {
                u32 id = 0xFFFFFFFFu;
                if (typ == 17 || typ == 18)
                    id = voff;
                else if (voff < n && k32 + voff + 4 <= n)
                    id = LoadU32(d + k32 + voff);
                for (u32 t = 0; t < tn; ++t)
                    if (LoadU32(d + to + 64 * t) == id) {
                        texOk = LayoutTextMatches(d, n, LoadU32(d + to + 64 * t + 44), texSub, false);
                        break;
                    }
            }
        }
        if (!haveRect || !texOk) continue;
        const float area = (float)(r.x1 - r.x0) * (float)(r.y1 - r.y0);
        if (area > bestA) {
            bestA = area;
            have = true;
            *out = r;
        }
    }
    return have;
}

} // namespace
