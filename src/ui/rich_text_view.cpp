#include "rich_text_view.h"

#include <glib/gi18n.h>
#include <math.h>
#include <pango/pangocairo.h>

#include "../core/rich_text.h"
#include "../core/types.h"
#include "gtk_helpers.h"
#include "icon_assets.h"
#include "menu_widgets.h"

namespace {

struct FormatStyle {
    RichTextStyleBits style;
    const char *tag;
    const char *action;
    const char *label;
    const char *accel;
    const char *shortcut;
    const char *icon;
};

const FormatStyle STYLES[] = {
    { RICH_TEXT_BOLD, "rt-bold", "bold", N_("Bold"), "<Control>b", "Ctrl+B", "menu-bold" },
    { RICH_TEXT_ITALIC, "rt-italic", "italic", N_("Italic"), "<Control>i", "Ctrl+I", "menu-italic" },
    { RICH_TEXT_UNDERLINE, "rt-underline", "underline", N_("Underlined"), "<Control>u", "Ctrl+U", "menu-underline" },

    { RICH_TEXT_STRIKE, "rt-strike", "strike", N_("Struck through"), "<Control><Shift>x", "Ctrl+Shift+X", "menu-strikeout" },
};

GtkTextTag *style_tag(GtkTextBuffer *buf, const FormatStyle &s) {
    return gtk_text_tag_table_lookup(gtk_text_buffer_get_tag_table(buf), s.tag);
}

const int SIZES[] = { 6, 8, 9, 10, 11, 12, 14, 16, 18, 20, 24, 28, 36, 48, 72 };

const int BOX_COLOR = -1;

GtkTextTag *size_tag(GtkTextBuffer *buf, int pt) {
    char name[24];
    g_snprintf(name, sizeof name, "rt-size-%d", pt);
    GtkTextTag *tag = gtk_text_tag_table_lookup(gtk_text_buffer_get_tag_table(buf), name);
    if (!tag) {
        tag = gtk_text_buffer_create_tag(buf, name, "scale", pt / (double)RICH_TEXT_DEFAULT_SIZE, NULL);
        g_object_set_data(G_OBJECT(tag), "rt-size", GINT_TO_POINTER(pt));
    }
    return tag;
}

GtkTextTag *color_tag(GtkTextBuffer *buf, guint32 rgb) {
    char name[24];
    g_snprintf(name, sizeof name, "rt-color-%06x", rgb);
    GtkTextTag *tag = gtk_text_tag_table_lookup(gtk_text_buffer_get_tag_table(buf), name);
    if (!tag) {
        GdkRGBA c = { ((rgb >> 16) & 0xff) / 255.0f, ((rgb >> 8) & 0xff) / 255.0f, (rgb & 0xff) / 255.0f, 1.0f };
        tag = gtk_text_buffer_create_tag(buf, name, "foreground-rgba", &c, NULL);
        g_object_set_data(G_OBJECT(tag), "rt-color", GUINT_TO_POINTER(rgb + 1));
    }
    return tag;
}

RichTextStyleBits style_at(GtkTextBuffer *buf, const GtkTextIter *it) {
    RichTextStyleBits style = 0;
    for (const auto &s : STYLES)
        if (gtk_text_iter_has_tag(it, style_tag(buf, s))) style |= s.style;
    GSList *tags = gtk_text_iter_get_tags(it);
    for (GSList *l = tags; l; l = l->next) {
        int pt = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(l->data), "rt-size"));
        if (pt) style = rich_text_with_size(style, pt);
        guint color = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(l->data), "rt-color"));
        if (color) style = rich_text_with_color(style, color - 1);
    }
    g_slist_free(tags);
    return style;
}

void apply_style(GtkTextBuffer *buf, const GtkTextIter *start, const GtkTextIter *end, RichTextStyleBits style) {
    gtk_text_buffer_remove_all_tags(buf, start, end);
    for (const auto &s : STYLES)
        if (style & s.style) gtk_text_buffer_apply_tag(buf, style_tag(buf, s), start, end);
    if (RICH_TEXT_SIZE(style)) gtk_text_buffer_apply_tag(buf, size_tag(buf, RICH_TEXT_SIZE(style)), start, end);
    if (RICH_TEXT_HAS_COLOR(style)) gtk_text_buffer_apply_tag(buf, color_tag(buf, RICH_TEXT_COLOR(style)), start, end);
}

RichTextStyleBits typing_style(GtkTextBuffer *buf, const GtkTextIter *it) {
    GtkTextIter ref = *it;
    if (gtk_text_iter_backward_char(&ref) && gtk_text_iter_get_char(&ref) != '\n') return style_at(buf, &ref);
    if (!gtk_text_iter_is_end(it)) return style_at(buf, it);
    return 0;
}

struct PendingStyle {
    RichTextStyleBits mask, bits;
    int at;
};

PendingStyle *pending_style(GtkTextView *tv) {
    PendingStyle *p = (PendingStyle *)g_object_get_data(G_OBJECT(tv), "rt-pending");
    if (!p || !p->mask) return NULL;
    GtkTextBuffer *buf = gtk_text_view_get_buffer(tv);
    GtkTextIter cur;
    gtk_text_buffer_get_iter_at_mark(buf, &cur, gtk_text_buffer_get_insert(buf));
    return gtk_text_iter_get_offset(&cur) == p->at ? p : NULL;
}

