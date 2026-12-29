#include "settings_dialog.h"
#include "../core/build_variant.h"

#include <glib.h>
#include <glib/gi18n.h>

#include <string.h>

#include "../core/types.h"
#include "../core/constants.h"
#include "../core/app_log.h"
#include "../core/tab_full.h"
#include "../app/app_persistence.h"
#include "../app/tab_lifecycle.h"
#include "../ui/theme.h"
#include "../ui/toolbar_bars.h"
#ifdef PDFVIEWER_WITH_NETWORK
#include "../net/update_check.h"
#endif
#include "../ui/image_file_filter.h"
#include "../ui/window_shell.h"
#include "../view/canvas_background.h"
#ifdef PDFVIEWER_WITH_SESSION
#include "../app/doc_state.h"
#endif

static char *settings_config_path(void) {
    char *dir = app_config_dir();
    char *path = g_build_filename(dir, "settings.ini", NULL);
    g_free(dir);
    return path;
}

#define SETTINGS_GROUP_PERSONALIZATION "Personalization"
#define SETTINGS_GROUP_SECURITY        "Security"
#define SETTINGS_GROUP_LICENSES        "Licenses"
#define SETTINGS_GROUP_GENERAL         "General"

#define LEGACY_GROUP_PERSONALIZATION "Personalizzazione"
#define LEGACY_GROUP_SECURITY        "Sicurezza"
#define LEGACY_GROUP_GENERAL         "Generale"

void settings_set_defaults(struct App *app) {
    app->sel_color = DEFAULT_SEL_COLOR;
    app->sel_corner_radius = DEFAULT_SEL_CORNER_RADIUS;
    app->page_gap_h = PAGE_GAP;
    app->page_gap_v = PAGE_GAP;
    app->theme_mode = THEME_MODE_SYSTEM;
    app->canvas_bg_mode = CANVAS_BG_THEME;
    app->canvas_bg_color = DEFAULT_CANVAS_BG_COLOR;

    g_free(app->canvas_bg_image);
    app->canvas_bg_image = NULL;
    app->canvas_bg_fit = CANVAS_BG_FIT_FILL;
    app->canvas_bg_parallax = FALSE;
    app->mountain_animated = TRUE;
    app->language[0] = '\0';
    app->open_zoom_mode = OPEN_ZOOM_FIT_WIDTH;
    app->open_continuous = TRUE;
    app->safe_rewrite_on_save_failure = TRUE;
    app->low_memory_mode = FALSE;
    app->protected_mode_default = FALSE;
    app->undercover_default = FALSE;
    app->verify_signatures_on_open = TRUE;
#ifdef PDFVIEWER_WITH_NETWORK

    app->sig_online_enabled = TRUE;
    app->sig_online_auto = TRUE;
    app->update_check_enabled = TRUE;
#endif
#ifdef PDFVIEWER_WITH_FORMS
    app->js_forms_enabled = TRUE;
#endif

    app->link_allow_internal = TRUE;
#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS
    app->link_allow_remote_goto = TRUE;
    app->link_allow_launch = FALSE;
    app->link_allow_system_handler = FALSE;
    app->link_allow_new_window = FALSE;
    app->link_allow_uri = TRUE;
    app->link_confirm_always = TRUE;
#endif
#ifdef PDFVIEWER_WITH_SESSION
    app->remember_documents = TRUE;
#endif
}

static const char *const THEME_WORDS[] = { "system", "light", "dark" };
static const char *const OPEN_ZOOM_WORDS[] = { "fit-width", "fit-page", "100" };
static const char *const CANVAS_BG_WORDS[] = { "theme", "color", "image" };
static const char *const CANVAS_BG_FIT_WORDS[] = { "fill", "tile", "center" };

static const char *const LANGUAGE_CODES[] = { "it", "en" };

static int word_index(const char *const *words, size_t n, const char *word, int fallback) {
    for (size_t i = 0; word && i < n; i++)
        if (strcmp(words[i], word) == 0) return (int)i;
    return fallback;
}

static gboolean language_is_known(const char *code) {
    return word_index(LANGUAGE_CODES, G_N_ELEMENTS(LANGUAGE_CODES), code, -1) >= 0;
}

void settings_read_language(char *out, size_t out_size) {
    out[0] = '\0';
    char *path = settings_config_path();
    GKeyFile *kf = g_key_file_new();
    if (g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL)) {
        char *lang = g_key_file_get_string(kf, SETTINGS_GROUP_GENERAL, "language", NULL);
        if (language_is_known(lang)) g_strlcpy(out, lang, out_size);
        g_free(lang);
    }
    g_key_file_free(kf);
    g_free(path);
}

