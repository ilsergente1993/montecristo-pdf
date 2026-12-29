#ifndef PDFVIEWER_TAB_TITLE_TEXT_H
#define PDFVIEWER_TAB_TITLE_TEXT_H

#include <stddef.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TAB_TITLE_DIRTY_PREFIX "\xe2\x97\x8f "

static inline size_t tab_title_stem_len(const char *s) {
    size_t len = strlen(s);
    size_t start = 0;
    const size_t plen = sizeof(TAB_TITLE_DIRTY_PREFIX) - 1;
    if (len >= plen && memcmp(s, TAB_TITLE_DIRTY_PREFIX, plen) == 0) start = plen;
    size_t dot = len;
    for (size_t i = len; i > start; i--) {
        if (s[i - 1] == '.') { dot = i - 1; break; }
    }
    if (dot == len || dot == start) return len;
    size_t ext = len - dot - 1;
    if (ext < 1 || ext > 8) return len;
    for (size_t i = dot + 1; i < len; i++) {
        char c = s[i];
        int ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                 c == '_' || c == '-';
        if (!ok) return len;
    }
    return dot;
}

#ifdef __cplusplus
}
#endif

#endif
