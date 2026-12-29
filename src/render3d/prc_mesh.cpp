#include "prc_bridge.h"

#include <cstdlib>
#include <cstring>

extern "C" void prc_free_mesh(PRCMesh *mesh) {
    if (!mesh) return;
    free(mesh->positions);
    free(mesh->indices);
    free(mesh->colors);
    free(mesh->nodes);
    free(mesh->line_indices);
    free(mesh->point_indices);
    free(mesh->line_widths);
    free(mesh->normals);
    free(mesh->material_ids);
    free(mesh->materials);
    free(mesh->views);
    std::memset(mesh, 0, sizeof(*mesh));
}