void save_settings_to_disk(struct App *app) {
    char *path = settings_config_path();
    char *dir = g_path_get_dirname(path);
    g_mkdir_with_parents(dir, 0700);
    g_free(dir);

    GKeyFile *kf = g_key_file_new();
    g_key_file_set_double(kf, SETTINGS_GROUP_PERSONALIZATION, "sel_color_red", app->sel_color.red);
    g_key_file_set_double(kf, SETTINGS_GROUP_PERSONALIZATION, "sel_color_green", app->sel_color.green);
    g_key_file_set_double(kf, SETTINGS_GROUP_PERSONALIZATION, "sel_color_blue", app->sel_color.blue);
    g_key_file_set_double(kf, SETTINGS_GROUP_PERSONALIZATION, "sel_color_alpha", app->sel_color.alpha);
    g_key_file_set_double(kf, SETTINGS_GROUP_PERSONALIZATION, "sel_corner_radius", app->sel_corner_radius);
    g_key_file_set_string(kf, SETTINGS_GROUP_PERSONALIZATION, "theme", THEME_WORDS[app->theme_mode]);
    g_key_file_set_string(kf, SETTINGS_GROUP_PERSONALIZATION, "canvas_bg", CANVAS_BG_WORDS[app->canvas_bg_mode]);
    g_key_file_set_double(kf, SETTINGS_GROUP_PERSONALIZATION, "canvas_bg_color_red", app->canvas_bg_color.red);
    g_key_file_set_double(kf, SETTINGS_GROUP_PERSONALIZATION, "canvas_bg_color_green", app->canvas_bg_color.green);
    g_key_file_set_double(kf, SETTINGS_GROUP_PERSONALIZATION, "canvas_bg_color_blue", app->canvas_bg_color.blue);
    if (app->canvas_bg_image)
        g_key_file_set_string(kf, SETTINGS_GROUP_PERSONALIZATION, "canvas_bg_image", app->canvas_bg_image);
    g_key_file_set_string(kf, SETTINGS_GROUP_PERSONALIZATION, "canvas_bg_fit", CANVAS_BG_FIT_WORDS[app->canvas_bg_fit]);
    g_key_file_set_boolean(kf, SETTINGS_GROUP_PERSONALIZATION, "canvas_bg_parallax", app->canvas_bg_parallax);
    g_key_file_set_boolean(kf, SETTINGS_GROUP_PERSONALIZATION, "mountain_animated", app->mountain_animated);
    g_key_file_set_integer(kf, SETTINGS_GROUP_PERSONALIZATION, "page_gap_h", app->page_gap_h);
    g_key_file_set_integer(kf, SETTINGS_GROUP_PERSONALIZATION, "page_gap_v", app->page_gap_v);
#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS

    g_key_file_set_boolean(kf, SETTINGS_GROUP_SECURITY, "protected_mode_default", app->protected_mode_default);
#endif
#ifdef PDFVIEWER_WITH_FORMS
    g_key_file_set_boolean(kf, SETTINGS_GROUP_SECURITY, "js_forms_enabled", app->js_forms_enabled);
#endif
    g_key_file_set_boolean(kf, SETTINGS_GROUP_SECURITY, "undercover_default", app->undercover_default);
    g_key_file_set_boolean(kf, SETTINGS_GROUP_SECURITY, "verify_signatures_on_open", app->verify_signatures_on_open);
#ifdef PDFVIEWER_WITH_NETWORK

    g_key_file_set_boolean(kf, SETTINGS_GROUP_SECURITY, "sig_online_enabled", app->sig_online_enabled);
    g_key_file_set_boolean(kf, SETTINGS_GROUP_SECURITY, "sig_online_auto", app->sig_online_auto);
    g_key_file_set_boolean(kf, SETTINGS_GROUP_SECURITY, "update_check_enabled", app->update_check_enabled);
#endif

    g_key_file_set_boolean(kf, SETTINGS_GROUP_SECURITY, "link_allow_internal", app->link_allow_internal);
#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS
    g_key_file_set_boolean(kf, SETTINGS_GROUP_SECURITY, "link_allow_remote_goto", app->link_allow_remote_goto);
    g_key_file_set_boolean(kf, SETTINGS_GROUP_SECURITY, "link_allow_launch", app->link_allow_launch);
    g_key_file_set_boolean(kf, SETTINGS_GROUP_SECURITY, "link_allow_system_handler", app->link_allow_system_handler);
    g_key_file_set_boolean(kf, SETTINGS_GROUP_SECURITY, "link_allow_new_window", app->link_allow_new_window);
    g_key_file_set_boolean(kf, SETTINGS_GROUP_SECURITY, "link_allow_uri", app->link_allow_uri);
    g_key_file_set_boolean(kf, SETTINGS_GROUP_SECURITY, "link_confirm_always", app->link_confirm_always);
#else

#endif
    g_key_file_set_boolean(kf, SETTINGS_GROUP_GENERAL, "safe_rewrite_on_save_failure", app->safe_rewrite_on_save_failure);
    g_key_file_set_boolean(kf, SETTINGS_GROUP_GENERAL, "low_memory_mode", app->low_memory_mode);
    g_key_file_set_string(kf, SETTINGS_GROUP_GENERAL, "language", app->language);
    g_key_file_set_string(kf, SETTINGS_GROUP_GENERAL, "open_zoom", OPEN_ZOOM_WORDS[app->open_zoom_mode]);
    g_key_file_set_boolean(kf, SETTINGS_GROUP_GENERAL, "open_continuous", app->open_continuous);
#ifdef PDFVIEWER_WITH_SESSION
    g_key_file_set_boolean(kf, SETTINGS_GROUP_SECURITY, "remember_documents", app->remember_documents);
#endif
#ifdef PDFVIEWER_WITH_3D
    if (app->modules_3d_license_version > 0) {
        g_key_file_set_integer(kf, SETTINGS_GROUP_LICENSES, "modules_3d_license_version",
                               app->modules_3d_license_version);
        if (app->modules_3d_license_accepted_at)
            g_key_file_set_string(kf, SETTINGS_GROUP_LICENSES, "modules_3d_license_accepted_at",
                                  app->modules_3d_license_accepted_at);
    }
#endif

    GError *error = NULL;
    if (!g_key_file_save_to_file(kf, path, &error)) {
        g_message("settings: failed to save %s: %s", path, error->message);
        g_error_free(error);
    }
    g_key_file_free(kf);
    g_free(path);
}

static gboolean settings_resolve_key(GKeyFile *kf,
                                     const char *group, const char *key,
                                     const char *legacy_group, const char *legacy_key,
                                     const char **out_group, const char **out_key,
                                     gboolean *saw_legacy) {
    if (g_key_file_has_key(kf, group, key, NULL)) {
        *out_group = group; *out_key = key;
        return TRUE;
    }
    if (legacy_group && g_key_file_has_key(kf, legacy_group, legacy_key, NULL)) {
        *out_group = legacy_group; *out_key = legacy_key;
        *saw_legacy = TRUE;
        return TRUE;
    }
    return FALSE;
}

static void settings_load_bool(GKeyFile *kf, const char *group, const char *key,
                               const char *legacy_group, const char *legacy_key,
                               gboolean *field, gboolean *saw_legacy) {
    const char *g = NULL, *k = NULL;
    if (!settings_resolve_key(kf, group, key, legacy_group, legacy_key, &g, &k, saw_legacy)) return;
    GError *error = NULL;
    gboolean v = g_key_file_get_boolean(kf, g, k, &error);
    if (!error) *field = v;
    g_clear_error(&error);
}

static void settings_load_double(GKeyFile *kf, const char *group, const char *key,
                                 const char *legacy_group, const char *legacy_key,
                                 double *field, gboolean *saw_legacy) {
    const char *g = NULL, *k = NULL;
    if (!settings_resolve_key(kf, group, key, legacy_group, legacy_key, &g, &k, saw_legacy)) return;
    GError *error = NULL;
    double v = g_key_file_get_double(kf, g, k, &error);
    if (!error) *field = v;
    g_clear_error(&error);
}

