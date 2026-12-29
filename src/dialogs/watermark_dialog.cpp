#include "watermark_dialog.h"

#include <cstring>

#include <glib/gi18n.h>

#include "../app/app_state.h"
#include "../core/tab_full.h"
#include "../core/app_log.h"
#include "../model/tab_watermark.h"
#include "../ui/theme.h"

struct WatermarkDialogWidgets {
    App *app;
    Tab *tab;
    GtkWidget *win;
    GtkWidget *text_entry;
    GtkWidget *font_dropdown;
    GtkWidget *size_spin;
    GtkWidget *scale_check;
    GtkWidget *color_btn;
    GtkWidget *opacity_spin;
    GtkWidget *rotation_spin;
    GtkWidget *tile_check;
    GtkWidget *density_dropdown;
    GtkWidget *page_mode_dropdown;
    GtkWidget *range_entry;
    GtkWidget *remove_btn;
};

static const char *const FONT_SHORT_NAMES[] = { "Helv", "HeBo", "TiRo", "Cour" };
#define FONT_COUNT ((int)(sizeof(FONT_SHORT_NAMES) / sizeof(FONT_SHORT_NAMES[0])))

static int font_short_name_to_index(const char *short_name) {
    for (int i = 0; i < FONT_COUNT; i++)
        if (strcmp(FONT_SHORT_NAMES[i], short_name) == 0) return i;
    return 0;
}

static void on_page_mode_changed(GObject *dropdown, GParamSpec *, gpointer user_data) {
    WatermarkDialogWidgets *w = static_cast<WatermarkDialogWidgets *>(user_data);
    guint selected = gtk_drop_down_get_selected(GTK_DROP_DOWN(dropdown));
    gtk_widget_set_sensitive(w->range_entry, selected == WATERMARK_PAGES_RANGE);
}

static void on_tile_toggled(GtkCheckButton *check, gpointer user_data) {
    WatermarkDialogWidgets *w = static_cast<WatermarkDialogWidgets *>(user_data);
    gtk_widget_set_sensitive(w->density_dropdown, gtk_check_button_get_active(check));
}

static void apply_from_widgets(WatermarkDialogWidgets *w) {
    const char *text = gtk_editable_get_text(GTK_EDITABLE(w->text_entry));
    if (!text || !*text) return;

    WatermarkConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.text = (char *)text;
    guint font_idx = gtk_drop_down_get_selected(GTK_DROP_DOWN(w->font_dropdown));
    g_strlcpy(cfg.font_short_name, FONT_SHORT_NAMES[font_idx < (guint)FONT_COUNT ? font_idx : 0],
              sizeof(cfg.font_short_name));
    cfg.font_size_pt = gtk_spin_button_get_value(GTK_SPIN_BUTTON(w->size_spin));
    cfg.scale_to_page = gtk_check_button_get_active(GTK_CHECK_BUTTON(w->scale_check));
    const GdkRGBA *rgba = gtk_color_dialog_button_get_rgba(GTK_COLOR_DIALOG_BUTTON(w->color_btn));
    cfg.color[0] = rgba->red;
    cfg.color[1] = rgba->green;
    cfg.color[2] = rgba->blue;
    cfg.opacity = gtk_spin_button_get_value(GTK_SPIN_BUTTON(w->opacity_spin)) / 100.0;
    cfg.rotation_deg = gtk_spin_button_get_value(GTK_SPIN_BUTTON(w->rotation_spin));
    cfg.tiled = gtk_check_button_get_active(GTK_CHECK_BUTTON(w->tile_check));
    cfg.tile_density = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(w->density_dropdown));
    cfg.page_mode = (WatermarkPageMode)gtk_drop_down_get_selected(GTK_DROP_DOWN(w->page_mode_dropdown));
    const char *range = gtk_editable_get_text(GTK_EDITABLE(w->range_entry));
    cfg.page_range = (char *)(range && *range ? range : NULL);

    w->tab->setWatermark(&cfg);
    gtk_widget_set_sensitive(w->remove_btn, TRUE);
    LOG_UI("user interaction: watermark applied, doc=%d, text=\"%s\", rotation=%.0f, opacity=%.0f%%, mode=%d",
           w->tab->doc_id, text, cfg.rotation_deg, cfg.opacity * 100.0, (int)cfg.page_mode);
}

static void on_apply_clicked(GtkButton *, gpointer user_data) {
    apply_from_widgets(static_cast<WatermarkDialogWidgets *>(user_data));
}

static void on_remove_clicked(GtkButton *, gpointer user_data) {
    WatermarkDialogWidgets *w = static_cast<WatermarkDialogWidgets *>(user_data);
    LOG_UI("user interaction: watermark removed, doc=%d", w->tab->doc_id);
    w->tab->clearWatermark();
    gtk_widget_set_sensitive(w->remove_btn, FALSE);
}

