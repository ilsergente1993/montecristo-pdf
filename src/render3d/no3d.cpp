#include "gl3d.h"

extern "C" {

Gl3DPanel *gl3d_panel_ensure(Tab *tab, Annot3DInfo *annot) {
    (void)tab; (void)annot;
    return nullptr;
}

void gl3d_panel_reposition(Gl3DPanel *panel, double x, double y, double w, double h) {
    (void)panel; (void)x; (void)y; (void)w; (void)h;
}

void gl3d_panel_free(Gl3DPanel *panel) { (void)panel; }

gboolean gl3d_panel_draws_model(Gl3DPanel *panel) { (void)panel; return FALSE; }

void gl3d_draw_panel_background(cairo_t *cr, double x, double y, double w, double h) {
    (void)cr; (void)x; (void)y; (void)w; (void)h;
}

void gl3d_draw_annot_background(cairo_t *cr, Annot3DInfo *a, double x, double y, double w, double h) {
    (void)cr; (void)a; (void)x; (void)y; (void)w; (void)h;
}

void gl3d_annot_apply_default_view(Annot3DInfo *a) { (void)a; }

void pdf3d_set_focus(int doc_id, int page_no) { (void)doc_id; (void)page_no; }

void gl3d_draw_grid(cairo_t *cr, Annot3DInfo *a, double ax, double ay, double aw, double ah) {
    (void)cr; (void)a; (void)ax; (void)ay; (void)aw; (void)ah;
}

void gl3d_draw_mesh_preview(cairo_t *cr, Annot3DInfo *a, double ax, double ay, double aw, double ah) {
    (void)cr; (void)a; (void)ax; (void)ay; (void)aw; (void)ah;
}

}
