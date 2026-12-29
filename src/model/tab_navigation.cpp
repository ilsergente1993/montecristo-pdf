#include "tab_navigation.h"

#include "../core/types.h"
#include "../core/tab_full.h"
#include "../core/document_format.h"
#include "../core/app_log.h"
#include "../core/constants.h"
#include "tab_layout.h"
#include <cmath>

void Tab::scrollToPage(int page_no) {
    if (page_no < 0 || page_no >= page_count) return;
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    gtk_adjustment_set_value(vadj, pages[page_no].y_offset);
}

void Tab::gotoPageY(int page_no, double y_pt) {
    if (page_no < 0 || page_no >= page_count) return;
    if (!layout.continuous_mode) {
        int cols = layout.dual_mode ? 2 : 1;
        int row_start = (page_no / cols) * cols;
        if (row_start != layout.current_row_start) {
            layout.current_row_start = row_start;
            relayout();
            ensureVisiblePagesRendered();
            gtk_widget_queue_draw(ui.drawing_area);
        }
    }
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    double target = pages[page_no].y_offset + y_pt * zoom;
    if (target < 0) target = 0;
    gtk_adjustment_set_value(vadj, target);
}

static void tab_go_row(Tab *tab, int delta_rows) {
    int cols = tab->layout.dual_mode ? 2 : 1;
    int new_start = tab->layout.current_row_start + delta_rows * cols;
    if (new_start < 0 || new_start >= tab->page_count) return;
    tab->layout.current_row_start = new_start;
    tab->relayout();
    gtk_adjustment_set_value(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled)), 0);
    tab->ensureVisiblePagesRendered();
    gtk_widget_queue_draw(tab->ui.drawing_area);
}

void Tab::goPrev() {
    if (!doc_loaded) return;
    if (layout.continuous_mode) {
        int cols = layout.dual_mode ? 2 : 1;
        scrollToPage(currentTopPage() - cols);
    } else {
        tab_go_row(this, -1);
    }
}
void Tab::goNext() {
    if (!doc_loaded) return;
    if (layout.continuous_mode) {
        int cols = layout.dual_mode ? 2 : 1;
        scrollToPage(currentTopPage() + cols);
    } else {
        tab_go_row(this, 1);
    }
}

gboolean Tab::arrowKey(guint keyval) {
    int dir;
    gboolean vertical;
    switch (keyval) {
        case GDK_KEY_Up:    case GDK_KEY_KP_Up:    dir = -1; vertical = TRUE;  break;
        case GDK_KEY_Down:  case GDK_KEY_KP_Down:  dir = +1; vertical = TRUE;  break;
        case GDK_KEY_Left:  case GDK_KEY_KP_Left:  dir = -1; vertical = FALSE; break;
        case GDK_KEY_Right: case GDK_KEY_KP_Right: dir = +1; vertical = FALSE; break;
        default: return FALSE;
    }
    if (!doc_loaded || !pages || page_count <= 0 || !ui.scrolled) return FALSE;

    GtkScrolledWindow *sw = GTK_SCROLLED_WINDOW(ui.scrolled);
    GtkAdjustment *adj = vertical ? gtk_scrolled_window_get_vadjustment(sw)
                                  : gtk_scrolled_window_get_hadjustment(sw);
    double value = gtk_adjustment_get_value(adj);
    double page = gtk_adjustment_get_page_size(adj);
    double max_value = fmax(0.0, gtk_adjustment_get_upper(adj) - page);

    double step = fmax(40.0, page * 0.1);
    const double eps = 0.5;

    if (!vertical) {
        if (max_value <= eps) {
            if (dir > 0) goNext(); else goPrev();
            return TRUE;
        }
        gtk_adjustment_set_value(adj, fmin(max_value, fmax(0.0, value + dir * step)));
        return TRUE;
    }

    int top = currentTopPage();
    if (top < 0 || top >= page_count) top = 0;
    double row_h = pages[top].h_px;
    if (layout.dual_mode && top + 1 < page_count && pages[top + 1].y_offset == pages[top].y_offset)
        row_h = fmax(row_h, pages[top + 1].h_px);
    if (!layout.continuous_mode) row_h = fmax(row_h, layout.canvas_h);

    if (row_h <= page + eps) {
        if (dir > 0) goNext(); else goPrev();
        return TRUE;
    }

    if (!layout.continuous_mode) {
        if (dir > 0 && value >= max_value - eps) {
            tab_go_row(this, +1);
            return TRUE;
        }
        if (dir < 0 && value <= eps) {
            int before = layout.current_row_start;
            tab_go_row(this, -1);
            if (layout.current_row_start != before) {

                double upper = fmax(layout.canvas_h, page);
                if (upper > gtk_adjustment_get_upper(adj)) gtk_adjustment_set_upper(adj, upper);
                gtk_adjustment_set_value(adj, fmax(0.0, upper - page));
            }
            return TRUE;
        }
    }
    gtk_adjustment_set_value(adj, fmin(max_value, fmax(0.0, value + dir * step)));
    return TRUE;
}

