#include "tab_selection.h"

#include <stdio.h>
#include <string.h>
#include <glib/gi18n.h>

#include "../core/types.h"
#include "../core/tab_full.h"
#include "../app/app_state.h"
#include "../core/job.h"
#include "../core/result.h"
#include "../core/app_log.h"
#include "../core/document_format.h"
#include "../app/open_failure.h"
#include "tab_layout.h"

static void sel_free_pq(TabTextSel *sel) {
    for (int i = 0; i < sel->pq_count; i++) g_free(sel->pq[i].quads);
    g_free(sel->pq);
    sel->pq = NULL;
    sel->pq_count = sel->pq_cap = 0;
}

void Tab::clearSelection() {
    sel_free_pq(&sel);
    sel.page = -1;
    sel.end_page = -1;
    sel.extending = FALSE;
    sel.whole_doc = FALSE;
    click_link = NULL;
    click_3d_annot = NULL;
    click_field_page = -1;
    click_field_index = -1;
    is_orbiting_3d = FALSE;
    if (ui.drawing_area) gtk_widget_queue_draw(ui.drawing_area);
}

void Tab::canvasPointToPage(int page_no, double cx, double cy, double *out_x, double *out_y) {
    PageInfo *p = &pages[page_no];
    double disp_w, disp_h;
    rotated_page_size(rotation, p->w_pt, p->h_pt, &disp_w, &disp_h);
    double px = (cx - p->x_offset) / zoom;
    double py = (cy - p->y_offset) / zoom;
    if (px < 0) px = 0;
    if (px > disp_w) px = disp_w;
    if (py < 0) py = 0;
    if (py > disp_h) py = disp_h;

    unrotate_page_point(rotation, p->w_pt, p->h_pt, px, py, out_x, out_y);
}

void Tab::canvasPointToPageUnclamped(int page_no, double cx, double cy, double *out_x, double *out_y) {
    PageInfo *p = &pages[page_no];
    double px = (cx - p->x_offset) / zoom;
    double py = (cy - p->y_offset) / zoom;
    unrotate_page_point(rotation, p->w_pt, p->h_pt, px, py, out_x, out_y);
}

void Tab::selOrdered(int *p0, double *x0, double *y0, int *p1, double *x1, double *y1) {

    if (sel.end_page < sel.page) {
        *p0 = sel.end_page; *x0 = sel.bx; *y0 = sel.by;
        *p1 = sel.page;     *x1 = sel.ax; *y1 = sel.ay;
    } else {
        *p0 = sel.page;     *x0 = sel.ax; *y0 = sel.ay;
        *p1 = sel.end_page; *x1 = sel.bx; *y1 = sel.by;
    }
}

gboolean Tab::hasTextSelection() {
    if (sel.page < 0) return FALSE;
    if (sel.end_page != sel.page) return TRUE;
    for (int i = 0; i < sel.pq_count; i++)
        if (sel.pq[i].quad_count > 0) return TRUE;
    return FALSE;
}

static SelPageQuads *sel_find_pq(TabTextSel *sel, int page_no) {
    for (int i = 0; i < sel->pq_count; i++)
        if (sel->pq[i].page == page_no) return &sel->pq[i];
    return NULL;
}

static SelPageQuads *sel_get_pq(TabTextSel *sel, int page_no) {
    SelPageQuads *e = sel_find_pq(sel, page_no);
    if (e) return e;
    if (sel->pq_count == sel->pq_cap) {
        sel->pq_cap = sel->pq_cap ? sel->pq_cap * 2 : 8;
        sel->pq = (SelPageQuads *)g_realloc(sel->pq, sizeof(SelPageQuads) * (size_t)sel->pq_cap);
    }
    e = &sel->pq[sel->pq_count++];
    memset(e, 0, sizeof(*e));
    e->page = page_no;
    return e;
}

const double *Tab::selQuadsForPage(int page_no, int *n) {
    *n = 0;
    if (sel.page < 0) return NULL;
    SelPageQuads *e = sel_find_pq(&sel, page_no);
    if (!e) return NULL;
    *n = e->quad_count;
    return e->quads;
}

