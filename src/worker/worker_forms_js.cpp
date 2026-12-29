#include <glib.h>
#include <glib/gi18n.h>
#include <mupdf/fitz.h>
#include <mupdf/pdf.h>
#include <limits.h>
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
#include "forms_js_caps.h"
#include "forms_js_steps.h"
#include "forms_js_guard.h"
#include "page_load.h"

static int compare_field_options(const void *a, const void *b) {
    const char *sa = *(const char * const *)a;
    const char *sb = *(const char * const *)b;
    return g_strcmp0(sa, sb);
}

static pdf_obj *worker_resolve_dest_obj(pdf_document *pdoc, pdf_obj *dest, int depth) {
    if (!dest || depth > 10) return NULL;
    if (pdf_is_name(g_ctx, dest) || pdf_is_string(g_ctx, dest))
        return worker_resolve_dest_obj(pdoc, pdf_lookup_dest(g_ctx, pdoc, dest), depth + 1);
    if (pdf_is_dict(g_ctx, dest))
        return worker_resolve_dest_obj(pdoc, pdf_dict_get(g_ctx, dest, PDF_NAME(D)), depth + 1);
    if (pdf_is_array(g_ctx, dest)) return dest;
    return NULL;
}

static void worker_dest_page_and_y(fz_document *doc, pdf_document *pdoc, pdf_obj *dest,
                                   int page_count, int *out_page, double *out_y) {
    *out_page = -1;
    *out_y = 0;

    pdf_obj *arr = worker_resolve_dest_obj(pdoc, dest, 0);
    if (!arr) return;

    pdf_obj *pageobj = pdf_array_get(g_ctx, arr, 0);
    int page = pdf_is_number(g_ctx, pageobj) ? pdf_to_int(g_ctx, pageobj)
                                             : pdf_lookup_page_number(g_ctx, pdoc, pageobj);
    if (page < 0 || page >= page_count) return;
    *out_page = page;

    const char *type = pdf_to_name(g_ctx, pdf_array_get(g_ctx, arr, 1));
    pdf_obj *top = NULL;
    if (type && !strcmp(type, "XYZ")) top = pdf_array_get(g_ctx, arr, 3);
    else if (type && (!strcmp(type, "FitH") || !strcmp(type, "FitBH"))) top = pdf_array_get(g_ctx, arr, 2);
    if (!pdf_is_number(g_ctx, top)) return;

    float raw_y = pdf_to_real(g_ctx, top);
    volatile double converted = 0;
    fz_page *volatile dpage = NULL;
    fz_try(g_ctx) {
        dpage = page_load(g_ctx, doc, page);
        pdf_page *dp = pdf_page_from_fz_page(g_ctx, dpage);
        if (dp) {
            fz_rect box;
            fz_matrix ctm;
            pdf_page_transform(g_ctx, dp, &box, &ctm);
            converted = (double)fz_transform_point_xy(0, raw_y, ctm).y;
        }
    }
    fz_always(g_ctx) {
        fz_drop_page(g_ctx, dpage);
    }
    fz_catch(g_ctx) {

        converted = 0;
        fz_report_error(g_ctx);
    }
    *out_y = converted < 0 ? 0 : converted;
}

static char *worker_remote_dest_fragment(pdf_obj *dest) {
    const char *name = NULL;
    if (pdf_is_name(g_ctx, dest)) name = pdf_to_name(g_ctx, dest);
    else if (pdf_is_string(g_ctx, dest)) name = pdf_to_text_string(g_ctx, dest);

    if (name && *name) {
        char *uri = pdf_append_named_dest_to_uri(g_ctx, "", name);
        char *out = g_strdup(uri);
        fz_free(g_ctx, uri);
        return out;
    }
    if (pdf_is_array(g_ctx, dest)) {
        pdf_obj *p = pdf_array_get(g_ctx, dest, 0);
        if (pdf_is_number(g_ctx, p)) {
            int n = pdf_to_int(g_ctx, p);
            if (n >= 0 && n < INT_MAX) return g_strdup_printf("#page=%d", n + 1);
        }
    }
    return NULL;
}

