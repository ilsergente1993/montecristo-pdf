#include "theme.h"

#include <gtk/gtk.h>

#include "../core/types.h"
#include "../app/app_state.h"
#include "win32_integration.h"

#include <string.h>

static gboolean theme_get_monitor_geometry(GtkWidget *window, GdkRectangle *out_geom) {
    GdkDisplay *display = gtk_widget_get_display(window);
    GListModel *monitors = gdk_display_get_monitors(display);
    if (!monitors || g_list_model_get_n_items(monitors) == 0) return FALSE;
    GdkMonitor *monitor = (GdkMonitor *)g_list_model_get_item(monitors, 0);
    gdk_monitor_get_geometry(monitor, out_geom);
    g_object_unref(monitor);
    return TRUE;
}

gboolean ui_get_monitor_geometry(GtkWidget *window, GdkRectangle *out_geom) {
    return theme_get_monitor_geometry(window, out_geom);
}

void ui_compute_initial_size(GtkWidget *window, int *out_w, int *out_h) {
    GdkRectangle geom;
    if (ui_get_monitor_geometry(window, &geom)) {
        *out_w = (int)(geom.width * 0.5);
        *out_h = (int)(geom.height * 0.85);
    } else {
        *out_w = 900;
        *out_h = 1000;
    }
}

