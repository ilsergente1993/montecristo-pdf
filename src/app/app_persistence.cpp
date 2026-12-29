#include "app_persistence.h"

#include <glib.h>

#include "app_state.h"
#include "../core/app_log.h"
#include "../core/build_variant.h"

char *app_trusted_roots_dir(void) {
    char *cfg = app_config_dir();
    char *dir = g_build_filename(cfg, "trusted-roots", NULL);
    g_free(cfg);
    return dir;
}

char *app_config_dir(void) {

    char *dir = g_build_filename(g_get_user_config_dir(), PDFVIEWER_CONFIG_DIR_NAME, NULL);
    g_mkdir_with_parents(dir, 0700);
    return dir;
}
