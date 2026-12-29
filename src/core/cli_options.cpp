#include "cli_options.h"

#include <math.h>
#include <string.h>

void cli_options_init(CliOptions *o) {
    if (!o) return;
    memset(o, 0, sizeof(*o));
    o->zoom_mode = CLI_ZOOM_NONE;
    o->rotation = -1;
    o->continuous = -1;
    o->dual = -1;
}

void cli_options_clear(CliOptions *o) {
    if (!o) return;
    g_free(o->search);
    g_free(o->dest);
    cli_options_init(o);
}

CliOptions *cli_options_dup(const CliOptions *o) {
    if (!o) return NULL;
    CliOptions *c = g_new(CliOptions, 1);
    *c = *o;
    c->search = g_strdup(o->search);
    c->dest = g_strdup(o->dest);
    return c;
}

void cli_options_free(CliOptions *o) {
    if (!o) return;
    cli_options_clear(o);
    g_free(o);
}

gboolean cli_options_has_document_effect(const CliOptions *o) {
    if (!o) return FALSE;
    return o->zoom_mode != CLI_ZOOM_NONE || o->page > 0 || o->rotation >= 0 ||
           o->continuous >= 0 || o->dual >= 0 || (o->search && *o->search) ||
           o->toc || o->undercover || (o->dest && *o->dest);
}

CliOptions *cli_options_dup_for_followers(const CliOptions *o) {
    CliOptions *c = cli_options_dup(o);
    if (!c) return NULL;
    c->page = 0;
    g_clear_pointer(&c->dest, g_free);
    return c;
}

const char *cli_options_rejected_arg(int argc, char **argv) {
    static const char *const long_names[] = {
        "zoom", "page", "goto-dest", "layout", "columns", "rotate", "search",
        "search-case", "search-word", "search-regex", "toc", "undercover",
        "fullscreen", "version", "optimize", NULL
    };
    static const char short_names[] = "zprsfvn";
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!a || a[0] != '-') continue;
        if (strcmp(a, "--") == 0) break;
        if (a[1] == '-') {
            const char *name = a + 2;
            size_t n = strcspn(name, "=");
            for (int k = 0; long_names[k]; k++)
                if (strlen(long_names[k]) == n && strncmp(long_names[k], name, n) == 0) return a;
        } else if (a[1] && strchr(short_names, a[1])) {
            return a;
        }
    }
    return NULL;
}

#ifdef PDFVIEWER_WITH_CLI_OPTIONS

GQuark cli_options_error_quark(void) {
    return g_quark_from_static_string("montecristo-cli-options-error");
}

static void fail(GError **err, const char *what, const char *value, const char *expected) {
    g_set_error(err, CLI_ERROR, 1, "invalid value \"%s\" for --%s (expected %s)",
                value ? value : "", what, expected);
}

gboolean cli_parse_zoom(const char *s, CliZoomMode *mode, double *percent, GError **err) {
    const char *expected = "a percentage such as 150 or 150%, \"actual\", \"fit-width\" or \"fit-page\"";
    if (!s || !*s) { fail(err, "zoom", s, expected); return FALSE; }
    if (g_ascii_strcasecmp(s, "fit-width") == 0) {
        if (mode) *mode = CLI_ZOOM_FIT_WIDTH;
        return TRUE;
    }
    if (g_ascii_strcasecmp(s, "fit-page") == 0) {
        if (mode) *mode = CLI_ZOOM_FIT_PAGE;
        return TRUE;
    }
    if (g_ascii_strcasecmp(s, "actual") == 0) {
        if (mode) *mode = CLI_ZOOM_PERCENT;
        if (percent) *percent = 100.0;
        return TRUE;
    }
    char *end = NULL;
    double v = g_ascii_strtod(s, &end);
    if (end == s || !isfinite(v)) { fail(err, "zoom", s, expected); return FALSE; }
    if (*end == '%') end++;
    if (*end != '\0') { fail(err, "zoom", s, expected); return FALSE; }
    if (v < CLI_ZOOM_MIN_PERCENT || v > CLI_ZOOM_MAX_PERCENT) {
        g_set_error(err, CLI_ERROR, 1, "zoom %s is out of range (%g%% to %g%%)",
                    s, CLI_ZOOM_MIN_PERCENT, CLI_ZOOM_MAX_PERCENT);
        return FALSE;
    }
    if (mode) *mode = CLI_ZOOM_PERCENT;
    if (percent) *percent = v;
    return TRUE;
}

