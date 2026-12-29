#include "search_engine.h"

#include <glib/gi18n.h>

#include <gtk/gtk.h>
#include <stdio.h>
#include <string.h>

#include "../app/app_state.h"
#include "../core/app_log.h"
#include "../core/tab.h"
#include "../ui/toolbar_bars.h"

static void search_engine_update_label_for_tab(App *app, Tab *tab) {
    if (!tab || !tab_search_needle(tab)) {
        gtk_label_set_text(GTK_LABEL(app->search_label), "");
        return;
    }

    char text[64];
    if (tab_total_hits(tab) == 0) {
        snprintf(text, sizeof(text), "%s", tab_search_done(tab) ? _("no results") : _("searching..."));
    } else if (tab_cur_hit_page(tab) < 0) {
        snprintf(text, sizeof(text), _("%d results"), tab_total_hits(tab));
    } else {
        int ordinal = tab_cur_hit_index(tab) + 1;
        for (int i = 0; i < tab_cur_hit_page(tab); i++) ordinal += tab_page_hit_count(tab, i);
        snprintf(text, sizeof(text), "%d / %d%s", ordinal, tab_total_hits(tab),
                 tab_search_done(tab) ? "" : "...");
    }
    gtk_label_set_text(GTK_LABEL(app->search_label), text);
}

gboolean search_bar_is_available(App *app, Tab *tab) {
    (void)app;
    return tab_has_loaded_document(tab) && tab_supports_search(tab);
}

void search_bar_sync_widgets(App *app) {
    Tab *tab = app->activeTab();
    const char *text = tab_search_needle(tab);

    const char *shown = gtk_editable_get_text(GTK_EDITABLE(app->search_entry));
    if (g_strcmp0(shown, text ? text : "") != 0) {
        gtk_editable_set_text(GTK_EDITABLE(app->search_entry), text ? text : "");
    }
    gtk_widget_set_sensitive(app->search_entry, search_bar_is_available(app, tab));

    app->syncing_search_ui = TRUE;
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(app->search_case_btn), tab && tab_search_case_sensitive(tab));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(app->search_regex_btn), tab && tab_search_use_regex(tab));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(app->search_word_btn), tab && tab_search_whole_word(tab));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(app->search_accents_btn), tab && tab_search_ignore_accents(tab));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(app->search_notes_btn), tab && tab_search_in_notes(tab));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(app->search_forms_btn), tab && tab_search_in_forms(tab));

    gboolean regex_on = tab && tab_search_use_regex(tab);
    gtk_widget_set_sensitive(app->search_case_btn, !regex_on);
    gtk_widget_set_sensitive(app->search_word_btn, !regex_on);
    gtk_widget_set_sensitive(app->search_accents_btn, !regex_on);

    gtk_widget_set_visible(app->search_forms_btn, tab_supports_forms(tab));
    app->syncing_search_ui = FALSE;

    search_engine_update_label_for_tab(app, tab);

    if (app->loading_doc_id < 0) gtk_widget_set_visible(app->loading_label, FALSE);
}

void search_bar_on_opened(App *app) {
    gtk_widget_grab_focus(app->search_entry);
}

void search_bar_on_closed(App *app) {
    Tab *tab = app->activeTab();
    if (tab) tab_clear_search(tab);
    search_engine_update_label_for_tab(app, tab);
    if (app->loading_doc_id < 0) gtk_widget_set_visible(app->loading_label, FALSE);
}

void search_engine_sync_ui(struct App *app) {
    toolbar_bars_sync(app);
}

void search_engine_update_label(struct App *app) {
    search_engine_update_label_for_tab(app, app->activeTab());
}

void search_engine_open(struct App *app) {
    toolbar_bars_open(app, TOOLBAR_BAR_SEARCH);
}

void search_engine_start(struct App *app, const char *text) {
    Tab *tab = app->activeTab();
    if (!tab || !text || !*text) return;
    if (tab_search_needle(tab) && strcmp(tab_search_needle(tab), text) == 0) {
        tab_goto_adjacent_hit(tab, +1);
    } else {
        tab_start_search(tab, text);
    }
    search_engine_update_label_for_tab(app, tab);
}

void search_engine_stop(struct App *app) {
    LOG_UI("user interaction: close search");
    toolbar_bars_close(app, TOOLBAR_BAR_SEARCH);
}

void search_engine_toggle_visible(struct App *app) {
    toolbar_bars_toggle(app, TOOLBAR_BAR_SEARCH);
}

void on_search_bar_toggle_clicked(GtkButton *b, gpointer user_data) {
    (void)b;
    search_engine_toggle_visible((App *)user_data);
}

void search_engine_step(struct App *app, int delta) {
    Tab *tab = app->activeTab();
    if (tab) tab_goto_adjacent_hit(tab, delta);
}

static void search_engine_restart(struct App *app, Tab *tab) {
    if (!tab_search_needle(tab)) return;
    char *needle = g_strdup(tab_search_needle(tab));
    tab_start_search(tab, needle);
    g_free(needle);
    search_engine_update_label_for_tab(app, tab);
}

void search_engine_toggle_case(struct App *app, gboolean active) {
    if (app->syncing_search_ui) return;
    Tab *tab = app->activeTab();
    if (!tab) return;
    tab_set_search_case_sensitive(tab, active);
    LOG_UI("user interaction: search case-sensitive -> %d, doc=%d", active, tab_doc_id(tab));
    search_engine_restart(app, tab);
}

void search_engine_toggle_regex(struct App *app, gboolean active) {
    if (app->syncing_search_ui) return;
    Tab *tab = app->activeTab();
    if (!tab) return;
    tab_set_search_use_regex(tab, active);
    LOG_UI("user interaction: search regex -> %d, doc=%d", active, tab_doc_id(tab));

    search_bar_sync_widgets(app);
    search_engine_restart(app, tab);
}

void search_engine_toggle_word(struct App *app, gboolean active) {
    if (app->syncing_search_ui) return;
    Tab *tab = app->activeTab();
    if (!tab) return;
    tab_set_search_whole_word(tab, active);
    LOG_UI("user interaction: search whole word -> %d, doc=%d", active, tab_doc_id(tab));
    search_engine_restart(app, tab);
}

void search_engine_toggle_accents(struct App *app, gboolean active) {
    if (app->syncing_search_ui) return;
    Tab *tab = app->activeTab();
    if (!tab) return;
    tab_set_search_ignore_accents(tab, active);
    LOG_UI("user interaction: search ignore accents -> %d, doc=%d", active, tab_doc_id(tab));
    search_engine_restart(app, tab);
}

void search_engine_toggle_notes(struct App *app, gboolean active) {
    if (app->syncing_search_ui) return;
    Tab *tab = app->activeTab();
    if (!tab) return;
    tab_set_search_in_notes(tab, active);
    LOG_UI("user interaction: search in notes -> %d, doc=%d", active, tab_doc_id(tab));
    search_engine_restart(app, tab);
}

void search_engine_toggle_forms(struct App *app, gboolean active) {
    if (app->syncing_search_ui) return;
    Tab *tab = app->activeTab();
    if (!tab) return;
    tab_set_search_in_forms(tab, active);
    LOG_UI("user interaction: search in form fields -> %d, doc=%d", active, tab_doc_id(tab));
    search_engine_restart(app, tab);
}
