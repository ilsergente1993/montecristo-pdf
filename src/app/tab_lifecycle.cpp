#include "tab_lifecycle.h"
#include "open_failure_policy.h"

#include <string.h>
#include <cmath>
#include <vector>
#include <glib/gi18n.h>

#include "../core/types.h"
#include "../core/tab_full.h"
#include "app_state.h"
#include "file_watch.h"
#include "render_watchdog.h"
#ifdef PDFVIEWER_WITH_SESSION
#include "doc_state.h"
#endif
#include "document_open.h"
#include "../core/app_log.h"
#include "../core/constants.h"
#include "../core/cli_options.h"
#include "../core/job.h"
#include "../core/document_format.h"
#include "../ui/icon_assets.h"
#include "../tools/search_engine.h"
#include "../ui/toc_panel.h"
#include "../ui/tab_slot.h"
#include "../ui/tab_title.h"
#include "../view/canvas_view.h"
#include "../render3d/gl3d.h"
#include "../view/undercover_bin.h"
#include "../view/tall_area.h"
#ifdef PDFVIEWER_WITH_ORGANIZE
#include "../model/organize.h"
#endif
#include "../view/canvas_background.h"
#include "../model/tab_layout.h"
#include "../model/tab_navigation.h"
#include "../model/tab_selection.h"
#include "../model/tab_order.h"
#include "../model/tab_annotations.h"
#include "open_failure.h"
#ifdef PDFVIEWER_WITH_3D
#include "license_3d.h"
#endif
#include "../tools/annot_bar.h"
#include "../tools/protect_bar.h"
#include "../ui/toolbar_bars.h"
#include "../ui/window_shell.h"
#include "../ui/theme.h"

extern void on_tab_right_click(GtkGestureClick *gesture, int n_press, double x, double y, gpointer user_data);
extern "C" void menu_check_item_set_checked(GtkWidget *item, gboolean checked);

extern void move_tab_to_new_window(App *app, Tab *tab);

void on_tab_close_clicked(GtkButton *b, gpointer user_data) {
    (void)b;
    Tab *tab = (Tab *)user_data;
    LOG_UI("user interaction: close tab doc=%d", tab->doc_id);
    close_tab(tab->app, tab);
}

#include "../core/version.h"

#ifdef ENABLE_HARDENING
#define WINDOW_TITLE_BUILD_SUFFIX ""
#else
#define WINDOW_TITLE_BUILD_SUFFIX " [DEBUG]"
#endif

void sync_window_title(App *app) {
    if (!app || !app->window) return;
    const char *build_str = app_get_build_string();
    Tab *tab = app->activeTab();
    if (tab && tab->path && *tab->path) {
        char *base = g_path_get_basename(tab->path);
        char *title = g_strdup_printf("%s - Montecristo [%s]" WINDOW_TITLE_BUILD_SUFFIX, base ? base : "Montecristo",
                                      build_str);
        gtk_window_set_title(GTK_WINDOW(app->window), title);
        g_free(title);
        g_free(base);
    } else {
        char *title = g_strdup_printf("Montecristo [%s]" WINDOW_TITLE_BUILD_SUFFIX, build_str);
        gtk_window_set_title(GTK_WINDOW(app->window), title);
        g_free(title);
    }
}

void sync_tab_buttons(App *app, int active_index) {
    app->syncing_tabs = TRUE;
    for (guint i = 0; i < app->tabs->len; i++) {
        Tab *t = (Tab *)g_ptr_array_index(app->tabs, i);
        gboolean active = (int)i == active_index;
        if (active) gtk_widget_add_css_class(t->ui.widget, "selected");
        else gtk_widget_remove_css_class(t->ui.widget, "selected");
    }
    app->syncing_tabs = FALSE;
    sync_window_title(app);
}

static void on_js3d_banner_close_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    gtk_widget_set_visible(GTK_WIDGET(user_data), FALSE);
}

static void on_tab_clicked(GtkGestureClick *gesture, int n_press, double x, double y, gpointer user_data) {
    (void)n_press;
    Tab *tab = (Tab *)user_data;
    App *app = tab->app;

    GtkWidget *hit = gtk_widget_pick(tab->ui.widget, x, y, GTK_PICK_DEFAULT);
    if (hit && gtk_widget_get_ancestor(hit, GTK_TYPE_BUTTON)) return;
    gtk_gesture_set_state(GTK_GESTURE(gesture), GTK_EVENT_SEQUENCE_CLAIMED);
    if (app->syncing_tabs || !app->notebook || !GTK_IS_NOTEBOOK(app->notebook)) return;

    int idx = app->tabIndex(tab);
    if (idx < 0) return;
    LOG_UI("user interaction: select tab %d (doc=%d)", idx, tab->doc_id);
    gtk_notebook_set_current_page(GTK_NOTEBOOK(app->notebook), idx);
}

static void on_tab_middle_click(GtkGestureClick *gesture, int n_press, double x, double y, gpointer user_data) {
    (void)gesture; (void)n_press; (void)x; (void)y;
    Tab *tab = (Tab *)user_data;
    LOG_UI("user interaction: middle-click close tab doc=%d", tab->doc_id);
    close_tab(tab->app, tab);
}

static Tab *g_drag_tab;
static double g_drag_hot_x, g_drag_hot_y;
static GtkWidget *g_drag_icon;
static GtkWidget *g_drag_icon_body;
static gboolean g_tearing;
static gboolean g_pointer_outside;
static gboolean g_escaped;
static int g_arrow_pos = -1;
static guint g_arrow_tick;
static gint64 g_arrow_last_us;
static gint64 g_arrow_shown_us;

static void move_tab(App *app, int from, int to) {
    guint n = app->tabs->len;
    if (from < 0 || to < 0 || (guint)from >= n || (guint)to >= n || from == to) return;
    Tab *active = app->activeTab();
    Tab *moved = (Tab *)g_ptr_array_steal_index(app->tabs, from);
    g_ptr_array_insert(app->tabs, to, moved);

    GtkNotebook *nb = GTK_NOTEBOOK(app->notebook);
    gtk_notebook_reorder_child(nb, gtk_notebook_get_nth_page(nb, from), to);

    Tab *prev = to > 0 ? (Tab *)g_ptr_array_index(app->tabs, to - 1) : NULL;
    gtk_box_reorder_child_after(GTK_BOX(app->tab_bar), moved->ui.slot, prev ? prev->ui.slot : NULL);

    int active_idx = active ? app->tabIndex(active) : -1;
    if (active_idx >= 0 && gtk_notebook_get_current_page(nb) != active_idx)
        gtk_notebook_set_current_page(nb, active_idx);
    sync_tab_buttons(app, active_idx);
    LOG_UI("user interaction: move tab doc=%d %d -> %d", moved->doc_id, from, to);
}

static std::vector<Tab *> tabs_without_dragged(App *app) {
    std::vector<Tab *> v;
    for (guint i = 0; i < app->tabs->len; i++) {
        Tab *t = (Tab *)g_ptr_array_index(app->tabs, i);
        if (t != g_drag_tab) v.push_back(t);
    }
    return v;
}

static int insert_pos_at(App *app, double x) {
    std::vector<Tab *> others = tabs_without_dragged(app);
    std::vector<double> mids;
    for (Tab *t : others) {
        graphene_rect_t r;
        if (!gtk_widget_compute_bounds(t->ui.widget, app->tab_bar, &r)) return -1;
        mids.push_back(r.origin.x + r.size.width / 2.0);
    }
    return tab_order_insert_pos(mids.data(), (int)mids.size(), x);
}

static gboolean arrow_gap_x(App *app, int pos, double *out_x) {
    std::vector<Tab *> others = tabs_without_dragged(app);
    GtkWidget *overlay = gtk_widget_get_parent(app->tab_drop_arrow);
    int n = (int)others.size();
    if (n == 0 || pos < 0 || pos > n) return FALSE;
    graphene_rect_t l, r;
    gboolean has_l = pos > 0 && gtk_widget_compute_bounds(others[pos - 1]->ui.widget, overlay, &l);
    GtkWidget *right = pos < n ? others[pos]->ui.widget : app->new_tab_button;
    gboolean has_r = right && gtk_widget_get_visible(right) && gtk_widget_compute_bounds(right, overlay, &r);
    if (has_l && has_r) *out_x = ((l.origin.x + l.size.width) + r.origin.x) / 2.0;
    else if (has_l) *out_x = l.origin.x + l.size.width;
    else if (has_r) *out_x = r.origin.x;
    else return FALSE;
    return TRUE;
}

