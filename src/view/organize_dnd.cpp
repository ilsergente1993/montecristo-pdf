#include <cmath>
#include <glib/gi18n.h>
#include <cstring>

#include "../app/app_state.h"
#include "../core/app_log.h"
#include "../core/tab_full.h"
#include "../model/organize.h"
#include "../model/organize_dnd_math.h"
#include "../model/tab_layout.h"

#ifdef ENABLE_HARDENING
#define LOG_UI(...) ((void)0)
#else
#define LOG_UI(...) app_log("UI", __VA_ARGS__)
#endif

#define DND_ICON_MAX 140
#define DND_ICON_MIN 48

#define DND_ICON_OFFSET 14

#define DND_STACK_OFFSET 6
#define DND_BADGE_R 11

struct OrgDnd {
    Tab *tab;
    GtkWidget *area;
    GtkGesture *drag;
    double sx, sy;
    int press_index;
    gboolean started;
    unsigned char *moving;
    double px, vy;
    int n_at_start;
    int count;
    int gap;
    guint tick_id;
    gint64 last_us;
    GtkWidget *icon;
    cairo_surface_t *icon_surf;
    const char *cursor;
};

static void set_cursor(OrgDnd *d, const char *name) {
    if (!d->area || d->cursor == name) return;
    d->cursor = name;
    if (!name) {
        gtk_widget_set_cursor(d->area, NULL);
        return;
    }

    GdkCursor *fallback = gdk_cursor_new_from_name("move", NULL);
    GdkCursor *c = gdk_cursor_new_from_name(name, fallback);
    gtk_widget_set_cursor(d->area, c);
    g_clear_object(&c);
    g_clear_object(&fallback);
}

static double vadj_value(OrgDnd *d) {
    GtkWidget *sw = organize_view_scrolled(d->tab);
    if (!sw) return 0;
    return gtk_adjustment_get_value(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(sw)));
}

static void visible_band(OrgDnd *d, double *lo, double *hi) {
    GtkWidget *sw = organize_view_scrolled(d->tab);
    double h = sw ? gtk_widget_get_height(sw) : 0;
    GtkWidget *bin = d->tab->cover.bin;
    *lo = bin ? gtk_widget_get_margin_top(bin) : 0;
    *hi = h - (bin ? gtk_widget_get_margin_bottom(bin) : 0);
}

static void icon_size(OrgDnd *d, double *tw, double *th) {
    int side = d->tab->organize ? d->tab->organize->thumb_px : DND_ICON_MAX;
    if (side > DND_ICON_MAX) side = DND_ICON_MAX;
    if (side < DND_ICON_MIN) side = DND_ICON_MIN;

    double sw = 210, sh = 297;
    if (d->icon_surf) {
        sw = cairo_image_surface_get_width(d->icon_surf);
        sh = cairo_image_surface_get_height(d->icon_surf);
        if (sw <= 0 || sh <= 0) { sw = 210; sh = 297; }
    }
    double k = side / (sw > sh ? sw : sh);
    *tw = floor(sw * k);
    *th = floor(sh * k);
}

