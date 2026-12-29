#include "tab_search.h"

#include <glib.h>
#include <stdlib.h>
#include <string.h>

#include "../core/types.h"
#include "../core/tab_full.h"
#include "../app/app_state.h"
#include "../core/document_format.h"
#include "../core/app_log.h"
#include "../core/search_match.h"
#include "tab_layout.h"
#include "../tools/search_engine.h"
#include "../ui/toc_panel.h"

void Tab::clearSearch() {
    if (pages) {
        for (int i = 0; i < page_count; i++) {
            g_free(pages[i].hits);
            pages[i].hits = NULL;
            pages[i].hit_count = 0;
        }
    }
    g_clear_pointer(&search.needle, g_free);
    search.total_hits = 0;
    search.done = FALSE;
    search.local_hits = 0;
    search.cur_hit_page = -1;
    search.cur_hit_index = 0;
    if (ui.drawing_area) gtk_widget_queue_draw(ui.drawing_area);
    if (ui.marks_area) gtk_widget_queue_draw(ui.marks_area);
    ui_toc_update_search_counts(app);
    if (app && app->loading_doc_id < 0 && app->activeTab() == this) {
        gtk_widget_set_visible(app->loading_label, FALSE);
    }
}

void Tab::startSearch(const char *needle) {
    if (!doc_loaded || !needle || !*needle) return;
    if (!format_supports(format, FEATURE_SEARCH)) return;
    clearSearch();
    search.needle = g_strdup(needle);
    search.generation++;
    searchLocalText(needle);
    LOG_UI("user interaction: search \"%s\" in doc=%d (gen=%u)",
           needle, doc_id, search.generation);

    Job *job = g_new0(Job, 1);
    job->type = JOB_SEARCH;
    job->doc_id = doc_id;
    job->needle = g_strdup(needle);
    job->search_generation = search.generation;
    job->search_case_sensitive = search.case_sensitive;
    job->search_use_regex = search.use_regex;
    job->search_whole_word = search.whole_word && !search.use_regex;
    job->search_ignore_accents = search.ignore_accents && !search.use_regex;
    app->pushJob(job);
}

static int hit_rect_cmp(const void *a, const void *b) {
    const double *ra = (const double *)a, *rb = (const double *)b;
    if (ra[1] != rb[1]) return ra[1] < rb[1] ? -1 : 1;
    if (ra[0] != rb[0]) return ra[0] < rb[0] ? -1 : 1;
    return 0;
}

void Tab::addSearchHits(int page_no, double *hits, int n) {
    if (page_no < 0 || page_no >= page_count || n <= 0) { g_free(hits); return; }
    PageInfo *p = &pages[page_no];
    if (p->hit_count == 0) {
        g_free(p->hits);
        p->hits = hits;
        p->hit_count = n;
        return;
    }
    double *merged = g_new(double, (size_t)(p->hit_count + n) * 4);
    memcpy(merged, p->hits, (size_t)p->hit_count * 4 * sizeof(double));
    memcpy(merged + (size_t)p->hit_count * 4, hits, (size_t)n * 4 * sizeof(double));
    qsort(merged, (size_t)(p->hit_count + n), 4 * sizeof(double), hit_rect_cmp);
    g_free(p->hits);
    g_free(hits);
    p->hits = merged;
    p->hit_count += n;
}

