#include "window_shell.h"
#include "monte_cristo.h"
#include "wave_ascii.h"

#include <cmath>
#include <cstring>
#include <gio/gio.h>
#include <glib/gi18n.h>
#include <pango/pangocairo.h>

#include "../core/types.h"
#include "../core/tab_full.h"
#include "../core/tab.h"
#include "../app/app_state.h"
#include "../app/tab_lifecycle.h"
#include "../tools/annot_bar.h"
#include "../tools/protect_bar.h"
#ifdef PDFVIEWER_WITH_ORGANIZE
#include "../tools/organize_bar.h"
#endif
#include "../ui/theme.h"
#include "../ui/win32_integration.h"
#include "../ui/app_menus.h"
#include "../ui/toolbar.h"
#include "../ui/priority_bar.h"
#include "../ui/toc_panel.h"
#include "../ui/toolbar_bars.h"
#include "../core/app_log.h"
#include "../model/tab_layout.h"
#include "../ui/icon_assets.h"
#include "../core/version.h"
#ifdef PDFVIEWER_WITH_NETWORK
#include "../net/update_check.h"
#endif

void on_open_clicked(GtkButton *button, gpointer user_data);
void on_search_activate(GtkSearchEntry *entry, gpointer user_data);
void on_search_stopped(GtkSearchEntry *entry, gpointer user_data);
void on_search_next_clicked(GtkButton *b, gpointer user_data);
void on_search_prev_clicked(GtkButton *b, gpointer user_data);
void on_search_case_toggled(GtkToggleButton *btn, gpointer user_data);
void on_search_regex_toggled(GtkToggleButton *btn, gpointer user_data);
void on_search_word_toggled(GtkToggleButton *btn, gpointer user_data);
void on_search_accents_toggled(GtkToggleButton *btn, gpointer user_data);
void on_search_notes_toggled(GtkToggleButton *btn, gpointer user_data);
void on_search_forms_toggled(GtkToggleButton *btn, gpointer user_data);
void on_page_entry_click(GtkGestureClick *gesture, int n_press, double x, double y, gpointer user_data);
void on_page_entry_editing_notify(GObject *object, GParamSpec *pspec, gpointer user_data);
void on_save_clicked(GtkButton *b, gpointer user_data);
gboolean on_key_pressed(GtkEventControllerKey *ctrl, guint keyval, guint keycode, GdkModifierType state, gpointer user_data);
gboolean on_key_pressed_undercover(GtkEventControllerKey *ctrl, guint keyval, guint keycode, GdkModifierType state, gpointer user_data);
gboolean on_key_pressed_arrows(GtkEventControllerKey *ctrl, guint keyval, guint keycode, GdkModifierType state, gpointer user_data);
void open_search(App *app);
gboolean on_drop(GtkDropTarget *target, const GValue *value, double x, double y, gpointer user_data);
void on_prev_clicked(GtkButton *b, gpointer d);
void on_next_clicked(GtkButton *b, gpointer d);
void on_zoomin_clicked(GtkButton *b, gpointer d);
void on_zoomout_clicked(GtkButton *b, gpointer d);
void on_fitwidth_clicked(GtkButton *b, gpointer d);
void on_fitpage_clicked(GtkButton *b, gpointer d);
void on_error_close_clicked(GtkButton *b, gpointer d);
GtkWidget *icon_button(const char *const *icon_candidates, const char *fallback_label, const char *tooltip);
GtkWidget *icon_toggle_button(const char *const *icon_candidates, const char *fallback_label, const char *tooltip);
void compute_initial_size(GtkWidget *window, int *out_w, int *out_h);

void build_window(GtkApplication *gtk_app, App *app);

enum { WAVE_ANIM_MONTE_CRISTO = 0, WAVE_ANIM_MOUNTAIN = 1, WAVE_ANIM_OCEAN = 2, WAVE_ANIM_COUNT = 1 };

constexpr guint WAVE_TICK_MS = 100;

static monte_cristo::Hero &start_page_hero() {
    static monte_cristo::Hero hero;
    if (hero.verts.empty()) {
        monte_cristo::build(&hero);
        hero.grow = 1.0;
        hero.zoom = 1.30;
        hero.base = 0.80;
        hero.storm.period = 4.0;
        hero.storm.base = 0.36;
        hero.storm.gain = 1.7;
        hero.interval_ms = WAVE_TICK_MS;
    }
    return hero;
}

static void wave_ensure_image_loaded(App *app) {
    if (app->wave_image_load_attempted) return;
    app->wave_image_load_attempted = TRUE;

    GError *error = NULL;
    GBytes *bytes = g_resources_lookup_data(
        "/org/pdfviewer/images_background/montagna-neve.rgb", G_RESOURCE_LOOKUP_FLAGS_NONE, &error);
    if (!bytes) {
        LOG_UI("wave: could not load the background image: %s", error ? error->message : "?");
        if (error) g_error_free(error);
        return;
    }

    gsize size = 0;
    const guint8 *data = (const guint8 *)g_bytes_get_data(bytes, &size);
    guint32 w = 0, h = 0;
    if (size >= 8) {
        memcpy(&w, data, 4);
        memcpy(&h, data + 4, 4);
    }
    if (size < 8 || w == 0 || h == 0 || (gsize)w * h * 3 + 8 != size) {
        LOG_UI("wave: background image resource has inconsistent dimensions, ignored");
        g_bytes_unref(bytes);
        return;
    }

    app->wave_image_bytes = bytes;
    app->wave_image_pixels = data + 8;
    app->wave_image_w = (int)w;
    app->wave_image_h = (int)h;
}

static double wave_image_lum(const App *app, double u, double v) {
    int px = (int)(u * app->wave_image_w);
    int py = (int)(v * app->wave_image_h);

    if (u >= 1.0 || v < 0.0) return 0.0;
    if (px < 0) px = 0;
    if (py >= app->wave_image_h) py = app->wave_image_h - 1;
    const guint8 *p = app->wave_image_pixels + ((size_t)py * app->wave_image_w + px) * 3;
    return (0.299 * p[0] + 0.587 * p[1] + 0.114 * p[2]) / 255.0;
}

static const double WAVE_SPARKLE_THRESHOLD = 0.88;