static gboolean arrow_tick(GtkWidget *arrow, GdkFrameClock *clock, gpointer user_data) {
    App *app = (App *)user_data;
    gint64 now = gdk_frame_clock_get_frame_time(clock);
    double dt = (now - g_arrow_last_us) / 1e6;
    g_arrow_last_us = now;
    double target;
    if (!arrow_gap_x(app, g_arrow_pos, &target)) return G_SOURCE_CONTINUE;
    double d = target - app->tab_drop_arrow_x;
    app->tab_drop_arrow_x = fabs(d) < 0.25 ? target : app->tab_drop_arrow_x + d * (1 - exp(-dt / 0.045));
    double fade = (now - g_arrow_shown_us) / 140000.0;
    gtk_widget_set_opacity(arrow, fade >= 1 ? 1.0 : fade * fade * (3 - 2 * fade));

    gtk_widget_queue_allocate(gtk_widget_get_parent(arrow));
    return G_SOURCE_CONTINUE;
}

static void arrow_set_pos(App *app, int pos) {
    GtkWidget *arrow = app->tab_drop_arrow;
    if (!arrow) return;
    g_arrow_pos = pos;
    if (pos < 0) {
        if (g_arrow_tick) gtk_widget_remove_tick_callback(arrow, g_arrow_tick);
        g_arrow_tick = 0;
        gtk_widget_set_visible(arrow, FALSE);
        return;
    }
    if (g_arrow_tick) return;
    double x;
    if (!arrow_gap_x(app, pos, &x)) return;
    app->tab_drop_arrow_x = x;

    g_arrow_last_us = g_arrow_shown_us = g_get_monotonic_time();
    gtk_widget_set_opacity(arrow, 0.0);
    gtk_widget_set_visible(arrow, TRUE);
    gtk_widget_queue_allocate(gtk_widget_get_parent(arrow));
    g_arrow_tick = gtk_widget_add_tick_callback(arrow, arrow_tick, app, NULL);
}

static GdkContentProvider *on_tab_drag_prepare(GtkDragSource *src, double x, double y, gpointer user_data) {
    (void)src;
    g_drag_hot_x = x;
    g_drag_hot_y = y;
    return gdk_content_provider_new_typed(G_TYPE_INT, ((Tab *)user_data)->doc_id);
}

static GtkWidget *build_drag_icon(Tab *tab) {

    GtkWidget *surface = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_size_request(surface, TAB_DRAG_SURFACE_W, TAB_DRAG_SURFACE_H);
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(root, "tab-drag-icon");
    gtk_widget_set_halign(root, GTK_ALIGN_START);
    gtk_widget_set_valign(root, GTK_ALIGN_START);

    gtk_widget_set_overflow(root, GTK_OVERFLOW_HIDDEN);
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_add_css_class(row, "tab-drag-row");

    GtkWidget *label = tab_title_new(gtk_label_get_text(GTK_LABEL(tab->ui.title)), NULL);
    tab_title_set_dirty(label, tab_title_get_dirty(gtk_widget_get_parent(tab->ui.title)));
    gtk_box_append(GTK_BOX(row), label);
    gtk_box_append(GTK_BOX(row), icon_asset_image_sized("ui-close", 12));
    g_drag_icon_body = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(g_drag_icon_body, "tab-drag-body");
    gtk_widget_set_visible(g_drag_icon_body, FALSE);
    GtkWidget *hint = gtk_label_new(_("Release to move to a new window."));
    gtk_label_set_wrap(GTK_LABEL(hint), TRUE);
    gtk_label_set_justify(GTK_LABEL(hint), GTK_JUSTIFY_CENTER);
    gtk_label_set_max_width_chars(GTK_LABEL(hint), 22);
    gtk_widget_set_vexpand(hint, TRUE);
    gtk_widget_set_valign(hint, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(g_drag_icon_body), hint);
    gtk_box_append(GTK_BOX(root), row);
    gtk_box_append(GTK_BOX(root), g_drag_icon_body);
    gtk_box_append(GTK_BOX(surface), root);
    g_drag_icon = root;
    return surface;
}

static void set_tearing(App *app, gboolean on) {
    if (on == g_tearing) return;
    g_tearing = on;
    if (g_drag_icon) {
        if (on) gtk_widget_add_css_class(g_drag_icon, "tear");
        else gtk_widget_remove_css_class(g_drag_icon, "tear");
        gtk_widget_set_visible(g_drag_icon_body, on);
    }
    if (on) arrow_set_pos(app, -1);
    LOG_UI("tab drag: %s", on ? "release will open a new window" : "back near the tab strip");
}

static void on_tab_drag_begin(GtkDragSource *src, GdkDrag *drag, gpointer user_data) {
    (void)src;
    Tab *tab = (Tab *)user_data;
    g_drag_tab = tab;
    g_tearing = g_pointer_outside = g_escaped = FALSE;

    gtk_drag_icon_set_child(GTK_DRAG_ICON(gtk_drag_icon_get_for_drag(drag)), build_drag_icon(tab));
    gdk_drag_set_hotspot(drag, (int)g_drag_hot_x, (int)g_drag_hot_y);
    tab_slot_animate_to(tab->ui.slot, 0.0);
}

static gboolean on_tab_drag_cancel(GtkDragSource *src, GdkDrag *drag, GdkDragCancelReason reason, gpointer user_data) {
    (void)src; (void)drag;
    Tab *tab = (Tab *)user_data;
    LOG_UI("tab drag cancelled: reason=%d outside=%d escaped=%d", (int)reason, g_pointer_outside, g_escaped);
    if (g_drag_tab != tab || !g_pointer_outside || g_escaped || reason == GDK_DRAG_CANCEL_USER_CANCELLED)
        return FALSE;
    arrow_set_pos(tab->app, -1);
    move_tab_to_new_window(tab->app, tab);
    return TRUE;
}

static void on_tab_drag_end(GtkDragSource *src, GdkDrag *drag, gboolean delete_data, gpointer user_data) {
    (void)src; (void)drag; (void)delete_data;
    Tab *tab = (Tab *)user_data;
    g_drag_icon = g_drag_icon_body = NULL;
    g_tearing = g_pointer_outside = g_escaped = FALSE;
    if (g_drag_tab != tab) return;
    g_drag_tab = NULL;
    arrow_set_pos(tab->app, -1);
    tab_slot_animate_to(tab->ui.slot, 1.0);
}

static gboolean near_tab_strip(App *app, double wx, double wy) {
    graphene_rect_t r;
    if (!gtk_widget_compute_bounds(gtk_widget_get_parent(app->tab_drop_arrow), app->window, &r)) return TRUE;
    graphene_rect_inset(&r, -TAB_TEAR_DISTANCE_PX, -TAB_TEAR_DISTANCE_PX);
    graphene_point_t p = GRAPHENE_POINT_INIT((float)wx, (float)wy);
    return graphene_rect_contains_point(&r, &p);
}

static int insert_pos_at_window(App *app, double wx, double wy) {
    graphene_point_t in = GRAPHENE_POINT_INIT((float)wx, (float)wy), out;
    if (!gtk_widget_compute_point(app->window, app->tab_bar, &in, &out)) return -1;
    return insert_pos_at(app, out.x);
}

static GdkDragAction on_win_drop_motion(GtkDropTarget *target, double x, double y, gpointer user_data) {
    (void)target;
    App *app = (App *)user_data;
    if (!g_drag_tab) return (GdkDragAction)0;
    g_pointer_outside = FALSE;
    gboolean near = near_tab_strip(app, x, y);
    set_tearing(app, !near);
    if (near) arrow_set_pos(app, insert_pos_at_window(app, x, y));
    return GDK_ACTION_MOVE;
}

static void on_win_drop_leave(GtkDropTarget *target, gpointer user_data) {
    (void)target;
    App *app = (App *)user_data;
    if (!g_drag_tab) return;
    g_pointer_outside = TRUE;
    set_tearing(app, TRUE);
}

static gboolean on_win_drop(GtkDropTarget *target, const GValue *value, double x, double y, gpointer user_data) {
    (void)target;
    App *app = (App *)user_data;
    arrow_set_pos(app, -1);
    if (!g_drag_tab || !G_VALUE_HOLDS_INT(value)) return FALSE;
    Tab *dragged = app->tabByDocId(g_value_get_int(value));
    if (!dragged || dragged != g_drag_tab) return FALSE;
    if (!near_tab_strip(app, x, y)) {

        move_tab_to_new_window(app, dragged);
        return TRUE;
    }
    int from = app->tabIndex(dragged), to = insert_pos_at_window(app, x, y);
    if (from < 0 || to < 0) return FALSE;
    move_tab(app, from, to);
    return TRUE;
}

