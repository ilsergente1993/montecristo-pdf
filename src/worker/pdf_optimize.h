#ifndef PDFVIEWER_PDF_OPTIMIZE_H
#define PDFVIEWER_PDF_OPTIMIZE_H

#include <mupdf/pdf.h>

#include "../model/optimize_options.h"

void pdf_optimize_apply(fz_context *ctx, pdf_document *doc, const OptimizeOptions *o);

typedef struct {

    int xfa_kept;

    int images_not_reencoded;

    int was_repaired;
    int old_versions;
} OptimizeNotes;

void pdf_optimize_apply_ex(fz_context *ctx, pdf_document *doc, const OptimizeOptions *o, OptimizeNotes *notes);

pdf_write_options pdf_optimize_write_options(const OptimizeOptions *o);

void pdf_optimize_save(fz_context *ctx, pdf_document *doc, const OptimizeOptions *o, const char *path);

#endif
