#ifndef PDFVIEWER_TAB_HOVER_H
#define PDFVIEWER_TAB_HOVER_H

#include <glib.h>
#include <gio/gio.h>

struct App;

#ifdef __cplusplus
extern "C" {
#endif

void confirm_and_open_external_link(struct App *app, const char *url);

void confirm_and_open_local_file(struct App *app, const char *path);

typedef struct {
    guint8 *data;
    gsize size;
} SaveImageRequest;

void on_save_image_response(GObject *source, GAsyncResult *res, gpointer user_data);

#ifdef __cplusplus
}
#endif

#endif
