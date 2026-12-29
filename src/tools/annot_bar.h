#ifndef ANNOT_BAR_H
#define ANNOT_BAR_H

#include <gtk/gtk.h>
#include "../core/types.h"

#include "../app/app_bridge.h"

typedef struct AnnotBar AnnotBar;

#ifdef __cplusplus
extern "C" {
#endif

GtkWidget *annot_bar_build(App *app);

void annot_bar_toggle_visible(App *app);

void annot_bar_close(App *app);

void on_annot_bar_toggle_clicked(GtkButton *b, gpointer user_data);

AnnotBar *app_get_annot_bar_ctrl(App *app);
void app_set_annot_bar_ctrl(App *app, AnnotBar *ctrl);

#ifdef __cplusplus
}
#endif

#endif
