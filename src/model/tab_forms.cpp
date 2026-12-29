#include "tab_forms.h"

#include <glib/gi18n.h>
#include <string.h>

#include "../core/types.h"
#include "../core/tab_full.h"
#include "../view/canvas_view.h"
#include "../view/undercover_bin.h"
#include "../core/app_log.h"
#include "../core/job.h"
#include "../core/document_format.h"
#include "../app/app_state.h"
#include "tab_layout.h"
#include "tab_annotations.h"
#include "editor_overlay.h"
#include "link_actions.h"

static gboolean forms_blocked_by_protected_mode(const Tab *tab, [[maybe_unused]] const char *what) {
    if (!tab->protected_mode) return FALSE;
    LOG_UI("user interaction: form %s ignored (Protected Mode), doc=%d", what, tab->doc_id);
    return TRUE;
}

FormFieldInfo *Tab::findFormFieldAt(int page_no, double px, double py) {
    if (page_no < 0 || page_no >= page_count) return NULL;
    PageInfo *p = &pages[page_no];
    for (int i = 0; i < p->form_field_count; i++) {
        FormFieldInfo *f = &p->form_fields[i];
        double x0 = f->x0 < f->x1 ? f->x0 : f->x1, x1 = f->x0 < f->x1 ? f->x1 : f->x0;
        double y0 = f->y0 < f->y1 ? f->y0 : f->y1, y1 = f->y0 < f->y1 ? f->y1 : f->y0;
        if (px >= x0 && px <= x1 && py >= y0 && py <= y1) return f;
    }
    return NULL;
}

const char *Tab::effectiveFieldValue(int page_no, int field_index) {
    for (guint i = 0; i < forms.edits->len; i++) {
        FormFieldEdit *e = (FormFieldEdit *)g_ptr_array_index(forms.edits, i);
        if (e->page_no == page_no && e->field_index == field_index) return e->value;
    }
    return pages[page_no].form_fields[field_index].value;
}

void Tab::applyFieldEditValue(int page_no, int field_index, const char *value) {
    if (forms.js_error_page == page_no && forms.js_error_index == field_index) {
        forms.js_error_page = -1; forms.js_error_index = -1;
    }
    for (guint i = 0; i < forms.edits->len; i++) {
        FormFieldEdit *e = (FormFieldEdit *)g_ptr_array_index(forms.edits, i);
        if (e->page_no == page_no && e->field_index == field_index) {
            g_free(e->value);
            e->value = g_strdup(value);
            forms.dirty = TRUE;
            update_tab_dirty_marker(this);
            if (ui.drawing_area) gtk_widget_queue_draw(ui.drawing_area);
            return;
        }
    }
    FormFieldEdit *e = g_new0(FormFieldEdit, 1);
    e->page_no = page_no;
    e->field_index = field_index;
    e->value = g_strdup(value);
    g_ptr_array_add(forms.edits, e);
    forms.dirty = TRUE;
    update_tab_dirty_marker(this);
    if (ui.drawing_area) gtk_widget_queue_draw(ui.drawing_area);
}

void Tab::setFieldEditValue(int page_no, int field_index, const char *value) {
    applyFieldEditValue(page_no, field_index, value);
    triggerFormJSEvent(page_no, field_index);
}

void Tab::triggerFormJSEvent(int page_no, int field_index) {
    if (!doc_loaded || !format_supports(format, FEATURE_FORMS)) return;
    if (!app->js_forms_enabled) return;
    int fn;
    FormFieldEdit *copy = deep_copy_field_edits(forms.edits, &fn);
    Job *job = g_new0(Job, 1);
    job->type = JOB_FORM_JS_EVENT;
    job->doc_id = doc_id;
    job->js_target_page_no = page_no;
    job->js_target_field_index = field_index;
    job->field_edits = copy;
    job->field_edit_count = fn;
    app->pushJob(job);
}

void Tab::clearAllFieldEdits() {
    for (guint i = 0; i < forms.edits->len; i++) {
        FormFieldEdit *e = (FormFieldEdit *)g_ptr_array_index(forms.edits, i);
        g_free(e->value);
        g_free(e);
    }
    g_ptr_array_set_size(forms.edits, 0);
    forms.dirty = FALSE;
    update_tab_dirty_marker(this);
}

