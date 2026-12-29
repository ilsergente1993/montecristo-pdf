#include "app_bridge.h"

#include <glib/gi18n.h>
#include <string.h>

#include "app_state.h"
#include "open_failure_policy.h"
#include "../core/tab_full.h"
#include "../core/app_log.h"
#include "../core/job.h"
#include "../core/document_format.h"
#include "../core/sig_rewrite_warning.h"
#include "../model/save_target_policy.h"
#include "../model/flatten_candidates.h"
#include "../model/tab_annotations.h"
#include "../model/tab_watermark.h"
#include "../ui/toolbar_bars.h"
#ifdef PDFVIEWER_WITH_ORGANIZE
#include "../model/organize.h"
#include "organize_jobs.h"
#include "../tools/organize_bar.h"
#endif

extern "C" {

GtkWidget *app_main_window(App *app) { return app->window; }
Tab *app_active_tab(App *app) { return app->activeTab(); }
Tab *app_tab_by_doc_id(App *app, int doc_id) { return app->tabByDocId(doc_id); }

gboolean tab_can_annotate(Tab *tab) {
    return tab && tab->doc_loaded && format_supports(tab->format, FEATURE_ANNOTATE);
}
int tab_doc_id(Tab *tab) { return tab->doc_id; }

int annot_tool_get(Tab *tab) { return (int)tab->annots.tool; }
void annot_tool_set(Tab *tab, int tool) {

    if (tab->annots.tool == ANNOT_TOOL_SELECT && tool != ANNOT_TOOL_SELECT) tab->clearAnnotSelection();

    const gboolean was_building = tab->annots.poly_building;
    if (was_building) tab->polyFinish(TRUE);
    tab->annots.tool = (AnnotTool)tool;

    if (was_building && tab->app) toolbar_bars_sync(tab->app);
}

void annot_add_link(Tab *tab, const char *text, const char *url) { tab->insertLinkAnnot(text, url); }

void annot_color_get(Tab *tab, double out_rgb[3]) {
    out_rgb[0] = tab->annots.color[0];
    out_rgb[1] = tab->annots.color[1];
    out_rgb[2] = tab->annots.color[2];
}
void annot_color_set(Tab *tab, double r, double g, double b) {
    tab->annots.color[0] = r;
    tab->annots.color[1] = g;
    tab->annots.color[2] = b;
}

void annot_selection_apply_style(Tab *tab, gboolean color, gboolean width) {
    tab->applyStyleToSelection(color, width);
}

guint annot_stroke_count(Tab *tab) { return tab->annots.strokes->len; }

guint annot_total_count(Tab *tab) {
    return tab->annots.strokes->len + tab->annots.text_markups->len + tab->annots.text_annots->len;
}

gboolean annot_has_flatten_candidate(Tab *tab) {

    const WatermarkConfig *wm = tab->watermark;
    if (wm && wm->text && *wm->text) {
        if (wm->page_mode != WATERMARK_PAGES_RANGE) return TRUE;
        for (int p = 0; p < tab->page_count; p++)
            if (watermark_page_in_range(wm->page_range, p + 1)) return TRUE;
    }
    if (flatten_file_has_candidate((const int *)tab->annots.flatten_file_objs->data,
                                   (int)tab->annots.flatten_file_objs->len,
                                   (const int *)tab->annots.deleted_pdf_annots->data,
                                   (int)tab->annots.deleted_pdf_annots->len))
        return TRUE;
    const gboolean building = tab->annots.drawing || tab->annots.poly_building;
    for (guint i = 0; i < tab->annots.strokes->len; i++) {
        const Stroke *s = (const Stroke *)g_ptr_array_index(tab->annots.strokes, i);
        if (flatten_stroke_is_candidate(s->from_pdf, s->dirty, s->n_pts,
                                        building && i + 1 == tab->annots.strokes->len))
            return TRUE;
    }
    for (guint i = 0; i < tab->annots.text_markups->len; i++) {
        const TextMarkup *m = (const TextMarkup *)g_ptr_array_index(tab->annots.text_markups, i);
        if (flatten_markup_is_candidate(m->from_pdf, m->dirty, m->n_quads)) return TRUE;
    }
    for (guint i = 0; i < tab->annots.text_annots->len; i++) {
        const TextAnnot *t = (const TextAnnot *)g_ptr_array_index(tab->annots.text_annots, i);
        if (flatten_item_is_written(t->from_pdf, t->dirty)) return TRUE;
    }
    return FALSE;
}

void annot_clear_all_strokes_and_redraw(Tab *tab) {
    LOG_UI("user interaction: confirmed clear annotations, doc=%d (%u strokes)", tab->doc_id, tab->annots.strokes->len);
    tab->pushUndoCheckpoint();

    guint had_from_pdf = 0;
    for (guint i = 0; i < tab->annots.strokes->len; i++) {
        Stroke *s = (Stroke *)g_ptr_array_index(tab->annots.strokes, i);
        if (s->from_pdf) { tab->recordDeletedPdfAnnot(s->pdf_obj_num); had_from_pdf++; }
    }
    for (guint i = 0; i < tab->annots.text_markups->len; i++) {
        TextMarkup *m = (TextMarkup *)g_ptr_array_index(tab->annots.text_markups, i);
        if (m->from_pdf) { tab->recordDeletedPdfAnnot(m->pdf_obj_num); had_from_pdf++; }
    }
    for (guint i = 0; i < tab->annots.text_annots->len; i++) {
        TextAnnot *t = (TextAnnot *)g_ptr_array_index(tab->annots.text_annots, i);
        if (t->from_pdf) { tab->recordDeletedPdfAnnot(t->pdf_obj_num); had_from_pdf++; }
    }
    tab->clearAllStrokes();
    tab->clearAnnotSelection();

    tab->annots.dirty = had_from_pdf > 0;
    update_tab_dirty_marker(tab);
    if (had_from_pdf > 0) tab->invalidateAllPageRenders();
    gtk_widget_queue_draw(tab->ui.drawing_area);
}

static Job *build_save_job(Tab *tab, JobType type) {
    tab->closeFieldEditor(TRUE);
    tab->closeTextAnnotEditor(TRUE);

    int n, mn, tn, fn;
    Stroke *copy = deep_copy_strokes(tab->annots.strokes, &n);
    TextMarkup *markup_copy = deep_copy_text_markups(tab->annots.text_markups, &mn);
    TextAnnot *text_annot_copy = deep_copy_text_annots(tab->annots.text_annots, &tn);
    FormFieldEdit *field_copy = deep_copy_field_edits(tab->forms.edits, &fn);
    WatermarkConfig *watermark_copy = deep_copy_watermark(tab->watermark);

    Job *job = g_new0(Job, 1);
    job->type = type;
    job->doc_id = tab->doc_id;
    job->path = g_strdup(tab->path);
    job->annot_strokes = copy;
    job->annot_stroke_count = n;
    job->annot_text_markups = markup_copy;
    job->annot_text_markup_count = mn;
    job->annot_text_annots = text_annot_copy;
    job->annot_text_annot_count = tn;
    job->field_edits = field_copy;
    job->field_edit_count = fn;
    job->watermark = watermark_copy;

    job->deleted_annot_count = (int)tab->annots.deleted_pdf_annots->len;
    if (job->deleted_annot_count > 0)
        job->deleted_annots = (int *)g_memdup2(tab->annots.deleted_pdf_annots->data,
                                              sizeof(int) * (guint)job->deleted_annot_count);

    job->watermark_current_page = tab->currentTopPage();
    job->safe_rewrite_enabled = tab->app->safe_rewrite_on_save_failure;
#ifdef PDFVIEWER_WITH_ORGANIZE

    if (tab->organize)
        organize_jobs_attach_plan(job, &tab->organize->plan, tab->doc_id, tab->page_count);
#endif
    return job;
}

void document_save(App *app, Tab *tab) {
    if (!tab->doc_loaded) return;
    tab->polyFinish(TRUE);

    if (tab->annots.strokes->len == 0 && tab->annots.text_markups->len == 0 && tab->annots.text_annots->len == 0
        && tab->forms.edits->len == 0 && !tab->watermark && tab->annots.deleted_pdf_annots->len == 0
#ifdef PDFVIEWER_WITH_ORGANIZE
        && !organize_has_changes(tab)
#endif
        ) return;

    Job *job = build_save_job(tab, JOB_SAVE_ANNOTATIONS);
    LOG_UI("user interaction: save annotations, doc=%d, %d strokes, %d text markups, %d text annots, %d form fields, watermark=%s",
           tab->doc_id, job->annot_stroke_count, job->annot_text_markup_count, job->annot_text_annot_count,
           job->field_edit_count, job->watermark ? "yes" : "no");
    app->pushJob(job);
}

struct SaveConfirmRequest {
    App *app;
    int doc_id;
    gboolean feedback;
};

static void on_save_confirmed(GObject *source, GAsyncResult *res, gpointer user_data) {
    SaveConfirmRequest *req = static_cast<SaveConfirmRequest *>(user_data);
    int choice = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), res, NULL);
    Tab *tab = req->app->tabByDocId(req->doc_id);
    if (choice == 1 && tab) {
        LOG_UI("user interaction: confirmed save with pending watermark (flatten), doc=%d", req->doc_id);
        if (req->feedback) req->app->armSaveFeedback(req->doc_id);
        document_save(req->app, tab);
    } else {
        LOG_UI("user interaction: declined save with pending watermark, doc=%d", req->doc_id);
#ifdef PDFVIEWER_WITH_ORGANIZE
        organize_bar_cancel_after_save(tab);
#endif
    }
    delete req;
}

