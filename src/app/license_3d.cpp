#include "license_3d.h"

#include <glib/gi18n.h>
#include <gtk/gtk.h>
#include <string.h>

#include "app_state.h"
#include "../ui/monte_cristo.h"
#include "../ui/theme.h"
#include "../core/app_log.h"
#include "../core/tab_full.h"
#include "../dialogs/settings_dialog.h"
#include "../worker/license_3d_state.h"

#define LICENSE_3D_RESOURCE "/org/pdfviewer/legal/3D-MODULES-LICENSE.md"

static App *g_app;
static GtkWidget *g_dialog;
static int g_current_doc = -1;
static GHashTable *g_pending;
static gboolean g_declined;

static char *license_text(void) {
    GBytes *bytes = g_resources_lookup_data(LICENSE_3D_RESOURCE, G_RESOURCE_LOOKUP_FLAGS_NONE, NULL);
    if (!bytes) return g_strdup(_("The licence text is missing from this build."));
    gsize size = 0;
    const char *data = (const char *)g_bytes_get_data(bytes, &size);
    char *raw = g_strndup(data, size);
    g_bytes_unref(bytes);

    GString *out = g_string_sized_new(size);
    char **lines = g_strsplit(raw, "\n", -1);
    for (char **l = lines; *l; l++) {
        const char *s = *l;
        if (g_str_has_prefix(s, "---")) {
            g_string_append_c(out, '\n');
            continue;
        }
        while (*s == '#') s++;
        while (*s == ' ' && s != *l && s[-1] == '#') s++;
        for (; *s; s++) {
            if (*s == '`' || *s == '\r') continue;
            if (s[0] == '*' && s[1] == '*') {
                s++;
                continue;
            }
            g_string_append_c(out, *s);
        }
        g_string_append_c(out, '\n');
    }
    g_strfreev(lines);
    g_free(raw);
    return g_string_free(out, FALSE);
}

static void show_for_active(void);

static gboolean already_accepted(void) {
    return g_app && g_app->modules_3d_license_version >= MODULES_3D_LICENSE_VERSION;
}

static void decide(gboolean accepted) {
    if (g_current_doc < 0) return;
    int doc = g_current_doc;
    g_current_doc = -1;
    if (accepted) {
        g_app->modules_3d_license_version = MODULES_3D_LICENSE_VERSION;
        GDateTime *now = g_date_time_new_now_local();
        g_free(g_app->modules_3d_license_accepted_at);
        g_app->modules_3d_license_accepted_at = g_date_time_format_iso8601(now);
        g_date_time_unref(now);
        save_settings_to_disk(g_app);
    } else {
        g_declined = TRUE;
    }
    LOG_UI("user interaction: 3D modules licence v%d %s", MODULES_3D_LICENSE_VERSION,
           accepted ? "accepted" : "declined for this session");
    const int state = accepted ? PDF3D_LICENSE_ACCEPTED : PDF3D_LICENSE_DECLINED;
    pdf3d_license_set_state(doc, state);
    if (g_pending) {
        GHashTableIter it;
        gpointer key;
        g_hash_table_iter_init(&it, g_pending);
        while (g_hash_table_iter_next(&it, &key, NULL)) pdf3d_license_set_state(GPOINTER_TO_INT(key), state);
        g_hash_table_remove_all(g_pending);
    }
}

static void on_accept(GtkButton *, gpointer) {
    decide(TRUE);
    gtk_window_destroy(GTK_WINDOW(g_dialog));
}

static void on_decline(GtkButton *, gpointer) {
    decide(FALSE);
    gtk_window_destroy(GTK_WINDOW(g_dialog));
}

static gboolean on_close_request(GtkWindow *, gpointer) {
    decide(FALSE);
    return FALSE;
}

static void on_destroy(GtkWidget *, gpointer) {
    g_dialog = NULL;
    show_for_active();
}

static GtkWidget *add_label(GtkWidget *box, const char *text, const char *css_class) {
    GtkWidget *label = gtk_label_new(text);
    gtk_label_set_wrap(GTK_LABEL(label), TRUE);
    gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
    gtk_label_set_max_width_chars(GTK_LABEL(label), 60);
    if (css_class) gtk_widget_add_css_class(label, css_class);
    gtk_box_append(GTK_BOX(box), label);
    return label;
}