static gboolean on_win_key_pressed(GtkEventControllerKey *ctrl, guint keyval, guint keycode, GdkModifierType state, gpointer user_data) {
    (void)ctrl; (void)keycode; (void)state; (void)user_data;
    if (g_drag_tab && keyval == GDK_KEY_Escape) g_escaped = TRUE;
    return FALSE;
}

static void tab_chip_enable_reorder(Tab *tab, GtkGesture *click) {
    GtkDragSource *src = gtk_drag_source_new();
    gtk_drag_source_set_actions(src, GDK_ACTION_MOVE);
    g_signal_connect(src, "prepare", G_CALLBACK(on_tab_drag_prepare), tab);
    g_signal_connect(src, "drag-begin", G_CALLBACK(on_tab_drag_begin), tab);
    g_signal_connect(src, "drag-cancel", G_CALLBACK(on_tab_drag_cancel), tab);
    g_signal_connect(src, "drag-end", G_CALLBACK(on_tab_drag_end), tab);
    gtk_widget_add_controller(tab->ui.widget, GTK_EVENT_CONTROLLER(src));

    gtk_gesture_group(click, GTK_GESTURE(src));
}

void tab_strip_enable_reorder(App *app) {
    GtkDropTarget *dst = gtk_drop_target_new(G_TYPE_INT, GDK_ACTION_MOVE);
    g_signal_connect(dst, "motion", G_CALLBACK(on_win_drop_motion), app);
    g_signal_connect(dst, "leave", G_CALLBACK(on_win_drop_leave), app);
    g_signal_connect(dst, "drop", G_CALLBACK(on_win_drop), app);
    gtk_widget_add_controller(app->window, GTK_EVENT_CONTROLLER(dst));

    GtkEventController *keys = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(keys, GTK_PHASE_CAPTURE);
    g_signal_connect(keys, "key-pressed", G_CALLBACK(on_win_key_pressed), NULL);
    gtk_widget_add_controller(app->window, keys);
}

#define PAN_EASE_TAU 0.08
static gboolean on_pan_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer user_data) {
    (void)widget;
    Tab *tab = (Tab *)user_data;
    gint64 now = gdk_frame_clock_get_frame_time(clock);
    double dt = (tab->pan.last_tick_us > 0) ? (now - tab->pan.last_tick_us) / 1e6 : 1.0 / 60.0;
    tab->pan.last_tick_us = now;
    if (dt <= 0 || dt > 0.5) dt = 1.0 / 60.0;

    double alpha = 1.0 - exp(-dt / PAN_EASE_TAU);
    tab->pan.current_h += (tab->pan.target_h - tab->pan.current_h) * alpha;
    tab->pan.current_v += (tab->pan.target_v - tab->pan.current_v) * alpha;

    GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));
    gtk_adjustment_set_value(hadj, tab->pan.current_h);
    gtk_adjustment_set_value(vadj, tab->pan.current_v);

    gboolean converged = fabs(tab->pan.target_h - tab->pan.current_h) < 0.5 &&
                         fabs(tab->pan.target_v - tab->pan.current_v) < 0.5;
    if (!tab->pan.active && converged) {
        tab->pan.tick_id = 0;
        return G_SOURCE_REMOVE;
    }
    return G_SOURCE_CONTINUE;
}

void on_pan_begin(GtkGestureDrag *gesture, double x, double y, gpointer user_data) {
    (void)gesture; (void)x; (void)y;
    Tab *tab = (Tab *)user_data;
    if (tab->annots.text_annot_editor) tab->closeTextAnnotEditor(TRUE);
    if (tab->forms.editor) tab->closeFieldEditor(TRUE);
    GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));
    tab->pan.start_h = gtk_adjustment_get_value(hadj);
    tab->pan.start_v = gtk_adjustment_get_value(vadj);
    tab->pan.current_h = tab->pan.start_h;
    tab->pan.current_v = tab->pan.start_v;
    tab->pan.target_h = tab->pan.start_h;
    tab->pan.target_v = tab->pan.start_v;
    tab->pan.active = TRUE;

    GdkCursor *move_cursor = gdk_cursor_new_from_name("move", NULL);
    GdkCursor *grab_cursor = gdk_cursor_new_from_name("grabbing", move_cursor);
    gtk_widget_set_cursor(tab->ui.scrolled, grab_cursor);
    gtk_widget_set_cursor(tab->ui.drawing_area, grab_cursor);
    g_clear_object(&grab_cursor);
    g_clear_object(&move_cursor);

    tab->last_cursor_name = "";
    if (!tab->pan.tick_id) {
        tab->pan.last_tick_us = 0;
        tab->pan.tick_id = gtk_widget_add_tick_callback(tab->ui.scrolled, on_pan_tick, tab, NULL);
    }
    LOG_UI("user interaction: pan begin, doc=%d", tab->doc_id);
}

void on_pan_update(GtkGestureDrag *gesture, double offset_x, double offset_y, gpointer user_data) {
    (void)gesture;
    Tab *tab = (Tab *)user_data;

    tab->pan.target_h = tab->pan.start_h - offset_x;
    tab->pan.target_v = tab->pan.start_v - offset_y;
}

void on_pan_end(GtkGestureDrag *gesture, double offset_x, double offset_y, gpointer user_data) {
    (void)gesture; (void)offset_x; (void)offset_y;
    Tab *tab = (Tab *)user_data;
    tab->pan.active = FALSE;
    gtk_widget_set_cursor_from_name(tab->ui.scrolled, NULL);
    gtk_widget_set_cursor_from_name(tab->ui.drawing_area, NULL);

    tab->last_cursor_name = "";
    LOG_UI("user interaction: pan end, doc=%d", tab->doc_id);
}

void Tab::smoothScrollTo(double target_v) {
    GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    if (!pan.tick_id) {

        pan.current_h = pan.target_h = gtk_adjustment_get_value(hadj);
        pan.current_v = gtk_adjustment_get_value(vadj);
        pan.last_tick_us = 0;
        pan.tick_id = gtk_widget_add_tick_callback(ui.scrolled, on_pan_tick, this, NULL);
    }
    pan.target_v = target_v;
}

#define CTRL_ZOOM_RATE 0.08
#define CTRL_ZOOM_SETTLE_MS 150
static gboolean on_ctrl_zoom_settle(gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    tab->ctrl_zoom_settle_id = 0;
    if (tab->doc_loaded && tab->zoom_render_dirty) tab->setZoom(tab->zoom);
    return G_SOURCE_REMOVE;
}
gboolean on_ctrl_scroll(GtkEventControllerScroll *controller, double dx, double dy, gpointer user_data) {
    (void)dx;
    Tab *tab = (Tab *)user_data;
    GdkModifierType state = gtk_event_controller_get_current_event_state(GTK_EVENT_CONTROLLER(controller));
    if (!(state & GDK_CONTROL_MASK)) {

        if (tab->hover_3d_annot && !gl3d_panel_draws_model(tab->hover_3d_annot->gl3d_panel)) {
            tab->hover_3d_annot->user_zoom_log -= (float)dy * ORBIT_3D_ZOOM_STEP;
            gtk_widget_queue_draw(tab->ui.drawing_area);
            return TRUE;
        }
        return FALSE;
    }
    if (!tab->doc_loaded) return TRUE;
    float target = tab->clampZoom((float)(tab->zoom * exp(-dy * CTRL_ZOOM_RATE)));
    if (target == tab->zoom) return TRUE;

    double cx = tab->cover.pointer_in ? tab->cover.x : gtk_widget_get_width(tab->ui.scrolled) / 2.0;
    double cy = tab->cover.pointer_in ? tab->cover.y : gtk_widget_get_height(tab->ui.scrolled) / 2.0;
    ZoomAnchor anchor = tab->zoomAnchorAt(cx, cy);

    tab->layout.auto_fit_width = FALSE;
    tab->zoom = target;
    tab->zoom_render_dirty = TRUE;
    tab->relayout();
    tab->applyZoomAnchor(anchor, cx, cy);
    update_status(tab->app);
    gtk_widget_queue_draw(tab->ui.drawing_area);

    if (tab->ctrl_zoom_settle_id) g_source_remove(tab->ctrl_zoom_settle_id);
    tab->ctrl_zoom_settle_id = g_timeout_add(CTRL_ZOOM_SETTLE_MS, on_ctrl_zoom_settle, tab);
    return TRUE;
}