void ui_load_css(GdkDisplay *display) {
    GString *css = g_string_new(
        "headerbar { min-height: 28px; padding: 0 2px; }\n"

        ".app-header { min-height: 28px; padding: 0 2px;"
        " border-bottom: 1px solid alpha(currentColor, 0.15); }\n"

        "menubutton.header-action > button, box.header-action > button {\n"
        "  min-height: 24px; padding-top: 1px; padding-bottom: 1px;\n"
        "  margin-top: 4px; margin-bottom: 4px;\n"
        "}\n"

        "menubutton.header-file > button { padding-left: 4px; padding-right: 4px; }\n"
        "box.header-toolbar > button { padding-left: 2px; padding-right: 2px; }\n"
        "menubutton.header-hamburger > button { padding-left: 6px; padding-right: 6px; }\n"

        ".update-badge { color: #e01b24; font-weight: 800; font-size: 18px;"
        " margin-top: -2px; margin-right: 1px; }\n"

        "button.header-save {\n"
        "  min-height: 24px; padding: 1px 5px;\n"
        "  margin-top: 4px; margin-bottom: 4px;\n"
        "}\n"
        "actionbar > revealer > box { padding: 0 4px; }\n"
        "actionbar button { padding: 0; min-width: 16px; min-height: 16px; }\n"
        ".status-bar > revealer > box { padding: 4px; }\n"

        ".status-bar, .toolbar-bar { background-color: @theme_bg_color; }\n"

        ".status-bar button { padding: 0 6px; }\n"

        ".status-bar separator { margin: 4px 2px; }\n"

        ".toolbar-bar { min-height: 38px; }\n"
        ".toolbar-bar > revealer > box { min-height: 38px; padding: 3px 6px; }\n"
        ".toolbar-bar button { min-height: 16px; min-width: 16px; padding: 6px; border-radius: 6px; }\n"
        ".toolbar-bar button image { -gtk-icon-size: 16px; }\n"

        ".toolbar-bar separator { margin: 8px 6px; min-height: 18px; }\n"

        ".toolbar-bar popover separator { margin: 4px 0; min-height: 2px; }\n"
        ".toolbar-bar entry { min-height: 28px; }\n"
        ".toolbar-bar colorswatch { border-radius: 4px; }\n"
        ".tabbar { margin: 0; }\n"

        ".tabbar > button {\n"
        "  padding: 1px 0; min-height: 24px; min-width: 26px; border-radius: 4px;\n"
        "  margin-top: 4px; margin-bottom: 4px;\n"
        "}\n"
        "headerbar .tabbar > button { min-width: 32px; margin-top: 6px; margin-bottom: 6px; }\n"
        ".tabbar .tab-chip {\n"
        "  border-radius: 4px; margin-top: 4px; margin-bottom: 4px;\n"
        "  padding: 2px 4px 2px 8px; min-height: 24px;\n"
        "  background-color: transparent;\n"
        "}\n"

        "headerbar .tabbar .tab-chip { margin-top: 6px; margin-bottom: 6px; }\n"
        ".tabbar .tab-chip label {\n"
        "  background: transparent; background-color: transparent;\n"
        "  padding: 0 2px 0 0;\n"
        "}\n"

        ".tab-dirty-dot {\n"
        "  min-width: 8px; min-height: 8px; border-radius: 50%;\n"
        "  background-color: @theme_selected_bg_color;\n"
        "  box-shadow: 0 0 0 2px alpha(@theme_selected_bg_color, 0.25);\n"
        "}\n"
        ".tabbar .tab-chip:hover { background-color: alpha(@theme_fg_color, 0.08); }\n"
        ".tabbar .tab-chip.selected { background-color: alpha(@theme_fg_color, 0.14); }\n"
        ".tabbar .tab-chip.selected:hover { background-color: alpha(@theme_fg_color, 0.20); }\n"

        ".tab-drop-arrow { color: @theme_fg_color; }\n"

        ".tab-drag-icon { background-color: alpha(black, 0.74); border-radius: 10px; min-height: 34px; }\n"
        ".tab-drag-icon label { color: white; }\n"
        ".tab-drag-row { padding: 2px 10px; min-height: 30px; }\n"
        ".tab-drag-icon.tear { border: 1px solid alpha(white, 0.35);\n"
        "  min-width: 240px; min-height: 150px; background-color: alpha(black, 0.82); }\n"
        ".tab-drag-icon.tear .tab-drag-row { background-color: alpha(white, 0.14); }\n"
        ".tab-drag-body { padding: 12px 16px; }\n"
        ".tab-drag-body label { opacity: 0.9; }\n"

        ".tabbar button.close-button, .toolbar-bar button.close-button {\n"
        "  padding: 0; margin: 0; min-width: 18px; min-height: 18px;\n"
        "  border-radius: 9999px; background-color: transparent; border: none; box-shadow: none; }\n"
        ".tabbar button.close-button:hover, .tabbar button.close-button:focus-visible,\n"
        ".toolbar-bar button.close-button:hover, .toolbar-bar button.close-button:focus-visible {\n"
        "  background-color: alpha(@theme_fg_color, 0.14);\n"
        "}\n"
        "popover > contents { padding: 4px 2px; }\n"

        ".menu-page { min-width: 240px; padding: 6px 0; }\n"
        ".menu-popover-item { padding: 3px 4px; min-height: 0; margin: 0 8px; }\n"
        "popover separator { margin: 4px 0; min-height: 2px; background-color: alpha(@theme_fg_color, 0.18); }\n"

        ".icon-mirror-h { transform: scaleX(-1); }\n"
        ".menu-check-indicator { min-width: 14px; min-height: 14px; border-radius: 3px; border: 1px solid @borders; }\n"
        ".menu-check-indicator.checked { background-color: @theme_selected_bg_color; border-color: @theme_selected_bg_color; }\n"

        ".markup-style-bar { padding: 0 4px; margin: 0 8px; }\n"
        ".markup-style-bar button { padding: 0 4px; min-height: 22px; min-width: 0; }\n"
        ".markup-style-bar separator { margin: 4px 2px; }\n"
        ".markup-color-swatch { padding: 0; min-width: 0; min-height: 0; margin: 0; }\n"
        ".markup-color-swatch, .markup-color-swatch:hover { border-radius: 9999px; }\n"
        ".markup-width-item { padding: 2px 4px; min-height: 0; margin: 0 4px; }\n"
        ".markup-width-item.selected { background-color: alpha(@theme_selected_bg_color, 0.30); }\n"
        ".annot-swatch { min-width: 18px; min-height: 18px; padding: 0; border-radius: 9999px; border: 2px solid transparent; }\n"
        ".annot-swatch.selected { border-color: @theme_selected_bg_color; border-width: 3px; }\n"
        ".annot-swatch-popover { min-width: 32px; min-height: 32px; }\n"

        ".gl3d-toolbar { padding: 5px 6px; background-color: @theme_bg_color;"
        " background-image: linear-gradient(alpha(@theme_fg_color, 0.14), alpha(@theme_fg_color, 0.14)); }\n"

        ".gl3d-toolbar button:not(.gl3d-preset), .gl3d-toolbar menubutton > button { padding: 2px 5px; min-width: 24px; min-height: 24px; color: @theme_fg_color; border-radius: 4px; }\n"
        ".gl3d-toolbar button:not(.gl3d-preset):hover, .gl3d-toolbar menubutton > button:hover { background-color: alpha(@theme_fg_color, 0.08); }\n"

        ".gl3d-toolbar .gl3d-presets > button { padding: 1px 8px; min-width: 16px; min-height: 24px; }\n"

        ".gl3d-menu-item.selected, .gl3d-menu-item.selected:hover { background-color: alpha(@theme_selected_bg_color, 0.25); color: @theme_selected_bg_color; }\n"

        ".gl3d-zoom-osd { border-radius: 9999px; padding: 2px 10px; min-height: 0; font-feature-settings: \"tnum\"; transition: opacity 250ms ease-out; }\n"
        ".toolbar-bar button.search-flag-btn { padding: 6px 4px; min-width: 20px; font-size: 0.85em; font-weight: 500; }\n"
        ".mono-data { font-family: \"JetBrains Mono\", \"Cascadia Code\", \"DejaVu Sans Mono\", monospace; }\n"

        ".page-entry { background-color: alpha(currentColor, 0.09); border: 1px solid alpha(currentColor, 0.25); border-radius: 4px; padding: 1px 5px; }\n"
        ".page-entry:hover { background-color: alpha(currentColor, 0.16); }\n"

        ".page-entry text { background-color: transparent; }\n"

        ".toc-search-count { background-color: #ffeb33; color: #000000; border-radius: 6px; padding: 0 6px; font-weight: bold; }\n"
        ".toc-toggle-btn { padding: 0; min-width: 0; min-height: 0; }\n"
        ".error { padding: 2px 6px; border-left: 2px solid @error_color; background: alpha(@error_color, 0.10); }\n"
        ".error-text { color: @error_color; }\n"

        ".sig-trusted { color: @success_color; }\n"
        ".sig-untrusted { color: @warning_color; }\n"
        ".sig-changed { color: @warning_color; }\n"
        ".sig-altered { color: @error_color; }\n"
        ".sig-unverifiable { color: alpha(@theme_fg_color, 0.6); }\n"

        ".wave-bg { color: alpha(@theme_fg_color, 0.16); font-size: 7px; letter-spacing: 0px; }\n"

        ".wave-hero { color: alpha(@theme_fg_color, 0.50); font-size: 6px; letter-spacing: 0px; }\n"

        ".about-wave { background-color: alpha(@theme_fg_color, 0.07); border-radius: 12px; }\n"
        ".about-name { font-size: 26px; font-weight: 700; }\n"

        ".comb-field { font-family: monospace; letter-spacing: 0.35em; }\n"

        ".field-editor, .field-editor text, .field-editor:focus, .field-editor:focus-visible {\n"
        "  background: transparent; border: none; box-shadow: none; outline: none;\n"
        "  padding: 0 1px; min-height: 0; color: black; caret-color: black;\n"
        "}\n"

        ".field-editor selection { background-color: alpha(@theme_selected_bg_color, 0.35); color: black; }\n"

        ".freetext-editor, .freetext-editor:focus, .freetext-editor:focus-visible {\n"
        "  background: transparent; border: none; outline: none;\n"
        "  box-shadow: none; padding: 0;\n"
        "}\n"
        ".freetext-editor textview, .freetext-editor text,\n"
        ".freetext-editor textview:focus-visible, .freetext-editor text:focus-visible {\n"
        "  background-color: white; color: black; caret-color: black; outline: none;\n"
        "}\n"
        ".freetext-editor selection { background-color: alpha(@theme_selected_bg_color, 0.35); }\n"

        ".note-popup {\n"
        "  background-color: @theme_bg_color; color: @theme_fg_color;\n"
        "  border: 1px solid alpha(@theme_fg_color, 0.22); border-radius: 8px;\n"
        "  box-shadow: 0 4px 14px alpha(black, 0.35);\n"
        "}\n"
        ".note-popup-header {\n"
        "  padding: 3px 6px; background-color: alpha(@theme_fg_color, 0.05);\n"
        "  border-top-left-radius: 7px; border-top-right-radius: 7px;\n"
        "}\n"
        ".note-popup-title { font-weight: 600; opacity: 0.9; }\n"
        ".note-popup-btn {\n"
        "  padding: 1px 3px; min-width: 20px; min-height: 20px; border-radius: 4px;\n"
        "  background-color: transparent; border: none; box-shadow: none;\n"
        "}\n"
        ".note-popup-btn:hover { background-color: alpha(@theme_fg_color, 0.14); }\n"
        ".note-popup-body { padding: 4px 6px; background-color: transparent; }\n"
        ".note-popup-body textview, .note-popup-body textview text {\n"
        "  background-color: transparent; color: @theme_fg_color;\n"
        "}\n"
        ".note-popup-footer { padding: 0 4px 2px 4px; background-color: transparent; }\n"
        ".note-popup-grip { min-width: 14px; min-height: 14px; }\n"

        "listview.model-tree > row { padding: 0 4px; min-height: 0; }\n"
        "listview.model-tree checkbutton { padding: 0; min-height: 0; }\n"
        "listview.model-tree button.model-tree-name { padding: 1px 6px; min-height: 22px; }\n"

        "*:focus-visible { outline: none; }\n"
    );

    for (int i = 0; i < ANNOT_PALETTE_N; i++) {
        g_string_append_printf(css, ".annot-swatch-%d { background-color: rgb(%d,%d,%d); }\n", i,
            (int)(ANNOT_PALETTE[i].r * 255), (int)(ANNOT_PALETTE[i].g * 255), (int)(ANNOT_PALETTE[i].b * 255));
    }

    GtkCssProvider *provider = gtk_css_provider_new();
    gtk_css_provider_load_from_string(provider, css->str);
    gtk_style_context_add_provider_for_display(display, GTK_STYLE_PROVIDER(provider),
                                               GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);
    g_string_free(css, TRUE);
}

