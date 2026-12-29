#ifndef PDFVIEWER_CANVAS_VIEW_H
#define PDFVIEWER_CANVAS_VIEW_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

void on_draw(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer user_data);
void on_draw_marks(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer user_data);

#ifdef __cplusplus
}
#endif

#endif
