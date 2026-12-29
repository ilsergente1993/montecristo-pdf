#ifndef PDFVIEWER_ICON_ASSETS_H
#define PDFVIEWER_ICON_ASSETS_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ICON_ASSET_PIXEL_SIZE 16

#define ICON_ASSET_TOOLBAR_BAR_PIXEL_SIZE 16

void icon_assets_init(GdkDisplay *display);

#define APP_LOGO_ICON_NAME "montecristo-logo"

GtkWidget *icon_asset_logo(int pixel_size);

GtkWidget *icon_asset_image(const char *action_id);

GtkWidget *icon_asset_image_sized(const char *action_id, int pixel_size);

GtkWidget *icon_asset_button(const char *action_id, const char *tooltip);

GtkWidget *icon_asset_toggle_button(const char *action_id, const char *tooltip);

GtkWidget *icon_asset_toolbar_bar_button(const char *action_id, const char *tooltip);
GtkWidget *icon_asset_toolbar_bar_toggle_button(const char *action_id, const char *tooltip);

GtkWidget *icon_asset_toolbar_bar_menu_button(const char *action_id, const char *tooltip);

GtkWidget *icon_asset_close_button(const char *tooltip);

void icon_asset_set_menu_button_icon(GtkMenuButton *menu_button, const char *action_id);

GtkWidget *icon_asset_menu_item(const char *action_id, const char *label);
GtkWidget *icon_asset_menu_item_with_shortcut(const char *action_id, const char *label, const char *shortcut);

#ifdef __cplusplus
}
#endif

#endif
