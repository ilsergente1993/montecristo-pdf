#ifndef APP_LOG_FILE_H
#define APP_LOG_FILE_H

#include <glib.h>
#include <string.h>

#define APP_LOG_FILE_PREFIX "montecristo-"
#define APP_LOG_FILE_SUFFIX ".log"
#define APP_LOG_FILE_KEEP 20

static inline char *app_log_file_basename(GDateTime *dt, int pid) {
    char *stamp = g_date_time_format(dt, "%Y%m%d-%H%M%S");
    char *name = g_strdup_printf(APP_LOG_FILE_PREFIX "%s-%d" APP_LOG_FILE_SUFFIX, stamp ? stamp : "00000000-000000",
                                 pid);
    g_free(stamp);
    return name;
}

static inline gboolean app_log_file_is_ours(const char *name) {
    if (!name) return FALSE;
    size_t n = strlen(name), pre = strlen(APP_LOG_FILE_PREFIX), suf = strlen(APP_LOG_FILE_SUFFIX);

    if (n < pre + 16 + 1 + suf) return FALSE;
    if (strncmp(name, APP_LOG_FILE_PREFIX, pre) != 0) return FALSE;
    if (strcmp(name + n - suf, APP_LOG_FILE_SUFFIX) != 0) return FALSE;
    const char *p = name + pre;
    for (int i = 0; i < 16; i++) {
        gboolean want_dash = i == 8 || i == 15;
        if (want_dash ? p[i] != '-' : !g_ascii_isdigit(p[i])) return FALSE;
    }
    for (const char *q = p + 16; q < name + n - suf; q++)
        if (!g_ascii_isdigit(*q)) return FALSE;
    return TRUE;
}

static inline gint app_log_file_cmp(gconstpointer a, gconstpointer b) {
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static inline GPtrArray *app_log_files_to_prune(const char *const *names, guint n, guint keep) {
    GPtrArray *ours = g_ptr_array_new();
    for (guint i = 0; i < n; i++)
        if (app_log_file_is_ours(names[i])) g_ptr_array_add(ours, (gpointer)names[i]);
    g_ptr_array_sort(ours, app_log_file_cmp);
    GPtrArray *out = g_ptr_array_new();
    for (guint i = 0; i + keep < ours->len; i++) g_ptr_array_add(out, g_ptr_array_index(ours, i));
    g_ptr_array_unref(ours);
    return out;
}

#endif
