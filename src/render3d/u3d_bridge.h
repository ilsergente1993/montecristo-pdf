#ifndef U3D_BRIDGE_H
#define U3D_BRIDGE_H

#include <stddef.h>
#include <stdint.h>

#include "texture_atlas_pack.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char name[128];
    uint32_t node_id;
    int32_t parent_id;
    uint32_t tri_start;
    uint32_t tri_count;
    uint32_t point_start;
    uint32_t point_count;
    uint32_t line_start;
    uint32_t line_count;
    float bbox_min[3];
    float bbox_max[3];
    uint8_t visible;
} U3DNode;

typedef struct {
    char name[128];
    float rotation[9];

    float fov;
    int has_rotation;

    float position[3];
    int has_position;
} U3DView;

typedef struct {

    float rect[4];
    uint8_t repeat_u;
    uint8_t repeat_v;
    uint8_t blend;
    uint8_t pad;

    float blend_factor;
} U3DTexUnit;

#define U3D_MAX_TEX_UNITS 1024

typedef struct {
    float diffuse[3];
    float ambient[3];
    float specular[3];
    float emissive[3];

    float reflectivity;
    float opacity;

    uint8_t transparent;
    uint8_t pad[3];
} U3DMaterial;

#define U3D_MAX_LIGHTS 8

#define U3D_MAX_PAYLOAD_BYTES (256u * 1024u * 1024u)

typedef struct {
    uint8_t type;
    uint8_t specular;
    uint8_t spot_decay;
    uint8_t pad;
    float color[3];
    float intensity;
    float attenuation[3];
    float spot_cutoff;
    float spot_exponent;
    float position[3];
    float direction[3];
} U3DLight;

typedef struct {
    float time;
    float location[3];
    float rotation[4];
    float scale[3];
} U3DAnimKey;

typedef struct {
    uint32_t node_id;
    uint32_t key_start;
    uint32_t key_count;

    float time_scale;
    uint8_t loop;
    uint8_t playing;
    uint8_t pad[2];

    float rest_world[16];
} U3DAnimTrack;

#define U3D_MAX_ANIM_TRACKS 4096
#define U3D_MAX_ANIM_KEYS (1u << 20)

typedef struct {
    float *positions;
    uint32_t *indices;

    uint8_t *colors;
    uint32_t vertex_count;
    uint32_t triangle_count;

    float *texcoords;

    uint8_t *texture_rgba;
    uint32_t texture_width, texture_height;

    U3DTexUnit *tex_units;
    uint32_t tex_unit_count;
    uint16_t *tex_unit_ids;

    float *texcoords2;

    uint32_t *point_indices;
    uint32_t point_count;
    uint32_t *line_indices;
    uint32_t line_count;

    U3DNode *nodes;
    uint32_t node_count;

    U3DView *views;
    uint32_t view_count;

    float view_rotation[9];
    int has_view_rotation;

    float light_azimuth, light_elevation;
    int has_light;

    uint32_t ecma_file_version;
    uint64_t ecma_declared_file_size;
    int has_file_header;

    float unit_mm;

    float *normals;

    uint16_t *material_ids;
    U3DMaterial *materials;
    uint32_t material_count;

    U3DLight lights[U3D_MAX_LIGHTS];
    uint32_t light_count;

    U3DAnimTrack *anim_tracks;
    uint32_t anim_track_count;
    U3DAnimKey *anim_keys;
    uint32_t anim_key_count;

    uint32_t proprietary_mesh_count;
} U3DMesh;

int u3d_load_first_mesh(const unsigned char *data, size_t size, U3DMesh *out, char **error_out);

int u3d_load_first_mesh_ex(const unsigned char *data, size_t size, const char *base_dir, U3DMesh *out, char **error_out);

void u3d_free_mesh(U3DMesh *mesh);

int u3d_bridge_was_used(void);

#ifdef __cplusplus
}
#endif

#endif
