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
#include "../core/exif_reader.h"
#include "page_load.h"

typedef struct {
    fz_device super;
    GArray *rects;
} ImageRectDevice;

static void image_rect_device_fill_image(fz_context *ctx, fz_device *dev, fz_image *img,
                                          fz_matrix ctm, float alpha, fz_color_params cp) {
    (void)ctx; (void)img; (void)alpha; (void)cp;
    fz_rect r = fz_transform_rect(fz_unit_rect, ctm);
    g_array_append_val(((ImageRectDevice *)dev)->rects, r);
}

static void image_rect_device_drop(fz_context *ctx, fz_device *dev) {
    (void)ctx;
    g_array_free(((ImageRectDevice *)dev)->rects, TRUE);
}

void worker_do_image_rects(int doc_id, int page_no) {
    Result *r = g_new0(Result, 1);
    r->type = RESULT_IMAGE_RECTS;
    r->doc_id = doc_id;
    r->page_no = page_no;

    fz_document *doc = worker_lookup_doc(doc_id);
    if (!doc) { post_result(r); return; }

    fz_page *page = NULL;
    ImageRectDevice *dev = NULL;

    fz_var(page);
    fz_var(dev);

    fz_try(g_ctx) {
        page = page_load(g_ctx, doc, page_no);

        dev = (ImageRectDevice *)fz_new_device_of_size(g_ctx, sizeof(ImageRectDevice));
        dev->super.fill_image = image_rect_device_fill_image;
        dev->super.drop_device = image_rect_device_drop;
        dev->rects = g_array_new(FALSE, FALSE, sizeof(fz_rect));
        worker_run_page_limited(page, (fz_device *)dev);
        fz_close_device(g_ctx, (fz_device *)dev);

        if (dev->rects->len > 0) {
            r->image_rect_count = (int)dev->rects->len;
            r->image_rects = g_new(double, dev->rects->len * 4);
            for (guint k = 0; k < dev->rects->len; k++) {
                fz_rect rect = g_array_index(dev->rects, fz_rect, k);
                r->image_rects[k * 4 + 0] = rect.x0;
                r->image_rects[k * 4 + 1] = rect.y0;
                r->image_rects[k * 4 + 2] = rect.x1;
                r->image_rects[k * 4 + 3] = rect.y1;
            }
        }
    }
    fz_always(g_ctx) {
        fz_drop_device(g_ctx, (fz_device *)dev);
        fz_drop_page(g_ctx, page);
    }
    fz_catch(g_ctx) {

    }

    post_result(r);
}

typedef struct {
    fz_device super;
    int target_index;
    int seen;
    fz_image *found;
} ImageExtractDevice;

static void image_extract_device_fill_image(fz_context *ctx, fz_device *dev, fz_image *img,
                                             fz_matrix ctm, float alpha, fz_color_params cp) {
    (void)ctm; (void)alpha; (void)cp;
    ImageExtractDevice *d = (ImageExtractDevice *)dev;
    if (d->seen == d->target_index && !d->found)
        d->found = fz_keep_image(ctx, img);
    d->seen++;
}

void worker_do_extract_image(int doc_id, int page_no, int image_index, gboolean to_clipboard) {
    Result *r = g_new0(Result, 1);
    r->type = RESULT_IMAGE_DATA;
    r->doc_id = doc_id;
    r->page_no = page_no;
    r->image_index = image_index;
    r->image_to_clipboard = to_clipboard;

    fz_document *doc = worker_lookup_doc(doc_id);
    if (!doc) { post_result(r); return; }

    fz_page *page = NULL;
    ImageExtractDevice *dev = NULL;
    fz_buffer *png = NULL;
    fz_var(page);
    fz_var(dev);
    fz_var(png);

    fz_try(g_ctx) {
        page = page_load(g_ctx, doc, page_no);
        dev = (ImageExtractDevice *)fz_new_device_of_size(g_ctx, sizeof(ImageExtractDevice));
        dev->super.fill_image = image_extract_device_fill_image;
        dev->target_index = image_index;
        worker_run_page_limited(page, (fz_device *)dev);
        fz_close_device(g_ctx, (fz_device *)dev);

        if (dev->found) {
            png = fz_new_buffer_from_image_as_png(g_ctx, dev->found, fz_default_color_params);
            unsigned char *data = NULL;
            size_t size = fz_buffer_storage(g_ctx, png, &data);
            r->image_png_data = (guint8 *)g_memdup2(data, size);
            r->image_png_size = size;
        } else {
            r->error = g_strdup(_("Image not found"));
        }
    }
    fz_always(g_ctx) {
        fz_drop_buffer(g_ctx, png);
        if (dev && dev->found) fz_drop_image(g_ctx, dev->found);
        fz_drop_device(g_ctx, (fz_device *)dev);
        fz_drop_page(g_ctx, page);
    }
    fz_catch(g_ctx) {
        r->error = g_strdup(fz_caught_message(g_ctx));
    }

    post_result(r);
}

