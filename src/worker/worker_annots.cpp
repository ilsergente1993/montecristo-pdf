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
#include "../model/tab_watermark.h"
#include "freetext_rotation.h"
#include "annot_page_move.h"
#include "annot_save_steps.h"
#include "annot_write_steps.h"
#include "../model/page_plan.h"
#include "page_load.h"

[[maybe_unused]] static gboolean annot_is_text_annot_kind(enum pdf_annot_type t) {
    return t == PDF_ANNOT_TEXT || t == PDF_ANNOT_FREE_TEXT;
}

[[maybe_unused]] static gboolean annot_is_image_stamp(pdf_annot *a) {
    if (pdf_annot_type(g_ctx, a) != PDF_ANNOT_STAMP) return FALSE;
    gboolean yes = FALSE;
    fz_try(g_ctx) yes = pdf_annot_stamp_image_obj(g_ctx, a) != NULL;
    fz_catch(g_ctx) yes = FALSE;
    return yes;
}

[[maybe_unused]] static AnnotImage *annot_image_from_fz(fz_image *img) {
    fz_pixmap *pix = NULL, *rgb = NULL;
    AnnotImage *out = NULL;
    fz_buffer *png = NULL;
    fz_var(pix); fz_var(rgb); fz_var(png); fz_var(out);
    fz_try(g_ctx) {
        pix = fz_get_pixmap_from_image(g_ctx, img, NULL, NULL, NULL, NULL);
        rgb = fz_convert_pixmap(g_ctx, pix, fz_device_rgb(g_ctx), NULL, NULL, fz_default_color_params, 1);
        int w = rgb->w, h = rgb->h;
        int longest = MAX(w, h);
        if (longest > ANNOT_IMAGE_PREVIEW_MAX) {
            int sw = MAX(1, w * ANNOT_IMAGE_PREVIEW_MAX / longest), sh = MAX(1, h * ANNOT_IMAGE_PREVIEW_MAX / longest);
            fz_pixmap *scaled = fz_scale_pixmap(g_ctx, rgb, 0, 0, (float)sw, (float)sh, NULL);
            fz_drop_pixmap(g_ctx, rgb);
            rgb = scaled;
            w = rgb->w; h = rgb->h;
        }
        int stride = w * 4;
        guchar *argb = (guchar *)g_malloc((gsize)stride * h);
        for (int y = 0; y < h; y++) {
            const unsigned char *src = rgb->samples + (size_t)y * rgb->stride;
            guint32 *dst = (guint32 *)(argb + (size_t)y * stride);
            for (int x = 0; x < w; x++, src += rgb->n) {
                guint32 a = rgb->alpha ? src[3] : 255;
                dst[x] = (a << 24) | ((guint32)src[0] << 16) | ((guint32)src[1] << 8) | src[2];
            }
        }

        GBytes *encoded;
        fz_compressed_buffer *cbuf = fz_compressed_image_buffer(g_ctx, img);
        if (cbuf && cbuf->params.type == FZ_IMAGE_JPEG && cbuf->buffer) {
            unsigned char *data = NULL;
            size_t len = fz_buffer_storage(g_ctx, cbuf->buffer, &data);
            encoded = g_bytes_new(data, len);
        } else {
            png = fz_new_buffer_from_image_as_png(g_ctx, img, fz_default_color_params);
            unsigned char *data = NULL;
            size_t len = fz_buffer_storage(g_ctx, png, &data);
            encoded = g_bytes_new(data, len);
        }
        out = annot_image_new(encoded, argb, w, h, stride);
    }
    fz_always(g_ctx) {
        fz_drop_pixmap(g_ctx, pix);
        fz_drop_pixmap(g_ctx, rgb);
        fz_drop_buffer(g_ctx, png);
    }
    fz_catch(g_ctx) {
        fz_rethrow(g_ctx);
    }
    return out;
}

