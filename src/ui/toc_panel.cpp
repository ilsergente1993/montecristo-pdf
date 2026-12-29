#include "toc_panel.h"

#include <gtk/gtk.h>
#include <glib/gi18n.h>

#include "../core/types.h"
#include "../../src/app/app_state.h"
#include "../../src/core/app_log.h"
#include "../../src/core/tab.h"
#include "../../src/ui/gtk_helpers.h"
#include "../../src/ui/icon_assets.h"
#ifdef PDFVIEWER_WITH_ORGANIZE
#include "../../src/model/organize.h"
#endif

static void on_toc_entry_clicked(GtkButton *button, gpointer user_data);
static void on_toc_toggle_clicked(GtkButton *button, gpointer user_data);
static void on_toc_close_clicked(GtkButton *button, gpointer user_data);
static void on_toc_toggle_open_toggled(GtkToggleButton *button, gpointer user_data);
static GtkWidget *build_toc_lines_widget(int level, gboolean is_last, GArray *ancestor_last);
static GtkWidget *build_toc_entry_widget(App *app, TocEntry *e, int level, gboolean is_last, GArray *ancestor_last);
static GtkWidget *build_toc_root_widget(App *app, TocEntry *e);
static void toc_flatten(TocEntry **entries, int count, GPtrArray *out);
static GHashTable *toc_compute_hit_counts(Tab *tab, GPtrArray *flat);

#define TOC_INDENT_W 14
#define TOC_TOGGLE_W 18

typedef struct {
    int level;
    gboolean is_last;
    gboolean *ancestor_last;
} TocLineData;

static void toc_line_data_free(gpointer data) {
    TocLineData *d = (TocLineData *)data;
    g_free(d->ancestor_last);
    g_free(d);
}

static void toc_lines_draw(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer user_data) {
    (void)width;
    TocLineData *d = (TocLineData *)user_data;
    GdkRGBA color;
    gtk_widget_get_color(GTK_WIDGET(area), &color);
    gdk_cairo_set_source_rgba(cr, &color);
    cairo_set_line_width(cr, 1.0);

    for (int c = 0; c < d->level - 1; c++) {
        if (d->ancestor_last[c]) continue;
        double x = floor(c * TOC_INDENT_W + TOC_INDENT_W / 2.0) + 0.5;
        cairo_move_to(cr, x, 0);
        cairo_line_to(cr, x, height);
        cairo_stroke(cr);
    }

    double xc = floor((d->level - 1) * TOC_INDENT_W + TOC_INDENT_W / 2.0) + 0.5;
    double ymid = floor(height / 2.0) + 0.5;
    cairo_move_to(cr, xc, 0);
    cairo_line_to(cr, xc, d->is_last ? ymid : height);
    cairo_stroke(cr);
    cairo_move_to(cr, xc, ymid);
    cairo_line_to(cr, d->level * TOC_INDENT_W, ymid);
    cairo_stroke(cr);
}

static GtkWidget *build_toc_lines_widget(int level, gboolean is_last, GArray *ancestor_last) {
    if (level == 0) return NULL;
    GtkWidget *area = gtk_drawing_area_new();
    gtk_widget_set_size_request(area, level * TOC_INDENT_W, -1);
    gtk_widget_add_css_class(area, "dim-label");

    TocLineData *d = g_new0(TocLineData, 1);
    d->level = level;
    d->is_last = is_last;
    d->ancestor_last = g_new0(gboolean, ancestor_last->len);
    for (guint i = 0; i < ancestor_last->len; i++) d->ancestor_last[i] = g_array_index(ancestor_last, gboolean, i);

    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(area), toc_lines_draw, d, toc_line_data_free);
    return area;
}

