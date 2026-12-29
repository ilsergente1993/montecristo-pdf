#ifndef ANNOT_WRITE_STEPS_H
#define ANNOT_WRITE_STEPS_H

#include <glib.h>
#include <math.h>
#include <string.h>
#include <mupdf/fitz.h>
#include <mupdf/pdf.h>
#include "../core/types.h"
#include "../model/tab_watermark.h"
#include "annot_save_steps.h"
#include "freetext_rotation.h"
#include "../core/markup_quad_geom.h"
#include "page_load.h"

#ifndef LOG_WORKER
#error "annot_write_steps.h: define LOG_WORKER (../core/app_log.h) before including it"
#endif

static inline void markup_ap_point(fz_context *ctx, fz_buffer *buf, fz_matrix inv_page_ctm, double bounds[4],
                                   double x, double y, char op) {
    fz_point p = fz_transform_point(fz_make_point((float)x, (float)y), inv_page_ctm);
    if (p.x < bounds[0]) bounds[0] = p.x;
    if (p.y < bounds[1]) bounds[1] = p.y;
    if (p.x > bounds[2]) bounds[2] = p.x;
    if (p.y > bounds[3]) bounds[3] = p.y;
    fz_append_printf(ctx, buf, "%g %g %c\n", p.x, p.y, op);
}

static inline void markup_ap_curve(fz_context *ctx, fz_buffer *buf, fz_matrix inv_page_ctm, double bounds[4],
                                   double x1, double y1, double x2, double y2, double x3, double y3) {
    fz_point p[3] = {
        fz_transform_point(fz_make_point((float)x1, (float)y1), inv_page_ctm),
        fz_transform_point(fz_make_point((float)x2, (float)y2), inv_page_ctm),
        fz_transform_point(fz_make_point((float)x3, (float)y3), inv_page_ctm),
    };
    for (int i = 0; i < 3; i++) {
        if (p[i].x < bounds[0]) bounds[0] = p[i].x;
        if (p[i].y < bounds[1]) bounds[1] = p[i].y;
        if (p[i].x > bounds[2]) bounds[2] = p[i].x;
        if (p[i].y > bounds[3]) bounds[3] = p[i].y;
    }
    fz_append_printf(ctx, buf, "%g %g %g %g %g %g c\n", p[0].x, p[0].y, p[1].x, p[1].y, p[2].x, p[2].y);
}

static inline void write_text_markup_appearance(fz_context *ctx, pdf_document *pdoc, pdf_page *ppage,
                                                pdf_annot *annot, const TextMarkup *m, const double *corners) {
    fz_buffer *buf = NULL;
    pdf_obj *res = NULL;

    fz_var(buf);
    fz_var(res);

    fz_try(ctx) {
        fz_matrix page_ctm;
        pdf_page_transform(ctx, ppage, NULL, &page_ctm);
        fz_matrix page_inv_ctm = fz_invert_matrix(page_ctm);

        double bounds[4] = { G_MAXDOUBLE, G_MAXDOUBLE, -G_MAXDOUBLE, -G_MAXDOUBLE };
        buf = fz_new_buffer(ctx, 256);

        const gboolean highlight = m->kind == TEXT_MARKUP_HIGHLIGHT;
        res = pdf_new_dict(ctx, pdoc, 1);
        if (highlight) {

            pdf_obj *egs = pdf_dict_put_dict(ctx, res, PDF_NAME(ExtGState), 1);
            pdf_obj *gs = pdf_dict_put_dict(ctx, egs, PDF_NAME(H), 4);
            pdf_dict_put(ctx, gs, PDF_NAME(Type), PDF_NAME(ExtGState));
            pdf_dict_put(ctx, gs, PDF_NAME(BM), PDF_NAME(Multiply));
            pdf_dict_put_real(ctx, gs, PDF_NAME(CA), TEXT_MARKUP_HIGHLIGHT_ALPHA);
            pdf_dict_put_real(ctx, gs, PDF_NAME(ca), TEXT_MARKUP_HIGHLIGHT_ALPHA);
            fz_append_string(ctx, buf, "/H gs\n");
            fz_append_printf(ctx, buf, "%g %g %g rg\n",
                             (float)m->color[0], (float)m->color[1], (float)m->color[2]);
        } else {
            fz_append_printf(ctx, buf, "%g %g %g RG\n",
                             (float)m->color[0], (float)m->color[1], (float)m->color[2]);
            fz_append_printf(ctx, buf, "%g w\n1 j\n", (float)m->width_pt);
        }

        for (int q = 0; q < m->n_quads; q++) {

            double lw, lh, fm[6];
            if (!markup_quad_frame(&corners[q * 8], &lw, &lh, fm)) continue;
            const fz_matrix local = fz_make_matrix((float)fm[0], (float)fm[1], (float)fm[2], (float)fm[3],
                                                   (float)fm[4], (float)fm[5]);
            const fz_matrix inv_page_ctm = fz_concat(local, page_inv_ctm);
            const double x0 = 0, y0 = 0, x1 = lw, y1 = lh;
            double h = y1 - y0;
            if (highlight) {

                double w = x1 - x0, rad = text_markup_highlight_radius(w, h), k = rad * 0.5523;
                markup_ap_point(ctx, buf, inv_page_ctm, bounds, x0 + rad, y0, 'm');
                markup_ap_point(ctx, buf, inv_page_ctm, bounds, x1 - rad, y0, 'l');
                markup_ap_curve(ctx, buf, inv_page_ctm, bounds, x1 - rad + k, y0, x1, y0 + rad - k, x1, y0 + rad);
                markup_ap_point(ctx, buf, inv_page_ctm, bounds, x1, y1 - rad, 'l');
                markup_ap_curve(ctx, buf, inv_page_ctm, bounds, x1, y1 - rad + k, x1 - rad + k, y1, x1 - rad, y1);
                markup_ap_point(ctx, buf, inv_page_ctm, bounds, x0 + rad, y1, 'l');
                markup_ap_curve(ctx, buf, inv_page_ctm, bounds, x0 + rad - k, y1, x0, y1 - rad + k, x0, y1 - rad);
                markup_ap_point(ctx, buf, inv_page_ctm, bounds, x0, y0 + rad, 'l');
                markup_ap_curve(ctx, buf, inv_page_ctm, bounds, x0, y0 + rad - k, x0 + rad - k, y0, x0 + rad, y0);
                fz_append_string(ctx, buf, "f\n");
                continue;
            }
            if (m->kind == TEXT_MARKUP_SQUIGGLY) {
                double amp = fmax(1.0, h * 0.10);
                double period = fmax(4.0, amp * 3.0);
                double base_y = y1 - h * 0.08;
                int steps = (int)fmax(1.0, (x1 - x0) / (period / 2.0));
                markup_ap_point(ctx, buf, inv_page_ctm, bounds, x0, base_y, 'm');
                for (int st = 1; st <= steps; st++) {
                    double x = x0 + (x1 - x0) * st / steps;
                    double y = base_y + ((st % 2 == 1) ? -amp : amp);
                    markup_ap_point(ctx, buf, inv_page_ctm, bounds, x, y, 'l');
                }
            } else {
                double base_y = m->kind == TEXT_MARKUP_STRIKEOUT ? (y0 + y1) / 2.0 : y1 - h * 0.08;
                markup_ap_point(ctx, buf, inv_page_ctm, bounds, x0, base_y, 'm');
                markup_ap_point(ctx, buf, inv_page_ctm, bounds, x1, base_y, 'l');
            }
            fz_append_string(ctx, buf, "S\n");
        }
        if (bounds[0] > bounds[2]) fz_throw(ctx, FZ_ERROR_GENERIC, "empty text markup appearance");

        fz_rect bbox = fz_make_rect((float)bounds[0], (float)bounds[1], (float)bounds[2], (float)bounds[3]);

        bbox = fz_expand_rect(bbox, (highlight ? 0.0f : (float)(m->width_pt / 2.0)) + 0.5f);

        pdf_dict_put_rect(ctx, pdf_annot_obj(ctx, annot), PDF_NAME(Rect), bbox);
        pdf_set_annot_appearance(ctx, annot, "N", NULL, fz_identity, bbox, res, buf);
    }
    fz_always(ctx) {
        fz_drop_buffer(ctx, buf);
        pdf_drop_obj(ctx, res);
    }
    fz_catch(ctx) {
        LOG_WORKER("save annotations: custom appearance for text markup (page %d) skipped: %s",
                   m->page_no, fz_caught_message(ctx));
    }
}

