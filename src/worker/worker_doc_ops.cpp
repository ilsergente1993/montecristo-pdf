#include <glib.h>
#include <glib/gi18n.h>
#include <mupdf/fitz.h>
#include <mupdf/pdf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/types.h"
#include "../core/job.h"
#include "../core/result.h"
#include "../core/constants.h"
#include "../core/app_log.h"
#include "worker_globals.h"
#include "worker_internal.h"
#include <glib/gstdio.h>
#include "sig_verify.h"
#include "eu_trust_list.h"
#include "pdf_optimize.h"
#ifdef PDFVIEWER_WITH_ORGANIZE
#include "page_plan_apply.h"
#endif

static gint64 file_size_or_zero(const char *path) {
    GStatBuf st;
    return g_stat(path, &st) == 0 ? (gint64)st.st_size : 0;
}

typedef struct {
    pdf_document *pdoc;
    const OptimizeOptions *o;
    OptimizeNotes notes;
} OptimizeSave;

static void write_optimized(fz_context *ctx, const char *path, void *data) {
    OptimizeSave *s = (OptimizeSave *)data;
    pdf_optimize_apply_ex(ctx, s->pdoc, s->o, &s->notes);
    pdf_write_options w = pdf_optimize_write_options(s->o);
    pdf_save_document(ctx, s->pdoc, path, &w);
}

void worker_do_optimize(int doc_id, const char *path, const OptimizeOptions *o, const char *dest_in) {
    [[maybe_unused]] gint64 t_start = g_get_monotonic_time();
    Result *r = g_new0(Result, 1);
    r->type = RESULT_OPTIMIZED;
    r->doc_id = doc_id;
    r->optimize_size_before = file_size_or_zero(path);

    fz_document *doc = worker_lookup_doc(doc_id);
    pdf_document *pdoc = doc ? pdf_document_from_fz_document(g_ctx, doc) : NULL;
    if (!pdoc) {
        r->error = g_strdup(doc ? _("only PDF files can be optimized") : _("document no longer open"));
        post_result(r);
        return;
    }

    const char *const dest = (dest_in && g_strcmp0(dest_in, path) != 0) ? dest_in : NULL;

    char *tmp = dest ? g_strdup(dest) : worker_temp_path_for(path);
    volatile gboolean written = FALSE;
    OptimizeSave save = { pdoc, o, {} };
    fz_try(g_ctx) {
        if (dest) worker_write_replacing(g_ctx, dest, write_optimized, &save);
        else worker_write_or_unlink(g_ctx, tmp, write_optimized, &save);
        written = TRUE;
    }
    fz_catch(g_ctx) {
        LOG_WORKER("optimize doc=%d FAILED: %s", doc_id, fz_caught_message(g_ctx));
        r->error = g_strdup_printf(_("unable to optimize the document: %s"), fz_caught_message(g_ctx));
    }
    r->optimize_xfa_kept = written && save.notes.xfa_kept;
    r->optimize_images_not_reencoded = written ? save.notes.images_not_reencoded : 0;
    r->optimize_was_repaired = written && save.notes.was_repaired;
    r->optimize_old_versions = written ? save.notes.old_versions : 0;
    gint64 after = written ? file_size_or_zero(tmp) : 0;
    if (dest) {

        if (written) {
            r->optimize_size_after = after;
            r->optimize_dest_path = g_strdup(dest);
        }
        g_hash_table_remove(g_docs, GINT_TO_POINTER(doc_id));
        fz_drop_document(g_ctx, doc);
        worker_do_open(doc_id, path, NULL, TRUE, NULL, FALSE);
    } else if (written && optimize_should_replace(o, r->optimize_size_before, after)) {

        r->optimize_size_after = after;
        worker_do_safe_rewrite_and_reopen_ex(doc_id, path, doc, pdoc, r, TRUE);
    } else {
        r->optimize_kept_original = written && !r->error;
        g_unlink(tmp);
        g_hash_table_remove(g_docs, GINT_TO_POINTER(doc_id));
        fz_drop_document(g_ctx, doc);
        worker_do_open(doc_id, path, NULL, TRUE, NULL, FALSE);
    }
    g_free(tmp);
    LOG_WORKER("optimize doc=%d: %" G_GINT64_FORMAT " -> %" G_GINT64_FORMAT " bytes%s in %" G_GINT64_FORMAT "ms",
               doc_id, r->optimize_size_before, after, r->optimize_kept_original ? " (original kept)" : "",
               (g_get_monotonic_time() - t_start) / 1000);
    post_result(r);
}

