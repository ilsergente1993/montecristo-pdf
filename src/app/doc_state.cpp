#include "doc_state.h"

#include <glib.h>
#include <glib/gstdio.h>

#include <errno.h>
#include <string.h>

#include "app_persistence.h"
#include "../core/app_log.h"
#include "../core/platform.h"

#define RECENT_FILES_MAX 10

#define DOC_STATE_MAX 200

#define DOC_STATE_FORMAT_VERSION 2

static GKeyFile *g_store = NULL;
static gboolean g_store_dirty = FALSE;

static char *doc_state_path(void) {
    char *dir = app_config_dir();
    char *path = g_build_filename(dir, "documents.ini", NULL);
    g_free(dir);
    return path;
}

static char *path_escape(const char *path) {
    GString *out = g_string_new(NULL);
    for (const unsigned char *p = (const unsigned char *)path; *p; p++) {
        if (*p == '%' || *p == '[' || *p == ']' || *p < 0x20 || *p >= 0x7F) {
            g_string_append_printf(out, "%%%02X", *p);
        } else {
            g_string_append_c(out, (char)*p);
        }
    }
    return g_string_free(out, FALSE);
}

static char *path_unescape(const char *group) {
    GString *out = g_string_new(NULL);
    for (const char *p = group; *p; p++) {
        if (*p == '%' && g_ascii_isxdigit(p[1]) && g_ascii_isxdigit(p[2])) {
            int hi = g_ascii_xdigit_value(p[1]);
            int lo = g_ascii_xdigit_value(p[2]);
            g_string_append_c(out, (char)((hi << 4) | lo));
            p += 2;
        } else {
            g_string_append_c(out, *p);
        }
    }
    return g_string_free(out, FALSE);
}

static char *canonical_key(const char *path) {
    char *real = platform_real_path(path);
    if (real) {
        char *key = path_escape(real);
        free(real);
        return key;
    }
    char *abs = g_canonicalize_filename(path, NULL);
    char *key = path_escape(abs);
    g_free(abs);
    return key;
}

static gint64 group_opened_at(GKeyFile *kf, const char *group) {
    return g_key_file_get_int64(kf, group, "opened_at", NULL);
}

static int group_cmp_newest_first(gconstpointer a, gconstpointer b) {
    gint64 ta = group_opened_at(g_store, *(const char **)a);
    gint64 tb = group_opened_at(g_store, *(const char **)b);
    return (tb > ta) - (tb < ta);
}

static void prune_store(void) {
    gsize n_groups = 0;
    char **groups = g_key_file_get_groups(g_store, &n_groups);

    for (gsize i = 0; i < n_groups; i++) {
        if (g_strcmp0(groups[i], "Documents") == 0) continue;
        char *path = path_unescape(groups[i]);
        if (!g_file_test(path, G_FILE_TEST_EXISTS)) {
            g_key_file_remove_group(g_store, groups[i], NULL);
            g_store_dirty = TRUE;
        }
        g_free(path);
    }
    g_strfreev(groups);

    groups = g_key_file_get_groups(g_store, &n_groups);
    GPtrArray *docs = g_ptr_array_new();
    for (gsize i = 0; i < n_groups; i++) {
        if (g_strcmp0(groups[i], "Documents") != 0) g_ptr_array_add(docs, groups[i]);
    }
    if (docs->len > DOC_STATE_MAX) {
        g_ptr_array_sort(docs, group_cmp_newest_first);
        for (guint i = DOC_STATE_MAX; i < docs->len; i++) {
            g_key_file_remove_group(g_store, (const char *)g_ptr_array_index(docs, i), NULL);
            g_store_dirty = TRUE;
        }
    }
    g_ptr_array_free(docs, TRUE);
    g_strfreev(groups);
}

static void migrate_recent_files_txt(void) {
    char *dir = app_config_dir();
    char *old_path = g_build_filename(dir, "recent_files.txt", NULL);
    g_free(dir);

    char *contents = NULL;
    if (g_file_get_contents(old_path, &contents, NULL, NULL)) {
        char **lines = g_strsplit(contents, "\n", -1);
        gint64 now = g_get_real_time();
        int rank = 0;
        for (int i = 0; lines[i]; i++) {
            g_strstrip(lines[i]);
            if (lines[i][0] == '\0') continue;
            char *key = canonical_key(lines[i]);

            g_key_file_set_int64(g_store, key, "opened_at", now - (gint64)rank * G_USEC_PER_SEC);
            g_free(key);
            rank++;
        }
        g_strfreev(lines);
        g_free(contents);
        g_store_dirty = TRUE;
        g_remove(old_path);
        LOG_UI("doc_state: migrated %d entries from recent_files.txt", rank);
    }
    g_free(old_path);
}

void doc_state_load(void) {
    if (g_store) return;
    g_store = g_key_file_new();
    char *path = doc_state_path();

    if (g_key_file_load_from_file(g_store, path, G_KEY_FILE_KEEP_COMMENTS, NULL)) {
        int version = g_key_file_get_integer(g_store, "Documents", "version", NULL);
        if (version != DOC_STATE_FORMAT_VERSION) {

            LOG_UI("doc_state: version %d != %d, starting from empty", version, DOC_STATE_FORMAT_VERSION);
            g_key_file_free(g_store);
            g_store = g_key_file_new();
            g_store_dirty = TRUE;
        } else {
            prune_store();
        }
    } else {

        migrate_recent_files_txt();

        prune_store();
    }

    g_free(path);
    if (g_store_dirty) doc_state_flush();
}