void Tab::toggleFormFieldAt(int page_no, int field_index) {
    if (forms_blocked_by_protected_mode(this, "toggle")) return;
    if (page_no < 0 || page_no >= page_count) return;
    PageInfo *p = &pages[page_no];
    if (field_index < 0 || field_index >= p->form_field_count) return;
    FormFieldInfo *f = &p->form_fields[field_index];
    if (f->is_read_only) return;
    if (f->kind != FORM_FIELD_CHECKBOX && f->kind != FORM_FIELD_RADIOBUTTON) return;

    const char *current = effectiveFieldValue(page_no, field_index);
    gboolean was_on = g_strcmp0(current, f->on_value) == 0;
    pushUndoCheckpoint();

    if (f->kind == FORM_FIELD_CHECKBOX) {
        setFieldEditValue(page_no, field_index, was_on ? "Off" : f->on_value);
    } else {
        if (!was_on) {
            setFieldEditValue(page_no, field_index, f->on_value);

            for (int pg = 0; pg < page_count; pg++) {
                PageInfo *p_other = &pages[pg];
                for (int i = 0; i < p_other->form_field_count; i++) {
                    if (pg == page_no && i == field_index) continue;
                    FormFieldInfo *sibling = &p_other->form_fields[i];
                    if (sibling->kind != FORM_FIELD_RADIOBUTTON || g_strcmp0(sibling->name, f->name) != 0) continue;

                    if (f->radios_in_unison && g_strcmp0(sibling->on_value, f->on_value) == 0)
                        setFieldEditValue(pg, i, f->on_value);
                    else
                        setFieldEditValue(pg, i, "Off");
                }
            }
        }
    }
    LOG_UI("user interaction: form field toggle, doc=%d page=%d field=\"%s\" -> %s",
           doc_id, page_no, f->name, effectiveFieldValue(page_no, field_index));
}

static gboolean idle_remove_field_editor(gpointer user_data) {
    GtkWidget *entry = (GtkWidget *)user_data;
    GtkWidget *fixed = gtk_widget_get_parent(entry);
    if (fixed) gtk_fixed_remove(GTK_FIXED(fixed), entry);
    return G_SOURCE_REMOVE;
}

static void grab_field_editor_focus(GtkWidget *w) {
    if (GTK_IS_SCROLLED_WINDOW(w)) {
        GtkWidget *child = gtk_scrolled_window_get_child(GTK_SCROLLED_WINDOW(w));
        if (child && GTK_IS_WIDGET(child)) gtk_widget_grab_focus(child);
    } else if (GTK_IS_WIDGET(w)) {
        gtk_widget_grab_focus(w);
    }
}

static gboolean idle_grab_focus(gpointer user_data) {
    GtkWidget *w = (GtkWidget *)user_data;
    if (editor_overlay_alive(w)) grab_field_editor_focus(w);
    return G_SOURCE_REMOVE;
}

void Tab::closeFieldEditor(gboolean commit) {
    if (!forms.editor) return;
    GtkWidget *entry = forms.editor;
    if (commit) {
        const char *text = NULL;
        char *allocated_text = NULL;
        if (GTK_IS_ENTRY(entry)) {
            text = gtk_editable_get_text(GTK_EDITABLE(entry));
        } else if (GTK_IS_SCROLLED_WINDOW(entry)) {
            GtkWidget *child = gtk_scrolled_window_get_child(GTK_SCROLLED_WINDOW(entry));
            if (GTK_IS_TEXT_VIEW(child)) {
                GtkTextBuffer *buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(child));
                GtkTextIter start, end;
                gtk_text_buffer_get_bounds(buf, &start, &end);
                allocated_text = gtk_text_buffer_get_text(buf, &start, &end, FALSE);
                text = allocated_text;
            }
        }
        if (text) {
            const char *current = effectiveFieldValue(forms.editor_page, forms.editor_index);
            if (g_strcmp0(current, text) != 0) {
                pushUndoCheckpoint();
                setFieldEditValue(forms.editor_page, forms.editor_index, text);
                LOG_UI("user interaction: text field commit, doc=%d page=%d field=%d",
                       doc_id, forms.editor_page, forms.editor_index);
            }
        }
        g_free(allocated_text);
    }

    g_object_remove_weak_pointer(G_OBJECT(entry), (gpointer *)&forms.editor);
    forms.editor = NULL;
    forms.editor_page = -1;
    forms.editor_index = -1;

    editor_overlay_forget_tab(entry, this);
    editor_overlay_drop_focus(entry);
    gtk_widget_set_visible(entry, FALSE);
    editor_overlay_idle(idle_remove_field_editor, entry);
}

static void on_field_editor_activate(GtkEntry *entry, gpointer user_data) {
    (void)entry;
    Tab *tab = (Tab *)user_data;
    tab->closeFieldEditor(TRUE);
    if (tab->ui.drawing_area) gtk_widget_grab_focus(tab->ui.drawing_area);
}

