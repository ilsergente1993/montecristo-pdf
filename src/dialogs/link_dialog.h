#ifndef PDFVIEWER_LINK_DIALOG_H
#define PDFVIEWER_LINK_DIALOG_H

#include <gtk/gtk.h>

typedef void (*LinkDialogDone)(const char *text, const char *url, gpointer user_data);
void show_link_dialog(GtkWindow *parent, const char *title, const char *text, const char *url,
                      LinkDialogDone done, gpointer user_data, GDestroyNotify free_data);

#endif
