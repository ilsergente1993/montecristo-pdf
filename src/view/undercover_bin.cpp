#include "undercover_bin.h"

#include "../core/tab_full.h"

#define UNDERCOVER_RADIUS      110.0f
#define UNDERCOVER_BAND_HALF    42.0f
#define UNDERCOVER_FEATHER      28.0f

#define UNDERCOVER_BLUR_RADIUS  20.0

#define UNDERCOVER_DARKEN       0.8f

#define UNDERCOVER_TEX_DIV      4.0f

#define UNDERCOVER_REFRESH_MS   150

#define UNDERCOVER_BIN_TYPE (undercover_bin_get_type())
G_DECLARE_FINAL_TYPE(UndercoverBin, undercover_bin, UNDERCOVER, BIN, GtkWidget)

struct _UndercoverBin {
    GtkWidget parent_instance;
    Tab *tab;

    GskRenderNode *cached_child;
    graphene_rect_t cached_area;
    GdkTexture *cached_tex;
    guint refresh_id;
    gboolean refresh_due;
};

G_DEFINE_FINAL_TYPE(UndercoverBin, undercover_bin, GTK_TYPE_WIDGET)

static gboolean popover_open(GtkWidget *w) { return w && gtk_widget_get_visible(w); }

static gboolean undercover_hole(Tab *tab, GtkWidget *bin, graphene_point_t *pt) {

    gboolean menu_open = popover_open(tab->sel.popover) || popover_open(tab->forms.choice_popover);
    if (!(tab->cover.pointer_in || menu_open) || !tab->ui.scrolled) return FALSE;
    GtkRoot *root = gtk_widget_get_root(bin);
    if (!menu_open && GTK_IS_WINDOW(root) && !gtk_window_is_active(GTK_WINDOW(root))) return FALSE;
    graphene_point_t in = GRAPHENE_POINT_INIT((float)tab->cover.x, (float)tab->cover.y);
    return gtk_widget_compute_point(tab->ui.scrolled, bin, &in, pt);
}

static void append_hole(GtkSnapshot *s, const graphene_rect_t *area, const graphene_point_t *pt, gboolean band) {
    const GdkRGBA in = { 0, 0, 0, 1 }, out = { 0, 0, 0, 0 };
    if (!band) {
        float outer = UNDERCOVER_RADIUS + UNDERCOVER_FEATHER;
        GskColorStop stops[] = { { UNDERCOVER_RADIUS / outer, in }, { 1.0f, out } };
        gtk_snapshot_append_radial_gradient(s, area, pt, outer, outer, 0.0f, 1.0f, stops, G_N_ELEMENTS(stops));
    } else {
        float half = UNDERCOVER_BAND_HALF + UNDERCOVER_FEATHER;
        float f = UNDERCOVER_FEATHER / (2.0f * half);
        graphene_point_t a = GRAPHENE_POINT_INIT(0, pt->y - half), b = GRAPHENE_POINT_INIT(0, pt->y + half);
        GskColorStop stops[] = { { 0.0f, out }, { f, in }, { 1.0f - f, in }, { 1.0f, out } };
        gtk_snapshot_append_linear_gradient(s, area, &a, &b, stops, G_N_ELEMENTS(stops));
    }
}

static void clear_cache(UndercoverBin *bin) {
    g_clear_pointer(&bin->cached_child, gsk_render_node_unref);
    g_clear_object(&bin->cached_tex);
    if (bin->refresh_id) { g_source_remove(bin->refresh_id); bin->refresh_id = 0; }
    bin->refresh_due = FALSE;
}

static gboolean refresh_expired(gpointer user_data) {
    UndercoverBin *bin = UNDERCOVER_BIN(user_data);
    bin->refresh_id = 0;
    bin->refresh_due = TRUE;
    gtk_widget_queue_draw(GTK_WIDGET(bin));
    return G_SOURCE_REMOVE;
}