void load_settings_from_disk(struct App *app) {
    char *path = settings_config_path();
    GKeyFile *kf = g_key_file_new();
    if (g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL)) {
        gboolean saw_legacy = FALSE;

        struct { const char *key; float *field; } color_keys[] = {
            { "sel_color_red",   &app->sel_color.red },
            { "sel_color_green", &app->sel_color.green },
            { "sel_color_blue",  &app->sel_color.blue },
            { "sel_color_alpha", &app->sel_color.alpha },
        };
        for (size_t i = 0; i < G_N_ELEMENTS(color_keys); i++) {
            double v = *color_keys[i].field;
            settings_load_double(kf, SETTINGS_GROUP_PERSONALIZATION, color_keys[i].key,
                                 LEGACY_GROUP_PERSONALIZATION, color_keys[i].key,
                                 &v, &saw_legacy);
            *color_keys[i].field = (float)v;
        }

        settings_load_double(kf, SETTINGS_GROUP_PERSONALIZATION, "sel_corner_radius",
                             LEGACY_GROUP_PERSONALIZATION, "sel_corner_radius",
                             &app->sel_corner_radius, &saw_legacy);

#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS
        settings_load_bool(kf, SETTINGS_GROUP_SECURITY, "protected_mode_default",
                           LEGACY_GROUP_SECURITY, "modalita_protetta_default",
                           &app->protected_mode_default, &saw_legacy);
#endif
        settings_load_bool(kf, SETTINGS_GROUP_SECURITY, "undercover_default", NULL, NULL,
                           &app->undercover_default, &saw_legacy);

        if (g_key_file_has_key(kf, SETTINGS_GROUP_SECURITY, "verify_signatures_on_open", NULL))
            app->verify_signatures_on_open = g_key_file_get_boolean(
                kf, SETTINGS_GROUP_SECURITY, "verify_signatures_on_open", NULL);
#ifdef PDFVIEWER_WITH_NETWORK

        if (g_key_file_has_key(kf, SETTINGS_GROUP_SECURITY, "sig_online_enabled", NULL))
            app->sig_online_enabled = g_key_file_get_boolean(kf, SETTINGS_GROUP_SECURITY, "sig_online_enabled", NULL);
        if (g_key_file_has_key(kf, SETTINGS_GROUP_SECURITY, "sig_online_auto", NULL))
            app->sig_online_auto = g_key_file_get_boolean(kf, SETTINGS_GROUP_SECURITY, "sig_online_auto", NULL);
        if (g_key_file_has_key(kf, SETTINGS_GROUP_SECURITY, "update_check_enabled", NULL))
            app->update_check_enabled = g_key_file_get_boolean(kf, SETTINGS_GROUP_SECURITY, "update_check_enabled", NULL);
#endif
#ifdef PDFVIEWER_WITH_3D
        if (g_key_file_has_key(kf, SETTINGS_GROUP_LICENSES, "modules_3d_license_version", NULL)) {
            app->modules_3d_license_version =
                g_key_file_get_integer(kf, SETTINGS_GROUP_LICENSES, "modules_3d_license_version", NULL);
            g_free(app->modules_3d_license_accepted_at);
            app->modules_3d_license_accepted_at =
                g_key_file_get_string(kf, SETTINGS_GROUP_LICENSES, "modules_3d_license_accepted_at", NULL);
        }
#endif
#ifdef PDFVIEWER_WITH_FORMS
        settings_load_bool(kf, SETTINGS_GROUP_SECURITY, "js_forms_enabled",
                           LEGACY_GROUP_SECURITY, "javascript_form_abilitato",
                           &app->js_forms_enabled, &saw_legacy);
#endif

        struct { const char *key; const char *legacy_key; gboolean *field; } link_keys[] = {
            { "link_allow_internal",      "link_salti_interni",      &app->link_allow_internal },
#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS
            { "link_allow_remote_goto",   "link_altro_documento",    &app->link_allow_remote_goto },
            { "link_allow_launch",        "link_apri_file",          &app->link_allow_launch },
            { "link_allow_system_handler","link_gestore_di_sistema", &app->link_allow_system_handler },
            { "link_allow_new_window",    "link_finestra_separata",  &app->link_allow_new_window },
            { "link_allow_uri",           "link_indirizzi_web",      &app->link_allow_uri },
            { "link_confirm_always",      "link_chiedi_conferma",    &app->link_confirm_always },
#endif
        };
        for (size_t i = 0; i < G_N_ELEMENTS(link_keys); i++) {
            settings_load_bool(kf, SETTINGS_GROUP_SECURITY, link_keys[i].key,
                               LEGACY_GROUP_SECURITY, link_keys[i].legacy_key,
                               link_keys[i].field, &saw_legacy);
        }

        settings_load_bool(kf, SETTINGS_GROUP_GENERAL, "safe_rewrite_on_save_failure",
                           LEGACY_GROUP_GENERAL, "riscrittura_sicura_su_salvataggio_fallito",
                           &app->safe_rewrite_on_save_failure, &saw_legacy);
        settings_load_bool(kf, SETTINGS_GROUP_GENERAL, "low_memory_mode",
                           LEGACY_GROUP_GENERAL, "risparmia_memoria_documenti_lunghi",
                           &app->low_memory_mode, &saw_legacy);

        char *word = g_key_file_get_string(kf, SETTINGS_GROUP_PERSONALIZATION, "theme", NULL);
        app->theme_mode = word_index(THEME_WORDS, G_N_ELEMENTS(THEME_WORDS), word, app->theme_mode);
        g_free(word);
        word = g_key_file_get_string(kf, SETTINGS_GROUP_PERSONALIZATION, "canvas_bg", NULL);
        app->canvas_bg_mode = word_index(CANVAS_BG_WORDS, G_N_ELEMENTS(CANVAS_BG_WORDS), word, app->canvas_bg_mode);
        g_free(word);
        word = g_key_file_get_string(kf, SETTINGS_GROUP_PERSONALIZATION, "canvas_bg_fit", NULL);
        app->canvas_bg_fit = word_index(CANVAS_BG_FIT_WORDS, G_N_ELEMENTS(CANVAS_BG_FIT_WORDS), word, app->canvas_bg_fit);
        g_free(word);
        struct { const char *key; float *field; } bg_color_keys[] = {
            { "canvas_bg_color_red",   &app->canvas_bg_color.red },
            { "canvas_bg_color_green", &app->canvas_bg_color.green },
            { "canvas_bg_color_blue",  &app->canvas_bg_color.blue },
        };
        for (size_t i = 0; i < G_N_ELEMENTS(bg_color_keys); i++) {
            double v = *bg_color_keys[i].field;
            settings_load_double(kf, SETTINGS_GROUP_PERSONALIZATION, bg_color_keys[i].key, NULL, NULL,
                                 &v, &saw_legacy);
            *bg_color_keys[i].field = (float)CLAMP(v, 0.0, 1.0);
        }
        settings_load_bool(kf, SETTINGS_GROUP_PERSONALIZATION, "canvas_bg_parallax", NULL, NULL,
                           &app->canvas_bg_parallax, &saw_legacy);
        settings_load_bool(kf, SETTINGS_GROUP_PERSONALIZATION, "mountain_animated", NULL, NULL,
                           &app->mountain_animated, &saw_legacy);

        struct { const char *key; int *field; } gap_keys[] = {
            { "page_gap_h", &app->page_gap_h },
            { "page_gap_v", &app->page_gap_v },
        };
        for (size_t i = 0; i < G_N_ELEMENTS(gap_keys); i++) {
            GError *gap_err = NULL;
            int v = g_key_file_get_integer(kf, SETTINGS_GROUP_PERSONALIZATION, gap_keys[i].key, &gap_err);
            if (!gap_err) *gap_keys[i].field = CLAMP(v, 0, PAGE_GAP_MAX);
            g_clear_error(&gap_err);
        }
        word = g_key_file_get_string(kf, SETTINGS_GROUP_PERSONALIZATION, "canvas_bg_image", NULL);
        if (word && *word) {
            g_free(app->canvas_bg_image);
            app->canvas_bg_image = word;
        } else {
            g_free(word);
        }
        word = g_key_file_get_string(kf, SETTINGS_GROUP_GENERAL, "open_zoom", NULL);
        app->open_zoom_mode = word_index(OPEN_ZOOM_WORDS, G_N_ELEMENTS(OPEN_ZOOM_WORDS), word, app->open_zoom_mode);
        g_free(word);
        word = g_key_file_get_string(kf, SETTINGS_GROUP_GENERAL, "language", NULL);
        if (language_is_known(word)) g_strlcpy(app->language, word, sizeof(app->language));
        g_free(word);
        settings_load_bool(kf, SETTINGS_GROUP_GENERAL, "open_continuous", NULL, NULL,
                           &app->open_continuous, &saw_legacy);
#ifdef PDFVIEWER_WITH_SESSION
        settings_load_bool(kf, SETTINGS_GROUP_SECURITY, "remember_documents", NULL, NULL,
                           &app->remember_documents, &saw_legacy);
#endif

        g_key_file_free(kf);
        g_free(path);
        if (saw_legacy) {

            g_message("settings: migrating the Italian key names to the English format");
            save_settings_to_disk(app);
        }
        return;
    }
    g_key_file_free(kf);
    g_free(path);
}

