#include "annot_bar.h"

#include <glib/gi18n.h>

#include <cmath>
#include <cstdio>

#include "../app/app_state.h"
#include "../core/tab_full.h"
#include "../core/job.h"
#include "../core/document_format.h"
#include "../model/tab_annotations.h"
#include "../model/tab_watermark.h"
#include "../ui/image_file_filter.h"
#include "../ui/icon_assets.h"
#include "../ui/markup_style_bar.h"
#include "../ui/toolbar_bars.h"
#include "../dialogs/watermark_dialog.h"
#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS
#include "../dialogs/link_dialog.h"
#endif

#ifdef ENABLE_HARDENING
#define LOG_UI(...) ((void)0)
#else
#define LOG_UI(...) app_log("UI", __VA_ARGS__)
#endif

enum {
    TOOL_NONE, TOOL_PEN, TOOL_HIGHLIGHT, TOOL_ERASER,
    TOOL_RECT, TOOL_ELLIPSE, TOOL_LINE, TOOL_ARROW,
    TOOL_POLYGON, TOOL_POLYLINE, TOOL_NOTE, TOOL_FREETEXT,
    TOOL_SELECT,
    TOOL_CLOUD,
};

struct ClearAnnotRequest {
    App *app;
    int doc_id;
};

static void on_clear_confirmed(GObject *source, GAsyncResult *res, gpointer user_data) {
    ClearAnnotRequest *req = static_cast<ClearAnnotRequest *>(user_data);
    GtkAlertDialog *dialog = GTK_ALERT_DIALOG(source);
    int choice = gtk_alert_dialog_choose_finish(dialog, res, NULL);
    if (choice == 1) {
        Tab *tab = app_tab_by_doc_id(req->app, req->doc_id);
        if (tab) {
            LOG_UI("user interaction: confirmed clear annotations, doc=%d", req->doc_id);
            annot_clear_all_strokes_and_redraw(tab);
        }
    } else {
        LOG_UI("user interaction: declined clearing annotations, doc=%d", req->doc_id);
    }
    delete req;
}

struct FlattenAnnotRequest {
    App *app;
    int doc_id;
};

static void on_flatten_confirmed(GObject *source, GAsyncResult *res, gpointer user_data) {
    FlattenAnnotRequest *req = static_cast<FlattenAnnotRequest *>(user_data);
    GtkAlertDialog *dialog = GTK_ALERT_DIALOG(source);
    int choice = gtk_alert_dialog_choose_finish(dialog, res, NULL);
    if (choice == 1) {
        Tab *tab = app_tab_by_doc_id(req->app, req->doc_id);
        if (tab) {
            LOG_UI("user interaction: confirmed flatten annotations, doc=%d", req->doc_id);
            document_flatten_annots(req->app, tab);
        }
    } else {
        LOG_UI("user interaction: declined flattening annotations, doc=%d", req->doc_id);
    }
    delete req;
}

struct ImageInsertRequest {
    App *app;
    int doc_id;
};

static void on_image_chosen(GObject *source, GAsyncResult *res, gpointer user_data) {
    ImageInsertRequest *req = static_cast<ImageInsertRequest *>(user_data);
    GError *error = NULL;
    GFile *file = gtk_file_dialog_open_finish(GTK_FILE_DIALOG(source), res, &error);
    Tab *tab = file ? app_tab_by_doc_id(req->app, req->doc_id) : NULL;
    if (tab) {
        char *path = g_file_get_path(file);
        int w = 0, h = 0;
        AnnotImage *img = path ? annot_image_load_file(path, &w, &h, &error) : NULL;
        if (img) {
            tab->insertImageAnnot(img, w, h);
            annot_image_unref(img);
        } else {
            LOG_UI("add image: cannot load %s: %s", path ? path : "(no local path)", error ? error->message : "?");
            GtkAlertDialog *alert = gtk_alert_dialog_new(_("Cannot open the image"));
            if (error) gtk_alert_dialog_set_detail(alert, error->message);
            GtkRoot *root = tab->ui.drawing_area ? gtk_widget_get_root(tab->ui.drawing_area) : NULL;
            gtk_alert_dialog_show(alert, GTK_IS_WINDOW(root) ? GTK_WINDOW(root) : NULL);
            g_object_unref(alert);
        }
        g_free(path);
    }
    g_clear_error(&error);
    if (file) g_object_unref(file);
    delete req;
}

