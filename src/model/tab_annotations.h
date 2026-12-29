#ifndef PDFVIEWER_TAB_ANNOTATIONS_H
#define PDFVIEWER_TAB_ANNOTATIONS_H

#include <gtk/gtk.h>

#include "../core/types.h"

#ifdef __cplusplus
extern "C" {
#endif

Stroke *deep_copy_strokes(GPtrArray *strokes, int *out_count);
FormFieldEdit *deep_copy_field_edits(GPtrArray *field_edits, int *out_count);
TextMarkup *deep_copy_text_markups(GPtrArray *text_markups, int *out_count);
TextAnnot *deep_copy_text_annots(GPtrArray *text_annots, int *out_count);

void update_tab_dirty_marker(struct Tab *tab);

AnnotImage *annot_image_load_file(const char *path, int *out_w, int *out_h, GError **error);

void annot_selection_handle_positions(double x0, double y0, double x1, double y1, float rotation_rad,
                                       gboolean show_resize, gboolean show_rotate,
                                       double out[9][2], int *out_n);

const char *annot_selection_handle_cursor(int handle_index, float rotation_rad, int page_rotation);

double point_to_segment_dist(double px, double py, double ax, double ay, double bx, double by);

void on_pointer_motion(GtkEventControllerMotion *ctrl, double x, double y, gpointer user_data);
void on_select_begin(GtkGestureDrag *gesture, double x, double y, gpointer user_data);
void on_select_update(GtkGestureDrag *gesture, double offset_x, double offset_y, gpointer user_data);
void on_select_end(GtkGestureDrag *gesture, double offset_x, double offset_y, gpointer user_data);
void on_right_click(GtkGestureClick *gesture, int n_press, double x, double y, gpointer user_data);
void on_canvas_double_click(GtkGestureClick *gesture, int n_press, double x, double y, gpointer user_data);
void on_protected_mode_disable_clicked(GtkButton *button, gpointer user_data);

#ifdef __cplusplus
}
#endif

#endif