void on_pinch_begin(GtkGesture *gesture, GdkEventSequence *sequence, gpointer user_data) {
    (void)sequence;
    Tab *tab = (Tab *)user_data;
    if (!tab->doc_loaded) return;
    if (tab->annots.text_annot_editor) tab->closeTextAnnotEditor(TRUE);
    if (tab->forms.editor) tab->closeFieldEditor(TRUE);
    tab->pinch.start_zoom = tab->zoom;

    double cx = 0, cy = 0;
    if (!gtk_gesture_get_bounding_box_center(gesture, &cx, &cy)) {
        cx = gtk_widget_get_width(tab->ui.scrolled) / 2.0;
        cy = gtk_widget_get_height(tab->ui.scrolled) / 2.0;
    }
    tab->pinch.center_x = cx;
    tab->pinch.center_y = cy;

    tab->pinch.anchor = tab->zoomAnchorAt(cx, cy);

    LOG_UI("user interaction: pinch-zoom begin, doc=%d zoom=%.3f center=(%.1f,%.1f)",
           tab->doc_id, tab->zoom, cx, cy);
}

void on_pinch_scale_changed(GtkGestureZoom *gesture, double scale, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    if (!tab->doc_loaded || tab->pinch.start_zoom <= 0) return;

    float target = tab->clampZoom((float)(tab->pinch.start_zoom * scale));
    if (target == tab->zoom) return;

    tab->layout.auto_fit_width = FALSE;
    tab->zoom = target;
    tab->zoom_render_dirty = TRUE;

    tab->relayout();

    double cur_cx = tab->pinch.center_x;
    double cur_cy = tab->pinch.center_y;
    gtk_gesture_get_bounding_box_center(GTK_GESTURE(gesture), &cur_cx, &cur_cy);
    tab->applyZoomAnchor(tab->pinch.anchor, cur_cx, cur_cy);

    update_status(tab->app);
    gtk_widget_queue_draw(tab->ui.drawing_area);
}

void on_pinch_end(GtkGesture *gesture, GdkEventSequence *sequence, gpointer user_data) {
    (void)gesture; (void)sequence;
    Tab *tab = (Tab *)user_data;
    if (!tab->doc_loaded) return;
    if (tab->zoom_render_dirty) {
        tab->setZoom(tab->zoom);
    }
    LOG_UI("user interaction: pinch-zoom end, doc=%d final_zoom=%.3f", tab->doc_id, tab->zoom);
}

static void on_scrolled_pointer_enter(GtkEventControllerMotion *ctrl, double x, double y, gpointer user_data) {
    (void)ctrl; (void)x; (void)y;
    Tab *tab = (Tab *)user_data;
    if (!tab->doc_loaded) return;
    tab->ensureVisiblePagesRendered();
    gtk_widget_queue_draw(tab->ui.drawing_area);
}

static void undercover_track(Tab *tab, gboolean in, double x, double y) {
    tab->cover.pointer_in = in;
    tab->cover.x = x;
    tab->cover.y = y;
    if (tab->cover.active) undercover_refresh(tab);
}

static void on_scrolled_pointer_motion(GtkEventControllerMotion *, double x, double y, gpointer user_data) {
    undercover_track((Tab *)user_data, TRUE, x, y);
}

static void on_scrolled_pointer_leave(GtkEventControllerMotion *, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    undercover_track(tab, FALSE, tab->cover.x, tab->cover.y);
}

static void show_loading_indicator(App *app, int doc_id) {
    app->loading_doc_id = doc_id;
    if (app->open_batch_total > 1) {
        int current_idx = app->open_batch_completed + 1;
        if (current_idx > app->open_batch_total) current_idx = app->open_batch_total;
        char label[64];
        snprintf(label, sizeof(label), _("Opening PDF %d of %d - Loading 0%%"), current_idx, app->open_batch_total);
        gtk_label_set_text(GTK_LABEL(app->loading_label), label);
    } else {
        gtk_label_set_text(GTK_LABEL(app->loading_label), _("Loading 0%"));
    }
    gtk_widget_set_visible(app->loading_label, TRUE);
}

static Tab *open_in_new_tab(App *app, const char *path, const char *dest_uri, const CliOptions *view);

Tab *pdfviewer_open_in_new_tab(App *app, const char *path) {
    return open_in_new_tab(app, path, NULL, NULL);
}

Tab *pdfviewer_open_in_new_tab_at(App *app, const char *path, const char *dest_uri) {
    return open_in_new_tab(app, path, dest_uri, NULL);
}

Tab *pdfviewer_open_in_new_tab_cli(App *app, const char *path, const CliOptions *opts) {
    return open_in_new_tab(app, path, opts ? opts->dest : NULL, opts);
}

