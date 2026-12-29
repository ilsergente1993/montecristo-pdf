#include "organize_bar.h"

#include <glib/gi18n.h>

#include "../app/app_bridge.h"
#include "../app/app_state.h"
#include "../core/app_log.h"
#include "../core/tab_full.h"
#include "../core/document_format.h"
#include "../model/organize.h"
#include "../ui/icon_assets.h"
#include "../ui/toolbar_bars.h"

#ifdef ENABLE_HARDENING
#define LOG_UI(...) ((void)0)
#else
#define LOG_UI(...) app_log("UI", __VA_ARGS__)
#endif

struct OrganizeBar {
    App *app;
    GtkWidget *bar;
    GtkWidget *rotate_left_btn;
    GtkWidget *rotate_right_btn;
    GtkWidget *duplicate_btn;
    GtkWidget *delete_btn;
    GtkWidget *undo_btn;
    GtkWidget *redo_btn;
    GtkWidget *merge_btn;
    GtkWidget *export_btn;
    GtkWidget *select_all_btn;
    GtkWidget *blank_btn;
    GtkWidget *reverse_btn;
    GtkWidget *crop_btn;
    GtkWidget *status_label;

    explicit OrganizeBar(App *app_);

    Tab *tab() { return app_active_tab(app); }

    void sync() {
        Tab *t = tab();
        OrganizeState *st = t ? t->organize : NULL;
        int n = st ? st->plan.n : 0;

        int c = st ? organize_target_count(t) : 0;
        int ticked = st ? page_select_count(&st->sel) : 0;
        gboolean any = c > 0;
        gtk_widget_set_sensitive(rotate_left_btn, any);
        gtk_widget_set_sensitive(rotate_right_btn, any);
        gtk_widget_set_sensitive(duplicate_btn, any);

        gtk_widget_set_sensitive(delete_btn, any && c < n);
        gtk_widget_set_sensitive(export_btn, any);
        gtk_widget_set_sensitive(undo_btn, organize_can_undo(t));
        gtk_widget_set_sensitive(redo_btn, organize_can_redo(t));
        gtk_widget_set_sensitive(merge_btn, st != NULL);
        gtk_widget_set_sensitive(select_all_btn, n > 0);
        gtk_widget_set_sensitive(blank_btn, st != NULL);
        gtk_widget_set_sensitive(reverse_btn, n >= 2);
        gtk_widget_set_sensitive(crop_btn, any);

        char text[128];
        if (!st) text[0] = '\0';
        else if (ticked > 0) snprintf(text, sizeof(text), ngettext("%d of %d page selected", "%d of %d pages selected", n), ticked, n);
        else snprintf(text, sizeof(text), ngettext("%d page", "%d pages", n), n);
        gtk_label_set_text(GTK_LABEL(status_label), text);
    }

    static OrganizeBar *self(gpointer d) { return static_cast<OrganizeBar *>(d); }
    static void sRotateLeft(GtkButton *, gpointer d) { if (Tab *t = self(d)->tab()) organize_op_rotate(t, -1); }
    static void sRotateRight(GtkButton *, gpointer d) { if (Tab *t = self(d)->tab()) organize_op_rotate(t, +1); }
    static void sDuplicate(GtkButton *, gpointer d) { if (Tab *t = self(d)->tab()) organize_op_duplicate(t); }
    static void sDelete(GtkButton *, gpointer d) { if (Tab *t = self(d)->tab()) organize_op_delete(t); }
    static void sUndo(GtkButton *, gpointer d) { if (Tab *t = self(d)->tab()) organize_undo(t); }
    static void sRedo(GtkButton *, gpointer d) { if (Tab *t = self(d)->tab()) organize_redo(t); }
    static void sReverse(GtkButton *, gpointer d) { if (Tab *t = self(d)->tab()) organize_op_reverse(t); }
    static void sCrop(GtkButton *, gpointer d) { if (Tab *t = self(d)->tab()) organize_op_crop(t); }
    static void sBlank(GtkButton *, gpointer d) { if (Tab *t = self(d)->tab()) organize_op_insert_blank(t, organize_view_insert_gap(t)); }
    static void sClose(GtkButton *, gpointer d) {
        LOG_UI("user interaction: close organize bar (X)");
        toolbar_bars_close(self(d)->app, TOOLBAR_BAR_ORGANIZE);
    }

