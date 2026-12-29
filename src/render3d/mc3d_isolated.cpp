#include "mc3d_isolated.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "u3d_anim.h"

static_assert(sizeof(MC3DAnimTrack) == sizeof(U3DAnimTrack), "MC3DAnimTrack and U3DAnimTrack must match");
static_assert(sizeof(MC3DAnimKey) == sizeof(U3DAnimKey), "MC3DAnimKey and U3DAnimKey must match");
static_assert(offsetof(MC3DAnimTrack, rest_world) == offsetof(U3DAnimTrack, rest_world), "MC3DAnimTrack and U3DAnimTrack must match");

static int header_has_texture(const MC3DIsolatedHeader *h) {
    return h->texture_width > 0 && h->texture_height > 0;
}

extern "C" uint64_t mc3d_isolated_layout(const MC3DIsolatedHeader *h, MC3DIsolatedLayout *l) {
    const uint64_t vc = h->vertex_count;
    const int tex = header_has_texture(h);
    uint64_t off = 0;
    l->positions = off;    off += 3ull * sizeof(float) * vc;
    l->indices = off;      off += 3ull * sizeof(uint32_t) * h->triangle_count;
    l->colors = off;       off += 3ull * vc;
    l->normals = off;      off += h->has_normals ? 3ull * sizeof(float) * vc : 0;
    l->points = off;       off += (uint64_t)sizeof(uint32_t) * h->point_count;
    l->lines = off;        off += 2ull * sizeof(uint32_t) * h->line_count;
    l->line_widths = off;  off += (uint64_t)sizeof(float) * h->line_width_count;
    l->rotation = off;     off += h->has_view_rotation ? 9ull * sizeof(float) : 0;
    l->texcoords = off;    off += tex ? 2ull * sizeof(float) * vc : 0;
    l->texture = off;      off += tex ? 4ull * h->texture_width * h->texture_height : 0;
    l->tex_unit_ids = off; off += tex ? 2ull * sizeof(uint16_t) * vc : 0;
    l->tex_units = off;    off += tex ? (uint64_t)sizeof(MC3DTexUnit) * h->tex_unit_count : 0;
    l->texcoords2 = off;   off += (tex && h->has_texcoords2) ? 2ull * sizeof(float) * vc : 0;
    l->material_ids = off; off += h->material_count ? (uint64_t)sizeof(uint16_t) * vc : 0;
    l->materials = off;    off += (uint64_t)sizeof(MC3DMaterial) * h->material_count;
    l->lights = off;       off += (uint64_t)sizeof(MC3DLight) * h->light_count;
    l->nodes = off;        off += (uint64_t)sizeof(MC3DNode) * h->node_count;
    l->views = off;        off += (uint64_t)sizeof(MC3DView) * h->view_count;
    l->anim_tracks = off;  off += (uint64_t)sizeof(MC3DAnimTrack) * h->anim_track_count;
    l->anim_keys = off;    off += (uint64_t)sizeof(MC3DAnimKey) * h->anim_key_count;
    l->total = off;
    return off;
}

static void header_base(MC3DIsolatedHeader *h, const MC3DScene *s) {
    std::memset(h, 0, sizeof(*h));
    h->magic = MC3D_ISOLATED_MAGIC;
    h->version = MC3D_ISOLATED_VERSION;
    h->header_size = (uint16_t)sizeof(*h);
    h->format = s->format;
    h->has_default_light = s->has_default_light ? 1 : 0;
    h->default_light_azimuth = s->default_light_azimuth;
    h->default_light_elevation = s->default_light_elevation;
    h->info = s->info;
}

static int write_failure(MC3DIsolatedHeader *h, MC3DStatus status, const char *message,
                         int (*write_fn)(const void *, size_t, void *), void *user) {
    const size_t mlen = message ? std::strlen(message) : 0;
    h->ok = 0;
    h->error_code = (int32_t)(status == MC3D_OK ? MC3D_ERR_INTERNAL : status);
    h->error_len = (uint32_t)mlen;
    return write_fn(h, sizeof(*h), user) && (!mlen || write_fn(message, mlen, user));
}