void set_pending_style(GtkTextView *tv, RichTextStyleBits mask, RichTextStyleBits bits, int offset) {
    PendingStyle *p = (PendingStyle *)g_object_get_data(G_OBJECT(tv), "rt-pending");
    if (!p) {
        p = g_new0(PendingStyle, 1);
        g_object_set_data_full(G_OBJECT(tv), "rt-pending", p, g_free);
    }
    if (p->at != offset) p->mask = p->bits = 0;
    p->mask |= mask;
    p->bits = (p->bits & ~mask) | (bits & mask);
    p->at = offset;
}

RichTextStyleBits current_style(GtkTextView *tv) {
    GtkTextBuffer *buf = gtk_text_view_get_buffer(tv);
    GtkTextIter start, end;
    if (gtk_text_buffer_get_selection_bounds(buf, &start, &end)) return style_at(buf, &start);
    RichTextStyleBits style = typing_style(buf, &start);
    PendingStyle *p = pending_style(tv);
    return p ? (style & ~p->mask) | p->bits : style;
}

gboolean range_fully_tagged(const GtkTextIter *start, const GtkTextIter *end, GtkTextTag *tag) {
    if (!gtk_text_iter_has_tag(start, tag)) return FALSE;
    GtkTextIter it = *start;
    gtk_text_iter_forward_to_tag_toggle(&it, tag);
    return gtk_text_iter_compare(&it, end) >= 0;
}

void update_action_states(GtkTextView *tv) {
    GActionGroup *group = (GActionGroup *)g_object_get_data(G_OBJECT(tv), "rt-actions");
    if (!group) return;
    GtkTextBuffer *buf = gtk_text_view_get_buffer(tv);
    GtkTextIter start, end;
    gboolean has_sel = gtk_text_buffer_get_selection_bounds(buf, &start, &end);
    for (const auto &s : STYLES) {
        GSimpleAction *a = G_SIMPLE_ACTION(g_action_map_lookup_action(G_ACTION_MAP(group), s.action));
        g_simple_action_set_enabled(a, has_sel);
        g_simple_action_set_state(a, g_variant_new_boolean(has_sel && range_fully_tagged(&start, &end, style_tag(buf, s))));
    }
    RichTextStyleBits style = current_style(tv);
    int pt = RICH_TEXT_SIZE(style);
    GSimpleAction *size = G_SIMPLE_ACTION(g_action_map_lookup_action(G_ACTION_MAP(group), "size"));
    g_simple_action_set_state(size, g_variant_new_int32(pt ? pt : RICH_TEXT_DEFAULT_SIZE));
    GSimpleAction *color = G_SIMPLE_ACTION(g_action_map_lookup_action(G_ACTION_MAP(group), "color"));
    g_simple_action_set_state(color, g_variant_new_int32(RICH_TEXT_HAS_COLOR(style) ? (int)RICH_TEXT_COLOR(style) : BOX_COLOR));
}

void on_format_activate(GSimpleAction *action, GVariant *param, gpointer user_data) {
    (void)param;
    GtkTextView *tv = GTK_TEXT_VIEW(user_data);
    GtkTextBuffer *buf = gtk_text_view_get_buffer(tv);
    GtkTextIter start, end;
    if (!gtk_text_buffer_get_selection_bounds(buf, &start, &end)) return;
    const char *name = g_action_get_name(G_ACTION(action));
    for (const auto &s : STYLES) {
        if (g_strcmp0(name, s.action) != 0) continue;
        GtkTextTag *tag = style_tag(buf, s);
        if (range_fully_tagged(&start, &end, tag)) gtk_text_buffer_remove_tag(buf, tag, &start, &end);
        else gtk_text_buffer_apply_tag(buf, tag, &start, &end);
    }
    update_action_states(tv);
}

struct TagCollect {
    const char *key;
    GSList *found;
};

void collect_tag(GtkTextTag *tag, gpointer user_data) {
    TagCollect *c = (TagCollect *)user_data;
    if (g_object_get_data(G_OBJECT(tag), c->key)) c->found = g_slist_prepend(c->found, tag);
}

void apply_choice(GtkTextView *tv, const char *key, RichTextStyleBits mask, RichTextStyleBits bits, GtkTextTag *tag) {
    GtkTextBuffer *buf = gtk_text_view_get_buffer(tv);
    GtkTextIter start, end;
    if (gtk_text_buffer_get_selection_bounds(buf, &start, &end)) {
        TagCollect c = { key, NULL };
        gtk_text_tag_table_foreach(gtk_text_buffer_get_tag_table(buf), collect_tag, &c);
        for (GSList *l = c.found; l; l = l->next) gtk_text_buffer_remove_tag(buf, GTK_TEXT_TAG(l->data), &start, &end);
        g_slist_free(c.found);
        if (tag) gtk_text_buffer_apply_tag(buf, tag, &start, &end);
    } else {
        set_pending_style(tv, mask, bits, gtk_text_iter_get_offset(&start));
    }
    update_action_states(tv);
}

void on_size_activate(GSimpleAction *action, GVariant *param, gpointer user_data) {
    (void)action;
    GtkTextView *tv = GTK_TEXT_VIEW(user_data);
    int pt = g_variant_get_int32(param);
    RichTextStyleBits bits = rich_text_with_size(0, pt);
    apply_choice(tv, "rt-size", RICH_TEXT_SIZE_MASK, bits,
                 RICH_TEXT_SIZE(bits) ? size_tag(gtk_text_view_get_buffer(tv), pt) : NULL);
}

