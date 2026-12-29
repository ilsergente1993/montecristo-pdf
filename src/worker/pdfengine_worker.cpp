#include "pdfengine_worker.h"
#include "open_probe.h"
#include <glib.h>
#include <glib/gi18n.h>
#include <mupdf/fitz.h>
#include <mupdf/pdf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <glib/gstdio.h>
#include "../core/build_variant.h"
#include "../core/types.h"
#include "../core/job.h"
#include "../core/result.h"
#include "../core/constants.h"
#include "../core/document_format.h"
#include "worker_globals.h"
#include "worker_internal.h"
#include "sig_verify.h"
#include "sig_revisions.h"
#include "repair_stream.h"
#include "../core/app_log.h"
#include "page_load.h"

extern "C" gboolean deliver_result(gpointer user_data);

fz_context *g_ctx;
GHashTable *g_docs;

GAsyncQueue *g_u3d_jobs;

static GHashTable *g_doc_dirs;

static void worker_remember_doc_dir(int doc_id, const char *path) {
    if (!g_doc_dirs) g_doc_dirs = g_hash_table_new_full(g_direct_hash, g_direct_equal, NULL, g_free);
    char *dir = NULL;
    if (path && path[0]) {
        char *d = g_path_get_dirname(path);

        dir = g_canonicalize_filename(d, NULL);
        g_free(d);
    }
    if (dir) g_hash_table_insert(g_doc_dirs, GINT_TO_POINTER(doc_id), dir);
    else g_hash_table_remove(g_doc_dirs, GINT_TO_POINTER(doc_id));
}

static GHashTable *g_doc_passwords;

static void password_wipe_free(gpointer p) {
    char *s = (char *)p;
    if (!s) return;
    memset(s, 0, strlen(s));
    g_free(s);
}

static void worker_remember_password(int doc_id, const char *password) {
    if (!g_doc_passwords)
        g_doc_passwords = g_hash_table_new_full(g_direct_hash, g_direct_equal, NULL, password_wipe_free);
    if (password && password[0]) g_hash_table_insert(g_doc_passwords, GINT_TO_POINTER(doc_id), g_strdup(password));
    else g_hash_table_remove(g_doc_passwords, GINT_TO_POINTER(doc_id));
}

static char *worker_password_copy(int doc_id) {
    const char *p = g_doc_passwords ? (const char *)g_hash_table_lookup(g_doc_passwords, GINT_TO_POINTER(doc_id)) : NULL;
    return p ? g_strdup(p) : NULL;
}

static void worker_reopen_same(int doc_id, const char *path) {
    char *pw = worker_password_copy(doc_id);
    worker_do_open(doc_id, path, pw, TRUE, NULL, FALSE);
    password_wipe_free(pw);
}

char *worker_doc_dir_copy(int doc_id) {
    const char *d = g_doc_dirs ? (const char *)g_hash_table_lookup(g_doc_dirs, GINT_TO_POINTER(doc_id)) : NULL;
    return d ? g_strdup(d) : NULL;
}

void u3d_job_free(U3DJob *j) {
    g_free(j->data);
    g_free(j->base_dir);
    g_free(j);
}

void post_result(Result *r) {
    g_idle_add(deliver_result, r);
}

fz_document *worker_lookup_doc(int doc_id) {
    return (fz_document *)g_hash_table_lookup(g_docs, GINT_TO_POINTER(doc_id));
}

void free_annot3d_fields(Annot3DInfo *a) {
    g_clear_pointer(&a->data, g_bytes_unref);
    g_free(a->stream_format);
    g_free(a->mesh_positions);
    g_free(a->mesh_indices);
    g_free(a->mesh_colors);
    g_free(a->mesh_point_indices);
    g_free(a->mesh_line_indices);
    g_free(a->mesh_line_widths);
    g_free(a->mesh_error);
    g_free(a->mesh_texcoords);
    g_free(a->mesh_texture_rgba);
    g_free(a->mesh_tex_units);
    g_free(a->mesh_tex_unit_ids);
    g_free(a->mesh_texcoords2);
    g_free(a->mesh_anim_tracks);
    g_free(a->mesh_anim_keys);
    g_free(a->mesh_rest_positions);
    g_free(a->mesh_rest_normals);
    g_free(a->mesh_normals);
    g_free(a->mesh_material_ids);
    g_free(a->mesh_materials);
    g_free(a->nodes);
    g_free(a->views);
    g_free(a->pdf_views);
    g_free(a->pdf_view_nodes);
    g_free(a->node_opacity);
}

