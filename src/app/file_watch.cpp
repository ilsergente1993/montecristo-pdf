#include "file_watch.h"

#include <glib/gi18n.h>
#include <glib/gstdio.h>
#include <gio/gio.h>
#include <stdio.h>
#include <string.h>

#include "app_state.h"
#include "tab_lifecycle.h"
#include "../core/app_log.h"
#include "../core/job.h"
#include "../core/tab_full.h"

#define FW_DEBOUNCE_MS 500

#define FW_STABLE_MS 400

#define FW_TAIL_RETRY_MS 1000
#define FW_TAIL_RETRY_MAX 30

struct FileSig {
    gint64 mtime_us;
    gint64 size;
};

struct FileWatch {
    App *app;
    int doc_id;
    char *path;
    GFileMonitor *monitor;
    guint timer;
    gboolean have_loaded;
    FileSig loaded;
    gboolean have_pend;
    FileSig pend;
    int tail_retries;
};

static gboolean sig_query(const char *path, FileSig *out) {
    GFile *f = g_file_new_for_path(path);
    GFileInfo *info = g_file_query_info(f, "standard::size,time::modified,time::modified-usec",
                                        G_FILE_QUERY_INFO_NONE, NULL, NULL);
    g_object_unref(f);
    if (!info) return FALSE;
    out->size = (gint64)g_file_info_get_size(info);
    out->mtime_us = (gint64)g_file_info_get_attribute_uint64(info, "time::modified") * G_USEC_PER_SEC +
                    (gint64)g_file_info_get_attribute_uint32(info, "time::modified-usec");
    g_object_unref(info);
    return TRUE;
}

static gboolean sig_equal(const FileSig *a, const FileSig *b) {
    return a->size == b->size && a->mtime_us == b->mtime_us;
}

gboolean file_watch_pdf_tail_ok(const char *path) {
    FILE *fp = g_fopen(path, "rb");
    if (!fp) return FALSE;
    char buf[2048];
    gboolean ok = FALSE;
    if (fseek(fp, 0, SEEK_END) == 0) {
        long size = ftell(fp);
        long n = size < (long)sizeof(buf) ? size : (long)sizeof(buf);
        if (n >= 5 && fseek(fp, -n, SEEK_END) == 0) {
            size_t got = fread(buf, 1, (size_t)n, fp);
            for (size_t i = 0; got >= 5 && i + 5 <= got; i++) {
                if (memcmp(buf + i, "%%EOF", 5) == 0) { ok = TRUE; break; }
            }
        }
    }
    fclose(fp);
    return ok;
}

static gboolean path_is_pdf(const char *path) {
    size_t n = strlen(path);
    return n >= 4 && g_ascii_strcasecmp(path + n - 4, ".pdf") == 0;
}

static void arm(FileWatch *w, guint ms);