static void wave_cell_ocean(double nx, double ny, double t, const GdkRGBA *fg, const GdkRGBA *fg_bright,
                             double *out_val, GdkRGBA *out_color) {

    double line = 0.52 +
        0.17 * sin(nx * 3.2  - t * 0.32) +
        0.09 * sin(nx * 8.7  + t * 0.81 + 0.6) +
        0.05 * sin(nx * 19.5 - t * 1.7  + 2.1) +
        0.02 * sin(nx * 41.0 + t * 3.4  + 4.0);

    double depth = ny - line;
    double val;

    if (depth < -0.03) {

        double far = wave_fbm(nx * 3 + t * 0.05, ny * 6);
        val = ((far + 1.0) / 2.0) * 0.35;
    } else if (depth < 0.09) {

        double drift = t * (2.4 + ny * 1.4);
        double turb = (wave_fbm(nx * 9 + drift, ny * 10 - t * 0.8) + 1.0) / 2.0;
        double band = 1.0 - fabs(depth) / 0.09;
        val = turb * 0.5 + band * 0.6;
    } else {

        double drift = t * (0.5 + ny * 0.35);
        double n = (wave_fbm(nx * 4 - drift, ny * 5 + t * 0.15) + 1.0) / 2.0;
        val = n * (1.0 - (ny - 0.5)) * 0.7;
    }

    if (val < 0.0) val = 0.0;
    if (val > 1.0) val = 1.0;
    *out_val = val;
    *out_color = val >= WAVE_SPARKLE_THRESHOLD ? *fg_bright : *fg;
}

static const double WAVE_MOUNTAIN_SHIFT_U = -0.08;
static const double WAVE_MOUNTAIN_SHIFT_V = 0.28;

static WaveImageFrame wave_image_frame(const App *app, int width, int height) {
    WaveImageFrame f = {0.0, 1.0, 0.0, 1.0};
    double area_aspect = (double)width / height;
    double img_aspect = (double)app->wave_image_w / app->wave_image_h;
    if (area_aspect > img_aspect) {
        f.vs = img_aspect / area_aspect;
        f.v0 = MIN(0.06, 1.0 - f.vs);
    } else {
        f.us = area_aspect / img_aspect;
        f.u0 = 0.55 - f.us * 0.5;
        f.u0 = CLAMP(f.u0, 0.0, 1.0 - f.us);
    }
    f.u0 += WAVE_MOUNTAIN_SHIFT_U * f.us;
    f.v0 -= WAVE_MOUNTAIN_SHIFT_V * f.vs;
    return f;
}

static void wave_draw_func(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer user_data) {
    App *app = (App *)user_data;
    if (width <= 0 || height <= 0) return;

    double t = app->wave_phase;

    GdkRGBA fg;
    gtk_widget_get_color(GTK_WIDGET(area), &fg);

    GdkRGBA fg_bright = fg;
    fg_bright.alpha = fg.alpha * 3.5 > 1.0 ? 1.0 : fg.alpha * 3.5;

    gboolean use_mountain = FALSE;
    WaveImageFrame frame = {};
    WaveMountainColors mcol;
    if (app->wave_anim_index == WAVE_ANIM_MONTE_CRISTO) {
        monte_cristo::Hero &hero = start_page_hero();
        hero.phase = t;
        hero.animating = app->wave_timer_id != 0;

        hero.yaw = 0.95 + t / monte_cristo::kPhasePerSecond * 2 * monte_cristo::kPi / monte_cristo::kTurnSeconds;
        monte_cristo::on_draw(area, cr, width, height, &hero);
        return;
    }
    if (app->wave_anim_index == WAVE_ANIM_MOUNTAIN) {
        wave_ensure_image_loaded(app);
        use_mountain = app->wave_image_pixels != NULL;
        if (use_mountain) {
            frame = wave_image_frame(app, width, height);
            mcol = wave_mountain_colors(fg);
        }
    }

    wave_draw_cells(area, cr, width, height, [&](int x, int y, double nx, double ny, double *val, GdkRGBA *color) {
        if (use_mountain) {
            auto lum_at = [app](double u, double v) { return wave_image_lum(app, u, v); };
            wave_cell_mountain(lum_at, WaveStorm(), &frame, x, y, nx, ny, t, &mcol, val, color);
        } else {
            wave_cell_ocean(nx, ny, t, &fg, &fg_bright, val, color);
        }
    });
}

static gboolean wave_tick(gpointer user_data) {
    App *app = (App *)user_data;

    if (app->ui_torn_down) {
        app->wave_timer_id = 0;
        return G_SOURCE_REMOVE;
    }

    if (app->window && !gtk_window_is_active(GTK_WINDOW(app->window))) return G_SOURCE_CONTINUE;

    monte_cristo::Hero &hero = start_page_hero();
    if (monte_cristo::must_stop(&hero)) {
        app->wave_timer_id = 0;
        gtk_widget_queue_draw(app->wave_label);
        return G_SOURCE_REMOVE;
    }
    app->wave_phase += 0.06;

    static bool skipped = false;
    skipped = hero.budget.level == AnimBudget::HALF && !skipped;
    if (skipped) return G_SOURCE_CONTINUE;
    gtk_widget_queue_draw(app->wave_label);
    return G_SOURCE_CONTINUE;
}

void sync_wave_background(App *app) {
    gboolean empty = (app->tabs == NULL || app->tabs->len == 0);
    gtk_widget_set_visible(app->wave_label, empty);
    if (app->wave_gallery_box) gtk_widget_set_visible(app->wave_gallery_box, empty && WAVE_ANIM_COUNT > 1);
    gboolean animate = empty && app->mountain_animated && monte_cristo::animations_enabled(app->wave_label) &&
                       !start_page_hero().budget.still();
    if (animate && app->wave_timer_id == 0) {
        app->wave_timer_id = g_timeout_add(WAVE_TICK_MS, wave_tick, app);
    } else if (!animate && app->wave_timer_id != 0) {
        g_source_remove(app->wave_timer_id);
        app->wave_timer_id = 0;
    }
}

void wave_background_setting_changed(App *app) {
    start_page_hero().budget = AnimBudget();
    sync_wave_background(app);
    gtk_widget_queue_draw(app->wave_label);
}

void fullscreen_strip_chrome(App *app) {
    Tab *tab = app->activeTab();
    if (!tab) return;

    if (tab->annots.poly_building) tab->polyFinish(FALSE);
    ToolbarBarId bar = toolbar_bars_active(app);
    if (bar != TOOLBAR_BAR_NONE) toolbar_bars_close(app, bar);
#ifdef PDFVIEWER_WITH_ANNOTATIONS
    if (tab->annots.tool != ANNOT_TOOL_NONE) annot_bar_on_closed(app);
#endif
    if (tab_toc_open_get(tab)) {
        tab_toc_open_set(tab, FALSE);
        ui_toc_sync(app);
    }
}

