#pragma once
#include <glib.h>

typedef enum {
    SAVE_TARGET_OK = 0,
    SAVE_TARGET_NOT_LOCAL,
    SAVE_TARGET_SAME_AS_SOURCE,
    SAVE_TARGET_OPEN_IN_TAB,
} SaveTargetVerdict;

static inline gboolean save_target_paths_equal(const char *a, const char *b) {
    if (!a || !b) return FALSE;
    char *ca = g_canonicalize_filename(a, NULL);
    char *cb = g_canonicalize_filename(b, NULL);
#ifdef _WIN32
    gboolean same = g_ascii_strcasecmp(ca, cb) == 0;
#else
    gboolean same = g_strcmp0(ca, cb) == 0;
#endif
    g_free(ca);
    g_free(cb);
    return same;
}

static inline SaveTargetVerdict save_target_check(const char *dest, const char *source,
                                                  const char *const *others, int n_others) {
    if (!dest) return SAVE_TARGET_NOT_LOCAL;
    if (save_target_paths_equal(dest, source)) return SAVE_TARGET_SAME_AS_SOURCE;
    for (int i = 0; i < n_others; i++)
        if (others && save_target_paths_equal(dest, others[i])) return SAVE_TARGET_OPEN_IN_TAB;
    return SAVE_TARGET_OK;
}
