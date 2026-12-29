#include "tab_layout.h"
#ifdef PDFVIEWER_WITH_SESSION
#include "../app/doc_state.h"
#endif

#include <cmath>
#include <algorithm>

#include "../core/types.h"
#include "../core/tab_full.h"
#include "../app/app_state.h"
#include "../core/job.h"
#include "../core/constants.h"
#include "../core/app_log.h"
#include "../render3d/gl3d.h"
#include "../worker/worker_globals.h"
#include "annot_page_space.h"
#ifdef PDFVIEWER_WITH_ORGANIZE
#include "organize.h"
#endif

void rotate_page_point(int rotation, double pw, double ph, double x, double y, double *out_x, double *out_y) {
    annot_ps_rotate(rotation, pw, ph, x, y, out_x, out_y);
}

void unrotate_page_point(int rotation, double pw, double ph, double x, double y, double *out_x, double *out_y) {
    annot_ps_unrotate(rotation, pw, ph, x, y, out_x, out_y);
}

void rotated_page_size(int rotation, double pw, double ph, double *out_w, double *out_h) {
    if (rotation & 1) { *out_w = ph; *out_h = pw; }
    else              { *out_w = pw; *out_h = ph; }
}

void rotate_page_rect(int rotation, double pw, double ph,
                       double x0, double y0, double x1, double y1,
                       double *out_x0, double *out_y0, double *out_x1, double *out_y1) {
    double rx0, ry0, rx1, ry1;
    rotate_page_point(rotation, pw, ph, x0, y0, &rx0, &ry0);
    rotate_page_point(rotation, pw, ph, x1, y1, &rx1, &ry1);
    *out_x0 = fmin(rx0, rx1); *out_x1 = fmax(rx0, rx1);
    *out_y0 = fmin(ry0, ry1); *out_y1 = fmax(ry0, ry1);
}

void Tab::get3DAnnotCanvasRect(int page_no, Annot3DInfo *a, double *ax, double *ay, double *aw, double *ah) {
    PageInfo *p = &pages[page_no];
    double rx0, ry0, rx1, ry1;
    rotate_page_rect(rotation, p->w_pt, p->h_pt, a->x0, a->y0, a->x1, a->y1, &rx0, &ry0, &rx1, &ry1);
    *ax = p->x_offset + rx0 * zoom;
    *ay = p->y_offset + ry0 * zoom;
    *aw = (rx1 - rx0) * zoom;
    *ah = (ry1 - ry0) * zoom;
}

double Tab::annot3dLeftOverflow() const {
    double need = 0;
    if (!pages) return 0;
    for (int i = 0; i < page_count; i++) {
        const PageInfo *p = &pages[i];
        for (int k = 0; k < p->annot3d_count; k++) {
            const Annot3DInfo *a = &p->annots3d[k];
            if (!a->has_orig_rect) continue;
            double rx0, ry0, rx1, ry1;
            rotate_page_rect(rotation, p->w_pt, p->h_pt, a->x0, a->y0, a->x1, a->y1, &rx0, &ry0, &rx1, &ry1);
            double left = p->x_offset - layout.left_extra + rx0 * zoom;
            if (-left > need) need = -left;
        }
    }
    return need;
}

void Tab::reposition3DGlWidgets() {
    if (!pages) return;
    for (int i = 0; i < page_count; i++) {
        PageInfo *p = &pages[i];
        for (int k = 0; k < p->annot3d_count; k++) {
            Annot3DInfo *a = &p->annots3d[k];
            if (!a->gl3d_panel) continue;
            double ax, ay, aw, ah;
            get3DAnnotCanvasRect(i, a, &ax, &ay, &aw, &ah);
            gl3d_panel_reposition(a->gl3d_panel, ax, ay, aw, ah);
        }
    }
}

double tab_page_gap_h(const Tab *tab) {
    return (tab && tab->app) ? (double)CLAMP(tab->app->page_gap_h, 0, PAGE_GAP_MAX) : (double)PAGE_GAP;
}

double tab_page_gap_v(const Tab *tab) {
    return (tab && tab->app) ? (double)CLAMP(tab->app->page_gap_v, 0, PAGE_GAP_MAX) : (double)PAGE_GAP;
}

static double whole_px(double px) {
    return std::ceil(px - 0.001);
}