void on_color_activate(GSimpleAction *action, GVariant *param, gpointer user_data) {
    (void)action;
    GtkTextView *tv = GTK_TEXT_VIEW(user_data);
    int rgb = g_variant_get_int32(param);
    apply_choice(tv, "rt-color", RICH_TEXT_COLOR_MASK, rich_text_with_color(0, rgb),
                 rgb >= 0 ? color_tag(gtk_text_view_get_buffer(tv), (guint32)rgb) : NULL);
}

void on_mark_set(GtkTextBuffer *buf, const GtkTextIter *loc, GtkTextMark *mark, gpointer user_data) {
    (void)loc;
    if (mark == gtk_text_buffer_get_insert(buf) || mark == gtk_text_buffer_get_selection_bound(buf))
        update_action_states(GTK_TEXT_VIEW(user_data));
}

void on_insert_text(GtkTextBuffer *buf, GtkTextIter *location, char *text, int len, gpointer user_data) {
    GtkTextView *tv = GTK_TEXT_VIEW(user_data);
    GtkTextIter start = *location, end = *location;
    gtk_text_iter_backward_chars(&start, (int)g_utf8_strlen(text, len));
    GtkTextIter ref = start;
    RichTextStyleBits style = 0;
    if (gtk_text_iter_backward_char(&ref) && gtk_text_iter_get_char(&ref) != '\n') style = style_at(buf, &ref);
    else if (!gtk_text_iter_is_end(&end)) style = style_at(buf, &end);
    PendingStyle *p = (PendingStyle *)g_object_get_data(G_OBJECT(tv), "rt-pending");
    if (p && p->mask && gtk_text_iter_get_offset(&start) == p->at) {
        style = (style & ~p->mask) | p->bits;
        p->at = gtk_text_iter_get_offset(&end);
    }
    apply_style(buf, &start, &end, style);
}

void load_run(const char *text, gsize len, RichTextStyleBits style, gpointer user_data) {
    GtkTextBuffer *buf = GTK_TEXT_BUFFER(user_data);
    GtkTextIter end;
    gtk_text_buffer_get_end_iter(buf, &end);
    GtkTextMark *mark = gtk_text_buffer_create_mark(buf, NULL, &end, TRUE);
    gtk_text_buffer_insert(buf, &end, text, (int)len);
    GtkTextIter start;
    gtk_text_buffer_get_iter_at_mark(buf, &start, mark);
    gtk_text_buffer_get_end_iter(buf, &end);
    gtk_text_buffer_delete_mark(buf, mark);
    apply_style(buf, &start, &end, style);
}

struct PangoBuild {
    GString *text;
    PangoAttrList *attrs;
};

void pango_run(const char *text, gsize len, RichTextStyleBits style, gpointer user_data) {
    PangoBuild *b = (PangoBuild *)user_data;
    guint start = (guint)b->text->len;
    g_string_append_len(b->text, text, (gssize)len);
    guint end = (guint)b->text->len;
    PangoAttribute *list[6];
    int n = 0;

    if (RICH_TEXT_SIZE(style)) list[n++] = pango_attr_scale_new(RICH_TEXT_SIZE(style) / (double)RICH_TEXT_DEFAULT_SIZE);
    if (RICH_TEXT_HAS_COLOR(style)) {
        guint32 rgb = RICH_TEXT_COLOR(style);
        list[n++] = pango_attr_foreground_new((guint16)(((rgb >> 16) & 0xff) * 257), (guint16)(((rgb >> 8) & 0xff) * 257),
                                              (guint16)((rgb & 0xff) * 257));
    }
    if (style & RICH_TEXT_BOLD) list[n++] = pango_attr_weight_new(PANGO_WEIGHT_BOLD);
    if (style & RICH_TEXT_ITALIC) list[n++] = pango_attr_style_new(PANGO_STYLE_ITALIC);
    if (style & RICH_TEXT_UNDERLINE) list[n++] = pango_attr_underline_new(PANGO_UNDERLINE_SINGLE);
    if (style & RICH_TEXT_STRIKE) list[n++] = pango_attr_strikethrough_new(TRUE);
    for (int i = 0; i < n; i++) {
        list[i]->start_index = start;
        list[i]->end_index = end;
        pango_attr_list_insert(b->attrs, list[i]);
    }
}

void on_menu_item_clicked(GtkButton *button, gpointer user_data) {
    GtkTextView *tv = GTK_TEXT_VIEW(user_data);
    const char *action = (const char *)g_object_get_data(G_OBJECT(button), "rt-action");
    GVariant *param = (GVariant *)g_object_get_data(G_OBJECT(button), "rt-param");
    GtkWidget *popover = gtk_widget_get_ancestor(GTK_WIDGET(button), GTK_TYPE_POPOVER);
    if (popover) gtk_popover_popdown(GTK_POPOVER(popover));
    gtk_widget_activate_action_variant(GTK_WIDGET(tv), action, param);
}

GtkWidget *menu_action_item(GtkTextView *tv, GtkWidget *item, const char *action, gboolean sensitive) {
    g_object_set_data(G_OBJECT(item), "rt-action", (gpointer)action);
    gtk_widget_set_sensitive(item, sensitive);
    g_signal_connect(item, "clicked", G_CALLBACK(on_menu_item_clicked), tv);
    return item;
}

