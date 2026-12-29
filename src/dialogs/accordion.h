#pragma once
#include <gtk/gtk.h>

const int ACCORDION_MAX = 8;

typedef struct {
    GtkWidget *expander[ACCORDION_MAX];
    int n;
    int *open;
} Accordion;

static inline void accordion_changed(GObject *expander, GParamSpec *, gpointer user_data) {
    Accordion *a = (Accordion *)user_data;
    int idx = -1;
    for (int i = 0; i < a->n; i++)
        if (a->expander[i] == GTK_WIDGET(expander)) idx = i;
    if (idx < 0) return;
    if (gtk_expander_get_expanded(GTK_EXPANDER(expander))) {
        if (a->open) *a->open = idx;

        for (int i = 0; i < a->n; i++)
            if (i != idx) gtk_expander_set_expanded(GTK_EXPANDER(a->expander[i]), FALSE);
    } else if (a->open && *a->open == idx) {
        *a->open = -1;
    }
}

static inline void accordion_add(Accordion *a, GtkWidget *expander) {
    g_assert(a->n < ACCORDION_MAX);
    int idx = a->n;
    a->expander[a->n++] = expander;
    gtk_expander_set_expanded(GTK_EXPANDER(expander), a->open && *a->open == idx);
    g_signal_connect(expander, "notify::expanded", G_CALLBACK(accordion_changed), a);
}

static inline void accordion_open(Accordion *a, int idx) {
    if (idx >= 0 && idx < a->n) gtk_expander_set_expanded(GTK_EXPANDER(a->expander[idx]), TRUE);
}