static void on_field_editor_focus_leave(GtkEventControllerFocus *ctrl, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    GtkWidget *w = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctrl));
    if (w != tab->forms.editor) return;
    tab->closeFieldEditor(TRUE);
}

static gboolean on_field_editor_key_pressed(GtkEventControllerKey *ctrl, guint keyval, guint keycode,
                                            GdkModifierType state, gpointer user_data) {
    (void)ctrl; (void)keycode;
    Tab *tab = (Tab *)user_data;
    if (keyval == GDK_KEY_Tab || keyval == GDK_KEY_ISO_Left_Tab) {
        int dir = ((state & GDK_SHIFT_MASK) || keyval == GDK_KEY_ISO_Left_Tab) ? -1 : 1;
        tab->focusNextFormField(dir);
        return TRUE;
    }
    if (keyval == GDK_KEY_Escape) {
        tab->closeFieldEditor(FALSE);
        if (tab->ui.drawing_area) gtk_widget_grab_focus(tab->ui.drawing_area);
        return TRUE;
    }
    if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter) {
        if (state & GDK_CONTROL_MASK) {
            tab->closeFieldEditor(TRUE);
            if (tab->ui.drawing_area) gtk_widget_grab_focus(tab->ui.drawing_area);
            return TRUE;
        }
    }
    return FALSE;
}

static void on_text_view_insert_text(GtkTextBuffer *buffer, GtkTextIter *location,
                                     char *text, int len, gpointer user_data) {
    int max_len = GPOINTER_TO_INT(user_data);
    if (max_len <= 0) return;
    int cur_len = gtk_text_buffer_get_char_count(buffer);
    glong add_len = g_utf8_strlen(text, len);
    if (cur_len + add_len > max_len) {
        glong allow = max_len - cur_len;
        g_signal_stop_emission_by_name(buffer, "insert-text");
        if (allow > 0) {
            const char *end_ptr = g_utf8_offset_to_pointer(text, allow);
            g_signal_handlers_block_by_func(buffer, (gpointer)on_text_view_insert_text, user_data);
            gtk_text_buffer_insert(buffer, location, text, end_ptr - text);
            g_signal_handlers_unblock_by_func(buffer, (gpointer)on_text_view_insert_text, user_data);
        }
    }
}

struct FileSelectRequest {
    App *app;
    int doc_id;
    int page_no;
    int field_index;
};

static void on_file_select_done(GObject *source, GAsyncResult *res, gpointer user_data) {
    FileSelectRequest *req = (FileSelectRequest *)user_data;
    GFile *file = gtk_file_dialog_open_finish(GTK_FILE_DIALOG(source), res, NULL);
    Tab *tab = req->app->tabByDocId(req->doc_id);
    if (file && tab && tab->doc_loaded && req->page_no >= 0 && req->page_no < tab->page_count) {
        PageInfo *p = &tab->pages[req->page_no];
        if (req->field_index >= 0 && req->field_index < p->form_field_count) {
            FormFieldInfo *f = &p->form_fields[req->field_index];
            char *path = g_file_get_path(file);
            if (path && f->is_file_select) {
                if (f->max_len > 0 && g_utf8_strlen(path, -1) > f->max_len) {
                    req->app->showError(_("The path is longer than this field allows"));
                } else if (g_strcmp0(tab->effectiveFieldValue(req->page_no, req->field_index), path) != 0) {
                    tab->pushUndoCheckpoint();
                    tab->setFieldEditValue(req->page_no, req->field_index, path);
                    LOG_UI("user interaction: file-select field set, doc=%d page=%d field=\"%s\"",
                           tab->doc_id, req->page_no, f->name);
                }
            }
            g_free(path);
        }
    }
    if (file) g_object_unref(file);
    delete req;
}

static void open_file_select_dialog(Tab *tab, int page_no, int field_index) {
    GtkFileDialog *dialog = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dialog, _("Select a file"));
    FileSelectRequest *req = new FileSelectRequest{ tab->app, tab->doc_id, page_no, field_index };
    gtk_file_dialog_open(dialog, GTK_WINDOW(tab->app->window), NULL, on_file_select_done, req);
    g_object_unref(dialog);
}

