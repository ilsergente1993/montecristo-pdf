#include "app_state.h"
#include "open_failure_policy.h"

#include <glib/gi18n.h>
#include <gtk/gtk.h>

#include "../core/types.h"
#include "../core/constants.h"
#include "../core/job.h"
#include "../core/app_log.h"
#include "../core/tab.h"
#include "../core/tab_full.h"
#include "../core/queue_supersede.h"
#ifdef PDFVIEWER_WITH_ORGANIZE
#include "../model/organize.h"
#endif

struct RenderSupersede { int doc_id, page_no; guint generation; };
static int render_is_superseded(gpointer item, gpointer user_data) {
    const Job *j = (const Job *)item;
    const RenderSupersede *k = (const RenderSupersede *)user_data;
    return j->type == JOB_RENDER && j->doc_id == k->doc_id && j->page_no == k->page_no &&
           j->generation == k->generation;
}
static void render_job_free(gpointer item) { job_free((Job *)item); }

void App::dropSupersededRender(int doc_id, int page_no, guint generation) {
    RenderSupersede k = { doc_id, page_no, generation };
    int n = queue_supersede(jobs, render_is_superseded, render_job_free, &k);
    if (n > 0) LOG_UI("render superseded: doc=%d page=%d, %d queued job(s) dropped", doc_id, page_no, n);
}

void App::pushJob(Job *job) {
    LOG_UI("queue job %s (doc=%d)", job_type_name(job->type), job->doc_id);
    g_async_queue_push(jobs, job);
}

void App::pushJobUrgent(Job *job) {
    LOG_UI("queue job %s (doc=%d) [urgent]", job_type_name(job->type), job->doc_id);
    g_async_queue_push_front(jobs, job);
}

GArray *App::cancelStaleRenderJobs(int doc_id, int keep_lo, int keep_hi) {
    GArray *cancelled = g_array_new(FALSE, FALSE, sizeof(int));
    g_async_queue_lock(jobs);

    GPtrArray *survivors = g_ptr_array_new();
    Job *j;
    while ((j = (Job *)g_async_queue_try_pop_unlocked(jobs)) != NULL) {

        if (j->type == JOB_RENDER && j->generation != PRINT_GENERATION && j->doc_id == doc_id &&
            (j->page_no < keep_lo || j->page_no > keep_hi)) {
            g_array_append_val(cancelled, j->page_no);
            job_free(j);
        } else {
            g_ptr_array_add(survivors, j);
        }
    }

    for (guint i = 0; i < survivors->len; i++) {
        g_async_queue_push_unlocked(jobs, g_ptr_array_index(survivors, i));
    }
    g_ptr_array_free(survivors, TRUE);
    g_async_queue_unlock(jobs);
    return cancelled;
}

void App::showError(const char *msg) {
    gtk_label_set_text(GTK_LABEL(error_label), msg);
    gtk_widget_set_visible(error_banner, TRUE);
}

void App::hideError() {
    gtk_widget_set_visible(error_banner, FALSE);
}

static void save_button_restore(App *app) {
    gtk_button_set_label(GTK_BUTTON(app->save_button), _("Save"));
    gtk_widget_add_css_class(app->save_button, "suggested-action");
    gtk_widget_set_can_target(app->save_button, TRUE);
}

static gboolean on_save_feedback_timeout(gpointer data) {
    App *app = (App *)data;
    app->save_feedback_source = 0;
    if (!app->save_button) return G_SOURCE_REMOVE;
    save_button_restore(app);
    Tab *tab = app->activeTab();
    gboolean dirty = tab && (tab->annots.dirty || tab->forms.dirty);
#ifdef PDFVIEWER_WITH_ORGANIZE
    dirty = dirty || organize_has_changes(tab);
#endif
    if (tab) {
        RepairState rs = { tab->repair.repaired, tab->repair.by_user, tab->repair.unsaved, tab->repair.pages_failed };

        dirty = dirty || repair_shows_save_button(rs, TRUE, OPEN_FAILURE_CAN_SAVE);
    }
    gtk_widget_set_visible(app->save_button, dirty);
    return G_SOURCE_REMOVE;
}

void App::syncSaveButton(gboolean dirty) {
    if (!save_button) return;
    if (save_feedback_source) {

        if (!dirty) return;
        g_source_remove(save_feedback_source);
        save_feedback_source = 0;
        save_button_restore(this);
    }
    gtk_widget_set_visible(save_button, dirty);
}

void App::armSaveFeedback(int doc_id) {
    save_feedback_armed = TRUE;
    save_feedback_doc_id = doc_id;
}

void App::saveFinished(int doc_id, gboolean ok) {
    if (!save_feedback_armed || save_feedback_doc_id != doc_id) return;
    save_feedback_armed = FALSE;
    if (!ok || !save_button) return;

    Tab *tab = activeTab();
    if (!tab || tab->doc_id != doc_id) return;
    if (save_feedback_source) g_source_remove(save_feedback_source);
    gtk_button_set_label(GTK_BUTTON(save_button), _("Saved!"));
    gtk_widget_remove_css_class(save_button, "suggested-action");
    gtk_widget_set_can_target(save_button, FALSE);
    gtk_widget_set_visible(save_button, TRUE);
    save_feedback_source = g_timeout_add(2000, on_save_feedback_timeout, this);
}

Tab *App::activeTab() {
    if (!notebook || !GTK_IS_NOTEBOOK(notebook) || !tabs) return NULL;
    int idx = gtk_notebook_get_current_page(GTK_NOTEBOOK(notebook));
    if (idx < 0 || idx >= (int)tabs->len) return NULL;
    return (Tab *)g_ptr_array_index(tabs, idx);
}

Tab *App::tabByDocId(int doc_id) {
    for (guint i = 0; i < tabs->len; i++) {
        Tab *t = (Tab *)g_ptr_array_index(tabs, i);
        if (tab_doc_id(t) == doc_id) return t;
    }
    return NULL;
}

Tab *App::findTabForPath(const char *path) {
    if (!path) return NULL;
    char *canonical = g_canonicalize_filename(path, NULL);
    Tab *found = NULL;
    for (guint i = 0; i < tabs->len; i++) {
        Tab *t = (Tab *)g_ptr_array_index(tabs, i);
        if (!t->path) continue;
        char *other = g_canonicalize_filename(t->path, NULL);
        gboolean same = g_strcmp0(other, canonical) == 0;
        g_free(other);
        if (same) { found = t; break; }
    }
    g_free(canonical);
    return found;
}

int App::tabIndex(Tab *tab) {
    for (guint i = 0; i < tabs->len; i++) {
        if (g_ptr_array_index(tabs, i) == tab) return (int)i;
    }
    return -1;
}
