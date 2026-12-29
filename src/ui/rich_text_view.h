#ifndef PDFVIEWER_RICH_TEXT_VIEW_H
#define PDFVIEWER_RICH_TEXT_VIEW_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

void rich_text_view_enable_formatting(GtkTextView *tv);

void rich_text_view_load(GtkTextView *tv, const char *rich, const char *plain);

char *rich_text_view_serialize(GtkTextView *tv);

#define RICH_TEXT_FONT_FAMILY "Helvetica, Nimbus Sans, Liberation Sans, Arial, sans-serif"

const char *rich_text_font_family(void);

double rich_text_base_font_px(double zoom);

void rich_text_view_set_base_font(GtkTextView *tv, double px, const double rgb[3]);

void rich_text_pango_layout_set(PangoLayout *layout, const char *rich, const char *plain);

#ifdef __cplusplus
}
#endif

#endif