void free_form_field_info(FormFieldInfo *f) {
    g_free(f->name);
    g_free(f->value);
    g_free(f->on_value);
    g_free(f->tooltip);
    g_free(f->default_value);
    if (f->options) {
        for (int i = 0; i < f->option_count; i++) g_free(f->options[i]);
        g_free(f->options);
    }
    g_free(f->action.name);
    g_free(f->action.target_path);
    g_free(f->action.dest_uri);
    g_free(f->action.uri);
    if (f->action.reset_fields) {
        for (int i = 0; i < f->action.reset_field_count; i++) g_free(f->action.reset_fields[i]);
        g_free(f->action.reset_fields);
    }
}

static void worker_repair_progress(int pct, void *data) {
    Result *progress = g_new0(Result, 1);
    progress->type = RESULT_OPEN_PROGRESS;
    progress->doc_id = GPOINTER_TO_INT(data);
    progress->open_progress_pct = pct;
    progress->open_progress_repair = TRUE;
    post_result(progress);
}

static void worker_open_scan_page(fz_document *doc, int doc_id, int i, Result *r,
                                  gboolean want_3d, gboolean want_forms, gboolean want_text_annots) {
    fz_page *page = page_load(g_ctx, doc, i);
    fz_try(g_ctx) {
        fz_rect bounds = fz_bound_page(g_ctx, page);
        r->page_w_pt[i] = bounds.x1 - bounds.x0;
        r->page_h_pt[i] = bounds.y1 - bounds.y0;
        r->page_links[i] = worker_extract_links(doc, page, &r->page_link_counts[i]);
#ifdef PDFVIEWER_WITH_3D
        if (want_3d)
            r->page_3d_annots[i] = worker_extract_3d_annots(doc, page, doc_id, i, &r->page_3d_annot_counts[i]);
#else
        (void)want_3d; (void)doc_id;
#endif
#ifdef PDFVIEWER_WITH_FORMS
        if (want_forms)
            r->page_form_fields[i] = worker_extract_form_fields(doc, page, i, r->page_count,
                                                                &r->page_form_field_counts[i]);
#else
        (void)want_forms;
#endif
#ifdef PDFVIEWER_WITH_ANNOTATIONS
        if (want_text_annots) {

            r->page_text_annots[i] = worker_extract_text_annots(doc, page, i, &r->page_text_annot_counts[i]);
            r->page_strokes[i] = worker_extract_strokes(doc, page, i, &r->page_stroke_counts[i]);
            r->page_text_markups[i] = worker_extract_text_markups(doc, page, i, &r->page_text_markup_counts[i]);
            worker_drop_paired_links(page, r->page_links[i], &r->page_link_counts[i]);

            worker_collect_flattenable(page, r->flatten_objs);
        }
#else
        (void)want_text_annots;
#endif
    }
    fz_always(g_ctx) {
        fz_drop_page(g_ctx, page);
    }
    fz_catch(g_ctx) {
        fz_rethrow(g_ctx);
    }
}

static void worker_open_scan_page_tolerant(fz_document *doc, int doc_id, int i, Result *r,
                                           gboolean want_3d, gboolean want_forms, gboolean want_text_annots) {
    fz_try(g_ctx) {
        worker_open_scan_page(doc, doc_id, i, r, want_3d, want_forms, want_text_annots);
    }
    fz_catch(g_ctx) {
        LOG_WORKER("OPEN doc=%d: page %d unreadable after repair: %s", doc_id, i, fz_caught_message(g_ctx));
        if (r->page_w_pt[i] <= 0 || r->page_h_pt[i] <= 0) {
            r->page_w_pt[i] = 595;
            r->page_h_pt[i] = 842;
        }
        r->repair_pages_failed++;
    }
}

