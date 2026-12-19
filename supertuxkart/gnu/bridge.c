// SPDX-License-Identifier: GPL-2.0-only
// Private adapter for the x86_64 libstdc++ static archive. This port only
// provides the classic C locale. Explicit conversions to other encodings
// fail, and translated application text is handled by the game's tinygettext.
#include <dlfcn.h>
#include <errno.h>
#include <iconv.h>
#include <locale.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wchar.h>

// Always take libstdc++'s thread-safe paths.
char __libc_single_threaded = 0;

int bcmp(const void *a, const void *b, size_t n) { return memcmp(a, b, n); }
char *gettext(const char *s) { return (char *)s; }
char *secure_getenv(const char *name) { return getenv(name); }

char *strerror_r(int err, char *dest, size_t n) {
    char *msg = strerror(err);
    size_t len = strlen(msg);
    if (len >= n) return msg;
    memcpy(dest, msg, len + 1);
    return dest;
}

// libgcc's unwinder needs a mapping from each return PC to the executable's
// frame index. The statically linked port has only one executable mapping.
extern char text_start[], text_end[], frame_header[];

int _dl_find_object(void *pc, struct dl_find_object *out) {
    if ((uintptr_t)pc < (uintptr_t)text_start || (uintptr_t)pc >= (uintptr_t)text_end)
        return -1;
    *out = (struct dl_find_object){
        .dlfo_map_start = text_start,
        .dlfo_map_end = text_end,
        .dlfo_eh_frame = frame_header,
    };
    return 0;
}

// All handles share the immutable C locale object extracted in runtime.mk.
// libstdc++ passes (1 << LC_ALL) as shorthand for LC_ALL_MASK.
extern struct __locale_struct _nl_C_locobj;
static __thread locale_t current = LC_GLOBAL_LOCALE;

locale_t __newlocale(int mask, const char *name, locale_t base) {
    if (!name || (mask != (1 << LC_ALL) && (mask & ~LC_ALL_MASK))) {
        errno = EINVAL;
        return NULL;
    }
    if (*name && strcmp(name, "C") && strcmp(name, "POSIX")) {
        errno = ENOENT;
        return NULL;
    }
    return &_nl_C_locobj;
}

locale_t __duplocale(locale_t l) { return &_nl_C_locobj; }
void __freelocale(locale_t l) {}

locale_t __uselocale(locale_t l) {
    locale_t old = current;
    if (l) current = l;
    return old;
}

char *dgettext(const char *domain, const char *msg) { return (char *)msg; }
char *bind_textdomain_codeset(const char *domain, const char *codeset) {
    errno = ENOSYS;
    return NULL;
}

iconv_t iconv_open(const char *to, const char *from) {
    errno = EINVAL;
    return (iconv_t)-1;
}
int iconv_close(iconv_t cd) { errno = EBADF; return -1; }

size_t iconv(iconv_t cd, char **in, size_t *ilen, char **out, size_t *olen) {
    errno = EBADF;
    return (size_t)-1;
}

size_t wcslen(const wchar_t *s) {
    const wchar_t *p = s;
    while (*p) ++p;
    return p - s;
}
int wcscmp(const wchar_t *a, const wchar_t *b) {
    while (*a && *a == *b) { ++a; ++b; }
    return (*a > *b) - (*a < *b);
}

wchar_t *wmemchr(const wchar_t *s, wchar_t c, size_t n) {
    for (; n; --n, ++s) if (*s == c) return (wchar_t *)s;
    return NULL;
}

wchar_t *wmemcpy(wchar_t *d, const wchar_t *s, size_t n) {
    return memcpy(d, s, n * sizeof(*s));
}

wchar_t *wmemmove(wchar_t *d, const wchar_t *s, size_t n) {
    return memmove(d, s, n * sizeof(*s));
}

wchar_t *wmemset(wchar_t *d, wchar_t c, size_t n) {
    for (size_t i = 0; i < n; ++i) d[i] = c;
    return d;
}

size_t __strxfrm_l(char *d, const char *s, size_t n, locale_t l) {
    size_t len = strlen(s);
    if (n) memcpy(d, s, n <= len ? n : len + 1);
    return len;
}

size_t __wcsxfrm_l(wchar_t *d, const wchar_t *s, size_t n, locale_t l) {
    size_t len = wcslen(s);
    if (n) wmemcpy(d, s, n <= len ? n : len + 1);
    return len;
}

size_t __ctype_get_mb_cur_max(void) { return 1; }
int wctob(wint_t c) { return c < 128 ? (int)c : EOF; }