static void sel_drop_outside(TabTextSel *sel, int p0, int p1) {
    int w = 0;
    for (int i = 0; i < sel->pq_count; i++) {
        if (sel->pq[i].page < p0 || sel->pq[i].page > p1) { g_free(sel->pq[i].quads); continue; }
        sel->pq[w++] = sel->pq[i];
    }
    sel->pq_count = w;
}

static void sel_push_page_job(Tab *tab, SelPageQuads *e, gboolean snap_words) {
    e->gen = ++tab->sel.generation;
    e->ready = FALSE;
    Job *job = g_new0(Job, 1);
    job->type = JOB_SELECT;
    job->doc_id = tab->doc_id;
    job->page_no = e->page;
    job->sel_span = e->span;
    job->sel_ax = e->ax; job->sel_ay = e->ay;
    job->sel_bx = e->bx; job->sel_by = e->by;
    job->sel_generation = e->gen;
    job->sel_snap_words = snap_words;
    tab->app->pushJob(job);
}

int Tab::selSpanForPage(int page_no) {
    if (sel.whole_doc) return SEL_SPAN_WHOLE;
    return sel_span_for_page(page_no, MIN(sel.page, sel.end_page), MAX(sel.page, sel.end_page));
}

void Tab::ensureSelPage(int page_no, gboolean force) {
    if (sel.page < 0 || page_no < 0 || page_no >= page_count) return;
    int p0, p1; double x0, y0, x1, y1;
    selOrdered(&p0, &x0, &y0, &p1, &x1, &y1);
    if (page_no < p0 || page_no > p1) return;

    int span = selSpanForPage(page_no);
    double ax = 0, ay = 0, bx = 0, by = 0;
    if (span == SEL_SPAN_PAIR) { ax = sel.ax; ay = sel.ay; bx = sel.bx; by = sel.by; }
    else if (span == SEL_SPAN_TO_END) { ax = x0; ay = y0; }
    else if (span == SEL_SPAN_FROM_START) { bx = x1; by = y1; }

    SelPageQuads *e = sel_find_pq(&sel, page_no);
    if (e && !force && e->span == span && e->ax == ax && e->ay == ay && e->bx == bx && e->by == by) return;
    if (!e) e = sel_get_pq(&sel, page_no);
    e->span = span;
    e->ax = ax; e->ay = ay; e->bx = bx; e->by = by;
    sel_push_page_job(this, e, FALSE);
}

#define SELECT_THROTTLE_US 20000
void Tab::requestSelectUpdate(gboolean force) {
    if (sel.page < 0) return;
    gint64 now = g_get_monotonic_time();
    if (!force && now - sel.last_request_us < SELECT_THROTTLE_US) return;
    sel.last_request_us = now;

    int p0, p1; double x0, y0, x1, y1;
    selOrdered(&p0, &x0, &y0, &p1, &x1, &y1);
    sel_drop_outside(&sel, p0, p1);
    ensureSelPage(p0, FALSE);
    if (p1 != p0) ensureSelPage(p1, FALSE);

    for (int i = 0; i < sel.pq_count; i++) {
        int pg = sel.pq[i].page;
        if (pg != p0 && pg != p1) ensureSelPage(pg, FALSE);
    }
    if (ui.drawing_area) gtk_widget_queue_draw(ui.drawing_area);
}

void Tab::setSelFocusAtCanvas(double cx, double cy) {
    if (sel.page < 0 || page_count <= 0) return;
    int pg = pageAt(cx, cy);
    if (pg < 0 || pg >= page_count) return;

    if (!layout.continuous_mode && pages[pg].y_offset >= 1e8) pg = sel.end_page;
    sel.whole_doc = FALSE;
    sel.end_page = pg;
    canvasPointToPage(pg, cx, cy, &sel.bx, &sel.by);
}

gboolean Tab::selAllPagesReady() {
    if (sel.page < 0) return FALSE;
    int p0, p1; double x0, y0, x1, y1;
    selOrdered(&p0, &x0, &y0, &p1, &x1, &y1);
    for (int pg = p0; pg <= p1; pg++) {
        SelPageQuads *e = sel_find_pq(&sel, pg);
        if (!e || !e->ready || e->span != selSpanForPage(pg)) return FALSE;
    }
    return TRUE;
}