float Tab::clampZoom(float z) const {
    if (z < MIN_ZOOM) z = MIN_ZOOM;
    if (z > MAX_ZOOM) z = MAX_ZOOM;

    if (layout.max_page_dim_pt * z > MAX_PAGE_RENDER_PX)
        z = (float)(MAX_PAGE_RENDER_PX / layout.max_page_dim_pt);
    return z;
}

static double canvas_origin_x(Tab *tab, GtkAdjustment *hadj) {
    double page = gtk_adjustment_get_page_size(hadj);
    return tab->layout.canvas_w < page ? (page - tab->layout.canvas_w) / 2.0 : 0.0;
}

static void adj_set_for_extent(GtkAdjustment *adj, double value, double extent) {
    double page = gtk_adjustment_get_page_size(adj);
    double upper = fmax(extent, page);
    if (upper > gtk_adjustment_get_upper(adj)) gtk_adjustment_set_upper(adj, upper);
    if (value > upper - page) value = upper - page;
    if (value < 0) value = 0;
    gtk_adjustment_set_value(adj, value);
}

ZoomAnchor Tab::zoomAnchorAt(double vx, double vy) {
    ZoomAnchor a = { 0, 0, 0 };
    if (!pages || page_count <= 0) return a;
    GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    double cx = gtk_adjustment_get_value(hadj) + vx - canvas_origin_x(this, hadj);
    double cy = gtk_adjustment_get_value(vadj) + vy;
    if (layout.continuous_mode) {
        a.page = pageAt(cx, cy);
    } else {

        a.page = layout.current_row_start;
        if (layout.dual_mode && a.page + 1 < page_count && cx >= pages[a.page + 1].x_offset) a.page++;
    }

    a.x_pt = (cx - pages[a.page].x_offset) / zoom;
    a.y_pt = (cy - pages[a.page].y_offset) / zoom;
    return a;
}

void Tab::applyZoomAnchor(const ZoomAnchor &a, double vx, double vy) {
    if (!pages || a.page < 0 || a.page >= page_count) return;
    GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    double cx = pages[a.page].x_offset + a.x_pt * zoom;
    double cy = pages[a.page].y_offset + a.y_pt * zoom;
    adj_set_for_extent(hadj, cx + canvas_origin_x(this, hadj) - vx, layout.canvas_w);
    adj_set_for_extent(vadj, cy - vy, fmin(layout.canvas_h, MAX_CANVAS_HEIGHT_PX));
}

void Tab::setZoom(float new_zoom) {
    if (!doc_loaded) return;
    GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    setZoomAt(new_zoom, gtk_adjustment_get_page_size(hadj) / 2.0, 0);
}

void Tab::setZoomAt(float new_zoom, double vx, double vy) {
    if (!doc_loaded) return;
    new_zoom = clampZoom(new_zoom);

    if (new_zoom == zoom && !zoom_render_dirty) return;
    zoom_render_dirty = FALSE;
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    ZoomAnchor anchor = zoomAnchorAt(vx, vy);
    [[maybe_unused]] double vadj_value = gtk_adjustment_get_value(vadj);
    const double old_zoom = zoom;

    LOG_UI("zoom anchor: doc=%d anchor_page=%d at=(%.0f,%.0f) vadj_value=%.1f page_count=%d",
           doc_id, anchor.page, vx, vy, vadj_value, page_count);

    zoom = new_zoom;
    generation++;

    for (int i = 0; i < page_count; i++) {
        pages[i].pending = FALSE;
        pages[i].urgent_requested = FALSE;

        if (zoom < old_zoom) pages[i].render_1x = FALSE;
    }
    relayout();
    applyZoomAnchor(anchor, vx, vy);

    LOG_UI("zoom changed: doc=%d %.3f -> %.3f, generation=%u, canvas=%.0fx%.0f",
           doc_id, old_zoom, zoom, generation, layout.canvas_w, layout.canvas_h);
    ensureVisiblePagesRendered();
    gtk_widget_queue_draw(ui.drawing_area);
    tab_arm_redraw_settle(this);
}

