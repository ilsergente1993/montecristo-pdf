#include "tab_title.h"
#include "tab_title_text.h"

#include <cmath>
#include <cstring>

#define TAB_TITLE_MAX_CHARS 20

#define TAB_TITLE_TYPE (tab_title_get_type())
G_DECLARE_FINAL_TYPE(TabTitle, tab_title, TAB, TITLE, GtkWidget)

struct _TabTitle {
    GtkWidget parent_instance;
    GtkWidget *full;
    GtkWidget *shortl;
    gboolean show_full;
    GtkWidget *dot;
};

#define TAB_TITLE_DOT_GAP 6

static int tab_title_dot_px(TabTitle *t) {
    if (!t->dot || !gtk_widget_get_visible(t->dot)) return 0;
    int w = 0;
    gtk_widget_measure(t->dot, GTK_ORIENTATION_HORIZONTAL, -1, &w, NULL, NULL, NULL);
    return w + TAB_TITLE_DOT_GAP;
}

G_DEFINE_FINAL_TYPE(TabTitle, tab_title, GTK_TYPE_WIDGET)

static int tab_title_cap_px(TabTitle *t) {
    PangoLayout *layout = gtk_label_get_layout(GTK_LABEL(t->full));
    PangoContext *pc = pango_layout_get_context(layout);
    PangoFontMetrics *m = pango_context_get_metrics(pc, pango_context_get_font_description(pc),
                                                    pango_context_get_language(pc));
    int cw = pango_font_metrics_get_approximate_char_width(m);
    pango_font_metrics_unref(m);
    return (int)ceil((double)cw * TAB_TITLE_MAX_CHARS / PANGO_SCALE);
}

static int tab_title_initial_px(TabTitle *t) {
    const char *text = gtk_label_get_text(GTK_LABEL(t->shortl));
    const size_t plen = sizeof(TAB_TITLE_DIRTY_PREFIX) - 1;
    size_t start = strncmp(text, TAB_TITLE_DIRTY_PREFIX, plen) == 0 ? plen : 0;
    if (!text[start]) return 0;
    const char *end = g_utf8_next_char(text + start);
    char *probe = g_strdup_printf("%.*s\xe2\x80\xa6", (int)(end - text), text);
    PangoLayout *layout = gtk_widget_create_pango_layout(t->shortl, probe);
    int w = 0;
    pango_layout_get_pixel_size(layout, &w, NULL);
    g_object_unref(layout);
    g_free(probe);

    return w + 4;
}

static void tab_title_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
                              int *minimum, int *natural, int *min_baseline, int *nat_baseline) {
    TabTitle *t = TAB_TITLE(widget);
    if (orientation == GTK_ORIENTATION_HORIZONTAL) {
        int smin = 0, fnat = 0;
        gtk_widget_measure(t->shortl, orientation, -1, &smin, NULL, NULL, NULL);
        gtk_widget_measure(t->full, orientation, -1, NULL, &fnat, NULL, NULL);
        int dotw = tab_title_dot_px(t);
        *natural = MIN(fnat, tab_title_cap_px(t)) + dotw;
        *minimum = MIN(MAX(smin, tab_title_initial_px(t)) + dotw, *natural);
        *min_baseline = *nat_baseline = -1;
    } else {

        int fmin = 0, fnat = 0, fb_min = -1, fb_nat = -1;
        int smin = 0, snat = 0, sb_min = -1, sb_nat = -1;
        (void)for_size;
        gtk_widget_measure(t->full, orientation, -1, &fmin, &fnat, &fb_min, &fb_nat);
        gtk_widget_measure(t->shortl, orientation, -1, &smin, &snat, &sb_min, &sb_nat);
        int dmin = 0;
        if (t->dot) gtk_widget_measure(t->dot, orientation, -1, &dmin, NULL, NULL, NULL);
        *minimum = MAX(MAX(fmin, smin), dmin);
        *natural = MAX(MAX(fnat, snat), dmin);
        *min_baseline = MAX(fb_min, sb_min);
        *nat_baseline = MAX(fb_nat, sb_nat);
    }
}