void sel_range_sync_status(App *app) {
    if (!app || !app->loading_label) return;
    if (app->loading_doc_id >= 0) return;
    Tab *tab = app->activeTab();
    SelRangeJob *rj = tab ? tab->sel.range : NULL;
    if (rj && rj->done > 0) {
        char label[96];
        snprintf(label, sizeof(label), rj->copy ? _("Copying text %d%% (%d/%d)") : _("Applying to text %d%% (%d/%d)"),
                 rj->done * 100 / rj->total, rj->done, rj->total);
        gtk_label_set_text(GTK_LABEL(app->loading_label), label);
        gtk_widget_set_visible(app->loading_label, TRUE);
        if (app->repair_label) gtk_widget_set_visible(app->repair_label, FALSE);
        app->sel_progress_on = TRUE;
    } else if (app->sel_progress_on) {
        gtk_widget_set_visible(app->loading_label, FALSE);
        app->sel_progress_on = FALSE;
        open_failure_sync_status(app);
    }
}

void Tab::freeSelRange() {
    SelRangeJob *rj = sel.range;
    if (!rj) return;
    if (rj->text) g_string_free(rj->text, TRUE);
    if (rj->pages) g_array_free(rj->pages, TRUE);
    if (rj->counts) g_array_free(rj->counts, TRUE);
    if (rj->quads) g_array_free(rj->quads, TRUE);
    g_free(rj);
    sel.range = NULL;
}

static void sel_range_push(Tab *tab, int start) {
    SelRangeJob *rj = tab->sel.range;
    Job *job = g_new0(Job, 1);
    job->type = rj->copy ? JOB_COPY : JOB_SELECT;
    job->doc_id = tab->doc_id;
    job->page_no = start;
    job->sel_range_first = rj->p0;
    job->sel_end_page = rj->p1;
    job->sel_ax = rj->x0; job->sel_ay = rj->y0;
    job->sel_bx = rj->x1; job->sel_by = rj->y1;
    job->sel_all = rj->all;
    job->sel_action = rj->copy ? SEL_ACTION_NONE : rj->action;
    job->sel_action_kind = rj->kind;
    job->sel_generation = rj->gen;
    tab->app->pushJob(job);
}

void Tab::startSelRange(gboolean copy, int action, int kind) {
    if (!hasTextSelection()) return;
    freeSelRange();
    sel_range_sync_status(app);
    SelRangeJob *rj = g_new0(SelRangeJob, 1);
    selOrdered(&rj->p0, &rj->x0, &rj->y0, &rj->p1, &rj->x1, &rj->y1);
    rj->copy = copy;
    rj->action = action;
    rj->kind = kind;
    rj->all = sel.whole_doc;
    rj->gen = ++sel.generation;
    if (copy) rj->text = g_string_new(NULL);
    else {
        rj->pages = g_array_new(FALSE, FALSE, sizeof(int));
        rj->counts = g_array_new(FALSE, FALSE, sizeof(int));
        rj->quads = g_array_new(FALSE, FALSE, sizeof(double));
    }
    sel.range = rj;
    LOG_UI("user interaction: %s over pages %d-%d, doc=%d", copy ? "copy selection" : "selection action",
           rj->p0, rj->p1, doc_id);
    sel_range_push(this, rj->p0);
}

