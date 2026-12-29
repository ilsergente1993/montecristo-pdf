#ifndef PDFVIEWER_TOOLBAR_BARS_H
#define PDFVIEWER_TOOLBAR_BARS_H

#include <gtk/gtk.h>

#include "../core/types.h"

#ifdef __cplusplus
extern "C" {
#endif

ToolbarBarId toolbar_bars_active(App *app);

gboolean toolbar_bars_available(App *app, ToolbarBarId id);

void toolbar_bars_open(App *app, ToolbarBarId id);

void toolbar_bars_close(App *app, ToolbarBarId id);

void toolbar_bars_toggle(App *app, ToolbarBarId id);

void toolbar_bars_sync(App *app);

const char *toolbar_bar_name(ToolbarBarId id);

gboolean search_bar_is_available(App *app, Tab *tab);
void search_bar_sync_widgets(App *app);
void search_bar_on_opened(App *app);
void search_bar_on_closed(App *app);

gboolean annot_bar_is_available(App *app, Tab *tab);
void annot_bar_sync_widgets(App *app);
void annot_bar_on_opened(App *app);
void annot_bar_on_closed(App *app);

gboolean protect_bar_is_available(App *app, Tab *tab);
void protect_bar_sync_widgets(App *app);
void protect_bar_on_opened(App *app);
void protect_bar_on_closed(App *app);

#ifdef PDFVIEWER_WITH_ORGANIZE
gboolean organize_bar_is_available(App *app, Tab *tab);
void organize_bar_sync_widgets(App *app);
void organize_bar_on_opened(App *app);
void organize_bar_on_closed(App *app);
#endif

#ifdef __cplusplus
}
#endif

#endif