static void on_icon_draw(GtkDrawingArea *, cairo_t *cr, int, int, gpointer user_data) {
    OrgDnd *d = (OrgDnd *)user_data;
    double tw, th;
    icon_size(d, &tw, &th);

    double x = 2, y = DND_BADGE_R + 2;

    if (d->count > 1) {
        cairo_rectangle(cr, x + DND_STACK_OFFSET, y + DND_STACK_OFFSET, tw, th);
        cairo_set_source_rgb(cr, 0.97, 0.97, 0.97);
        cairo_fill_preserve(cr);
        cairo_set_source_rgba(cr, 0, 0, 0, 0.45);
        cairo_set_line_width(cr, 1);
        cairo_stroke(cr);
    }

    cairo_save(cr);
    cairo_rectangle(cr, x, y, tw, th);
    if (d->icon_surf) {
        cairo_clip(cr);
        double sw = cairo_image_surface_get_width(d->icon_surf);
        double sh = cairo_image_surface_get_height(d->icon_surf);
        cairo_translate(cr, x, y);
        cairo_scale(cr, tw / sw, th / sh);
        cairo_set_source_surface(cr, d->icon_surf, 0, 0);
        cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_GOOD);
        cairo_paint(cr);
    } else {
        cairo_set_source_rgb(cr, 0.92, 0.92, 0.92);
        cairo_fill(cr);
    }
    cairo_restore(cr);
    cairo_rectangle(cr, x + 0.5, y + 0.5, tw - 1, th - 1);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.55);
    cairo_set_line_width(cr, 1);
    cairo_stroke(cr);

    if (d->count > 1) {

        double bx = x + tw, by = y;
        char txt[16];
        g_snprintf(txt, sizeof txt, "%d", d->count);
        PangoLayout *layout = gtk_widget_create_pango_layout(d->icon, txt);
        PangoFontDescription *fd = pango_font_description_from_string("Sans Bold 9");
        pango_layout_set_font_description(layout, fd);
        pango_font_description_free(fd);
        int lw, lh;
        pango_layout_get_pixel_size(layout, &lw, &lh);
        double r = DND_BADGE_R, half_w = lw / 2.0 + 5 > r ? lw / 2.0 + 5 : r;

        cairo_new_path(cr);
        cairo_arc(cr, bx + half_w - r, by, r, -G_PI / 2, G_PI / 2);
        cairo_arc(cr, bx - half_w + r, by, r, G_PI / 2, 3 * G_PI / 2);
        cairo_close_path(cr);
        cairo_set_source_rgb(cr, 0.15, 0.45, 0.95);
        cairo_fill_preserve(cr);
        cairo_set_source_rgb(cr, 1, 1, 1);
        cairo_set_line_width(cr, 1.5);
        cairo_stroke(cr);
        cairo_move_to(cr, bx - lw / 2.0, by - lh / 2.0);
        pango_cairo_show_layout(cr, layout);
        g_object_unref(layout);
    }
}

static GtkWidget *overlay_of(OrgDnd *d) {
    GtkWidget *sw = organize_view_scrolled(d->tab);
    GtkWidget *p = sw ? gtk_widget_get_parent(sw) : NULL;
    return (p && GTK_IS_OVERLAY(p)) ? p : NULL;
}

static void icon_show(OrgDnd *d) {
    GtkWidget *overlay = overlay_of(d);
    if (!overlay) return;
    if (d->icon && gtk_widget_get_parent(d->icon) != overlay) {
        g_object_remove_weak_pointer(G_OBJECT(d->icon), (gpointer *)&d->icon);
        d->icon = NULL;
    }
    if (!d->icon) {
        d->icon = gtk_drawing_area_new();
        g_object_add_weak_pointer(G_OBJECT(d->icon), (gpointer *)&d->icon);
        gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(d->icon), on_icon_draw, d, NULL);
        gtk_widget_set_halign(d->icon, GTK_ALIGN_START);
        gtk_widget_set_valign(d->icon, GTK_ALIGN_START);
        gtk_widget_set_can_target(d->icon, FALSE);
        gtk_widget_set_opacity(d->icon, 0.85);
        gtk_overlay_add_overlay(GTK_OVERLAY(overlay), d->icon);
    }
    double tw, th;
    icon_size(d, &tw, &th);

    int w = (int)tw + 4 + (d->count > 1 ? DND_STACK_OFFSET + 2 * DND_BADGE_R + 10 : 0);
    int h = (int)th + DND_BADGE_R + 4 + (d->count > 1 ? DND_STACK_OFFSET : 0);
    gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(d->icon), w);
    gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(d->icon), h);
    gtk_widget_set_size_request(d->icon, w, h);
    gtk_widget_set_visible(d->icon, TRUE);
    gtk_widget_queue_draw(d->icon);
}

static void icon_move(OrgDnd *d) {
    GtkWidget *overlay = overlay_of(d);
    GtkWidget *sw = organize_view_scrolled(d->tab);
    if (!d->icon || !overlay || !sw) return;
    graphene_point_t in = GRAPHENE_POINT_INIT((float)d->px, (float)d->vy), out;
    if (!gtk_widget_compute_point(sw, overlay, &in, &out)) return;
    int x = (int)out.x + DND_ICON_OFFSET, y = (int)out.y + DND_ICON_OFFSET - DND_BADGE_R;
    gtk_widget_set_margin_start(d->icon, x < 0 ? 0 : x);
    gtk_widget_set_margin_top(d->icon, y < 0 ? 0 : y);
}