static GtkWidget *toolbar_group(GtkWidget *const buttons[8]) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    for (int i = 0; i < 8 && buttons[i]; i++) gtk_box_append(GTK_BOX(box), buttons[i]);
    return box;
}

struct AnnotBar {
    App *app;
    GtkWidget *bar;
    GtkWidget *select_btn;
    GtkWidget *pen_btn, *highlight_btn, *eraser_btn;

    GtkWidget *rect_btn, *ellipse_btn, *line_btn, *arrow_btn;
    GtkWidget *polygon_btn, *cloud_btn, *polyline_btn, *note_btn, *freetext_btn;
    GtkWidget *link_btn = NULL;
    GtkWidget *image_btn;
    GtkWidget *custom_color_btn;
    GtkWidget *width_btn;
    GtkWidget *undo_btn, *redo_btn;
    GtkWidget *clear_btn;
    GtkWidget *watermark_btn;
    GtkWidget *flatten_btn;
    gboolean syncing = FALSE;

    explicit AnnotBar(App *app_) : app(app_) {

        bar = gtk_action_bar_new();
        gtk_widget_add_css_class(bar, "toolbar-bar");

        select_btn = icon_asset_toolbar_bar_toggle_button("annot-select",
            _("Select"));
        g_object_set_data(G_OBJECT(select_btn), "annot-tool", GINT_TO_POINTER(TOOL_SELECT));
        g_signal_connect(select_btn, "toggled", G_CALLBACK(sOnToolToggled), this);

        pen_btn = icon_asset_toolbar_bar_toggle_button("annot-pen", _("Pen (freehand stroke)"));
        highlight_btn = icon_asset_toolbar_bar_toggle_button("annot-highlight", _("Highlighter (translucent freehand stroke)"));
        eraser_btn = icon_asset_toolbar_bar_toggle_button("annot-eraser",
            _("Eraser (delete annotations)"));
        g_object_set_data(G_OBJECT(pen_btn), "annot-tool", GINT_TO_POINTER(TOOL_PEN));
        g_object_set_data(G_OBJECT(highlight_btn), "annot-tool", GINT_TO_POINTER(TOOL_HIGHLIGHT));
        g_object_set_data(G_OBJECT(eraser_btn), "annot-tool", GINT_TO_POINTER(TOOL_ERASER));
        g_signal_connect(pen_btn, "toggled", G_CALLBACK(sOnToolToggled), this);
        g_signal_connect(highlight_btn, "toggled", G_CALLBACK(sOnToolToggled), this);
        g_signal_connect(eraser_btn, "toggled", G_CALLBACK(sOnToolToggled), this);

        rect_btn = icon_asset_toolbar_bar_toggle_button("annot-rect", _("Rectangle"));
        ellipse_btn = icon_asset_toolbar_bar_toggle_button("annot-ellipse", _("Ellipse"));
        line_btn = icon_asset_toolbar_bar_toggle_button("annot-line", _("Line"));
        arrow_btn = icon_asset_toolbar_bar_toggle_button("annot-arrow", _("Arrow"));
        polygon_btn = icon_asset_toolbar_bar_toggle_button("annot-polygon", _("Polygon"));
        cloud_btn = icon_asset_toolbar_bar_toggle_button("annot-cloud", _("Cloud"));
        polyline_btn = icon_asset_toolbar_bar_toggle_button("annot-polyline", _("Polyline"));
        note_btn = icon_asset_toolbar_bar_toggle_button("annot-note", _("Sticky note"));
        freetext_btn = icon_asset_toolbar_bar_toggle_button("annot-freetext", _("Free text on the page"));
        GtkWidget *shape_buttons[] = { rect_btn, ellipse_btn, line_btn, arrow_btn,
                                        polygon_btn, cloud_btn, polyline_btn, note_btn, freetext_btn };
        int shape_tools[] = { TOOL_RECT, TOOL_ELLIPSE, TOOL_LINE, TOOL_ARROW,
                               TOOL_POLYGON, TOOL_CLOUD, TOOL_POLYLINE, TOOL_NOTE, TOOL_FREETEXT };
        for (guint i = 0; i < G_N_ELEMENTS(shape_buttons); i++) {
            g_object_set_data(G_OBJECT(shape_buttons[i]), "annot-tool", GINT_TO_POINTER(shape_tools[i]));
            g_signal_connect(shape_buttons[i], "toggled", G_CALLBACK(sOnToolToggled), this);
        }

        image_btn = icon_asset_toolbar_bar_button("annot-image", _("Add image"));
        g_signal_connect(image_btn, "clicked", G_CALLBACK(sOnImageClicked), this);

#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS

        link_btn = icon_asset_toolbar_bar_button("annot-link", _("Link (text that opens a web or e-mail address)"));
        g_signal_connect(link_btn, "clicked", G_CALLBACK(sOnLinkClicked), this);
#endif

        GtkColorDialog *color_dialog = gtk_color_dialog_new();
        gtk_color_dialog_set_title(color_dialog, _("Annotation color"));
        gtk_color_dialog_set_with_alpha(color_dialog, FALSE);
        custom_color_btn = gtk_color_dialog_button_new(color_dialog);
        gtk_widget_set_tooltip_text(custom_color_btn, _("Color"));
        g_signal_connect(custom_color_btn, "notify::rgba", G_CALLBACK(sOnCustomColorChosen), this);

        if (GtkWidget *inner = gtk_widget_get_first_child(custom_color_btn)) {
            gtk_widget_add_css_class(inner, "flat");
            if (GtkWidget *swatch = gtk_widget_get_first_child(inner)) {
                gtk_widget_set_size_request(swatch, 16, 16);
                gtk_widget_set_valign(swatch, GTK_ALIGN_CENTER);
            }
        }

        width_btn = ui_width_dropdown_new(MARKUP_WIDTH_DEFAULT_IDX, sOnWidthPicked, this);

        undo_btn = icon_asset_toolbar_bar_button("annot-undo", _("Undo (Ctrl+Z)"));
        g_signal_connect(undo_btn, "clicked", G_CALLBACK(sOnUndoClicked), this);

        redo_btn = icon_asset_toolbar_bar_button("annot-redo", _("Redo (Ctrl+Shift+Z / Ctrl+Y)"));
        g_signal_connect(redo_btn, "clicked", G_CALLBACK(sOnRedoClicked), this);

        watermark_btn = icon_asset_toolbar_bar_button("annot-watermark",
            _("Watermark (semi-transparent text on the pages)"));
        g_signal_connect(watermark_btn, "clicked", G_CALLBACK(sOnWatermarkClicked), this);

        clear_btn = icon_asset_toolbar_bar_button("annot-clear", _("Clear all annotations"));
        g_signal_connect(clear_btn, "clicked", G_CALLBACK(sOnClearClicked), this);

        flatten_btn = icon_asset_toolbar_bar_button("annot-flatten",
            _("Embed annotations into content (irreversible)"));
        g_signal_connect(flatten_btn, "clicked", G_CALLBACK(sOnFlattenClicked), this);

        GtkWidget *start_groups[][8] = {
            { select_btn, eraser_btn },
            { pen_btn, highlight_btn },
            { rect_btn, ellipse_btn, line_btn, arrow_btn, polygon_btn, cloud_btn, polyline_btn },
#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS
            { note_btn, freetext_btn, link_btn, image_btn, watermark_btn },
#else
            { note_btn, freetext_btn, image_btn, watermark_btn },
#endif
            { custom_color_btn, width_btn },
        };
        for (guint g = 0; g < G_N_ELEMENTS(start_groups); g++) {
            if (g > 0) gtk_action_bar_pack_start(GTK_ACTION_BAR(bar), gtk_separator_new(GTK_ORIENTATION_VERTICAL));
            gtk_action_bar_pack_start(GTK_ACTION_BAR(bar), toolbar_group(start_groups[g]));
        }

        GtkWidget *close_btn = icon_asset_close_button(_("Close the annotation bar (Ctrl+Shift+A)"));
        g_signal_connect(close_btn, "clicked", G_CALLBACK(sOnCloseClicked), this);
        gtk_action_bar_pack_end(GTK_ACTION_BAR(bar), close_btn);
        GtkWidget *end_groups[][8] = {
            { clear_btn, flatten_btn },
            { undo_btn, redo_btn },
        };
        for (guint g = 0; g < G_N_ELEMENTS(end_groups); g++) {
            gtk_action_bar_pack_end(GTK_ACTION_BAR(bar), toolbar_group(end_groups[g]));
            if (g + 1 < G_N_ELEMENTS(end_groups))
                gtk_action_bar_pack_end(GTK_ACTION_BAR(bar), gtk_separator_new(GTK_ORIENTATION_VERTICAL));
        }

        Tab *tab = app_active_tab(app);
        double rgb[3] = { ANNOT_PALETTE[0].r, ANNOT_PALETTE[0].g, ANNOT_PALETTE[0].b };
        if (tab) annot_color_get(tab, rgb);
        GdkRGBA initial_rgba = { (float)rgb[0], (float)rgb[1], (float)rgb[2], 1.0f };
        gtk_color_dialog_button_set_rgba(GTK_COLOR_DIALOG_BUTTON(custom_color_btn), &initial_rgba);
    }

