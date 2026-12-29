#pragma once
#include <gtk/gtk.h>

const int CHECK_GROUP_MAX = 5;

typedef struct {
    GtkWidget *all;
    GtkWidget *item[CHECK_GROUP_MAX];
    int n;
    gboolean syncing;
} CheckGroup;

static inline void check_group_all_toggled(GtkCheckButton *c, gpointer user_data) {
    CheckGroup *g = (CheckGroup *)user_data;
    if (g->syncing) return;
    g->syncing = TRUE;
    gtk_check_button_set_inconsistent(c, FALSE);
    for (int i = 0; i < g->n; i++)
        gtk_check_button_set_active(GTK_CHECK_BUTTON(g->item[i]), gtk_check_button_get_active(c));
    g->syncing = FALSE;
}

static inline void check_group_sync(CheckGroup *g) {
    int on = 0;
    for (int i = 0; i < g->n; i++) on += gtk_check_button_get_active(GTK_CHECK_BUTTON(g->item[i])) ? 1 : 0;
    g->syncing = TRUE;
    gtk_check_button_set_active(GTK_CHECK_BUTTON(g->all), g->n > 0 && on == g->n);
    gtk_check_button_set_inconsistent(GTK_CHECK_BUTTON(g->all), on > 0 && on < g->n);
    g->syncing = FALSE;
}

static inline void check_group_item_toggled(GtkCheckButton *, gpointer user_data) {
    CheckGroup *g = (CheckGroup *)user_data;
    if (!g->syncing) check_group_sync(g);
}

static inline void check_group_start(CheckGroup *g, GtkWidget *all) {
    g->all = all;
    g_signal_connect(all, "toggled", G_CALLBACK(check_group_all_toggled), g);
}

static inline void check_group_add(CheckGroup *g, GtkWidget *item) {
    g_assert(g->n < CHECK_GROUP_MAX);
    g->item[g->n++] = item;
    g_signal_connect(item, "toggled", G_CALLBACK(check_group_item_toggled), g);
    check_group_sync(g);
}
