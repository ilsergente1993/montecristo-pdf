#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <clocale>
#include <string>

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
    mc3d_scene_init(&empty, MC3D_FORMAT_U3D);
    bool sent = mc3d_isolated_write(&empty, MC3D_ERR_UNREADABLE, msg, MC3D_ISOLATED_MAX_PAYLOAD_BYTES, write_stdout, NULL);
    fflush(stdout);
    return sent ? 0 : 1;
}

int main(int argc, char **argv) {

    (void)helper_mem_limit_self_apply();

    platform_set_stdout_binary();

    if (!helper_guard_ok()) return fail_with_message("internal use: u3d_worker_helper <file> [base_folder]");

    setlocale(LC_CTYPE, "C.UTF-8");

    FILE *f = NULL;
    std::string win_base_storage;
    const char *base_dir = NULL;
#ifdef _WIN32
    (void)argc; (void)argv;
    std::vector<std::wstring> wargs = helper_win_parse_command_line(GetCommandLineW());
    if (wargs.size() != 2 && wargs.size() != 3)
        return fail_with_message("internal use: u3d_worker_helper <file> [base_folder]");
    f = _wfopen(wargs[1].c_str(), L"rb");
    if (!f) return fail_with_message("unable to open the temporary file with the U3D data");
    if (wargs.size() == 3) {
        win_base_storage = helper_win_wide_to_utf8(wargs[2]);
        base_dir = win_base_storage.c_str();
    }
#else
    if (argc != 2 && argc != 3) return fail_with_message("internal use: u3d_worker_helper <file> [base_folder]");
    f = fopen(argv[1], "rb");
    if (!f) return fail_with_message("unable to open the temporary file with the U3D data");
    if (argc == 3) base_dir = argv[2];
#endif
    size_t size = 0;
    const char *read_error = NULL;
    unsigned char *buf = helper_read_input(f, &size, &read_error);
    if (!buf) return fail_with_message(read_error);

    MC3DOptions opts;
    memset(&opts, 0, sizeof(opts));
    opts.struct_size = sizeof(opts);
    opts.base_dir = base_dir;
    MC3DScene scene;
    MC3DError err;
    MC3DStatus st = mc3d_load_u3d(buf, size, &opts, &scene, &err);
    free(buf);

    bool sent = mc3d_isolated_write(&scene, st, err.message, MC3D_ISOLATED_MAX_PAYLOAD_BYTES, write_stdout, NULL);
    fflush(stdout);
    mc3d_free(&scene);

    std::_Exit(sent ? 0 : 1);
}