void Tab::selRangeChunkDone(Result *r) {
    SelRangeJob *rj = sel.range;
    if (!rj || r->sel_generation != rj->gen) return;
    if (rj->copy) {
        if (r->copied_text && *r->copied_text) {
            GString *t = rj->text;
            if (t->len > 0 && t->str[t->len - 1] != '\n') g_string_append_c(t, '\n');
            g_string_append(t, r->copied_text);
        }
    } else {
        g_array_append_vals(rj->pages, r->sel_range_pages, (guint)r->sel_range_n);
        g_array_append_vals(rj->counts, r->sel_range_counts, (guint)r->sel_range_n);
        g_array_append_vals(rj->quads, r->sel_quads, (guint)r->sel_quad_count * 4);
    }

    if (r->sel_chunk_end < rj->p1 && r->sel_chunk_end >= rj->p0) {
        rj->done = r->sel_chunk_end - rj->p0 + 1;
        rj->total = rj->p1 - rj->p0 + 1;
        sel_range_sync_status(app);
        sel_range_push(this, r->sel_chunk_end + 1);
        return;
    }

    if (rj->copy) {
        if (rj->text->len > 0) {
            GdkClipboard *clipboard = gdk_display_get_clipboard(gtk_widget_get_display(app->window));
            gdk_clipboard_set_text(clipboard, rj->text->str);
            LOG_UI("copied %zu chars to clipboard from doc=%d, pages %d-%d", rj->text->len, doc_id, rj->p0, rj->p1);
        } else {
            LOG_UI("copy produced no text: doc=%d", doc_id);
        }
    } else {
        gboolean ok = TRUE;
        for (guint i = 0; i < rj->pages->len; i++) {
            int pg = g_array_index(rj->pages, int, i);
            if (pg < 0 || pg >= page_count) ok = FALSE;
        }
        if (ok)
            applySelAction(rj->action, rj->kind, (int)rj->pages->len, (const int *)rj->pages->data,
                           (const int *)rj->counts->data, (const double *)rj->quads->data);
    }
    freeSelRange();
    sel_range_sync_status(app);
}

gboolean Tab::selectAllText() {
    if (!doc_loaded || page_count <= 0 || !format_supports(format, FEATURE_TEXT_SELECTION)) return FALSE;
    clearSelection();
    sel.whole_doc = TRUE;
    sel.page = 0;
    sel.end_page = page_count - 1;

    sel.ax = sel.ay = 0;
    sel.bx = pages[page_count - 1].w_pt;
    sel.by = pages[page_count - 1].h_pt;
    requestSelectUpdate(TRUE);
    LOG_UI("user interaction: select all text (Ctrl+A), doc=%d, %d pages", doc_id, page_count);
    return TRUE;
}

#define SEL_SCROLL_ZONE 40.0
#define SEL_SCROLL_MAX 30.0

static gboolean sel_autoscroll_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer user_data) {
    (void)clock;
    Tab *tab = (Tab *)user_data;
    if (!tab->sel.active || !tab->ui.scrolled) { tab->sel.scroll_tick_id = 0; return G_SOURCE_REMOVE; }
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));
    GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));
    double h = gtk_widget_get_height(widget);
    double vy = tab->sel.ptr_vy;
    double dy = 0;
    if (vy < SEL_SCROLL_ZONE) dy = -SEL_SCROLL_MAX * MIN(1.0, (SEL_SCROLL_ZONE - vy) / SEL_SCROLL_ZONE);
    else if (vy > h - SEL_SCROLL_ZONE) dy = SEL_SCROLL_MAX * MIN(1.0, (vy - (h - SEL_SCROLL_ZONE)) / SEL_SCROLL_ZONE);
    if (dy != 0) {
        double before = gtk_adjustment_get_value(vadj);
        gtk_adjustment_set_value(vadj, before + dy);
        if (gtk_adjustment_get_value(vadj) != before) {
            tab->setSelFocusAtCanvas(tab->sel.ptr_vx + gtk_adjustment_get_value(hadj),
                                     tab->sel.ptr_vy + gtk_adjustment_get_value(vadj));
            tab->requestSelectUpdate(FALSE);
        }
    }
    return G_SOURCE_CONTINUE;
}

void Tab::startSelAutoscroll() {
    if (sel.scroll_tick_id || !ui.scrolled) return;
    sel.scroll_tick_id = gtk_widget_add_tick_callback(ui.scrolled, sel_autoscroll_tick, this, NULL);
}

void Tab::stopSelAutoscroll() {
    if (sel.scroll_tick_id && ui.scrolled) gtk_widget_remove_tick_callback(ui.scrolled, sel.scroll_tick_id);
    sel.scroll_tick_id = 0;
}