void Tab::triggerEditFormField(int page_no, int field_index) {
    if (forms_blocked_by_protected_mode(this, "edit")) return;
    if (page_no < 0 || page_no >= page_count) return;
    PageInfo *p = &pages[page_no];
    if (field_index < 0 || field_index >= p->form_field_count) return;
    if (forms.editor && forms.editor_page == page_no && forms.editor_index == field_index)
        return;
    closeFieldEditor(TRUE);

    FormFieldInfo *f = &p->form_fields[field_index];
    forms.focused_page = page_no;
    forms.focused_index = field_index;

    if (f->is_file_select) {

        open_file_select_dialog(this, page_no, field_index);
        return;
    }

    LOG_UI("user interaction: text field edit begin, doc=%d page=%d field=\"%s\" multiline=%d max_len=%d",
           doc_id, page_no, f->name, f->is_multiline, f->max_len);

    double rx0, ry0, rx1, ry1;
    rotate_page_rect(rotation, p->w_pt, p->h_pt, f->x0, f->y0, f->x1, f->y1, &rx0, &ry0, &rx1, &ry1);
    double ax = p->x_offset + rx0 * zoom;
    double ay = p->y_offset + ry0 * zoom;
    double aw = (rx1 - rx0) * zoom;
    double ah = (ry1 - ry0) * zoom;

    GtkWidget *widget = NULL;
    GtkWidget *interactive_child = NULL;

    float xalign = f->quadding == 1 ? 0.5f : (f->quadding == 2 ? 1.0f : 0.0f);

    if (f->is_multiline) {
        GtkWidget *scroll = gtk_scrolled_window_new();
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
        GtkWidget *tv = gtk_text_view_new();
        gtk_widget_add_css_class(tv, "field-editor");
        gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(tv), GTK_WRAP_WORD_CHAR);
        gtk_text_view_set_justification(GTK_TEXT_VIEW(tv),
            f->quadding == 1 ? GTK_JUSTIFY_CENTER : (f->quadding == 2 ? GTK_JUSTIFY_RIGHT : GTK_JUSTIFY_LEFT));
        GtkTextBuffer *buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv));
        gtk_text_buffer_set_text(buf, effectiveFieldValue(page_no, field_index), -1);
        if (f->max_len > 0) {
            g_signal_connect(buf, "insert-text", G_CALLBACK(on_text_view_insert_text), GINT_TO_POINTER(f->max_len));
        }
        gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), tv);
        gtk_widget_set_size_request(scroll, (int)fmax(aw, 40), (int)fmax(ah, 36));
        widget = scroll;
        interactive_child = tv;
    } else {
        GtkWidget *entry = gtk_entry_new();
        gtk_widget_add_css_class(entry, "field-editor");
        gtk_editable_set_text(GTK_EDITABLE(entry), effectiveFieldValue(page_no, field_index));
        gtk_editable_select_region(GTK_EDITABLE(entry), 0, -1);
        gtk_entry_set_alignment(GTK_ENTRY(entry), xalign);

        if (f->is_password) gtk_entry_set_visibility(GTK_ENTRY(entry), FALSE);

        if (f->is_comb) gtk_widget_add_css_class(entry, "comb-field");
        if (f->max_len > 0) {
            gtk_entry_buffer_set_max_length(gtk_entry_get_buffer(GTK_ENTRY(entry)), f->max_len);
        }
        gtk_widget_set_size_request(entry, (int)fmax(aw, 24), (int)fmax(ah, 20));
        g_signal_connect(entry, "activate", G_CALLBACK(on_field_editor_activate), this);
        widget = entry;
        interactive_child = entry;
    }

    GtkEventController *focus_ctrl = gtk_event_controller_focus_new();
    g_signal_connect(focus_ctrl, "leave", G_CALLBACK(on_field_editor_focus_leave), this);
    gtk_widget_add_controller(widget, focus_ctrl);

    GtkEventController *key_ctrl = gtk_event_controller_key_new();
    g_signal_connect(key_ctrl, "key-pressed", G_CALLBACK(on_field_editor_key_pressed), this);
    gtk_widget_add_controller(interactive_child, key_ctrl);

    gtk_fixed_put(GTK_FIXED(ui.canvas_fixed), widget, ax, ay);
    forms.editor = widget;

    g_object_add_weak_pointer(G_OBJECT(widget), (gpointer *)&forms.editor);
    forms.editor_page = page_no;
    forms.editor_index = field_index;
    editor_overlay_idle(idle_grab_focus, widget);
}

typedef struct {
    Tab *tab;
    int page_no;
    int field_index;
    char *value;
} ChoiceOptionClick;

static void choice_option_click_free(gpointer data, GClosure *closure) {
    (void)closure;
    ChoiceOptionClick *c = (ChoiceOptionClick *)data;
    g_free(c->value);
    g_free(c);
}

