#ifndef MC3D_ISOLATED_H
#define MC3D_ISOLATED_H

#include <stddef.h>
#include <stdint.h>

#include "mc3d.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MC3D_ISOLATED_MAGIC 0x4944334Du
#define MC3D_ISOLATED_VERSION 1u

#define MC3D_ISOLATED_MAX_PAYLOAD_BYTES (256u * 1024u * 1024u)

#define MC3D_ISOLATED_MAX_LIGHTS 8u
#define MC3D_ISOLATED_MAX_MATERIALS 2048u
#define MC3D_ISOLATED_MAX_TEX_UNITS 1024u
#define MC3D_ISOLATED_MAX_TEXTURE_SIDE 4096u
#define MC3D_ISOLATED_MAX_ANIM_TRACKS 4096u
#define MC3D_ISOLATED_MAX_ANIM_KEYS (1u << 20)

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint16_t header_size;
    uint8_t ok;
    uint8_t has_view_rotation;
    uint8_t has_normals;
    uint8_t has_texcoords2;
    int32_t format;
    int32_t error_code;
    uint32_t error_len;
    uint32_t vertex_count, triangle_count, point_count, line_count;
    uint32_t line_width_count;
    uint32_t texture_width, texture_height;
    uint32_t tex_unit_count;
    uint32_t material_count, light_count, node_count, view_count;
    uint32_t anim_track_count, anim_key_count;
    int32_t has_default_light;
    float default_light_azimuth, default_light_elevation;
    float unit_mm;
    MC3DFormatInfo info;
} MC3DIsolatedHeader;

#ifdef __cplusplus
static_assert(sizeof(MC3DFormatInfo) == 64, "MC3DFormatInfo: layout inatteso (padding nascosto?)");
static_assert(sizeof(MC3DIsolatedHeader) == 160, "MC3DIsolatedHeader: layout inatteso (padding nascosto?)");
static_assert(offsetof(MC3DIsolatedHeader, info) == 96, "MC3DIsolatedHeader: layout inatteso");
#endif

typedef struct {
    uint64_t positions, indices, colors, normals, points, lines, line_widths, rotation;
    uint64_t texcoords, texture, tex_unit_ids, tex_units, texcoords2;
    uint64_t material_ids, materials, lights, nodes, views, anim_tracks, anim_keys;
    uint64_t total;
} MC3DIsolatedLayout;

uint64_t mc3d_isolated_layout(const MC3DIsolatedHeader *h, MC3DIsolatedLayout *l);

int mc3d_isolated_write(const MC3DScene *scene, MC3DStatus status, const char *message, uint64_t max_payload,
                        int (*write_fn)(const void *data, size_t size, void *user), void *user);

typedef enum {
    MC3D_PARSE_OK = 0,
    MC3D_PARSE_FAILURE = 1,
    MC3D_PARSE_TOO_SHORT = 2,
    MC3D_PARSE_INCONSISTENT = 3,
    MC3D_PARSE_TEXTURE_TOO_LARGE = 4,
    MC3D_PARSE_NO_MEMORY = 5,
} MC3DParseStatus;

typedef struct {
    MC3DParseStatus status;
    int32_t error_code;
    const char *error_text;
    uint32_t error_text_len;
    uint32_t texture_width, texture_height;
    uint32_t tex_unit_fixes;
    uint32_t anim_fixes;
} MC3DParseResult;

void mc3d_isolated_parse(const uint8_t *data, size_t len, MC3DFormat format, uint64_t max_payload,
                         MC3DScene *scene, MC3DParseResult *res);

uint32_t mc3d_tex_units_sanitize(MC3DTexUnit *units, uint32_t unit_count, uint16_t *ids, uint32_t vcount);

#ifdef __cplusplus
}
#endif

#endif
