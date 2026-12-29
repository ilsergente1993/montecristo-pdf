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
#include "page_filter.h"
#include "../model/page_plan.h"
#include "render_abort.h"
#include "page_load.h"

static unsigned char *worker_alloc_argb32(int w, int h) {
    if (w <= 0 || h <= 0) return NULL;
    int stride = cairo_format_stride_for_width(CAIRO_FORMAT_ARGB32, w);
    if (stride <= 0 || (size_t)h > G_MAXSIZE / (size_t)stride)
        fz_throw(g_ctx, FZ_ERROR_LIMIT, "image too large (%dx%d)", w, h);
    unsigned char *dst = (unsigned char *)g_try_malloc((size_t)stride * (size_t)h);
    if (!dst) fz_throw(g_ctx, FZ_ERROR_SYSTEM, "out of memory for a %dx%d image", w, h);
    return dst;
}

static GMutex g_render_mu;
static fz_cookie *g_render_cookie = NULL;
static int g_render_doc = -1;
static guint g_render_gen = 0;
static gint64 g_render_start_us = 0;
static int g_render_abort_reason = RENDER_ABORT_NONE;
static gboolean g_render_quit = FALSE;

gboolean worker_render_active(int *doc_id, guint *generation, gint64 *start_us) {
    g_mutex_lock(&g_render_mu);
    gboolean active = g_render_cookie != NULL;
    if (active) {
        if (doc_id) *doc_id = g_render_doc;
        if (generation) *generation = g_render_gen;
        if (start_us) *start_us = g_render_start_us;
    }
    g_mutex_unlock(&g_render_mu);
    return active;
}

void worker_render_abort(int reason) {
    g_mutex_lock(&g_render_mu);
    if (g_render_cookie && !g_render_cookie->abort) {
        g_render_abort_reason = reason;
        g_render_cookie->abort = 1;
    }
    g_mutex_unlock(&g_render_mu);
}

void worker_render_quit(void) {
    g_mutex_lock(&g_render_mu);
    g_render_quit = TRUE;
    g_mutex_unlock(&g_render_mu);
    worker_render_abort(RENDER_ABORT_STALE);
}

static void render_publish(fz_cookie *cookie, int doc_id, guint generation) {
    g_mutex_lock(&g_render_mu);
    g_render_cookie = cookie;
    g_render_doc = doc_id;
    g_render_gen = generation;
    g_render_start_us = g_get_monotonic_time();
    g_render_abort_reason = g_render_quit ? RENDER_ABORT_STALE : RENDER_ABORT_NONE;
    if (g_render_quit) cookie->abort = 1;
    g_mutex_unlock(&g_render_mu);
}

static int render_retire(void) {
    g_mutex_lock(&g_render_mu);
    int reason = g_render_abort_reason;
    g_render_cookie = NULL;
    g_mutex_unlock(&g_render_mu);
    return reason;
}

void worker_run_page_limited(fz_page *page, fz_device *dev) {
    fz_cookie cookie = {};
    render_publish(&cookie, -1, RENDER_GENERATION_AUX);
    fz_try(g_ctx) fz_run_page(g_ctx, page, dev, fz_identity, &cookie);
    fz_always(g_ctx) render_retire();
    fz_catch(g_ctx) fz_rethrow(g_ctx);
    if (cookie.abort) fz_throw(g_ctx, FZ_ERROR_ABORT, "page processing interrupted");
}

fz_stext_page *worker_stext_limited(fz_page *page, int stext_flags) {
    fz_stext_options opts = {};
    opts.flags = stext_flags;
    fz_stext_page *stext = NULL;
    fz_cookie cookie = {};
    fz_var(stext);
    render_publish(&cookie, -1, RENDER_GENERATION_AUX);
    fz_try(g_ctx) stext = fz_new_stext_page_from_page_with_cookie(g_ctx, page, &opts, &cookie);
    fz_always(g_ctx) render_retire();
    fz_catch(g_ctx) fz_rethrow(g_ctx);
    if (cookie.abort) {
        fz_drop_stext_page(g_ctx, stext);
        fz_throw(g_ctx, FZ_ERROR_ABORT, "text extraction interrupted");
    }
    return stext;
}

