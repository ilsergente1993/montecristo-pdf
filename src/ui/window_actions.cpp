#include <gtk/gtk.h>
#include <glib/gi18n.h>

#include "monte_cristo.h"
#include "project_info.h"
#include "../core/types.h"
#include "../core/tab_full.h"
#include "../app/app_state.h"
#include "../app/document_open.h"
#include "../app/tab_lifecycle.h"
#include "../app/open_failure_policy.h"
#include "../core/job.h"
#include "../core/result.h"
#include "../core/document_format.h"
#include "../core/app_log.h"
#include "../core/constants.h"
#include "../core/platform.h"
#include "../dialogs/settings_dialog.h"
#include "../dialogs/performance_dialog.h"
#include "../tools/search_engine.h"
#include "../tools/annot_bar.h"
#include "../tools/protect_bar.h"
#ifdef PDFVIEWER_WITH_ORGANIZE
#include "../model/organize.h"
#include "../app/organize_jobs.h"
#endif
#ifdef PDFVIEWER_WITH_SESSION
#include "../app/doc_state.h"
#endif
#include "../tools/source_window.h"
#include "../model/tab_annotations.h"
#include "../model/tab_watermark.h"
#include "../ui/gtk_helpers.h"
#include "../ui/icon_assets.h"
#include "../ui/menu_widgets.h"
#include "../ui/theme.h"
#include "../ui/window_shell.h"
#include "../ui/toolbar_bars.h"
#include "../model/tab_layout.h"
#include "../model/save_target_policy.h"

void move_tab_to_new_window(App *app, Tab *tab);

void on_open_response(GObject *source, GAsyncResult *res, gpointer user_data) {
    document_open_on_open_response(source, res, user_data);
}

void on_open_clicked(GtkButton *button, gpointer user_data) {
    document_open_on_open_clicked(button, user_data);
}

static void popdown_ancestor_popover(GtkWidget *widget) {
    GtkWidget *popover = gtk_widget_get_ancestor(widget, GTK_TYPE_POPOVER);
    if (popover) gtk_popover_popdown(GTK_POPOVER(popover));
}

static gboolean spawn_new_instance(App *app, const char *path, const char *dest_uri, gboolean detached = FALSE) {
    char *exe_path = platform_exe_path();
    if (!exe_path) {
        app->showError(_("Could not determine the executable path to open a new window"));
        return FALSE;
    }

    char *abs_path = (path && !g_path_is_absolute(path)) ? g_canonicalize_filename(path, NULL) : NULL;
    if (abs_path) path = abs_path;
    char *dest_arg = (path && dest_uri && *dest_uri) ? g_strdup_printf("--goto-dest=%s", dest_uri) : NULL;
    char *argv[6];
    int i = 0;
    argv[i++] = exe_path;
    argv[i++] = (char *)"--new-instance";
    if (detached) argv[i++] = (char *)"--detached-tab";
    if (dest_arg) argv[i++] = dest_arg;
    if (path) argv[i++] = (char *)path;
    argv[i] = NULL;

    GError *error = NULL;

    gboolean spawned = g_spawn_async(NULL, argv, NULL, G_SPAWN_DEFAULT, NULL, NULL, NULL, &error);
    free(exe_path);
    g_free(dest_arg);
    g_free(abs_path);
    if (!spawned) {
        char msg[512];
        snprintf(msg, sizeof(msg), _("Could not open a new window: %s"), error->message);
        app->showError(msg);
        g_error_free(error);
        return FALSE;
    }
    return TRUE;
}

extern "C" {

gboolean app_open_in_new_window(App *app, const char *path, const char *dest_uri) {
    return spawn_new_instance(app, path, dest_uri);
}

void on_file_menu_open_clicked(GtkButton *button, gpointer user_data) {
    popdown_ancestor_popover(GTK_WIDGET(button));
    on_open_clicked(NULL, user_data);
}

void on_file_menu_new_window_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    popdown_ancestor_popover(GTK_WIDGET(button));
    LOG_UI("user interaction: File > New Window");
    spawn_new_instance(app, NULL, NULL);
}

void on_file_menu_close_tab_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    popdown_ancestor_popover(GTK_WIDGET(button));
    Tab *tab = app->activeTab();
    LOG_UI("user interaction: File > Close Tab");
    if (tab) close_tab(app, tab);
}

void on_file_menu_quit_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    popdown_ancestor_popover(GTK_WIDGET(button));
    LOG_UI("user interaction: File > Quit");
    if (window_confirm_close(app, TRUE)) return;
    g_application_quit(g_application_get_default());
}

void on_settings_menu_dialog_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    popdown_ancestor_popover(GTK_WIDGET(button));
    LOG_UI("user interaction: settings menu > Settings");
    show_settings_dialog(app);
}

void on_performance_menu_dialog_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    popdown_ancestor_popover(GTK_WIDGET(button));
    LOG_UI("user interaction: hamburger menu > Performance");
    show_performance_dialog(app);
}
}

[[maybe_unused]] static GtkWidget *menu_item_button(const char *label, const char *shortcut = NULL) {
    GtkWidget *btn = gtk_button_new();
    gtk_button_set_has_frame(GTK_BUTTON(btn), FALSE);
    gtk_widget_set_halign(btn, GTK_ALIGN_FILL);
    gtk_widget_add_css_class(btn, "menu-popover-item");

    GtkWidget *lbl = gtk_label_new(NULL);
    if (shortcut && shortcut[0]) {
        char *escaped_label = g_markup_escape_text(label, -1);
        char *escaped_sc = g_markup_escape_text(shortcut, -1);
        char *markup = g_strdup_printf("%s <span alpha=\"55%%\" size=\"smaller\">(%s)</span>", escaped_label, escaped_sc);
        gtk_label_set_markup(GTK_LABEL(lbl), markup);
        g_free(markup);
        g_free(escaped_sc);
        g_free(escaped_label);
    } else {
        gtk_label_set_text(GTK_LABEL(lbl), label);
    }
    gtk_widget_set_halign(lbl, GTK_ALIGN_START);
    gtk_button_set_child(GTK_BUTTON(btn), lbl);
    return btn;
}

extern "C" {
GtkWidget *menu_check_item_new(const char *action_id, const char *label) {
    return ui_menu_check_item_new(action_id, label);
}

void menu_check_item_set_checked(GtkWidget *item, gboolean checked) {
    GtkWidget *check_icon = GTK_WIDGET(g_object_get_data(G_OBJECT(item), "check-icon"));
    GtkWidget *indicator = GTK_WIDGET(g_object_get_data(G_OBJECT(item), "check-indicator"));
    gtk_widget_set_opacity(check_icon, checked ? 1.0 : 0.0);
    if (checked) gtk_widget_add_css_class(indicator, "checked");
    else gtk_widget_remove_css_class(indicator, "checked");
}

GtkWidget *menu_nav_item_new(const char *action_id, const char *label) {
    return ui_menu_nav_item_new(action_id, label);
}

void menu_button_set_flat(GtkWidget *menu_button) {
    ui_menu_button_set_flat(menu_button);
}
}

static void close_other_tabs(App *app, Tab *keep) {
    GPtrArray *victims = g_ptr_array_new();
    for (guint i = 0; i < app->tabs->len; i++) {
        Tab *t = (Tab *)g_ptr_array_index(app->tabs, i);
        if (t != keep) g_ptr_array_add(victims, t);
    }
    for (guint i = 0; i < victims->len; i++) {
        close_tab(app, (Tab *)g_ptr_array_index(victims, i));
    }
    g_ptr_array_free(victims, TRUE);
}

static void tab_context_popdown(Tab *tab) {
    if (tab->ui.context_popover) gtk_popover_popdown(GTK_POPOVER(tab->ui.context_popover));
}

static void tab_menu_do_close(Tab *tab) {
    tab_context_popdown(tab);
    LOG_UI("user interaction: tab context menu > Close, doc=%d", tab->doc_id);
    close_tab(tab->app, tab);
}

static void tab_menu_do_close_others(Tab *tab) {
    tab_context_popdown(tab);
    LOG_UI("user interaction: tab context menu > Close other tabs, doc=%d", tab->doc_id);
    close_other_tabs(tab->app, tab);
}

static void tab_menu_do_close_all(Tab *tab) {
    tab_context_popdown(tab);
    LOG_UI("user interaction: tab context menu > Close all tabs, doc=%d", tab->doc_id);
    close_other_tabs(tab->app, NULL);
}

static void tab_menu_do_move_new_window(Tab *tab) {
    tab_context_popdown(tab);
    LOG_UI("user interaction: tab context menu > Move to new window, doc=%d", tab->doc_id);
    move_tab_to_new_window(tab->app, tab);
}

extern "C" void on_file_menu_close_all_tabs_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    popdown_ancestor_popover(GTK_WIDGET(button));
    LOG_UI("user interaction: File > Close All Tabs");
    close_other_tabs(app, NULL);
}

static void on_tab_menu_close_clicked(GtkButton *b, gpointer user_data) { (void)b; tab_menu_do_close((Tab *)user_data); }
static void on_tab_menu_close_others_clicked(GtkButton *b, gpointer user_data) { (void)b; tab_menu_do_close_others((Tab *)user_data); }
static void on_tab_menu_close_all_clicked(GtkButton *b, gpointer user_data) { (void)b; tab_menu_do_close_all((Tab *)user_data); }
static void on_tab_menu_move_new_window_clicked(GtkButton *b, gpointer user_data) { (void)b; tab_menu_do_move_new_window((Tab *)user_data); }

