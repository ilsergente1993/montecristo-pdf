#ifndef PDFVIEWER_MARKUP_STYLE_BAR_H
#define PDFVIEWER_MARKUP_STYLE_BAR_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*MarkupStyleColorFn)(double r, double g, double b, gpointer user_data);

typedef void (*MarkupStyleWidthFn)(int width_idx, gpointer user_data);

GtkWidget *ui_markup_style_bar_new(const double color_rgb[3], int width_idx,
                                   MarkupStyleColorFn on_color,
                                   MarkupStyleWidthFn on_width,
                                   gpointer user_data);

GtkWidget *ui_width_dropdown_new(int width_idx, MarkupStyleWidthFn on_width, gpointer user_data);

void ui_width_dropdown_set(GtkWidget *dropdown, int width_idx);

#ifdef __cplusplus
}
#endif

#endif