void document_request_save(App *app, Tab *tab, gboolean feedback) {

    RepairState rs = { tab->repair.repaired, tab->repair.by_user, tab->repair.unsaved, tab->repair.pages_failed };
    if (repair_save_redirects(rs, tab->doc_loaded, OPEN_FAILURE_CAN_SAVE)) {
#ifdef PDFVIEWER_WITH_ANNOTATIONS
        (void)feedback;
        document_request_repaired_save(app, tab, REPAIRED_CLOSE_NOTHING);
#endif
        return;
    }
    if (!tab->watermark) {
        if (feedback) app->armSaveFeedback(tab->doc_id);
        document_save(app, tab);
        return;
    }
    GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", _("Flatten the watermark into the pages?"));
    gtk_alert_dialog_set_detail(dialog, _("Saving writes the watermark permanently into the page content. "
                                          "After that it can no longer be edited or removed."));
    const char *buttons[] = { _("Cancel"), _("Save and flatten"), NULL };
    gtk_alert_dialog_set_buttons(dialog, buttons);
    gtk_alert_dialog_set_cancel_button(dialog, 0);
    gtk_alert_dialog_set_default_button(dialog, 0);
    SaveConfirmRequest *req = new SaveConfirmRequest{ app, tab->doc_id, feedback };
    gtk_alert_dialog_choose(dialog, GTK_WINDOW(app->window), NULL, on_save_confirmed, req);
    g_object_unref(dialog);
}