void on_tab_right_click(GtkGestureClick *gesture, int n_press, double x, double y, gpointer user_data) {
    (void)gesture; (void)n_press;
    Tab *tab = (Tab *)user_data;

    if (!tab->ui.context_popover) {
        GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
        GtkWidget *close_item = icon_asset_menu_item_with_shortcut("menu-close-tab", _("Close"), "Q");
        GtkWidget *close_others_item = icon_asset_menu_item_with_shortcut("menu-close-other-tabs", _("Close Other Tabs"), "A");
        GtkWidget *close_all_item = icon_asset_menu_item_with_shortcut("menu-close-all-tabs", _("Close All Tabs"), "T");
        GtkWidget *move_new_window_item = icon_asset_menu_item_with_shortcut("menu-move-window", _("Move to New Window"), "N");
        g_signal_connect(close_item, "clicked", G_CALLBACK(on_tab_menu_close_clicked), tab);
        g_signal_connect(close_others_item, "clicked", G_CALLBACK(on_tab_menu_close_others_clicked), tab);
        g_signal_connect(close_all_item, "clicked", G_CALLBACK(on_tab_menu_close_all_clicked), tab);
        g_signal_connect(move_new_window_item, "clicked", G_CALLBACK(on_tab_menu_move_new_window_clicked), tab);
        gtk_box_append(GTK_BOX(box), close_item);
        gtk_box_append(GTK_BOX(box), close_others_item);
        gtk_box_append(GTK_BOX(box), close_all_item);

        gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
        gtk_box_append(GTK_BOX(box), move_new_window_item);

        gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
        GtkWidget *resource_label = gtk_label_new(NULL);
        gtk_label_set_xalign(GTK_LABEL(resource_label), 0.0f);
        gtk_widget_set_margin_start(resource_label, 8);
        gtk_widget_set_margin_end(resource_label, 8);
        gtk_widget_set_margin_top(resource_label, 4);
        gtk_widget_set_margin_bottom(resource_label, 4);
        gtk_widget_add_css_class(resource_label, "dim-label");
        gtk_box_append(GTK_BOX(box), resource_label);
        tab->ui.context_resource_label = resource_label;

        tab->ui.context_popover = gtk_popover_new();
        gtk_widget_set_parent(tab->ui.context_popover, tab->ui.widget);
        gtk_popover_set_child(GTK_POPOVER(tab->ui.context_popover), box);

        gtk_popover_set_position(GTK_POPOVER(tab->ui.context_popover), GTK_POS_BOTTOM);
    }
    double mb = tab->estimateMemoryBytes() / (1024.0 * 1024.0);
    int rendered = 0;
    for (int p = 0; p < tab->page_count; p++)
        if (tab->pages[p].surface) rendered++;
    char *resource_text = g_strdup_printf(_("%.0f MB memory · %d/%d pages rendered"),
                                          mb, rendered, tab->page_count);
    char *resource_markup = g_markup_printf_escaped("<i>%s</i>", resource_text);
    gtk_label_set_markup(GTK_LABEL(tab->ui.context_resource_label), resource_markup);
    g_free(resource_markup);
    g_free(resource_text);

    (void)x; (void)y;
    int tab_w = gtk_widget_get_width(tab->ui.widget);
    int tab_h = gtk_widget_get_height(tab->ui.widget);
    GdkRectangle bottom_edge = { 0, tab_h, tab_w, 1 };
    gtk_popover_set_pointing_to(GTK_POPOVER(tab->ui.context_popover), &bottom_edge);
    gtk_popover_popup(GTK_POPOVER(tab->ui.context_popover));
    LOG_UI("user interaction: open tab context menu, doc=%d", tab->doc_id);
}

#ifdef PDFVIEWER_WITH_SESSION

static void on_recent_file_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    const char *path = (const char *)g_object_get_data(G_OBJECT(button), "recent-path");
    popdown_ancestor_popover(GTK_WIDGET(button));
    LOG_UI("user interaction: File > Recent > %s", path);

    Tab *existing = app->findTabForPath(path);
    if (existing) {
        int idx = app->tabIndex(existing);
        if (idx >= 0 && app->notebook && GTK_IS_NOTEBOOK(app->notebook))
            gtk_notebook_set_current_page(GTK_NOTEBOOK(app->notebook), idx);
    } else {
        pdfviewer_open_in_new_tab(app, path);
    }
}

static void on_recent_back_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    gtk_stack_set_visible_child_name(GTK_STACK(user_data), "main");
}

static void rebuild_recent_page(App *app, GtkStack *stack) {
    GtkWidget *old_page = gtk_stack_get_child_by_name(stack, "recent");
    if (old_page) gtk_stack_remove(stack, old_page);

    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);

    gtk_widget_add_css_class(page, "menu-page");

    GtkWidget *header = gtk_button_new();
    gtk_button_set_has_frame(GTK_BUTTON(header), FALSE);
    gtk_widget_set_halign(header, GTK_ALIGN_FILL);
    gtk_widget_add_css_class(header, "menu-popover-item");
    GtkWidget *header_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *back_icon = icon_asset_image("nav-next-page");
    gtk_widget_add_css_class(back_icon, "icon-mirror-h");
    gtk_box_append(GTK_BOX(header_row), back_icon);
    GtkWidget *title = gtk_label_new(_("Recent"));
    gtk_widget_add_css_class(title, "heading");
    gtk_widget_set_halign(title, GTK_ALIGN_START);
    gtk_widget_set_hexpand(title, TRUE);
    gtk_box_append(GTK_BOX(header_row), title);
    gtk_button_set_child(GTK_BUTTON(header), header_row);
    gtk_widget_set_tooltip_text(header, _("Back"));
    g_signal_connect(header, "clicked", G_CALLBACK(on_recent_back_clicked), stack);
    gtk_box_append(GTK_BOX(page), header);
    gtk_box_append(GTK_BOX(page), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));

    char **recent = doc_state_recent_paths();
    if (recent[0] == NULL) {
        GtkWidget *empty_item = menu_item_button(_("No Recent Files"));
        gtk_widget_set_sensitive(empty_item, FALSE);
        gtk_box_append(GTK_BOX(page), empty_item);
    } else {
        for (int i = 0; recent[i]; i++) {
            const char *path = recent[i];
            char *base = g_path_get_basename(path);
            GtkWidget *item = menu_item_button(base);
            g_free(base);
            gtk_widget_set_tooltip_text(item, path);
            g_object_set_data_full(G_OBJECT(item), "recent-path", g_strdup(path), g_free);
            g_signal_connect(item, "clicked", G_CALLBACK(on_recent_file_clicked), app);
            gtk_box_append(GTK_BOX(page), item);
        }
    }
    g_strfreev(recent);

    gtk_stack_add_named(stack, page, "recent");
}

extern "C" {
void on_recent_menu_item_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    GtkStack *stack = GTK_STACK(g_object_get_data(G_OBJECT(button), "file-stack"));
    rebuild_recent_page(app, stack);
    gtk_stack_set_visible_child_name(stack, "recent");
}
}
#endif

extern "C" {

void on_file_popover_closed(GtkPopover *popover, gpointer user_data) {
    (void)popover;
    gtk_stack_set_visible_child_name(GTK_STACK(user_data), "main");
}

gboolean on_file_popover_key_pressed(GtkEventControllerKey *ctrl, guint keyval, guint keycode,
                                    GdkModifierType state, gpointer user_data) {
    (void)ctrl; (void)keycode; (void)state;
    if (keyval != GDK_KEY_Escape) return GDK_EVENT_PROPAGATE;
    GtkStack *stack = GTK_STACK(user_data);
    if (g_strcmp0(gtk_stack_get_visible_child_name(stack), "main") == 0) return GDK_EVENT_PROPAGATE;
    gtk_stack_set_visible_child_name(stack, "main");
    return GDK_EVENT_STOP;
}
}

struct ShortcutRow { const char *keys; const char *desc; };

#include "../core/version.h"
#ifdef PDFVIEWER_WITH_NETWORK
#include "../net/update_check.h"
#endif

static void about_add_row(GtkGrid *grid, int row, const char *key, const char *value, gboolean mono) {
    GtkWidget *k = gtk_label_new(key);
    gtk_label_set_xalign(GTK_LABEL(k), 0.0f);
    gtk_widget_set_valign(k, GTK_ALIGN_START);
    gtk_widget_add_css_class(k, "dim-label");

    GtkWidget *v = gtk_label_new(value);
    gtk_label_set_xalign(GTK_LABEL(v), 0.0f);
    gtk_label_set_wrap(GTK_LABEL(v), TRUE);
    gtk_label_set_wrap_mode(GTK_LABEL(v), PANGO_WRAP_WORD_CHAR);
    gtk_label_set_selectable(GTK_LABEL(v), TRUE);

    gtk_label_set_width_chars(GTK_LABEL(v), 36);
    gtk_label_set_max_width_chars(GTK_LABEL(v), 36);
    gtk_widget_set_hexpand(v, TRUE);
    if (mono) gtk_widget_add_css_class(v, "mono-data");

    gtk_grid_attach(grid, k, 0, row, 1, 1);
    gtk_grid_attach(grid, v, 1, row, 1, 1);
}

static char *about_modules_string(void) {
    const char *mods[5];
    int n = 0;
#ifdef PDFVIEWER_WITH_3D
    mods[n++] = _("3D (PRC/U3D)");
#endif
#ifdef PDFVIEWER_WITH_FORMS
    mods[n++] = _("AcroForm fields");
#endif
#ifdef PDFVIEWER_WITH_JS
    mods[n++] = _("JavaScript");
#endif
#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS
    mods[n++] = _("External links");
#endif
#ifdef PDFVIEWER_WITH_ANNOTATIONS
    mods[n++] = _("Annotation tools");
#endif
    if (n == 0) return g_strdup(_("none - reduced variant"));
    GString *out = g_string_new(mods[0]);
    for (int i = 1; i < n; i++) g_string_append_printf(out, ", %s", mods[i]);
    return g_string_free(out, FALSE);
}

#ifdef PDFVIEWER_WITH_NETWORK

struct AboutUpdateCtx {
    GWeakRef status;
    GWeakRef button;
};

static void about_update_done(UpdateCheckResult result, gpointer data) {
    AboutUpdateCtx *ctx = (AboutUpdateCtx *)data;
    GtkWidget *status = (GtkWidget *)g_weak_ref_get(&ctx->status);
    GtkWidget *button = (GtkWidget *)g_weak_ref_get(&ctx->button);
    if (status) {
        const char *text = result == UPDATE_CHECK_UP_TO_DATE ? _("Latest version")
                         : result == UPDATE_CHECK_NEWER      ? _("New version available")
                                                             : _("Could not check");
        gtk_label_set_text(GTK_LABEL(status), text);
        g_object_unref(status);
    }
    if (button) {
        gtk_widget_set_sensitive(button, TRUE);
        g_object_unref(button);
    }
    g_weak_ref_clear(&ctx->status);
    g_weak_ref_clear(&ctx->button);
    delete ctx;
}

