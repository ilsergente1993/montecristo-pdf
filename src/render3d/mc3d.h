#ifndef MC3D_H
#define MC3D_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MC3D_API_VERSION 1u

typedef enum {
    MC3D_FORMAT_UNKNOWN = 0,
    MC3D_FORMAT_PRC = 1,
    MC3D_FORMAT_U3D = 2,
} MC3DFormat;

typedef enum {
    MC3D_OK = 0,
    MC3D_ERR_INVALID_ARGUMENT = 1,
    MC3D_ERR_UNSUPPORTED_FORMAT = 2,
    MC3D_ERR_UNREADABLE = 3,
    MC3D_ERR_NO_GEOMETRY = 4,
    MC3D_ERR_OUT_OF_MEMORY = 5,
    MC3D_ERR_LIMIT_EXCEEDED = 6,
    MC3D_ERR_INTERNAL = 7,
} MC3DStatus;

#define MC3D_ERROR_MESSAGE_MAX 1024

typedef struct {
    int32_t code;
    char message[MC3D_ERROR_MESSAGE_MAX];
} MC3DError;

typedef struct {
    uint32_t struct_size;

    const char *base_dir;
} MC3DOptions;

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
} MC3DNode;

typedef struct {
    char name[128];
    float rotation[9];
    float fov;
    int32_t has_rotation;
    int32_t has_camera;
    int32_t is_orthographic;
    float position[3];
    float target[3];
    float up[3];
    float ortho_scale;
    int32_t has_center;
    float center[3];
} MC3DView;

typedef struct {
    float diffuse[3];
    float ambient[3];
    float specular[3];
    float emissive[3];
    float reflectivity;
    float opacity;
    uint8_t transparent;
    uint8_t pad[3];
} MC3DMaterial;

#define MC3D_LIGHT_AMBIENT 0
#define MC3D_LIGHT_DIRECTIONAL 1
#define MC3D_LIGHT_POINT 2
#define MC3D_LIGHT_SPOT 3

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
} MC3DLight;

#define MC3D_TEX_BLEND_MULTIPLY 0
#define MC3D_TEX_BLEND_ADD 1
#define MC3D_TEX_BLEND_REPLACE 2
#define MC3D_TEX_BLEND_BLEND 3

typedef struct {
    float rect[4];
    uint8_t repeat_u;
    uint8_t repeat_v;
    uint8_t blend;
    uint8_t pad;
    float blend_factor;
} MC3DTexUnit;

typedef struct {
    float time;
    float location[3];
    float rotation[4];
    float scale[3];
} MC3DAnimKey;

typedef struct {
    uint32_t node_id;
    uint32_t key_start;
    uint32_t key_count;
    float time_scale;
    uint8_t loop;
    uint8_t playing;
    uint8_t pad[2];
    float rest_world[16];
} MC3DAnimTrack;

typedef struct {

    uint32_t prc_minimal_version_for_read;
    uint32_t prc_authoring_version;
    uint32_t prc_file_structure_count;
    uint32_t prc_color_count;
    uint32_t prc_material_count;
    uint32_t prc_style_count;
    uint32_t prc_brep_faces_done;
    uint32_t prc_brep_faces_failed;
    uint32_t prc_brep_bodies_unavailable;

    int32_t u3d_has_file_header;
    uint32_t u3d_file_version;
    uint32_t reserved0;
    uint64_t u3d_declared_file_size;
    uint32_t u3d_proprietary_mesh_count;
    uint32_t reserved1;
} MC3DFormatInfo;

typedef struct {
    uint32_t struct_size;
    uint32_t api_version;
    int32_t format;

    float *positions;
    uint32_t vertex_count;
    uint32_t *indices;
    uint32_t triangle_count;
    uint8_t *colors;
    float *normals;
    uint32_t *point_indices;
    uint32_t point_count;
    uint32_t *line_indices;
    uint32_t line_count;
    float *line_widths;

    float *texcoords;
    float *texcoords2;
    uint8_t *texture_rgba;
    uint32_t texture_width, texture_height;
    MC3DTexUnit *tex_units;
    uint32_t tex_unit_count;
    uint16_t *tex_unit_ids;

    uint16_t *material_ids;
    MC3DMaterial *materials;
    uint32_t material_count;
    MC3DLight *lights;
    uint32_t light_count;

    int32_t has_default_light;
    float default_light_azimuth, default_light_elevation;

    MC3DNode *nodes;
    uint32_t node_count;
    MC3DView *views;
    uint32_t view_count;
    int32_t has_view_rotation;
    float view_rotation[9];

    MC3DAnimTrack *anim_tracks;
    uint32_t anim_track_count;
    MC3DAnimKey *anim_keys;
    uint32_t anim_key_count;

    float unit_mm;
    int32_t has_bbox;
    float bbox_min[3];
    float bbox_max[3];
    MC3DFormatInfo info;
} MC3DScene;

void mc3d_scene_init(MC3DScene *scene, MC3DFormat format);

void mc3d_free(MC3DScene *scene);

void mc3d_scene_compute_bbox(MC3DScene *scene);

void mc3d_error_set(MC3DError *err, MC3DStatus code, const char *message);

MC3DStatus mc3d_load_prc(const unsigned char *data, size_t size, const MC3DOptions *opts,
                         MC3DScene *scene, MC3DError *err);
MC3DStatus mc3d_load_u3d(const unsigned char *data, size_t size, const MC3DOptions *opts,
                         MC3DScene *scene, MC3DError *err);

#ifdef __cplusplus
}
#endif

#endif
