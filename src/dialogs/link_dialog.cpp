#include "link_dialog.h"

#include <glib/gi18n.h>

#include "../model/link_policy.h"
#include "../ui/theme.h"

typedef struct {
    GtkWidget *window, *text_entry, *url_entry, *ok_btn;
    LinkDialogDone done;
    gpointer user_data;
    GDestroyNotify free_data;
} LinkDialog;

static gboolean link_dialog_valid(LinkDialog *d, char **url_out) {
    char *url = link_policy_complete_input(gtk_editable_get_text(GTK_EDITABLE(d->url_entry)));
    char *text = g_strstrip(g_strdup(gtk_editable_get_text(GTK_EDITABLE(d->text_entry))));
    gboolean ok = *text && url && link_policy_web_uri_allowed(url);
    g_free(text);
    if (ok && url_out) *url_out = url; else g_free(url);
    return ok;
}

static void on_link_dialog_changed(GtkEditable *, gpointer user_data) {
    LinkDialog *d = (LinkDialog *)user_data;
    gtk_widget_set_sensitive(d->ok_btn, link_dialog_valid(d, NULL));
}

static void link_dialog_accept(LinkDialog *d) {
    char *url = NULL;
    if (!link_dialog_valid(d, &url)) return;
    char *text = g_strstrip(g_strdup(gtk_editable_get_text(GTK_EDITABLE(d->text_entry))));
    d->done(text, url, d->user_data);
    g_free(text);
    g_free(url);
    gtk_window_destroy(GTK_WINDOW(d->window));
}

static void on_link_dialog_ok(GtkButton *, gpointer user_data) { link_dialog_accept((LinkDialog *)user_data); }
static void on_link_dialog_activate(GtkEntry *, gpointer user_data) { link_dialog_accept((LinkDialog *)user_data); }
static void on_link_dialog_cancel(GtkButton *, gpointer user_data) {
    gtk_window_destroy(GTK_WINDOW(((LinkDialog *)user_data)->window));
}

static void link_dialog_free(gpointer user_data, GObject *) {
    LinkDialog *d = (LinkDialog *)user_data;
    if (d->free_data) d->free_data(d->user_data);
    g_free(d);
}

static GtkWidget *link_dialog_entry(LinkDialog *d, GtkWidget *box, const char *label, const char *value) {
    GtkWidget *caption = gtk_label_new(label);
    gtk_label_set_xalign(GTK_LABEL(caption), 0.0f);
    gtk_box_append(GTK_BOX(box), caption);
    GtkWidget *entry = gtk_entry_new();
    gtk_editable_set_text(GTK_EDITABLE(entry), value ? value : "");
    gtk_accessible_update_relation(GTK_ACCESSIBLE(entry), GTK_ACCESSIBLE_RELATION_LABELLED_BY, caption, NULL, -1);
    g_signal_connect(entry, "changed", G_CALLBACK(on_link_dialog_changed), d);
    g_signal_connect(entry, "activate", G_CALLBACK(on_link_dialog_activate), d);
    gtk_box_append(GTK_BOX(box), entry);
    return entry;
}

void show_link_dialog(GtkWindow *parent, const char *title, const char *text, const char *url,
                      LinkDialogDone done, gpointer user_data, GDestroyNotify free_data) {
    LinkDialog *d = g_new0(LinkDialog, 1);
    d->done = done;
    d->user_data = user_data;
    d->free_data = free_data;

    d->window = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(d->window), title);
    if (parent) gtk_window_set_transient_for(GTK_WINDOW(d->window), parent);
    gtk_window_set_modal(GTK_WINDOW(d->window), TRUE);
    gtk_window_set_resizable(GTK_WINDOW(d->window), FALSE);
    gtk_window_set_default_size(GTK_WINDOW(d->window), 380, -1);
    ui_dialog_window_setup(GTK_WINDOW(d->window), FALSE);
    g_object_weak_ref(G_OBJECT(d->window), link_dialog_free, d);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_margin_top(box, 12);
    gtk_widget_set_margin_bottom(box, 12);
    gtk_widget_set_margin_start(box, 12);
    gtk_widget_set_margin_end(box, 12);
    gtk_window_set_child(GTK_WINDOW(d->window), box);

    d->ok_btn = gtk_button_new_with_label(_("OK"));
    gtk_widget_add_css_class(d->ok_btn, "suggested-action");
    d->text_entry = link_dialog_entry(d, box, _("Text shown on the page"), NULL);
    d->url_entry = link_dialog_entry(d, box, _("Web or e-mail address"), NULL);
    gtk_editable_set_text(GTK_EDITABLE(d->text_entry), text ? text : "");
    gtk_editable_set_text(GTK_EDITABLE(d->url_entry), url ? url : "");

    GtkWidget *buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_halign(buttons, GTK_ALIGN_END);
    gtk_widget_set_margin_top(buttons, 6);
    GtkWidget *cancel = gtk_button_new_with_label(_("Cancel"));
    g_signal_connect(cancel, "clicked", G_CALLBACK(on_link_dialog_cancel), d);
    g_signal_connect(d->ok_btn, "clicked", G_CALLBACK(on_link_dialog_ok), d);
    gtk_box_append(GTK_BOX(buttons), cancel);
    gtk_box_append(GTK_BOX(buttons), d->ok_btn);
    gtk_box_append(GTK_BOX(box), buttons);

    on_link_dialog_changed(NULL, d);
    gtk_window_present(GTK_WINDOW(d->window));
    gtk_widget_grab_focus(d->text_entry);
}