static struct {
    App *app;
    GtkWidget *window;
    GtkWidget *stack;
    gboolean syncing;
#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS
    GtkWidget *system_handler_row;
    GtkWidget *new_window_row;
    GtkWidget *confirm_row;
#endif
#ifdef PDFVIEWER_WITH_SESSION
    GtkWidget *remember_switch;
    GtkWidget *history_button;
#endif
#ifdef PDFVIEWER_WITH_NETWORK
    GtkWidget *sig_online_auto_row;
#endif
    GtkWidget *restart_row;
    GtkWidget *bg_mode_dropdown;
    GtkWidget *bg_color_row;
    GtkWidget *bg_image_row;
    GtkWidget *bg_fit_row;
    GtkWidget *bg_parallax_row;
    GtkWidget *bg_image_label;
} s_ui;

static void settings_changed(App *app) {
    save_settings_to_disk(app);
}

static void settings_sync_dependencies(App *app) {
#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS
    gboolean opens_files = app->link_allow_remote_goto || app->link_allow_launch;
    if (s_ui.system_handler_row) gtk_widget_set_sensitive(s_ui.system_handler_row, opens_files);
    if (s_ui.new_window_row) gtk_widget_set_sensitive(s_ui.new_window_row, opens_files);
    if (s_ui.confirm_row) gtk_widget_set_sensitive(s_ui.confirm_row, opens_files || app->link_allow_uri);
#endif
#ifdef PDFVIEWER_WITH_NETWORK
    if (s_ui.sig_online_auto_row) gtk_widget_set_sensitive(s_ui.sig_online_auto_row, app->sig_online_enabled);

    toolbar_bars_sync(app);

    if (!app->update_check_enabled)
        app->update_available = FALSE;
    update_check_sync_ui(app);

    static int update_was_enabled = -1;
    if (update_was_enabled == 0 && app->update_check_enabled)
        update_check_start(app);
    update_was_enabled = app->update_check_enabled ? 1 : 0;
#endif
    (void)app;
}

static GtkWidget *settings_page_new(void) {
    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_margin_start(page, 16);
    gtk_widget_set_margin_end(page, 16);
    gtk_widget_set_margin_top(page, 16);
    gtk_widget_set_margin_bottom(page, 16);
    return page;
}

static GtkWidget *settings_page_scroller(GtkWidget *page) {
    GtkWidget *scroller = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroller), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroller), page);
    gtk_widget_set_vexpand(scroller, TRUE);
    gtk_widget_set_hexpand(scroller, TRUE);
    return scroller;
}

static void append_group_heading(GtkWidget *page, const char *title) {
    GtkWidget *label = gtk_label_new(title);
    gtk_widget_add_css_class(label, "heading");
    gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
    gtk_widget_set_margin_top(label, 8);
    gtk_box_append(GTK_BOX(page), label);
}

static GtkWidget *append_row(GtkWidget *page, const char *title, const char *desc, GtkWidget *control) {
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *labels = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_hexpand(labels, TRUE);
    gtk_widget_set_valign(labels, GTK_ALIGN_CENTER);

    GtkWidget *title_label = gtk_label_new(title);
    gtk_label_set_wrap(GTK_LABEL(title_label), TRUE);
    gtk_label_set_xalign(GTK_LABEL(title_label), 0.0f);
    gtk_box_append(GTK_BOX(labels), title_label);
    if (desc && *desc) {
        GtkWidget *desc_label = gtk_label_new(desc);
        gtk_label_set_wrap(GTK_LABEL(desc_label), TRUE);
        gtk_label_set_xalign(GTK_LABEL(desc_label), 0.0f);
        gtk_widget_add_css_class(desc_label, "dim-label");
        gtk_box_append(GTK_BOX(labels), desc_label);
    }

    gtk_widget_set_valign(control, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(row), labels);
    gtk_box_append(GTK_BOX(row), control);
    gtk_box_append(GTK_BOX(page), row);
    return row;
}

static void on_switch_changed(GObject *sw, GParamSpec *, gpointer user_data) {
    if (s_ui.syncing) return;
    App *app = (App *)user_data;
    gboolean *field = (gboolean *)g_object_get_data(sw, "settings-field");
    *field = gtk_switch_get_active(GTK_SWITCH(sw));
    settings_sync_dependencies(app);
    settings_changed(app);
}

static GtkWidget *append_switch_row(GtkWidget *page, App *app, const char *title, const char *desc,
                                    gboolean *field) {
    GtkWidget *sw = gtk_switch_new();
    gtk_switch_set_active(GTK_SWITCH(sw), *field);
    g_object_set_data(G_OBJECT(sw), "settings-field", field);
    g_signal_connect(sw, "notify::active", G_CALLBACK(on_switch_changed), app);
    return append_row(page, title, desc, sw);
}

typedef void (*DropDownApply)(App *app, guint selected);

static void on_dropdown_changed(GObject *dd, GParamSpec *, gpointer user_data) {
    if (s_ui.syncing) return;
    App *app = (App *)user_data;
    DropDownApply apply = (DropDownApply)g_object_get_data(dd, "settings-apply");
    apply(app, gtk_drop_down_get_selected(GTK_DROP_DOWN(dd)));
    settings_changed(app);
}

static GtkWidget *append_dropdown_row(GtkWidget *page, App *app, const char *title, const char *desc,
                                      const char *const *items, guint selected, DropDownApply apply) {
    GtkWidget *dd = gtk_drop_down_new_from_strings(items);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(dd), selected);
    g_object_set_data(G_OBJECT(dd), "settings-apply", (gpointer)apply);
    g_signal_connect(dd, "notify::selected", G_CALLBACK(on_dropdown_changed), app);
    return append_row(page, title, desc, dd);
}

static void sync_restart_row(App *app) {
    if (s_ui.restart_row)
        gtk_widget_set_visible(s_ui.restart_row, strcmp(app->language, app->running_language) != 0);
}

static void apply_language(App *app, guint selected) {
    if (selected == 0 || selected > G_N_ELEMENTS(LANGUAGE_CODES)) app->language[0] = '\0';
    else g_strlcpy(app->language, LANGUAGE_CODES[selected - 1], sizeof(app->language));
    sync_restart_row(app);
}

