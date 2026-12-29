#ifndef CORE_RICH_TEXT_H
#define CORE_RICH_TEXT_H

#include <glib.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    RICH_TEXT_BOLD = 1 << 0,
    RICH_TEXT_ITALIC = 1 << 1,
    RICH_TEXT_UNDERLINE = 1 << 2,
    RICH_TEXT_STRIKE = 1 << 3,
} RichTextStyle;

typedef guint64 RichTextStyleBits;

#define RICH_TEXT_DEFAULT_SIZE 10
#define RICH_TEXT_SIZE_MAX 255
#define RICH_TEXT_SIZE_SHIFT 8
#define RICH_TEXT_SIZE_MASK ((RichTextStyleBits)0xff << RICH_TEXT_SIZE_SHIFT)
#define RICH_TEXT_SIZE(style) ((int)(((style) & RICH_TEXT_SIZE_MASK) >> RICH_TEXT_SIZE_SHIFT))

static inline RichTextStyleBits rich_text_with_size(RichTextStyleBits style, int pt) {
    style &= ~RICH_TEXT_SIZE_MASK;
    if (pt > 0 && pt <= RICH_TEXT_SIZE_MAX && pt != RICH_TEXT_DEFAULT_SIZE)
        style |= (RichTextStyleBits)pt << RICH_TEXT_SIZE_SHIFT;
    return style;
}

#define RICH_TEXT_COLOR_SHIFT 16
#define RICH_TEXT_HAS_COLOR_BIT ((RichTextStyleBits)1 << 40)
#define RICH_TEXT_COLOR_MASK (((RichTextStyleBits)0xffffff << RICH_TEXT_COLOR_SHIFT) | RICH_TEXT_HAS_COLOR_BIT)
#define RICH_TEXT_HAS_COLOR(style) (((style) & RICH_TEXT_HAS_COLOR_BIT) != 0)
#define RICH_TEXT_COLOR(style) ((guint32)(((style) >> RICH_TEXT_COLOR_SHIFT) & 0xffffff))

static inline RichTextStyleBits rich_text_with_color(RichTextStyleBits style, gint64 rgb) {
    style &= ~RICH_TEXT_COLOR_MASK;
    if (rgb >= 0)
        style |= (((RichTextStyleBits)rgb & 0xffffff) << RICH_TEXT_COLOR_SHIFT) | RICH_TEXT_HAS_COLOR_BIT;
    return style;
}

typedef void (*RichTextRunFunc)(const char *text, gsize len, RichTextStyleBits style, gpointer user_data);

gboolean rich_text_parse(const char *xhtml, RichTextRunFunc cb, gpointer user_data);

typedef struct RichTextWriter RichTextWriter;
RichTextWriter *rich_text_writer_new(void);
void rich_text_writer_append(RichTextWriter *w, const char *text, gssize len, RichTextStyleBits style);
char *rich_text_writer_finish(RichTextWriter *w);

#ifdef __cplusplus
}
#endif

#endif
