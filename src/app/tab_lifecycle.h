#ifndef PDFVIEWER_TAB_LIFECYCLE_H
#define PDFVIEWER_TAB_LIFECYCLE_H

#include <gtk/gtk.h>

struct App;

#ifdef __cplusplus
extern "C" {
#endif

void on_tab_close_clicked(GtkButton *b, gpointer user_data);
void on_pan_begin(GtkGestureDrag *gesture, double x, double y, gpointer user_data);
void on_pan_update(GtkGestureDrag *gesture, double offset_x, double offset_y, gpointer user_data);
void on_pan_end(GtkGestureDrag *gesture, double offset_x, double offset_y, gpointer user_data);
gboolean on_ctrl_scroll(GtkEventControllerScroll *controller, double dx, double dy, gpointer user_data);
void on_pinch_begin(GtkGesture *gesture, GdkEventSequence *sequence, gpointer user_data);
void on_pinch_scale_changed(GtkGestureZoom *gesture, double scale, gpointer user_data);
void on_pinch_end(GtkGesture *gesture, GdkEventSequence *sequence, gpointer user_data);

#define TAB_DROP_ARROW_W 10
#define TAB_DROP_ARROW_H 6

#define TAB_DROP_ARROW_LIFT 4

#define TAB_CHIP_GAP 2

#define TAB_DRAG_SURFACE_W 260
#define TAB_DRAG_SURFACE_H 170

void tab_strip_enable_reorder(struct App *app);

void sync_tab_buttons(struct App *app, int active_index);
void sync_window_title(struct App *app);

void on_switch_page(GtkNotebook *nb, GtkWidget *page, guint page_num, gpointer user_data);

void close_tab(struct App *app, struct Tab *tab);

gboolean tab_has_unsaved_changes(struct App *app, struct Tab *tab);

void close_tab_discard(struct App *app, struct Tab *tab);

void window_close_later(struct App *app, gboolean then_quit);

gboolean window_confirm_close(struct App *app, gboolean then_quit);

struct Tab *tab_lifecycle_discard_and_reload(struct App *app, struct Tab *tab);

void prompt_for_password(struct App *app, struct Tab *tab, gboolean wrong_password);

typedef void (*PasswordPromptDone)(struct App *app, const char *password, gpointer user_data);
void prompt_for_password_cb(struct App *app, const char *path, gboolean wrong_password,
                            PasswordPromptDone done, gpointer user_data);

void sync_search_ui(struct App *app);
void sync_settings_ui(struct App *app);

#ifdef __cplusplus
}
#endif

#endif