#define SLIDE_MS 240

static double slide_ease(double t) {
    const double x1 = 0.2, y1 = 0.0, x2 = 0.0, y2 = 1.0;
    double lo = 0.0, hi = 1.0, s = t;
    for (int i = 0; i < 24; i++) {
        s = (lo + hi) / 2;
        double u = 1 - s;
        double x = 3 * u * u * s * x1 + 3 * u * s * s * x2 + s * s * s;
        if (x < t) lo = s; else hi = s;
    }
    double u = 1 - s;
    return 3 * u * u * s * y1 + 3 * u * s * s * y2 + s * s * s;
}

static gboolean status_bar_in_overlay(App *app) {
    return gtk_widget_get_parent(app->status_bar) == app->content_overlay;
}

static gboolean slide_step(OverlaySlide *s, gint64 now) {
    if (s->p == s->to) return FALSE;
    double t = (now - s->start_us) / (SLIDE_MS * 1000.0);
    if (t >= 1.0) { s->p = s->to; return FALSE; }
    s->p = s->from + (s->to - s->from) * slide_ease(t < 0 ? 0 : t);
    return TRUE;
}

static gboolean on_slide_tick(GtkWidget *overlay, GdkFrameClock *clock, gpointer user_data) {
    App *app = (App *)user_data;
    gint64 now = gdk_frame_clock_get_frame_time(clock);
    gboolean running = slide_step(&app->top_slide, now);
    running |= slide_step(&app->bottom_slide, now);

    if (app->top_slide.p <= 0) gtk_widget_set_visible(app->top_bars_box, FALSE);
    if (app->bottom_slide.p <= 0 && status_bar_in_overlay(app)) gtk_widget_set_visible(app->status_bar, FALSE);
    gtk_widget_queue_allocate(overlay);
    if (running) return G_SOURCE_CONTINUE;
    app->slide_tick_id = 0;
    return G_SOURCE_REMOVE;
}

static void slide_to(App *app, OverlaySlide *s, GtkWidget *w, double to) {
    if (s->to == to) return;
    s->from = s->p;
    s->to = to;
    s->start_us = g_get_monotonic_time();
    if (to > 0) gtk_widget_set_visible(w, TRUE);
    if (!app->slide_tick_id)
        app->slide_tick_id = gtk_widget_add_tick_callback(app->content_overlay, on_slide_tick, app, NULL);
}

static gboolean on_content_child_position(GtkOverlay *overlay, GtkWidget *child, GdkRectangle *alloc, gpointer user_data) {
    App *app = (App *)user_data;
    gboolean top = (child == app->top_bars_box);
    if (!top && child != app->status_bar) return FALSE;
    const OverlaySlide *s = top ? &app->top_slide : &app->bottom_slide;
    int w = gtk_widget_get_width(GTK_WIDGET(overlay));
    int h = gtk_widget_get_height(GTK_WIDGET(overlay));
    int nat = 0;
    gtk_widget_measure(child, GTK_ORIENTATION_VERTICAL, w, NULL, &nat, NULL, NULL);
    alloc->x = 0;
    alloc->width = w;
    alloc->height = nat;
    alloc->y = top ? (int)lround(-(1.0 - s->p) * nat) : (int)lround(h - s->p * nat);
    return TRUE;
}

static void canvas_insets_sync(App *app) {
    Tab *tab = app->activeTab();
    if (!tab || !tab->cover.bin || !tab->ui.scrolled) return;
    int top = 0;
    if (toolbar_bars_active(app) != TOOLBAR_BAR_NONE) {
        int w = gtk_widget_get_width(app->content_overlay);
        gtk_widget_measure(app->top_bars_box, GTK_ORIENTATION_VERTICAL, w > 0 ? w : -1, NULL, &top, NULL, NULL);
    }
    int bottom = status_bar_in_overlay(app) ? app->fs_bottom_inset : 0;

    GtkWidget *bin = tab->cover.bin;
    int delta = top - gtk_widget_get_margin_top(bin);
    if (delta != 0) {
        gtk_widget_set_margin_top(bin, top);
        GtkAdjustment *v = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));
        double page = gtk_adjustment_get_page_size(v);
        double upper = gtk_adjustment_get_upper(v) + delta;
        double value = CLAMP(gtk_adjustment_get_value(v) + delta, 0.0, MAX(0.0, upper - page));
        gtk_adjustment_configure(v, value, gtk_adjustment_get_lower(v), upper,
                                 gtk_adjustment_get_step_increment(v),
                                 gtk_adjustment_get_page_increment(v), page);
    }
    if (gtk_widget_get_margin_bottom(bin) != bottom) gtk_widget_set_margin_bottom(bin, bottom);
}

void overlay_bars_sync(App *app) {
    if (!app || app->ui_torn_down || !app->top_bars_box) return;
    slide_to(app, &app->top_slide, app->top_bars_box,
             toolbar_bars_active(app) != TOOLBAR_BAR_NONE ? 1.0 : 0.0);
    canvas_insets_sync(app);
}

#define FS_STATUS_HIDE_MS 3000
#define FS_STATUS_REVEAL_PX 12

static void fs_status_cancel_hide(App *app) {
    if (app->status_bar_hide_source) {
        g_source_remove(app->status_bar_hide_source);
        app->status_bar_hide_source = 0;
    }
}

static gboolean fs_status_hide_tick(gpointer user_data) {
    App *app = (App *)user_data;
    app->status_bar_hide_source = 0;
    if (app->ui_torn_down) return G_SOURCE_REMOVE;

    GtkWidget *focus = gtk_root_get_focus(GTK_ROOT(app->window));
    if (focus && gtk_widget_is_ancestor(focus, app->status_bar)) {
        app->status_bar_hide_source = g_timeout_add(FS_STATUS_HIDE_MS, fs_status_hide_tick, app);
        return G_SOURCE_REMOVE;
    }
    slide_to(app, &app->bottom_slide, app->status_bar, 0.0);
    return G_SOURCE_REMOVE;
}

static void fs_status_schedule_hide(App *app) {
    if (!app->status_bar_hide_source)
        app->status_bar_hide_source = g_timeout_add(FS_STATUS_HIDE_MS, fs_status_hide_tick, app);
}

