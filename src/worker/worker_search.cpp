#include <glib.h>
#include <glib/gi18n.h>
#include <mupdf/fitz.h>
#include <mupdf/pdf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/types.h"
#include "../core/job.h"
#include "../core/result.h"
#include "../core/constants.h"
#include "../core/app_log.h"
#include "worker_globals.h"
#include "worker_internal.h"
#include "../core/search_match.h"
#include "page_load.h"

static fz_stext_page *worker_load_stext(fz_document *doc, int page_no, fz_page **out_page, int stext_flags = 0);

static int worker_search_page_custom(fz_stext_page *stext, GRegex *re, const char *needle,
                                      gboolean case_sensitive, gboolean ignore_accents,
                                      fz_rect *out_hits, int max_hits) {
    GString *text = g_string_new(NULL);
    GArray *quads = g_array_new(FALSE, FALSE, sizeof(fz_quad));

    for (fz_stext_block *block = stext->first_block; block; block = block->next) {
        if (block->type != FZ_STEXT_BLOCK_TEXT) continue;
        for (fz_stext_line *line = block->u.t.first_line; line; line = line->next) {
            for (fz_stext_char *ch = line->first_char; ch; ch = ch->next) {

                gunichar uc = (ch->c > 0 && g_unichar_validate((gunichar)ch->c)) ? (gunichar)ch->c : 0xFFFD;

                if (ignore_accents) {
                    uc = search_match_fold_char(uc);
                    if (!uc) continue;
                }
                g_string_append_unichar(text, uc);
                g_array_append_val(quads, ch->quad);
            }

            if (line->last_char) {
                g_string_append_c(text, ' ');
                fz_quad q = line->last_char->quad;
                g_array_append_val(quads, q);
            }
        }
    }

    int n = 0;
    if (re) {
        GMatchInfo *match = NULL;
        g_regex_match(re, text->str, (GRegexMatchFlags)0, &match);
        while (g_match_info_matches(match) && n < max_hits) {
            int start_byte, end_byte;
            g_match_info_fetch_pos(match, 0, &start_byte, &end_byte);
            if (end_byte > start_byte) {
                int start_ci = (int)g_utf8_pointer_to_offset(text->str, text->str + start_byte);
                int end_ci = (int)g_utf8_pointer_to_offset(text->str, text->str + end_byte);
                fz_rect rect = fz_empty_rect;
                for (int ci = start_ci; ci < end_ci && ci < (int)quads->len; ci++)
                    rect = fz_union_rect(rect, fz_rect_from_quad(g_array_index(quads, fz_quad, ci)));
                if (!fz_is_empty_rect(rect)) out_hits[n++] = rect;
            }
            g_match_info_next(match, NULL);
        }
        g_match_info_free(match);
    } else if (case_sensitive && *needle) {

        size_t needle_len = strlen(needle);
        const char *p = text->str;
        while ((p = strstr(p, needle)) != NULL && n < max_hits) {
            int start_ci = (int)g_utf8_pointer_to_offset(text->str, p);
            int end_ci = (int)g_utf8_pointer_to_offset(text->str, p + needle_len);
            fz_rect rect = fz_empty_rect;
            for (int ci = start_ci; ci < end_ci && ci < (int)quads->len; ci++)
                rect = fz_union_rect(rect, fz_rect_from_quad(g_array_index(quads, fz_quad, ci)));
            if (!fz_is_empty_rect(rect)) out_hits[n++] = rect;
            p += needle_len;
        }
    }

    g_array_free(quads, TRUE);
    g_string_free(text, TRUE);
    return n;
}

