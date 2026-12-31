// The game's .arc archives: a header, a directory with 0x50 bytes per file, then the files packed with zlib.
#pragma once

#include "forge_api.h"
#include "text.h"
#include "inflate.h"

namespace {

inline u32 LoadU16(const u8* p) { return (u32)p[0] | ((u32)p[1] << 8); }
inline u32 LoadU32(const u8* p) { return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }
void CloseArchive() {
    if (g_stream.is_open) {
        nn::fs::CloseFile(g_stream.file);
        g_stream.is_open = false;
    }
}

// Opens the archive rel and gets the file name in it ready for ReadUntil. Returns 0, or what went wrong.
const char* OpenArchiveMember(const char* rel, const char* name) {
    ArchiveStream& s = g_stream;
    CloseArchive();
    char p[96];
    // Never "rom:/": it is not mounted here, and opening it aborts the game.
    CopyText(p, sizeof p, "app:/");
    AppendText(p, sizeof p, rel);
    if (nn::fs::OpenFile(&s.file, p, 1) == 0) s.is_open = true;
    if (!s.is_open) return "arc not found (app:)";
    u8 hd[12];
    if (nn::fs::ReadFile(s.file, 0, hd, 12) != 0 || hd[0] != 'A' || hd[1] != 'R' || hd[2] != 'C' || hd[3] != 0)
        return "bad ARC header";
    const u32 n = LoadU16(hd + 6);
    for (u32 i = 0; i < n; i += 16) {
        const u32 c = n - i < 16 ? n - i : 16;
        if (nn::fs::ReadFile(s.file, (s64)(12u + i * 0x50u), g_work, c * 0x50u) != 0)
            return "ARC directory read failed";
        for (u32 k = 0; k < c; ++k) {
            const u8* e = g_work + k * 0x50;
            u32 j = 0;
            while (j < 64 && name[j] && e[j] == (u8)name[j]) ++j;
            if (name[j] || (j < 64 && e[j])) continue;
            const u32 comp = LoadU32(e + 0x44), size = LoadU32(e + 0x48) & 0x3FFFFFFFu, off = LoadU32(e + 0x4C);
            s.pos = (s64)off;
            s.input_left = comp;
            s.total = size;
            s.stored = comp == size;
            s.in_pos = s.in_size = s.bit_buffer = s.bit_count = s.out_size = s.base = s.last_block = 0;
            s.error = 0;
            s.phase = 1;
            if (!s.stored) {
                const u32 b0 = ReadBits(s, 8), b1 = ReadBits(s, 8);
                if (s.error || (b0 & 15) != 8 || ((b0 << 8) | b1) % 31 != 0 || (b1 & 0x20)) return "bad zlib header";
            }
            return 0;
        }
    }
    return "member not in the ARC";
}

} // namespace
