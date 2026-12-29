#ifndef PDFVIEWER_UNDERCOVER_BIN_H
#define PDFVIEWER_UNDERCOVER_BIN_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

struct Tab;

GtkWidget *undercover_bin_new(struct Tab *tab, GtkWidget *child);

void undercover_bin_forget_tab(GtkWidget *bin);

void undercover_refresh(struct Tab *tab);

void undercover_watch_popover(GtkWidget *popover, struct Tab *tab);

#ifdef __cplusplus
}
#endif

#endif
