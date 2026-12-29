#include "pdf_optimize.h"
#include "page_load.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <initializer_list>
#include <unordered_set>
#include <vector>

namespace {

typedef std::unordered_set<int> SeenSet;

bool seen_before(fz_context *ctx, SeenSet &seen, pdf_obj *o) {
    int num = pdf_to_num(ctx, o);
    return num > 0 && !seen.insert(num).second;
}

enum {
    STRIP_JS = 1 << 0,
    STRIP_URI = 1 << 1,
    STRIP_LAUNCH = 1 << 2,
    STRIP_SUBMIT = 1 << 3,
    STRIP_GOTOR = 1 << 4,
    STRIP_GOTOE = 1 << 5,
    STRIP_MULTIMEDIA = 1 << 6,
};

int action_mask(const OptimizeOptions *o) {
    return (o->drop_javascript ? STRIP_JS : 0) | (o->drop_uri_actions ? STRIP_URI : 0)
        | (o->drop_launch_actions ? STRIP_LAUNCH : 0) | (o->drop_submit_actions ? STRIP_SUBMIT : 0)
        | (o->drop_remote_gotos ? STRIP_GOTOR : 0) | (o->drop_embedded_gotos ? STRIP_GOTOE : 0)
        | (o->drop_multimedia ? STRIP_MULTIMEDIA : 0);
}

int action_family(fz_context *ctx, pdf_obj *action) {
    static const struct { const char *name; int family; } table[] = {
        { "JavaScript", STRIP_JS },       { "URI", STRIP_URI },
        { "Launch", STRIP_LAUNCH },       { "SubmitForm", STRIP_SUBMIT },
        { "ImportData", STRIP_SUBMIT },   { "GoToR", STRIP_GOTOR },
        { "GoToE", STRIP_GOTOE },         { "Rendition", STRIP_MULTIMEDIA },
        { "Movie", STRIP_MULTIMEDIA },    { "Sound", STRIP_MULTIMEDIA },
        { "RichMediaExecute", STRIP_MULTIMEDIA },
    };
    const char *s = pdf_to_name(ctx, pdf_dict_gets(ctx, action, "S"));
    for (const auto &e : table)
        if (!strcmp(s, e.name)) return e.family;
    return 0;
}

bool drops_action(fz_context *ctx, int mask, pdf_obj *action) {
    if (!pdf_is_dict(ctx, action)) return false;
    if (action_family(ctx, action) & mask) return true;
    if ((mask & STRIP_JS) && pdf_dict_gets(ctx, action, "JS")
        && !strcmp(pdf_to_name(ctx, pdf_dict_gets(ctx, action, "S")), "Rendition")) {
        pdf_dict_dels(ctx, action, "JS");
        return !pdf_dict_gets(ctx, action, "OP");
    }
    return false;
}

void strip_next(fz_context *ctx, int mask, SeenSet &seen, pdf_obj *action, int depth) {
    if (depth > 32 || !pdf_is_dict(ctx, action)) return;
    if (seen_before(ctx, seen, action)) return;
    pdf_obj *next = pdf_dict_get(ctx, action, PDF_NAME(Next));
    if (pdf_is_dict(ctx, next)) {
        if (drops_action(ctx, mask, next)) pdf_dict_del(ctx, action, PDF_NAME(Next));
        else strip_next(ctx, mask, seen, next, depth + 1);
    } else if (pdf_is_array(ctx, next)) {
        for (int i = pdf_array_len(ctx, next) - 1; i >= 0; i--) {
            pdf_obj *a = pdf_array_get(ctx, next, i);
            if (drops_action(ctx, mask, a)) pdf_array_delete(ctx, next, i);
            else strip_next(ctx, mask, seen, a, depth + 1);
        }
        if (pdf_array_len(ctx, next) == 0) pdf_dict_del(ctx, action, PDF_NAME(Next));
    }
}

bool strip_action_key(fz_context *ctx, int mask, SeenSet &seen, pdf_obj *dict, const char *key) {
    pdf_obj *action = pdf_dict_gets(ctx, dict, key);
    if (!action) return false;
    if (drops_action(ctx, mask, action)) {
        pdf_dict_dels(ctx, dict, key);
        return true;
    }
    strip_next(ctx, mask, seen, action, 0);
    return false;
}

bool strip_aa(fz_context *ctx, int mask, SeenSet &seen, pdf_obj *obj) {
    pdf_obj *aa = pdf_dict_get(ctx, obj, PDF_NAME(AA));
    if (!pdf_is_dict(ctx, aa)) return false;
    bool removed = false;
    for (int i = pdf_dict_len(ctx, aa) - 1; i >= 0; i--) {
        pdf_obj *key = pdf_dict_get_key(ctx, aa, i);
        removed |= strip_action_key(ctx, mask, seen, aa, pdf_to_name(ctx, key));
    }
    if (pdf_dict_len(ctx, aa) == 0) pdf_dict_del(ctx, obj, PDF_NAME(AA));
    return removed;
}

void strip_fields(fz_context *ctx, int mask, SeenSet &seen, pdf_obj *fields, int depth) {
    if (depth > 32) return;
    for (int i = 0; i < pdf_array_len(ctx, fields); i++) {
        pdf_obj *f = pdf_array_get(ctx, fields, i);
        if (seen_before(ctx, seen, f)) continue;
        strip_aa(ctx, mask, seen, f);
        strip_action_key(ctx, mask, seen, f, "A");
        strip_fields(ctx, mask, seen, pdf_dict_get(ctx, f, PDF_NAME(Kids)), depth + 1);
    }
}

void strip_outlines(fz_context *ctx, int mask, SeenSet &seen, pdf_obj *root) {
    pdf_obj *outlines = pdf_dict_get(ctx, root, PDF_NAME(Outlines));
    if (!pdf_is_dict(ctx, outlines)) return;
    std::vector<pdf_obj *> stack;
    stack.push_back(pdf_dict_get(ctx, outlines, PDF_NAME(First)));
    SeenSet items;
    while (!stack.empty()) {
        pdf_obj *item = stack.back();
        stack.pop_back();
        if (!pdf_is_dict(ctx, item) || seen_before(ctx, items, item)) continue;
        strip_action_key(ctx, mask, seen, item, "A");
        stack.push_back(pdf_dict_get(ctx, item, PDF_NAME(Next)));
        stack.push_back(pdf_dict_get(ctx, item, PDF_NAME(First)));
    }
}

void strip_js_3d(fz_context *ctx, pdf_obj *annot) {
    pdf_obj *dd = pdf_dict_gets(ctx, annot, "3DD");
    if (!pdf_is_dict(ctx, dd)) return;
    pdf_dict_dels(ctx, dd, "OnInstantiate");
    pdf_obj *inner = pdf_dict_gets(ctx, dd, "3DD");
    if (pdf_is_dict(ctx, inner)) pdf_dict_dels(ctx, inner, "OnInstantiate");
}

void strip_js_richmedia(fz_context *ctx, pdf_obj *annot) {
    pdf_obj *settings = pdf_dict_gets(ctx, annot, "RichMediaSettings");
    pdf_obj *activation = pdf_dict_gets(ctx, settings, "Activation");
    if (pdf_is_dict(ctx, activation)) pdf_dict_dels(ctx, activation, "Scripts");
}

void drop_actions(fz_context *ctx, pdf_document *doc, pdf_obj *root, int mask) {
    SeenSet seen;
    if (mask & STRIP_JS) {
        pdf_obj *names = pdf_dict_get(ctx, root, PDF_NAME(Names));
        if (pdf_is_dict(ctx, names)) pdf_dict_del(ctx, names, PDF_NAME(JavaScript));
    }
    if (mask & STRIP_MULTIMEDIA) {

        pdf_obj *names = pdf_dict_get(ctx, root, PDF_NAME(Names));
        if (pdf_is_dict(ctx, names)) pdf_dict_dels(ctx, names, "Renditions");
    }

    strip_action_key(ctx, mask, seen, root, "OpenAction");
    strip_aa(ctx, mask, seen, root);
    strip_fields(ctx, mask, seen, pdf_dict_getp(ctx, root, "AcroForm/Fields"), 0);
    strip_outlines(ctx, mask, seen, root);
    int n = pdf_count_pages(ctx, doc);
    for (int p = 0; p < n; p++) {
        pdf_obj *page = pdf_lookup_page_obj(ctx, doc, p);
        strip_aa(ctx, mask, seen, page);
        pdf_obj *annots = pdf_dict_get(ctx, page, PDF_NAME(Annots));
        for (int i = pdf_array_len(ctx, annots) - 1; i >= 0; i--) {
            pdf_obj *a = pdf_array_get(ctx, annots, i);
            bool removed = strip_action_key(ctx, mask, seen, a, "A");
            removed |= strip_action_key(ctx, mask, seen, a, "PA");
            removed |= strip_aa(ctx, mask, seen, a);
            if (mask & STRIP_JS) {
                strip_js_3d(ctx, a);
                strip_js_richmedia(ctx, a);
            }
            if (removed && pdf_name_eq(ctx, pdf_dict_get(ctx, a, PDF_NAME(Subtype)), PDF_NAME(Link))
                && !pdf_dict_get(ctx, a, PDF_NAME(A)) && !pdf_dict_get(ctx, a, PDF_NAME(AA))
                && !pdf_dict_get(ctx, a, PDF_NAME(Dest)))
                pdf_array_delete(ctx, annots, i);
        }
    }
}

void drop_xfa(fz_context *ctx, pdf_obj *root, bool anche_vuoto, OptimizeNotes *notes) {
    pdf_obj *acro = pdf_dict_get(ctx, root, PDF_NAME(AcroForm));
    if (anche_vuoto) pdf_dict_dels(ctx, root, "NeedsRendering");
    if (!pdf_is_dict(ctx, acro) || !pdf_dict_gets(ctx, acro, "XFA")) return;
    if (anche_vuoto || pdf_array_len(ctx, pdf_dict_get(ctx, acro, PDF_NAME(Fields))) > 0)
        pdf_dict_dels(ctx, acro, "XFA");
    else if (notes) notes->xfa_kept = 1;
}

bool is_one_of(const char *s, std::initializer_list<const char *> names) {
    for (const char *n : names)
        if (!strcmp(s, n)) return true;
    return false;
}

void drop_annotations(fz_context *ctx, pdf_document *doc, bool attachments, bool multimedia) {
    int n = pdf_count_pages(ctx, doc);
    for (int p = 0; p < n; p++) {
        pdf_obj *annots = pdf_dict_get(ctx, pdf_lookup_page_obj(ctx, doc, p), PDF_NAME(Annots));
        int len = pdf_array_len(ctx, annots);
        if (len <= 0) continue;
        std::vector<bool> gone(len, false);
        SeenSet removed;
        for (int i = 0; i < len; i++) {
            pdf_obj *a = pdf_array_get(ctx, annots, i);
            const char *sub = pdf_to_name(ctx, pdf_dict_get(ctx, a, PDF_NAME(Subtype)));
            if ((attachments && !strcmp(sub, "FileAttachment"))
                || (multimedia && is_one_of(sub, { "RichMedia", "Screen", "Movie", "Sound" }))) {
                gone[i] = true;

                for (const char *key : { "FS", "RichMediaContent", "RichMediaSettings", "Movie", "Sound", "A", "AA", "AF" })
                    pdf_dict_dels(ctx, a, key);
                if (pdf_to_num(ctx, a) > 0) removed.insert(pdf_to_num(ctx, a));
                int popup = pdf_to_num(ctx, pdf_dict_get(ctx, a, PDF_NAME(Popup)));
                if (popup > 0) removed.insert(popup);
            }
        }
        for (int i = len - 1; i >= 0; i--) {
            pdf_obj *a = pdf_array_get(ctx, annots, i);
            int num = pdf_to_num(ctx, a);
            int parent = pdf_to_num(ctx, pdf_dict_get(ctx, a, PDF_NAME(Parent)));
            bool popup = pdf_name_eq(ctx, pdf_dict_get(ctx, a, PDF_NAME(Subtype)), PDF_NAME(Popup));
            if (gone[i] || (num > 0 && removed.count(num)) || (popup && parent > 0 && removed.count(parent)))
                pdf_array_delete(ctx, annots, i);
        }
    }
}

void drop_structure(fz_context *ctx, pdf_document *doc, pdf_obj *root) {
    pdf_dict_del(ctx, root, PDF_NAME(StructTreeRoot));
    pdf_dict_dels(ctx, root, "MarkInfo");
    int n = pdf_count_pages(ctx, doc);
    for (int p = 0; p < n; p++) {
        pdf_obj *page = pdf_lookup_page_obj(ctx, doc, p);
        pdf_dict_del(ctx, page, PDF_NAME(StructParents));
        pdf_obj *annots = pdf_dict_get(ctx, page, PDF_NAME(Annots));
        for (int i = 0; i < pdf_array_len(ctx, annots); i++)
            pdf_dict_del(ctx, pdf_array_get(ctx, annots, i), PDF_NAME(StructParent));
    }
}

void drop_thumbnails(fz_context *ctx, pdf_document *doc) {
    int n = pdf_count_pages(ctx, doc);
    for (int p = 0; p < n; p++) pdf_dict_del(ctx, pdf_lookup_page_obj(ctx, doc, p), PDF_NAME(Thumb));
}

void drop_attachments(fz_context *ctx, pdf_obj *root) {
    pdf_obj *names = pdf_dict_get(ctx, root, PDF_NAME(Names));
    if (pdf_is_dict(ctx, names)) pdf_dict_del(ctx, names, PDF_NAME(EmbeddedFiles));
    pdf_dict_del(ctx, root, PDF_NAME(AF));
}

size_t jpeg_strip_metadata(const unsigned char *p, size_t n, unsigned char *out) {
    if (n < 4 || p[0] != 0xFF || p[1] != 0xD8) return 0;
    size_t i = 2, o = 0;
    out[o++] = 0xFF;
    out[o++] = 0xD8;
    while (i < n) {
        if (p[i] != 0xFF) return 0;
        while (i < n && p[i] == 0xFF) i++;
        if (i >= n) return 0;
        unsigned char m = p[i++];
        if (m == 0xD9) {
            out[o++] = 0xFF;
            out[o++] = 0xD9;
            return o;
        }
        if (m == 0x00 || m == 0x01 || (m >= 0xD0 && m <= 0xD8)) {
            out[o++] = 0xFF;
            out[o++] = m;
            continue;
        }
        if (n - i < 2) return 0;
        size_t len = ((size_t)p[i] << 8) | p[i + 1];
        if (len < 2 || len > n - i) return 0;
        const unsigned char *body = p + i + 2;
        size_t blen = len - 2;
        bool keep = true;
        bool jfif = false;
        if (m == 0xFE) {
            keep = false;
        } else if (m >= 0xE0 && m <= 0xEF) {
            jfif = m == 0xE0 && blen >= 14 && !memcmp(body, "JFIF", 5);
            keep = jfif || (m == 0xE2 && blen >= 12 && !memcmp(body, "ICC_PROFILE", 12))
                || (m == 0xEE && blen >= 5 && !memcmp(body, "Adobe", 5));
        }
        if (keep) {
            size_t copy = jfif ? 16 : len;
            out[o++] = 0xFF;
            out[o++] = m;
            memcpy(out + o, p + i, copy);
            if (jfif) {
                out[o] = 0;
                out[o + 1] = 16;
                out[o + 14] = 0;
                out[o + 15] = 0;
            }
            o += copy;
        }
        i += len;
        if (m == 0xDA) {
            while (i < n) {
                if (p[i] == 0xFF && i + 1 < n && p[i + 1] != 0x00 && !(p[i + 1] >= 0xD0 && p[i + 1] <= 0xD7)) break;
                out[o++] = p[i++];
            }
        }
    }
    return o;
}

void strip_jpeg_stream(fz_context *ctx, pdf_document *doc, pdf_obj *image) {
    pdf_obj *filter = pdf_dict_get(ctx, image, PDF_NAME(Filter));
    pdf_obj *last = pdf_is_array(ctx, filter) ? pdf_array_get(ctx, filter, pdf_array_len(ctx, filter) - 1) : filter;
    if (!pdf_name_eq(ctx, last, PDF_NAME(DCTDecode)) && !pdf_name_eq(ctx, last, PDF_NAME(DCT))) return;

    fz_compressed_buffer *cb = pdf_load_compressed_stream(ctx, doc, pdf_to_num(ctx, image), 0);
    unsigned char *out = NULL;
    fz_buffer *clean = NULL;
    pdf_obj *parms = NULL;
    fz_var(out);
    fz_var(clean);
    fz_var(parms);
    fz_try(ctx) {
        unsigned char *data = NULL;
        size_t size = fz_buffer_storage(ctx, cb->buffer, &data);
        out = (unsigned char *)fz_malloc(ctx, size ? size : 1);
        size_t len = cb->params.type == FZ_IMAGE_JPEG ? jpeg_strip_metadata(data, size, out) : 0;
        if (len > 0 && len < size) {
            clean = fz_new_buffer_from_data(ctx, out, len);
            out = NULL;
            if (pdf_is_array(ctx, filter)) {
                pdf_obj *dp = pdf_dict_get(ctx, image, PDF_NAME(DecodeParms));
                parms = pdf_keep_obj(ctx, pdf_is_array(ctx, dp) ? pdf_array_get(ctx, dp, pdf_array_len(ctx, dp) - 1) : NULL);
                pdf_dict_put(ctx, image, PDF_NAME(Filter), PDF_NAME(DCTDecode));
                if (parms && !pdf_is_null(ctx, parms)) pdf_dict_put(ctx, image, PDF_NAME(DecodeParms), parms);
                else pdf_dict_del(ctx, image, PDF_NAME(DecodeParms));
            }
            pdf_update_stream(ctx, doc, image, clean, 1);
        }
    }
    fz_always(ctx) {
        pdf_drop_obj(ctx, parms);
        fz_drop_buffer(ctx, clean);
        fz_free(ctx, out);
        fz_drop_compressed_buffer(ctx, cb);
    }
    fz_catch(ctx) fz_rethrow(ctx);
}

void drop_image_metadata(fz_context *ctx, pdf_document *doc) {
    for (int num = 1; num < pdf_xref_len(ctx, doc); num++) {
        pdf_obj *image = NULL;
        fz_var(image);
        fz_try(ctx) {
            if (pdf_obj_num_is_stream(ctx, doc, num)) {
                image = pdf_new_indirect(ctx, doc, num, 0);
                if (pdf_name_eq(ctx, pdf_dict_get(ctx, image, PDF_NAME(Subtype)), PDF_NAME(Image))) {
                    pdf_dict_del(ctx, image, PDF_NAME(Metadata));
                    pdf_dict_dels(ctx, image, "PieceInfo");
                    strip_jpeg_stream(ctx, doc, image);
                }
            }
        }
        fz_always(ctx) pdf_drop_obj(ctx, image);
        fz_catch(ctx) fz_report_error(ctx);
    }
}

void drop_comment_authors(fz_context *ctx, pdf_document *doc) {
    int n = pdf_count_pages(ctx, doc);
    for (int p = 0; p < n; p++) {
        pdf_obj *annots = pdf_dict_get(ctx, pdf_lookup_page_obj(ctx, doc, p), PDF_NAME(Annots));
        for (int i = 0; i < pdf_array_len(ctx, annots); i++) {
            pdf_obj *a = pdf_array_get(ctx, annots, i);
            if (!is_one_of(pdf_to_name(ctx, pdf_dict_get(ctx, a, PDF_NAME(Subtype))),
                           { "Text", "FreeText", "Line", "Square", "Circle", "Polygon", "PolyLine", "Highlight",
                             "Underline", "Squiggly", "StrikeOut", "Stamp", "Caret", "Ink", "FileAttachment",
                             "Sound", "Redact", "Popup" }))
                continue;
            for (const char *key : { "T", "Subj", "M", "CreationDate" }) pdf_dict_dels(ctx, a, key);
        }
    }
}

void drop_keys_in(fz_context *ctx, pdf_obj *obj, std::initializer_list<const char *> keys, int depth) {
    if (depth > 32) return;
    if (pdf_is_dict(ctx, obj)) {
        for (const char *key : keys) pdf_dict_dels(ctx, obj, key);
        for (int i = 0; i < pdf_dict_len(ctx, obj); i++) {
            pdf_obj *v = pdf_dict_get_val(ctx, obj, i);
            if (!pdf_is_indirect(ctx, v)) drop_keys_in(ctx, v, keys, depth + 1);
        }
    } else if (pdf_is_array(ctx, obj)) {
        for (int i = 0; i < pdf_array_len(ctx, obj); i++) {
            pdf_obj *v = pdf_array_get(ctx, obj, i);
            if (!pdf_is_indirect(ctx, v)) drop_keys_in(ctx, v, keys, depth + 1);
        }
    }
}

void drop_keys_everywhere(fz_context *ctx, pdf_document *doc, std::initializer_list<const char *> keys,
                          bool skip_root) {
    int root_num = pdf_to_num(ctx, pdf_dict_get(ctx, pdf_trailer(ctx, doc), PDF_NAME(Root)));
    for (int num = 1; num < pdf_xref_len(ctx, doc); num++) {
        if (skip_root && num == root_num) continue;
        pdf_obj *ref = NULL;
        fz_var(ref);
        fz_try(ctx) {
            ref = pdf_new_indirect(ctx, doc, num, 0);
            drop_keys_in(ctx, pdf_resolve_indirect(ctx, ref), keys, 0);
        }
        fz_always(ctx) pdf_drop_obj(ctx, ref);
        fz_catch(ctx) fz_report_error(ctx);
    }
}

const int64_t REENCODE_MAX_PIXELS = 256LL * 1000 * 1000;

pdf_obj *last_filter(fz_context *ctx, pdf_obj *image) {
    pdf_obj *filter = pdf_dict_get(ctx, image, PDF_NAME(Filter));
    return pdf_is_array(ctx, filter) ? pdf_array_get(ctx, filter, pdf_array_len(ctx, filter) - 1) : filter;
}

void reencode_jbig2(fz_context *ctx, pdf_document *doc, pdf_obj *image) {
    int64_t w = pdf_dict_get_int(ctx, image, PDF_NAME(Width));
    int64_t h = pdf_dict_get_int(ctx, image, PDF_NAME(Height));
    if (w <= 0 || h <= 0 || w > REENCODE_MAX_PIXELS / h) fz_throw(ctx, FZ_ERROR_LIMIT, "image too large");
    fz_buffer *samples = NULL;
    fz_compressed_buffer *cb = NULL;
    fz_stream *stm = NULL;
    fz_var(samples); fz_var(cb); fz_var(stm);
    fz_try(ctx) {

        cb = pdf_load_compressed_stream(ctx, doc, pdf_to_num(ctx, image), (size_t)((w + 7) / 8 * h));
        if (cb->params.type != FZ_IMAGE_JBIG2) fz_throw(ctx, FZ_ERROR_FORMAT, "unexpected JBIG2 stream");
        size_t size = (size_t)((w + 7) / 8) * (size_t)h;
        stm = fz_open_image_decomp_stream_from_buffer(ctx, cb, NULL);
        samples = fz_read_all(ctx, stm, size);
        unsigned char *data = NULL;
        if (fz_buffer_storage(ctx, samples, &data) < size) fz_throw(ctx, FZ_ERROR_FORMAT, "truncated JBIG2 image");
        fz_resize_buffer(ctx, samples, size);
        pdf_dict_del(ctx, image, PDF_NAME(Filter));
        pdf_dict_del(ctx, image, PDF_NAME(DecodeParms));
        pdf_update_stream(ctx, doc, image, samples, 0);
    }
    fz_always(ctx) {
        fz_drop_stream(ctx, stm);
        fz_drop_compressed_buffer(ctx, cb);
        fz_drop_buffer(ctx, samples);
    }
    fz_catch(ctx) fz_rethrow(ctx);
}

void reencode_jpx(fz_context *ctx, pdf_document *doc, pdf_obj *image) {
    int64_t w = pdf_dict_get_int(ctx, image, PDF_NAME(Width));
    int64_t h = pdf_dict_get_int(ctx, image, PDF_NAME(Height));
    if (w <= 0 || h <= 0 || w > REENCODE_MAX_PIXELS / h) fz_throw(ctx, FZ_ERROR_LIMIT, "image too large");
    if (pdf_is_array(ctx, pdf_dict_get(ctx, image, PDF_NAME(Mask)))) fz_throw(ctx, FZ_ERROR_UNSUPPORTED, "colour key mask");
    pdf_obj *cs_obj = pdf_dict_get(ctx, image, PDF_NAME(ColorSpace));
    pdf_obj *cs_family = pdf_is_array(ctx, cs_obj) ? pdf_array_get(ctx, cs_obj, 0) : cs_obj;
    const char *family = pdf_to_name(ctx, cs_family);
    if (is_one_of(family, { "Indexed", "Separation", "DeviceN", "Pattern", "Lab" }))
        fz_throw(ctx, FZ_ERROR_UNSUPPORTED, "unsupported colour space");
    int smask_in_data = pdf_dict_get_int(ctx, image, PDF_NAME(SMaskInData));

    fz_compressed_buffer *cb = NULL;
    fz_pixmap *pix = NULL;
    fz_buffer *color = NULL, *alpha = NULL;
    pdf_obj *smask = NULL, *smask_dict = NULL;
    fz_colorspace *dict_cs = NULL;
    unsigned char *color_data = NULL, *alpha_data = NULL;
    fz_var(dict_cs); fz_var(color_data); fz_var(alpha_data);
    fz_var(cb); fz_var(pix); fz_var(color); fz_var(alpha); fz_var(smask); fz_var(smask_dict);
    fz_try(ctx) {
        cb = pdf_load_compressed_stream(ctx, doc, pdf_to_num(ctx, image), 0);
        unsigned char *data = NULL;
        size_t size = fz_buffer_storage(ctx, cb->buffer, &data);
        pix = fz_load_jpx(ctx, data, size, NULL);
        if (pix->w != w || pix->h != h) fz_throw(ctx, FZ_ERROR_FORMAT, "image size does not match");
        int colors = pix->n - pix->s - pix->alpha;
        if (pix->s || (colors != 1 && colors != 3 && colors != 4)) fz_throw(ctx, FZ_ERROR_UNSUPPORTED, "unsupported components");
        if (cs_obj) {
            dict_cs = pdf_load_colorspace(ctx, cs_obj);
            if (fz_colorspace_n(ctx, dict_cs) != colors) fz_throw(ctx, FZ_ERROR_UNSUPPORTED, "colour space does not match");
        }
        size_t area = (size_t)w * (size_t)h;
        color_data = (unsigned char *)fz_malloc(ctx, area * colors);
        if (pix->alpha && smask_in_data) alpha_data = (unsigned char *)fz_malloc(ctx, area);
        unsigned char *out = color_data, *out_a = alpha_data;
        for (int y = 0; y < pix->h; y++) {
            const unsigned char *px = pix->samples + y * pix->stride;
            for (int x = 0; x < pix->w; x++, px += pix->n) {
                int av = pix->alpha ? px[colors] : 255;
                for (int c = 0; c < colors; c++) {

                    int v = av == 255 || av == 0 ? px[c] : (px[c] * 255 + av / 2) / av;
                    *out++ = (unsigned char)(v > 255 ? 255 : v);
                }
                if (out_a) *out_a++ = (unsigned char)av;
            }
        }

        color = fz_new_buffer_from_data(ctx, color_data, area * colors);
        color_data = NULL;
        if (alpha_data) {
            alpha = fz_new_buffer_from_data(ctx, alpha_data, area);
            alpha_data = NULL;
        }
        if (alpha) {
            smask_dict = pdf_new_dict(ctx, doc, 5);
            pdf_dict_put(ctx, smask_dict, PDF_NAME(Type), PDF_NAME(XObject));
            pdf_dict_put(ctx, smask_dict, PDF_NAME(Subtype), PDF_NAME(Image));
            pdf_dict_put_int(ctx, smask_dict, PDF_NAME(Width), w);
            pdf_dict_put_int(ctx, smask_dict, PDF_NAME(Height), h);
            pdf_dict_put_int(ctx, smask_dict, PDF_NAME(BitsPerComponent), 8);
            pdf_dict_put(ctx, smask_dict, PDF_NAME(ColorSpace), PDF_NAME(DeviceGray));
            smask = pdf_add_stream(ctx, doc, alpha, smask_dict, 0);
            pdf_dict_put(ctx, image, PDF_NAME(SMask), smask);
        }
        pdf_dict_del(ctx, image, PDF_NAME(SMaskInData));

        if (!pdf_dict_get_bool(ctx, image, PDF_NAME(ImageMask))) pdf_dict_del(ctx, image, PDF_NAME(Decode));
        pdf_dict_del(ctx, image, PDF_NAME(Filter));
        pdf_dict_del(ctx, image, PDF_NAME(DecodeParms));
        pdf_dict_put_int(ctx, image, PDF_NAME(BitsPerComponent), 8);

        if (!cs_obj)
            pdf_dict_put(ctx, image, PDF_NAME(ColorSpace),
                         colors == 1 ? PDF_NAME(DeviceGray) : colors == 3 ? PDF_NAME(DeviceRGB) : PDF_NAME(DeviceCMYK));
        pdf_update_stream(ctx, doc, image, color, 0);
    }
    fz_always(ctx) {
        pdf_drop_obj(ctx, smask);
        pdf_drop_obj(ctx, smask_dict);
        fz_drop_buffer(ctx, alpha);
        fz_drop_buffer(ctx, color);
        fz_drop_pixmap(ctx, pix);
        fz_drop_colorspace(ctx, dict_cs);
        fz_free(ctx, color_data);
        fz_free(ctx, alpha_data);
        fz_drop_compressed_buffer(ctx, cb);
    }
    fz_catch(ctx) fz_rethrow(ctx);
}

void reencode_images(fz_context *ctx, pdf_document *doc, OptimizeNotes *notes) {
    int len = pdf_xref_len(ctx, doc);
    for (int num = 1; num < len; num++) {
        pdf_obj *image = NULL;
        fz_var(image);
        fz_try(ctx) {
            if (pdf_obj_num_is_stream(ctx, doc, num)) {
                image = pdf_new_indirect(ctx, doc, num, 0);
                pdf_obj *f = last_filter(ctx, image);
                if (pdf_name_eq(ctx, f, PDF_NAME(JBIG2Decode))
                    && pdf_name_eq(ctx, pdf_dict_get(ctx, image, PDF_NAME(Subtype)), PDF_NAME(Image)))
                    reencode_jbig2(ctx, doc, image);
                else if (pdf_name_eq(ctx, f, PDF_NAME(JPXDecode))
                    && pdf_name_eq(ctx, pdf_dict_get(ctx, image, PDF_NAME(Subtype)), PDF_NAME(Image)))
                    reencode_jpx(ctx, doc, image);
            }
        }
        fz_always(ctx) pdf_drop_obj(ctx, image);
        fz_catch(ctx) {
            fz_report_error(ctx);
            if (notes) notes->images_not_reencoded++;
        }
    }
}

void rewrite_images(fz_context *ctx, pdf_document *doc, int preset) {
    int dpi, quality;
    optimize_image_preset_values(preset, &dpi, &quality);
    char q[8];
    snprintf(q, sizeof q, "%d", quality);
    int threshold = dpi * 3 / 2;

    pdf_image_rewriter_options io;
    memset(&io, 0, sizeof io);
    io.color_lossy_image_subsample_method = FZ_SUBSAMPLE_BICUBIC;
    io.color_lossless_image_subsample_method = FZ_SUBSAMPLE_BICUBIC;
    io.color_lossy_image_subsample_threshold = threshold;
    io.color_lossy_image_subsample_to = dpi;
    io.color_lossless_image_subsample_threshold = threshold;
    io.color_lossless_image_subsample_to = dpi;
    io.color_lossy_image_recompress_method = FZ_RECOMPRESS_JPEG;
    io.color_lossy_image_recompress_quality = q;

    io.color_lossless_image_recompress_method = FZ_RECOMPRESS_SAME;
    io.gray_lossy_image_subsample_method = FZ_SUBSAMPLE_BICUBIC;
    io.gray_lossless_image_subsample_method = FZ_SUBSAMPLE_BICUBIC;
    io.gray_lossy_image_subsample_threshold = threshold;
    io.gray_lossy_image_subsample_to = dpi;
    io.gray_lossless_image_subsample_threshold = threshold;
    io.gray_lossless_image_subsample_to = dpi;
    io.gray_lossy_image_recompress_method = FZ_RECOMPRESS_JPEG;
    io.gray_lossy_image_recompress_quality = q;
    io.gray_lossless_image_recompress_method = FZ_RECOMPRESS_SAME;
    io.bitonal_image_recompress_method = FZ_RECOMPRESS_NEVER;
    io.recompress_when = FZ_RECOMPRESS_WHEN_SMALLER;
    pdf_rewrite_images(ctx, doc, &io);
}

const double RASTER_MAX_PIXELS = 64.0e6;

bool pixmap_is_gray(fz_context *ctx, fz_pixmap *pix) {
    int n = fz_pixmap_components(ctx, pix);
    if (n < 3) return true;
    int w = fz_pixmap_width(ctx, pix), h = fz_pixmap_height(ctx, pix);
    ptrdiff_t stride = fz_pixmap_stride(ctx, pix);
    const unsigned char *s = fz_pixmap_samples(ctx, pix);
    for (int y = 0; y < h; y++) {
        const unsigned char *p = s + y * stride;
        for (int x = 0; x < w; x++, p += n)
            if (p[0] != p[1] || p[1] != p[2]) return false;
    }
    return true;
}

void rasterize_page(fz_context *ctx, pdf_document *doc, int p, int dpi, int quality) {
    pdf_page *page = NULL;
    fz_pixmap *pix = NULL;
    fz_buffer *jpg = NULL, *content = NULL;
    fz_image *img = NULL;
    pdf_obj *imgobj = NULL, *res = NULL, *contents = NULL;
    fz_var(page); fz_var(pix); fz_var(jpg); fz_var(content); fz_var(img);
    fz_var(imgobj); fz_var(res); fz_var(contents);
    fz_try(ctx) {
        page = page_load_pdf(ctx, doc, p);
        pdf_update_page(ctx, page);
        fz_rect b = fz_bound_page(ctx, &page->super);
        double w_pt = b.x1 - b.x0, h_pt = b.y1 - b.y0;
        double scale = dpi / 72.0;
        double px = w_pt * scale * h_pt * scale;
        if (px > RASTER_MAX_PIXELS) scale *= sqrt(RASTER_MAX_PIXELS / px);
        pix = fz_new_pixmap_from_page(ctx, &page->super, fz_scale((float)scale, (float)scale), fz_device_rgb(ctx), 0);
        if (pixmap_is_gray(ctx, pix)) {
            fz_pixmap *gray = fz_convert_pixmap(ctx, pix, fz_device_gray(ctx), NULL, NULL, fz_default_color_params, 0);
            fz_drop_pixmap(ctx, pix);
            pix = gray;
        }
        jpg = fz_new_buffer_from_pixmap_as_jpeg(ctx, pix, fz_default_color_params, quality, 0);
        fz_drop_pixmap(ctx, pix);
        pix = NULL;
        img = fz_new_image_from_buffer(ctx, jpg);
        imgobj = pdf_add_image(ctx, doc, img);

        fz_rect mediabox;
        fz_matrix page_ctm;
        pdf_page_transform(ctx, page, &mediabox, &page_ctm);
        fz_matrix vis = fz_make_matrix((float)w_pt, 0, 0, (float)-h_pt, b.x0, b.y1);
        fz_matrix m = fz_concat(vis, fz_invert_matrix(page_ctm));
        content = fz_new_buffer(ctx, 96);

        fz_append_printf(ctx, content, "q %g %g %g %g %g %g cm /PVPage Do Q\n", m.a, m.b, m.c, m.d, m.e, m.f);
        contents = pdf_add_stream(ctx, doc, content, NULL, 0);
        res = pdf_new_dict(ctx, doc, 1);
        pdf_obj *xobj = pdf_dict_put_dict(ctx, res, PDF_NAME(XObject), 1);
        pdf_dict_puts(ctx, xobj, "PVPage", imgobj);

        pdf_obj *pobj = page->obj;
        pdf_dict_put(ctx, pobj, PDF_NAME(Contents), contents);
        pdf_dict_put(ctx, pobj, PDF_NAME(Resources), res);
        pdf_dict_del(ctx, pobj, PDF_NAME(Annots));
        pdf_dict_del(ctx, pobj, PDF_NAME(StructParents));
        pdf_dict_del(ctx, pobj, PDF_NAME(Group));
    }
    fz_always(ctx) {
        pdf_drop_obj(ctx, contents);
        pdf_drop_obj(ctx, res);
        pdf_drop_obj(ctx, imgobj);
        fz_drop_image(ctx, img);
        fz_drop_buffer(ctx, content);
        fz_drop_buffer(ctx, jpg);
        fz_drop_pixmap(ctx, pix);
        fz_drop_page(ctx, page ? &page->super : NULL);
    }
    fz_catch(ctx) fz_rethrow(ctx);
}

void drop_inherited_resources(fz_context *ctx, SeenSet &seen, pdf_obj *node, int depth) {
    if (depth > 64 || !pdf_is_dict(ctx, node) || seen_before(ctx, seen, node)) return;
    pdf_obj *kids = pdf_dict_get(ctx, node, PDF_NAME(Kids));
    if (!pdf_is_array(ctx, kids)) return;
    pdf_dict_del(ctx, node, PDF_NAME(Resources));
    for (int i = 0; i < pdf_array_len(ctx, kids); i++) drop_inherited_resources(ctx, seen, pdf_array_get(ctx, kids, i), depth + 1);
}

void rasterize_pages(fz_context *ctx, pdf_document *doc, pdf_obj *root, int preset) {
    int dpi, quality;
    optimize_image_preset_values(preset, &dpi, &quality);
    int n = pdf_count_pages(ctx, doc);
    for (int p = 0; p < n; p++) rasterize_page(ctx, doc, p, dpi, quality);
    SeenSet seen;
    drop_inherited_resources(ctx, seen, pdf_dict_get(ctx, root, PDF_NAME(Pages)), 0);

    pdf_dict_del(ctx, root, PDF_NAME(AcroForm));
    pdf_dict_dels(ctx, root, "Perms");
    drop_structure(ctx, doc, root);
}

}

