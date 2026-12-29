#ifndef PDFVIEWER_EXIF_DIALOG_H
#define PDFVIEWER_EXIF_DIALOG_H

#include <gtk/gtk.h>

#include "../app/app_state.h"

#ifdef __cplusplus
extern "C" {
#endif

void show_exif_window(App *app, const char *error, char **labels, char **values, int count);

#ifdef __cplusplus
}
#endif

#endif