static void on_choice_option_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    ChoiceOptionClick *c = (ChoiceOptionClick *)user_data;
    const char *current = c->tab->effectiveFieldValue(c->page_no, c->field_index);
    if (g_strcmp0(current, c->value) != 0) {
        c->tab->pushUndoCheckpoint();
        c->tab->setFieldEditValue(c->page_no, c->field_index, c->value);
    }
    if (c->tab->forms.choice_popover) gtk_popover_popdown(GTK_POPOVER(c->tab->forms.choice_popover));
    LOG_UI("user interaction: choice field select, doc=%d page=%d field=%d value=\"%s\"",
           c->tab->doc_id, c->page_no, c->field_index, c->value);
}

static void on_choice_custom_entry_activate(GtkEntry *entry, gpointer user_data) {
    ChoiceOptionClick *c = (ChoiceOptionClick *)user_data;
    const char *text = gtk_editable_get_text(GTK_EDITABLE(entry));
    const char *current = c->tab->effectiveFieldValue(c->page_no, c->field_index);
    if (g_strcmp0(current, text) != 0) {
        c->tab->pushUndoCheckpoint();
        c->tab->setFieldEditValue(c->page_no, c->field_index, text);
    }
    if (c->tab->forms.choice_popover) gtk_popover_popdown(GTK_POPOVER(c->tab->forms.choice_popover));
    LOG_UI("user interaction: choice custom value set, doc=%d page=%d field=%d value=\"%s\"",
           c->tab->doc_id, c->page_no, c->field_index, text);
}

static gboolean option_is_selected(const char *current_joined, const char *value) {
    if (!current_joined || !*current_joined) return FALSE;
    gboolean found = FALSE;
    char **parts = g_strsplit(current_joined, "\n", -1);
    for (int i = 0; parts[i] && !found; i++) {
        if (g_strcmp0(parts[i], value) == 0) found = TRUE;
    }
    g_strfreev(parts);
    return found;
}

typedef struct {
    Tab *tab;
    int page_no;
    int field_index;
    GPtrArray *rows;
} MultiSelectApply;

static void multiselect_apply_free(gpointer data, GClosure *closure) {
    (void)closure;
    MultiSelectApply *m = (MultiSelectApply *)data;
    g_ptr_array_free(m->rows, TRUE);
    g_free(m);
}

static void on_multiselect_apply_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    MultiSelectApply *m = (MultiSelectApply *)user_data;
    GString *joined = g_string_new(NULL);
    for (guint i = 0; i < m->rows->len; i++) {
        GtkCheckButton *cb = (GtkCheckButton *)g_ptr_array_index(m->rows, i);
        if (gtk_check_button_get_active(cb)) {
            if (joined->len > 0) g_string_append_c(joined, '\n');
            g_string_append(joined, (const char *)g_object_get_data(G_OBJECT(cb), "option-value"));
        }
    }
    const char *current = m->tab->effectiveFieldValue(m->page_no, m->field_index);
    if (g_strcmp0(current, joined->str) != 0) {
        m->tab->pushUndoCheckpoint();
        m->tab->setFieldEditValue(m->page_no, m->field_index, joined->str);
    }
    LOG_UI("user interaction: multi-select choice field apply, doc=%d page=%d field=%d value=\"%s\"",
           m->tab->doc_id, m->page_no, m->field_index, joined->str);
    g_string_free(joined, TRUE);
    if (m->tab->forms.choice_popover) gtk_popover_popdown(GTK_POPOVER(m->tab->forms.choice_popover));
}