[[maybe_unused]] static void read_image_stamp_geometry(pdf_page *ppage, pdf_annot *a, TextAnnot *t) {
    pdf_obj *obj = pdf_annot_obj(g_ctx, a);
    pdf_obj *ap_n = pdf_dict_getl(g_ctx, obj, PDF_NAME(AP), PDF_NAME(N), NULL);
    fz_matrix form = pdf_dict_get_matrix(g_ctx, ap_n, PDF_NAME(Matrix));
    fz_rect bbox = pdf_dict_get_rect(g_ctx, ap_n, PDF_NAME(BBox));
    fz_rect rect = pdf_dict_get_rect(g_ctx, obj, PDF_NAME(Rect));
    fz_rect tb = fz_transform_rect(bbox, form);
    float tw = tb.x1 - tb.x0, th = tb.y1 - tb.y0;
    fz_matrix to_rect = fz_identity;
    if (tw > 0 && th > 0)
        to_rect = fz_concat(fz_translate(-tb.x0, -tb.y0),
                  fz_concat(fz_scale((rect.x1 - rect.x0) / tw, (rect.y1 - rect.y0) / th),
                            fz_translate(rect.x0, rect.y0)));
    fz_matrix page_ctm;
    pdf_page_transform(g_ctx, ppage, NULL, &page_ctm);
    fz_matrix m = fz_concat(form, fz_concat(to_rect, page_ctm));

    fz_point tl = fz_transform_point_xy(0, 1, m);
    fz_point tr = fz_transform_point_xy(1, 1, m);
    fz_point bl = fz_transform_point_xy(0, 0, m);
    double w = hypot(tr.x - tl.x, tr.y - tl.y), h = hypot(bl.x - tl.x, bl.y - tl.y);
    double cx = (tr.x + bl.x) / 2.0, cy = (tr.y + bl.y) / 2.0;
    t->x0 = cx - w / 2.0; t->x1 = cx + w / 2.0;
    t->y0 = cy - h / 2.0; t->y1 = cy + h / 2.0;
    t->rotation = (float)atan2(tr.y - tl.y, tr.x - tl.x);
}

[[maybe_unused]] static gboolean annot_is_importable(pdf_annot *a) {
    int flags = pdf_annot_flags(g_ctx, a);
    return !(flags & (PDF_ANNOT_IS_HIDDEN | PDF_ANNOT_IS_NO_VIEW |
                      PDF_ANNOT_IS_READ_ONLY | PDF_ANNOT_IS_LOCKED));
}

#ifdef PDFVIEWER_WITH_ANNOTATIONS

TextAnnot *worker_extract_text_annots(fz_document *doc, fz_page *page, int page_no, int *out_count) {
    *out_count = 0;

    pdf_document *pdoc = pdf_document_from_fz_document(g_ctx, doc);
    pdf_page *ppage = pdf_page_from_fz_page(g_ctx, page);
    if (!pdoc || !ppage) return NULL;

    int total = 0;
    for (pdf_annot *a = pdf_first_annot(g_ctx, ppage); a; a = pdf_next_annot(g_ctx, a))
        if ((annot_is_text_annot_kind(pdf_annot_type(g_ctx, a)) || annot_is_image_stamp(a)) && annot_is_importable(a)) total++;
    if (total == 0) return NULL;

    TextAnnot *arr = g_new0(TextAnnot, total);
    int idx = 0;
    for (pdf_annot *a = pdf_first_annot(g_ctx, ppage); a && idx < total; a = pdf_next_annot(g_ctx, a)) {
        enum pdf_annot_type atype = pdf_annot_type(g_ctx, a);
        if (!(annot_is_text_annot_kind(atype) || annot_is_image_stamp(a)) || !annot_is_importable(a)) continue;

        TextAnnot *t = &arr[idx];
        if (atype == PDF_ANNOT_STAMP) {
            fz_image *img = NULL;
            fz_var(img);
            fz_try(g_ctx) {
                t->page_no = page_no;
                t->kind = TEXT_ANNOT_IMAGE;
                read_image_stamp_geometry(ppage, a, t);
                img = pdf_load_image(g_ctx, pdoc, pdf_annot_stamp_image_obj(g_ctx, a));
                t->image = annot_image_from_fz(img);
                t->contents = g_strdup("");
                t->from_pdf = TRUE;
                t->dirty = FALSE;
                t->pdf_obj_num = pdf_to_num(g_ctx, pdf_annot_obj(g_ctx, a));
                idx++;
            }
            fz_always(g_ctx) fz_drop_image(g_ctx, img);
            fz_catch(g_ctx) {
                LOG_WORKER("image stamp: failed to read on page %d: %s", page_no, fz_caught_message(g_ctx));
                annot_image_unref(t->image);
                memset(t, 0, sizeof(*t));
            }
            continue;
        }
        fz_try(g_ctx) {
            fz_rect rect = pdf_annot_rect(g_ctx, a);
            t->page_no = page_no;
            t->kind = atype == PDF_ANNOT_TEXT ? TEXT_ANNOT_NOTE : TEXT_ANNOT_FREETEXT;
            t->x0 = rect.x0; t->y0 = rect.y0;
            t->x1 = rect.x1; t->y1 = rect.y1;

            if (atype == PDF_ANNOT_FREE_TEXT)
                freetext_rotation_read(g_ctx, ppage, a, &t->x0, &t->y0, &t->x1, &t->y1, &t->rotation);
            const char *contents = pdf_annot_contents(g_ctx, a);
            t->contents = g_strdup(contents ? contents : "");

            if (atype == PDF_ANNOT_FREE_TEXT && pdf_annot_has_rich_contents(g_ctx, a)) {
                const char *rc = pdf_annot_rich_contents(g_ctx, a);
                if (rc && *rc) t->rich_contents = g_strdup(rc);
            }

            if (atype == PDF_ANNOT_FREE_TEXT)
                t->link_uri = g_strdup(annot_link_uri(g_ctx, ppage->obj, pdf_annot_obj(g_ctx, a)));
            float color[4] = { 1, 1, 0, 0 };
            int n = 0;
            if (atype == PDF_ANNOT_FREE_TEXT && pdf_annot_has_default_appearance(g_ctx, a)) {

                const char *font = NULL;
                float size = 0;
                pdf_annot_default_appearance(g_ctx, a, &font, &size, &n, color);
            } else {
                pdf_annot_color(g_ctx, a, &n, color);
            }
            if (n == 1) { t->color[0] = t->color[1] = t->color[2] = color[0]; }
            else if (n >= 3) { t->color[0] = color[0]; t->color[1] = color[1]; t->color[2] = color[2]; }
            else if (atype == PDF_ANNOT_FREE_TEXT) { t->color[0] = 0; t->color[1] = 0; t->color[2] = 0; }
            else { t->color[0] = 1; t->color[1] = 1; t->color[2] = 0; }
            t->from_pdf = TRUE;
            t->dirty = FALSE;
            t->pdf_obj_num = pdf_to_num(g_ctx, pdf_annot_obj(g_ctx, a));
            idx++;
        }
        fz_catch(g_ctx) {
            LOG_WORKER("text annot: failed to read rect/contents on page %d: %s", page_no, fz_caught_message(g_ctx));
            g_free(t->contents);
            g_free(t->rich_contents);
            g_free(t->link_uri);
            memset(t, 0, sizeof(*t));
        }
    }

    *out_count = idx;
    return arr;
}
#endif