typedef struct { pdf_processor super; int depth; } QDepthProcessor;
static inline void qdepth_op_q(fz_context *, pdf_processor *proc) { ((QDepthProcessor *)proc)->depth++; }
static inline void qdepth_op_Q(fz_context *, pdf_processor *proc) {
    QDepthProcessor *p = (QDepthProcessor *)proc;
    if (p->depth > 0) p->depth--;
}
static inline int page_unbalanced_q_depth(fz_context *ctx, pdf_document *pdoc, pdf_page *ppage, pdf_obj *contents) {
    volatile int depth = 0;
    pdf_processor *proc = NULL;
    fz_var(proc);
    fz_try(ctx) {
        proc = (pdf_processor *)pdf_new_processor(ctx, sizeof(QDepthProcessor));
        proc->op_q = qdepth_op_q;
        proc->op_Q = qdepth_op_Q;
        pdf_process_contents(ctx, proc, pdoc, pdf_page_resources(ctx, ppage), contents, NULL, NULL);
        depth = ((QDepthProcessor *)proc)->depth;
    }
    fz_always(ctx) {
        pdf_drop_processor(ctx, proc);
    }
    fz_catch(ctx) {
        LOG_WORKER("flatten annotations: could not count open q operators: %s", fz_caught_message(ctx));
    }
    return depth;
}

static inline gboolean annot_type_is_flattenable(enum pdf_annot_type t) {
    switch (t) {
        case PDF_ANNOT_TEXT: case PDF_ANNOT_FREE_TEXT: case PDF_ANNOT_LINE:
        case PDF_ANNOT_SQUARE: case PDF_ANNOT_CIRCLE: case PDF_ANNOT_POLYGON:
        case PDF_ANNOT_POLY_LINE: case PDF_ANNOT_HIGHLIGHT: case PDF_ANNOT_UNDERLINE:
        case PDF_ANNOT_SQUIGGLY: case PDF_ANNOT_STRIKE_OUT: case PDF_ANNOT_STAMP:
        case PDF_ANNOT_CARET: case PDF_ANNOT_INK: case PDF_ANNOT_WATERMARK:
            return TRUE;
        default:
            return FALSE;
    }
}

static inline pdf_obj *ensure_page_local_resources(fz_context *ctx, pdf_document *pdoc, pdf_page *ppage) {
    pdf_obj *local = pdf_dict_get(ctx, ppage->obj, PDF_NAME(Resources));
    if (local) return local;

    pdf_obj *inherited = pdf_dict_get_inheritable(ctx, ppage->obj, PDF_NAME(Resources));
    pdf_obj *fresh = pdf_new_dict(ctx, pdoc, inherited ? pdf_dict_len(ctx, inherited) + 2 : 4);
    if (inherited) {
        int n = pdf_dict_len(ctx, inherited);
        for (int i = 0; i < n; i++)
            pdf_dict_put(ctx, fresh, pdf_dict_get_key(ctx, inherited, i), pdf_dict_get_val(ctx, inherited, i));
    }
    pdf_dict_put_drop(ctx, ppage->obj, PDF_NAME(Resources), fresh);
    return fresh;
}

#ifdef PDFVIEWER_WITH_ANNOTATIONS

static inline void write_image_stamp_geometry(fz_context *ctx, pdf_page *ppage, pdf_annot *annot, const TextAnnot *t) {
    pdf_obj *obj = pdf_annot_obj(ctx, annot);
    pdf_obj *ap_n = pdf_dict_getl(ctx, obj, PDF_NAME(AP), PDF_NAME(N), NULL);
    if (!pdf_is_stream(ctx, ap_n)) fz_throw(ctx, FZ_ERROR_GENERIC, "image stamp without appearance stream");

    fz_matrix page_ctm;
    pdf_page_transform(ctx, ppage, NULL, &page_ctm);
    fz_matrix to_pdf = fz_invert_matrix(page_ctm);
    double cx = (t->x0 + t->x1) / 2.0, cy = (t->y0 + t->y1) / 2.0;
    double c = cos(t->rotation), sn = sin(t->rotation);
    auto corner = [&](double x, double y) {
        double dx = x - cx, dy = y - cy;
        return fz_transform_point(fz_make_point((float)(cx + dx * c - dy * sn), (float)(cy + dx * sn + dy * c)), to_pdf);
    };
    fz_point tl = corner(t->x0, t->y0), tr = corner(t->x1, t->y0), bl = corner(t->x0, t->y1);
    fz_matrix m = fz_make_matrix(tr.x - tl.x, tr.y - tl.y, tl.x - bl.x, tl.y - bl.y, bl.x, bl.y);
    pdf_dict_put_rect(ctx, ap_n, PDF_NAME(BBox), fz_unit_rect);
    pdf_dict_put_matrix(ctx, ap_n, PDF_NAME(Matrix), m);
    pdf_dict_put_rect(ctx, obj, PDF_NAME(Rect), fz_transform_rect(fz_unit_rect, m));
}

