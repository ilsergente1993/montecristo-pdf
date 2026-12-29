#include "../ui/rich_text_view.h"
#include "canvas_view.h"

#include <cmath>
#include <algorithm>
#include <vector>

#include <glib/gi18n.h>

#include "../core/types.h"
#include "../core/tab_full.h"
#include "../core/document_format.h"
#include "../app/app_state.h"
#include "../model/tab_layout.h"
#include "../model/tab_annotations.h"
#include "../model/tab_watermark.h"
#include "../render3d/gl3d.h"
#include "../core/sig_display.h"
#include "../core/markup_quad_geom.h"
#include "../core/cloud_geom.h"
#include "../core/app_log.h"

static void rounded_rect_path(cairo_t *cr, double x, double y, double w, double h, double r) {
    if (r > w / 2.0) r = w / 2.0;
    if (r > h / 2.0) r = h / 2.0;
    if (r <= 0) {
        cairo_rectangle(cr, x, y, w, h);
        return;
    }
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -G_PI_2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, G_PI_2);
    cairo_arc(cr, x + r, y + h - r, r, G_PI_2, G_PI);
    cairo_arc(cr, x + r, y + r, r, G_PI, 3 * G_PI_2);
    cairo_close_path(cr);
}

static void apply_page_surface_transform(cairo_t *cr, Tab *tab, PageInfo *p, double x, cairo_surface_t *surf) {
    cairo_translate(cr, x, p->y_offset);

    double dw = p->w_px, dh = p->h_px;
    int delta = (tab->rotation - p->surface_rotation) & 3;

    double expected_w = (delta == 1 || delta == 3) ? dh : dw;
    double expected_h = (delta == 1 || delta == 3) ? dw : dh;
    double native_w = cairo_image_surface_get_width(surf);
    double native_h = cairo_image_surface_get_height(surf);
    if (native_w <= 0 || native_h <= 0) return;
    double sx = p->surface_zoom > 0 ? tab->zoom / p->surface_zoom : 1.0, sy = sx;

    if (fabs(native_w * sx - expected_w) > 2.0 * sx || fabs(native_h * sy - expected_h) > 2.0 * sy) {
        sx = expected_w / native_w;
        sy = expected_h / native_h;
    }
    const double sw = native_w * sx, sh = native_h * sy;
    if (delta != 0) {
        cairo_matrix_t m;
        switch (delta) {
            case 1: cairo_matrix_init(&m, 0, 1, -1, 0, sh, 0); break;
            case 2: cairo_matrix_init(&m, -1, 0, 0, -1, sw, sh); break;
            default: cairo_matrix_init(&m, 0, -1, 1, 0, 0, sw); break;
        }
        cairo_transform(cr, &m);
    }
    cairo_scale(cr, sx, sy);
}

template <typename Map>
static gboolean stroke_cloud_path(cairo_t *cr, const Stroke *s, const TabAnnotEdit *building, Map map) {
    std::vector<double> xy((const double *)s->pts, (const double *)s->pts + 2 * s->n_pts);
    if (building) {
        double ax = s->pts[0].x, ay = s->pts[0].y, bx = building->poly_cursor_x, by = building->poly_cursor_y;
        if (fabs(bx - ax) < 0.5 || fabs(by - ay) < 0.5) return FALSE;
        xy = { ax, ay, bx, ay, bx, by, ax, by };
    }
    struct Ctx { cairo_t *cr; Map *map; } ctx = { cr, &map };
    CloudEmit emit = [](void *user, int is_move, const double *p) {
        Ctx *c = (Ctx *)user;
        double q[6];
        for (int k = 0; k < (is_move ? 1 : 3); k++) (*c->map)(p[2 * k], p[2 * k + 1], &q[2 * k], &q[2 * k + 1]);
        if (is_move) cairo_move_to(c->cr, q[0], q[1]);
        else cairo_curve_to(c->cr, q[0], q[1], q[2], q[3], q[4], q[5]);
    };
    return cloud_polygon_path(xy.data(), (int)(xy.size() / 2), s->width_pt, s->cloud, emit, &ctx) != 0;
}

static void draw_group_selection(cairo_t *cr, Tab *tab, const PageInfo *p, double x, int page_index) {
    auto to_screen = [&](double px, double py, double *sx, double *sy) {
        double rxp, ryp;
        rotate_page_point(tab->rotation, p->w_pt, p->h_pt, px, py, &rxp, &ryp);
        *sx = x + rxp * tab->zoom;
        *sy = p->y_offset + ryp * tab->zoom;
    };
    auto outline = [&](double x0, double y0, double x1, double y1, float rot) {
        double cx = (x0 + x1) / 2.0, cy = (y0 + y1) / 2.0, hw = (x1 - x0) / 2.0, hh = (y1 - y0) / 2.0;
        double c = cos(rot), s = sin(rot);
        static const double local[4][2] = { {-1,-1}, {1,-1}, {1,1}, {-1,1} };
        for (int k = 0; k < 4; k++) {
            double lx = local[k][0] * hw, ly = local[k][1] * hh, sx, sy;
            to_screen(cx + lx * c - ly * s, cy + lx * s + ly * c, &sx, &sy);
            if (k == 0) cairo_move_to(cr, sx, sy); else cairo_line_to(cr, sx, sy);
        }
        cairo_close_path(cr);
    };
    cairo_save(cr);
    double dash[2] = { 4.0, 3.0 };
    cairo_set_dash(cr, dash, 2, 0);
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 0.15, 0.45, 0.95, 0.75);
    for (int i = 0; i < tab->annot_select.n; i++) {
        double x0, y0, x1, y1; float rot; int pg;
        if (!tab->annotRefGeometry((SelectedAnnotKind)tab->annot_select.refs[i].kind, tab->annot_select.refs[i].index,
                                   &x0, &y0, &x1, &y1, &rot, &pg) || pg != page_index) continue;
        outline(x0, y0, x1, y1, rot);
        cairo_stroke(cr);
    }
    double gx0, gy0, gx1, gy1; int gp;
    if (tab->selectionBBox(&gx0, &gy0, &gx1, &gy1, &gp) && gp == page_index) {
        cairo_set_line_width(cr, 1.5);
        cairo_set_source_rgba(cr, 0.15, 0.45, 0.95, 0.95);
        outline(gx0, gy0, gx1, gy1, 0.0f);
        cairo_stroke(cr);
    }
    cairo_restore(cr);
}

static void draw_marquee(cairo_t *cr, Tab *tab, const PageInfo *p, double x) {
    double c[4][2] = { { tab->annot_select.marquee_x0, tab->annot_select.marquee_y0 }, { tab->annot_select.marquee_x1, tab->annot_select.marquee_y0 },
                       { tab->annot_select.marquee_x1, tab->annot_select.marquee_y1 }, { tab->annot_select.marquee_x0, tab->annot_select.marquee_y1 } };
    cairo_save(cr);
    for (int k = 0; k < 4; k++) {
        double rxp, ryp;
        rotate_page_point(tab->rotation, p->w_pt, p->h_pt, c[k][0], c[k][1], &rxp, &ryp);
        double sx = x + rxp * tab->zoom, sy = p->y_offset + ryp * tab->zoom;
        if (k == 0) cairo_move_to(cr, sx, sy); else cairo_line_to(cr, sx, sy);
    }
    cairo_close_path(cr);
    cairo_set_source_rgba(cr, 0.15, 0.45, 0.95, 0.12);
    cairo_fill_preserve(cr);
    double dash[2] = { 4.0, 3.0 };
    cairo_set_dash(cr, dash, 2, 0);
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 0.15, 0.45, 0.95, 0.9);
    cairo_stroke(cr);
    cairo_restore(cr);
}

