#ifndef PDFVIEWER_TOC_PANEL_H
#define PDFVIEWER_TOC_PANEL_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

struct App;

void ui_toc_sync(struct App *app);
void ui_toc_update_search_counts(struct App *app);
GtkWidget *ui_toc_build_panel(struct App *app);
void ui_toc_bind_toggle(struct App *app);

#ifdef __cplusplus
}
#endif

#endif