static inline void worker_save_image_annot(fz_context *ctx, pdf_document *pdoc, const TextAnnot *t) {
    pdf_page *ppage = page_load_pdf(ctx, pdoc, t->page_no);
    pdf_annot *created = NULL;
    fz_buffer *buf = NULL;
    fz_image *img = NULL;
    fz_var(created); fz_var(buf); fz_var(img);
    fz_try(ctx) {
        pdf_annot *annot = NULL;
        if (t->from_pdf) {
            for (pdf_annot *a = pdf_first_annot(ctx, ppage); a; a = pdf_next_annot(ctx, a)) {
                if (pdf_to_num(ctx, pdf_annot_obj(ctx, a)) == t->pdf_obj_num) { annot = a; break; }
            }
            if (!annot) fz_throw(ctx, FZ_ERROR_GENERIC, "original image stamp not found (obj %d)", t->pdf_obj_num);
        } else {
            if (!t->image || !t->image->encoded) fz_throw(ctx, FZ_ERROR_GENERIC, "image annotation without image data");
            gsize len = 0;
            const unsigned char *data = (const unsigned char *)g_bytes_get_data(t->image->encoded, &len);
            buf = fz_new_buffer_from_copied_data(ctx, data, len);
            img = fz_new_image_from_buffer(ctx, buf);
            created = annot = pdf_create_annot(ctx, ppage, PDF_ANNOT_STAMP);
            pdf_set_annot_stamp_image(ctx, annot, img);
            pdf_update_annot(ctx, annot);
        }
        write_image_stamp_geometry(ctx, ppage, annot, t);
    }
    fz_always(ctx) {
        fz_drop_image(ctx, img);
        fz_drop_buffer(ctx, buf);
        pdf_drop_annot(ctx, created);
        fz_drop_page(ctx, (fz_page *)ppage);
    }
    fz_catch(ctx) {
        fz_rethrow(ctx);
    }
}

static inline gboolean annot_write_image(fz_context *ctx, pdf_document *pdoc, const TextAnnot *t, [[maybe_unused]] int i) {
    volatile gboolean ok = FALSE;
    fz_try(ctx) {
        worker_save_image_annot(ctx, pdoc, t);
        ok = TRUE;
    }
    fz_catch(ctx) {
        LOG_WORKER("save annotations: image %d (page %d) skipped: %s", i, t->page_no, fz_caught_message(ctx));
    }
    return ok;
}
#endif

static inline void wm_path_moveto(fz_context *ctx, void *a, float x, float y) {
    fz_append_printf(ctx, (fz_buffer *)a, "%g %g m\n", x, y);
}
static inline void wm_path_lineto(fz_context *ctx, void *a, float x, float y) {
    fz_append_printf(ctx, (fz_buffer *)a, "%g %g l\n", x, y);
}
static inline void wm_path_curveto(fz_context *ctx, void *a, float x1, float y1, float x2, float y2, float x3, float y3) {
    fz_append_printf(ctx, (fz_buffer *)a, "%g %g %g %g %g %g c\n", x1, y1, x2, y2, x3, y3);
}
static inline void wm_path_closepath(fz_context *ctx, void *a) {
    fz_append_string(ctx, (fz_buffer *)a, "h\n");
}

static inline fz_buffer *watermark_outline_ops(fz_context *ctx, fz_font *font, const char *text, double size,
                                               double *text_w, int *missing) {

    double w = 0;
    for (const char *c = text; *c; c = g_utf8_next_char(c)) {
        fz_font *f = font;
        int gid = fz_encode_character_with_fallback(ctx, font, (int)g_utf8_get_char(c), 0, 0, &f);
        w += fz_advance_glyph(ctx, f ? f : font, gid, 0) * size;
    }
    if (w < size) w = size;
    *text_w = w;
    const double start_x = -w / 2.0;
    *missing = 0;

    static const fz_path_walker walker = { wm_path_moveto, wm_path_lineto, wm_path_curveto, wm_path_closepath,
                                           NULL, NULL, NULL, NULL };
    fz_buffer *ops = fz_new_buffer(ctx, 4096);
    fz_path *path = NULL;
    fz_var(path);
    fz_try(ctx) {
        double pen = start_x;
        for (const char *c = text; *c; c = g_utf8_next_char(c)) {
            gunichar u = g_utf8_get_char(c);
            fz_font *f = font;
            int gid = fz_encode_character_with_fallback(ctx, font, (int)u, 0, 0, &f);
            if (!f) f = font;
            double adv = fz_advance_glyph(ctx, f, gid, 0) * size;
            if (gid == 0 && !g_unichar_isspace(u)) (*missing)++;
            if (gid != 0) {
                path = fz_outline_glyph(ctx, f, gid, fz_make_matrix((float)size, 0, 0, (float)size, (float)pen, 0));
                if (path) {
                    fz_walk_path(ctx, path, &walker, ops);
                    fz_append_string(ctx, ops, "f\n");
                    fz_drop_path(ctx, path);
                    path = NULL;
                }
            }
            pen += adv;
        }
    }
    fz_catch(ctx) {
        fz_drop_path(ctx, path);
        fz_drop_buffer(ctx, ops);
        fz_rethrow(ctx);
    }
    return ops;
}

struct TileEmit { fz_context *ctx; fz_buffer *buf; fz_buffer *ops; };

static inline void emit_tile(double x, double y, void *u) {
    TileEmit *t = static_cast<TileEmit *>(u);
    fz_append_printf(t->ctx, t->buf, "q 1 0 0 1 %g %g cm\n", x, y);
    fz_append_buffer(t->ctx, t->buf, t->ops);
    fz_append_string(t->ctx, t->buf, "Q\n");
}

