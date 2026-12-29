#ifndef PDFVIEWER_MESH_INDEX_GUARD_H
#define PDFVIEWER_MESH_INDEX_GUARD_H

#include <stddef.h>
#include <stdint.h>

static inline size_t mesh_index_guard(uint32_t *idx, size_t count, unsigned per_prim, uint32_t vertex_count) {
    size_t fixed = 0;
    if (!idx || per_prim == 0) return 0;
    for (size_t p = 0; p < count; ++p) {
        uint32_t *prim = idx + p * per_prim;
        int bad = 0;
        for (unsigned k = 0; k < per_prim; ++k)
            if (prim[k] >= vertex_count) bad = 1;
        if (!bad) continue;
        for (unsigned k = 0; k < per_prim; ++k) prim[k] = 0;
        ++fixed;
    }
    return fixed;
}

static inline int mesh_range_ok(uint32_t start, uint32_t count, uint64_t total) {
    return (uint64_t)start + count <= total;
}

static inline uint32_t mesh_preview_step(uint32_t count, uint32_t max_draw) {
    if (max_draw == 0 || count <= max_draw) return 1;
    return (uint32_t)(((uint64_t)count + max_draw - 1) / max_draw);
}

#endif
