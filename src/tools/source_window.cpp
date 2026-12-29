#include "source_window.h"

#include <glib/gi18n.h>

#include <gtksourceview/gtksource.h>
#include <string.h>

#include "../core/types.h"
#include "../core/tab_full.h"
#include "../core/job.h"
#include "../core/result.h"
#include "../core/app_log.h"
#include "../app/app_state.h"
#include "../app/tab_lifecycle.h"
#include "../tools/annot_bar.h"
#include "../ui/theme.h"

namespace {

struct SourceObjMarks {
    int obj_num;
    GtkTextMark *start_mark;
    GtkTextMark *dict_end_mark;
};

struct SourceWindow {
    App *app;
    GtkWidget *window;
    GtkWidget *edit_button;
    GtkWidget *save_button;
    GtkWidget *stack;
    GtkWidget *spinner;
    GtkWidget *progress_label;
    GtkWidget *source_view;
    char *path;
    int target_doc_id;
    gboolean dirty;
    gboolean loading;

    gboolean edit_confirmed;
    GArray *obj_marks;
};

void free_source_window(SourceWindow *sw) {
    g_free(sw->path);
    if (sw->obj_marks) g_array_free(sw->obj_marks, TRUE);
    delete sw;
}

SourceWindow *find_source_window(App *app, int target_doc_id) {
    for (guint i = 0; i < app->source_windows->len; i++) {
        SourceWindow *sw = (SourceWindow *)g_ptr_array_index(app->source_windows, i);
        if (sw->target_doc_id == target_doc_id) return sw;
    }
    return NULL;
}

void on_source_buffer_changed(GtkTextBuffer *buffer, gpointer user_data) {
    (void)buffer;
    SourceWindow *sw = (SourceWindow *)user_data;
    sw->dirty = TRUE;
}

void on_edit_confirmed(GObject *source, GAsyncResult *res, gpointer user_data) {
    SourceWindow *sw = (SourceWindow *)user_data;
    GtkAlertDialog *dialog = GTK_ALERT_DIALOG(source);

    int choice = gtk_alert_dialog_choose_finish(dialog, res, NULL);
    if (choice == 1) {
        LOG_UI("user interaction: confirmed PDF source editing, target_doc=%d", sw->target_doc_id);
        sw->edit_confirmed = TRUE;
        gtk_text_view_set_editable(GTK_TEXT_VIEW(sw->source_view), TRUE);
        gtk_widget_set_visible(sw->edit_button, FALSE);
        gtk_widget_set_visible(sw->save_button, TRUE);
        gtk_widget_grab_focus(sw->source_view);
    } else {
        LOG_UI("user interaction: cancelled PDF source editing, target_doc=%d", sw->target_doc_id);
    }
}

void on_edit_button_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    SourceWindow *sw = (SourceWindow *)user_data;
    GtkAlertDialog *dialog = gtk_alert_dialog_new(
        _("Editing the source can irreversibly corrupt the PDF."));
    gtk_alert_dialog_set_detail(dialog,
        _("A syntax error in an object, or an edit to a reference inconsistent with the rest of the "
        "document, can make the file unreadable by other PDF readers (or by this viewer itself). "
        "Are you sure you want to continue?"));
    const char *buttons[] = { _("Cancel"), _("Continue"), NULL };
    gtk_alert_dialog_set_buttons(dialog, buttons);
    gtk_alert_dialog_set_cancel_button(dialog, 0);
    gtk_alert_dialog_set_default_button(dialog, 0);
    gtk_alert_dialog_choose(dialog, GTK_WINDOW(sw->window), NULL, on_edit_confirmed, sw);
    g_object_unref(dialog);
}