void worker_do_open(int doc_id, const char *path, const char *password_in, gboolean is_reopen_refresh,
                    const char *dest_uri, gboolean repair) {
    gint64 t_start = g_get_monotonic_time();

    char *remembered_password = (repair && !(password_in && password_in[0])) ? worker_password_copy(doc_id) : NULL;
    const char *volatile password = remembered_password ? remembered_password : password_in;
    LOG_WORKER("OPEN start: doc=%d %s%s%s%s%s%s", doc_id, path, (password && password[0]) ? " (with password)" : "",
               is_reopen_refresh ? " (reopen refresh)" : "", repair ? " (repair)" : "",
               dest_uri ? " dest=" : "", dest_uri ? dest_uri : "");

    worker_remember_doc_dir(doc_id, path);

    Result *r = g_new0(Result, 1);
    r->type = RESULT_OPENED;
    r->doc_id = doc_id;
    r->is_reopen_refresh = is_reopen_refresh;
    r->initial_page = -1;

    fz_document *doc = NULL;
    RepairStreamState *repair_st = NULL;
    fz_var(doc);
    fz_try(g_ctx) {
        if (repair) {

            fz_stream *stm = repair_stream_open(g_ctx, path, worker_repair_progress, GINT_TO_POINTER(doc_id),
                                                &repair_st);
            fz_try(g_ctx) {
                doc = (fz_document *)pdf_open_document_with_stream(g_ctx, stm);
            }
            fz_always(g_ctx) {
                fz_drop_stream(g_ctx, stm);
            }
            fz_catch(g_ctx) {
                fz_rethrow(g_ctx);
            }
        } else {
            doc = fz_open_document(g_ctx, path);
        }

        if (fz_needs_password(g_ctx, doc)) {
            int authenticated = (password && password[0]) ? fz_authenticate_password(g_ctx, doc, password) : 0;
            if (!authenticated) {
                r->needs_password = TRUE;
                r->password_wrong = (password && password[0]) ? TRUE : FALSE;
                fz_drop_document(g_ctx, doc);
                doc = NULL;
            }
        }

        if (doc && repair) {

            pdf_document *pdoc_repair = pdf_document_from_fz_document(g_ctx, doc);
            repair_stream_start(repair_st);

#ifdef PDFVIEWER_HAVE_PDF_WAS_REPAIRED
            if (!pdf_was_repaired(g_ctx, pdoc_repair))
#endif
                pdf_repair_xref(g_ctx, pdoc_repair);
            if (fz_needs_password(g_ctx, doc) && password && password[0])
                fz_authenticate_password(g_ctx, doc, password);
            r->repaired_by_user = TRUE;
            LOG_WORKER("OPEN doc=%d: structure repaired in memory", doc_id);
        }

        if (doc) {

            char format_buf[64];
            volatile int format_found = -1;
            fz_try(g_ctx) {
                format_found = fz_lookup_metadata(g_ctx, doc, FZ_META_FORMAT, format_buf, sizeof(format_buf));
            }
            fz_catch(g_ctx) { format_found = -1; }
            r->format = doc_format_from_path_and_name(path, format_found > 0 ? format_buf : NULL);

            char encryption_buf[64];
            volatile int encryption_found = -1;
            fz_try(g_ctx) {
                encryption_found = fz_lookup_metadata(g_ctx, doc, FZ_META_ENCRYPTION,
                                                        encryption_buf, sizeof(encryption_buf));
            }
            fz_catch(g_ctx) { encryption_found = -1; }
            r->is_encrypted = encryption_found > 0 && g_strcmp0(encryption_buf, "None") != 0;

            pdf_document *pdoc_sig = pdf_document_from_fz_document(g_ctx, doc);
            r->signed_count = pdoc_sig ? sig_count_signed_fields(g_ctx, pdoc_sig) : 0;

            volatile gboolean want_3d = format_supports(r->format, FEATURE_3D_ANNOTS);
            volatile gboolean want_forms = format_supports(r->format, FEATURE_FORMS);
            volatile gboolean want_text_annots = format_supports(r->format, FEATURE_ANNOTATE);

#ifdef PDFVIEWER_WITH_FORMS
            if (want_forms) {
                pdf_document *pdoc_js = pdf_document_from_fz_document(g_ctx, doc);
                if (pdoc_js) {
                    fz_try(g_ctx) {
                        pdf_enable_js(g_ctx, pdoc_js);
                        pdf_set_doc_event_callback(g_ctx, pdoc_js, on_pdf_doc_event, NULL, NULL);
                    }
                    fz_catch(g_ctx) {
                        LOG_WORKER("OPEN doc=%d: pdf_enable_js failed: %s", doc_id, fz_caught_message(g_ctx));
                    }
                }
            }
#endif

            r->page_count = fz_count_pages(g_ctx, doc);

            if (r->page_count <= 0 && pdf_document_from_fz_document(g_ctx, doc))
                fz_throw(g_ctx, FZ_ERROR_FORMAT, "%s",
                         repair ? _("no page could be recovered, even after repairing the document structure")
                                : _("the document has no readable pages: its structure is damaged"));
            r->page_w_pt = g_new0(double, r->page_count);
            r->page_h_pt = g_new0(double, r->page_count);
            r->page_links = g_new0(LinkInfo *, r->page_count);
            r->page_link_counts = g_new0(int, r->page_count);
            r->page_3d_annots = g_new0(Annot3DInfo *, r->page_count);
            r->page_3d_annot_counts = g_new0(int, r->page_count);
            r->page_form_fields = g_new0(FormFieldInfo *, r->page_count);
            r->page_form_field_counts = g_new0(int, r->page_count);
            r->page_text_annots = g_new0(TextAnnot *, r->page_count);
            r->page_text_annot_counts = g_new0(int, r->page_count);
            r->page_strokes = g_new0(Stroke *, r->page_count);
            r->page_stroke_counts = g_new0(int, r->page_count);
            r->page_text_markups = g_new0(TextMarkup *, r->page_count);
            r->page_text_markup_counts = g_new0(int, r->page_count);
            r->flatten_objs = g_array_new(FALSE, FALSE, sizeof(int));

            int last_reported_pct = -1;
            for (int i = 0; i < r->page_count; i++) {
                if (repair)
                    worker_open_scan_page_tolerant(doc, doc_id, i, r, want_3d, want_forms, want_text_annots);
                else
                    worker_open_scan_page(doc, doc_id, i, r, want_3d, want_forms, want_text_annots);

                int pct = (i + 1) * 100 / r->page_count;
                if (pct != last_reported_pct) {
                    last_reported_pct = pct;
                    Result *progress = g_new0(Result, 1);
                    progress->type = RESULT_OPEN_PROGRESS;
                    progress->doc_id = doc_id;
                    progress->open_progress_pct = pct;
                    post_result(progress);
                }
            }
#ifdef PDFVIEWER_WITH_3D
            if (want_3d) worker_3d_extract_end();
#endif
            r->toc = worker_extract_toc(doc, &r->toc_count);

            worker_resolve_dest_into(doc, dest_uri, r->page_count, r);

#ifdef PDFVIEWER_HAVE_PDF_WAS_REPAIRED

            if (!repair) {
                pdf_document *pdoc_rep = pdf_document_from_fz_document(g_ctx, doc);
                r->repaired_on_open = pdoc_rep && pdf_was_repaired(g_ctx, pdoc_rep);
            }
#endif

            if (worker_docs_insert(g_docs, g_ctx, doc_id, doc))
                LOG_WORKER("OPEN doc=%d: id already in use, previous document released", doc_id);

            worker_remember_password(doc_id, password);
        }
    }
    fz_catch(g_ctx) {
        r->error = g_strdup(fz_caught_message(g_ctx));

        r->open_repairable = !repair && open_probe_file_looks_like_pdf(path);

        if (password && password[0]) worker_remember_password(doc_id, password);
#ifdef PDFVIEWER_WITH_3D
        worker_3d_extract_end();
#endif
        if (doc) fz_drop_document(g_ctx, doc);
        free_toc_entries(r->toc, r->toc_count); r->toc = NULL; r->toc_count = 0;
        g_free(r->page_w_pt); r->page_w_pt = NULL;
        g_free(r->page_h_pt); r->page_h_pt = NULL;
        if (r->page_links) {
            for (int i = 0; i < r->page_count; i++) {
                if (r->page_links[i]) {
                    for (int k = 0; k < r->page_link_counts[i]; k++) free_link_info_fields(&r->page_links[i][k]);
                    g_free(r->page_links[i]);
                }
            }
            g_free(r->page_links); r->page_links = NULL;
        }
        g_free(r->page_link_counts); r->page_link_counts = NULL;
        if (r->page_3d_annots) {
            for (int i = 0; i < r->page_count; i++) {
                if (r->page_3d_annots[i]) {
                    for (int k = 0; k < r->page_3d_annot_counts[i]; k++) free_annot3d_fields(&r->page_3d_annots[i][k]);
                    g_free(r->page_3d_annots[i]);
                }
            }
            g_free(r->page_3d_annots); r->page_3d_annots = NULL;
        }
        g_free(r->page_3d_annot_counts); r->page_3d_annot_counts = NULL;
        if (r->page_form_fields) {
            for (int i = 0; i < r->page_count; i++) {
                if (r->page_form_fields[i]) {
                    for (int k = 0; k < r->page_form_field_counts[i]; k++) free_form_field_info(&r->page_form_fields[i][k]);
                    g_free(r->page_form_fields[i]);
                }
            }
            g_free(r->page_form_fields); r->page_form_fields = NULL;
        }
        g_free(r->page_form_field_counts); r->page_form_field_counts = NULL;
        result_free_text_annots(r);
        result_free_strokes(r);
        result_free_text_markups(r);
    }

    r->title = g_path_get_basename(path);

    [[maybe_unused]] double ms = (g_get_monotonic_time() - t_start) / 1000.0;
    if (r->error)
        LOG_WORKER("OPEN failed after %.1fms: %s", ms, r->error);
    else if (r->needs_password)
        LOG_WORKER("OPEN needs password after %.1fms: doc=%d wrong_password=%d", ms, doc_id, r->password_wrong);
    else
        LOG_WORKER("OPEN done in %.1fms: doc=%d, %d pages, format=%s%s%s", ms, doc_id, r->page_count,
                   doc_format_name(r->format), r->repaired_on_open ? ", repaired on open" : "",
                   r->repaired_by_user ? ", repaired by the user" : "");

    password_wipe_free(remembered_password);
    post_result(r);
}