    static void popdown_from(GtkWidget *item) {
        GtkWidget *pop = gtk_widget_get_ancestor(item, GTK_TYPE_POPOVER);
        if (pop) gtk_popover_popdown(GTK_POPOVER(pop));
    }
    static void sMergeStart(GtkButton *b, gpointer d) { popdown_from(GTK_WIDGET(b)); if (Tab *t = self(d)->tab()) organize_op_merge(t, FALSE); }
    static void sMergeEnd(GtkButton *b, gpointer d) { popdown_from(GTK_WIDGET(b)); if (Tab *t = self(d)->tab()) organize_op_merge(t, TRUE); }
    static void sExportPdf(GtkButton *b, gpointer d) { popdown_from(GTK_WIDGET(b)); if (Tab *t = self(d)->tab()) organize_op_export_pdf(t); }
    static void sSelectAll(GtkButton *b, gpointer d) { popdown_from(GTK_WIDGET(b)); if (Tab *t = self(d)->tab()) organize_view_select_all(t); }
    static void sSelectOdd(GtkButton *b, gpointer d) { popdown_from(GTK_WIDGET(b)); if (Tab *t = self(d)->tab()) organize_view_select_parity(t, TRUE); }
    static void sSelectEven(GtkButton *b, gpointer d) { popdown_from(GTK_WIDGET(b)); if (Tab *t = self(d)->tab()) organize_view_select_parity(t, FALSE); }
    static void sSelectNone(GtkButton *b, gpointer d) { popdown_from(GTK_WIDGET(b)); if (Tab *t = self(d)->tab()) organize_view_select_none(t); }
    static void sExportImages(GtkButton *b, gpointer d) { popdown_from(GTK_WIDGET(b)); if (Tab *t = self(d)->tab()) organize_op_export_images(t); }
};

static GtkWidget *menu_button(const char *icon, const char *tooltip, GtkWidget **out_box) {
    GtkWidget *btn = icon_asset_toolbar_bar_menu_button(icon, tooltip);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(box, "menu-page");
    GtkWidget *pop = gtk_popover_new();
    gtk_popover_set_child(GTK_POPOVER(pop), box);
    gtk_menu_button_set_popover(GTK_MENU_BUTTON(btn), pop);
    *out_box = box;
    return btn;
}

static void menu_add(GtkWidget *box, const char *icon, const char *label, GCallback cb, gpointer d) {
    GtkWidget *item = icon_asset_menu_item(icon, label);
    g_signal_connect(item, "clicked", cb, d);
    gtk_box_append(GTK_BOX(box), item);
}

OrganizeBar::OrganizeBar(App *app_) : app(app_) {
    bar = gtk_action_bar_new();
    gtk_widget_add_css_class(bar, "toolbar-bar");

    rotate_left_btn = icon_asset_toolbar_bar_button("menu-rotate-left",
        _("Rotate left (Ctrl+Shift+R)"));
    rotate_right_btn = icon_asset_toolbar_bar_button("menu-rotate-right",
        _("Rotate right (Ctrl+R)"));
    duplicate_btn = icon_asset_toolbar_bar_button("organize-duplicate",
        _("Duplicate (Ctrl+D)"));
    delete_btn = icon_asset_toolbar_bar_button("annot-clear", _("Delete (Delete)"));
    undo_btn = icon_asset_toolbar_bar_button("annot-undo", _("Undo (Ctrl+Z)"));
    redo_btn = icon_asset_toolbar_bar_button("annot-redo", _("Redo (Ctrl+Y)"));
    reverse_btn = icon_asset_toolbar_bar_button("organize-reverse",
        _("Reverse order (selected pages, or all)"));
    g_signal_connect(reverse_btn, "clicked", G_CALLBACK(sReverse), this);
    crop_btn = icon_asset_toolbar_bar_button("organize-crop", _("Crop or add margin"));
    g_signal_connect(crop_btn, "clicked", G_CALLBACK(sCrop), this);
    blank_btn = icon_asset_toolbar_bar_button("organize-blank-page",
        _("Insert blank page"));
    g_signal_connect(rotate_left_btn, "clicked", G_CALLBACK(sRotateLeft), this);
    g_signal_connect(rotate_right_btn, "clicked", G_CALLBACK(sRotateRight), this);
    g_signal_connect(duplicate_btn, "clicked", G_CALLBACK(sDuplicate), this);
    g_signal_connect(delete_btn, "clicked", G_CALLBACK(sDelete), this);
    g_signal_connect(undo_btn, "clicked", G_CALLBACK(sUndo), this);
    g_signal_connect(redo_btn, "clicked", G_CALLBACK(sRedo), this);
    g_signal_connect(blank_btn, "clicked", G_CALLBACK(sBlank), this);

    GtkWidget *merge_box = NULL, *export_box = NULL, *select_box = NULL;
    select_all_btn = menu_button("organize-select", _("Select pages"), &select_box);
    menu_add(select_box, "organize-select-all", _("All pages (Ctrl+A)"), G_CALLBACK(sSelectAll), this);
    menu_add(select_box, "organize-select-odd", _("Odd pages"), G_CALLBACK(sSelectOdd), this);
    menu_add(select_box, "organize-select-even", _("Even pages"), G_CALLBACK(sSelectEven), this);
    menu_add(select_box, "organize-select-none", _("None (Esc)"), G_CALLBACK(sSelectNone), this);
    merge_btn = menu_button("organize-insert-pdf", _("Merge PDF"), &merge_box);
    menu_add(merge_box, "organize-insert-pdf", _("At the beginning..."), G_CALLBACK(sMergeStart), this);
    menu_add(merge_box, "organize-insert-pdf", _("At the end..."), G_CALLBACK(sMergeEnd), this);
    export_btn = menu_button("organize-export-pdf", _("Export pages"), &export_box);
    menu_add(export_box, "organize-export-pdf", _("To PDF..."), G_CALLBACK(sExportPdf), this);
    menu_add(export_box, "organize-export-image", _("To images..."), G_CALLBACK(sExportImages), this);

    status_label = gtk_label_new("");
    gtk_widget_add_css_class(status_label, "dim-label");
    gtk_widget_set_margin_start(status_label, 6);
    gtk_widget_set_margin_end(status_label, 6);

    GtkWidget *start_groups[][4] = {
        { select_all_btn, NULL, NULL },
        { rotate_left_btn, rotate_right_btn, reverse_btn, crop_btn },
        { blank_btn, duplicate_btn, delete_btn },
        { merge_btn, export_btn, NULL },
    };
    for (guint g = 0; g < G_N_ELEMENTS(start_groups); g++) {
        if (g > 0) gtk_action_bar_pack_start(GTK_ACTION_BAR(bar), gtk_separator_new(GTK_ORIENTATION_VERTICAL));
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
        for (GtkWidget *w : start_groups[g])
            if (w) gtk_box_append(GTK_BOX(row), w);
        gtk_action_bar_pack_start(GTK_ACTION_BAR(bar), row);
    }
    gtk_action_bar_pack_start(GTK_ACTION_BAR(bar), status_label);

    GtkWidget *close_btn = icon_asset_close_button(_("Close the Organize bar"));
    g_signal_connect(close_btn, "clicked", G_CALLBACK(sClose), this);
    gtk_action_bar_pack_end(GTK_ACTION_BAR(bar), close_btn);
    GtkWidget *history_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_box_append(GTK_BOX(history_row), undo_btn);
    gtk_box_append(GTK_BOX(history_row), redo_btn);
    gtk_action_bar_pack_end(GTK_ACTION_BAR(bar), history_row);
}

