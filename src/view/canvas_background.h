#ifndef PDFVIEWER_CANVAS_BACKGROUND_H
#define PDFVIEWER_CANVAS_BACKGROUND_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

struct App;

GtkWidget *canvas_bg_area_new(struct App *app, GtkWidget *scrolled);

void canvas_bg_changed(struct App *app);

void canvas_bg_free(struct App *app);

#ifdef __cplusplus
}
#endif

#endif