static inline void write_watermark_to_page(fz_context *ctx, pdf_document *pdoc, pdf_page *ppage,
                                           const WatermarkConfig *wm) {
    const char *base14 = "Helvetica";
    if (strcmp(wm->font_short_name, "HeBo") == 0) base14 = "Helvetica-Bold";
    else if (strcmp(wm->font_short_name, "TiRo") == 0) base14 = "Times-Roman";
    else if (strcmp(wm->font_short_name, "Cour") == 0) base14 = "Courier";
    fz_var(base14);

    fz_font *font = NULL;
    fz_buffer *body = NULL, *ops = NULL, *merged = NULL, *part = NULL;
    unsigned char *deflated = NULL;
    pdf_obj *gs = NULL, *s_new = NULL, *sdict = NULL;
    fz_var(font); fz_var(body); fz_var(ops); fz_var(merged); fz_var(part); fz_var(deflated);
    fz_var(gs); fz_var(s_new); fz_var(sdict);
    fz_try(ctx) {
        font = fz_new_base14_font(ctx, base14);

        fz_rect pb = fz_bound_page(ctx, (fz_page *)ppage);
        double W = pb.x1 - pb.x0, H = pb.y1 - pb.y0;
        fz_rect mediabox; fz_matrix ctm;
        pdf_page_transform(ctx, ppage, &mediabox, &ctm);
        fz_matrix flip = fz_make_matrix(1, 0, 0, -1, 0, (float)H);
        fz_matrix m = fz_concat(fz_rotate((float)wm->rotation_deg),
                      fz_concat(fz_translate((float)(W / 2.0), (float)(H / 2.0)),
                      fz_concat(flip, fz_invert_matrix(ctm))));

        WatermarkConfig eff = *wm;
        eff.font_size_pt = watermark_effective_size_pt(wm, W, H);
        double text_w = 0;
        int missing = 0;
        ops = watermark_outline_ops(ctx, font, wm->text, eff.font_size_pt, &text_w, &missing);
        if (missing) LOG_WORKER("watermark: %d character(s) without a glyph, skipped", missing);

        body = fz_new_buffer(ctx, 8192);
        fz_append_printf(ctx, body, "q\n%g %g %g %g %g %g cm\n", m.a, m.b, m.c, m.d, m.e, m.f);
        fz_append_printf(ctx, body, "/PVWmGS gs\n%g %g %g rg\n", wm->color[0], wm->color[1], wm->color[2]);
        TileEmit te = { ctx, body, ops };
        if (wm->tiled) watermark_tile_foreach(&eff, text_w, W, H, emit_tile, &te);
        else emit_tile(0.0, -eff.font_size_pt * 0.35, &te);
        fz_append_string(ctx, body, "Q\n");

        pdf_obj *page_obj = ppage->obj;
        pdf_obj *res = pdf_dict_get(ctx, page_obj, PDF_NAME(Resources));
        if (!res) {
            pdf_obj *inherited = pdf_page_resources(ctx, ppage);
            pdf_dict_put_drop(ctx, page_obj, PDF_NAME(Resources),
                              inherited ? pdf_copy_dict(ctx, inherited) : pdf_new_dict(ctx, pdoc, 2));
            res = pdf_dict_get(ctx, page_obj, PDF_NAME(Resources));
        }
        gs = pdf_new_dict(ctx, pdoc, 2);
        pdf_dict_put_real(ctx, gs, PDF_NAME(ca), wm->opacity);
        pdf_dict_put_real(ctx, gs, PDF_NAME(CA), wm->opacity);
        pdf_dict_putp(ctx, res, "ExtGState/PVWmGS", gs);

        merged = fz_new_buffer(ctx, 16384);
        fz_append_string(ctx, merged, "q\n");
        pdf_obj *old = pdf_dict_get(ctx, page_obj, PDF_NAME(Contents));
        int n_old = pdf_is_array(ctx, old) ? pdf_array_len(ctx, old) : (old ? 1 : 0);
        for (int i = 0; i < n_old; i++) {
            pdf_obj *s = pdf_is_array(ctx, old) ? pdf_array_get(ctx, old, i) : old;
            if (!pdf_is_stream(ctx, s)) continue;
            part = pdf_load_stream(ctx, s);
            fz_append_buffer(ctx, merged, part);
            fz_drop_buffer(ctx, part);
            part = NULL;
            fz_append_byte(ctx, merged, '\n');
        }
        fz_append_string(ctx, merged, "Q\n");
        fz_append_buffer(ctx, merged, body);

        size_t dlen = 0;
        deflated = fz_new_deflated_data_from_buffer(ctx, &dlen, merged, FZ_DEFLATE_DEFAULT);
        fz_drop_buffer(ctx, merged);
        merged = NULL;

        unsigned char *data = deflated;
        deflated = NULL;
        merged = fz_new_buffer_from_data(ctx, data, dlen);
        sdict = pdf_new_dict(ctx, pdoc, 2);
        pdf_dict_put(ctx, sdict, PDF_NAME(Filter), PDF_NAME(FlateDecode));
        s_new = pdf_add_stream(ctx, pdoc, merged, sdict, 1);
        pdf_dict_put(ctx, page_obj, PDF_NAME(Contents), s_new);
    }
    fz_always(ctx) {
        pdf_drop_obj(ctx, gs); pdf_drop_obj(ctx, s_new); pdf_drop_obj(ctx, sdict);
        fz_drop_buffer(ctx, body); fz_drop_buffer(ctx, ops); fz_drop_buffer(ctx, merged); fz_drop_buffer(ctx, part);
        fz_free(ctx, deflated);
        fz_drop_font(ctx, font);
    }
    fz_catch(ctx) {
        fz_rethrow(ctx);
    }
}

static inline gboolean annot_watermark_page(fz_context *ctx, pdf_document *pdoc, int page_no,
                                            const WatermarkConfig *wm) {
    volatile gboolean ok = FALSE;
    pdf_page *volatile wpage = NULL;
    fz_try(ctx) {
        wpage = page_load_pdf(ctx, pdoc, page_no);
        write_watermark_to_page(ctx, pdoc, wpage, wm);
        ok = TRUE;
    }
    fz_always(ctx) {
        fz_drop_page(ctx, (fz_page *)wpage);
    }
    fz_catch(ctx) {
        LOG_WORKER("save annotations: watermark on page %d skipped: %s", page_no, fz_caught_message(ctx));
    }
    return ok;
}

