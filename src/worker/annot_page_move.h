#ifndef PDFVIEWER_ANNOT_PAGE_MOVE_H
#define PDFVIEWER_ANNOT_PAGE_MOVE_H

#include <mupdf/fitz.h>
#include <mupdf/pdf.h>

static inline pdf_obj *annot_move_annots_array(fz_context *ctx, pdf_obj *page_obj, int create)
{
    pdf_obj *arr = pdf_dict_get(ctx, page_obj, PDF_NAME(Annots));
    if (!pdf_is_array(ctx, arr)) {
        if (!create) return NULL;
        return pdf_dict_put_array(ctx, page_obj, PDF_NAME(Annots), 0);
    }
    if (create && pdf_is_indirect(ctx, arr)) {
        pdf_obj *copy = pdf_copy_array(ctx, arr);
        fz_try(ctx)
            pdf_dict_put(ctx, page_obj, PDF_NAME(Annots), copy);
        fz_always(ctx)
            pdf_drop_obj(ctx, copy);
        fz_catch(ctx)
            fz_rethrow(ctx);
        arr = pdf_dict_get(ctx, page_obj, PDF_NAME(Annots));
    }
    return arr;
}

static inline int annot_move_find(fz_context *ctx, pdf_obj *arr, int obj_num)
{
    int n = pdf_array_len(ctx, arr);
    for (int i = 0; i < n; i++)
        if (pdf_to_num(ctx, pdf_array_get(ctx, arr, i)) == obj_num) return i;
    return -1;
}

static inline int annot_move_to_page(fz_context *ctx, pdf_document *pdoc, int obj_num, int dest_pno, int *out_from_pno)
{
    if (out_from_pno) *out_from_pno = -1;
    int npages = pdf_count_pages(ctx, pdoc);
    if (obj_num <= 0 || dest_pno < 0 || dest_pno >= npages) return -1;

    pdf_obj *dest_page = pdf_lookup_page_obj(ctx, pdoc, dest_pno);
    pdf_obj *darr = annot_move_annots_array(ctx, dest_page, 0);
    if (darr && annot_move_find(ctx, darr, obj_num) >= 0) return 0;

    int from = -1;
    for (int p = 0; p < npages && from < 0; p++) {
        if (p == dest_pno) continue;
        pdf_obj *arr = annot_move_annots_array(ctx, pdf_lookup_page_obj(ctx, pdoc, p), 0);
        if (arr && annot_move_find(ctx, arr, obj_num) >= 0) from = p;
    }
    if (from < 0) return -1;

    pdf_obj *src_page = pdf_lookup_page_obj(ctx, pdoc, from);
    pdf_obj *annot = NULL, *popup = NULL;
    fz_var(annot);
    fz_var(popup);
    fz_try(ctx) {
        pdf_obj *sarr = annot_move_annots_array(ctx, src_page, 1);
        int idx = annot_move_find(ctx, sarr, obj_num);
        annot = pdf_keep_obj(ctx, pdf_array_get(ctx, sarr, idx));
        popup = pdf_keep_obj(ctx, pdf_dict_get(ctx, annot, PDF_NAME(Popup)));

        pdf_array_delete(ctx, sarr, idx);
        if (popup) {
            int pi = annot_move_find(ctx, sarr, pdf_to_num(ctx, popup));
            if (pi >= 0) pdf_array_delete(ctx, sarr, pi);
        }

        darr = annot_move_annots_array(ctx, dest_page, 1);
        pdf_array_push(ctx, darr, annot);
        if (popup && annot_move_find(ctx, darr, pdf_to_num(ctx, popup)) < 0)
            pdf_array_push(ctx, darr, popup);

        pdf_dict_put(ctx, annot, PDF_NAME(P), dest_page);
        if (popup && pdf_dict_get(ctx, popup, PDF_NAME(P)))
            pdf_dict_put(ctx, popup, PDF_NAME(P), dest_page);
    }
    fz_always(ctx) {
        pdf_drop_obj(ctx, popup);
        pdf_drop_obj(ctx, annot);
    }
    fz_catch(ctx)
        fz_rethrow(ctx);
    if (out_from_pno) *out_from_pno = from;
    return 1;
}

#endif