void Tab::openChoiceFieldPopover(int page_no, int field_index) {
    if (forms_blocked_by_protected_mode(this, "choice")) return;
    if (page_no < 0 || page_no >= page_count) return;
    PageInfo *p = &pages[page_no];
    if (field_index < 0 || field_index >= p->form_field_count) return;
    FormFieldInfo *f = &p->form_fields[field_index];
    forms.focused_page = page_no;
    forms.focused_index = field_index;

    LOG_UI("user interaction: choice field popover open, doc=%d page=%d field=\"%s\"", doc_id, page_no, f->name);

    if (!forms.choice_popover) {
        forms.choice_popover = gtk_popover_new();
        gtk_widget_set_parent(forms.choice_popover, ui.drawing_area);
        undercover_watch_popover(forms.choice_popover, this);
    }

    GtkWidget *content_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);

    if (f->kind == FORM_FIELD_COMBOBOX) {
        GtkWidget *custom_entry = gtk_entry_new();
        gtk_entry_set_placeholder_text(GTK_ENTRY(custom_entry), _("Custom value..."));
        gtk_editable_set_text(GTK_EDITABLE(custom_entry), effectiveFieldValue(page_no, field_index));
        ChoiceOptionClick *custom_c = g_new0(ChoiceOptionClick, 1);
        custom_c->tab = this; custom_c->page_no = page_no; custom_c->field_index = field_index;
        g_signal_connect_data(custom_entry, "activate", G_CALLBACK(on_choice_custom_entry_activate), custom_c,
                              choice_option_click_free, (GConnectFlags)0);
        gtk_box_append(GTK_BOX(content_box), custom_entry);
    }

    if (f->option_count > 0) {
        GtkWidget *scroll = gtk_scrolled_window_new();
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
        gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(scroll), 240);
        gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scroll), TRUE);

        GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
        const char *current = effectiveFieldValue(page_no, field_index);

        GPtrArray *rows = f->is_multiselect ? g_ptr_array_new() : NULL;
        for (int i = 0; i < f->option_count; i++) {
            if (f->is_multiselect) {
                GtkWidget *row = gtk_check_button_new_with_label(f->options[i]);
                gtk_check_button_set_active(GTK_CHECK_BUTTON(row), option_is_selected(current, f->options[i]));
                g_object_set_data_full(G_OBJECT(row), "option-value", g_strdup(f->options[i]), g_free);
                g_ptr_array_add(rows, row);
                gtk_box_append(GTK_BOX(box), row);
            } else {
                GtkWidget *item = gtk_button_new_with_label(f->options[i]);
                gtk_widget_add_css_class(item, "flat");
                ChoiceOptionClick *c = g_new0(ChoiceOptionClick, 1);
                c->tab = this; c->page_no = page_no; c->field_index = field_index; c->value = g_strdup(f->options[i]);
                g_signal_connect_data(item, "clicked", G_CALLBACK(on_choice_option_clicked), c,
                                       choice_option_click_free, (GConnectFlags)0);
                gtk_box_append(GTK_BOX(box), item);
            }
        }
        if (f->is_multiselect) {
            GtkWidget *apply = gtk_button_new_with_label(_("Apply"));
            gtk_widget_add_css_class(apply, "suggested-action");
            MultiSelectApply *m = g_new0(MultiSelectApply, 1);
            m->tab = this; m->page_no = page_no; m->field_index = field_index; m->rows = rows;
            g_signal_connect_data(apply, "clicked", G_CALLBACK(on_multiselect_apply_clicked), m,
                                  multiselect_apply_free, (GConnectFlags)0);
            gtk_box_append(GTK_BOX(box), apply);
        }
        gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), box);
        gtk_box_append(GTK_BOX(content_box), scroll);
    }

    gtk_popover_set_child(GTK_POPOVER(forms.choice_popover), content_box);

    double rx0, ry0, rx1, ry1;
    rotate_page_rect(rotation, p->w_pt, p->h_pt, f->x0, f->y0, f->x1, f->y1, &rx0, &ry0, &rx1, &ry1);
    GdkRectangle field_rect = {
        (int)(p->x_offset + rx0 * zoom), (int)(p->y_offset + ry0 * zoom),
        (int)((rx1 - rx0) * zoom), (int)((ry1 - ry0) * zoom)
    };
    gtk_popover_set_pointing_to(GTK_POPOVER(forms.choice_popover), &field_rect);
    gtk_popover_popup(GTK_POPOVER(forms.choice_popover));
}

static gboolean reset_list_covers(const FormAction *a, const char *name) {
    if (!name || !*name) return FALSE;
    for (int i = 0; i < a->reset_field_count; i++) {
        const char *entry = a->reset_fields[i];
        if (!entry || !*entry) continue;
        if (g_strcmp0(entry, name) == 0) return TRUE;
        size_t len = strlen(entry);
        if (strncmp(entry, name, len) == 0 && name[len] == '.') return TRUE;
    }
    return FALSE;
}

static void form_reset_fields(Tab *tab, const FormAction *a) {
    int changed = 0;
    int last_page = -1, last_index = -1;

    for (int p = 0; p < tab->page_count; p++) {
        PageInfo *pi = &tab->pages[p];
        for (int i = 0; i < pi->form_field_count; i++) {
            FormFieldInfo *f = &pi->form_fields[i];
            if (f->is_read_only) continue;
            if (f->kind == FORM_FIELD_BUTTON || f->kind == FORM_FIELD_SIGNATURE) continue;

            gboolean in_scope = TRUE;
            if (a->reset_field_count > 0) {
                gboolean listed = reset_list_covers(a, f->name);
                in_scope = a->reset_exclude ? !listed : listed;
            }
            if (!in_scope) continue;

            const char *value = f->default_value ? f->default_value : "";
            if (!*value && (f->kind == FORM_FIELD_CHECKBOX || f->kind == FORM_FIELD_RADIOBUTTON))
                value = "Off";

            if (g_strcmp0(tab->effectiveFieldValue(p, i), value) == 0) continue;

            tab->applyFieldEditValue(p, i, value);
            changed++;
            last_page = p;
            last_index = i;
        }
    }

    LOG_UI("user interaction: form reset, doc=%d fields=%d (scope=%s)", tab->doc_id, changed,
           a->reset_field_count > 0 ? (a->reset_exclude ? "all but listed" : "listed") : "whole form");

    if (changed > 0) tab->triggerFormJSEvent(last_page, last_index);
}

