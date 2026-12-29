#ifndef PRC_BRIDGE_H
#define PRC_BRIDGE_H

#include <stddef.h>
#include <stdint.h>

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
} PRCNode;

typedef struct {
    float diffuse[3];
    float ambient[3];
    float specular[3];
    float emissive[3];
    float reflectivity;
    float opacity;
    uint8_t transparent;
    uint8_t pad[3];
} PRCMaterial;

#define PRC_MAX_LIGHTS 8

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
} PRCLight;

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
} PRCView;

typedef struct {
    float *positions;
    uint32_t *indices;

    uint8_t *colors;
    uint32_t vertex_count;
    uint32_t triangle_count;

    PRCNode *nodes;
    uint32_t node_count;

    uint32_t *line_indices;
    uint32_t line_count;

    uint32_t *point_indices;
    uint32_t point_count;

    float *line_widths;

    float view_rotation[9];
    int has_view_rotation;

    uint32_t minimal_version_for_read;
    uint32_t authoring_version;
    uint32_t file_structure_count;
    uint32_t color_count;
    uint32_t material_count;
    uint32_t style_count;

    float unit_mm;

    uint32_t brep_faces_done;
    uint32_t brep_faces_failed;
    uint32_t brep_bodies_unavailable;

    float *normals;
    uint16_t *material_ids;
    PRCMaterial *materials;
    uint32_t resolved_material_count;
    PRCLight lights[PRC_MAX_LIGHTS];
    uint32_t light_count;
    int has_light;
    float light_azimuth, light_elevation;
    PRCView *views;
    uint32_t view_count;

    int fail_reason;
} PRCMesh;

enum {
    PRC_FAIL_NONE = 0,
    PRC_FAIL_NO_TESSELLATION = 1,
    PRC_FAIL_UNREADABLE = 2,
    PRC_FAIL_OUT_OF_MEMORY = 3,
};

int prc_load_first_mesh(const unsigned char *data, size_t size, PRCMesh *out);

void prc_free_mesh(PRCMesh *mesh);

#ifdef __cplusplus
}
#endif

#endif