void do_save(SourceWindow *sw) {
    if (!sw->obj_marks) return;
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(sw->source_view));
    int count = (int)sw->obj_marks->len;
    SourceObjEdit *edits = g_new0(SourceObjEdit, count > 0 ? count : 1);
    for (int i = 0; i < count; i++) {
        SourceObjMarks *m = &g_array_index(sw->obj_marks, SourceObjMarks, i);
        GtkTextIter start_it, dict_end_it;
        gtk_text_buffer_get_iter_at_mark(buffer, &start_it, m->start_mark);
        gtk_text_buffer_get_iter_at_mark(buffer, &dict_end_it, m->dict_end_mark);

        GtkTextIter value_start_it = start_it;
        gtk_text_iter_forward_line(&value_start_it);
        edits[i].obj_num = m->obj_num;
        edits[i].text = gtk_text_buffer_get_text(buffer, &value_start_it, &dict_end_it, FALSE);
    }

    LOG_UI("user interaction: save PDF source window, target_doc=%d, %d objects", sw->target_doc_id, count);
    Job *job = g_new0(Job, 1);
    job->type = JOB_SAVE_SOURCE;
    job->doc_id = sw->target_doc_id;
    job->path = g_strdup(sw->path);
    job->source_edits = edits;
    job->source_edit_count = count;

    job->safe_rewrite_enabled = sw->app->safe_rewrite_on_save_failure;
    sw->app->pushJob(job);
}

void on_save_button_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    do_save((SourceWindow *)user_data);
}

struct CloseWindowRequest {
    App *app;
    int target_doc_id;
    GtkWidget *window;
};

gboolean destroy_window_idle(gpointer user_data) {
    CloseWindowRequest *req = (CloseWindowRequest *)user_data;
    if (find_source_window(req->app, req->target_doc_id)) gtk_window_destroy(GTK_WINDOW(req->window));
    delete req;
    return G_SOURCE_REMOVE;
}

void on_close_confirmed(GObject *source, GAsyncResult *res, gpointer user_data) {
    CloseWindowRequest *req = (CloseWindowRequest *)user_data;
    GtkAlertDialog *dialog = GTK_ALERT_DIALOG(source);

    int choice = gtk_alert_dialog_choose_finish(dialog, res, NULL);
    SourceWindow *sw = find_source_window(req->app, req->target_doc_id);
    if (sw) {
        if (choice == 2) {
            LOG_UI("user interaction: save before closing PDF source window, target_doc=%d", req->target_doc_id);
            do_save(sw);
            g_idle_add(destroy_window_idle, req);
            return;
        } else if (choice == 1) {
            LOG_UI("user interaction: discard changes and close PDF source window, target_doc=%d", req->target_doc_id);
            g_idle_add(destroy_window_idle, req);
            return;
        } else {
            LOG_UI("user interaction: cancel close PDF source window, target_doc=%d", req->target_doc_id);
        }
    }
    delete req;
}

gboolean on_close_request(GtkWindow *window, gpointer user_data) {
    SourceWindow *sw = (SourceWindow *)user_data;
    if (!sw->dirty) return FALSE;

    char *base = g_path_get_basename(sw->path);
    char msg[512];
    snprintf(msg, sizeof(msg), _("Save changes to the source of \"%s\"?"), base);
    g_free(base);

    GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", msg);
    const char *buttons[] = { _("Cancel"), _("Don't save"), _("Save"), NULL };
    gtk_alert_dialog_set_buttons(dialog, buttons);
    gtk_alert_dialog_set_cancel_button(dialog, 0);
    gtk_alert_dialog_set_default_button(dialog, 2);

    CloseWindowRequest *req = new CloseWindowRequest{ sw->app, sw->target_doc_id, GTK_WIDGET(window) };
    gtk_alert_dialog_choose(dialog, window, NULL, on_close_confirmed, req);
    g_object_unref(dialog);
    return TRUE;
}

void on_window_destroy(GtkWidget *window, gpointer user_data) {
    (void)window;
    SourceWindow *sw = (SourceWindow *)user_data;
    g_ptr_array_remove(sw->app->source_windows, sw);
    free_source_window(sw);
}