static Tab *open_in_new_tab(App *app, const char *path, const char *dest_uri, const CliOptions *view) {
    Tab *prev_tab = app->activeTab();
    Tab *tab = new Tab(app, path);

    tab->cover.active = app->undercover_default || (view && view->undercover) ||
                        (prev_tab && prev_tab->cover.active);
    if (cli_options_has_document_effect(view)) tab->cli_view = cli_options_dup(view);
    tab->pending_dest_uri = (dest_uri && *dest_uri) ? g_strdup(dest_uri) : NULL;

    tab->ui.drawing_area = tall_area_new(on_draw, tab);

    g_signal_connect_swapped(tab->ui.drawing_area, "notify::scale-factor", G_CALLBACK(tab_arm_redraw_settle), tab);

    tab->ui.canvas_fixed = gtk_fixed_new();
    gtk_fixed_put(GTK_FIXED(tab->ui.canvas_fixed), tab->ui.drawing_area, 0, 0);

    tab->ui.scrolled = gtk_scrolled_window_new();

    g_object_add_weak_pointer(G_OBJECT(tab->ui.scrolled), (gpointer *)&tab->ui.scrolled);
    tall_area_follow(tab->ui.drawing_area, GTK_SCROLLED_WINDOW(tab->ui.scrolled));

    GtkWidget *canvas_viewport = gtk_viewport_new(NULL, NULL);
    gtk_viewport_set_scroll_to_focus(GTK_VIEWPORT(canvas_viewport), FALSE);

    tab->cover.bin = undercover_bin_new(tab, tab->ui.canvas_fixed);
    g_object_add_weak_pointer(G_OBJECT(tab->cover.bin), (gpointer *)&tab->cover.bin);

    gtk_widget_set_halign(tab->cover.bin, GTK_ALIGN_CENTER);
    gtk_viewport_set_child(GTK_VIEWPORT(canvas_viewport), tab->cover.bin);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(tab->ui.scrolled), canvas_viewport);
    gtk_widget_set_vexpand(tab->ui.scrolled, TRUE);
    gtk_widget_set_hexpand(tab->ui.scrolled, TRUE);

    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));
    g_signal_connect(vadj, "value-changed", G_CALLBACK(on_scroll_changed), tab);

    g_signal_connect(vadj, "notify::page-size", G_CALLBACK(on_viewport_height_changed), tab);

    GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));
    g_signal_connect(hadj, "notify::page-size", G_CALLBACK(on_viewport_width_changed), tab);

    tab->ui.marks_area = gtk_drawing_area_new();
    gtk_widget_set_size_request(tab->ui.marks_area, 14, -1);
    gtk_widget_set_halign(tab->ui.marks_area, GTK_ALIGN_END);
    gtk_widget_set_vexpand(tab->ui.marks_area, TRUE);
    gtk_widget_set_can_target(tab->ui.marks_area, FALSE);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(tab->ui.marks_area), on_draw_marks, tab, NULL);

    GtkEventController *scroll_ctrl = gtk_event_controller_scroll_new(GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
    gtk_event_controller_set_propagation_phase(scroll_ctrl, GTK_PHASE_CAPTURE);
    g_signal_connect(scroll_ctrl, "scroll", G_CALLBACK(on_ctrl_scroll), tab);
    gtk_widget_add_controller(tab->ui.scrolled, scroll_ctrl);

    GtkEventController *scrolled_enter_ctrl = gtk_event_controller_motion_new();
    g_signal_connect(scrolled_enter_ctrl, "enter", G_CALLBACK(on_scrolled_pointer_enter), tab);
    g_signal_connect(scrolled_enter_ctrl, "enter", G_CALLBACK(on_scrolled_pointer_motion), tab);
    g_signal_connect(scrolled_enter_ctrl, "motion", G_CALLBACK(on_scrolled_pointer_motion), tab);
    g_signal_connect(scrolled_enter_ctrl, "leave", G_CALLBACK(on_scrolled_pointer_leave), tab);
    gtk_widget_add_controller(tab->ui.scrolled, scrolled_enter_ctrl);

    GtkGesture *pinch = gtk_gesture_zoom_new();
    gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(pinch), GTK_PHASE_CAPTURE);
    g_signal_connect(pinch, "begin", G_CALLBACK(on_pinch_begin), tab);
    g_signal_connect(pinch, "scale-changed", G_CALLBACK(on_pinch_scale_changed), tab);
    g_signal_connect(pinch, "end", G_CALLBACK(on_pinch_end), tab);
    g_signal_connect(pinch, "cancel", G_CALLBACK(on_pinch_end), tab);
    gtk_widget_add_controller(tab->ui.scrolled, GTK_EVENT_CONTROLLER(pinch));

    GtkGesture *pan = gtk_gesture_drag_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(pan), GDK_BUTTON_MIDDLE);
    g_signal_connect(pan, "drag-begin", G_CALLBACK(on_pan_begin), tab);
    g_signal_connect(pan, "drag-update", G_CALLBACK(on_pan_update), tab);
    g_signal_connect(pan, "drag-end", G_CALLBACK(on_pan_end), tab);
    gtk_widget_add_controller(tab->ui.scrolled, GTK_EVENT_CONTROLLER(pan));

    GtkGesture *select = gtk_gesture_drag_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(select), GDK_BUTTON_PRIMARY);
    g_signal_connect(select, "drag-begin", G_CALLBACK(on_select_begin), tab);
    g_signal_connect(select, "drag-update", G_CALLBACK(on_select_update), tab);
    g_signal_connect(select, "drag-end", G_CALLBACK(on_select_end), tab);
    gtk_widget_add_controller(tab->ui.drawing_area, GTK_EVENT_CONTROLLER(select));

    GtkGesture *left_click = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(left_click), GDK_BUTTON_PRIMARY);
    g_signal_connect(left_click, "pressed", G_CALLBACK(on_canvas_double_click), tab);
    gtk_widget_add_controller(tab->ui.drawing_area, GTK_EVENT_CONTROLLER(left_click));

    GtkGesture *right_click = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(right_click), GDK_BUTTON_SECONDARY);
    g_signal_connect(right_click, "pressed", G_CALLBACK(on_right_click), tab);
    gtk_widget_add_controller(tab->ui.drawing_area, GTK_EVENT_CONTROLLER(right_click));

    GtkEventController *motion = gtk_event_controller_motion_new();
    g_signal_connect(motion, "motion", G_CALLBACK(on_pointer_motion), tab);
    gtk_widget_add_controller(tab->ui.drawing_area, motion);

    char *base = g_path_get_basename(path);
    tab->ui.widget = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_add_css_class(tab->ui.widget, "tab-chip");

    GtkWidget *title_widget = tab_title_new(base, &tab->ui.title);

    gtk_widget_set_tooltip_text(tab->ui.widget, base);

    GtkWidget *close_btn = icon_asset_close_button(NULL);
    g_signal_connect(close_btn, "clicked", G_CALLBACK(on_tab_close_clicked), tab);

    gtk_box_append(GTK_BOX(tab->ui.widget), title_widget);
    gtk_box_append(GTK_BOX(tab->ui.widget), close_btn);

    GtkGesture *tab_click = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(tab_click), GDK_BUTTON_PRIMARY);
    g_signal_connect(tab_click, "pressed", G_CALLBACK(on_tab_clicked), tab);
    gtk_widget_add_controller(tab->ui.widget, GTK_EVENT_CONTROLLER(tab_click));

    GtkGesture *tab_middle = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(tab_middle), GDK_BUTTON_MIDDLE);
    g_signal_connect(tab_middle, "pressed", G_CALLBACK(on_tab_middle_click), tab);
    gtk_widget_add_controller(tab->ui.widget, GTK_EVENT_CONTROLLER(tab_middle));

    GtkGesture *tab_right_click = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(tab_right_click), GDK_BUTTON_SECONDARY);
    g_signal_connect(tab_right_click, "pressed", G_CALLBACK(on_tab_right_click), tab);
    gtk_widget_add_controller(tab->ui.widget, GTK_EVENT_CONTROLLER(tab_right_click));

    tab->ui.slot = tab_slot_new(tab->ui.widget, TAB_CHIP_GAP);
    tab_chip_enable_reorder(tab, tab_click);

    Tab *last = app->tabs->len > 0 ? (Tab *)g_ptr_array_index(app->tabs, app->tabs->len - 1) : NULL;
    gtk_box_insert_child_after(GTK_BOX(app->tab_bar), tab->ui.slot,
                               last ? last->ui.slot : NULL);
    g_free(base);

    GtkWidget *content_overlay = gtk_overlay_new();
    tab->ui.bg_area = canvas_bg_area_new(app, tab->ui.scrolled);
    gtk_overlay_set_child(GTK_OVERLAY(content_overlay), tab->ui.bg_area);
    gtk_overlay_add_overlay(GTK_OVERLAY(content_overlay), tab->ui.scrolled);
    gtk_overlay_add_overlay(GTK_OVERLAY(content_overlay), tab->ui.marks_area);

    tab->cover.hint = gtk_label_new(
        _("Undercover: press Space to switch between circle and band, Ctrl+Shift+N to turn it off"));
    gtk_widget_add_css_class(tab->cover.hint, "osd");
    gtk_widget_add_css_class(tab->cover.hint, "gl3d-zoom-osd");
    gtk_widget_set_halign(tab->cover.hint, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(tab->cover.hint, GTK_ALIGN_END);
    gtk_widget_set_margin_bottom(tab->cover.hint, 24);
    gtk_widget_set_can_target(tab->cover.hint, FALSE);
    gtk_widget_set_visible(tab->cover.hint, FALSE);
    gtk_overlay_add_overlay(GTK_OVERLAY(content_overlay), tab->cover.hint);
    if (tab->cover.active) protect_bar_show_undercover_hint(tab);

    tab->protected_banner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_start(tab->protected_banner, 8);
    gtk_widget_set_margin_end(tab->protected_banner, 8);
    gtk_widget_set_margin_top(tab->protected_banner, 8);
    gtk_widget_set_margin_bottom(tab->protected_banner, 8);
    gtk_widget_add_css_class(tab->protected_banner, "protected-mode-banner");
    GtkWidget *protected_icon = gtk_image_new_from_icon_name("channel-secure-symbolic");
    GtkWidget *protected_label = gtk_label_new(
        _("This PDF was opened in Protected Mode: links and external components (e.g. 3D models) are disabled."));
    gtk_label_set_wrap(GTK_LABEL(protected_label), TRUE);
    gtk_widget_set_hexpand(protected_label, TRUE);
    gtk_label_set_xalign(GTK_LABEL(protected_label), 0.0f);
    GtkWidget *protected_disable_btn = gtk_button_new_with_label(_("Disable for this PDF"));
    g_signal_connect(protected_disable_btn, "clicked", G_CALLBACK(on_protected_mode_disable_clicked), tab);
    gtk_box_append(GTK_BOX(tab->protected_banner), protected_icon);
    gtk_box_append(GTK_BOX(tab->protected_banner), protected_label);
    gtk_box_append(GTK_BOX(tab->protected_banner), protected_disable_btn);
    gtk_widget_set_visible(tab->protected_banner, tab->protected_mode);

    tab->js3d_banner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_start(tab->js3d_banner, 8);
    gtk_widget_set_margin_end(tab->js3d_banner, 8);
    gtk_widget_set_margin_top(tab->js3d_banner, 8);
    gtk_widget_set_margin_bottom(tab->js3d_banner, 8);
    gtk_widget_add_css_class(tab->js3d_banner, "protected-mode-banner");
    GtkWidget *js3d_icon = gtk_image_new_from_icon_name("dialog-information-symbolic");
    GtkWidget *js3d_label = gtk_label_new(
        _("This 3D PDF uses JavaScript, which Montecristo does not run: buttons, configurators and animations "
          "written in the file may not work, and some parts of the model may not be shown as the file intends."));
    gtk_label_set_wrap(GTK_LABEL(js3d_label), TRUE);
    gtk_widget_set_hexpand(js3d_label, TRUE);
    gtk_label_set_xalign(GTK_LABEL(js3d_label), 0.0f);
    GtkWidget *js3d_close = gtk_button_new_from_icon_name("window-close-symbolic");
    gtk_widget_set_tooltip_text(js3d_close, _("Close"));
    gtk_widget_add_css_class(js3d_close, "flat");
    g_signal_connect(js3d_close, "clicked", G_CALLBACK(on_js3d_banner_close_clicked), tab->js3d_banner);
    gtk_box_append(GTK_BOX(tab->js3d_banner), js3d_icon);
    gtk_box_append(GTK_BOX(tab->js3d_banner), js3d_label);
    gtk_box_append(GTK_BOX(tab->js3d_banner), js3d_close);
    gtk_widget_set_visible(tab->js3d_banner, FALSE);

    GtkWidget *page_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_append(GTK_BOX(page_box), tab->protected_banner);
    gtk_box_append(GTK_BOX(page_box), tab->js3d_banner);
    gtk_box_append(GTK_BOX(page_box), content_overlay);
    gtk_widget_set_vexpand(content_overlay, TRUE);

    gtk_notebook_append_page(GTK_NOTEBOOK(app->notebook), page_box, NULL);
    g_ptr_array_add(app->tabs, tab);
    int new_idx = (int)app->tabs->len - 1;
    int shown_idx = new_idx;
    if (app->open_keep_current) {

        int cur = gtk_notebook_get_current_page(GTK_NOTEBOOK(app->notebook));
        if (cur >= 0) shown_idx = cur;
    }
    if (shown_idx == new_idx) gtk_notebook_set_current_page(GTK_NOTEBOOK(app->notebook), new_idx);
    sync_wave_background(app);
    sync_tab_buttons(app, shown_idx);
    sync_window_title(app);

    LOG_UI("open_in_new_tab: doc=%d %s", tab->doc_id, path);
    tab_watch_start(app, tab);
    render_watchdog_start(app);
    app->hideError();
    Job *job = g_new0(Job, 1);
    job->type = JOB_OPEN;
    job->doc_id = tab->doc_id;
    job->path = g_strdup(path);
    job->open_dest_uri = g_strdup(tab->pending_dest_uri);
    show_loading_indicator(app, tab->doc_id);
    app->pushJob(job);
    return tab;
}