GtkWidget *menu_param_item(GtkTextView *tv, GtkWidget *item, const char *action, int param) {
    g_object_set_data_full(G_OBJECT(item), "rt-param", g_variant_ref_sink(g_variant_new_int32(param)),
                           (GDestroyNotify)g_variant_unref);
    return menu_action_item(tv, item, action, TRUE);
}

gboolean present_menu_tick(GtkWidget *stack, GdkFrameClock *clock, gpointer user_data) {
    (void)clock;
    GtkWidget *popover = gtk_widget_get_ancestor(stack, GTK_TYPE_POPOVER);
    if (popover && gtk_widget_get_visible(popover)) gtk_popover_present(GTK_POPOVER(popover));
    (void)user_data;
    return gtk_stack_get_transition_running(GTK_STACK(stack)) ? G_SOURCE_CONTINUE : G_SOURCE_REMOVE;
}

void show_menu_page(GtkStack *stack, const char *name) {
    gtk_stack_set_visible_child_name(stack, name);
    GtkWidget *page = gtk_stack_get_child_by_name(stack, name);
    if (page) gtk_widget_child_focus(page, GTK_DIR_TAB_FORWARD);
    GtkWidget *popover = gtk_widget_get_ancestor(GTK_WIDGET(stack), GTK_TYPE_POPOVER);
    if (popover) gtk_popover_present(GTK_POPOVER(popover));
    gtk_widget_add_tick_callback(GTK_WIDGET(stack), present_menu_tick, NULL, NULL);
}

void on_menu_nav_clicked(GtkButton *button, gpointer user_data) {
    show_menu_page(GTK_STACK(user_data), (const char *)g_object_get_data(G_OBJECT(button), "rt-page"));
}

gboolean on_menu_key_pressed(GtkEventControllerKey *ctrl, guint keyval, guint keycode,
                             GdkModifierType state, gpointer user_data) {
    (void)ctrl; (void)keycode; (void)state;
    GtkStack *stack = GTK_STACK(user_data);
    const char *back = (const char *)g_object_get_data(G_OBJECT(gtk_stack_get_visible_child(stack)), "rt-back");
    if (keyval != GDK_KEY_Escape || !back) return GDK_EVENT_PROPAGATE;
    show_menu_page(stack, back);
    return GDK_EVENT_STOP;
}

void draw_color_dot(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer user_data) {
    (void)area;
    guint32 rgb = GPOINTER_TO_UINT(user_data);
    double r = fmin(width, height) / 2.0 - 1.0;
    cairo_arc(cr, width / 2.0, height / 2.0, r, 0, 2 * G_PI);
    cairo_set_source_rgb(cr, ((rgb >> 16) & 0xff) / 255.0, ((rgb >> 8) & 0xff) / 255.0, (rgb & 0xff) / 255.0);
    cairo_fill_preserve(cr);

    GdkRGBA fg;
    gtk_widget_get_color(GTK_WIDGET(area), &fg);
    cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, 0.45);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
}

GtkWidget *choice_menu_item(const char *label, gboolean current, gint64 dot_rgb) {
    GtkWidget *btn = gtk_button_new();
    gtk_button_set_has_frame(GTK_BUTTON(btn), FALSE);
    gtk_widget_set_halign(btn, GTK_ALIGN_FILL);
    gtk_widget_add_css_class(btn, "menu-popover-item");
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);

    static const char *const check_icons[] = { "object-select-symbolic", "emblem-ok-symbolic", NULL };
    GtkWidget *check = gtk_image_new_from_icon_name(ui_resolve_icon_name(check_icons, check_icons[0]));
    gtk_widget_set_valign(check, GTK_ALIGN_CENTER);
    gtk_widget_set_opacity(check, current ? 1.0 : 0.0);
    gtk_box_append(GTK_BOX(row), check);
    if (dot_rgb >= 0) {
        GtkWidget *dot = gtk_drawing_area_new();
        gtk_widget_set_size_request(dot, 14, 14);
        gtk_widget_set_valign(dot, GTK_ALIGN_CENTER);
        gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(dot), draw_color_dot, GUINT_TO_POINTER((guint32)dot_rgb), NULL);
        gtk_box_append(GTK_BOX(row), dot);
    }
    GtkWidget *lbl = gtk_label_new(label);
    gtk_widget_set_halign(lbl, GTK_ALIGN_START);
    gtk_widget_set_valign(lbl, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(lbl, TRUE);
    gtk_box_append(GTK_BOX(row), lbl);
    gtk_button_set_child(GTK_BUTTON(btn), row);
    return btn;
}

