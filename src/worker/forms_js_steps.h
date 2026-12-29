#ifndef FORMS_JS_STEPS_H
#define FORMS_JS_STEPS_H

#include <glib.h>
#include <string.h>
#include <mupdf/fitz.h>
#include <mupdf/pdf.h>
#include "../core/types.h"
#include "page_load.h"

#ifndef LOG_WORKER
#error "forms_js_steps.h: define LOG_WORKER (../core/app_log.h) before including it"
#endif

static inline gboolean forms_js_resync_field(fz_context *ctx, pdf_document *pdoc, const FormFieldEdit *e) {
    volatile gboolean ok = TRUE;
    pdf_page *ppage = NULL;
    fz_var(ppage);
    fz_try(ctx) {
        ppage = page_load_pdf(ctx, pdoc, e->page_no);
        pdf_annot *widget = pdf_first_widget(ctx, ppage);
        for (int k = 0; widget && k < e->field_index; k++) widget = pdf_next_widget(ctx, widget);
        if (widget) pdf_set_field_value(ctx, pdoc, pdf_annot_obj(ctx, widget), e->value, 1);
    }
    fz_always(ctx) {
        fz_drop_page(ctx, (fz_page *)ppage);
    }
    fz_catch(ctx) {
        ok = FALSE;
        LOG_WORKER("form js: resync field (page %d idx %d) failed: %s",
                   e->page_no, e->field_index, fz_caught_message(ctx));
    }
    return ok;
}

static inline gboolean forms_js_validate_target(fz_context *ctx, pdf_document *pdoc,
                                                int target_page_no, int target_field_index,
                                                const char *proposed_value,
                                                gboolean *rejected, char **corrected) {
    volatile gboolean ok = TRUE;
    pdf_page *vpage = NULL;
    char *newvalue = NULL;
    fz_var(vpage);
    fz_var(newvalue);
    fz_try(ctx) {
        vpage = page_load_pdf(ctx, pdoc, target_page_no);
        pdf_annot *widget = pdf_first_widget(ctx, vpage);
        for (int k = 0; widget && k < target_field_index; k++) widget = pdf_next_widget(ctx, widget);
        if (widget && proposed_value) {
            pdf_obj *field = pdf_annot_obj(ctx, widget);
            int accept = pdf_field_event_validate(ctx, pdoc, field, proposed_value, &newvalue);
            if (!accept) {
                *rejected = TRUE;
            } else if (newvalue) {
                *corrected = g_strdup(newvalue);
            }
        }
    }
    fz_always(ctx) {

        if (newvalue) fz_free(ctx, newvalue);
        fz_drop_page(ctx, (fz_page *)vpage);
    }
    fz_catch(ctx) {

        ok = FALSE;
        LOG_WORKER("form js: validate failed (page %d idx %d): %s",
                   target_page_no, target_field_index, fz_caught_message(ctx));
    }
    return ok;
}

static inline gboolean forms_js_snapshot_page(fz_context *ctx, pdf_document *pdoc, int pg, GHashTable *before) {
    volatile gboolean ok = TRUE;
    pdf_page *ppage = NULL;
    fz_var(ppage);
    fz_try(ctx) {
        ppage = page_load_pdf(ctx, pdoc, pg);
        volatile int idx = 0;
        for (pdf_annot *w = pdf_first_widget(ctx, ppage); w; w = pdf_next_widget(ctx, w), idx++) {
            const char *v = pdf_field_value(ctx, pdf_annot_obj(ctx, w));
            gint64 *key = g_new(gint64, 1);
            *key = ((gint64)pg << 32) | (guint32)idx;
            g_hash_table_replace(before, key, g_strdup(v ? v : ""));
        }
    }
    fz_always(ctx) {
        fz_drop_page(ctx, (fz_page *)ppage);
    }
    fz_catch(ctx) {
        ok = FALSE;
        LOG_WORKER("form js: calculate snapshot page %d failed: %s", pg, fz_caught_message(ctx));
    }
    return ok;
}

static inline gboolean forms_js_diff_page(fz_context *ctx, pdf_document *pdoc, int pg, GHashTable *before,
                                          int js_target_page_no, int js_target_field_index, GPtrArray *changed) {
    volatile gboolean ok = TRUE;
    pdf_page *ppage = NULL;
    fz_var(ppage);
    fz_try(ctx) {
        ppage = page_load_pdf(ctx, pdoc, pg);
        volatile int idx = 0;
        for (pdf_annot * volatile w = pdf_first_widget(ctx, ppage); w; w = pdf_next_widget(ctx, w), idx++) {
            pdf_obj *field = pdf_annot_obj(ctx, w);
            const char *v = pdf_field_value(ctx, field);
            gint64 key = ((gint64)pg << 32) | (guint32)idx;
            const char *before_v = (const char *)g_hash_table_lookup(before, &key);

            gboolean is_target = (pg == js_target_page_no && idx == js_target_field_index);
            if (!is_target && before_v && v && strcmp(before_v, v) != 0) {
                char * volatile display = NULL;
                fz_try(ctx) { display = pdf_field_event_format(ctx, pdoc, field); }
                fz_catch(ctx) { display = NULL; }
                FormFieldEdit *out = g_new0(FormFieldEdit, 1);
                out->page_no = pg;
                out->field_index = idx;
                out->value = g_strdup(display ? display : v);
                if (display) fz_free(ctx, display);
                g_ptr_array_add(changed, out);
            }
        }
    }
    fz_always(ctx) {
        fz_drop_page(ctx, (fz_page *)ppage);
    }
    fz_catch(ctx) {
        ok = FALSE;
        LOG_WORKER("form js: calculate diff page %d failed: %s", pg, fz_caught_message(ctx));
    }
    return ok;
}

#endif
