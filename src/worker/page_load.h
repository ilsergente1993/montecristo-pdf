#ifndef PDFVIEWER_PAGE_LOAD_H
#define PDFVIEWER_PAGE_LOAD_H

#include <math.h>
#include <mupdf/fitz.h>
#include <mupdf/pdf.h>
#include "../core/cloud_geom.h"

static inline bool page_load_cloud_ok(fz_context *ctx, pdf_obj *annot, pdf_obj *be) {
    pdf_obj *subtype = pdf_dict_get(ctx, annot, PDF_NAME(Subtype));
    double perimeter = 0;
    if (pdf_name_eq(ctx, subtype, PDF_NAME(Square)) || pdf_name_eq(ctx, subtype, PDF_NAME(Circle))) {
        fz_rect r = pdf_dict_get_rect(ctx, annot, PDF_NAME(Rect));
        perimeter = 2 * (fabs((double)r.x1 - r.x0) + fabs((double)r.y1 - r.y0) + 2);
    } else if (pdf_name_eq(ctx, subtype, PDF_NAME(Polygon))) {
        pdf_obj *v = pdf_dict_get(ctx, annot, PDF_NAME(Vertices));
        int n = pdf_array_len(ctx, v) / 2;
        for (int i = 0; i < n; i++) {
            int j = (i + 1) % n;
            perimeter += hypot((double)pdf_array_get_real(ctx, v, 2 * j) - pdf_array_get_real(ctx, v, 2 * i),
                               (double)pdf_array_get_real(ctx, v, 2 * j + 1) - pdf_array_get_real(ctx, v, 2 * i + 1));
        }
    } else {
        return true;
    }

    double width = 1;
    pdf_obj *w = pdf_dict_get(ctx, pdf_dict_get(ctx, annot, PDF_NAME(BS)), PDF_NAME(W));
    if (!pdf_is_number(ctx, w)) w = pdf_array_get(ctx, pdf_dict_get(ctx, annot, PDF_NAME(Border)), 2);
    if (pdf_is_number(ctx, w)) width = pdf_to_real(ctx, w);
    double intensity = pdf_dict_get_real(ctx, be, PDF_NAME(I));
    if (intensity <= 0) return true;
    double spacing = intensity * 6.666667 + width * 0.8333333;
    return spacing > 0 && perimeter / spacing <= CLOUD_MAX_PUFFS;
}

static inline void page_load_drop_absurd_clouds(fz_context *ctx, pdf_document *pdoc, int page_no) {
    fz_try(ctx) {
        pdf_obj *annots = pdf_dict_get(ctx, pdf_lookup_page_obj(ctx, pdoc, page_no), PDF_NAME(Annots));
        int n = pdf_array_len(ctx, annots);
        for (int i = 0; i < n; i++) {
            pdf_obj *annot = pdf_array_get(ctx, annots, i);
            pdf_obj *be = pdf_dict_get(ctx, annot, PDF_NAME(BE));
            if (be && !page_load_cloud_ok(ctx, annot, be)) pdf_dict_del(ctx, annot, PDF_NAME(BE));
        }
    }
    fz_catch(ctx) {
    }
}

static inline pdf_page *page_load_pdf(fz_context *ctx, pdf_document *pdoc, int page_no) {
    page_load_drop_absurd_clouds(ctx, pdoc, page_no);
    return pdf_load_page(ctx, pdoc, page_no);
}

static inline fz_page *page_load(fz_context *ctx, fz_document *doc, int page_no) {
    pdf_document *pdoc = pdf_document_from_fz_document(ctx, doc);
    if (pdoc) page_load_drop_absurd_clouds(ctx, pdoc, page_no);
    return fz_load_page(ctx, doc, page_no);
}

static inline int page_count_or_error(fz_context *ctx, fz_document *doc) {
    int n = -1;
    fz_var(n);
    fz_try(ctx) { n = fz_count_pages(ctx, doc); }
    fz_catch(ctx) { n = -1; }
    return n;
}

#endif