void worker_do_search(int doc_id, const char *needle, guint search_gen,
                              gboolean case_sensitive, gboolean use_regex, gboolean whole_word,
                              volatile gboolean ignore_accents) {
    [[maybe_unused]] gint64 t_start = g_get_monotonic_time();
    LOG_WORKER("SEARCH start: doc=%d needle=\"%s\" gen=%u case_sensitive=%d regex=%d whole_word=%d ignore_accents=%d",
               doc_id, needle, search_gen, case_sensitive, use_regex, whole_word, ignore_accents);

    fz_document *doc = worker_lookup_doc(doc_id);
    if (!doc) return;

    if (use_regex) { whole_word = FALSE; ignore_accents = FALSE; }
    gboolean custom_mode = case_sensitive || use_regex || whole_word || ignore_accents;
    GRegex *re = NULL;
    if (use_regex || whole_word || ignore_accents) {
        GError *gerr = NULL;
        re = search_match_compile(needle, case_sensitive, whole_word, use_regex, ignore_accents, &gerr);
        if (!re) {
            Result *err = g_new0(Result, 1);
            err->type = RESULT_SEARCH;
            err->doc_id = doc_id;
            err->search_generation = search_gen;
            err->page_no = -1;
            err->error = g_strdup_printf(_("invalid regular expression: %s"),
                                          gerr ? gerr->message : "?");
            g_clear_error(&gerr);
            LOG_WORKER("SEARCH: %s", err->error);
            post_result(err);
            return;
        }
    }

    int page_count = 0;
    fz_try(g_ctx) { page_count = fz_count_pages(g_ctx, doc); }
    fz_catch(g_ctx) { page_count = 0; }

    volatile int total = 0;
    volatile int i;
    volatile int last_reported_pct = -1;
    for (i = 0; i < page_count; i++) {
        fz_rect hit_rects[MAX_HITS_PER_PAGE];
        volatile int n = 0;

        if (!custom_mode) {
            fz_quad quads[MAX_HITS_PER_PAGE];
            volatile int qn = 0;
            fz_page *page = NULL;
            fz_stext_page *stext = worker_load_stext(doc, i, &page, FZ_STEXT_DEHYPHENATE);
            fz_try(g_ctx) {
                if (stext) qn = fz_search_stext_page(g_ctx, stext, needle, NULL, quads, MAX_HITS_PER_PAGE);
            }
            fz_always(g_ctx) {
                fz_drop_stext_page(g_ctx, stext);
                fz_drop_page(g_ctx, page);
            }
            fz_catch(g_ctx) {
                qn = 0;
            }
            for (int k = 0; k < qn; k++) hit_rects[k] = fz_rect_from_quad(quads[k]);
            n = qn;
        } else {
            fz_page *page = NULL;
            fz_stext_page *stext = worker_load_stext(doc, i, &page);
            if (stext) {
                n = worker_search_page_custom(stext, re, needle, case_sensitive, ignore_accents, hit_rects, MAX_HITS_PER_PAGE);
                fz_drop_stext_page(g_ctx, stext);
            }
            if (page) fz_drop_page(g_ctx, page);
        }
        if (n > 0) {
            Result *r = g_new0(Result, 1);
            r->type = RESULT_SEARCH;
            r->doc_id = doc_id;
            r->search_generation = search_gen;
            r->page_no = i;
            r->hit_count = n;
            r->hits = g_new0(double, (size_t)n * 4);
            for (int k = 0; k < n; k++) {
                fz_rect rect = hit_rects[k];
                r->hits[k * 4 + 0] = rect.x0;
                r->hits[k * 4 + 1] = rect.y0;
                r->hits[k * 4 + 2] = rect.x1;
                r->hits[k * 4 + 3] = rect.y1;
            }
            total += n;
            post_result(r);
        }

        int pct = (i + 1) * 100 / (page_count > 0 ? page_count : 1);
        if (pct != last_reported_pct) {
            last_reported_pct = pct;
            Result *prog = g_new0(Result, 1);
            prog->type = RESULT_SEARCH_PROGRESS;
            prog->doc_id = doc_id;
            prog->search_generation = search_gen;
            prog->search_progress_pct = pct;
            prog->search_scanned_pages = i + 1;
            prog->search_total_pages = page_count;
            post_result(prog);
        }
    }

    if (re) g_regex_unref(re);

    Result *done = g_new0(Result, 1);
    done->type = RESULT_SEARCH;
    done->doc_id = doc_id;
    done->search_generation = search_gen;
    done->page_no = -1;
    done->total_hits = total;
    post_result(done);

    LOG_WORKER("SEARCH done in %.1fms: doc=%d gen=%u, %d hits",
               (g_get_monotonic_time() - t_start) / 1000.0, doc_id, search_gen, total);
}

static fz_stext_page *worker_load_stext(fz_document *doc, int page_no, fz_page **out_page, int stext_flags) {
    fz_stext_page *volatile stext = NULL;
    fz_page *volatile page = NULL;
    fz_try(g_ctx) {
        page = page_load(g_ctx, doc, page_no);
        stext = worker_stext_limited(page, stext_flags);
    }
    fz_catch(g_ctx) {
        LOG_WORKER("stext page=%d: %s", page_no, fz_caught_message(g_ctx));
        stext = NULL;
    }
    *out_page = (fz_page *)page;
    return (fz_stext_page *)stext;
}

