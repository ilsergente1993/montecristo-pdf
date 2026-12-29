#ifndef PDFVIEWER_DOCUMENT_OPEN_H
#define PDFVIEWER_DOCUMENT_OPEN_H

#include <gtk/gtk.h>

#include "../core/cli_options.h"

#ifdef __cplusplus
extern "C" {
#endif

struct App;
struct Tab;

Tab *pdfviewer_open_in_new_tab(struct App *app, const char *path);

Tab *pdfviewer_open_in_new_tab_at(struct App *app, const char *path, const char *dest_uri);

Tab *pdfviewer_open_in_new_tab_cli(struct App *app, const char *path, const CliOptions *opts);
void document_open_on_open_response(GObject *source, GAsyncResult *res, gpointer user_data);
void document_open_on_open_clicked(GtkButton *button, gpointer user_data);

gboolean app_document_path_is_supported(const char *path);

gboolean app_open_in_new_window(struct App *app, const char *path, const char *dest_uri);
void app_open_dropped_file(struct App *app, GFile *file);
void app_open_files_batch(struct App *app, const char *const *paths, int count);

void app_open_files_cli(struct App *app, const char *const *paths, int count, const CliOptions *opts);
void app_open_gfiles_batch(struct App *app, GFile **files, int count);
void app_open_gslist_files_batch(struct App *app, GSList *files);

void app_open_deferred_kick(struct App *app);

void app_open_deferred_free(struct App *app);

#ifdef __cplusplus
}
#endif

#endif