static inline gboolean annot_write_new_stroke(fz_context *ctx, pdf_document *pdoc, const Stroke *s, [[maybe_unused]] int i) {
    volatile gboolean ok = FALSE;

    fz_point *pts = stroke_points_baked(s);
    int count = s->n_pts;
    float color[3] = { (float)s->color[0], (float)s->color[1], (float)s->color[2] };

    pdf_page *volatile ppage = NULL;
    pdf_annot *volatile annot = NULL;
    fz_try(ctx) {
        ppage = page_load_pdf(ctx, pdoc, s->page_no);

        switch (s->shape) {
            case ANNOT_SHAPE_RECT:
            case ANNOT_SHAPE_ELLIPSE: {
                annot = pdf_create_annot(ctx, ppage,
                    s->shape == ANNOT_SHAPE_RECT ? PDF_ANNOT_SQUARE : PDF_ANNOT_CIRCLE);
                fz_rect rect;
                if (s->rotation != 0.0f) {

                    double ox0 = fmin(s->pts[0].x, s->pts[1].x), oy0 = fmin(s->pts[0].y, s->pts[1].y);
                    double ox1 = fmax(s->pts[0].x, s->pts[1].x), oy1 = fmax(s->pts[0].y, s->pts[1].y);
                    double cx = (ox0 + ox1) / 2.0, cy = (oy0 + oy1) / 2.0;
                    double c = cos(s->rotation), sn = sin(s->rotation);
                    double corners[4][2] = { {ox0,oy0}, {ox1,oy0}, {ox1,oy1}, {ox0,oy1} };
                    double bx0 = 1e300, by0 = 1e300, bx1 = -1e300, by1 = -1e300;
                    for (int c4 = 0; c4 < 4; c4++) {
                        double dx = corners[c4][0] - cx, dy = corners[c4][1] - cy;
                        double rx = cx + dx * c - dy * sn, ry = cy + dx * sn + dy * c;
                        bx0 = fmin(bx0, rx); bx1 = fmax(bx1, rx);
                        by0 = fmin(by0, ry); by1 = fmax(by1, ry);
                    }
                    rect = fz_make_rect((float)bx0, (float)by0, (float)bx1, (float)by1);
                } else {
                    rect = fz_make_rect(
                        (float)fmin(s->pts[0].x, s->pts[1].x), (float)fmin(s->pts[0].y, s->pts[1].y),
                        (float)fmax(s->pts[0].x, s->pts[1].x), (float)fmax(s->pts[0].y, s->pts[1].y));
                }
                pdf_set_annot_rect(ctx, annot, rect);
                pdf_set_annot_color(ctx, annot, 3, color);
                pdf_set_annot_border_width(ctx, annot, (float)s->width_pt);
                break;
            }
            case ANNOT_SHAPE_LINE:
            case ANNOT_SHAPE_ARROW: {
                annot = pdf_create_annot(ctx, ppage, PDF_ANNOT_LINE);
                pdf_set_annot_line(ctx, annot, pts[0], pts[1]);
                pdf_set_annot_color(ctx, annot, 3, color);
                pdf_set_annot_border_width(ctx, annot, (float)s->width_pt);
                if (s->shape == ANNOT_SHAPE_ARROW)
                    pdf_set_annot_line_ending_styles(ctx, annot, PDF_ANNOT_LE_NONE, PDF_ANNOT_LE_CLOSED_ARROW);
                break;
            }
            case ANNOT_SHAPE_POLYGON:
            case ANNOT_SHAPE_POLYLINE: {
                annot = pdf_create_annot(ctx, ppage,
                    s->shape == ANNOT_SHAPE_POLYGON ? PDF_ANNOT_POLYGON : PDF_ANNOT_POLY_LINE);
                pdf_set_annot_vertices(ctx, annot, count, pts);
                pdf_set_annot_color(ctx, annot, 3, color);
                pdf_set_annot_border_width(ctx, annot, (float)s->width_pt);
                if (s->shape == ANNOT_SHAPE_POLYGON && s->cloud > 0) {

                    pdf_add_annot_vertex(ctx, annot, pts[0]);
                    pdf_set_annot_border_effect(ctx, annot, PDF_BORDER_EFFECT_CLOUDY);
                    pdf_set_annot_border_effect_intensity(ctx, annot, s->cloud);
                    pdf_set_annot_intent(ctx, annot, PDF_ANNOT_IT_POLYGON_CLOUD);
                }
                break;
            }
            default: {
                annot = pdf_create_annot(ctx, ppage, PDF_ANNOT_INK);
                pdf_set_annot_ink_list(ctx, annot, 1, &count, pts);
                pdf_set_annot_color(ctx, annot, 3, color);
                pdf_set_annot_border_width(ctx, annot, (float)s->width_pt);
                pdf_set_annot_opacity(ctx, annot, s->is_highlight ? 0.4f : 1.0f);
                break;
            }
        }
        pdf_update_annot(ctx, annot);
        ok = TRUE;
    }
    fz_always(ctx) {
        pdf_drop_annot(ctx, annot);
        fz_drop_page(ctx, (fz_page *)ppage);
    }
    fz_catch(ctx) {
        LOG_WORKER("save annotations: stroke %d (page %d) skipped: %s",
                   i, s->page_no, fz_caught_message(ctx));
    }
    g_free(pts);
    return ok;
}

