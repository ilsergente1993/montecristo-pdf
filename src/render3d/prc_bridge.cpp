#include "prc_bridge.h"

#include <cstring>

extern "C" int prc_load_first_mesh(const unsigned char *data, size_t size, PRCMesh *out) {
    (void)data;
    (void)size;
    if (out) {
        std::memset(out, 0, sizeof(*out));
        out->fail_reason = PRC_FAIL_UNREADABLE;
    }
    return 0;
}