void worker_drop_paired_links(fz_page *page, LinkInfo *links, int *count) {
    pdf_page *ppage = pdf_page_from_fz_page(g_ctx, page);
    if (!ppage || !links) return;
    for (pdf_annot *a = pdf_first_annot(g_ctx, ppage); a; a = pdf_next_annot(g_ctx, a)) {
        fz_try(g_ctx) {
            pdf_obj *obj = pdf_annot_obj(g_ctx, a);
            const char *uri = pdf_annot_type(g_ctx, a) == PDF_ANNOT_FREE_TEXT && annot_is_importable(a)
                ? annot_link_uri(g_ctx, ppage->obj, obj) : NULL;
            if (uri) {
                fz_matrix page_ctm;
                pdf_page_transform(g_ctx, ppage, NULL, &page_ctm);
                pdf_obj *link = pdf_dict_gets(g_ctx, obj, ANNOT_LINK_KEY);
                fz_rect r = fz_transform_rect(pdf_dict_get_rect(g_ctx, link, PDF_NAME(Rect)), page_ctm);
                for (int i = 0; i < *count; i++) {
                    LinkInfo *l = &links[i];
                    if (g_strcmp0(l->url, uri) != 0 || fabs(l->x0 - r.x0) > 0.5 || fabs(l->y0 - r.y0) > 0.5 ||
                        fabs(l->x1 - r.x1) > 0.5 || fabs(l->y1 - r.y1) > 0.5) continue;
                    free_link_info_fields(l);
                    memmove(l, l + 1, sizeof(LinkInfo) * (size_t)(*count - i - 1));
                    (*count)--;
                    break;
                }
            }
        }
        fz_catch(g_ctx) {
            LOG_WORKER("linked text: paired link not checked: %s", fz_caught_message(g_ctx));
        }
    }
}

[[maybe_unused]] static void annot_rgb_or_default(pdf_annot *a, double out[3], double dr, double dg, double db) {
    float color[4] = { 0, 0, 0, 0 };
    int n = 0;
    pdf_annot_color(g_ctx, a, &n, color);
    if (n == 1) { out[0] = out[1] = out[2] = color[0]; }
    else if (n >= 3) { out[0] = color[0]; out[1] = color[1]; out[2] = color[2]; }
    else { out[0] = dr; out[1] = dg; out[2] = db; }
}