extern "C" int mc3d_isolated_write(const MC3DScene *s, MC3DStatus status, const char *message, uint64_t max_payload,
                                   int (*write_fn)(const void *, size_t, void *), void *user) {
    MC3DIsolatedHeader h;
    header_base(&h, s);
    if (status != MC3D_OK) return write_failure(&h, status, message, write_fn, user);

    const int tex = s->texcoords && s->texture_rgba && s->texture_width && s->texture_height && s->tex_units
                 && s->tex_unit_ids && s->tex_unit_count;
    const int mats = s->material_ids && s->materials && s->material_count;
    const int anim = s->anim_tracks && s->anim_keys && s->anim_track_count && s->anim_key_count;
    h.ok = 1;
    h.error_code = MC3D_OK;
    h.has_view_rotation = s->has_view_rotation ? 1 : 0;
    h.has_normals = s->normals ? 1 : 0;
    h.vertex_count = s->vertex_count;
    h.triangle_count = s->triangle_count;
    h.point_count = s->point_indices ? s->point_count : 0;
    h.line_count = s->line_indices ? s->line_count : 0;
    h.line_width_count = (s->line_widths && h.line_count) ? h.line_count : 0;
    if (tex) {
        h.texture_width = s->texture_width;
        h.texture_height = s->texture_height;
        h.tex_unit_count = s->tex_unit_count;
        h.has_texcoords2 = s->texcoords2 ? 1 : 0;
    }
    h.material_count = mats ? s->material_count : 0;
    h.light_count = s->lights ? (s->light_count <= MC3D_ISOLATED_MAX_LIGHTS ? s->light_count : MC3D_ISOLATED_MAX_LIGHTS) : 0;
    h.node_count = s->nodes ? s->node_count : 0;
    h.view_count = s->views ? s->view_count : 0;
    if (anim) {
        h.anim_track_count = s->anim_track_count;
        h.anim_key_count = s->anim_key_count;
    }
    h.unit_mm = s->unit_mm;

    MC3DIsolatedLayout lay;

    if (mc3d_isolated_layout(&h, &lay) > max_payload) h.has_normals = 0;
    if (mc3d_isolated_layout(&h, &lay) > max_payload) h.material_count = 0;
    if (mc3d_isolated_layout(&h, &lay) > max_payload) {
        char msg[200];
        std::snprintf(msg, sizeof(msg),
                      "the model is too large for the preview (%u vertices, %u triangles: over the limit of %u MiB)",
                      s->vertex_count, s->triangle_count, (unsigned)(max_payload / (1024u * 1024u)));
        MC3DIsolatedHeader f;
        header_base(&f, s);
        return write_failure(&f, MC3D_ERR_LIMIT_EXCEEDED, msg, write_fn, user);
    }

    const uint64_t vc = h.vertex_count;
    int ok = write_fn(&h, sizeof(h), user);
    auto put = [&](const void *p, uint64_t n) {
        if (ok && n) ok = write_fn(p, (size_t)n, user);
    };
    put(s->positions, 12 * vc);
    put(s->indices, 12ull * h.triangle_count);
    if (s->colors) {
        put(s->colors, 3 * vc);
    } else {

        static const uint8_t white[3 * 256] = {
#define W8 255, 255, 255, 255, 255, 255, 255, 255
#define W64 W8, W8, W8, W8, W8, W8, W8, W8
            W64, W64, W64, W64, W64, W64, W64, W64, W64, W64, W64, W64
#undef W64
#undef W8
        };
        for (uint64_t left = 3 * vc; ok && left;) {
            uint64_t n = left < sizeof(white) ? left : sizeof(white);
            put(white, n);
            left -= n;
        }
    }
    if (h.has_normals) put(s->normals, 12 * vc);
    put(s->point_indices, 4ull * h.point_count);
    put(s->line_indices, 8ull * h.line_count);
    put(s->line_widths, 4ull * h.line_width_count);
    if (h.has_view_rotation) put(s->view_rotation, sizeof(s->view_rotation));
    if (tex) {
        put(s->texcoords, 8 * vc);
        put(s->texture_rgba, 4ull * h.texture_width * h.texture_height);
        put(s->tex_unit_ids, 4 * vc);
        put(s->tex_units, (uint64_t)sizeof(MC3DTexUnit) * h.tex_unit_count);
        if (h.has_texcoords2) put(s->texcoords2, 8 * vc);
    }
    if (h.material_count) {
        put(s->material_ids, 2 * vc);
        put(s->materials, (uint64_t)sizeof(MC3DMaterial) * h.material_count);
    }
    put(s->lights, (uint64_t)sizeof(MC3DLight) * h.light_count);
    put(s->nodes, (uint64_t)sizeof(MC3DNode) * h.node_count);
    put(s->views, (uint64_t)sizeof(MC3DView) * h.view_count);
    put(s->anim_tracks, (uint64_t)sizeof(MC3DAnimTrack) * h.anim_track_count);
    put(s->anim_keys, (uint64_t)sizeof(MC3DAnimKey) * h.anim_key_count);
    return ok;
}

