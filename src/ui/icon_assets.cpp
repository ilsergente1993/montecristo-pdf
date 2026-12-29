#include "icon_assets.h"
#include "menu_widgets.h"

#include <cstdio>

static gboolean g_icon_assets_registered = FALSE;

void icon_assets_init(GdkDisplay *display) {
    if (g_icon_assets_registered) return;
    g_icon_assets_registered = TRUE;
    GtkIconTheme *theme = gtk_icon_theme_get_for_display(display);
    gtk_icon_theme_add_resource_path(theme, "/org/pdfviewer/icons");

    gtk_window_set_default_icon_name(APP_LOGO_ICON_NAME);
}

GtkWidget *icon_asset_logo(int pixel_size) {
    GtkWidget *img = gtk_image_new_from_icon_name(APP_LOGO_ICON_NAME);
    gtk_image_set_pixel_size(GTK_IMAGE(img), pixel_size);
    return img;
}

GtkWidget *icon_asset_image_sized(const char *action_id, int pixel_size) {
    char name[256];
    snprintf(name, sizeof(name), "%s-symbolic", action_id);
    GtkWidget *img = gtk_image_new_from_icon_name(name);
    gtk_image_set_pixel_size(GTK_IMAGE(img), pixel_size);
    return img;
}

GtkWidget *icon_asset_image(const char *action_id) {
    return icon_asset_image_sized(action_id, ICON_ASSET_PIXEL_SIZE);
}

GtkWidget *icon_asset_button(const char *action_id, const char *tooltip) {
    GtkWidget *btn = gtk_button_new();
    gtk_button_set_child(GTK_BUTTON(btn), icon_asset_image(action_id));
    gtk_widget_add_css_class(btn, "flat");
    gtk_widget_set_tooltip_text(btn, tooltip);
    return btn;
}

GtkWidget *icon_asset_toggle_button(const char *action_id, const char *tooltip) {
    GtkWidget *btn = gtk_toggle_button_new();
    gtk_button_set_child(GTK_BUTTON(btn), icon_asset_image(action_id));
    gtk_widget_add_css_class(btn, "flat");
    gtk_widget_set_tooltip_text(btn, tooltip);
    return btn;
}

GtkWidget *icon_asset_toolbar_bar_button(const char *action_id, const char *tooltip) {
    GtkWidget *btn = gtk_button_new();
    gtk_button_set_child(GTK_BUTTON(btn), icon_asset_image_sized(action_id, ICON_ASSET_TOOLBAR_BAR_PIXEL_SIZE));
    gtk_widget_add_css_class(btn, "flat");

    gtk_widget_set_valign(btn, GTK_ALIGN_CENTER);
    gtk_widget_set_tooltip_text(btn, tooltip);
    return btn;
}

GtkWidget *icon_asset_toolbar_bar_menu_button(const char *action_id, const char *tooltip) {
    GtkWidget *btn = gtk_menu_button_new();
    gtk_menu_button_set_child(GTK_MENU_BUTTON(btn), icon_asset_image_sized(action_id, ICON_ASSET_TOOLBAR_BAR_PIXEL_SIZE));
    ui_menu_button_set_flat(btn);
    gtk_widget_set_valign(btn, GTK_ALIGN_CENTER);
    gtk_widget_set_tooltip_text(btn, tooltip);
    return btn;
}

GtkWidget *icon_asset_toolbar_bar_toggle_button(const char *action_id, const char *tooltip) {
    GtkWidget *btn = gtk_toggle_button_new();
    gtk_button_set_child(GTK_BUTTON(btn), icon_asset_image_sized(action_id, ICON_ASSET_TOOLBAR_BAR_PIXEL_SIZE));
    gtk_widget_add_css_class(btn, "flat");

    gtk_widget_set_valign(btn, GTK_ALIGN_CENTER);
    gtk_widget_set_tooltip_text(btn, tooltip);
    return btn;
}

GtkWidget *icon_asset_close_button(const char *tooltip) {
    GtkWidget *btn = gtk_button_new();
    gtk_button_set_child(GTK_BUTTON(btn), icon_asset_image_sized("ui-close", 12));
    gtk_widget_add_css_class(btn, "flat");
    gtk_button_set_has_frame(GTK_BUTTON(btn), FALSE);
    gtk_widget_add_css_class(btn, "close-button");
    gtk_widget_set_valign(btn, GTK_ALIGN_CENTER);
    if (tooltip) gtk_widget_set_tooltip_text(btn, tooltip);
    return btn;
}

void icon_asset_set_menu_button_icon(GtkMenuButton *menu_button, const char *action_id) {
    gtk_menu_button_set_child(menu_button, icon_asset_image(action_id));
}

GtkWidget *icon_asset_menu_item_with_shortcut(const char *action_id, const char *label, const char *shortcut) {
    GtkWidget *btn = gtk_button_new();
    gtk_button_set_has_frame(GTK_BUTTON(btn), FALSE);
    gtk_widget_set_halign(btn, GTK_ALIGN_FILL);
    gtk_widget_add_css_class(btn, "menu-popover-item");

    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);

    GtkWidget *icon = icon_asset_image(action_id);
    gtk_widget_set_valign(icon, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(row), icon);
    GtkWidget *lbl = gtk_label_new(NULL);
    if (shortcut && shortcut[0]) {
        char *escaped_label = g_markup_escape_text(label, -1);
        char *escaped_sc = g_markup_escape_text(shortcut, -1);
        char *markup = g_strdup_printf("%s <span alpha=\"55%%\" size=\"smaller\">(%s)</span>", escaped_label, escaped_sc);
        gtk_label_set_markup(GTK_LABEL(lbl), markup);
        g_free(markup);
        g_free(escaped_sc);
        g_free(escaped_label);
    } else {
        gtk_label_set_text(GTK_LABEL(lbl), label);
    }
    gtk_widget_set_halign(lbl, GTK_ALIGN_START);
    gtk_widget_set_valign(lbl, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(lbl, TRUE);
    gtk_box_append(GTK_BOX(row), lbl);

    gtk_button_set_child(GTK_BUTTON(btn), row);
    return btn;
}

GtkWidget *icon_asset_menu_item(const char *action_id, const char *label) {
    return icon_asset_menu_item_with_shortcut(action_id, label, NULL);
}