#define MAX_RESET_FIELDS 4096

static char **worker_reset_field_names(pdf_obj *fields, int *out_count) {
    *out_count = 0;
    int n = pdf_array_len(g_ctx, fields);
    if (n <= 0) return NULL;
    if (n > MAX_RESET_FIELDS) n = MAX_RESET_FIELDS;

    char **names = g_new0(char *, n);
    int k = 0;
    for (int i = 0; i < n; i++) {
        pdf_obj *entry = pdf_array_get(g_ctx, fields, i);
        if (pdf_is_string(g_ctx, entry)) {
            const char *s = pdf_to_text_string(g_ctx, entry);
            if (s && *s) names[k++] = g_strdup(s);
        } else if (pdf_is_dict(g_ctx, entry)) {
            char *raw = pdf_load_field_name(g_ctx, entry);
            if (raw && *raw) names[k++] = g_strdup(raw);
            fz_free(g_ctx, raw);
        }
    }
    if (k == 0) { g_free(names); return NULL; }
    *out_count = k;
    return names;
}

static gboolean worker_js_is_bare_reset_form(pdf_obj *action) {
    pdf_obj *js = pdf_dict_get(g_ctx, action, PDF_NAME(JS));
    char *owned = NULL;
    const char *text = NULL;

    if (pdf_is_string(g_ctx, js)) {
        text = pdf_to_text_string(g_ctx, js);
    } else if (pdf_is_stream(g_ctx, js)) {

        const size_t MAX_JS_PROBE = 4096;
        fz_buffer *volatile buf = NULL;
        fz_try(g_ctx) {
            buf = pdf_load_stream(g_ctx, js);
            unsigned char *data = NULL;
            size_t len = fz_buffer_storage(g_ctx, buf, &data);
            if (data && len > 0 && len <= MAX_JS_PROBE) owned = g_strndup((const char *)data, len);
        }
        fz_always(g_ctx) {
            fz_drop_buffer(g_ctx, buf);
        }
        fz_catch(g_ctx) {
            fz_report_error(g_ctx);
        }
        text = owned;
    }
    if (!text || !*text) { g_free(owned); return FALSE; }

    GString *norm = g_string_new(NULL);
    for (const char *c = text; *c && norm->len < 64; c++)
        if (!g_ascii_isspace(*c)) g_string_append_c(norm, *c);
    while (norm->len > 0 && norm->str[norm->len - 1] == ';') g_string_truncate(norm, norm->len - 1);

    gboolean is_reset = (strcmp(norm->str, "resetForm()") == 0 ||
                         strcmp(norm->str, "this.resetForm()") == 0);
    g_string_free(norm, TRUE);
    g_free(owned);
    return is_reset;
}

