#ifndef PDFVIEWER_APPLICATION_H
#define PDFVIEWER_APPLICATION_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

struct App;

typedef void (*pdfviewer_activate_cb)(GtkApplication *gtk_app, gpointer user_data);
typedef void (*pdfviewer_open_cb)(GApplication *app, GFile **files, int n_files,
                                  const char *hint, gpointer user_data);
typedef void (*pdfviewer_shutdown_cb)(GApplication *app, gpointer user_data);

typedef int (*pdfviewer_command_line_cb)(GApplication *app, GApplicationCommandLine *cl,
                                         gpointer user_data);

int pdfviewer_run(int argc, char **argv, struct App *app,
                 pdfviewer_activate_cb activate_cb,
                 pdfviewer_open_cb open_cb,
                 pdfviewer_command_line_cb command_line_cb,
                 pdfviewer_shutdown_cb shutdown_cb,
                 gboolean new_instance);

#ifdef __cplusplus
}
#endif

#endif
