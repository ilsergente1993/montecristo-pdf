#ifndef PDFVIEWER_ANNOT_GEOM_H
#define PDFVIEWER_ANNOT_GEOM_H

#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

static inline void annot_xy_bbox(const double *xy, int n,
                                 double *x0, double *y0, double *x1, double *y1) {
    double minx = xy[0], maxx = xy[0], miny = xy[1], maxy = xy[1];
    for (int i = 1; i < n; i++) {
        double x = xy[2 * i], y = xy[2 * i + 1];
        if (x < minx) minx = x;
        if (x > maxx) maxx = x;
        if (y < miny) miny = y;
        if (y > maxy) maxy = y;
    }
    *x0 = minx; *y0 = miny; *x1 = maxx; *y1 = maxy;
}

static inline void annot_xy_rotate_cw90(double *xy, int n) {
    if (n <= 0) return;
    double x0, y0, x1, y1;
    annot_xy_bbox(xy, n, &x0, &y0, &x1, &y1);
    double cx = (x0 + x1) / 2.0, cy = (y0 + y1) / 2.0;
    for (int i = 0; i < n; i++) {
        double dx = xy[2 * i] - cx, dy = xy[2 * i + 1] - cy;
        xy[2 * i] = cx - dy;
        xy[2 * i + 1] = cy + dx;
    }
}

static inline void annot_xy_rotate(double *xy, int n, double rad) {
    if (n <= 0 || rad == 0.0) return;
    double x0, y0, x1, y1;
    annot_xy_bbox(xy, n, &x0, &y0, &x1, &y1);
    double cx = (x0 + x1) / 2.0, cy = (y0 + y1) / 2.0;
    double c = cos(rad), s = sin(rad);
    for (int i = 0; i < n; i++) {
        double dx = xy[2 * i] - cx, dy = xy[2 * i + 1] - cy;
        xy[2 * i] = cx + dx * c - dy * s;
        xy[2 * i + 1] = cy + dx * s + dy * c;
    }
}

static inline float annot_normalize_rotation(double rad) {
    const double two_pi = 6.283185307179586;
    double r = fmod(rad, two_pi);
    if (r < 0) r += two_pi;
    if (r < 1e-4 || two_pi - r < 1e-4) return 0.0f;
    return (float)r;
}

static inline void annot_duplicate_offset(double x0, double y0, double x1, double y1,
                                          double pw, double ph, double *dx, double *dy) {
    const double step = 12.0;
    *dx = (x1 + step <= pw) ? step : -step;
    *dy = (y1 + step <= ph) ? step : -step;
    if (x0 + *dx < 0) *dx = 0;
    if (y0 + *dy < 0) *dy = 0;
}

#ifdef __cplusplus
}
#endif

#endif