void Tab::relayout() {
    int cols = layout.dual_mode ? 2 : 1;
    const double gap_h = tab_page_gap_h(this);
    const double gap_v = tab_page_gap_v(this);

    double max_row_w = 0;
    for (int row_start = 0; row_start < page_count; row_start += cols) {
        int row_count = (page_count - row_start < cols) ? (page_count - row_start) : cols;
        double row_w = (row_count - 1) * gap_h;
        for (int c = 0; c < row_count; c++) {
            PageInfo *p = &pages[row_start + c];
            double disp_w, disp_h;
            rotated_page_size(rotation, p->w_pt, p->h_pt, &disp_w, &disp_h);
            p->w_px = disp_w * zoom;
            p->h_px = disp_h * zoom;
            row_w += whole_px(p->w_px);
        }
        if (row_w > max_row_w) max_row_w = row_w;
    }

    double y = 0;
    for (int row_start = 0; row_start < page_count; row_start += cols) {
        int row_count = (page_count - row_start < cols) ? (page_count - row_start) : cols;
        double row_w = (row_count - 1) * gap_h;
        double row_h = 0;
        for (int c = 0; c < row_count; c++) {
            PageInfo *p = &pages[row_start + c];
            row_w += whole_px(p->w_px);
            row_h = fmax(row_h, whole_px(p->h_px));
        }
        double x = std::floor((max_row_w - row_w) / 2.0);
        for (int c = 0; c < row_count; c++) {
            PageInfo *p = &pages[row_start + c];
            p->x_offset = x;
            p->y_offset = y;
            x += whole_px(p->w_px) + gap_h;
        }
        y += row_h + gap_v;
    }

    layout.canvas_w = max_row_w;
    layout.canvas_h = page_count > 0 ? (y - gap_v) : 0;

    layout.left_extra = 0;
    layout.left_extra = std::ceil(annot3dLeftOverflow());
    if (layout.left_extra > 0) {
        for (int i = 0; i < page_count; i++) pages[i].x_offset += layout.left_extra;
        layout.canvas_w += layout.left_extra;
    }

    if (!layout.continuous_mode && page_count > 0) {
        if (layout.current_row_start >= page_count) layout.current_row_start = page_count - 1;
        layout.current_row_start -= layout.current_row_start % cols;
        int row_count = (page_count - layout.current_row_start < cols) ? (page_count - layout.current_row_start) : cols;
        double row_y = pages[layout.current_row_start].y_offset;
        double row_h = 0;
        for (int c = 0; c < row_count; c++) {
            row_h = fmax(row_h, whole_px(pages[layout.current_row_start + c].h_px));
        }
        for (int i = 0; i < page_count; i++) {
            if (i >= layout.current_row_start && i < layout.current_row_start + row_count) pages[i].y_offset -= row_y;
            else pages[i].y_offset = 1e9;
        }
        layout.canvas_h = row_h;
    }

    double requested_h = layout.canvas_h;
    if (requested_h > MAX_CANVAS_HEIGHT_PX) requested_h = MAX_CANVAS_HEIGHT_PX;
    gtk_widget_set_size_request(ui.drawing_area, (int)layout.canvas_w, (int)requested_h);

    LOG_UI("relayout: doc=%d canvas=%.0fx%.0f continuous=%d dual=%d",
           doc_id, layout.canvas_w, layout.canvas_h, layout.continuous_mode, layout.dual_mode);
    reposition3DGlWidgets();

    repositionTextAnnotEditor();

    if (forms.editor) {
        PageInfo *fp = &pages[forms.editor_page];
        FormFieldInfo *f = &fp->form_fields[forms.editor_index];
        double rx0, ry0, rx1, ry1;
        rotate_page_rect(rotation, fp->w_pt, fp->h_pt, f->x0, f->y0, f->x1, f->y1, &rx0, &ry0, &rx1, &ry1);
        gtk_fixed_move(GTK_FIXED(ui.canvas_fixed), forms.editor,
                        fp->x_offset + rx0 * zoom, fp->y_offset + ry0 * zoom);
        double aw = (rx1 - rx0) * zoom;
        double ah = (ry1 - ry0) * zoom;
        gtk_widget_set_size_request(forms.editor, (int)fmax(aw, f->is_multiline ? 40 : 24),
                                    (int)fmax(ah, f->is_multiline ? 36 : 20));
    }
}

