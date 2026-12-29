#ifndef PDFVIEWER_PAGE_FILTER_H
#define PDFVIEWER_PAGE_FILTER_H

#include <mupdf/fitz.h>
#include <mupdf/pdf.h>

static inline void page_run_filtered(fz_context *ctx, fz_page *page, fz_device *dev,
                                     const int *hidden, int n_hidden, fz_cookie *cookie = NULL) {
    pdf_page *ppage = n_hidden > 0 ? pdf_page_from_fz_page(ctx, page) : NULL;
    if (!ppage) {
        fz_run_page(ctx, page, dev, fz_identity, cookie);
        return;
    }
    fz_run_page_contents(ctx, page, dev, fz_identity, cookie);
    for (pdf_annot *a = pdf_first_annot(ctx, ppage); a; a = pdf_next_annot(ctx, a)) {
        int num = pdf_to_num(ctx, pdf_annot_obj(ctx, a));
        int skip = 0;
        for (int k = 0; k < n_hidden && !skip; k++) skip = hidden[k] == num;
        if (!skip) pdf_run_annot(ctx, a, dev, fz_identity, cookie);
    }
    pdf_run_page_widgets(ctx, ppage, dev, fz_identity, cookie);
}

#endif