static inline gboolean annot_write_text_markup(fz_context *ctx, pdf_document *pdoc, const TextMarkup *m, [[maybe_unused]] int i,
                                               const GArray *skew = NULL) {
    volatile gboolean ok = FALSE;
    fz_quad *quads = g_new(fz_quad, m->n_quads);
    double *corners = g_new(double, 8 * (size_t)m->n_quads);
    for (int q = 0; q < m->n_quads; q++) {
        double *r = &m->quads[q * 4];
        const MarkupSkewQuad *sk = skew ? markup_skew_find((const MarkupSkewQuad *)skew->data, (int)skew->len,
                                                           m->page_no, r)
                                        : NULL;
        if (sk) {
            memcpy(&corners[q * 8], sk->c, sizeof(sk->c));
        } else {
            corners[q * 8 + 0] = r[0]; corners[q * 8 + 1] = r[1];
            corners[q * 8 + 2] = r[2]; corners[q * 8 + 3] = r[1];
            corners[q * 8 + 4] = r[0]; corners[q * 8 + 5] = r[3];
            corners[q * 8 + 6] = r[2]; corners[q * 8 + 7] = r[3];
        }
        quads[q].ul = fz_make_point((float)corners[q * 8 + 0], (float)corners[q * 8 + 1]);
        quads[q].ur = fz_make_point((float)corners[q * 8 + 2], (float)corners[q * 8 + 3]);
        quads[q].ll = fz_make_point((float)corners[q * 8 + 4], (float)corners[q * 8 + 5]);
        quads[q].lr = fz_make_point((float)corners[q * 8 + 6], (float)corners[q * 8 + 7]);
    }
    volatile enum pdf_annot_type subtype;
    switch (m->kind) {
        case TEXT_MARKUP_UNDERLINE: subtype = PDF_ANNOT_UNDERLINE; break;
        case TEXT_MARKUP_STRIKEOUT: subtype = PDF_ANNOT_STRIKE_OUT; break;
        case TEXT_MARKUP_SQUIGGLY: subtype = PDF_ANNOT_SQUIGGLY; break;
        default: subtype = PDF_ANNOT_HIGHLIGHT; break;
    }
    pdf_page *volatile ppage = NULL;
    pdf_annot *volatile created = NULL;
    fz_try(ctx) {
        ppage = page_load_pdf(ctx, pdoc, m->page_no);
        pdf_annot *annot;
        if (m->from_pdf) {

            annot = NULL;
            for (pdf_annot *a = pdf_first_annot(ctx, ppage); a; a = pdf_next_annot(ctx, a)) {
                if (pdf_to_num(ctx, pdf_annot_obj(ctx, a)) == m->pdf_obj_num) { annot = a; break; }
            }
            if (!annot)
                fz_throw(ctx, FZ_ERROR_GENERIC, "original markup annotation not found (obj %d)", m->pdf_obj_num);
        } else {
            created = annot = pdf_create_annot(ctx, ppage, subtype);
        }
        pdf_set_annot_quad_points(ctx, annot, m->n_quads, quads);
        float color[3] = { (float)m->color[0], (float)m->color[1], (float)m->color[2] };
        pdf_set_annot_color(ctx, annot, 3, color);
        if (m->kind == TEXT_MARKUP_HIGHLIGHT) {

            pdf_set_annot_opacity(ctx, annot, (float)TEXT_MARKUP_HIGHLIGHT_ALPHA);
        } else if (pdf_annot_has_border(ctx, annot)) {

            pdf_set_annot_border_width(ctx, annot, (float)m->width_pt);
        }
        pdf_update_annot(ctx, annot);
        write_text_markup_appearance(ctx, pdoc, ppage, annot, m, corners);
        ok = TRUE;
    }
    fz_always(ctx) {
        pdf_drop_annot(ctx, created);
        fz_drop_page(ctx, (fz_page *)ppage);
    }
    fz_catch(ctx) {
        LOG_WORKER("save annotations: text markup %d (page %d) skipped: %s",
                   i, m->page_no, fz_caught_message(ctx));
    }
    g_free(quads);
    g_free(corners);
    return ok;
}

static inline void annot_collect_skew_quads(fz_context *ctx, pdf_document *pdoc, const TextMarkup *markups,
                                            int n_markups, GArray *out) {
    GArray *done = g_array_new(FALSE, FALSE, sizeof(int));
    for (int i = 0; i < n_markups; i++) {
        const TextMarkup *m = &markups[i];
        if (m->n_quads <= 0 || (m->from_pdf && !m->dirty)) continue;
        gboolean seen = FALSE;
        for (guint d = 0; d < done->len && !seen; d++) seen = g_array_index(done, int, d) == m->page_no;
        if (seen) continue;
        g_array_append_val(done, m->page_no);

        pdf_page *volatile ppage = NULL;
        fz_try(ctx) {
            ppage = page_load_pdf(ctx, pdoc, m->page_no);
            for (pdf_annot *a = pdf_first_annot(ctx, ppage); a; a = pdf_next_annot(ctx, a)) {
                enum pdf_annot_type t = pdf_annot_type(ctx, a);
                if (t != PDF_ANNOT_HIGHLIGHT && t != PDF_ANNOT_UNDERLINE &&
                    t != PDF_ANNOT_STRIKE_OUT && t != PDF_ANNOT_SQUIGGLY)
                    continue;
                int nq = pdf_annot_quad_point_count(ctx, a);
                for (int k = 0; k < nq; k++) {
                    fz_quad q = pdf_annot_quad_point(ctx, a, k);
                    const double raw[8] = { q.ul.x, q.ul.y, q.ur.x, q.ur.y, q.ll.x, q.ll.y, q.lr.x, q.lr.y };
                    if (markup_quad_is_axis_aligned(raw)) continue;
                    MarkupSkewQuad e;
                    e.page_no = m->page_no;
                    markup_quad_normalize(raw, e.c);
                    markup_quad_bbox(raw, e.bbox);
                    g_array_append_val(out, e);
                }
            }
        }
        fz_always(ctx) {
            fz_drop_page(ctx, (fz_page *)ppage);
        }
        fz_catch(ctx) {
            LOG_WORKER("save annotations: skewed text markup quads of page %d not read: %s",
                       m->page_no, fz_caught_message(ctx));
        }
    }
    g_array_free(done, TRUE);
}

static inline gboolean annot_write_text_annot(fz_context *ctx, pdf_document *pdoc, const TextAnnot *t, [[maybe_unused]] int i) {
    volatile gboolean ok = FALSE;
    pdf_page *volatile ppage = NULL;
    pdf_annot *volatile created = NULL;
    fz_try(ctx) {
        ppage = page_load_pdf(ctx, pdoc, t->page_no);
        pdf_annot *annot;
        if (t->from_pdf) {

            annot = NULL;
            for (pdf_annot *a = pdf_first_annot(ctx, ppage); a; a = pdf_next_annot(ctx, a)) {
                if (pdf_to_num(ctx, pdf_annot_obj(ctx, a)) == t->pdf_obj_num) { annot = a; break; }
            }
            if (!annot) fz_throw(ctx, FZ_ERROR_GENERIC, "original note annotation not found (obj %d)", t->pdf_obj_num);
        } else {
            created = annot = pdf_create_annot(ctx, ppage,
                t->kind == TEXT_ANNOT_NOTE ? PDF_ANNOT_TEXT : PDF_ANNOT_FREE_TEXT);
        }

        const gboolean freetext_rotated = t->kind == TEXT_ANNOT_FREETEXT && t->rotation != 0.0f;
        fz_rect rect = fz_make_rect((float)t->x0, (float)t->y0, (float)t->x1, (float)t->y1);
        pdf_set_annot_rect(ctx, annot, rect);

        pdf_set_annot_contents(ctx, annot, t->contents ? t->contents : "");
        float color[3] = { (float)t->color[0], (float)t->color[1], (float)t->color[2] };
        if (t->kind == TEXT_ANNOT_NOTE) {
            pdf_set_annot_icon_name(ctx, annot, "Comment");
            pdf_set_annot_color(ctx, annot, 3, color);
        } else {

            pdf_set_annot_default_appearance(ctx, annot, "Helv", 10.0f, 3, color);
            if (t->rich_contents) {

                char ds[96];
                g_snprintf(ds, sizeof ds, "font-family:Helvetica;font-size:10pt;color:#%02x%02x%02x",
                           (int)(CLAMP(t->color[0], 0.0, 1.0) * 255 + 0.5),
                           (int)(CLAMP(t->color[1], 0.0, 1.0) * 255 + 0.5),
                           (int)(CLAMP(t->color[2], 0.0, 1.0) * 255 + 0.5));
                pdf_set_annot_rich_contents(ctx, annot, t->contents ? t->contents : "", t->rich_contents);
                pdf_set_annot_rich_defaults(ctx, annot, ds);
            }
        }
        pdf_update_annot(ctx, annot);

        if (freetext_rotated) freetext_rotation_write(ctx, ppage, annot, t->rotation);

        if (t->kind == TEXT_ANNOT_FREETEXT && t->link_uri)
            annot_link_set(ctx, pdoc, ppage->obj, pdf_annot_obj(ctx, annot), t->link_uri);
        ok = TRUE;
    }
    fz_always(ctx) {
        pdf_drop_annot(ctx, created);
        fz_drop_page(ctx, (fz_page *)ppage);
    }
    fz_catch(ctx) {
        LOG_WORKER("save annotations: text annot %d (page %d) skipped: %s",
                   i, t->page_no, fz_caught_message(ctx));
    }
    return ok;
}