#ifdef PDFVIEWER_WITH_ORGANIZE

static fz_document *organize_lookup_doc(int doc_id, void *) {
    return worker_lookup_doc(doc_id);
}

typedef struct {
    pdf_document *pdoc;
    int doc_id;
    const PagePlanEntry *plan;
    int n;
    pdf_write_options *opts;
} PagePlanSave;

static void write_page_plan_copy(fz_context *ctx, const char *path, void *data) {
    PagePlanSave *s = (PagePlanSave *)data;
    page_plan_save_copy(ctx, s->pdoc, s->doc_id, s->plan, s->n, organize_lookup_doc, NULL, path, s->opts);
}

void worker_save_with_page_plan(int doc_id, const char *path, fz_document *doc, pdf_document *pdoc,
                                Result *r, const PagePlanEntry *plan, int n, gboolean save_as) {
    char *dest = save_as ? g_strdup(path) : worker_temp_path_for(path);
    volatile gboolean ok = FALSE;
    fz_try(g_ctx) {
        pdf_write_options opts = pdf_default_write_options;
        opts.do_incremental = 0;
        opts.do_garbage = 1;
        PagePlanSave save = { pdoc, doc_id, plan, n, &opts };

        if (save_as) worker_write_replacing(g_ctx, dest, write_page_plan_copy, &save);
        else worker_write_or_unlink(g_ctx, dest, write_page_plan_copy, &save);
        ok = TRUE;
    }
    fz_catch(g_ctx) {
        LOG_WORKER("save with page plan: doc=%d, %d entries -> %s FAILED: %s", doc_id, n, dest,
                   fz_caught_message(g_ctx));
        r->error = g_strdup_printf(_("unable to apply the page changes: %s"), fz_caught_message(g_ctx));
    }
    if (ok) LOG_WORKER("save with page plan: doc=%d, %d pages written to %s", doc_id, n, dest);
    if (ok && !save_as) {
        worker_do_safe_rewrite_and_reopen_ex(doc_id, path, doc, pdoc, r, TRUE);
        r->pages_changed = r->error == NULL;
    }
    g_free(dest);
}

void worker_do_pages_copy(int doc_id, const PagePlanEntry *plan, int n) {
    Result *r = g_new0(Result, 1);
    r->type = RESULT_PAGES_COPIED;
    r->doc_id = doc_id;
    pdf_document *pdoc = NULL;
    fz_var(pdoc);
    fz_try(g_ctx) {
        if (worker_lookup_doc(doc_id)) fz_throw(g_ctx, FZ_ERROR_ARGUMENT, "doc_id %d already in use", doc_id);
        pdoc = page_plan_build_doc(g_ctx, plan, n, organize_lookup_doc, NULL);
        r->page_count = pdf_count_pages(g_ctx, pdoc);
    }
    fz_catch(g_ctx) {
        LOG_WORKER("PAGES_COPY doc=%d FAILED: %s", doc_id, fz_caught_message(g_ctx));
        r->error = g_strdup_printf(_("unable to copy the pages: %s"), fz_caught_message(g_ctx));
        if (pdoc) pdf_drop_document(g_ctx, pdoc);
        pdoc = NULL;
    }
    if (pdoc) {
        g_hash_table_insert(g_docs, GINT_TO_POINTER(doc_id), &pdoc->super);
        LOG_WORKER("PAGES_COPY doc=%d: %d pages in memory", doc_id, r->page_count);
    }
    post_result(r);
}