void worker_do_render(int doc_id, int page_no, float zoom, int rotation, guint generation,
                      const int *hidden_annots, int hidden_annot_count) {
    gint64 t_start = g_get_monotonic_time();
    LOG_WORKER("RENDER start: doc=%d page=%d zoom=%.3f rotation=%d generation=%u", doc_id, page_no, zoom, rotation, generation);

    Result *r = g_new0(Result, 1);
    r->type = RESULT_RENDERED;
    r->doc_id = doc_id;
    r->generation = generation;
    r->page_no = page_no;
    r->render_zoom = zoom;

    fz_document *doc = worker_lookup_doc(doc_id);
    if (!doc) {
        r->error = g_strdup(_("Document not open"));
        LOG_WORKER("RENDER aborted: doc=%d not open", doc_id);
        post_result(r);
        return;
    }

    fz_page *page = NULL;
    fz_pixmap *pix = NULL;
    fz_device *dev = NULL;

    fz_var(page);
    fz_var(pix);
    fz_var(dev);

    fz_try(g_ctx) {
        page = page_load(g_ctx, doc, page_no);

        fz_matrix ctm = fz_pre_rotate(fz_scale(zoom, zoom), (float)(rotation * 90));
        fz_rect bounds = fz_transform_rect(fz_bound_page(g_ctx, page), ctm);
        fz_irect bbox = fz_round_rect(bounds);

        pix = fz_new_pixmap_with_bbox(g_ctx, fz_device_bgr(g_ctx), bbox, NULL, 1);
        fz_clear_pixmap_with_value(g_ctx, pix, 0xFF);

        dev = fz_new_draw_device(g_ctx, ctm, pix);

        fz_cookie cookie = {};
        render_publish(&cookie, doc_id, generation);
        fz_try(g_ctx) {
            page_run_filtered(g_ctx, page, dev, hidden_annots, hidden_annot_count, &cookie);
        }
        fz_always(g_ctx) {
            r->render_aborted = render_retire();
        }
        fz_catch(g_ctx) {
            fz_rethrow(g_ctx);
        }
        fz_close_device(g_ctx, dev);
        r->render_errors = cookie.errors;

        if (cookie.abort) fz_throw(g_ctx, FZ_ERROR_ABORT, "render interrupted (%s)",
                                   r->render_aborted == RENDER_ABORT_TIMEOUT ? "timeout" : "superseded");

        int w = fz_pixmap_width(g_ctx, pix);
        int h = fz_pixmap_height(g_ctx, pix);
        int src_stride = fz_pixmap_stride(g_ctx, pix);
        unsigned char *src = fz_pixmap_samples(g_ctx, pix);

        unsigned char *dst = worker_alloc_argb32(w, h);
        int dst_stride = cairo_format_stride_for_width(CAIRO_FORMAT_ARGB32, w);
        for (int y = 0; y < h; y++) {
            memcpy(dst + (size_t)y * dst_stride, src + (size_t)y * src_stride, (size_t)w * 4);
        }

        r->pixels = dst;
        r->width = w;
        r->height = h;
        r->stride = dst_stride;
    }
    fz_always(g_ctx) {
        fz_drop_device(g_ctx, dev);
        fz_drop_pixmap(g_ctx, pix);
        fz_drop_page(g_ctx, page);
    }
    fz_catch(g_ctx) {
        r->error = g_strdup(fz_caught_message(g_ctx));
    }

    [[maybe_unused]] double ms = (g_get_monotonic_time() - t_start) / 1000.0;
    if (r->error)
        LOG_WORKER("RENDER failed after %.1fms (doc=%d page=%d gen=%u): %s", ms, doc_id, page_no, generation, r->error);
    else
        LOG_WORKER("RENDER done in %.1fms: doc=%d page=%d gen=%u size=%dx%d", ms, doc_id, page_no, generation, r->width, r->height);

    post_result(r);
}

#ifdef PDFVIEWER_WITH_ORGANIZE

static void draw_3d_thumb_placeholders(fz_page *page, fz_device *dev, fz_matrix ctm) {
    pdf_page *pp = pdf_page_from_fz_page(g_ctx, page);
    if (!pp) return;
    fz_font *font = NULL;
    fz_path *path = NULL;
    fz_text *text = NULL;
    fz_var(font);
    fz_var(path);
    fz_var(text);
    fz_try(g_ctx) {
        for (pdf_annot *a = pdf_first_annot(g_ctx, pp); a; a = pdf_next_annot(g_ctx, a)) {
            if (pdf_annot_type(g_ctx, a) != PDF_ANNOT_3D) continue;
            fz_rect r = fz_transform_rect(pdf_bound_annot(g_ctx, a), ctm);
            float w = r.x1 - r.x0, h = r.y1 - r.y0;
            if (w < 2 || h < 2) continue;
            const float fill[3] = { 0.90f, 0.93f, 0.97f }, line[3] = { 0.55f, 0.62f, 0.75f }, ink[3] = { 0.25f, 0.30f, 0.40f };
            path = fz_new_path(g_ctx);
            fz_rectto(g_ctx, path, r.x0, r.y0, r.x1, r.y1);
            fz_fill_path(g_ctx, dev, path, 0, fz_identity, fz_device_rgb(g_ctx), fill, 1, fz_default_color_params);
            fz_stroke_state *ss = fz_new_stroke_state(g_ctx);
            ss->linewidth = 1;
            fz_stroke_path(g_ctx, dev, path, ss, fz_identity, fz_device_rgb(g_ctx), line, 1, fz_default_color_params);
            fz_drop_stroke_state(g_ctx, ss);
            fz_drop_path(g_ctx, path);
            path = NULL;
            if (!font) font = fz_new_base14_font(g_ctx, "Helvetica-Bold");
            float size = fminf(h * 0.4f, w / 2.0f);
            if (size < 4) continue;
            float tw = 1.278f * size;
            fz_matrix trm = fz_make_matrix(size, 0, 0, -size, r.x0 + (w - tw) / 2, r.y0 + (h + 0.7f * size) / 2);
            text = fz_new_text(g_ctx);
            fz_show_string(g_ctx, text, font, trm, "3D", 0, 0, FZ_BIDI_LTR, FZ_LANG_UNSET);
            fz_fill_text(g_ctx, dev, text, fz_identity, fz_device_rgb(g_ctx), ink, 1, fz_default_color_params);
            fz_drop_text(g_ctx, text);
            text = NULL;
        }
    }
    fz_always(g_ctx) {
        fz_drop_text(g_ctx, text);
        fz_drop_path(g_ctx, path);
        fz_drop_font(g_ctx, font);
    }
    fz_catch(g_ctx) {
        LOG_WORKER("THUMB: 3D placeholder skipped: %s", fz_caught_message(g_ctx));
    }
}

