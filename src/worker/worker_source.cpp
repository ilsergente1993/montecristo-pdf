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
#include "worker_caps.h"
#include "page_load.h"

static gboolean source_stream_looks_like_text(const unsigned char *data, size_t len) {
    if (!data || len == 0 || len > 2 * 1024 * 1024) return FALSE;
    size_t printable = 0;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = data[i];
        if (c == 0) return FALSE;
        if (c == '\t' || c == '\n' || c == '\r' || (c >= 0x20 && c < 0x7f)) printable++;
    }
    return printable * 100 >= len * 95;
}

#define SOURCE_NOTE_PREFIX "% [pdfviewer] "

#define SOURCE_MAX_STREAM_BYTES ((size_t)2 * 1024 * 1024)

static fz_buffer *source_load_stream_capped(pdf_document *pdoc, int num, gboolean *over) {
    fz_stream *stm = NULL;
    fz_buffer *buf = NULL;
    fz_var(stm);
    fz_var(buf);
    *over = FALSE;
    fz_try(g_ctx) {
        stm = pdf_open_stream_number(g_ctx, pdoc, num);
        buf = fz_new_buffer(g_ctx, 4096);
        unsigned char chunk[16384];
        for (;;) {
            size_t got = fz_read(g_ctx, stm, chunk, sizeof chunk);
            if (got == 0) break;
            fz_append_data(g_ctx, buf, chunk, got);
            if (fz_buffer_storage(g_ctx, buf, NULL) > SOURCE_MAX_STREAM_BYTES) { *over = TRUE; break; }
        }
    }
    fz_always(g_ctx) {
        fz_drop_stream(g_ctx, stm);
    }
    fz_catch(g_ctx) {
        fz_drop_buffer(g_ctx, buf);
        buf = NULL;
    }
    return buf;
}

