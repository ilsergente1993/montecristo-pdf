#include "metadata_dialog.h"

#include <cstdio>
#include <cstdlib>
#include <glib.h>
#include <glib/gi18n.h>
#include <glib/gstdio.h>

#include "../core/tab_full.h"
#include "../ui/gtk_helpers.h"
#include "../ui/theme.h"

static const int VALUE_MAX_WIDTH_CHARS = 48;
static const int DIALOG_MIN_WIDTH = 520;

static GtkWidget *create_titled_modal_window(App *app) {
    GtkWidget *win = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(win), _("Properties"));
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

static void append_kv(GPtrArray *labels, GPtrArray *values, const char *label, char *value_owned) {
    g_ptr_array_add(labels, g_strdup(label));
    g_ptr_array_add(values, value_owned);
}

static void append_page_rows(GPtrArray *labels, GPtrArray *values, Tab *tab) {
    if (!tab->pages || tab->page_count <= 0) return;

    const double CM_PER_PT = 2.54 / 72.0;
    double w = tab->pages[0].w_pt, h = tab->pages[0].h_pt;
    gboolean uniform = TRUE;
    for (int i = 1; i < tab->page_count && uniform; i++) {

        if (ABS(tab->pages[i].w_pt - w) > 0.5 || ABS(tab->pages[i].h_pt - h) > 0.5) uniform = FALSE;
    }

    double w_cm = w * CM_PER_PT, h_cm = h * CM_PER_PT;
    double area_cm2 = w_cm * h_cm;
    char *size;
    if (MAX(w_cm, h_cm) >= 100.0)
        size = g_strdup_printf("%.2f x %.2f m (%.2f m²)",
                               w_cm / 100.0, h_cm / 100.0, area_cm2 / 10000.0);
    else
        size = g_strdup_printf("%.1f x %.1f cm (%.1f cm²)",
                               w_cm, h_cm, area_cm2);
    if (!uniform) {
        char *varying = g_strdup_printf(_("%s (first page; the document has pages of different sizes)"), size);
        g_free(size);
        size = varying;
    }
    append_kv(labels, values, _("Page size"), size);
    append_kv(labels, values, _("Number of pages"), g_strdup_printf("%d", tab->page_count));
}

static void append_file_rows(GPtrArray *labels, GPtrArray *values, Tab *tab) {
    if (!tab->path) return;

    char *name = g_filename_display_basename(tab->path);
    append_kv(labels, values, _("File name"), name);

    char *absolute = g_canonicalize_filename(tab->path, NULL);
    char *dir = g_path_get_dirname(absolute);
    append_kv(labels, values, _("Path"), g_filename_display_name(dir));
    g_free(dir);
    g_free(absolute);

    GStatBuf st;
    if (g_stat(tab->path, &st) == 0) {

        char *human = g_format_size((guint64)st.st_size);
        char *exact = g_strdup_printf("%" G_GINT64_FORMAT, (gint64)st.st_size);
        append_kv(labels, values, _("File size"), g_strdup_printf(_("%s (%s bytes)"), human, exact));
        g_free(exact);
        g_free(human);
    }
}

static char *format_ecma_version(guint32 v) {
    if (v == 0x00000000) return g_strdup("First Edition (ECMA-363)");
    if (v == 0x00000100) return g_strdup("1.2 Gold (ECMA-363)");
    if (v == 0xFF000020) return g_strdup("First Edition Beta (ECMA-363)");
    return g_strdup_printf(_("0x%08x (ECMA-363, unrecognized)"), v);
}

