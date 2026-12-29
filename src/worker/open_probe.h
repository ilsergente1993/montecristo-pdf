#ifndef OPEN_PROBE_H
#define OPEN_PROBE_H

#include <glib.h>
#include <glib/gstdio.h>
#include <stdio.h>
#include <string.h>

static inline gboolean open_probe_has_pdf_header(const unsigned char *buf, size_t n) {
    if (n > 1024) n = 1024;
    for (size_t i = 0; i + 5 <= n; i++)
        if (memcmp(buf + i, "%PDF-", 5) == 0) return TRUE;
    return FALSE;
}

static inline gboolean open_probe_file_looks_like_pdf(const char *path) {
    FILE *f = g_fopen(path, "rb");
    if (!f) return FALSE;
    unsigned char head[1024];
    size_t n = fread(head, 1, sizeof(head), f);
    fclose(f);
    if (n < 5) return FALSE;
    return open_probe_has_pdf_header(head, n);
}

#endif