[[maybe_unused]] static double annot_width_or_default(pdf_annot *a) {
    if (!pdf_annot_has_border(g_ctx, a)) return 1.0;
    float w = pdf_annot_border_width(g_ctx, a);
    return w > 0.01f ? (double)w : 1.0;
}

#ifdef PDFVIEWER_WITH_ANNOTATIONS

Stroke *worker_extract_strokes(fz_document *doc, fz_page *page, int page_no, int *out_count) {
    *out_count = 0;

    pdf_document *pdoc = pdf_document_from_fz_document(g_ctx, doc);
    pdf_page *ppage = pdf_page_from_fz_page(g_ctx, page);
    if (!pdoc || !ppage) return NULL;

    GArray * volatile out = NULL;
    void * volatile pending = NULL;
    for (pdf_annot *a = pdf_first_annot(g_ctx, ppage); a; a = pdf_next_annot(g_ctx, a)) {
        enum pdf_annot_type atype = pdf_annot_type(g_ctx, a);
        if (atype != PDF_ANNOT_INK && atype != PDF_ANNOT_SQUARE && atype != PDF_ANNOT_CIRCLE &&
            atype != PDF_ANNOT_LINE && atype != PDF_ANNOT_POLYGON && atype != PDF_ANNOT_POLY_LINE)
            continue;
        if (!annot_is_importable(a)) continue;

        fz_try(g_ctx) {
            int obj_num = pdf_to_num(g_ctx, pdf_annot_obj(g_ctx, a));
            double color[3];
            annot_rgb_or_default(a, color, 0, 0, 0);
            double width_pt = annot_width_or_default(a);

            int parts = atype == PDF_ANNOT_INK ? pdf_annot_ink_list_count(g_ctx, a) : 1;
            for (int part = 0; part < parts; part++) {
                Stroke st;
                memset(&st, 0, sizeof(st));
                st.page_no = page_no;
                st.color[0] = color[0]; st.color[1] = color[1]; st.color[2] = color[2];
                st.width_pt = width_pt;
                st.from_pdf = TRUE;
                st.pdf_obj_num = obj_num;

                if (atype == PDF_ANNOT_INK) {
                    int n = pdf_annot_ink_list_stroke_count(g_ctx, a, part);
                    if (n < 2) continue;
                    st.shape = ANNOT_SHAPE_FREEHAND;

                    st.is_highlight = pdf_annot_opacity(g_ctx, a) < 0.9f;
                    st.n_pts = n;
                    st.pts = g_new0(AnnotPt, n);
                    pending = st.pts;
                    for (int k = 0; k < n; k++) {
                        fz_point pt = pdf_annot_ink_list_stroke_vertex(g_ctx, a, part, k);
                        st.pts[k].x = pt.x;
                        st.pts[k].y = pt.y;
                    }
                } else if (atype == PDF_ANNOT_SQUARE || atype == PDF_ANNOT_CIRCLE) {
                    fz_rect rect = pdf_annot_rect(g_ctx, a);
                    st.shape = atype == PDF_ANNOT_SQUARE ? ANNOT_SHAPE_RECT : ANNOT_SHAPE_ELLIPSE;
                    st.n_pts = 2;
                    st.pts = g_new0(AnnotPt, 2);
                    pending = st.pts;
                    st.pts[0].x = rect.x0; st.pts[0].y = rect.y0;
                    st.pts[1].x = rect.x1; st.pts[1].y = rect.y1;
                } else if (atype == PDF_ANNOT_LINE) {
                    fz_point p0, p1;
                    pdf_annot_line(g_ctx, a, &p0, &p1);

                    enum pdf_line_ending start_le = PDF_ANNOT_LE_NONE, end_le = PDF_ANNOT_LE_NONE;
                    if (pdf_annot_has_line_ending_styles(g_ctx, a))
                        pdf_annot_line_ending_styles(g_ctx, a, &start_le, &end_le);
                    gboolean arrow = end_le == PDF_ANNOT_LE_CLOSED_ARROW || end_le == PDF_ANNOT_LE_OPEN_ARROW ||
                                     start_le == PDF_ANNOT_LE_CLOSED_ARROW || start_le == PDF_ANNOT_LE_OPEN_ARROW;
                    st.shape = arrow ? ANNOT_SHAPE_ARROW : ANNOT_SHAPE_LINE;
                    st.n_pts = 2;
                    st.pts = g_new0(AnnotPt, 2);
                    pending = st.pts;
                    st.pts[0].x = p0.x; st.pts[0].y = p0.y;
                    st.pts[1].x = p1.x; st.pts[1].y = p1.y;
                } else {
                    int n = pdf_annot_vertex_count(g_ctx, a);
                    if (n < 2) continue;
                    st.shape = atype == PDF_ANNOT_POLYGON ? ANNOT_SHAPE_POLYGON : ANNOT_SHAPE_POLYLINE;

                    if (atype == PDF_ANNOT_POLYGON && pdf_annot_has_border_effect(g_ctx, a) &&
                        pdf_annot_border_effect(g_ctx, a) == PDF_BORDER_EFFECT_CLOUDY)
                        st.cloud = pdf_annot_border_effect_intensity(g_ctx, a);
                    st.n_pts = n;
                    st.pts = g_new0(AnnotPt, n);
                    pending = st.pts;
                    for (int k = 0; k < n; k++) {
                        fz_point pt = pdf_annot_vertex(g_ctx, a, k);
                        st.pts[k].x = pt.x;
                        st.pts[k].y = pt.y;
                    }

                    if (st.cloud > 0 && n > 3 && fabs(st.pts[n - 1].x - st.pts[0].x) < 0.01 &&
                        fabs(st.pts[n - 1].y - st.pts[0].y) < 0.01)
                        st.n_pts = n - 1;
                }

                if (!out) out = g_array_new(FALSE, FALSE, sizeof(Stroke));
                g_array_append_val(out, st);
                pending = NULL;
            }
        }
        fz_catch(g_ctx) {
            g_free(pending);
            pending = NULL;
            LOG_WORKER("stroke annot: skipped on page %d: %s", page_no, fz_caught_message(g_ctx));
        }
    }

    if (!out) return NULL;
    *out_count = (int)out->len;
    return (Stroke *)g_array_free(out, FALSE);
}
#endif

