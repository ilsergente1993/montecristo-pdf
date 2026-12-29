#ifndef WORKER_INTERNAL_H
#define WORKER_INTERNAL_H

#include <glib.h>
#include <glib/gstdio.h>
#include <errno.h>
#ifndef _WIN32
#include <unistd.h>
#endif
#include <mupdf/fitz.h>
#include <mupdf/pdf.h>

#include "../core/types.h"
#include "../core/job.h"
#include "../core/result.h"
#include "../model/page_plan.h"

void post_result(Result *r);
fz_document *worker_lookup_doc(int doc_id);
char *worker_doc_dir_copy(int doc_id);
void worker_do_open(int doc_id, const char *path, const char *password, gboolean is_reopen_refresh,
                    const char *dest_uri, gboolean repair);
void worker_do_close(int doc_id);
void worker_do_safe_rewrite_and_reopen_ex(int doc_id, const char *path, fz_document *doc, pdf_document *pdoc,
                                          Result *r, gboolean tmp_ready);

typedef struct {
    const pdf_write_options *write_opts;
    gboolean change_password;
    const char *new_password;
} WorkerRewriteOpts;
void worker_do_safe_rewrite_and_reopen_full(int doc_id, const char *path, fz_document *doc, pdf_document *pdoc,
                                            Result *r, gboolean tmp_ready, const WorkerRewriteOpts *wo);
void worker_do_safe_rewrite_and_reopen(int doc_id, const char *path, fz_document *doc, pdf_document *pdoc, Result *r);
void worker_reopen_after_save(int doc_id, const char *path, fz_document *doc);

static inline gboolean worker_docs_insert(GHashTable *docs, fz_context *ctx, int doc_id, fz_document *doc) {
    fz_document *old = (fz_document *)g_hash_table_lookup(docs, GINT_TO_POINTER(doc_id));
    g_hash_table_insert(docs, GINT_TO_POINTER(doc_id), doc);
    if (!old || old == doc) return FALSE;
    fz_drop_document(ctx, old);
    return TRUE;
}

#include "safe_write.h"

static inline void worker_fill_encrypt_opts(pdf_write_options *opts, const char *password) {
    opts->do_incremental = 0;
    if (!password || !password[0]) {
        opts->do_encrypt = PDF_ENCRYPT_NONE;
        return;
    }
    opts->do_encrypt = PDF_ENCRYPT_AES_256;
    opts->permissions = ~0;
    g_strlcpy(opts->opwd_utf8, password, sizeof(opts->opwd_utf8));
    g_strlcpy(opts->upwd_utf8, password, sizeof(opts->upwd_utf8));
}

typedef enum {
    WORKER_SWAP_OK = 0,
    WORKER_SWAP_BACKUP_FAILED,
    WORKER_SWAP_PUT_FAILED,
} WorkerSwapResult;

static inline WorkerSwapResult worker_swap_in_tmp(const char *path, const char *tmp_path, const char *bak_path) {
    if (g_rename(path, bak_path) != 0) {
        g_unlink(tmp_path);
        return WORKER_SWAP_BACKUP_FAILED;
    }
    if (g_rename(tmp_path, path) != 0) {
        g_rename(bak_path, path);
        g_unlink(tmp_path);
        return WORKER_SWAP_PUT_FAILED;
    }
    g_unlink(bak_path);
    return WORKER_SWAP_OK;
}

typedef struct {
    pdf_document *pdoc;
    pdf_write_options *opts;
} WorkerPdfSave;

static inline void worker_write_pdf_save(fz_context *ctx, const char *path, void *data) {
    WorkerPdfSave *s = (WorkerPdfSave *)data;
    pdf_save_document(ctx, s->pdoc, path, s->opts);
}

static inline gboolean worker_incremental_save_is_safe(pdf_document *pdoc) {
    return pdoc && pdoc->file_size > 0 && pdoc->startxref < pdoc->file_size;
}

static inline void worker_save_incremental_in_place(fz_context *ctx, pdf_document *pdoc, const char *path) {
    if (!worker_incremental_save_is_safe(pdoc))
        fz_throw(ctx, FZ_ERROR_ARGUMENT,
                 "incremental save refused: the document was already saved in place and not reopened");
    pdf_write_options opts = pdf_default_write_options;
    opts.do_incremental = 1;

    const gboolean same_file = worker_file_size(path) == (gint64)pdoc->file_size;
    const gint64 original_size = (gint64)pdoc->file_size;
    fz_try(ctx) {
        pdf_save_document(ctx, pdoc, path, &opts);
    }
    fz_catch(ctx) {
        if (same_file) worker_truncate_back(path, original_size);
        fz_rethrow(ctx);
    }
}

static inline void worker_save_copy(fz_context *ctx, pdf_document *pdoc, const char *path,
                                    pdf_write_options *opts) {
    const int sections = pdoc->num_incremental_sections;
    fz_try(ctx) {
        pdf_save_document(ctx, pdoc, path, opts);
    }
    fz_always(ctx) {
        pdoc->num_incremental_sections = sections;
    }
    fz_catch(ctx) {
        fz_rethrow(ctx);
    }
}

