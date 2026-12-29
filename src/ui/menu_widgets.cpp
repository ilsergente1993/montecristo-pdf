#include "menu_widgets.h"

#include "gtk_helpers.h"
#include "icon_assets.h"

GtkWidget *ui_menu_check_item_new(const char *action_id, const char *label) {
    GtkWidget *btn = gtk_button_new();
    gtk_button_set_has_frame(GTK_BUTTON(btn), FALSE);
    gtk_widget_set_halign(btn, GTK_ALIGN_FILL);
    gtk_widget_add_css_class(btn, "menu-popover-item");

    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *icon = icon_asset_image(action_id);
    gtk_widget_set_valign(icon, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(row), icon);
    GtkWidget *lbl = gtk_label_new(label);
    gtk_widget_set_halign(lbl, GTK_ALIGN_START);
    gtk_widget_set_valign(lbl, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(lbl, TRUE);

    static const char *const check_icon_candidates[] = { "object-select-symbolic", "emblem-ok-symbolic", NULL };
    const char *check_icon_name = ui_resolve_icon_name(check_icon_candidates, check_icon_candidates[0]);
    GtkWidget *check_icon = gtk_image_new_from_icon_name(check_icon_name);
    gtk_widget_set_opacity(check_icon, 0.0);
    gtk_widget_set_halign(check_icon, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(check_icon, GTK_ALIGN_CENTER);

    GtkWidget *indicator = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_add_css_class(indicator, "menu-check-indicator");
    gtk_widget_set_valign(indicator, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(indicator), check_icon);

    gtk_box_append(GTK_BOX(row), lbl);
    gtk_box_append(GTK_BOX(row), indicator);
    gtk_button_set_child(GTK_BUTTON(btn), row);
    g_object_set_data(G_OBJECT(btn), "check-icon", check_icon);
    g_object_set_data(G_OBJECT(btn), "check-indicator", indicator);
    return btn;
}

GtkWidget *ui_menu_nav_item_new(const char *action_id, const char *label) {
    GtkWidget *btn = gtk_button_new();
    gtk_button_set_has_frame(GTK_BUTTON(btn), FALSE);
    gtk_widget_set_halign(btn, GTK_ALIGN_FILL);
    gtk_widget_add_css_class(btn, "menu-popover-item");

    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);

    GtkWidget *icon = icon_asset_image(action_id);
    gtk_widget_set_valign(icon, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(row), icon);
    GtkWidget *lbl = gtk_label_new(label);
    gtk_widget_set_halign(lbl, GTK_ALIGN_START);
    gtk_widget_set_valign(lbl, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(lbl, TRUE);

    GtkWidget *chevron = icon_asset_image("nav-next-page");
    gtk_widget_add_css_class(chevron, "dim-label");
    gtk_widget_set_valign(chevron, GTK_ALIGN_CENTER);

    gtk_box_append(GTK_BOX(row), lbl);
    gtk_box_append(GTK_BOX(row), chevron);
    gtk_button_set_child(GTK_BUTTON(btn), row);
    return btn;
}

void ui_menu_button_set_flat(GtkWidget *menu_button) {

    gtk_menu_button_set_has_frame(GTK_MENU_BUTTON(menu_button), FALSE);
    gtk_widget_add_css_class(menu_button, "flat");
    GtkWidget *inner = gtk_widget_get_first_child(menu_button);
    if (inner) gtk_widget_add_css_class(inner, "flat");
}
