#ifndef PDFVIEWER_ANNOT_PAGE_SPACE_H
#define PDFVIEWER_ANNOT_PAGE_SPACE_H

#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double x_off, y_off;
    double w_pt, h_pt;
} AnnotPageBox;

static inline void annot_ps_rotate(int rotation, double pw, double ph, double x, double y,
                                   double *out_x, double *out_y) {
    switch (rotation & 3) {
        case 1: *out_x = ph - y; *out_y = x;      break;
        case 2: *out_x = pw - x; *out_y = ph - y; break;
        case 3: *out_x = y;      *out_y = pw - x; break;
        default: *out_x = x;     *out_y = y;      break;
    }
}

static inline void annot_ps_unrotate(int rotation, double pw, double ph, double x, double y,
                                     double *out_x, double *out_y) {
    switch (rotation & 3) {
        case 1: *out_x = y;      *out_y = ph - x; break;
        case 2: *out_x = pw - x; *out_y = ph - y; break;
        case 3: *out_x = pw - y; *out_y = x;      break;
        default: *out_x = x;     *out_y = y;      break;
    }
}

static inline void annot_page_point_to_page(int rotation, double zoom,
                                            const AnnotPageBox *a, const AnnotPageBox *b,
                                            double x, double y, double *out_x, double *out_y) {
    double dx, dy;
    annot_ps_rotate(rotation, a->w_pt, a->h_pt, x, y, &dx, &dy);
    double cx = a->x_off + dx * zoom, cy = a->y_off + dy * zoom;
    annot_ps_unrotate(rotation, b->w_pt, b->h_pt, (cx - b->x_off) / zoom, (cy - b->y_off) / zoom, out_x, out_y);
}

static inline void annot_page_shift(int rotation, double zoom,
                                    const AnnotPageBox *a, const AnnotPageBox *b,
                                    double *tx, double *ty) {
    double ox, oy;
    annot_page_point_to_page(rotation, zoom, a, b, 0.0, 0.0, &ox, &oy);
    *tx = ox;
    *ty = oy;
}

static inline int annot_page_canvas_rect(int rotation, double zoom, const AnnotPageBox *p,
                                         double *x0, double *y0, double *x1, double *y1) {
    if (p->y_off >= 1e8) return 0;
    double w = (rotation & 1) ? p->h_pt : p->w_pt;
    double h = (rotation & 1) ? p->w_pt : p->h_pt;
    *x0 = p->x_off; *y0 = p->y_off;
    *x1 = p->x_off + w * zoom; *y1 = p->y_off + h * zoom;
    return 1;
}

static inline int annot_page_at_point(const AnnotPageBox *pages, int n, int rotation, double zoom,
                                      double cx, double cy, int *inside) {
    int best = -1;
    double best_d2 = 0.0;
    *inside = 0;
    for (int i = 0; i < n; i++) {
        double x0, y0, x1, y1;
        if (!annot_page_canvas_rect(rotation, zoom, &pages[i], &x0, &y0, &x1, &y1)) continue;
        double dx = cx < x0 ? x0 - cx : (cx > x1 ? cx - x1 : 0.0);
        double dy = cy < y0 ? y0 - cy : (cy > y1 ? cy - y1 : 0.0);
        double d2 = dx * dx + dy * dy;
        if (best < 0 || d2 < best_d2) { best = i; best_d2 = d2; }
        if (d2 == 0.0) { *inside = 1; return i; }
    }
    return best;
}

static inline void annot_clamp_shift(double bx0, double by0, double bx1, double by1,
                                     double pw, double ph, double *sx, double *sy) {
    *sx = 0.0; *sy = 0.0;
    if (bx1 - bx0 > pw) *sx = -bx0;
    else if (bx0 < 0.0) *sx = -bx0;
    else if (bx1 > pw) *sx = pw - bx1;
    if (by1 - by0 > ph) *sy = -by0;
    else if (by0 < 0.0) *sy = -by0;
    else if (by1 > ph) *sy = ph - by1;
}

#ifdef __cplusplus
}
#endif

#endif
