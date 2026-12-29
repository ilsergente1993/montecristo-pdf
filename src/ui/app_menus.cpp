#include "app_menus.h"

#include <gtk/gtk.h>
#include <glib/gi18n.h>

#include "../core/types.h"
#include "../app/app_state.h"
#include "../ui/gtk_helpers.h"
#include "../ui/menu_widgets.h"
#include "../ui/icon_assets.h"
#include "../dialogs/optimize_dialog.h"
#ifdef PDFVIEWER_WITH_NETWORK
#include "../net/update_check.h"
#endif

extern "C" {
void on_file_menu_open_clicked(GtkButton *button, gpointer user_data);
void on_file_menu_new_window_clicked(GtkButton *button, gpointer user_data);
void on_file_menu_close_tab_clicked(GtkButton *button, gpointer user_data);
void on_file_menu_close_all_tabs_clicked(GtkButton *button, gpointer user_data);
void on_file_menu_quit_clicked(GtkButton *button, gpointer user_data);
#ifdef PDFVIEWER_WITH_SESSION
void on_recent_menu_item_clicked(GtkButton *button, gpointer user_data);
#endif
void on_file_popover_closed(GtkPopover *popover, gpointer user_data);
void on_file_popover_key_pressed(GtkEventControllerKey *ctrl, guint keyval, guint keycode,
                                GdkModifierType state, gpointer user_data);
void on_show_about_clicked(GtkButton *button, gpointer user_data);
void on_show_shortcuts_clicked(GtkButton *button, gpointer user_data);
void on_toggle_fullscreen_clicked(GtkButton *button, gpointer user_data);
void on_print_clicked(GtkButton *button, gpointer user_data);
void on_new_window_clicked(GtkButton *button, gpointer user_data);
void on_open_containing_folder_clicked(GtkButton *button, gpointer user_data);
void on_open_pdf_source_clicked(GtkButton *button, gpointer user_data);
void on_save_as_clicked(GtkButton *button, gpointer user_data);
void on_document_properties_clicked(GtkButton *button, gpointer user_data);
void on_continuous_check_clicked(GtkButton *button, gpointer user_data);
void on_dual_check_clicked(GtkButton *button, gpointer user_data);
void on_rotate_left_clicked(GtkButton *button, gpointer user_data);
void on_rotate_right_clicked(GtkButton *button, gpointer user_data);
void on_settings_menu_dialog_clicked(GtkButton *button, gpointer user_data);
void on_performance_menu_dialog_clicked(GtkButton *button, gpointer user_data);
GtkWidget *menu_check_item_new(const char *action_id, const char *label);
GtkWidget *menu_nav_item_new(const char *action_id, const char *label);
void menu_button_set_flat(GtkWidget *menu_button);
}

static GtkWidget *menu_item_button(const char *action_id, const char *label, const char *shortcut = NULL) {
    return icon_asset_menu_item_with_shortcut(action_id, label, shortcut);
}

#ifdef PDFVIEWER_WITH_NETWORK

static void on_update_available_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    GtkWidget *popover = gtk_widget_get_ancestor(GTK_WIDGET(button), GTK_TYPE_POPOVER);
    if (popover) gtk_popover_popdown(GTK_POPOVER(popover));
    update_check_open_site(app);
}
#endif

static void on_optimize_menu_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    GtkWidget *popover = gtk_widget_get_ancestor(GTK_WIDGET(button), GTK_TYPE_POPOVER);
    if (popover) gtk_popover_popdown(GTK_POPOVER(popover));
    show_optimize_dialog(app, app->activeTab());
}

GtkWidget *build_file_menu_button(App *app) {
    GtkWidget *stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(stack), GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT_RIGHT);
    gtk_stack_set_vhomogeneous(GTK_STACK(stack), FALSE);
    gtk_stack_set_hhomogeneous(GTK_STACK(stack), FALSE);

    GtkWidget *main_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(main_box, "menu-page");
    GtkWidget *open_item = menu_item_button("menu-open", _("Open..."), "Ctrl+O");
    GtkWidget *new_window_item = menu_item_button("menu-move-window", _("New Window"));
