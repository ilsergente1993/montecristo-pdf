#ifndef PDFVIEWER_OPTIMIZE_OPTIONS_H
#define PDFVIEWER_OPTIMIZE_OPTIONS_H

#ifdef __cplusplus
extern "C" {
#endif

#include <string.h>

#include "../core/optimize_types.h"

static inline int optimize_options_removes_content(const OptimizeOptions *o) {
    return o->drop_metadata || o->drop_image_metadata || o->drop_thumbnails || o->drop_structure
        || o->drop_attachments || o->drop_javascript || o->drop_attachment_annots || o->drop_associated_files
        || o->drop_uri_actions || o->drop_launch_actions || o->drop_submit_actions || o->drop_remote_gotos
        || o->drop_embedded_gotos || o->drop_multimedia || o->drop_xfa || o->reencode_images || o->drop_info
        || o->drop_comment_authors || o->drop_private_data;
}

static inline OptimizeOptions optimize_options_default(void) {
    OptimizeOptions o;
    memset(&o, 0, sizeof o);
    o.remove_unused = 1;
    o.compress_streams = 1;
    o.object_streams = 1;
    o.clean_content = 1;
    o.images = 0;
    o.image_preset = OPTIMIZE_IMAGES_MEDIUM;
    o.subset_fonts = 1;
    o.drop_metadata = 0;
    o.drop_image_metadata = 0;
    o.drop_thumbnails = 0;
    o.drop_structure = 0;
    o.drop_attachments = 0;
    o.drop_javascript = 0;
    o.rasterize = 0;
    o.raster_preset = OPTIMIZE_IMAGES_MEDIUM;
    return o;
}

static inline int optimize_should_replace(const OptimizeOptions *o, long long before, long long after) {
    return after > 0 && (after < before || o->rasterize || optimize_options_removes_content(o));
}

static inline void optimize_options_add_secure(OptimizeOptions *o) {
    o->drop_javascript = o->drop_xfa = 1;
    o->drop_attachments = o->drop_attachment_annots = o->drop_associated_files = 1;
    o->drop_uri_actions = o->drop_launch_actions = o->drop_submit_actions = 1;
    o->drop_remote_gotos = o->drop_embedded_gotos = o->drop_multimedia = 1;
    o->reencode_images = 1;
}

static inline void optimize_options_add_anonymous(OptimizeOptions *o) {
    o->remove_unused = 1;
    o->drop_info = o->drop_metadata = o->drop_image_metadata = 1;
    o->drop_comment_authors = o->drop_private_data = o->drop_thumbnails = 1;
    o->drop_attachments = o->drop_attachment_annots = o->drop_associated_files = 1;
}

static inline void optimize_options_add_light(OptimizeOptions *o) {
    o->remove_unused = o->compress_streams = o->object_streams = o->clean_content = 1;
    o->subset_fonts = 1;
    o->images = 1;
    o->image_preset = OPTIMIZE_IMAGES_MEDIUM;
    o->drop_thumbnails = o->drop_private_data = 1;
}

static inline void optimize_options_add_locked(OptimizeOptions *o) {
    o->rasterize = 1;
    o->drop_javascript = 1;
    o->drop_attachments = o->drop_attachment_annots = o->drop_associated_files = 1;
}

typedef enum {
    OPTIMIZE_PRESET_SECURE,
    OPTIMIZE_PRESET_ANONYMOUS,
    OPTIMIZE_PRESET_LIGHT,
    OPTIMIZE_PRESET_LOCKED,
    OPTIMIZE_PRESET_N
} OptimizePreset;

static inline void optimize_options_add_preset(OptimizeOptions *o, int preset) {
    switch (preset) {
        case OPTIMIZE_PRESET_SECURE: optimize_options_add_secure(o); break;
        case OPTIMIZE_PRESET_ANONYMOUS: optimize_options_add_anonymous(o); break;
        case OPTIMIZE_PRESET_LIGHT: optimize_options_add_light(o); break;
        case OPTIMIZE_PRESET_LOCKED: optimize_options_add_locked(o); break;
        default: break;
    }
}

static inline int optimize_options_has_preset(const OptimizeOptions *o, int preset) {
    OptimizeOptions with = *o;
    optimize_options_add_preset(&with, preset);
    return memcmp(&with, o, sizeof with) == 0;
}

static inline void optimize_options_remove_preset(OptimizeOptions *o, int preset) {
    int held[OPTIMIZE_PRESET_N];
    for (int p = 0; p < OPTIMIZE_PRESET_N; p++) held[p] = p != preset && optimize_options_has_preset(o, p);
    OptimizeOptions mine;
    memset(&mine, 0, sizeof mine);
    optimize_options_add_preset(&mine, preset);
    OptimizeOptions def = optimize_options_default();

    int *v = (int *)o;
    const int *m = (const int *)&mine, *d = (const int *)&def;
    for (size_t i = 0; i < sizeof *o / sizeof(int); i++)
        if (m[i] && !d[i]) v[i] = 0;
    for (int p = 0; p < OPTIMIZE_PRESET_N; p++)
        if (held[p]) optimize_options_add_preset(o, p);
}

static inline void optimize_image_preset_values(int preset, int *dpi, int *jpeg_quality) {
    switch (preset) {
        case OPTIMIZE_IMAGES_HIGH: *dpi = 300; *jpeg_quality = 85; break;
        case OPTIMIZE_IMAGES_LOW: *dpi = 96; *jpeg_quality = 60; break;
        default: *dpi = 150; *jpeg_quality = 75; break;
    }
}

static inline double optimize_raster_estimate_bytes(double area_pt2, int pages, int preset, double *lo, double *hi) {
    int dpi, quality;
    optimize_image_preset_values(preset, &dpi, &quality);
    double px = area_pt2 * ((double)dpi / 72.0) * ((double)dpi / 72.0);

    double k_lo = quality >= 85 ? 0.041 : 0.050;
    double k_hi = quality >= 85 ? 0.60 : quality >= 75 ? 0.45 : 0.35;
    double overhead = 2048.0 * (pages > 0 ? pages : 0);
    double l = px * k_lo + overhead, h = px * k_hi + overhead;
    if (lo) *lo = l;
    if (hi) *hi = h;

    return l + (h - l) * 0.15;
}

#ifdef __cplusplus
}
#endif

#endif
