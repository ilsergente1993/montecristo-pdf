#include "priority_bar.h"

#include <algorithm>
#include <vector>

struct PriorityBarEntry {
    GtkWidget *child;
    PriorityBarSlot slot;
    int rank;
    int floor;
    int gap;
};

#define PRIORITY_BAR_TYPE (priority_bar_get_type())
G_DECLARE_FINAL_TYPE(PriorityBar, priority_bar, PRIORITY, BAR, GtkWidget)

struct _PriorityBar {
    GtkWidget parent_instance;
    std::vector<PriorityBarEntry> *entries;
    int spacing;
};

G_DEFINE_FINAL_TYPE(PriorityBar, priority_bar, GTK_TYPE_WIDGET)

static int priority_bar_row_width(const PriorityBar *bar, const std::vector<bool> &shown,
                                  const std::vector<int> &w) {
    const std::vector<PriorityBarEntry> &entries = *bar->entries;
    int total = 0;
    int group_count[3] = { 0, 0, 0 };
    for (size_t i = 0; i < entries.size(); i++) {
        if (!shown[i]) continue;
        int slot = entries[i].slot;
        if (slot != PRIORITY_BAR_CENTER && group_count[slot] > 0) {
            total += entries[i].gap >= 0 ? entries[i].gap : bar->spacing;
        }
        total += w[i];
        group_count[slot]++;
    }
    if (group_count[PRIORITY_BAR_CENTER] > 0) {
        if (group_count[PRIORITY_BAR_START] > 0) total += bar->spacing;
        if (group_count[PRIORITY_BAR_END] > 0) total += bar->spacing;
    } else if (group_count[PRIORITY_BAR_START] > 0 && group_count[PRIORITY_BAR_END] > 0) {
        total += bar->spacing;
    }
    return total;
}

static void priority_bar_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
                                 int *minimum, int *natural,
                                 int *minimum_baseline, int *natural_baseline) {
    (void)for_size;
    PriorityBar *bar = PRIORITY_BAR(widget);
    const std::vector<PriorityBarEntry> &entries = *bar->entries;
    size_t n = entries.size();
    std::vector<bool> all(n, false), pinned(n, false);
    std::vector<int> mins(n, 0), nats(n, 0);
    int min = 0, nat = 0;
    for (size_t i = 0; i < n; i++) {
        if (!gtk_widget_get_visible(entries[i].child)) continue;
        gtk_widget_measure(entries[i].child, orientation, -1, &mins[i], &nats[i], NULL, NULL);
        all[i] = true;
        pinned[i] = entries[i].rank == PRIORITY_BAR_PINNED;
        min = MAX(min, mins[i]);
        nat = MAX(nat, nats[i]);
    }
    if (orientation == GTK_ORIENTATION_HORIZONTAL) {

        min = priority_bar_row_width(bar, pinned, mins);
        nat = priority_bar_row_width(bar, all, nats);
    }
    *minimum = min;
    *natural = nat;
    *minimum_baseline = -1;
    *natural_baseline = -1;
}

