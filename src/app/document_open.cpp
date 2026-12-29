#include "document_open.h"

#include <glib.h>
#include <glib/gi18n.h>
#include <gtk/gtk.h>

#include "app_state.h"
#include "cli_apply.h"
#include "../core/tab.h"

Tab *pdfviewer_open_in_new_tab(App *app, const char *path);
Tab *pdfviewer_open_in_new_tab_at(App *app, const char *path, const char *dest_uri);

static const char *const SUPPORTED_DOC_PATTERNS[] = {
    "*.pdf", "*.epub", "*.xps", "*.oxps", "*.cbz", "*.fb2", "*.svg", NULL
};

gboolean app_document_path_is_supported(const char *path) {
    if (!path) return FALSE;
    const char *dot = strrchr(path, '.');
    if (!dot) return FALSE;
    for (int i = 0; SUPPORTED_DOC_PATTERNS[i]; i++) {
        const char *pattern_ext = SUPPORTED_DOC_PATTERNS[i] + 1;
        if (g_ascii_strcasecmp(dot, pattern_ext) == 0) return TRUE;
    }
    return FALSE;
}

void document_open_on_open_response(GObject *source, GAsyncResult *res, gpointer user_data) {
    App *app = (App *)user_data;
    GtkFileDialog *dialog = GTK_FILE_DIALOG(source);
    GFile *file = gtk_file_dialog_open_finish(dialog, res, NULL);
    if (file) {
        char *path = g_file_get_path(file);
        if (path) {
            g_debug("user interaction: file chosen in dialog: %s", path);

            Tab *existing = app->findTabForPath(path);
            if (existing) {
                int idx = app->tabIndex(existing);
                if (idx >= 0 && app->notebook && GTK_IS_NOTEBOOK(app->notebook))
                    gtk_notebook_set_current_page(GTK_NOTEBOOK(app->notebook), idx);
            } else {
                pdfviewer_open_in_new_tab(app, path);
            }
            g_free(path);
        }
        g_object_unref(file);
    } else {
        g_debug("user interaction: open dialog cancelled");
    }
}

void document_open_on_open_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    App *app = (App *)user_data;
    g_debug("user interaction: click 'Open'");

    GtkFileDialog *dialog = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dialog, _("Open document"));

    GtkFileFilter *all_filter = gtk_file_filter_new();
    for (int i = 0; SUPPORTED_DOC_PATTERNS[i]; i++)
        gtk_file_filter_add_pattern(all_filter, SUPPORTED_DOC_PATTERNS[i]);
    gtk_file_filter_set_name(all_filter, _("All supported documents"));

    GtkFileFilter *pdf_filter = gtk_file_filter_new();
    gtk_file_filter_add_pattern(pdf_filter, "*.pdf");
    gtk_file_filter_set_name(pdf_filter, "PDF");

    GtkFileFilter *epub_filter = gtk_file_filter_new();
    gtk_file_filter_add_pattern(epub_filter, "*.epub");
    gtk_file_filter_set_name(epub_filter, "EPUB");

    GtkFileFilter *comics_filter = gtk_file_filter_new();
    gtk_file_filter_add_pattern(comics_filter, "*.cbz");
    gtk_file_filter_set_name(comics_filter, _("Comics (CBZ)"));

    GtkFileFilter *xps_filter = gtk_file_filter_new();
    gtk_file_filter_add_pattern(xps_filter, "*.xps");
    gtk_file_filter_add_pattern(xps_filter, "*.oxps");
    gtk_file_filter_set_name(xps_filter, "XPS");

    GtkFileFilter *fb2_filter = gtk_file_filter_new();
    gtk_file_filter_add_pattern(fb2_filter, "*.fb2");
    gtk_file_filter_set_name(fb2_filter, "FictionBook (FB2)");

    GtkFileFilter *svg_filter = gtk_file_filter_new();
    gtk_file_filter_add_pattern(svg_filter, "*.svg");
    gtk_file_filter_set_name(svg_filter, "SVG");

    GListStore *filters = g_list_store_new(GTK_TYPE_FILE_FILTER);
    g_list_store_append(filters, all_filter);
    g_list_store_append(filters, pdf_filter);
    g_list_store_append(filters, epub_filter);
    g_list_store_append(filters, comics_filter);
    g_list_store_append(filters, xps_filter);
    g_list_store_append(filters, fb2_filter);
    g_list_store_append(filters, svg_filter);
    gtk_file_dialog_set_filters(dialog, G_LIST_MODEL(filters));
    gtk_file_dialog_set_default_filter(dialog, all_filter);
    g_object_unref(all_filter);
    g_object_unref(pdf_filter);
    g_object_unref(epub_filter);
    g_object_unref(comics_filter);
    g_object_unref(xps_filter);
    g_object_unref(fb2_filter);
    g_object_unref(svg_filter);
    g_object_unref(filters);

    gtk_file_dialog_open(dialog, GTK_WINDOW(app->window), NULL,
                         document_open_on_open_response, app);
}

