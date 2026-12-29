#include "mc3d.h"

#include <cstddef>
#include <cstdlib>
#include <cstring>

#include "u3d_bridge.h"

static_assert(sizeof(U3DNode) == sizeof(MC3DNode), "U3DNode and MC3DNode must match");
static_assert(offsetof(U3DNode, tri_start) == offsetof(MC3DNode, tri_start), "U3DNode and MC3DNode must match");
static_assert(offsetof(U3DNode, visible) == offsetof(MC3DNode, visible), "U3DNode and MC3DNode must match");
static_assert(sizeof(U3DMaterial) == sizeof(MC3DMaterial), "U3DMaterial and MC3DMaterial must match");
static_assert(offsetof(U3DMaterial, opacity) == offsetof(MC3DMaterial, opacity), "U3DMaterial and MC3DMaterial must match");
static_assert(sizeof(U3DLight) == sizeof(MC3DLight), "U3DLight and MC3DLight must match");
static_assert(offsetof(U3DLight, direction) == offsetof(MC3DLight, direction), "U3DLight and MC3DLight must match");
static_assert(sizeof(U3DTexUnit) == sizeof(MC3DTexUnit), "U3DTexUnit and MC3DTexUnit must match");
static_assert(offsetof(U3DTexUnit, blend_factor) == offsetof(MC3DTexUnit, blend_factor), "U3DTexUnit and MC3DTexUnit must match");
static_assert(sizeof(U3DAnimKey) == sizeof(MC3DAnimKey), "U3DAnimKey and MC3DAnimKey must match");
static_assert(sizeof(U3DAnimTrack) == sizeof(MC3DAnimTrack), "U3DAnimTrack and MC3DAnimTrack must match");
static_assert(offsetof(U3DAnimTrack, rest_world) == offsetof(MC3DAnimTrack, rest_world), "U3DAnimTrack and MC3DAnimTrack must match");
static_assert(TEX_BLEND_MULTIPLY == MC3D_TEX_BLEND_MULTIPLY && TEX_BLEND_ADD == MC3D_TEX_BLEND_ADD
              && TEX_BLEND_REPLACE == MC3D_TEX_BLEND_REPLACE && TEX_BLEND_BLEND == MC3D_TEX_BLEND_BLEND,
              "TEX_BLEND_* and MC3D_TEX_BLEND_* must match");

static MC3DView *views_from_u3d(const U3DView *v, uint32_t n) {
    MC3DView *out = (MC3DView *)calloc(n, sizeof(MC3DView));
    if (!out) return NULL;
    for (uint32_t i = 0; i < n; i++) {
        std::memcpy(out[i].name, v[i].name, sizeof(out[i].name));
        out[i].name[sizeof(out[i].name) - 1] = '\0';
        std::memcpy(out[i].rotation, v[i].rotation, sizeof(out[i].rotation));
        out[i].fov = v[i].fov;
        out[i].has_rotation = v[i].has_rotation ? 1 : 0;
        if (v[i].has_rotation && v[i].has_position) {
            const float *r = v[i].rotation;
            out[i].has_camera = 1;
            for (int k = 0; k < 3; k++) {
                out[i].position[k] = v[i].position[k];
                out[i].target[k] = v[i].position[k] - r[k * 3 + 2];
                out[i].up[k] = r[k * 3 + 1];
            }
        }
    }
    return out;
}

