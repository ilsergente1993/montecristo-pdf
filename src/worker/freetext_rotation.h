#ifndef PDFVIEWER_FREETEXT_ROTATION_H
#define PDFVIEWER_FREETEXT_ROTATION_H

#include <math.h>

#include <mupdf/fitz.h>
#include <mupdf/pdf.h>

static inline fz_matrix freetext_form_matrix(fz_matrix page_ctm, fz_rect bbox, double rad)
{
    fz_point c = fz_transform_point(fz_make_point((bbox.x0 + bbox.x1) / 2, (bbox.y0 + bbox.y1) / 2), page_ctm);
    double co = cos(rad), si = sin(rad);
    fz_matrix r = fz_make_matrix((float)co, (float)si, (float)-si, (float)co,
                                 (float)(c.x - c.x * co + c.y * si),
                                 (float)(c.y - c.x * si - c.y * co));
    return fz_concat(page_ctm, fz_concat(r, fz_invert_matrix(page_ctm)));
}

static inline void freetext_rotation_write(fz_context *ctx, pdf_page *ppage, pdf_annot *annot, double rad)
{
    pdf_obj *obj = pdf_annot_obj(ctx, annot);
    pdf_obj *ap_n = pdf_dict_getl(ctx, obj, PDF_NAME(AP), PDF_NAME(N), NULL);
    if (!pdf_is_stream(ctx, ap_n))
        fz_throw(ctx, FZ_ERROR_ARGUMENT, "free text without appearance stream");
    fz_rect bbox = pdf_dict_get_rect(ctx, ap_n, PDF_NAME(BBox));
    if (bbox.x1 <= bbox.x0 || bbox.y1 <= bbox.y0)
        fz_throw(ctx, FZ_ERROR_ARGUMENT, "free text with an empty appearance box");

    fz_matrix page_ctm;
    pdf_page_transform(ctx, ppage, NULL, &page_ctm);
    fz_matrix m = freetext_form_matrix(page_ctm, bbox, rad);
    pdf_dict_put_matrix(ctx, ap_n, PDF_NAME(Matrix), m);
    pdf_dict_put_rect(ctx, obj, PDF_NAME(Rect), fz_transform_rect(bbox, m));
}

static inline int freetext_rotation_read(fz_context *ctx, pdf_page *ppage, pdf_annot *annot,
                                         double *x0, double *y0, double *x1, double *y1, float *rot)
{
    pdf_obj *obj = pdf_annot_obj(ctx, annot);
    pdf_obj *ap_n = pdf_dict_getl(ctx, obj, PDF_NAME(AP), PDF_NAME(N), NULL);
    if (!pdf_is_stream(ctx, ap_n)) return 0;

    fz_matrix form = pdf_dict_get_matrix(ctx, ap_n, PDF_NAME(Matrix));

    if (fabsf(form.b) < 1e-4f && fabsf(form.c) < 1e-4f && form.a > 0 && form.d > 0) return 0;

    fz_rect bbox = pdf_dict_get_rect(ctx, ap_n, PDF_NAME(BBox));
    fz_rect rect = pdf_dict_get_rect(ctx, obj, PDF_NAME(Rect));
    if (bbox.x1 <= bbox.x0 || bbox.y1 <= bbox.y0) return 0;

    fz_rect tb = fz_transform_rect(bbox, form);
    float tw = tb.x1 - tb.x0, th = tb.y1 - tb.y0;
    if (tw <= 0 || th <= 0) return 0;
    fz_matrix to_rect = fz_concat(fz_translate(-tb.x0, -tb.y0),
                        fz_concat(fz_scale((rect.x1 - rect.x0) / tw, (rect.y1 - rect.y0) / th),
                                  fz_translate(rect.x0, rect.y0)));
    fz_matrix page_ctm;
    pdf_page_transform(ctx, ppage, NULL, &page_ctm);
    fz_matrix full = fz_concat(form, fz_concat(to_rect, page_ctm));

    fz_point u[4] = { fz_make_point(bbox.x0, bbox.y0), fz_make_point(bbox.x1, bbox.y0),
                      fz_make_point(bbox.x0, bbox.y1), fz_make_point(bbox.x1, bbox.y1) };
    int tl = 0, tr = 0, bl = 0;
    float best_tl = 1e30f, best_tr = -1e30f, best_bl = 1e30f;
    for (int i = 0; i < 4; i++) {
        fz_point p = fz_transform_point(u[i], page_ctm);
        if (p.x + p.y < best_tl) { best_tl = p.x + p.y; tl = i; }
        if (p.x - p.y > best_tr) { best_tr = p.x - p.y; tr = i; }
        if (p.x - p.y < best_bl) { best_bl = p.x - p.y; bl = i; }
    }
    fz_point a_tl = fz_transform_point(u[tl], full);
    fz_point a_tr = fz_transform_point(u[tr], full);
    fz_point a_bl = fz_transform_point(u[bl], full);

    double ux = a_tr.x - a_tl.x, uy = a_tr.y - a_tl.y;
    double vx = a_bl.x - a_tl.x, vy = a_bl.y - a_tl.y;
    double w = hypot(ux, uy), h = hypot(vx, vy);
    if (w <= 0 || h <= 0) return 0;

    if (ux * vy - uy * vx < 0.99 * w * h) return 0;
    double ang = atan2(uy, ux);
    if (fabs(ang) < 1e-4) return 0;

    double cx = (a_tr.x + a_bl.x) / 2.0, cy = (a_tr.y + a_bl.y) / 2.0;
    *x0 = cx - w / 2.0; *x1 = cx + w / 2.0;
    *y0 = cy - h / 2.0; *y1 = cy + h / 2.0;
    *rot = (float)ang;
    return 1;
}

#endif
