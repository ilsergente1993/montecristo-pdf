#include "performance_dialog.h"

#include <gtk/gtk.h>
#include <glib/gi18n.h>

#include "../core/tab_full.h"
#include "../app/app_state.h"
#include "../app/tab_lifecycle.h"
#include "../ui/icon_assets.h"
#include "../ui/theme.h"

static GtkWidget *build_header_label(const char *text) {
    GtkWidget *lbl = gtk_label_new(NULL);
    char *markup = g_markup_printf_escaped("<b>%s</b>", text);
    gtk_label_set_markup(GTK_LABEL(lbl), markup);
    g_free(markup);
    gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
    return lbl;
}

static void on_performance_row_close_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)g_object_get_data(G_OBJECT(button), "app");
    int doc_id = GPOINTER_TO_INT(user_data);
    Tab *tab = app->tabByDocId(doc_id);
    if (tab) close_tab(app, tab);
}

static GtkWidget *build_performance_table(App *app) {
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 24);

    gtk_grid_attach(GTK_GRID(grid), build_header_label(_("Document")), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), build_header_label(_("Memory")), 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), build_header_label(_("Rendered pages")), 2, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), build_header_label("Zoom"), 3, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), 0, 1, 5, 1);

    if (!app->tabs || app->tabs->len == 0) {
        GtkWidget *empty = gtk_label_new(_("No tabs open."));
        gtk_widget_add_css_class(empty, "dim-label");
        gtk_widget_set_margin_top(empty, 8);
        gtk_grid_attach(GTK_GRID(grid), empty, 0, 2, 5, 1);
        return grid;
    }

    for (guint i = 0; i < app->tabs->len; i++) {
        Tab *tab = (Tab *)g_ptr_array_index(app->tabs, i);
        int row = (int)i + 2;

        char *base = g_path_get_basename(tab->path);
        gboolean dirty = tab->annots.dirty || tab->forms.dirty;
        char *name_text = dirty ? g_strdup_printf("\xe2\x97\x8f %s", base) : g_strdup(base);
        GtkWidget *name = gtk_label_new(name_text);
        g_free(name_text);
        g_free(base);
        gtk_label_set_ellipsize(GTK_LABEL(name), PANGO_ELLIPSIZE_MIDDLE);
        gtk_label_set_max_width_chars(GTK_LABEL(name), 32);
        gtk_widget_set_tooltip_text(name, tab->path);
        gtk_label_set_xalign(GTK_LABEL(name), 0.0f);

        double mb = tab->estimateMemoryBytes() / (1024.0 * 1024.0);
        char *mem_text = g_strdup_printf("%.0f MB", mb);
        GtkWidget *mem = gtk_label_new(mem_text);
        g_free(mem_text);
        gtk_label_set_xalign(GTK_LABEL(mem), 0.0f);

        int rendered = 0;
        for (int p = 0; p < tab->page_count; p++)
            if (tab->pages[p].surface) rendered++;
        char *pages_text = g_strdup_printf("%d/%d", rendered, tab->page_count);
        GtkWidget *pages = gtk_label_new(pages_text);
        g_free(pages_text);
        gtk_label_set_xalign(GTK_LABEL(pages), 0.0f);

        char *zoom_text = g_strdup_printf("%.0f%%", tab->zoom * 100.0f);
        GtkWidget *zoom = gtk_label_new(zoom_text);
        g_free(zoom_text);
        gtk_label_set_xalign(GTK_LABEL(zoom), 0.0f);

        GtkWidget *close_btn = gtk_button_new();
        gtk_button_set_child(GTK_BUTTON(close_btn), icon_asset_image_sized("ui-close", 12));
        gtk_widget_add_css_class(close_btn, "flat");
        gtk_button_set_has_frame(GTK_BUTTON(close_btn), FALSE);
        gtk_widget_set_tooltip_text(close_btn, _("Close this tab"));
        g_object_set_data(G_OBJECT(close_btn), "app", app);
        g_signal_connect(close_btn, "clicked", G_CALLBACK(on_performance_row_close_clicked),
                         GINT_TO_POINTER(tab->doc_id));

        gtk_grid_attach(GTK_GRID(grid), name, 0, row, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), mem, 1, row, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), pages, 2, row, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), zoom, 3, row, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), close_btn, 4, row, 1, 1);
    }

    return grid;
}

static gboolean on_performance_refresh_tick(gpointer user_data) {
    GtkWidget *win = GTK_WIDGET(user_data);
    App *app = (App *)g_object_get_data(G_OBJECT(win), "app");
    GtkWidget *scroller = (GtkWidget *)g_object_get_data(G_OBJECT(win), "scroller");
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroller), build_performance_table(app));
    return G_SOURCE_CONTINUE;
}

static void on_performance_window_destroy(GtkWidget *win, gpointer user_data) {
    (void)win;
    g_source_remove(GPOINTER_TO_UINT(user_data));
}

void show_performance_dialog(App *app) {
    GtkWidget *win = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(win), "Performance");
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(app->window));
    gtk_window_set_default_size(GTK_WINDOW(win), 600, 320);
    ui_dialog_window_setup(GTK_WINDOW(win), TRUE);

    GtkWidget *scroller = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroller), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_margin_start(scroller, 16);
    gtk_widget_set_margin_end(scroller, 16);
    gtk_widget_set_margin_top(scroller, 16);
    gtk_widget_set_margin_bottom(scroller, 16);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroller), build_performance_table(app));
    gtk_window_set_child(GTK_WINDOW(win), scroller);

    g_object_set_data(G_OBJECT(win), "app", app);
    g_object_set_data(G_OBJECT(win), "scroller", scroller);
    guint timer_id = g_timeout_add(2000, on_performance_refresh_tick, win);
    g_signal_connect(win, "destroy", G_CALLBACK(on_performance_window_destroy), GUINT_TO_POINTER(timer_id));

    gtk_window_present(GTK_WINDOW(win));
}
