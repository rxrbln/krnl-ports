// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <string>
#include <cstdio>
#include <cstdarg>
namespace std {
using u32string = basic_string<char32_t>;
using wstring = basic_string<wchar_t>;
}
inline size_t wcslen(const wchar_t* s) {
    const wchar_t* p = s;
    while (*p) ++p;
    return size_t(p - s);
}
inline wchar_t* wcscpy(wchar_t* dest, const wchar_t* src) {
    wchar_t* p = dest;
    while ((*p++ = *src++)) {}
    return dest;
}
inline int wcscmp(const wchar_t* a, const wchar_t* b) {
    while (*a && *a == *b) { ++a; ++b; }
    return (*a > *b) - (*a < *b);
}
// Irrlicht formats numeric spin box values and pointer attributes with
// ASCII format strings. Keep this adapter local to those translation units.
inline int swprintf(wchar_t* out, size_t size, const wchar_t* fmt, ...) {
    char narrow[32], text[128];
    size_t n = wcslen(fmt);
    if (!size || n >= sizeof(narrow) || size > sizeof(text)) return -1;
    for (size_t i = 0; i <= n; ++i) narrow[i] = char(fmt[i]);
    va_list args;
    va_start(args, fmt);
    int len = vsnprintf(text, size, narrow, args);
    va_end(args);
    out[0] = 0;
    if (len < 0 || size_t(len) >= size) return -1;
    for (int i = 0; i <= len; ++i) out[i] = text[i];
    return len;
}