static void icon_hide(OrgDnd *d) {
    if (d->icon) gtk_widget_set_visible(d->icon, FALSE);
    if (d->icon_surf) {
        cairo_surface_destroy(d->icon_surf);
        d->icon_surf = NULL;
    }
}

static void refresh_gap(OrgDnd *d) {
    OrganizeState *st = d->tab->organize;
    GtkWidget *sw = organize_view_scrolled(d->tab);
    int gap = -1;
    if (st && sw && st->plan.n == d->n_at_start) {
        double w = gtk_widget_get_width(sw), h = gtk_widget_get_height(sw);

        if (d->px >= 0 && d->px <= w && d->vy >= 0 && d->vy <= h) {
            gap = organize_view_gap_at(d->tab, d->px, d->vy + vadj_value(d));
            if (gap >= 0 && !org_dnd_move_changes_order(d->moving, st->plan.n, gap)) gap = -1;
        }
    }
    d->gap = gap;
    organize_view_set_drop_gap(d->tab, gap);
}

static gboolean on_tick(GtkWidget *, GdkFrameClock *clock, gpointer user_data) {
    OrgDnd *d = (OrgDnd *)user_data;
    GtkWidget *sw = organize_view_scrolled(d->tab);
    if (!d->started || !sw) {
        d->tick_id = 0;
        return G_SOURCE_REMOVE;
    }
    gint64 now = gdk_frame_clock_get_frame_time(clock);
    double dt = d->last_us ? (now - d->last_us) / 1e6 : 0;
    d->last_us = now;
    if (dt > 0.1) dt = 0.1;
    double lo, hi;
    visible_band(d, &lo, &hi);
    double v = org_dnd_autoscroll_speed(d->vy, lo, hi, ORG_DND_SCROLL_ZONE, ORG_DND_SCROLL_MAX);
    if (v != 0 && dt > 0) {
        GtkAdjustment *adj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(sw));
        double val = gtk_adjustment_get_value(adj);
        double max = gtk_adjustment_get_upper(adj) - gtk_adjustment_get_page_size(adj);
        double nv = val + v * dt;
        if (nv < gtk_adjustment_get_lower(adj)) nv = gtk_adjustment_get_lower(adj);
        if (nv > max) nv = max;
        if (nv != val) {
            gtk_adjustment_set_value(adj, nv);

            refresh_gap(d);
        }
    }
    return G_SOURCE_CONTINUE;
}

static void finish(OrgDnd *d, gboolean apply) {
    if (!d->started) return;
    d->started = FALSE;
    if (d->tick_id && organize_view_scrolled(d->tab))
        gtk_widget_remove_tick_callback(organize_view_scrolled(d->tab), d->tick_id);
    d->tick_id = 0;
    icon_hide(d);
    organize_view_set_drop_gap(d->tab, -1);
    int hover = organize_view_index_at(d->tab, d->px, d->vy + vadj_value(d));
    set_cursor(d, hover >= 0 ? "grab" : NULL);

    Tab *tab = d->tab;
    OrganizeState *st = tab->organize;
    if (!apply || !st || !organize_view_active(tab)) {
        LOG_UI("user interaction: organize drag cancelled, doc=%d", tab->doc_id);
        return;
    }
    if (st->plan.n != d->n_at_start || !d->moving || d->gap < 0
        || !org_dnd_move_changes_order(d->moving, st->plan.n, d->gap)) {
        LOG_UI("user interaction: organize drag dropped without changes, doc=%d", tab->doc_id);
        return;
    }
    LOG_UI("user interaction: organize move %d pages to gap %d, doc=%d", d->count, d->gap, tab->doc_id);
    organize_push_undo(tab);

    page_plan_move(&st->plan, d->moving, d->gap);
    organize_changed(tab);
    update_status(tab->app);
}