wint_t btowc(int c) { return (unsigned)c < 128 ? (wint_t)c : WEOF; }

wint_t getwc(FILE *f) {
    int c = fgetc(f);
    if (c >= 128) errno = EILSEQ;
    return btowc(c);
}

wint_t putwc(wchar_t c, FILE *f) {
    if (wctob(c) == EOF) { errno = EILSEQ; return WEOF; }
    return btowc(fputc(c, f));
}

wint_t ungetwc(wint_t c, FILE *f) {
    return wctob(c) == EOF ? WEOF : btowc(ungetc(c, f));
}

size_t wcrtomb(char *d, wchar_t c, mbstate_t *state) {
    if (!d) return 1;
    if (wctob(c) == EOF) { errno = EILSEQ; return (size_t)-1; }
    *d = c;
    return 1;
}

size_t mbrtowc(wchar_t *d, const char *s, size_t n, mbstate_t *state) {
    if (!s) return 0;
    if (!n) return (size_t)-2;
    if (btowc(*s) == WEOF) { errno = EILSEQ; return (size_t)-1; }
    if (d) *d = *s;
    return !!*s;
}

size_t wcsnrtombs(char *d, const wchar_t **src, size_t count, size_t n, mbstate_t *state) {
    const wchar_t *s = *src;
    size_t i = 0;
    while (i < count && (!d || i < n)) {
        if (wctob(s[i]) == EOF) { errno = EILSEQ; return (size_t)-1; }
        if (d) { d[i] = s[i]; *src = s[i] ? s + i + 1 : NULL; }
        if (!s[i]) break;
        ++i;
    }
    return i;
}

size_t mbsnrtowcs(wchar_t *d, const char **src, size_t count, size_t n, mbstate_t *state) {
    const char *s = *src;
    size_t i = 0;
    while (i < count && (!d || i < n)) {
        if (btowc(s[i]) == WEOF) { errno = EILSEQ; return (size_t)-1; }
        if (d) { d[i] = s[i]; *src = s[i] ? s + i + 1 : NULL; }
        if (!s[i]) break;
        ++i;
    }
    return i;
}

size_t mbsrtowcs(wchar_t *d, const char **src, size_t n, mbstate_t *state) {
    return mbsnrtowcs(d, src, (size_t)-1, n, state);
}

size_t __wcsftime_l(wchar_t *d, size_t n, const wchar_t *fmt, const struct tm *t, locale_t l) {
    size_t len = wcslen(fmt) + 1;
    char *format = malloc(len);
    char *out = malloc(n);
    size_t result = 0;
    if (format && out && wcsnrtombs(format, &fmt, len, len, NULL) != (size_t)-1) {
        const char *p = out;
        if (strftime(out, n, format, t)) result = mbsrtowcs(d, &p, n, NULL);
    }
    free(format);
    free(out);
    return result == (size_t)-1 ? 0 : result;
}

char *setlocale(int category, const char *name) {
    if ((unsigned)category > LC_IDENTIFICATION) return NULL;
    if (name && *name && strcmp(name, "C") && strcmp(name, "POSIX")) return NULL;
    return "C";
}

const unsigned short **__ctype_b_loc(void) { return &_nl_C_locobj.__ctype_b; }
const int **__ctype_tolower_loc(void) { return &_nl_C_locobj.__ctype_tolower; }
const int **__ctype_toupper_loc(void) { return &_nl_C_locobj.__ctype_toupper; }

char *stpcpy(char *dest, const char *src) {
    size_t len = strlen(src);
    memcpy(dest, src, len + 1);
    return dest + len;
}

int wmemcmp(const wchar_t *a, const wchar_t *b, size_t n) {
    for (size_t i = 0; i < n; ++i)
        if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
    return 0;
}

wchar_t *wcscpy(wchar_t *d, const wchar_t *s) {
    return wmemcpy(d, s, wcslen(s) + 1);
}

// Irrlicht uses ASCII formats for pointers and floating-point values.
int swprintf(wchar_t *d, size_t n, const wchar_t *fmt, ...) {
    size_t len = wcslen(fmt) + 1;
    char *format = malloc(len);
    char *out = malloc(n);
    int result = -1;
    if (format && out && wcsnrtombs(format, &fmt, len, len, NULL) != (size_t)-1) {
        va_list ap;
        va_start(ap, fmt);
        int count = vsnprintf(out, n, format, ap);
        va_end(ap);
        const char *p = out;
        if (count >= 0 && (size_t)count < n && mbsrtowcs(d, &p, n, NULL) == (size_t)count)
            result = count;
    }
    free(format);
    free(out);
    return result;
}
