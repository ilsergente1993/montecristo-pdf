#ifndef PDFVIEWER_FILE_WATCH_H
#define PDFVIEWER_FILE_WATCH_H

#include <glib.h>

struct App;
struct Tab;

#ifdef __cplusplus
extern "C" {
#endif

void tab_watch_start(struct App *app, struct Tab *tab);

void tab_watch_note_loaded(struct Tab *tab);

void tab_watch_stop(struct Tab *tab);

gboolean file_watch_pdf_tail_ok(const char *path);

#ifdef __cplusplus
}
#endif

#endif
