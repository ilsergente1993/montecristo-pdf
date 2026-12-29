#include "organize_jobs.h"

#include "app_state.h"
#include "../core/app_log.h"
#include "../core/tab_full.h"
#include "../model/organize.h"

static PagePlanEntry *copy_entries(const PagePlanEntry *entries, int n) {
    if (!entries || n <= 0) return NULL;
    return (PagePlanEntry *)g_memdup2(entries, sizeof(PagePlanEntry) * (gsize)n);
}

int organize_jobs_copy(App *app, const PagePlanEntry *entries, int n) {
    if (n <= 0) return -1;
    int doc_id = app->next_doc_id++;
    Job *job = g_new0(Job, 1);
    job->type = JOB_PAGES_COPY;
    job->doc_id = doc_id;
    job->page_plan = copy_entries(entries, n);
    job->page_plan_count = n;
    LOG_UI("organize: copy %d pages -> clipboard doc=%d", n, doc_id);
    app->pushJob(job);
    return doc_id;
}

void organize_jobs_open_source_as(App *app, int doc_id, const char *path, const char *password) {
    Job *job = g_new0(Job, 1);
    job->type = JOB_OPEN_SOURCE;
    job->doc_id = doc_id;
    job->path = g_strdup(path);
    job->password = g_strdup(password);
    LOG_UI("organize: open source doc=%d %s%s", doc_id, path, (password && password[0]) ? " (with password)" : "");
    app->pushJob(job);
}

int organize_jobs_open_source(App *app, const char *path, const char *password) {
    int doc_id = app->next_doc_id++;
    organize_jobs_open_source_as(app, doc_id, path, password);
    return doc_id;
}

int organize_jobs_blank_source(App *app, double w_pt, double h_pt) {
    int doc_id = app->next_doc_id++;
    Job *job = g_new0(Job, 1);
    job->type = JOB_BLANK_SOURCE;
    job->doc_id = doc_id;
    job->blank_w_pt = w_pt;
    job->blank_h_pt = h_pt;
    LOG_UI("organize: blank page %gx%g pt -> source doc=%d", w_pt, h_pt, doc_id);
    app->pushJob(job);
    return doc_id;
}

void organize_jobs_release_source(App *app, int doc_id) {
    if (app->tabByDocId(doc_id)) {
        LOG_UI("organize: release source doc=%d refused, it belongs to a tab", doc_id);
        return;
    }
    Job *job = g_new0(Job, 1);
    job->type = JOB_RELEASE_SOURCE;
    job->doc_id = doc_id;
    LOG_UI("organize: release source doc=%d", doc_id);
    app->pushJob(job);
}

void organize_jobs_export_pdf(App *app, int doc_id, const PagePlanEntry *entries, int n, const char *path) {
    Job *job = g_new0(Job, 1);
    job->type = JOB_EXPORT_PAGES_PDF;
    job->doc_id = doc_id;
    job->path = g_strdup(path);
    job->page_plan = copy_entries(entries, n);
    job->page_plan_count = n;
    LOG_UI("organize: export %d pages to PDF, doc=%d -> %s", n, doc_id, path);
    app->pushJob(job);
}

void organize_jobs_export_images(App *app, int doc_id, const PagePlanEntry *entries, int n,
                                 const char *dir, const char *prefix, int format, int quality, int dpi) {
    Job *job = g_new0(Job, 1);
    job->type = JOB_EXPORT_PAGES_IMAGES;
    job->doc_id = doc_id;
    job->path = g_strdup(dir);
    job->export_prefix = g_strdup(prefix);
    job->export_format = format;
    job->export_quality = quality;
    job->export_dpi = dpi;
    job->page_plan = copy_entries(entries, n);
    job->page_plan_count = n;
    LOG_UI("organize: export %d pages as .%s at %d dpi, doc=%d -> %s/%s-NNN", n,
           page_export_extension(format), dpi, doc_id, dir, prefix ? prefix : "");
    app->pushJob(job);
}

void organize_jobs_attach_plan(Job *job, const PagePlan *plan, int doc_id, int page_count) {
    if (!job || !plan || plan->n <= 0) return;
    if (page_plan_is_identity(plan, doc_id, page_count)) return;
    g_free(job->page_plan);
    job->page_plan = copy_entries(plan->e, plan->n);
    job->page_plan_count = plan->n;
}

void organize_on_pages_copied(App *app, Result *r) {
    LOG_UI("organize: clipboard doc=%d ready, %d pages, error=%s", r->doc_id, r->page_count,
           r->error ? r->error : "(none)");
    organize_ops_clipboard_ready(app, r->doc_id, r->page_count, r->error);
}

void organize_on_source_opened(App *app, Result *r) {
    LOG_UI("organize: source doc=%d opened, %d pages, needs_password=%d wrong=%d error=%s", r->doc_id,
           r->page_count, r->needs_password, r->password_wrong, r->error ? r->error : "(none)");
    organize_ops_source_opened(app, r->doc_id, r->page_count, r->needs_password, r->password_wrong, r->error);
}

void organize_on_pages_exported(App *app, Result *r) {
    LOG_UI("organize: export for doc=%d done, %d files, error=%s", r->doc_id, r->pages_written,
           r->error ? r->error : "(none)");
    organize_ops_export_done(app, r->doc_id, r->pages_written, r->error);
}

void organize_on_pages_saved(App *app, Tab *tab, Result *r) {
    (void)r;
    LOG_UI("organize: doc=%d saved with page changes, now %d pages", tab->doc_id, tab->page_count);
    organize_ops_pages_saved(app, tab);
}
