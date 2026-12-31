// Unpacks a file of one of the game's archives, a bit at a time, so that no frame takes long. The result goes into the
// buffer g_work. A sheet of a texture pack is larger than that: DropBefore throws away what has been used and makes
// room.
//
// This is an ALTERED version of puff.c 2.3, Copyright (C) 2002-2013 Mark Adler (zlib license, see
// LICENSE-puff-zlib.txt). It reads from a game file, can stop and go on, and uses a table for short codes. It is not
// the original software.
#pragma once

#include <cimgui.h>
#include "forge_api.h"
#include "runtime.h"

namespace {

// The most of a sheet that is needed at once: one row of blocks of a 2048 pixels wide one.
constexpr u32 kMaxBandBytes = 0x100000u;
// Unpacking looks back up to 32 KB, and may run past the place where it was told to stop.
constexpr u32 kDeflateHistory = 32768u, kDeflateOverrun = 65536u + 1024u;
constexpr u32 kWorkBufferSize = kMaxBandBytes + 0x20000u;
static_assert(kDeflateHistory + kMaxBandBytes + kDeflateOverrun <= kWorkBufferSize, "icon work buffer");
constexpr u32 kInflateBytesPerFrame = 16384; // unpacked per frame, at most

u8 g_work[kWorkBufferSize] __attribute__((aligned(4)));

// Codes up to this long are found with one look into HuffmanTable.fast (symbol | length << 9, 0 = longer code).
constexpr u32 kFastBits = 10;
struct HuffmanTable {
    u16 count[16];
    u16 symbol[288];
    u16 fast[1u << kFastBits];
};

// g_work holds the bytes base .. base + out_size of the unpacked file.
struct ArchiveStream {
    nn::fs::FileHandle file;
    bool is_open;
    s64 pos; // where the next packed byte is; for a file stored without packing: where it starts
    u32 input_left, in_pos, in_size, bit_buffer, bit_count, out_size, base, total;
    // phase: 1 = a block starts, 2 = inside a block
    int error, phase;
    u32 last_block;
    bool stored;
    HuffmanTable literal_table, distance_table;
    u16 lengths[320];
    u8 input[4096];
};
ArchiveStream g_stream;

bool FillInput(ArchiveStream& s) {
    if (!s.input_left) return false;
    u32 n = s.input_left < (u32)sizeof s.input ? s.input_left : (u32)sizeof s.input;
    if (nn::fs::ReadFile(s.file, s.pos, s.input, n) != 0) {
        s.error = 1;
        return false;
    }
    s.pos += (s64)n;
    s.input_left -= n;
    s.in_pos = 0;
    s.in_size = n;
    return true;
}

u32 ReadBits(ArchiveStream& s, u32 need) {
    while (s.bit_count < need) {
        if (s.in_pos >= s.in_size && !FillInput(s)) {
            s.error = 1;
            return 0;
        }
        s.bit_buffer |= (u32)s.input[s.in_pos++] << s.bit_count;
        s.bit_count += 8;
    }
    u32 v = s.bit_buffer & ((1u << need) - 1u);
    s.bit_buffer >>= need;
    s.bit_count -= need;
    return v;
}

int DecodeSymbol(ArchiveStream& s, const HuffmanTable& h) {
    while (s.bit_count < 15) {
        if (s.in_pos >= s.in_size && !FillInput(s)) break;
        s.bit_buffer |= (u32)s.input[s.in_pos++] << s.bit_count;
        s.bit_count += 8;
    }
    const u32 e = h.fast[s.bit_buffer & ((1u << kFastBits) - 1u)];
    if (e) {
        const u32 l = e >> 9;
        if (l > s.bit_count) {
            s.error = 1;
            return -1;
        }
        s.bit_buffer >>= l;
        s.bit_count -= l;
        return (int)(e & 511u);
    }
    int code = 0, first = 0, index = 0;
    for (int len = 1; len <= 15; ++len) {
        if (!s.bit_count) {
            s.error = 1;
            return -1;
        }
        code |= (int)(s.bit_buffer & 1u);
        s.bit_buffer >>= 1;
        --s.bit_count;
        int count = h.count[len];
        if (code - count < first) return h.symbol[index + (code - first)];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    s.error = 1;
    return -1;
}

// 0 = complete, below 0 = more codes than possible, above 0 = codes missing.
int BuildHuffmanTable(HuffmanTable& h, const u16* length, int n) {
    int offs[16];
    for (u32 q = 0; q < (1u << kFastBits); ++q) h.fast[q] = 0;
    for (int l = 0; l <= 15; ++l) h.count[l] = 0;
    for (int sy = 0; sy < n; ++sy) h.count[length[sy]]++;
    if (h.count[0] == n) return 0;
    int left = 1;
    for (int l = 1; l <= 15; ++l) {
        left <<= 1;
        left -= h.count[l];
        if (left < 0) return left;
    }
    offs[1] = 0;
    for (int l = 1; l < 15; ++l) offs[l + 1] = offs[l] + h.count[l];
    for (int sy = 0; sy < n; ++sy)
        if (length[sy] != 0) h.symbol[offs[length[sy]]++] = (u16)sy;
    u32 code = 0, idx = 0;
    for (u32 l = 1; l <= kFastBits; ++l) {
        for (u32 k = 0; k < h.count[l]; ++k, ++code, ++idx) {
            u32 r = 0;
            for (u32 b = 0; b < l; ++b) r |= ((code >> b) & 1u) << (l - 1 - b);
            const u16 e = (u16)(h.symbol[idx] | (l << 9));
            for (u32 q = r; q < (1u << kFastBits); q += 1u << l) h.fast[q] = e;
        }
        code <<= 1;
    }
    return left;
}

const u16 kLengthBase[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                             31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
const u8 kLengthExtraBits[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
const u16 kDistanceBase[30] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
                               193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
const u8 kDistanceExtraBits[30] = {0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                   6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
const u8 kCodeLengthOrder[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
// 0 = end of the block, 1 = out_size has reached stop, -1 = error
int InflateCodes(ArchiveStream& s, u32 stop) {
    for (;;) {
        if (s.out_size >= stop) return 1;
        int sym = DecodeSymbol(s, s.literal_table);
        if (sym < 0 || s.error) return -1;
        if (sym < 256) {
            if (s.out_size >= kWorkBufferSize) return -1;
            g_work[s.out_size++] = (u8)sym;
        } else if (sym == 256) {
            return 0;
        } else {
            sym -= 257;
            if (sym >= 29) return -1;
            u32 len = kLengthBase[sym] + ReadBits(s, kLengthExtraBits[sym]);
            int ds = DecodeSymbol(s, s.distance_table);
            if (ds < 0 || ds >= 30 || s.error) return -1;
            u32 dist = kDistanceBase[ds] + ReadBits(s, kDistanceExtraBits[ds]);
            if (dist > s.out_size || s.out_size + len > kWorkBufferSize) return -1;
            for (u32 i = 0; i < len; ++i) {
                g_work[s.out_size] = g_work[s.out_size - dist];
                ++s.out_size;
            }
        }
    }
}

int InflateStored(ArchiveStream& s) {
    {
        const u32 drop = s.bit_count & 7u;
        s.bit_buffer >>= drop;
        s.bit_count -= drop;
    }
    u32 len = ReadBits(s, 16);
    u32 nlen = ReadBits(s, 16);
    if (s.error || len != (~nlen & 0xFFFFu) || s.out_size + len > kWorkBufferSize) return -1;
    while (len && s.bit_count >= 8) {
        g_work[s.out_size++] = (u8)(s.bit_buffer & 255u);
        s.bit_buffer >>= 8;
        s.bit_count -= 8;
        --len;
    }
    while (len) {
        if (s.in_pos >= s.in_size && !FillInput(s)) return -1;
        u32 n = s.in_size - s.in_pos;
        if (n > len) n = len;
        memcpy(g_work + s.out_size, s.input + s.in_pos, n);
        s.out_size += n;
        s.in_pos += n;
        len -= n;
    }
    return 0;
}

void UseFixedTables(ArchiveStream& s) {
    int i = 0;
    for (; i < 144; ++i) s.lengths[i] = 8;
    for (; i < 256; ++i) s.lengths[i] = 9;
    for (; i < 280; ++i) s.lengths[i] = 7;
    for (; i < 288; ++i) s.lengths[i] = 8;
    BuildHuffmanTable(s.literal_table, s.lengths, 288);
    for (i = 0; i < 30; ++i) s.lengths[i] = 5;
    BuildHuffmanTable(s.distance_table, s.lengths, 30);
}

int ReadDynamicTables(ArchiveStream& s) {
    int nlen = (int)ReadBits(s, 5) + 257, ndist = (int)ReadBits(s, 5) + 1, ncode = (int)ReadBits(s, 4) + 4;
    if (nlen > 286 || ndist > 30) return -1;
    int i = 0;
    for (; i < ncode; ++i) s.lengths[kCodeLengthOrder[i]] = (u16)ReadBits(s, 3);
    for (; i < 19; ++i) s.lengths[kCodeLengthOrder[i]] = 0;
    if (BuildHuffmanTable(s.literal_table, s.lengths, 19) != 0) return -1;
    int index = 0;
    while (index < nlen + ndist) {
        int sym = DecodeSymbol(s, s.literal_table);
        if (sym < 0 || s.error) return -1;
        if (sym < 16) {
            s.lengths[index++] = (u16)sym;
        } else {
            u16 len = 0;
            if (sym == 16) {
                if (index == 0) return -1;
                len = s.lengths[index - 1];
                sym = 3 + (int)ReadBits(s, 2);
            } else if (sym == 17) {
                sym = 3 + (int)ReadBits(s, 3);
            } else {
                sym = 11 + (int)ReadBits(s, 7);
            }
            if (index + sym > nlen + ndist) return -1;
            while (sym--) s.lengths[index++] = len;
        }
    }
    if (s.lengths[256] == 0) return -1;
    int e = BuildHuffmanTable(s.literal_table, s.lengths, nlen);
    if (e < 0 || (e > 0 && nlen - s.literal_table.count[0] != 1)) return -1;
    e = BuildHuffmanTable(s.distance_table, s.lengths + nlen, ndist);
    if (e < 0 || (e > 0 && ndist - s.distance_table.count[0] != 1)) return -1;
    return 0;
}

// Unpack until g_work holds upto bytes, about budget at a time. 1 = done, 0 = call again, -1 = failed.
int ReadUntil(u32 upto, u32 budget) {
    ArchiveStream& s = g_stream;
    if (upto > s.total - s.base) upto = s.total - s.base;
    if (upto + kDeflateOverrun > kWorkBufferSize && upto != s.total - s.base) return -1;
    if (upto > kWorkBufferSize) return -1;
    if (s.out_size >= upto) return 1;
    const u32 stop = upto - s.out_size > budget ? s.out_size + budget : upto;
    if (s.stored) {
        if (nn::fs::ReadFile(s.file, s.pos + (s64)(s.base + s.out_size), g_work + s.out_size, stop - s.out_size) != 0)
            return -1;
        s.out_size = stop;
    } else {
        while (s.out_size < stop) {
            if (s.phase == 1) {
                if (s.last_block) return -1;
                s.last_block = ReadBits(s, 1);
                const u32 type = ReadBits(s, 2);
                int e = 0;
                if (type == 0)
                    e = InflateStored(s);
                else if (type == 1)
                    UseFixedTables(s);
                else if (type == 2)
                    e = ReadDynamicTables(s);
                else
                    e = -1;
                if (e || s.error) return -1;
                s.phase = type == 0 ? 1 : 2;
            }
            if (s.phase == 2) {
                const int e = InflateCodes(s, stop);
                if (e < 0 || s.error) return -1;
                if (e == 0) s.phase = 1;
            }
        }
    }
    return s.out_size >= upto ? 1 : 0;
}

// Throw away what comes before position pos of the unpacked file, except what unpacking still looks back at.
void DropBefore(u32 pos) {
    ArchiveStream& s = g_stream;
    u32 end = s.base + s.out_size;
    if (!s.stored) {
        const u32 keep = end > kDeflateHistory ? end - kDeflateHistory : 0;
        if (pos > keep) pos = keep;
    }
    if (pos > end) pos = end;
    if (pos <= s.base) return;
    const u32 d = pos - s.base;
    memmove(g_work, g_work + d, s.out_size - d);
    s.out_size -= d;
    s.base = pos;
}

} // namespace