static void present_parent_window(App *app) {
    if (app && app->window) gtk_window_present(GTK_WINDOW(app->window));
}

static void on_close_clicked(GtkButton *, gpointer user_data) {
    WatermarkDialogWidgets *w = static_cast<WatermarkDialogWidgets *>(user_data);
    App *app = w->app;
    gtk_window_destroy(GTK_WINDOW(w->win));
    present_parent_window(app);
}

static gboolean on_close_request(GtkWindow *win, gpointer user_data) {
    App *app = static_cast<App *>(user_data);
    present_parent_window(app);
    (void)win;
    return FALSE;
}

static void on_text_changed(GObject *entry, GParamSpec *, gpointer user_data) {
    GtkWidget *apply_btn = GTK_WIDGET(user_data);
    const char *text = gtk_editable_get_text(GTK_EDITABLE(entry));
    gtk_widget_set_sensitive(apply_btn, text && *text);
}

static GtkWidget *labeled_row(const char *label_text, GtkWidget *control) {
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *label = gtk_label_new(label_text);
    gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
    gtk_widget_set_size_request(label, 140, -1);
    gtk_box_append(GTK_BOX(row), label);
    gtk_widget_set_hexpand(control, TRUE);
    gtk_box_append(GTK_BOX(row), control);
    return row;
}

