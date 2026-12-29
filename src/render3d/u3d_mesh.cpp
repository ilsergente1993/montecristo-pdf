#include "u3d_bridge.h"

#include <cstdlib>
#include <cstring>

extern "C" void u3d_free_mesh(U3DMesh *mesh) {
    if (!mesh) return;
    free(mesh->positions);
    free(mesh->indices);
    free(mesh->colors);
    free(mesh->texcoords);
    free(mesh->texcoords2);
    free(mesh->tex_unit_ids);
    free(mesh->tex_units);
    free(mesh->texture_rgba);
    free(mesh->point_indices);
    free(mesh->line_indices);
    free(mesh->nodes);
    free(mesh->views);
    free(mesh->normals);
    free(mesh->material_ids);
    free(mesh->materials);
    free(mesh->anim_tracks);
    free(mesh->anim_keys);
    std::memset(mesh, 0, sizeof(*mesh));
}