    void toggleVisible() {
        toolbar_bars_toggle(app, TOOLBAR_BAR_ANNOT);
    }

    void dropTool(Tab *tab) {
        if (!tab || annot_tool_get(tab) == TOOL_NONE) return;
        annot_tool_set(tab, TOOL_NONE);

        gtk_widget_set_cursor_from_name(tab->ui.drawing_area, NULL);
        tab->last_cursor_name = NULL;
        gtk_widget_queue_draw(tab->ui.drawing_area);
        syncWidgets();
    }

    void syncWidgets() {
        Tab *tab = app_active_tab(app);
        gboolean can_annotate = tab && tab_can_annotate(tab);
        int tool = tab ? annot_tool_get(tab) : TOOL_NONE;

        syncing = TRUE;
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pen_btn), tool == TOOL_PEN);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(highlight_btn), tool == TOOL_HIGHLIGHT);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(eraser_btn), tool == TOOL_ERASER);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(rect_btn), tool == TOOL_RECT);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(ellipse_btn), tool == TOOL_ELLIPSE);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(line_btn), tool == TOOL_LINE);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(arrow_btn), tool == TOOL_ARROW);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(polygon_btn), tool == TOOL_POLYGON);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(cloud_btn), tool == TOOL_CLOUD);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(polyline_btn), tool == TOOL_POLYLINE);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(note_btn), tool == TOOL_NOTE);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(freetext_btn), tool == TOOL_FREETEXT);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(select_btn), tool == TOOL_SELECT);
        syncing = FALSE;

        double rgb[3] = { ANNOT_PALETTE[0].r, ANNOT_PALETTE[0].g, ANNOT_PALETTE[0].b };
        if (tab) annot_color_get(tab, rgb);

        g_signal_handlers_block_by_func(custom_color_btn, (gpointer)sOnCustomColorChosen, this);
        GdkRGBA gdk_rgba = { (float)rgb[0], (float)rgb[1], (float)rgb[2], 1.0f };
        gtk_color_dialog_button_set_rgba(GTK_COLOR_DIALOG_BUTTON(custom_color_btn), &gdk_rgba);
        g_signal_handlers_unblock_by_func(custom_color_btn, (gpointer)sOnCustomColorChosen, this);

        gtk_widget_set_sensitive(pen_btn, can_annotate);
        gtk_widget_set_sensitive(highlight_btn, can_annotate);
        gtk_widget_set_sensitive(eraser_btn, can_annotate);
        gtk_widget_set_sensitive(rect_btn, can_annotate);
        gtk_widget_set_sensitive(ellipse_btn, can_annotate);
        gtk_widget_set_sensitive(line_btn, can_annotate);
        gtk_widget_set_sensitive(arrow_btn, can_annotate);
        gtk_widget_set_sensitive(polygon_btn, can_annotate);
        gtk_widget_set_sensitive(cloud_btn, can_annotate);
        gtk_widget_set_sensitive(polyline_btn, can_annotate);
        gtk_widget_set_sensitive(note_btn, can_annotate);
        gtk_widget_set_sensitive(freetext_btn, can_annotate);
        gtk_widget_set_sensitive(custom_color_btn, can_annotate);
        gtk_widget_set_sensitive(image_btn, can_annotate);
        if (link_btn) gtk_widget_set_sensitive(link_btn, can_annotate);

        gtk_widget_set_sensitive(width_btn, can_annotate && tool != TOOL_HIGHLIGHT);
        if (tab) ui_width_dropdown_set(width_btn, tab->annots.markup_width_idx);
        gtk_widget_set_sensitive(select_btn, can_annotate);
        gtk_widget_set_sensitive(undo_btn, can_annotate && tab && tab->canUndo());
        gtk_widget_set_sensitive(redo_btn, can_annotate && tab && tab->canRedo());
        gtk_widget_set_sensitive(clear_btn, can_annotate && tab && annot_total_count(tab) > 0);
        gtk_widget_set_sensitive(watermark_btn, can_annotate);
        gtk_widget_set_sensitive(flatten_btn, can_annotate && tab && annot_has_flatten_candidate(tab));
    }

    void onToolToggled(GtkToggleButton *btn) {
        if (syncing) return;
        Tab *tab = app_active_tab(app);
        if (!tab) return;

        int clicked = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "annot-tool"));
        if (!gtk_toggle_button_get_active(btn)) {

            if (annot_tool_get(tab) == clicked) annot_tool_set(tab, TOOL_NONE);
            return;
        }

        annot_tool_set(tab, clicked);
        LOG_UI("user interaction: annotation tool -> %d, doc=%d", clicked, tab_doc_id(tab));
        syncWidgets();
    }

    void onCustomColorChosen() {
        Tab *tab = app_active_tab(app);
        if (!tab) return;
        const GdkRGBA *rgba = gtk_color_dialog_button_get_rgba(GTK_COLOR_DIALOG_BUTTON(custom_color_btn));
        annot_color_set(tab, rgba->red, rgba->green, rgba->blue);
        annot_selection_apply_style(tab, TRUE, FALSE);
        LOG_UI("user interaction: annotation color -> custom rgb(%.0f,%.0f,%.0f), doc=%d",
               rgba->red * 255, rgba->green * 255, rgba->blue * 255, tab_doc_id(tab));
        syncWidgets();
    }

    void onWidthPicked(int width_idx) {
        Tab *tab = app_active_tab(app);
        if (!tab) return;
        tab->annots.markup_width_idx = width_idx;
        annot_selection_apply_style(tab, FALSE, TRUE);
        LOG_UI("user interaction: annotation line width -> %gpt, doc=%d", MARKUP_WIDTHS[width_idx], tab_doc_id(tab));
    }