static GdkTexture *covered_texture(UndercoverBin *bin, GskRenderNode *child_node, const graphene_rect_t *area) {
    if (bin->cached_tex && graphene_rect_equal(&bin->cached_area, area)) {
        if (bin->cached_child == child_node) return bin->cached_tex;
        if (!bin->refresh_due) {
            if (!bin->refresh_id) bin->refresh_id = g_timeout_add(UNDERCOVER_REFRESH_MS, refresh_expired, bin);
            return bin->cached_tex;
        }
    }
    GtkNative *native = gtk_widget_get_native(GTK_WIDGET(bin));
    GskRenderer *renderer = native ? gtk_native_get_renderer(native) : NULL;
    if (!renderer) return NULL;

    graphene_matrix_t m;
    graphene_matrix_init_scale(&m, 1.0f - UNDERCOVER_DARKEN, 1.0f - UNDERCOVER_DARKEN, 1.0f - UNDERCOVER_DARKEN);

    graphene_vec4_t off;
    graphene_vec4_init(&off, 0.05f * UNDERCOVER_DARKEN, 0.05f * UNDERCOVER_DARKEN, 0.06f * UNDERCOVER_DARKEN, 0.0f);

    graphene_rect_t src;
    graphene_rect_inset_r(area, -2.0f * (float)UNDERCOVER_BLUR_RADIUS, -2.0f * (float)UNDERCOVER_BLUR_RADIUS, &src);

    GtkSnapshot *b = gtk_snapshot_new();
    gtk_snapshot_scale(b, 1.0f / UNDERCOVER_TEX_DIV, 1.0f / UNDERCOVER_TEX_DIV);
    graphene_point_t to_origin = GRAPHENE_POINT_INIT(-area->origin.x, -area->origin.y);
    gtk_snapshot_translate(b, &to_origin);
    gtk_snapshot_push_color_matrix(b, &m, &off);
    gtk_snapshot_push_blur(b, UNDERCOVER_BLUR_RADIUS);
    gtk_snapshot_push_clip(b, &src);
    gtk_snapshot_append_node(b, child_node);
    gtk_snapshot_pop(b);
    gtk_snapshot_pop(b);
    gtk_snapshot_pop(b);
    GskRenderNode *node = gtk_snapshot_free_to_node(b);
    if (!node) return NULL;
    graphene_rect_t vp = GRAPHENE_RECT_INIT(0, 0, ceilf(area->size.width / UNDERCOVER_TEX_DIV),
                                            ceilf(area->size.height / UNDERCOVER_TEX_DIV));
    GdkTexture *tex = gsk_renderer_render_texture(renderer, node, &vp);
    gsk_render_node_unref(node);

    clear_cache(bin);
    bin->cached_child = gsk_render_node_ref(child_node);
    bin->cached_area = *area;
    bin->cached_tex = tex;
    return tex;
}

static void snapshot_covered(UndercoverBin *bin, GskRenderNode *child_node, const graphene_rect_t *area, GtkSnapshot *s) {
    GdkTexture *tex = covered_texture(bin, child_node, area);
    if (tex) gtk_snapshot_append_scaled_texture(s, tex, GSK_SCALING_FILTER_LINEAR, area);
    else {
        const GdkRGBA dark = { 0.05f, 0.05f, 0.06f, 1.0f };
        gtk_snapshot_append_color(s, &dark, area);
    }
}

