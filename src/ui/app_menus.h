#ifndef PDFVIEWER_APP_MENUS_H
#define PDFVIEWER_APP_MENUS_H

#include <gtk/gtk.h>

#include "../app/app_state.h"

#ifdef __cplusplus
extern "C" {
#endif

GtkWidget *build_file_menu_button(App *app);
GtkWidget *build_hamburger_menu_button(App *app);

#ifdef __cplusplus
}
#endif

#endif