static void on_about_check_updates_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    LOG_UI("user interaction: About > Check for updates");
    GtkWidget *status = (GtkWidget *)g_object_get_data(G_OBJECT(button), "status");
    gtk_label_set_text(GTK_LABEL(status), _("Checking..."));
    gtk_widget_set_sensitive(GTK_WIDGET(button), FALSE);
    AboutUpdateCtx *ctx = new AboutUpdateCtx;
    g_weak_ref_init(&ctx->status, status);
    g_weak_ref_init(&ctx->button, button);
    update_check_manual(app, about_update_done, ctx);
}
#endif

extern "C" {

void on_show_about_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    popdown_ancestor_popover(GTK_WIDGET(button));
    LOG_UI("user interaction: hamburger > About");

    GtkWidget *win = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(win), _("About Montecristo"));
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(app->window));
    gtk_window_set_modal(GTK_WINDOW(win), TRUE);
    gtk_window_set_resizable(GTK_WINDOW(win), FALSE);

    ui_dialog_window_setup(GTK_WINDOW(win), FALSE);

    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_margin_start(content, 24);
    gtk_widget_set_margin_end(content, 24);
    gtk_widget_set_margin_top(content, 20);
    gtk_widget_set_margin_bottom(content, 24);

    GtkWidget *title_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
    gtk_widget_set_margin_bottom(title_row, 18);
    GtkWidget *logo = icon_asset_logo(56);
    gtk_widget_set_valign(logo, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(title_row), logo);
    GtkWidget *title_text = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_valign(title_text, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(title_row), title_text);
    gtk_box_append(GTK_BOX(content), title_row);

    GtkWidget *name = gtk_label_new("Montecristo");
    gtk_widget_add_css_class(name, "about-name");
    gtk_label_set_xalign(GTK_LABEL(name), 0.0f);
    gtk_box_append(GTK_BOX(title_text), name);

    GtkWidget *version = gtk_label_new(app_get_build_string());
    gtk_widget_add_css_class(version, "dim-label");
    gtk_label_set_xalign(GTK_LABEL(version), 0.0f);
    gtk_label_set_selectable(GTK_LABEL(version), TRUE);
    gtk_box_append(GTK_BOX(title_text), version);

    GtkWidget *wave_frame = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(wave_frame, "about-wave");
    gtk_widget_set_overflow(wave_frame, GTK_OVERFLOW_HIDDEN);
    gtk_widget_set_size_request(wave_frame, -1, 190);
    gtk_box_append(GTK_BOX(wave_frame), monte_cristo::create(-1, 190, 1.25, 0.80, app->mountain_animated));
    gtk_box_append(GTK_BOX(content), wave_frame);

    GtkWidget *desc = gtk_label_new(
#ifdef PDFVIEWER_WITH_3D
        _("Native document viewer (PDF, EPUB, XPS, CBZ, FB2, 3D PRC/U3D).")
#else

        _("Native document viewer (PDF, EPUB, XPS, CBZ, FB2).")
#endif
    );
    gtk_label_set_xalign(GTK_LABEL(desc), 0.0f);
    gtk_label_set_wrap(GTK_LABEL(desc), TRUE);

    gtk_label_set_width_chars(GTK_LABEL(desc), 46);
    gtk_label_set_max_width_chars(GTK_LABEL(desc), 46);
    gtk_widget_set_margin_top(desc, 18);
    gtk_widget_set_margin_bottom(desc, 18);
    gtk_box_append(GTK_BOX(content), desc);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 20);

    char *modules = about_modules_string();
    char *toolkit = g_strdup_printf("GTK %u.%u.%u", gtk_get_major_version(),
                                    gtk_get_minor_version(), gtk_get_micro_version());
    about_add_row(GTK_GRID(grid), 0, _("Modules"), modules, FALSE);
    about_add_row(GTK_GRID(grid), 1, _("Toolkit"), toolkit, FALSE);

    about_add_row(GTK_GRID(grid), 2, _("Build fingerprint"), app_get_features_string(), TRUE);

    about_add_row(GTK_GRID(grid), 3, _("License"),
                  _("GNU AGPL v3 or later. No warranty. Third-party components "
                    "and their licenses: see THIRD_PARTY_NOTICES.md."), FALSE);

    about_add_row(GTK_GRID(grid), 4, _("Copyright"), PDFVIEWER_COPYRIGHT, FALSE);

    about_add_row(GTK_GRID(grid), 5, _("Contact"), PDFVIEWER_CONTACT_EMAIL, FALSE);

#ifdef PDFVIEWER_WITH_NETWORK
    {
        GtkWidget *key = gtk_label_new(_("Version"));
        gtk_label_set_xalign(GTK_LABEL(key), 0.0f);
        gtk_widget_add_css_class(key, "dim-label");
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
        GtkWidget *ver = gtk_label_new(app_get_build_string());
        gtk_label_set_selectable(GTK_LABEL(ver), TRUE);
        GtkWidget *status = gtk_label_new(
            app->update_check_enabled && app->update_available ? _("New version available") : "");
        gtk_widget_add_css_class(status, "dim-label");
        gtk_label_set_xalign(GTK_LABEL(status), 0.0f);
        gtk_widget_set_hexpand(status, TRUE);
        GtkWidget *check = gtk_button_new_with_label(_("Check for updates"));
        g_object_set_data(G_OBJECT(check), "status", status);
        g_signal_connect(check, "clicked", G_CALLBACK(on_about_check_updates_clicked), app);
        gtk_box_append(GTK_BOX(row), ver);
        gtk_box_append(GTK_BOX(row), status);
        gtk_box_append(GTK_BOX(row), check);
        gtk_grid_attach(GTK_GRID(grid), key, 0, 6, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), row, 1, 6, 1, 1);
    }
#else
    about_add_row(GTK_GRID(grid), 6, _("Version"), app_get_build_string(), FALSE);
#endif
    g_free(modules);
    g_free(toolkit);
    gtk_box_append(GTK_BOX(content), grid);

    gtk_window_set_child(GTK_WINDOW(win), content);
    gtk_window_present(GTK_WINDOW(win));
}

void on_show_shortcuts_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    popdown_ancestor_popover(GTK_WIDGET(button));
    LOG_UI("user interaction: hamburger > Shortcuts");

    const ShortcutRow kShortcutRows[] = {
        { "Ctrl+Z",           _("Undo the last action") },
        { "Ctrl+Shift+Z / Ctrl+Y", _("Redo the last undone action") },
        { "Ctrl+O",           _("Open a document in a new tab") },
        { "Ctrl+S",           _("Save changes") },
        { "Ctrl+W",           _("Close the current tab") },
        { "Q",                _("Close the current tab") },
        { "A",                _("Close other tabs") },
        { "T",                _("Close all tabs") },
        { "N",                _("Move the tab to a new window") },
        { "Ctrl+Tab",         _("Next tab") },
        { "Ctrl+Shift+Tab",   _("Previous tab") },
        { "Ctrl+F",           _("Search the document") },
        { "Ctrl+G",           _("Next search result") },
        { "Ctrl+Shift+G",     _("Previous search result") },
        { "Ctrl+C",           _("Copy the selected text") },
        { "Ctrl+H",           _("Highlight the selected text") },
        { "Ctrl+U",           _("Underline the selected text") },
        { "Ctrl+Shift+X / Ctrl+K", _("Strike through the selected text") },
        { "Ctrl+Shift+U",     _("Squiggly underline the selected text") },
#ifdef PDFVIEWER_WITH_ANNOTATIONS
        { "Ctrl+Shift+A",     _("Show/hide the annotation bar") },
        { "Ctrl+C",           _("Copy the selected annotation") },
        { "Ctrl+V",           _("Paste the copied annotation") },
        { "Ctrl+D",           _("Duplicate the selected annotation") },
        { "Ctrl+R",           _("Rotate the selected annotation 90° clockwise (lines, shapes, drawings, images, free text)") },
        { _("Del"),             _("Delete the selected annotation") },
        { "Shift+click",      _("Select Tool: add an annotation to the selection, or remove it; copy, paste, duplicate, rotate, delete and colour then apply to all of them") },
        { "Shift+drag",       _("Select Tool: drag a rectangle on an empty spot to add every annotation it touches") },
        { "Esc",              _("Select Tool: clear the annotation selection") },
#endif
        { "Ctrl+Shift+N",     _("Turn Undercover on/off") },
        { _("Space"),           _("Undercover: switch between circle and band") },
        { _("PgUp / PgDn"),      _("Previous / next page") },
        { "↑ / ↓",            _("Previous / next page; when zoomed in, scroll up / down within the page") },
        { "← / →",            _("Previous / next page; when the page is wider than the window, scroll left / right") },
        { "+ / -",            _("Zoom in / out") },
        { _("Ctrl+wheel"),     _("Zoom in / out") },
        { _("Wheel pressed"),  _("Drag to scroll (pan)") },
        { "Tab / Shift+Tab",  _("Next / previous form field") },
        { _("Enter / Space"),   _("Activate the selected form field") },
        { "Esc",              _("Exit fullscreen") },
    };

    GtkWidget *win = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(win), _("Keyboard Shortcuts"));
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(app->window));
    gtk_window_set_modal(GTK_WINDOW(win), TRUE);
    gtk_window_set_default_size(GTK_WINDOW(win), 520, 440);

    ui_dialog_window_setup(GTK_WINDOW(win), FALSE);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 24);
    gtk_widget_set_margin_start(grid, 16);
    gtk_widget_set_margin_end(grid, 16);
    gtk_widget_set_margin_top(grid, 16);
    gtk_widget_set_margin_bottom(grid, 16);

    for (guint i = 0; i < G_N_ELEMENTS(kShortcutRows); i++) {
        GtkWidget *keys = gtk_label_new(kShortcutRows[i].keys);
        gtk_label_set_xalign(GTK_LABEL(keys), 0.0f);
        gtk_widget_set_valign(keys, GTK_ALIGN_START);
        gtk_widget_add_css_class(keys, "mono-data");
        GtkWidget *desc = gtk_label_new(kShortcutRows[i].desc);
        gtk_label_set_xalign(GTK_LABEL(desc), 0.0f);
        gtk_label_set_wrap(GTK_LABEL(desc), TRUE);
        gtk_widget_set_hexpand(desc, TRUE);
        gtk_grid_attach(GTK_GRID(grid), keys, 0, (int)i, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), desc, 1, (int)i, 1, 1);
    }

    GtkWidget *scroller = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroller),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_propagate_natural_width(GTK_SCROLLED_WINDOW(scroller), TRUE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroller), grid);
    gtk_widget_set_vexpand(scroller, TRUE);

    gtk_window_set_child(GTK_WINDOW(win), scroller);
    gtk_window_present(GTK_WINDOW(win));
}

