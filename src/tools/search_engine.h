#ifndef PDFVIEWER_SEARCH_ENGINE_H
#define PDFVIEWER_SEARCH_ENGINE_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

struct App;

void search_engine_sync_ui(struct App *app);
void search_engine_update_label(struct App *app);
void search_engine_open(struct App *app);
void search_engine_start(struct App *app, const char *text);
void search_engine_stop(struct App *app);
void search_engine_toggle_visible(struct App *app);
void on_search_bar_toggle_clicked(GtkButton *b, gpointer user_data);
void search_engine_step(struct App *app, int delta);
void search_engine_toggle_case(struct App *app, gboolean active);
void search_engine_toggle_regex(struct App *app, gboolean active);
void search_engine_toggle_word(struct App *app, gboolean active);
void search_engine_toggle_accents(struct App *app, gboolean active);
void search_engine_toggle_notes(struct App *app, gboolean active);
void search_engine_toggle_forms(struct App *app, gboolean active);

#ifdef __cplusplus
}
#endif

#endif
