#ifndef OPEN_FAILURE_H
#define OPEN_FAILURE_H

#include <gtk/gtk.h>

struct App;
struct Tab;
struct Result;

#ifdef __cplusplus
extern "C" {
#endif

void open_failure_on_error(struct App *app, struct Tab *tab, struct Result *r);

void open_failure_on_opened(struct App *app, struct Tab *tab, struct Result *r);

void open_failure_on_tab_focus(struct App *app, struct Tab *tab);

void open_failure_sync_status(struct App *app);

void open_failure_repair_progress(struct App *app, int doc_id, int pct);

#ifdef __cplusplus
}
#endif

#endif
