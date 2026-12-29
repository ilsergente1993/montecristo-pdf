#ifndef ANNOT_SAVE_STEPS_H
#define ANNOT_SAVE_STEPS_H

#include <glib.h>
#include <math.h>
#include <string.h>
#include <mupdf/fitz.h>
#include <mupdf/pdf.h>
#include "page_load.h"

#include "annot_link.h"
#include "../core/types.h"

#ifndef LOG_WORKER
#error "annot_save_steps.h: define LOG_WORKER (../core/app_log.h) before including it"
#endif

static inline fz_point *stroke_points_baked(const Stroke *s) {
    fz_point *pts = g_new(fz_point, s->n_pts);
    for (int k = 0; k < s->n_pts; k++) {
        pts[k].x = (float)s->pts[k].x;
        pts[k].y = (float)s->pts[k].y;
    }
    if (s->rotation != 0.0f) {
        double cx = 0, cy = 0;
        for (int k = 0; k < s->n_pts; k++) { cx += pts[k].x; cy += pts[k].y; }
        cx /= s->n_pts; cy /= s->n_pts;
        double c = cos(s->rotation), sn = sin(s->rotation);
        for (int k = 0; k < s->n_pts; k++) {
            double dx = pts[k].x - cx, dy = pts[k].y - cy;
            pts[k].x = (float)(cx + dx * c - dy * sn);
            pts[k].y = (float)(cy + dx * sn + dy * c);
        }
    }
    return pts;
}

static inline fz_rect stroke_bbox(const fz_point *pts, int n) {
    fz_rect r = fz_make_rect(pts[0].x, pts[0].y, pts[0].x, pts[0].y);
    for (int k = 1; k < n; k++) {
        r.x0 = fminf(r.x0, pts[k].x); r.x1 = fmaxf(r.x1, pts[k].x);
        r.y0 = fminf(r.y0, pts[k].y); r.y1 = fmaxf(r.y1, pts[k].y);
    }
    return r;
}

static inline gboolean annot_delete_listed_on_page(fz_context *ctx, pdf_document *pdoc, int pno,
                                                   const int *deleted_annots, int deleted_annot_count,
                                                   volatile int *deleted_done) {
    volatile gboolean ok = TRUE;
    pdf_page *volatile ppage = NULL;
    GPtrArray *volatile victims = NULL;
    fz_try(ctx) {
        ppage = page_load_pdf(ctx, pdoc, pno);
        victims = g_ptr_array_new();
        for (pdf_annot *a = pdf_first_annot(ctx, ppage); a; a = pdf_next_annot(ctx, a)) {
            int num = pdf_to_num(ctx, pdf_annot_obj(ctx, a));
            for (int k = 0; k < deleted_annot_count; k++) {
                if (deleted_annots[k] != num) continue;
                g_ptr_array_add(victims, a);
                break;
            }
        }
        for (guint v = 0; v < victims->len; v++) {

            annot_link_remove(ctx, pdoc, pdf_annot_obj(ctx, (pdf_annot *)g_ptr_array_index(victims, v)));
            pdf_delete_annot(ctx, ppage, (pdf_annot *)g_ptr_array_index(victims, v));
            (*deleted_done)++;
        }
    }
    fz_always(ctx) {
        if (victims) g_ptr_array_free(victims, TRUE);
        fz_drop_page(ctx, (fz_page *)ppage);
    }
    fz_catch(ctx) {
        ok = FALSE;
        LOG_WORKER("save annotations: deletions skipped on page %d: %s", pno, fz_caught_message(ctx));
    }
    return ok;
}

static inline gboolean worker_update_existing_stroke(fz_context *ctx, pdf_document *pdoc,
                                                     Stroke *strokes, int stroke_count, int first) {
    Stroke *s = &strokes[first];
    volatile gboolean ok = FALSE;
    fz_point *pts = stroke_points_baked(s);

    pdf_page *volatile ppage = NULL;

    int *volatile ink_counts = NULL;
    fz_point *volatile ink_all = NULL;
    fz_try(ctx) {
        ppage = page_load_pdf(ctx, pdoc, s->page_no);
        pdf_annot *annot = NULL;
        for (pdf_annot *a = pdf_first_annot(ctx, ppage); a; a = pdf_next_annot(ctx, a)) {
            if (pdf_to_num(ctx, pdf_annot_obj(ctx, a)) == s->pdf_obj_num) { annot = a; break; }
        }
        if (!annot)
            fz_throw(ctx, FZ_ERROR_GENERIC, "original stroke annotation not found (obj %d)", s->pdf_obj_num);

        float color[3] = { (float)s->color[0], (float)s->color[1], (float)s->color[2] };
        switch (s->shape) {
            case ANNOT_SHAPE_RECT:
            case ANNOT_SHAPE_ELLIPSE:
                pdf_set_annot_rect(ctx, annot, stroke_bbox(pts, s->n_pts));
                break;
            case ANNOT_SHAPE_LINE:
            case ANNOT_SHAPE_ARROW:
                pdf_set_annot_line(ctx, annot, pts[0], pts[1]);
                break;
            case ANNOT_SHAPE_POLYGON:
            case ANNOT_SHAPE_POLYLINE:
                pdf_set_annot_vertices(ctx, annot, s->n_pts, pts);
                if (s->shape == ANNOT_SHAPE_POLYGON && s->cloud > 0)
                    pdf_add_annot_vertex(ctx, annot, pts[0]);
                break;
            default: {
                int n_parts = 0, total_pts = 0;
                for (int j = 0; j < stroke_count; j++) {
                    Stroke *o = &strokes[j];
                    if (!o->from_pdf || o->pdf_obj_num != s->pdf_obj_num || o->n_pts < 2) continue;
                    n_parts++;
                    total_pts += o->n_pts;
                }
                int *counts = ink_counts = g_new0(int, n_parts);
                fz_point *all = ink_all = g_new0(fz_point, total_pts);
                int part = 0, at = 0;
                for (int j = 0; j < stroke_count; j++) {
                    Stroke *o = &strokes[j];
                    if (!o->from_pdf || o->pdf_obj_num != s->pdf_obj_num || o->n_pts < 2) continue;
                    fz_point *opts = (j == first) ? pts : stroke_points_baked(o);
                    counts[part++] = o->n_pts;
                    memcpy(all + at, opts, sizeof(fz_point) * (size_t)o->n_pts);
                    at += o->n_pts;
                    if (opts != pts) g_free(opts);
                }
                pdf_set_annot_ink_list(ctx, annot, n_parts, counts, all);
                pdf_set_annot_opacity(ctx, annot, s->is_highlight ? 0.4f : 1.0f);
                break;
            }
        }
        pdf_set_annot_color(ctx, annot, 3, color);

        if (pdf_annot_has_border(ctx, annot))
            pdf_set_annot_border_width(ctx, annot, (float)s->width_pt);
        pdf_update_annot(ctx, annot);

        ok = TRUE;
    }
    fz_always(ctx) {
        g_free(ink_counts);
        g_free(ink_all);
        fz_drop_page(ctx, (fz_page *)ppage);
    }
    fz_catch(ctx) {
        LOG_WORKER("save annotations: update of stroke already in file (obj %d, page %d) skipped: %s",
                   s->pdf_obj_num, s->page_no, fz_caught_message(ctx));
    }
    g_free(pts);
    return ok;
}

#endif
