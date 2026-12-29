#include "tall_area.h"

#define TALL_AREA_MARGIN 64.0f

#define TALL_AREA_TYPE (tall_area_get_type())
G_DECLARE_FINAL_TYPE(TallArea, tall_area, TALL, AREA, GtkDrawingArea)

struct _TallArea {
    GtkDrawingArea parent_instance;
    GtkDrawingAreaDrawFunc draw_func;
    gpointer user_data;
    GtkWidget *scrolled;
};

G_DEFINE_FINAL_TYPE(TallArea, tall_area, GTK_TYPE_DRAWING_AREA)

static void tall_area_snapshot(GtkWidget *widget, GtkSnapshot *snapshot) {
    TallArea *self = TALL_AREA(widget);
    const int width = gtk_widget_get_width(widget), height = gtk_widget_get_height(widget);
    if (!self->draw_func || width <= 0 || height <= 0) return;

    graphene_rect_t area = GRAPHENE_RECT_INIT(0, 0, (float)width, (float)height);
    graphene_rect_t view;
    if (self->scrolled && gtk_widget_compute_bounds(self->scrolled, widget, &view)) {
        graphene_rect_inset(&view, -TALL_AREA_MARGIN, -TALL_AREA_MARGIN);
        graphene_rect_round_extents(&view, &view);
        if (!graphene_rect_intersection(&area, &view, &area)) return;
    }
    cairo_t *cr = gtk_snapshot_append_cairo(snapshot, &area);
    self->draw_func(GTK_DRAWING_AREA(widget), cr, width, height, self->user_data);
    cairo_destroy(cr);
}

static void tall_area_dispose(GObject *object) {
    g_clear_weak_pointer(&TALL_AREA(object)->scrolled);
    G_OBJECT_CLASS(tall_area_parent_class)->dispose(object);
}

static void tall_area_class_init(TallAreaClass *klass) {
    G_OBJECT_CLASS(klass)->dispose = tall_area_dispose;
    GTK_WIDGET_CLASS(klass)->snapshot = tall_area_snapshot;
}

static void tall_area_init(TallArea *) {}

GtkWidget *tall_area_new(GtkDrawingAreaDrawFunc draw_func, gpointer user_data) {
    TallArea *self = TALL_AREA(g_object_new(TALL_AREA_TYPE, NULL));
    self->draw_func = draw_func;
    self->user_data = user_data;
    return GTK_WIDGET(self);
}

void tall_area_follow(GtkWidget *area, GtkScrolledWindow *scrolled) {
    g_set_weak_pointer(&TALL_AREA(area)->scrolled, GTK_WIDGET(scrolled));
    GtkAdjustment *adjs[] = { gtk_scrolled_window_get_hadjustment(scrolled), gtk_scrolled_window_get_vadjustment(scrolled) };
    for (GtkAdjustment *adj : adjs) {
        g_signal_connect_object(adj, "value-changed", G_CALLBACK(gtk_widget_queue_draw), area, G_CONNECT_SWAPPED);
        g_signal_connect_object(adj, "notify::page-size", G_CALLBACK(gtk_widget_queue_draw), area, G_CONNECT_SWAPPED);
    }
}
