#include "../core/tab.h"

#include "../core/tab_full.h"
#include "../core/document_format.h"
#include "../core/app_log.h"
#include "tab_hover.h"
#include "link_actions.h"
#include "../render3d/gl3d.h"
#include "annot3d_resize.h"
#include "tab_layout.h"
#include <math.h>

extern "C" {

int tab_toc_count(const Tab *tab) {
    return tab ? tab->toc_count : 0;
}

TocEntry **tab_toc_entries(const Tab *tab, int *count_out) {
    if (!tab) {
        if (count_out) *count_out = 0;
        return NULL;
    }
    if (count_out) *count_out = tab->toc_count;
    return tab->toc;
}

gboolean tab_toc_open_get(const Tab *tab) {
    return tab && tab->toc_open;
}

void tab_toc_open_set(Tab *tab, gboolean open) {
    if (tab) tab->toc_open = open;
}

const char *tab_search_needle(const Tab *tab) {
    return tab ? tab->search.needle : NULL;
}

gboolean tab_is_searching(const Tab *tab) {
    return tab && tab->search.needle && *tab->search.needle && tab->pages;
}

int tab_search_count_for_entry(const Tab *tab, TocEntry *entry) {
    if (!tab || !entry || !tab->pages || !tab->search.needle || !*tab->search.needle) return 0;
    if (entry->target_page < 0) return 0;

    int total = 0;
    int next_resolvable_page = tab->page_count;
    for (int i = 0; i < tab->toc_count; i++) {
        TocEntry *current = tab->toc[i];
        if (current == entry) {
            int end_page = next_resolvable_page - 1;
            if (end_page < entry->target_page) end_page = entry->target_page;
            if (end_page > tab->page_count - 1) end_page = tab->page_count - 1;
            for (int p = entry->target_page; p <= end_page; p++) total += tab->pages[p].hit_count;
            return total;
        }
    }
    return 0;
}

gboolean tab_is_protected(const Tab *tab) {
    return tab && tab->protected_mode;
}

int tab_page_count(const Tab *tab) {
    return tab ? tab->page_count : 0;
}

int tab_page_hit_count(const Tab *tab, int page_no) {
    if (!tab || !tab->pages || page_no < 0 || page_no >= tab->page_count) return 0;
    return tab->pages[page_no].hit_count;
}

gboolean tab_supports_search(const Tab *tab) {
    return tab && tab->doc_loaded && format_supports(tab->format, FEATURE_SEARCH);
}

gboolean tab_search_done(const Tab *tab) {
    return tab && tab->search.done;
}

gboolean tab_search_case_sensitive(const Tab *tab) {
    return tab && tab->search.case_sensitive;
}

gboolean tab_search_use_regex(const Tab *tab) {
    return tab && tab->search.use_regex;
}

void tab_set_search_case_sensitive(Tab *tab, gboolean enabled) {
    if (tab) tab->search.case_sensitive = enabled;
}

void tab_set_search_use_regex(Tab *tab, gboolean enabled) {
    if (tab) tab->search.use_regex = enabled;
}

gboolean tab_supports_forms(const Tab *tab) {
    return tab && format_supports(tab->format, FEATURE_FORMS);
}

gboolean tab_search_whole_word(const Tab *tab) {
    return tab && tab->search.whole_word;
}

gboolean tab_search_ignore_accents(const Tab *tab) {
    return tab && tab->search.ignore_accents;
}

gboolean tab_search_in_notes(const Tab *tab) {
    return tab && tab->search.in_notes;
}

gboolean tab_search_in_forms(const Tab *tab) {
    return tab && tab->search.in_forms;
}

void tab_set_search_whole_word(Tab *tab, gboolean enabled) {
    if (tab) tab->search.whole_word = enabled;
}

void tab_set_search_ignore_accents(Tab *tab, gboolean enabled) {
    if (tab) tab->search.ignore_accents = enabled;
}

void tab_set_search_in_notes(Tab *tab, gboolean enabled) {
    if (tab) tab->search.in_notes = enabled;
}

void tab_set_search_in_forms(Tab *tab, gboolean enabled) {
    if (tab) tab->search.in_forms = enabled;
}

int tab_total_hits(const Tab *tab) {
    return tab ? tab->search.total_hits : 0;
}

int tab_cur_hit_page(const Tab *tab) {
    return tab ? tab->search.cur_hit_page : -1;
}

int tab_cur_hit_index(const Tab *tab) {
    return tab ? tab->search.cur_hit_index : 0;
}

void tab_start_search(Tab *tab, const char *needle) {
    if (tab) tab->startSearch(needle);
}

void tab_clear_search(Tab *tab) {
    if (tab) tab->clearSearch();
}

ToolbarBarId tab_toolbar_bar_get(const Tab *tab) {
    return tab ? tab->open_toolbar_bar : TOOLBAR_BAR_NONE;
}

void tab_toolbar_bar_set(Tab *tab, ToolbarBarId bar) {
    if (tab) tab->open_toolbar_bar = bar;
}

void tab_goto_adjacent_hit(Tab *tab, int delta) {
    if (tab) tab->gotoAdjacentHit(delta);
}

void tab_mark_resize_fit_immediately(Tab *tab) {
    if (tab) tab->layout.resize_fit_immediately = TRUE;
}

gboolean tab_has_loaded_document(const Tab *tab) {
    return tab && tab->doc_loaded;
}

void tab_open_toc_entry(App *app, Tab *tab, TocEntry *entry, int section_last_page) {
    if (!app || !tab || !entry) return;
    if (tab->protected_mode) {
        LOG_UI("user interaction: TOC entry click ignored (Modalita Protetta), doc=%d", tab->doc_id);
        return;
    }
    if (entry->is_external) {

        link_follow_toc_url(app, tab, entry->url);
    } else if (entry->target_page >= 0 && entry->target_page < tab->page_count) {
        LOG_UI("user interaction: TOC entry clicked, doc=%d -> page=%d", tab->doc_id, entry->target_page);

        if (tab_is_searching(tab)) {
            int last = section_last_page < tab->page_count ? section_last_page : tab->page_count - 1;
            for (int p = entry->target_page; p <= last; p++) {
                if (tab->pages[p].hit_count > 0) { tab->gotoHit(p, 0); return; }
            }
        }
        tab->gotoPageY(entry->target_page, entry->target_y);
    } else {
        LOG_UI("user interaction: TOC entry with unresolved target, doc=%d", tab->doc_id);
    }
}

}