static void start(OrgDnd *d) {
    Tab *tab = d->tab;
    OrganizeState *st = tab->organize;
    int i = d->press_index;
    gtk_gesture_set_state(d->drag, GTK_EVENT_SEQUENCE_CLAIMED);
    organize_view_anim_stop(tab);

    g_free(d->moving);
    d->moving = (unsigned char *)g_malloc0((size_t)st->plan.n + 1);
    if (st->sel.sel[i]) memcpy(d->moving, st->sel.sel, (size_t)st->plan.n);
    else d->moving[i] = 1;

    if (st->sel.highlight != i) {
        page_select_highlight(&st->sel, i);
        organize_changed(tab);
        update_status(tab->app);
    }
    d->started = TRUE;
    d->n_at_start = st->plan.n;
    d->count = page_sel_count(d->moving, st->plan.n);
    d->gap = -1;
    LOG_UI("user interaction: organize drag start at %d, %d pages, doc=%d", i, d->count, tab->doc_id);

    GtkRoot *root = gtk_widget_get_root(d->area);
    gboolean window_active = root && GTK_IS_WINDOW(root) && gtk_window_is_active(GTK_WINDOW(root));
    cairo_surface_t *s = (!tab->cover.active || window_active) ? organize_view_thumb_surface(tab, i) : NULL;
    d->icon_surf = s ? cairo_surface_reference(s) : NULL;
    icon_show(d);
    set_cursor(d, "grabbing");

    GtkWidget *sw = organize_view_scrolled(tab);
    if (sw && !d->tick_id) {
        d->last_us = 0;
        d->tick_id = gtk_widget_add_tick_callback(sw, on_tick, d, NULL);
    }
}

static void on_drag_begin(GtkGestureDrag *gesture, double x, double y, gpointer user_data) {
    OrgDnd *d = (OrgDnd *)user_data;
    d->press_index = -1;
    d->started = FALSE;
    Tab *tab = d->tab;
    int i = organize_view_active(tab) ? organize_view_index_at(tab, x, y) : -1;
    if (i < 0 || organize_view_check_at(tab, x, y) >= 0) {

        gtk_gesture_set_state(GTK_GESTURE(gesture), GTK_EVENT_SEQUENCE_DENIED);
        return;
    }
    d->press_index = i;
    d->sx = x;
    d->sy = y;
}

static void on_drag_update(GtkGestureDrag *, double ox, double oy, gpointer user_data) {
    OrgDnd *d = (OrgDnd *)user_data;
    if (d->press_index < 0 || !organize_view_active(d->tab)) return;
    if (!d->started) {
        GtkSettings *s = gtk_widget_get_settings(d->area);
        int thr = 8;
        if (s) g_object_get(s, "gtk-dnd-drag-threshold", &thr, NULL);
        if (!org_dnd_past_threshold(ox, oy, thr)) return;
        if (d->press_index >= d->tab->organize->plan.n) return;
        start(d);
    }

    double vy = d->sy + oy - vadj_value(d);
    d->px = d->sx + ox;
    d->vy = vy;
    icon_move(d);
    refresh_gap(d);
}

static void on_drag_end(GtkGestureDrag *, double, double, gpointer user_data) {
    OrgDnd *d = (OrgDnd *)user_data;

    if (d->started) finish(d, TRUE);
    d->press_index = -1;
}

static void on_drag_cancel(GtkGesture *, GdkEventSequence *, gpointer user_data) {
    OrgDnd *d = (OrgDnd *)user_data;
    finish(d, FALSE);
    d->press_index = -1;
}

static gboolean on_key(GtkEventControllerKey *, guint keyval, guint, GdkModifierType, gpointer user_data) {
    OrgDnd *d = (OrgDnd *)user_data;
    if (keyval != GDK_KEY_Escape || !d->started) return FALSE;
    finish(d, FALSE);
    d->press_index = -1;

    gtk_event_controller_reset(GTK_EVENT_CONTROLLER(d->drag));
    return TRUE;
}

static void on_motion(GtkEventControllerMotion *, double x, double y, gpointer user_data) {
    OrgDnd *d = (OrgDnd *)user_data;
    if (d->started) return;
    set_cursor(d, organize_view_index_at(d->tab, x, y) >= 0 ? "grab" : NULL);
}

static void on_leave(GtkEventControllerMotion *, gpointer user_data) {
    OrgDnd *d = (OrgDnd *)user_data;
    if (!d->started) set_cursor(d, NULL);
}

static gboolean is_pdf_file(GFile *f) {
    char *base = f ? g_file_get_basename(f) : NULL;
    char *lower = base ? g_ascii_strdown(base, -1) : NULL;
    gboolean ok = lower && g_str_has_suffix(lower, ".pdf");
    g_free(lower);
    g_free(base);
    return ok;
}

static GdkDragAction on_file_drop_motion(GtkDropTarget *, double x, double y, gpointer user_data) {
    OrgDnd *d = (OrgDnd *)user_data;
    organize_view_set_drop_gap(d->tab, organize_view_gap_at(d->tab, x, y));
    return GDK_ACTION_COPY;
}