void on_toggle_fullscreen_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    popdown_ancestor_popover(GTK_WIDGET(button));
    GtkWindow *win = GTK_WINDOW(app->window);
    if (gtk_window_is_fullscreen(win)) {
        LOG_UI("user interaction: hamburger > Fullscreen (exit)");
        gtk_window_unfullscreen(win);
    } else {
        LOG_UI("user interaction: hamburger > Fullscreen (enter)");
        gtk_window_fullscreen(win);
    }
}
}

static App *s_print_app;

extern "C" void print_take_result(Result *r) {
    LOG_UI("deliver result RENDERED (print): doc=%d page=%d error=%s",
           r->doc_id, r->page_no, r->error ? r->error : "(none)");
    App *app = s_print_app;
    if (!app) return;
    g_free(app->print_wait_error);
    app->print_wait_error = r->error; r->error = NULL;
    g_free(app->print_wait_pixels);
    app->print_wait_pixels = r->pixels; r->pixels = NULL;
    app->print_wait_width = r->width;
    app->print_wait_height = r->height;
    app->print_wait_stride = r->stride;
    app->print_wait_ready = TRUE;
}

static gboolean print_window_alive(App *app) {
    return app->window && gtk_window_get_application(GTK_WINDOW(app->window)) != NULL;
}

static cairo_surface_t *render_page_for_print(App *app, int doc_id, int page_no, float zoom, int rotation) {
    app->print_wait_ready = FALSE;
    g_clear_pointer(&app->print_wait_error, g_free);
    g_clear_pointer(&app->print_wait_pixels, g_free);

    Job *job = g_new0(Job, 1);
    job->type = JOB_RENDER;
    job->doc_id = doc_id;
    job->page_no = page_no;
    job->zoom = zoom;
    job->rotation = rotation;
    job->generation = PRINT_GENERATION;
    app->pushJob(job);

    while (!app->print_wait_ready) {
        g_main_context_iteration(NULL, TRUE);
    }

    if (app->print_wait_error) {
        char msg[512];
        snprintf(msg, sizeof(msg), _("Could not print page %d: %s"), page_no + 1, app->print_wait_error);
        if (print_window_alive(app)) app->showError(msg);
        g_free(app->print_wait_error);
        app->print_wait_error = NULL;
        return NULL;
    }

    cairo_surface_t *surface = cairo_image_surface_create_for_data(
        app->print_wait_pixels, CAIRO_FORMAT_ARGB32,
        app->print_wait_width, app->print_wait_height, app->print_wait_stride);
    static const cairo_user_data_key_t key = {};
    cairo_surface_set_user_data(surface, &key, app->print_wait_pixels, g_free);
    app->print_wait_pixels = NULL;
    return surface;
}

typedef struct {
    App *app;
    int doc_id;
} PrintCtx;

#define PRINT_DPI 150.0

static void on_print_draw_page(GtkPrintOperation *op, GtkPrintContext *context, int page_nr, gpointer user_data) {
    PrintCtx *pc = (PrintCtx *)user_data;
    Tab *tab = print_window_alive(pc->app) ? pc->app->tabByDocId(pc->doc_id) : NULL;
    if (!tab || !tab->doc_loaded) {
        LOG_UI("print cancelled: doc=%d closed while printing", pc->doc_id);
        gtk_print_operation_cancel(op);
        return;
    }
    if (page_nr < 0 || page_nr >= tab->page_count) return;

    double w_pt, h_pt;
    rotated_page_size(tab->rotation, tab->pages[page_nr].w_pt, tab->pages[page_nr].h_pt, &w_pt, &h_pt);
    if (w_pt <= 0 || h_pt <= 0) return;

    cairo_surface_t *surface = render_page_for_print(pc->app, pc->doc_id, page_nr, (float)(PRINT_DPI / 72.0), tab->rotation);
    if (!surface) return;

    cairo_t *cr = gtk_print_context_get_cairo_context(context);
    int px_w = cairo_image_surface_get_width(surface);
    int px_h = cairo_image_surface_get_height(surface);
    cairo_save(cr);

    cairo_scale(cr, w_pt / px_w, h_pt / px_h);
    cairo_set_source_surface(cr, surface, 0, 0);
    cairo_paint(cr);
    cairo_restore(cr);
    cairo_surface_destroy(surface);
}

static gboolean tab_save_is_noop(Tab *tab) {
    return tab->annots.strokes->len == 0 && tab->annots.text_markups->len == 0
           && tab->annots.text_annots->len == 0 && tab->forms.edits->len == 0
           && !tab->watermark && tab->annots.deleted_pdf_annots->len == 0
#ifdef PDFVIEWER_WITH_ORGANIZE
           && !organize_has_changes(tab)
#endif
        ;
}

static void print_now(App *app, Tab *tab) {
    if (s_print_app) {
        LOG_UI("user interaction: Print ignored, already printing, doc=%d", tab->doc_id);
        return;
    }
    LOG_UI("user interaction: Print, doc=%d", tab->doc_id);

    PrintCtx pc = { app, tab->doc_id };
    GtkPrintOperation *op = gtk_print_operation_new();
    gtk_print_operation_set_n_pages(op, tab->page_count);
    char *base = g_path_get_basename(tab->path);
    gtk_print_operation_set_job_name(op, base);
    g_free(base);
    g_signal_connect(op, "draw-page", G_CALLBACK(on_print_draw_page), &pc);

    GError *error = NULL;
    s_print_app = app;
    GtkPrintOperationResult result = gtk_print_operation_run(
        op, GTK_PRINT_OPERATION_ACTION_PRINT_DIALOG, GTK_WINDOW(app->window), &error);
    s_print_app = NULL;
    if (result == GTK_PRINT_OPERATION_RESULT_ERROR) {
        char msg[512];
        snprintf(msg, sizeof(msg), _("Could not print: %s"), error ? error->message : _("unknown error"));
        if (print_window_alive(app)) app->showError(msg);
        if (error) g_error_free(error);
    }
    LOG_UI("print finished: doc=%d result=%d", pc.doc_id, (int)result);
    g_object_unref(op);
}

struct PrintRequest {
    App *app;
    int doc_id;
};

static gboolean print_idle(gpointer user_data) {
    PrintRequest *req = (PrintRequest *)user_data;
    App *app = req->app;
    Tab *tab = app->ui_torn_down || !print_window_alive(app) ? NULL : app->tabByDocId(req->doc_id);
    delete req;
    if (tab && tab->doc_loaded) print_now(app, tab);
    return G_SOURCE_REMOVE;
}

static void print_later(App *app, int doc_id) {
    g_idle_add(print_idle, new PrintRequest{ app, doc_id });
}

static void on_print_unsaved_confirmed(GObject *source, GAsyncResult *res, gpointer user_data) {
    PrintRequest *req = (PrintRequest *)user_data;
    int choice = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), res, NULL);
    App *app = req->app;
    Tab *tab = app->tabByDocId(req->doc_id);
    if (tab && tab->doc_loaded) {
        if (choice == 2) {
            LOG_UI("user interaction: save before printing, doc=%d", req->doc_id);
            if (tab_save_is_noop(tab)) {
                print_later(app, req->doc_id);
            } else {
                app->print_after_save_pending = TRUE;
                app->print_after_save_doc_id = req->doc_id;
                document_save(app, tab);
            }
        } else if (choice == 1) {
            LOG_UI("user interaction: print the saved file, ignoring unsaved changes, doc=%d", req->doc_id);
            print_later(app, req->doc_id);
        } else {
            LOG_UI("user interaction: cancel print, doc=%d", req->doc_id);
        }
    }
    delete req;
}

extern "C" {

void print_after_save(App *app, Tab *tab) {
    LOG_UI("printing after save, doc=%d", tab->doc_id);
    print_later(app, tab->doc_id);
}

void trigger_print_dialog(App *app, Tab *tab) {
    if (!tab || !tab->doc_loaded) {
        LOG_UI("user interaction: Print requested with no document open");
        return;
    }
    if (app->print_after_save_pending && app->print_after_save_doc_id == tab->doc_id) return;
    if (!tab_has_unsaved_changes(app, tab)) {
        print_later(app, tab->doc_id);
        return;
    }

    char *base = g_path_get_basename(tab->path);
    char msg[512];
    snprintf(msg, sizeof(msg), _("Print \"%s\" with unsaved changes?"), base);
    g_free(base);
    GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", msg);
    gtk_alert_dialog_set_detail(dialog, tab->watermark
        ? _("Printing uses the saved file: changes that are not saved are not printed. Saving writes the "
            "watermark permanently into the page content. After that it can no longer be edited or removed.")
        : _("Printing uses the saved file: changes that are not saved are not printed."));
    const char *buttons[] = { _("Cancel"), _("Print anyway"), _("Save and print"), NULL };
    gtk_alert_dialog_set_buttons(dialog, buttons);
    gtk_alert_dialog_set_cancel_button(dialog, 0);
    gtk_alert_dialog_set_default_button(dialog, 2);
    PrintRequest *req = new PrintRequest{ app, tab->doc_id };
    gtk_alert_dialog_choose(dialog, GTK_WINDOW(app->window), NULL, on_print_unsaved_confirmed, req);
    g_object_unref(dialog);
}

void on_print_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    popdown_ancestor_popover(GTK_WIDGET(button));
    trigger_print_dialog(app, app->activeTab());
}
}

static void move_tab_now(App *app, Tab *tab);

struct MoveTabRequest {
    App *app;
    int doc_id;
};

static void on_move_confirmed(GObject *source, GAsyncResult *res, gpointer user_data) {
    MoveTabRequest *req = (MoveTabRequest *)user_data;
    GtkAlertDialog *dialog = GTK_ALERT_DIALOG(source);
    int choice = gtk_alert_dialog_choose_finish(dialog, res, NULL);
    App *app = req->app;
    Tab *tab = app->tabByDocId(req->doc_id);
    if (tab) {
        if (choice == 2) {
            LOG_UI("user interaction: save before moving to a new window, doc=%d", req->doc_id);

            gboolean nothing_to_save = tab_save_is_noop(tab);
            if (nothing_to_save || !tab->doc_loaded) {
                move_tab_now(app, tab);
            } else {
                app->move_after_save_pending = TRUE;
                app->move_after_save_doc_id = req->doc_id;
                document_save(app, tab);
            }
        } else if (choice == 1) {
            LOG_UI("user interaction: discard changes and move to a new window, doc=%d", req->doc_id);
            move_tab_now(app, tab);
        } else {
            LOG_UI("user interaction: cancel move to a new window, doc=%d", req->doc_id);
        }
    }
    delete req;
}