#ifdef PDFVIEWER_WITH_SESSION
    GtkWidget *recent_item = menu_nav_item_new("menu-recent", _("Recent"));
#endif
    GtkWidget *save_as_item = menu_item_button("menu-save-as", _("Save As..."));
    GtkWidget *close_item = menu_item_button("menu-close-tab", _("Close Tab"), "Ctrl+W");

    GtkWidget *close_all_item = menu_item_button("menu-close-all-tabs", _("Close All Tabs"), "T");
    GtkWidget *sep = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    GtkWidget *quit_item = menu_item_button("menu-quit", _("Quit"));

    app->close_tab_item = close_item;
    app->close_all_tabs_item = close_all_item;
    gtk_widget_set_sensitive(close_all_item, FALSE);
    gtk_widget_set_sensitive(close_item, FALSE);

    app->save_as_item = save_as_item;
    gtk_widget_set_sensitive(save_as_item, FALSE);

    g_signal_connect(open_item, "clicked", G_CALLBACK(on_file_menu_open_clicked), app);
    g_signal_connect(new_window_item, "clicked", G_CALLBACK(on_file_menu_new_window_clicked), app);
#ifdef PDFVIEWER_WITH_SESSION
    g_object_set_data(G_OBJECT(recent_item), "file-stack", stack);
    g_signal_connect(recent_item, "clicked", G_CALLBACK(on_recent_menu_item_clicked), app);
#endif
    g_signal_connect(save_as_item, "clicked", G_CALLBACK(on_save_as_clicked), app);
    g_signal_connect(close_item, "clicked", G_CALLBACK(on_file_menu_close_tab_clicked), app);
    g_signal_connect(close_all_item, "clicked", G_CALLBACK(on_file_menu_close_all_tabs_clicked), app);
    g_signal_connect(quit_item, "clicked", G_CALLBACK(on_file_menu_quit_clicked), app);

    gtk_box_append(GTK_BOX(main_box), open_item);
    gtk_box_append(GTK_BOX(main_box), new_window_item);
#ifdef PDFVIEWER_WITH_SESSION

    gtk_box_append(GTK_BOX(main_box), recent_item);
#endif
    gtk_box_append(GTK_BOX(main_box), save_as_item);
    gtk_box_append(GTK_BOX(main_box), close_item);
    gtk_box_append(GTK_BOX(main_box), close_all_item);
    gtk_box_append(GTK_BOX(main_box), sep);
    gtk_box_append(GTK_BOX(main_box), quit_item);
    gtk_stack_add_named(GTK_STACK(stack), main_box, "main");

    GtkWidget *popover = gtk_popover_new();
    gtk_popover_set_child(GTK_POPOVER(popover), stack);
    g_signal_connect(popover, "closed", G_CALLBACK(on_file_popover_closed), stack);

    GtkEventController *popover_keys = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(popover_keys, GTK_PHASE_CAPTURE);
    g_signal_connect(popover_keys, "key-pressed", G_CALLBACK(on_file_popover_key_pressed), stack);
    gtk_widget_add_controller(popover, popover_keys);

    GtkWidget *menu_button = gtk_menu_button_new();
    gtk_menu_button_set_label(GTK_MENU_BUTTON(menu_button), _("File"));
    gtk_menu_button_set_popover(GTK_MENU_BUTTON(menu_button), popover);
    menu_button_set_flat(menu_button);
    return menu_button;
}