#define DEFERRED_OPEN_FALLBACK_MS 3000

static gboolean deferred_open_step(gpointer data) {
    App *app = (App *)data;
    if (!app->deferred_open_paths || app->deferred_open_paths->len == 0) {
        app->deferred_open_idle = 0;
        return G_SOURCE_REMOVE;
    }
    char *p = (char *)g_ptr_array_steal_index(app->deferred_open_paths, 0);
    CliOptions *o = (CliOptions *)g_ptr_array_steal_index(app->deferred_open_opts, 0);
    Tab *already = app->findTabForPath(p);
    if (already) {

        if (app->open_batch_total > 1) app->open_batch_total--;
        if (o) cli_apply_to_tab(app, already, o);
    } else {
        app->open_keep_current = TRUE;
        Tab *tab = pdfviewer_open_in_new_tab_cli(app, p, o);
        app->open_keep_current = FALSE;
        if (tab && app->open_batch_total > 1 && app->open_batch_doc_ids) {
            int did = tab_doc_id(tab);
            g_array_append_val(app->open_batch_doc_ids, did);
        }
    }
    g_free(p);
    cli_options_free(o);
    return G_SOURCE_CONTINUE;
}

void app_open_deferred_kick(struct App *app) {
    if (!app) return;
    app->deferred_open_lead_doc = -1;
    if (app->deferred_open_timer) {
        g_source_remove(app->deferred_open_timer);
        app->deferred_open_timer = 0;
    }
    if (app->deferred_open_idle || !app->deferred_open_paths || app->deferred_open_paths->len == 0) return;
    app->deferred_open_idle = g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, deferred_open_step, app, NULL);
}

static gboolean deferred_open_timeout(gpointer data) {
    App *app = (App *)data;
    app->deferred_open_timer = 0;
    app_open_deferred_kick(app);
    return G_SOURCE_REMOVE;
}

void app_open_deferred_free(struct App *app) {
    if (!app) return;
    if (app->deferred_open_idle) g_source_remove(app->deferred_open_idle);
    if (app->deferred_open_timer) g_source_remove(app->deferred_open_timer);
    app->deferred_open_idle = app->deferred_open_timer = 0;
    if (app->deferred_open_paths) g_ptr_array_free(app->deferred_open_paths, TRUE);
    app->deferred_open_paths = NULL;
    if (app->deferred_open_opts) g_ptr_array_free(app->deferred_open_opts, TRUE);
    app->deferred_open_opts = NULL;
}

void app_open_files_batch(struct App *app, const char *const *paths, int count) {
    app_open_files_cli(app, paths, count, NULL);
}

