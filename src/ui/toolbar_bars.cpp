#include "toolbar_bars.h"

#include "../app/app_state.h"
#include "../core/app_log.h"
#include "../core/tab.h"
#include "window_shell.h"

#ifdef ENABLE_HARDENING
#define LOG_UI(...) ((void)0)
#else
#define LOG_UI(...) app_log("UI", __VA_ARGS__)
#endif

namespace {

struct ToolbarBarDef {
    ToolbarBarId id;
    const char *name;
    GtkWidget *App::*bar_field;
    GtkWidget *App::*toggle_field;
    gboolean (*available)(App *, Tab *);
    void (*sync_widgets)(App *);
    void (*on_opened)(App *);
    void (*on_closed)(App *);
};

const ToolbarBarDef BARS[] = {
    { TOOLBAR_BAR_SEARCH, "Search", &App::search_bar, &App::search_toggle_btn,
      search_bar_is_available, search_bar_sync_widgets, search_bar_on_opened, search_bar_on_closed },
#ifdef PDFVIEWER_WITH_ANNOTATIONS
    { TOOLBAR_BAR_ANNOT, "Annotate", &App::annot_bar, &App::annot_toggle_btn,
      annot_bar_is_available, annot_bar_sync_widgets, annot_bar_on_opened, annot_bar_on_closed },
#endif
    { TOOLBAR_BAR_PROTECT, "Protect", &App::protect_bar, &App::protect_toggle_btn,
      protect_bar_is_available, protect_bar_sync_widgets, protect_bar_on_opened, protect_bar_on_closed },
#ifdef PDFVIEWER_WITH_ORGANIZE
    { TOOLBAR_BAR_ORGANIZE, "Organize", &App::organize_bar, &App::organize_toggle_btn,
      organize_bar_is_available, organize_bar_sync_widgets, organize_bar_on_opened, organize_bar_on_closed },
#endif
};

constexpr int BARS_N = (int)(sizeof(BARS) / sizeof(BARS[0]));
static_assert(BARS_N == TOOLBAR_BAR_COUNT - 1,
              "every ToolbarBarId other than TOOLBAR_BAR_NONE must have its row in BARS");

const ToolbarBarDef *def_for(ToolbarBarId id) {
    for (int i = 0; i < BARS_N; i++) {
        if (BARS[i].id == id) return &BARS[i];
    }
    return nullptr;
}

}

const char *toolbar_bar_name(ToolbarBarId id) {
    const ToolbarBarDef *def = def_for(id);
    return def ? def->name : "none";
}

ToolbarBarId toolbar_bars_active(App *app) {
    return tab_toolbar_bar_get(app->activeTab());
}

gboolean toolbar_bars_available(App *app, ToolbarBarId id) {
    const ToolbarBarDef *def = def_for(id);
    if (!def) return FALSE;
    Tab *tab = app->activeTab();

    if (!tab) return FALSE;
#ifdef PDFVIEWER_WITH_ORGANIZE

    if (id != TOOLBAR_BAR_ORGANIZE && tab_toolbar_bar_get(tab) == TOOLBAR_BAR_ORGANIZE) return FALSE;
#endif
    return def->available(app, tab);
}

static void toolbar_bars_set_open(App *app, ToolbarBarId wanted) {
    Tab *tab = app->activeTab();

    if (!tab) {
        toolbar_bars_sync(app);
        return;
    }

    ToolbarBarId current = tab_toolbar_bar_get(tab);
    if (current == wanted) {
        toolbar_bars_sync(app);
        return;
    }

    tab_toolbar_bar_set(tab, wanted);
    LOG_UI("user interaction: toolbar bar %s -> %s, doc=%d",
           toolbar_bar_name(current), toolbar_bar_name(wanted), tab_doc_id(tab));

    const ToolbarBarDef *old_def = def_for(current);
    if (old_def && old_def->on_closed) old_def->on_closed(app);

    toolbar_bars_sync(app);

    const ToolbarBarDef *new_def = def_for(wanted);
    if (new_def && new_def->on_opened) new_def->on_opened(app);
}

void toolbar_bars_open(App *app, ToolbarBarId id) {
    if (!def_for(id)) return;
    if (!toolbar_bars_available(app, id)) {

        LOG_UI("toolbar bar %s requested but not available for the active tab", toolbar_bar_name(id));

        toolbar_bars_sync(app);
        return;
    }
    toolbar_bars_set_open(app, id);
}

void toolbar_bars_close(App *app, ToolbarBarId id) {
    if (toolbar_bars_active(app) != id) {

        toolbar_bars_sync(app);
        return;
    }
    toolbar_bars_set_open(app, TOOLBAR_BAR_NONE);
}

void toolbar_bars_toggle(App *app, ToolbarBarId id) {
    if (toolbar_bars_active(app) == id) toolbar_bars_set_open(app, TOOLBAR_BAR_NONE);
    else toolbar_bars_open(app, id);
}

void toolbar_bars_sync(App *app) {

    if (!app || app->ui_torn_down) return;
    Tab *tab = app->activeTab();
    ToolbarBarId open = tab_toolbar_bar_get(tab);

    if (open != TOOLBAR_BAR_NONE && !toolbar_bars_available(app, open)) {
        const ToolbarBarDef *stale = def_for(open);
        tab_toolbar_bar_set(tab, TOOLBAR_BAR_NONE);
        if (stale && stale->on_closed) stale->on_closed(app);
        open = TOOLBAR_BAR_NONE;
    }

    for (int i = 0; i < BARS_N; i++) {
        const ToolbarBarDef *def = &BARS[i];
        gboolean available = toolbar_bars_available(app, def->id);
        gboolean show = (def->id == open);

        if (def->sync_widgets) def->sync_widgets(app);

        GtkWidget *toggle = app->*def->toggle_field;
        if (toggle) {

            gtk_widget_set_sensitive(toggle, available);

            if (GTK_IS_TOGGLE_BUTTON(toggle)) {
                gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(toggle), show);
            }
        }

        GtkWidget *bar = app->*def->bar_field;
        if (bar && open != TOOLBAR_BAR_NONE) gtk_widget_set_visible(bar, show);
    }
    overlay_bars_sync(app);
}