SourceWindow *create_source_window(App *app, Tab *owner) {
    SourceWindow *sw = new SourceWindow();
    memset(sw, 0, sizeof(*sw));
    sw->app = app;
    sw->path = g_strdup(owner->path);
    sw->target_doc_id = owner->doc_id;
    sw->loading = TRUE;

    sw->window = gtk_window_new();
    gtk_window_set_default_size(GTK_WINDOW(sw->window), 700, 800);

    gtk_window_set_icon_name(GTK_WINDOW(sw->window), "text-x-generic-symbolic");
    g_signal_connect(sw->window, "close-request", G_CALLBACK(on_close_request), sw);
    g_signal_connect(sw->window, "destroy", G_CALLBACK(on_window_destroy), sw);

    GtkWidget *header = gtk_header_bar_new();

    gtk_header_bar_set_decoration_layout(GTK_HEADER_BAR(header), ":minimize,maximize,close");
    char *base = g_path_get_basename(sw->path);
    char *title_text = g_strdup_printf(_("Source of %s"), base);
    GtkWidget *title_lbl = gtk_label_new(title_text);
    gtk_widget_add_css_class(title_lbl, "title");
    gtk_header_bar_set_title_widget(GTK_HEADER_BAR(header), title_lbl);
    g_free(title_text);
    g_free(base);

    sw->edit_button = gtk_button_new_with_label(_("Edit"));
    gtk_widget_set_visible(sw->edit_button, FALSE);
    g_signal_connect(sw->edit_button, "clicked", G_CALLBACK(on_edit_button_clicked), sw);
    gtk_header_bar_pack_start(GTK_HEADER_BAR(header), sw->edit_button);

    sw->save_button = gtk_button_new_with_label(_("Save"));
    gtk_widget_add_css_class(sw->save_button, "suggested-action");
    gtk_widget_set_visible(sw->save_button, FALSE);
    g_signal_connect(sw->save_button, "clicked", G_CALLBACK(on_save_button_clicked), sw);
    gtk_header_bar_pack_start(GTK_HEADER_BAR(header), sw->save_button);

    GtkWidget *loading_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_valign(loading_box, GTK_ALIGN_CENTER);
    gtk_widget_set_halign(loading_box, GTK_ALIGN_CENTER);
    gtk_widget_set_vexpand(loading_box, TRUE);
    gtk_widget_set_hexpand(loading_box, TRUE);
    sw->spinner = gtk_spinner_new();
    gtk_widget_set_size_request(sw->spinner, 32, 32);
    gtk_spinner_start(GTK_SPINNER(sw->spinner));
    GtkWidget *loading_label = gtk_label_new(_("Loading source..."));
    sw->progress_label = gtk_label_new("");
    gtk_widget_add_css_class(sw->progress_label, "dim-label");
    gtk_box_append(GTK_BOX(loading_box), sw->spinner);
    gtk_box_append(GTK_BOX(loading_box), loading_label);
    gtk_box_append(GTK_BOX(loading_box), sw->progress_label);

    GtkSourceBuffer *buffer = gtk_source_buffer_new(NULL);
    sw->source_view = gtk_source_view_new_with_buffer(buffer);
    gtk_source_view_set_show_line_numbers(GTK_SOURCE_VIEW(sw->source_view), TRUE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(sw->source_view), GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(sw->source_view), TRUE);
    gtk_text_view_set_editable(GTK_TEXT_VIEW(sw->source_view), FALSE);
    g_signal_connect(buffer, "changed", G_CALLBACK(on_source_buffer_changed), sw);
    g_object_unref(buffer);

    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), sw->source_view);
    gtk_widget_set_vexpand(scrolled, TRUE);
    gtk_widget_set_hexpand(scrolled, TRUE);

    sw->stack = gtk_stack_new();
    gtk_stack_add_named(GTK_STACK(sw->stack), loading_box, "loading");
    gtk_stack_add_named(GTK_STACK(sw->stack), scrolled, "editor");
    gtk_stack_set_visible_child_name(GTK_STACK(sw->stack), "loading");

    gtk_window_set_child(GTK_WINDOW(sw->window),
                         ui_window_wrap_header_bar(GTK_WINDOW(sw->window), header, sw->stack));

    g_ptr_array_add(app->source_windows, sw);
    gtk_window_present(GTK_WINDOW(sw->window));

    LOG_UI("open pdf source window: target_doc=%d %s", sw->target_doc_id, sw->path);
    Job *job = g_new0(Job, 1);
    job->type = JOB_EXTRACT_SOURCE;
    job->doc_id = owner->doc_id;
    app->pushJob(job);

    return sw;
}