static void settings_restart_app(App *app, GtkWidget *parent) {
    for (guint i = 0; i < app->tabs->len; i++) {
        Tab *t = (Tab *)g_ptr_array_index(app->tabs, i);
        if (tab_has_unsaved_changes(app, t)) {
            GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", _("Some documents have unsaved changes"));
            gtk_alert_dialog_set_detail(dialog, _("Save or close them, then restart."));
            gtk_alert_dialog_show(dialog, GTK_WINDOW(gtk_widget_get_root(parent)));
            g_object_unref(dialog);
            return;
        }
    }
    GPtrArray *paths = g_ptr_array_new();
    for (guint i = 0; i < app->tabs->len; i++) {
        Tab *t = (Tab *)g_ptr_array_index(app->tabs, i);
        if (t->path) g_ptr_array_add(paths, g_strdup(t->path));
    }
    g_ptr_array_add(paths, NULL);
    app->restart_paths = (char **)g_ptr_array_free(paths, FALSE);
    LOG_UI("user interaction: Settings > Restart Now (language '%s')", app->language);
    g_application_quit(g_application_get_default());
}

static void on_restart_clicked(GtkButton *button, gpointer user_data) {
    settings_restart_app((App *)user_data, GTK_WIDGET(button));
}

static void apply_open_zoom(App *app, guint selected) {
    app->open_zoom_mode = selected <= OPEN_ZOOM_ACTUAL ? (int)selected : OPEN_ZOOM_FIT_WIDTH;
}

static void apply_open_layout(App *app, guint selected) {
    app->open_continuous = selected == 0;
}

static GtkWidget *build_general_page(App *app) {
    GtkWidget *page = settings_page_new();

    const char *languages[] = { _("System default"), "Italiano", "English", NULL };
    guint lang_sel = 0;
    for (guint i = 0; i < G_N_ELEMENTS(LANGUAGE_CODES); i++)
        if (strcmp(app->language, LANGUAGE_CODES[i]) == 0) lang_sel = i + 1;
    append_dropdown_row(page, app, _("Language"), NULL, languages, lang_sel, apply_language);
    GtkWidget *restart_btn = gtk_button_new_with_label(_("Restart Now"));
    gtk_widget_add_css_class(restart_btn, "suggested-action");
    g_signal_connect(restart_btn, "clicked", G_CALLBACK(on_restart_clicked), app);
    s_ui.restart_row = append_row(page, _("The new language applies after a restart."),
#ifdef PDFVIEWER_WITH_SESSION
                                  _("Open documents reopen where you are now."),
#else
                                  _("Open documents are opened again."),
#endif
                                  restart_btn);
    sync_restart_row(app);

    append_group_heading(page, _("Opening documents"));
    const char *zooms[] = { _("Fit width"), _("Fit page"), "100%", NULL };
    append_dropdown_row(page, app, _("Zoom"),
#ifdef PDFVIEWER_WITH_SESSION
        _("Documents you have already opened reopen where you left them."),
#else
        NULL,
#endif
        zooms, (guint)app->open_zoom_mode, apply_open_zoom);
    const char *layouts[] = { _("Continuous"), _("Single page"), NULL };
    append_dropdown_row(page, app, _("Page layout"), NULL,
                        layouts, app->open_continuous ? 0 : 1, apply_open_layout);

    append_group_heading(page, _("Saving and memory"));
    append_switch_row(page, app, _("Rewrite the file if saving fails"),
        _("When a file can't be updated in place, a full copy replaces it. "
          "If that fails too, you are asked where to save."),
        &app->safe_rewrite_on_save_failure);
    append_switch_row(page, app, _("Save memory on long documents"),
        _("Frees pages you have scrolled past. Uses far less memory; "
          "going back renders them again."),
        &app->low_memory_mode);

    return settings_page_scroller(page);
}

static void apply_theme(App *app, guint selected) {
    app->theme_mode = selected <= THEME_MODE_DARK ? (int)selected : THEME_MODE_SYSTEM;
    ui_apply_color_scheme(app->theme_mode);
}

static void redraw_all_tabs(App *app) {
    for (guint i = 0; i < app->tabs->len; i++) {
        Tab *t = (Tab *)g_ptr_array_index(app->tabs, i);
        gtk_widget_queue_draw(t->ui.drawing_area);
    }
}

static void on_sel_color_changed(GObject *picker, GParamSpec *, gpointer user_data) {
    if (s_ui.syncing) return;
    App *app = (App *)user_data;
    app->sel_color = *gtk_color_dialog_button_get_rgba(GTK_COLOR_DIALOG_BUTTON(picker));

    redraw_all_tabs(app);
    settings_changed(app);
}

static void on_sel_radius_changed(GtkSpinButton *spin, gpointer user_data) {
    if (s_ui.syncing) return;
    App *app = (App *)user_data;
    app->sel_corner_radius = gtk_spin_button_get_value(spin);
    redraw_all_tabs(app);
    settings_changed(app);
}

static void relayout_all_tabs(App *app) {
    for (guint i = 0; i < app->tabs->len; i++)
        ((Tab *)g_ptr_array_index(app->tabs, i))->applyPageGap();
}

static void on_page_gap_h_changed(GtkSpinButton *spin, gpointer user_data) {
    if (s_ui.syncing) return;
    App *app = (App *)user_data;
    app->page_gap_h = gtk_spin_button_get_value_as_int(spin);
    LOG_UI("user interaction: Settings > page spacing horizontal = %d px", app->page_gap_h);
    relayout_all_tabs(app);
    settings_changed(app);
}

static void on_page_gap_v_changed(GtkSpinButton *spin, gpointer user_data) {
    if (s_ui.syncing) return;
    App *app = (App *)user_data;
    app->page_gap_v = gtk_spin_button_get_value_as_int(spin);
    LOG_UI("user interaction: Settings > page spacing vertical = %d px", app->page_gap_v);
    relayout_all_tabs(app);
    settings_changed(app);
}

static void sync_canvas_bg_rows(App *app) {

    if (s_ui.bg_color_row) gtk_widget_set_visible(s_ui.bg_color_row, app->canvas_bg_mode == CANVAS_BG_COLOR);
    if (s_ui.bg_image_row) gtk_widget_set_visible(s_ui.bg_image_row, app->canvas_bg_mode == CANVAS_BG_IMAGE);
    if (s_ui.bg_fit_row) gtk_widget_set_visible(s_ui.bg_fit_row, app->canvas_bg_mode == CANVAS_BG_IMAGE);
    if (s_ui.bg_parallax_row) gtk_widget_set_visible(s_ui.bg_parallax_row, app->canvas_bg_mode == CANVAS_BG_IMAGE);
    if (s_ui.bg_image_label) {
        char *name = app->canvas_bg_image ? g_path_get_basename(app->canvas_bg_image) : NULL;
        gtk_label_set_text(GTK_LABEL(s_ui.bg_image_label), name ? name : _("Choose..."));
        gtk_widget_set_tooltip_text(s_ui.bg_image_label, app->canvas_bg_image);
        g_free(name);
    }
}

