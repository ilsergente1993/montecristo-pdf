#ifndef PDFVIEWER_DOC_STATE_H
#define PDFVIEWER_DOC_STATE_H

#include <glib.h>

struct App;
struct Tab;

#include "../core/doc_state_types.h"

void doc_state_load(void);

void doc_state_flush(void);

DocState doc_state_get(const char *path);

void doc_state_put(const char *path, const DocState *st);

void doc_state_touch(const char *path);

char **doc_state_recent_paths(void);

void doc_state_forget(const char *path);

void doc_state_clear_all(void);

void doc_state_disable(void);

void doc_state_capture(struct Tab *tab);

void doc_state_store_tab(struct Tab *tab);

void doc_state_store_all(struct App *app);

#endif
