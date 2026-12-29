#ifndef PDFVIEWER_ORGANIZE_JOBS_H
#define PDFVIEWER_ORGANIZE_JOBS_H

#include "../core/types.h"
#include "../core/job.h"
#include "../core/result.h"
#include "../model/page_plan.h"
#include "../model/page_export.h"

#ifdef PDFVIEWER_WITH_ORGANIZE

int organize_jobs_copy(App *app, const PagePlanEntry *entries, int n);

int organize_jobs_open_source(App *app, const char *path, const char *password);
void organize_jobs_open_source_as(App *app, int doc_id, const char *path, const char *password);

int organize_jobs_blank_source(App *app, double w_pt, double h_pt);

void organize_jobs_release_source(App *app, int doc_id);

void organize_jobs_export_pdf(App *app, int doc_id, const PagePlanEntry *entries, int n, const char *path);

void organize_jobs_export_images(App *app, int doc_id, const PagePlanEntry *entries, int n,
                                 const char *dir, const char *prefix, int format, int quality, int dpi);

void organize_jobs_attach_plan(Job *job, const PagePlan *plan, int doc_id, int page_count);

void organize_on_pages_copied(App *app, Result *r);

void organize_on_source_opened(App *app, Result *r);

void organize_on_pages_exported(App *app, Result *r);

void organize_on_pages_saved(App *app, Tab *tab, Result *r);

#endif

#endif
