// memcpy, memset and memmove. There is no C library, but the compiler may still call these on its own.
#pragma once

#include "forge_api.h"

extern "C" {
__attribute__((visibility("hidden"), optimize("no-tree-loop-distribute-patterns"))) void* memcpy(void* d, const void* s,
                                                                                                 u32 n) {
    u8* dd = (u8*)d;
    const u8* ss = (const u8*)s;
    while (n--) *dd++ = *ss++;
    return d;
}

__attribute__((visibility("hidden"), optimize("no-tree-loop-distribute-patterns"))) void* memset(void* d, int c,
                                                                                                 u32 n) {
    u8* dd = (u8*)d;
    while (n--) *dd++ = (u8)c;
    return d;
}

__attribute__((visibility("hidden"), optimize("no-tree-loop-distribute-patterns"))) void* memmove(void* d,
                                                                                                  const void* s,
                                                                                                  u32 n) {
    u8* dd = (u8*)d;
    const u8* ss = (const u8*)s;
    if (dd < ss) {
        while (n--) *dd++ = *ss++;
    } else {
        dd += n;
        ss += n;
        while (n--) *--dd = *--ss;
    }
    return d;
}
}
