#ifndef PDFVIEWER_THEME_H
#define PDFVIEWER_THEME_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

gboolean ui_get_monitor_geometry(GtkWidget *window, GdkRectangle *out_geom);
void ui_compute_initial_size(GtkWidget *window, int *out_w, int *out_h);
void ui_load_css(GdkDisplay *display);

void ui_apply_color_scheme(int mode);

gboolean ui_use_native_titlebar(void);

void ui_window_set_header_bar(GtkWindow *win, GtkWidget *header);

GtkWidget *ui_window_wrap_header_bar(GtkWindow *win, GtkWidget *header, GtkWidget *content);

void ui_dialog_window_setup(GtkWindow *win, gboolean can_maximize);

#ifdef __cplusplus
}
#endif

#endif