char *worker_filespec_path(pdf_obj *fs);
LinkActionKind link_action_kind_from_name(const char *s);
LinkInfo *worker_extract_links(fz_document *doc, fz_page *page, int *out_count);
TocEntry **worker_extract_toc(fz_document *doc, int *out_count);
void worker_resolve_dest_into(fz_document *doc, const char *dest_uri, int page_count, Result *r);
void worker_do_resolve_dest(int doc_id, const char *dest_uri);

#ifdef PDFVIEWER_WITH_3D
Annot3DInfo *worker_extract_3d_annots(fz_document *doc, fz_page *page, int doc_id, int page_no, int *out_count);

void worker_3d_extract_end(void);
#endif

#ifdef PDFVIEWER_WITH_ANNOTATIONS
TextAnnot *worker_extract_text_annots(fz_document *doc, fz_page *page, int page_no, int *out_count);
Stroke *worker_extract_strokes(fz_document *doc, fz_page *page, int page_no, int *out_count);
TextMarkup *worker_extract_text_markups(fz_document *doc, fz_page *page, int page_no, int *out_count);

void worker_drop_paired_links(fz_page *page, LinkInfo *links, int *count);

void worker_collect_flattenable(fz_page *page, GArray *objs);
#endif
void worker_do_save_annotations(int doc_id, const char *path, Stroke *strokes, int stroke_count,
                                TextMarkup *text_markups, int text_markup_count,
                                TextAnnot *text_annots, int text_annot_count,
                                FormFieldEdit *field_edits, int field_edit_count,
                                WatermarkConfig *watermark, int watermark_current_page,
                                const int *deleted_annots, int deleted_annot_count, gboolean save_as,
                                gboolean flatten_after, gboolean safe_rewrite_enabled, gboolean force_rewrite,
                                const PagePlanEntry *page_plan, int page_plan_count);

#ifdef PDFVIEWER_WITH_FORMS
FormFieldInfo *worker_extract_form_fields(fz_document *doc, fz_page *page, int page_no,
                                          int page_count, int *out_count);
void on_pdf_doc_event(fz_context *ctx, pdf_document *doc, pdf_doc_event *evt, void *data);
void worker_do_form_js_event(int doc_id, int js_target_page_no, int js_target_field_index,
                             FormFieldEdit *field_edits, int field_edit_count);
#endif

void worker_run_page_limited(fz_page *page, fz_device *dev);
fz_stext_page *worker_stext_limited(fz_page *page, int stext_flags);
void worker_do_render(int doc_id, int page_no, float zoom, int rotation, guint generation,
                      const int *hidden_annots, int hidden_annot_count);
#ifdef PDFVIEWER_WITH_ORGANIZE
void worker_do_thumb(int req_doc_id, int src_doc_id, int page_no, int rot, int thumb_px, guint generation,
                     const float box[4]);
#endif

void worker_do_search(int doc_id, const char *needle, guint search_gen,
                      gboolean case_sensitive, gboolean use_regex, gboolean whole_word,
                      gboolean ignore_accents);

void worker_do_select(const struct Job *job);
void worker_do_text_rects(int doc_id, int page_no);
void worker_do_copy(const struct Job *job);

void worker_do_image_rects(int doc_id, int page_no);
void worker_do_extract_image(int doc_id, int page_no, int image_index, gboolean to_clipboard);
void worker_do_extract_exif(int doc_id, int page_no, int image_index);
void worker_do_metadata(int doc_id);

void worker_do_extract_source(int doc_id);
void worker_do_save_source(int doc_id, const char *path, SourceObjEdit *edits, int edit_count,
                           gboolean safe_rewrite_enabled);

void worker_do_optimize(int doc_id, const char *path, const OptimizeOptions *o, const char *dest_in);
void worker_do_verify_signatures(int doc_id, const char *trust_dir, int online);

void worker_do_set_password(int doc_id, const char *path, const char *dest_path, const char *new_password,
                            gboolean in_place);
#ifdef PDFVIEWER_WITH_ORGANIZE
void worker_save_with_page_plan(int doc_id, const char *path, fz_document *doc, pdf_document *pdoc,
                                Result *r, const PagePlanEntry *plan, int n, gboolean save_as);
void worker_do_pages_copy(int doc_id, const PagePlanEntry *plan, int n);
void worker_do_open_source(int doc_id, const char *path, const char *password);
void worker_do_blank_source(int doc_id, double w_pt, double h_pt);
void worker_do_export_pages_pdf(int doc_id, const char *path, const PagePlanEntry *plan, int n);
void worker_do_export_pages_images(int doc_id, const char *dir, const PagePlanEntry *plan, int n,
                                   const char *prefix, int format, int quality, int dpi);
#endif

#endif