static const int ZOOM_STEPS_PCT[] = { 10, 15, 20, 25, 33, 40, 50, 60, 67, 75, 80, 90, 100, 110, 125, 150, 175, 200, 225, 250, 300, 350, 400, 450, 500, 600, 700, 800, 1000, 1200, 1600, 2000, 2400, 3200, 4000, 4800, 6400 };
#define ZOOM_STEPS_COUNT (int)(sizeof(ZOOM_STEPS_PCT) / sizeof(ZOOM_STEPS_PCT[0]))

static float zoom_pct_to_raw(int pct) { return (float)(pct / 100.0 * ZOOM_DPI_SCALE); }
static double zoom_raw_to_pct(float raw) { return raw / ZOOM_DPI_SCALE * 100.0; }

static void set_zoom_at_view_center(Tab *tab, float z) {
    GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));
    tab->setZoomAt(z, gtk_adjustment_get_page_size(hadj) / 2.0, gtk_adjustment_get_page_size(vadj) / 2.0);
}

void Tab::zoomIn() {
    if (!doc_loaded) return;
    layout.auto_fit_width = FALSE;
    double cur_pct = zoom_raw_to_pct(zoom);
    int next_pct = ZOOM_STEPS_PCT[ZOOM_STEPS_COUNT - 1];
    for (int i = 0; i < ZOOM_STEPS_COUNT; i++) {
        if (ZOOM_STEPS_PCT[i] > cur_pct + 0.5) { next_pct = ZOOM_STEPS_PCT[i]; break; }
    }
    set_zoom_at_view_center(this, zoom_pct_to_raw(next_pct));
}
void Tab::zoomOut() {
    if (!doc_loaded) return;
    layout.auto_fit_width = FALSE;
    double cur_pct = zoom_raw_to_pct(zoom);
    int next_pct = ZOOM_STEPS_PCT[0];
    for (int i = ZOOM_STEPS_COUNT - 1; i >= 0; i--) {
        if (ZOOM_STEPS_PCT[i] < cur_pct - 0.5) { next_pct = ZOOM_STEPS_PCT[i]; break; }
    }
    set_zoom_at_view_center(this, zoom_pct_to_raw(next_pct));
}

static gboolean compute_fit_width_zoom(Tab *tab, int page_no, float *out_z) {

    if (!tab->pages || page_no < 0 || page_no >= tab->page_count) return FALSE;
    int vw = gtk_widget_get_width(tab->ui.scrolled);
    if (vw <= 0) return FALSE;
    const double margin = 24;
    double disp_w, disp_h;
    rotated_page_size(tab->rotation, tab->pages[page_no].w_pt, tab->pages[page_no].h_pt, &disp_w, &disp_h);
    double content_w_pt = disp_w;
    double gap_px = 0;
    if (tab->layout.dual_mode && page_no + 1 < tab->page_count) {
        rotated_page_size(tab->rotation, tab->pages[page_no + 1].w_pt, tab->pages[page_no + 1].h_pt, &disp_w, &disp_h);
        content_w_pt += disp_w;
        gap_px = tab_page_gap_h(tab);
    }
    *out_z = (float)((vw - margin - gap_px) / content_w_pt);
    return TRUE;
}

static gboolean center_row_horizontally(Tab *tab, int page_no) {
    GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));
    int cols = tab->layout.dual_mode ? 2 : 1;
    int last = page_no - (page_no % cols) + cols - 1;
    if (last >= tab->page_count) last = tab->page_count - 1;
    double row_x0 = tab->pages[page_no].x_offset;
    double row_x1 = tab->pages[last].x_offset + tab->pages[last].w_px;
    double page_size = gtk_adjustment_get_page_size(hadj);

    if (tab->layout.canvas_w <= page_size) { gtk_adjustment_set_value(hadj, 0); return TRUE; }
    double target = (row_x0 + row_x1) / 2.0 - page_size / 2.0;
    if (target < 0) target = 0;
    gtk_adjustment_set_value(hadj, target);
    return fabs(gtk_adjustment_get_value(hadj) - target) < 0.5;
}

