#ifndef PDFVIEWER_PAGE_EXPORT_H
#define PDFVIEWER_PAGE_EXPORT_H

#include <stdio.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#include "../core/page_export_types.h"

static inline const char *page_export_extension(int format) {
    switch (format) {
        case PAGE_EXPORT_JPEG: return "jpg";
        case PAGE_EXPORT_PNM: return "ppm";
        default: return "png";
    }
}

static inline int page_export_digits(int n) {
    int d = 3;
    for (int v = n; v >= 1000; v /= 10) d++;
    return d;
}

static inline int page_export_file_name(char *buf, size_t cap, const char *prefix, int i, int n, int format) {
    int digits = page_export_digits(n);
    if (digits > 10) digits = 10;
    unsigned num = (unsigned)(i + 1) % 4000000000u;
    return snprintf(buf, cap, "%s-%0*u.%s", (prefix && prefix[0]) ? prefix : "page",
                    digits, num, page_export_extension(format));
}

static inline void page_export_stem(char *buf, size_t cap, const char *name) {
    if (cap == 0) return;
    snprintf(buf, cap, "%s", name ? name : "");
    size_t len = strlen(buf);
    if (len > 4) {
        const char *x = buf + len - 4;
        if (x[0] == '.' && (x[1] == 'p' || x[1] == 'P') && (x[2] == 'd' || x[2] == 'D') && (x[3] == 'f' || x[3] == 'F'))
            buf[len - 4] = '\0';
    }
}

#ifdef __cplusplus
}
#endif

#endif