static void apply_canvas_bg_mode(App *app, guint selected) {
    app->canvas_bg_mode = selected <= CANVAS_BG_IMAGE ? (int)selected : CANVAS_BG_THEME;
    sync_canvas_bg_rows(app);
    canvas_bg_changed(app);
}

static void apply_canvas_bg_fit(App *app, guint selected) {
    app->canvas_bg_fit = selected <= CANVAS_BG_FIT_CENTER ? (int)selected : CANVAS_BG_FIT_FILL;
    canvas_bg_changed(app);
}

static void on_canvas_bg_color_changed(GObject *picker, GParamSpec *, gpointer user_data) {
    if (s_ui.syncing) return;
    App *app = (App *)user_data;
    app->canvas_bg_color = *gtk_color_dialog_button_get_rgba(GTK_COLOR_DIALOG_BUTTON(picker));
    app->canvas_bg_color.alpha = 1.0f;
    canvas_bg_changed(app);
    settings_changed(app);
}

static void on_canvas_bg_image_chosen(GObject *source, GAsyncResult *res, gpointer user_data) {
    App *app = (App *)user_data;
    GFile *file = gtk_file_dialog_open_finish(GTK_FILE_DIALOG(source), res, NULL);
    if (!file) return;
    char *path = g_file_get_path(file);
    g_object_unref(file);
    if (!path) return;
    LOG_UI("user interaction: Settings > canvas background image -> %s", path);
    g_free(app->canvas_bg_image);
    app->canvas_bg_image = path;

    app->canvas_bg_mode = CANVAS_BG_IMAGE;

    canvas_bg_free(app);

    if (s_ui.bg_mode_dropdown) {
        s_ui.syncing = TRUE;
        gtk_drop_down_set_selected(GTK_DROP_DOWN(s_ui.bg_mode_dropdown), CANVAS_BG_IMAGE);
        s_ui.syncing = FALSE;
    }
    sync_canvas_bg_rows(app);
    canvas_bg_changed(app);
    settings_changed(app);
}

static void on_canvas_bg_image_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    GtkFileDialog *dialog = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dialog, _("Background image"));
    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, _("Images"));
    image_file_filter_add_pixbuf_formats(filter);
    GListStore *filters = g_list_store_new(GTK_TYPE_FILE_FILTER);
    g_list_store_append(filters, filter);
    gtk_file_dialog_set_filters(dialog, G_LIST_MODEL(filters));
    gtk_file_dialog_set_default_filter(dialog, filter);
    g_object_unref(filters);
    g_object_unref(filter);
    if (app->canvas_bg_image) {
        GFile *current = g_file_new_for_path(app->canvas_bg_image);
        gtk_file_dialog_set_initial_file(dialog, current);
        g_object_unref(current);
    }
    GtkRoot *root = gtk_widget_get_root(GTK_WIDGET(button));
    gtk_file_dialog_open(dialog, GTK_IS_WINDOW(root) ? GTK_WINDOW(root) : NULL, NULL,
                         on_canvas_bg_image_chosen, app);
    g_object_unref(dialog);
}

static void append_canvas_bg_rows(GtkWidget *page, App *app) {
    append_group_heading(page, _("Document background"));
    const char *modes[] = { _("Theme default"), _("Color"), _("Image"), NULL };
    GtkWidget *mode_row = append_dropdown_row(page, app, _("Background"),
        _("What you see around and between the pages."),
        modes, (guint)app->canvas_bg_mode, apply_canvas_bg_mode);

    s_ui.bg_mode_dropdown = gtk_widget_get_last_child(mode_row);

    GtkColorDialog *color_dialog = gtk_color_dialog_new();
    gtk_color_dialog_set_title(color_dialog, _("Background color"));
    gtk_color_dialog_set_with_alpha(color_dialog, FALSE);
    GtkWidget *picker = gtk_color_dialog_button_new(color_dialog);
    gtk_color_dialog_button_set_rgba(GTK_COLOR_DIALOG_BUTTON(picker), &app->canvas_bg_color);
    g_signal_connect(picker, "notify::rgba", G_CALLBACK(on_canvas_bg_color_changed), app);
    s_ui.bg_color_row = append_row(page, _("Color"), NULL, picker);

    GtkWidget *image_label = gtk_label_new(NULL);
    gtk_label_set_ellipsize(GTK_LABEL(image_label), PANGO_ELLIPSIZE_MIDDLE);
    gtk_label_set_max_width_chars(GTK_LABEL(image_label), 20);
    GtkWidget *image_btn = gtk_button_new();
    gtk_button_set_child(GTK_BUTTON(image_btn), image_label);
    g_signal_connect(image_btn, "clicked", G_CALLBACK(on_canvas_bg_image_clicked), app);
    s_ui.bg_image_row = append_row(page, _("Image"), NULL, image_btn);
    s_ui.bg_image_label = image_label;

    const char *fits[] = { _("Fill"), _("Tile"), _("Center"), NULL };
    s_ui.bg_fit_row = append_dropdown_row(page, app, _("Image placement"), NULL,
                                          fits, (guint)app->canvas_bg_fit, apply_canvas_bg_fit);
    s_ui.bg_parallax_row = append_switch_row(page, app, _("Parallax"),
        _("The image follows the scrolling, but only slightly."),
        &app->canvas_bg_parallax);

    g_signal_connect_swapped(gtk_widget_get_last_child(s_ui.bg_parallax_row), "notify::active",
                             G_CALLBACK(canvas_bg_changed), app);
    sync_canvas_bg_rows(app);
}

static GtkWidget *build_appearance_page(App *app) {
    GtkWidget *page = settings_page_new();

    const char *themes[] = { _("System default"), _("Light"), _("Dark"), NULL };
    append_dropdown_row(page, app, _("Theme"), NULL, themes, (guint)app->theme_mode, apply_theme);
    GtkWidget *mountain_row = append_switch_row(page, app, _("Animate the mountain"),
        _("On the start page and in the About window. It slows down or stops by itself when the computer is busy or saving power."),
        &app->mountain_animated);

    g_signal_connect_swapped(gtk_widget_get_last_child(mountain_row), "notify::active",
                             G_CALLBACK(wave_background_setting_changed), app);

    append_group_heading(page, _("Text selection"));
    GtkColorDialog *color_dialog = gtk_color_dialog_new();
    gtk_color_dialog_set_title(color_dialog, _("Selection color"));
    gtk_color_dialog_set_with_alpha(color_dialog, TRUE);
    GtkWidget *picker = gtk_color_dialog_button_new(color_dialog);
    gtk_color_dialog_button_set_rgba(GTK_COLOR_DIALOG_BUTTON(picker), &app->sel_color);
    g_signal_connect(picker, "notify::rgba", G_CALLBACK(on_sel_color_changed), app);
    append_row(page, _("Color"), NULL, picker);

    GtkWidget *radius = gtk_spin_button_new_with_range(0.0, 20.0, 1.0);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(radius), app->sel_corner_radius);
    g_signal_connect(radius, "value-changed", G_CALLBACK(on_sel_radius_changed), app);
    append_row(page, _("Corner radius (px)"), NULL, radius);

    append_group_heading(page, _("Page spacing"));
    GtkWidget *gap_h = gtk_spin_button_new_with_range(0.0, PAGE_GAP_MAX, 1.0);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(gap_h), app->page_gap_h);
    g_signal_connect(gap_h, "value-changed", G_CALLBACK(on_page_gap_h_changed), app);
    append_row(page, _("Horizontal (px)"), _("Between the two pages side by side in dual mode."), gap_h);
    GtkWidget *gap_v = gtk_spin_button_new_with_range(0.0, PAGE_GAP_MAX, 1.0);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(gap_v), app->page_gap_v);
    g_signal_connect(gap_v, "value-changed", G_CALLBACK(on_page_gap_v_changed), app);
    append_row(page, _("Vertical (px)"), _("Between one page (or pair of pages) and the next."), gap_v);

    append_canvas_bg_rows(page, app);

    return settings_page_scroller(page);
}