void doc_state_flush(void) {
    if (!g_store) return;
    g_key_file_set_integer(g_store, "Documents", "version", DOC_STATE_FORMAT_VERSION);

    char *path = doc_state_path();
    gsize len = 0;
    char *data = g_key_file_to_data(g_store, &len, NULL);
    GError *error = NULL;

    if (!g_file_set_contents(path, data, (gssize)len, &error)) {
        LOG_UI("doc_state: writing %s failed: %s", path, error->message);
        g_error_free(error);
    } else {

        g_chmod(path, 0600);
    }
    g_free(data);
    g_free(path);
    g_store_dirty = FALSE;
}

DocState doc_state_get(const char *path) {
    DocState st;
    memset(&st, 0, sizeof(st));
    if (!g_store || !path) return st;

    char *key = canonical_key(path);
    if (!g_key_file_has_group(g_store, key)) {
        g_free(key);
        return st;
    }

    if (!g_key_file_has_key(g_store, key, "page", NULL)) {
        g_free(key);
        return st;
    }

    st.opened_at = g_key_file_get_int64(g_store, key, "opened_at", NULL);
    st.page      = g_key_file_get_integer(g_store, key, "page", NULL);
    st.y_pt      = g_key_file_get_double(g_store, key, "y_pt", NULL);
    st.x_pt      = g_key_file_get_double(g_store, key, "x_pt", NULL);
    st.zoom      = g_key_file_get_double(g_store, key, "zoom", NULL);
    st.fit_width = g_key_file_get_boolean(g_store, key, "fit_width", NULL);
    st.rotation  = g_key_file_get_integer(g_store, key, "rotation", NULL);
    st.continuous = g_key_file_get_boolean(g_store, key, "continuous", NULL);
    st.dual      = g_key_file_get_boolean(g_store, key, "dual", NULL);
    st.toc_open  = g_key_file_get_boolean(g_store, key, "toc_open", NULL);
    st.valid     = TRUE;
    g_free(key);
    return st;
}

void doc_state_put(const char *path, const DocState *st) {
    if (!g_store || !path || !st) return;
    char *key = canonical_key(path);

    g_key_file_set_int64(g_store, key, "opened_at", g_get_real_time());
    g_key_file_set_integer(g_store, key, "page", st->page);
    g_key_file_set_double(g_store, key, "y_pt", st->y_pt);
    g_key_file_set_double(g_store, key, "x_pt", st->x_pt);
    g_key_file_set_double(g_store, key, "zoom", st->zoom);
    g_key_file_set_boolean(g_store, key, "fit_width", st->fit_width);
    g_key_file_set_integer(g_store, key, "rotation", st->rotation);
    g_key_file_set_boolean(g_store, key, "continuous", st->continuous);
    g_key_file_set_boolean(g_store, key, "dual", st->dual);
    g_key_file_set_boolean(g_store, key, "toc_open", st->toc_open);
    g_free(key);
    g_store_dirty = TRUE;
}

void doc_state_touch(const char *path) {
    if (!g_store || !path) return;
    char *key = canonical_key(path);

    g_key_file_set_int64(g_store, key, "opened_at", g_get_real_time());
    g_free(key);
    g_store_dirty = TRUE;
    doc_state_flush();
}

void doc_state_forget(const char *path) {
    if (!g_store || !path) return;
    char *key = canonical_key(path);
    if (g_key_file_remove_group(g_store, key, NULL)) {
        LOG_UI("doc_state: removed from recent files %s", path);
        g_store_dirty = TRUE;
        doc_state_flush();
    }
    g_free(key);
}

char **doc_state_recent_paths(void) {
    if (!g_store) return g_new0(char *, 1);

    gsize n_groups = 0;
    char **groups = g_key_file_get_groups(g_store, &n_groups);
    GPtrArray *docs = g_ptr_array_new();
    for (gsize i = 0; i < n_groups; i++) {
        if (g_strcmp0(groups[i], "Documents") != 0) g_ptr_array_add(docs, groups[i]);
    }
    g_ptr_array_sort(docs, group_cmp_newest_first);

    GPtrArray *out = g_ptr_array_new();
    for (guint i = 0; i < docs->len && i < RECENT_FILES_MAX; i++) {
        g_ptr_array_add(out, path_unescape((const char *)g_ptr_array_index(docs, i)));
    }
    g_ptr_array_add(out, NULL);
    g_ptr_array_free(docs, TRUE);
    g_strfreev(groups);
    return (char **)g_ptr_array_free(out, FALSE);
}

void doc_state_clear_all(void) {
    if (g_store) {
        g_key_file_free(g_store);
        g_store = g_key_file_new();
    }
    char *path = doc_state_path();
    if (g_remove(path) != 0 && errno != ENOENT) {
        LOG_UI("doc_state: removing %s failed: %s", path, g_strerror(errno));
    }
    g_free(path);
    g_store_dirty = FALSE;
    LOG_UI("doc_state: history cleared");
}

void doc_state_disable(void) {
    doc_state_clear_all();
    if (g_store) {
        g_key_file_free(g_store);
        g_store = NULL;
    }
    LOG_UI("doc_state: history turned off");
}
