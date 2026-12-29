#ifndef MESH_DUP_H
#define MESH_DUP_H

#include <glib.h>
#include <string.h>
#include "../core/result.h"

#ifndef MESH_DUP_ALLOC
#define MESH_DUP_ALLOC(len) g_try_malloc(len)
#endif
#ifndef MESH_DUP_FREE
#define MESH_DUP_FREE g_free
#endif

static inline void *mesh_try_dup(const void *src, gsize len, gboolean *failed) {
    if (!src || !len) return NULL;
    void *p = MESH_DUP_ALLOC(len);
    if (!p) {
        *failed = TRUE;
        return NULL;
    }
    memcpy(p, src, len);
    return p;
}

static inline void *mesh_try_fill(gsize len, guint8 byte, gboolean *failed) {
    void *p = MESH_DUP_ALLOC(len);
    if (p) memset(p, byte, len);
    else *failed = TRUE;
    return p;
}

static inline void mesh_result_drop_buffers(Result *r) {
    g_clear_pointer(&r->mesh_positions, MESH_DUP_FREE);
    g_clear_pointer(&r->mesh_indices, MESH_DUP_FREE);
    g_clear_pointer(&r->mesh_colors, MESH_DUP_FREE);
    g_clear_pointer(&r->mesh_point_indices, MESH_DUP_FREE);
    g_clear_pointer(&r->mesh_line_indices, MESH_DUP_FREE);
    g_clear_pointer(&r->mesh_line_widths, MESH_DUP_FREE);
    g_clear_pointer(&r->mesh_nodes, MESH_DUP_FREE);
    g_clear_pointer(&r->mesh_views, MESH_DUP_FREE);
    g_clear_pointer(&r->mesh_texcoords, MESH_DUP_FREE);
    g_clear_pointer(&r->mesh_texture_rgba, MESH_DUP_FREE);
    g_clear_pointer(&r->mesh_tex_units, MESH_DUP_FREE);
    g_clear_pointer(&r->mesh_tex_unit_ids, MESH_DUP_FREE);
    g_clear_pointer(&r->mesh_texcoords2, MESH_DUP_FREE);
    r->mesh_tex_unit_count = 0;
    g_clear_pointer(&r->mesh_anim_tracks, MESH_DUP_FREE);
    g_clear_pointer(&r->mesh_anim_keys, MESH_DUP_FREE);
    r->mesh_anim_track_count = r->mesh_anim_key_count = 0;
    g_clear_pointer(&r->mesh_normals, MESH_DUP_FREE);
    g_clear_pointer(&r->mesh_material_ids, MESH_DUP_FREE);
    g_clear_pointer(&r->mesh_materials, MESH_DUP_FREE);
    r->mesh_vertex_count = r->mesh_triangle_count = 0;
    r->mesh_point_count = r->mesh_line_count = 0;
    r->mesh_node_count = r->mesh_view_count = 0;
    r->mesh_texture_width = r->mesh_texture_height = 0;
    r->mesh_material_count = 0;
    r->mesh_light_count = 0;
    r->mesh_proprietary_count = 0;
    r->mesh_has_view_rotation = FALSE;
}

#endif