void move_tab_to_new_window_after_save(App *app, Tab *tab) {
    LOG_UI("moving to a new window after save, doc=%d", tab->doc_id);
    move_tab_now(app, tab);
}

void move_tab_to_new_window(App *app, Tab *tab) {
    if (!tab || !tab->path) {
        LOG_UI("user interaction: Move to new window requested with no document open");
        return;
    }
    if (app->move_after_save_pending && app->move_after_save_doc_id == tab->doc_id) return;
    if (!tab_has_unsaved_changes(app, tab)) {
        move_tab_now(app, tab);
        return;
    }

    char *base = g_path_get_basename(tab->path);
    char msg[512];
    snprintf(msg, sizeof(msg), _("Save changes to \"%s\"?"), base);
    g_free(base);
    GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", msg);
    gtk_alert_dialog_set_detail(dialog, tab->watermark
        ? _("The new window opens the saved file. Saving writes the watermark permanently into the page content. "
            "After that it can no longer be edited or removed.")
        : _("The new window opens the saved file: changes that are not saved stay in this window and are lost."));
    const char *buttons[] = { _("Cancel"), _("Don't save"), _("Save"), NULL };
    gtk_alert_dialog_set_buttons(dialog, buttons);
    gtk_alert_dialog_set_cancel_button(dialog, 0);
    gtk_alert_dialog_set_default_button(dialog, 2);
    MoveTabRequest *req = new MoveTabRequest{ app, tab->doc_id };
    gtk_alert_dialog_choose(dialog, GTK_WINDOW(app->window), NULL, on_move_confirmed, req);
    g_object_unref(dialog);
}

static void move_tab_now(App *app, Tab *tab) {
    LOG_UI("user interaction: Move to new window, doc=%d path=%s", tab->doc_id, tab->path);
#ifdef PDFVIEWER_WITH_SESSION

    doc_state_capture(tab);
    doc_state_store_tab(tab);
    doc_state_flush();
#endif

    if (spawn_new_instance(app, tab->path, NULL, TRUE)) close_tab_discard(app, tab);
}

extern "C" {
void on_new_window_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    popdown_ancestor_popover(GTK_WIDGET(button));
    move_tab_to_new_window(app, app->activeTab());
}
}

static void on_show_items_ready(GObject *source, GAsyncResult *res, gpointer user_data) {
    char *folder_uri = (char *)user_data;
    GError *error = NULL;
    GVariant *ret = g_dbus_connection_call_finish(G_DBUS_CONNECTION(source), res, &error);
    if (ret) {
        g_variant_unref(ret);
    } else {
        LOG_UI("Show in file manager via D-Bus failed (%s), opening the folder instead", error->message);
        g_error_free(error);
        GtkUriLauncher *launcher = gtk_uri_launcher_new(folder_uri);
        gtk_uri_launcher_launch(launcher, NULL, NULL, NULL, NULL);
        g_object_unref(launcher);
    }
    g_free(folder_uri);
}

extern "C" {
void on_open_containing_folder_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    popdown_ancestor_popover(GTK_WIDGET(button));
    Tab *tab = app->activeTab();
    if (!tab || !tab->path) {
        LOG_UI("user interaction: Open containing folder requested with no document open");
        return;
    }
    LOG_UI("user interaction: Open containing folder, doc=%d", tab->doc_id);

    GFile *file = g_file_new_for_path(tab->path);
    char *file_uri = g_file_get_uri(file);
    GFile *parent = g_file_get_parent(file);
    char *folder_uri = parent ? g_file_get_uri(parent) : NULL;
    g_clear_object(&parent);
    g_object_unref(file);
    if (!folder_uri) { g_free(file_uri); return; }

    GDBusConnection *conn = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL);
    if (!conn) {
        GtkUriLauncher *launcher = gtk_uri_launcher_new(folder_uri);
        gtk_uri_launcher_launch(launcher, NULL, NULL, NULL, NULL);
        g_object_unref(launcher);
        g_free(file_uri);
        g_free(folder_uri);
        return;
    }

    const char *uris[2] = { file_uri, NULL };
    GVariant *params = g_variant_new("(^ass)", uris, "");
    g_dbus_connection_call(conn, "org.freedesktop.FileManager1", "/org/freedesktop/FileManager1",
                            "org.freedesktop.FileManager1", "ShowItems", params, NULL,
                            G_DBUS_CALL_FLAGS_NONE, -1, NULL, on_show_items_ready, folder_uri);
    g_free(file_uri);
    g_object_unref(conn);
}
}

extern "C" {
void on_open_pdf_source_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    popdown_ancestor_popover(GTK_WIDGET(button));
    trigger_open_pdf_source(app);
}
}

typedef struct {
    App *app;
    int doc_id;
    char *source_path;
    gboolean has_annotations;
    Stroke *strokes_copy;
    int stroke_count;

    TextMarkup *text_markups_copy;
    int text_markup_count;
    TextAnnot *text_annots_copy;
    int text_annot_count;

    FormFieldEdit *field_edits_copy;
    int field_edit_count;

    WatermarkConfig *watermark_copy;
    int watermark_current_page;

    int *deleted_annots_copy;
    int deleted_annot_count;
} SaveAsRequest;

static void save_as_request_free(SaveAsRequest *req) {
    g_free(req->source_path);
    if (req->strokes_copy) {
        for (int i = 0; i < req->stroke_count; i++) g_free(req->strokes_copy[i].pts);
        g_free(req->strokes_copy);
    }
    if (req->text_markups_copy) {
        for (int i = 0; i < req->text_markup_count; i++) g_free(req->text_markups_copy[i].quads);
        g_free(req->text_markups_copy);
    }
    if (req->text_annots_copy) {
        for (int i = 0; i < req->text_annot_count; i++) g_free(req->text_annots_copy[i].contents);
        g_free(req->text_annots_copy);
    }
    if (req->field_edits_copy) {
        for (int i = 0; i < req->field_edit_count; i++) g_free(req->field_edits_copy[i].value);
        g_free(req->field_edits_copy);
    }
    free_watermark(req->watermark_copy);
    g_free(req->deleted_annots_copy);
    g_free(req);
}

typedef struct {
    SaveAsRequest *req;
    GFile *dst;
    char *dest_path;
} SaveAsCopyDone;

static void on_save_as_copy_finished(GObject *source, GAsyncResult *res, gpointer user_data) {
    SaveAsCopyDone *done = (SaveAsCopyDone *)user_data;
    GFile *src = G_FILE(source);
    GError *error = NULL;
    if (g_file_copy_finish(src, res, &error)) {
        LOG_UI("user interaction: Save As (copy), doc=%d -> %s", done->req->doc_id, done->dest_path);
    } else {
        char msg[512];
        snprintf(msg, sizeof(msg), _("Could not save as: %s"), error->message);
        done->req->app->showError(msg);
        g_error_free(error);
    }
    g_object_unref(src);
    g_object_unref(done->dst);
    g_free(done->dest_path);
    save_as_request_free(done->req);
    g_free(done);
}

static const char *save_as_source_ext(const char *source_path) {
    const char *base = strrchr(source_path, G_DIR_SEPARATOR);
#ifdef G_OS_WIN32
    const char *alt = strrchr(source_path, '/');
    if (alt && (!base || alt > base)) base = alt;
#endif
    base = base ? base + 1 : source_path;
    const char *dot = strrchr(base, '.');
    return (dot && dot != base && dot[1]) ? dot : NULL;
}