static void on_window_motion(GtkEventControllerMotion *ctrl, double x, double y, gpointer user_data) {
    (void)ctrl; (void)x;
    App *app = (App *)user_data;
    if (!gtk_window_is_fullscreen(GTK_WINDOW(app->window))) return;
    if (!status_bar_in_overlay(app)) return;
    int h = gtk_widget_get_height(app->window);
    gboolean shown = app->bottom_slide.to > 0;
    int zone = shown ? MAX(app->fs_bottom_inset, FS_STATUS_REVEAL_PX) : FS_STATUS_REVEAL_PX;
    if (y >= h - zone) {
        fs_status_cancel_hide(app);
        slide_to(app, &app->bottom_slide, app->status_bar, 1.0);
    } else if (shown) {
        fs_status_schedule_hide(app);
    }
}

static void on_fullscreened_notify(GObject *obj, GParamSpec *pspec, gpointer user_data) {
    (void)pspec;
    App *app = (App *)user_data;
    gboolean fs = gtk_window_is_fullscreen(GTK_WINDOW(obj));
    LOG_UI("fullscreen %s", fs ? "on" : "off");
    if (fs) fullscreen_strip_chrome(app);
    gtk_widget_set_visible(app->header, !fs);

    if (fs == status_bar_in_overlay(app)) return;
    fs_status_cancel_hide(app);
    g_object_ref(app->status_bar);
    if (fs) {
        gtk_box_remove(GTK_BOX(app->root_box), app->status_bar);
        gtk_overlay_add_overlay(GTK_OVERLAY(app->content_overlay), app->status_bar);
        gtk_widget_set_visible(app->status_bar, TRUE);
        gtk_widget_measure(app->status_bar, GTK_ORIENTATION_VERTICAL, -1, NULL, &app->fs_bottom_inset, NULL, NULL);
        app->bottom_slide = OverlaySlide{ 1.0, 1.0, 1.0, 0 };
        fs_status_schedule_hide(app);
    } else {
        gtk_overlay_remove_overlay(GTK_OVERLAY(app->content_overlay), app->status_bar);
        gtk_box_append(GTK_BOX(app->root_box), app->status_bar);
        gtk_widget_set_visible(app->status_bar, TRUE);
        app->bottom_slide = OverlaySlide{ 0.0, 0.0, 0.0, 0 };
    }
    g_object_unref(app->status_bar);
    canvas_insets_sync(app);
}

static void on_wave_gallery_prev_clicked(GtkButton *b, gpointer user_data) {
    (void)b;
    App *app = (App *)user_data;
    app->wave_anim_index = (app->wave_anim_index + WAVE_ANIM_COUNT - 1) % WAVE_ANIM_COUNT;
    gtk_widget_queue_draw(app->wave_label);
}

static void on_wave_gallery_next_clicked(GtkButton *b, gpointer user_data) {
    (void)b;
    App *app = (App *)user_data;
    app->wave_anim_index = (app->wave_anim_index + 1) % WAVE_ANIM_COUNT;
    gtk_widget_queue_draw(app->wave_label);
}

WindowShell::WindowShell(App *app) : app_(app) {}

void WindowShell::refresh() {
    (void)app_;
}

GtkWidget *WindowShell::widget() const {
    return app_ ? app_->window : nullptr;
}

void WindowShell::build(GtkApplication *gtk_app) {
    build_window(gtk_app, app_);
}

static void draw_tab_drop_arrow(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer) {
    GdkRGBA c;
    gtk_widget_get_color(GTK_WIDGET(area), &c);
    gdk_cairo_set_source_rgba(cr, &c);
    cairo_move_to(cr, w / 2.0, 0);
    cairo_line_to(cr, w, h);
    cairo_line_to(cr, 0, h);
    cairo_close_path(cr);
    cairo_fill(cr);
}

static gboolean on_tab_strip_child_position(GtkOverlay *overlay, GtkWidget *child, GdkRectangle *alloc, gpointer user_data) {
    App *app = (App *)user_data;
    if (child != app->tab_drop_arrow) return FALSE;
    alloc->width = TAB_DROP_ARROW_W;
    alloc->height = TAB_DROP_ARROW_H;
    alloc->x = (int)lround(app->tab_drop_arrow_x - TAB_DROP_ARROW_W / 2.0);
    alloc->y = gtk_widget_get_height(GTK_WIDGET(overlay)) - TAB_DROP_ARROW_H - TAB_DROP_ARROW_LIFT;
    return TRUE;
}

static void ctrl_key_changed(App *app, guint keyval, gboolean down) {
    if (keyval != GDK_KEY_Control_L && keyval != GDK_KEY_Control_R) return;
    if (Tab *tab = app->activeTab()) tab->setCtrlDown(down);
}
static gboolean on_ctrl_key_pressed(GtkEventControllerKey *, guint keyval, guint, GdkModifierType, gpointer user_data) {
    ctrl_key_changed((App *)user_data, keyval, TRUE);
    return FALSE;
}
static void on_ctrl_key_released(GtkEventControllerKey *, guint keyval, guint, GdkModifierType, gpointer user_data) {
    ctrl_key_changed((App *)user_data, keyval, FALSE);
}