static gboolean close_empty_window_idle(gpointer user_data) {
    App *app = (App *)user_data;
    if (!app->ui_torn_down && app->window && app->tabs->len == 0) {
        LOG_UI("last tab closed in a detached-tab window: closing the window");
        gtk_window_close(GTK_WINDOW(app->window));
    }
    return G_SOURCE_REMOVE;
}

static void close_tab_now(App *app, Tab *tab) {
    int idx = -1;
    for (guint i = 0; i < app->tabs->len; i++) {
        if (g_ptr_array_index(app->tabs, i) == tab) { idx = (int)i; break; }
    }
    if (idx < 0) return;

    Job *job = g_new0(Job, 1);
    job->type = JOB_CLOSE;
    job->doc_id = tab->doc_id;
    app->pushJob(job);

#ifdef PDFVIEWER_WITH_SESSION

    doc_state_store_tab(tab);
    doc_state_flush();
#endif

    tab->closeFieldEditor(FALSE);
    tab->closeTextAnnotEditor(FALSE);
    tab->freePages();

    if (tab->pan.tick_id) {
        gtk_widget_remove_tick_callback(tab->ui.scrolled, tab->pan.tick_id);
        tab->pan.tick_id = 0;
    }
    g_ptr_array_remove_index(app->tabs, idx);

    if (g_drag_tab == tab) {
        g_drag_tab = NULL;
        arrow_set_pos(app, -1);
    }

    gtk_box_remove(GTK_BOX(app->tab_bar), tab->ui.slot);
    gtk_notebook_remove_page(GTK_NOTEBOOK(app->notebook), idx);
    delete tab;
    sync_wave_background(app);
    int cur_page = (app->notebook && GTK_IS_NOTEBOOK(app->notebook))
                       ? gtk_notebook_get_current_page(GTK_NOTEBOOK(app->notebook))
                       : -1;
    sync_tab_buttons(app, cur_page);
    update_status(app);

    sync_settings_ui(app);
    if (cur_page < 0) {

        toolbar_bars_sync(app);
        ui_toc_sync(app);
        if (app->close_when_empty) g_idle_add(close_empty_window_idle, app);
    }
}

struct CloseTabRequest {
    App *app;
    int doc_id;
};

static void on_close_confirmed(GObject *source, GAsyncResult *res, gpointer user_data) {
    CloseTabRequest *req = (CloseTabRequest *)user_data;
    GtkAlertDialog *dialog = GTK_ALERT_DIALOG(source);
    int choice = gtk_alert_dialog_choose_finish(dialog, res, NULL);
    Tab *tab = req->app->tabByDocId(req->doc_id);
    if (tab) {
        if (choice == 2) {
#ifdef PDFVIEWER_WITH_ANNOTATIONS
            if (tab->repair.repaired) {

                LOG_UI("user interaction: save repaired document before closing, doc=%d", req->doc_id);
                document_request_repaired_save(req->app, tab, REPAIRED_CLOSE_TAB);
                delete req;
                return;
            }
#endif
            LOG_UI("user interaction: save annotations before closing, doc=%d", req->doc_id);
            document_save(req->app, tab);
            close_tab_now(req->app, tab);
        } else if (choice == 1) {
            LOG_UI("user interaction: discard annotations and close, doc=%d", req->doc_id);
            close_tab_now(req->app, tab);
        } else {
            LOG_UI("user interaction: cancel close, doc=%d", req->doc_id);
        }
    }
    delete req;
}

gboolean tab_has_unsaved_changes(App *app, Tab *tab) {
    (void)app;

    tab->closeFieldEditor(TRUE);
    tab->closeTextAnnotEditor(TRUE);
    gboolean dirty = tab->annots.dirty || tab->forms.dirty;
#ifdef PDFVIEWER_WITH_ORGANIZE
    dirty = dirty || organize_has_changes(tab);
#endif
    {
        RepairState rs = { tab->repair.repaired, tab->repair.by_user, tab->repair.unsaved, tab->repair.pages_failed };
        dirty = dirty || repair_counts_as_modified(rs, OPEN_FAILURE_CAN_SAVE);
    }
    return dirty;
}

void close_tab_discard(App *app, Tab *tab) {
    close_tab_now(app, tab);
}

void close_tab(App *app, Tab *tab) {
    gboolean dirty = tab_has_unsaved_changes(app, tab);
    if (!dirty) {
        close_tab_now(app, tab);
        return;
    }

    char *base = g_path_get_basename(tab->path);
    char msg[512];
    snprintf(msg, sizeof(msg), _("Save changes to \"%s\"?"), base);
    g_free(base);

    GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", msg);
    if (tab->watermark)
        gtk_alert_dialog_set_detail(dialog, _("Saving writes the watermark permanently into the page content. "
                                              "After that it can no longer be edited or removed."));
    const char *buttons[] = { _("Cancel"), _("Don't save"), _("Save"), NULL };
    gtk_alert_dialog_set_buttons(dialog, buttons);
    gtk_alert_dialog_set_cancel_button(dialog, 0);
    gtk_alert_dialog_set_default_button(dialog, 2);

    CloseTabRequest *req = new CloseTabRequest{ app, tab->doc_id };
    gtk_alert_dialog_choose(dialog, GTK_WINDOW(app->window), NULL, on_close_confirmed, req);
    g_object_unref(dialog);
}

struct QuitWindowRequest {
    App *app;
    gboolean then_quit;
};

static gboolean close_window_idle(gpointer user_data) {
    QuitWindowRequest *req = (QuitWindowRequest *)user_data;
    if (!req->app->ui_torn_down && req->app->window) {
        if (req->then_quit) g_application_quit(g_application_get_default());
        else gtk_window_close(GTK_WINDOW(req->app->window));
    }
    delete req;
    return G_SOURCE_REMOVE;
}

void window_close_later(App *app, gboolean then_quit) {
    g_idle_add(close_window_idle, new QuitWindowRequest{ app, then_quit });
}

