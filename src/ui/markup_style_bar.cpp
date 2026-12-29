#include "markup_style_bar.h"

#include <cmath>
#include <glib/gi18n.h>

#include "../core/types.h"
#include "icon_assets.h"
#include "menu_widgets.h"

struct MarkupStyleBar {
    GtkWidget *row;
    GtkWidget *color_dot;
    GtkWidget *width_preview;
    GtkWidget *color_popover;
    GtkWidget *width_popover;
    GtkWidget *palette_box;
    GtkWidget *editor_box;
    GtkWidget *editor;
    GPtrArray *width_items;
    double rgb[3];
    int width_idx;
    MarkupStyleColorFn on_color;
    MarkupStyleWidthFn on_width;
    gpointer user_data;
};

static void markup_style_bar_free(gpointer data) {
    MarkupStyleBar *bar = (MarkupStyleBar *)data;
    g_ptr_array_free(bar->width_items, TRUE);
    if (bar->palette_box) g_object_unref(bar->palette_box);
    delete bar;
}

static GtkWidget *style_preview_new(int w, int h, GtkDrawingAreaDrawFunc draw_func, MarkupStyleBar *bar);

static double preview_line_px(int idx) {
    if (idx < 0 || idx >= MARKUP_WIDTHS_N) idx = MARKUP_WIDTH_DEFAULT_IDX;
    return fmax(1.0, MARKUP_WIDTHS[idx] * 1.6);
}

static void draw_color_dot(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer user_data) {
    MarkupStyleBar *bar = (MarkupStyleBar *)user_data;
    double r = fmin(width, height) / 2.0 - 1.0;
    double cx = width / 2.0, cy = height / 2.0;

    cairo_arc(cr, cx, cy, r, 0, 2 * G_PI);
    cairo_set_source_rgb(cr, bar->rgb[0], bar->rgb[1], bar->rgb[2]);
    cairo_fill_preserve(cr);

    GdkRGBA fg;
    gtk_widget_get_color(GTK_WIDGET(area), &fg);
    cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, 0.45);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
}

static void draw_palette_dot(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer user_data) {
    MarkupStyleBar *bar = (MarkupStyleBar *)user_data;
    int i = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(area), "palette-index"));
    const PaletteColor *c = &ANNOT_PALETTE[i];
    double cx = width / 2.0, cy = height / 2.0;
    double r = fmin(width, height) / 2.0 - 2.0;

    cairo_arc(cr, cx, cy, r, 0, 2 * G_PI);
    cairo_set_source_rgb(cr, c->r, c->g, c->b);
    cairo_fill_preserve(cr);

    GdkRGBA fg;
    gtk_widget_get_color(GTK_WIDGET(area), &fg);
    cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, 0.45);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    if (fabs(bar->rgb[0] - c->r) < 0.001 && fabs(bar->rgb[1] - c->g) < 0.001
        && fabs(bar->rgb[2] - c->b) < 0.001) {
        cairo_arc(cr, cx, cy, r + 1.5, 0, 2 * G_PI);
        cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, 0.85);
        cairo_set_line_width(cr, 1.5);
        cairo_stroke(cr);
    }
}

static void draw_width_line(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer user_data) {
    MarkupStyleBar *bar = (MarkupStyleBar *)user_data;
    gpointer fixed = g_object_get_data(G_OBJECT(area), "markup-width-idx");
    int idx = fixed ? GPOINTER_TO_INT(fixed) - 1 : bar->width_idx;

    GdkRGBA fg;
    gtk_widget_get_color(GTK_WIDGET(area), &fg);
    cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, fg.alpha);
    cairo_set_line_width(cr, preview_line_px(idx));
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(cr, 2.0, height / 2.0);
    cairo_line_to(cr, width - 2.0, height / 2.0);
    cairo_stroke(cr);
}

static void bar_set_color(MarkupStyleBar *bar, double r, double g, double b) {
    bar->rgb[0] = r; bar->rgb[1] = g; bar->rgb[2] = b;
    gtk_widget_queue_draw(bar->color_dot);

    GtkWidget *grid = (GtkWidget *)g_object_get_data(G_OBJECT(bar->color_popover), "palette-grid");
    if (grid) gtk_widget_queue_draw(grid);
    if (bar->on_color) bar->on_color(r, g, b, bar->user_data);
}