static void undercover_bin_snapshot(GtkWidget *widget, GtkSnapshot *s) {
    UndercoverBin *bin = UNDERCOVER_BIN(widget);
    GtkWidget *child = gtk_widget_get_first_child(widget);
    if (!child) return;
    Tab *tab = bin->tab;
    if (!tab || !tab->cover.active) {
        clear_cache(bin);
        gtk_widget_snapshot_child(widget, child, s);
        return;
    }

    graphene_rect_t area = GRAPHENE_RECT_INIT(0, 0, (float)gtk_widget_get_width(widget), (float)gtk_widget_get_height(widget));
    graphene_rect_t vis;
    GtkWidget *viewport = gtk_widget_get_parent(widget);
    if (viewport && gtk_widget_compute_bounds(viewport, widget, &vis)) graphene_rect_intersection(&area, &vis, &area);
    if (area.size.width <= 0 || area.size.height <= 0) return;

    GtkSnapshot *cs = gtk_snapshot_new();
    gtk_widget_snapshot_child(widget, child, cs);
    GskRenderNode *child_node = gtk_snapshot_free_to_node(cs);
    if (!child_node) return;

    graphene_point_t pt;
    gboolean hole = undercover_hole(tab, widget, &pt);
    gtk_snapshot_push_clip(s, &area);
    if (!hole) {
        snapshot_covered(bin, child_node, &area, s);
    } else {

        float r = tab->cover.band ? UNDERCOVER_BAND_HALF + UNDERCOVER_FEATHER
                                       : UNDERCOVER_RADIUS + UNDERCOVER_FEATHER;
        graphene_rect_t box = tab->cover.band
            ? GRAPHENE_RECT_INIT(area.origin.x, pt.y - r, area.size.width, 2 * r)
            : GRAPHENE_RECT_INIT(pt.x - r, pt.y - r, 2 * r, 2 * r);
        snapshot_covered(bin, child_node, &area, s);
        if (graphene_rect_intersection(&box, &area, &box)) {
            gtk_snapshot_push_clip(s, &box);
            gtk_snapshot_push_mask(s, GSK_MASK_MODE_ALPHA);
            append_hole(s, &box, &pt, tab->cover.band);
            gtk_snapshot_pop(s);
            gtk_snapshot_append_node(s, child_node);
            gtk_snapshot_pop(s);
            gtk_snapshot_pop(s);
        }
    }
    gtk_snapshot_pop(s);
    gsk_render_node_unref(child_node);
}

static void undercover_bin_dispose(GObject *object) {
    clear_cache(UNDERCOVER_BIN(object));
    GtkWidget *child;
    while ((child = gtk_widget_get_first_child(GTK_WIDGET(object))) != NULL) gtk_widget_unparent(child);
    G_OBJECT_CLASS(undercover_bin_parent_class)->dispose(object);
}

static void undercover_bin_class_init(UndercoverBinClass *klass) {
    G_OBJECT_CLASS(klass)->dispose = undercover_bin_dispose;
    GTK_WIDGET_CLASS(klass)->snapshot = undercover_bin_snapshot;
    gtk_widget_class_set_layout_manager_type(GTK_WIDGET_CLASS(klass), GTK_TYPE_BIN_LAYOUT);
}

static void undercover_bin_init(UndercoverBin *) {}

static void on_viewport_moved(GtkWidget *bin) {
    Tab *tab = UNDERCOVER_BIN(bin)->tab;
    if (tab && tab->cover.active) gtk_widget_queue_draw(bin);
}

GtkWidget *undercover_bin_new(Tab *tab, GtkWidget *child) {
    UndercoverBin *bin = UNDERCOVER_BIN(g_object_new(UNDERCOVER_BIN_TYPE, NULL));
    bin->tab = tab;
    gtk_widget_set_parent(child, GTK_WIDGET(bin));
    if (tab->ui.scrolled) {
        GtkScrolledWindow *sw = GTK_SCROLLED_WINDOW(tab->ui.scrolled);
        GtkAdjustment *adjs[] = { gtk_scrolled_window_get_hadjustment(sw), gtk_scrolled_window_get_vadjustment(sw) };
        for (GtkAdjustment *adj : adjs) {
            g_signal_connect_object(adj, "value-changed", G_CALLBACK(on_viewport_moved), bin, G_CONNECT_SWAPPED);
            g_signal_connect_object(adj, "notify::page-size", G_CALLBACK(on_viewport_moved), bin, G_CONNECT_SWAPPED);
        }
    }
    return GTK_WIDGET(bin);
}

void undercover_bin_forget_tab(GtkWidget *bin) {
    if (bin) UNDERCOVER_BIN(bin)->tab = NULL;
}

void undercover_refresh(Tab *tab) {
    if (tab && tab->cover.bin) gtk_widget_queue_draw(tab->cover.bin);
}

void undercover_watch_popover(GtkWidget *popover, Tab *tab) {
    if (!tab->cover.bin) return;
    g_signal_connect_object(popover, "closed", G_CALLBACK(gtk_widget_queue_draw), tab->cover.bin, G_CONNECT_SWAPPED);
}