void Tab::selectWordAt(double cx, double cy) {
    clearSelection();
    int page_no = pageAt(cx, cy);
    if (page_no < 0 || page_no >= page_count) return;
    double px, py;
    canvasPointToPage(page_no, cx, cy, &px, &py);
    if (pages[page_no].text_rects_loaded && !pages[page_no].hasSelectableTextAt(px, py)) return;

    sel.page = sel.end_page = page_no;
    sel.ax = sel.bx = px;
    sel.ay = sel.by = py;
    sel.last_request_us = g_get_monotonic_time();
    SelPageQuads *e = sel_get_pq(&sel, page_no);
    e->span = SEL_SPAN_PAIR;
    e->ax = e->bx = px;
    e->ay = e->by = py;
    sel_push_page_job(this, e, TRUE);
    LOG_UI("user interaction: double-click word select, doc=%d page=%d", doc_id, sel.page);
}

int Tab::linkedTextAt(int page_no, double px, double py) {
    for (int i = (int)annots.text_annots->len - 1; i >= 0; i--) {
        const TextAnnot *t = (const TextAnnot *)g_ptr_array_index(annots.text_annots, i);
        if (t->page_no != page_no || !t->link_uri) continue;

        double cx = (t->x0 + t->x1) / 2.0, cy = (t->y0 + t->y1) / 2.0;
        double co = cos(-t->rotation), si = sin(-t->rotation);
        double qx = cx + (px - cx) * co - (py - cy) * si, qy = cy + (px - cx) * si + (py - cy) * co;
        if (qx >= t->x0 && qx <= t->x1 && qy >= t->y0 && qy <= t->y1) return i;
    }
    return -1;
}

LinkInfo *Tab::annotLinkInfo(int index) {
    if (index < 0 || index >= (int)annots.text_annots->len) return NULL;
    const TextAnnot *t = (const TextAnnot *)g_ptr_array_index(annots.text_annots, index);
    if (!t->link_uri) return NULL;
    g_free(annot_link_hit.url);
    annot_link_hit = LinkInfo{};
    annot_link_hit.x0 = t->x0; annot_link_hit.y0 = t->y0;
    annot_link_hit.x1 = t->x1; annot_link_hit.y1 = t->y1;
    annot_link_hit.is_external = TRUE;
    annot_link_hit.url = g_strdup(t->link_uri);
    annot_link_hit.target_page = -1;
    return &annot_link_hit;
}

void Tab::openAnnotLink(int index) {
    if (LinkInfo *link = annotLinkInfo(index)) followLink(link);
}

LinkInfo *Tab::findLinkAt(int page_no, double px, double py) {
    if (page_no < 0 || page_no >= page_count) return NULL;
    PageInfo *p = &pages[page_no];

    int linked = linkedTextAt(page_no, px, py);
    if (linked >= 0) return annotLinkInfo(linked);
    for (int i = 0; i < p->link_count; i++) {
        LinkInfo *l = &p->links[i];
        double x0 = l->x0 < l->x1 ? l->x0 : l->x1, x1 = l->x0 < l->x1 ? l->x1 : l->x0;
        double y0 = l->y0 < l->y1 ? l->y0 : l->y1, y1 = l->y0 < l->y1 ? l->y1 : l->y0;
        if (px >= x0 && px <= x1 && py >= y0 && py <= y1) return l;
    }
    return NULL;
}

Annot3DInfo *Tab::find3DAnnotAt(int page_no, double px, double py) {
    if (page_no < 0 || page_no >= page_count) return NULL;
    PageInfo *p = &pages[page_no];
    for (int i = 0; i < p->annot3d_count; i++) {
        Annot3DInfo *a = &p->annots3d[i];
        double x0 = a->x0 < a->x1 ? a->x0 : a->x1, x1 = a->x0 < a->x1 ? a->x1 : a->x0;
        double y0 = a->y0 < a->y1 ? a->y0 : a->y1, y1 = a->y0 < a->y1 ? a->y1 : a->y0;
        if (px >= x0 && px <= x1 && py >= y0 && py <= y1) return a;
    }
    return NULL;
}