#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS
    void onLinkClicked() {
        Tab *tab = app_active_tab(app);
        if (!tab || !tab_can_annotate(tab)) return;
        LOG_UI("user interaction: add link - dialog opened, doc=%d", tab_doc_id(tab));
        GtkRoot *root = gtk_widget_get_root(bar);
        show_link_dialog(GTK_IS_WINDOW(root) ? GTK_WINDOW(root) : NULL, _("Add link"), NULL, NULL,
                         sOnLinkChosen, new ImageInsertRequest{ app, tab_doc_id(tab) },
                         [](gpointer p) { delete (ImageInsertRequest *)p; });
    }
    static void sOnLinkClicked(GtkButton *, gpointer user_data) {
        static_cast<AnnotBar *>(user_data)->onLinkClicked();
    }
    static void sOnLinkChosen(const char *text, const char *url, gpointer user_data) {
        ImageInsertRequest *req = static_cast<ImageInsertRequest *>(user_data);
        if (Tab *tab = app_tab_by_doc_id(req->app, req->doc_id)) annot_add_link(tab, text, url);
    }
#endif

    void onImageClicked() {
        Tab *tab = app_active_tab(app);
        if (!tab || !tab_can_annotate(tab)) return;
        GtkFileDialog *dialog = gtk_file_dialog_new();
        gtk_file_dialog_set_title(dialog, _("Add image"));
        GtkFileFilter *filter = gtk_file_filter_new();
        gtk_file_filter_set_name(filter, _("Images"));
        image_file_filter_add_pixbuf_formats(filter);
        GListStore *filters = g_list_store_new(GTK_TYPE_FILE_FILTER);
        g_list_store_append(filters, filter);
        gtk_file_dialog_set_filters(dialog, G_LIST_MODEL(filters));
        gtk_file_dialog_set_default_filter(dialog, filter);
        g_object_unref(filters);
        g_object_unref(filter);
        LOG_UI("user interaction: add image - file chooser opened, doc=%d", tab_doc_id(tab));
        GtkRoot *root = gtk_widget_get_root(bar);
        gtk_file_dialog_open(dialog, GTK_IS_WINDOW(root) ? GTK_WINDOW(root) : NULL, NULL, on_image_chosen,
                             new ImageInsertRequest{ app, tab_doc_id(tab) });
        g_object_unref(dialog);
    }

    void onUndoClicked() {
        Tab *tab = app_active_tab(app);
        if (tab) {
            LOG_UI("user interaction: annot bar undo");
            tab->undo();
        }
    }

    void onRedoClicked() {
        Tab *tab = app_active_tab(app);
        if (tab) {
            LOG_UI("user interaction: annot bar redo");
            tab->redo();
        }
    }

    void onClearClicked() {
        Tab *tab = app_active_tab(app);

        if (!tab || annot_total_count(tab) == 0) return;

        GtkAlertDialog *dialog = gtk_alert_dialog_new(_("Clear all annotations in this document?"));
        gtk_alert_dialog_set_detail(dialog, _("This also applies to annotations already saved in the PDF once \"Save\" has been pressed."));
        const char *buttons[] = { _("Cancel"), _("Clear"), NULL };
        gtk_alert_dialog_set_buttons(dialog, buttons);
        gtk_alert_dialog_set_cancel_button(dialog, 0);
        gtk_alert_dialog_set_default_button(dialog, 0);

        ClearAnnotRequest *req = new ClearAnnotRequest{ app, tab_doc_id(tab) };
        gtk_alert_dialog_choose(dialog, GTK_WINDOW(app_main_window(app)), NULL, on_clear_confirmed, req);
        g_object_unref(dialog);
    }

    void onFlattenClicked() {
        Tab *tab = app_active_tab(app);
        if (!tab || !annot_has_flatten_candidate(tab)) return;

        GtkAlertDialog *dialog = gtk_alert_dialog_new(_("Embed all annotations into the document's content?"));
        gtk_alert_dialog_set_detail(dialog,
            _("Irreversible operation: every stroke, note, free text, highlight, and watermark becomes a permanent "
            "part of the page, like the document's original text - it will no longer be possible to select, edit, "
            "or remove them individually in this or other apps."));
        const char *buttons[] = { _("Cancel"), _("Embed"), NULL };
        gtk_alert_dialog_set_buttons(dialog, buttons);
        gtk_alert_dialog_set_cancel_button(dialog, 0);
        gtk_alert_dialog_set_default_button(dialog, 0);

        FlattenAnnotRequest *req = new FlattenAnnotRequest{ app, tab_doc_id(tab) };
        gtk_alert_dialog_choose(dialog, GTK_WINDOW(app_main_window(app)), NULL, on_flatten_confirmed, req);
        g_object_unref(dialog);
    }

    void onWatermarkClicked() {
        Tab *tab = app_active_tab(app);
        if (!tab) return;
        LOG_UI("user interaction: open watermark dialog, doc=%d", tab_doc_id(tab));
        show_watermark_dialog(app, tab);
    }

    void onCloseClicked() {
        toolbar_bars_close(app, TOOLBAR_BAR_ANNOT);
    }

    static void sOnToolToggled(GtkToggleButton *btn, gpointer user_data) {
        static_cast<AnnotBar *>(user_data)->onToolToggled(btn);
    }
    static void sOnCustomColorChosen(GObject *, GParamSpec *, gpointer user_data) {
        static_cast<AnnotBar *>(user_data)->onCustomColorChosen();
    }
    static void sOnWidthPicked(int width_idx, gpointer user_data) {
        static_cast<AnnotBar *>(user_data)->onWidthPicked(width_idx);
    }
    static void sOnImageClicked(GtkButton *, gpointer user_data) {
        static_cast<AnnotBar *>(user_data)->onImageClicked();
    }
    static void sOnUndoClicked(GtkButton *, gpointer user_data) {
        static_cast<AnnotBar *>(user_data)->onUndoClicked();
    }
    static void sOnRedoClicked(GtkButton *, gpointer user_data) {
        static_cast<AnnotBar *>(user_data)->onRedoClicked();
    }
    static void sOnClearClicked(GtkButton *, gpointer user_data) {
        static_cast<AnnotBar *>(user_data)->onClearClicked();
    }
    static void sOnWatermarkClicked(GtkButton *, gpointer user_data) {
        static_cast<AnnotBar *>(user_data)->onWatermarkClicked();
    }
    static void sOnFlattenClicked(GtkButton *, gpointer user_data) {
        static_cast<AnnotBar *>(user_data)->onFlattenClicked();
    }
    static void sOnCloseClicked(GtkButton *, gpointer user_data) {
        static_cast<AnnotBar *>(user_data)->onCloseClicked();
    }
};

