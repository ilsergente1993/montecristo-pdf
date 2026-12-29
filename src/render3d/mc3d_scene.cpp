#include "mc3d.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

extern "C" void mc3d_scene_init(MC3DScene *scene, MC3DFormat format) {
    if (!scene) return;
    std::memset(scene, 0, sizeof(*scene));
    scene->struct_size = (uint32_t)sizeof(*scene);
    scene->api_version = MC3D_API_VERSION;
    scene->format = (int32_t)format;
}

extern "C" void mc3d_free(MC3DScene *scene) {
    if (!scene) return;
    free(scene->positions);
    free(scene->indices);
    free(scene->colors);
    free(scene->normals);
    free(scene->point_indices);
    free(scene->line_indices);
    free(scene->line_widths);
    free(scene->texcoords);
    free(scene->texcoords2);
    free(scene->texture_rgba);
    free(scene->tex_units);
    free(scene->tex_unit_ids);
    free(scene->material_ids);
    free(scene->materials);
    free(scene->lights);
    free(scene->nodes);
    free(scene->views);
    free(scene->anim_tracks);
    free(scene->anim_keys);
    mc3d_scene_init(scene, MC3D_FORMAT_UNKNOWN);
}

extern "C" void mc3d_scene_compute_bbox(MC3DScene *scene) {
    if (!scene) return;
    scene->has_bbox = 0;
    std::memset(scene->bbox_min, 0, sizeof(scene->bbox_min));
    std::memset(scene->bbox_max, 0, sizeof(scene->bbox_max));
    if (!scene->positions || scene->vertex_count == 0) return;

    float mn[3] = {0.0f, 0.0f, 0.0f};
    float mx[3] = {0.0f, 0.0f, 0.0f};
    bool any = false;
    for (uint32_t i = 0; i < scene->vertex_count; i++) {
        const float x = scene->positions[i * 3 + 0];
        const float y = scene->positions[i * 3 + 1];
        const float z = scene->positions[i * 3 + 2];
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) continue;
        if (!any) {
            mn[0] = mx[0] = x;
            mn[1] = mx[1] = y;
            mn[2] = mx[2] = z;
            any = true;
        } else {
            if (x < mn[0]) mn[0] = x;
            if (x > mx[0]) mx[0] = x;
            if (y < mn[1]) mn[1] = y;
            if (y > mx[1]) mx[1] = y;
            if (z < mn[2]) mn[2] = z;
            if (z > mx[2]) mx[2] = z;
        }
    }
    if (any) {
        scene->has_bbox = 1;
        std::memcpy(scene->bbox_min, mn, sizeof(mn));
        std::memcpy(scene->bbox_max, mx, sizeof(mx));
    }
}

extern "C" void mc3d_error_set(MC3DError *err, MC3DStatus code, const char *message) {
    if (!err) return;
    std::memset(err, 0, sizeof(*err));
    err->code = (int32_t)code;
    if (message) {
        std::strncpy(err->message, message, sizeof(err->message) - 1);
        err->message[sizeof(err->message) - 1] = '\0';
    }
}