struct CenterRowRetry { Tab *tab; int page_no; int frames_left; };
static gboolean center_row_tick(GtkWidget *w, GdkFrameClock *clock, gpointer data) {
    (void)w; (void)clock;
    CenterRowRetry *r = (CenterRowRetry *)data;
    if (!r->tab->doc_loaded || r->page_no >= r->tab->page_count) return G_SOURCE_REMOVE;
    if (center_row_horizontally(r->tab, r->page_no) || --r->frames_left <= 0) return G_SOURCE_REMOVE;
    return G_SOURCE_CONTINUE;
}

#ifdef PDFVIEWER_WITH_SESSION

static gboolean restore_scroll_once(Tab *tab, int page_no, double y_pt, double x_pt) {
    if (!tab->doc_loaded || !tab->pages || page_no < 0 || page_no >= tab->page_count) return TRUE;

    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));
    double vtarget = tab->pages[page_no].y_offset + y_pt * tab->zoom;
    if (vtarget < 0) vtarget = 0;
    gtk_adjustment_set_value(vadj, vtarget);

    double vgot = gtk_adjustment_get_value(vadj);
    gboolean vok = fabs(vgot - vtarget) < 1.0;

    GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));
    double hpage = gtk_adjustment_get_page_size(hadj);
    gboolean hok;
    double htarget = 0, hgot = 0;
    if (tab->layout.canvas_w <= hpage) {
        gtk_adjustment_set_value(hadj, 0);
        hok = TRUE;
    } else {
        htarget = tab->pages[page_no].x_offset + x_pt * tab->zoom;
        if (htarget < 0) htarget = 0;
        gtk_adjustment_set_value(hadj, htarget);
        hgot = gtk_adjustment_get_value(hadj);
        hok = fabs(hgot - htarget) < 1.0;
    }

    return vok && hok;
}

static void log_restore_scroll_ranges(Tab *tab, [[maybe_unused]] int page_no) {
    [[maybe_unused]] GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));
    [[maybe_unused]] GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));
    LOG_UI("restore scroll ranges: doc=%d page=%d v(value=%.1f upper=%.1f page=%.1f) "
           "h(value=%.1f upper=%.1f page=%.1f) canvas=%.0fx%.0f",
           tab->doc_id, page_no,
           gtk_adjustment_get_value(vadj), gtk_adjustment_get_upper(vadj),
           gtk_adjustment_get_page_size(vadj),
           gtk_adjustment_get_value(hadj), gtk_adjustment_get_upper(hadj),
           gtk_adjustment_get_page_size(hadj), tab->layout.canvas_w, tab->layout.canvas_h);
}

#define RESTORE_SCROLL_MAX_FRAMES 10

struct RestoreScrollRetry { Tab *tab; int page_no; double y_pt; double x_pt; int frames_left; };
static gboolean restore_scroll_tick(GtkWidget *w, GdkFrameClock *clock, gpointer data) {
    (void)w; (void)clock;
    RestoreScrollRetry *r = (RestoreScrollRetry *)data;
    if (restore_scroll_once(r->tab, r->page_no, r->y_pt, r->x_pt)) {
        LOG_UI("restore scroll: doc=%d page=%d applied after %d frames",
               r->tab->doc_id, r->page_no, RESTORE_SCROLL_MAX_FRAMES + 1 - r->frames_left);
        return G_SOURCE_REMOVE;
    }
    if (--r->frames_left <= 0) {

        LOG_UI("restore scroll: doc=%d page=%d not applied after %d frames",
               r->tab->doc_id, r->page_no, RESTORE_SCROLL_MAX_FRAMES);
        log_restore_scroll_ranges(r->tab, r->page_no);
        return G_SOURCE_REMOVE;
    }
    return G_SOURCE_CONTINUE;
}

void Tab::restoreScroll(int page_no, double y_pt, double x_pt) {
    if (restore_scroll_once(this, page_no, y_pt, x_pt)) return;

    RestoreScrollRetry *r = g_new(RestoreScrollRetry, 1);
    *r = RestoreScrollRetry{ this, page_no, y_pt, x_pt, RESTORE_SCROLL_MAX_FRAMES };
    gtk_widget_add_tick_callback(ui.scrolled, restore_scroll_tick, r, g_free);
}
#endif

