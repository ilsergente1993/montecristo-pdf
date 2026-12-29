#include "toolbar.h"

#include <glib/gi18n.h>

#include "../core/types.h"
#include "../ui/gtk_helpers.h"
#include "../ui/icon_assets.h"

extern "C" {
void on_annot_bar_toggle_clicked(GtkButton *b, gpointer user_data);
void on_protect_bar_toggle_clicked(GtkButton *b, gpointer user_data);
void on_search_bar_toggle_clicked(GtkButton *b, gpointer user_data);
#ifdef PDFVIEWER_WITH_ORGANIZE
void on_organize_bar_toggle_clicked(GtkButton *b, gpointer user_data);
#endif
}

void open_search(App *app);

GtkWidget *build_toolbar_button(App *app) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_add_css_class(box, "linked");

    GtkWidget *protect_btn = icon_asset_toggle_button("ui-protect",
        _("Protect document (set/change/remove password)"));
    gtk_widget_remove_css_class(protect_btn, "flat");
    g_signal_connect(protect_btn, "clicked", G_CALLBACK(on_protect_bar_toggle_clicked), app);
    gtk_box_append(GTK_BOX(box), protect_btn);
    app->protect_toggle_btn = protect_btn;

#ifdef PDFVIEWER_WITH_ANNOTATIONS
    GtkWidget *annot_btn = icon_asset_toggle_button("ui-annotate",
        _("Annotations (pen, highlighter) - Ctrl+Shift+A"));
    gtk_widget_remove_css_class(annot_btn, "flat");
    g_signal_connect(annot_btn, "clicked", G_CALLBACK(on_annot_bar_toggle_clicked), app);
    gtk_box_append(GTK_BOX(box), annot_btn);
    app->annot_toggle_btn = annot_btn;
#else

#endif

    GtkWidget *search_btn = icon_asset_toggle_button("ui-search", _("Search the document (Ctrl+F)"));
    gtk_widget_remove_css_class(search_btn, "flat");
    g_signal_connect(search_btn, "clicked", G_CALLBACK(on_search_bar_toggle_clicked), app);
    gtk_box_append(GTK_BOX(box), search_btn);
    app->search_toggle_btn = search_btn;

#ifdef PDFVIEWER_WITH_ORGANIZE

    GtkWidget *organize_btn = icon_asset_toggle_button("ui-organize",
        _("Organize pages (rotate, delete, reorder, merge, export)"));
    gtk_widget_remove_css_class(organize_btn, "flat");
    g_signal_connect(organize_btn, "clicked", G_CALLBACK(on_organize_bar_toggle_clicked), app);
    gtk_box_append(GTK_BOX(box), organize_btn);
    app->organize_toggle_btn = organize_btn;
#endif

    app->toolbar_box = box;
    gtk_widget_set_sensitive(box, FALSE);

    return box;
}