void worker_do_safe_rewrite_and_reopen_full(int doc_id, const char *path, fz_document *doc, pdf_document *pdoc,
                                            Result *r, gboolean tmp_ready, const WorkerRewriteOpts *wo) {
    char *real_path = worker_real_path(path);
    char *tmp_path = worker_temp_path_for(path);
    char *bak_path = g_strdup_printf("%s.pdfviewer-bak", real_path);

    if (!tmp_ready) {
    fz_try(g_ctx) {
        pdf_write_options opts = (wo && wo->write_opts) ? *wo->write_opts : pdf_default_write_options;
        opts.do_incremental = 0;
        WorkerPdfSave save = { pdoc, &opts };

        worker_write_or_unlink(g_ctx, tmp_path, worker_write_pdf_save, &save);
    }
    fz_catch(g_ctx) {
        LOG_WORKER("safe rewrite: doc=%d, unable to write temp file %s: %s",
                   doc_id, tmp_path, fz_caught_message(g_ctx));
        r->error = g_strdup(_("unable to write a copy in the same folder as the original file (permissions?)"));
        r->needs_save_as_dialog = TRUE;
        g_free(real_path);
        g_free(tmp_path);
        g_free(bak_path);
        return;
    }
    }

    g_hash_table_remove(g_docs, GINT_TO_POINTER(doc_id));

    worker_copy_file_mode(path, tmp_path);

    fz_drop_document(g_ctx, doc);

    WorkerSwapResult swap = worker_swap_in_tmp(real_path, tmp_path, bak_path);
    g_free(real_path);
    g_free(tmp_path);
    g_free(bak_path);
    if (swap != WORKER_SWAP_OK) {
        LOG_WORKER("safe rewrite: doc=%d, %s - original left in place", doc_id,
                   swap == WORKER_SWAP_BACKUP_FAILED ? "unable to move original to backup"
                                                     : "unable to put the new file in place of the original");
        r->error = g_strdup(_("unable to replace the original file (folder permissions?)"));
        r->needs_save_as_dialog = TRUE;
        worker_reopen_same(doc_id, path);
        return;
    }

    if (wo && wo->change_password) worker_remember_password(doc_id, wo->new_password);

    LOG_WORKER("safe rewrite: doc=%d, file replaced successfully, reopening", doc_id);
    worker_reopen_same(doc_id, path);

}