gboolean cli_parse_page(const char *s, int *page, GError **err) {
    const char *expected = "a page number starting from 1";
    if (!s || !*s) { fail(err, "page", s, expected); return FALSE; }
    char *end = NULL;
    gint64 v = g_ascii_strtoll(s, &end, 10);
    if (end == s || *end != '\0' || v < 1 || v > 10000000) { fail(err, "page", s, expected); return FALSE; }
    if (page) *page = (int)v;
    return TRUE;
}

gboolean cli_parse_rotation(const char *s, int *quarter_turns, GError **err) {
    const char *expected = "a multiple of 90 (0, 90, 180, 270)";
    if (!s || !*s) { fail(err, "rotate", s, expected); return FALSE; }
    char *end = NULL;
    gint64 v = g_ascii_strtoll(s, &end, 10);
    if (end == s || *end != '\0' || v % 90 != 0 || v < -3600 || v > 3600) {
        fail(err, "rotate", s, expected);
        return FALSE;
    }
    if (quarter_turns) *quarter_turns = (int)((((v / 90) % 4) + 4) % 4);
    return TRUE;
}

gboolean cli_parse_layout(const char *s, int *continuous, GError **err) {
    if (s && g_ascii_strcasecmp(s, "continuous") == 0) { if (continuous) *continuous = 1; return TRUE; }
    if (s && g_ascii_strcasecmp(s, "paged") == 0) { if (continuous) *continuous = 0; return TRUE; }
    fail(err, "layout", s, "\"continuous\" or \"paged\"");
    return FALSE;
}

gboolean cli_parse_columns(const char *s, int *dual, GError **err) {
    if (s && strcmp(s, "1") == 0) { if (dual) *dual = 0; return TRUE; }
    if (s && strcmp(s, "2") == 0) { if (dual) *dual = 1; return TRUE; }
    fail(err, "columns", s, "1 or 2");
    return FALSE;
}

static gboolean dict_flag(GVariantDict *d, const char *key) {
    gboolean v = FALSE;
    return g_variant_dict_lookup(d, key, "b", &v) && v;
}

static gboolean dict_string(GVariantDict *d, const char *key, char **out) {
    *out = NULL;
    return g_variant_dict_lookup(d, key, "s", out);
}

gboolean cli_options_from_dict(GVariantDict *dict, CliOptions *out, GError **err) {
    CliOptions o;
    cli_options_init(&o);
    char *s = NULL;
    gboolean ok = TRUE;

    if (!dict) { *out = o; return TRUE; }

    if (dict_string(dict, "zoom", &s)) {
        ok = cli_parse_zoom(s, &o.zoom_mode, &o.zoom_percent, err);
        g_free(s);
        if (!ok) goto fail;
    }
    if (dict_string(dict, "page", &s)) {
        ok = cli_parse_page(s, &o.page, err);
        g_free(s);
        if (!ok) goto fail;
    }
    if (dict_string(dict, "rotate", &s)) {
        ok = cli_parse_rotation(s, &o.rotation, err);
        g_free(s);
        if (!ok) goto fail;
    }
    if (dict_string(dict, "layout", &s)) {
        ok = cli_parse_layout(s, &o.continuous, err);
        g_free(s);
        if (!ok) goto fail;
    }
    if (dict_string(dict, "columns", &s)) {
        ok = cli_parse_columns(s, &o.dual, err);
        g_free(s);
        if (!ok) goto fail;
    }
    if (dict_string(dict, "search", &s)) {
        if (*s) o.search = s; else g_free(s);
    }
    if (dict_string(dict, "goto-dest", &s)) {

        if (*s == '#') o.dest = s;
        else if (*s) { o.dest = g_strconcat("#", s, NULL); g_free(s); }
        else g_free(s);
        if (o.dest && o.dest[1] == '\0') g_clear_pointer(&o.dest, g_free);
    }
    o.search_case = dict_flag(dict, "search-case");
    o.search_regex = dict_flag(dict, "search-regex");
    o.search_word = dict_flag(dict, "search-word");
    o.toc = dict_flag(dict, "toc");
    o.undercover = dict_flag(dict, "undercover");
    o.fullscreen = dict_flag(dict, "fullscreen");

    if ((o.search_case || o.search_regex || o.search_word) && !o.search) {
        g_set_error(err, CLI_ERROR, 1,
                    "--search-case, --search-regex and --search-word need --search=TEXT");
        goto fail;
    }
    *out = o;
    return TRUE;

fail:
    cli_options_clear(&o);
    return FALSE;
}

#endif