void Tab::fitWidth() {
    if (!doc_loaded) return;
    int page_no = currentTopPage();
    float z;
    if (!compute_fit_width_zoom(this, page_no, &z)) return;
    LOG_UI("fit-width, doc=%d page=%d viewport_w=%d -> zoom=%.3f",
           doc_id, page_no, gtk_widget_get_width(ui.scrolled), z);
    layout.auto_fit_width = TRUE;
    layout.fitted_viewport_w = gtk_widget_get_width(ui.scrolled);
    setZoom(z);
    if (!center_row_horizontally(this, page_no)) {
        CenterRowRetry *r = g_new(CenterRowRetry, 1);
        *r = CenterRowRetry{ this, page_no, 5 };
        gtk_widget_add_tick_callback(ui.scrolled, center_row_tick, r, g_free);
    }
}

void Tab::previewFitWidth() {
    if (!doc_loaded) return;
    int page_no = currentTopPage();
    float z;
    if (!compute_fit_width_zoom(this, page_no, &z)) return;
    layout.fitted_viewport_w = gtk_widget_get_width(ui.scrolled);
    if (z < MIN_ZOOM) z = MIN_ZOOM;
    if (z > MAX_ZOOM) z = MAX_ZOOM;
    if (layout.max_page_dim_pt * z > MAX_PAGE_RENDER_PX) z = (float)(MAX_PAGE_RENDER_PX / layout.max_page_dim_pt);
    if (z == zoom) return;

    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    double old_offset = gtk_adjustment_get_value(vadj) - pages[page_no].y_offset;
    double old_zoom = zoom;
    zoom = z;
    zoom_render_dirty = TRUE;
    relayout();
    double scale = zoom / old_zoom;
    gtk_adjustment_set_value(vadj, pages[page_no].y_offset + old_offset * scale);
    gtk_widget_queue_draw(ui.drawing_area);
}

void Tab::fitPage() {
    if (!doc_loaded) return;
    int page_no = currentTopPage();
    if (!pages || page_no < 0 || page_no >= page_count) return;
    int vw = gtk_widget_get_width(ui.scrolled);
    int vh = gtk_widget_get_height(ui.scrolled);
    if (vw <= 0 || vh <= 0) return;
    const double margin = 24;
    double content_w_pt, content_h_pt;
    rotated_page_size(rotation, pages[page_no].w_pt, pages[page_no].h_pt, &content_w_pt, &content_h_pt);
    double gap_px = 0;
    if (layout.dual_mode && page_no + 1 < page_count) {
        double disp_w, disp_h;
        rotated_page_size(rotation, pages[page_no + 1].w_pt, pages[page_no + 1].h_pt, &disp_w, &disp_h);
        content_w_pt += disp_w;
        if (disp_h > content_h_pt) content_h_pt = disp_h;
        gap_px = tab_page_gap_h(this);
    }
    float zw = (float)((vw - margin - gap_px) / content_w_pt);
    float zh = (float)((vh - margin) / content_h_pt);
    float z = zw < zh ? zw : zh;
    LOG_UI("user interaction: fit-page, doc=%d page=%d viewport=%dx%d -> zoom=%.3f",
           doc_id, page_no, vw, vh, z);
    layout.auto_fit_width = FALSE;
    setZoom(z);

    smoothScrollTo(pages[page_no].y_offset);
}

void Tab::setContinuousMode(gboolean continuous) {
    if (!doc_loaded || page_count <= 0 || layout.continuous_mode == continuous) return;
    LOG_UI("user interaction: Settings > Continuous mode = %s, doc=%d", continuous ? "on" : "off", doc_id);
    int anchor_page = currentTopPage();
    layout.continuous_mode = continuous;
    if (!continuous) {
        int cols = layout.dual_mode ? 2 : 1;
        layout.current_row_start = anchor_page - (anchor_page % cols);
    }
    relayout();
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    gtk_adjustment_set_value(vadj, continuous ? pages[anchor_page].y_offset : 0);
    ensureVisiblePagesRendered();
    gtk_widget_queue_draw(ui.drawing_area);
}

void Tab::setDualMode(gboolean dual) {
    if (!doc_loaded || page_count <= 0 || layout.dual_mode == dual) return;
    LOG_UI("user interaction: Settings > Dual = %s, doc=%d", dual ? "on" : "off", doc_id);
    int anchor_page = currentTopPage();
    layout.dual_mode = dual;
    if (!layout.continuous_mode) {
        int cols = dual ? 2 : 1;
        layout.current_row_start = anchor_page - (anchor_page % cols);
    }
    relayout();
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    gtk_adjustment_set_value(vadj, layout.continuous_mode ? pages[anchor_page].y_offset : 0);

    int cols = dual ? 2 : 1;
    int row_start = anchor_page - (anchor_page % cols);
    if (!center_row_horizontally(this, row_start)) {
        CenterRowRetry *r = g_new(CenterRowRetry, 1);
        *r = CenterRowRetry{ this, row_start, 5 };
        gtk_widget_add_tick_callback(ui.scrolled, center_row_tick, r, g_free);
    }
    ensureVisiblePagesRendered();
    gtk_widget_queue_draw(ui.drawing_area);
}