gboolean ui_use_native_titlebar(void) {
#ifdef G_OS_WIN32
    return g_strcmp0(g_getenv("PDFVIEWER_CSD"), "1") != 0;
#else
    return FALSE;
#endif
}

void ui_window_set_header_bar(GtkWindow *win, GtkWidget *header) {
    if (!ui_use_native_titlebar()) {
        gtk_window_set_titlebar(win, header);
        return;
    }

    g_object_ref_sink(header);
    g_object_unref(header);
}

GtkWidget *ui_window_wrap_header_bar(GtkWindow *win, GtkWidget *header, GtkWidget *content) {
    if (!ui_use_native_titlebar()) {
        gtk_window_set_titlebar(win, header);
        return content;
    }

    gtk_header_bar_set_show_title_buttons(GTK_HEADER_BAR(header), FALSE);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_append(GTK_BOX(box), header);
    gtk_box_append(GTK_BOX(box), content);
    return box;
}

static gboolean on_dialog_key_pressed(GtkEventControllerKey *ctrl, guint keyval, guint keycode,
                                      GdkModifierType state, gpointer user_data) {
    (void)ctrl; (void)keycode; (void)state;
    if (keyval != GDK_KEY_Escape) return GDK_EVENT_PROPAGATE;
    gtk_window_close(GTK_WINDOW(user_data));
    return GDK_EVENT_STOP;
}

