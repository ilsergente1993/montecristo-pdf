#ifndef PDFVIEWER_ANNOT_SELECT_H
#define PDFVIEWER_ANNOT_SELECT_H

#include <math.h>

#include "annot_geom.h"

#ifdef __cplusplus
extern "C" {
#endif

#include "../core/annot_ref_types.h"

static inline int annot_refs_find(const AnnotRef *refs, int n, int kind, int index) {
    for (int i = 0; i < n; i++)
        if (refs[i].kind == kind && refs[i].index == index) return i;
    return -1;
}

static inline int annot_refs_remove_pos(AnnotRef *refs, int n, int pos) {
    if (pos < 0 || pos >= n) return n;
    for (int i = pos; i + 1 < n; i++) refs[i] = refs[i + 1];
    return n - 1;
}

static inline int annot_refs_after_removal(AnnotRef *refs, int n, int kind, int index) {
    int out = 0;
    for (int i = 0; i < n; i++) {
        AnnotRef r = refs[i];
        if (r.kind == kind) {
            if (r.index == index) continue;
            if (r.index > index) r.index--;
        }
        refs[out++] = r;
    }
    return out;
}

static inline void annot_rotated_rect_bbox(double x0, double y0, double x1, double y1, double rot,
                                           double *bx0, double *by0, double *bx1, double *by1) {
    double cx = (x0 + x1) / 2.0, cy = (y0 + y1) / 2.0;
    double hw = fabs(x1 - x0) / 2.0, hh = fabs(y1 - y0) / 2.0;
    double c = fabs(cos(rot)), s = fabs(sin(rot));
    double ex = hw * c + hh * s, ey = hw * s + hh * c;
    *bx0 = cx - ex; *by0 = cy - ey; *bx1 = cx + ex; *by1 = cy + ey;
}

static inline void annot_rect_union(double u[4], int *have, double x0, double y0, double x1, double y1) {
    if (x0 > x1) { double t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { double t = y0; y0 = y1; y1 = t; }
    if (!*have) { u[0] = x0; u[1] = y0; u[2] = x1; u[3] = y1; *have = 1; return; }
    if (x0 < u[0]) u[0] = x0;
    if (y0 < u[1]) u[1] = y0;
    if (x1 > u[2]) u[2] = x1;
    if (y1 > u[3]) u[3] = y1;
}

static inline void annot_point_rotate_cw90(double cx, double cy, double *x, double *y) {
    double dx = *x - cx, dy = *y - cy;
    *x = cx - dy;
    *y = cy + dx;
}

static inline void annot_xy_rotate_cw90_about(double *xy, int n, double cx, double cy) {
    for (int i = 0; i < n; i++) annot_point_rotate_cw90(cx, cy, &xy[2 * i], &xy[2 * i + 1]);
}

static inline void annot_xy_translate(double *xy, int n, double dx, double dy) {
    for (int i = 0; i < n; i++) { xy[2 * i] += dx; xy[2 * i + 1] += dy; }
}

static inline void annot_rect_rotate_center_cw90(double *x0, double *y0, double *x1, double *y1,
                                                 double cx, double cy) {
    double mx = (*x0 + *x1) / 2.0, my = (*y0 + *y1) / 2.0;
    double nx = mx, ny = my;
    annot_point_rotate_cw90(cx, cy, &nx, &ny);
    double dx = nx - mx, dy = ny - my;
    *x0 += dx; *x1 += dx; *y0 += dy; *y1 += dy;
}

static inline int annot_rects_touch(double ax0, double ay0, double ax1, double ay1,
                                    double bx0, double by0, double bx1, double by1) {
    if (ax0 > ax1) { double t = ax0; ax0 = ax1; ax1 = t; }
    if (ay0 > ay1) { double t = ay0; ay0 = ay1; ay1 = t; }
    if (bx0 > bx1) { double t = bx0; bx0 = bx1; bx1 = t; }
    if (by0 > by1) { double t = by0; by0 = by1; by1 = t; }
    return ax0 <= bx1 && bx0 <= ax1 && ay0 <= by1 && by0 <= ay1;
}

static inline int annot_segment_touches_rect(double ax, double ay, double bx, double by,
                                             double rx0, double ry0, double rx1, double ry1) {
    if (rx0 > rx1) { double t = rx0; rx0 = rx1; rx1 = t; }
    if (ry0 > ry1) { double t = ry0; ry0 = ry1; ry1 = t; }
    double t0 = 0.0, t1 = 1.0;
    double dx = bx - ax, dy = by - ay;
    double p[4] = { -dx, dx, -dy, dy };
    double q[4] = { ax - rx0, rx1 - ax, ay - ry0, ry1 - ay };
    for (int i = 0; i < 4; i++) {
        if (p[i] == 0.0) {
            if (q[i] < 0.0) return 0;
        } else {
            double t = q[i] / p[i];
            if (p[i] < 0.0) { if (t > t1) return 0; if (t > t0) t0 = t; }
            else            { if (t < t0) return 0; if (t < t1) t1 = t; }
        }
    }
    return 1;
}

static inline int annot_polyline_touches_rect(const double *xy, int n, int closed,
                                              double rx0, double ry0, double rx1, double ry1) {
    if (n <= 0) return 0;
    if (n == 1) return annot_segment_touches_rect(xy[0], xy[1], xy[0], xy[1], rx0, ry0, rx1, ry1);
    for (int i = 0; i + 1 < n; i++)
        if (annot_segment_touches_rect(xy[2 * i], xy[2 * i + 1], xy[2 * i + 2], xy[2 * i + 3], rx0, ry0, rx1, ry1))
            return 1;
    if (closed && n >= 3)
        return annot_segment_touches_rect(xy[2 * (n - 1)], xy[2 * (n - 1) + 1], xy[0], xy[1], rx0, ry0, rx1, ry1);
    return 0;
}

#ifdef __cplusplus
}
#endif

#endif
