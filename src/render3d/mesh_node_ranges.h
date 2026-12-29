#ifndef PDFVIEWER_MESH_NODE_RANGES_H
#define PDFVIEWER_MESH_NODE_RANGES_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

typedef struct MeshTriRange {
    uint32_t start;
    uint32_t count;
} MeshTriRange;

static inline int mesh_tri_range_cmp(const void *pa, const void *pb) {
    const MeshTriRange *a = (const MeshTriRange *)pa, *b = (const MeshTriRange *)pb;
    return (a->start > b->start) - (a->start < b->start);
}

static inline int mesh_tri_ranges_disjoint(MeshTriRange *r, size_t n, uint32_t tri_total) {
    size_t m = 0;
    for (size_t i = 0; i < n; ++i) {
        if (r[i].count == 0) continue;
        if ((uint64_t)r[i].start + r[i].count > tri_total) return 0;
        r[m++] = r[i];
    }
    if (m > 1) qsort(r, m, sizeof(*r), mesh_tri_range_cmp);
    for (size_t i = 1; i < m; ++i) {
        if ((uint64_t)r[i - 1].start + r[i - 1].count > r[i].start) return 0;
    }
    return 1;
}

#endif
