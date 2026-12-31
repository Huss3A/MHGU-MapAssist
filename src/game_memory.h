// Reading and writing the game's memory. The plugin runs in the game's address space, so an address is just a number
// here.
//
// On a Switch or an emulator, touching an unmapped address (a float taken for a pointer, an object that was freed)
// kills the game. So every access first asks the system whether the address is mapped. A read that is not allowed
// gives 0 and a write does nothing.
#pragma once

#include "forge_api.h"

namespace {

// What the system call svcQueryMemory fills in.
struct MemoryInfo {
    u32 addr_lo, addr_hi, size_lo, size_hi, type, attr, perm, ipc, dev, pad;
};

// The last answer is kept: most reads hit the same region again. Permission bits: 1 = read, 2 = write.
static u32 g_mapped_start, g_mapped_end, g_mapped_permissions;
// Are the n bytes at a mapped with the needed permissions?
inline bool CanAccess(u32 a, u32 n, u32 need) {
    u32 last = a + n - 1;
    if (last < a) return false;
    if (a >= g_mapped_start && last < g_mapped_end && (g_mapped_permissions & need) == need) return true;
    MemoryInfo mi;
    register u32 r0 asm("r0") = (u32)(unsigned long)&mi;
    register u32 r1 asm("r1") = 0;
    register u32 r2 asm("r2") = a;
    // svcQueryMemory: r0 = MemoryInfo*, r2 = address
    asm volatile("svc #6" : "+r"(r0), "+r"(r1), "+r"(r2) : : "r3", "memory", "cc");
    if (r0 != 0 || mi.type == 0 || (mi.perm & need) != need || mi.addr_hi || mi.size_hi) return false;
    u32 end = mi.addr_lo + mi.size_lo;
    if (end < mi.addr_lo) end = 0xFFFFFFFFu;
    if (a < mi.addr_lo || last >= end) return false;
    g_mapped_start = mi.addr_lo;
    g_mapped_end = end;
    g_mapped_permissions = mi.perm;
    return true;
}

inline u32 ReadU32(u32 a) { return CanAccess(a, 4, 1) ? *(volatile u32*)(unsigned long)a : 0; }
inline u8 ReadU8(u32 a) { return CanAccess(a, 1, 1) ? *(volatile u8*)(unsigned long)a : 0; }
inline void WriteU32(u32 a, u32 v) {
    if (CanAccess(a, 4, 3)) *(volatile u32*)(unsigned long)a = v;
}

inline float ReadFloat(u32 a) {
    union {
        u32 u;
        float f;
    } x;
    x.u = ReadU32(a);
    return x.f;
}

inline void WriteFloat(u32 a, float f) {
    union {
        u32 u;
        float f;
    } x;
    x.f = f;
    WriteU32(a, x.u);
}

// Could p be a pointer to one of the game's objects?
inline bool IsPointer(u32 p) { return p >= 0x10000u && p < 0xF0000000u && (p & 3) == 0; }
inline bool IsFinite(float v) { return v == v && v > -1e9f && v < 1e9f; }
inline float Abs(float v) { return v < 0 ? -v : v; }

inline float SquareRoot(float v) { return __builtin_sqrtf(v); }
// n is in bytes, a multiple of 4.
void CopyFromGame(void* dst, u32 src, u32 n) {
    u32* d = (u32*)dst;
    for (u32 i = 0; i < n / 4; ++i) d[i] = ReadU32(src + 4 * i);
}

// Reads a zero-terminated text of at most n - 1 characters.
void ReadText(u32 a, char* out, int n) {
    int i = 0;
    for (; i + 1 < n; ++i) {
        out[i] = (char)ReadU8(a + (u32)i);
        if (!out[i]) return;
    }
    out[i] = 0;
}

} // namespace