static void on_close_window_confirmed(GObject *source, GAsyncResult *res, gpointer user_data) {
    QuitWindowRequest *req = (QuitWindowRequest *)user_data;
    App *app = req->app;
    gboolean then_quit = req->then_quit;
    delete req;
    int choice = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), res, NULL);
    if (app->ui_torn_down || !app->window) return;
    if (choice != 1 && choice != 2) {
        LOG_UI("user interaction: cancel closing the window");
        return;
    }
    if (choice == 2) {
        Tab *repaired = NULL;
        for (guint i = 0; i < app->tabs->len; i++) {
            Tab *t = (Tab *)g_ptr_array_index(app->tabs, i);
            if (!tab_has_unsaved_changes(app, t)) continue;
            if (t->repair.repaired) {
                if (!repaired) repaired = t;
                continue;
            }
            LOG_UI("user interaction: save before closing the window, doc=%d", t->doc_id);
            document_save(app, t);
        }
#ifdef PDFVIEWER_WITH_ANNOTATIONS
        if (repaired) {

            LOG_UI("user interaction: save repaired document before closing the window, doc=%d", repaired->doc_id);
            document_request_repaired_save(app, repaired, then_quit ? REPAIRED_CLOSE_QUIT : REPAIRED_CLOSE_WINDOW);
            return;
        }
#endif
    } else {
        LOG_UI("user interaction: close the window without saving");
    }
    app->close_confirmed = TRUE;

    window_close_later(app, then_quit);
}

gboolean window_confirm_close(App *app, gboolean then_quit) {
    if (app->close_confirmed || !app->tabs) return FALSE;
    GPtrArray *dirty = g_ptr_array_new();
    gboolean watermark = FALSE;
    for (guint i = 0; i < app->tabs->len; i++) {
        Tab *t = (Tab *)g_ptr_array_index(app->tabs, i);
        if (tab_has_unsaved_changes(app, t)) {
            g_ptr_array_add(dirty, t);
            if (t->watermark) watermark = TRUE;
        }
    }
    if (dirty->len == 0) {
        g_ptr_array_free(dirty, TRUE);
        return FALSE;
    }

    GtkAlertDialog *dialog;
    GString *detail = g_string_new(NULL);
    if (dirty->len == 1) {
        Tab *t = (Tab *)g_ptr_array_index(dirty, 0);
        char *base = g_path_get_basename(t->path);
        char msg[512];
        snprintf(msg, sizeof(msg), _("Save changes to \"%s\" before closing?"), base);
        g_free(base);
        dialog = gtk_alert_dialog_new("%s", msg);
    } else {
        char msg[256];
        snprintf(msg, sizeof(msg), _("%u documents have unsaved changes"), dirty->len);
        dialog = gtk_alert_dialog_new("%s", msg);
        for (guint i = 0; i < dirty->len; i++) {
            char *base = g_path_get_basename(((Tab *)g_ptr_array_index(dirty, i))->path);
            g_string_append_printf(detail, "%s%s", i ? "\n" : "", base);
            g_free(base);
        }
    }
    if (watermark) {
        if (detail->len) g_string_append(detail, "\n\n");
        g_string_append(detail, _("Saving writes the watermark permanently into the page content. "
                                  "After that it can no longer be edited or removed."));
    }
    if (detail->len) gtk_alert_dialog_set_detail(dialog, detail->str);
    g_string_free(detail, TRUE);
    const char *buttons[] = { _("Cancel"), _("Don't save"), dirty->len == 1 ? _("Save") : _("Save all"), NULL };
    gtk_alert_dialog_set_buttons(dialog, buttons);
    gtk_alert_dialog_set_cancel_button(dialog, 0);
    gtk_alert_dialog_set_default_button(dialog, 2);
    LOG_UI("close window: %u tabs with unsaved changes, asking", dirty->len);
    g_ptr_array_free(dirty, TRUE);

    QuitWindowRequest *req = new QuitWindowRequest{ app, then_quit };
    gtk_alert_dialog_choose(dialog, GTK_WINDOW(app->window), NULL, on_close_window_confirmed, req);
    g_object_unref(dialog);
    return TRUE;
}

Tab *tab_lifecycle_discard_and_reload(App *app, Tab *tab) {
    char *path = g_strdup(tab->path);
    LOG_UI("user interaction: discard changes and reopen, doc=%d %s", tab->doc_id, path);
    close_tab_now(app, tab);
    Tab *fresh = open_in_new_tab(app, path, NULL, NULL);
    g_free(path);
    return fresh;
}

static void password_prompt_cancel(App *app, int doc_id) {
    Tab *tab = app->tabByDocId(doc_id);
    LOG_UI("user interaction: cancel password prompt, doc=%d", doc_id);
    if (tab) close_tab(app, tab);
}

static void on_password_prompt_cancel_clicked(GtkButton *button, gpointer user_data) {
    GtkWindow *win = GTK_WINDOW(user_data);
    App *app = (App *)g_object_get_data(G_OBJECT(win), "pw-app");
    int doc_id = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(win), "pw-doc-id"));
    password_prompt_cancel(app, doc_id);
    gtk_window_destroy(win);
    (void)button;
}

static gboolean on_password_prompt_close_request(GtkWindow *win, gpointer user_data) {
    App *app = (App *)g_object_get_data(G_OBJECT(win), "pw-app");
    int doc_id = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(win), "pw-doc-id"));
    password_prompt_cancel(app, doc_id);
    (void)user_data;
    return FALSE;
}

static void on_password_prompt_submit(GtkWidget *widget, gpointer user_data) {
    GtkWindow *win = GTK_WINDOW(user_data);
    App *app = (App *)g_object_get_data(G_OBJECT(win), "pw-app");
    int doc_id = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(win), "pw-doc-id"));
    Tab *tab = app->tabByDocId(doc_id);
    if (tab) {
        GtkWidget *entry = GTK_WIDGET(g_object_get_data(G_OBJECT(win), "pw-entry"));
        const char *pwd = gtk_editable_get_text(GTK_EDITABLE(entry));
        LOG_UI("user interaction: submit password, doc=%d", doc_id);
        Job *job = g_new0(Job, 1);
        job->type = JOB_OPEN;
        job->doc_id = doc_id;
        job->path = g_strdup(tab->path);
        job->password = g_strdup(pwd);

        job->open_dest_uri = g_strdup(tab->pending_dest_uri);
        show_loading_indicator(app, doc_id);
        app->pushJob(job);
    }
    gtk_window_destroy(win);
    (void)widget;
}

static GtkWidget *create_titled_modal_window(App *app, const char *path, const char *title_prefix) {
    GtkWidget *win = gtk_window_new();
    char *base_name = path ? g_path_get_basename(path) : NULL;
    char title[256];
    snprintf(title, sizeof(title), "%s - %s", title_prefix, base_name ? base_name : _("document"));
    g_free(base_name);
    gtk_window_set_title(GTK_WINDOW(win), title);
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(app->window));
    gtk_window_set_modal(GTK_WINDOW(win), TRUE);
    gtk_window_set_resizable(GTK_WINDOW(win), FALSE);
    ui_dialog_window_setup(GTK_WINDOW(win), FALSE);
    return win;
}

static GtkWidget *build_password_prompt(App *app, const char *path, gboolean wrong_password,
                                        GtkWidget **cancel_out, GtkWidget **open_out) {
    GtkWidget *win = create_titled_modal_window(app, path, _("Password required"));
    g_object_set_data(G_OBJECT(win), "pw-app", app);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_start(box, 16);
    gtk_widget_set_margin_end(box, 16);
    gtk_widget_set_margin_top(box, 16);
    gtk_widget_set_margin_bottom(box, 16);
    gtk_widget_set_size_request(box, 280, -1);

    GtkWidget *label = gtk_label_new(_("This PDF is password protected."));
    gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
    gtk_box_append(GTK_BOX(box), label);

    if (wrong_password) {
        GtkWidget *err_label = gtk_label_new(_("Incorrect password, try again."));
        gtk_label_set_xalign(GTK_LABEL(err_label), 0.0f);
        gtk_widget_add_css_class(err_label, "error-text");
        gtk_box_append(GTK_BOX(box), err_label);
    }

    GtkWidget *entry = gtk_password_entry_new();
    gtk_password_entry_set_show_peek_icon(GTK_PASSWORD_ENTRY(entry), TRUE);
    gtk_box_append(GTK_BOX(box), entry);
    g_object_set_data(G_OBJECT(win), "pw-entry", entry);

    GtkWidget *btn_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_halign(btn_box, GTK_ALIGN_END);
    GtkWidget *cancel_btn = gtk_button_new_with_label(_("Cancel"));
    GtkWidget *open_btn = gtk_button_new_with_label(_("Open"));
    gtk_widget_add_css_class(open_btn, "suggested-action");
    gtk_box_append(GTK_BOX(btn_box), cancel_btn);
    gtk_box_append(GTK_BOX(btn_box), open_btn);
    gtk_box_append(GTK_BOX(box), btn_box);

    gtk_window_set_child(GTK_WINDOW(win), box);
    *cancel_out = cancel_btn;
    *open_out = open_btn;
    return win;
}

