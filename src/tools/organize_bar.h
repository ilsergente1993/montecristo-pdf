#ifndef PDFVIEWER_ORGANIZE_BAR_H
#define PDFVIEWER_ORGANIZE_BAR_H

#include <gtk/gtk.h>

#include "../core/types.h"

typedef struct OrganizeBar OrganizeBar;

#ifdef __cplusplus
extern "C" {
#endif

GtkWidget *organize_bar_build(App *app);

void on_organize_bar_toggle_clicked(GtkButton *b, gpointer user_data);

void organize_bar_on_saved(App *app, Tab *tab, gboolean ok);

void organize_bar_cancel_after_save(Tab *tab);

gboolean tab_can_organize(Tab *tab);

#ifdef __cplusplus
}
#endif

#endif
