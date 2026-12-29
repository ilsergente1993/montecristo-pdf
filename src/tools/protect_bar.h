#ifndef PROTECT_BAR_H
#define PROTECT_BAR_H

#include <gtk/gtk.h>
#include "../core/types.h"

typedef struct ProtectBar ProtectBar;

#ifdef __cplusplus
extern "C" {
#endif

GtkWidget *protect_bar_build(App *app);

void protect_bar_toggle_visible(App *app);

void protect_bar_sync(App *app);

void protect_bar_close(App *app);

void protect_bar_set_undercover(App *app, Tab *tab, gboolean on);

void protect_bar_toggle_undercover_shape(Tab *tab);

void protect_bar_show_undercover_hint(Tab *tab);

void on_protect_bar_toggle_clicked(GtkButton *b, gpointer user_data);

void protect_bar_notify_result(App *app, int doc_id, gboolean is_removal, gboolean in_place,
                                const char *dest_path, const char *error);

ProtectBar *app_get_protect_bar_ctrl(App *app);
void app_set_protect_bar_ctrl(App *app, ProtectBar *ctrl);

gboolean tab_can_protect(Tab *tab);

gboolean tab_is_encrypted(Tab *tab);

#ifdef __cplusplus
}
#endif

#endif