static void worker_parse_form_action(fz_document *doc, pdf_document *pdoc, pdf_obj *annot_obj,
                                     int page_no, int page_count, FormAction *out) {
    pdf_obj *action = pdf_dict_get(g_ctx, annot_obj, PDF_NAME(A));
    if (!action)
        action = pdf_dict_geta(g_ctx, pdf_dict_get(g_ctx, annot_obj, PDF_NAME(AA)),
                               PDF_NAME(U), PDF_NAME(D));

    const char *s = pdf_to_name(g_ctx, pdf_dict_get(g_ctx, action, PDF_NAME(S)));
    if (!s || !*s) return;

    out->kind = link_action_kind_from_name(s);
    out->name = g_strdup(s);
    out->target_page = -1;

    switch (out->kind) {
        case LINK_ACTION_GOTO:
            worker_dest_page_and_y(doc, pdoc, pdf_dict_get(g_ctx, action, PDF_NAME(D)),
                                   page_count, &out->target_page, &out->target_y);
            break;

        case LINK_ACTION_GOTOR:
            out->target_path = worker_filespec_path(pdf_dict_get(g_ctx, action, PDF_NAME(F)));
            out->dest_uri = worker_remote_dest_fragment(pdf_dict_get(g_ctx, action, PDF_NAME(D)));
            out->new_window = pdf_dict_get_bool(g_ctx, action, PDF_NAME(NewWindow)) ? TRUE : FALSE;
            break;

        case LINK_ACTION_LAUNCH:
            out->target_path = worker_filespec_path(pdf_dict_get(g_ctx, action, PDF_NAME(F)));

            if (!out->target_path)
                out->target_path = worker_filespec_path(
                    pdf_dict_get(g_ctx, pdf_dict_gets(g_ctx, action, "Win"), PDF_NAME(F)));
            out->new_window = pdf_dict_get_bool(g_ctx, action, PDF_NAME(NewWindow)) ? TRUE : FALSE;
            break;

        case LINK_ACTION_URI: {
            const char *uri = pdf_dict_get_text_string(g_ctx, action, PDF_NAME(URI));
            if (uri && *uri) out->uri = g_strdup(uri);
            break;
        }

        case LINK_ACTION_NAMED: {

            const char *n = pdf_to_name(g_ctx, pdf_dict_get(g_ctx, action, PDF_NAME(N)));
            if (!n) n = "";
            if (!strcmp(n, "FirstPage")) out->target_page = 0;
            else if (!strcmp(n, "LastPage")) out->target_page = page_count - 1;
            else if (!strcmp(n, "NextPage")) out->target_page = page_no + 1 < page_count ? page_no + 1 : -1;
            else if (!strcmp(n, "PrevPage")) out->target_page = page_no > 0 ? page_no - 1 : -1;
            else {
                out->kind = LINK_ACTION_OTHER;
                if (*n) { g_free(out->name); out->name = g_strdup(n); }
            }
            break;
        }

        case LINK_ACTION_RESETFORM:
            out->reset_fields = worker_reset_field_names(pdf_dict_get(g_ctx, action, PDF_NAME(Fields)),
                                                         &out->reset_field_count);

            out->reset_exclude = (pdf_dict_get_int(g_ctx, action, PDF_NAME(Flags)) & 1) != 0;
            break;

        case LINK_ACTION_SUBMITFORM:

            out->uri = worker_filespec_path(pdf_dict_get(g_ctx, action, PDF_NAME(F)));
            break;

        case LINK_ACTION_OTHER:

            if (!strcmp(s, "JavaScript") && worker_js_is_bare_reset_form(action)) {
                out->kind = LINK_ACTION_RESETFORM;

                LOG_WORKER("form button: /A /JavaScript recognized as a bare resetForm()");
            }
            break;

        case LINK_ACTION_GOTOE:
        case LINK_ACTION_NONE:

            break;
    }
}