extern "C" MC3DStatus mc3d_load_u3d(const unsigned char *data, size_t size, const MC3DOptions *opts,
                                    MC3DScene *scene, MC3DError *err) {
    mc3d_error_set(err, MC3D_OK, NULL);
    if (!scene) {
        mc3d_error_set(err, MC3D_ERR_INVALID_ARGUMENT, "scene is NULL");
        return MC3D_ERR_INVALID_ARGUMENT;
    }
    mc3d_scene_init(scene, MC3D_FORMAT_U3D);
    const char *base_dir = (opts && opts->struct_size >= offsetof(MC3DOptions, base_dir) + sizeof(opts->base_dir))
                         ? opts->base_dir : NULL;

    U3DMesh m;
    char *error = NULL;
    int ok = u3d_load_first_mesh_ex(data, size, base_dir, &m, &error);

    scene->info.u3d_has_file_header = m.has_file_header ? 1 : 0;
    scene->info.u3d_file_version = m.ecma_file_version;
    scene->info.u3d_declared_file_size = m.ecma_declared_file_size;
    scene->has_default_light = m.has_light ? 1 : 0;
    scene->default_light_azimuth = m.light_azimuth;
    scene->default_light_elevation = m.light_elevation;

    if (!ok) {
        mc3d_error_set(err, MC3D_ERR_UNREADABLE, error);
        free(error);
        u3d_free_mesh(&m);
        return MC3D_ERR_UNREADABLE;
    }
    free(error);

    MC3DView *views = NULL;
    if (m.view_count && m.views) {
        views = views_from_u3d(m.views, m.view_count);
        if (!views) {
            u3d_free_mesh(&m);
            mc3d_error_set(err, MC3D_ERR_OUT_OF_MEMORY, "out of memory converting the views");
            return MC3D_ERR_OUT_OF_MEMORY;
        }
    }
    uint32_t light_count = m.light_count <= U3D_MAX_LIGHTS ? m.light_count : U3D_MAX_LIGHTS;
    MC3DLight *lights = NULL;
    if (light_count) {
        lights = (MC3DLight *)malloc(sizeof(MC3DLight) * light_count);
        if (!lights) {
            free(views);
            u3d_free_mesh(&m);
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
    scene->nodes = reinterpret_cast<MC3DNode *>(m.nodes);
    scene->node_count = m.nodes ? m.node_count : 0;
    scene->views = views;
    scene->view_count = views ? m.view_count : 0;
    free(m.views);
    scene->lights = lights;
    scene->light_count = light_count;
    scene->has_view_rotation = m.has_view_rotation ? 1 : 0;
    if (scene->has_view_rotation) std::memcpy(scene->view_rotation, m.view_rotation, sizeof(scene->view_rotation));
    scene->unit_mm = m.unit_mm;
    scene->info.u3d_proprietary_mesh_count = m.proprietary_mesh_count;

    if (m.material_ids && m.materials && m.material_count) {
        scene->material_ids = m.material_ids;
        scene->materials = reinterpret_cast<MC3DMaterial *>(m.materials);
        scene->material_count = m.material_count;
    } else {
        free(m.material_ids);
        free(m.materials);
    }

    if (m.texcoords && m.texture_rgba && m.texture_width && m.texture_height && m.tex_unit_ids && m.tex_units
        && m.tex_unit_count) {
        scene->texcoords = m.texcoords;
        scene->texcoords2 = m.texcoords2;
        scene->texture_rgba = m.texture_rgba;
        scene->texture_width = m.texture_width;
        scene->texture_height = m.texture_height;
        scene->tex_units = reinterpret_cast<MC3DTexUnit *>(m.tex_units);
        scene->tex_unit_count = m.tex_unit_count;
        scene->tex_unit_ids = m.tex_unit_ids;
    } else {
        free(m.texcoords);
        free(m.texcoords2);
        free(m.texture_rgba);
        free(m.tex_units);
        free(m.tex_unit_ids);
    }

    if (m.anim_tracks && m.anim_keys && m.anim_track_count && m.anim_key_count) {
        scene->anim_tracks = reinterpret_cast<MC3DAnimTrack *>(m.anim_tracks);
        scene->anim_track_count = m.anim_track_count;
        scene->anim_keys = reinterpret_cast<MC3DAnimKey *>(m.anim_keys);
        scene->anim_key_count = m.anim_key_count;
    } else {
        free(m.anim_tracks);
        free(m.anim_keys);
    }

    std::memset(&m, 0, sizeof(m));
    mc3d_scene_compute_bbox(scene);
    return MC3D_OK;
}