static void form_action_follow_as_link(Tab *tab, const FormAction *a) {
    LinkInfo tmp;
    memset(&tmp, 0, sizeof(tmp));
    tmp.action = a->kind;
    tmp.action_name = a->name;
    tmp.url = a->uri;
    tmp.target_path = a->target_path;
    tmp.dest_uri = a->dest_uri;
    tmp.target_page = a->target_page;
    tmp.target_y = a->target_y;
    tmp.new_window = a->new_window;
    link_follow(tab->app, tab, &tmp);
}

extern "C" void trigger_print_dialog(App *app, Tab *tab);
extern "C" void trigger_save_as_dialog(App *app, Tab *tab);

static gboolean form_action_run_app_command(Tab *tab, const FormAction *a) {
    if (!a->name) return FALSE;
    gboolean is_print = strcmp(a->name, "Print") == 0;
    gboolean is_save_as = strcmp(a->name, "SaveAs") == 0;
    if (!is_print && !is_save_as) return FALSE;

    if (!link_action_is_allowed(tab->app, LINK_ACTION_NAMED)) {
        LOG_UI("form button: /Named /%s not allowed (internal links off), doc=%d", a->name, tab->doc_id);
        tab->app->showError(is_print
            ? _("This button requests printing: not allowed (Settings > Security)")
            : _("This button requests saving a copy: not allowed (Settings > Security)"));
        return TRUE;
    }
    LOG_UI("form button: /Named /%s, doc=%d", a->name, tab->doc_id);
    if (is_print) trigger_print_dialog(tab->app, tab);
    else trigger_save_as_dialog(tab->app, tab);
    return TRUE;
}

void Tab::triggerPushButton(int page_no, int field_index) {

    if (forms_blocked_by_protected_mode(this, "push button")) return;
    if (page_no < 0 || page_no >= page_count) return;
    PageInfo *p = &pages[page_no];
    if (field_index < 0 || field_index >= p->form_field_count) return;
    FormFieldInfo *f = &p->form_fields[field_index];
    if (f->is_read_only) return;

    forms.focused_page = page_no;
    forms.focused_index = field_index;

    const FormAction *a = &f->action;
    LOG_UI("user interaction: push button clicked, doc=%d page=%d field=\"%s\" action=%s",
           doc_id, page_no, f->name, a->name ? a->name : "(none)");

    switch (a->kind) {
        case LINK_ACTION_RESETFORM:
            form_reset_fields(this, a);
            break;

        case LINK_ACTION_SUBMITFORM: {

            char msg[512];
            if (a->uri && *a->uri)
                snprintf(msg, sizeof(msg),
                         _("This button sends the form's data to %s: this viewer never sends "
                           "data over the network"), a->uri);
            else
                snprintf(msg, sizeof(msg),
                         _("This button sends the form's data over the network: this viewer "
                           "never does that"));
            LOG_UI("form button: /SubmitForm declined, doc=%d target=%s", doc_id,
                   a->uri && *a->uri ? a->uri : "(unspecified)");
            app->showError(msg);
            break;
        }

        case LINK_ACTION_NONE:

            break;

        case LINK_ACTION_OTHER:

            if (form_action_run_app_command(this, a)) break;
            form_action_follow_as_link(this, a);
            break;

        case LINK_ACTION_GOTO:
        case LINK_ACTION_GOTOR:
        case LINK_ACTION_LAUNCH:
        case LINK_ACTION_URI:
        case LINK_ACTION_NAMED:
        case LINK_ACTION_GOTOE:
            form_action_follow_as_link(this, a);
            break;
    }

    if (ui.drawing_area) gtk_widget_queue_draw(ui.drawing_area);
}

