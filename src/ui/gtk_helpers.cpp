#include "gtk_helpers.h"

const char *ui_resolve_icon_name(const char *const *candidates, const char *fallback) {
    GtkIconTheme *theme = gtk_icon_theme_get_for_display(gdk_display_get_default());
    for (int i = 0; candidates[i]; i++) {
        if (gtk_icon_theme_has_icon(theme, candidates[i])) return candidates[i];
    }
    return fallback;
}

GtkWidget *ui_icon_button(const char *const *icon_candidates,
                          const char *fallback_label,
                          const char *tooltip) {
    const char *icon = ui_resolve_icon_name(icon_candidates, NULL);
    GtkWidget *btn = icon ? gtk_button_new_from_icon_name(icon) : gtk_button_new_with_label(fallback_label);
    gtk_widget_add_css_class(btn, "flat");
    gtk_widget_set_tooltip_text(btn, tooltip);
    return btn;
}

GtkWidget *ui_icon_toggle_button(const char *const *icon_candidates,
                                const char *fallback_label,
                                const char *tooltip) {
    GtkWidget *btn = gtk_toggle_button_new();
    const char *icon = ui_resolve_icon_name(icon_candidates, NULL);
    if (icon) gtk_button_set_icon_name(GTK_BUTTON(btn), icon);
    else gtk_button_set_label(GTK_BUTTON(btn), fallback_label);
    gtk_widget_add_css_class(btn, "flat");
    gtk_widget_set_tooltip_text(btn, tooltip);
    return btn;
}