void pdf_optimize_apply(fz_context *ctx, pdf_document *doc, const OptimizeOptions *o) {
    pdf_optimize_apply_ex(ctx, doc, o, NULL);
}

void pdf_optimize_apply_ex(fz_context *ctx, pdf_document *doc, const OptimizeOptions *o, OptimizeNotes *notes) {
    if (notes) {
        memset(notes, 0, sizeof *notes);

        notes->was_repaired = pdf_was_repaired(ctx, doc);
        notes->old_versions = pdf_count_versions(ctx, doc) - 1;
        if (notes->old_versions < 0) notes->old_versions = 0;
    }
    pdf_obj *root = pdf_dict_get(ctx, pdf_trailer(ctx, doc), PDF_NAME(Root));
    int mask = action_mask(o);
    if (mask) drop_actions(ctx, doc, root, mask);
    if (o->drop_javascript || o->drop_xfa) drop_xfa(ctx, root, o->drop_xfa != 0, notes);
    if (o->drop_attachment_annots || o->drop_multimedia)
        drop_annotations(ctx, doc, o->drop_attachment_annots != 0, o->drop_multimedia != 0);

    if (o->drop_associated_files) drop_keys_everywhere(ctx, doc, { "AF" }, true);
    if (o->drop_comment_authors) drop_comment_authors(ctx, doc);
    if (o->drop_private_data) {

        drop_keys_everywhere(ctx, doc, { "PieceInfo", "LastModified", "Metadata" }, true);
        pdf_dict_dels(ctx, root, "PieceInfo");
    }
    if (o->drop_info) {

        pdf_obj *trailer = pdf_trailer(ctx, doc);
        if (pdf_dict_get(ctx, trailer, PDF_NAME(Info))) {
            pdf_obj *copy = pdf_copy_dict(ctx, trailer);
            fz_try(ctx) {
                pdf_dict_del(ctx, copy, PDF_NAME(Info));
                pdf_set_trailer(ctx, doc, copy);
            }
            fz_always(ctx) {
                pdf_drop_obj(ctx, copy);
            }
            fz_catch(ctx) {
                fz_rethrow(ctx);
            }
        }

        pdf_dict_del(ctx, root, PDF_NAME(Info));
    }
    if (o->drop_metadata) pdf_dict_del(ctx, root, PDF_NAME(Metadata));
    if (o->drop_thumbnails) drop_thumbnails(ctx, doc);
    if (o->drop_structure) drop_structure(ctx, doc, root);
    if (o->drop_attachments) drop_attachments(ctx, root);
    if (o->rasterize) {

        rasterize_pages(ctx, doc, root, o->raster_preset);
    } else {

        if (o->subset_fonts) pdf_subset_fonts(ctx, doc, 0, NULL);
        if (o->images) rewrite_images(ctx, doc, o->image_preset);
    }

    if (o->reencode_images && !o->rasterize) reencode_images(ctx, doc, notes);

    if (o->drop_image_metadata) drop_image_metadata(ctx, doc);
}

pdf_write_options pdf_optimize_write_options(const OptimizeOptions *o) {
    pdf_write_options w = pdf_default_write_options;
    w.do_incremental = 0;

    w.do_garbage = (o->remove_unused || o->rasterize) ? 4 : optimize_options_removes_content(o) ? 1 : 0;
    w.do_compress = o->compress_streams ? 1 : 0;
    w.do_compress_images = o->compress_streams ? 1 : 0;
    w.do_compress_fonts = o->compress_streams ? 1 : 0;
    w.do_use_objstms = o->object_streams ? 1 : 0;
    w.do_clean = o->clean_content ? 1 : 0;

    w.do_preserve_metadata = 1;
    return w;
}

void pdf_optimize_save(fz_context *ctx, pdf_document *doc, const OptimizeOptions *o, const char *path) {
    pdf_optimize_apply(ctx, doc, o);
    pdf_write_options w = pdf_optimize_write_options(o);
    pdf_save_document(ctx, doc, path, &w);
}