#ifdef PDFVIEWER_WITH_ANNOTATIONS

TextMarkup *worker_extract_text_markups(fz_document *doc, fz_page *page, int page_no, int *out_count) {
    *out_count = 0;

    pdf_document *pdoc = pdf_document_from_fz_document(g_ctx, doc);
    pdf_page *ppage = pdf_page_from_fz_page(g_ctx, page);
    if (!pdoc || !ppage) return NULL;

    GArray * volatile out = NULL;
    void * volatile pending = NULL;
    void * volatile pending_corners = NULL;
    for (pdf_annot *a = pdf_first_annot(g_ctx, ppage); a; a = pdf_next_annot(g_ctx, a)) {
        enum pdf_annot_type atype = pdf_annot_type(g_ctx, a);
        if (atype != PDF_ANNOT_HIGHLIGHT && atype != PDF_ANNOT_UNDERLINE &&
            atype != PDF_ANNOT_STRIKE_OUT && atype != PDF_ANNOT_SQUIGGLY)
            continue;
        if (!annot_is_importable(a)) continue;

        fz_try(g_ctx) {
            int n = pdf_annot_quad_point_count(g_ctx, a);
            if (n > 0) {
                TextMarkup m;
                memset(&m, 0, sizeof(m));
                m.page_no = page_no;
                switch (atype) {
                    case PDF_ANNOT_UNDERLINE:  m.kind = TEXT_MARKUP_UNDERLINE; break;
                    case PDF_ANNOT_STRIKE_OUT: m.kind = TEXT_MARKUP_STRIKEOUT; break;
                    case PDF_ANNOT_SQUIGGLY:   m.kind = TEXT_MARKUP_SQUIGGLY; break;
                    default:                   m.kind = TEXT_MARKUP_HIGHLIGHT; break;
                }
                annot_rgb_or_default(a, m.color, 1, 1, 0);
                m.width_pt = atype == PDF_ANNOT_HIGHLIGHT
                    ? MARKUP_WIDTHS[MARKUP_WIDTH_DEFAULT_IDX]
                    : annot_width_or_default(a);
                m.n_quads = n;
                m.quads = g_new0(double, 4 * (size_t)n);
                pending = m.quads;
                double *corners = g_new0(double, 8 * (size_t)n);
                pending_corners = corners;
                gboolean any_skewed = FALSE;
                for (int k = 0; k < n; k++) {
                    fz_quad q = pdf_annot_quad_point(g_ctx, a, k);
                    m.quads[k * 4 + 0] = fmin(fmin(q.ul.x, q.ll.x), fmin(q.ur.x, q.lr.x));
                    m.quads[k * 4 + 1] = fmin(fmin(q.ul.y, q.ur.y), fmin(q.ll.y, q.lr.y));
                    m.quads[k * 4 + 2] = fmax(fmax(q.ul.x, q.ll.x), fmax(q.ur.x, q.lr.x));
                    m.quads[k * 4 + 3] = fmax(fmax(q.ul.y, q.ur.y), fmax(q.ll.y, q.lr.y));
                    const double raw[8] = { q.ul.x, q.ul.y, q.ur.x, q.ur.y, q.ll.x, q.ll.y, q.lr.x, q.lr.y };
                    if (!markup_quad_is_axis_aligned(raw)) {
                        markup_quad_normalize(raw, &corners[k * 8]);
                        any_skewed = TRUE;
                    } else {
                        memcpy(&corners[k * 8], raw, sizeof(raw));
                    }
                }
                if (any_skewed) m.src_corners = corners;
                else g_free(corners);
                pending_corners = NULL;
                m.from_pdf = TRUE;
                m.pdf_obj_num = pdf_to_num(g_ctx, pdf_annot_obj(g_ctx, a));
                if (!out) out = g_array_new(FALSE, FALSE, sizeof(TextMarkup));
                g_array_append_val(out, m);
                pending = NULL;
            }
        }
        fz_catch(g_ctx) {
            g_free(pending);
            pending = NULL;
            g_free(pending_corners);
            pending_corners = NULL;
            LOG_WORKER("text markup annot: skipped on page %d: %s", page_no, fz_caught_message(g_ctx));
        }
    }

    if (!out) return NULL;
    *out_count = (int)out->len;
    return (TextMarkup *)g_array_free(out, FALSE);
}
#endif