static void priority_bar_size_allocate(GtkWidget *widget, int width, int height, int baseline) {
    (void)baseline;
    PriorityBar *bar = PRIORITY_BAR(widget);
    std::vector<PriorityBarEntry> &entries = *bar->entries;
    size_t n = entries.size();

    std::vector<int> mins(n, 0), nats(n, 0);
    std::vector<bool> shown(n, false);
    std::vector<int> ranks;
    for (size_t i = 0; i < n; i++) {
        if (!gtk_widget_get_visible(entries[i].child)) continue;
        gtk_widget_measure(entries[i].child, GTK_ORIENTATION_HORIZONTAL, -1, &mins[i], &nats[i], NULL, NULL);
        mins[i] = MAX(mins[i], MIN(entries[i].floor, nats[i]));
        shown[i] = true;
        if (entries[i].rank != PRIORITY_BAR_PINNED &&
            std::find(ranks.begin(), ranks.end(), entries[i].rank) == ranks.end()) {
            ranks.push_back(entries[i].rank);
        }
    }
    std::sort(ranks.begin(), ranks.end());

    for (size_t r = 0; r < ranks.size() && priority_bar_row_width(bar, shown, mins) > width; r++) {
        for (size_t i = 0; i < n; i++) {
            if (shown[i] && entries[i].rank == ranks[r]) shown[i] = false;
        }
    }

    std::vector<GtkRequestedSize> sizes;
    std::vector<size_t> sized_index(n, 0);
    for (size_t i = 0; i < n; i++) {
        if (gtk_widget_get_visible(entries[i].child)) gtk_widget_set_child_visible(entries[i].child, shown[i]);
        if (!shown[i]) continue;
        sized_index[i] = sizes.size();
        GtkRequestedSize s = { NULL, mins[i], nats[i] };
        sizes.push_back(s);
    }
    if (!sizes.empty()) {
        int spare = width - priority_bar_row_width(bar, shown, mins);
        gtk_distribute_natural_allocation(MAX(0, spare), (guint)sizes.size(), sizes.data());
    }
    std::vector<int> w(n, 0);
    for (size_t i = 0; i < n; i++) {
        if (shown[i]) w[i] = sizes[sized_index[i]].minimum_size;
    }
    auto gap_of = [&](size_t i) { return entries[i].gap >= 0 ? entries[i].gap : bar->spacing; };

    int start_edge = 0;
    bool any_start = false;
    for (size_t i = 0; i < n; i++) {
        if (!shown[i] || entries[i].slot != PRIORITY_BAR_START) continue;
        int x = any_start ? start_edge + gap_of(i) : 0;
        GtkAllocation a = { x, 0, w[i], height };
        gtk_widget_size_allocate(entries[i].child, &a, -1);
        start_edge = x + w[i];
        any_start = true;
    }

    int end_total = 0;
    bool any_end = false;
    for (size_t i = 0; i < n; i++) {
        if (!shown[i] || entries[i].slot != PRIORITY_BAR_END) continue;
        end_total += (any_end ? gap_of(i) : 0) + w[i];
        any_end = true;
    }
    int end_edge = width - end_total;
    int x = end_edge;
    bool first_end = true;
    for (size_t i = 0; i < n; i++) {
        if (!shown[i] || entries[i].slot != PRIORITY_BAR_END) continue;
        if (!first_end) x += gap_of(i);
        GtkAllocation a = { x, 0, w[i], height };
        gtk_widget_size_allocate(entries[i].child, &a, -1);
        x += w[i];
        first_end = false;
    }

    for (size_t i = 0; i < n; i++) {
        if (!shown[i] || entries[i].slot != PRIORITY_BAR_CENTER) continue;
        int lo = any_start ? start_edge + bar->spacing : 0;
        int hi = (any_end ? end_edge - bar->spacing : width) - w[i];
        int cx = (width - w[i]) / 2;
        if (cx > hi) cx = hi;
        if (cx < lo) cx = lo;
        GtkAllocation a = { cx, 0, w[i], height };
        gtk_widget_size_allocate(entries[i].child, &a, -1);
    }
}

static void priority_bar_dispose(GObject *object) {
    PriorityBar *bar = PRIORITY_BAR(object);
    if (bar->entries) {
        for (const PriorityBarEntry &e : *bar->entries) gtk_widget_unparent(e.child);
        bar->entries->clear();
    }
    G_OBJECT_CLASS(priority_bar_parent_class)->dispose(object);
}

static void priority_bar_finalize(GObject *object) {
    PriorityBar *bar = PRIORITY_BAR(object);
    delete bar->entries;
    bar->entries = NULL;
    G_OBJECT_CLASS(priority_bar_parent_class)->finalize(object);
}

static void priority_bar_class_init(PriorityBarClass *klass) {
    GObjectClass *object_class = G_OBJECT_CLASS(klass);
    GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
    object_class->dispose = priority_bar_dispose;
    object_class->finalize = priority_bar_finalize;
    widget_class->measure = priority_bar_measure;
    widget_class->size_allocate = priority_bar_size_allocate;
}

static void priority_bar_init(PriorityBar *bar) {
    bar->entries = new std::vector<PriorityBarEntry>();
    bar->spacing = 0;
}

GtkWidget *priority_bar_new(int spacing) {
    PriorityBar *bar = PRIORITY_BAR(g_object_new(PRIORITY_BAR_TYPE, NULL));
    bar->spacing = spacing;
    gtk_widget_set_hexpand(GTK_WIDGET(bar), TRUE);
    return GTK_WIDGET(bar);
}

void priority_bar_add(GtkWidget *widget, GtkWidget *child, PriorityBarSlot slot, int hide_rank) {
    PriorityBar *bar = PRIORITY_BAR(widget);
    PriorityBarEntry e = { child, slot, hide_rank, 0, -1 };
    bar->entries->push_back(e);
    gtk_widget_set_parent(child, widget);
}

void priority_bar_set_floor(GtkWidget *widget, GtkWidget *child, int floor) {
    PriorityBar *bar = PRIORITY_BAR(widget);
    for (PriorityBarEntry &e : *bar->entries) {
        if (e.child == child) e.floor = floor;
    }
    gtk_widget_queue_resize(widget);
}

void priority_bar_set_gap_before(GtkWidget *widget, GtkWidget *child, int gap) {
    PriorityBar *bar = PRIORITY_BAR(widget);
    for (PriorityBarEntry &e : *bar->entries) {
        if (e.child == child) e.gap = gap;
    }
    gtk_widget_queue_resize(widget);
}

GtkWidget *ui_hscroll_wrap(GtkWidget *bar) {
    GtkWidget *scroller = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroller), GTK_POLICY_AUTOMATIC, GTK_POLICY_NEVER);
    gtk_scrolled_window_set_propagate_natural_width(GTK_SCROLLED_WINDOW(scroller), TRUE);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scroller), TRUE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroller), bar);
    g_object_bind_property(bar, "visible", scroller, "visible", G_BINDING_SYNC_CREATE);
    return scroller;
}
