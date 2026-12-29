#ifndef PDFVIEWER_ANNOT_LINK_H
#define PDFVIEWER_ANNOT_LINK_H

#include <mupdf/fitz.h>
#include <mupdf/pdf.h>

#include "annot_page_move.h"

#define ANNOT_LINK_KEY "MCLink"

static inline const char *annot_link_uri(fz_context *ctx, pdf_obj *page_obj, pdf_obj *annot_obj) {
    pdf_obj *link = pdf_dict_gets(ctx, annot_obj, ANNOT_LINK_KEY);
    int num = pdf_to_num(ctx, link);
    if (num <= 0) return NULL;
    pdf_obj *arr = annot_move_annots_array(ctx, page_obj, 0);
    if (!arr || annot_move_find(ctx, arr, num) < 0) return NULL;
    if (!pdf_name_eq(ctx, pdf_dict_get(ctx, link, PDF_NAME(Subtype)), PDF_NAME(Link))) return NULL;
    pdf_obj *action = pdf_dict_get(ctx, link, PDF_NAME(A));
    if (!pdf_name_eq(ctx, pdf_dict_get(ctx, action, PDF_NAME(S)), PDF_NAME(URI))) return NULL;
    pdf_obj *uri = pdf_dict_get(ctx, action, PDF_NAME(URI));
    return pdf_is_string(ctx, uri) ? pdf_to_text_string(ctx, uri) : NULL;
}

static inline void annot_link_remove(fz_context *ctx, pdf_document *pdoc, pdf_obj *annot_obj) {
    pdf_obj *link = pdf_dict_gets(ctx, annot_obj, ANNOT_LINK_KEY);
    if (!link) return;
    int num = pdf_to_num(ctx, link);
    if (num > 0 && pdf_name_eq(ctx, pdf_dict_get(ctx, link, PDF_NAME(Subtype)), PDF_NAME(Link))) {
        int npages = pdf_count_pages(ctx, pdoc);
        for (int p = 0; p < npages; p++) {
            pdf_obj *page_obj = pdf_lookup_page_obj(ctx, pdoc, p);
            pdf_obj *arr = annot_move_annots_array(ctx, page_obj, 0);
            if (!arr || annot_move_find(ctx, arr, num) < 0) continue;
            arr = annot_move_annots_array(ctx, page_obj, 1);
            pdf_array_delete(ctx, arr, annot_move_find(ctx, arr, num));
        }
    }
    pdf_dict_dels(ctx, annot_obj, ANNOT_LINK_KEY);
}

static inline void annot_link_set(fz_context *ctx, pdf_document *pdoc, pdf_obj *page_obj,
                                  pdf_obj *annot_obj, const char *uri) {
    annot_link_remove(ctx, pdoc, annot_obj);
    if (!uri || !*uri) return;
    pdf_obj *volatile link = NULL;
    fz_try(ctx) {
        link = pdf_add_new_dict(ctx, pdoc, 8);
        pdf_dict_put(ctx, link, PDF_NAME(Type), PDF_NAME(Annot));
        pdf_dict_put(ctx, link, PDF_NAME(Subtype), PDF_NAME(Link));
        pdf_dict_put_rect(ctx, link, PDF_NAME(Rect), pdf_dict_get_rect(ctx, annot_obj, PDF_NAME(Rect)));
        pdf_obj *ap_n = pdf_dict_getl(ctx, annot_obj, PDF_NAME(AP), PDF_NAME(N), NULL);
        fz_matrix m = pdf_dict_get_matrix(ctx, ap_n, PDF_NAME(Matrix));
        if (m.b != 0 || m.c != 0) {
            fz_rect b = pdf_dict_get_rect(ctx, ap_n, PDF_NAME(BBox));

            const float corners[8] = { b.x0, b.y1, b.x1, b.y1, b.x0, b.y0, b.x1, b.y0 };
            pdf_obj *quad = pdf_dict_put_array(ctx, link, PDF_NAME(QuadPoints), 8);
            for (int i = 0; i < 8; i += 2) {
                fz_point p = fz_transform_point_xy(corners[i], corners[i + 1], m);
                pdf_array_push_real(ctx, quad, p.x);
                pdf_array_push_real(ctx, quad, p.y);
            }
        }
        pdf_obj *border = pdf_dict_put_array(ctx, link, PDF_NAME(Border), 3);
        for (int i = 0; i < 3; i++) pdf_array_push_int(ctx, border, 0);
        pdf_dict_put_int(ctx, link, PDF_NAME(F), 4);
        pdf_dict_put(ctx, link, PDF_NAME(P), page_obj);
        pdf_obj *action = pdf_dict_put_dict(ctx, link, PDF_NAME(A), 2);
        pdf_dict_put(ctx, action, PDF_NAME(S), PDF_NAME(URI));
        pdf_dict_put_string(ctx, action, PDF_NAME(URI), uri, strlen(uri));
        pdf_array_push(ctx, annot_move_annots_array(ctx, page_obj, 1), link);
        pdf_dict_puts(ctx, annot_obj, ANNOT_LINK_KEY, link);
    }
    fz_always(ctx)
        pdf_drop_obj(ctx, link);
    fz_catch(ctx)
        fz_rethrow(ctx);
}

#endif
