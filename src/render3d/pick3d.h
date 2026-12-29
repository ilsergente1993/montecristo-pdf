#ifndef PDFVIEWER_PICK3D_H
#define PDFVIEWER_PICK3D_H

#include <stddef.h>
#include <stdint.h>

typedef struct Pick3DView {
    float R[9];
    float c[3];
    float sx, sy, sz;
    float cam;
    float pan[2];
    float w, h;
} Pick3DView;

static inline void pick3d_project(const Pick3DView *v, const float p[3], float out[3]) {
    float dx = p[0] - v->c[0], dy = p[1] - v->c[1], dz = p[2] - v->c[2];
    float x = (v->R[0] * dx + v->R[1] * dy + v->R[2] * dz) * v->sx;
    float y = (v->R[3] * dx + v->R[4] * dy + v->R[5] * dz) * v->sy;
    float z = (v->R[6] * dx + v->R[7] * dy + v->R[8] * dz) * v->sz;

    float wd = v->cam - z;
    if (wd < v->cam * 0.1f) wd = v->cam * 0.1f;
    float pf = v->cam / wd;
    float nx = x * pf + v->pan[0], ny = y * pf + v->pan[1];
    out[0] = (nx + 1.0f) * 0.5f * v->w;
    out[1] = (1.0f - ny) * 0.5f * v->h;
    out[2] = z;
}

static inline int pick3d_triangles(const Pick3DView *v, const float *positions, uint32_t vertex_count,
                                   const uint32_t *indices, uint32_t tri_start, uint32_t tri_count,
                                   float px, float py, float *best_depth) {
    int hit = 0;
    for (uint32_t t = tri_start; t < tri_start + tri_count; ++t) {
        uint32_t i0 = indices[t * 3], i1 = indices[t * 3 + 1], i2 = indices[t * 3 + 2];
        if (i0 >= vertex_count || i1 >= vertex_count || i2 >= vertex_count) continue;
        float a[3], b[3], c[3];
        pick3d_project(v, positions + (size_t)i0 * 3, a);
        pick3d_project(v, positions + (size_t)i1 * 3, b);
        pick3d_project(v, positions + (size_t)i2 * 3, c);

        float d = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1]);
        if (d > -1e-9f && d < 1e-9f) continue;
        float l0 = ((b[1] - c[1]) * (px - c[0]) + (c[0] - b[0]) * (py - c[1])) / d;
        float l1 = ((c[1] - a[1]) * (px - c[0]) + (a[0] - c[0]) * (py - c[1])) / d;
        float l2 = 1.0f - l0 - l1;
        if (l0 < 0.0f || l1 < 0.0f || l2 < 0.0f) continue;
        float z = l0 * a[2] + l1 * b[2] + l2 * c[2];
        if (z > *best_depth) {
            *best_depth = z;
            hit = 1;
        }
    }
    return hit;
}

static inline int pick3d_points(const Pick3DView *v, const float *positions, uint32_t vertex_count,
                                const uint32_t *indices, uint32_t start, uint32_t count,
                                float px, float py, float radius_px, float *best_depth) {
    int hit = 0;
    for (uint32_t k = start; k < start + count; ++k) {
        uint32_t i = indices[k];
        if (i >= vertex_count) continue;
        float a[3];
        pick3d_project(v, positions + (size_t)i * 3, a);
        float dx = a[0] - px, dy = a[1] - py;
        if (dx * dx + dy * dy <= radius_px * radius_px && a[2] > *best_depth) {
            *best_depth = a[2];
            hit = 1;
        }
    }
    return hit;
}

static inline int pick3d_lines(const Pick3DView *v, const float *positions, uint32_t vertex_count,
                               const uint32_t *indices, uint32_t start, uint32_t count,
                               float px, float py, float radius_px, float *best_depth) {
    int hit = 0;
    for (uint32_t k = start; k < start + count; ++k) {
        uint32_t i0 = indices[k * 2], i1 = indices[k * 2 + 1];
        if (i0 >= vertex_count || i1 >= vertex_count) continue;
        float a[3], b[3];
        pick3d_project(v, positions + (size_t)i0 * 3, a);
        pick3d_project(v, positions + (size_t)i1 * 3, b);
        float ex = b[0] - a[0], ey = b[1] - a[1];
        float len2 = ex * ex + ey * ey;
        float s = len2 > 0.0f ? ((px - a[0]) * ex + (py - a[1]) * ey) / len2 : 0.0f;
        if (s < 0.0f) s = 0.0f;
        if (s > 1.0f) s = 1.0f;
        float qx = a[0] + s * ex - px, qy = a[1] + s * ey - py;
        float z = a[2] + s * (b[2] - a[2]);
        if (qx * qx + qy * qy <= radius_px * radius_px && z > *best_depth) {
            *best_depth = z;
            hit = 1;
        }
    }
    return hit;
}

#endif