struct SlowDrawLog {
    gint64 t0 = g_get_monotonic_time();
    int doc_id;
    explicit SlowDrawLog(int doc) : doc_id(doc) {}
    ~SlowDrawLog() {
        double ms = (g_get_monotonic_time() - t0) / 1000.0;
        if (ms > 25.0) LOG_UI("slow on_draw: doc=%d %.1f ms", doc_id, ms);
    }
};

static bool annot3d_is_loading(const Annot3DInfo *a) {
    return a->data && !a->mesh_error && a->mesh_vertex_count == 0;
}

static gboolean load3d_tick(GtkWidget *w, GdkFrameClock *, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    const gint64 now = g_get_monotonic_time();
    if (now - tab->ui.load3d_tick_us < 100 * 1000) return G_SOURCE_CONTINUE;
    tab->ui.load3d_tick_us = now;
    bool any = false;
    if (tab->pages && gtk_widget_get_mapped(w)) {
        for (int i = 0; i < tab->page_count && !any; i++)
            for (int k = 0; k < tab->pages[i].annot3d_count && !any; k++)
                any = annot3d_is_loading(&tab->pages[i].annots3d[k]);
    }
    if (!any) {
        tab->ui.load3d_tick_id = 0;
        return G_SOURCE_REMOVE;
    }
    gtk_widget_queue_draw(w);
    return G_SOURCE_CONTINUE;
}

static void draw_3d_loading(cairo_t *cr, Tab *tab, Annot3DInfo *a, double ax, double ay, double aw, double ah) {
    const gint64 now = g_get_monotonic_time();
    if (a->load_shown_us == 0) {
        a->load_shown_us = now;
        LOG_UI("3D: loading indicator shown, doc=%d (%.0fx%.0f px)", tab->doc_id, aw, ah);
    }
    if (!tab->ui.load3d_tick_id)
        tab->ui.load3d_tick_id = gtk_widget_add_tick_callback(tab->ui.drawing_area, load3d_tick, tab, NULL);

    const double cx = ax + aw / 2.0, cy = ay + ah / 2.0;
    const double r = fmax(4.0, fmin(11.0, ah / 8.0));
    const double spin_cy = cy - r - 2;
    const double phase = (double)(now / 1000 % 900) / 900.0 * 2.0 * M_PI;
    cairo_set_line_width(cr, fmax(2.0, r / 4.0));
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_source_rgba(cr, 0.25, 0.30, 0.40, 0.22);
    cairo_arc(cr, cx, spin_cy, r, 0, 2.0 * M_PI);
    cairo_stroke(cr);
    cairo_set_source_rgb(cr, 0.25, 0.30, 0.40);
    cairo_arc(cr, cx, spin_cy, r, phase, phase + M_PI * 0.6);
    cairo_stroke(cr);

    char text[128];
    const int secs = (int)((now - a->load_shown_us) / 1000000);
    if (secs >= 3) snprintf(text, sizeof(text), _("Loading 3D model... (%d s)"), secs);
    else snprintf(text, sizeof(text), "%s", _("Loading 3D model..."));
    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 12);
    cairo_text_extents_t ext;
    cairo_text_extents(cr, text, &ext);
    cairo_move_to(cr, cx - ext.width / 2.0 - ext.x_bearing, cy + r + 14);
    cairo_show_text(cr, text);
}

static void draw_3d_annots_of_page(cairo_t *cr, Tab *tab, int i) {
    PageInfo *p = &tab->pages[i];

    for (int k = 0; k < p->annot3d_count; k++) {
        Annot3DInfo *a = &p->annots3d[k];

        double ax, ay, aw, ah;
        tab->get3DAnnotCanvasRect(i, a, &ax, &ay, &aw, &ah);

        cairo_save(cr);

        gl3d_draw_annot_background(cr, a, ax, ay, aw, ah);

        cairo_rectangle(cr, ax, ay, aw, ah);
        cairo_clip(cr);

        if (a->mesh_vertex_count > 0 &&
            (a->mesh_triangle_count > 0 || a->mesh_point_count > 0 || a->mesh_line_count > 0)) {
            gl3d_draw_grid(cr, a, ax, ay, aw, ah);

            if (!gl3d_panel_draws_model(a->gl3d_panel)) gl3d_draw_mesh_preview(cr, a, ax, ay, aw, ah);

        } else if (annot3d_is_loading(a)) {
            draw_3d_loading(cr, tab, a, ax, ay, aw, ah);
        } else {
            cairo_set_source_rgb(cr, 0.25, 0.30, 0.40);
            cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
            cairo_set_font_size(cr, 13);
            const char *title = _("3D Model");
            cairo_text_extents_t ext;
            cairo_text_extents(cr, title, &ext);
            cairo_move_to(cr, ax + (aw - ext.width) / 2.0, ay + ah / 2.0 - 6);
            cairo_show_text(cr, title);

            cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
            cairo_set_font_size(cr, 11);

            char detail[512];
            if (a->mesh_error) {
                snprintf(detail, sizeof(detail), "%s", a->mesh_error);
            } else {

                snprintf(detail, sizeof(detail), "%s", _("content not available"));
            }

            double avail = aw - 16;
            cairo_text_extents(cr, detail, &ext);
            if (ext.width > avail && avail > 0) {
                size_t n = strlen(detail);
                while (n > 1) {

                    n--;
                    while (n > 1 && ((unsigned char)detail[n] & 0xC0) == 0x80) n--;
                    char probe[512];
                    snprintf(probe, sizeof(probe), "%.*s...", (int)n, detail);
                    cairo_text_extents(cr, probe, &ext);
                    if (ext.width <= avail) { memcpy(detail, probe, strlen(probe) + 1); break; }
                }
            }
            cairo_text_extents(cr, detail, &ext);
            cairo_move_to(cr, ax + (aw - ext.width) / 2.0, ay + ah / 2.0 + 10);
            cairo_show_text(cr, detail);

            if (a->mesh_error) {
                const char *hint = _("click for details");
                cairo_set_font_size(cr, 10);
                cairo_set_source_rgb(cr, 0.45, 0.48, 0.56);
                cairo_text_extents(cr, hint, &ext);
                cairo_move_to(cr, ax + (aw - ext.width) / 2.0, ay + ah / 2.0 + 26);
                cairo_show_text(cr, hint);
            }
        }
        cairo_restore(cr);
    }
}

