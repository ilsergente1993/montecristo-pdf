#ifndef PDFVIEWER_TAB_SLOT_H
#define PDFVIEWER_TAB_SLOT_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

GtkWidget *tab_slot_new(GtkWidget *child, int trailing_gap);

void tab_slot_animate_to(GtkWidget *slot, double factor);

#ifdef __cplusplus
}
#endif

#endif
