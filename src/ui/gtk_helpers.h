#ifndef PDFVIEWER_GTK_HELPERS_H
#define PDFVIEWER_GTK_HELPERS_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

const char *ui_resolve_icon_name(const char *const *candidates, const char *fallback);
GtkWidget *ui_icon_button(const char *const *icon_candidates,
                          const char *fallback_label,
                          const char *tooltip);
GtkWidget *ui_icon_toggle_button(const char *const *icon_candidates,
                                const char *fallback_label,
                                const char *tooltip);

#ifdef __cplusplus
}
#endif

#endif
