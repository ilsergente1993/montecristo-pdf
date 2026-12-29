#include "cli_apply.h"

#ifdef PDFVIEWER_WITH_CLI_OPTIONS

#include <gtk/gtk.h>

#include "app_state.h"
#include "../core/tab_full.h"
#include "../core/app_log.h"
#include "../core/constants.h"
#include "../tools/search_engine.h"
#include "../ui/toc_panel.h"
#include "../ui/toolbar_bars.h"
#include "../view/undercover_bin.h"

static void apply_now(App *app, Tab *tab, const CliOptions *o) {
    LOG_UI("cli: applying options to doc=%d (zoom_mode=%d page=%d rotate=%d layout=%d columns=%d search=%s toc=%d)",
           tab->doc_id, (int)o->zoom_mode, o->page, o->rotation, o->continuous, o->dual,
           o->search ? "yes" : "no", (int)o->toc);

    if (o->undercover && !tab->cover.active) {
        tab->cover.active = TRUE;
        undercover_refresh(tab);
    }

    if (o->rotation >= 0) tab->setRotation(o->rotation);
    if (o->continuous >= 0) tab->setContinuousMode(o->continuous ? TRUE : FALSE);
    if (o->dual >= 0) tab->setDualMode(o->dual ? TRUE : FALSE);

    int page0 = -1;
    if (o->page > 0 && tab->page_count > 0) {
        page0 = o->page - 1;
        if (page0 >= tab->page_count) {
            LOG_UI("cli: --page=%d past the end (%d pages): last page", o->page, tab->page_count);
            page0 = tab->page_count - 1;
        }
        tab->gotoPageY(page0, 0);
    }

    switch (o->zoom_mode) {
    case CLI_ZOOM_PERCENT:
        tab->layout.auto_fit_width = FALSE;
        tab->layout.fit_page_pending = FALSE;
        tab->setZoom((float)(o->zoom_percent / 100.0 * ZOOM_DPI_SCALE));
        break;
    case CLI_ZOOM_FIT_WIDTH:
        tab->layout.fit_page_pending = FALSE;
        tab->relayout();
        tab->fitWidth();

        tab->layout.auto_fit_width = TRUE;
        break;
    case CLI_ZOOM_FIT_PAGE:
        tab->layout.auto_fit_width = FALSE;
        if (tab->ui.scrolled && gtk_widget_get_height(tab->ui.scrolled) > 0) {
            tab->layout.fit_page_pending = FALSE;
            tab->fitPage();
        } else {

            tab->layout.fit_page_pending = TRUE;
        }
        break;
    case CLI_ZOOM_NONE:
        break;
    }

    if (page0 >= 0) {
        tab->gotoPageY(page0, 0);
#ifdef PDFVIEWER_WITH_SESSION
        tab->restoreScroll(page0, 0, 0);
#endif
    }

    if (o->toc) {
        tab->toc_open = TRUE;
        if (app->activeTab() == tab) ui_toc_sync(app);
    }

    if (o->search && *o->search) {
        tab->search.case_sensitive = o->search_case;
        tab->search.use_regex = o->search_regex;
        tab->search.whole_word = o->search_word;
        if (app->activeTab() == tab) search_engine_open(app);
        tab->startSearch(o->search);
        if (app->activeTab() == tab) {
            search_bar_sync_widgets(app);
            search_engine_update_label(app);
        }
    }
}

void cli_apply_to_tab(App *app, Tab *tab, const CliOptions *opts) {
    if (!app || !tab || !cli_options_has_document_effect(opts)) return;
    if (!tab->doc_loaded) {

        cli_options_free(tab->cli_view);
        tab->cli_view = cli_options_dup(opts);
        return;
    }
    apply_now(app, tab, opts);
}

void cli_apply_pending(App *app, Tab *tab) {
    if (!app || !tab || !tab->cli_view) return;
    CliOptions *o = tab->cli_view;
    tab->cli_view = NULL;
    apply_now(app, tab, o);
    cli_options_free(o);
}

void cli_apply_to_window(App *app, const CliOptions *opts, gboolean had_files) {
    if (!app || !opts) return;
    if (opts->fullscreen && app->window) gtk_window_fullscreen(GTK_WINDOW(app->window));
    if (!had_files) {

        Tab *tab = app->activeTab();
        if (tab) cli_apply_to_tab(app, tab, opts);
    }
}

#else

void cli_apply_to_tab(struct App *, struct Tab *, const CliOptions *) {}
void cli_apply_pending(struct App *, struct Tab *) {}
void cli_apply_to_window(struct App *, const CliOptions *, gboolean) {}
#endif