int Tab::pageAtY(double y) {
    if (page_count <= 0) return 0;
    if (!layout.continuous_mode) {

        for (int i = 0; i < page_count; i++) {
            if (y < pages[i].y_offset + pages[i].h_px) return i;
        }
        return page_count - 1;
    }

    int low = 0;
    int high = page_count - 1;
    int result = page_count - 1;

    while (low <= high) {
        int mid = low + (high - low) / 2;
        if (y < pages[mid].y_offset + pages[mid].h_px) {
            result = mid;
            high = mid - 1;
        } else {
            low = mid + 1;
        }
    }
    return result;
}

int Tab::pageAt(double x, double y) {
    int i = pageAtY(y);
    if (layout.dual_mode && i + 1 < page_count && pages[i + 1].y_offset == pages[i].y_offset &&
        x >= pages[i + 1].x_offset) {
        return i + 1;
    }
    return i;
}

int Tab::currentTopPage() {

    if (!layout.continuous_mode) return layout.current_row_start;
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    return pageAtY(gtk_adjustment_get_value(vadj));
}

double Tab::pageRenderScale(const PageInfo *p) const {
    if (render_scale <= 1 || p->render_1x) return 1.0;
    double side = fmax(p->w_px, p->h_px);
    if (side * render_scale <= MAX_PAGE_RENDER_PX_HIDPI) return render_scale;
    return fmax(1.0, MAX_PAGE_RENDER_PX_HIDPI / side);
}

void Tab::syncRenderScale() {
    int scale = std::max(1, gtk_widget_get_scale_factor(ui.drawing_area));
    if (scale == render_scale) return;
    LOG_UI("render scale: doc=%d %d -> %d", doc_id, render_scale, scale);
    render_scale = scale;
    generation++;
    for (int i = 0; i < page_count; i++) {
        pages[i].pending = FALSE;
        pages[i].urgent_requested = FALSE;
        pages[i].render_1x = FALSE;
    }
}

void Tab::requestRenderPage(int page_no, gboolean urgent) {
    PageInfo *p = &pages[page_no];
    if (p->pending) {
        if (!urgent || p->urgent_requested) return;
    } else {
        p->pending = TRUE;
    }
    if (urgent) p->urgent_requested = TRUE;
    const double scale = pageRenderScale(p);
    LOG_UI("request render: doc=%d page=%d zoom=%.3f scale=%.2f generation=%u%s",
           doc_id, page_no, zoom, scale, generation, urgent ? " [urgent]" : "");
    Job *job = g_new0(Job, 1);
    job->type = JOB_RENDER;
    job->doc_id = doc_id;
    job->page_no = page_no;
    job->zoom = (float)(zoom * scale);
    job->rotation = rotation;
    job->generation = generation;

    job->hidden_annots = buildHiddenAnnotList(&job->hidden_annot_count);
    app->dropSupersededRender(doc_id, page_no, generation);
    if (urgent) app->pushJobUrgent(job);
    else app->pushJob(job);
}

void Tab::invalidatePageRender(int page_no) {
    if (!pages || page_no < 0 || page_no >= page_count) return;
    PageInfo *p = &pages[page_no];
    p->surface_generation = generation - 1;
    p->pending = FALSE;
    p->urgent_requested = FALSE;
    requestRenderPage(page_no, TRUE);
}

void Tab::invalidateAllPageRenders() {
    if (!pages) return;
    for (int i = 0; i < page_count; i++) {
        pages[i].surface_generation = generation - 1;
        pages[i].pending = FALSE;
        pages[i].urgent_requested = FALSE;
    }

    ensureVisiblePagesRendered();
}

void update_status(App *app) {
    Tab *tab = app->activeTab();
    if (!tab || !tab->doc_loaded) {

        gtk_editable_set_width_chars(GTK_EDITABLE(app->page_entry), 1);
        gtk_editable_set_max_width_chars(GTK_EDITABLE(app->page_entry), 1);
        gtk_editable_set_text(GTK_EDITABLE(app->page_entry), "-");
        gtk_label_set_text(GTK_LABEL(app->page_total_label), "/ -");
        gtk_label_set_text(GTK_LABEL(app->zoom_label), "--%");
        return;
    }
#ifdef PDFVIEWER_WITH_ORGANIZE

    if (organize_view_update_status(app, tab)) return;
#endif
    char label[64];

    int digits = 1;
    for (int n = tab->page_count; n >= 10; n /= 10) digits++;
    gtk_editable_set_width_chars(GTK_EDITABLE(app->page_entry), digits);
    gtk_editable_set_max_width_chars(GTK_EDITABLE(app->page_entry), digits);

    if (!gtk_editable_label_get_editing(GTK_EDITABLE_LABEL(app->page_entry))) {
        snprintf(label, sizeof(label), "%d", tab->currentTopPage() + 1);
        gtk_editable_set_text(GTK_EDITABLE(app->page_entry), label);
    }
    snprintf(label, sizeof(label), "/ %d", tab->page_count);
    gtk_label_set_text(GTK_LABEL(app->page_total_label), label);
    snprintf(label, sizeof(label), "%d%%", (int)(tab->zoom / ZOOM_DPI_SCALE * 100.0f + 0.5f));
    gtk_label_set_text(GTK_LABEL(app->zoom_label), label);

#ifdef PDFVIEWER_WITH_SESSION

    doc_state_capture(tab);
#endif
}