void worker_do_thumb(int req_doc_id, int src_doc_id, int page_no, int rot, int thumb_px, guint generation,
                     const float box[4]) {
    Result *r = g_new0(Result, 1);
    r->type = RESULT_THUMB;
    r->doc_id = req_doc_id;
    r->page_no = page_no;
    r->generation = generation;
    r->thumb_src_doc_id = src_doc_id;
    r->thumb_rot = rot;
    r->thumb_px = thumb_px;
    memcpy(r->thumb_box, box, sizeof r->thumb_box);

    fz_document *doc = worker_lookup_doc(src_doc_id);
    if (!doc) {
        r->error = g_strdup(_("Document not open"));
        post_result(r);
        return;
    }

    const int px = CLAMP(thumb_px, 8, 4096);

    fz_page *page = NULL;
    fz_pixmap *pix = NULL;
    fz_device *dev = NULL;
    fz_var(page);
    fz_var(pix);
    fz_var(dev);
    fz_try(g_ctx) {
        page = page_load(g_ctx, doc, page_no);
        fz_rect b = fz_bound_page(g_ctx, page);

        if (!page_plan_box_rect(box, &b.x0, &b.y0, &b.x1, &b.y1)) fz_throw(g_ctx, FZ_ERROR_GENERIC, "empty page");
        float w = b.x1 - b.x0, h = b.y1 - b.y0;
        float longest = w > h ? w : h;
        if (longest <= 0) fz_throw(g_ctx, FZ_ERROR_GENERIC, "empty page");
        float zoom = (float)px / longest;

        fz_matrix ctm = fz_pre_rotate(fz_scale(zoom, zoom), (float)(((rot % 4) + 4) % 4 * 90));
        fz_irect bbox = fz_round_rect(fz_transform_rect(b, ctm));
        pix = fz_new_pixmap_with_bbox(g_ctx, fz_device_bgr(g_ctx), bbox, NULL, 1);
        fz_clear_pixmap_with_value(g_ctx, pix, 0xFF);
        dev = fz_new_draw_device(g_ctx, ctm, pix);
        worker_run_page_limited(page, dev);
        fz_close_device(g_ctx, dev);
        fz_drop_device(g_ctx, dev);
        dev = NULL;
        dev = fz_new_draw_device(g_ctx, fz_identity, pix);
        draw_3d_thumb_placeholders(page, dev, ctm);
        fz_close_device(g_ctx, dev);

        int pw = fz_pixmap_width(g_ctx, pix), ph = fz_pixmap_height(g_ctx, pix);
        int src_stride = fz_pixmap_stride(g_ctx, pix);
        unsigned char *src = fz_pixmap_samples(g_ctx, pix);
        unsigned char *dst = worker_alloc_argb32(pw, ph);
        int dst_stride = cairo_format_stride_for_width(CAIRO_FORMAT_ARGB32, pw);
        for (int y = 0; y < ph; y++)
            memcpy(dst + (size_t)y * dst_stride, src + (size_t)y * src_stride, (size_t)pw * 4);
        r->pixels = dst;
        r->width = pw;
        r->height = ph;
        r->stride = dst_stride;
    }
    fz_always(g_ctx) {
        fz_drop_device(g_ctx, dev);
        fz_drop_pixmap(g_ctx, pix);
        fz_drop_page(g_ctx, page);
    }
    fz_catch(g_ctx) {
        r->error = g_strdup(fz_caught_message(g_ctx));
    }
    LOG_WORKER("THUMB doc=%d src=%d page=%d rot=%d px=%d gen=%u -> %s", req_doc_id, src_doc_id, page_no, rot,
               thumb_px, generation, r->error ? r->error : "ok");
    post_result(r);
}
#endif