void worker_do_extract_source(int doc_id) {
    gint64 t_start = g_get_monotonic_time();
    Result *r = g_new0(Result, 1);
    r->type = RESULT_SOURCE_TEXT;
    r->doc_id = doc_id;

    fz_document *doc = worker_lookup_doc(doc_id);
    if (!doc) { r->error = g_strdup(_("document no longer open")); post_result(r); return; }
    pdf_document *pdoc = pdf_document_from_fz_document(g_ctx, doc);
    if (!pdoc) { r->error = g_strdup(_("this format has no PDF source to show")); post_result(r); return; }

    GString *text = g_string_new(NULL);

    typedef struct { int obj_num; size_t start_byte, dict_end_byte, end_byte; gboolean is_stream, is_unprintable; } RawRange;
    GArray *raw = g_array_new(FALSE, FALSE, sizeof(RawRange));

    gboolean text_capped = FALSE;
    fz_try(g_ctx) {
        int xref_len = pdf_xref_len(g_ctx, pdoc);
        LOG_WORKER("extract source doc=%d: xref_len=%d", doc_id, xref_len);

        volatile int last_progress_pct = -1;
        for (volatile int num = 1; num < xref_len; num++) {
            if (xref_len > 500 && (num % 500) == 0) {
                int pct = (int)((gint64)num * 100 / xref_len);
                if (pct != last_progress_pct) {
                    last_progress_pct = pct;
                    Result *pr = g_new0(Result, 1);
                    pr->type = RESULT_SOURCE_PROGRESS;
                    pr->doc_id = doc_id;
                    pr->source_progress_pct = pct;
                    post_result(pr);
                }
            }

            if (source_total_text_exceeded(text->len)) { text_capped = TRUE; break; }
            pdf_obj *volatile obj = NULL;
            gboolean load_failed = FALSE;
            fz_try(g_ctx) {
                obj = pdf_load_object(g_ctx, pdoc, num);
            }
            fz_catch(g_ctx) {
                load_failed = TRUE;
            }
            if (load_failed || !obj || pdf_is_null(g_ctx, obj)) {
                if (obj) pdf_drop_obj(g_ctx, obj);
                continue;
            }

            RawRange rr = {};
            rr.obj_num = num;
            rr.start_byte = text->len;
            rr.is_stream = pdf_obj_num_is_stream(g_ctx, pdoc, num);

            g_string_append_printf(text, "%d 0 obj\n", num);

            gboolean sprint_failed = FALSE;
            char *volatile dict_buf = NULL;
            size_t actual = 0;
            fz_var(dict_buf);
            fz_try(g_ctx) {
                size_t needed = 0;
                pdf_sprint_obj(g_ctx, NULL, 0, &needed, obj, 0  , 1  );
                dict_buf = (char *)g_try_malloc(needed + 1);
                if (!dict_buf) fz_throw(g_ctx, FZ_ERROR_SYSTEM, "out of memory");
                pdf_sprint_obj(g_ctx, dict_buf, needed + 1, &actual, obj, 0, 1);
            }
            fz_catch(g_ctx) {
                sprint_failed = TRUE;
            }
            if (sprint_failed) {
                g_free(dict_buf);

                rr.is_unprintable = TRUE;
                g_string_append(text, SOURCE_NOTE_PREFIX);
                g_string_append_printf(text, _("unable to show object %d (%s) - read-only, excluded from saving\n"),
                                        num, fz_caught_message(g_ctx));
            } else {

                char *safe_dict = g_utf8_make_valid(dict_buf, (gssize)actual);
                g_free(dict_buf);
                g_string_append(text, safe_dict);
                size_t safe_len = strlen(safe_dict);
                if (safe_len == 0 || safe_dict[safe_len - 1] != '\n') g_string_append_c(text, '\n');
                g_free(safe_dict);
            }
            rr.dict_end_byte = text->len;

            if (rr.is_stream) {
                gboolean over = FALSE;
                fz_buffer *content = source_load_stream_capped(pdoc, num, &over);
                unsigned char *data = NULL;
                size_t len = content ? fz_buffer_storage(g_ctx, content, &data) : 0;
                if (content && !over && source_stream_looks_like_text(data, len)) {

                    char *safe_text = g_utf8_make_valid((const char *)data, (gssize)len);
                    g_string_append(text, "stream\n");
                    g_string_append(text, safe_text);
                    size_t safe_len = strlen(safe_text);
                    if (safe_len == 0 || safe_text[safe_len - 1] != '\n') g_string_append_c(text, '\n');
                    g_string_append(text, "endstream\n");
                    g_free(safe_text);
                } else {

                    g_string_append(text, "stream\n" SOURCE_NOTE_PREFIX);
                    if (over)
                        g_string_append_printf(text, _("content over %zu MB not shown - read-only\n"),
                                                SOURCE_MAX_STREAM_BYTES / (1024 * 1024));
                    else
                        g_string_append_printf(text, _("binary or non-text content not shown (%zu bytes) - read-only\n"),
                                                content ? len : (size_t)0);
                    g_string_append(text, "endstream\n");
                }
                if (content) fz_drop_buffer(g_ctx, content);
            }
            g_string_append(text, "endobj\n\n");
            rr.end_byte = text->len;

            g_array_append_val(raw, rr);
            pdf_drop_obj(g_ctx, obj);
        }
    }
    fz_catch(g_ctx) {
        r->error = g_strdup(fz_caught_message(g_ctx));
    }

    if (!r->error && text_capped) {
        g_string_append(text, SOURCE_NOTE_PREFIX);
        g_string_append_printf(text, _("dump truncated: text over %zu MB, remaining objects not shown - read-only\n"),
                                SOURCE_MAX_TOTAL_TEXT / (1024 * 1024));
    }
    if (!r->error) {

        size_t n = text->len;
        int *line_at_byte = g_try_new(int, n + 1);
        if (!line_at_byte) {
            r->error = g_strdup(_("not enough memory to show the PDF source"));
            post_result(r);
            g_string_free(text, TRUE);
            g_array_free(raw, TRUE);
            return;
        }
        int line_no = 0;
        for (size_t i = 0; i < n; i++) {
            line_at_byte[i] = line_no;
            if (text->str[i] == '\n') line_no++;
        }
        line_at_byte[n] = line_no;

        GArray *ranges = g_array_new(FALSE, FALSE, sizeof(SourceObjRange));
        GHashTable *obj_to_range_idx = g_hash_table_new(g_direct_hash, g_direct_equal);
        for (guint i = 0; i < raw->len; i++) {
            RawRange *rr = &g_array_index(raw, RawRange, i);
            SourceObjRange range;
            range.obj_num = rr->obj_num;
            range.start_line = line_at_byte[rr->start_byte];
            range.dict_end_line = line_at_byte[rr->dict_end_byte];
            range.end_line = line_at_byte[rr->end_byte];
            range.is_stream = rr->is_stream;
            range.is_unprintable = rr->is_unprintable;
            g_array_append_val(ranges, range);
            g_hash_table_insert(obj_to_range_idx, GINT_TO_POINTER(rr->obj_num), GINT_TO_POINTER(i));
        }
        g_free(line_at_byte);

        const int counted = page_count_or_error(g_ctx, doc);
        const volatile int page_count = counted > 0 ? counted : 0;
        int *page_to_line = g_new(int, page_count > 0 ? page_count : 1);
        for (volatile int p = 0; p < page_count; p++) {
            page_to_line[p] = -1;
            fz_try(g_ctx) {
                pdf_obj *page_obj = pdf_lookup_page_obj(g_ctx, pdoc, p);
                if (page_obj) {
                    int pnum = pdf_to_num(g_ctx, page_obj);
                    gpointer idx_ptr;
                    if (g_hash_table_lookup_extended(obj_to_range_idx, GINT_TO_POINTER(pnum), NULL, &idx_ptr)) {
                        guint idx = GPOINTER_TO_UINT(idx_ptr);
                        page_to_line[p] = g_array_index(ranges, SourceObjRange, idx).start_line;
                    }
                }
            }
            fz_catch(g_ctx) {

            }
        }
        g_hash_table_destroy(obj_to_range_idx);

        if (ranges->len == 0) {
            g_string_append(text, SOURCE_NOTE_PREFIX);
            g_string_append_printf(text, _("no readable PDF object in this document (xref_len=%d).\n"),
                                    pdf_xref_len(g_ctx, pdoc));
        }
        r->source_text = g_string_free(text, FALSE);
        text = NULL;
        r->source_range_count = ranges->len;
        r->source_ranges = (SourceObjRange *)g_array_free(ranges, FALSE);
        r->source_page_to_line = page_to_line;
        r->source_page_to_line_count = page_count;
    }
    if (text) g_string_free(text, TRUE);
    g_array_free(raw, TRUE);

    [[maybe_unused]] gint64 elapsed_ms = (g_get_monotonic_time() - t_start) / 1000;
    if (r->error) {
        LOG_WORKER("extract source doc=%d FAILED (%" G_GINT64_FORMAT "ms): %s", doc_id, elapsed_ms, r->error);
    } else {
        LOG_WORKER("extract source doc=%d OK, %d objects, %d bytes of text, %" G_GINT64_FORMAT "ms",
                   doc_id, r->source_range_count, r->source_text ? (int)strlen(r->source_text) : 0, elapsed_ms);
    }
    post_result(r);
}