#ifdef PDFVIEWER_WITH_SESSION
static void on_clear_doc_history_confirmed(GObject *source, GAsyncResult *res, gpointer user_data) {
    GtkWidget *button = GTK_WIDGET(user_data);
    int choice = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), res, NULL);
    if (choice == 1) {
        doc_state_clear_all();

        gtk_button_set_label(GTK_BUTTON(button), _("Deleted"));
        gtk_widget_set_sensitive(button, FALSE);
    }
    g_object_unref(button);
}

static void on_clear_doc_history_clicked(GtkButton *button, gpointer) {
    GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", _("Delete the document history?"));
    gtk_alert_dialog_set_detail(dialog,
        _("Clears the recent files and the saved position of every document. "
          "The documents themselves are not touched."));
    const char *buttons[] = { _("Cancel"), _("Delete"), NULL };
    gtk_alert_dialog_set_buttons(dialog, buttons);
    gtk_alert_dialog_set_cancel_button(dialog, 0);
    gtk_alert_dialog_set_default_button(dialog, 0);
    gtk_alert_dialog_choose(dialog, GTK_WINDOW(gtk_widget_get_root(GTK_WIDGET(button))), NULL,
                            on_clear_doc_history_confirmed, g_object_ref(button));
    g_object_unref(dialog);
}

static void on_remember_off_confirmed(GObject *source, GAsyncResult *res, gpointer user_data) {
    App *app = (App *)user_data;
    int choice = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), res, NULL);
    if (choice != 1) {
        if (s_ui.remember_switch) {
            s_ui.syncing = TRUE;
            gtk_switch_set_active(GTK_SWITCH(s_ui.remember_switch), TRUE);
            s_ui.syncing = FALSE;
        }
        return;
    }
    app->remember_documents = FALSE;
    doc_state_disable();
    if (s_ui.history_button) gtk_widget_set_sensitive(s_ui.history_button, FALSE);
    settings_changed(app);
}

static void on_remember_changed(GObject *sw, GParamSpec *, gpointer user_data) {
    if (s_ui.syncing) return;
    App *app = (App *)user_data;
    if (gtk_switch_get_active(GTK_SWITCH(sw))) {
        app->remember_documents = TRUE;
        doc_state_load();
        if (s_ui.history_button) {
            gtk_button_set_label(GTK_BUTTON(s_ui.history_button), _("Delete..."));
            gtk_widget_set_sensitive(s_ui.history_button, TRUE);
        }
        settings_changed(app);
        return;
    }
    GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", _("Stop remembering documents?"));
    gtk_alert_dialog_set_detail(dialog,
        _("The recent files and the saved position of every document are deleted now."));
    const char *buttons[] = { _("Cancel"), _("Turn off"), NULL };
    gtk_alert_dialog_set_buttons(dialog, buttons);
    gtk_alert_dialog_set_cancel_button(dialog, 0);
    gtk_alert_dialog_set_default_button(dialog, 0);
    gtk_alert_dialog_choose(dialog, GTK_WINDOW(gtk_widget_get_root(GTK_WIDGET(sw))), NULL,
                            on_remember_off_confirmed, app);
    g_object_unref(dialog);
}
#endif

static GtkWidget *build_security_page(App *app) {
    GtkWidget *page = settings_page_new();

#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS

    append_switch_row(page, app, _("Protected Mode"),
#ifdef PDFVIEWER_WITH_3D
        _("New documents open with links, form fields, annotations and 3D models inactive, "
          "so nothing opens by accident. Turn it off for one document from the bar above it."),
#else
        _("New documents open with links, form fields and annotations inactive, "
          "so nothing opens by accident. Turn it off for one document from the bar above it."),
#endif
        &app->protected_mode_default);
#endif

    append_switch_row(page, app, _("Undercover"),
        _("New documents open blurred and darkened except around the pointer, so people nearby "
          "can't read them. Turn it off for one document from the Protect bar."),
        &app->undercover_default);

#ifdef PDFVIEWER_WITH_FORMS

    append_switch_row(page, app, _("Run JavaScript in forms"),
        _("Lets form fields calculate totals and check or format values. Scripts can only "
          "read and write fields of the same document."),
        &app->js_forms_enabled);
#endif

#ifdef PDFVIEWER_WITH_NETWORK
    append_switch_row(page, app, _("Check digital signatures"),
        _("When a PDF is opened, checks that signed content is unchanged and who signed it. "
          "Signers are trusted if their certificate authority is on the EU trusted list built into the app, "
          "or if their certificate is in the trusted certificates folder. "
          "Revocation is checked with the evidence the document carries, and online only if enabled below."),
        &app->verify_signatures_on_open);

    append_switch_row(page, app, _("Check signatures online"),
        _("For certificates whose revocation evidence is not in the document, asks the certificate "
          "authority that issued them (OCSP, or its revocation list). The authority receives your IP "
          "address and which certificate is being checked. Off: no certificate authority is contacted."),
        &app->sig_online_enabled);
    s_ui.sig_online_auto_row = append_switch_row(page, app, _("Check online automatically"),
        _("On: every time signatures are checked. Off: only when you click \"Check online\" in the "
          "Protect bar."),
        &app->sig_online_auto);

    append_switch_row(page, app, _("Check for new versions"),
        _("Each time the app starts, asks the Montecristo website whether a newer version exists. "
          "The website sees your IP address, your operating system and the version of the app. "
          "Nothing is downloaded or installed. Off: it asks only when you click \"Check for updates\" in About."),
        &app->update_check_enabled);
#else
    append_switch_row(page, app, _("Check digital signatures"),
        _("When a PDF is opened, checks that signed content is unchanged and who signed it. "
          "Signers are trusted if their certificate authority is on the EU trusted list built into the app, "
          "or if their certificate is in the trusted certificates folder. "
          "The app never goes online: revocation is checked only with the evidence the document carries."),
        &app->verify_signatures_on_open);
#endif

    append_group_heading(page, _("Links"));
    append_switch_row(page, app, _("Follow links within the document"),
        _("Table of contents, cross-references, notes."),
        &app->link_allow_internal);
#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS
    append_switch_row(page, app, _("Open other documents"),
        _("In a new tab, at the page the link points to."),
        &app->link_allow_remote_goto);
    append_switch_row(page, app, _("Open linked files"),
        _("Only formats this app can display. Programs and scripts are never run."),
        &app->link_allow_launch);
    s_ui.system_handler_row = append_switch_row(page, app, _("Open other formats with the system's program"),
        _("Spreadsheets, archives and other files this app can't display."),
        &app->link_allow_system_handler);
    s_ui.new_window_row = append_switch_row(page, app, _("Let links open a new window"),
        _("Otherwise the document opens in a new tab."),
        &app->link_allow_new_window);
    append_switch_row(page, app, _("Open web and email addresses"),
        _("In the default browser or mail app."),
        &app->link_allow_uri);
    s_ui.confirm_row = append_switch_row(page, app, _("Ask before opening anything outside the document"),
        _("Shows the file or address and waits for your OK."),
        &app->link_confirm_always);
#endif

#ifdef PDFVIEWER_WITH_SESSION

    append_group_heading(page, _("History"));
    GtkWidget *remember = gtk_switch_new();
    gtk_switch_set_active(GTK_SWITCH(remember), app->remember_documents);
    g_signal_connect(remember, "notify::active", G_CALLBACK(on_remember_changed), app);
    append_row(page, _("Remember opened documents"),
        _("Recent files and where you left off in each one, kept only on this computer."),
        remember);
    s_ui.remember_switch = remember;

    GtkWidget *clear_btn = gtk_button_new_with_label(_("Delete..."));
    gtk_widget_add_css_class(clear_btn, "destructive-action");
    gtk_widget_set_sensitive(clear_btn, app->remember_documents);
    g_signal_connect(clear_btn, "clicked", G_CALLBACK(on_clear_doc_history_clicked), NULL);
    append_row(page, _("Delete the document history"), NULL, clear_btn);
    s_ui.history_button = clear_btn;
#endif

    settings_sync_dependencies(app);
    return settings_page_scroller(page);
}