GtkWidget *menu_subpage_new(GtkStack *stack, const char *title_text, const char *back) {
    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(page, "menu-page");
    GtkWidget *header = gtk_button_new();
    gtk_button_set_has_frame(GTK_BUTTON(header), FALSE);
    gtk_widget_set_halign(header, GTK_ALIGN_FILL);
    gtk_widget_add_css_class(header, "menu-popover-item");
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *back_icon = icon_asset_image("nav-next-page");
    gtk_widget_add_css_class(back_icon, "icon-mirror-h");
    gtk_box_append(GTK_BOX(row), back_icon);
    GtkWidget *title = gtk_label_new(title_text);
    gtk_widget_add_css_class(title, "heading");
    gtk_widget_set_halign(title, GTK_ALIGN_START);
    gtk_widget_set_hexpand(title, TRUE);
    gtk_box_append(GTK_BOX(row), title);
    gtk_button_set_child(GTK_BUTTON(header), row);
    gtk_widget_set_tooltip_text(header, _("Back"));
    g_object_set_data(G_OBJECT(header), "rt-page", (gpointer)back);
    g_signal_connect(header, "clicked", G_CALLBACK(on_menu_nav_clicked), stack);
    gtk_box_append(GTK_BOX(page), header);
    gtk_box_append(GTK_BOX(page), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    g_object_set_data(G_OBJECT(page), "rt-back", (gpointer)back);
    return page;
}

int action_state_int(GtkTextView *tv, const char *name, int fallback) {
    GActionGroup *group = (GActionGroup *)g_object_get_data(G_OBJECT(tv), "rt-actions");
    update_action_states(tv);
    GVariant *state = g_action_group_get_action_state(group, name);
    int v = state ? g_variant_get_int32(state) : fallback;
    if (state) g_variant_unref(state);
    return v;
}

GtkWidget *build_size_page(GtkTextView *tv, GtkStack *stack) {
    GtkWidget *page = menu_subpage_new(stack, _("Font size"), "main");
    int current = action_state_int(tv, "size", RICH_TEXT_DEFAULT_SIZE);
    for (int pt : SIZES) {
        char *label = pt == RICH_TEXT_DEFAULT_SIZE ? g_strdup_printf(_("%d pt (box default)"), pt)
                                                   : g_strdup_printf(_("%d pt"), pt);
        GtkWidget *item = choice_menu_item(label, pt == current, -1);
        g_free(label);
        gtk_box_append(GTK_BOX(page), menu_param_item(tv, item, "fmt.size", pt));
    }
    return page;
}

guint32 rgb_from_doubles(double r, double g, double b) {
    return (guint32)(CLAMP(r, 0.0, 1.0) * 255 + 0.5) << 16 | (guint32)(CLAMP(g, 0.0, 1.0) * 255 + 0.5) << 8
         | (guint32)(CLAMP(b, 0.0, 1.0) * 255 + 0.5);
}

G_GNUC_BEGIN_IGNORE_DEPRECATIONS
void on_custom_color_apply(GtkButton *button, gpointer user_data) {
    GtkTextView *tv = GTK_TEXT_VIEW(user_data);
    GtkWidget *chooser = GTK_WIDGET(g_object_get_data(G_OBJECT(button), "rt-chooser"));
    GdkRGBA c;
    gtk_color_chooser_get_rgba(GTK_COLOR_CHOOSER(chooser), &c);
    GtkWidget *popover = gtk_widget_get_ancestor(GTK_WIDGET(button), GTK_TYPE_POPOVER);
    if (popover) gtk_popover_popdown(GTK_POPOVER(popover));
    gtk_widget_activate_action_variant(GTK_WIDGET(tv), "fmt.color",
                                       g_variant_new_int32((int)rgb_from_doubles(c.red, c.green, c.blue)));
}

GtkWidget *build_custom_color_page(GtkTextView *tv, GtkStack *stack, guint32 initial) {
    GtkWidget *page = menu_subpage_new(stack, _("More Colors..."), "color");
    GtkWidget *chooser = gtk_color_chooser_widget_new();
    gtk_color_chooser_set_use_alpha(GTK_COLOR_CHOOSER(chooser), FALSE);
    GdkRGBA c = { ((initial >> 16) & 0xff) / 255.0f, ((initial >> 8) & 0xff) / 255.0f, (initial & 0xff) / 255.0f, 1.0f };
    gtk_color_chooser_set_rgba(GTK_COLOR_CHOOSER(chooser), &c);
    g_object_set(chooser, "show-editor", TRUE, NULL);
    gtk_widget_set_margin_start(chooser, 8);
    gtk_widget_set_margin_end(chooser, 8);
    gtk_box_append(GTK_BOX(page), chooser);

    GtkWidget *buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_halign(buttons, GTK_ALIGN_END);
    gtk_widget_set_margin_top(buttons, 6);
    gtk_widget_set_margin_end(buttons, 8);
    GtkWidget *cancel = gtk_button_new_with_label(_("Cancel"));
    g_object_set_data(G_OBJECT(cancel), "rt-page", (gpointer)"color");
    g_signal_connect(cancel, "clicked", G_CALLBACK(on_menu_nav_clicked), stack);
    GtkWidget *ok = gtk_button_new_with_label(_("Apply"));
    gtk_widget_add_css_class(ok, "suggested-action");
    g_object_set_data(G_OBJECT(ok), "rt-chooser", chooser);
    g_signal_connect(ok, "clicked", G_CALLBACK(on_custom_color_apply), tv);
    gtk_box_append(GTK_BOX(buttons), cancel);
    gtk_box_append(GTK_BOX(buttons), ok);
    gtk_box_append(GTK_BOX(page), buttons);
    return page;
}
G_GNUC_END_IGNORE_DEPRECATIONS

GtkWidget *build_color_page(GtkTextView *tv, GtkStack *stack) {
    GtkWidget *page = menu_subpage_new(stack, _("Text color"), "main");
    int current = action_state_int(tv, "color", BOX_COLOR);
    guint base = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(tv), "rt-base-rgb"));
    gtk_box_append(GTK_BOX(page), menu_param_item(tv,
        choice_menu_item(_("Box color"), current == BOX_COLOR, base ? (gint64)(base - 1) : 0), "fmt.color", BOX_COLOR));
    gtk_box_append(GTK_BOX(page), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));

    gboolean in_palette = current == BOX_COLOR;
    for (int i = 0; i < ANNOT_PALETTE_N; i++)
        if ((int)rgb_from_doubles(ANNOT_PALETTE[i].r, ANNOT_PALETTE[i].g, ANNOT_PALETTE[i].b) == current) in_palette = TRUE;
    if (!in_palette) {
        char *label = g_strdup_printf("#%06X", current);
        gtk_box_append(GTK_BOX(page), menu_param_item(tv, choice_menu_item(label, TRUE, current), "fmt.color", current));
        g_free(label);
    }
    for (int i = 0; i < ANNOT_PALETTE_N; i++) {
        int rgb = (int)rgb_from_doubles(ANNOT_PALETTE[i].r, ANNOT_PALETTE[i].g, ANNOT_PALETTE[i].b);
        gtk_box_append(GTK_BOX(page), menu_param_item(tv,
            choice_menu_item(ANNOT_PALETTE[i].name, rgb == current, rgb), "fmt.color", rgb));
    }
    gtk_box_append(GTK_BOX(page), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    GtkWidget *more = icon_asset_menu_item("annot-color", _("More Colors..."));
    g_object_set_data(G_OBJECT(more), "rt-page", (gpointer)"custom");
    g_signal_connect(more, "clicked", G_CALLBACK(on_menu_nav_clicked), stack);
    gtk_box_append(GTK_BOX(page), more);

    guint32 initial = current >= 0 ? (guint32)current : (base ? base - 1 : 0);
    gtk_stack_add_named(stack, build_custom_color_page(tv, stack, initial), "custom");
    return page;
}

