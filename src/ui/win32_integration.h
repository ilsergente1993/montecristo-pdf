#ifndef PDFVIEWER_WIN32_INTEGRATION_H
#define PDFVIEWER_WIN32_INTEGRATION_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

void win32_integration_early_init(void);

void win32_bring_to_front(GtkWindow *window);

void win32_integration_init(GdkDisplay *display);

void win32_window_state_attach(GtkWindow *window);

void win32_integration_set_color_scheme(int mode);

#ifdef __cplusplus
}
#endif

#endif