void open_or_focus_source_window(App *app, Tab *owner) {
    SourceWindow *existing = find_source_window(app, owner->doc_id);
    if (existing) {
        gtk_window_present(GTK_WINDOW(existing->window));
        return;
    }
    create_source_window(app, owner);
}

struct OpenSourceRequest {
    App *app;
    int doc_id;
};

void on_open_source_confirmed(GObject *source, GAsyncResult *res, gpointer user_data) {
    OpenSourceRequest *req = (OpenSourceRequest *)user_data;
    GtkAlertDialog *dialog = GTK_ALERT_DIALOG(source);

    int choice = gtk_alert_dialog_choose_finish(dialog, res, NULL);
    Tab *tab = req->app->tabByDocId(req->doc_id);
    if (tab) {
        if (choice == 2) {
            LOG_UI("user interaction: save before opening PDF source, doc=%d", req->doc_id);
            document_save(req->app, tab);
            open_or_focus_source_window(req->app, tab);
        } else if (choice == 1) {
            LOG_UI("user interaction: discard changes before opening PDF source, doc=%d", req->doc_id);
            Tab *fresh = tab_lifecycle_discard_and_reload(req->app, tab);
            open_or_focus_source_window(req->app, fresh);
        } else {
            LOG_UI("user interaction: cancel open PDF source, doc=%d", req->doc_id);
        }
    }
    delete req;
}

}

void trigger_open_pdf_source(App *app) {
    Tab *tab = app->activeTab();
    if (!tab || tab->format != DOC_FORMAT_PDF) return;
    tab->closeFieldEditor(TRUE);

    if (!tab->annots.dirty && !tab->forms.dirty) {
        open_or_focus_source_window(app, tab);
        return;
    }

    char *base = g_path_get_basename(tab->path);
    char msg[512];
    snprintf(msg, sizeof(msg),
             _("You need to save the changes to \"%s\" before opening the source, "
             "otherwise they will be lost."), base);
    g_free(base);

    GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", msg);
    const char *buttons[] = { _("Cancel"), _("Discard changes"), _("Save"), NULL };
    gtk_alert_dialog_set_buttons(dialog, buttons);
    gtk_alert_dialog_set_cancel_button(dialog, 0);
    gtk_alert_dialog_set_default_button(dialog, 2);

    OpenSourceRequest *req = new OpenSourceRequest{ app, tab->doc_id };
    gtk_alert_dialog_choose(dialog, GTK_WINDOW(app->window), NULL, on_open_source_confirmed, req);
    g_object_unref(dialog);
}

void source_window_handle_progress_result(App *app, Result *r) {
    SourceWindow *sw = find_source_window(app, r->doc_id);
    if (!sw || !sw->loading) return;
    char label[32];
    snprintf(label, sizeof(label), _("Loading: %d%%"), r->source_progress_pct);
    gtk_label_set_text(GTK_LABEL(sw->progress_label), label);
}