void on_menu_owner_destroy(GtkWidget *tv, gpointer popover) {
    g_signal_handlers_disconnect_by_func(tv, (gpointer)on_menu_owner_destroy, popover);
    if (g_object_get_data(G_OBJECT(tv), "rt-menu") != popover) return;
    g_object_set_data(G_OBJECT(tv), "rt-menu", NULL);
    gtk_popover_popdown(GTK_POPOVER(popover));
    gtk_widget_unparent(GTK_WIDGET(popover));
}

void show_context_menu(GtkTextView *tv, double x, double y) {
    GtkTextBuffer *buf = gtk_text_view_get_buffer(tv);
    gboolean has_sel = gtk_text_buffer_get_selection_bounds(buf, NULL, NULL);

    GtkWidget *popover = GTK_WIDGET(g_object_get_data(G_OBJECT(tv), "rt-menu"));
    if (!popover) {
        popover = gtk_popover_new();
        gtk_popover_set_has_arrow(GTK_POPOVER(popover), FALSE);
        gtk_widget_set_halign(popover, GTK_ALIGN_START);
        gtk_widget_set_parent(popover, GTK_WIDGET(tv));
        g_object_set_data(G_OBJECT(tv), "rt-menu", popover);

        g_signal_connect(tv, "unrealize", G_CALLBACK(on_menu_owner_destroy), popover);
    }

    GtkWidget *stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(stack), GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT_RIGHT);
    gtk_stack_set_vhomogeneous(GTK_STACK(stack), FALSE);
    gtk_stack_set_hhomogeneous(GTK_STACK(stack), FALSE);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(box, "menu-page");
    gtk_box_append(GTK_BOX(box), menu_action_item(tv,
        icon_asset_menu_item_with_shortcut("menu-cut", _("Cut"), "Ctrl+X"), "clipboard.cut", has_sel));
    gtk_box_append(GTK_BOX(box), menu_action_item(tv,
        icon_asset_menu_item_with_shortcut("menu-copy", _("Copy"), "Ctrl+C"), "clipboard.copy", has_sel));
    gtk_box_append(GTK_BOX(box), menu_action_item(tv,
        icon_asset_menu_item_with_shortcut("menu-paste", _("Paste"), "Ctrl+V"), "clipboard.paste", TRUE));
    gtk_box_append(GTK_BOX(box), menu_action_item(tv,
        icon_asset_menu_item_with_shortcut("menu-select-all", _("Select all"), "Ctrl+A"), "selection.select-all", TRUE));
    gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    for (const auto &st : STYLES) {
        char *detailed = g_strdup_printf("fmt.%s", st.action);
        GtkWidget *item = icon_asset_menu_item_with_shortcut(st.icon, _(st.label), st.shortcut);
        g_object_set_data_full(G_OBJECT(item), "rt-action-name", detailed, g_free);
        gtk_box_append(GTK_BOX(box), menu_action_item(tv, item, detailed, has_sel));
    }
    gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    GtkWidget *size_item = ui_menu_nav_item_new("menu-font-size", _("Font size"));
    g_object_set_data(G_OBJECT(size_item), "rt-page", (gpointer)"size");
    g_signal_connect(size_item, "clicked", G_CALLBACK(on_menu_nav_clicked), stack);
    gtk_box_append(GTK_BOX(box), size_item);
    GtkWidget *color_item = ui_menu_nav_item_new("annot-color", _("Text color"));
    g_object_set_data(G_OBJECT(color_item), "rt-page", (gpointer)"color");
    g_signal_connect(color_item, "clicked", G_CALLBACK(on_menu_nav_clicked), stack);
    gtk_box_append(GTK_BOX(box), color_item);

    gtk_stack_add_named(GTK_STACK(stack), box, "main");
    gtk_stack_add_named(GTK_STACK(stack), build_size_page(tv, GTK_STACK(stack)), "size");
    gtk_stack_add_named(GTK_STACK(stack), build_color_page(tv, GTK_STACK(stack)), "color");
    gtk_stack_set_visible_child_name(GTK_STACK(stack), "main");

    GtkEventController *keys = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(keys, GTK_PHASE_CAPTURE);
    g_signal_connect(keys, "key-pressed", G_CALLBACK(on_menu_key_pressed), stack);
    gtk_widget_add_controller(stack, keys);

    gtk_popover_set_child(GTK_POPOVER(popover), stack);
    GdkRectangle at = { (int)x, (int)y, 1, 1 };
    gtk_popover_set_pointing_to(GTK_POPOVER(popover), &at);
    gtk_popover_popup(GTK_POPOVER(popover));
}