void on_draw(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer user_data) {
    (void)area; (void)width; (void)height;
    Tab *tab = (Tab *)user_data;
    if (!tab->doc_loaded || !tab->pages) return;
    SlowDrawLog slow_draw_log(tab->doc_id);

    double clip_x1, clip_y1, clip_x2, clip_y2;
    cairo_clip_extents(cr, &clip_x1, &clip_y1, &clip_x2, &clip_y2);

    double vis_y1 = clip_y1;
    double vis_y2 = clip_y2;
    if (tab->ui.scrolled) {
        GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));
        if (vadj) {
            double page_size = gtk_adjustment_get_page_size(vadj);
            if (page_size > 0) {
                double scroll_y = gtk_adjustment_get_value(vadj);
                double margin_y = fmax(400.0, page_size);
                vis_y1 = fmax(clip_y1, scroll_y - margin_y);
                vis_y2 = fmin(clip_y2, scroll_y + page_size + margin_y);
            }
        }
    }

    int start_page = 0;
    int end_page = tab->page_count - 1;
    if (tab->layout.continuous_mode) {
        start_page = tab->pageAtY(vis_y1);
        if (tab->layout.dual_mode) start_page = (start_page / 2) * 2;
        end_page = tab->pageAtY(vis_y2);
        if (tab->layout.dual_mode) end_page = std::min(tab->page_count - 1, end_page + 1);
    }

    {
        static gint64 last_log_us = 0;
        gint64 now_us = g_get_monotonic_time();
        if (now_us - last_log_us > 250000) {
            last_log_us = now_us;
            [[maybe_unused]] int with_surface = 0, placeholder = 0;
            for (int i = start_page; i <= end_page && i < tab->page_count; i++) {
                if (tab->pages[i].surface) with_surface++; else placeholder++;
            }
            [[maybe_unused]] GtkAdjustment *dv = tab->ui.scrolled ? gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled)) : NULL;
            LOG_UI("draw: doc=%d scroll=%.0f/%.0f page_size=%.0f vis=%.0f..%.0f pages=%d..%d surface=%d placeholder=%d zoom=%.3f gen=%u",
                   tab->doc_id, dv ? gtk_adjustment_get_value(dv) : -1.0, dv ? gtk_adjustment_get_upper(dv) : -1.0,
                   dv ? gtk_adjustment_get_page_size(dv) : -1.0, vis_y1, vis_y2, start_page, end_page, with_surface,
                   placeholder, tab->zoom, tab->generation);
        }
    }

    const int flight_page = tab->moveFlightPage();
    for (int pass = 0; pass < (flight_page >= 0 ? 2 : 1); pass++) {
    const gboolean flight_pass = pass == 1;
    const int first_i = flight_pass ? flight_page : start_page;
    const int last_i = flight_pass ? flight_page : end_page;
    for (int i = first_i; i <= last_i && i < tab->page_count; i++) {
        PageInfo *p = &tab->pages[i];
        if (!flight_pass && (p->y_offset + p->h_px < vis_y1 || p->y_offset > vis_y2)) continue;

        double x = p->x_offset;
        if (flight_pass) {

        } else if (p->surface) {
            cairo_save(cr);
            apply_page_surface_transform(cr, tab, p, x, p->surface);
            cairo_set_source_surface(cr, p->surface, 0, 0);

            cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_BILINEAR);
            cairo_paint(cr);
            cairo_restore(cr);
        } else {

            cairo_save(cr);
            cairo_set_source_rgb(cr, 0.88, 0.88, 0.88);
            cairo_rectangle(cr, x, p->y_offset, p->w_px, p->h_px);
            cairo_fill(cr);
            cairo_restore(cr);
        }

        if (!flight_pass && i == tab->forms.editor_page && tab->forms.editor_index >= 0 &&
            tab->forms.editor_index < p->form_field_count) {
            FormFieldInfo *ef = &p->form_fields[tab->forms.editor_index];
            double erx0, ery0, erx1, ery1;
            rotate_page_rect(tab->rotation, p->w_pt, p->h_pt, ef->x0, ef->y0, ef->x1, ef->y1, &erx0, &ery0, &erx1, &ery1);
            cairo_save(cr);
            cairo_set_source_rgb(cr, 1, 1, 1);
            cairo_rectangle(cr, x + erx0 * tab->zoom, p->y_offset + ery0 * tab->zoom,
                             (erx1 - erx0) * tab->zoom, (ery1 - ery0) * tab->zoom);
            cairo_fill(cr);
            cairo_restore(cr);
        }

        for (guint k = 0; k < tab->annots.strokes->len; k++) {
            Stroke *s = (Stroke *)g_ptr_array_index(tab->annots.strokes, k);
            gboolean building = tab->annots.poly_building && k + 1 == tab->annots.strokes->len;
            if (s->page_no != i || (s->n_pts < 2 && !building)) continue;

            if (flight_page == i && tab->isAnnotSelected(SEL_ANNOT_STROKE, (int)k) != flight_pass) continue;

            if (s->from_pdf && !s->dirty) continue;

            double rot = s->rotation;
            double rot_cx = 0, rot_cy = 0;
            if (rot != 0.0f) {
                double minx = s->pts[0].x, maxx = minx, miny = s->pts[0].y, maxy = miny;
                for (int pi = 1; pi < s->n_pts; pi++) {
                    minx = fmin(minx, s->pts[pi].x); maxx = fmax(maxx, s->pts[pi].x);
                    miny = fmin(miny, s->pts[pi].y); maxy = fmax(maxy, s->pts[pi].y);
                }
                rot_cx = (minx + maxx) / 2.0; rot_cy = (miny + maxy) / 2.0;
            }
            auto stroke_to_screen = [&](double px, double py, double *sx, double *sy) {
                if (rot != 0.0f) {
                    double dx = px - rot_cx, dy = py - rot_cy;
                    double c = cos(rot), sn = sin(rot);
                    px = rot_cx + dx * c - dy * sn;
                    py = rot_cy + dx * sn + dy * c;
                }
                double rx, ry;
                rotate_page_point(tab->rotation, p->w_pt, p->h_pt, px, py, &rx, &ry);
                *sx = x + rx * tab->zoom;
                *sy = p->y_offset + ry * tab->zoom;
            };

            auto plain_to_screen = [&](double px, double py, double *sx, double *sy) {
                double rx, ry;
                rotate_page_point(tab->rotation, p->w_pt, p->h_pt, px, py, &rx, &ry);
                *sx = x + rx * tab->zoom;
                *sy = p->y_offset + ry * tab->zoom;
            };
            cairo_save(cr);
            if (s->is_highlight) {
                cairo_set_operator(cr, CAIRO_OPERATOR_MULTIPLY);
                cairo_set_source_rgba(cr, s->color[0], s->color[1], s->color[2], 0.55);
            } else {
                cairo_set_source_rgba(cr, s->color[0], s->color[1], s->color[2], 1.0);
            }
            cairo_set_line_width(cr, s->width_pt * tab->zoom);
            cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
            cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);

            if (s->shape == ANNOT_SHAPE_RECT) {
                double sx0, sy0, sx1, sy1;
                plain_to_screen(s->pts[0].x, s->pts[0].y, &sx0, &sy0);
                plain_to_screen(s->pts[1].x, s->pts[1].y, &sx1, &sy1);
                if (rot != 0.0f) {
                    double cx = (sx0 + sx1) / 2.0, cy = (sy0 + sy1) / 2.0;
                    cairo_translate(cr, cx, cy);
                    cairo_rotate(cr, rot);
                    cairo_translate(cr, -cx, -cy);
                }
                cairo_rectangle(cr, fmin(sx0, sx1), fmin(sy0, sy1), fabs(sx1 - sx0), fabs(sy1 - sy0));
                cairo_stroke(cr);
            } else if (s->shape == ANNOT_SHAPE_ELLIPSE) {
                double sx0, sy0, sx1, sy1;
                plain_to_screen(s->pts[0].x, s->pts[0].y, &sx0, &sy0);
                plain_to_screen(s->pts[1].x, s->pts[1].y, &sx1, &sy1);
                double cx = (sx0 + sx1) / 2.0, cy = (sy0 + sy1) / 2.0;
                double rxr = fabs(sx1 - sx0) / 2.0, ryr = fabs(sy1 - sy0) / 2.0;
                if (rxr > 0.01 && ryr > 0.01) {

                    cairo_save(cr);
                    cairo_translate(cr, cx, cy);
                    if (rot != 0.0f) cairo_rotate(cr, rot);
                    cairo_scale(cr, rxr, ryr);
                    cairo_arc(cr, 0, 0, 1.0, 0, 2 * G_PI);
                    cairo_restore(cr);
                    cairo_stroke(cr);
                }
            } else if (s->shape == ANNOT_SHAPE_LINE || s->shape == ANNOT_SHAPE_ARROW) {
                double sx0, sy0, sx1, sy1;
                stroke_to_screen(s->pts[0].x, s->pts[0].y, &sx0, &sy0);
                stroke_to_screen(s->pts[1].x, s->pts[1].y, &sx1, &sy1);
                cairo_move_to(cr, sx0, sy0);
                cairo_line_to(cr, sx1, sy1);
                cairo_stroke(cr);
                if (s->shape == ANNOT_SHAPE_ARROW) {

                    double r = fmax(1.0, s->width_pt) * tab->zoom;
                    double len = hypot(sx1 - sx0, sy1 - sy0);
                    if (len > 0) {
                        double ux = (sx0 - sx1) / len, uy = (sy0 - sy1) / len;
                        double ax = sx1 + 8.8 * r * ux - 4.5 * r * uy, ay = sy1 + 8.8 * r * uy + 4.5 * r * ux;
                        double bx = sx1 + 8.8 * r * ux + 4.5 * r * uy, by = sy1 + 8.8 * r * uy - 4.5 * r * ux;

                        cairo_set_line_join(cr, CAIRO_LINE_JOIN_MITER);
                        cairo_move_to(cr, ax, ay);
                        cairo_line_to(cr, sx1, sy1);
                        cairo_line_to(cr, bx, by);
                        cairo_close_path(cr);
                        cairo_stroke(cr);
                        cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
                    }
                }
            } else if (s->cloud > 0 && (building || s->n_pts >= 3) &&
                       stroke_cloud_path(cr, s, building ? &tab->annots : NULL, stroke_to_screen)) {

                cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
                cairo_set_line_join(cr, CAIRO_LINE_JOIN_BEVEL);
                cairo_stroke(cr);
            } else {

                double sx, sy;
                stroke_to_screen(s->pts[0].x, s->pts[0].y, &sx, &sy);
                cairo_move_to(cr, sx, sy);
                for (int m = 1; m < s->n_pts; m++) {
                    stroke_to_screen(s->pts[m].x, s->pts[m].y, &sx, &sy);
                    cairo_line_to(cr, sx, sy);
                }
                if (building) {

                    stroke_to_screen(tab->annots.poly_cursor_x, tab->annots.poly_cursor_y, &sx, &sy);
                    cairo_line_to(cr, sx, sy);
                }
                if (s->shape == ANNOT_SHAPE_POLYGON) cairo_close_path(cr);
                cairo_stroke(cr);
                if (building && s->shape == ANNOT_SHAPE_POLYGON) {

                    stroke_to_screen(s->pts[0].x, s->pts[0].y, &sx, &sy);
                    cairo_arc(cr, sx, sy, 4.0, 0, 2 * G_PI);
                    cairo_stroke(cr);
                }
            }
            cairo_restore(cr);
        }

        for (guint k = 0; k < tab->annots.text_markups->len; k++) {
            TextMarkup *m = (TextMarkup *)g_ptr_array_index(tab->annots.text_markups, k);
            if (m->page_no != i || flight_pass) continue;
            if (m->from_pdf && !m->dirty) continue;
            cairo_save(cr);
            for (int q = 0; q < m->n_quads; q++) {
                double *r = &m->quads[q * 4];
                double sx0, sy0, sx1, sy1;
                double rx0, ry0, rx1, ry1;
                rotate_page_rect(tab->rotation, p->w_pt, p->h_pt, r[0], r[1], r[2], r[3], &rx0, &ry0, &rx1, &ry1);
                sx0 = x + rx0 * tab->zoom; sy0 = p->y_offset + ry0 * tab->zoom;
                sx1 = x + rx1 * tab->zoom; sy1 = p->y_offset + ry1 * tab->zoom;

                gboolean row_skewed = FALSE;
                if (tab->annots.skew_quads->len > 0) {
                    const MarkupSkewQuad *sk = markup_skew_find((const MarkupSkewQuad *)tab->annots.skew_quads->data,
                                                                (int)tab->annots.skew_quads->len, i, r);
                    double sc[8], lw, lh, fm[6];
                    if (sk) {
                        for (int c = 0; c < 4; c++) {
                            double rpx, rpy;
                            rotate_page_point(tab->rotation, p->w_pt, p->h_pt, sk->c[c * 2], sk->c[c * 2 + 1], &rpx, &rpy);
                            sc[c * 2] = x + rpx * tab->zoom;
                            sc[c * 2 + 1] = p->y_offset + rpy * tab->zoom;
                        }
                        if (markup_quad_frame(sc, &lw, &lh, fm)) {
                            row_skewed = TRUE;
                            cairo_save(cr);
                            cairo_matrix_t mt;
                            cairo_matrix_init(&mt, fm[0], fm[1], fm[2], fm[3], fm[4], fm[5]);
                            cairo_transform(cr, &mt);
                            sx0 = 0; sy0 = 0; sx1 = lw; sy1 = lh;
                        }
                    }
                }
                if (m->kind == TEXT_MARKUP_HIGHLIGHT) {
                    cairo_set_operator(cr, CAIRO_OPERATOR_MULTIPLY);
                    cairo_set_source_rgba(cr, m->color[0], m->color[1], m->color[2], TEXT_MARKUP_HIGHLIGHT_ALPHA);

                    double hx0 = fmin(sx0, sx1), hy0 = fmin(sy0, sy1);
                    double hw = fabs(sx1 - sx0), hh = fabs(sy1 - sy0);
                    double rad = text_markup_highlight_radius(hw / tab->zoom, hh / tab->zoom) * tab->zoom;
                    cairo_new_sub_path(cr);
                    cairo_arc(cr, hx0 + hw - rad, hy0 + rad, rad, -G_PI / 2, 0);
                    cairo_arc(cr, hx0 + hw - rad, hy0 + hh - rad, rad, 0, G_PI / 2);
                    cairo_arc(cr, hx0 + rad, hy0 + hh - rad, rad, G_PI / 2, G_PI);
                    cairo_arc(cr, hx0 + rad, hy0 + rad, rad, G_PI, 3 * G_PI / 2);
                    cairo_close_path(cr);
                    cairo_fill(cr);
                } else {
                    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
                    cairo_set_source_rgba(cr, m->color[0], m->color[1], m->color[2], 1.0);

                    cairo_set_line_width(cr, fmax(1.0, m->width_pt * tab->zoom));

                    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
                    double base_y = m->kind == TEXT_MARKUP_STRIKEOUT ? (sy0 + sy1) / 2.0 : sy1 - (sy1 - sy0) * 0.08;
                    if (m->kind == TEXT_MARKUP_SQUIGGLY) {
                        double amp = fmax(1.0, (sy1 - sy0) * 0.10);
                        double period = fmax(4.0, amp * 3.0);
                        cairo_move_to(cr, sx0, base_y);
                        int steps = (int)fmax(1.0, (sx1 - sx0) / (period / 2.0));
                        for (int st = 1; st <= steps; st++) {
                            double sx = sx0 + (sx1 - sx0) * st / steps;
                            double sy = base_y + ((st % 2 == 1) ? -amp : amp);
                            cairo_line_to(cr, sx, sy);
                        }
                    } else {
                        cairo_move_to(cr, sx0, base_y);
                        cairo_line_to(cr, sx1, base_y);
                    }
                    cairo_stroke(cr);
                }
                if (row_skewed) cairo_restore(cr);
            }
            cairo_restore(cr);
        }

        for (guint k = 0; k < tab->annots.text_annots->len; k++) {
            TextAnnot *t = (TextAnnot *)g_ptr_array_index(tab->annots.text_annots, k);
            if (t->page_no != i) continue;
            if (flight_page == i && tab->isAnnotSelected(SEL_ANNOT_TEXT_ANNOT, (int)k) != flight_pass) continue;

            if (t->from_pdf && !t->dirty) continue;
            double rx0, ry0, rx1, ry1;
            rotate_page_rect(tab->rotation, p->w_pt, p->h_pt, t->x0, t->y0, t->x1, t->y1, &rx0, &ry0, &rx1, &ry1);
            double sx0 = x + rx0 * tab->zoom, sy0 = p->y_offset + ry0 * tab->zoom;
            double sx1 = x + rx1 * tab->zoom, sy1 = p->y_offset + ry1 * tab->zoom;
            cairo_save(cr);

            if (t->rotation != 0.0f) {
                double rot_cx = (sx0 + sx1) / 2.0, rot_cy = (sy0 + sy1) / 2.0;
                cairo_translate(cr, rot_cx, rot_cy);
                cairo_rotate(cr, t->rotation);
                cairo_translate(cr, -rot_cx, -rot_cy);
            }
            if (t->kind == TEXT_ANNOT_IMAGE) {

                AnnotImage *img = t->image;
                if (img && img->argb && img->width > 0 && img->height > 0) {
                    double w = (t->x1 - t->x0) * tab->zoom, h = (t->y1 - t->y0) * tab->zoom;
                    cairo_surface_t *surf = cairo_image_surface_create_for_data(
                        img->argb, CAIRO_FORMAT_ARGB32, img->width, img->height, img->stride);
                    cairo_translate(cr, (sx0 + sx1) / 2.0, (sy0 + sy1) / 2.0);
                    cairo_rotate(cr, (tab->rotation & 3) * G_PI / 2.0);
                    cairo_translate(cr, -w / 2.0, -h / 2.0);
                    cairo_scale(cr, w / img->width, h / img->height);
                    cairo_set_source_surface(cr, surf, 0, 0);
                    cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_GOOD);
                    cairo_paint(cr);
                    cairo_surface_destroy(surf);
                }
            } else if (t->kind == TEXT_ANNOT_NOTE) {

                double cw = sx1 - sx0, ch = sy1 - sy0;
                double bw = cw * 0.055;
                cairo_rectangle(cr, sx0, sy0, cw, ch);
                cairo_set_source_rgb(cr, t->color[0], t->color[1], t->color[2]);
                cairo_fill(cr);
                cairo_set_source_rgb(cr, 0, 0, 0);
                cairo_set_line_width(cr, bw);
                cairo_rectangle(cr, sx0 + bw / 2, sy0 + bw / 2, cw - bw, ch - bw);
                cairo_stroke(cr);
                cairo_rectangle(cr, sx0 + cw * 0.25, sy0 + ch * 0.243, cw * 0.5, ch * 0.374);
                cairo_fill(cr);
                cairo_move_to(cr, sx0 + cw * 0.617, sy0 + ch * 0.6);
                cairo_line_to(cr, sx0 + cw * 0.75, sy0 + ch * 0.743);
                cairo_line_to(cr, sx0 + cw * 0.75, sy0 + ch * 0.6);
                cairo_close_path(cr);
                cairo_fill(cr);
            } else {

                if (t->contents && *t->contents &&
                    !(tab->annots.text_annot_editor && tab->annots.text_annot_editor_index == (int)k)) {

                    cairo_save(cr);

                    double tw = fabs(t->x1 - t->x0) * tab->zoom, th = fabs(t->y1 - t->y0) * tab->zoom;
                    cairo_translate(cr, (sx0 + sx1) / 2.0, (sy0 + sy1) / 2.0);
                    cairo_rotate(cr, (tab->rotation & 3) * G_PI / 2.0);
                    cairo_translate(cr, -tw / 2.0, -th / 2.0);
                    sx1 = tw; sy1 = th; sx0 = 0; sy0 = 0;
                    cairo_rectangle(cr, sx0, sy0, sx1 - sx0, sy1 - sy0);
                    cairo_clip(cr);

                    cairo_set_source_rgba(cr, t->color[0], t->color[1], t->color[2], 1.0);
                    PangoLayout *layout = pango_cairo_create_layout(cr);
                    PangoFontDescription *fd = pango_font_description_new();
                    pango_font_description_set_family(fd, rich_text_font_family());
                    pango_font_description_set_absolute_size(fd, rich_text_base_font_px(tab->zoom) * PANGO_SCALE);
                    pango_layout_set_font_description(layout, fd);
                    pango_font_description_free(fd);
                    pango_layout_set_width(layout, (int)(fmax(1.0, sx1 - sx0) * PANGO_SCALE));
                    pango_layout_set_wrap(layout, PANGO_WRAP_WORD_CHAR);
                    rich_text_pango_layout_set(layout, t->rich_contents, t->contents);
                    cairo_move_to(cr, sx0, sy0);
                    pango_cairo_show_layout(cr, layout);
                    g_object_unref(layout);
                    cairo_restore(cr);
                }
            }
            cairo_restore(cr);
        }

        if (!flight_pass && tab->watermark && tab->watermarkAppliesToPage(i)) {
            WatermarkConfig *wm = tab->watermark;
            double page_cx = x + (p->w_pt / 2.0) * tab->zoom;
            double page_cy = p->y_offset + (p->h_pt / 2.0) * tab->zoom;
            cairo_save(cr);
            if (wm->tiled) {
                cairo_rectangle(cr, x, p->y_offset, p->w_pt * tab->zoom, p->h_pt * tab->zoom);
                cairo_clip(cr);
            }
            cairo_translate(cr, page_cx, page_cy);

            cairo_rotate(cr, -wm->rotation_deg * G_PI / 180.0);
            cairo_select_font_face(cr, watermark_preview_font_family(wm->font_short_name),
                                    CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);

            WatermarkConfig eff = *wm;
            eff.font_size_pt = watermark_effective_size_pt(wm, p->w_pt, p->h_pt);
            cairo_set_font_size(cr, eff.font_size_pt * tab->zoom);
            cairo_text_extents_t extents;
            cairo_text_extents(cr, wm->text, &extents);
            cairo_set_source_rgba(cr, wm->color[0], wm->color[1], wm->color[2], wm->opacity);

            if (wm->tiled) {

                struct TileCtx { cairo_t *cr; const char *text; double z, w; } tc = { cr, wm->text, tab->zoom, extents.width };
                watermark_tile_foreach(&eff, extents.width / tab->zoom, p->w_pt, p->h_pt,
                    [](double tx, double ty, void *u) {
                        TileCtx *c = static_cast<TileCtx *>(u);
                        cairo_move_to(c->cr, tx * c->z - c->w / 2.0, -ty * c->z);
                        cairo_show_text(c->cr, c->text);
                    }, &tc);
            } else {
                cairo_move_to(cr, -extents.width / 2.0 - extents.x_bearing,
                              -extents.height / 2.0 - extents.y_bearing);
                cairo_show_text(cr, wm->text);
            }
            cairo_restore(cr);
        }

        if (!flight_pass && tab->annot_select.marquee_active && tab->annot_select.marquee_page == i) draw_marquee(cr, tab, p, x);

        const gboolean skip_selection = (flight_page == i) != flight_pass;
        if (skip_selection) {

        } else if (tab->selectedAnnotCount() > 1) {
            draw_group_selection(cr, tab, p, x, i);
        } else if (tab->annot_select.kind != SEL_ANNOT_NONE) {
            double sbx0, sby0, sbx1, sby1; int sel_page;
            if (tab->selectedAnnotBBoxOrFalse(&sbx0, &sby0, &sbx1, &sby1, &sel_page) && sel_page == i) {
                float rot = 0;
                gboolean show_resize = TRUE, show_rotate = TRUE;
                if (tab->annot_select.kind == SEL_ANNOT_TEXT_ANNOT) {
                    TextAnnot *t = (TextAnnot *)g_ptr_array_index(tab->annots.text_annots, tab->annot_select.index);
                    rot = t->rotation;
                    if (t->kind == TEXT_ANNOT_NOTE) { show_resize = FALSE; show_rotate = FALSE; }
                } else if (tab->annot_select.kind == SEL_ANNOT_STROKE) {
                    rot = ((Stroke *)g_ptr_array_index(tab->annots.strokes, tab->annot_select.index))->rotation;
                }

                double handles[9][2]; int n_handles;
                annot_selection_handle_positions(sbx0, sby0, sbx1, sby1, rot, show_resize, show_rotate, handles, &n_handles);

                auto to_screen = [&](double px, double py, double *sx, double *sy) {
                    double rxp, ryp;
                    rotate_page_point(tab->rotation, p->w_pt, p->h_pt, px, py, &rxp, &ryp);
                    *sx = x + rxp * tab->zoom;
                    *sy = p->y_offset + ryp * tab->zoom;
                };

                cairo_save(cr);
                double corners_page[4][2];
                if (show_resize) {
                    corners_page[0][0] = handles[0][0]; corners_page[0][1] = handles[0][1];
                    corners_page[1][0] = handles[2][0]; corners_page[1][1] = handles[2][1];
                    corners_page[2][0] = handles[4][0]; corners_page[2][1] = handles[4][1];
                    corners_page[3][0] = handles[6][0]; corners_page[3][1] = handles[6][1];
                } else {
                    corners_page[0][0] = sbx0; corners_page[0][1] = sby0;
                    corners_page[1][0] = sbx1; corners_page[1][1] = sby0;
                    corners_page[2][0] = sbx1; corners_page[2][1] = sby1;
                    corners_page[3][0] = sbx0; corners_page[3][1] = sby1;
                }
                double dash[2] = { 4.0, 3.0 };
                cairo_set_dash(cr, dash, 2, 0);
                cairo_set_line_width(cr, 1.5);
                cairo_set_source_rgba(cr, 0.15, 0.45, 0.95, 0.9);
                for (int c = 0; c < 4; c++) {
                    double sx, sy;
                    to_screen(corners_page[c][0], corners_page[c][1], &sx, &sy);
                    if (c == 0) cairo_move_to(cr, sx, sy); else cairo_line_to(cr, sx, sy);
                }
                cairo_close_path(cr);
                cairo_stroke(cr);
                cairo_set_dash(cr, NULL, 0, 0);

                const double handle_px = 7.0;
                for (int hI = 0; hI < (show_resize ? 8 : 0); hI++) {
                    double sx, sy;
                    to_screen(handles[hI][0], handles[hI][1], &sx, &sy);
                    cairo_rectangle(cr, sx - handle_px / 2, sy - handle_px / 2, handle_px, handle_px);
                    cairo_set_source_rgb(cr, 1, 1, 1);
                    cairo_fill_preserve(cr);
                    cairo_set_source_rgba(cr, 0.15, 0.45, 0.95, 0.9);
                    cairo_set_line_width(cr, 1.0);
                    cairo_stroke(cr);
                }
                if (show_rotate) {
                    int rot_idx = show_resize ? 8 : 0;
                    double sx, sy;
                    to_screen(handles[rot_idx][0], handles[rot_idx][1], &sx, &sy);

                    double top_sx, top_sy;
                    to_screen(handles[1][0], handles[1][1], &top_sx, &top_sy);
                    cairo_set_source_rgba(cr, 0.15, 0.45, 0.95, 0.9);
                    cairo_set_line_width(cr, 1.0);
                    cairo_move_to(cr, top_sx, top_sy);
                    cairo_line_to(cr, sx, sy);
                    cairo_stroke(cr);
                    cairo_arc(cr, sx, sy, handle_px / 2.0 + 1, 0, 2 * G_PI);
                    cairo_set_source_rgb(cr, 1, 1, 1);
                    cairo_fill_preserve(cr);
                    cairo_set_source_rgba(cr, 0.15, 0.45, 0.95, 0.9);
                    cairo_stroke(cr);
                }
                cairo_restore(cr);
            }
        }

        if (flight_pass) continue;

        for (int k = 0; k < p->hit_count; k++) {
            double rx0, ry0, rx1, ry1;
            rotate_page_rect(tab->rotation, p->w_pt, p->h_pt,
                              p->hits[k * 4 + 0], p->hits[k * 4 + 1], p->hits[k * 4 + 2], p->hits[k * 4 + 3],
                              &rx0, &ry0, &rx1, &ry1);
            double hx = x + rx0 * tab->zoom;
            double hy = p->y_offset + ry0 * tab->zoom;
            double hw = (rx1 - rx0) * tab->zoom;
            double hh = (ry1 - ry0) * tab->zoom;

            gboolean is_current = (i == tab->search.cur_hit_page && k == tab->search.cur_hit_index);
            cairo_save(cr);
            if (is_current)
                cairo_set_source_rgba(cr, 1.0, 0.55, 0.0, 0.45);
            else
                cairo_set_source_rgba(cr, 1.0, 0.92, 0.2, 0.38);
            cairo_rectangle(cr, hx, hy, hw, hh);
            cairo_fill(cr);
            cairo_restore(cr);
        }

        for (guint k = 0; k < tab->forms.edits->len; k++) {
            FormFieldEdit *e = (FormFieldEdit *)g_ptr_array_index(tab->forms.edits, k);
            if (e->page_no != i || e->field_index < 0 || e->field_index >= p->form_field_count) continue;

            if (i == tab->forms.editor_page && (int)e->field_index == tab->forms.editor_index) continue;
            FormFieldInfo *f = &p->form_fields[e->field_index];

            double rx0, ry0, rx1, ry1;
            rotate_page_rect(tab->rotation, p->w_pt, p->h_pt, f->x0, f->y0, f->x1, f->y1, &rx0, &ry0, &rx1, &ry1);
            double fx = x + rx0 * tab->zoom;
            double fy = p->y_offset + ry0 * tab->zoom;
            double fw = (rx1 - rx0) * tab->zoom;
            double fh = (ry1 - ry0) * tab->zoom;

            cairo_save(cr);

            cairo_set_source_rgb(cr, 1, 1, 1);
            cairo_rectangle(cr, fx, fy, fw, fh);
            cairo_fill(cr);

            if (f->kind == FORM_FIELD_RADIOBUTTON) {
                if (g_strcmp0(e->value, f->on_value) == 0) {
                    cairo_set_source_rgb(cr, 0.15, 0.15, 0.15);
                    double radius = fmin(fw, fh) * 0.28;
                    cairo_arc(cr, fx + fw * 0.5, fy + fh * 0.5, radius, 0, 2 * G_PI);
                    cairo_fill(cr);
                }
            } else if (f->kind == FORM_FIELD_CHECKBOX) {
                if (g_strcmp0(e->value, f->on_value) == 0) {

                    double side = fmin(fw, fh);
                    double cx = fx + (fw - side) * 0.5;
                    double cy = fy + (fh - side) * 0.5;
                    cairo_set_source_rgb(cr, 0.1, 0.1, 0.1);
                    cairo_set_line_width(cr, fmax(1.5, side * 0.12));
                    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
                    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
                    cairo_move_to(cr, cx + side * 0.2, cy + side * 0.5);
                    cairo_line_to(cr, cx + side * 0.4, cy + side * 0.75);
                    cairo_line_to(cr, cx + side * 0.8, cy + side * 0.2);
                    cairo_stroke(cr);
                }
            } else {
                cairo_set_source_rgb(cr, 0, 0, 0);
                cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);

                if (f->is_comb && f->max_len > 0) {
                    double cell_w = fw / f->max_len;
                    double font_size = fmax(8.0, fmin(14.0, fh * 0.6));
                    cairo_set_font_size(cr, font_size);
                    int len = e->value ? (int)g_utf8_strlen(e->value, -1) : 0;
                    for (int ci = 0; ci < f->max_len; ci++) {
                        double cx = fx + ci * cell_w;
                        if (ci > 0) {
                            cairo_save(cr);
                            cairo_set_source_rgba(cr, 0, 0, 0, 0.4);
                            cairo_set_line_width(cr, 1.0);
                            cairo_move_to(cr, cx, fy);
                            cairo_line_to(cr, cx, fy + fh);
                            cairo_stroke(cr);
                            cairo_restore(cr);
                        }
                        if (ci >= len) continue;

                        const char *display = "•";
                        char ch_buf[8];
                        if (!f->is_password) {
                            char *ch_start = g_utf8_offset_to_pointer(e->value, ci);
                            int ch_len = (int)(g_utf8_next_char(ch_start) - ch_start);
                            memcpy(ch_buf, ch_start, ch_len);
                            ch_buf[ch_len] = '\0';
                            display = ch_buf;
                        }
                        cairo_text_extents_t ext;
                        cairo_set_source_rgb(cr, 0, 0, 0);
                        cairo_text_extents(cr, display, &ext);
                        cairo_move_to(cr, cx + (cell_w - ext.width) / 2.0 - ext.x_bearing, fy + fh * 0.5 + font_size * 0.35);
                        cairo_show_text(cr, display);
                    }
                } else if (f->is_multiline || (e->value && strchr(e->value, '\n'))) {
                    double font_size = fmax(8.0, fmin(13.0, 11.0 * tab->zoom));
                    cairo_set_font_size(cr, font_size);
                    double line_h = font_size * 1.25;
                    char **lines = g_strsplit(e->value ? e->value : "", "\n", -1);
                    double cur_y = fy + line_h;
                    for (int l = 0; lines && lines[l]; l++) {
                        if (cur_y <= fy + fh + line_h * 0.5) {
                            cairo_move_to(cr, fx + 2, cur_y);
                            cairo_show_text(cr, lines[l]);
                            cur_y += line_h;
                        }
                    }
                    g_strfreev(lines);
                } else {
                    double font_size = fmax(8.0, fmin(14.0, fh * 0.6));
                    cairo_set_font_size(cr, font_size);

                    char *masked = NULL;
                    const char *text = e->value;
                    if (f->is_password && e->value) {
                        masked = g_strnfill(g_utf8_strlen(e->value, -1), '*');
                        text = masked;
                    }
                    cairo_text_extents_t ext;
                    cairo_text_extents(cr, text ? text : "", &ext);

                    double tx = fx + 2;
                    if (f->quadding == 1) tx = fx + (fw - ext.width) / 2.0;
                    else if (f->quadding == 2) tx = fx + fw - ext.width - 2;
                    cairo_move_to(cr, tx, fy + fh * 0.5 + font_size * 0.35);
                    cairo_show_text(cr, text ? text : "");
                    g_free(masked);
                }
            }
            cairo_restore(cr);
        }

        if (format_supports(tab->format, FEATURE_FORMS)) {
            for (int fi = 0; fi < p->form_field_count; fi++) {
                FormFieldInfo *f = &p->form_fields[fi];
                if (!f->is_required || f->is_read_only) continue;
                if (f->kind == FORM_FIELD_BUTTON || f->kind == FORM_FIELD_SIGNATURE) continue;
                const char *val = tab->effectiveFieldValue(i, fi);
                if (val && val[0] && g_strcmp0(val, "Off") != 0) continue;

                double rx0, ry0, rx1, ry1;
                rotate_page_rect(tab->rotation, p->w_pt, p->h_pt, f->x0, f->y0, f->x1, f->y1, &rx0, &ry0, &rx1, &ry1);
                double fx = x + rx0 * tab->zoom;
                double fy = p->y_offset + ry0 * tab->zoom;
                double fw = (rx1 - rx0) * tab->zoom;

                cairo_save(cr);
                cairo_set_source_rgb(cr, 0.85, 0.1, 0.1);
                cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
                cairo_set_font_size(cr, 12.0);
                cairo_move_to(cr, fx + fw + 1, fy + 10);
                cairo_show_text(cr, "*");
                cairo_restore(cr);
            }
        }

        if (i == tab->hover_field_page && tab->hover_field_index >= 0 && tab->hover_field_index < p->form_field_count) {
            FormFieldInfo *f = &p->form_fields[tab->hover_field_index];
            if (!f->is_read_only) {
                double rx0, ry0, rx1, ry1;
                rotate_page_rect(tab->rotation, p->w_pt, p->h_pt, f->x0, f->y0, f->x1, f->y1, &rx0, &ry0, &rx1, &ry1);
                double fx = x + rx0 * tab->zoom;
                double fy = p->y_offset + ry0 * tab->zoom;
                double fw = (rx1 - rx0) * tab->zoom;
                double fh = (ry1 - ry0) * tab->zoom;
                cairo_save(cr);
                cairo_set_source_rgba(cr, 0.2, 0.5, 1.0, 0.9);
                cairo_set_line_width(cr, 1.5);
                cairo_rectangle(cr, fx + 0.75, fy + 0.75, fw - 1.5, fh - 1.5);
                cairo_stroke(cr);
                cairo_restore(cr);
            }
        }

        if (tab->sigs.list && tab->open_toolbar_bar == TOOLBAR_BAR_PROTECT) {
            for (int si = 0; si < tab->sigs.count; si++) {
                const SigInfo *sg = &tab->sigs.list[si];
                if (sg->page_no != i || !sg->visible) continue;
                double rx0, ry0, rx1, ry1;
                rotate_page_rect(tab->rotation, p->w_pt, p->h_pt, sg->x0, sg->y0, sg->x1, sg->y1, &rx0, &ry0, &rx1, &ry1);
                double sx = x + rx0 * tab->zoom;
                double sy = p->y_offset + ry0 * tab->zoom;
                double sw = (rx1 - rx0) * tab->zoom;
                double sh = (ry1 - ry0) * tab->zoom;
                double cr_, cg_, cb_;
                sig_display_rgb(sig_display_of(sg), &cr_, &cg_, &cb_);
                double lw = (si == tab->sigs.focus) ? 3.5 : 2.0;
                cairo_save(cr);
                cairo_set_source_rgba(cr, cr_, cg_, cb_, 0.12);
                cairo_rectangle(cr, sx, sy, sw, sh);
                cairo_fill(cr);
                cairo_set_source_rgba(cr, cr_, cg_, cb_, 1.0);
                cairo_set_line_width(cr, lw);
                cairo_rectangle(cr, sx + lw / 2, sy + lw / 2, sw - lw, sh - lw);
                cairo_stroke(cr);
                cairo_restore(cr);
            }
        }

        if (i == tab->forms.focused_page && tab->forms.focused_index >= 0 &&
            tab->forms.focused_index < p->form_field_count &&
            (!tab->forms.editor || tab->forms.editor_page != i || tab->forms.editor_index != tab->forms.focused_index)) {
            FormFieldInfo *f = &p->form_fields[tab->forms.focused_index];
            if (!f->is_read_only) {
                double rx0, ry0, rx1, ry1;
                rotate_page_rect(tab->rotation, p->w_pt, p->h_pt, f->x0, f->y0, f->x1, f->y1, &rx0, &ry0, &rx1, &ry1);
                double fx = x + rx0 * tab->zoom;
                double fy = p->y_offset + ry0 * tab->zoom;
                double fw = (rx1 - rx0) * tab->zoom;
                double fh = (ry1 - ry0) * tab->zoom;
                cairo_save(cr);
                cairo_set_source_rgba(cr, 0.95, 0.6, 0.1, 1.0);
                cairo_set_line_width(cr, 2.0);
                double dashes[] = { 4.0, 2.0 };
                cairo_set_dash(cr, dashes, 2, 0);
                cairo_rectangle(cr, fx + 1.0, fy + 1.0, fw - 2.0, fh - 2.0);
                cairo_stroke(cr);
                cairo_restore(cr);
            }
        }

        if (i == tab->forms.js_error_page && tab->forms.js_error_index >= 0 &&
            tab->forms.js_error_index < p->form_field_count) {
            FormFieldInfo *f = &p->form_fields[tab->forms.js_error_index];
            double rx0, ry0, rx1, ry1;
            rotate_page_rect(tab->rotation, p->w_pt, p->h_pt, f->x0, f->y0, f->x1, f->y1, &rx0, &ry0, &rx1, &ry1);
            double fx = x + rx0 * tab->zoom;
            double fy = p->y_offset + ry0 * tab->zoom;
            double fw = (rx1 - rx0) * tab->zoom;
            double fh = (ry1 - ry0) * tab->zoom;
            cairo_save(cr);
            cairo_set_source_rgba(cr, 0.9, 0.15, 0.15, 1.0);
            cairo_set_line_width(cr, 2.0);
            cairo_rectangle(cr, fx + 1.0, fy + 1.0, fw - 2.0, fh - 2.0);
            cairo_stroke(cr);
            cairo_restore(cr);
        }

        if (tab->sel.page >= 0 && i >= MIN(tab->sel.page, tab->sel.end_page)
            && i <= MAX(tab->sel.page, tab->sel.end_page)) {
            tab->ensureSelPage(i, FALSE);
            GdkRGBA *sc = &tab->app->sel_color;
            int sel_n = 0;
            const double *sel_q = tab->selQuadsForPage(i, &sel_n);
            for (int k = 0; k < sel_n; k++) {
                double rx0, ry0, rx1, ry1;
                rotate_page_rect(tab->rotation, p->w_pt, p->h_pt,
                                  sel_q[k * 4 + 0], sel_q[k * 4 + 1],
                                  sel_q[k * 4 + 2], sel_q[k * 4 + 3],
                                  &rx0, &ry0, &rx1, &ry1);
                double sx = x + rx0 * tab->zoom;
                double sy = p->y_offset + ry0 * tab->zoom;
                double sw = (rx1 - rx0) * tab->zoom;
                double sh = (ry1 - ry0) * tab->zoom;
                cairo_save(cr);
                cairo_set_operator(cr, CAIRO_OPERATOR_MULTIPLY);
                cairo_set_source_rgba(cr, sc->red, sc->green, sc->blue, sc->alpha);
                rounded_rect_path(cr, sx, sy, sw, sh, tab->app->sel_corner_radius);
                cairo_fill(cr);
                cairo_restore(cr);
            }
        }
    }
    }

    for (int i = std::max(0, start_page - 1); i <= end_page + 1 && i < tab->page_count; i++)
        if (tab->pages[i].annot3d_count > 0) draw_3d_annots_of_page(cr, tab, i);

}