void build_window(GtkApplication *gtk_app, App *app) {
    if (app->window) return;
    LOG_UI("activate: creating main window");

    app->window = gtk_application_window_new(gtk_app);

    g_object_add_weak_pointer(G_OBJECT(app->window), (gpointer *)&app->window);
    g_object_set_data(G_OBJECT(app->window), "app", app);

    g_signal_connect(app->window, "close-request",
                     G_CALLBACK(+[](GtkWindow *, gpointer d) -> gboolean { return window_confirm_close((App *)d, FALSE); }),
                     app);

    sync_window_title(app);
    ui_load_css(gtk_widget_get_display(app->window));
    win32_integration_init(gtk_widget_get_display(app->window));
    ui_apply_color_scheme(app->theme_mode);
    icon_assets_init(gtk_widget_get_display(app->window));

    int w, h;
    compute_initial_size(app->window, &w, &h);
    gtk_window_set_default_size(GTK_WINDOW(app->window), w, h);

    win32_window_state_attach(GTK_WINDOW(app->window));
    app->viewport_width_hint = w;

    const gboolean native_titlebar = ui_use_native_titlebar();

    GtkWidget *header_row = priority_bar_new(6);
    if (native_titlebar) {

        app->header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_add_css_class(app->header, "app-header");
        gtk_widget_set_hexpand(header_row, TRUE);
        gtk_box_append(GTK_BOX(app->header), header_row);
    } else {
        app->header = gtk_header_bar_new();
        gtk_header_bar_set_show_title_buttons(GTK_HEADER_BAR(app->header), FALSE);
        gtk_header_bar_set_title_widget(GTK_HEADER_BAR(app->header), header_row);
        gtk_window_set_titlebar(GTK_WINDOW(app->window), app->header);
    }

    enum { HDR_HIDE_TITLE, HDR_HIDE_TABS, HDR_HIDE_TOOLBAR, HDR_HIDE_FILE, HDR_HIDE_HAMBURGER };

    GtkWidget *status_bar = gtk_action_bar_new();
    app->status_bar = status_bar;
    gtk_widget_add_css_class(status_bar, "status-bar");
    GtkWidget *status_row = priority_bar_new(6);
    gtk_action_bar_pack_start(GTK_ACTION_BAR(status_bar), status_row);

    enum { ST_HIDE_LOADING, ST_HIDE_NAV, ST_HIDE_ZOOM, ST_HIDE_TOC_FIT };

    app->toc_toggle_btn = icon_asset_toggle_button("toc-toggle", _("Show/hide the document outline"));
    ui_toc_bind_toggle(app);
    priority_bar_add(status_row, app->toc_toggle_btn, PRIORITY_BAR_START, ST_HIDE_TOC_FIT);
    gtk_widget_set_sensitive(app->toc_toggle_btn, FALSE);

    GtkWidget *prev = icon_asset_button("nav-prev-page", NULL);
    GtkWidget *next = icon_asset_button("nav-next-page", NULL);
    GtkWidget *zoomout = icon_asset_button("zoom-out", NULL);
    GtkWidget *zoomin = icon_asset_button("zoom-in", NULL);
    GtkWidget *fitwidth = icon_asset_button("fit-width", _("Fit Width"));
    GtkWidget *fitpage = icon_asset_button("fit-page", _("Fit Page"));
    gtk_widget_set_tooltip_text(prev, _("Previous page (Page Up)"));
    gtk_widget_set_tooltip_text(next, _("Next page (Page Down)"));
    gtk_widget_set_tooltip_text(zoomout, _("Zoom out (Ctrl+scroll)"));
    gtk_widget_set_tooltip_text(zoomin, _("Zoom in (Ctrl+scroll)"));
    g_signal_connect(prev, "clicked", G_CALLBACK(on_prev_clicked), app);
    g_signal_connect(next, "clicked", G_CALLBACK(on_next_clicked), app);
    g_signal_connect(zoomout, "clicked", G_CALLBACK(on_zoomout_clicked), app);
    g_signal_connect(zoomin, "clicked", G_CALLBACK(on_zoomin_clicked), app);
    g_signal_connect(fitwidth, "clicked", G_CALLBACK(on_fitwidth_clicked), app);
    g_signal_connect(fitpage, "clicked", G_CALLBACK(on_fitpage_clicked), app);

    app->nav_prev_btn = prev;
    app->nav_next_btn = next;
    app->zoom_out_btn = zoomout;
    app->zoom_in_btn = zoomin;
    app->fit_width_btn = fitwidth;
    app->fit_page_btn = fitpage;
    gtk_widget_set_sensitive(prev, FALSE);
    gtk_widget_set_sensitive(next, FALSE);
    gtk_widget_set_sensitive(zoomout, FALSE);
    gtk_widget_set_sensitive(zoomin, FALSE);
    gtk_widget_set_sensitive(fitwidth, FALSE);
    gtk_widget_set_sensitive(fitpage, FALSE);

    app->page_entry = gtk_editable_label_new("-");
    gtk_editable_set_alignment(GTK_EDITABLE(app->page_entry), 1.0f);
    app->page_total_label = gtk_label_new("/ -");
    app->zoom_label = gtk_label_new("--%");
    gtk_label_set_width_chars(GTK_LABEL(app->zoom_label), 5);

    gtk_widget_set_sensitive(app->page_entry, FALSE);
    gtk_widget_set_sensitive(app->page_total_label, FALSE);
    gtk_widget_set_sensitive(app->zoom_label, FALSE);
    gtk_widget_add_css_class(app->page_entry, "mono-data");
    gtk_widget_add_css_class(app->page_entry, "page-entry");
    gtk_widget_add_css_class(app->page_total_label, "mono-data");
    gtk_widget_add_css_class(app->zoom_label, "mono-data");
    gtk_widget_set_tooltip_text(app->page_entry, _("Go to page"));

    GtkGesture *page_entry_click = gtk_gesture_click_new();
    g_signal_connect(page_entry_click, "released", G_CALLBACK(on_page_entry_click), app);
    gtk_widget_add_controller(app->page_entry, GTK_EVENT_CONTROLLER(page_entry_click));
    g_signal_connect(app->page_entry, "notify::editing", G_CALLBACK(on_page_entry_editing_notify), app);

    const int STATUS_BAR_GROUP_SPACING = 4;

    GtkWidget *page_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, STATUS_BAR_GROUP_SPACING);
    gtk_box_append(GTK_BOX(page_box), app->page_entry);
    gtk_box_append(GTK_BOX(page_box), app->page_total_label);

    GtkWidget *nav_group = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, STATUS_BAR_GROUP_SPACING);
    gtk_box_append(GTK_BOX(nav_group), prev);
    gtk_box_append(GTK_BOX(nav_group), page_box);
    gtk_box_append(GTK_BOX(nav_group), next);
    priority_bar_add(status_row, nav_group, PRIORITY_BAR_START, ST_HIDE_NAV);

    GtkWidget *zoom_group = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, STATUS_BAR_GROUP_SPACING);
    gtk_box_append(GTK_BOX(zoom_group), zoomin);
    gtk_box_append(GTK_BOX(zoom_group), app->zoom_label);
    gtk_box_append(GTK_BOX(zoom_group), zoomout);
    priority_bar_add(status_row, zoom_group, PRIORITY_BAR_END, ST_HIDE_ZOOM);

    GtkWidget *fit_zoom_sep = gtk_separator_new(GTK_ORIENTATION_VERTICAL);
    priority_bar_add(status_row, fit_zoom_sep, PRIORITY_BAR_END, ST_HIDE_ZOOM);

    GtkWidget *fit_group = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, STATUS_BAR_GROUP_SPACING);
    gtk_box_append(GTK_BOX(fit_group), fitpage);
    gtk_box_append(GTK_BOX(fit_group), fitwidth);
    priority_bar_add(status_row, fit_group, PRIORITY_BAR_END, ST_HIDE_TOC_FIT);

    app->loading_label = gtk_label_new("");
    gtk_widget_add_css_class(app->loading_label, "mono-data");
    gtk_widget_set_visible(app->loading_label, FALSE);
    priority_bar_add(status_row, app->loading_label, PRIORITY_BAR_CENTER, ST_HIDE_LOADING);

    app->repair_label = gtk_label_new("");
    gtk_widget_add_css_class(app->repair_label, "dim-label");
    gtk_widget_set_visible(app->repair_label, FALSE);
    priority_bar_add(status_row, app->repair_label, PRIORITY_BAR_CENTER, ST_HIDE_LOADING);

    app->error_banner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_start(app->error_banner, 8);
    gtk_widget_set_margin_end(app->error_banner, 8);
    gtk_widget_set_margin_top(app->error_banner, 8);
    gtk_widget_add_css_class(app->error_banner, "error");
    GtkWidget *error_icon = gtk_image_new_from_icon_name("dialog-warning-symbolic");
    app->error_label = gtk_label_new("");
    gtk_label_set_wrap(GTK_LABEL(app->error_label), TRUE);
    gtk_widget_set_hexpand(app->error_label, TRUE);
    gtk_label_set_xalign(GTK_LABEL(app->error_label), 0.0f);
    GtkWidget *error_close = icon_asset_button("ui-close", NULL);
    gtk_widget_add_css_class(error_close, "flat");
    g_signal_connect(error_close, "clicked", G_CALLBACK(on_error_close_clicked), app);
    gtk_box_append(GTK_BOX(app->error_banner), error_icon);
    gtk_box_append(GTK_BOX(app->error_banner), app->error_label);
    gtk_box_append(GTK_BOX(app->error_banner), error_close);
    gtk_widget_set_visible(app->error_banner, FALSE);

    GtkWidget *file_menu_button = build_file_menu_button(app);
    priority_bar_add(header_row, file_menu_button, PRIORITY_BAR_START, HDR_HIDE_FILE);

    app->tab_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_add_css_class(app->tab_bar, "tabbar");
    GtkWidget *tab_scroller = ui_hscroll_wrap(app->tab_bar);

    GtkWidget *tab_strip = gtk_overlay_new();
    gtk_overlay_set_child(GTK_OVERLAY(tab_strip), tab_scroller);
    app->tab_drop_arrow = gtk_drawing_area_new();
    gtk_widget_add_css_class(app->tab_drop_arrow, "tab-drop-arrow");
    gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(app->tab_drop_arrow), TAB_DROP_ARROW_W);
    gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(app->tab_drop_arrow), TAB_DROP_ARROW_H);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->tab_drop_arrow), draw_tab_drop_arrow, NULL, NULL);
    g_signal_connect(tab_strip, "get-child-position", G_CALLBACK(on_tab_strip_child_position), app);
    gtk_widget_set_can_target(app->tab_drop_arrow, FALSE);
    gtk_widget_set_visible(app->tab_drop_arrow, FALSE);
    gtk_overlay_add_overlay(GTK_OVERLAY(tab_strip), app->tab_drop_arrow);
    priority_bar_add(header_row, tab_strip, PRIORITY_BAR_START, HDR_HIDE_TABS);
    priority_bar_set_floor(header_row, tab_strip, 120);

    GtkWidget *hamburger_button = build_hamburger_menu_button(app);

    app->save_button = gtk_button_new_with_label(_("Save"));
    gtk_widget_add_css_class(app->save_button, "suggested-action");
    gtk_widget_set_tooltip_text(app->save_button, _("Save changes (Ctrl+S)"));
    gtk_widget_set_visible(app->save_button, FALSE);
    g_signal_connect(app->save_button, "clicked", G_CALLBACK(on_save_clicked), app);

    g_object_add_weak_pointer(G_OBJECT(app->save_button), (gpointer *)&app->save_button);

    GtkWidget *toolbar_button = build_toolbar_button(app);
    priority_bar_add(header_row, app->save_button, PRIORITY_BAR_END, HDR_HIDE_HAMBURGER);
    priority_bar_add(header_row, toolbar_button, PRIORITY_BAR_END, HDR_HIDE_TOOLBAR);
    priority_bar_add(header_row, hamburger_button, PRIORITY_BAR_END, HDR_HIDE_HAMBURGER);

    if (native_titlebar) {
        gtk_widget_add_css_class(file_menu_button, "header-action");
        gtk_widget_add_css_class(file_menu_button, "header-file");
        gtk_widget_add_css_class(toolbar_button, "header-action");
        gtk_widget_add_css_class(toolbar_button, "header-toolbar");
        gtk_widget_add_css_class(hamburger_button, "header-action");
        gtk_widget_add_css_class(hamburger_button, "header-hamburger");
        gtk_widget_add_css_class(app->save_button, "header-save");
    }

    if (!native_titlebar) {
        GtkWidget *window_controls = gtk_window_controls_new(GTK_PACK_END);
        gtk_window_controls_set_decoration_layout(GTK_WINDOW_CONTROLS(window_controls), ":minimize,maximize,close");
        priority_bar_add(header_row, window_controls, PRIORITY_BAR_END, PRIORITY_BAR_PINNED);
        priority_bar_set_gap_before(header_row, window_controls, 0);
    }

    app->new_tab_button = icon_asset_button("ui-new-tab", NULL);
    gtk_widget_set_tooltip_text(app->new_tab_button, _("Open a document in a new tab (Ctrl+O)"));
    g_signal_connect(app->new_tab_button, "clicked", G_CALLBACK(on_open_clicked), app);
    gtk_box_append(GTK_BOX(app->tab_bar), app->new_tab_button);

    app->notebook = gtk_notebook_new();
    gtk_notebook_set_show_tabs(GTK_NOTEBOOK(app->notebook), FALSE);
    gtk_notebook_set_show_border(GTK_NOTEBOOK(app->notebook), FALSE);
    gtk_widget_set_vexpand(app->notebook, TRUE);

    g_signal_connect_after(app->notebook, "switch-page", G_CALLBACK(on_switch_page), app);

    app->search_entry = gtk_search_entry_new();
    gtk_widget_set_size_request(app->search_entry, 200, -1);
    gtk_search_entry_set_placeholder_text(GTK_SEARCH_ENTRY(app->search_entry), _("Search..."));
    g_signal_connect(app->search_entry, "activate", G_CALLBACK(on_search_activate), app);
    g_signal_connect(app->search_entry, "stop-search", G_CALLBACK(on_search_stopped), app);

    app->search_case_btn = gtk_toggle_button_new();
    gtk_button_set_label(GTK_BUTTON(app->search_case_btn), "Aa");
    gtk_widget_add_css_class(app->search_case_btn, "flat");
    gtk_widget_add_css_class(app->search_case_btn, "search-flag-btn");
    gtk_widget_set_valign(app->search_case_btn, GTK_ALIGN_CENTER);
    gtk_widget_set_tooltip_text(app->search_case_btn, _("Case sensitive"));
    g_signal_connect(app->search_case_btn, "toggled", G_CALLBACK(on_search_case_toggled), app);

    app->search_regex_btn = gtk_toggle_button_new();
    gtk_button_set_label(GTK_BUTTON(app->search_regex_btn), ".*");
    gtk_widget_add_css_class(app->search_regex_btn, "flat");
    gtk_widget_add_css_class(app->search_regex_btn, "search-flag-btn");
    gtk_widget_set_valign(app->search_regex_btn, GTK_ALIGN_CENTER);
    gtk_widget_set_tooltip_text(app->search_regex_btn, _("Regular expression"));
    g_signal_connect(app->search_regex_btn, "toggled", G_CALLBACK(on_search_regex_toggled), app);

    app->search_word_btn = gtk_toggle_button_new();
    GtkWidget *word_label = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(word_label), "<u>ab</u>");
    gtk_button_set_child(GTK_BUTTON(app->search_word_btn), word_label);
    gtk_widget_add_css_class(app->search_word_btn, "flat");
    gtk_widget_add_css_class(app->search_word_btn, "search-flag-btn");
    gtk_widget_set_valign(app->search_word_btn, GTK_ALIGN_CENTER);
    gtk_widget_set_tooltip_text(app->search_word_btn, _("Whole word"));
    g_signal_connect(app->search_word_btn, "toggled", G_CALLBACK(on_search_word_toggled), app);

    app->search_accents_btn = gtk_toggle_button_new();
    GtkWidget *accents_label = gtk_label_new("\xC3\xA9");
    gtk_button_set_child(GTK_BUTTON(app->search_accents_btn), accents_label);
    gtk_widget_add_css_class(app->search_accents_btn, "flat");
    gtk_widget_add_css_class(app->search_accents_btn, "search-flag-btn");
    gtk_widget_set_valign(app->search_accents_btn, GTK_ALIGN_CENTER);
    gtk_widget_set_tooltip_text(app->search_accents_btn, _("Ignore accents"));
    g_signal_connect(app->search_accents_btn, "toggled", G_CALLBACK(on_search_accents_toggled), app);

    app->search_notes_btn = gtk_toggle_button_new_with_label(_("Notes"));
    gtk_widget_add_css_class(app->search_notes_btn, "flat");
    gtk_widget_add_css_class(app->search_notes_btn, "search-flag-btn");
    gtk_widget_set_tooltip_text(app->search_notes_btn, _("Also search the text of notes and text boxes"));
    g_signal_connect(app->search_notes_btn, "toggled", G_CALLBACK(on_search_notes_toggled), app);

    app->search_forms_btn = gtk_toggle_button_new_with_label(_("Forms"));
    gtk_widget_add_css_class(app->search_forms_btn, "flat");
    gtk_widget_add_css_class(app->search_forms_btn, "search-flag-btn");
    gtk_widget_set_tooltip_text(app->search_forms_btn, _("Also search the values of form fields"));
    g_signal_connect(app->search_forms_btn, "toggled", G_CALLBACK(on_search_forms_toggled), app);

    app->search_label = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(app->search_label), 0.0f);
    gtk_widget_add_css_class(app->search_label, "dim-label");
    gtk_widget_add_css_class(app->search_label, "mono-data");

    GtkWidget *search_prev = icon_asset_toolbar_bar_button("search-prev", NULL);
    GtkWidget *search_next = icon_asset_toolbar_bar_button("search-next", NULL);
    gtk_widget_set_tooltip_text(search_prev, _("Previous result (Ctrl+Shift+G)"));
    gtk_widget_set_tooltip_text(search_next, _("Next result (Ctrl+G)"));
    g_signal_connect(search_prev, "clicked", G_CALLBACK(on_search_prev_clicked), app);
    g_signal_connect(search_next, "clicked", G_CALLBACK(on_search_next_clicked), app);

    GtkWidget *search_close = icon_asset_close_button(_("Close search (Esc)"));
    g_signal_connect(search_close, "clicked", G_CALLBACK(on_search_stopped), app);

    app->search_bar = gtk_action_bar_new();
    gtk_widget_add_css_class(app->search_bar, "toolbar-bar");
    gtk_widget_set_visible(app->search_bar, FALSE);

    GtkWidget *search_query_group = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_box_append(GTK_BOX(search_query_group), app->search_entry);
    gtk_box_append(GTK_BOX(search_query_group), app->search_case_btn);
    gtk_box_append(GTK_BOX(search_query_group), app->search_word_btn);
    gtk_box_append(GTK_BOX(search_query_group), app->search_accents_btn);
    gtk_box_append(GTK_BOX(search_query_group), app->search_regex_btn);
    gtk_box_append(GTK_BOX(search_query_group), gtk_separator_new(GTK_ORIENTATION_VERTICAL));
    gtk_box_append(GTK_BOX(search_query_group), app->search_notes_btn);
    gtk_box_append(GTK_BOX(search_query_group), app->search_forms_btn);
    GtkWidget *search_nav_group = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_box_append(GTK_BOX(search_nav_group), search_prev);
    gtk_box_append(GTK_BOX(search_nav_group), search_next);
    gtk_widget_set_margin_start(app->search_label, 4);
    gtk_box_append(GTK_BOX(search_nav_group), app->search_label);
    gtk_action_bar_pack_start(GTK_ACTION_BAR(app->search_bar), search_query_group);
    gtk_action_bar_pack_start(GTK_ACTION_BAR(app->search_bar), gtk_separator_new(GTK_ORIENTATION_VERTICAL));
    gtk_action_bar_pack_start(GTK_ACTION_BAR(app->search_bar), search_nav_group);
    gtk_action_bar_pack_end(GTK_ACTION_BAR(app->search_bar), search_close);