GtkWidget *organize_bar_build(App *app) {
    OrganizeBar *ctrl = new OrganizeBar(app);
    app->organize_bar_ctrl = ctrl;
    gtk_widget_set_visible(ctrl->bar, FALSE);
    return ctrl->bar;
}

void organize_bar_refresh(App *app) {
    if (!app || app->ui_torn_down || !app->organize_bar_ctrl) return;
    app->organize_bar_ctrl->sync();

    if (GtkWidget *area = organize_view_canvas(app_active_tab(app))) gtk_widget_queue_draw(area);
}

static gboolean has_unsaved_non_plan_changes(Tab *tab) {
    return tab && (tab->annots.dirty || tab->forms.dirty);
}

struct OrganizeEnterRequest {
    App *app;
    int doc_id;
};

static void on_enter_answered(GObject *source, GAsyncResult *res, gpointer user_data) {
    OrganizeEnterRequest *req = static_cast<OrganizeEnterRequest *>(user_data);
    int choice = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), res, NULL);
    App *app = req->app;
    Tab *tab = app->tabByDocId(req->doc_id);
    delete req;
    if (!tab || choice != 1) {
        LOG_UI("user interaction: organize enter -> cancel, doc=%d", tab ? tab->doc_id : -1);
        return;
    }
    LOG_UI("user interaction: organize enter -> save and continue, doc=%d", tab->doc_id);

    tab->organize_after_save = TRUE;
    document_request_save(app, tab, TRUE);
}

void on_organize_bar_toggle_clicked(GtkButton *b, gpointer user_data) {
    (void)b;
    App *app = (App *)user_data;
    LOG_UI("user interaction: organize toolbar icon");
    Tab *tab = app_active_tab(app);

    if (toolbar_bars_active(app) != TOOLBAR_BAR_ORGANIZE && toolbar_bars_available(app, TOOLBAR_BAR_ORGANIZE)
        && has_unsaved_non_plan_changes(tab)) {

        toolbar_bars_sync(app);
        GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", _("The document has unsaved changes."));
        gtk_alert_dialog_set_detail(dialog, _("To organize the pages it must be saved first."));
        const char *buttons[] = { _("Cancel"), _("Save and continue"), NULL };
        gtk_alert_dialog_set_buttons(dialog, buttons);
        gtk_alert_dialog_set_cancel_button(dialog, 0);
        gtk_alert_dialog_set_default_button(dialog, 1);
        OrganizeEnterRequest *req = new OrganizeEnterRequest{ app, tab->doc_id };
        gtk_alert_dialog_choose(dialog, GTK_WINDOW(app->window), NULL, on_enter_answered, req);
        g_object_unref(dialog);
        return;
    }
    toolbar_bars_toggle(app, TOOLBAR_BAR_ORGANIZE);
}