void worker_do_extract_exif(int doc_id, int page_no, int image_index) {
    LOG_WORKER("EXTRACT_EXIF: doc=%d page=%d index=%d", doc_id, page_no, image_index);
    Result *r = g_new0(Result, 1);
    r->type = RESULT_EXIF_DATA;
    r->doc_id = doc_id;
    r->page_no = page_no;
    r->image_index = image_index;

    fz_document *doc = worker_lookup_doc(doc_id);
    if (!doc) { post_result(r); return; }

    fz_page *page = NULL;
    ImageExtractDevice *dev = NULL;
    GPtrArray *labels = g_ptr_array_new_with_free_func(g_free);
    GPtrArray *values = g_ptr_array_new_with_free_func(g_free);
    fz_var(page);
    fz_var(dev);

    fz_try(g_ctx) {
        page = page_load(g_ctx, doc, page_no);
        dev = (ImageExtractDevice *)fz_new_device_of_size(g_ctx, sizeof(ImageExtractDevice));
        dev->super.fill_image = image_extract_device_fill_image;
        dev->target_index = image_index;
        worker_run_page_limited(page, (fz_device *)dev);
        fz_close_device(g_ctx, (fz_device *)dev);

        if (dev->found) {
            fz_image *img = dev->found;

            g_ptr_array_add(labels, g_strdup(_("Width")));
            g_ptr_array_add(values, g_strdup_printf("%d px", img->w));
            g_ptr_array_add(labels, g_strdup(_("Height")));
            g_ptr_array_add(values, g_strdup_printf("%d px", img->h));
            int xres = 0, yres = 0;
            fz_image_resolution(img, &xres, &yres);
            if (xres > 0 && yres > 0) {
                g_ptr_array_add(labels, g_strdup(_("Resolution")));
                g_ptr_array_add(values, g_strdup_printf("%d x %d dpi", xres, yres));
            }
            g_ptr_array_add(labels, g_strdup(_("Bits per component")));
            g_ptr_array_add(values, g_strdup_printf("%u", (unsigned)img->bpc));

            fz_compressed_buffer *cbuf = fz_compressed_image_buffer(g_ctx, img);
            gboolean has_exif = FALSE;
            if (cbuf && cbuf->params.type == FZ_IMAGE_JPEG && cbuf->buffer) {
                unsigned char *data = NULL;
                size_t size = fz_buffer_storage(g_ctx, cbuf->buffer, &data);
                has_exif = exif_parse_jpeg((const guint8 *)data, size, labels, values);
            }
            if (!has_exif) {
                g_ptr_array_add(labels, g_strdup(_("Exif data")));
                g_ptr_array_add(values, g_strdup((cbuf && cbuf->params.type == FZ_IMAGE_JPEG)
                    ? _("No Exif data embedded in this image")
                    : _("No Exif data available (the image is not in JPEG format)")));
            }
        } else {
            r->error = g_strdup(_("Image not found"));
        }
    }
    fz_always(g_ctx) {
        if (dev && dev->found) fz_drop_image(g_ctx, dev->found);
        fz_drop_device(g_ctx, (fz_device *)dev);
        fz_drop_page(g_ctx, page);
    }
    fz_catch(g_ctx) {
        r->error = g_strdup(fz_caught_message(g_ctx));
    }

    r->exif_count = (int)labels->len;
    r->exif_labels = (char **)g_ptr_array_free(labels, FALSE);
    r->exif_values = (char **)g_ptr_array_free(values, FALSE);

    post_result(r);
}

static const struct { const char *label; const char *key; } METADATA_KEYS[] = {
    { "Format", "format" },
    { "Encryption", "encryption" },
    { "Title", "info:Title" },
    { "Author", "info:Author" },
    { "Subject", "info:Subject" },
    { "Keywords", "info:Keywords" },
    { "Creator application", "info:Creator" },
    { "PDF Producer", "info:Producer" },
    { "Creation date", "info:CreationDate" },
    { "Modification date", "info:ModDate" },
};
#define METADATA_KEY_COUNT (int)(sizeof(METADATA_KEYS) / sizeof(METADATA_KEYS[0]))

static const char *const MONTH_NAMES[] = {
    "January", "February", "March", "April", "May", "June",
    "July", "August", "September", "October", "November", "December"
};

static char *format_pdf_date_human(const char *raw) {
    if (!raw || !*raw) return NULL;
    const char *s = raw;
    if (s[0] == 'D' && s[1] == ':') s += 2;

    int year = 0, month = 1, day = 1, hour = 0, minute = 0, second = 0;
    int n = sscanf(s, "%4d%2d%2d%2d%2d%2d", &year, &month, &day, &hour, &minute, &second);
    if (n < 1 || year < 1 || month < 1 || month > 12 || day < 1 || day > 31) return NULL;

    if (n >= 5) {
        return g_strdup_printf("%d %s %04d, %02d:%02d", day, _(MONTH_NAMES[month - 1]), year, hour, minute);
    }
    return g_strdup_printf("%d %s %04d", day, _(MONTH_NAMES[month - 1]), year);
}