extern "C" uint32_t mc3d_tex_units_sanitize(MC3DTexUnit *units, uint32_t unit_count, uint16_t *ids, uint32_t vcount) {
    uint8_t valid[MC3D_ISOLATED_MAX_TEX_UNITS];
    uint32_t fixes = 0;
    if (unit_count > MC3D_ISOLATED_MAX_TEX_UNITS) unit_count = MC3D_ISOLATED_MAX_TEX_UNITS;
    for (uint32_t i = 0; i < unit_count; i++) {
        MC3DTexUnit *u = &units[i];
        const float *r = u->rect;
        int ok = i > 0 && u->blend <= MC3D_TEX_BLEND_BLEND;
        for (int k = 0; k < 4 && ok; k++)
            if (!(r[k] >= 0.0f && r[k] <= 1.0f)) ok = 0;
        if (ok && !(r[2] > 0.0f && r[3] > 0.0f && r[0] + r[2] <= 1.0001f && r[1] + r[3] <= 1.0001f)) ok = 0;
        if (ok && !(u->blend_factor <= 1.0f && u->blend_factor >= -1.0f)) ok = 0;
        if (ok) {
            u->repeat_u = u->repeat_u ? 1 : 0;
            u->repeat_v = u->repeat_v ? 1 : 0;
            if (u->blend_factor < 0.0f) u->blend_factor = -1.0f;
        } else if (i > 0) {
            fixes++;
        }
        valid[i] = (uint8_t)ok;
    }
    for (uint64_t k = 0; k < 2ull * vcount; k++) {
        uint16_t id = ids[k];
        if (id == 0) continue;
        if (id >= unit_count || !valid[id]) {
            ids[k] = 0;
            fixes++;
        }
    }
    return fixes;
}

static void take_independent(MC3DScene *s, const MC3DIsolatedHeader *h) {
    s->info = h->info;
    s->has_default_light = h->has_default_light ? 1 : 0;
    s->default_light_azimuth = h->default_light_azimuth;
    s->default_light_elevation = h->default_light_elevation;
}

static int32_t known_failure(int32_t code) {
    switch (code) {
        case MC3D_ERR_NO_GEOMETRY:
        case MC3D_ERR_OUT_OF_MEMORY:
        case MC3D_ERR_LIMIT_EXCEEDED:
        case MC3D_ERR_UNSUPPORTED_FORMAT:
            return code;
        default:
            return MC3D_ERR_UNREADABLE;
    }
}