void worker_do_safe_rewrite_and_reopen_ex(int doc_id, const char *path, fz_document *doc, pdf_document *pdoc,
                                          Result *r, gboolean tmp_ready) {
    worker_do_safe_rewrite_and_reopen_full(doc_id, path, doc, pdoc, r, tmp_ready, NULL);
}

void worker_do_safe_rewrite_and_reopen(int doc_id, const char *path, fz_document *doc, pdf_document *pdoc, Result *r) {
    worker_do_safe_rewrite_and_reopen_ex(doc_id, path, doc, pdoc, r, FALSE);
}

void worker_reopen_after_save(int doc_id, const char *path, fz_document *doc) {
    g_hash_table_remove(g_docs, GINT_TO_POINTER(doc_id));
    fz_drop_document(g_ctx, doc);
    LOG_WORKER("save annotations: doc=%d, reopening to resync in-memory annotations with the file", doc_id);
    worker_reopen_same(doc_id, path);
}

void worker_do_close(int doc_id) {
    fz_document *doc = worker_lookup_doc(doc_id);
    if (!doc) return;
    g_hash_table_remove(g_docs, GINT_TO_POINTER(doc_id));
    if (g_doc_dirs) g_hash_table_remove(g_doc_dirs, GINT_TO_POINTER(doc_id));
    if (g_doc_passwords) g_hash_table_remove(g_doc_passwords, GINT_TO_POINTER(doc_id));
    fz_drop_document(g_ctx, doc);
    LOG_WORKER("CLOSE doc=%d", doc_id);
}