void worker_do_open_source(int doc_id, const char *path, const char *password) {
    Result *r = g_new0(Result, 1);
    r->type = RESULT_SOURCE_OPENED;
    r->doc_id = doc_id;
    r->title = path ? g_path_get_basename(path) : NULL;
    fz_document *doc = NULL;
    fz_var(doc);
    fz_try(g_ctx) {
        if (worker_lookup_doc(doc_id)) fz_throw(g_ctx, FZ_ERROR_ARGUMENT, "doc_id %d already in use", doc_id);
        doc = fz_open_document(g_ctx, path);
        if (!pdf_document_from_fz_document(g_ctx, doc)) {
            r->error = g_strdup(_("the file is not a PDF document"));
        } else if (fz_needs_password(g_ctx, doc)
                   && !((password && password[0]) && fz_authenticate_password(g_ctx, doc, password))) {
            r->needs_password = TRUE;
            r->password_wrong = (password && password[0]) ? TRUE : FALSE;
        } else {
            r->page_count = fz_count_pages(g_ctx, doc);
            if (r->page_count <= 0) r->error = g_strdup(_("the document has no pages"));
        }
    }
    fz_catch(g_ctx) {
        LOG_WORKER("OPEN_SOURCE doc=%d %s FAILED: %s", doc_id, path, fz_caught_message(g_ctx));
        g_free(r->error);
        r->error = g_strdup(fz_caught_message(g_ctx));
    }
    if (doc && !r->error && !r->needs_password) {
        g_hash_table_insert(g_docs, GINT_TO_POINTER(doc_id), doc);
        LOG_WORKER("OPEN_SOURCE doc=%d %s: %d pages", doc_id, path, r->page_count);
    } else if (doc) {
        fz_drop_document(g_ctx, doc);
    }
    post_result(r);
}

void worker_do_blank_source(int doc_id, double w_pt, double h_pt) {
    Result *r = g_new0(Result, 1);
    r->type = RESULT_SOURCE_OPENED;
    r->doc_id = doc_id;
    pdf_document *pdoc = NULL;
    fz_buffer *contents = NULL;
    pdf_obj *page = NULL;
    fz_var(pdoc);
    fz_var(contents);
    fz_var(page);
    fz_try(g_ctx) {
        if (worker_lookup_doc(doc_id)) fz_throw(g_ctx, FZ_ERROR_ARGUMENT, "doc_id %d already in use", doc_id);
        if (!(w_pt >= 1 && w_pt <= 14400 && h_pt >= 1 && h_pt <= 14400))
            fz_throw(g_ctx, FZ_ERROR_ARGUMENT, "invalid page size %gx%g", w_pt, h_pt);
        pdoc = pdf_create_document(g_ctx);
        contents = fz_new_buffer(g_ctx, 1);
        page = pdf_add_page(g_ctx, pdoc, fz_make_rect(0, 0, (float)w_pt, (float)h_pt), 0, NULL, contents);
        pdf_insert_page(g_ctx, pdoc, -1, page);
        r->page_count = pdf_count_pages(g_ctx, pdoc);
    }
    fz_always(g_ctx) {
        pdf_drop_obj(g_ctx, page);
        fz_drop_buffer(g_ctx, contents);
    }
    fz_catch(g_ctx) {
        LOG_WORKER("BLANK_SOURCE doc=%d FAILED: %s", doc_id, fz_caught_message(g_ctx));
        r->error = g_strdup_printf(_("unable to create the blank page: %s"), fz_caught_message(g_ctx));
        if (pdoc) pdf_drop_document(g_ctx, pdoc);
        pdoc = NULL;
    }
    if (pdoc) {
        g_hash_table_insert(g_docs, GINT_TO_POINTER(doc_id), &pdoc->super);
        LOG_WORKER("BLANK_SOURCE doc=%d: %gx%g pt", doc_id, w_pt, h_pt);
    }
    post_result(r);
}