static void tab_title_size_allocate(GtkWidget *widget, int width, int height, int baseline) {
    TabTitle *t = TAB_TITLE(widget);
    int fnat = 0;
    gtk_widget_measure(t->full, GTK_ORIENTATION_HORIZONTAL, -1, NULL, &fnat, NULL, NULL);
    int dotw = tab_title_dot_px(t);
    gboolean show_full = width - dotw >= fnat;
    if (show_full != t->show_full) {
        t->show_full = show_full;
        gtk_widget_set_child_visible(t->full, show_full);
        gtk_widget_set_child_visible(t->shortl, !show_full);
    }
    if (dotw > 0) {
        int dw = dotw - TAB_TITLE_DOT_GAP, dh = 0;
        gtk_widget_measure(t->dot, GTK_ORIENTATION_VERTICAL, -1, &dh, NULL, NULL, NULL);
        GtkAllocation d = { 0, (height - dh) / 2, dw, dh };
        gtk_widget_size_allocate(t->dot, &d, -1);
    }
    GtkAllocation a = { dotw, 0, MAX(width - dotw, 0), height };
    gtk_widget_size_allocate(show_full ? t->full : t->shortl, &a, baseline);
}

static void tab_title_dispose(GObject *object) {
    TabTitle *t = TAB_TITLE(object);
    if (t->full) { gtk_widget_unparent(t->full); t->full = NULL; }
    if (t->shortl) { gtk_widget_unparent(t->shortl); t->shortl = NULL; }
    if (t->dot) { gtk_widget_unparent(t->dot); t->dot = NULL; }
    G_OBJECT_CLASS(tab_title_parent_class)->dispose(object);
}

static void tab_title_class_init(TabTitleClass *klass) {
    GObjectClass *object_class = G_OBJECT_CLASS(klass);
    GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
    object_class->dispose = tab_title_dispose;
    widget_class->measure = tab_title_measure;
    widget_class->size_allocate = tab_title_size_allocate;
    gtk_widget_class_set_css_name(widget_class, "tabtitle");
}

static void tab_title_init(TabTitle *t) {
    t->show_full = TRUE;
}

static void on_full_text_changed(GObject *obj, GParamSpec *, gpointer user_data) {
    GtkLabel *full = GTK_LABEL(obj);
    GtkLabel *shortl = GTK_LABEL(user_data);
    const char *text = gtk_label_get_text(full);
    char *stem = g_strndup(text, tab_title_stem_len(text));
    if (g_strcmp0(stem, gtk_label_get_text(shortl)) != 0) gtk_label_set_text(shortl, stem);
    g_free(stem);
}

GtkWidget *tab_title_new(const char *text, GtkWidget **full_label) {
    TabTitle *t = TAB_TITLE(g_object_new(TAB_TITLE_TYPE, NULL));
    t->full = gtk_label_new(text);
    t->shortl = gtk_label_new(NULL);
    gtk_label_set_ellipsize(GTK_LABEL(t->shortl), PANGO_ELLIPSIZE_END);
    gtk_widget_set_valign(GTK_WIDGET(t), GTK_ALIGN_CENTER);
    gtk_widget_set_parent(t->full, GTK_WIDGET(t));
    gtk_widget_set_parent(t->shortl, GTK_WIDGET(t));
    gtk_widget_set_child_visible(t->shortl, FALSE);
    t->dot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_add_css_class(t->dot, "tab-dirty-dot");
    gtk_widget_set_visible(t->dot, FALSE);
    gtk_widget_set_parent(t->dot, GTK_WIDGET(t));
    g_signal_connect(t->full, "notify::label", G_CALLBACK(on_full_text_changed), t->shortl);
    on_full_text_changed(G_OBJECT(t->full), NULL, t->shortl);
    if (full_label) *full_label = t->full;
    return GTK_WIDGET(t);
}

void tab_title_set_dirty(GtkWidget *title, gboolean dirty) {
    TabTitle *t = TAB_TITLE(title);
    if ((gboolean)gtk_widget_get_visible(t->dot) == dirty) return;
    gtk_widget_set_visible(t->dot, dirty);
    gtk_widget_queue_resize(title);
}

gboolean tab_title_get_dirty(GtkWidget *title) {
    return gtk_widget_get_visible(TAB_TITLE(title)->dot);
}