void organize_bar_on_saved(App *app, Tab *tab, gboolean ok) {
    if (tab && tab->organize_leave_after_save) {

        tab->organize_leave_after_save = FALSE;
        if (ok && organize_view_active(tab)) {
            LOG_UI("organize: saved on leave, leaving the grid, doc=%d", tab->doc_id);
            if (app->activeTab() == tab) toolbar_bars_close(app, TOOLBAR_BAR_ORGANIZE);
            else organize_view_leave(tab);
        } else if (!ok) {
            LOG_UI("organize: save on leave did not reach the file, staying in the grid, doc=%d", tab->doc_id);
        }
    }
    if (!tab || !tab->organize_after_save) return;
    tab->organize_after_save = FALSE;
    if (!ok || app->activeTab() != tab || has_unsaved_non_plan_changes(tab)) return;
    LOG_UI("organize: saved before entering, opening the bar, doc=%d", tab->doc_id);
    toolbar_bars_open(app, TOOLBAR_BAR_ORGANIZE);
}

void organize_bar_cancel_after_save(Tab *tab) {
    if (tab) tab->organize_after_save = FALSE;
}

gboolean tab_can_organize(Tab *tab) {
    return tab && tab->doc_loaded && tab->format == DOC_FORMAT_PDF && tab->page_count > 0;
}

gboolean organize_bar_is_available(App *app, Tab *tab) {
    (void)app;
    return tab_can_organize(tab);
}

void organize_bar_sync_widgets(App *app) {
    organize_bar_refresh(app);
}

void organize_bar_on_opened(App *app) {
    Tab *tab = app_active_tab(app);
    if (!tab) return;
    tab->organize_after_save = FALSE;
    organize_view_enter(tab);
    organize_bar_refresh(app);
}

struct OrganizeLeaveRequest {
    App *app;
    int doc_id;
};

static void on_leave_answered(GObject *source, GAsyncResult *res, gpointer user_data) {
    OrganizeLeaveRequest *req = static_cast<OrganizeLeaveRequest *>(user_data);
    int choice = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), res, NULL);
    App *app = req->app;
    Tab *tab = app->tabByDocId(req->doc_id);
    delete req;
    if (!tab) return;
    if (choice == 2) {
        LOG_UI("user interaction: organize leave -> save, doc=%d", tab->doc_id);

        tab->organize_leave_after_save = TRUE;
        if (app->activeTab() == tab) toolbar_bars_open(app, TOOLBAR_BAR_ORGANIZE);
        document_request_save(app, tab, TRUE);
    } else if (choice == 1) {
        LOG_UI("user interaction: organize leave -> discard, doc=%d", tab->doc_id);
        organize_state_reset(tab);
        organize_view_leave(tab);
    } else {
        LOG_UI("user interaction: organize leave -> stay, doc=%d", tab->doc_id);

        if (app->activeTab() == tab) toolbar_bars_open(app, TOOLBAR_BAR_ORGANIZE);
        else organize_view_leave(tab);
    }
}

void organize_bar_on_closed(App *app) {
    Tab *tab = app_active_tab(app);
    if (!tab || !organize_view_active(tab)) return;

    tab->organize_leave_after_save = FALSE;

    if (!tab->doc_loaded || !organize_has_changes(tab)) {
        organize_view_leave(tab);
        return;
    }

    char *base = g_path_get_basename(tab->path);
    char msg[512];
    snprintf(msg, sizeof(msg), _("Save the page changes to \"%s\"?"), base);
    g_free(base);
    GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", msg);
    gtk_alert_dialog_set_detail(dialog,
        _("Outside the Organize bar the document is shown as it is on disk. "
          "Discard brings back the original pages."));
    const char *buttons[] = { _("Stay"), _("Discard"), _("Save"), NULL };
    gtk_alert_dialog_set_buttons(dialog, buttons);
    gtk_alert_dialog_set_cancel_button(dialog, 0);
    gtk_alert_dialog_set_default_button(dialog, 2);
    OrganizeLeaveRequest *req = new OrganizeLeaveRequest{ app, tab->doc_id };
    gtk_alert_dialog_choose(dialog, GTK_WINDOW(app->window), NULL, on_leave_answered, req);
    g_object_unref(dialog);
}
