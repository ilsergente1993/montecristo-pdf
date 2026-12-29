#include "doc_state.h"

#include "app_state.h"
#include "../core/tab_full.h"

void doc_state_capture(Tab *tab) {
    if (!tab || !tab->doc_loaded || !tab->path) return;

    DocState *st = &tab->session;
    st->page = tab->currentTopPage();
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));

    double v = gtk_adjustment_get_value(vadj);
    gboolean page_ok = (tab->zoom > 0 && st->page >= 0 && st->page < tab->page_count);
    st->y_pt = page_ok ? (v - tab->pages[st->page].y_offset) / tab->zoom : 0.0;

    GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));
    double h = gtk_adjustment_get_value(hadj);
    st->x_pt = page_ok ? (h - tab->pages[st->page].x_offset) / tab->zoom : 0.0;
    st->zoom = tab->zoom;
    st->fit_width = tab->layout.auto_fit_width;
    st->rotation = tab->rotation;
    st->continuous = tab->layout.continuous_mode;
    st->dual = tab->layout.dual_mode;
    st->toc_open = tab->toc_open;
    st->valid = TRUE;
}

void doc_state_store_tab(Tab *tab) {
    if (!tab || !tab->path || !tab->session.valid) return;
    doc_state_put(tab->path, &tab->session);
}

void doc_state_store_all(App *app) {
    if (!app || !app->tabs) return;
    for (guint i = 0; i < app->tabs->len; i++) {
        doc_state_store_tab((Tab *)g_ptr_array_index(app->tabs, i));
    }
    doc_state_flush();
}