static int prefetch_page_count(double margin_px, double ref_page_h_px, int min_count, int max_count) {

    if (ref_page_h_px < 1.0) ref_page_h_px = 1.0;
    int count = (int)std::ceil(margin_px / ref_page_h_px);
    if (count < min_count) count = min_count;
    if (count > max_count) count = max_count;
    return count;
}

void Tab::ensureVisiblePagesRendered() {
    if (!doc_loaded || page_count == 0) return;
    syncRenderScale();

    int first_visible = 0;
    int last_visible = 0;

    if (layout.continuous_mode) {
        GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
        double scroll_y = vadj ? gtk_adjustment_get_value(vadj) : 0.0;
        double page_size = vadj ? gtk_adjustment_get_page_size(vadj) : 800.0;
        first_visible = pageAtY(scroll_y);
        last_visible = pageAtY(scroll_y + fmax(page_size, 100.0));
    } else {
        first_visible = layout.current_row_start;
        last_visible = layout.current_row_start + (layout.dual_mode ? 1 : 0);
        if (last_visible >= page_count) last_visible = page_count - 1;
    }

    double ref_page_h_px = pages[first_visible].h_px;
    int prefetch_ahead = prefetch_page_count(PREFETCH_MARGIN_AHEAD_PX, ref_page_h_px,
                                              PREFETCH_PAGES_AHEAD_MIN, PREFETCH_PAGES_AHEAD_MAX);
    int prefetch_behind = prefetch_page_count(PREFETCH_MARGIN_BEHIND_PX, ref_page_h_px,
                                               PREFETCH_PAGES_BEHIND_MIN, PREFETCH_PAGES_BEHIND_MAX);

    int prefetch_start = std::max(0, first_visible - prefetch_behind);
    int prefetch_end = std::min(page_count - 1, last_visible + prefetch_ahead);

    Tab *shown = app->activeTab();
    const gboolean background = shown && shown != this;
    if (background) {
        last_visible = first_visible;
        prefetch_start = first_visible;
        prefetch_end = first_visible;
    } else {

        pdf3d_set_focus(doc_id, first_visible);
    }

    GArray *cancelled = app->cancelStaleRenderJobs(doc_id, prefetch_start, prefetch_end);
    for (guint ci = 0; ci < cancelled->len; ci++) {
        int cp = g_array_index(cancelled, int, ci);
        if (cp >= 0 && cp < page_count) {
            pages[cp].pending = FALSE;
            pages[cp].urgent_requested = FALSE;
        }
    }
    g_array_free(cancelled, TRUE);

    if (app->low_memory_mode) {
        releasePageSurfacesOutside(std::max(0, prefetch_start - CACHE_KEEP_MARGIN_PAGES),
                                   std::min(page_count - 1, prefetch_end + CACHE_KEEP_MARGIN_PAGES));
    }

    if (render_scale > 1) trimPageSurfaces(prefetch_start, prefetch_end);

    for (int i = first_visible; i <= last_visible && i < page_count; i++) {
        PageInfo *p = &pages[i];
        if (p->surface && p->surface_generation == generation) continue;
        requestRenderPage(i, !background);
    }

    for (int i = last_visible + 1; i <= prefetch_end; i++) {
        PageInfo *p = &pages[i];
        if ((p->surface && p->surface_generation == generation) || p->pending) continue;
        requestRenderPage(i);
    }

    for (int i = first_visible - 1; i >= prefetch_start; i--) {
        PageInfo *p = &pages[i];
        if ((p->surface && p->surface_generation == generation) || p->pending) continue;
        requestRenderPage(i);
    }

    update_status(app);
}