void Tab::setRotation(int new_rotation) {
    if (!doc_loaded || page_count <= 0) return;
    new_rotation &= 3;
    if (new_rotation == rotation) return;
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    int anchor_page = currentTopPage();
    rotation = new_rotation;
    generation++;
    for (int i = 0; i < page_count; i++) {
        pages[i].pending = FALSE;
        pages[i].urgent_requested = FALSE;
    }
    relayout();
    gtk_adjustment_set_value(vadj, layout.continuous_mode ? pages[anchor_page].y_offset : 0);
    LOG_UI("user interaction: Settings > Rotate, rotation = %d degrees, doc=%d", rotation * 90, doc_id);
    ensureVisiblePagesRendered();
    gtk_widget_queue_draw(ui.drawing_area);
}

void Tab::applyPageGap() {
    if (!doc_loaded || !pages || page_count <= 0) return;
    GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    double vx = gtk_adjustment_get_page_size(hadj) / 2.0;
    double vy = gtk_adjustment_get_page_size(vadj) / 2.0;
    ZoomAnchor anchor = zoomAnchorAt(vx, vy);
    relayout();
    applyZoomAnchor(anchor, vx, vy);
    ensureVisiblePagesRendered();
    gtk_widget_queue_draw(ui.drawing_area);
}

void Tab::rotateLeft() { setRotation(rotation - 1); }
void Tab::rotateRight() { setRotation(rotation + 1); }

#define RESIZE_DEBOUNCE_MS 200
static gboolean on_resize_debounce_fire(gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    tab->layout.resize_debounce_id = 0;
    if (tab->doc_loaded && tab->layout.auto_fit_width) tab->fitWidth();
    return G_SOURCE_REMOVE;
}

static gboolean on_viewport_width_tick(GtkWidget *w, GdkFrameClock *clock, gpointer user_data) {
    (void)w; (void)clock;
    Tab *tab = (Tab *)user_data;
    tab->layout.width_tick_id = 0;
    if (!tab->doc_loaded || !tab->layout.auto_fit_width) {
        tab->layout.resize_fit_immediately = FALSE;
        return G_SOURCE_REMOVE;
    }
    int vw = gtk_widget_get_width(tab->ui.scrolled);
    if (vw == tab->layout.fitted_viewport_w && !tab->layout.resize_fit_immediately) {

        return G_SOURCE_REMOVE;
    }
    if (tab->layout.resize_debounce_id) g_source_remove(tab->layout.resize_debounce_id);
    tab->layout.resize_debounce_id = 0;
    if (tab->layout.resize_fit_immediately) {

        tab->layout.resize_fit_immediately = FALSE;
        tab->fitWidth();
        return G_SOURCE_REMOVE;
    }
    tab->previewFitWidth();
    tab->layout.resize_debounce_id = g_timeout_add(RESIZE_DEBOUNCE_MS, on_resize_debounce_fire, tab);
    return G_SOURCE_REMOVE;
}

void on_viewport_width_changed(GtkAdjustment *hadj, GParamSpec *pspec, gpointer user_data) {
    (void)hadj; (void)pspec;
    Tab *tab = (Tab *)user_data;
    if (tab->doc_loaded && tab->layout.fit_page_pending && gtk_widget_get_height(tab->ui.scrolled) > 0) {
        tab->layout.fit_page_pending = FALSE;
        tab->fitPage();
        return;
    }
    if (!tab->doc_loaded || !tab->layout.auto_fit_width) {
        tab->layout.resize_fit_immediately = FALSE;
        return;
    }

    if (!tab->layout.width_tick_id)
        tab->layout.width_tick_id = gtk_widget_add_tick_callback(tab->ui.scrolled, on_viewport_width_tick, tab, NULL);
}

void on_viewport_height_changed(GtkAdjustment *vadj, GParamSpec *pspec, gpointer user_data) {
    (void)vadj; (void)pspec;
    Tab *tab = (Tab *)user_data;
    if (!tab->doc_loaded) return;
    tab->ensureVisiblePagesRendered();
}