static GtkWidget *build_3d_model_grid(Annot3DInfo *a, int page_no) {
    GPtrArray *labels = g_ptr_array_new_with_free_func(g_free);
    GPtrArray *values = g_ptr_array_new_with_free_func(g_free);

    append_kv(labels, values, _("Format"), g_strdup(a->stream_format ? a->stream_format : "?"));
    append_kv(labels, values, _("Page"), g_strdup_printf("%d", page_no + 1));
    append_kv(labels, values, _("Stream size"), g_format_size(a->size));

    if (g_strcmp0(a->stream_format, "U3D") == 0 && a->fmt_has_file_header) {
        append_kv(labels, values, _("Format version"), format_ecma_version(a->fmt_ecma_version));
        append_kv(labels, values, _("Size declared in header"), g_format_size((guint64)a->fmt_ecma_declared_size));
    }

    if (a->mesh_error) {
        append_kv(labels, values, _("Status"), g_strdup_printf(_("Not readable - %s"), a->mesh_error));
    } else {
        append_kv(labels, values, _("Vertices"), g_strdup_printf("%u", a->mesh_vertex_count));
        append_kv(labels, values, _("Triangles"), g_strdup_printf("%u", a->mesh_triangle_count));
        append_kv(labels, values, _("Default view"), g_strdup(a->has_view_rotation ? _("Yes") : _("No")));
        if (a->mesh_proprietary_count > 0)
            append_kv(labels, values, _("Note"),
                      g_strdup_printf(ngettext("%u mesh uses a proprietary U3D extension: only its vertices are shown, as points",
                                               "%u meshes use a proprietary U3D extension: only their vertices are shown, as points",
                                               a->mesh_proprietary_count),
                                      a->mesh_proprietary_count));
        if (g_strcmp0(a->stream_format, "PRC") == 0) {
            append_kv(labels, values, _("Minimum reading version (ISO 14739-1)"), g_strdup_printf("%u", a->fmt_version_minimal));
            append_kv(labels, values, _("Authoring version (ISO 14739-1)"), g_strdup_printf("%u", a->fmt_version_authoring));
            append_kv(labels, values, _("File structure"), g_strdup_printf("%u", a->fmt_file_structure_count));
            append_kv(labels, values, _("Colors defined"), g_strdup_printf("%u", a->fmt_color_count));
            append_kv(labels, values, _("Materials defined"), g_strdup_printf("%u", a->fmt_material_count));
            append_kv(labels, values, _("Styles defined"), g_strdup_printf("%u", a->fmt_style_count));
            if (a->fmt_unit_mm > 0.0f)
                append_kv(labels, values, _("Model unit"), g_strdup_printf(_("%g mm per unit"), (double)a->fmt_unit_mm));
            if (a->brep_faces_done + a->brep_faces_failed > 0)
                append_kv(labels, values, _("Faces from exact geometry"),
                          g_strdup_printf(_("%u drawn, %u skipped"), a->brep_faces_done, a->brep_faces_failed));
            if (a->brep_bodies_unavailable > 0)
                append_kv(labels, values, _("Exact solids not readable"), g_strdup_printf("%u", a->brep_bodies_unavailable));
        }
    }

    GtkWidget *grid = build_kv_grid((char **)labels->pdata, (char **)values->pdata, (int)labels->len);
    g_ptr_array_free(labels, TRUE);
    g_ptr_array_free(values, TRUE);
    return grid;
}

typedef struct {
    GtkStack *stack;
    GtkLabel *counter;
    int count;
} CarouselState;

static void carousel_state_free(gpointer data) {
    g_free(data);
}

static int carousel_current_index(CarouselState *st) {
    const char *name = gtk_stack_get_visible_child_name(st->stack);
    return name ? atoi(name) : 0;
}

static void carousel_goto(CarouselState *st, int index) {
    char buf[16];
    g_snprintf(buf, sizeof(buf), "%d", index);
    gtk_stack_set_visible_child_name(st->stack, buf);
    char *text = g_strdup_printf(_("3D Model %d of %d"), index + 1, st->count);
    gtk_label_set_text(st->counter, text);
    g_free(text);
}

extern "C" {
static void on_carousel_prev_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    CarouselState *st = (CarouselState *)user_data;
    if (!st || st->count <= 0) return;
    int idx = carousel_current_index(st);
    carousel_goto(st, (idx - 1 + st->count) % st->count);
}

static void on_carousel_next_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    CarouselState *st = (CarouselState *)user_data;
    if (!st || st->count <= 0) return;
    int idx = carousel_current_index(st);
    carousel_goto(st, (idx + 1) % st->count);
}
}

