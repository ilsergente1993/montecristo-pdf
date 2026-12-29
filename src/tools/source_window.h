#ifndef PDFVIEWER_SOURCE_WINDOW_H
#define PDFVIEWER_SOURCE_WINDOW_H

#include <glib.h>

struct App;
struct Tab;
struct Result;

#ifdef __cplusplus
extern "C" {
#endif

void trigger_open_pdf_source(struct App *app);

void source_window_handle_progress_result(struct App *app, struct Result *r);
void source_window_handle_extract_result(struct App *app, struct Result *r);
void source_window_handle_save_result(struct App *app, struct Result *r);

#ifdef __cplusplus
}
#endif

#endif