static void build_dialog(int doc_id) {
    g_current_doc = doc_id;
    LOG_UI("3D modules licence: asking the user");

    GtkWidget *win = gtk_window_new();
    g_dialog = win;
    gtk_window_set_title(GTK_WINDOW(win), _("3D in Montecristo"));
    gtk_window_set_modal(GTK_WINDOW(win), TRUE);
    if (g_app->window) gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(g_app->window));
    gtk_window_set_resizable(GTK_WINDOW(win), FALSE);
    ui_dialog_window_setup(GTK_WINDOW(win), FALSE);
    g_signal_connect(win, "close-request", G_CALLBACK(on_close_request), NULL);
    g_signal_connect(win, "destroy", G_CALLBACK(on_destroy), NULL);

    GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_window_set_child(GTK_WINDOW(win), outer);
    gtk_box_append(GTK_BOX(outer), monte_cristo::create(560, 300, 1.0, 0.66, g_app->mountain_animated));

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_top(box, 18);
    gtk_widget_set_margin_bottom(box, 18);
    gtk_widget_set_margin_start(box, 22);
    gtk_widget_set_margin_end(box, 22);
    gtk_box_append(GTK_BOX(outer), box);

    add_label(box, _("This PDF goes beyond the page"), "title-2");
    add_label(box,
              _("There is a 3D model inside. Turn it around, take it apart piece by piece, look through it: "
                "all here, in the page you are reading."),
              NULL);
    add_label(box,
              _("The 3D Modules are proprietary and have their own licence. If you do not accept it, the rest of "
                "Montecristo works as usual."),
              "dim-label");

    GtkWidget *text = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(text), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(text), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(text), GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(text), 8);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(text), 8);
    char *body = license_text();
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(text)), body, -1);
    g_free(body);
    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), text);
    gtk_widget_set_size_request(scroll, -1, 130);
    gtk_widget_set_margin_top(scroll, 6);
    GtkWidget *expander = gtk_expander_new(_("Read the licence"));
    gtk_expander_set_child(GTK_EXPANDER(expander), scroll);
    gtk_box_append(GTK_BOX(box), expander);

    GtkWidget *buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_halign(buttons, GTK_ALIGN_END);
    gtk_widget_set_margin_top(buttons, 6);
    GtkWidget *decline = gtk_button_new_with_label(_("Not now"));
    gtk_widget_set_tooltip_text(decline, _("Montecristo will ask again the next time you start it"));
    GtkWidget *accept = gtk_button_new_with_label(_("Accept and show the 3D"));
    gtk_widget_add_css_class(accept, "suggested-action");
    g_signal_connect(decline, "clicked", G_CALLBACK(on_decline), NULL);
    g_signal_connect(accept, "clicked", G_CALLBACK(on_accept), NULL);
    gtk_box_append(GTK_BOX(buttons), decline);
    gtk_box_append(GTK_BOX(buttons), accept);
    gtk_box_append(GTK_BOX(box), buttons);

    gtk_window_present(GTK_WINDOW(win));
}

static void show_for_active(void) {
    if (g_dialog || g_current_doc >= 0 || !g_pending) return;
    Tab *t = g_app ? g_app->activeTab() : NULL;
    if (!t) return;
    if (!g_hash_table_contains(g_pending, GINT_TO_POINTER(t->doc_id))) return;
    g_hash_table_remove(g_pending, GINT_TO_POINTER(t->doc_id));
    build_dialog(t->doc_id);
}

static void on_license_request(int doc_id) {
    if (already_accepted() || g_declined) {
        pdf3d_license_set_state(doc_id, already_accepted() ? PDF3D_LICENSE_ACCEPTED : PDF3D_LICENSE_DECLINED);
        return;
    }
    if (doc_id == g_current_doc) return;
    if (!g_pending) g_pending = g_hash_table_new(g_direct_hash, g_direct_equal);
    g_hash_table_add(g_pending, GINT_TO_POINTER(doc_id));
    show_for_active();
}

void license_3d_on_tab_focus(App *app) {
    (void)app;
    show_for_active();
}

void license_3d_init(App *app) {
    g_app = app;
    pdf3d_license_set_request_cb(on_license_request);
}