static inline void worker_place_moved_note_popup(fz_context *ctx, pdf_document *pdoc, const TextAnnot *t) {
    pdf_page *volatile ppage = NULL;
    fz_try(ctx) {
        ppage = page_load_pdf(ctx, pdoc, t->page_no);
        for (pdf_annot *a = pdf_first_annot(ctx, ppage); a; a = pdf_next_annot(ctx, a)) {
            if (pdf_to_num(ctx, pdf_annot_obj(ctx, a)) != t->pdf_obj_num) continue;
            if (pdf_annot_has_popup(ctx, a))
                pdf_set_annot_popup(ctx, a, fz_make_rect((float)t->x1 + 4.0f, (float)t->y0,
                                                          (float)t->x1 + 204.0f, (float)t->y0 + 100.0f));
            break;
        }
    }
    fz_always(ctx) {
        fz_drop_page(ctx, (fz_page *)ppage);
    }
    fz_catch(ctx) {
        LOG_WORKER("save annotations: popup of the moved note (obj %d) not repositioned: %s",
                   t->pdf_obj_num, fz_caught_message(ctx));
    }
}

#ifdef PDFVIEWER_WITH_FORMS

static inline void annot_field_mark_dirty(fz_context *ctx, pdf_document *pdoc, pdf_obj *field) {
    pdf_obj *kids = pdf_dict_get(ctx, field, PDF_NAME(Kids));
    int n = pdf_array_len(ctx, kids);
    for (int i = 0; i < n; i++) annot_field_mark_dirty(ctx, pdoc, pdf_array_get(ctx, kids, i));
    pdf_dirty_obj(ctx, field);
    pdoc->resynth_required = 1;
}

static inline void annot_choice_set_values(fz_context *ctx, pdf_document *pdoc, pdf_annot *widget,
                                           int n, char **vals) {
    pdf_obj *field = pdf_annot_obj(ctx, widget);
    pdf_obj *volatile arr = NULL;
    pdf_begin_operation(ctx, pdoc, "Set choice");
    fz_try(ctx) {
        arr = pdf_new_array(ctx, pdoc, n);
        for (int k = 0; k < n; k++) pdf_array_push_text_string(ctx, arr, vals[k]);
        pdf_dict_put(ctx, field, PDF_NAME(V), arr);
        pdf_dict_del(ctx, field, PDF_NAME(I));
        annot_field_mark_dirty(ctx, pdoc, field);
        pdf_end_operation(ctx, pdoc);
    }
    fz_always(ctx) {
        pdf_drop_obj(ctx, arr);
    }
    fz_catch(ctx) {
        pdf_abandon_operation(ctx, pdoc);
        fz_rethrow(ctx);
    }
}

static inline gboolean annot_apply_field_edit(fz_context *ctx, pdf_document *pdoc, const FormFieldEdit *e) {
    volatile gboolean ok = FALSE;
    pdf_page *volatile ppage = NULL;
    char **volatile parts = NULL;
    fz_try(ctx) {
        ppage = page_load_pdf(ctx, pdoc, e->page_no);
        pdf_annot *widget = pdf_first_widget(ctx, ppage);
        for (int k = 0; widget && k < e->field_index; k++) widget = pdf_next_widget(ctx, widget);
        if (widget) {
            pdf_obj *field = pdf_annot_obj(ctx, widget);
            int wflags = pdf_field_flags(ctx, field);

            if (pdf_widget_type(ctx, widget) == PDF_WIDGET_TYPE_LISTBOX &&
                (wflags & PDF_CH_FIELD_IS_MULTI_SELECT)) {
                parts = g_strsplit(e->value ? e->value : "", "\n", -1);
                int n = 0;
                while (parts[n]) n++;
                if (n == 1 && parts[0][0] == '\0') n = 0;
                if (n == 1) {
                    const char *one = parts[0];
                    pdf_choice_widget_set_value(ctx, widget, 1, &one);
                } else {
                    annot_choice_set_values(ctx, pdoc, widget, n, parts);
                }
            } else {
                pdf_set_field_value(ctx, pdoc, field, e->value, 1);
            }
            pdf_update_widget(ctx, widget);
            ok = TRUE;
        } else {
            LOG_WORKER("save form fields: page %d field %d not found (document changed since open?)",
                       e->page_no, e->field_index);
        }
    }
    fz_always(ctx) {
        g_strfreev(parts);
        fz_drop_page(ctx, (fz_page *)ppage);
    }
    fz_catch(ctx) {
        LOG_WORKER("save form fields: page %d field %d skipped: %s",
                   e->page_no, e->field_index, fz_caught_message(ctx));
    }
    return ok;
}
#endif

static inline gboolean annot_is_flattenable(fz_context *ctx, pdf_annot *a) {
    enum pdf_annot_type atype = pdf_annot_type(ctx, a);
    int aflags = pdf_annot_flags(ctx, a);
    pdf_obj *ap_n = pdf_dict_getl(ctx, pdf_annot_obj(ctx, a), PDF_NAME(AP), PDF_NAME(N), NULL);
    return annot_type_is_flattenable(atype) && !(aflags & (PDF_ANNOT_IS_HIDDEN | PDF_ANNOT_IS_NO_VIEW))
        && ap_n && pdf_is_stream(ctx, ap_n);
}

