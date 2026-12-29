#include "exif_dialog.h"

#include <glib/gi18n.h>

#include "../ui/theme.h"

static const int VALUE_MAX_WIDTH_CHARS = 48;
static const int DIALOG_MIN_WIDTH = 520;

static GtkWidget *create_titled_modal_window(App *app, const char *title) {
    GtkWidget *win = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(win), title);
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(app->window));
    gtk_window_set_modal(GTK_WINDOW(win), TRUE);
    return win;
}

static int dialog_max_content_height(GtkWidget *win) {
    GdkRectangle geom;
    if (ui_get_monitor_geometry(win, &geom)) return (int)(geom.height * 0.75);
    return 560;
}

static GtkWidget *build_kv_grid(char **labels, char **values, int count) {
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 4);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 16);
    for (int i = 0; i < count; i++) {
        GtkWidget *key_label = gtk_label_new(labels[i]);
        gtk_widget_add_css_class(key_label, "dim-label");
        gtk_label_set_xalign(GTK_LABEL(key_label), 0.0f);
        GtkWidget *value_label = gtk_label_new(values[i]);
        gtk_label_set_xalign(GTK_LABEL(value_label), 0.0f);
        gtk_label_set_selectable(GTK_LABEL(value_label), TRUE);
        gtk_label_set_wrap(GTK_LABEL(value_label), TRUE);

        gtk_label_set_wrap_mode(GTK_LABEL(value_label), PANGO_WRAP_WORD_CHAR);
        gtk_label_set_max_width_chars(GTK_LABEL(value_label), VALUE_MAX_WIDTH_CHARS);
        gtk_widget_set_hexpand(value_label, TRUE);
        gtk_widget_add_css_class(value_label, "mono-data");
        gtk_grid_attach(GTK_GRID(grid), key_label, 0, i, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), value_label, 1, i, 1, 1);
    }
    return grid;
}

void show_exif_window(App *app, const char *error, char **labels, char **values, int count) {
    GtkWidget *win = create_titled_modal_window(app, _("Image Exif Data"));

    ui_dialog_window_setup(GTK_WINDOW(win), TRUE);

    GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_set_margin_start(outer, 16);
    gtk_widget_set_margin_end(outer, 16);
    gtk_widget_set_margin_top(outer, 16);
    gtk_widget_set_margin_bottom(outer, 16);
    gtk_widget_set_size_request(outer, DIALOG_MIN_WIDTH, -1);

    if (error) {
        GtkWidget *msg = gtk_label_new(error);
        gtk_label_set_wrap(GTK_LABEL(msg), TRUE);
        gtk_label_set_max_width_chars(GTK_LABEL(msg), VALUE_MAX_WIDTH_CHARS);
        gtk_box_append(GTK_BOX(outer), msg);
    } else if (count == 0) {
        GtkWidget *empty = gtk_label_new(_("No Exif data available for this image."));
        gtk_label_set_wrap(GTK_LABEL(empty), TRUE);
        gtk_label_set_max_width_chars(GTK_LABEL(empty), VALUE_MAX_WIDTH_CHARS);
        gtk_box_append(GTK_BOX(outer), empty);
    } else {
        GtkWidget *scroller = gtk_scrolled_window_new();
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroller), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
        gtk_scrolled_window_set_propagate_natural_width(GTK_SCROLLED_WINDOW(scroller), TRUE);
        gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scroller), TRUE);

        gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(scroller), dialog_max_content_height(win));
        gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroller), build_kv_grid(labels, values, count));
        gtk_box_append(GTK_BOX(outer), scroller);
    }

    gtk_window_set_child(GTK_WINDOW(win), outer);
    gtk_window_present(GTK_WINDOW(win));
}