GtkWidget *tab_get_canvas_fixed(Tab *tab) {
    return tab->ui.canvas_fixed;
}

static int annot3d_page_of(Tab *tab, const Annot3DInfo *a) {
    if (!tab || !tab->pages || !a) return -1;
    for (int i = 0; i < tab->page_count; i++) {
        const PageInfo *p = &tab->pages[i];
        if (p->annots3d && a >= p->annots3d && a < p->annots3d + p->annot3d_count) return i;
    }
    return -1;
}

gboolean tab_3d_annot_display_rect(Tab *tab, const Annot3DInfo *a, double out[4]) {
    int pg = annot3d_page_of(tab, a);
    if (pg < 0) return FALSE;
    const PageInfo *p = &tab->pages[pg];
    rotate_page_rect(tab->rotation, p->w_pt, p->h_pt, a->x0, a->y0, a->x1, a->y1, &out[0], &out[1], &out[2], &out[3]);
    return TRUE;
}

gboolean tab_3d_annot_page_origin(Tab *tab, const Annot3DInfo *a, double *x, double *y) {
    int pg = annot3d_page_of(tab, a);
    if (pg < 0) return FALSE;
    *x = tab->pages[pg].x_offset;
    *y = tab->pages[pg].y_offset;
    return TRUE;
}

static void annot3d_after_rect_change(Tab *tab) {

    if (fabs(tab->annot3dLeftOverflow() - tab->layout.left_extra) > 0.5) tab->relayout();
    else tab->reposition3DGlWidgets();
    gtk_widget_queue_draw(tab->ui.drawing_area);
}

void tab_resize_3d_annot(Tab *tab, Annot3DInfo *a, const double start[4], int corner,
                         double dx, double dy, double min_px) {
    int pg = annot3d_page_of(tab, a);
    if (pg < 0 || tab->zoom <= 0.0) return;
    const PageInfo *p = &tab->pages[pg];

    double vx = 0, vy = 0, vw = 0, vh = 0;
    if (GTK_IS_WIDGET(tab->ui.scrolled) && GTK_IS_WIDGET(tab->ui.canvas_fixed)) {
        const graphene_point_t tl = GRAPHENE_POINT_INIT(0.0f, 0.0f);
        const graphene_point_t br = GRAPHENE_POINT_INIT((float)gtk_widget_get_width(tab->ui.scrolled),
                                                        (float)gtk_widget_get_height(tab->ui.scrolled));
        graphene_point_t a, b;
        if (gtk_widget_compute_point(tab->ui.scrolled, tab->ui.canvas_fixed, &tl, &a) &&
            gtk_widget_compute_point(tab->ui.scrolled, tab->ui.canvas_fixed, &br, &b)) {
            vx = a.x; vy = a.y; vw = b.x - a.x; vh = b.y - a.y;
        }
    }
    if (vw <= 0 || vh <= 0) {

        double dw, dh;
        rotated_page_size(tab->rotation, p->w_pt, p->h_pt, &dw, &dh);
        vx = p->x_offset; vy = p->y_offset; vw = dw * tab->zoom; vh = dh * tab->zoom;
    }
    const double bounds[4] = { (vx - p->x_offset) / tab->zoom, (vy - p->y_offset) / tab->zoom,
                               (vx + vw - p->x_offset) / tab->zoom, (vy + vh - p->y_offset) / tab->zoom };
    double r[4];
    annot3d_resize_rect(start, corner, dx / tab->zoom, dy / tab->zoom, bounds,
                        min_px / tab->zoom, min_px / tab->zoom, r);
    if (!a->has_orig_rect) {
        a->orig_x0 = a->x0; a->orig_y0 = a->y0; a->orig_x1 = a->x1; a->orig_y1 = a->y1;
        a->has_orig_rect = TRUE;
    }
    double px0, py0, px1, py1;
    unrotate_page_point(tab->rotation, p->w_pt, p->h_pt, r[0], r[1], &px0, &py0);
    unrotate_page_point(tab->rotation, p->w_pt, p->h_pt, r[2], r[3], &px1, &py1);
    a->x0 = fmin(px0, px1); a->x1 = fmax(px0, px1);
    a->y0 = fmin(py0, py1); a->y1 = fmax(py0, py1);
    annot3d_after_rect_change(tab);
}

void tab_reset_3d_annot_rect(Tab *tab, Annot3DInfo *a) {
    if (!a || !a->has_orig_rect || annot3d_page_of(tab, a) < 0) return;
    a->x0 = a->orig_x0; a->y0 = a->orig_y0; a->x1 = a->orig_x1; a->y1 = a->orig_y1;
    annot3d_after_rect_change(tab);
}
