#include "open_failure.h"

#include <glib/gi18n.h>
#include <string.h>

#include "app_state.h"
#include "../core/tab_full.h"
#include "../core/job.h"
#include "../core/result.h"
#include "../core/app_log.h"
#ifdef PDFVIEWER_WITH_SESSION
#include "doc_state.h"
#endif
#include "tab_lifecycle.h"
#include "open_failure_policy.h"
#include "../model/tab_annotations.h"

enum { OF_CLOSE = OPEN_FAILURE_CHOICE_CLOSE, OF_COPY = OPEN_FAILURE_CHOICE_COPY, OF_REPAIR = OPEN_FAILURE_CHOICE_REPAIR };

typedef struct {
    App *app;
    int doc_id;
    char *detail;
} OpenFailureDialog;

static void open_failure_show(App *app, Tab *tab);

static void open_failure_start_repair(App *app, Tab *tab) {
    LOG_UI("user interaction: repair document, doc=%d", tab->doc_id);
    tab->repair.repairing = TRUE;
    Job *job = g_new0(Job, 1);
    job->type = JOB_OPEN;
    job->doc_id = tab->doc_id;
    job->path = g_strdup(tab->path);
    job->open_dest_uri = g_strdup(tab->pending_dest_uri);
    job->repair = TRUE;
    app->loading_doc_id = tab->doc_id;
    char label[64];
    snprintf(label, sizeof(label), _("Repairing %d%%"), 0);
    gtk_label_set_text(GTK_LABEL(app->loading_label), label);
    gtk_widget_set_visible(app->loading_label, TRUE);
    app->pushJob(job);
}

static void on_open_failure_done(GObject *source, GAsyncResult *res, gpointer user_data) {
    OpenFailureDialog *d = (OpenFailureDialog *)user_data;
    GError *error = NULL;
    int choice = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), res, &error);
    gboolean dismissed = error != NULL;
    if (error) g_clear_error(&error);
    Tab *tab = d->app->tabByDocId(d->doc_id);
    if (tab) {
        OpenFailureAction action = open_failure_action_for_choice(choice, dismissed, tab->repair.error_repairable,
                                                                  tab->repair.error_after_save);
        if (action == OPEN_FAILURE_COPY_AND_RESHOW) {
            GdkDisplay *display = gdk_display_get_default();
            if (display) gdk_clipboard_set_text(gdk_display_get_clipboard(display), d->detail);
            LOG_UI("user interaction: copied open error detail, doc=%d", d->doc_id);

            open_failure_show(d->app, tab);
        } else if (action == OPEN_FAILURE_START_REPAIR) {
            open_failure_start_repair(d->app, tab);
        } else if (action == OPEN_FAILURE_CLOSE_TAB) {

            LOG_UI("user interaction: close tab after open error, doc=%d", d->doc_id);
            close_tab_discard(d->app, tab);
        } else {

            LOG_UI("user interaction: keep tab after failed reload, doc=%d", d->doc_id);
        }
    }
    g_free(d->detail);
    g_free(d);
}

static void open_failure_show(App *app, Tab *tab) {
    if (!tab->repair.error) return;
    tab->repair.error_pending = FALSE;

    char *base = g_path_get_basename(tab->path ? tab->path : "");
    char *title = tab->repair.repair_failed ? g_strdup_printf(_("Unable to repair \"%s\""), base)
                : tab->repair.error_after_save ? g_strdup_printf(_("Unable to reload \"%s\" after saving"), base)
                : g_strdup_printf(_("Unable to open \"%s\""), base);
    g_free(base);

    char *file_line = g_strdup_printf(_("File: %s"), tab->path ? tab->path : "");
    char *detail = g_strdup_printf("%s\n\n%s", tab->repair.error, file_line);
    g_free(file_line);
    char *shown = tab->repair.error_repairable
        ? g_strdup_printf("%s\n\n%s", detail,
                          _("\"Repair\" rebuilds the structure of the document in memory. "
                            "The file is not changed until you save it."))
        : g_strdup(detail);

    GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", title);
    gtk_alert_dialog_set_detail(dialog, shown);
    const char *with_repair[] = { _("Close"), _("Copy details"), _("Repair"), NULL };
    const char *without_repair[] = { _("Close"), _("Copy details"), NULL };
    gtk_alert_dialog_set_buttons(dialog, tab->repair.error_repairable ? with_repair : without_repair);
    gtk_alert_dialog_set_cancel_button(dialog, OF_CLOSE);
    gtk_alert_dialog_set_default_button(dialog, tab->repair.error_repairable ? OF_REPAIR : OF_CLOSE);

    OpenFailureDialog *d = g_new0(OpenFailureDialog, 1);
    d->app = app;
    d->doc_id = tab->doc_id;
    d->detail = detail;
    LOG_UI("open failure dialog: doc=%d repairable=%d repair_failed=%d after_save=%d",
           tab->doc_id, tab->repair.error_repairable, tab->repair.repair_failed, tab->repair.error_after_save);
    gtk_alert_dialog_choose(dialog, GTK_WINDOW(app->window), NULL, on_open_failure_done, d);
    g_object_unref(dialog);
    g_free(title);
    g_free(shown);
}