void worker_do_export_pages_pdf(int doc_id, const char *path, const PagePlanEntry *plan, int n) {
    Result *r = g_new0(Result, 1);
    r->type = RESULT_PAGES_EXPORTED;
    r->doc_id = doc_id;
    pdf_document *pdoc = NULL;
    fz_var(pdoc);
    fz_try(g_ctx) {
        pdoc = page_plan_build_doc(g_ctx, plan, n, organize_lookup_doc, NULL);
        pdf_write_options opts = pdf_default_write_options;
        opts.do_compress = 1;
        opts.do_garbage = 1;
        WorkerPdfSave save = { pdoc, &opts };
        worker_write_replacing(g_ctx, path, worker_write_pdf_save, &save);
        r->pages_written = 1;
    }
    fz_always(g_ctx) {
        pdf_drop_document(g_ctx, pdoc);
    }
    fz_catch(g_ctx) {
        LOG_WORKER("EXPORT_PAGES_PDF doc=%d -> %s FAILED: %s", doc_id, path, fz_caught_message(g_ctx));
        r->error = g_strdup_printf(_("unable to export the pages: %s"), fz_caught_message(g_ctx));
    }
    if (!r->error) LOG_WORKER("EXPORT_PAGES_PDF doc=%d: %d pages -> %s", doc_id, n, path);
    post_result(r);
}

void worker_do_export_pages_images(int doc_id, const char *dir, const PagePlanEntry *plan, int n,
                                   const char *prefix, int format, int quality, int dpi) {
    Result *r = g_new0(Result, 1);
    r->type = RESULT_PAGES_EXPORTED;
    r->doc_id = doc_id;
    fz_try(g_ctx) {
        r->pages_written = page_plan_export_images(g_ctx, plan, n, organize_lookup_doc, NULL, dir, prefix,
                                                   format, quality, dpi);
    }
    fz_catch(g_ctx) {
        LOG_WORKER("EXPORT_PAGES_IMAGES doc=%d -> %s FAILED: %s", doc_id, dir, fz_caught_message(g_ctx));
        r->error = g_strdup_printf(_("unable to export the pages: %s"), fz_caught_message(g_ctx));
    }
    if (!r->error) LOG_WORKER("EXPORT_PAGES_IMAGES doc=%d: %d files in %s", doc_id, r->pages_written, dir);
    post_result(r);
}
#endif