extern "C" void mc3d_isolated_parse(const uint8_t *data, size_t len, MC3DFormat format, uint64_t max_payload,
                                    MC3DScene *s, MC3DParseResult *res) {
    std::memset(res, 0, sizeof(*res));
    mc3d_scene_init(s, format);
    if (!data || len < sizeof(MC3DIsolatedHeader)) {
        res->status = MC3D_PARSE_TOO_SHORT;
        return;
    }
    MC3DIsolatedHeader h;
    std::memcpy(&h, data, sizeof(h));
    if (h.magic != MC3D_ISOLATED_MAGIC || h.version != MC3D_ISOLATED_VERSION || h.header_size != sizeof(h)
        || h.format != (int32_t)format) {
        res->status = MC3D_PARSE_INCONSISTENT;
        return;
    }
    const uint8_t *p = data + sizeof(h);
    const size_t plen = len - sizeof(h);
    take_independent(s, &h);

    if (!h.ok) {
        res->status = MC3D_PARSE_FAILURE;
        res->error_code = known_failure(h.error_code);
        if (h.error_len > 0 && h.error_len <= plen) {
            res->error_text = (const char *)p;
            res->error_text_len = h.error_len;
        }
        return;
    }

    const int tex = header_has_texture(&h);
    if (tex && (h.texture_width > MC3D_ISOLATED_MAX_TEXTURE_SIDE || h.texture_height > MC3D_ISOLATED_MAX_TEXTURE_SIDE)) {
        res->status = MC3D_PARSE_TEXTURE_TOO_LARGE;
        res->texture_width = h.texture_width;
        res->texture_height = h.texture_height;
        return;
    }

    const int counts_ok = h.material_count <= MC3D_ISOLATED_MAX_MATERIALS && h.light_count <= MC3D_ISOLATED_MAX_LIGHTS
        && h.tex_unit_count <= MC3D_ISOLATED_MAX_TEX_UNITS
        && (tex ? h.tex_unit_count >= 2 : (h.tex_unit_count == 0 && !h.has_texcoords2))
        && h.anim_track_count <= MC3D_ISOLATED_MAX_ANIM_TRACKS && h.anim_key_count <= MC3D_ISOLATED_MAX_ANIM_KEYS
        && (h.anim_track_count == 0) == (h.anim_key_count == 0)
        && (h.line_width_count == 0 || h.line_width_count == h.line_count);
    MC3DIsolatedLayout lay;
    const uint64_t expected = mc3d_isolated_layout(&h, &lay);
    if (!counts_ok || expected > max_payload || (uint64_t)plen != expected) {
        res->status = MC3D_PARSE_INCONSISTENT;
        return;
    }

    bool alloc_ok = true;
    auto take = [&](uint64_t off, uint64_t next) -> void * {
        const uint64_t n = next - off;
        if (!n) return NULL;
        void *b = malloc((size_t)n);
        if (!b) { alloc_ok = false; return NULL; }
        std::memcpy(b, p + off, (size_t)n);
        return b;
    };
    s->positions = (float *)take(lay.positions, lay.indices);
    s->indices = (uint32_t *)take(lay.indices, lay.colors);
    s->colors = (uint8_t *)take(lay.colors, lay.normals);
    s->normals = (float *)take(lay.normals, lay.points);
    s->point_indices = (uint32_t *)take(lay.points, lay.lines);
    s->line_indices = (uint32_t *)take(lay.lines, lay.line_widths);
    s->line_widths = (float *)take(lay.line_widths, lay.rotation);
    if (h.has_view_rotation) std::memcpy(s->view_rotation, p + lay.rotation, sizeof(s->view_rotation));
    s->texcoords = (float *)take(lay.texcoords, lay.texture);
    s->texture_rgba = (uint8_t *)take(lay.texture, lay.tex_unit_ids);
    s->tex_unit_ids = (uint16_t *)take(lay.tex_unit_ids, lay.tex_units);
    s->tex_units = (MC3DTexUnit *)take(lay.tex_units, lay.texcoords2);
    s->texcoords2 = (float *)take(lay.texcoords2, lay.material_ids);
    s->material_ids = (uint16_t *)take(lay.material_ids, lay.materials);
    s->materials = (MC3DMaterial *)take(lay.materials, lay.lights);
    s->lights = (MC3DLight *)take(lay.lights, lay.nodes);
    s->nodes = (MC3DNode *)take(lay.nodes, lay.views);
    s->views = (MC3DView *)take(lay.views, lay.anim_tracks);
    s->anim_tracks = (MC3DAnimTrack *)take(lay.anim_tracks, lay.anim_keys);
    s->anim_keys = (MC3DAnimKey *)take(lay.anim_keys, lay.total);
    if (!alloc_ok) {
        mc3d_free(s);
        mc3d_scene_init(s, format);
        take_independent(s, &h);
        res->status = MC3D_PARSE_NO_MEMORY;
        return;
    }

    s->vertex_count = h.vertex_count;
    s->triangle_count = h.triangle_count;
    s->point_count = h.point_count;
    s->line_count = h.line_count;
    s->has_view_rotation = h.has_view_rotation ? 1 : 0;
    if (tex) {
        s->texture_width = h.texture_width;
        s->texture_height = h.texture_height;
        s->tex_unit_count = h.tex_unit_count;
    }
    s->material_count = h.material_count;
    s->light_count = h.light_count;
    s->node_count = h.node_count;
    s->view_count = h.view_count;

    s->unit_mm = (h.unit_mm > 0.0f && h.unit_mm < 1.0e9f) ? h.unit_mm : 0.0f;

    for (uint32_t i = 0; i < s->node_count; i++) s->nodes[i].name[sizeof(s->nodes[i].name) - 1] = '\0';
    for (uint32_t i = 0; i < s->view_count; i++) s->views[i].name[sizeof(s->views[i].name) - 1] = '\0';

    if (s->tex_units && s->tex_unit_ids)
        res->tex_unit_fixes = mc3d_tex_units_sanitize(s->tex_units, s->tex_unit_count, s->tex_unit_ids, s->vertex_count);

    if (s->anim_tracks && s->anim_keys) {
        res->anim_fixes = u3d_anim_sanitize(reinterpret_cast<U3DAnimTrack *>(s->anim_tracks), h.anim_track_count,
                                            reinterpret_cast<const U3DAnimKey *>(s->anim_keys), h.anim_key_count,
                                            h.node_count);
        uint32_t alive = 0;
        for (uint32_t i = 0; i < h.anim_track_count; i++)
            if (s->anim_tracks[i].key_count) alive++;
        if (alive) {
            s->anim_track_count = h.anim_track_count;
            s->anim_key_count = h.anim_key_count;
        } else {
            free(s->anim_tracks); s->anim_tracks = NULL;
            free(s->anim_keys); s->anim_keys = NULL;
        }
    }
    mc3d_scene_compute_bbox(s);
    res->status = MC3D_PARSE_OK;
}