extern "C" {

void open_failure_on_error(App *app, Tab *tab, Result *r) {
    g_free(tab->repair.error);
    tab->repair.error = g_strdup(r->error);
    OpenErrorDecision dec = open_failure_decide_error(r->open_repairable, r->is_reopen_refresh,
                                                      tab->repair.repairing, OPEN_FAILURE_CAN_SAVE);
    tab->repair.error_after_save = dec.after_save;
    tab->repair.repair_failed = dec.repair_failed;
    tab->repair.error_repairable = dec.repairable;
    tab->repair.repairing = FALSE;
    tab->repair.error_pending = TRUE;
    RepairState none = repair_state_after_error();
    tab->repair.repaired = none.repaired;
    tab->repair.by_user = none.by_user;
    tab->repair.unsaved = none.unsaved;
    tab->repair.pages_failed = none.pages_failed;
#ifdef PDFVIEWER_WITH_SESSION

    if (dec.forget_recent && tab->path) doc_state_forget(tab->path);
#endif
    open_failure_sync_status(app);

    if (app->activeTab() == tab) open_failure_show(app, tab);
}

void open_failure_on_opened(App *app, Tab *tab, Result *r) {
    tab->repair.repairing = FALSE;
    g_free(tab->repair.error);
    tab->repair.error = NULL;
    tab->repair.error_pending = FALSE;
    tab->repair.repair_failed = FALSE;
    RepairState st = repair_state_after_open(r->repaired_by_user, r->repaired_on_open, r->repair_pages_failed);
    tab->repair.repaired = st.repaired;
    tab->repair.by_user = st.by_user;
    tab->repair.unsaved = st.unsaved;
    tab->repair.pages_failed = st.pages_failed;
    open_failure_sync_status(app);
}

void open_failure_on_tab_focus(App *app, Tab *tab) {
    open_failure_sync_status(app);
    if (tab && tab->repair.error_pending) open_failure_show(app, tab);
}

void open_failure_sync_status(App *app) {
    if (!app->repair_label) return;
    Tab *tab = app->activeTab();

    if (!tab || !tab->doc_loaded || !tab->repair.repaired || app->sel_progress_on) {
        gtk_widget_set_visible(app->repair_label, FALSE);
        return;
    }
    char *text;
    const char *tooltip;
    if (tab->repair.by_user && tab->repair.pages_failed > 0) {
        int recovered = tab->page_count - tab->repair.pages_failed;
        text = g_strdup_printf(ngettext("Repaired document: %d of %d page recovered",
                                        "Repaired document: %d of %d pages recovered",
                                        (unsigned long)tab->page_count),
                               recovered, tab->page_count);
    } else if (tab->repair.by_user) {
        text = g_strdup(tab->repair.unsaved ? _("Repaired document, not saved") : _("Repaired document"));
    } else {
        text = g_strdup(_("File structure repaired on open"));
    }
#ifdef PDFVIEWER_WITH_ANNOTATIONS
    tooltip = tab->repair.by_user
        ? _("The structure of the file was rebuilt in memory. \"Save\" writes an intact file: "
            "you choose where, the damaged file too.")
        : _("The file has a damaged structure, rebuilt in memory on open. \"Save\" writes an intact file.");
#else
    tooltip = _("The file has a damaged structure, rebuilt in memory on open.");
#endif
    gtk_label_set_text(GTK_LABEL(app->repair_label), text);
    gtk_widget_set_tooltip_text(app->repair_label, tooltip);
    gtk_widget_set_visible(app->repair_label, TRUE);
    g_free(text);
}

void open_failure_repair_progress(App *app, int doc_id, int pct) {
    if (app->loading_doc_id != doc_id) return;
    char label[64];
    snprintf(label, sizeof(label), _("Repairing %d%%"), pct);
    gtk_label_set_text(GTK_LABEL(app->loading_label), label);
    gtk_widget_set_visible(app->loading_label, TRUE);
}

}