void show_watermark_dialog(App *app, Tab *tab) {
    if (!tab) return;

    GtkWidget *win = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(win), _("Watermark"));
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(app->window));
    gtk_window_set_modal(GTK_WINDOW(win), TRUE);
    gtk_window_set_resizable(GTK_WINDOW(win), FALSE);
    gtk_window_set_default_size(GTK_WINDOW(win), 420, -1);
    ui_dialog_window_setup(GTK_WINDOW(win), FALSE);

    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_start(content, 16);
    gtk_widget_set_margin_end(content, 16);
    gtk_widget_set_margin_top(content, 16);
    gtk_widget_set_margin_bottom(content, 16);
    gtk_window_set_child(GTK_WINDOW(win), content);

    WatermarkDialogWidgets *w = g_new0(WatermarkDialogWidgets, 1);
    w->app = app;
    w->tab = tab;
    w->win = win;

    g_object_set_data_full(G_OBJECT(win), "watermark-widgets", w, g_free);

    g_signal_connect(win, "close-request", G_CALLBACK(on_close_request), app);

    const WatermarkConfig *existing = tab->watermark;

    w->text_entry = gtk_entry_new();
    gtk_editable_set_text(GTK_EDITABLE(w->text_entry), existing ? existing->text : "");
    gtk_entry_set_placeholder_text(GTK_ENTRY(w->text_entry), _("e.g. DRAFT, CONFIDENTIAL, COPY..."));
    gtk_box_append(GTK_BOX(content), labeled_row(_("Text"), w->text_entry));

    static const char *const font_label_strings[] = { _("Helvetica"), _("Helvetica Bold"), _("Times Roman"), _("Courier"), NULL };
    GtkStringList *font_labels = gtk_string_list_new(font_label_strings);
    w->font_dropdown = gtk_drop_down_new(G_LIST_MODEL(font_labels), NULL);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(w->font_dropdown),
        existing ? (guint)font_short_name_to_index(existing->font_short_name) : 0);
    gtk_box_append(GTK_BOX(content), labeled_row(_("Font"), w->font_dropdown));

    w->size_spin = gtk_spin_button_new_with_range(6.0, 300.0, 1.0);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->size_spin), existing ? existing->font_size_pt : 48.0);
    gtk_box_append(GTK_BOX(content), labeled_row(_("Size (pt)"), w->size_spin));

    w->scale_check = gtk_check_button_new_with_label(_("Scale to the page (the size applies to an A4 page)"));
    gtk_check_button_set_active(GTK_CHECK_BUTTON(w->scale_check), existing && existing->scale_to_page);
    gtk_box_append(GTK_BOX(content), w->scale_check);

    GtkColorDialog *color_dialog = gtk_color_dialog_new();
    gtk_color_dialog_set_title(color_dialog, _("Watermark color"));
    gtk_color_dialog_set_with_alpha(color_dialog, FALSE);
    w->color_btn = gtk_color_dialog_button_new(color_dialog);

    GdkRGBA initial_color = { 0.5f, 0.5f, 0.5f, 1.0f };
    if (existing) {
        initial_color.red = (float)existing->color[0];
        initial_color.green = (float)existing->color[1];
        initial_color.blue = (float)existing->color[2];
    }
    gtk_color_dialog_button_set_rgba(GTK_COLOR_DIALOG_BUTTON(w->color_btn), &initial_color);
    gtk_box_append(GTK_BOX(content), labeled_row(_("Color"), w->color_btn));

    w->opacity_spin = gtk_spin_button_new_with_range(1.0, 100.0, 1.0);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->opacity_spin), existing ? existing->opacity * 100.0 : 30.0);
    gtk_box_append(GTK_BOX(content), labeled_row(_("Opacity (%)"), w->opacity_spin));

    w->rotation_spin = gtk_spin_button_new_with_range(-180.0, 180.0, 5.0);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->rotation_spin), existing ? existing->rotation_deg : 45.0);
    gtk_box_append(GTK_BOX(content), labeled_row(_("Rotation (°)"), w->rotation_spin));

    w->tile_check = gtk_check_button_new_with_label(_("Repeat as a tiled pattern"));
    gtk_check_button_set_active(GTK_CHECK_BUTTON(w->tile_check), existing && existing->tiled);
    gtk_box_append(GTK_BOX(content), w->tile_check);

    static const char *const density_label_strings[] = { _("Sparse"), _("Medium"), _("Dense"), NULL };
    GtkStringList *density_labels = gtk_string_list_new(density_label_strings);
    w->density_dropdown = gtk_drop_down_new(G_LIST_MODEL(density_labels), NULL);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(w->density_dropdown), existing ? (guint)existing->tile_density : 1);
    gtk_widget_set_sensitive(w->density_dropdown, existing && existing->tiled);
    gtk_box_append(GTK_BOX(content), labeled_row(_("Density"), w->density_dropdown));
    g_signal_connect(w->tile_check, "toggled", G_CALLBACK(on_tile_toggled), w);

    static const char *const page_mode_label_strings[] = { _("All pages"), _("Current page only"), _("Custom range"), NULL };
    GtkStringList *page_mode_labels = gtk_string_list_new(page_mode_label_strings);
    w->page_mode_dropdown = gtk_drop_down_new(G_LIST_MODEL(page_mode_labels), NULL);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(w->page_mode_dropdown), existing ? (guint)existing->page_mode : 0);
    gtk_box_append(GTK_BOX(content), labeled_row(_("Pages"), w->page_mode_dropdown));

    w->range_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(w->range_entry), _("e.g. 1-3,5,8-9"));
    if (existing && existing->page_mode == WATERMARK_PAGES_RANGE && existing->page_range)
        gtk_editable_set_text(GTK_EDITABLE(w->range_entry), existing->page_range);
    gtk_widget_set_sensitive(w->range_entry, existing && existing->page_mode == WATERMARK_PAGES_RANGE);
    gtk_box_append(GTK_BOX(content), labeled_row(_("Range"), w->range_entry));
    g_signal_connect(w->page_mode_dropdown, "notify::selected", G_CALLBACK(on_page_mode_changed), w);

    GtkWidget *hint = gtk_label_new(_("The watermark is drawn into the page and cannot be selected or searched. "
                                      "To make it removable only by retouching the image, after saving use "
                                      "Optimize PDF > Convert pages to images."));
    gtk_label_set_wrap(GTK_LABEL(hint), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(hint), 48);
    gtk_label_set_xalign(GTK_LABEL(hint), 0.0f);
    gtk_widget_add_css_class(hint, "dim-label");
    gtk_box_append(GTK_BOX(content), hint);

    gtk_box_append(GTK_BOX(content), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));

    GtkWidget *button_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_top(button_row, 4);
    w->remove_btn = gtk_button_new_with_label(_("Remove watermark"));
    gtk_widget_set_sensitive(w->remove_btn, existing != NULL);
    g_signal_connect(w->remove_btn, "clicked", G_CALLBACK(on_remove_clicked), w);
    GtkWidget *close_btn = gtk_button_new_with_label(_("Close"));
    g_signal_connect(close_btn, "clicked", G_CALLBACK(on_close_clicked), w);
    GtkWidget *apply_btn = gtk_button_new_with_label(_("Apply"));
    gtk_widget_add_css_class(apply_btn, "suggested-action");
    gtk_widget_set_sensitive(apply_btn, existing != NULL);
    g_signal_connect(apply_btn, "clicked", G_CALLBACK(on_apply_clicked), w);
    g_signal_connect(w->text_entry, "notify::text", G_CALLBACK(on_text_changed), apply_btn);

    gtk_box_append(GTK_BOX(button_row), w->remove_btn);

    GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(spacer, TRUE);
    gtk_box_append(GTK_BOX(button_row), spacer);
    gtk_box_append(GTK_BOX(button_row), close_btn);
    gtk_box_append(GTK_BOX(button_row), apply_btn);
    gtk_box_append(GTK_BOX(content), button_row);

    gtk_window_present(GTK_WINDOW(win));
}
