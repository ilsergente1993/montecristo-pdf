#ifndef PDFVIEWER_TAB_NAVIGATION_H
#define PDFVIEWER_TAB_NAVIGATION_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

void on_viewport_width_changed(GtkAdjustment *hadj, GParamSpec *pspec, gpointer user_data);

void on_viewport_height_changed(GtkAdjustment *vadj, GParamSpec *pspec, gpointer user_data);

#ifdef __cplusplus
}
#endif

#endif
