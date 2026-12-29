#ifndef PDFVIEWER_MENU_WIDGETS_H
#define PDFVIEWER_MENU_WIDGETS_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

GtkWidget *ui_menu_check_item_new(const char *action_id, const char *label);
GtkWidget *ui_menu_nav_item_new(const char *action_id, const char *label);
void ui_menu_button_set_flat(GtkWidget *menu_button);

#ifdef __cplusplus
}
#endif

#endif