static void on_palette_swatch_clicked(GtkButton *btn, gpointer user_data) {
    MarkupStyleBar *bar = (MarkupStyleBar *)user_data;
    int i = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "palette-index"));
    gtk_popover_popdown(GTK_POPOVER(bar->color_popover));
    bar_set_color(bar, ANNOT_PALETTE[i].r, ANNOT_PALETTE[i].g, ANNOT_PALETTE[i].b);
}

G_GNUC_BEGIN_IGNORE_DEPRECATIONS
static void on_color_editor_ok(GtkButton *btn, gpointer user_data) {
    MarkupStyleBar *bar = (MarkupStyleBar *)user_data;
    (void)btn;
    GdkRGBA rgba;
    gtk_color_chooser_get_rgba(GTK_COLOR_CHOOSER(bar->editor), &rgba);
    gtk_popover_popdown(GTK_POPOVER(bar->color_popover));
    bar_set_color(bar, rgba.red, rgba.green, rgba.blue);
}

static void on_color_editor_cancel(GtkButton *btn, gpointer user_data) {
    MarkupStyleBar *bar = (MarkupStyleBar *)user_data;
    (void)btn;
    gtk_popover_popdown(GTK_POPOVER(bar->color_popover));
}

static void on_color_popover_closed(GtkPopover *popover, gpointer user_data) {
    MarkupStyleBar *bar = (MarkupStyleBar *)user_data;
    if (bar->editor_box && gtk_popover_get_child(popover) == bar->editor_box) {
        gtk_popover_set_child(popover, bar->palette_box);
        bar->editor_box = NULL;
        bar->editor = NULL;
    }
}

static void on_custom_color_clicked(GtkButton *btn, gpointer user_data) {
    MarkupStyleBar *bar = (MarkupStyleBar *)user_data;
    (void)btn;

    GtkWidget *chooser = gtk_color_chooser_widget_new();
    gtk_color_chooser_set_use_alpha(GTK_COLOR_CHOOSER(chooser), FALSE);
    GdkRGBA current = { (float)bar->rgb[0], (float)bar->rgb[1], (float)bar->rgb[2], 1.0f };
    gtk_color_chooser_set_rgba(GTK_COLOR_CHOOSER(chooser), &current);
    g_object_set(chooser, "show-editor", TRUE, NULL);

    GtkWidget *buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_halign(buttons, GTK_ALIGN_END);
    GtkWidget *cancel = gtk_button_new_with_label(_("Cancel"));
    GtkWidget *ok = gtk_button_new_with_label(_("Apply"));
    gtk_widget_add_css_class(ok, "suggested-action");
    g_signal_connect(cancel, "clicked", G_CALLBACK(on_color_editor_cancel), bar);
    g_signal_connect(ok, "clicked", G_CALLBACK(on_color_editor_ok), bar);
    gtk_box_append(GTK_BOX(buttons), cancel);
    gtk_box_append(GTK_BOX(buttons), ok);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_box_append(GTK_BOX(box), chooser);
    gtk_box_append(GTK_BOX(box), buttons);

    bar->editor = chooser;
    bar->editor_box = box;
    gtk_popover_set_child(GTK_POPOVER(bar->color_popover), box);
}
G_GNUC_END_IGNORE_DEPRECATIONS

static void bar_show_width(MarkupStyleBar *bar, int idx) {
    bar->width_idx = idx;
    for (guint i = 0; i < bar->width_items->len; i++) {
        GtkWidget *item = (GtkWidget *)g_ptr_array_index(bar->width_items, i);
        if ((int)i == idx) gtk_widget_add_css_class(item, "selected");
        else gtk_widget_remove_css_class(item, "selected");
    }
    gtk_widget_queue_draw(bar->width_preview);
}

static void bar_set_width(MarkupStyleBar *bar, int idx) {
    bar_show_width(bar, idx);
    if (bar->on_width) bar->on_width(idx, bar->user_data);
}

static void on_width_item_clicked(GtkButton *btn, gpointer user_data) {
    MarkupStyleBar *bar = (MarkupStyleBar *)user_data;
    int idx = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "markup-width-idx")) - 1;
    gtk_popover_popdown(GTK_POPOVER(bar->width_popover));
    bar_set_width(bar, idx);
}

