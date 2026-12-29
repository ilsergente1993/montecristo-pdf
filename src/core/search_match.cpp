#include "search_match.h"

#include <string.h>

gunichar search_match_fold_char(gunichar c) {

    GUnicodeType t = g_unichar_type(c);
    if (t == G_UNICODE_NON_SPACING_MARK || t == G_UNICODE_ENCLOSING_MARK) return 0;

    gunichar buf[4];
    gsize n = g_unichar_fully_decompose(c, FALSE, buf, G_N_ELEMENTS(buf));
    if (n < 1) return c;
    for (gsize i = 1; i < n; i++)
        if (g_unichar_type(buf[i]) != G_UNICODE_NON_SPACING_MARK) return c;
    return buf[0];
}

char *search_match_fold_accents(const char *s) {
    if (!s) return NULL;
    GString *out = g_string_sized_new(strlen(s));
    for (const char *p = s; *p; p = g_utf8_next_char(p)) {
        gunichar c = g_utf8_get_char_validated(p, -1);

        if (c == (gunichar)-1 || c == (gunichar)-2) { g_string_append_c(out, *p); continue; }
        gunichar f = search_match_fold_char(c);
        if (f) g_string_append_unichar(out, f);
    }
    return g_string_free(out, FALSE);
}

GRegex *search_match_compile(const char *needle, gboolean case_sensitive, gboolean whole_word,
                             gboolean use_regex, gboolean ignore_accents, GError **err) {
    if (use_regex) return g_regex_new(needle, (GRegexCompileFlags)0, (GRegexMatchFlags)0, err);

    char *folded = ignore_accents ? search_match_fold_accents(needle) : NULL;
    char *escaped = g_regex_escape_string(folded ? folded : needle, -1);
    g_free(folded);

    char *pattern = whole_word
        ? g_strdup_printf("(?<![\\p{L}\\p{N}_])%s(?![\\p{L}\\p{N}_])", escaped)
        : g_strdup(escaped);
    GRegex *re = g_regex_new(pattern, case_sensitive ? (GRegexCompileFlags)0 : G_REGEX_CASELESS,
                             (GRegexMatchFlags)0, err);
    g_free(escaped);
    g_free(pattern);
    return re;
}
