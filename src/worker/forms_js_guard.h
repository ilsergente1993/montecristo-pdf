#ifndef FORMS_JS_GUARD_H
#define FORMS_JS_GUARD_H

#include <glib.h>
#include <string.h>
#include <mupdf/fitz.h>
#include "forms_js_caps.h"

#ifndef LOG_WORKER
#error "forms_js_guard.h: define LOG_WORKER (../core/app_log.h) before including it"
#endif

typedef struct {
    fz_output *out;
    GString *text;
} FormsJsGuard;

static void forms_js_guard_write(fz_context *ctx, void *state, const void *data, size_t n) {
    (void)ctx;
    FormsJsGuard *g = (FormsJsGuard *)state;
    if (g->text->len >= FORMS_JS_DBG_MAX_BYTES) return;
    size_t room = FORMS_JS_DBG_MAX_BYTES - g->text->len;
    g_string_append_len(g->text, (const char *)data, (gssize)(n < room ? n : room));
}

static inline void forms_js_guard_begin(fz_context *ctx, FormsJsGuard *g) {
    g->out = NULL;
    g->text = g_string_new(NULL);
    fz_try(ctx) {

        g->out = fz_new_output(ctx, 0, g, forms_js_guard_write, NULL, NULL);
        fz_set_stddbg(ctx, g->out);
    }
    fz_catch(ctx) {
        g->out = NULL;
        LOG_WORKER("form js: error capture not active: %s", fz_caught_message(ctx));
    }
}

static inline gboolean forms_js_guard_runaway(const FormsJsGuard *g) {
    return g->out && forms_js_text_has_runaway(g->text->str);
}

static inline void forms_js_guard_end(fz_context *ctx, FormsJsGuard *g, gboolean *runaway, int *errors) {
    *runaway = FALSE;
    *errors = 0;
    if (g->out) {
        fz_set_stddbg(ctx, NULL);
        fz_try(ctx) {
            fz_close_output(ctx, g->out);
        }
        fz_always(ctx) {
            fz_drop_output(ctx, g->out);
        }
        fz_catch(ctx) {

        }
        g->out = NULL;
        *runaway = forms_js_text_has_runaway(g->text->str);

        *errors = forms_js_text_error_count(g->text->str);
        if (g->text->len) {
            gchar **rows = g_strsplit(g->text->str, "\n", -1);
            for (gchar **r = rows; *r; r++)
                if (**r) LOG_WORKER("form js (mupdf): %s", *r);
            g_strfreev(rows);
        }
    }
    g_string_free(g->text, TRUE);
    g->text = NULL;
}

#endif