void prompt_for_password(App *app, Tab *tab, gboolean wrong_password) {
    GtkWidget *cancel_btn = NULL, *open_btn = NULL;
    GtkWidget *win = build_password_prompt(app, tab->path, wrong_password, &cancel_btn, &open_btn);
    g_object_set_data(G_OBJECT(win), "pw-doc-id", GINT_TO_POINTER(tab->doc_id));
    GtkWidget *entry = GTK_WIDGET(g_object_get_data(G_OBJECT(win), "pw-entry"));

    g_signal_connect(cancel_btn, "clicked", G_CALLBACK(on_password_prompt_cancel_clicked), win);
    g_signal_connect(open_btn, "clicked", G_CALLBACK(on_password_prompt_submit), win);
    g_signal_connect(entry, "activate", G_CALLBACK(on_password_prompt_submit), win);
    g_signal_connect(win, "close-request", G_CALLBACK(on_password_prompt_close_request), NULL);

    gtk_window_present(GTK_WINDOW(win));
    gtk_widget_grab_focus(entry);
}

static void password_cb_answer(GtkWindow *win, gboolean submitted) {
    if (g_object_get_data(G_OBJECT(win), "pw-answered")) return;
    g_object_set_data(G_OBJECT(win), "pw-answered", GINT_TO_POINTER(1));
    App *app = (App *)g_object_get_data(G_OBJECT(win), "pw-app");
    PasswordPromptDone done = (PasswordPromptDone)g_object_get_data(G_OBJECT(win), "pw-done");
    gpointer data = g_object_get_data(G_OBJECT(win), "pw-done-data");
    char *pwd = NULL;
    if (submitted) {
        GtkWidget *entry = GTK_WIDGET(g_object_get_data(G_OBJECT(win), "pw-entry"));
        pwd = g_strdup(gtk_editable_get_text(GTK_EDITABLE(entry)));
    }
    if (done) done(app, pwd, data);
    g_free(pwd);
}

static void on_password_cb_cancel(GtkWidget *, gpointer win) {
    password_cb_answer(GTK_WINDOW(win), FALSE);
    gtk_window_destroy(GTK_WINDOW(win));
}

static void on_password_cb_submit(GtkWidget *, gpointer win) {
    password_cb_answer(GTK_WINDOW(win), TRUE);
    gtk_window_destroy(GTK_WINDOW(win));
}

static gboolean on_password_cb_close_request(GtkWindow *win, gpointer) {
    password_cb_answer(win, FALSE);
    return FALSE;
}

void prompt_for_password_cb(App *app, const char *path, gboolean wrong_password,
                            PasswordPromptDone done, gpointer user_data) {
    GtkWidget *cancel_btn = NULL, *open_btn = NULL;
    GtkWidget *win = build_password_prompt(app, path, wrong_password, &cancel_btn, &open_btn);
    g_object_set_data(G_OBJECT(win), "pw-done", (gpointer)done);
    g_object_set_data(G_OBJECT(win), "pw-done-data", user_data);
    GtkWidget *entry = GTK_WIDGET(g_object_get_data(G_OBJECT(win), "pw-entry"));

    g_signal_connect(cancel_btn, "clicked", G_CALLBACK(on_password_cb_cancel), win);
    g_signal_connect(open_btn, "clicked", G_CALLBACK(on_password_cb_submit), win);
    g_signal_connect(entry, "activate", G_CALLBACK(on_password_cb_submit), win);
    g_signal_connect(win, "close-request", G_CALLBACK(on_password_cb_close_request), NULL);

    gtk_window_present(GTK_WINDOW(win));
    gtk_widget_grab_focus(entry);
}

void sync_search_ui(App *app) {
    search_engine_sync_ui(app);
}

void sync_settings_ui(App *app) {
    Tab *tab = app->activeTab();
    gboolean loaded = tab && tab->doc_loaded;

    menu_check_item_set_checked(app->continuous_check, tab && tab->layout.continuous_mode);
    menu_check_item_set_checked(app->dual_check, tab && tab->layout.dual_mode);

    gtk_widget_set_sensitive(app->continuous_check, loaded);
    gtk_widget_set_sensitive(app->dual_check, loaded);

    gtk_widget_set_sensitive(app->close_tab_item, loaded);
    gtk_widget_set_sensitive(app->close_all_tabs_item, loaded);
    gtk_widget_set_sensitive(app->print_item, loaded);
    gtk_widget_set_sensitive(app->move_to_window_item, loaded);
    gtk_widget_set_sensitive(app->open_folder_item, loaded);
    gtk_widget_set_sensitive(app->save_as_item, loaded);
    gtk_widget_set_sensitive(app->optimize_item, loaded && tab->format == DOC_FORMAT_PDF);
    gtk_widget_set_sensitive(app->rotate_left_item, loaded);
    gtk_widget_set_sensitive(app->rotate_right_item, loaded);
    gtk_widget_set_sensitive(app->doc_properties_item, loaded);

    gtk_widget_set_sensitive(app->open_source_item, loaded && tab->format == DOC_FORMAT_PDF);

    gtk_widget_set_sensitive(app->nav_prev_btn, loaded);
    gtk_widget_set_sensitive(app->nav_next_btn, loaded);
    gtk_widget_set_sensitive(app->zoom_out_btn, loaded);
    gtk_widget_set_sensitive(app->zoom_in_btn, loaded);
    gtk_widget_set_sensitive(app->fit_width_btn, loaded);
    gtk_widget_set_sensitive(app->fit_page_btn, loaded);
    gtk_widget_set_sensitive(app->toc_toggle_btn, loaded);
    gtk_widget_set_sensitive(app->page_entry, loaded);
    gtk_widget_set_sensitive(app->page_total_label, loaded);
    gtk_widget_set_sensitive(app->zoom_label, loaded);

    gtk_widget_set_sensitive(app->toolbar_box, loaded);

#ifdef PDFVIEWER_WITH_ORGANIZE

    organize_view_sync_chrome(app);
#endif
}

void on_switch_page(GtkNotebook *nb, GtkWidget *page, guint page_num, gpointer user_data) {
    (void)nb; (void)page;
    App *app = (App *)user_data;
    LOG_UI("switch to tab %u", page_num);
    sync_tab_buttons(app, (int)page_num);

    GtkWidget *tab_viewport = gtk_widget_get_parent(app->tab_bar);
    if (GTK_IS_VIEWPORT(tab_viewport) && page_num < app->tabs->len) {
        Tab *active = (Tab *)g_ptr_array_index(app->tabs, page_num);
        if (active && active->ui.widget) gtk_viewport_scroll_to(GTK_VIEWPORT(tab_viewport), active->ui.widget, NULL);
    }
    update_status(app);

    sel_range_sync_status(app);

    toolbar_bars_sync(app);
    sync_settings_ui(app);
    ui_toc_sync(app);

    if (gtk_window_is_fullscreen(GTK_WINDOW(app->window))) fullscreen_strip_chrome(app);

    int active_idx = (int)page_num;
    for (guint i = 0; i < app->tabs->len; i++) {
        if ((int)i == active_idx) continue;
        Tab *other = (Tab *)g_ptr_array_index(app->tabs, i);
        if (other && other->doc_loaded) other->releasePageSurfacesOutside(0, -1);
    }

    Tab *tab = app->activeTab();
    if (tab) {

        if (tab->doc_loaded) tab->ensureVisiblePagesRendered();
        tab->last_cursor_name = "";
        tab->applyCursor(tab->toolCursorName());

        update_tab_dirty_marker(tab);

        open_failure_on_tab_focus(app, tab);

#ifdef PDFVIEWER_WITH_3D
        license_3d_on_tab_focus(app);
#endif
    } else {
        app->syncSaveButton(FALSE);
        open_failure_sync_status(app);
    }
}
