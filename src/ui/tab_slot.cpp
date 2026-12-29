#include "tab_slot.h"

#include <cmath>

#define TAB_SLOT_ANIM_US 200000

#define TAB_SLOT_TYPE (tab_slot_get_type())
G_DECLARE_FINAL_TYPE(TabSlot, tab_slot, TAB, SLOT, GtkWidget)

struct _TabSlot {
    GtkWidget parent_instance;
    GtkWidget *child;
    int gap;
    double factor;
    int full_w;

    guint tick;
    gint64 t0;
    double from, to;
};

G_DEFINE_FINAL_TYPE(TabSlot, tab_slot, GTK_TYPE_WIDGET)

static void tab_slot_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
                             int *minimum, int *natural, int *min_baseline, int *nat_baseline) {
    TabSlot *slot = TAB_SLOT(widget);
    int cmin = 0, cnat = 0;
    if (orientation == GTK_ORIENTATION_HORIZONTAL) {
        gtk_widget_measure(slot->child, orientation, -1, &cmin, &cnat, NULL, NULL);
        *minimum = (int)lround((cmin + slot->gap) * slot->factor);
        *natural = (int)lround((cnat + slot->gap) * slot->factor);
        *min_baseline = *nat_baseline = -1;
    } else {

        int child_w = for_size >= 0 ? MAX(for_size - slot->gap, 0) : -1;
        if (slot->factor < 0.999 && slot->full_w > 0) child_w = slot->full_w;
        gtk_widget_measure(slot->child, orientation, child_w, minimum, natural, min_baseline, nat_baseline);
    }
}

static void tab_slot_size_allocate(GtkWidget *widget, int width, int height, int baseline) {
    TabSlot *slot = TAB_SLOT(widget);
    int cmin = 0;
    gtk_widget_measure(slot->child, GTK_ORIENTATION_HORIZONTAL, -1, &cmin, NULL, NULL, NULL);

    if (slot->factor >= 0.999) slot->full_w = MAX(cmin, width - slot->gap);
    int child_w = MAX(cmin, slot->full_w > 0 ? slot->full_w : width - slot->gap);
    GtkAllocation a = { 0, 0, child_w, height };
    gtk_widget_size_allocate(slot->child, &a, baseline);
}

static gboolean tab_slot_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer) {
    TabSlot *slot = TAB_SLOT(widget);
    double t = (gdk_frame_clock_get_frame_time(clock) - slot->t0) / (double)TAB_SLOT_ANIM_US;
    if (t > 1) t = 1;
    double inv = 1 - t;
    slot->factor = slot->from + (slot->to - slot->from) * (1 - inv * inv * inv);
    gtk_widget_queue_resize(widget);
    if (t >= 1) { slot->tick = 0; return G_SOURCE_REMOVE; }
    return G_SOURCE_CONTINUE;
}

void tab_slot_animate_to(GtkWidget *widget, double factor) {
    TabSlot *slot = TAB_SLOT(widget);
    if (slot->tick) gtk_widget_remove_tick_callback(widget, slot->tick);
    slot->tick = 0;
    gboolean animate = FALSE;
    g_object_get(gtk_widget_get_settings(widget), "gtk-enable-animations", &animate, NULL);
    if (!animate || !gtk_widget_get_mapped(widget)) {
        slot->factor = factor;
        gtk_widget_queue_resize(widget);
        return;
    }
    slot->from = slot->factor;
    slot->to = factor;
    slot->t0 = g_get_monotonic_time();
    slot->tick = gtk_widget_add_tick_callback(widget, tab_slot_tick, NULL, NULL);
}

static void tab_slot_dispose(GObject *object) {
    TabSlot *slot = TAB_SLOT(object);
    if (slot->child) {
        gtk_widget_unparent(slot->child);
        slot->child = NULL;
    }
    G_OBJECT_CLASS(tab_slot_parent_class)->dispose(object);
}

static void tab_slot_class_init(TabSlotClass *klass) {
    GObjectClass *object_class = G_OBJECT_CLASS(klass);
    GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
    object_class->dispose = tab_slot_dispose;
    widget_class->measure = tab_slot_measure;
    widget_class->size_allocate = tab_slot_size_allocate;
    gtk_widget_class_set_css_name(widget_class, "tabslot");
}

static void tab_slot_init(TabSlot *slot) {
    slot->factor = 1.0;
    gtk_widget_set_overflow(GTK_WIDGET(slot), GTK_OVERFLOW_HIDDEN);
}

GtkWidget *tab_slot_new(GtkWidget *child, int trailing_gap) {
    TabSlot *slot = TAB_SLOT(g_object_new(TAB_SLOT_TYPE, NULL));
    slot->child = child;
    slot->gap = trailing_gap;
    gtk_widget_set_parent(child, GTK_WIDGET(slot));
    return GTK_WIDGET(slot);
}