#ifdef PDFVIEWER_WITH_ANNOTATIONS

    app->annot_bar = annot_bar_build(app);
#endif

    app->protect_bar = protect_bar_build(app);

#ifdef PDFVIEWER_WITH_ORGANIZE

    app->organize_bar = organize_bar_build(app);
#endif

    app->toc_panel = ui_toc_build_panel(app);

    app->wave_label = gtk_drawing_area_new();
    gtk_widget_add_css_class(app->wave_label, "mono-data");
    gtk_widget_add_css_class(app->wave_label, "wave-bg");
    gtk_widget_set_halign(app->wave_label, GTK_ALIGN_FILL);
    gtk_widget_set_valign(app->wave_label, GTK_ALIGN_FILL);
    gtk_widget_set_hexpand(app->wave_label, TRUE);
    gtk_widget_set_vexpand(app->wave_label, TRUE);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(app->wave_label), wave_draw_func, app, NULL);

    GtkWidget *notebook_overlay = gtk_overlay_new();
    gtk_overlay_set_child(GTK_OVERLAY(notebook_overlay), app->wave_label);
    gtk_overlay_add_overlay(GTK_OVERLAY(notebook_overlay), app->notebook);

    GtkWidget *wave_prev_btn = icon_asset_button("nav-prev-page", _("Previous background"));
    GtkWidget *wave_next_btn = icon_asset_button("nav-next-page", _("Next background"));
    gtk_widget_add_css_class(wave_prev_btn, "osd");
    gtk_widget_add_css_class(wave_next_btn, "osd");
    gtk_widget_add_css_class(wave_prev_btn, "circular");
    gtk_widget_add_css_class(wave_next_btn, "circular");
    g_signal_connect(wave_prev_btn, "clicked", G_CALLBACK(on_wave_gallery_prev_clicked), app);
    g_signal_connect(wave_next_btn, "clicked", G_CALLBACK(on_wave_gallery_next_clicked), app);

    app->wave_gallery_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_halign(app->wave_gallery_box, GTK_ALIGN_END);
    gtk_widget_set_valign(app->wave_gallery_box, GTK_ALIGN_END);
    gtk_widget_set_margin_end(app->wave_gallery_box, 12);
    gtk_widget_set_margin_bottom(app->wave_gallery_box, 12);
    gtk_box_append(GTK_BOX(app->wave_gallery_box), wave_prev_btn);
    gtk_box_append(GTK_BOX(app->wave_gallery_box), wave_next_btn);
    gtk_overlay_add_overlay(GTK_OVERLAY(notebook_overlay), app->wave_gallery_box);

    GtkWidget *content_paned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_widget_set_vexpand(content_paned, TRUE);
    gtk_paned_set_start_child(GTK_PANED(content_paned), app->toc_panel);
    gtk_paned_set_resize_start_child(GTK_PANED(content_paned), FALSE);
    gtk_paned_set_shrink_start_child(GTK_PANED(content_paned), FALSE);
    gtk_paned_set_end_child(GTK_PANED(content_paned), notebook_overlay);
    gtk_paned_set_resize_end_child(GTK_PANED(content_paned), TRUE);
    gtk_paned_set_position(GTK_PANED(content_paned), 240);

    GtkWidget *root_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);

    if (native_titlebar) gtk_box_append(GTK_BOX(root_box), app->header);

    app->top_bars_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_append(GTK_BOX(app->top_bars_box), ui_hscroll_wrap(app->search_bar));