#ifdef PDFVIEWER_WITH_ANNOTATIONS

void worker_collect_flattenable(fz_page *page, GArray *objs) {
    pdf_page *ppage = pdf_page_from_fz_page(g_ctx, page);
    if (ppage) annot_collect_flattenable(g_ctx, ppage, objs);
}
#endif

void worker_do_save_annotations(int doc_id, const char *path, Stroke *strokes, int stroke_count,
                                        TextMarkup *text_markups, int text_markup_count,
                                        TextAnnot *text_annots, int text_annot_count,
                                        [[maybe_unused]] FormFieldEdit *field_edits, int field_edit_count,
                                        WatermarkConfig *watermark, int watermark_current_page,
                                        const int *deleted_annots, int deleted_annot_count, gboolean save_as,
                                        gboolean flatten_after, gboolean safe_rewrite_enabled,
                                        gboolean force_rewrite,
                                        const PagePlanEntry *page_plan, int page_plan_count) {
    gint64 t_start = g_get_monotonic_time();
#ifndef PDFVIEWER_WITH_ORGANIZE
    (void)page_plan; page_plan_count = 0;
#endif
    Result *r = g_new0(Result, 1);
    r->type = RESULT_SAVED;
    r->doc_id = doc_id;
    r->save_as = save_as;
    r->flattened = flatten_after;

    fz_document *doc = worker_lookup_doc(doc_id);
    if (!doc) {
        r->error = g_strdup(_("document no longer open"));
        post_result(r);
        return;
    }

    pdf_document *pdoc = pdf_document_from_fz_document(g_ctx, doc);
    if (!pdoc) {
        r->error = g_strdup(_("this format does not support PDF annotations"));
        post_result(r);
        return;
    }

    const int doc_pages = page_count_or_error(g_ctx, doc);
    if (doc_pages < 0) {
        r->error = g_strdup(_("the document has no readable pages: its structure is damaged"));
        post_result(r);
        return;
    }

    GArray *markup_skew = g_array_new(FALSE, FALSE, sizeof(MarkupSkewQuad));
    if (text_markup_count > 0)
        annot_collect_skew_quads(g_ctx, pdoc, text_markups, text_markup_count, markup_skew);

    volatile int deleted_done = 0;
    if (deleted_annot_count > 0) {
        for (volatile int pno = 0; pno < doc_pages && deleted_done < deleted_annot_count; pno++)
            annot_delete_listed_on_page(g_ctx, pdoc, pno, deleted_annots, deleted_annot_count, &deleted_done);
    }

    {
        auto move_one = [&](int obj_num, int page_no) -> int {
            int moved = -1;
            fz_var(moved);
            fz_try(g_ctx) {
                int from = -1;
                moved = annot_move_to_page(g_ctx, pdoc, obj_num, page_no, &from);
                if (moved > 0)
                    LOG_WORKER("save annotations: annotation obj %d moved from page %d to page %d", obj_num, from, page_no);
                else if (moved < 0)
                    LOG_WORKER("save annotations: annotation obj %d not found for the move to page %d", obj_num, page_no);
            }
            fz_catch(g_ctx) {
                moved = -1;
                LOG_WORKER("save annotations: move of annotation obj %d to page %d failed: %s",
                           obj_num, page_no, fz_caught_message(g_ctx));
            }
            return moved;
        };
        for (int i = 0; i < stroke_count; i++) {
            const Stroke *s = &strokes[i];
            if (s->from_pdf && s->dirty && s->n_pts >= 2) move_one(s->pdf_obj_num, s->page_no);
        }
        for (int i = 0; i < text_annot_count; i++) {
            const TextAnnot *t = &text_annots[i];
            if (!t->from_pdf || !t->dirty) continue;
            if (move_one(t->pdf_obj_num, t->page_no) > 0 && t->kind == TEXT_ANNOT_NOTE)
                worker_place_moved_note_popup(g_ctx, pdoc, t);
        }
    }

    int written = 0;
    fz_var(written);
    GArray *handled_objs = g_array_new(FALSE, FALSE, sizeof(int));
    for (int i = 0; i < stroke_count; i++) {
        fz_var(i);
        Stroke *s = &strokes[i];
        if (s->n_pts < 2) continue;
        if (s->from_pdf && !s->dirty) continue;
        if (s->from_pdf) {
            gboolean already = FALSE;
            for (guint h = 0; h < handled_objs->len && !already; h++)
                already = g_array_index(handled_objs, int, h) == s->pdf_obj_num;
            if (already) continue;
            g_array_append_val(handled_objs, s->pdf_obj_num);
            if (worker_update_existing_stroke(g_ctx, pdoc, strokes, stroke_count, i)) written++;
            continue;
        }

        if (annot_write_new_stroke(g_ctx, pdoc, s, i)) written++;
    }
    g_array_free(handled_objs, TRUE);

    volatile int markups_written = 0;
    for (volatile int i = 0; i < text_markup_count; i++) {
        TextMarkup *m = &text_markups[i];
        if (m->n_quads == 0) continue;

        if (m->from_pdf && !m->dirty) continue;
        if (annot_write_text_markup(g_ctx, pdoc, m, i, markup_skew)) markups_written++;
    }
    g_array_free(markup_skew, TRUE);

    volatile int text_annots_written = 0;
    for (volatile int i = 0; i < text_annot_count; i++) {
        TextAnnot *t = &text_annots[i];

        if (t->from_pdf && !t->dirty) continue;

#ifdef PDFVIEWER_WITH_ANNOTATIONS
        if (t->kind == TEXT_ANNOT_IMAGE) {
            if (annot_write_image(g_ctx, pdoc, t, i)) text_annots_written++;
            continue;
        }
#endif

        if (annot_write_text_annot(g_ctx, pdoc, t, i)) text_annots_written++;
    }

    volatile int watermark_pages_written = 0;
    if (watermark && watermark->text && *watermark->text) {
        for (volatile int page_no = 0; page_no < doc_pages; page_no++) {
            gboolean applies = FALSE;
            switch (watermark->page_mode) {
                case WATERMARK_PAGES_ALL: applies = TRUE; break;
                case WATERMARK_PAGES_CURRENT: applies = (page_no == watermark_current_page); break;
                case WATERMARK_PAGES_RANGE: applies = watermark_page_in_range(watermark->page_range, page_no + 1); break;
            }
            if (!applies) continue;

            if (annot_watermark_page(g_ctx, pdoc, page_no, watermark)) watermark_pages_written++;
        }
    }

    volatile int fields_written = 0;

#ifdef PDFVIEWER_WITH_FORMS
    for (int i = 0; i < field_edit_count; i++)
        if (annot_apply_field_edit(g_ctx, pdoc, &field_edits[i])) fields_written++;
#endif

    volatile int flattened_count = 0;
    if (flatten_after) {
        for (int page_no = 0; page_no < doc_pages; page_no++)
            annot_flatten_page(g_ctx, pdoc, page_no, &flattened_count);
        LOG_WORKER("flatten annotations: doc=%d, %d annotations incorporated into the content stream", doc_id, flattened_count);
    }

    if (save_as || written > 0 || markups_written > 0 || text_annots_written > 0 || fields_written > 0
        || watermark_pages_written > 0 || flattened_count > 0 || deleted_done > 0
        || page_plan_count > 0
        || force_rewrite  ) {

        gboolean repaired = FALSE;
        volatile gboolean reopened_by_rewrite = FALSE;
        volatile gboolean saved_in_place = FALSE;
#ifdef PDFVIEWER_HAVE_PDF_WAS_REPAIRED

        repaired = pdf_was_repaired(g_ctx, pdoc) ? TRUE : FALSE;
#endif

#ifdef PDFVIEWER_WITH_ORGANIZE

        if (page_plan && page_plan_count > 0) {
            worker_save_with_page_plan(doc_id, path, doc, pdoc, r, page_plan, page_plan_count, save_as);
            reopened_by_rewrite = !save_as;
        } else
#endif
        if (!save_as && (repaired || force_rewrite)) {

            if (safe_rewrite_enabled || force_rewrite) {
                worker_do_safe_rewrite_and_reopen(doc_id, path, doc, pdoc, r);
                reopened_by_rewrite = TRUE;
            } else {
                r->error = g_strdup(_("this PDF has a damaged structure, repaired on open, and cannot be updated in place. Use \"Save As...\" to write an intact copy."));
                r->needs_save_as_dialog = TRUE;
            }
        } else if (!save_as && !worker_incremental_save_is_safe(pdoc)) {

            r->error = g_strdup(_("this document was already saved and has not been reloaded: saving it again in place would damage the file. Close and reopen it, then save again."));
        } else {
            fz_try(g_ctx) {

                if (save_as) {
                    pdf_write_options opts = pdf_default_write_options;
                    opts.do_incremental = 0;
                    worker_save_copy(g_ctx, pdoc, path, &opts);
                } else {
                    worker_save_incremental_in_place(g_ctx, pdoc, path);
                }
                saved_in_place = !save_as;
            }
            fz_catch(g_ctx) {
                const char *m = fz_caught_message(g_ctx);

                if (!save_as && m && strstr(m, "repaired")) {
                    if (safe_rewrite_enabled) {
                        worker_do_safe_rewrite_and_reopen(doc_id, path, doc, pdoc, r);
                        reopened_by_rewrite = TRUE;
                    } else {
                        r->error = g_strdup(_("this PDF has a damaged structure, repaired on open, and cannot be updated in place. Use \"Save As...\" to write an intact copy."));
                        r->needs_save_as_dialog = TRUE;
                    }
                } else {
                    r->error = g_strdup(m);
                }
            }
        }

        if (saved_in_place && !r->error && !reopened_by_rewrite)
            worker_reopen_after_save(doc_id, path, doc);
    } else if (flatten_after) {

        r->error = g_strdup(_("no annotation to embed into the document content"));
    } else {

        gboolean pending = field_edit_count > 0 || deleted_annot_count > 0
                           || (watermark && watermark->text && *watermark->text);
        for (int i = 0; i < stroke_count && !pending; i++)
            pending = strokes[i].n_pts >= 2 && (!strokes[i].from_pdf || strokes[i].dirty);
        for (int i = 0; i < text_markup_count && !pending; i++)
            pending = !text_markups[i].from_pdf || text_markups[i].dirty;
        for (int i = 0; i < text_annot_count && !pending; i++)
            pending = !text_annots[i].from_pdf || text_annots[i].dirty;
        if (pending) r->error = g_strdup(_("no changes were written to the PDF"));
    }

    [[maybe_unused]] gint64 elapsed_ms = (g_get_monotonic_time() - t_start) / 1000;
    if (r->error) {
        LOG_WORKER("save annotations doc=%d FAILED (%" G_GINT64_FORMAT "ms): %s", doc_id, elapsed_ms, r->error);
    } else {
        LOG_WORKER("save annotations doc=%d OK, %d/%d strokes, %d/%d text markups, %d/%d text annots, "
                   "%d/%d form fields, %d watermark pages written, %d annotations flattened, %" G_GINT64_FORMAT "ms",
                   doc_id, written, stroke_count, markups_written, text_markup_count,
                   text_annots_written, text_annot_count, fields_written, field_edit_count,
                   watermark_pages_written, flattened_count, elapsed_ms);
    }
    post_result(r);
}
