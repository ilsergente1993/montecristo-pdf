#ifndef PDFVIEWER_TAB_TITLE_H
#define PDFVIEWER_TAB_TITLE_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

GtkWidget *tab_title_new(const char *text, GtkWidget **full_label);

void tab_title_set_dirty(GtkWidget *title, gboolean dirty);
gboolean tab_title_get_dirty(GtkWidget *title);

#ifdef __cplusplus
}
#endif

#endif
