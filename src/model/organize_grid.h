#ifndef PDFVIEWER_ORGANIZE_GRID_H
#define PDFVIEWER_ORGANIZE_GRID_H

#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ORG_GRID_PAD   16
#define ORG_GRID_GAP   12
#define ORG_CELL_PAD    8
#define ORG_LABEL_H    24
#define ORG_CHECK_SIZE 18
#define ORG_CHECK_INSET 4
#define ORG_THUMB_MIN  80
#define ORG_THUMB_DEFAULT 160
#define ORG_ZOOM_STEP  1.25

typedef struct {
    double view_w;
    int n;
    int thumb;
    double top, bottom;
    int cols;
    int rows;
    double left;
    double cell_w, cell_h;
} OrgGrid;

static inline int org_grid_thumb_max(double view_w) {
    int m = (int)floor(view_w - 2 * ORG_GRID_PAD - 2 * ORG_CELL_PAD);
    return m < ORG_THUMB_MIN ? ORG_THUMB_MIN : m;
}

static inline int org_grid_thumb_clamp(int thumb, double view_w) {
    int hi = org_grid_thumb_max(view_w);
    if (thumb < ORG_THUMB_MIN) thumb = ORG_THUMB_MIN;
    if (thumb > hi) thumb = hi;
    return thumb;
}

static inline void org_grid_layout(OrgGrid *g, double view_w, int n, int thumb, double top, double bottom) {
    g->view_w = view_w;
    g->n = n < 0 ? 0 : n;
    g->thumb = thumb;
    g->top = top;
    g->bottom = bottom;
    g->cell_w = thumb + 2.0 * ORG_CELL_PAD;
    g->cell_h = thumb + 2.0 * ORG_CELL_PAD + ORG_LABEL_H;
    int cols = (int)floor((view_w - 2.0 * ORG_GRID_PAD + ORG_GRID_GAP) / (g->cell_w + ORG_GRID_GAP));
    if (cols < 1) cols = 1;
    g->cols = cols;
    g->rows = g->n > 0 ? (g->n + cols - 1) / cols : 0;

    int used = g->n < cols ? (g->n > 0 ? g->n : 1) : cols;
    double row_w = used * g->cell_w + (used - 1) * (double)ORG_GRID_GAP;
    double left = (view_w - row_w) / 2.0;
    g->left = left < ORG_GRID_PAD ? ORG_GRID_PAD : left;
}

static inline double org_grid_height(const OrgGrid *g) {
    double h = g->top + 2.0 * ORG_GRID_PAD + g->bottom;
    if (g->rows > 0) h += g->rows * g->cell_h + (g->rows - 1) * (double)ORG_GRID_GAP;
    return h;
}

static inline void org_grid_cell(const OrgGrid *g, int i, double *x, double *y) {
    int r = i / g->cols, c = i % g->cols;
    *x = g->left + c * (g->cell_w + ORG_GRID_GAP);
    *y = g->top + ORG_GRID_PAD + r * (g->cell_h + ORG_GRID_GAP);
}

static inline void org_grid_thumb_box(const OrgGrid *g, int i, double *x, double *y) {
    org_grid_cell(g, i, x, y);
    *x += ORG_CELL_PAD;
    *y += ORG_CELL_PAD;
}

static inline void org_grid_check_box(const OrgGrid *g, int i, double *x, double *y) {
    org_grid_cell(g, i, x, y);
    *x += ORG_CHECK_INSET;
    *y += ORG_CHECK_INSET;
}

static inline int org_grid_index_at(const OrgGrid *g, double x, double y) {
    if (g->n <= 0) return -1;
    double fx = x - g->left, fy = y - g->top - ORG_GRID_PAD;
    if (fx < 0 || fy < 0) return -1;
    double sx = g->cell_w + ORG_GRID_GAP, sy = g->cell_h + ORG_GRID_GAP;
    int c = (int)floor(fx / sx), r = (int)floor(fy / sy);
    if (c >= g->cols || r >= g->rows) return -1;
    if (fx - c * sx > g->cell_w || fy - r * sy > g->cell_h) return -1;
    int i = r * g->cols + c;
    return i < g->n ? i : -1;
}