static gboolean sel_span_points(fz_stext_page *stext, int span, fz_point *a, fz_point *b) {
    if (span == SEL_SPAN_PAIR) return TRUE;
    fz_stext_char *first = NULL, *last = NULL;
    for (fz_stext_block *block = stext->first_block; block; block = block->next) {
        if (block->type != FZ_STEXT_BLOCK_TEXT) continue;
        for (fz_stext_line *line = block->u.t.first_line; line; line = line->next) {
            for (fz_stext_char *ch = line->first_char; ch; ch = ch->next) {
                if (!first) first = ch;
                last = ch;
            }
        }
    }
    if (!first) return FALSE;
    fz_point fp = fz_make_point((first->quad.ul.x + first->quad.lr.x) / 2, (first->quad.ul.y + first->quad.lr.y) / 2);
    fz_point lp = fz_make_point((last->quad.ul.x + last->quad.lr.x) / 2, (last->quad.ul.y + last->quad.lr.y) / 2);
    if (span == SEL_SPAN_TO_END) *b = lp;
    else if (span == SEL_SPAN_FROM_START) *a = fp;
    else { *a = fp; *b = lp; }
    return TRUE;
}

static int sel_highlight_page(fz_stext_page *stext, int span, double ax, double ay, double bx, double by,
                              gboolean snap_words, Result *snap_out, GArray *out) {
    fz_quad quads[MAX_HITS_PER_PAGE];
    volatile int n = 0;
    fz_point a = fz_make_point((float)ax, (float)ay);
    fz_point b = fz_make_point((float)bx, (float)by);
    if (!sel_span_points(stext, span, &a, &b)) return 0;
    fz_try(g_ctx) {
        if (snap_words) {
            fz_snap_selection(g_ctx, stext, &a, &b, FZ_SELECT_WORDS);
            snap_out->sel_snapped = TRUE;
            snap_out->sel_snap_ax = a.x; snap_out->sel_snap_ay = a.y;
            snap_out->sel_snap_bx = b.x; snap_out->sel_snap_by = b.y;
        }
        n = fz_highlight_selection(g_ctx, stext, a, b, quads, MAX_HITS_PER_PAGE);
    }
    fz_catch(g_ctx) { n = 0; }
    for (int k = 0; k < n; k++) {
        fz_rect rect = fz_rect_from_quad(quads[k]);
        double v[4] = { rect.x0, rect.y0, rect.x1, rect.y1 };
        g_array_append_vals(out, v, 4);
    }
    return n;
}

#define SEL_CHUNK_US 80000

void worker_do_select(const Job *job) {
    Result *r = g_new0(Result, 1);
    r->type = RESULT_SELECTION;
    r->doc_id = job->doc_id;
    r->sel_generation = job->sel_generation;
    r->page_no = job->page_no;
    r->sel_action = job->sel_action;
    r->sel_action_kind = job->sel_action_kind;

    fz_document *doc = worker_lookup_doc(job->doc_id);
    if (!doc) { post_result(r); return; }

    int range_first = job->sel_action ? job->sel_range_first : job->page_no;
    int first = job->page_no;
    int last = job->sel_action ? job->sel_end_page : job->page_no;
    int page_count = 0;
    fz_try(g_ctx) page_count = fz_count_pages(g_ctx, doc);
    fz_catch(g_ctx) page_count = 0;
    r->sel_chunk_end = last;
    if (first < 0 || range_first > first || last < first || last >= page_count) { post_result(r); return; }

    gint64 t0 = g_get_monotonic_time();
    GArray *all = g_array_new(FALSE, FALSE, sizeof(double));
    GArray *pages = g_array_new(FALSE, FALSE, sizeof(int));
    GArray *counts = g_array_new(FALSE, FALSE, sizeof(int));
    for (int p = first; p <= last; p++) {
        if (job->sel_action && p > first && g_get_monotonic_time() - t0 > SEL_CHUNK_US) {
            r->sel_chunk_end = p - 1;
            break;
        }
        int span;
        double ax = 0, ay = 0, bx = 0, by = 0;
        if (job->sel_action) {
            span = job->sel_all ? SEL_SPAN_WHOLE : sel_span_for_page(p, range_first, last);
            if (p == range_first) { ax = job->sel_ax; ay = job->sel_ay; }
            if (p == last) { bx = job->sel_bx; by = job->sel_by; }
        } else {
            span = job->sel_span;
            ax = job->sel_ax; ay = job->sel_ay; bx = job->sel_bx; by = job->sel_by;
        }
        fz_page *page = NULL;
        fz_stext_page *stext = worker_load_stext(doc, p, &page);
        int n = 0;
        if (stext) {
            n = sel_highlight_page(stext, span, ax, ay, bx, by, job->sel_snap_words, r, all);
            fz_drop_stext_page(g_ctx, stext);
        }
        fz_drop_page(g_ctx, page);
        if (n > 0) {
            g_array_append_val(pages, p);
            g_array_append_val(counts, n);
        }
    }

    r->sel_quad_count = (int)(all->len / 4);
    r->sel_quads = r->sel_quad_count > 0 ? (double *)g_array_free(all, FALSE) : (g_array_free(all, TRUE), (double *)NULL);
    r->sel_range_n = (int)pages->len;
    r->sel_range_pages = (int *)g_array_free(pages, FALSE);
    r->sel_range_counts = (int *)g_array_free(counts, FALSE);
    post_result(r);
}

