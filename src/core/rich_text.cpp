#include "rich_text.h"

#include <string.h>

namespace {

struct ParsedRun {
    gsize start, len;
    RichTextStyleBits style;
};

struct ParseState {
    GString *text;
    GArray *runs;
    GArray *styles;
    int content_depth;

    gboolean line_open;
    gboolean pending_break;
};

static void push_text(ParseState *st, const char *text, gsize len, RichTextStyleBits style) {
    if (len == 0) return;
    if (st->runs->len > 0) {
        ParsedRun *last = &g_array_index(st->runs, ParsedRun, st->runs->len - 1);
        if (last->style == style && last->start + last->len == st->text->len) {
            g_string_append_len(st->text, text, (gssize)len);
            last->len += len;
            return;
        }
    }
    ParsedRun r = { st->text->len, len, style };
    g_string_append_len(st->text, text, (gssize)len);
    g_array_append_val(st->runs, r);
}

static RichTextStyleBits current_style(ParseState *st) {
    return st->styles->len ? g_array_index(st->styles, RichTextStyleBits, st->styles->len - 1) : 0;
}

static void flush_pending_break(ParseState *st) {
    if (!st->pending_break) return;
    st->pending_break = FALSE;
    push_text(st, "\n", 1, 0);
}

static void on_line_break(ParseState *st) {
    flush_pending_break(st);
    st->pending_break = TRUE;
    st->line_open = TRUE;
}

static void on_inline_text(ParseState *st, const char *text, gsize len) {
    if (len == 0) return;
    flush_pending_break(st);
    push_text(st, text, len, current_style(st));
    st->line_open = TRUE;
}

static const char *local_name(const char *name) {
    const char *colon = strrchr(name, ':');
    return colon ? colon + 1 : name;
}

static gboolean is_block(const char *name) {
    return !strcmp(name, "p") || !strcmp(name, "div");
}

static int css_font_size_pt(const char *value) {
    char *end = NULL;
    double v = g_ascii_strtod(value, &end);
    if (end == value || !(v > 0)) return -1;
    while (*end == ' ') end++;
    if (!strcmp(end, "px")) v *= 0.75;
    else if (*end && strcmp(end, "pt") != 0) return -1;
    int pt = (int)(v + 0.5);
    return pt >= 1 && pt <= RICH_TEXT_SIZE_MAX ? pt : -1;
}

static gint64 css_color_rgb(const char *value) {
    if (value[0] == '#') {
        gsize n = strlen(value + 1);
        for (gsize i = 1; i <= n; i++)
            if (!g_ascii_isxdigit(value[i])) return -1;
        guint64 v = g_ascii_strtoull(value + 1, NULL, 16);
        if (n == 6) return (gint64)v;
        if (n == 3) {
            guint r = (v >> 8) & 0xf, g = (v >> 4) & 0xf, b = v & 0xf;
            return (gint64)((r * 17) << 16 | (g * 17) << 8 | (b * 17));
        }
        return -1;
    }
    if (strncmp(value, "rgb(", 4) != 0) return -1;
    const char *p = value + 4;
    gint64 rgb = 0;
    for (int i = 0; i < 3; i++) {
        char *end = NULL;
        double c = g_ascii_strtod(p, &end);
        if (end == p) return -1;
        while (*end == ' ') end++;
        if (*end == '%') { c = c * 255.0 / 100.0; end++; }
        while (*end == ' ') end++;
        if (*end != (i < 2 ? ',' : ')')) return -1;
        rgb = rgb << 8 | (gint64)CLAMP((int)(c + 0.5), 0, 255);
        p = end + 1;
    }
    return rgb;
}

static RichTextStyleBits apply_css(RichTextStyleBits style, const char *css) {
    char **decls = g_strsplit(css, ";", -1);
    for (int i = 0; decls[i]; i++) {
        char *colon = strchr(decls[i], ':');
        if (!colon) continue;
        *colon = '\0';
        char *prop = g_ascii_strdown(g_strstrip(decls[i]), -1);
        char *value = g_ascii_strdown(g_strstrip(colon + 1), -1);
        if (!strcmp(prop, "font-weight")) {
            gboolean bold = !strcmp(value, "bold") || !strcmp(value, "bolder") || g_ascii_strtoll(value, NULL, 10) >= 600;
            style = bold ? (style | RICH_TEXT_BOLD) : (style & ~(RichTextStyleBits)RICH_TEXT_BOLD);
        } else if (!strcmp(prop, "font-style")) {
            gboolean italic = !strcmp(value, "italic") || !strcmp(value, "oblique");
            style = italic ? (style | RICH_TEXT_ITALIC) : (style & ~(RichTextStyleBits)RICH_TEXT_ITALIC);
        } else if (!strcmp(prop, "text-decoration") || !strcmp(prop, "text-decoration-line")) {
            style &= ~(RichTextStyleBits)(RICH_TEXT_UNDERLINE | RICH_TEXT_STRIKE);
            if (strstr(value, "underline")) style |= RICH_TEXT_UNDERLINE;
            if (strstr(value, "line-through")) style |= RICH_TEXT_STRIKE;
        } else if (!strcmp(prop, "font-size")) {
            int pt = css_font_size_pt(value);
            if (pt > 0) style = rich_text_with_size(style, pt);
        } else if (!strcmp(prop, "color")) {
            gint64 rgb = css_color_rgb(value);
            if (rgb >= 0) style = rich_text_with_color(style, rgb);
        }
        g_free(prop);
        g_free(value);
    }
    g_strfreev(decls);
    return style;
}

static void on_start_element(GMarkupParseContext *ctx, const char *element_name,
                             const char **attr_names, const char **attr_values,
                             gpointer user_data, GError **error) {
    (void)ctx; (void)error;
    ParseState *st = (ParseState *)user_data;
    const char *name = local_name(element_name);
    RichTextStyleBits style = current_style(st);

    if (!strcmp(name, "b") || !strcmp(name, "strong")) style |= RICH_TEXT_BOLD;
    else if (!strcmp(name, "i") || !strcmp(name, "em")) style |= RICH_TEXT_ITALIC;
    else if (!strcmp(name, "u")) style |= RICH_TEXT_UNDERLINE;
    else if (!strcmp(name, "s") || !strcmp(name, "strike") || !strcmp(name, "del")) style |= RICH_TEXT_STRIKE;
    for (int i = 0; attr_names[i]; i++)
        if (!strcmp(local_name(attr_names[i]), "style")) style = apply_css(style, attr_values[i]);
    g_array_append_val(st->styles, style);

    if (strcmp(name, "html") != 0 && strcmp(name, "body") != 0) st->content_depth++;
    if (is_block(name)) {
        st->pending_break = FALSE;
        if (st->line_open) push_text(st, "\n", 1, 0);
        st->line_open = FALSE;
    } else if (!strcmp(name, "br")) {
        on_line_break(st);
    }
}

static void on_end_element(GMarkupParseContext *ctx, const char *element_name,
                           gpointer user_data, GError **error) {
    (void)ctx; (void)error;
    ParseState *st = (ParseState *)user_data;
    const char *name = local_name(element_name);
    if (st->styles->len) g_array_set_size(st->styles, st->styles->len - 1);
    if (strcmp(name, "html") != 0 && strcmp(name, "body") != 0 && st->content_depth > 0) st->content_depth--;
    if (is_block(name)) st->pending_break = FALSE;
}

static void on_text(GMarkupParseContext *ctx, const char *text, gsize len,
                    gpointer user_data, GError **error) {
    (void)ctx; (void)error;
    ParseState *st = (ParseState *)user_data;
    if (st->content_depth == 0) {

        gsize i = 0;
        while (i < len && g_ascii_isspace(text[i])) i++;
        if (i == len) return;
    }
    gsize seg = 0;
    for (gsize i = 0; i < len; i++) {
        if (text[i] != '\n' && text[i] != '\r') continue;
        on_inline_text(st, text + seg, i - seg);
        on_line_break(st);
        if (text[i] == '\r' && i + 1 < len && text[i + 1] == '\n') i++;
        seg = i + 1;
    }
    on_inline_text(st, text + seg, len - seg);
}

}