void source_window_handle_extract_result(App *app, Result *r) {
    SourceWindow *sw = find_source_window(app, r->doc_id);
    if (!sw) return;
    sw->loading = FALSE;

    if (r->error) {
        GtkAlertDialog *dialog = gtk_alert_dialog_new(_("Unable to extract the PDF source: %s"), r->error);
        gtk_alert_dialog_show(dialog, GTK_WINDOW(sw->window));
        g_object_unref(dialog);
        gtk_window_destroy(GTK_WINDOW(sw->window));
        return;
    }

    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(sw->source_view));

    g_signal_handlers_block_by_func(buffer, (gpointer)on_source_buffer_changed, sw);
    gtk_text_buffer_set_text(buffer, r->source_text ? r->source_text : "", -1);
    g_signal_handlers_unblock_by_func(buffer, (gpointer)on_source_buffer_changed, sw);

    GtkTextTag *readonly_tag = gtk_text_buffer_create_tag(buffer, NULL, "editable", FALSE, NULL);

    sw->obj_marks = g_array_sized_new(FALSE, FALSE, sizeof(SourceObjMarks),
                                       r->source_range_count > 0 ? r->source_range_count : 1);
    for (int i = 0; i < r->source_range_count; i++) {
        SourceObjRange *rng = &r->source_ranges[i];
        GtkTextIter start_it, dict_end_it;
        gtk_text_buffer_get_iter_at_line(buffer, &start_it, rng->start_line);
        gtk_text_buffer_get_iter_at_line(buffer, &dict_end_it, rng->dict_end_line);

        if (rng->is_unprintable) {
            GtkTextIter end_it;
            gtk_text_buffer_get_iter_at_line(buffer, &end_it, rng->end_line);
            gtk_text_buffer_apply_tag(buffer, readonly_tag, &start_it, &end_it);
            continue;
        }

        SourceObjMarks marks;
        marks.obj_num = rng->obj_num;
        marks.start_mark = gtk_text_buffer_create_mark(buffer, NULL, &start_it, TRUE);
        marks.dict_end_mark = gtk_text_buffer_create_mark(buffer, NULL, &dict_end_it, FALSE);
        g_array_append_val(sw->obj_marks, marks);

        if (rng->is_stream && rng->end_line > rng->dict_end_line) {
            GtkTextIter end_it;
            gtk_text_buffer_get_iter_at_line(buffer, &end_it, rng->end_line);
            gtk_text_buffer_apply_tag(buffer, readonly_tag, &dict_end_it, &end_it);
        }
    }

    gtk_widget_set_visible(sw->edit_button, TRUE);
    gtk_stack_set_visible_child_name(GTK_STACK(sw->stack), "editor");
    gtk_widget_grab_focus(sw->source_view);
    LOG_UI("source window populated: target_doc=%d, %d objects", sw->target_doc_id, r->source_range_count);
}

void source_window_handle_save_result(App *app, Result *r) {

    SourceWindow *sw = find_source_window(app, r->doc_id);

    if (r->error) {
        if (sw) {
            GtkAlertDialog *dialog = r->source_error_obj_num >= 0
                ? gtk_alert_dialog_new(_("Unable to save the PDF source (object %d): %s"),
                                       r->source_error_obj_num, r->error)
                : gtk_alert_dialog_new(_("Unable to save the PDF source: %s"), r->error);
            gtk_alert_dialog_show(dialog, GTK_WINDOW(sw->window));
            g_object_unref(dialog);
        }
        return;
    }

    if (sw) sw->dirty = FALSE;

    Tab *owner = app->tabByDocId(r->doc_id);
    if (!owner) return;

    owner->generation++;
    for (int i = 0; i < owner->page_count; i++) {
        PageInfo *p = &owner->pages[i];
        if (p->surface) {
            cairo_surface_destroy(p->surface);
            p->surface = NULL;
        }
        p->pending = FALSE;
        p->urgent_requested = FALSE;
    }
    owner->ensureVisiblePagesRendered();
    if (owner->ui.drawing_area) gtk_widget_queue_draw(owner->ui.drawing_area);
    LOG_UI("source save applied, refreshed rendering for doc=%d", owner->doc_id);
}
