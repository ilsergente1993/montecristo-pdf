#pragma once
#include <glib.h>
#include <string.h>

static inline gboolean link_policy_is_file_uri(const char *url) {
    return url && g_ascii_strncasecmp(url, "file:", 5) == 0;
}

static inline char *link_policy_uri_scheme(const char *url) {
    if (!url || !g_ascii_isalpha(url[0])) return NULL;
    const char *c = url + 1;
    while (g_ascii_isalnum(*c) || *c == '+' || *c == '-' || *c == '.') c++;
    if (*c != ':') return NULL;
    return g_ascii_strdown(url, (gssize)(c - url));
}

static inline gboolean link_policy_char_is_hidden(gunichar ch) {
    if (ch < 0x20 || (ch >= 0x7f && ch <= 0x9f)) return TRUE;
    if (ch == 0x061C || ch == 0x180E || ch == 0xFEFF) return TRUE;
    if (ch >= 0x200B && ch <= 0x200F) return TRUE;
    if (ch >= 0x2028 && ch <= 0x202E) return TRUE;
    if (ch >= 0x2060 && ch <= 0x2069) return TRUE;
    return FALSE;
}

static inline gboolean link_policy_web_uri_allowed(const char *url) {
    char *scheme = link_policy_uri_scheme(url);
    if (!scheme) return FALSE;
    gboolean ok = FALSE;
    const char *rest = url + strlen(scheme) + 1;
    if (strcmp(scheme, "http") == 0 || strcmp(scheme, "https") == 0)
        ok = rest[0] == '/' && rest[1] == '/' && rest[2] && rest[2] != '/';
    else if (strcmp(scheme, "mailto") == 0)
        ok = rest[0] != '\0';
    g_free(scheme);
    if (!ok) return FALSE;
    if (!g_utf8_validate(url, -1, NULL)) return FALSE;
    for (const char *c = url; *c; c = g_utf8_next_char(c))
        if (link_policy_char_is_hidden(g_utf8_get_char(c))) return FALSE;
    return TRUE;
}

static inline char *link_policy_complete_input(const char *in) {
    char *s = g_strstrip(g_strdup(in ? in : ""));
    if (!*s) {
        g_free(s);
        return NULL;
    }
    char *scheme = link_policy_uri_scheme(s);
    gboolean bare = !scheme || strchr(scheme, '.') != NULL;
    g_free(scheme);
    if (!bare) return s;
    const char *prefix = strchr(s, '@') && !strchr(s, '/') ? "mailto:" : "https://";
    char *full = g_strconcat(prefix, s, NULL);
    g_free(s);
    return full;
}

static inline gboolean link_policy_path_is_network(const char *path) {
#ifndef _WIN32
    (void)path;
    return FALSE;
#else
    if (!path) return FALSE;
    gboolean s0 = path[0] == '/' || path[0] == '\\';
    gboolean s1 = s0 && (path[1] == '/' || path[1] == '\\');
    return s1 && path[2] && path[2] != '/' && path[2] != '\\';
#endif
}

static inline gboolean link_policy_uri_permitted(const char *url, gboolean allow_uri,
                                                 gboolean allow_remote_goto) {
    if (!allow_uri) return FALSE;
    if (link_policy_is_file_uri(url)) return allow_remote_goto;
    return TRUE;
}

static inline char *link_policy_display_text(const char *in, gsize max_chars) {
    GString *out = g_string_new(NULL);
    if (!in) return g_string_free(out, FALSE);
    if (max_chars < 2) max_chars = 2;
    gsize count = 0;
    const char *p = in;
    while (*p) {
        if (count == max_chars - 1) {

            gunichar last = g_utf8_get_char_validated(p, -1);
            gboolean single = (last != (gunichar)-1 && last != (gunichar)-2)
                              && *g_utf8_next_char(p) == '\0';
            if (!single) {
                g_string_append(out, "\xE2\x80\xA6");
                break;
            }
        }
        gunichar ch = g_utf8_get_char_validated(p, -1);
        if (ch == (gunichar)-1 || ch == (gunichar)-2) {
            g_string_append_unichar(out, 0xFFFD);
            p++;
        } else {
            g_string_append_unichar(out, link_policy_char_is_hidden(ch) ? 0xFFFD : ch);
            p = g_utf8_next_char(p);
        }
        count++;
    }
    return g_string_free(out, FALSE);
}