void on_draw_marks(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer user_data) {
    (void)area;
    Tab *tab = (Tab *)user_data;

    if (!tab->doc_loaded || !tab->pages || tab->layout.canvas_h <= 0) return;

    for (int i = 0; i < tab->page_count; i++) {
        PageInfo *p = &tab->pages[i];
        for (int k = 0; k < p->hit_count; k++) {
            double mid_x = (p->hits[k * 4 + 0] + p->hits[k * 4 + 2]) / 2.0;
            double mid_y = (p->hits[k * 4 + 1] + p->hits[k * 4 + 3]) / 2.0;
            double disp_x, disp_y;
            rotate_page_point(tab->rotation, p->w_pt, p->h_pt, mid_x, mid_y, &disp_x, &disp_y);
            double canvas_y = p->y_offset + disp_y * tab->zoom;
            double frac = canvas_y / tab->layout.canvas_h;
            if (frac < 0) frac = 0;
            if (frac > 1) frac = 1;
            double y = frac * height;

            gboolean is_current = (i == tab->search.cur_hit_page && k == tab->search.cur_hit_index);
            if (is_current) cairo_set_source_rgba(cr, 1.0, 0.55, 0.0, 0.85);
            else cairo_set_source_rgba(cr, 0.95, 0.75, 0.1, 0.75);
            cairo_rectangle(cr, 2, y - 1.5, width - 4, 3);
            cairo_fill(cr);
        }
    }
}