void Tab::focusNextFormField(int dir) {
    if (forms_blocked_by_protected_mode(this, "tab-order focus")) return;
    if (page_count <= 0) return;
    if (dir == 0) dir = 1;

    int total_interactive = 0;
    for (int p = 0; p < page_count; p++) {
        for (int i = 0; i < pages[p].form_field_count; i++) {
            if (!pages[p].form_fields[i].is_read_only && pages[p].form_fields[i].kind != FORM_FIELD_SIGNATURE)
                total_interactive++;
        }
    }
    if (total_interactive == 0) return;

    if (forms.editor) {
        closeFieldEditor(TRUE);
    }

    int start_p = forms.focused_page;
    int start_i = forms.focused_index;

    if (start_p < 0 || start_p >= page_count) {
        GtkAdjustment *vadj = ui.scrolled ? gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.scrolled)) : NULL;
        double view_y = vadj ? gtk_adjustment_get_value(vadj) : 0;
        int top_page = pageAtY(view_y);
        if (dir > 0) {
            start_p = top_page >= 0 ? top_page : 0;
            start_i = -1;
        } else {
            start_p = top_page >= 0 ? top_page : page_count - 1;
            start_i = pages[start_p].form_field_count;
        }
    }

    int cur_p = start_p;
    int cur_i = start_i;
    int found_p = -1, found_i = -1;

    int attempts = 0;
    int max_attempts = page_count * 2 + total_interactive * 2 + 10;
    while (attempts++ < max_attempts) {
        cur_i += dir;
        if (dir > 0) {
            if (cur_i >= pages[cur_p].form_field_count) {
                cur_p = (cur_p + 1) % page_count;
                cur_i = -1;
                continue;
            }
        } else {
            if (cur_i < 0) {
                cur_p = (cur_p - 1 + page_count) % page_count;
                cur_i = pages[cur_p].form_field_count;
                continue;
            }
        }

        if (cur_i >= 0 && cur_i < pages[cur_p].form_field_count) {
            FormFieldInfo *f = &pages[cur_p].form_fields[cur_i];
            if (!f->is_read_only && f->kind != FORM_FIELD_SIGNATURE) {
                found_p = cur_p;
                found_i = cur_i;
                break;
            }
        }
    }

    if (found_p < 0 || found_i < 0) return;

    forms.focused_page = found_p;
    forms.focused_index = found_i;

    PageInfo *p = &pages[found_p];
    FormFieldInfo *f = &p->form_fields[found_i];
    LOG_UI("user interaction: form field tab-order focus doc=%d page=%d field=%d kind=%d name=\"%s\"",
           doc_id, found_p, found_i, f->kind, f->name);

    GtkAdjustment *vadj = ui.scrolled ? gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.scrolled)) : NULL;
    if (vadj) {
        double view_y = gtk_adjustment_get_value(vadj);
        double view_h = gtk_adjustment_get_page_size(vadj);
        double rx0, ry0, rx1, ry1;
        rotate_page_rect(rotation, p->w_pt, p->h_pt, f->x0, f->y0, f->x1, f->y1, &rx0, &ry0, &rx1, &ry1);
        double fy = p->y_offset + ry0 * zoom;
        double fh = (ry1 - ry0) * zoom;
        if (fy < view_y + 20 || fy + fh > view_y + view_h - 20) {
            gotoPageY(found_p, f->y0);
        }
    }

    if (f->kind == FORM_FIELD_TEXT) {
        triggerEditFormField(found_p, found_i);
    } else {
        if (ui.drawing_area) {
            gtk_widget_grab_focus(ui.drawing_area);
            gtk_widget_queue_draw(ui.drawing_area);
        }
    }
}

void Tab::activateFocusedFormField() {
    if (forms_blocked_by_protected_mode(this, "keyboard activation")) return;
    if (forms.focused_page < 0 || forms.focused_page >= page_count) return;
    PageInfo *p = &pages[forms.focused_page];
    if (forms.focused_index < 0 || forms.focused_index >= p->form_field_count) return;
    FormFieldInfo *f = &p->form_fields[forms.focused_index];
    if (f->is_read_only) return;

    if (f->kind == FORM_FIELD_CHECKBOX || f->kind == FORM_FIELD_RADIOBUTTON) {
        toggleFormFieldAt(forms.focused_page, forms.focused_index);
    } else if (f->kind == FORM_FIELD_TEXT) {
        triggerEditFormField(forms.focused_page, forms.focused_index);
    } else if (f->kind == FORM_FIELD_COMBOBOX || f->kind == FORM_FIELD_LISTBOX) {
        openChoiceFieldPopover(forms.focused_page, forms.focused_index);
    } else if (f->kind == FORM_FIELD_BUTTON) {
        triggerPushButton(forms.focused_page, forms.focused_index);
    }
}
