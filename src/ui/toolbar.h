#ifndef PDFVIEWER_TOOLBAR_H
#define PDFVIEWER_TOOLBAR_H

#include <gtk/gtk.h>

#include "../app/app_state.h"

#ifdef __cplusplus
extern "C" {
#endif

GtkWidget *build_toolbar_button(App *app);

#ifdef __cplusplus
}
#endif

#endif
