#ifndef PDFVIEWER_TAB_LAYOUT_H
#define PDFVIEWER_TAB_LAYOUT_H

#include <gtk/gtk.h>

struct App;

#ifdef __cplusplus
extern "C" {
#endif

void rotate_page_point(int rotation, double pw, double ph, double x, double y, double *out_x, double *out_y);
void rotate_page_rect(int rotation, double pw, double ph,
                       double x0, double y0, double x1, double y1,
                       double *out_x0, double *out_y0, double *out_x1, double *out_y1);
void rotated_page_size(int rotation, double pw, double ph, double *out_w, double *out_h);
void unrotate_page_point(int rotation, double pw, double ph, double x, double y, double *out_x, double *out_y);

void update_status(struct App *app);

void on_scroll_changed(GtkAdjustment *vadj, gpointer user_data);

#ifdef __cplusplus
}

struct Tab;

void tab_arm_redraw_settle(Tab *tab);
double tab_page_gap_h(const Tab *tab);
double tab_page_gap_v(const Tab *tab);
#endif

#endif