static GtkWidget *build_3d_carousel_section(GPtrArray *entries) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);

    GtkWidget *title = gtk_label_new(_("3D models in the document"));
    gtk_widget_add_css_class(title, "heading");
    gtk_label_set_xalign(GTK_LABEL(title), 0.0f);
    gtk_box_append(GTK_BOX(box), title);

    GtkWidget *header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    static const char *const prev_icons[] = { "go-previous-symbolic", "pan-start-symbolic", NULL };
    static const char *const next_icons[] = { "go-next-symbolic", "pan-end-symbolic", NULL };
    GtkWidget *prev_btn = ui_icon_button(prev_icons, "◀", _("Previous model"));
    GtkWidget *next_btn = ui_icon_button(next_icons, "▶", _("Next model"));
    GtkWidget *counter = gtk_label_new(NULL);
    gtk_widget_add_css_class(counter, "mono-data");
    gtk_widget_set_hexpand(counter, TRUE);
    gtk_label_set_xalign(GTK_LABEL(counter), 0.5f);
    gtk_box_append(GTK_BOX(header), prev_btn);
    gtk_box_append(GTK_BOX(header), counter);
    gtk_box_append(GTK_BOX(header), next_btn);
    gtk_box_append(GTK_BOX(box), header);

    GtkWidget *stack = gtk_stack_new();
    for (guint i = 0; i < entries->len; i++) {
        GtkWidget *grid = (GtkWidget *)g_ptr_array_index(entries, i);
        char name[16];
        g_snprintf(name, sizeof(name), "%u", i);
        gtk_stack_add_named(GTK_STACK(stack), grid, name);
    }
    gtk_box_append(GTK_BOX(box), stack);

    CarouselState *st = g_new0(CarouselState, 1);
    st->stack = GTK_STACK(stack);
    st->counter = GTK_LABEL(counter);
    st->count = (int)entries->len;
    g_object_set_data_full(G_OBJECT(box), "carousel-state", st, carousel_state_free);
    g_signal_connect(prev_btn, "clicked", G_CALLBACK(on_carousel_prev_clicked), st);
    g_signal_connect(next_btn, "clicked", G_CALLBACK(on_carousel_next_clicked), st);

    carousel_goto(st, 0);
    return box;
}

void show_metadata_window(App *app, Tab *tab, char **labels, char **values, int count) {
    GtkWidget *win = create_titled_modal_window(app);

    ui_dialog_window_setup(GTK_WINDOW(win), TRUE);

    GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_set_margin_start(outer, 16);
    gtk_widget_set_margin_end(outer, 16);
    gtk_widget_set_margin_top(outer, 16);
    gtk_widget_set_margin_bottom(outer, 16);
    gtk_widget_set_size_request(outer, DIALOG_MIN_WIDTH, -1);

    GPtrArray *doc_labels = g_ptr_array_new_with_free_func(g_free);
    GPtrArray *doc_values = g_ptr_array_new_with_free_func(g_free);
    for (int i = 0; i < count; i++) append_kv(doc_labels, doc_values, labels[i], g_strdup(values[i]));
    if (tab) append_page_rows(doc_labels, doc_values, tab);

    GPtrArray *file_labels = g_ptr_array_new_with_free_func(g_free);
    GPtrArray *file_values = g_ptr_array_new_with_free_func(g_free);
    if (tab) append_file_rows(file_labels, file_values, tab);

    if (doc_labels->len == 0) {
        GtkWidget *empty = gtk_label_new(_("No metadata available for this document."));
        gtk_label_set_xalign(GTK_LABEL(empty), 0.0f);
        gtk_label_set_wrap(GTK_LABEL(empty), TRUE);
        gtk_label_set_max_width_chars(GTK_LABEL(empty), VALUE_MAX_WIDTH_CHARS);
        gtk_box_append(GTK_BOX(outer), empty);
    } else {
        gtk_box_append(GTK_BOX(outer),
                       build_kv_grid((char **)doc_labels->pdata, (char **)doc_values->pdata, (int)doc_labels->len));
    }
    if (file_labels->len > 0) {
        gtk_box_append(GTK_BOX(outer), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
        gtk_box_append(GTK_BOX(outer),
                       build_kv_grid((char **)file_labels->pdata, (char **)file_values->pdata, (int)file_labels->len));
    }
    g_ptr_array_free(doc_labels, TRUE);
    g_ptr_array_free(doc_values, TRUE);
    g_ptr_array_free(file_labels, TRUE);
    g_ptr_array_free(file_values, TRUE);

    if (tab && tab->pages) {
        GPtrArray *entries = g_ptr_array_new();
        for (int p = 0; p < tab->page_count; p++) {
            PageInfo *pi = &tab->pages[p];
            for (int i = 0; i < pi->annot3d_count; i++) {
                g_ptr_array_add(entries, build_3d_model_grid(&pi->annots3d[i], p));
            }
        }
        if (entries->len > 0) {
            gtk_box_append(GTK_BOX(outer), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
            gtk_box_append(GTK_BOX(outer), build_3d_carousel_section(entries));
        }

        g_ptr_array_free(entries, TRUE);
    }

    GtkWidget *scroller = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroller), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_propagate_natural_width(GTK_SCROLLED_WINDOW(scroller), TRUE);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scroller), TRUE);
    gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(scroller), dialog_max_content_height(win));
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroller), outer);

    gtk_window_set_child(GTK_WINDOW(win), scroller);
    gtk_window_present(GTK_WINDOW(win));
}