void ui_dialog_window_setup(GtkWindow *win, gboolean can_maximize) {
    GtkWidget *header = gtk_header_bar_new();
    gtk_header_bar_set_decoration_layout(GTK_HEADER_BAR(header), can_maximize ? ":maximize,close" : ":close");
    ui_window_set_header_bar(win, header);

    GtkEventController *key_ctrl = gtk_event_controller_key_new();
    g_signal_connect(key_ctrl, "key-pressed", G_CALLBACK(on_dialog_key_pressed), win);
    gtk_widget_add_controller(GTK_WIDGET(win), key_ctrl);
}

void ui_apply_color_scheme(int mode) {
#ifdef G_OS_WIN32
    win32_integration_set_color_scheme(mode);
#else
    GtkSettings *settings = gtk_settings_get_default();
    if (!settings) return;
    static gboolean captured = FALSE;
    static gboolean system_prefer_dark = FALSE;
    static char *system_theme = NULL;
    if (!captured) {
        g_object_get(settings, "gtk-application-prefer-dark-theme", &system_prefer_dark,
                     "gtk-theme-name", &system_theme, NULL);
        captured = TRUE;
    }

    gboolean prefer_dark = mode == THEME_MODE_DARK ? TRUE
                         : mode == THEME_MODE_LIGHT ? FALSE : system_prefer_dark;
    char *theme = g_strdup(system_theme);
    if (mode == THEME_MODE_LIGHT && theme && g_str_has_suffix(theme, "-dark"))
        theme[strlen(theme) - strlen("-dark")] = '\0';

    char *current = NULL;
    g_object_get(settings, "gtk-theme-name", &current, NULL);

    if (theme && g_strcmp0(theme, current) != 0)
        g_object_set(settings, "gtk-theme-name", theme, NULL);
    g_object_set(settings, "gtk-application-prefer-dark-theme", prefer_dark, NULL);
    g_free(current);
    g_free(theme);
#endif
}
