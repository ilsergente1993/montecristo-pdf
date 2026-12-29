#pragma once
#include <glib.h>
#include <string.h>

#define FORMS_JS_ALERT_MAX_COUNT 16
#define FORMS_JS_ALERT_MAX_BYTES 4096

#define FORMS_JS_MAX_SCRIPTS 256
#define FORMS_JS_BUDGET_US (8 * G_USEC_PER_SEC)

static inline char *forms_js_alert_append(char *msg, int *count, const char *add) {
    if (!add || *count >= FORMS_JS_ALERT_MAX_COUNT) return msg;
    size_t have = msg ? strlen(msg) : 0;
    size_t sep = have ? 2 : 0;
    if (have + sep >= FORMS_JS_ALERT_MAX_BYTES) return msg;
    size_t room = FORMS_JS_ALERT_MAX_BYTES - have - sep;
    size_t n = strlen(add);
    if (n > room) {
        n = room;

        while (n > 0 && ((unsigned char)add[n] & 0xC0) == 0x80) n--;
    }
    char *out = (char *)g_malloc(have + sep + n + 1);
    if (have) memcpy(out, msg, have);
    if (sep) memcpy(out + have, "\n\n", 2);
    memcpy(out + have + sep, add, n);
    out[have + sep + n] = '\0';
    g_free(msg);
    (*count)++;
    return out;
}

static inline gboolean forms_js_budget_ok(int done, gint64 start_us, gint64 now_us) {
    return done < FORMS_JS_MAX_SCRIPTS && now_us - start_us < FORMS_JS_BUDGET_US;
}

#define FORMS_JS_SLOW_EVENT_US (3 * G_USEC_PER_SEC)

#define FORMS_JS_DBG_MAX_BYTES 8192

static inline gboolean forms_js_text_has_runaway(const char *text) {
    return text && (strstr(text, "script ran too long") != NULL || strstr(text, "out of memory") != NULL);
}

static inline int forms_js_text_error_count(const char *text) {
    int n = 0;
    for (const char *p = text; p && *p;) {
        if (strncmp(p, "js: ", 4) == 0) n++;
        const char *nl = strchr(p, '\n');
        if (!nl) break;
        p = nl + 1;
    }
    return n;
}

static inline gboolean forms_js_should_disable(gboolean runaway, gint64 elapsed_us) {
    return runaway || elapsed_us >= FORMS_JS_SLOW_EVENT_US;
}
