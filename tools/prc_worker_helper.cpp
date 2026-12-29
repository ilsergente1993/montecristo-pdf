#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>

#include "../src/core/helper_common.h"
#include "../src/core/platform.h"
#include "../src/render3d/mc3d.h"
#include "../src/render3d/mc3d_isolated.h"
#define HELPER_MEM_LIMIT_SELF_ONLY
#include "../src/worker/helper_mem_limit.h"
#include "../src/render3d/helper_guard.h"

static int write_stdout(const void *data, size_t size, void *) {
    return helper_write_full(data, size) ? 1 : 0;
}

static int fail_with_message(const char *msg) {
    MC3DScene empty;
    mc3d_scene_init(&empty, MC3D_FORMAT_PRC);
    bool sent = mc3d_isolated_write(&empty, MC3D_ERR_UNREADABLE, msg, MC3D_ISOLATED_MAX_PAYLOAD_BYTES, write_stdout, NULL);
    fflush(stdout);
    return sent ? 0 : 1;
}

int main(int argc, char **argv) {

    platform_set_stdout_binary();

    (void)helper_mem_limit_self_apply();

    if (!helper_guard_ok()) return fail_with_message("internal use: prc_worker_helper <file>");

    FILE *f = NULL;
#ifdef _WIN32
    (void)argc; (void)argv;
    std::vector<std::wstring> wargs = helper_win_parse_command_line(GetCommandLineW());
    if (wargs.size() != 2) return fail_with_message("internal use: prc_worker_helper <file>");
    f = _wfopen(wargs[1].c_str(), L"rb");
#else
    if (argc != 2) return fail_with_message("internal use: prc_worker_helper <file>");
    f = fopen(argv[1], "rb");
#endif
    if (!f) return fail_with_message("unable to open the temporary file with the PRC data");

    size_t size = 0;
    const char *read_error = NULL;
    unsigned char *buf = helper_read_input(f, &size, &read_error);
    if (!buf) return fail_with_message(read_error);

    MC3DScene scene;
    MC3DError err;
    MC3DStatus st = mc3d_load_prc(buf, size, NULL, &scene, &err);
    free(buf);

    bool sent = mc3d_isolated_write(&scene, st, err.message, MC3D_ISOLATED_MAX_PAYLOAD_BYTES, write_stdout, NULL);
    fflush(stdout);

    std::_Exit(sent ? 0 : 1);
}
