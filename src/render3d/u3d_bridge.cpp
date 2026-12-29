#include "u3d_bridge.h"

#include <cstdlib>
#include <cstring>

extern "C" int u3d_bridge_was_used(void) {
    return 0;
}

extern "C" int u3d_load_first_mesh_ex(const unsigned char *data, size_t size, const char *base_dir, U3DMesh *out, char **error_out) {
    (void)data;
    (void)size;
    (void)base_dir;
    if (out) std::memset(out, 0, sizeof(*out));
    if (error_out) {
        const char text[] = "U3D decoder not included in this source distribution";
        char *msg = static_cast<char *>(std::malloc(sizeof(text)));
        if (msg) std::memcpy(msg, text, sizeof(text));
        *error_out = msg;
    }
    return 0;
}

extern "C" int u3d_load_first_mesh(const unsigned char *data, size_t size, U3DMesh *out, char **error_out) {
    return u3d_load_first_mesh_ex(data, size, NULL, out, error_out);
}