static GtkWidget *style_preview_new(int w, int h, GtkDrawingAreaDrawFunc draw_func, MarkupStyleBar *bar) {
    GtkWidget *area = gtk_drawing_area_new();
    gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(area), w);
    gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(area), h);
    gtk_widget_set_valign(area, GTK_ALIGN_CENTER);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(area), draw_func, bar, NULL);
    return area;
}

static GtkWidget *build_color_popover(MarkupStyleBar *bar) {
    GtkWidget *popover = gtk_popover_new();
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 6);
    gtk_widget_set_halign(grid, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_top(grid, 2);
    gtk_widget_set_margin_bottom(grid, 2);
    for (int i = 0; i < ANNOT_PALETTE_N; i++) {
        GtkWidget *dot = style_preview_new(20, 20, draw_palette_dot, bar);
        g_object_set_data(G_OBJECT(dot), "palette-index", GINT_TO_POINTER(i));

        GtkWidget *swatch = gtk_button_new();
        gtk_button_set_has_frame(GTK_BUTTON(swatch), FALSE);
        gtk_button_set_child(GTK_BUTTON(swatch), dot);
        gtk_widget_set_halign(swatch, GTK_ALIGN_CENTER);
        gtk_widget_set_valign(swatch, GTK_ALIGN_CENTER);
        gtk_widget_add_css_class(swatch, "markup-color-swatch");
        gtk_widget_set_tooltip_text(swatch, ANNOT_PALETTE[i].name);
        g_object_set_data(G_OBJECT(swatch), "palette-index", GINT_TO_POINTER(i));
        g_signal_connect(swatch, "clicked", G_CALLBACK(on_palette_swatch_clicked), bar);
        gtk_grid_attach(GTK_GRID(grid), swatch, i % 4, i / 4, 1, 1);
    }
    g_object_set_data(G_OBJECT(popover), "palette-grid", grid);
    gtk_box_append(GTK_BOX(box), grid);

    gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    GtkWidget *custom = icon_asset_menu_item("annot-color", _("More Colors..."));
    g_signal_connect(custom, "clicked", G_CALLBACK(on_custom_color_clicked), bar);
    gtk_box_append(GTK_BOX(box), custom);

    bar->palette_box = g_object_ref(box);
    gtk_popover_set_child(GTK_POPOVER(popover), box);
    g_signal_connect(popover, "closed", G_CALLBACK(on_color_popover_closed), bar);
    return popover;
}

static GtkWidget *build_width_popover(MarkupStyleBar *bar) {
    GtkWidget *popover = gtk_popover_new();
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);

    for (int i = 0; i < MARKUP_WIDTHS_N; i++) {
        GtkWidget *item = gtk_button_new();
        gtk_button_set_has_frame(GTK_BUTTON(item), FALSE);
        gtk_widget_set_halign(item, GTK_ALIGN_FILL);
        gtk_widget_add_css_class(item, "markup-width-item");

        GtkWidget *line = style_preview_new(48, 16, draw_width_line, bar);

        g_object_set_data(G_OBJECT(line), "markup-width-idx", GINT_TO_POINTER(i + 1));
        gtk_widget_set_hexpand(line, TRUE);
        gtk_button_set_child(GTK_BUTTON(item), line);

        char tip[32];
        g_snprintf(tip, sizeof(tip), "%g pt", MARKUP_WIDTHS[i]);
        gtk_widget_set_tooltip_text(item, tip);
        g_object_set_data(G_OBJECT(item), "markup-width-idx", GINT_TO_POINTER(i + 1));
        g_signal_connect(item, "clicked", G_CALLBACK(on_width_item_clicked), bar);

        g_ptr_array_add(bar->width_items, item);
        gtk_box_append(GTK_BOX(box), item);
    }

    gtk_popover_set_child(GTK_POPOVER(popover), box);
    return popover;
}

static GtkWidget *width_button_new(MarkupStyleBar *bar) {
    bar->width_preview = style_preview_new(28, 16, draw_width_line, bar);
    GtkWidget *width_btn = gtk_menu_button_new();
    gtk_menu_button_set_child(GTK_MENU_BUTTON(width_btn), bar->width_preview);
    gtk_menu_button_set_always_show_arrow(GTK_MENU_BUTTON(width_btn), TRUE);
    ui_menu_button_set_flat(width_btn);
    gtk_widget_set_tooltip_text(width_btn, _("Line Width"));
    bar->width_popover = build_width_popover(bar);
    gtk_menu_button_set_popover(GTK_MENU_BUTTON(width_btn), bar->width_popover);
    bar_show_width(bar, bar->width_idx);
    return width_btn;
}

