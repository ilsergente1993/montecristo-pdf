#pragma once

#include <gtk/gtk.h>

static inline void editor_overlay_forget_tab(GtkWidget *w, gpointer tab) {
    g_signal_handlers_disconnect_by_data(w, tab);
    GListModel *controllers = gtk_widget_observe_controllers(w);
    for (guint i = 0, n = g_list_model_get_n_items(controllers); i < n; i++) {
        gpointer c = g_list_model_get_item(controllers, i);
        g_signal_handlers_disconnect_by_data(c, tab);
        g_object_unref(c);
    }
    g_object_unref(controllers);
    for (GtkWidget *child = gtk_widget_get_first_child(w); child; child = gtk_widget_get_next_sibling(child))
        editor_overlay_forget_tab(child, tab);
}

static inline void editor_overlay_idle(GSourceFunc fn, GtkWidget *w) {
    g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, fn, g_object_ref(w), g_object_unref);
}

static inline void editor_overlay_drop_focus(GtkWidget *w) {
    GtkRoot *root = gtk_widget_get_root(w);
    GtkWidget *focus = root ? gtk_root_get_focus(root) : NULL;
    if (focus && GTK_IS_WINDOW(root) && (focus == w || gtk_widget_is_ancestor(focus, w)))
        gtk_window_set_focus(GTK_WINDOW(root), NULL);
}

static inline gboolean editor_overlay_alive(GtkWidget *w) {
    return gtk_widget_get_root(w) != NULL && gtk_widget_get_visible(w);
}