void app_open_files_cli(struct App *app, const char *const *paths, int count, const CliOptions *opts) {
    if (!app || !paths || count <= 0) return;

    CliOptions *followers = cli_options_dup_for_followers(opts);
    gboolean first_taken = FALSE;

    GPtrArray *valid_paths = g_ptr_array_new_with_free_func(g_free);

    GPtrArray *valid_opts = g_ptr_array_new_with_free_func((GDestroyNotify)cli_options_free);
    Tab *last_existing = NULL;
    for (int i = 0; i < count; i++) {
        if (!paths[i] || !app_document_path_is_supported(paths[i])) continue;
        const CliOptions *mine = first_taken ? followers : opts;
        first_taken = TRUE;
        Tab *existing = app->findTabForPath(paths[i]);
        if (existing) {
            last_existing = existing;
            if (cli_options_has_document_effect(mine)) cli_apply_to_tab(app, existing, mine);
            continue;
        }
        g_ptr_array_add(valid_paths, g_strdup(paths[i]));
        g_ptr_array_add(valid_opts, cli_options_has_document_effect(mine) ? cli_options_dup(mine) : NULL);
    }
    cli_options_free(followers);

    if (last_existing && valid_paths->len == 0) {
        int idx = app->tabIndex(last_existing);
        if (idx >= 0 && app->notebook && GTK_IS_NOTEBOOK(app->notebook))
            gtk_notebook_set_current_page(GTK_NOTEBOOK(app->notebook), idx);
    }

    int valid_count = (int)valid_paths->len;
    if (valid_count == 0) {
        g_ptr_array_free(valid_paths, TRUE);
        g_ptr_array_free(valid_opts, TRUE);
        return;
    }

    if (valid_count > 1) {
        if (app->open_batch_total > 0 && app->open_batch_completed < app->open_batch_total) {

            app->open_batch_total += valid_count;
        } else {
            app->open_batch_total = valid_count;
            app->open_batch_completed = 0;
            if (app->open_batch_doc_ids) g_array_set_size(app->open_batch_doc_ids, 0);
        }
    }

    for (guint i = 0; i < valid_paths->len; i++) {
        const char *p = (const char *)g_ptr_array_index(valid_paths, i);
        CliOptions *o = (CliOptions *)g_ptr_array_index(valid_opts, i);
        if (i > 0) {
            if (!app->deferred_open_paths) {
                app->deferred_open_paths = g_ptr_array_new_with_free_func(g_free);
                app->deferred_open_opts = g_ptr_array_new_with_free_func((GDestroyNotify)cli_options_free);
            }
            g_ptr_array_add(app->deferred_open_paths, g_strdup(p));
            g_ptr_array_add(app->deferred_open_opts, cli_options_dup(o));
            continue;
        }

        Tab *tab = pdfviewer_open_in_new_tab_cli(app, p, o);
        if (tab && app->open_batch_total > 1 && app->open_batch_doc_ids) {
            int did = tab_doc_id(tab);
            g_array_append_val(app->open_batch_doc_ids, did);
        }
        if (tab && valid_paths->len > 1) {
            app->deferred_open_lead_doc = tab_doc_id(tab);
            if (app->deferred_open_timer) g_source_remove(app->deferred_open_timer);
            app->deferred_open_timer = g_timeout_add(DEFERRED_OPEN_FALLBACK_MS, deferred_open_timeout, app);
        }
    }
    g_ptr_array_free(valid_paths, TRUE);
    g_ptr_array_free(valid_opts, TRUE);
}

void app_open_gfiles_batch(struct App *app, GFile **files, int count) {
    if (!app || !files || count <= 0) return;
    char **paths = g_new0(char *, count);
    for (int i = 0; i < count; i++) {
        paths[i] = files[i] ? g_file_get_path(files[i]) : NULL;
    }
    app_open_files_batch(app, (const char *const *)paths, count);
    for (int i = 0; i < count; i++) g_free(paths[i]);
    g_free(paths);
}

void app_open_gslist_files_batch(struct App *app, GSList *files) {
    if (!app || !files) return;
    guint count = g_slist_length(files);
    if (count == 0) return;
    char **paths = g_new0(char *, count);
    guint idx = 0;
    for (GSList *l = files; l; l = l->next) {
        GFile *file = G_FILE(l->data);
        paths[idx++] = file ? g_file_get_path(file) : NULL;
    }
    app_open_files_batch(app, (const char *const *)paths, (int)count);
    for (guint i = 0; i < count; i++) g_free(paths[i]);
    g_free(paths);
}

void app_open_dropped_file(struct App *app, GFile *file) {
    if (!file) return;
    GFile *files[1] = { file };
    app_open_gfiles_batch(app, files, 1);
}