gboolean rich_text_parse(const char *xhtml, RichTextRunFunc cb, gpointer user_data) {
    if (!xhtml) return FALSE;
    ParseState st = {};
    st.text = g_string_new(NULL);
    st.runs = g_array_new(FALSE, FALSE, sizeof(ParsedRun));
    st.styles = g_array_new(FALSE, FALSE, sizeof(RichTextStyleBits));

    static const GMarkupParser parser = { on_start_element, on_end_element, on_text, NULL, NULL };
    GMarkupParseContext *ctx = g_markup_parse_context_new(&parser, (GMarkupParseFlags)0, &st, NULL);
    gboolean ok = g_markup_parse_context_parse(ctx, xhtml, -1, NULL)
               && g_markup_parse_context_end_parse(ctx, NULL);
    g_markup_parse_context_free(ctx);

    if (ok && cb) {
        for (guint i = 0; i < st.runs->len; i++) {
            ParsedRun *r = &g_array_index(st.runs, ParsedRun, i);
            cb(st.text->str + r->start, r->len, r->style, user_data);
        }
    }
    g_string_free(st.text, TRUE);
    g_array_free(st.runs, TRUE);
    g_array_free(st.styles, TRUE);
    return ok;
}

struct RichTextWriter {
    GString *body;
    gboolean any_style;
    gboolean in_paragraph;
    gboolean paragraph_has_text;
};