static void on_save_as_response(GObject *source, GAsyncResult *res, gpointer user_data) {
    SaveAsRequest *req = (SaveAsRequest *)user_data;
    GtkFileDialog *dialog = GTK_FILE_DIALOG(source);
    GFile *file = gtk_file_dialog_save_finish(dialog, res, NULL);
    if (!file) {
        LOG_UI("user interaction: Save As, dialog cancelled, doc=%d", req->doc_id);
        save_as_request_free(req);
        return;
    }

    const char *ext = save_as_source_ext(req->source_path);
    char *chosen = g_file_get_path(file);
    if (ext && chosen) {
        size_t n = strlen(chosen), e = strlen(ext);
        if (n <= e || g_ascii_strcasecmp(chosen + n - e, ext) != 0) {
            char *with_ext = g_strconcat(chosen, ext, NULL);
            g_object_unref(file);
            file = g_file_new_for_path(with_ext);

            if (g_file_query_exists(file, NULL)) {
                LOG_UI("user interaction: Save As, %s exists - asking again", with_ext);
                char *name = g_path_get_basename(with_ext);
                gtk_file_dialog_set_initial_name(dialog, name);
                g_free(name);
                GFile *parent = g_file_get_parent(file);
                if (parent) gtk_file_dialog_set_initial_folder(dialog, parent);
                g_clear_object(&parent);
                g_object_unref(file);
                g_free(with_ext);
                g_free(chosen);
                gtk_file_dialog_save(dialog, GTK_WINDOW(req->app->window), NULL, on_save_as_response, req);
                return;
            }
            g_free(with_ext);
        }
    }
    g_free(chosen);
    char *dest_path = g_file_get_path(file);
    GFile *source_file = g_file_new_for_path(req->source_path);
    gboolean same_file = g_file_equal(file, source_file);
    g_object_unref(source_file);
    g_object_unref(file);
    if (!dest_path) {
        req->app->showError(_("Save failed: the destination must be a local file."));
        save_as_request_free(req);
        return;
    }

    if (!same_file) {
        Tab *src_tab = req->app->tabByDocId(req->doc_id);
        GPtrArray *others = g_ptr_array_new();
        for (guint i = 0; i < req->app->tabs->len; i++) {
            Tab *t = (Tab *)g_ptr_array_index(req->app->tabs, i);
            if (t != src_tab && t->path) g_ptr_array_add(others, t->path);
        }
        SaveTargetVerdict verdict = save_target_check(dest_path, req->source_path,
                                                      (const char *const *)others->pdata, (int)others->len);
        g_ptr_array_free(others, TRUE);
        if (verdict == SAVE_TARGET_OPEN_IN_TAB) {
            req->app->showError(_("Save failed: the file is open in Montecristo. Choose another name."));
            g_free(dest_path);
            save_as_request_free(req);
            return;
        }
    }

    if (same_file) {
        LOG_UI("user interaction: Save As on the same file, doc=%d -> saving in place", req->doc_id);
        Tab *tab = req->app->tabByDocId(req->doc_id);
        if (tab) document_request_save(req->app, tab, FALSE);
        g_free(dest_path);
        save_as_request_free(req);
        return;
    }

    gboolean has_page_plan = FALSE;
#ifdef PDFVIEWER_WITH_ORGANIZE
    Tab *plan_tab = req->app->tabByDocId(req->doc_id);
    has_page_plan = plan_tab && organize_has_changes(plan_tab);
#endif
    if (req->has_annotations || has_page_plan) {
        LOG_UI("user interaction: Save As (with annotations%s), doc=%d -> %s",
               has_page_plan ? " and page changes" : "", req->doc_id, dest_path);
        Job *job = g_new0(Job, 1);
        job->type = JOB_SAVE_ANNOTATIONS;
        job->doc_id = req->doc_id;
        job->path = g_strdup(dest_path);
        job->annot_strokes = req->strokes_copy;
        job->annot_stroke_count = req->stroke_count;
        job->annot_text_markups = req->text_markups_copy;
        job->annot_text_markup_count = req->text_markup_count;
        job->annot_text_annots = req->text_annots_copy;
        job->annot_text_annot_count = req->text_annot_count;
        job->field_edits = req->field_edits_copy;
        job->field_edit_count = req->field_edit_count;
        job->watermark = req->watermark_copy;
        job->watermark_current_page = req->watermark_current_page;
        job->deleted_annots = req->deleted_annots_copy;
        job->deleted_annot_count = req->deleted_annot_count;
        job->save_as = TRUE;
#ifdef PDFVIEWER_WITH_ORGANIZE
        if (has_page_plan)
            organize_jobs_attach_plan(job, &plan_tab->organize->plan, plan_tab->doc_id, plan_tab->page_count);
#endif
        req->app->pushJob(job);
        req->strokes_copy = NULL;
        req->text_markups_copy = NULL;
        req->text_annots_copy = NULL;
        req->field_edits_copy = NULL;
        req->watermark_copy = NULL;
        req->deleted_annots_copy = NULL;
        g_free(dest_path);
        save_as_request_free(req);
    } else {

        GFile *src = g_file_new_for_path(req->source_path);
        GFile *dst = g_file_new_for_path(dest_path);
        SaveAsCopyDone *done = g_new0(SaveAsCopyDone, 1);
        done->req = req;
        done->dst = dst;
        done->dest_path = dest_path;
        g_file_copy_async(src, dst, G_FILE_COPY_OVERWRITE, G_PRIORITY_DEFAULT,
                           NULL, NULL, NULL, on_save_as_copy_finished, done);
    }
}

extern "C" {

void trigger_save_as_dialog(App *app, Tab *tab) {
    if (!tab || !tab->doc_loaded || !tab->path) {
        LOG_UI("user interaction: Save As requested with no document open");
        return;
    }
    LOG_UI("user interaction: Save As, doc=%d", tab->doc_id);

    RepairState rs = { tab->repair.repaired, tab->repair.by_user, tab->repair.unsaved, tab->repair.pages_failed };
    if (repair_save_redirects(rs, tab->doc_loaded, OPEN_FAILURE_CAN_SAVE)) {
#ifdef PDFVIEWER_WITH_ANNOTATIONS
        document_request_repaired_save(app, tab, REPAIRED_CLOSE_NOTHING);
#endif
        return;
    }
    tab->closeFieldEditor(TRUE);
    tab->closeTextAnnotEditor(TRUE);

    SaveAsRequest *req = g_new0(SaveAsRequest, 1);
    req->app = app;
    req->doc_id = tab->doc_id;
    req->source_path = g_strdup(tab->path);
    gboolean can_annotate = format_supports(tab->format, FEATURE_ANNOTATE);
    gboolean has_strokes = can_annotate && tab->annots.strokes->len > 0;
    gboolean has_text_markups = can_annotate && tab->annots.text_markups->len > 0;
    gboolean has_text_annots = can_annotate && tab->annots.text_annots->len > 0;
    gboolean has_field_edits = format_supports(tab->format, FEATURE_FORMS) && tab->forms.edits->len > 0;
    gboolean has_watermark = can_annotate && tab->watermark != NULL;
    gboolean has_deletions = can_annotate && tab->annots.deleted_pdf_annots->len > 0;
    req->has_annotations = has_strokes || has_text_markups || has_text_annots || has_field_edits
                           || has_watermark || has_deletions;
    if (has_deletions) {
        req->deleted_annot_count = (int)tab->annots.deleted_pdf_annots->len;
        req->deleted_annots_copy = (int *)g_memdup2(tab->annots.deleted_pdf_annots->data,
                                                    sizeof(int) * (guint)req->deleted_annot_count);
    }
    if (has_watermark) {
        req->watermark_copy = deep_copy_watermark(tab->watermark);
        req->watermark_current_page = tab->currentTopPage();
    }
    if (has_strokes) {
        req->strokes_copy = deep_copy_strokes(tab->annots.strokes, &req->stroke_count);
    }
    if (has_text_markups) {
        req->text_markups_copy = deep_copy_text_markups(tab->annots.text_markups, &req->text_markup_count);
    }
    if (has_text_annots) {
        req->text_annots_copy = deep_copy_text_annots(tab->annots.text_annots, &req->text_annot_count);
    }
    if (has_field_edits) {
        req->field_edits_copy = deep_copy_field_edits(tab->forms.edits, &req->field_edit_count);
    }

    char *base = g_path_get_basename(tab->path);
    GtkFileDialog *dialog = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dialog, _("Save As"));
    gtk_file_dialog_set_initial_name(dialog, base);
    g_free(base);
    GFile *current_file = g_file_new_for_path(tab->path);
    GFile *parent_dir = g_file_get_parent(current_file);
    if (parent_dir) gtk_file_dialog_set_initial_folder(dialog, parent_dir);
    g_clear_object(&parent_dir);
    g_object_unref(current_file);

    gtk_file_dialog_save(dialog, GTK_WINDOW(app->window), NULL, on_save_as_response, req);
    g_object_unref(dialog);
}

void on_save_as_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    popdown_ancestor_popover(GTK_WIDGET(button));
    trigger_save_as_dialog(app, app->activeTab());
}
}

extern "C" {
void on_document_properties_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    popdown_ancestor_popover(GTK_WIDGET(button));
    Tab *tab = app->activeTab();
    if (!tab || !tab->doc_loaded) {
        LOG_UI("user interaction: Document properties requested with no document open");
        return;
    }
    LOG_UI("user interaction: Document properties, doc=%d", tab->doc_id);
    Job *job = g_new0(Job, 1);
    job->type = JOB_METADATA;
    job->doc_id = tab->doc_id;
    app->pushJob(job);
}
}

extern "C" {
void on_continuous_check_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    Tab *tab = app->activeTab();
    if (!tab) return;
    tab->setContinuousMode(!tab->layout.continuous_mode);
    menu_check_item_set_checked(GTK_WIDGET(button), tab->layout.continuous_mode);
}

void on_dual_check_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    Tab *tab = app->activeTab();
    if (!tab) return;
    tab->setDualMode(!tab->layout.dual_mode);
    menu_check_item_set_checked(GTK_WIDGET(button), tab->layout.dual_mode);
}

void on_rotate_left_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    popdown_ancestor_popover(GTK_WIDGET(button));
    Tab *tab = app->activeTab();
    if (tab) tab->rotateLeft();
}

void on_rotate_right_clicked(GtkButton *button, gpointer user_data) {
    App *app = (App *)user_data;
    popdown_ancestor_popover(GTK_WIDGET(button));
    Tab *tab = app->activeTab();
    if (tab) tab->rotateRight();
}
}

#ifdef PDFVIEWER_WITH_ORGANIZE
#define ORGANIZE_ROUTE(t, call) if (call) return
#else
#define ORGANIZE_ROUTE(t, call) (void)(t)
#endif
void on_prev_clicked(GtkButton *b, gpointer d) { (void)b; LOG_UI("user interaction: click prev"); Tab *t = ((App *)d)->activeTab(); if (!t) return; ORGANIZE_ROUTE(t, organize_view_step(t, -1)); t->goPrev(); }
void on_next_clicked(GtkButton *b, gpointer d) { (void)b; LOG_UI("user interaction: click next"); Tab *t = ((App *)d)->activeTab(); if (!t) return; ORGANIZE_ROUTE(t, organize_view_step(t, +1)); t->goNext(); }
void on_zoomin_clicked(GtkButton *b, gpointer d) { (void)b; LOG_UI("user interaction: click zoom-in"); Tab *t = ((App *)d)->activeTab(); if (!t) return; ORGANIZE_ROUTE(t, organize_view_zoom(t, ORGANIZE_ZOOM_IN)); t->zoomIn(); }
void on_zoomout_clicked(GtkButton *b, gpointer d) { (void)b; LOG_UI("user interaction: click zoom-out"); Tab *t = ((App *)d)->activeTab(); if (!t) return; ORGANIZE_ROUTE(t, organize_view_zoom(t, ORGANIZE_ZOOM_OUT)); t->zoomOut(); }
void on_fitwidth_clicked(GtkButton *b, gpointer d) { (void)b; Tab *t = ((App *)d)->activeTab(); if (!t) return; ORGANIZE_ROUTE(t, organize_view_zoom(t, ORGANIZE_ZOOM_FIT_WIDTH)); t->fitWidth(); }
void on_fitpage_clicked(GtkButton *b, gpointer d) { (void)b; Tab *t = ((App *)d)->activeTab(); if (!t) return; ORGANIZE_ROUTE(t, organize_view_zoom(t, ORGANIZE_ZOOM_FIT_PAGE)); t->fitPage(); }
void on_error_close_clicked(GtkButton *b, gpointer d) { (void)b; LOG_UI("user interaction: dismiss error banner"); ((App *)d)->hideError(); }

