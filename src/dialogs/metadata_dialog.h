#ifndef PDFVIEWER_METADATA_DIALOG_H
#define PDFVIEWER_METADATA_DIALOG_H

#include <gtk/gtk.h>

#include "../app/app_state.h"

#ifdef __cplusplus
extern "C" {
#endif

void show_metadata_window(struct App *app, struct Tab *tab, char **labels, char **values, int count);

#ifdef __cplusplus
}
#endif

#endif