void worker_do_save_source(int doc_id, const char *path, SourceObjEdit *edits, int edit_count,
                            gboolean safe_rewrite_enabled) {
    gint64 t_start = g_get_monotonic_time();
    Result *r = g_new0(Result, 1);
    r->type = RESULT_SOURCE_SAVED;
    r->doc_id = doc_id;
    r->source_error_obj_num = -1;

    fz_document *doc = worker_lookup_doc(doc_id);
    if (!doc) { r->error = g_strdup(_("document no longer open")); post_result(r); return; }
    pdf_document *pdoc = pdf_document_from_fz_document(g_ctx, doc);
    if (!pdoc) { r->error = g_strdup(_("this format does not support saving the source")); post_result(r); return; }

    pdf_obj **parsed = g_new0(pdf_obj *, edit_count > 0 ? edit_count : 1);
    int failed_index = -1;
    gboolean reopen_after_save = FALSE;
    for (int i = 0; i < edit_count && failed_index < 0; i++) {
        pdf_lexbuf lexbuf;
        pdf_lexbuf_init(g_ctx, &lexbuf, PDF_LEXBUF_SMALL);
        fz_stream *mem = NULL;
        fz_try(g_ctx) {
            mem = fz_open_memory(g_ctx, (const unsigned char *)edits[i].text, strlen(edits[i].text));
            parsed[i] = pdf_parse_stm_obj(g_ctx, pdoc, mem, &lexbuf);
        }
        fz_catch(g_ctx) {
            failed_index = i;
        }
        if (mem) fz_drop_stream(g_ctx, mem);
        pdf_lexbuf_fin(g_ctx, &lexbuf);
    }

    if (failed_index >= 0) {
        r->error = g_strdup_printf(_("object %d is not a valid PDF dictionary/array - no changes saved"),
                                    edits[failed_index].obj_num);
        r->source_error_obj_num = edits[failed_index].obj_num;
    } else {

        fz_try(g_ctx) {
            for (int i = 0; i < edit_count; i++) {
                pdf_update_object(g_ctx, pdoc, edits[i].obj_num, parsed[i]);
            }
        }
        fz_catch(g_ctx) {
            r->error = g_strdup(fz_caught_message(g_ctx));
        }

        if (!r->error) {

            gboolean repaired = FALSE;
#ifdef PDFVIEWER_HAVE_PDF_WAS_REPAIRED
            repaired = pdf_was_repaired(g_ctx, pdoc) ? TRUE : FALSE;
#endif
            if (repaired) {
                if (safe_rewrite_enabled) {
                    worker_do_safe_rewrite_and_reopen(doc_id, path, doc, pdoc, r);
                    if (!r->error) r->source_save_success = TRUE;
                } else {
                    r->error = g_strdup(_("this PDF has a damaged structure, repaired on open, and cannot be updated in place with an incremental source save."));
                }
            } else if (!worker_incremental_save_is_safe(pdoc)) {

                r->error = g_strdup(_("this document was already saved and has not been reloaded: saving it again in place would damage the file. Close and reopen it, then save again."));
            } else {
                volatile gboolean saved = FALSE;
                fz_try(g_ctx) {

                    worker_save_incremental_in_place(g_ctx, pdoc, path);
                    r->source_save_success = TRUE;
                    saved = TRUE;
                }
                fz_catch(g_ctx) {
                    const char *m = fz_caught_message(g_ctx);

                    if (m && strstr(m, "repaired")) {
                        if (safe_rewrite_enabled) {
                            worker_do_safe_rewrite_and_reopen(doc_id, path, doc, pdoc, r);
                            if (!r->error) r->source_save_success = TRUE;
                        } else {
                            r->error = g_strdup(_("this PDF has a damaged structure, repaired on open, and cannot be updated in place with an incremental source save."));
                        }
                    } else {
                        r->error = g_strdup(m);
                    }
                }
                reopen_after_save = saved;
            }
        }
    }
    for (int i = 0; i < edit_count; i++) if (parsed[i]) pdf_drop_obj(g_ctx, parsed[i]);
    g_free(parsed);

    if (reopen_after_save && !r->error)
        worker_reopen_after_save(doc_id, path, doc);

    [[maybe_unused]] gint64 elapsed_ms = (g_get_monotonic_time() - t_start) / 1000;
    if (r->error) {
        LOG_WORKER("save source doc=%d FAILED (%" G_GINT64_FORMAT "ms): %s", doc_id, elapsed_ms, r->error);
    } else {
        LOG_WORKER("save source doc=%d OK, %d objects rewritten, %" G_GINT64_FORMAT "ms", doc_id, edit_count, elapsed_ms);
    }
    post_result(r);
}