void on_save_clicked(GtkButton *b, gpointer d) {
    (void)b;
    App *app = (App *)d;
    Tab *tab = app->activeTab();
    if (!tab) return;
    LOG_UI("user interaction: click header-bar save, doc=%d", tab->doc_id);
    document_request_save(app, tab, TRUE);
}

void on_page_entry_click(GtkGestureClick *gesture, int n_press, double x, double y, gpointer user_data) {
    (void)gesture; (void)n_press; (void)x; (void)y;
    App *app = (App *)user_data;
    if (!app->activeTab()) return;
    gtk_editable_label_start_editing(GTK_EDITABLE_LABEL(app->page_entry));
}

void on_page_entry_editing_notify(GObject *object, GParamSpec *pspec, gpointer user_data) {
    (void)pspec;
    GtkEditableLabel *entry = GTK_EDITABLE_LABEL(object);
    App *app = (App *)user_data;
    if (gtk_editable_label_get_editing(entry)) return;

    Tab *tab = app->activeTab();
    if (tab) {
        const char *text = gtk_editable_get_text(GTK_EDITABLE(entry));
        char *end = NULL;
        long n = strtol(text, &end, 10);
#ifdef PDFVIEWER_WITH_ORGANIZE

        if (end != text && organize_view_goto(tab, (int)n - 1)) n = 0;
#endif
        if (end != text && n >= 1 && n <= tab->page_count) {
            LOG_UI("user interaction: goto page %ld (typed), doc=%d", n, tab->doc_id);

            tab->gotoPageY((int)n - 1, 0.0);
        }
    }
    update_status(app);
}

void update_search_label(App *app) {
    search_engine_update_label(app);
}

void on_search_activate(GtkSearchEntry *entry, gpointer user_data) {
    search_engine_start((App *)user_data, gtk_editable_get_text(GTK_EDITABLE(entry)));
}

void on_search_stopped(GtkSearchEntry *entry, gpointer user_data) {
    (void)entry;
    search_engine_stop((App *)user_data);
}

void on_search_next_clicked(GtkButton *b, gpointer user_data) {
    (void)b;
    search_engine_step((App *)user_data, +1);
}

void on_search_prev_clicked(GtkButton *b, gpointer user_data) {
    (void)b;
    search_engine_step((App *)user_data, -1);
}

void on_search_case_toggled(GtkToggleButton *btn, gpointer user_data) {
    search_engine_toggle_case((App *)user_data, gtk_toggle_button_get_active(btn));
}

void on_search_regex_toggled(GtkToggleButton *btn, gpointer user_data) {
    search_engine_toggle_regex((App *)user_data, gtk_toggle_button_get_active(btn));
}

void on_search_word_toggled(GtkToggleButton *btn, gpointer user_data) {
    search_engine_toggle_word((App *)user_data, gtk_toggle_button_get_active(btn));
}

void on_search_accents_toggled(GtkToggleButton *btn, gpointer user_data) {
    search_engine_toggle_accents((App *)user_data, gtk_toggle_button_get_active(btn));
}

void on_search_notes_toggled(GtkToggleButton *btn, gpointer user_data) {
    search_engine_toggle_notes((App *)user_data, gtk_toggle_button_get_active(btn));
}

void on_search_forms_toggled(GtkToggleButton *btn, gpointer user_data) {
    search_engine_toggle_forms((App *)user_data, gtk_toggle_button_get_active(btn));
}

void open_search(App *app) {
    LOG_UI("user interaction: open search (Ctrl+F)");
    search_engine_open(app);
}

#ifdef PDFVIEWER_WITH_ANNOTATIONS

static gboolean annot_shortcut_applies(App *app, Tab *tab, GdkModifierType state, gboolean need_selection) {
    if (!tab || (state & (GDK_SHIFT_MASK | GDK_ALT_MASK | GDK_SUPER_MASK))) return FALSE;
    if (tab->protected_mode || !format_supports(tab->format, FEATURE_ANNOTATE)) return FALSE;
    if (need_selection && (tab->annot_select.kind == SEL_ANNOT_NONE || tab->annot_select.index < 0)) return FALSE;
    GtkWidget *focus = gtk_root_get_focus(GTK_ROOT(app->window));
    return !(focus && (GTK_IS_EDITABLE(focus) || GTK_IS_TEXT_VIEW(focus)));
}
#endif

gboolean on_key_pressed(GtkEventControllerKey *ctrl, guint keyval, guint keycode,
                                GdkModifierType state, gpointer user_data) {
    (void)ctrl; (void)keycode;
    App *app = (App *)user_data;
    Tab *tab = app->activeTab();
    LOG_UI("user interaction: keypress keyval=0x%x", keyval);

#ifdef PDFVIEWER_WITH_ORGANIZE

    if (tab && organize_view_handle_key(tab, keyval, state)) return TRUE;
#endif

    if (tab && !(state & (GDK_CONTROL_MASK | GDK_ALT_MASK | GDK_SUPER_MASK))) {
        switch (gdk_keyval_to_upper(keyval)) {
            case GDK_KEY_Q: tab_menu_do_close(tab); return TRUE;
            case GDK_KEY_A: tab_menu_do_close_others(tab); return TRUE;
            case GDK_KEY_T: tab_menu_do_close_all(tab); return TRUE;
            case GDK_KEY_N: tab_menu_do_move_new_window(tab); return TRUE;
            default: break;
        }
    }

    if (state & GDK_CONTROL_MASK) {
        switch (keyval) {
            case GDK_KEY_w:
                if (tab) close_tab(app, tab);
                return TRUE;
            case GDK_KEY_o:
                on_open_clicked(NULL, app);
                return TRUE;

            case GDK_KEY_s:
            case GDK_KEY_S:
                if (tab && tab_has_unsaved_changes(app, tab)) {
                    LOG_UI("user interaction: Ctrl+S, doc=%d", tab->doc_id);
                    document_request_save(app, tab, TRUE);
                }
                return TRUE;
            case GDK_KEY_Tab:
                if (state & GDK_SHIFT_MASK) gtk_notebook_prev_page(GTK_NOTEBOOK(app->notebook));
                else gtk_notebook_next_page(GTK_NOTEBOOK(app->notebook));
                return TRUE;
            case GDK_KEY_ISO_Left_Tab:
                gtk_notebook_prev_page(GTK_NOTEBOOK(app->notebook));
                return TRUE;
            case GDK_KEY_f:
                open_search(app);
                return TRUE;
            case GDK_KEY_g:
                if (tab) tab->gotoAdjacentHit((state & GDK_SHIFT_MASK) ? -1 : +1);
                return TRUE;
            case GDK_KEY_z:
            case GDK_KEY_Z:
                if (tab) {
                    if (state & GDK_SHIFT_MASK) return tab->redo();
                    else return tab->undo();
                }
                break;
            case GDK_KEY_y:
            case GDK_KEY_Y:
                if (tab) return tab->redo();
                break;
            case GDK_KEY_c:
            case GDK_KEY_C:
#ifdef PDFVIEWER_WITH_ANNOTATIONS

                if (annot_shortcut_applies(app, tab, state, TRUE)) {
                    LOG_UI("user interaction: copy selected annotation (Ctrl+C), kind=%d, doc=%d",
                           tab->annot_select.kind, tab->doc_id);
                    tab->copySelectedAnnotToClipboard();
                    return TRUE;
                }
#endif
                if (tab) tab->triggerCopy();
                return TRUE;
#ifdef PDFVIEWER_WITH_ANNOTATIONS
            case GDK_KEY_v:
            case GDK_KEY_V:
                if (annot_shortcut_applies(app, tab, state, FALSE) && tab->pasteAnnotAtViewCenter()) {
                    LOG_UI("user interaction: paste annotation (Ctrl+V), doc=%d", tab->doc_id);
                    return TRUE;
                }
                break;
            case GDK_KEY_d:
            case GDK_KEY_D:
                if (annot_shortcut_applies(app, tab, state, TRUE) && tab->duplicateSelectedAnnot()) {
                    LOG_UI("user interaction: duplicate selected annotation (Ctrl+D), doc=%d", tab->doc_id);
                    return TRUE;
                }
                break;
            case GDK_KEY_r:
            case GDK_KEY_R:
                if (annot_shortcut_applies(app, tab, state, TRUE) && tab->canRotateSelectedAnnot()) {
                    LOG_UI("user interaction: rotate selected annotation 90 deg clockwise (Ctrl+R), doc=%d", tab->doc_id);
                    if (tab->sel.popover) gtk_popover_popdown(GTK_POPOVER(tab->sel.popover));
                    tab->rotateSelectedAnnotCW90();
                    return TRUE;
                }
                break;
#endif
            case GDK_KEY_h:
            case GDK_KEY_H:
                if (tab && tab->hasTextSelection() && !tab->protected_mode && format_supports(tab->format, FEATURE_ANNOTATE)) {
                    if (tab->sel.popover) gtk_popover_popdown(GTK_POPOVER(tab->sel.popover));
                    tab->addTextMarkupFromSelection(TEXT_MARKUP_HIGHLIGHT);
                    tab->clearSelection();
                    return TRUE;
                }
                break;
            case GDK_KEY_u:
            case GDK_KEY_U:
                if (tab && tab->hasTextSelection() && !tab->protected_mode && format_supports(tab->format, FEATURE_ANNOTATE)) {
                    if (tab->sel.popover) gtk_popover_popdown(GTK_POPOVER(tab->sel.popover));
                    TextMarkupKind kind = (state & GDK_SHIFT_MASK) ? TEXT_MARKUP_SQUIGGLY : TEXT_MARKUP_UNDERLINE;
                    tab->addTextMarkupFromSelection(kind);
                    tab->clearSelection();
                    return TRUE;
                }
                break;
            case GDK_KEY_x:
            case GDK_KEY_X:
                if ((state & GDK_SHIFT_MASK) && tab && tab->hasTextSelection() && !tab->protected_mode && format_supports(tab->format, FEATURE_ANNOTATE)) {
                    if (tab->sel.popover) gtk_popover_popdown(GTK_POPOVER(tab->sel.popover));
                    tab->addTextMarkupFromSelection(TEXT_MARKUP_STRIKEOUT);
                    tab->clearSelection();
                    return TRUE;
                }
                break;
            case GDK_KEY_k:
            case GDK_KEY_K:
                if (tab && tab->hasTextSelection() && !tab->protected_mode && format_supports(tab->format, FEATURE_ANNOTATE)) {
                    if (tab->sel.popover) gtk_popover_popdown(GTK_POPOVER(tab->sel.popover));
                    tab->addTextMarkupFromSelection(TEXT_MARKUP_STRIKEOUT);
                    tab->clearSelection();
                    return TRUE;
                }
                break;
            case GDK_KEY_A:
            case GDK_KEY_a:
#ifdef PDFVIEWER_WITH_ANNOTATIONS
                if (state & GDK_SHIFT_MASK) { on_annot_bar_toggle_clicked(NULL, app); return TRUE; }
#endif
                if (!(state & (GDK_SHIFT_MASK | GDK_ALT_MASK | GDK_SUPER_MASK)) && tab) {

                    GtkWidget *focus = gtk_root_get_focus(GTK_ROOT(app->window));
                    if (focus && (GTK_IS_EDITABLE(focus) || GTK_IS_TEXT_VIEW(focus))) break;
                    if (tab->selectAllText()) return TRUE;
                }
                break;
        }
    }

    if (tab && tab->annots.poly_building) {
        if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter) { tab->polyFinish(TRUE); return TRUE; }
        if (keyval == GDK_KEY_Escape) { tab->polyFinish(FALSE); return TRUE; }
    }