GtkWidget *annot_bar_build(App *app) {
    AnnotBar *ctrl = new AnnotBar(app);
    app_set_annot_bar_ctrl(app, ctrl);
    gtk_widget_set_visible(ctrl->bar, FALSE);
    return ctrl->bar;
}

void annot_bar_close(App *app) {
    toolbar_bars_close(app, TOOLBAR_BAR_ANNOT);
}

gboolean annot_bar_is_available(App *app, Tab *tab) {
    (void)app;
    return tab_can_annotate(tab);
}

void annot_bar_sync_widgets(App *app) {
    Tab *tab = app_active_tab(app);

    if (tab && !tab_can_annotate(tab) && annot_tool_get(tab) != TOOL_NONE) {
        annot_tool_set(tab, TOOL_NONE);
    }

    AnnotBar *ctrl = app_get_annot_bar_ctrl(app);
    if (ctrl) ctrl->syncWidgets();
}

void annot_bar_on_opened(App *app) {
    (void)app;
}

void annot_bar_on_closed(App *app) {
    AnnotBar *ctrl = app_get_annot_bar_ctrl(app);
    if (ctrl) ctrl->dropTool(app_active_tab(app));
}

void annot_bar_toggle_visible(App *app) {
    AnnotBar *ctrl = app_get_annot_bar_ctrl(app);
    if (!ctrl) return;
    ctrl->toggleVisible();
}

void on_annot_bar_toggle_clicked(GtkButton *b, gpointer user_data) {
    (void)b;
    annot_bar_toggle_visible((App *)user_data);
}

AnnotBar *app_get_annot_bar_ctrl(App *app) { return app->annot_bar_ctrl; }
void app_set_annot_bar_ctrl(App *app, AnnotBar *ctrl) { app->annot_bar_ctrl = ctrl; }