void Tab::releasePageSurfacesOutside(int keep_lo, int keep_hi) {
    if (!pages) return;
    int freed = 0;
    for (int i = 0; i < page_count; i++) {
        if (i >= keep_lo && i <= keep_hi) continue;

        if (i == forms.editor_page) continue;
        if (!pages[i].surface) continue;
        cairo_surface_destroy(pages[i].surface);
        pages[i].surface = NULL;
        freed++;
    }
    if (freed > 0)
        LOG_UI("page cache: freed %d surfaces outside [%d,%d] (doc=%d)",
               freed, keep_lo, keep_hi, doc_id);
}

static size_t surface_bytes(cairo_surface_t *s) {
    return s ? (size_t)cairo_image_surface_get_stride(s) * (size_t)cairo_image_surface_get_height(s) : 0;
}

void Tab::trimPageSurfaces(int keep_lo, int keep_hi) {
    if (!pages) return;
    size_t total = estimateMemoryBytes();
    int lo = 0, hi = page_count - 1, freed = 0;
    while (total > HIDPI_CACHE_MAX_BYTES && (lo < keep_lo || hi > keep_hi)) {
        int i = keep_lo - lo >= hi - keep_hi ? lo++ : hi--;
        if (!pages[i].surface || i == forms.editor_page) continue;
        total -= surface_bytes(pages[i].surface);
        cairo_surface_destroy(pages[i].surface);
        pages[i].surface = NULL;
        freed++;
    }
    if (freed > 0)
        LOG_UI("page cache: freed %d far surfaces, %zu MB left (doc=%d)", freed, total >> 20, doc_id);
}

size_t Tab::estimateMemoryBytes() const {
    size_t total = 0;
    if (!pages) return total;
    for (int i = 0; i < page_count; i++) total += surface_bytes(pages[i].surface);
    return total;
}

#define REDRAW_SETTLE_MS 150
static gboolean on_redraw_settle(gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    tab->redraw_settle_id = 0;
    if (!tab->doc_loaded || !tab->pages || !tab->ui.drawing_area) return G_SOURCE_REMOVE;
    gtk_widget_queue_draw(tab->ui.drawing_area);
    tab->ensureVisiblePagesRendered();
    return G_SOURCE_REMOVE;
}

void tab_arm_redraw_settle(Tab *tab) {
    if (tab->redraw_settle_id) g_source_remove(tab->redraw_settle_id);
    tab->redraw_settle_id = g_timeout_add(REDRAW_SETTLE_MS, on_redraw_settle, tab);
}

void on_scroll_changed(GtkAdjustment *vadj, gpointer user_data) {
    (void)vadj;
    Tab *tab = (Tab *)user_data;
    tab_arm_redraw_settle(tab);
    tab->ensureVisiblePagesRendered();

    gtk_widget_queue_draw(tab->ui.drawing_area);
}

void Tab::freePages() {

    g_clear_pointer(&sigs.list, g_free);
    sigs.count = 0;
    sigs.checked = FALSE;

    if (!pages) return;

    closeFieldEditor(FALSE);

    for (guint i = 0; i < ui.gl_3d_widgets->len; i++)
        gl3d_panel_free((Gl3DPanel *)g_ptr_array_index(ui.gl_3d_widgets, i));
    g_ptr_array_set_size(ui.gl_3d_widgets, 0);

    for (int i = 0; i < page_count; i++) {
        if (pages[i].surface) cairo_surface_destroy(pages[i].surface);
        g_free(pages[i].hits);
        g_free(pages[i].text_rects);
        if (pages[i].links) {
            for (int k = 0; k < pages[i].link_count; k++) free_link_info_fields(&pages[i].links[k]);
            g_free(pages[i].links);
        }
        if (pages[i].annots3d) {
            for (int k = 0; k < pages[i].annot3d_count; k++) free_annot3d_fields(&pages[i].annots3d[k]);
            g_free(pages[i].annots3d);
        }
        if (pages[i].form_fields) {
            for (int k = 0; k < pages[i].form_field_count; k++) free_form_field_info(&pages[i].form_fields[k]);
            g_free(pages[i].form_fields);
        }
        g_free(pages[i].images);
    }
    g_free(pages);
    pages = NULL;

    click_link = NULL;
    click_3d_annot = NULL;
    hover_3d_annot = NULL;
    is_orbiting_3d = FALSE;
    click_field_page = -1; click_field_index = -1;
    hover_field_page = -1; hover_field_index = -1;

    clearAllFieldEdits();
    forms.focused_page = -1;
    forms.focused_index = -1;

    free_toc_entries(toc, toc_count);
    toc = NULL;
    toc_count = 0;
}