#ifdef PDFVIEWER_WITH_ANNOTATIONS

    if (tab && keyval == GDK_KEY_Escape && !(state & (GDK_CONTROL_MASK | GDK_ALT_MASK | GDK_SUPER_MASK))
        && tab->annots.tool == ANNOT_TOOL_SELECT && tab->annot_select.kind != SEL_ANNOT_NONE) {
        GtkWidget *focus = gtk_root_get_focus(GTK_ROOT(app->window));
        if (!(focus && (GTK_IS_EDITABLE(focus) || GTK_IS_TEXT_VIEW(focus)))) {
            LOG_UI("user interaction: Esc clears the annotation selection (%d), doc=%d",
                   tab->selectedAnnotCount(), tab->doc_id);
            tab->clearAnnotSelection();
            return TRUE;
        }
    }

    if (tab && keyval == GDK_KEY_Escape && !(state & (GDK_CONTROL_MASK | GDK_ALT_MASK | GDK_SUPER_MASK))
        && tab->annots.tool != ANNOT_TOOL_SELECT && tab->annots.tool != ANNOT_TOOL_NONE
        && !tab->annots.drawing) {
        GtkWidget *focus = gtk_root_get_focus(GTK_ROOT(app->window));
        if (!(focus && (GTK_IS_EDITABLE(focus) || GTK_IS_TEXT_VIEW(focus)))) {
            LOG_UI("user interaction: Esc leaves annotation tool %d for Select, doc=%d",
                   (int)tab->annots.tool, tab->doc_id);
            tab->annots.tool = ANNOT_TOOL_SELECT;
            toolbar_bars_sync(app);
            if (tab->ui.drawing_area) gtk_widget_queue_draw(tab->ui.drawing_area);
            return TRUE;
        }
    }
#endif

    if (keyval == GDK_KEY_Escape && gtk_window_is_fullscreen(GTK_WINDOW(app->window))) {
        LOG_UI("user interaction: Esc exits fullscreen");
        gtk_window_unfullscreen(GTK_WINDOW(app->window));
        return TRUE;
    }

    if (!tab) return FALSE;

#ifdef PDFVIEWER_WITH_ANNOTATIONS

    if ((keyval == GDK_KEY_Delete || keyval == GDK_KEY_KP_Delete)
        && !(state & (GDK_CONTROL_MASK | GDK_ALT_MASK | GDK_SUPER_MASK))
        && tab->annot_select.kind != SEL_ANNOT_NONE && tab->annot_select.index >= 0
        && !tab->protected_mode && format_supports(tab->format, FEATURE_ANNOTATE)) {
        GtkWidget *focus = gtk_root_get_focus(GTK_ROOT(app->window));
        if (!(focus && (GTK_IS_EDITABLE(focus) || GTK_IS_TEXT_VIEW(focus)))) {
            LOG_UI("user interaction: delete selected annotation (Delete key), kind=%d, doc=%d",
                   tab->annot_select.kind, tab->doc_id);
            if (tab->sel.popover) gtk_popover_popdown(GTK_POPOVER(tab->sel.popover));
            tab->deleteSelectedAnnot();
            if (tab->ui.drawing_area) gtk_widget_queue_draw(tab->ui.drawing_area);
            return TRUE;
        }
    }
#endif

    if ((keyval == GDK_KEY_Tab || keyval == GDK_KEY_ISO_Left_Tab) && !tab->protected_mode) {
        int dir = ((state & GDK_SHIFT_MASK) || keyval == GDK_KEY_ISO_Left_Tab) ? -1 : 1;
        tab->focusNextFormField(dir);
        return TRUE;
    }

    if (tab->forms.focused_page >= 0 && tab->forms.focused_index >= 0 && !tab->protected_mode) {
        if (keyval == GDK_KEY_space || keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter) {
            tab->activateFocusedFormField();
            return TRUE;
        }
        if (keyval == GDK_KEY_Escape) {
            tab->forms.focused_page = -1;
            tab->forms.focused_index = -1;
            if (tab->ui.drawing_area) gtk_widget_queue_draw(tab->ui.drawing_area);
            return TRUE;
        }
    }

    switch (keyval) {
        case GDK_KEY_Page_Down: tab->goNext(); return TRUE;
        case GDK_KEY_Page_Up:   tab->goPrev(); return TRUE;
        case GDK_KEY_plus:
        case GDK_KEY_equal:     tab->zoomIn(); return TRUE;
        case GDK_KEY_minus:     tab->zoomOut(); return TRUE;
    }
    return FALSE;
}

gboolean on_key_pressed_undercover(GtkEventControllerKey *ctrl, guint keyval, guint keycode,
                                   GdkModifierType state, gpointer user_data) {
    (void)ctrl; (void)keycode;
    App *app = (App *)user_data;
    Tab *tab = app->activeTab();
    if (!tab) return FALSE;
    if ((keyval == GDK_KEY_N || keyval == GDK_KEY_n) &&
        (state & (GDK_CONTROL_MASK | GDK_SHIFT_MASK | GDK_ALT_MASK | GDK_SUPER_MASK)) ==
            (GDK_CONTROL_MASK | GDK_SHIFT_MASK)) {
        if (!tab->doc_loaded) return FALSE;
        protect_bar_set_undercover(app, tab, !tab->cover.active);
        return TRUE;
    }
    if (!tab->cover.active || keyval != GDK_KEY_space) return FALSE;
    if (state & (GDK_CONTROL_MASK | GDK_ALT_MASK | GDK_SUPER_MASK)) return FALSE;
    GtkWidget *focus = gtk_root_get_focus(GTK_ROOT(app->window));
    if (focus && (GTK_IS_EDITABLE(focus) || GTK_IS_TEXT_VIEW(focus))) return FALSE;
    if (tab->forms.focused_page >= 0 && tab->forms.focused_index >= 0) return FALSE;
    protect_bar_toggle_undercover_shape(tab);
    return TRUE;
}

static gboolean focus_wants_arrows(GtkWidget *focus) {
    if (!focus) return FALSE;
    if (GTK_IS_EDITABLE(focus) || GTK_IS_TEXT_VIEW(focus) || GTK_IS_RANGE(focus)) return TRUE;
    for (GtkWidget *w = focus; w; w = gtk_widget_get_parent(w)) {
        if (GTK_IS_LIST_BOX(w) || GTK_IS_LIST_VIEW(w) || GTK_IS_GRID_VIEW(w) ||
            GTK_IS_COLUMN_VIEW(w) || GTK_IS_FLOW_BOX(w) || GTK_IS_DROP_DOWN(w))
            return TRUE;
    }
    return FALSE;
}

gboolean on_key_pressed_arrows(GtkEventControllerKey *ctrl, guint keyval, guint keycode,
                               GdkModifierType state, gpointer user_data) {
    (void)ctrl; (void)keycode;
    switch (keyval) {
        case GDK_KEY_Up: case GDK_KEY_Down: case GDK_KEY_Left: case GDK_KEY_Right:
        case GDK_KEY_KP_Up: case GDK_KEY_KP_Down: case GDK_KEY_KP_Left: case GDK_KEY_KP_Right:
            break;
        default:
            return FALSE;
    }
    if (state & (GDK_CONTROL_MASK | GDK_SHIFT_MASK | GDK_ALT_MASK | GDK_SUPER_MASK)) return FALSE;
    App *app = (App *)user_data;
    Tab *tab = app->activeTab();
    if (!tab || !tab->doc_loaded) return FALSE;
#ifdef PDFVIEWER_WITH_ORGANIZE
    if (organize_view_scrolled(tab)) return FALSE;
#endif
    if (tab->forms.focused_page >= 0 && tab->forms.focused_index >= 0) return FALSE;
    if (focus_wants_arrows(gtk_root_get_focus(GTK_ROOT(app->window)))) return FALSE;
    if (!tab->arrowKey(keyval)) return FALSE;
    LOG_UI("user interaction: arrow key 0x%x, doc=%d", keyval, tab->doc_id);
    return TRUE;
}

void compute_initial_size(GtkWidget *window, int *out_w, int *out_h) {
    ui_compute_initial_size(window, out_w, out_h);
}

GtkWidget *icon_button(const char *const *icon_candidates,
                       const char *fallback_label, const char *tooltip) {
    return ui_icon_button(icon_candidates, fallback_label, tooltip);
}

GtkWidget *icon_toggle_button(const char *const *icon_candidates,
                              const char *fallback_label, const char *tooltip) {
    return ui_icon_toggle_button(icon_candidates, fallback_label, tooltip);
}

static void open_dropped_file(App *app, GFile *file) {
    app_open_dropped_file(app, file);
}

gboolean on_drop(GtkDropTarget *target, const GValue *value, double x, double y, gpointer user_data) {
    (void)target; (void)x; (void)y;
    App *app = (App *)user_data;
    if (G_VALUE_HOLDS(value, GDK_TYPE_FILE_LIST)) {

        GSList *files = (GSList *)g_value_get_boxed(value);
        app_open_gslist_files_batch(app, files);
        return TRUE;
    } else if (G_VALUE_HOLDS(value, G_TYPE_FILE)) {
        open_dropped_file(app, G_FILE(g_value_get_object(value)));
        return TRUE;
    }
    return FALSE;
}