RichTextWriter *rich_text_writer_new(void) {
    RichTextWriter *w = g_new0(RichTextWriter, 1);
    w->body = g_string_new(NULL);
    return w;
}

static void writer_open_paragraph(RichTextWriter *w) {
    if (w->in_paragraph) return;
    g_string_append(w->body, "<p>");
    w->in_paragraph = TRUE;
    w->paragraph_has_text = FALSE;
}

static void writer_close_paragraph(RichTextWriter *w) {
    writer_open_paragraph(w);
    if (!w->paragraph_has_text) g_string_append(w->body, "<br/>");
    g_string_append(w->body, "</p>");
    w->in_paragraph = FALSE;
}

static void writer_append_span(RichTextWriter *w, const char *text, gsize len, RichTextStyleBits style) {
    if (len == 0) return;
    writer_open_paragraph(w);
    w->paragraph_has_text = TRUE;
    char *escaped = g_markup_escape_text(text, (gssize)len);
    if (style) {
        w->any_style = TRUE;
        g_string_append(w->body, "<span style=\"");
        if (style & RICH_TEXT_BOLD) g_string_append(w->body, "font-weight:bold;");
        if (style & RICH_TEXT_ITALIC) g_string_append(w->body, "font-style:italic;");
        if (style & (RICH_TEXT_UNDERLINE | RICH_TEXT_STRIKE)) {

            g_string_append(w->body, "text-decoration:");
            if (style & RICH_TEXT_UNDERLINE) g_string_append(w->body, "underline");
            if ((style & RICH_TEXT_UNDERLINE) && (style & RICH_TEXT_STRIKE)) g_string_append_c(w->body, ' ');
            if (style & RICH_TEXT_STRIKE) g_string_append(w->body, "line-through");
            g_string_append_c(w->body, ';');
        }
        if (RICH_TEXT_SIZE(style)) g_string_append_printf(w->body, "font-size:%dpt;", RICH_TEXT_SIZE(style));
        if (RICH_TEXT_HAS_COLOR(style)) g_string_append_printf(w->body, "color:#%06x;", RICH_TEXT_COLOR(style));
        g_string_append(w->body, "\">");
        g_string_append(w->body, escaped);
        g_string_append(w->body, "</span>");
    } else {
        g_string_append(w->body, escaped);
    }
    g_free(escaped);
}

void rich_text_writer_append(RichTextWriter *w, const char *text, gssize len, RichTextStyleBits style) {
    if (!w || !text) return;
    gsize n = len < 0 ? strlen(text) : (gsize)len;
    gsize seg = 0;
    for (gsize i = 0; i < n; i++) {
        if (text[i] != '\n') continue;
        writer_append_span(w, text + seg, i - seg, style);
        writer_close_paragraph(w);
        seg = i + 1;
    }
    writer_append_span(w, text + seg, n - seg, style);
}

char *rich_text_writer_finish(RichTextWriter *w) {
    if (!w) return NULL;
    char *out = NULL;
    if (w->any_style) {
        writer_close_paragraph(w);
        out = g_strdup_printf("<?xml version=\"1.0\"?>"
                              "<body xmlns=\"http://www.w3.org/1999/xhtml\""
                              " xmlns:xfa=\"http://www.xfa.org/schema/xfa-data/1.0/\""
                              " xfa:spec=\"2.0.2\">%s</body>", w->body->str);
    }
    g_string_free(w->body, TRUE);
    g_free(w);
    return out;
}