FormFieldInfo *worker_extract_form_fields(fz_document *doc, fz_page *page, int page_no,
                                          int page_count, int *out_count) {
    *out_count = 0;

    pdf_document *pdoc = pdf_document_from_fz_document(g_ctx, doc);
    pdf_page *ppage = pdf_page_from_fz_page(g_ctx, page);
    if (!pdoc || !ppage) return NULL;

    volatile int total = 0;
    fz_try(g_ctx) {
        for (pdf_annot *w = pdf_first_widget(g_ctx, ppage); w; w = pdf_next_widget(g_ctx, w)) total++;
    }
    fz_catch(g_ctx) {
        return NULL;
    }
    if (total == 0) return NULL;

    FormFieldInfo *arr = g_new0(FormFieldInfo, total);
    volatile int idx = 0;
    fz_try(g_ctx) {
        for (pdf_annot *w = pdf_first_widget(g_ctx, ppage); w && idx < total; w = pdf_next_widget(g_ctx, w)) {
            FormFieldInfo *info = &arr[idx++];

            info->name = g_strdup("");
            info->value = g_strdup("");
            info->default_value = g_strdup("");

            fz_rect r = pdf_bound_widget(g_ctx, w);
            info->x0 = r.x0; info->y0 = r.y0; info->x1 = r.x1; info->y1 = r.y1;

            switch (pdf_widget_type(g_ctx, w)) {
                case PDF_WIDGET_TYPE_BUTTON:      info->kind = FORM_FIELD_BUTTON;      break;
                case PDF_WIDGET_TYPE_CHECKBOX:    info->kind = FORM_FIELD_CHECKBOX;    break;
                case PDF_WIDGET_TYPE_COMBOBOX:    info->kind = FORM_FIELD_COMBOBOX;    break;
                case PDF_WIDGET_TYPE_LISTBOX:     info->kind = FORM_FIELD_LISTBOX;     break;
                case PDF_WIDGET_TYPE_RADIOBUTTON: info->kind = FORM_FIELD_RADIOBUTTON; break;
                case PDF_WIDGET_TYPE_SIGNATURE:   info->kind = FORM_FIELD_SIGNATURE;   break;
                case PDF_WIDGET_TYPE_TEXT:        info->kind = FORM_FIELD_TEXT;        break;
                default:                          info->kind = FORM_FIELD_UNKNOWN;     break;
            }

            pdf_obj *field = pdf_annot_obj(g_ctx, w);
            char *raw_name = pdf_load_field_name(g_ctx, field);
            if (raw_name) { g_free(info->name); info->name = g_strdup(raw_name); }
            fz_free(g_ctx, raw_name);

            const char *val = pdf_field_value(g_ctx, field);
            if (val) { g_free(info->value); info->value = g_strdup(val); }

            int flags = pdf_field_flags(g_ctx, field);
            info->is_read_only = (flags & PDF_FIELD_IS_READ_ONLY) != 0;
            info->is_required = (flags & PDF_FIELD_IS_REQUIRED) != 0;

            int q = pdf_annot_quadding(g_ctx, w);
            info->quadding = (q >= 0 && q <= 2) ? q : 0;

            const char *label = pdf_field_label(g_ctx, field);
            info->tooltip = g_strdup(label ? label : info->name);

            pdf_obj *dv = pdf_dict_get_inheritable(g_ctx, field, PDF_NAME(DV));
            const char *dv_s = NULL;
            if (pdf_is_name(g_ctx, dv)) dv_s = pdf_to_name(g_ctx, dv);
            else if (pdf_is_string(g_ctx, dv)) dv_s = pdf_to_text_string(g_ctx, dv);
            if (dv_s && *dv_s) { g_free(info->default_value); info->default_value = g_strdup(dv_s); }

            if (info->kind == FORM_FIELD_BUTTON) {
                worker_parse_form_action(doc, pdoc, pdf_annot_obj(g_ctx, w), page_no, page_count,
                                         &info->action);

                if (info->action.kind != LINK_ACTION_NONE)
                    LOG_WORKER("form button page=%d \"%s\": action=%s target=%s page=%d%s",
                               page_no, info->name, info->action.name,
                               info->action.target_path ? info->action.target_path
                                   : (info->action.uri ? info->action.uri : "-"),
                               info->action.target_page,
                               info->action.kind == LINK_ACTION_RESETFORM
                                   ? (info->action.reset_field_count > 0
                                          ? (info->action.reset_exclude ? " reset=all-but-listed"
                                                                        : " reset=listed")
                                          : " reset=whole-form")
                                   : "");
            }

            if (info->kind == FORM_FIELD_TEXT) {
                info->is_multiline = (flags & PDF_TX_FIELD_IS_MULTILINE) != 0;
                info->is_password = (flags & PDF_TX_FIELD_IS_PASSWORD) != 0;
                info->max_len = pdf_text_widget_max_len(g_ctx, w);

                info->is_comb = (flags & PDF_TX_FIELD_IS_COMB) != 0 && info->max_len > 0;
                info->is_file_select = (flags & PDF_TX_FIELD_IS_FILE_SELECT) != 0;
            } else if (info->kind == FORM_FIELD_CHECKBOX || info->kind == FORM_FIELD_RADIOBUTTON) {
                if (info->kind == FORM_FIELD_RADIOBUTTON)
                    info->radios_in_unison = (flags & PDF_BTN_FIELD_IS_RADIOS_IN_UNISON) != 0;
                pdf_obj *on = pdf_button_field_on_state(g_ctx, field);
                const char *on_name = on ? pdf_to_name(g_ctx, on) : NULL;
                info->on_value = g_strdup((on_name && *on_name) ? on_name : "Yes");
            } else if (info->kind == FORM_FIELD_COMBOBOX || info->kind == FORM_FIELD_LISTBOX) {
                info->is_multiselect = info->kind == FORM_FIELD_LISTBOX &&
                                        (flags & PDF_CH_FIELD_IS_MULTI_SELECT) != 0;
                int n = pdf_choice_widget_options(g_ctx, w, 0, NULL);
                if (n > 0) {
                    const char **opts = g_new0(const char *, n);
                    pdf_choice_widget_options(g_ctx, w, 0, opts);
                    info->options = g_new0(char *, n);
                    for (int k = 0; k < n; k++) info->options[k] = g_strdup(opts[k] ? opts[k] : "");
                    info->option_count = n;
                    g_free(opts);

                    if (flags & PDF_CH_FIELD_IS_SORT)
                        qsort(info->options, info->option_count, sizeof(char *), compare_field_options);
                }
            }
        }
    }
    fz_catch(g_ctx) {

    }

    if (idx == 0) { g_free(arr); return NULL; }
    *out_count = idx;
    return arr;
}