static gpointer worker_thread_func(gpointer user_data) {
    GAsyncQueue *jobs = (GAsyncQueue *)user_data;
    LOG_WORKER("thread started");
    g_ctx = fz_new_context(NULL, NULL, FZ_STORE_DEFAULT);
    fz_register_document_handlers(g_ctx);
    g_docs = g_hash_table_new(g_direct_hash, g_direct_equal);
    for (;;) {
        Job *job = (Job *)g_async_queue_pop(jobs);
        if (!job) continue;
        if (job->type == JOB_QUIT) {
            LOG_WORKER("QUIT job received, exiting");
            job_free(job);
            break;
        } else if (job->type == JOB_OPEN) {
            worker_do_open(job->doc_id, job->path, job->password, FALSE, job->open_dest_uri, job->repair);
        } else if (job->type == JOB_RESOLVE_DEST) {
            worker_do_resolve_dest(job->doc_id, job->open_dest_uri);
        } else if (job->type == JOB_RENDER) {
            worker_do_render(job->doc_id, job->page_no, job->zoom, job->rotation, job->generation,
                             job->hidden_annots, job->hidden_annot_count);
        } else if (job->type == JOB_SEARCH) {
            worker_do_search(job->doc_id, job->needle, job->search_generation, job->search_case_sensitive, job->search_use_regex, job->search_whole_word,
                             job->search_ignore_accents);
        } else if (job->type == JOB_SELECT) {
            worker_do_select(job);
        } else if (job->type == JOB_TEXT_RECTS) {
            worker_do_text_rects(job->doc_id, job->page_no);
        } else if (job->type == JOB_COPY) {
            worker_do_copy(job);
        } else if (job->type == JOB_IMAGE_RECTS) {
            worker_do_image_rects(job->doc_id, job->page_no);
        } else if (job->type == JOB_EXTRACT_IMAGE) {
            worker_do_extract_image(job->doc_id, job->page_no, job->image_index, job->image_to_clipboard);
        } else if (job->type == JOB_EXTRACT_EXIF) {
            worker_do_extract_exif(job->doc_id, job->page_no, job->image_index);
        } else if (job->type == JOB_METADATA) {
            worker_do_metadata(job->doc_id);
        } else if (job->type == JOB_SAVE_ANNOTATIONS || job->type == JOB_FLATTEN_ANNOTATIONS) {

            worker_do_save_annotations(job->doc_id, job->path, job->annot_strokes, job->annot_stroke_count,
                                      job->annot_text_markups, job->annot_text_markup_count,
                                      job->annot_text_annots, job->annot_text_annot_count,
                                      job->field_edits, job->field_edit_count,
                                      job->watermark, job->watermark_current_page,
                                      job->deleted_annots, job->deleted_annot_count, job->save_as,
                                      job->type == JOB_FLATTEN_ANNOTATIONS, job->safe_rewrite_enabled,
                                      job->force_rewrite,
#ifdef PDFVIEWER_WITH_ORGANIZE
                                      job->page_plan, job->page_plan_count);
#else
                                      NULL, 0);
#endif
#ifdef PDFVIEWER_WITH_FORMS
        } else if (job->type == JOB_FORM_JS_EVENT) {
            worker_do_form_js_event(job->doc_id, job->js_target_page_no, job->js_target_field_index,
                                     job->field_edits, job->field_edit_count);
#endif
        } else if (job->type == JOB_OPTIMIZE) {
            worker_do_optimize(job->doc_id, job->path, &job->optimize, job->optimize_dest_path);
        } else if (job->type == JOB_SET_PASSWORD) {
            worker_do_set_password(job->doc_id, job->path, job->protect_dest_path, job->new_password,
                                   job->protect_in_place);
        } else if (job->type == JOB_VERIFY_SIGNATURES) {
#ifdef PDFVIEWER_WITH_NETWORK
            worker_do_verify_signatures(job->doc_id, job->trust_dir, job->sig_online);
#else
            worker_do_verify_signatures(job->doc_id, job->trust_dir, 0);
#endif
        } else if (job->type == JOB_EXTRACT_SOURCE) {
            worker_do_extract_source(job->doc_id);
        } else if (job->type == JOB_SAVE_SOURCE) {
            worker_do_save_source(job->doc_id, job->path, job->source_edits, job->source_edit_count,
                                   job->safe_rewrite_enabled);
        } else if (job->type == JOB_CLOSE) {
            worker_do_close(job->doc_id);
        } else if (job->type == JOB_RELOAD) {

            fz_document *old = worker_lookup_doc(job->doc_id);
            if (old) {
                g_hash_table_remove(g_docs, GINT_TO_POINTER(job->doc_id));
                fz_drop_document(g_ctx, old);
            }
            LOG_WORKER("RELOAD doc=%d %s", job->doc_id, job->path);
            worker_reopen_same(job->doc_id, job->path);
#ifdef PDFVIEWER_WITH_ORGANIZE

        } else if (job->type == JOB_PAGES_COPY) {
            worker_do_pages_copy(job->doc_id, job->page_plan, job->page_plan_count);
        } else if (job->type == JOB_OPEN_SOURCE) {
            worker_do_open_source(job->doc_id, job->path, job->password);
        } else if (job->type == JOB_BLANK_SOURCE) {
            worker_do_blank_source(job->doc_id, job->blank_w_pt, job->blank_h_pt);
        } else if (job->type == JOB_RELEASE_SOURCE) {
            worker_do_close(job->doc_id);
        } else if (job->type == JOB_EXPORT_PAGES_PDF) {
            worker_do_export_pages_pdf(job->doc_id, job->path, job->page_plan, job->page_plan_count);
        } else if (job->type == JOB_EXPORT_PAGES_IMAGES) {
            worker_do_export_pages_images(job->doc_id, job->path, job->page_plan, job->page_plan_count,
                                          job->export_prefix, job->export_format, job->export_quality,
                                          job->export_dpi);
#endif
#ifdef PDFVIEWER_WITH_ORGANIZE

        } else if (job->type == JOB_THUMB) {
            worker_do_thumb(job->doc_id, job->thumb_src_doc_id, job->page_no, job->rotation, job->thumb_px,
                            job->generation, job->thumb_box);
#endif
        }
        job_free(job);
    }

    GHashTableIter it;
    gpointer key, value;
    g_hash_table_iter_init(&it, g_docs);
    while (g_hash_table_iter_next(&it, &key, &value)) {
        fz_drop_document(g_ctx, (fz_document *)value);
    }
    g_hash_table_destroy(g_docs);
    fz_drop_context(g_ctx);
    LOG_WORKER("thread exiting");
    return NULL;
}

static const char *sig_revisions_gettext(const char *msgid) { return _(msgid); }

GThread *pdfengine_worker_start(GAsyncQueue *jobs) {

    sig_revisions_translate = sig_revisions_gettext;
    return g_thread_new("doc-worker", worker_thread_func, jobs);
}

void worker_main_init(GAsyncQueue *jobs) {
    GThread *thr = pdfengine_worker_start(jobs);
    g_thread_unref(thr);
}

void worker_cleanup(void) {

}