static gboolean popdown_parent_idle(gpointer data) {
    GtkWidget *parent = (GtkWidget *)data;
    if (gtk_widget_get_visible(parent)) gtk_popover_popdown(GTK_POPOVER(parent));
    g_object_unref(parent);
    return G_SOURCE_REMOVE;
}

static void on_child_popover_closed(GtkPopover *child, gpointer user_data) {
    MarkupStyleBar *bar = (MarkupStyleBar *)user_data;
    (void)child;
    GtkWidget *parent = gtk_widget_get_ancestor(bar->row, GTK_TYPE_POPOVER);
    if (parent) g_idle_add(popdown_parent_idle, g_object_ref(parent));
}

GtkWidget *ui_markup_style_bar_new(const double color_rgb[3], int width_idx,
                                   MarkupStyleColorFn on_color,
                                   MarkupStyleWidthFn on_width,
                                   gpointer user_data) {
    MarkupStyleBar *bar = new MarkupStyleBar();
    bar->rgb[0] = color_rgb[0]; bar->rgb[1] = color_rgb[1]; bar->rgb[2] = color_rgb[2];
    bar->width_idx = (width_idx >= 0 && width_idx < MARKUP_WIDTHS_N) ? width_idx : MARKUP_WIDTH_DEFAULT_IDX;
    bar->on_color = on_color;
    bar->on_width = on_width;
    bar->user_data = user_data;
    bar->width_items = g_ptr_array_new();

    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_add_css_class(row, "markup-style-bar");
    bar->row = row;
    g_object_set_data_full(G_OBJECT(row), "markup-style-bar", bar, markup_style_bar_free);

    GtkWidget *color_label = gtk_label_new(_("Color"));
    gtk_widget_set_valign(color_label, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(row), color_label);

    bar->color_dot = style_preview_new(16, 16, draw_color_dot, bar);
    GtkWidget *color_btn = gtk_menu_button_new();
    gtk_menu_button_set_child(GTK_MENU_BUTTON(color_btn), bar->color_dot);
    ui_menu_button_set_flat(color_btn);
    gtk_widget_set_tooltip_text(color_btn, _("Color"));
    bar->color_popover = build_color_popover(bar);
    gtk_menu_button_set_popover(GTK_MENU_BUTTON(color_btn), bar->color_popover);
    gtk_box_append(GTK_BOX(row), color_btn);

    gtk_box_append(GTK_BOX(row), gtk_separator_new(GTK_ORIENTATION_VERTICAL));

    GtkWidget *width_label = gtk_label_new(_("Thickness"));
    gtk_widget_set_valign(width_label, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(row), width_label);

    gtk_box_append(GTK_BOX(row), width_button_new(bar));

    g_signal_connect(bar->color_popover, "closed", G_CALLBACK(on_child_popover_closed), bar);
    g_signal_connect(bar->width_popover, "closed", G_CALLBACK(on_child_popover_closed), bar);
    return row;
}

GtkWidget *ui_width_dropdown_new(int width_idx, MarkupStyleWidthFn on_width, gpointer user_data) {
    MarkupStyleBar *bar = new MarkupStyleBar();
    bar->width_idx = (width_idx >= 0 && width_idx < MARKUP_WIDTHS_N) ? width_idx : MARKUP_WIDTH_DEFAULT_IDX;
    bar->on_width = on_width;
    bar->user_data = user_data;
    bar->width_items = g_ptr_array_new();
    GtkWidget *btn = width_button_new(bar);
    bar->row = btn;
    g_object_set_data_full(G_OBJECT(btn), "markup-style-bar", bar, markup_style_bar_free);
    return btn;
}

void ui_width_dropdown_set(GtkWidget *dropdown, int width_idx) {
    MarkupStyleBar *bar = (MarkupStyleBar *)g_object_get_data(G_OBJECT(dropdown), "markup-style-bar");
    if (!bar || width_idx < 0 || width_idx >= MARKUP_WIDTHS_N) return;
    bar_show_width(bar, width_idx);
}