static GtkWidget *build_toc_entry_widget(App *app, TocEntry *e, int level, gboolean is_last, GArray *ancestor_last) {
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);

    GtkWidget *lines = build_toc_lines_widget(level, is_last, ancestor_last);
    if (lines) gtk_box_append(GTK_BOX(row), lines);

    GtkWidget *toggle = NULL;
    if (e->n_children > 0) {
        toggle = icon_asset_button("nav-next-page", _("Expand/collapse"));
        gtk_widget_add_css_class(toggle, "toc-toggle-btn");
        gtk_widget_set_size_request(toggle, TOC_TOGGLE_W, -1);
        gtk_box_append(GTK_BOX(row), toggle);
    } else {
        GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_set_size_request(spacer, TOC_TOGGLE_W, -1);
        gtk_box_append(GTK_BOX(row), spacer);
    }

    GtkWidget *btn = gtk_button_new();
    gtk_button_set_has_frame(GTK_BUTTON(btn), FALSE);
    gtk_widget_set_halign(btn, GTK_ALIGN_FILL);
    gtk_widget_set_hexpand(btn, TRUE);
    gtk_widget_add_css_class(btn, "menu-popover-item");

    GtkWidget *btn_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    GtkWidget *title_label = gtk_label_new(e->title);
    gtk_widget_set_halign(title_label, GTK_ALIGN_START);
    gtk_label_set_ellipsize(GTK_LABEL(title_label), PANGO_ELLIPSIZE_END);
    gtk_box_append(GTK_BOX(btn_row), title_label);

    GtkWidget *count_label = gtk_label_new(NULL);
    gtk_widget_add_css_class(count_label, "toc-search-count");
    gtk_widget_set_halign(count_label, GTK_ALIGN_START);
    gtk_widget_set_valign(count_label, GTK_ALIGN_CENTER);
    gtk_widget_set_visible(count_label, FALSE);
    g_object_set_data(G_OBJECT(count_label), "toc-entry", e);
    gtk_box_append(GTK_BOX(btn_row), count_label);
    g_ptr_array_add(app->toc_count_labels, count_label);

    gtk_button_set_child(GTK_BUTTON(btn), btn_row);
    gtk_widget_set_tooltip_text(btn, e->title);
    if (e->target_page < 0 && !e->is_external) gtk_widget_set_sensitive(btn, FALSE);
    g_object_set_data(G_OBJECT(btn), "toc-entry", e);
    g_signal_connect(btn, "clicked", G_CALLBACK(on_toc_entry_clicked), app);
    gtk_box_append(GTK_BOX(row), btn);
    gtk_box_append(GTK_BOX(vbox), row);

    if (e->n_children > 0) {
        GtkWidget *children_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
        if (level > 0) g_array_append_val(ancestor_last, is_last);
        for (int i = 0; i < e->n_children; i++) {
            gboolean child_is_last = (i == e->n_children - 1);
            gtk_box_append(GTK_BOX(children_box), build_toc_entry_widget(app, e->children[i], level + 1, child_is_last, ancestor_last));
        }
        if (level > 0) g_array_remove_index(ancestor_last, ancestor_last->len - 1);
        gtk_widget_set_visible(children_box, e->is_open);
        gtk_box_append(GTK_BOX(vbox), children_box);

        gtk_button_set_child(GTK_BUTTON(toggle), icon_asset_image(e->is_open ? "toc-expand" : "nav-next-page"));
        g_signal_connect(toggle, "clicked", G_CALLBACK(on_toc_toggle_clicked), children_box);
    }

    return vbox;
}

static GtkWidget *build_toc_root_widget(App *app, TocEntry *e) {
    GArray *ancestor_last = g_array_new(FALSE, FALSE, sizeof(gboolean));
    GtkWidget *w = build_toc_entry_widget(app, e, 0, FALSE, ancestor_last);
    g_array_free(ancestor_last, TRUE);
    return w;
}

static void toc_flatten(TocEntry **entries, int count, GPtrArray *out) {
    for (int i = 0; i < count; i++) {
        g_ptr_array_add(out, entries[i]);
        toc_flatten(entries[i]->children, entries[i]->n_children, out);
    }
}