static gboolean on_timer(gpointer user_data) {
    FileWatch *w = (FileWatch *)user_data;
    w->timer = 0;
    App *app = w->app;
    Tab *tab = app->tabByDocId(w->doc_id);
    if (!tab) return G_SOURCE_REMOVE;

    if (app->loading_doc_id == w->doc_id) { arm(w, FW_TAIL_RETRY_MS); return G_SOURCE_REMOVE; }

    FileSig sig;
    if (!sig_query(w->path, &sig)) return G_SOURCE_REMOVE;
    if (w->have_loaded && sig_equal(&sig, &w->loaded)) { w->have_pend = FALSE; return G_SOURCE_REMOVE; }

    if (!w->have_pend || !sig_equal(&sig, &w->pend)) {
        w->pend = sig;
        w->have_pend = TRUE;
        arm(w, FW_STABLE_MS);
        return G_SOURCE_REMOVE;
    }

    if (path_is_pdf(w->path) && !file_watch_pdf_tail_ok(w->path)) {
        if (w->tail_retries++ < FW_TAIL_RETRY_MAX) arm(w, FW_TAIL_RETRY_MS);
        else LOG_UI("file watch: doc=%d %s has no %%%%EOF, not reloading", w->doc_id, w->path);
        return G_SOURCE_REMOVE;
    }
    w->tail_retries = 0;

    if (app->save_feedback_armed && app->save_feedback_doc_id == w->doc_id) {
        arm(w, FW_TAIL_RETRY_MS);
        return G_SOURCE_REMOVE;
    }

    gboolean dirty = tab_has_unsaved_changes(app, tab);
    w->have_pend = FALSE;
    w->loaded = sig;
    w->have_loaded = TRUE;
    if (dirty) {
        char *base = g_path_get_basename(w->path);
        char *msg = g_strdup_printf(_("\"%s\" changed on disk, but this tab has unsaved changes: "
                                      "close it without saving and reopen it to see the new version."), base);
        app->showError(msg);
        g_free(msg);
        g_free(base);
        LOG_UI("file watch: doc=%d changed on disk, tab has unsaved changes: not reloading", w->doc_id);
        return G_SOURCE_REMOVE;
    }

    LOG_UI("file watch: doc=%d changed on disk (%" G_GINT64_FORMAT " bytes), reloading %s", w->doc_id, sig.size, w->path);
    Job *job = g_new0(Job, 1);
    job->type = JOB_RELOAD;
    job->doc_id = w->doc_id;
    job->path = g_strdup(w->path);
    app->pushJob(job);
    return G_SOURCE_REMOVE;
}

static void arm(FileWatch *w, guint ms) {
    if (w->timer) g_source_remove(w->timer);
    w->timer = g_timeout_add(ms, on_timer, w);
}

static void on_monitor_changed(GFileMonitor *monitor, GFile *file, GFile *other, GFileMonitorEvent ev,
                               gpointer user_data) {
    (void)monitor; (void)file;
    FileWatch *w = (FileWatch *)user_data;

    if (ev == G_FILE_MONITOR_EVENT_RENAMED && other) {
        GFile *ours = g_file_new_for_path(w->path);
        if (g_file_equal(other, ours)) ev = G_FILE_MONITOR_EVENT_MOVED_IN;
        g_object_unref(ours);
    }
    switch (ev) {
    case G_FILE_MONITOR_EVENT_CHANGED:
    case G_FILE_MONITOR_EVENT_CHANGES_DONE_HINT:
    case G_FILE_MONITOR_EVENT_CREATED:
    case G_FILE_MONITOR_EVENT_MOVED_IN:
        w->have_pend = FALSE;
        arm(w, FW_DEBOUNCE_MS);
        break;
    default:
        break;
    }
}

void tab_watch_start(App *app, Tab *tab) {
    if (!app || !tab || !tab->path || tab->watch) return;
    FileWatch *w = g_new0(FileWatch, 1);
    w->app = app;
    w->doc_id = tab->doc_id;
    w->path = g_strdup(tab->path);
    GFile *f = g_file_new_for_path(w->path);
    GError *err = NULL;
    w->monitor = g_file_monitor_file(f, G_FILE_MONITOR_WATCH_MOVES, NULL, &err);
    g_object_unref(f);
    if (!w->monitor) {
        LOG_UI("file watch: cannot monitor %s: %s", w->path, err ? err->message : "?");
        g_clear_error(&err);

    } else {
        g_file_monitor_set_rate_limit(w->monitor, 100);
        g_signal_connect(w->monitor, "changed", G_CALLBACK(on_monitor_changed), w);
    }
    tab->watch = w;
}

void tab_watch_note_loaded(Tab *tab) {
    if (!tab || !tab->watch) return;
    FileWatch *w = tab->watch;
    w->have_pend = FALSE;
    w->have_loaded = sig_query(w->path, &w->loaded);
}

void tab_watch_stop(Tab *tab) {
    if (!tab || !tab->watch) return;
    FileWatch *w = tab->watch;
    tab->watch = NULL;
    if (w->timer) g_source_remove(w->timer);
    if (w->monitor) {
        g_signal_handlers_disconnect_by_data(w->monitor, w);
        g_file_monitor_cancel(w->monitor);
        g_object_unref(w->monitor);
    }
    g_free(w->path);
    g_free(w);
}