GtkWidget *build_hamburger_menu_button(App *app) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(box, "menu-page");

    GtkWidget *icon_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_add_css_class(icon_row, "linked");
    gtk_widget_set_margin_start(icon_row, 8);
    gtk_widget_set_margin_end(icon_row, 8);
    GtkWidget *print_btn = icon_asset_button("menu-print", _("Print"));
    gtk_widget_remove_css_class(print_btn, "flat");
    gtk_widget_set_hexpand(print_btn, TRUE);
    g_signal_connect(print_btn, "clicked", G_CALLBACK(on_print_clicked), app);
    app->print_item = print_btn;
    gtk_widget_set_sensitive(print_btn, FALSE);

    GtkWidget *fullscreen_btn = icon_asset_button("menu-fullscreen", _("Fullscreen"));
    gtk_widget_remove_css_class(fullscreen_btn, "flat");
    gtk_widget_set_hexpand(fullscreen_btn, TRUE);
    g_signal_connect(fullscreen_btn, "clicked", G_CALLBACK(on_toggle_fullscreen_clicked), app);

    gtk_box_append(GTK_BOX(icon_row), print_btn);
    gtk_box_append(GTK_BOX(icon_row), fullscreen_btn);
    gtk_box_append(GTK_BOX(box), icon_row);
    gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));

    GtkWidget *new_window_item = menu_item_button("menu-move-window", _("Move to New Window"));
    g_signal_connect(new_window_item, "clicked", G_CALLBACK(on_new_window_clicked), app);
    gtk_box_append(GTK_BOX(box), new_window_item);
    gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    app->move_to_window_item = new_window_item;
    gtk_widget_set_sensitive(new_window_item, FALSE);

    GtkWidget *open_folder_item = menu_item_button("menu-open-folder", _("Open Containing Folder"));
    g_signal_connect(open_folder_item, "clicked", G_CALLBACK(on_open_containing_folder_clicked), app);
    gtk_box_append(GTK_BOX(box), open_folder_item);
    app->open_folder_item = open_folder_item;
    gtk_widget_set_sensitive(open_folder_item, FALSE);

    app->continuous_check = menu_check_item_new("menu-continuous-mode", _("Continuous Mode"));
    g_signal_connect(app->continuous_check, "clicked", G_CALLBACK(on_continuous_check_clicked), app);
    gtk_box_append(GTK_BOX(box), app->continuous_check);
    gtk_widget_set_sensitive(app->continuous_check, FALSE);

    app->dual_check = menu_check_item_new("menu-dual-mode", "Dual");
    g_signal_connect(app->dual_check, "clicked", G_CALLBACK(on_dual_check_clicked), app);
    gtk_box_append(GTK_BOX(box), app->dual_check);
    gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    gtk_widget_set_sensitive(app->dual_check, FALSE);

    GtkWidget *rotate_left_item = menu_item_button("menu-rotate-left", _("Rotate Left"));
    GtkWidget *rotate_right_item = menu_item_button("menu-rotate-right", _("Rotate Right"));
    g_signal_connect(rotate_left_item, "clicked", G_CALLBACK(on_rotate_left_clicked), app);
    g_signal_connect(rotate_right_item, "clicked", G_CALLBACK(on_rotate_right_clicked), app);
    gtk_box_append(GTK_BOX(box), rotate_left_item);
    gtk_box_append(GTK_BOX(box), rotate_right_item);
    gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    app->rotate_left_item = rotate_left_item;
    app->rotate_right_item = rotate_right_item;
    gtk_widget_set_sensitive(rotate_left_item, FALSE);
    gtk_widget_set_sensitive(rotate_right_item, FALSE);

    GtkWidget *props_item = menu_item_button("menu-properties", _("Document Properties"));
    g_signal_connect(props_item, "clicked", G_CALLBACK(on_document_properties_clicked), app);
    gtk_box_append(GTK_BOX(box), props_item);
    app->doc_properties_item = props_item;
    gtk_widget_set_sensitive(props_item, FALSE);

    GtkWidget *open_source_item = menu_item_button("menu-pdf-source", _("Open PDF Source"));
    g_signal_connect(open_source_item, "clicked", G_CALLBACK(on_open_pdf_source_clicked), app);
    gtk_box_append(GTK_BOX(box), open_source_item);
    app->open_source_item = open_source_item;
    gtk_widget_set_sensitive(open_source_item, FALSE);

    GtkWidget *optimize_item = menu_item_button("menu-optimize", _("Optimize PDF"));
    g_signal_connect(optimize_item, "clicked", G_CALLBACK(on_optimize_menu_clicked), app);
    gtk_box_append(GTK_BOX(box), optimize_item);
    app->optimize_item = optimize_item;
    gtk_widget_set_sensitive(optimize_item, FALSE);
    gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));

    GtkWidget *settings_dialog_item = menu_item_button("menu-settings", _("Settings"));
    g_signal_connect(settings_dialog_item, "clicked", G_CALLBACK(on_settings_menu_dialog_clicked), app);
    gtk_box_append(GTK_BOX(box), settings_dialog_item);

    GtkWidget *performance_dialog_item = menu_item_button("menu-performance", "Performance...");
    g_signal_connect(performance_dialog_item, "clicked", G_CALLBACK(on_performance_menu_dialog_clicked), app);
    gtk_box_append(GTK_BOX(box), performance_dialog_item);
    gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));

    GtkWidget *shortcuts_item = menu_item_button("menu-shortcuts", _("Keyboard Shortcuts"));
    GtkWidget *about_item = menu_item_button("menu-about", _("About Montecristo"));
    g_signal_connect(shortcuts_item, "clicked", G_CALLBACK(on_show_shortcuts_clicked), app);
    g_signal_connect(about_item, "clicked", G_CALLBACK(on_show_about_clicked), app);
    gtk_box_append(GTK_BOX(box), shortcuts_item);
    gtk_box_append(GTK_BOX(box), about_item);