void worker_do_verify_signatures(int doc_id, const char *trust_dir, int online) {
    [[maybe_unused]] gint64 t_start = g_get_monotonic_time();
    Result *r = g_new0(Result, 1);
    r->type = RESULT_SIGNATURES;
    r->doc_id = doc_id;

    fz_document *doc = worker_lookup_doc(doc_id);
    pdf_document *pdoc = doc ? pdf_document_from_fz_document(g_ctx, doc) : NULL;
    if (!pdoc) {

        LOG_WORKER("verify signatures doc=%d: nothing to do (%s)", doc_id,
                   doc ? "not a PDF" : "document no longer open");
        post_result(r);
        return;
    }

    SigTrustStore *store = sig_trust_store_new();
    [[maybe_unused]] int roots = store ? sig_trust_store_add_dir(store, trust_dir) : 0;

    gchar *tsa_dir = trust_dir ? g_build_filename(trust_dir, "tsa", NULL) : NULL;
    SigTrustStore *tsa = sig_trust_store_new();
    [[maybe_unused]] int tsa_roots = (tsa && tsa_dir) ? sig_trust_store_add_dir(tsa, tsa_dir) : 0;
    g_free(tsa_dir);

    [[maybe_unused]] int eu_cas = 0, eu_tsa = 0;
    gint64 t_eu = g_get_monotonic_time();
    if (sig_document_has_signature_fields(g_ctx, pdoc)) {
        eu_cas = eu_trust_list_load_cas(store);
        eu_tsa = eu_trust_list_load_tsa(tsa);
    }
    [[maybe_unused]] gint64 eu_us = g_get_monotonic_time() - t_eu;

    SigInfo *found = g_new0(SigInfo, SIG_MAX_SIGNATURES);
    int n = sig_verify_document_online(g_ctx, pdoc, store, tsa, found, SIG_MAX_SIGNATURES, online);
    sig_trust_store_free(store);
    sig_trust_store_free(tsa);

    if (n > 0) {
        r->signatures = (SigInfo *)g_memdup2(found, sizeof(SigInfo) * (gsize)n);
        r->signature_count = n;
    }
    g_free(found);

    LOG_WORKER("verify signatures doc=%d: %d signature(s), %d trusted root(s), %d TSA root(s), "
               "EU list %d CA + %d TSA loaded in %" G_GINT64_FORMAT "us, online=%d, total %" G_GINT64_FORMAT "ms",
               doc_id, n, roots, tsa_roots, eu_cas, eu_tsa, eu_us, online,
               (g_get_monotonic_time() - t_start) / 1000);
    post_result(r);
}

void worker_do_set_password(int doc_id, const char *path, const char *dest_path, const char *new_password,
                            gboolean in_place) {
    gint64 t_start = g_get_monotonic_time();
    gboolean is_removal = !new_password || !new_password[0];
    Result *r = g_new0(Result, 1);
    r->type = RESULT_PROTECTED;
    r->doc_id = doc_id;
    r->protect_is_removal = is_removal;
    r->protect_in_place = in_place;
    r->protect_dest_path = in_place ? NULL : g_strdup(dest_path);

    fz_document *doc = worker_lookup_doc(doc_id);
    if (!doc) {
        r->error = g_strdup(_("document no longer open"));
        post_result(r);
        return;
    }
    pdf_document *pdoc = pdf_document_from_fz_document(g_ctx, doc);
    if (!pdoc) {
        r->error = g_strdup(_("this format does not support password protection"));
        post_result(r);
        return;
    }

    pdf_write_options opts = pdf_default_write_options;
    worker_fill_encrypt_opts(&opts, new_password);

    if (in_place) {
        if (!path || !path[0]) {
            r->error = g_strdup(_("the document has no file on disk"));
        } else {

            WorkerRewriteOpts wo = { &opts, TRUE, new_password };
            worker_do_safe_rewrite_and_reopen_full(doc_id, path, doc, pdoc, r, FALSE, &wo);
            r->needs_save_as_dialog = FALSE;
            if (r->error) {
                char *inner = r->error;
                r->error = g_strdup_printf(is_removal ? _("the password was not removed: %s")
                                                      : _("the password was not changed: %s"), inner);
                g_free(inner);
            }
        }
    } else {
        fz_try(g_ctx) {

            WorkerPdfSave save = { pdoc, &opts };
            worker_write_replacing(g_ctx, dest_path, worker_write_pdf_save, &save);
        }
        fz_catch(g_ctx) {
            r->error = g_strdup(fz_caught_message(g_ctx));
        }
    }

    [[maybe_unused]] gint64 elapsed_ms = (g_get_monotonic_time() - t_start) / 1000;
    if (r->error) {
        LOG_WORKER("set password doc=%d FAILED (%" G_GINT64_FORMAT "ms): %s", doc_id, elapsed_ms, r->error);
    } else {
        LOG_WORKER("set password doc=%d OK (%s), -> %s, %" G_GINT64_FORMAT "ms",
                   doc_id, is_removal ? "removed" : "set", in_place ? "(open file)" : dest_path, elapsed_ms);
    }
    post_result(r);
}