static GHashTable *toc_compute_hit_counts(Tab *tab, GPtrArray *flat) {
    GHashTable *counts = g_hash_table_new(NULL, NULL);
    int next_resolvable_page = tab_page_count(tab);
    for (int i = (int)flat->len - 1; i >= 0; i--) {
        TocEntry *e = (TocEntry *)g_ptr_array_index(flat, i);
        if (e->target_page < 0) continue;
        int end_page = next_resolvable_page - 1;
        if (end_page < e->target_page) end_page = e->target_page;
        if (end_page > tab_page_count(tab) - 1) end_page = tab_page_count(tab) - 1;
        int total = 0;
        for (int p = e->target_page; p <= end_page; p++) total += tab_page_hit_count(tab, p);
        g_hash_table_insert(counts, e, GINT_TO_POINTER(total));
        next_resolvable_page = e->target_page;
    }
    return counts;
}

static void update_toc_search_counts(App *app) {
    Tab *tab = app->activeTab();
    gboolean searching = tab_is_searching(tab);

    GHashTable *counts = NULL;
    if (searching && tab_toc_count(tab) > 0) {
        GPtrArray *flat = g_ptr_array_new();
        int toc_count = 0;
        TocEntry **entries = tab_toc_entries(tab, &toc_count);
        toc_flatten(entries, toc_count, flat);
        counts = toc_compute_hit_counts(tab, flat);
        g_ptr_array_free(flat, TRUE);
    }

    for (guint i = 0; i < app->toc_count_labels->len; i++) {
        GtkWidget *label = GTK_WIDGET(g_ptr_array_index(app->toc_count_labels, i));
        TocEntry *e = (TocEntry *)g_object_get_data(G_OBJECT(label), "toc-entry");
        int count = counts ? GPOINTER_TO_INT(g_hash_table_lookup(counts, e)) : 0;
        if (count > 0) {
            char buf[32];
            snprintf(buf, sizeof(buf), "%d", count);
            gtk_label_set_text(GTK_LABEL(label), buf);
        }
        gtk_widget_set_visible(label, count > 0);
    }

    if (counts) g_hash_table_destroy(counts);
}

static void ui_toc_sync_internal(App *app) {
    GtkWidget *child;
    while ((child = gtk_widget_get_first_child(app->toc_content_box))) gtk_box_remove(GTK_BOX(app->toc_content_box), child);
    g_ptr_array_set_size(app->toc_count_labels, 0);

    Tab *tab = app->activeTab();
    if (!tab_has_loaded_document(tab) || tab_toc_count(tab) == 0) {
        gtk_widget_set_visible(app->toc_empty_label, TRUE);
        gtk_box_append(GTK_BOX(app->toc_content_box), app->toc_empty_label);
        return;
    }

    gtk_widget_set_visible(app->toc_empty_label, FALSE);
    int toc_count = 0;
    TocEntry **entries = tab_toc_entries(tab, &toc_count);
    for (int i = 0; i < toc_count; i++) gtk_box_append(GTK_BOX(app->toc_content_box), build_toc_root_widget(app, entries[i]));
    update_toc_search_counts(app);
}

static int toc_section_last_page(Tab *tab, TocEntry *entry) {
    int last = tab_page_count(tab) - 1;
    GPtrArray *flat = g_ptr_array_new();
    int toc_count = 0;
    TocEntry **entries = tab_toc_entries(tab, &toc_count);
    toc_flatten(entries, toc_count, flat);
    gboolean found = FALSE;
    for (guint i = 0; i < flat->len; i++) {
        TocEntry *e = (TocEntry *)g_ptr_array_index(flat, i);
        if (!found) { found = (e == entry); continue; }
        if (e->target_page < 0) continue;
        last = e->target_page - 1;
        break;
    }
    g_ptr_array_free(flat, TRUE);
    return last < entry->target_page ? entry->target_page : last;
}

static void on_toc_entry_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    TocEntry *e = (TocEntry *)g_object_get_data(G_OBJECT(button), "toc-entry");
    Tab *tab = app->activeTab();
    if (!tab || !e) return;
    tab_open_toc_entry(app, tab, e, toc_section_last_page(tab, e));
}

static void on_toc_toggle_clicked(GtkButton *button, gpointer user_data) {
    GtkWidget *children_box = GTK_WIDGET(user_data);
    gboolean now_open = !gtk_widget_get_visible(children_box);
    gtk_widget_set_visible(children_box, now_open);
    gtk_button_set_child(button, icon_asset_image(now_open ? "toc-expand" : "nav-next-page"));
}

