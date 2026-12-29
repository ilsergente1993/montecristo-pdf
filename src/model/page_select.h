#ifndef PDFVIEWER_PAGE_SELECT_H
#define PDFVIEWER_PAGE_SELECT_H

#include <stdlib.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    unsigned char *sel;
    int n;
    int anchor;
    int highlight;
} PageSelection;

static inline void page_select_clear(PageSelection *s) {
    if (s->n > 0) memset(s->sel, 0, (size_t)s->n);
}

static inline void page_select_range(PageSelection *s, int a, int b, int value) {
    if (a > b) { int t = a; a = b; b = t; }
    if (a < 0) a = 0;
    if (b >= s->n) b = s->n - 1;
    for (int i = a; i <= b; i++) s->sel[i] = (unsigned char)value;
}

static inline void page_select_parity(PageSelection *s, int odd) {
    for (int i = 0; i < s->n; i++) s->sel[i] = (unsigned char)(((i % 2) == 0) == (odd != 0));
}

static inline int page_select_count(const PageSelection *s) {
    int c = 0;
    for (int i = 0; i < s->n; i++) c += s->sel[i] ? 1 : 0;
    return c;
}

static inline void page_select_tick(PageSelection *s, int i, int shift) {
    if (i < 0 || i >= s->n) return;
    if (shift && s->anchor >= 0 && s->anchor < s->n) {
        page_select_range(s, s->anchor, i, 1);
        return;
    }
    s->sel[i] = s->sel[i] ? 0 : 1;
    s->anchor = i;
}

static inline void page_select_highlight(PageSelection *s, int i) {
    s->highlight = (i >= 0 && i < s->n) ? i : -1;
}

static inline void page_select_thumb_click(PageSelection *s, int i, int shift) {
    if (i < 0 || i >= s->n) return;
    int from = (s->anchor >= 0 && s->anchor < s->n) ? s->anchor
             : (s->highlight >= 0 && s->highlight < s->n) ? s->highlight : -1;
    if (shift && from >= 0) {
        page_select_range(s, from, i, 1);
        s->highlight = i;
        return;
    }
    s->highlight = i;
    s->anchor = i;
}

static inline void page_select_all(PageSelection *s) {
    page_select_range(s, 0, s->n - 1, 1);
}

static inline int page_select_targets(const PageSelection *s, unsigned char *out) {
    int c = page_select_count(s);
    if (c > 0) {
        memcpy(out, s->sel, (size_t)s->n);
        return c;
    }
    if (s->n > 0) memset(out, 0, (size_t)s->n);
    if (s->highlight >= 0 && s->highlight < s->n) {
        out[s->highlight] = 1;
        return 1;
    }
    return 0;
}

static inline int page_select_target_count(const PageSelection *s) {
    int c = page_select_count(s);
    if (c > 0) return c;
    return (s->highlight >= 0 && s->highlight < s->n) ? 1 : 0;
}

static inline int page_select_context(PageSelection *s, int i) {
    if (i < 0 || i >= s->n) return -1;
    if (s->sel[i]) return 1;
    s->highlight = i;
    return 0;
}

static inline void page_select_remap(PageSelection *s, const unsigned char *old_sel, int old_n,
                                     const int *old_to_new, int new_n) {
    if (new_n > 0) memset(s->sel, 0, (size_t)new_n);
    for (int j = 0; j < old_n; j++) {
        int k = old_to_new[j];
        if (old_sel[j] && k >= 0 && k < new_n) s->sel[k] = 1;
    }
    int a = s->anchor;
    s->anchor = (a >= 0 && a < old_n && old_to_new[a] < new_n) ? old_to_new[a] : -1;
    int h = s->highlight, nh = -1;
    if (h >= 0 && h < old_n) {
        for (int j = h; j < old_n && nh < 0; j++) {
            int k = old_to_new[j];
            if (k >= 0 && k < new_n) nh = k;
        }
        if (nh < 0) nh = new_n - 1;
    }
    s->highlight = nh;
    s->n = new_n;
}

#ifdef __cplusplus
}
#endif

#endif