#ifdef PDFVIEWER_WITH_NETWORK

    GtkWidget *update_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_append(GTK_BOX(update_box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    GtkWidget *update_item = menu_item_button("menu-update", _("New version available"));
    g_signal_connect(update_item, "clicked", G_CALLBACK(on_update_available_clicked), app);
    gtk_box_append(GTK_BOX(update_box), update_item);
    gtk_box_append(GTK_BOX(box), update_box);
    app->update_item = update_box;
    gtk_widget_set_visible(update_box, FALSE);
#endif

    GtkWidget *popover = gtk_popover_new();
    gtk_popover_set_child(GTK_POPOVER(popover), box);

    GtkWidget *menu_button = gtk_menu_button_new();
    icon_asset_set_menu_button_icon(GTK_MENU_BUTTON(menu_button), "ui-menu-hamburger");
    gtk_menu_button_set_popover(GTK_MENU_BUTTON(menu_button), popover);
    menu_button_set_flat(menu_button);
    gtk_widget_set_tooltip_text(menu_button, "Menu");
#ifdef PDFVIEWER_WITH_NETWORK

    GtkWidget *icon = gtk_menu_button_get_child(GTK_MENU_BUTTON(menu_button));
    g_object_ref(icon);
    gtk_menu_button_set_child(GTK_MENU_BUTTON(menu_button), NULL);
    GtkWidget *overlay = gtk_overlay_new();
    gtk_overlay_set_child(GTK_OVERLAY(overlay), icon);
    g_object_unref(icon);
    GtkWidget *badge = gtk_label_new("*");
    gtk_widget_add_css_class(badge, "update-badge");
    gtk_widget_set_halign(badge, GTK_ALIGN_END);
    gtk_widget_set_valign(badge, GTK_ALIGN_START);
    gtk_widget_set_can_target(badge, FALSE);
    gtk_widget_set_visible(badge, FALSE);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), badge);
    gtk_menu_button_set_child(GTK_MENU_BUTTON(menu_button), overlay);
    app->update_badge = badge;
    update_check_sync_ui(app);
#endif
    return menu_button;
}