static Result * volatile g_js_alert_target = NULL;
static int g_js_alert_count = 0;

void on_pdf_doc_event(fz_context *ctx, pdf_document *doc, pdf_doc_event *evt, void *data) {
    (void)doc; (void)data;
    if (evt->type != PDF_DOCUMENT_EVENT_ALERT) return;
    pdf_alert_event *a = pdf_access_alert_event(ctx, evt);
    if (g_js_alert_target && a && a->message) {
        Result *r = g_js_alert_target;
        r->js_alert_message = forms_js_alert_append(r->js_alert_message, &g_js_alert_count, a->message);
    }
    a->button_pressed = PDF_ALERT_BUTTON_OK;
    a->finally_checked = a->initially_checked;
}

void worker_do_form_js_event(int doc_id, int js_target_page_no, int js_target_field_index,
                              FormFieldEdit *field_edits, int field_edit_count) {
    gint64 t_start = g_get_monotonic_time();
    Result *r = g_new0(Result, 1);
    r->type = RESULT_FORM_JS_EVENT;
    r->doc_id = doc_id;
    r->js_target_page_no = js_target_page_no;
    r->js_target_field_index = js_target_field_index;

    fz_document *doc = worker_lookup_doc(doc_id);
    if (!doc) { post_result(r); return; }

    pdf_document *pdoc = pdf_document_from_fz_document(g_ctx, doc);
    if (!pdoc || !pdf_js_supported(g_ctx, pdoc)) { post_result(r); return; }

    g_js_alert_target = r;
    g_js_alert_count = 0;

    FormsJsGuard guard;
    forms_js_guard_begin(g_ctx, &guard);

    for (int i = 0; i < field_edit_count; i++)
        forms_js_resync_field(g_ctx, pdoc, &field_edits[i]);

    const char * volatile proposed_value = NULL;
    for (int i = 0; i < field_edit_count; i++) {
        if (field_edits[i].page_no == js_target_page_no && field_edits[i].field_index == js_target_field_index) {
            proposed_value = field_edits[i].value;
            break;
        }
    }

    gint64 calc_start = g_get_monotonic_time();

    forms_js_validate_target(g_ctx, pdoc, js_target_page_no, js_target_field_index, proposed_value,
                             &r->js_target_rejected, &r->js_target_corrected_value);

    int page_count = page_count_or_error(g_ctx, doc);

    GHashTable *before = g_hash_table_new_full(g_int64_hash, g_int64_equal, g_free, g_free);
    for (int pg = 0; pg < page_count; pg++)
        forms_js_snapshot_page(g_ctx, pdoc, pg, before);

    fz_try(g_ctx) {
        pdf_obj *root = pdf_dict_gets(g_ctx, pdf_trailer(g_ctx, pdoc), "Root");
        pdf_obj *acro = pdf_dict_gets(g_ctx, root, "AcroForm");
        pdf_obj *co = pdf_dict_gets(g_ctx, acro, "CO");
        int co_len = pdf_array_len(g_ctx, co);

        for (int i = 0; i < co_len; i++) {
            if (!forms_js_budget_ok(i, calc_start, g_get_monotonic_time())) {
                LOG_WORKER("form js: calculate stopped by the budget after %d scripts of %d", i, co_len);
                break;
            }

            if (forms_js_guard_runaway(&guard)) {
                LOG_WORKER("form js: calculate stopped by a runaway script after %d scripts of %d", i, co_len);
                break;
            }
            pdf_obj *field = pdf_array_get(g_ctx, co, i);
            if (field) pdf_field_event_calculate(g_ctx, pdoc, field);
        }
    }
    fz_catch(g_ctx) {
        LOG_WORKER("form js: calculate order failed: %s", fz_caught_message(g_ctx));
    }

    GPtrArray *changed = g_ptr_array_new();
    for (int pg = 0; pg < page_count; pg++)
        forms_js_diff_page(g_ctx, pdoc, pg, before, js_target_page_no, js_target_field_index, changed);

    r->js_updated_field_count = (int)changed->len;
    if (changed->len > 0) {
        r->js_updated_fields = g_new0(FormFieldEdit, changed->len);
        for (guint i = 0; i < changed->len; i++) {
            FormFieldEdit *out = (FormFieldEdit *)g_ptr_array_index(changed, i);
            r->js_updated_fields[i] = *out;
            g_free(out);
        }
    }
    g_ptr_array_free(changed, TRUE);
    g_hash_table_destroy(before);

    gboolean js_runaway = FALSE;
    int js_errors = 0;
    forms_js_guard_end(g_ctx, &guard, &js_runaway, &js_errors);
    gint64 event_us = g_get_monotonic_time() - t_start;
    if (forms_js_should_disable(js_runaway, event_us)) {
        LOG_WORKER("form js: JavaScript turned off for doc=%d (limit=%d, %" G_GINT64_FORMAT " ms, errors=%d)",
                   doc_id, js_runaway, event_us / 1000, js_errors);
        fz_try(g_ctx) { pdf_disable_js(g_ctx, pdoc); }
        fz_catch(g_ctx) { LOG_WORKER("form js: pdf_disable_js failed: %s", fz_caught_message(g_ctx)); }
        r->js_alert_message = forms_js_alert_append(r->js_alert_message, &g_js_alert_count,
            _("A script in this form took too long or used too much memory, so it was stopped. "
              "JavaScript is now turned off for this document until it is reopened; "
              "the fields can still be filled in."));
    }

    g_js_alert_target = NULL;

    [[maybe_unused]] gint64 elapsed_ms = (g_get_monotonic_time() - t_start) / 1000;
    LOG_WORKER("form js event doc=%d target=(%d,%d) rejected=%d corrected=%s updated=%d alert=%s, %" G_GINT64_FORMAT "ms",
               doc_id, js_target_page_no, js_target_field_index, r->js_target_rejected,
               r->js_target_corrected_value ? r->js_target_corrected_value : "(no)",
               r->js_updated_field_count, r->js_alert_message ? r->js_alert_message : "(no)", elapsed_ms);
    post_result(r);
}