static inline int org_grid_check_at(const OrgGrid *g, double x, double y) {
    int i = org_grid_index_at(g, x, y);
    if (i < 0) return -1;
    double cx, cy;
    org_grid_check_box(g, i, &cx, &cy);
    const double slop = 3.0;
    if (x >= cx - slop && x <= cx + ORG_CHECK_SIZE + slop && y >= cy - slop && y <= cy + ORG_CHECK_SIZE + slop)
        return i;
    return -1;
}

static inline int org_grid_gap_at(const OrgGrid *g, double x, double y) {
    if (g->n <= 0) return 0;
    double sy = g->cell_h + ORG_GRID_GAP;
    int r = (int)floor((y - g->top - ORG_GRID_PAD + ORG_GRID_GAP / 2.0) / sy);
    if (r < 0) r = 0;
    if (r >= g->rows) r = g->rows - 1;
    double u = (x - g->left + ORG_GRID_GAP / 2.0) / (g->cell_w + ORG_GRID_GAP);
    int c = (int)floor(u + 0.5);
    if (c < 0) c = 0;
    if (c > g->cols) c = g->cols;
    int gap = r * g->cols + c;
    return gap > g->n ? g->n : gap;
}

static inline void org_grid_gap_line(const OrgGrid *g, int gap, double *x, double *y0, double *y1) {
    double cx, cy;
    if (g->n <= 0) {
        *x = g->left - ORG_GRID_GAP / 2.0;
        *y0 = g->top + ORG_GRID_PAD;
        *y1 = *y0 + g->cell_h;
        return;
    }
    if (gap < 0) gap = 0;
    if (gap < g->n) {
        org_grid_cell(g, gap, &cx, &cy);
        *x = cx - ORG_GRID_GAP / 2.0;
    } else {
        org_grid_cell(g, g->n - 1, &cx, &cy);
        *x = cx + g->cell_w + ORG_GRID_GAP / 2.0;
    }
    *y0 = cy;
    *y1 = cy + g->cell_h;
}

static inline void org_grid_visible(const OrgGrid *g, double y0, double y1, int *first, int *last) {
    *first = 0;
    *last = -1;
    if (g->n <= 0 || y1 <= y0) return;
    double sy = g->cell_h + ORG_GRID_GAP;
    double base = g->top + ORG_GRID_PAD;
    int r0 = (int)floor((y0 - base) / sy);
    int r1 = (int)floor((y1 - base) / sy);
    if (r0 < 0) r0 = 0;
    if (r1 >= g->rows) r1 = g->rows - 1;
    if (r1 < r0) return;
    *first = r0 * g->cols;
    *last = (r1 + 1) * g->cols - 1;
    if (*last >= g->n) *last = g->n - 1;
}

static inline int org_grid_zoom_pct(int thumb, double view_w) {
    int hi = org_grid_thumb_max(view_w);
    return (int)floor(100.0 * thumb / hi + 0.5);
}

static inline int org_grid_zoom_step(int thumb, double view_w, int dir) {
    if (dir == 0) return org_grid_thumb_clamp(thumb, view_w);
    double f = pow(ORG_ZOOM_STEP, dir);
    int t = (int)floor(thumb * f + 0.5);
    if (dir > 0 && t <= thumb) t = thumb + 1;
    if (dir < 0 && t >= thumb) t = thumb - 1;
    return org_grid_thumb_clamp(t, view_w);
}

static inline int org_grid_zoom_scale(int thumb, double view_w, double factor) {
    return org_grid_thumb_clamp((int)floor(thumb * factor + 0.5), view_w);
}

static inline int org_grid_thumb_fit_height(double view_w, double view_h, double top, double bottom) {
    int t = (int)floor(view_h - top - bottom - 2.0 * ORG_GRID_PAD - 2.0 * ORG_CELL_PAD - ORG_LABEL_H);
    return org_grid_thumb_clamp(t, view_w);
}

#ifdef __cplusplus
}
#endif

#endif