#ifdef PDFVIEWER_WITH_ANNOTATIONS
    gtk_box_append(GTK_BOX(app->top_bars_box), ui_hscroll_wrap(app->annot_bar));
#endif
    gtk_box_append(GTK_BOX(app->top_bars_box), ui_hscroll_wrap(app->protect_bar));
#ifdef PDFVIEWER_WITH_ORGANIZE
    gtk_box_append(GTK_BOX(app->top_bars_box), ui_hscroll_wrap(app->organize_bar));
#endif
    gtk_widget_set_visible(app->top_bars_box, FALSE);
    gtk_overlay_add_overlay(GTK_OVERLAY(notebook_overlay), app->top_bars_box);

    gtk_widget_set_overflow(notebook_overlay, GTK_OVERFLOW_HIDDEN);
    g_signal_connect(notebook_overlay, "get-child-position", G_CALLBACK(on_content_child_position), app);
    gtk_box_append(GTK_BOX(root_box), app->error_banner);
    gtk_box_append(GTK_BOX(root_box), content_paned);
    gtk_box_append(GTK_BOX(root_box), status_bar);
    gtk_window_set_child(GTK_WINDOW(app->window), root_box);

    GtkEventController *keys = gtk_event_controller_key_new();
    g_signal_connect(keys, "key-pressed", G_CALLBACK(on_key_pressed), app);
    gtk_widget_add_controller(app->window, keys);

    GtkEventController *ctrl_keys = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(ctrl_keys, GTK_PHASE_CAPTURE);
    g_signal_connect(ctrl_keys, "key-pressed", G_CALLBACK(on_ctrl_key_pressed), app);
    g_signal_connect(ctrl_keys, "key-released", G_CALLBACK(on_ctrl_key_released), app);
    gtk_widget_add_controller(app->window, ctrl_keys);

    app->root_box = root_box;
    app->content_overlay = notebook_overlay;
    g_signal_connect(app->window, "notify::fullscreened", G_CALLBACK(on_fullscreened_notify), app);
    GtkEventController *motion = gtk_event_controller_motion_new();
    g_signal_connect(motion, "motion", G_CALLBACK(on_window_motion), app);
    gtk_widget_add_controller(app->window, motion);

    GtkEventController *undercover_keys = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(undercover_keys, GTK_PHASE_CAPTURE);
    g_signal_connect(undercover_keys, "key-pressed", G_CALLBACK(on_key_pressed_undercover), app);
    gtk_widget_add_controller(app->window, undercover_keys);

    GtkEventController *arrow_keys = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(arrow_keys, GTK_PHASE_CAPTURE);
    g_signal_connect(arrow_keys, "key-pressed", G_CALLBACK(on_key_pressed_arrows), app);
    gtk_widget_add_controller(app->window, arrow_keys);

    GtkDropTarget *drop_target = gtk_drop_target_new(G_TYPE_INVALID, GDK_ACTION_COPY);
    GType drop_types[] = { GDK_TYPE_FILE_LIST, G_TYPE_FILE };
    gtk_drop_target_set_gtypes(drop_target, drop_types, G_N_ELEMENTS(drop_types));
    g_signal_connect(drop_target, "drop", G_CALLBACK(on_drop), app);
    gtk_widget_add_controller(app->window, GTK_EVENT_CONTROLLER(drop_target));
    tab_strip_enable_reorder(app);

    sync_wave_background(app);
    update_status(app);

    gtk_window_present(GTK_WINDOW(app->window));

#ifdef PDFVIEWER_WITH_NETWORK

    update_check_start(app);
#endif
}