#ifdef PDFVIEWER_WITH_ANNOTATIONS

struct RepairedSaveRequest {
    App *app;
    int doc_id;
    int close_after;
};

static void on_repaired_save_dest(GObject *source, GAsyncResult *res, gpointer user_data) {
    RepairedSaveRequest *req = static_cast<RepairedSaveRequest *>(user_data);
    GFile *file = gtk_file_dialog_save_finish(GTK_FILE_DIALOG(source), res, NULL);
    Tab *tab = req->app->tabByDocId(req->doc_id);
    char *dest = file ? g_file_get_path(file) : NULL;
    if (file) g_object_unref(file);
    if (!tab || !tab->doc_loaded || !dest) {
        if (file && !dest) req->app->showError(_("Save failed: the destination must be a local file."));
        LOG_UI("user interaction: save repaired document cancelled, doc=%d", req->doc_id);
        g_free(dest);
        delete req;
        return;
    }

    size_t n = strlen(dest);
    if (n < 4 || g_ascii_strcasecmp(dest + n - 4, ".pdf") != 0) {
        char *with_ext = g_strconcat(dest, ".pdf", NULL);
        g_free(dest);
        dest = with_ext;
    }
    gboolean same_file = save_target_paths_equal(dest, tab->path);
    if (!same_file) {
        GPtrArray *others = g_ptr_array_new();
        for (guint i = 0; i < req->app->tabs->len; i++) {
            Tab *t = (Tab *)g_ptr_array_index(req->app->tabs, i);
            if (t != tab && t->path) g_ptr_array_add(others, t->path);
        }
        SaveTargetVerdict verdict = save_target_check(dest, tab->path, (const char *const *)others->pdata,
                                                      (int)others->len);
        g_ptr_array_free(others, TRUE);
        if (verdict == SAVE_TARGET_OPEN_IN_TAB) {
            req->app->showError(_("Save failed: the file is open in Montecristo. Choose another name."));
            g_free(dest);
            delete req;
            return;
        }
    }

    Job *job = build_save_job(tab, JOB_SAVE_ANNOTATIONS);
    job->force_rewrite = TRUE;
    job->safe_rewrite_enabled = TRUE;
    if (!same_file) {
        g_free(job->path);
        job->path = g_strdup(dest);
        job->save_as = TRUE;
    }
    tab->repair.close_after_save = req->close_after;
    LOG_UI("user interaction: save repaired document, doc=%d -> %s%s", req->doc_id, dest,
           same_file ? " (over the damaged file)" : "");
    req->app->pushJob(job);
    g_free(dest);
    delete req;
}