void on_secondary_pressed(GtkGestureClick *gesture, int n_press, double x, double y, gpointer user_data) {
    (void)n_press;
    GtkTextView *tv = GTK_TEXT_VIEW(user_data);
    gtk_gesture_set_state(GTK_GESTURE(gesture), GTK_EVENT_SEQUENCE_CLAIMED);
    GtkTextBuffer *buf = gtk_text_view_get_buffer(tv);
    int bx, by;
    gtk_text_view_window_to_buffer_coords(tv, GTK_TEXT_WINDOW_WIDGET, (int)x, (int)y, &bx, &by);
    GtkTextIter at, start, end;
    gtk_text_view_get_iter_at_location(tv, &at, bx, by);
    if (!gtk_text_buffer_get_selection_bounds(buf, &start, &end) || !gtk_text_iter_in_range(&at, &start, &end))
        gtk_text_buffer_place_cursor(buf, &at);
    show_context_menu(tv, x, y);
}

gboolean on_menu_shortcut(GtkWidget *widget, GVariant *args, gpointer user_data) {
    (void)args; (void)user_data;
    GtkTextView *tv = GTK_TEXT_VIEW(widget);
    GtkTextBuffer *buf = gtk_text_view_get_buffer(tv);
    GtkTextIter cur;
    gtk_text_buffer_get_iter_at_mark(buf, &cur, gtk_text_buffer_get_insert(buf));
    GdkRectangle r;
    gtk_text_view_get_iter_location(tv, &cur, &r);
    int wx, wy;
    gtk_text_view_buffer_to_window_coords(tv, GTK_TEXT_WINDOW_WIDGET, r.x, r.y + r.height, &wx, &wy);
    show_context_menu(tv, wx, wy);
    return TRUE;
}

}

void rich_text_view_enable_formatting(GtkTextView *tv) {
    GtkTextBuffer *buf = gtk_text_view_get_buffer(tv);
    gtk_text_buffer_create_tag(buf, "rt-bold", "weight", PANGO_WEIGHT_BOLD, NULL);
    gtk_text_buffer_create_tag(buf, "rt-italic", "style", PANGO_STYLE_ITALIC, NULL);
    gtk_text_buffer_create_tag(buf, "rt-underline", "underline", PANGO_UNDERLINE_SINGLE, NULL);
    gtk_text_buffer_create_tag(buf, "rt-strike", "strikethrough", TRUE, NULL);

    GSimpleActionGroup *group = g_simple_action_group_new();
    GtkEventController *shortcuts = gtk_shortcut_controller_new();
    for (const auto &s : STYLES) {
        GSimpleAction *a = g_simple_action_new_stateful(s.action, NULL, g_variant_new_boolean(FALSE));
        g_signal_connect(a, "activate", G_CALLBACK(on_format_activate), tv);
        g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(a));
        g_object_unref(a);

        char *detailed = g_strdup_printf("fmt.%s", s.action);
        gtk_shortcut_controller_add_shortcut(GTK_SHORTCUT_CONTROLLER(shortcuts),
            gtk_shortcut_new(gtk_shortcut_trigger_parse_string(s.accel), gtk_named_action_new(detailed)));
        g_free(detailed);
    }
    GSimpleAction *size = g_simple_action_new_stateful("size", G_VARIANT_TYPE_INT32, g_variant_new_int32(RICH_TEXT_DEFAULT_SIZE));
    g_signal_connect(size, "activate", G_CALLBACK(on_size_activate), tv);
    g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(size));
    g_object_unref(size);
    GSimpleAction *color = g_simple_action_new_stateful("color", G_VARIANT_TYPE_INT32, g_variant_new_int32(BOX_COLOR));
    g_signal_connect(color, "activate", G_CALLBACK(on_color_activate), tv);
    g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(color));
    g_object_unref(color);

    gtk_widget_insert_action_group(GTK_WIDGET(tv), "fmt", G_ACTION_GROUP(group));
    g_object_set_data_full(G_OBJECT(tv), "rt-actions", group, g_object_unref);
    gtk_widget_add_controller(GTK_WIDGET(tv), shortcuts);

    GtkGesture *secondary = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(secondary), GDK_BUTTON_SECONDARY);
    gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(secondary), GTK_PHASE_CAPTURE);
    g_signal_connect(secondary, "pressed", G_CALLBACK(on_secondary_pressed), tv);
    gtk_widget_add_controller(GTK_WIDGET(tv), GTK_EVENT_CONTROLLER(secondary));
    GtkEventController *menu_keys = gtk_shortcut_controller_new();
    gtk_event_controller_set_propagation_phase(menu_keys, GTK_PHASE_CAPTURE);
    gtk_shortcut_controller_add_shortcut(GTK_SHORTCUT_CONTROLLER(menu_keys),
        gtk_shortcut_new(gtk_alternative_trigger_new(gtk_shortcut_trigger_parse_string("<Shift>F10"),
                                                     gtk_shortcut_trigger_parse_string("Menu")),
                         gtk_callback_action_new(on_menu_shortcut, NULL, NULL)));
    gtk_widget_add_controller(GTK_WIDGET(tv), menu_keys);

    g_signal_connect(buf, "mark-set", G_CALLBACK(on_mark_set), tv);
    g_signal_connect_after(buf, "insert-text", G_CALLBACK(on_insert_text), tv);
    update_action_states(tv);
}

