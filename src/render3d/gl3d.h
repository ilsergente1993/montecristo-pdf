#ifndef GL3D_H
#define GL3D_H

#include <cairo.h>
#include "../core/types.h"

#ifdef __cplusplus
extern "C" {
#endif

Gl3DPanel *gl3d_panel_ensure(Tab *tab, Annot3DInfo *annot);

void gl3d_panel_reposition(Gl3DPanel *panel, double x, double y, double w, double h);

void gl3d_panel_free(Gl3DPanel *panel);

gboolean gl3d_panel_draws_model(Gl3DPanel *panel);

void gl3d_draw_panel_background(cairo_t *cr, double x, double y, double w, double h);

void gl3d_draw_annot_background(cairo_t *cr, Annot3DInfo *a, double x, double y, double w, double h);

void gl3d_annot_apply_default_view(Annot3DInfo *a);

void pdf3d_set_focus(int doc_id, int page_no);
void gl3d_draw_grid(cairo_t *cr, Annot3DInfo *a, double ax, double ay, double aw, double ah);
void gl3d_draw_mesh_preview(cairo_t *cr, Annot3DInfo *a, double ax, double ay, double aw, double ah);

GtkWidget *tab_get_canvas_fixed(Tab *tab);

gboolean tab_3d_annot_display_rect(Tab *tab, const Annot3DInfo *a, double out[4]);
gboolean tab_3d_annot_page_origin(Tab *tab, const Annot3DInfo *a, double *x, double *y);
void tab_resize_3d_annot(Tab *tab, Annot3DInfo *a, const double start[4], int corner,
                         double dx, double dy, double min_px);
void tab_reset_3d_annot_rect(Tab *tab, Annot3DInfo *a);

void trigger_export_3d(Tab *tab, Annot3DInfo *annot);

#ifdef __cplusplus
}
#endif

#endif