static void repaired_save_choose_dest(RepairedSaveRequest *req, Tab *tab) {
    GtkFileDialog *dialog = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dialog, _("Save repaired document"));
    char *base = g_path_get_basename(tab->path);
    gtk_file_dialog_set_initial_name(dialog, base);
    g_free(base);
    GFile *current = g_file_new_for_path(tab->path);
    GFile *parent = g_file_get_parent(current);
    if (parent) gtk_file_dialog_set_initial_folder(dialog, parent);
    g_clear_object(&parent);
    g_object_unref(current);
    gtk_file_dialog_save(dialog, GTK_WINDOW(req->app->window), NULL, on_repaired_save_dest, req);
    g_object_unref(dialog);
}

static void on_repaired_save_sig_confirmed(GObject *source, GAsyncResult *res, gpointer user_data) {
    RepairedSaveRequest *req = static_cast<RepairedSaveRequest *>(user_data);
    int choice = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), res, NULL);
    Tab *tab = req->app->tabByDocId(req->doc_id);
    if (choice == 1 && tab) {
        repaired_save_choose_dest(req, tab);
        return;
    }
    LOG_UI("user interaction: save repaired document declined (signatures), doc=%d", req->doc_id);
    delete req;
}

void document_request_repaired_save(App *app, Tab *tab, int close_after) {
    if (!tab->doc_loaded) return;
    tab->polyFinish(TRUE);
    RepairedSaveRequest *req = new RepairedSaveRequest{ app, tab->doc_id, close_after };

    char *warning = sig_rewrite_warning_text(sig_rewrite_count(tab->signed_count, tab->sigs.count));
    if (!warning) {
        repaired_save_choose_dest(req, tab);
        return;
    }
    GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", _("Save the repaired document?"));
    gtk_alert_dialog_set_detail(dialog, warning);
    const char *buttons[] = { _("Cancel"), _("Continue"), NULL };
    gtk_alert_dialog_set_buttons(dialog, buttons);
    gtk_alert_dialog_set_cancel_button(dialog, 0);
    gtk_alert_dialog_set_default_button(dialog, 1);
    gtk_alert_dialog_choose(dialog, GTK_WINDOW(app->window), NULL, on_repaired_save_sig_confirmed, req);
    g_object_unref(dialog);
    g_free(warning);
}
#endif

void document_flatten_annots(App *app, Tab *tab) {
    if (!tab->doc_loaded) return;
    tab->polyFinish(TRUE);

    Job *job = build_save_job(tab, JOB_FLATTEN_ANNOTATIONS);
    LOG_UI("user interaction: flatten annotations, doc=%d, %d pending strokes, %d pending text markups, "
           "%d pending text annots, %d pending form fields, pending watermark=%s",
           tab->doc_id, job->annot_stroke_count, job->annot_text_markup_count, job->annot_text_annot_count,
           job->field_edit_count, job->watermark ? "yes" : "no");
    app->pushJob(job);
}

}