static char *format_pdf_version(int v) {
    if (v == 20) return g_strdup("2.0 (ISO 32000-2)");
    if (v >= 10) return g_strdup_printf("%d.%d", v / 10, v % 10);
    return NULL;
}

void worker_do_metadata(int doc_id) {
    LOG_WORKER("METADATA: doc=%d", doc_id);
    Result *r = g_new0(Result, 1);
    r->type = RESULT_METADATA;
    r->doc_id = doc_id;

    fz_document *doc = worker_lookup_doc(doc_id);
    if (!doc) { post_result(r); return; }

    r->meta_labels = g_new0(char *, METADATA_KEY_COUNT + 4);
    r->meta_values = g_new0(char *, METADATA_KEY_COUNT + 4);
    int n = 0;
    for (int i = 0; i < METADATA_KEY_COUNT; i++) {
        char buf[512];
        volatile int found = -1;
        fz_try(g_ctx) {
            found = fz_lookup_metadata(g_ctx, doc, METADATA_KEYS[i].key, buf, sizeof(buf));
        }
        fz_catch(g_ctx) { found = -1; }
        if (found > 0) {
            const char *key = METADATA_KEYS[i].key;
            char *human = NULL;
            if (strcmp(key, "info:CreationDate") == 0 || strcmp(key, "info:ModDate") == 0) {
                human = format_pdf_date_human(buf);
            }
            r->meta_labels[n] = g_strdup(_(METADATA_KEYS[i].label));
            r->meta_values[n] = human ? human : g_strdup(buf);
            n++;
        }
    }

    pdf_document *pdfdoc = pdf_specifics(g_ctx, doc);
    if (pdfdoc) {
        char *version = format_pdf_version(pdfdoc->version);
        if (version) {
            r->meta_labels[n] = g_strdup(_("PDF version"));
            r->meta_values[n] = version;
            n++;
        }

        GPtrArray *conformances = g_ptr_array_new_with_free_func(g_free);
        volatile int tagged = 0;
        fz_try(g_ctx) {
            pdf_obj *root = pdf_dict_gets(g_ctx, pdf_trailer(g_ctx, pdfdoc), "Root");
            pdf_obj *markinfo = pdf_dict_gets(g_ctx, root, "MarkInfo");
            tagged = markinfo && pdf_to_bool(g_ctx, pdf_dict_gets(g_ctx, markinfo, "Marked"));
            pdf_obj *intents = pdf_dict_gets(g_ctx, root, "OutputIntents");
            int count = pdf_array_len(g_ctx, intents);
            for (int i = 0; i < count; i++) {
                pdf_obj *subtype = pdf_dict_gets(g_ctx, pdf_array_get(g_ctx, intents, i), "S");
                const char *name = pdf_is_name(g_ctx, subtype) ? pdf_to_name(g_ctx, subtype) : NULL;
                if (!name) continue;
                if (strcmp(name, "GTS_PDFA1") == 0) g_ptr_array_add(conformances, g_strdup("PDF/A (ISO 19005)"));
                else if (strcmp(name, "GTS_PDFX") == 0) g_ptr_array_add(conformances, g_strdup("PDF/X (ISO 15930)"));
                else if (strcmp(name, "GTS_PDFE1") == 0) g_ptr_array_add(conformances, g_strdup("PDF/E (ISO 24517)"));
            }
        }
        fz_catch(g_ctx) {   }

        GString *joined = g_string_new(NULL);
        for (guint i = 0; i < conformances->len; i++) {
            if (i > 0) g_string_append(joined, ", ");
            g_string_append(joined, (const char *)conformances->pdata[i]);
        }
        if (conformances->len == 0) g_string_assign(joined, _("None"));
        g_ptr_array_free(conformances, TRUE);

        r->meta_labels[n] = g_strdup(_("PDF conformance"));
        r->meta_values[n] = g_string_free(joined, FALSE);
        n++;

        r->meta_labels[n] = g_strdup(_("Tagged PDF"));
        r->meta_values[n] = g_strdup(tagged ? _("Yes") : _("No"));
        n++;

        volatile int linearized = 0;
        fz_try(g_ctx) { linearized = pdf_doc_was_linearized(g_ctx, pdfdoc); }
        fz_catch(g_ctx) { linearized = 0; }
        r->meta_labels[n] = g_strdup(_("Fast Web View"));
        r->meta_values[n] = g_strdup(linearized ? _("Yes") : _("No"));
        n++;
    }

    r->meta_count = n;

    post_result(r);
}