static void on_file_drop_leave(GtkDropTarget *, gpointer user_data) {
    organize_view_set_drop_gap(((OrgDnd *)user_data)->tab, -1);
}

static gboolean on_file_drop(GtkDropTarget *, const GValue *value, double x, double y, gpointer user_data) {
    OrgDnd *d = (OrgDnd *)user_data;
    organize_view_set_drop_gap(d->tab, -1);
    GSList *files = NULL;
    gboolean owned = FALSE;
    if (G_VALUE_HOLDS(value, GDK_TYPE_FILE_LIST)) {
        files = (GSList *)g_value_get_boxed(value);
    } else if (G_VALUE_HOLDS(value, G_TYPE_FILE)) {
        files = g_slist_prepend(NULL, g_value_get_object(value));
        owned = TRUE;
    }
    int gap = organize_view_gap_at(d->tab, x, y);
    int added = 0, skipped = 0;
    for (GSList *l = files; l; l = l->next) {
        GFile *f = G_FILE(l->data);
        char *path = is_pdf_file(f) ? g_file_get_path(f) : NULL;
        if (path) {
            organize_op_merge_file(d->tab, path, gap);
            added++;
        } else {
            skipped++;
        }
        g_free(path);
    }
    if (owned) g_slist_free(files);
    LOG_UI("user interaction: organize drop %d PDF files at gap %d (%d skipped), doc=%d", added, gap, skipped,
           d->tab->doc_id);
    if (skipped && !added) d->tab->app->showError(_("Only PDF files can be added to the pages."));
    return added > 0;
}

static void dnd_free(gpointer p) {
    OrgDnd *d = (OrgDnd *)p;
    if (d->icon) {
        g_object_remove_weak_pointer(G_OBJECT(d->icon), (gpointer *)&d->icon);

        gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(d->icon), NULL, NULL, NULL);
    }
    if (d->icon_surf) cairo_surface_destroy(d->icon_surf);
    g_free(d->moving);
    g_free(d);
}

void organize_dnd_attach(Tab *tab, GtkWidget *area) {
    if (!tab || !area || g_object_get_data(G_OBJECT(area), "organize-dnd")) return;
    OrgDnd *d = g_new0(OrgDnd, 1);
    d->tab = tab;
    d->area = area;
    d->press_index = -1;
    d->gap = -1;

    g_object_set_data_full(G_OBJECT(area), "organize-dnd", d, dnd_free);

    GtkGesture *drag = gtk_gesture_drag_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(drag), GDK_BUTTON_PRIMARY);
    g_signal_connect(drag, "drag-begin", G_CALLBACK(on_drag_begin), d);
    g_signal_connect(drag, "drag-update", G_CALLBACK(on_drag_update), d);
    g_signal_connect(drag, "drag-end", G_CALLBACK(on_drag_end), d);
    g_signal_connect(drag, "cancel", G_CALLBACK(on_drag_cancel), d);
    gtk_widget_add_controller(area, GTK_EVENT_CONTROLLER(drag));
    d->drag = drag;

    GtkEventController *keys = gtk_event_controller_key_new();
    g_signal_connect(keys, "key-pressed", G_CALLBACK(on_key), d);
    gtk_widget_add_controller(area, keys);

    GtkDropTarget *files = gtk_drop_target_new(G_TYPE_INVALID, GDK_ACTION_COPY);
    GType file_types[] = { GDK_TYPE_FILE_LIST, G_TYPE_FILE };
    gtk_drop_target_set_gtypes(files, file_types, G_N_ELEMENTS(file_types));
    g_signal_connect(files, "motion", G_CALLBACK(on_file_drop_motion), d);
    g_signal_connect(files, "leave", G_CALLBACK(on_file_drop_leave), d);
    g_signal_connect(files, "drop", G_CALLBACK(on_file_drop), d);
    gtk_widget_add_controller(area, GTK_EVENT_CONTROLLER(files));

    GtkEventController *motion = gtk_event_controller_motion_new();
    g_signal_connect(motion, "motion", G_CALLBACK(on_motion), d);
    g_signal_connect(motion, "leave", G_CALLBACK(on_leave), d);
    gtk_widget_add_controller(area, motion);
}