static GtkWidget *build_settings_content(App *app);

static void on_restore_defaults_confirmed(GObject *source, GAsyncResult *res, gpointer user_data) {
    App *app = (App *)user_data;
    int choice = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), res, NULL);
    if (choice != 1 || !s_ui.window) return;

#ifdef PDFVIEWER_WITH_SESSION
    gboolean was_remembering = app->remember_documents;
#endif
    settings_set_defaults(app);
#ifdef PDFVIEWER_WITH_SESSION
    if (!was_remembering) doc_state_load();
#endif
    save_settings_to_disk(app);
    ui_apply_color_scheme(app->theme_mode);
    redraw_all_tabs(app);
    relayout_all_tabs(app);
    canvas_bg_free(app);
    canvas_bg_changed(app);

    char *page = g_strdup(gtk_stack_get_visible_child_name(GTK_STACK(s_ui.stack)));
    gtk_window_set_child(GTK_WINDOW(s_ui.window), build_settings_content(app));
    if (page) gtk_stack_set_visible_child_name(GTK_STACK(s_ui.stack), page);
    g_free(page);
}

static void on_restore_defaults_clicked(GtkButton *button, gpointer user_data) {
    GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", _("Restore the default settings?"));
    gtk_alert_dialog_set_detail(dialog,
#ifdef PDFVIEWER_WITH_SESSION
        _("Every setting goes back to its initial value. The document history is kept.")
#else
        _("Every setting goes back to its initial value.")
#endif
    );
    const char *buttons[] = { _("Cancel"), _("Restore"), NULL };
    gtk_alert_dialog_set_buttons(dialog, buttons);
    gtk_alert_dialog_set_cancel_button(dialog, 0);
    gtk_alert_dialog_set_default_button(dialog, 0);
    gtk_alert_dialog_choose(dialog, GTK_WINDOW(gtk_widget_get_root(GTK_WIDGET(button))), NULL,
                            on_restore_defaults_confirmed, user_data);
    g_object_unref(dialog);
}

static GtkWidget *build_settings_content(App *app) {
#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS
    s_ui.system_handler_row = s_ui.new_window_row = s_ui.confirm_row = NULL;
#endif
#ifdef PDFVIEWER_WITH_SESSION
    s_ui.remember_switch = s_ui.history_button = NULL;
#endif
    s_ui.syncing = FALSE;
    s_ui.restart_row = NULL;
    s_ui.bg_mode_dropdown = s_ui.bg_color_row = s_ui.bg_image_row = s_ui.bg_fit_row = s_ui.bg_parallax_row = s_ui.bg_image_label = NULL;

    GtkWidget *stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(stack), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_widget_set_hexpand(stack, TRUE);
    gtk_widget_set_vexpand(stack, TRUE);
    gtk_stack_add_titled(GTK_STACK(stack), build_general_page(app), "general", _("General"));
    gtk_stack_add_titled(GTK_STACK(stack), build_appearance_page(app), "appearance", _("Appearance"));
    gtk_stack_add_titled(GTK_STACK(stack), build_security_page(app), "security", _("Security"));
    s_ui.stack = stack;

    GtkWidget *sidebar = gtk_stack_sidebar_new();
    gtk_stack_sidebar_set_stack(GTK_STACK_SIDEBAR(sidebar), GTK_STACK(stack));
    gtk_widget_set_vexpand(sidebar, TRUE);

    GtkWidget *restore_btn = gtk_button_new_with_label(_("Restore Defaults"));
    gtk_widget_set_margin_start(restore_btn, 8);
    gtk_widget_set_margin_end(restore_btn, 8);
    gtk_widget_set_margin_top(restore_btn, 8);
    gtk_widget_set_margin_bottom(restore_btn, 8);
    g_signal_connect(restore_btn, "clicked", G_CALLBACK(on_restore_defaults_clicked), app);

    GtkWidget *side = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_size_request(side, 170, -1);
    gtk_box_append(GTK_BOX(side), sidebar);
    gtk_box_append(GTK_BOX(side), restore_btn);

    GtkWidget *body = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_append(GTK_BOX(body), side);
    gtk_box_append(GTK_BOX(body), gtk_separator_new(GTK_ORIENTATION_VERTICAL));
    gtk_box_append(GTK_BOX(body), stack);
    return body;
}

static void on_settings_window_destroy(GtkWidget *, gpointer) {
    memset(&s_ui, 0, sizeof(s_ui));
}

void show_settings_dialog(App *app) {
    if (s_ui.window) {
        gtk_window_present(GTK_WINDOW(s_ui.window));
        return;
    }
    s_ui.app = app;
    GtkWidget *win = gtk_window_new();
    s_ui.window = win;
    gtk_window_set_title(GTK_WINDOW(win), _("Settings"));
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(app->window));
    gtk_window_set_default_size(GTK_WINDOW(win), 660, 520);
    ui_dialog_window_setup(GTK_WINDOW(win), TRUE);
    g_signal_connect(win, "destroy", G_CALLBACK(on_settings_window_destroy), NULL);
    gtk_window_set_child(GTK_WINDOW(win), build_settings_content(app));
    gtk_window_present(GTK_WINDOW(win));
}