void rich_text_view_load(GtkTextView *tv, const char *rich, const char *plain) {
    GtkTextBuffer *buf = gtk_text_view_get_buffer(tv);

    g_signal_handlers_block_matched(buf, G_SIGNAL_MATCH_FUNC, 0, 0, NULL, (gpointer)on_insert_text, NULL);
    gtk_text_buffer_set_text(buf, "", 0);
    if (!rich || !rich_text_parse(rich, load_run, buf))
        gtk_text_buffer_set_text(buf, plain ? plain : "", -1);
    g_signal_handlers_unblock_matched(buf, G_SIGNAL_MATCH_FUNC, 0, 0, NULL, (gpointer)on_insert_text, NULL);
    GtkTextIter start;
    gtk_text_buffer_get_start_iter(buf, &start);
    gtk_text_buffer_place_cursor(buf, &start);
}

char *rich_text_view_serialize(GtkTextView *tv) {
    GtkTextBuffer *buf = gtk_text_view_get_buffer(tv);
    RichTextWriter *w = rich_text_writer_new();
    GtkTextIter it, next;
    gtk_text_buffer_get_start_iter(buf, &it);
    while (!gtk_text_iter_is_end(&it)) {
        next = it;
        gtk_text_iter_forward_to_tag_toggle(&next, NULL);
        char *text = gtk_text_buffer_get_text(buf, &it, &next, FALSE);
        rich_text_writer_append(w, text, -1, style_at(buf, &it));
        g_free(text);
        it = next;
    }
    return rich_text_writer_finish(w);
}

void rich_text_pango_layout_set(PangoLayout *layout, const char *rich, const char *plain) {
    PangoBuild b = { g_string_new(NULL), pango_attr_list_new() };
    if (!rich || !rich_text_parse(rich, pango_run, &b)) {
        g_string_assign(b.text, plain ? plain : "");
        pango_attr_list_unref(b.attrs);
        b.attrs = NULL;
    }
    pango_layout_set_text(layout, b.text->str, (int)b.text->len);
    pango_layout_set_attributes(layout, b.attrs);
    if (b.attrs) pango_attr_list_unref(b.attrs);
    g_string_free(b.text, TRUE);
}

double rich_text_base_font_px(double zoom) {
    return RICH_TEXT_DEFAULT_SIZE * zoom;
}

const char *rich_text_font_family(void) {
    static char *resolved = NULL;
    if (resolved) return resolved;
    PangoFontMap *map = pango_cairo_font_map_get_default();
    PangoFontFamily **families = NULL;
    int n = 0;
    if (map) pango_font_map_list_families(map, &families, &n);
    char **wanted = g_strsplit(RICH_TEXT_FONT_FAMILY, ",", -1);
    for (int w = 0; wanted[w] && !resolved; w++) {
        char *name = g_strstrip(wanted[w]);
        for (int i = 0; i < n && !resolved; i++)
            if (g_ascii_strcasecmp(pango_font_family_get_name(families[i]), name) == 0)
                resolved = g_strdup(pango_font_family_get_name(families[i]));
    }
    g_strfreev(wanted);
    g_free(families);
    if (!resolved) resolved = g_strdup("Sans");
    return resolved;
}

void rich_text_view_set_base_font(GtkTextView *tv, double px, const double rgb[3]) {

    char px_str[G_ASCII_DTOSTR_BUF_SIZE];
    g_ascii_formatd(px_str, sizeof px_str, "%.2f", px);
    char *css = g_strdup_printf(
        "textview, textview text { font-family: \"%s\"; font-size: %spx; color: rgb(%d,%d,%d); }",
        rich_text_font_family(), px_str, (int)(CLAMP(rgb[0], 0.0, 1.0) * 255 + 0.5),
        (int)(CLAMP(rgb[1], 0.0, 1.0) * 255 + 0.5), (int)(CLAMP(rgb[2], 0.0, 1.0) * 255 + 0.5));
    GtkCssProvider *provider = (GtkCssProvider *)g_object_get_data(G_OBJECT(tv), "rt-font-css");
    if (!provider) {
        provider = gtk_css_provider_new();

        G_GNUC_BEGIN_IGNORE_DEPRECATIONS
        gtk_style_context_add_provider(gtk_widget_get_style_context(GTK_WIDGET(tv)), GTK_STYLE_PROVIDER(provider),
                                       GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
        G_GNUC_END_IGNORE_DEPRECATIONS
        g_object_set_data_full(G_OBJECT(tv), "rt-font-css", provider, g_object_unref);
    }
    gtk_css_provider_load_from_string(provider, css);
    g_free(css);

    g_object_set_data(G_OBJECT(tv), "rt-base-rgb", GUINT_TO_POINTER(rgb_from_doubles(rgb[0], rgb[1], rgb[2]) + 1));
}