void Tab::searchLocalText(const char *needle) {
    if (!search.in_notes && !search.in_forms) return;
    GRegex *re = search_match_compile(needle, search.case_sensitive,
                                      search.whole_word, search.use_regex, search.ignore_accents, NULL);
    if (!re) return;

    const gboolean fold = search.ignore_accents && !search.use_regex;
    auto text_matches = [&](const char *text) {
        char *folded = fold ? search_match_fold_accents(text) : NULL;
        gboolean m = g_regex_match(re, folded ? folded : text, (GRegexMatchFlags)0, NULL);
        g_free(folded);
        return m;
    };

    GArray **per_page = g_new0(GArray *, page_count);
    int found = 0;
    auto add = [&](int page_no, double x0, double y0, double x1, double y1) {
        if (page_no < 0 || page_no >= page_count) return;
        if (!per_page[page_no]) per_page[page_no] = g_array_new(FALSE, FALSE, 4 * sizeof(double));
        double r[4] = { x0, y0, x1, y1 };
        g_array_append_vals(per_page[page_no], r, 1);
        found++;
    };

    if (search.in_notes && annots.text_annots) {
        for (guint i = 0; i < annots.text_annots->len; i++) {
            TextAnnot *t = (TextAnnot *)g_ptr_array_index(annots.text_annots, i);
            if (t->kind == TEXT_ANNOT_IMAGE || !t->contents || !*t->contents) continue;
            if (text_matches(t->contents))
                add(t->page_no, t->x0, t->y0, t->x1, t->y1);
        }
    }
    if (search.in_forms && pages) {
        for (int pg = 0; pg < page_count; pg++) {
            for (int k = 0; k < pages[pg].form_field_count; k++) {
                FormFieldInfo *f = &pages[pg].form_fields[k];
                if (f->kind != FORM_FIELD_TEXT && f->kind != FORM_FIELD_COMBOBOX &&
                    f->kind != FORM_FIELD_LISTBOX) continue;
                if (f->is_password) continue;
                const char *v = effectiveFieldValue(pg, k);
                if (v && *v && text_matches(v))
                    add(pg, f->x0, f->y0, f->x1, f->y1);
            }
        }
    }
    g_regex_unref(re);

    for (int pg = 0; pg < page_count; pg++) {
        if (!per_page[pg]) continue;
        int n = (int)per_page[pg]->len;
        addSearchHits(pg, (double *)g_array_free(per_page[pg], FALSE), n);
    }
    g_free(per_page);
    search.local_hits = found;
    search.total_hits += found;
}

void Tab::gotoHit(int page_no, int hit_index) {
    if (page_no < 0 || page_no >= page_count) return;
    PageInfo *p = &pages[page_no];
    if (hit_index < 0 || hit_index >= p->hit_count) return;

    search.cur_hit_page = page_no;
    search.cur_hit_index = hit_index;

    if (!layout.continuous_mode) gotoPageY(page_no, 0);

    double rx0, ry0, rx1, ry1;
    rotate_page_rect(rotation, p->w_pt, p->h_pt,
                     p->hits[hit_index * 4 + 0], p->hits[hit_index * 4 + 1],
                     p->hits[hit_index * 4 + 2], p->hits[hit_index * 4 + 3],
                     &rx0, &ry0, &rx1, &ry1);
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    double target = p->y_offset + ry0 * zoom - gtk_adjustment_get_page_size(vadj) / 3.0;
    if (target < 0) target = 0;
    gtk_adjustment_set_value(vadj, target);

    GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    double hpage = gtk_adjustment_get_page_size(hadj);
    if (layout.canvas_w > hpage) {
        double hx0 = p->x_offset + rx0 * zoom;
        double hx1 = p->x_offset + rx1 * zoom;
        double cur = gtk_adjustment_get_value(hadj);
        if (hx0 < cur || hx1 > cur + hpage) {
            double htarget = (hx0 + hx1) / 2.0 - hpage / 2.0;
            double hmax = gtk_adjustment_get_upper(hadj) - hpage;
            if (htarget > hmax) htarget = hmax;
            if (htarget < 0) htarget = 0;
            gtk_adjustment_set_value(hadj, htarget);
        }
    }

    LOG_UI("search: jump to hit page=%d index=%d", page_no, hit_index);
    gtk_widget_queue_draw(ui.drawing_area);
    gtk_widget_queue_draw(ui.marks_area);
    search_engine_update_label(app);
}

void Tab::gotoAdjacentHit(int dir) {
    if (!pages || search.total_hits == 0) return;

    int page = search.cur_hit_page;
    int index = search.cur_hit_index;
    if (page < 0) {
        page = currentTopPage();
        index = dir > 0 ? -1 : pages[page].hit_count;
    }

    for (int step = 0; step <= page_count; step++) {
        int next_index = index + dir;
        if (next_index >= 0 && next_index < pages[page].hit_count) {
            gotoHit(page, next_index);
            return;
        }
        page = (page + dir + page_count) % page_count;
        index = dir > 0 ? -1 : pages[page].hit_count;
    }
}
