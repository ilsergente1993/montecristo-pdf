#ifndef PDFVIEWER_APP_BRIDGE_H
#define PDFVIEWER_APP_BRIDGE_H

#include <gtk/gtk.h>
#include "../core/types.h"

#ifdef __cplusplus
extern "C" {
#endif

GtkWidget *app_main_window(App *app);
Tab *app_active_tab(App *app);
Tab *app_tab_by_doc_id(App *app, int doc_id);

int tab_doc_id(Tab *tab);

gboolean tab_can_annotate(Tab *tab);

int annot_tool_get(Tab *tab);
void annot_tool_set(Tab *tab, int tool);
void annot_add_link(Tab *tab, const char *text, const char *url);

void annot_color_get(Tab *tab, double out_rgb[3]);
void annot_color_set(Tab *tab, double r, double g, double b);

void annot_selection_apply_style(Tab *tab, gboolean color, gboolean width);

guint annot_stroke_count(Tab *tab);

guint annot_total_count(Tab *tab);

gboolean annot_has_flatten_candidate(Tab *tab);

void annot_clear_all_strokes_and_redraw(Tab *tab);

void document_save(App *app, Tab *tab);

void document_request_save(App *app, Tab *tab, gboolean feedback);

void document_request_repaired_save(App *app, Tab *tab, int close_after);

void document_flatten_annots(App *app, Tab *tab);

#ifdef __cplusplus
}
#endif

#endif
