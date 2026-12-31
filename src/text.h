// Text helpers. The plugin is built without the C library, so it brings the few it needs.
#pragma once

#include "forge_api.h"
#include "game_memory.h"
#include "runtime.h"

namespace {

inline char ToLower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
u32 TextLength(const char* s) {
    u32 n = 0;
    while (s[n]) ++n;
    return n;
}

bool EqualsIgnoreCase(const char* a, const char* b) {
    while (*a && ToLower(*a) == ToLower(*b)) ++a, ++b;
    return *a == *b;
}

void CopyText(char* d, u32 cap, const char* s) {
    u32 i = 0;
    while (i + 1 < cap && s[i]) d[i] = s[i], ++i;
    d[i] = 0;
}

void AppendText(char* d, u32 cap, const char* s) {
    u32 n = TextLength(d);
    if (n < cap) CopyText(d + n, cap - n, s);
}

void AppendNumber(char* d, u32 cap, u32 v) {
    char t[12];
    int n = 0;
    do {
        t[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v && n < 11);
    char o[12];
    int k = 0;
    while (n) o[k++] = t[--n];
    o[k] = 0;
    AppendText(d, cap, o);
}

bool ContainsIgnoreCase(const char* hay, const char* needle) {
    for (; *hay; ++hay) {
        const char *h = hay, *n = needle;
        while (*n && ToLower(*h) == ToLower(*n)) ++h, ++n;
        if (!*n) return true;
    }
    return false;
}

// Appends to a big buffer. It keeps the length, so it does not look for the end of the text each time.
struct TextWriter {
    char* text;
    u32 length, capacity;
};

void Put(TextWriter& o, const char* s) {
    u32 n = TextLength(s);
    if (o.length + n + 1 <= o.capacity) {
        memcpy(o.text + o.length, s, n + 1);
        o.length += n;
    }
}

void PutNumber(TextWriter& o, u32 v) {
    char t[16];
    t[0] = 0;
    AppendNumber(t, 16, v);
    Put(o, t);
}

} // namespace