static void on_toc_close_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    App *app = (App *)user_data;
    LOG_UI("user interaction: TOC panel closed (X)");
    Tab *tab = app->activeTab();
    tab_mark_resize_fit_immediately(tab);

    tab_toc_open_set(tab, FALSE);
    gtk_widget_set_visible(app->toc_panel, FALSE);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(app->toc_toggle_btn), FALSE);
}

static void on_toc_toggle_open_toggled(GtkToggleButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    gboolean open = gtk_toggle_button_get_active(button);
    LOG_UI("user interaction: TOC panel %s (toggle)", open ? "opened" : "closed");
    if (open) ui_toc_sync_internal(app);
    Tab *tab = app->activeTab();
    tab_mark_resize_fit_immediately(tab);
    tab_toc_open_set(tab, open);
    gtk_widget_set_visible(app->toc_panel, open);
}

GtkWidget *ui_toc_build_panel(struct App *app) {
    GtkWidget *panel = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_size_request(panel, 140, -1);

    GtkWidget *header_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_set_margin_start(header_row, 8);
    gtk_widget_set_margin_end(header_row, 4);
    gtk_widget_set_margin_top(header_row, 6);
    gtk_widget_set_margin_bottom(header_row, 6);
    GtkWidget *title = gtk_label_new(_("Outline"));
    gtk_widget_add_css_class(title, "heading");
    gtk_widget_set_halign(title, GTK_ALIGN_START);
    gtk_widget_set_hexpand(title, TRUE);
    GtkWidget *close_btn = icon_asset_button("ui-close", _("Close the outline"));
    gtk_button_set_has_frame(GTK_BUTTON(close_btn), FALSE);
    g_signal_connect(close_btn, "clicked", G_CALLBACK(on_toc_close_clicked), app);
    gtk_box_append(GTK_BOX(header_row), title);
    gtk_box_append(GTK_BOX(header_row), close_btn);
    gtk_box_append(GTK_BOX(panel), header_row);

    gtk_box_append(GTK_BOX(panel), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));

    app->toc_empty_label = gtk_label_new(_("This document has no outline."));
    gtk_widget_add_css_class(app->toc_empty_label, "dim-label");
    gtk_label_set_wrap(GTK_LABEL(app->toc_empty_label), TRUE);
    gtk_widget_set_margin_start(app->toc_empty_label, 8);
    gtk_widget_set_margin_end(app->toc_empty_label, 8);
    gtk_widget_set_margin_top(app->toc_empty_label, 8);
    g_object_ref_sink(app->toc_empty_label);

    app->toc_content_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_margin_bottom(app->toc_content_box, 8);

    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), app->toc_content_box);
    gtk_widget_set_vexpand(scrolled, TRUE);
    gtk_box_append(GTK_BOX(panel), scrolled);

    gtk_widget_set_visible(panel, FALSE);
    return panel;
}

void ui_toc_sync(struct App *app) {
    ui_toc_sync_internal(app);

    Tab *tab = app->activeTab();
    gboolean should_show = tab && tab_toc_open_get(tab);
#ifdef PDFVIEWER_WITH_ORGANIZE

    if (organize_view_active(tab)) should_show = FALSE;
#endif

    if (app->toc_toggle_btn) {
        g_signal_handlers_block_by_func(app->toc_toggle_btn, (gpointer)on_toc_toggle_open_toggled, app);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(app->toc_toggle_btn), should_show);
        g_signal_handlers_unblock_by_func(app->toc_toggle_btn, (gpointer)on_toc_toggle_open_toggled, app);
    }
    tab_mark_resize_fit_immediately(tab);
    gtk_widget_set_visible(app->toc_panel, should_show);
}

void ui_toc_update_search_counts(struct App *app) {
    update_toc_search_counts(app);
}

void ui_toc_bind_toggle(struct App *app) {
    if (app->toc_toggle_btn) g_signal_connect(app->toc_toggle_btn, "toggled", G_CALLBACK(on_toc_toggle_open_toggled), app);
}