void worker_do_text_rects(int doc_id, int page_no) {
    Result *r = g_new0(Result, 1);
    r->type = RESULT_TEXT_RECTS;
    r->doc_id = doc_id;
    r->page_no = page_no;

    fz_document *doc = worker_lookup_doc(doc_id);
    if (!doc) { post_result(r); return; }

    fz_page *page = NULL;
    fz_stext_page *stext = worker_load_stext(doc, page_no, &page);
    if (stext) {
        GArray *rects = g_array_new(FALSE, FALSE, sizeof(fz_rect));
        for (fz_stext_block *block = stext->first_block; block; block = block->next) {
            if (block->type != FZ_STEXT_BLOCK_TEXT) continue;
            for (fz_stext_line *line = block->u.t.first_line; line; line = line->next) {
                if (!line->first_char) continue;
                g_array_append_val(rects, line->bbox);
            }
        }
        if (rects->len > 0) {
            r->text_rect_count = (int)rects->len;
            r->text_rects = g_new(double, rects->len * 4);
            for (guint k = 0; k < rects->len; k++) {
                fz_rect rect = g_array_index(rects, fz_rect, k);
                r->text_rects[k * 4 + 0] = rect.x0;
                r->text_rects[k * 4 + 1] = rect.y0;
                r->text_rects[k * 4 + 2] = rect.x1;
                r->text_rects[k * 4 + 3] = rect.y1;
            }
        }
        g_array_free(rects, TRUE);
        fz_drop_stext_page(g_ctx, stext);
    }
    fz_drop_page(g_ctx, page);

    post_result(r);
}

void worker_do_copy(const Job *job) {

    int start = job->page_no;
    int first = job->sel_range_first, last = job->sel_end_page;
    LOG_WORKER("COPY: doc=%d pages=%d-%d from %d", job->doc_id, first, last, start);
    Result *r = g_new0(Result, 1);
    r->type = RESULT_COPY;
    r->doc_id = job->doc_id;
    r->sel_generation = job->sel_generation;
    r->sel_chunk_end = last;

    fz_document *doc = worker_lookup_doc(job->doc_id);
    if (!doc || first > start || last < start) { post_result(r); return; }

    gint64 t0 = g_get_monotonic_time();
    GString *out = g_string_new(NULL);
    for (int p = start; p <= last; p++) {
        if (p > start && g_get_monotonic_time() - t0 > SEL_CHUNK_US) {
            r->sel_chunk_end = p - 1;
            break;
        }
        int span = job->sel_all ? SEL_SPAN_WHOLE : sel_span_for_page(p, first, last);
        fz_point a = fz_make_point(p == first ? (float)job->sel_ax : 0, p == first ? (float)job->sel_ay : 0);
        fz_point b = fz_make_point(p == last ? (float)job->sel_bx : 0, p == last ? (float)job->sel_by : 0);
        fz_page *page = NULL;
        fz_stext_page *volatile stext = worker_load_stext(doc, p, &page);
        if (stext && sel_span_points(stext, span, &a, &b)) {
            char *volatile text = NULL;
            fz_try(g_ctx) { text = fz_copy_selection(g_ctx, stext, a, b, 0); }
            fz_catch(g_ctx) { text = NULL; }
            if (text && *text) {
                if (out->len > 0 && out->str[out->len - 1] != '\n') g_string_append_c(out, '\n');
                g_string_append(out, text);
            }
            if (text) fz_free(g_ctx, text);
        }
        if (stext) fz_drop_stext_page(g_ctx, stext);
        fz_drop_page(g_ctx, page);
    }
    if (out->len > 0) r->copied_text = g_string_free(out, FALSE);
    else g_string_free(out, TRUE);

    post_result(r);
}
