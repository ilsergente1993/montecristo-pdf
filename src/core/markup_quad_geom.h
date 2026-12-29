#ifndef MARKUP_QUAD_GEOM_H
#define MARKUP_QUAD_GEOM_H

#include <glib.h>
#include <math.h>
#include <string.h>

typedef struct {
    int page_no;
    double bbox[4];
    double c[8];
} MarkupSkewQuad;

static inline void markup_quad_bbox(const double p[8], double bbox[4]) {
    bbox[0] = bbox[2] = p[0];
    bbox[1] = bbox[3] = p[1];
    for (int i = 1; i < 4; i++) {
        if (p[i * 2] < bbox[0]) bbox[0] = p[i * 2];
        if (p[i * 2] > bbox[2]) bbox[2] = p[i * 2];
        if (p[i * 2 + 1] < bbox[1]) bbox[1] = p[i * 2 + 1];
        if (p[i * 2 + 1] > bbox[3]) bbox[3] = p[i * 2 + 1];
    }
}

static inline gboolean markup_quad_is_axis_aligned(const double p[8]) {
    double b[4];
    markup_quad_bbox(p, b);
    const double tol = 0.05;
    for (int i = 0; i < 4; i++) {
        gboolean on_x = fabs(p[i * 2] - b[0]) <= tol || fabs(p[i * 2] - b[2]) <= tol;
        gboolean on_y = fabs(p[i * 2 + 1] - b[1]) <= tol || fabs(p[i * 2 + 1] - b[3]) <= tol;
        if (!on_x || !on_y) return FALSE;
    }
    return TRUE;
}

static inline void markup_quad_normalize(const double p[8], double out[8]) {
    const double ux = p[2] - p[0], uy = p[3] - p[1];
    const double vx = p[4] - p[0], vy = p[5] - p[1];
    const double lu = hypot(ux, uy), lv = hypot(vx, vy);
    const double dx = p[6] - (p[2] + p[4] - p[0]), dy = p[7] - (p[3] + p[5] - p[1]);
    const double cross = fabs(ux * vy - uy * vx);
    if (lu > 1e-9 && lv > 1e-9 && lu >= lv * 0.999 && cross >= 0.5 * lu * lv &&
        hypot(dx, dy) <= 0.05 * lu + 0.01) {
        memcpy(out, p, sizeof(double) * 8);
        return;
    }

    double cx = 0, cy = 0;
    for (int i = 0; i < 4; i++) { cx += p[i * 2] / 4.0; cy += p[i * 2 + 1] / 4.0; }
    int idx[4] = { 0, 1, 2, 3 };
    double ang[4];
    for (int i = 0; i < 4; i++) ang[i] = atan2(p[i * 2 + 1] - cy, p[i * 2] - cx);
    for (int i = 1; i < 4; i++) {
        int k = idx[i], j = i - 1;
        while (j >= 0 && ang[idx[j]] > ang[k]) { idx[j + 1] = idx[j]; j--; }
        idx[j + 1] = k;
    }
    int longest = 0;
    double best = -1;
    double ex[4], ey[4];
    for (int i = 0; i < 4; i++) {
        int a = idx[i], b = idx[(i + 1) % 4];
        ex[i] = p[b * 2] - p[a * 2];
        ey[i] = p[b * 2 + 1] - p[a * 2 + 1];
        double l = hypot(ex[i], ey[i]);
        if (l > best) { best = l; longest = i; }
    }
    if (best < 1e-9) { memcpy(out, p, sizeof(double) * 8); return; }
    double rx = ex[longest] / best, ry = ey[longest] / best;
    if (rx < -1e-9 || (fabs(rx) <= 1e-9 && ry > 0)) { rx = -rx; ry = -ry; }
    const double sx = -ry, sy = rx;

    int pick[4] = { -1, -1, -1, -1 };
    double score[4] = { 1e300, -1e300, 1e300, -1e300 };
    for (int i = 0; i < 4; i++) {
        double a = p[i * 2] * rx + p[i * 2 + 1] * ry;
        double b = p[i * 2] * sx + p[i * 2 + 1] * sy;
        if (a + b < score[0]) { score[0] = a + b; pick[0] = i; }
        if (a - b > score[1]) { score[1] = a - b; pick[1] = i; }
        if (a - b < score[2]) { score[2] = a - b; pick[2] = i; }
        if (a + b > score[3]) { score[3] = a + b; pick[3] = i; }
    }
    for (int i = 0; i < 4; i++)
        for (int j = i + 1; j < 4; j++)
            if (pick[i] < 0 || pick[i] == pick[j]) { memcpy(out, p, sizeof(double) * 8); return; }
    for (int i = 0; i < 4; i++) {
        out[i * 2] = p[pick[i] * 2];
        out[i * 2 + 1] = p[pick[i] * 2 + 1];
    }
}

static inline gboolean markup_quad_frame(const double c[8], double *w, double *h, double m[6]) {
    const double ux = c[2] - c[0], uy = c[3] - c[1];
    const double vx = c[4] - c[0], vy = c[5] - c[1];
    *w = hypot(ux, uy);
    *h = hypot(vx, vy);
    if (*w < 1e-6 || *h < 1e-6) return FALSE;
    m[0] = ux / *w; m[1] = uy / *w;
    m[2] = vx / *h; m[3] = vy / *h;
    m[4] = c[0];    m[5] = c[1];
    return TRUE;
}

static inline const MarkupSkewQuad *markup_skew_find(const MarkupSkewQuad *items, int n, int page_no,
                                                     const double rect[4]) {
    if (!items || n <= 0) return NULL;
    const double x0 = fmin(rect[0], rect[2]), x1 = fmax(rect[0], rect[2]);
    const double y0 = fmin(rect[1], rect[3]), y1 = fmax(rect[1], rect[3]);
    const double tol = 0.25;
    for (int i = 0; i < n; i++) {
        const MarkupSkewQuad *s = &items[i];
        if (s->page_no != page_no) continue;
        if (fabs(s->bbox[0] - x0) <= tol && fabs(s->bbox[1] - y0) <= tol &&
            fabs(s->bbox[2] - x1) <= tol && fabs(s->bbox[3] - y1) <= tol)
            return s;
    }
    return NULL;
}

#endif
