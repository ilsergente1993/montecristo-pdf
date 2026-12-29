#include "mc3d.h"

#include <cstddef>
#include <cstdlib>
#include <cstring>

#include "prc_bridge.h"

static_assert(sizeof(PRCNode) == sizeof(MC3DNode), "PRCNode and MC3DNode must match");
static_assert(offsetof(PRCNode, node_id) == offsetof(MC3DNode, node_id), "PRCNode and MC3DNode must match");
static_assert(offsetof(PRCNode, tri_start) == offsetof(MC3DNode, tri_start), "PRCNode and MC3DNode must match");
static_assert(offsetof(PRCNode, bbox_min) == offsetof(MC3DNode, bbox_min), "PRCNode and MC3DNode must match");
static_assert(offsetof(PRCNode, visible) == offsetof(MC3DNode, visible), "PRCNode and MC3DNode must match");
static_assert(sizeof(PRCMaterial) == sizeof(MC3DMaterial), "PRCMaterial and MC3DMaterial must match");
static_assert(offsetof(PRCMaterial, opacity) == offsetof(MC3DMaterial, opacity), "PRCMaterial and MC3DMaterial must match");
static_assert(sizeof(PRCLight) == sizeof(MC3DLight), "PRCLight and MC3DLight must match");
static_assert(offsetof(PRCLight, direction) == offsetof(MC3DLight, direction), "PRCLight and MC3DLight must match");
static_assert(sizeof(PRCView) == sizeof(MC3DView), "PRCView and MC3DView must match");
static_assert(offsetof(PRCView, position) == offsetof(MC3DView, position), "PRCView and MC3DView must match");
static_assert(offsetof(PRCView, center) == offsetof(MC3DView, center), "PRCView and MC3DView must match");

extern "C" MC3DStatus mc3d_load_prc(const unsigned char *data, size_t size, const MC3DOptions *opts,
                                    MC3DScene *scene, MC3DError *err) {
    (void)opts;
    mc3d_error_set(err, MC3D_OK, NULL);
    if (!scene) {
        mc3d_error_set(err, MC3D_ERR_INVALID_ARGUMENT, "scene is NULL");
        return MC3D_ERR_INVALID_ARGUMENT;
    }
    mc3d_scene_init(scene, MC3D_FORMAT_PRC);

    PRCMesh m;
    const int ok = prc_load_first_mesh(data, size, &m);

    MC3DFormatInfo *in = &scene->info;
    in->prc_minimal_version_for_read = m.minimal_version_for_read;
    in->prc_authoring_version = m.authoring_version;
    in->prc_file_structure_count = m.file_structure_count;
    in->prc_color_count = m.color_count;
    in->prc_material_count = m.material_count;
    in->prc_style_count = m.style_count;
    in->prc_brep_faces_done = m.brep_faces_done;
    in->prc_brep_faces_failed = m.brep_faces_failed;
    in->prc_brep_bodies_unavailable = m.brep_bodies_unavailable;
    scene->has_default_light = m.has_light ? 1 : 0;
    scene->default_light_azimuth = m.light_azimuth;
    scene->default_light_elevation = m.light_elevation;

    if (!ok) {

        MC3DStatus st = m.fail_reason == PRC_FAIL_NO_TESSELLATION ? MC3D_ERR_NO_GEOMETRY
                      : m.fail_reason == PRC_FAIL_OUT_OF_MEMORY ? MC3D_ERR_OUT_OF_MEMORY
                      : MC3D_ERR_UNREADABLE;
        prc_free_mesh(&m);
        mc3d_error_set(err, st, NULL);
        return st;
    }

    uint32_t light_count = m.light_count <= PRC_MAX_LIGHTS ? m.light_count : PRC_MAX_LIGHTS;
    MC3DLight *lights = NULL;
    if (light_count) {
        lights = (MC3DLight *)malloc(sizeof(MC3DLight) * light_count);
        if (!lights) {
            prc_free_mesh(&m);
            mc3d_error_set(err, MC3D_ERR_OUT_OF_MEMORY, "out of memory converting the lights");
            return MC3D_ERR_OUT_OF_MEMORY;
        }
        std::memcpy(lights, m.lights, sizeof(MC3DLight) * light_count);
    }

    scene->positions = m.positions;
    scene->vertex_count = m.vertex_count;
    scene->indices = m.indices;
    scene->triangle_count = m.triangle_count;
    scene->colors = m.colors;
    scene->normals = m.normals;
    scene->point_indices = m.point_indices;
    scene->point_count = m.point_count;
    scene->line_indices = m.line_indices;
    scene->line_count = m.line_count;
    scene->line_widths = m.line_widths;
    scene->nodes = reinterpret_cast<MC3DNode *>(m.nodes);
    scene->node_count = m.nodes ? m.node_count : 0;
    scene->views = reinterpret_cast<MC3DView *>(m.views);
    scene->view_count = m.views ? m.view_count : 0;
    scene->lights = lights;
    scene->light_count = light_count;
    scene->has_view_rotation = m.has_view_rotation ? 1 : 0;
    if (scene->has_view_rotation) std::memcpy(scene->view_rotation, m.view_rotation, sizeof(scene->view_rotation));
    scene->unit_mm = m.unit_mm;

    if (m.material_ids && m.materials && m.resolved_material_count) {
        scene->material_ids = m.material_ids;
        scene->materials = reinterpret_cast<MC3DMaterial *>(m.materials);
        scene->material_count = m.resolved_material_count;
    } else {
        free(m.material_ids);
        free(m.materials);
    }

    std::memset(&m, 0, sizeof(m));
    mc3d_scene_compute_bbox(scene);
    return MC3D_OK;
}
