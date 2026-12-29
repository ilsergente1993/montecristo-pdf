#ifndef PDFVIEWER_MESH_MEASURE_H
#define PDFVIEWER_MESH_MEASURE_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

static inline double mesh_volume(const float *positions, uint32_t vertex_count,
                                 const uint32_t *indices, uint32_t tri_start, uint32_t tri_count) {
    double sum = 0.0;
    for (uint32_t t = tri_start; t < tri_start + tri_count; ++t) {
        uint32_t i0 = indices[(size_t)t * 3], i1 = indices[(size_t)t * 3 + 1], i2 = indices[(size_t)t * 3 + 2];
        if (i0 >= vertex_count || i1 >= vertex_count || i2 >= vertex_count) continue;
        const float *a = positions + (size_t)i0 * 3, *b = positions + (size_t)i1 * 3, *c = positions + (size_t)i2 * 3;
        double cx = (double)b[1] * c[2] - (double)b[2] * c[1];
        double cy = (double)b[2] * c[0] - (double)b[0] * c[2];
        double cz = (double)b[0] * c[1] - (double)b[1] * c[0];
        sum += a[0] * cx + a[1] * cy + a[2] * cz;
    }
    sum /= 6.0;
    return sum < 0.0 ? -sum : sum;
}

static inline double mesh_area(const float *positions, uint32_t vertex_count,
                               const uint32_t *indices, uint32_t tri_start, uint32_t tri_count) {
    double sum = 0.0;
    for (uint32_t t = tri_start; t < tri_start + tri_count; ++t) {
        uint32_t i0 = indices[(size_t)t * 3], i1 = indices[(size_t)t * 3 + 1], i2 = indices[(size_t)t * 3 + 2];
        if (i0 >= vertex_count || i1 >= vertex_count || i2 >= vertex_count) continue;
        const float *a = positions + (size_t)i0 * 3, *b = positions + (size_t)i1 * 3, *c = positions + (size_t)i2 * 3;
        double ux = (double)b[0] - a[0], uy = (double)b[1] - a[1], uz = (double)b[2] - a[2];
        double vx = (double)c[0] - a[0], vy = (double)c[1] - a[1], vz = (double)c[2] - a[2];
        double cx = uy * vz - uz * vy, cy = uz * vx - ux * vz, cz = ux * vy - uy * vx;
        sum += 0.5 * sqrt(cx * cx + cy * cy + cz * cz);
    }
    return sum;
}

typedef struct {
    double mm_per_unit;
    const char *length, *area, *volume;
} MeasureUnit;

static inline MeasureUnit measure_unit_for_mm(double max_len_mm) {
    static const MeasureUnit units[] = {
        { 0.001, "\u00b5m", "\u00b5m\u00b2", "\u00b5m\u00b3" },
        { 1.0, "mm", "mm\u00b2", "mm\u00b3" },
        { 1000.0, "m", "m\u00b2", "m\u00b3" },
        { 1000000.0, "km", "km\u00b2", "km\u00b3" },
    };
    if (!(max_len_mm > 0.0) || !isfinite(max_len_mm)) return units[1];
    if (max_len_mm < 1.0) return units[0];
    if (max_len_mm < 1000.0) return units[1];
    if (max_len_mm < 1000000.0) return units[2];
    return units[3];
}

#endif
