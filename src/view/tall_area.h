#ifndef PDFVIEWER_TALL_AREA_H
#define PDFVIEWER_TALL_AREA_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

GtkWidget *tall_area_new(GtkDrawingAreaDrawFunc draw_func, gpointer user_data);

void tall_area_follow(GtkWidget *area, GtkScrolledWindow *scrolled);

#ifdef __cplusplus
}
#endif

#endif
