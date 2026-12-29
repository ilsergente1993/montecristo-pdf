#ifndef PDFVIEWER_PRIORITY_BAR_H
#define PDFVIEWER_PRIORITY_BAR_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PRIORITY_BAR_START,
    PRIORITY_BAR_CENTER,
    PRIORITY_BAR_END,
} PriorityBarSlot;

GtkWidget *priority_bar_new(int spacing);

#define PRIORITY_BAR_PINNED G_MAXINT
void priority_bar_add(GtkWidget *bar, GtkWidget *child, PriorityBarSlot slot, int hide_rank);

void priority_bar_set_floor(GtkWidget *bar, GtkWidget *child, int floor);

void priority_bar_set_gap_before(GtkWidget *bar, GtkWidget *child, int gap);

GtkWidget *ui_hscroll_wrap(GtkWidget *bar);

#ifdef __cplusplus
}
#endif

#endif
