#ifndef PDFVIEWER_PAGE_PLAN_APPLY_H
#define PDFVIEWER_PAGE_PLAN_APPLY_H

#include <mupdf/fitz.h>
#include <mupdf/pdf.h>

#include "../model/page_plan.h"
#include "../model/page_export.h"

typedef fz_document *(*PagePlanLookupFn)(int doc_id, void *user);

pdf_document *page_plan_build_doc(fz_context *ctx, const PagePlanEntry *e, int n,
                                  PagePlanLookupFn lookup, void *user);

void page_plan_apply(fz_context *ctx, pdf_document *doc, int doc_id, const PagePlanEntry *e, int n,
                     PagePlanLookupFn lookup, void *user);

void page_plan_save_copy(fz_context *ctx, pdf_document *doc, int doc_id, const PagePlanEntry *e, int n,
                         PagePlanLookupFn lookup, void *user, const char *path,
                         const pdf_write_options *opts);

int page_plan_export_images(fz_context *ctx, const PagePlanEntry *e, int n,
                            PagePlanLookupFn lookup, void *user, const char *dir,
                            const char *prefix, int format, int quality, int dpi);

#endif