static inline void annot_collect_flattenable(fz_context *ctx, pdf_page *ppage, GArray *objs) {
    for (pdf_annot *a = pdf_first_annot(ctx, ppage); a; a = pdf_next_annot(ctx, a)) {
        fz_try(ctx) {
            if (annot_is_flattenable(ctx, a)) {
                int num = pdf_to_num(ctx, pdf_annot_obj(ctx, a));
                g_array_append_val(objs, num);
            }
        }
        fz_catch(ctx) {
            LOG_WORKER("flatten annotations: annotation not counted: %s", fz_caught_message(ctx));
        }
    }
}

static inline int annot_flatten_page(fz_context *ctx, pdf_document *pdoc, int page_no, volatile int *flattened_count) {
    pdf_page *ppage = NULL;
    fz_var(ppage);
    fz_try(ctx) { ppage = page_load_pdf(ctx, pdoc, page_no); }
    fz_catch(ctx) {
        LOG_WORKER("flatten annotations: page %d could not be loaded: %s", page_no, fz_caught_message(ctx));
        return 1;
    }

    volatile int errors = 0;
    volatile int page_wrapped = 0;
    pdf_annot * volatile a = pdf_first_annot(ctx, ppage);
    while (a) {
        pdf_annot * volatile next = pdf_next_annot(ctx, a);

        fz_buffer *volatile cbuf = NULL, *volatile open_buf = NULL, *volatile close_buf = NULL;
        pdf_obj *volatile new_stream_ref = NULL, *volatile fresh_contents = NULL;
        fz_try(ctx) {
            if (annot_is_flattenable(ctx, a)) {
                pdf_obj *annot_obj = pdf_annot_obj(ctx, a);
                pdf_obj *ap_n = pdf_dict_getl(ctx, annot_obj, PDF_NAME(AP), PDF_NAME(N), NULL);
                fz_matrix ap_matrix = pdf_dict_get_matrix(ctx, ap_n, PDF_NAME(Matrix));
                fz_rect ap_bbox = pdf_dict_get_rect(ctx, ap_n, PDF_NAME(BBox));
                fz_rect rect = pdf_dict_get_rect(ctx, annot_obj, PDF_NAME(Rect));

                double tb_w = ap_bbox.x1 - ap_bbox.x0, tb_h = ap_bbox.y1 - ap_bbox.y0;
                fz_rect tb = fz_transform_rect(ap_bbox, ap_matrix);
                double sx = (tb.x1 - tb.x0) != 0 && tb_w != 0 ? (double)(rect.x1 - rect.x0) / (tb.x1 - tb.x0) : 1.0;
                double sy = (tb.y1 - tb.y0) != 0 && tb_h != 0 ? (double)(rect.y1 - rect.y0) / (tb.y1 - tb.y0) : 1.0;
                fz_matrix fit = fz_concat(fz_translate((float)-tb.x0, (float)-tb.y0),
                                fz_concat(fz_scale((float)sx, (float)sy),
                                          fz_translate(rect.x0, rect.y0)));
                fz_matrix full = fz_concat(ap_matrix, fit);

                pdf_obj *res = ensure_page_local_resources(ctx, pdoc, ppage);
                pdf_obj *xobj_dict = pdf_dict_get(ctx, res, PDF_NAME(XObject));
                if (!xobj_dict) {
                    xobj_dict = pdf_new_dict(ctx, pdoc, 4);
                    pdf_dict_put_drop(ctx, res, PDF_NAME(XObject), xobj_dict);
                }

                char xobj_name[24];
                int suffix = 0;
                do { g_snprintf(xobj_name, sizeof(xobj_name), "PdfvFlat%d", suffix++); }
                while (pdf_dict_gets(ctx, xobj_dict, xobj_name));
                pdf_dict_puts(ctx, xobj_dict, xobj_name, ap_n);

                cbuf = fz_new_buffer(ctx, 96);
                fz_append_string(ctx, cbuf, "q\n");
                fz_append_printf(ctx, cbuf, "%g %g %g %g %g %g cm\n",
                                 full.a, full.b, full.c, full.d, full.e, full.f);
                fz_append_printf(ctx, cbuf, "/%s Do\nQ\n", xobj_name);
                new_stream_ref = pdf_add_stream(ctx, pdoc, cbuf, NULL, 0);

                pdf_obj *contents = pdf_dict_get(ctx, ppage->obj, PDF_NAME(Contents));

                int q_close = 0;
                if (contents && !page_wrapped) q_close = page_unbalanced_q_depth(ctx, pdoc, ppage, contents) + 1;
                pdf_obj *contents_array;
                if (pdf_is_array(ctx, contents)) {
                    contents_array = contents;
                } else {
                    contents_array = fresh_contents = pdf_new_array(ctx, pdoc, contents ? 2 : 1);
                    if (contents) pdf_array_push(ctx, contents_array, contents);
                    fresh_contents = NULL;
                    pdf_dict_put_drop(ctx, ppage->obj, PDF_NAME(Contents), contents_array);
                }
                if (q_close > 0) {
                    open_buf = fz_new_buffer(ctx, 4);
                    fz_append_string(ctx, open_buf, "q\n");
                    pdf_array_insert_drop(ctx, contents_array, pdf_add_stream(ctx, pdoc, open_buf, NULL, 0), 0);
                    close_buf = fz_new_buffer(ctx, 2 * q_close);
                    for (int qi = 0; qi < q_close; qi++) fz_append_string(ctx, close_buf, "Q\n");
                    pdf_array_push_drop(ctx, contents_array, pdf_add_stream(ctx, pdoc, close_buf, NULL, 0));
                    page_wrapped = 1;
                }
                pdf_obj *ref = new_stream_ref;
                new_stream_ref = NULL;
                pdf_array_push_drop(ctx, contents_array, ref);

                pdf_delete_annot(ctx, ppage, a);
                (*flattened_count)++;
            }
        }
        fz_always(ctx) {
            fz_drop_buffer(ctx, cbuf);
            fz_drop_buffer(ctx, open_buf);
            fz_drop_buffer(ctx, close_buf);
            pdf_drop_obj(ctx, new_stream_ref);
            pdf_drop_obj(ctx, fresh_contents);
        }
        fz_catch(ctx) {
            errors++;
            LOG_WORKER("flatten annotations: page %d annotation skipped: %s", page_no, fz_caught_message(ctx));
        }
        a = next;
    }
    fz_drop_page(ctx, (fz_page *)ppage);
    return errors;
}

#endif
