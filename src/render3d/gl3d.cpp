#include "gl3d.h"
#include "mesh_node_ranges.h"
#include "mesh_index_guard.h"
#include "model_tree.h"
#include "mesh_measure.h"
#include "pick3d.h"
#include "pdf3d_view_math.h"
#include "../model/annot3d_resize.h"
#include "gl3d_toolbar_fit.h"
#include "texture_atlas_pack.h"
#include "u3d_anim.h"

#include <epoxy/gl.h>
#include <cmath>
#include <cstdlib>
#include <array>
#include <cstring>
#include <algorithm>
#include <string>
#include <vector>

#include <glib/gi18n.h>

#ifdef ENABLE_HARDENING
#define LOG_UI(...) ((void)0)
#else
#define LOG_UI(...) app_log("UI", __VA_ARGS__)
#endif

#define CAM3D_DIST_FACTOR 4.5f

#define TOOLBAR_3D_HEIGHT 36.0

#define SPIN_3D_SPEED 1.2f

#define LIGHT_3D_STEP 0.25f

static void rounded_rect_path(cairo_t *cr, double x, double y, double w, double h, double r) {
    if (r > w / 2.0) r = w / 2.0;
    if (r > h / 2.0) r = h / 2.0;
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -G_PI_2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, G_PI_2);
    cairo_arc(cr, x + r, y + h - r, r, G_PI_2, G_PI);
    cairo_arc(cr, x + r, y + r, r, G_PI, 3 * G_PI_2);
    cairo_close_path(cr);
}

static void draw_panel_background(cairo_t *cr, double x, double y, double w, double h, const float *bg) {
    const double r = 6.0;

    cairo_save(cr);
    cairo_translate(cr, 2.5, 3.5);
    rounded_rect_path(cr, x, y, w, h, r);
    cairo_set_source_rgba(cr, 0.10, 0.12, 0.16, 0.22);
    cairo_fill(cr);
    cairo_restore(cr);

    rounded_rect_path(cr, x, y, w, h, r);
    if (bg) {
        cairo_set_source_rgb(cr, bg[0], bg[1], bg[2]);
        cairo_fill_preserve(cr);
    } else {
        cairo_pattern_t *grad = cairo_pattern_create_linear(x, y, x, y + h);
        cairo_pattern_add_color_stop_rgb(grad, 0.0, 0.93, 0.96, 1.00);
        cairo_pattern_add_color_stop_rgb(grad, 1.0, 0.80, 0.87, 0.96);
        cairo_set_source(cr, grad);
        cairo_fill_preserve(cr);
        cairo_pattern_destroy(grad);
    }

    cairo_set_source_rgb(cr, 0.30, 0.45, 0.70);
    cairo_set_line_width(cr, 1.5);
    cairo_stroke(cr);
}

void gl3d_draw_panel_background(cairo_t *cr, double x, double y, double w, double h) {
    draw_panel_background(cr, x, y, w, h, NULL);
}

void gl3d_draw_annot_background(cairo_t *cr, Annot3DInfo *a, double x, double y, double w, double h) {
    draw_panel_background(cr, x, y, w, h, (a && a->has_bg_color) ? a->bg_color : NULL);
}

typedef struct { float z; int tri; } DepthEntry;

static int depth_entry_cmp(const void *pa, const void *pb) {
    const DepthEntry *a = static_cast<const DepthEntry *>(pa);
    const DepthEntry *b = static_cast<const DepthEntry *>(pb);
    if (a->z < b->z) return -1;
    if (a->z > b->z) return 1;
    return 0;
}

static bool annot_node_ranges_drawable(const Annot3DInfo *a) {
    if (a->node_count == 0 || !a->nodes) return false;
    std::vector<MeshTriRange> ranges(a->node_count);
    for (guint32 n = 0; n < a->node_count; ++n) ranges[n] = { a->nodes[n].tri_start, a->nodes[n].tri_count };
    return mesh_tri_ranges_disjoint(ranges.data(), ranges.size(), a->mesh_triangle_count) != 0;
}

typedef struct {
    float cx, cy, cz, radius;

    float minAxis[3];

    int upAxis;
    float R[9];
    float R_model[9];

    float camDist;
    bool pdfCamDist;

    float depthR;
} Transform3D;

static const Annot3DPdfView *annot_active_pdf_view(const Annot3DInfo *a) {
    if (!a->pdf_views || a->pdf_active_view < 0 || (guint32)a->pdf_active_view >= a->pdf_view_count) return NULL;
    return &a->pdf_views[a->pdf_active_view];
}

static void compute_3d_transform(Annot3DInfo *a, Transform3D *out) {
    guint32 vcount = a->mesh_vertex_count;
    float minx = 1e30f, miny = 1e30f, minz = 1e30f;
    float maxx = -1e30f, maxy = -1e30f, maxz = -1e30f;
    if (vcount > 0 && a->mesh_positions) {
        for (guint32 v = 0; v < vcount; v++) {
            float vx0 = a->mesh_positions[v * 3 + 0], vy0 = a->mesh_positions[v * 3 + 1], vz0 = a->mesh_positions[v * 3 + 2];
            if (vx0 < minx) minx = vx0;
            if (vx0 > maxx) maxx = vx0;
            if (vy0 < miny) miny = vy0;
            if (vy0 > maxy) maxy = vy0;
            if (vz0 < minz) minz = vz0;
            if (vz0 > maxz) maxz = vz0;
        }
    }
    if (minx > maxx) {
        minx = -1.0f; maxx = 1.0f;
        miny = -1.0f; maxy = 1.0f;
        minz = -1.0f; maxz = 1.0f;
    }
    out->cx = (minx + maxx) / 2.0f;
    out->cy = (miny + maxy) / 2.0f;
    out->cz = (minz + maxz) / 2.0f;
    out->minAxis[0] = minx - out->cx;
    out->minAxis[1] = miny - out->cy;
    out->minAxis[2] = minz - out->cz;
    out->radius = 0.5f * sqrtf((maxx - minx) * (maxx - minx) + (maxy - miny) * (maxy - miny) + (maxz - minz) * (maxz - minz));
    if (out->radius < 1e-6f) out->radius = 1.0f;

    out->camDist = out->radius * CAM3D_DIST_FACTOR;
    out->pdfCamDist = false;
    out->depthR = out->radius * 12.0f;
    if (a->has_orbit_center) {
        float ox = a->orbit_center[0] - out->cx, oy = a->orbit_center[1] - out->cy, oz = a->orbit_center[2] - out->cz;
        float off = sqrtf(ox * ox + oy * oy + oz * oz);
        if (std::isfinite(off)) out->depthR += off;
        out->cx = a->orbit_center[0];
        out->cy = a->orbit_center[1];
        out->cz = a->orbit_center[2];
    }

    if (float d = pdf3d_fov_cam_dist(out->radius, pdf3d_u3d_camera_fov(a), 0.38f)) out->camDist = d;
    if (const Annot3DPdfView *pv = annot_active_pdf_view(a)) {
        if (pv->projection == PDF3D_PROJ_ORTHO) {
            out->camDist = out->radius * 1.0e4f;
        } else if (pv->projection == PDF3D_PROJ_PERSPECTIVE && a->has_pdf_R && a->has_orbit_center && a->has_pdf_cam_pos) {

            float dx = a->orbit_center[0] - a->pdf_cam_pos[0], dy = a->orbit_center[1] - a->pdf_cam_pos[1],
                  dz = a->orbit_center[2] - a->pdf_cam_pos[2];
            float d = sqrtf(dx * dx + dy * dy + dz * dz);
            if (d > out->radius * 0.05f && std::isfinite(d)) {
                out->camDist = d;
                out->pdfCamDist = true;
            }
        }
    }

    float *R = out->R;

    const float *u3d_vr = a->has_view_rotation ? a->view_rotation : NULL;
    if (a->pdf_u3d_view >= 0 && a->views && (guint32)a->pdf_u3d_view < a->view_count &&
        a->views[a->pdf_u3d_view].has_rotation)
        u3d_vr = a->views[a->pdf_u3d_view].rotation;
    if (a->has_pdf_R) {

        memcpy(R, a->pdf_R, sizeof(out->R));
    } else if (u3d_vr) {

        const float *vr = u3d_vr;
        R[0] = vr[0]; R[1] = vr[3]; R[2] = vr[6];
        R[3] = vr[1]; R[4] = vr[4]; R[5] = vr[7];
        R[6] = vr[2]; R[7] = vr[5]; R[8] = vr[8];
    } else {
        const float rax = 0.44f, ray = 0.61f;
        float srx = sinf(rax), crx = cosf(rax);
        float sry = sinf(ray), cry = cosf(ray);
        R[0] = cry;       R[1] = sry * srx; R[2] = sry * crx;
        R[3] = 0.0f;      R[4] = crx;       R[5] = -srx;
        R[6] = -sry;      R[7] = cry * srx; R[8] = cry * crx;
    }

    float ux = fabsf(R[3]), uy = fabsf(R[4]), uz = fabsf(R[5]);
    if (uz >= uy && uz >= ux) {
        out->upAxis = 2;
    } else if (uy >= uz && uy >= ux) {
        out->upAxis = 1;
    } else {
        out->upAxis = 0;
    }

    if (!a->has_pdf_R) {
        const float flatten = -0.22f;
        float sf = sinf(flatten), cf = cosf(flatten);
        float r1_0 = cf * R[3] - sf * R[6], r1_1 = cf * R[4] - sf * R[7], r1_2 = cf * R[5] - sf * R[8];
        float r2_0 = sf * R[3] + cf * R[6], r2_1 = sf * R[4] + cf * R[7], r2_2 = sf * R[5] + cf * R[8];
        R[3] = r1_0; R[4] = r1_1; R[5] = r1_2;
        R[6] = r2_0; R[7] = r2_1; R[8] = r2_2;
    }

    if (a->has_view_override) {
        memcpy(R, a->view_override_R, sizeof(out->R));
    }

    memcpy(out->R_model, R, sizeof(out->R_model));
    if (a->user_yaw != 0.0f || a->user_pitch != 0.0f) {
        float srx = sinf(a->user_pitch), crx = cosf(a->user_pitch);
        float sry = sinf(a->user_yaw), cry = cosf(a->user_yaw);
        float U[9] = {
            cry,   sry * srx, sry * crx,
            0.0f,  crx,       -srx,
            -sry,  cry * srx, cry * crx,
        };
        float C[9];
        for (int r = 0; r < 3; r++)
            for (int c = 0; c < 3; c++)
                C[r * 3 + c] = U[r * 3 + 0] * R[0 * 3 + c] + U[r * 3 + 1] * R[1 * 3 + c] + U[r * 3 + 2] * R[2 * 3 + c];
        memcpy(out->R_model, C, sizeof(out->R_model));
    }

    if (a->has_spin_R) {
        float C[9];
        const float *S = a->spin_R;
        const float *M = out->R_model;
        for (int r = 0; r < 3; r++)
            for (int c = 0; c < 3; c++)
                C[r * 3 + c] = S[r * 3 + 0] * M[0 * 3 + c] + S[r * 3 + 1] * M[1 * 3 + c] + S[r * 3 + 2] * M[2 * 3 + c];
        memcpy(out->R_model, C, sizeof(out->R_model));
    }
}

static double annot3d_scale(const Annot3DInfo *a, const Transform3D &t, double w, double h) {
    double base = ((w < h ? w : h) * 0.38) / t.radius;
    if (const Annot3DPdfView *pv = annot_active_pdf_view(a)) {
        double s = 0.0;
        if (pv->projection == PDF3D_PROJ_ORTHO || (pv->projection == PDF3D_PROJ_PERSPECTIVE && t.pdfCamDist))
            s = pdf3d_projection_px_per_unit(pv->projection, pv->binding, pv->fov, pv->ortho_scale, t.camDist, w, h);

        if (s > base * 1e-3 && s < base * 1e3) base = s;
    }
    return base * exp((double)a->user_zoom_log);
}

static void annot3d_center(Annot3DInfo *a) {
    a->user_yaw = 0.0f;
    a->user_pitch = 0.0f;
    a->user_zoom_log = 0.0f;
    a->pan_x = 0.0f;
    a->pan_y = 0.0f;
    a->has_view_override = FALSE;
    a->last_view_preset = -1;
    a->view_preset_flip = 0;
    a->u3d_view_fov = 0.0f;
}

static bool annot3d_has_scene_lights(const Annot3DInfo *a) {
    if (a->light_scheme == PDF3D_LS_NONE) return false;
    if (a->light_scheme == PDF3D_LS_ARTWORK) return a->mesh_light_count > 0;
    return true;
}

static void annot3d_set_c2w_camera(Annot3DInfo *a, const float c2w[12], float co) {
    if (!a->mesh_positions || a->mesh_vertex_count == 0) return;
    float mn[3] = { 1e30f, 1e30f, 1e30f }, mx[3] = { -1e30f, -1e30f, -1e30f };
    for (guint32 i = 0; i < a->mesh_vertex_count; i++)
        for (int k = 0; k < 3; k++) {
            float c = a->mesh_positions[i * 3 + k];
            if (c < mn[k]) mn[k] = c;
            if (c > mx[k]) mx[k] = c;
        }
    float bc[3] = { (mn[0] + mx[0]) / 2, (mn[1] + mx[1]) / 2, (mn[2] + mx[2]) / 2 };
    float radius = 0.5f * sqrtf((mx[0] - mn[0]) * (mx[0] - mn[0]) + (mx[1] - mn[1]) * (mx[1] - mn[1]) + (mx[2] - mn[2]) * (mx[2] - mn[2]));
    if (!(radius > 1e-6f)) radius = 1.0f;
    pdf3d_c2w_view_rows(c2w, a->pdf_R);
    a->has_pdf_R = TRUE;
    memcpy(a->pdf_cam_pos, &c2w[9], sizeof(a->pdf_cam_pos));
    a->has_pdf_cam_pos = TRUE;
    float oc[3];
    float d = pdf3d_orbit_center(c2w, co, bc, oc);
    float ox = oc[0] - bc[0], oy = oc[1] - bc[1], oz = oc[2] - bc[2];

    if (d > 0.0f && sqrtf(ox * ox + oy * oy + oz * oz) <= 20.0f * radius) {
        memcpy(a->orbit_center, oc, sizeof(oc));
        a->has_orbit_center = TRUE;
    }
}

static gboolean annot3d_apply_pdf_view(Annot3DInfo *a, int idx) {
    if (!a->pdf_views || idx < 0 || (guint32)idx >= a->pdf_view_count) return FALSE;
    const Annot3DPdfView *v = &a->pdf_views[idx];
    annot3d_center(a);
    a->pdf_active_view = idx;

    a->has_pdf_R = FALSE;
    a->has_orbit_center = FALSE;
    a->has_pdf_cam_pos = FALSE;
    a->pdf_u3d_view = -1;
    if (v->ms == PDF3D_MS_M && v->has_c2w) {
        annot3d_set_c2w_camera(a, v->c2w, v->co);
    } else if (v->ms == PDF3D_MS_U3D && v->u3d_path[0] && a->views) {
        for (guint32 i = 0; i < a->view_count; i++)
            if (a->views[i].has_rotation && strcmp(a->views[i].name, v->u3d_path) == 0) {
                a->pdf_u3d_view = (int)i;
                break;
            }

        if (a->pdf_u3d_view >= 0 && a->views[a->pdf_u3d_view].has_position) {
            const Annot3DView *uv = &a->views[a->pdf_u3d_view];
            const float *r = uv->rotation;
            float c2w[12];
            for (int k = 0; k < 3; k++) {
                c2w[k] = -r[k * 3 + 0];
                c2w[3 + k] = r[k * 3 + 1];
                c2w[6 + k] = -r[k * 3 + 2];
                c2w[9 + k] = uv->position[k];
            }
            annot3d_set_c2w_camera(a, c2w, v->co);
        }
    }

    a->render_mode = v->render_mode >= 0 ? (int)v->render_mode : (int)RENDER3D_SHADED;
    a->light_scheme = v->lighting >= 0 ? (int)v->lighting : (int)PDF3D_LS_ARTWORK;
    a->light_user_override = FALSE;
    a->light_is_flat = (a->light_scheme == PDF3D_LS_NONE);
    a->has_bg_color = v->has_bg;
    memcpy(a->bg_color, v->bg, sizeof(a->bg_color));

    g_free(a->node_opacity);
    a->node_opacity = NULL;
    if (a->nodes) {
        for (guint32 n = 0; n < a->node_count; n++) a->nodes[n].visible = 1;

        model_tree_hide_frame_sequence(a->nodes[0].name, &a->nodes[0].visible, sizeof(Annot3DNode), a->node_count);
        guint32 end = v->na_start + v->na_count;
        if (a->pdf_view_nodes && end >= v->na_start && end <= a->pdf_view_node_count) {
            for (guint32 k = v->na_start; k < end; k++) {
                const Annot3DPdfNodeState &st = a->pdf_view_nodes[k];
                for (guint32 n = 0; n < a->node_count; n++) {
                    if (strcmp(a->nodes[n].name, st.name) != 0) continue;
                    if (st.visible >= 0) a->nodes[n].visible = (guint8)st.visible;
                    if (st.opacity >= 0.0f && st.opacity < 1.0f) {
                        if (!a->node_opacity) {
                            a->node_opacity = g_new(float, a->node_count);
                            for (guint32 m = 0; m < a->node_count; m++) a->node_opacity[m] = 1.0f;
                        }
                        a->node_opacity[n] = st.opacity;
                    }
                }
            }
        }
    }
    return TRUE;
}

struct Quat { float w, x, y, z; };

static Quat matrix_to_quat(const float R[9]) {
    float trace = R[0] + R[4] + R[8];
    Quat q;
    if (trace > 0.0f) {
        float s = 0.5f / sqrtf(trace + 1.0f);
        q.w = 0.25f / s;
        q.x = (R[7] - R[5]) * s;
        q.y = (R[2] - R[6]) * s;
        q.z = (R[3] - R[1]) * s;
    } else {
        if (R[0] > R[4] && R[0] > R[8]) {
            float s = 2.0f * sqrtf(1.0f + R[0] - R[4] - R[8]);
            q.w = (R[7] - R[5]) / s;
            q.x = 0.25f * s;
            q.y = (R[1] + R[3]) / s;
            q.z = (R[2] + R[6]) / s;
        } else if (R[4] > R[8]) {
            float s = 2.0f * sqrtf(1.0f + R[4] - R[0] - R[8]);
            q.w = (R[2] - R[6]) / s;
            q.x = (R[1] + R[3]) / s;
            q.y = 0.25f * s;
            q.z = (R[5] + R[7]) / s;
        } else {
            float s = 2.0f * sqrtf(1.0f + R[8] - R[0] - R[4]);
            q.w = (R[3] - R[1]) / s;
            q.x = (R[2] + R[6]) / s;
            q.y = (R[5] + R[7]) / s;
            q.z = 0.25f * s;
        }
    }
    float len = sqrtf(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
    if (len > 1e-6f) {
        q.w /= len; q.x /= len; q.y /= len; q.z /= len;
    }
    return q;
}

static void quat_to_matrix(const Quat &q, float R[9]) {
    float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
    float xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
    float wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;

    R[0] = 1.0f - 2.0f * (yy + zz);
    R[1] = 2.0f * (xy - wz);
    R[2] = 2.0f * (xz + wy);

    R[3] = 2.0f * (xy + wz);
    R[4] = 1.0f - 2.0f * (xx + zz);
    R[5] = 2.0f * (yz - wx);

    R[6] = 2.0f * (xz - wy);
    R[7] = 2.0f * (yz + wx);
    R[8] = 1.0f - 2.0f * (xx + yy);
}

static Quat quat_slerp(Quat q0, Quat q1, float t) {
    float dot = q0.w * q1.w + q0.x * q1.x + q0.y * q1.y + q0.z * q1.z;
    if (dot < 0.0f) {
        q1.w = -q1.w; q1.x = -q1.x; q1.y = -q1.y; q1.z = -q1.z;
        dot = -dot;
    }
    if (dot > 0.9995f) {
        Quat res = {
            q0.w + t * (q1.w - q0.w),
            q0.x + t * (q1.x - q0.x),
            q0.y + t * (q1.y - q0.y),
            q0.z + t * (q1.z - q0.z)
        };
        float len = sqrtf(res.w * res.w + res.x * res.x + res.y * res.y + res.z * res.z);
        if (len > 1e-6f) {
            res.w /= len; res.x /= len; res.y /= len; res.z /= len;
        }
        return res;
    }
    float theta_0 = acosf(fminf(fmaxf(dot, -1.0f), 1.0f));
    float theta = theta_0 * t;
    float sin_theta = sinf(theta);
    float sin_theta_0 = sinf(theta_0);
    float s0 = cosf(theta) - dot * sin_theta / sin_theta_0;
    float s1 = sin_theta / sin_theta_0;
    Quat res = {
        s0 * q0.w + s1 * q1.w,
        s0 * q0.x + s1 * q1.x,
        s0 * q0.y + s1 * q1.y,
        s0 * q0.z + s1 * q1.z
    };
    return res;
}

static float ease_quartic_in_out(float t) {
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    if (t < 0.5f) {
        return 8.0f * t * t * t * t;
    } else {
        float f = 1.0f - t;
        return 1.0f - 8.0f * f * f * f * f;
    }
}

static void get_view_preset_matrix(int preset, int flip, float R[9]) {
    static const float ORTHO_POS_X[9] = {
         0.0f, 0.0f, -1.0f,
         0.0f, 1.0f,  0.0f,
         1.0f, 0.0f,  0.0f,
    };
    static const float ORTHO_NEG_X[9] = {
         0.0f, 0.0f,  1.0f,
         0.0f, 1.0f,  0.0f,
        -1.0f, 0.0f,  0.0f,
    };
    static const float ORTHO_POS_Y[9] = {
         1.0f,  0.0f, 0.0f,
         0.0f,  0.0f, 1.0f,
         0.0f, -1.0f, 0.0f,
    };
    static const float ORTHO_NEG_Y[9] = {
        -1.0f,  0.0f, 0.0f,
         0.0f,  0.0f, 1.0f,
         0.0f,  1.0f, 0.0f,
    };
    static const float ORTHO_POS_Z[9] = {
         1.0f, 0.0f, 0.0f,
         0.0f, 1.0f, 0.0f,
         0.0f, 0.0f, 1.0f,
    };
    static const float ORTHO_NEG_Z[9] = {
        -1.0f, 0.0f,  0.0f,
         0.0f, 1.0f,  0.0f,
         0.0f, 0.0f, -1.0f,
    };
    static const float ISO_RAX = 0.6155f, ISO_RAY = 0.7854f;

    switch (preset) {
        case 0:
            memcpy(R, (flip & 1) ? ORTHO_NEG_X : ORTHO_POS_X, sizeof(float) * 9);
            break;
        case 1:
            memcpy(R, (flip & 1) ? ORTHO_NEG_Y : ORTHO_POS_Y, sizeof(float) * 9);
            break;
        case 2:
            memcpy(R, (flip & 1) ? ORTHO_NEG_Z : ORTHO_POS_Z, sizeof(float) * 9);
            break;
        default: {
            float yaw = (flip & 1) ? (ISO_RAY + 3.14159265f) : ISO_RAY;
            float pitch = (flip & 2) ? -ISO_RAX : ISO_RAX;
            float srx = sinf(pitch), crx = cosf(pitch);
            float sry = sinf(yaw), cry = cosf(yaw);
            R[0] = cry;  R[1] = sry * srx; R[2] = sry * crx;
            R[3] = 0.0f; R[4] = crx;       R[5] = -srx;
            R[6] = -sry; R[7] = cry * srx; R[8] = cry * crx;
            break;
        }
    }
}

static bool annot3d_pdf_view_is_custom(const Annot3DInfo *a, guint32 idx) {
    if (!a->pdf_views || idx >= a->pdf_view_count) return false;
    if ((int)idx == a->pdf_default_view) return false;
    const Annot3DPdfView *v = &a->pdf_views[idx];
    if (v->na_count > 0) return true;
    const Annot3DPdfView *d = (a->pdf_default_view >= 0 && (guint32)a->pdf_default_view < a->pdf_view_count)
        ? &a->pdf_views[a->pdf_default_view] : NULL;
    if (v->render_mode >= 0 && (!d || v->render_mode != d->render_mode)) return true;
    if (v->lighting >= 0 && (!d || v->lighting != d->lighting)) return true;
    if (v->has_bg && (!d || !d->has_bg || fabsf(v->bg[0] - d->bg[0]) > 1e-3f ||
                      fabsf(v->bg[1] - d->bg[1]) > 1e-3f || fabsf(v->bg[2] - d->bg[2]) > 1e-3f)) return true;

    float R[9];
    if (v->ms == PDF3D_MS_M && v->has_c2w) {
        pdf3d_c2w_view_rows(v->c2w, R);
    } else if (v->ms == PDF3D_MS_U3D) {
        bool found = false;
        for (guint32 i = 0; a->views && i < a->view_count && !found; i++) {
            if (!a->views[i].has_rotation || !a->views[i].name[0] || strcmp(a->views[i].name, v->u3d_path) != 0) continue;
            const float *vr = a->views[i].rotation;
            R[6] = vr[2]; R[7] = vr[5]; R[8] = vr[8];
            found = true;
        }
        if (!found) return true;
    } else {
        return false;
    }
    const float cos_tol = 0.99863f;
    for (int preset = 0; preset < 4; preset++) {
        for (int flip = 0; flip < 4; flip++) {
            float P[9];
            get_view_preset_matrix(preset, flip, P);
            if (R[6] * P[6] + R[7] * P[7] + R[8] * P[8] > cos_tol) return false;
        }
    }
    return true;
}

void gl3d_draw_grid(cairo_t *cr, Annot3DInfo *a, double ax, double ay, double aw, double ah) {
    Transform3D t;
    compute_3d_transform(a, &t);
    double boxSize = (aw < ah ? aw : ah) * 0.38;

    double grid_scale = boxSize / t.radius;
    double cxs = ax + aw / 2.0, cys = ay + ah / 2.0;

    const float camDist = t.radius * CAM3D_DIST_FACTOR;
    const float floor_y = -t.radius * 0.90f;

    const float extent_x = t.radius * 40.0f;
    const float extent_z = t.radius * 60.0f;
    const float spacing = t.radius * 0.6f;

    const int steps_x = (int)(extent_x / spacing);
    const int steps_z = (int)(extent_z / spacing);

    const float rz_front = fminf(t.radius * 10.0f, camDist * 0.82f);
    const float rz_back = -extent_z;

    cairo_set_line_width(cr, 1.0);

    for (int i = -steps_x; i <= steps_x; i++) {
        float coord_x = i * spacing;
        float norm_x = fabsf(coord_x) / extent_x;
        if (norm_x >= 1.0f) continue;
        float fade_x = (1.0f - norm_x) * (1.0f - norm_x);

        float rx0 = coord_x, ry0 = floor_y, rz0 = rz_back;
        float rx1 = coord_x, ry1 = floor_y, rz1 = rz_front;

        float pf0 = camDist / fmaxf(camDist - rz0, camDist * 0.02f);
        float pf1 = camDist / fmaxf(camDist - rz1, camDist * 0.02f);

        cairo_set_source_rgba(cr, 0.45, 0.52, 0.65, 0.28 * fade_x);
        cairo_move_to(cr, cxs + rx0 * pf0 * grid_scale, cys - ry0 * pf0 * grid_scale);
        cairo_line_to(cr, cxs + rx1 * pf1 * grid_scale, cys - ry1 * pf1 * grid_scale);
        cairo_stroke(cr);
    }

    for (int i = -steps_z; i <= steps_z; i++) {
        float coord_z = i * spacing;
        if (coord_z < rz_back || coord_z > rz_front) continue;

        float norm_z = (coord_z < 0.0f) ? (fabsf(coord_z) / extent_z) : (coord_z / rz_front);
        float fade_z = 1.0f - norm_z * 0.85f;
        if (fade_z <= 0.0f) continue;

        float rx0 = -extent_x, ry0 = floor_y, rz0 = coord_z;
        float rx1 =  extent_x, ry1 = floor_y, rz1 = coord_z;

        float pf0 = camDist / fmaxf(camDist - rz0, camDist * 0.02f);
        float pf1 = camDist / fmaxf(camDist - rz1, camDist * 0.02f);

        cairo_set_source_rgba(cr, 0.45, 0.52, 0.65, 0.28 * fade_z);
        cairo_move_to(cr, cxs + rx0 * pf0 * grid_scale, cys - ry0 * pf0 * grid_scale);
        cairo_line_to(cr, cxs + rx1 * pf1 * grid_scale, cys - ry1 * pf1 * grid_scale);
        cairo_stroke(cr);
    }
}

static const guint32 kPreviewMaxTriangles = 60000;
void gl3d_draw_mesh_preview(cairo_t *cr, Annot3DInfo *a, double ax, double ay, double aw, double ah) {
    guint32 vcount = a->mesh_vertex_count, tcount = a->mesh_triangle_count;

    Transform3D t;
    compute_3d_transform(a, &t);
    float cx = t.cx, cy = t.cy, cz = t.cz, radius = t.radius;
    float *R_model = t.R_model;

    const bool tex_ok = a->mesh_texture_rgba && a->mesh_texture_width > 0 && a->mesh_texture_height > 0
        && a->mesh_texcoords && a->mesh_tex_unit_ids && a->mesh_tex_units && a->mesh_tex_unit_count > 0;

    float *vx = g_try_new(float, vcount), *vy = g_try_new(float, vcount), *vz = g_try_new(float, vcount);
    if (!vx || !vy || !vz) { g_free(vx); g_free(vy); g_free(vz); return; }
    for (guint32 v = 0; v < vcount; v++) {
        float px = a->mesh_positions[v * 3 + 0] - cx;
        float py = a->mesh_positions[v * 3 + 1] - cy;
        float pz = a->mesh_positions[v * 3 + 2] - cz;
        vx[v] = R_model[0] * px + R_model[1] * py + R_model[2] * pz;
        vy[v] = R_model[3] * px + R_model[4] * py + R_model[5] * pz;
        vz[v] = R_model[6] * px + R_model[7] * py + R_model[8] * pz;
    }

    double scale = annot3d_scale(a, t, aw, ah);
    double cxs = ax + aw / 2.0, cys = ay + ah / 2.0;
    (void)radius;
    const float camDist = t.camDist;

    const guint32 tri_step = mesh_preview_step(tcount, kPreviewMaxTriangles);
    const guint32 ocount = (guint32)((tcount + tri_step - 1) / tri_step);
    DepthEntry *order = g_try_new(DepthEntry, ocount ? ocount : 1);
    if (!order) { g_free(vx); g_free(vy); g_free(vz); return; }
    for (guint32 k = 0; k < ocount; k++) {
        guint32 tri = k * tri_step;
        guint32 i0 = a->mesh_indices[tri * 3 + 0], i1 = a->mesh_indices[tri * 3 + 1], i2 = a->mesh_indices[tri * 3 + 2];
        order[k].z = (vz[i0] + vz[i1] + vz[i2]) / 3.0f;
        order[k].tri = (int)tri;
    }
    qsort(order, ocount, sizeof(DepthEntry), depth_entry_cmp);

    float lightx = 0.35f, lighty = 0.55f, lightz = 0.76f;
    if (a->light_azimuth != 0.0f || a->light_elevation != 0.0f) {
        float la = a->light_azimuth, le = a->light_elevation;
        lightx = cosf(le) * cosf(la);
        lighty = cosf(le) * sinf(la);
        lightz = sinf(le);
    }

    bool *tri_visible = nullptr;

    const bool by_node = annot_node_ranges_drawable(a);
    if (by_node) {
        tri_visible = g_try_new0(bool, tcount);
        for (guint32 n = 0; tri_visible && n < a->node_count; ++n) {
            if (!a->nodes[n].visible) continue;
            guint32 start = a->nodes[n].tri_start;
            guint32 end = start + a->nodes[n].tri_count;
            if (end > tcount) end = tcount;
            for (guint32 t = start; t < end; ++t) tri_visible[t] = true;
        }
    }

    for (guint32 oi = 0; oi < ocount; oi++) {
        int tri = order[oi].tri;
        if (by_node && !tri_visible) break;
        if (tri_visible && !tri_visible[tri]) continue;
        guint32 i0 = a->mesh_indices[tri * 3 + 0], i1 = a->mesh_indices[tri * 3 + 1], i2 = a->mesh_indices[tri * 3 + 2];

        float e1x = vx[i1] - vx[i0], e1y = vy[i1] - vy[i0], e1z = vz[i1] - vz[i0];
        float e2x = vx[i2] - vx[i0], e2y = vy[i2] - vy[i0], e2z = vz[i2] - vz[i0];
        float nx = e1y * e2z - e1z * e2y;
        float ny = e1z * e2x - e1x * e2z;
        float nz = e1x * e2y - e1y * e2x;
        float nlen = sqrtf(nx * nx + ny * ny + nz * nz);
        float shade = 0.85f;
        if (!a->light_is_flat && nlen > 1e-9f) {
            nx /= nlen; ny /= nlen; nz /= nlen;
            float dot = nx * lightx + ny * lighty + nz * lightz;
            if (dot < 0) dot = -dot;
            shade = 0.30f + 0.65f * dot;
        }

        float cr_r = 1.0f, cr_g = 1.0f, cr_b = 1.0f;
        if (a->mesh_colors) {
            cr_r = (a->mesh_colors[i0 * 3 + 0] + a->mesh_colors[i1 * 3 + 0] + a->mesh_colors[i2 * 3 + 0]) / (3.0f * 255.0f);
            cr_g = (a->mesh_colors[i0 * 3 + 1] + a->mesh_colors[i1 * 3 + 1] + a->mesh_colors[i2 * 3 + 1]) / (3.0f * 255.0f);
            cr_b = (a->mesh_colors[i0 * 3 + 2] + a->mesh_colors[i1 * 3 + 2] + a->mesh_colors[i2 * 3 + 2]) / (3.0f * 255.0f);
        }
        if (tex_ok) {

            float base[3] = { cr_r, cr_g, cr_b };
            for (int layer = 0; layer < 2; layer++) {
                guint16 unit = a->mesh_tex_unit_ids[i0 * 2 + layer];
                if (unit == 0 || unit >= a->mesh_tex_unit_count) continue;
                const float *uvs = (layer == 1 && a->mesh_texcoords2) ? a->mesh_texcoords2 : a->mesh_texcoords;
                float u = (uvs[i0 * 2 + 0] + uvs[i1 * 2 + 0] + uvs[i2 * 2 + 0]) / 3.0f;
                float v = (uvs[i0 * 2 + 1] + uvs[i1 * 2 + 1] + uvs[i2 * 2 + 1]) / 3.0f;
                const Annot3DTexUnit &tu = a->mesh_tex_units[unit];
                float at[2];
                tex_unit_atlas_uv(tu.rect, tu.repeat_u, tu.repeat_v, u, v, at);
                guint32 tx = (guint32)(at[0] * (float)a->mesh_texture_width);
                guint32 ty = (guint32)(at[1] * (float)a->mesh_texture_height);
                if (tx >= a->mesh_texture_width) tx = a->mesh_texture_width - 1;
                if (ty >= a->mesh_texture_height) ty = a->mesh_texture_height - 1;
                const guint8 *px = &a->mesh_texture_rgba[((size_t)ty * a->mesh_texture_width + tx) * 4];
                float texel[4] = { px[0] / 255.0f, px[1] / 255.0f, px[2] / 255.0f, px[3] / 255.0f };
                tex_blend_rgb(base, texel, tu.blend, tu.blend_factor, base);
            }
            cr_r = base[0]; cr_g = base[1]; cr_b = base[2];
        }

        float pf0 = camDist / fmaxf(camDist - vz[i0], camDist * 0.1f);
        float pf1 = camDist / fmaxf(camDist - vz[i1], camDist * 0.1f);
        float pf2 = camDist / fmaxf(camDist - vz[i2], camDist * 0.1f);
        double sx0 = cxs + vx[i0] * pf0 * scale, sy0 = cys - vy[i0] * pf0 * scale;
        double sx1 = cxs + vx[i1] * pf1 * scale, sy1 = cys - vy[i1] * pf1 * scale;
        double sx2 = cxs + vx[i2] * pf2 * scale, sy2 = cys - vy[i2] * pf2 * scale;

        cairo_move_to(cr, sx0, sy0);
        cairo_line_to(cr, sx1, sy1);
        cairo_line_to(cr, sx2, sy2);
        cairo_close_path(cr);
        float ramp_r = 0.15f + 0.30f * shade;
        float ramp_g = 0.20f + 0.45f * shade;
        float ramp_b = 0.25f + 0.65f * shade;
        cairo_set_source_rgb(cr, cr_r * ramp_r, cr_g * ramp_g, cr_b * ramp_b);
        cairo_fill_preserve(cr);
        cairo_set_source_rgba(cr, 0.15, 0.18, 0.24, 0.25);
        cairo_set_line_width(cr, 0.6);
        cairo_stroke(cr);
    }
    g_free(tri_visible);

    if (a->mesh_line_count > 0 && a->mesh_line_indices) {
        const guint32 lstep = mesh_preview_step(a->mesh_line_count, kPreviewMaxTriangles);
        for (guint32 li = 0; li < a->mesh_line_count; li += lstep) {
            guint32 i0 = a->mesh_line_indices[li * 2 + 0], i1 = a->mesh_line_indices[li * 2 + 1];
            if (i0 < vcount && i1 < vcount) {
                float pf0 = camDist / fmaxf(camDist - vz[i0], camDist * 0.1f);
                float pf1 = camDist / fmaxf(camDist - vz[i1], camDist * 0.1f);
                double sx0 = cxs + vx[i0] * pf0 * scale, sy0 = cys - vy[i0] * pf0 * scale;
                double sx1 = cxs + vx[i1] * pf1 * scale, sy1 = cys - vy[i1] * pf1 * scale;
                cairo_move_to(cr, sx0, sy0);
                cairo_line_to(cr, sx1, sy1);
                float lr = a->mesh_colors ? (a->mesh_colors[i0 * 3 + 0] / 255.0f) : 0.8f;
                float lg = a->mesh_colors ? (a->mesh_colors[i0 * 3 + 1] / 255.0f) : 0.8f;
                float lb = a->mesh_colors ? (a->mesh_colors[i0 * 3 + 2] / 255.0f) : 0.8f;
                cairo_set_source_rgb(cr, lr, lg, lb);
                cairo_set_line_width(cr, 1.2);
                cairo_stroke(cr);
            }
        }
    }

    if (a->mesh_point_count > 0 && a->mesh_point_indices) {
        const guint32 pstep = mesh_preview_step(a->mesh_point_count, kPreviewMaxTriangles);
        for (guint32 pi = 0; pi < a->mesh_point_count; pi += pstep) {
            guint32 i0 = a->mesh_point_indices[pi];
            if (i0 < vcount) {
                float pf0 = camDist / fmaxf(camDist - vz[i0], camDist * 0.1f);
                double sx0 = cxs + vx[i0] * pf0 * scale, sy0 = cys - vy[i0] * pf0 * scale;
                float pr = a->mesh_colors ? (a->mesh_colors[i0 * 3 + 0] / 255.0f) : 0.8f;
                float pg = a->mesh_colors ? (a->mesh_colors[i0 * 3 + 1] / 255.0f) : 0.8f;
                float pb = a->mesh_colors ? (a->mesh_colors[i0 * 3 + 2] / 255.0f) : 0.8f;
                cairo_set_source_rgb(cr, pr, pg, pb);
                cairo_arc(cr, sx0, sy0, 2.0, 0, 2.0 * G_PI);
                cairo_fill(cr);
            }
        }
    }

    g_free(order);
    g_free(vx); g_free(vy); g_free(vz);
}

enum {
    ACT3D_ORTHO_X = 0, ACT3D_ORTHO_Y = 1, ACT3D_ORTHO_Z = 2, ACT3D_ISO = 3,
    ACT3D_CENTRA,
    ACT3D_NAV_ROTATE, ACT3D_NAV_PAN,
    ACT3D_LIGHT_TOGGLE,
    ACT3D_MODEL_TREE,
    ACT3D_DOWNLOAD,
    ACT3D_ANIM_PLAY,
};

static std::string gl3d_node_label(const Annot3DInfo *a, guint32 i) {
    if (a->nodes[i].name[0]) return a->nodes[i].name;
    char buf[64];
    snprintf(buf, sizeof(buf), _("Component %zu"), (size_t)i + 1);
    return buf;
}

static GtkWidget *gl3d_icon_button(const char *const *icon_candidates,
                                    const char *fallback_label, const char *tooltip) {
    GtkIconTheme *theme = gtk_icon_theme_get_for_display(gdk_display_get_default());
    GtkWidget *btn = NULL;
    for (int i = 0; icon_candidates[i]; i++) {
        if (gtk_icon_theme_has_icon(theme, icon_candidates[i])) {
            btn = gtk_button_new_from_icon_name(icon_candidates[i]);
            break;
        }
    }
    if (!btn) btn = gtk_button_new_with_label(fallback_label);
    gtk_widget_set_tooltip_text(btn, tooltip);
    return btn;
}

static GtkWidget *gl3d_icon_toggle_button(const char *const *icon_candidates,
                                           const char *fallback_label, const char *tooltip) {
    GtkIconTheme *theme = gtk_icon_theme_get_for_display(gdk_display_get_default());
    GtkWidget *btn = gtk_toggle_button_new();
    const char *icon = NULL;
    if (icon_candidates) {
        for (int i = 0; icon_candidates[i]; i++) {
            if (gtk_icon_theme_has_icon(theme, icon_candidates[i])) { icon = icon_candidates[i]; break; }
        }
    }
    if (icon) gtk_button_set_icon_name(GTK_BUTTON(btn), icon);
    else gtk_button_set_label(GTK_BUTTON(btn), fallback_label);
    gtk_widget_set_tooltip_text(btn, tooltip);
    return btn;
}

static void gl3d_flat_unless_active(GObject *obj, GParamSpec *, gpointer) {
    gboolean on = FALSE;
    g_object_get(obj, "active", &on, NULL);
    if (on) gtk_widget_remove_css_class(GTK_WIDGET(obj), "flat");
    else gtk_widget_add_css_class(GTK_WIDGET(obj), "flat");
}

static void gl3d_pressed_look(GtkWidget *btn) {
    g_signal_connect(btn, "notify::active", G_CALLBACK(gl3d_flat_unless_active), NULL);
    gl3d_flat_unless_active(G_OBJECT(btn), NULL, NULL);
}

static GLuint compile_3d_shader(GLenum type, const char *version_line, const char *body) {
    GLuint s = glCreateShader(type);
    const char *srcs[2] = { version_line, body };
    glShaderSource(s, 2, srcs, NULL);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(s, sizeof(log), NULL, log);
        LOG_UI("3D GL: shader compile error: %s", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

struct ProgramBinaryCache {
    bool valid = false;
    GdkGLAPI api = GDK_GL_API_GL;
    GLenum format = 0;
    std::vector<char> data;
};
static ProgramBinaryCache g_program_binary;

static bool program_binary_supported() {
    if (epoxy_is_desktop_gl()) return epoxy_gl_version() >= 41 || epoxy_has_gl_extension("GL_ARB_get_program_binary");
    return epoxy_gl_version() >= 30;
}

static GLuint load_cached_program_binary(GdkGLAPI api) {
    if (!g_program_binary.valid || g_program_binary.api != api || !program_binary_supported()) return 0;
    while (glGetError() != GL_NO_ERROR) {}
    GLuint prog = glCreateProgram();
    glProgramBinary(prog, g_program_binary.format, g_program_binary.data.data(), (GLsizei)g_program_binary.data.size());
    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (ok && glGetError() == GL_NO_ERROR) return prog;
    LOG_UI("3D GL: program binary rejected by the driver, recompiling");
    glDeleteProgram(prog);
    g_program_binary.valid = false;
    return 0;
}

static void store_program_binary(GLuint prog, GdkGLAPI api) {
    if (!program_binary_supported()) return;
    while (glGetError() != GL_NO_ERROR) {}
    GLint len = 0;
    glGetProgramiv(prog, GL_PROGRAM_BINARY_LENGTH, &len);
    if (len <= 0 || glGetError() != GL_NO_ERROR) return;
    std::vector<char> buf((size_t)len);
    GLsizei got = 0;
    GLenum fmt = 0;
    glGetProgramBinary(prog, len, &got, &fmt, buf.data());
    if (got <= 0 || glGetError() != GL_NO_ERROR) return;
    buf.resize((size_t)got);
    g_program_binary.data = std::move(buf);
    g_program_binary.format = fmt;
    g_program_binary.api = api;
    g_program_binary.valid = true;
}

static GLuint compile_3d_shader_program(GdkGLAPI api) {
    if (GLuint cached = load_cached_program_binary(api)) return cached;

    const char *version_line = (api == GDK_GL_API_GLES) ? "#version 300 es\n" : "#version 150\n";

    static const char *vs_body =
        "precision highp float;\n"
        "in vec3 aPos;\n"
        "in vec3 aColor;\n"
        "in vec2 aTexCoord;\n"
        "in vec3 aNormal;\n"
        "in float aMaterial;\n"
        "in vec2 aTexCoord2;\n"
        "in vec2 aTexUnits;\n"
        "uniform mat4 uMVP;\n"
        "uniform float uCamDist;\n"
        "uniform float uDepthR;\n"
        "uniform vec2 uPan;\n"
        "out vec3 vPos;\n"
        "out vec3 vColor;\n"
        "out vec2 vTexCoord;\n"
        "out vec2 vTexCoord2;\n"
        "out vec3 vWorld;\n"
        "out vec3 vNormal;\n"
        "flat out float vMaterial;\n"
        "flat out vec2 vTexUnits;\n"
        "void main() {\n"
        "    vPos = (uMVP * vec4(aPos, 1.0)).xyz;\n"
        "    vColor = aColor;\n"
        "    vTexCoord = aTexCoord;\n"
        "    vTexCoord2 = aTexCoord2;\n"
        "    vTexUnits = aTexUnits;\n"
        "    vWorld = aPos;\n"
        "    vNormal = aNormal;\n"
        "    vMaterial = aMaterial;\n"

        "    float w = uCamDist - vPos.z;\n"
        "    float zlo = max(-uDepthR, -uCamDist);\n"
        "    float zd = (-vPos.z - zlo) / (uDepthR - zlo) * 2.0 - 1.0;\n"
        "    gl_Position = vec4(vPos.x * uCamDist + uPan.x * w, vPos.y * uCamDist + uPan.y * w, zd * w, w);\n"

        "    gl_PointSize = 4.5;\n"
        "}\n";

    static const char *fs_body =
        "precision highp float;\n"
        "in vec3 vPos;\n"
        "in vec3 vColor;\n"
        "in vec2 vTexCoord;\n"
        "in vec2 vTexCoord2;\n"
        "in vec3 vWorld;\n"
        "in vec3 vNormal;\n"
        "flat in float vMaterial;\n"
        "flat in vec2 vTexUnits;\n"
        "uniform vec3 uLightDir;\n"
        "uniform bool uFlatLight;\n"
        "uniform bool uPrimitive;\n"
        "uniform int uRenderMode;\n"
        "uniform bool uHasTexture;\n"
        "uniform sampler2D uTexture;\n"
        "uniform sampler2D uTexUnits;\n"
        "uniform bool uHasUV2;\n"
        "uniform vec4 uCustomColor;\n"
        "uniform bool uUseCustomColor;\n"
        "uniform bool uHasMaterials;\n"
        "uniform sampler2D uMaterials;\n"
        "uniform int uPass;\n"
        "uniform vec4 uNodeTint;\n"
        "uniform float uNodeOpacity;\n"
        "uniform int uLightMode;\n"
        "uniform mat3 uViewRot;\n"
        "uniform vec3 uEye;\n"
        "uniform int uLightCount;\n"
        "uniform int uLType[8];\n"
        "uniform vec3 uLColor[8];\n"
        "uniform vec3 uLPos[8];\n"
        "uniform vec3 uLDir[8];\n"
        "uniform vec3 uLAtt[8];\n"
        "uniform vec3 uLSpot[8];\n"
        "out vec4 fragColor;\n"
        "vec3 applyTexUnit(int u, vec2 uv, vec3 base) {\n"
        "    if (u <= 0) return base;\n"
        "    vec4 r = texelFetch(uTexUnits, ivec2(0, u), 0);\n"
        "    vec4 f = texelFetch(uTexUnits, ivec2(1, u), 0);\n"
        "    vec2 w = vec2(f.x > 0.5 ? fract(uv.x) : clamp(uv.x, 0.0, 1.0),\n"
        "                  f.y > 0.5 ? fract(uv.y) : clamp(uv.y, 0.0, 1.0));\n"
        "    vec4 t = textureLod(uTexture, r.xy + w * r.zw, 0.0);\n"
        "    int mode = int(f.z + 0.5);\n"
        "    float k = f.w < 0.0 ? t.a : f.w;\n"
        "    if (mode == 1) return min(base + t.rgb, vec3(1.0));\n"
        "    if (mode == 2) return t.rgb;\n"
        "    if (mode == 3) return mix(base, t.rgb, k);\n"
        "    return base * t.rgb;\n"
        "}\n"
        "void main() {\n"
        "    if (uUseCustomColor) {\n"
        "        fragColor = uCustomColor;\n"
        "        return;\n"
        "    }\n"
        "    vec3 mAmb = vec3(0.2); vec3 mSpec = vec3(0.0); vec3 mEmis = vec3(0.0);\n"
        "    float refl = 0.0; float opacity = 1.0; bool transparent = false;\n"
        "    if (uHasMaterials) {\n"
        "        int m = int(vMaterial + 0.5);\n"
        "        vec4 t0 = texelFetch(uMaterials, ivec2(0, m), 0);\n"
        "        vec4 t1 = texelFetch(uMaterials, ivec2(1, m), 0);\n"
        "        vec4 t2 = texelFetch(uMaterials, ivec2(2, m), 0);\n"
        "        vec4 t3 = texelFetch(uMaterials, ivec2(3, m), 0);\n"
        "        mAmb = t0.rgb; mSpec = t1.rgb; refl = t1.a; mEmis = t2.rgb; opacity = t2.a;\n"
        "        transparent = t3.a > 0.5;\n"
        "    }\n"
        "    if (uNodeOpacity < 0.999) transparent = true;\n"
        "    if (uPass == 0 && transparent) discard;\n"
        "    if (uPass == 1 && !transparent) discard;\n"
        "    vec3 base = vColor;\n"
        "    if (uHasTexture) {\n"
        "        base = applyTexUnit(int(vTexUnits.x + 0.5), vTexCoord, base);\n"
        "        base = applyTexUnit(int(vTexUnits.y + 0.5), uHasUV2 ? vTexCoord2 : vTexCoord, base);\n"
        "    }\n"
        "    if (uNodeTint.a > 0.0) base = uNodeTint.rgb;\n"
        "    float shininess = max(refl * 128.0, 1.0);\n"
        "    bool shaded = !uFlatLight && (uRenderMode == 0 || uRenderMode == 2 || uRenderMode == 4 || uRenderMode == 8);\n"
        "    bool hasN = length(vNormal) > 0.5;\n"
        "    if (uPrimitive && !hasN) shaded = false;\n"
        "    vec3 col;\n"
        "    if (!shaded) {\n"
        "        col = base * vec3(0.15 + 0.30 * 0.85, 0.20 + 0.45 * 0.85, 0.25 + 0.65 * 0.85);\n"
        "    } else if (uLightMode == 1 && uLightCount > 0) {\n"
        "        vec3 ng = normalize(cross(dFdx(vWorld), dFdy(vWorld)));\n"
        "        vec3 V = normalize(uEye - vWorld);\n"
        "        if (dot(ng, V) < 0.0) ng = -ng;\n"
        "        vec3 n = ng;\n"
        "        if (hasN) { n = normalize(vNormal); if (dot(n, ng) < 0.0) n = -n; }\n"
        "        if (uPrimitive) n = normalize(vNormal);\n"
        "        col = mEmis;\n"
        "        for (int i = 0; i < 8; i++) {\n"
        "            if (i >= uLightCount) break;\n"
        "            if (uLType[i] == 0) { col += uLColor[i] * mAmb; continue; }\n"
        "            vec3 L; float att = 1.0;\n"
        "            if (uLType[i] == 1) {\n"
        "                L = -uLDir[i];\n"
        "            } else {\n"
        "                vec3 d = uLPos[i] - vWorld;\n"
        "                float dist = length(d);\n"
        "                L = d / max(dist, 1e-6);\n"
        "                att = 1.0 / max(uLAtt[i].x + uLAtt[i].y * dist + uLAtt[i].z * dist * dist, 1e-6);\n"
        "                if (uLType[i] == 3) {\n"
        "                    float c = dot(-L, uLDir[i]);\n"
        "                    att *= (c >= uLSpot[i].x) ? pow(max(c, 0.0), uLSpot[i].y) : 0.0;\n"
        "                }\n"
        "            }\n"
        "            float nl = max(dot(n, L), 0.0);\n"
        "            col += att * nl * uLColor[i] * base;\n"
        "            if (nl > 0.0 && (uLSpot[i].z > 1.5 ? refl > 0.0 : uLSpot[i].z > 0.5)) {\n"
        "                vec3 H = normalize(L + V);\n"
        "                col += att * uLColor[i] * mSpec * pow(max(dot(n, H), 0.0), shininess);\n"
        "            }\n"
        "        }\n"
        "    } else {\n"
        "        vec3 n = normalize(cross(dFdx(vPos), dFdy(vPos)));\n"
        "        if (hasN) n = normalize(uViewRot * normalize(vNormal));\n"
        "        if (n.z < 0.0) n = -n;\n"
        "        float diff = abs(dot(n, uLightDir));\n"
        "        float shade = 0.30 + 0.65 * diff;\n"
        "        col = base * vec3(0.15 + 0.30 * shade, 0.20 + 0.45 * shade, 0.25 + 0.65 * shade);\n"
        "        float nl = dot(n, uLightDir);\n"
        "        if (nl > 0.0 && refl > 0.0) {\n"
        "            vec3 H = normalize(uLightDir + vec3(0.0, 0.0, 1.0));\n"
        "            col += mSpec * pow(max(dot(n, H), 0.0), shininess);\n"
        "        }\n"
        "        col += mEmis;\n"
        "    }\n"
        "    float alpha = (uRenderMode == 2) ? 0.40 * opacity * uNodeOpacity : ((uPass == 1) ? opacity * uNodeOpacity : 1.0);\n"
        "    fragColor = vec4(min(col, vec3(1.0)), alpha);\n"
        "}\n";

    GLuint vs = compile_3d_shader(GL_VERTEX_SHADER, version_line, vs_body);
    GLuint fs = compile_3d_shader(GL_FRAGMENT_SHADER, version_line, fs_body);

    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return 0;
    }
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glBindAttribLocation(prog, 0, "aPos");
    glBindAttribLocation(prog, 1, "aColor");
    glBindAttribLocation(prog, 2, "aTexCoord");
    glBindAttribLocation(prog, 3, "aNormal");
    glBindAttribLocation(prog, 4, "aMaterial");
    glBindAttribLocation(prog, 5, "aTexCoord2");
    glBindAttribLocation(prog, 6, "aTexUnits");
    if (program_binary_supported()) glProgramParameteri(prog, GL_PROGRAM_BINARY_RETRIEVABLE_HINT, GL_TRUE);
    glLinkProgram(prog);
    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetProgramInfoLog(prog, sizeof(log), NULL, log);
        LOG_UI("3D GL: program link error: %s", log);
        glDeleteProgram(prog);
        prog = 0;
    } else {
        store_program_binary(prog, api);
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return prog;
}

struct Gl3DPanel {
    Tab *tab;
    Annot3DInfo *annot;
    GtkWidget *canvas_fixed;
    GtkWidget *gl_area = nullptr;
    GtkWidget *toolbar = nullptr;

    GtkWidget *toolbar_row = nullptr;
    GtkWidget *compact_box = nullptr;
    GtkWidget *compact_btn = nullptr;
    GtkWidget *compact_rev = nullptr;
    GtkWidget *compact_scroll = nullptr;
    bool toolbar_compact = false;

    GtkWidget *view_overlay = nullptr;

    GtkWidget *bg_area = nullptr;

    GtkWidget *resize_grips[4] = { nullptr, nullptr, nullptr, nullptr };
    double resize_start[4] = { 0, 0, 0, 0 };

    double resize_origin_x = 0, resize_origin_y = 0;
    bool resizing = false;

    int block_hover = 0;
    guint grips_hide_timeout = 0;
    static constexpr int RESIZE_GRIP_PX = 14;
    static constexpr double RESIZE_MIN_PX = 120.0;
    GtkWidget *zoom_osd = nullptr;
    guint zoom_osd_timeout = 0;
    bool zoom_osd_hovered = false;
    static constexpr double ZOOM_OSD_IDLE_OPACITY = 0.55;
    float zoom_osd_shown_log = 0.0f;
    float pinch_start_zoom_log = 0.0f;

    GtkWidget *nav_menu_btn = nullptr;
    GtkWidget *nav_popover = nullptr;
    GtkWidget *render_menu_btn = nullptr;
    GtkWidget *render_popover = nullptr;
    GtkWidget *btn_x = nullptr, *btn_y = nullptr, *btn_z = nullptr, *btn_iso = nullptr;
    GtkWidget *light_btn = nullptr;

    std::string light_scene_icon = "light-3d-default-symbolic";
    GtkWidget *tree_btn = nullptr;
    GtkWidget *model_tree_win = nullptr;

    std::vector<int32_t> tree_eff;
    std::vector<uint32_t> tree_order, tree_pos, tree_size, tree_shown;
    std::vector<std::vector<uint32_t>> tree_children;

    GtkTreeListModel *tree_model = nullptr;
    GtkWidget *tree_list_view = nullptr;

    bool tree_syncing = false;
    int selected_node_id = -1;

    std::vector<float> user_opacity;
    std::vector<std::array<float, 4>> user_tint;

    int menu_node_id = -1;
    GSimpleActionGroup *node_actions = nullptr;
    GtkWidget *gl_menu = nullptr;
    GtkWidget *obj_data_label = nullptr;

    double drag_start_x = 0, drag_start_y = 0;
    guint reveal_idle_id = 0;

    struct ColorRequest {
        Gl3DPanel *panel;
        GCancellable *cancel;
    };
    ColorRequest *color_request = nullptr;
    std::vector<GtkWidget *> nav_item_buttons;
    std::vector<GtkWidget *> render_item_buttons;

    GtkWidget *views_menu_btn = nullptr;
    std::vector<GtkWidget *> view_item_buttons;

    GLuint program = 0;
    GLuint vao = 0, vbo = 0, ebo = 0, cbo = 0;
    GLuint pbo = 0, lbo = 0, tbo = 0, texture = 0;
    GLuint wbo = 0;

    GLuint nbo = 0, mbo = 0, material_tex = 0;

    GLuint tbo2 = 0, ubo = 0, tex_units_tex = 0;
    bool has_uv2 = false;
    bool has_transparent = false;
    GLuint bbox_vao = 0, bbox_vbo = 0, bbox_ebo = 0;
    guint32 index_count = 0;
    guint32 point_index_count = 0, line_index_count = 0;
    guint32 wire_index_count = 0;
    gboolean buffers_ready = FALSE;

    bool gl_failed = false;

    bool node_ranges_drawable = false;

    std::vector<float> node_centroid;

    GLuint thick_program = 0, thick_vao = 0, thick_vbo = 0;
    bool thick_tried = false;
    std::vector<bool> thick_node;

    bool anim_ready = false;

    bool frame_ready = false;
    size_t frame_count = 0;
    double frame_dt = 0.04;
    long frame_shown = -1;
    bool anim_playing = false;
    bool anim_gpu_dirty = false;
    bool anim_has_loop = false;
    bool anim_syncing = false;
    int anim_ui_playing = -1;
    double anim_time = 0.0;
    double anim_period = 0.0;
    gint64 anim_last_us = 0;
    guint anim_play_tick_id = 0;
    std::vector<uint32_t> anim_owner;
    std::vector<float> anim_deltas;
    std::vector<float> anim_scratch;
    std::vector<uint8_t> anim_moved;
    GtkWidget *anim_play_btn = nullptr;
    GtkWidget *anim_scale = nullptr;

    gboolean anim_active = FALSE;
    gint64 anim_start_time = 0;
    static const gint64 ANIM_DURATION_US = 280000;
    Quat anim_q_start = { 1.0f, 0.0f, 0.0f, 0.0f };
    Quat anim_q_target = { 1.0f, 0.0f, 0.0f, 0.0f };
    guint anim_tick_id = 0;

    gboolean dragging = FALSE;

    gboolean drag_pan = FALSE;

    gboolean drag_from_middle = FALSE;
    float drag_start_yaw = 0, drag_start_pitch = 0;
    float drag_start_pan_x = 0, drag_start_pan_y = 0;

    static void watchWidget(GtkWidget *&w) {
        if (w) g_object_add_weak_pointer(G_OBJECT(w), (gpointer *)&w);
    }
    static void unwatchWidget(GtkWidget *&w) {
        if (w) g_object_remove_weak_pointer(G_OBJECT(w), (gpointer *)&w);
        w = nullptr;
    }

    Gl3DPanel(Tab *tab_, Annot3DInfo *annot_, GtkWidget *canvas_fixed_)
        : tab(tab_), annot(annot_), canvas_fixed(canvas_fixed_) {
        watchWidget(canvas_fixed);
        gl_area = gtk_gl_area_new();
        watchWidget(gl_area);
        gtk_gl_area_set_auto_render(GTK_GL_AREA(gl_area), FALSE);

        gtk_gl_area_set_has_depth_buffer(GTK_GL_AREA(gl_area), TRUE);

        g_signal_connect(gl_area, "realize", G_CALLBACK(onRealize), this);
        g_signal_connect(gl_area, "unrealize", G_CALLBACK(onUnrealize), this);
        g_signal_connect(gl_area, "render", G_CALLBACK(onRender), this);

        GtkGesture *drag = gtk_gesture_drag_new();
        gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(drag), GDK_BUTTON_PRIMARY);
        g_signal_connect(drag, "drag-begin", G_CALLBACK(onDragBegin), this);
        g_signal_connect(drag, "drag-update", G_CALLBACK(onDragUpdate), this);
        g_signal_connect(drag, "drag-end", G_CALLBACK(onDragEnd), this);
        gtk_widget_add_controller(gl_area, GTK_EVENT_CONTROLLER(drag));

        GtkGesture *pan_drag = gtk_gesture_drag_new();
        gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(pan_drag), GDK_BUTTON_MIDDLE);
        g_signal_connect(pan_drag, "drag-begin", G_CALLBACK(onPanDragBegin), this);
        g_signal_connect(pan_drag, "drag-update", G_CALLBACK(onPanDragUpdate), this);
        g_signal_connect(pan_drag, "drag-end", G_CALLBACK(onPanDragEnd), this);
        gtk_widget_add_controller(gl_area, GTK_EVENT_CONTROLLER(pan_drag));

        GtkGesture *menu_click = gtk_gesture_click_new();
        gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(menu_click), GDK_BUTTON_SECONDARY);
        g_signal_connect(menu_click, "released", G_CALLBACK(+[](GtkGestureClick *, int, double x, double y, gpointer user_data) {
            auto *self = static_cast<Gl3DPanel *>(user_data);
            int id = self->pickNodeAt(x, y);
            self->setSelectedNode(id, true);
            if (id >= 0) self->popupNodeMenu(id, self->gl_area, x, y);
        }), this);
        gtk_widget_add_controller(gl_area, GTK_EVENT_CONTROLLER(menu_click));
        buildNodeActions();

        GtkEventController *scroll_ctrl = gtk_event_controller_scroll_new(GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
        g_signal_connect(scroll_ctrl, "scroll", G_CALLBACK(onScroll), this);
        gtk_widget_add_controller(gl_area, scroll_ctrl);

        GtkGesture *pinch = gtk_gesture_zoom_new();
        g_signal_connect(pinch, "begin", G_CALLBACK(+[](GtkGesture *, GdkEventSequence *, gpointer user_data) {
            auto *self = static_cast<Gl3DPanel *>(user_data);
            self->pinch_start_zoom_log = self->annot->user_zoom_log;
        }), this);
        g_signal_connect(pinch, "scale-changed", G_CALLBACK(+[](GtkGestureZoom *, double scale, gpointer user_data) {
            auto *self = static_cast<Gl3DPanel *>(user_data);
            if (scale > 0.0) self->setUserZoom(self->pinch_start_zoom_log + log(scale));
        }), this);
        gtk_widget_add_controller(gl_area, GTK_EVENT_CONTROLLER(pinch));

        bg_area = gtk_drawing_area_new();
        watchWidget(bg_area);
        gtk_widget_set_can_target(bg_area, FALSE);
        gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(bg_area), +[](GtkDrawingArea *, cairo_t *cr, int w, int h, gpointer user_data) {
            auto *self = static_cast<Gl3DPanel *>(user_data);
            if (!self->annot || self->gl_failed) return;
            gl3d_draw_annot_background(cr, self->annot, 0, 0, w, h);
            if (self->annot->mesh_vertex_count > 0) gl3d_draw_grid(cr, self->annot, 0, 0, w, h);
        }, this, nullptr);
        gtk_fixed_put(GTK_FIXED(canvas_fixed), bg_area, 0, 0);

        view_overlay = gtk_overlay_new();
        watchWidget(view_overlay);
        gtk_overlay_set_child(GTK_OVERLAY(view_overlay), gl_area);
        buildZoomOsd();
        gtk_fixed_put(GTK_FIXED(canvas_fixed), view_overlay, 0, 0);

        initAnimation();
        toolbar_row = g_object_ref_sink(buildToolbar());
        toolbar = gtk_scrolled_window_new();
        watchWidget(toolbar);
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(toolbar), GTK_POLICY_AUTOMATIC, GTK_POLICY_NEVER);
        gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(toolbar), toolbar_row);
        gtk_fixed_put(GTK_FIXED(canvas_fixed), toolbar, 0, 0);
        buildCompactButton();
        buildResizeGrips();
    }

    void buildResizeGrips() {
        static const char *const cursors[4] = { "nw-resize", "ne-resize", "sw-resize", "se-resize" };
        for (int c = 0; c < 4; ++c) {
            GtkWidget *g = gtk_drawing_area_new();
            gtk_widget_set_size_request(g, RESIZE_GRIP_PX, RESIZE_GRIP_PX);
            gtk_widget_set_cursor_from_name(g, cursors[c]);
            gtk_widget_set_tooltip_text(g, _("Drag to resize the 3D view; double-click to restore the original size"));
            gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(g), +[](GtkDrawingArea *, cairo_t *cr, int w, int h, gpointer data) {
                const int corner = GPOINTER_TO_INT(data);
                const bool left = corner == ANNOT3D_CORNER_NW || corner == ANNOT3D_CORNER_SW;
                const bool top = corner == ANNOT3D_CORNER_NW || corner == ANNOT3D_CORNER_NE;

                const double m = 1.0, len = w - 2.0;
                const double cx = left ? m : w - m, cy = top ? m : h - m;
                const double sx = left ? 1.0 : -1.0, sy = top ? 1.0 : -1.0;
                cairo_move_to(cr, cx + sx * len, cy);
                cairo_line_to(cr, cx, cy);
                cairo_line_to(cr, cx, cy + sy * len);
                cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
                cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
                cairo_set_source_rgba(cr, 1, 1, 1, 0.9);
                cairo_set_line_width(cr, 4.0);
                cairo_stroke_preserve(cr);
                cairo_set_source_rgba(cr, 0.15, 0.15, 0.15, 0.95);
                cairo_set_line_width(cr, 2.0);
                cairo_stroke(cr);
            }, GINT_TO_POINTER(c), nullptr);
            g_object_set_data(G_OBJECT(g), "corner", GINT_TO_POINTER(c));

            GtkGesture *drag = gtk_gesture_drag_new();
            gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(drag), GDK_BUTTON_PRIMARY);
            g_signal_connect(drag, "drag-begin", G_CALLBACK((+[](GtkGestureDrag *gd, double x, double y, gpointer user_data) {
                auto *self = static_cast<Gl3DPanel *>(user_data);
                GtkWidget *w = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gd));
                graphene_point_t in, out;
                in.x = (float)x;
                in.y = (float)y;
                double px = 0, py = 0;
                self->resizing = GTK_IS_WIDGET(self->canvas_fixed) &&
                                 gtk_widget_compute_point(w, self->canvas_fixed, &in, &out) &&
                                 tab_3d_annot_display_rect(self->tab, self->annot, self->resize_start) &&
                                 tab_3d_annot_page_origin(self->tab, self->annot, &px, &py);

                if (self->resizing) { self->resize_origin_x = out.x - px; self->resize_origin_y = out.y - py; }
            })), this);
            g_signal_connect(drag, "drag-update", G_CALLBACK((+[](GtkGestureDrag *gd, double, double, gpointer user_data) {
                auto *self = static_cast<Gl3DPanel *>(user_data);
                if (!self->resizing) return;
                GtkWidget *w = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gd));
                double x, y;
                if (!gtk_gesture_get_point(GTK_GESTURE(gd), nullptr, &x, &y)) return;
                graphene_point_t in, out;
                in.x = (float)x;
                in.y = (float)y;
                if (!gtk_widget_compute_point(w, self->canvas_fixed, &in, &out)) return;
                double px = 0, py = 0;
                if (!tab_3d_annot_page_origin(self->tab, self->annot, &px, &py)) return;
                int corner = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "corner"));
                tab_resize_3d_annot(self->tab, self->annot, self->resize_start, corner,
                                    out.x - px - self->resize_origin_x, out.y - py - self->resize_origin_y, RESIZE_MIN_PX);
            })), this);
            g_signal_connect(drag, "drag-end", G_CALLBACK((+[](GtkGestureDrag *, double, double, gpointer user_data) {
                auto *self = static_cast<Gl3DPanel *>(user_data);
                self->resizing = false;
                if (self->block_hover <= 0) self->armGripsHide();
            })), this);
            gtk_widget_add_controller(g, GTK_EVENT_CONTROLLER(drag));

            GtkGesture *dbl = gtk_gesture_click_new();
            gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(dbl), GDK_BUTTON_PRIMARY);
            g_signal_connect(dbl, "pressed", G_CALLBACK((+[](GtkGestureClick *, int n_press, double, double, gpointer user_data) {
                auto *self = static_cast<Gl3DPanel *>(user_data);
                if (n_press == 2) tab_reset_3d_annot_rect(self->tab, self->annot);
            })), this);
            gtk_widget_add_controller(g, GTK_EVENT_CONTROLLER(dbl));

            gtk_widget_set_opacity(g, ZOOM_OSD_IDLE_OPACITY);
            trackBlockHover(g);
            resize_grips[c] = g;
            watchWidget(resize_grips[c]);
            gtk_fixed_put(GTK_FIXED(canvas_fixed), g, 0, 0);
        }
        trackBlockHover(view_overlay);
        trackBlockHover(toolbar);
    }

    void setGripsOpacity(double o) {
        for (GtkWidget *g : resize_grips)
            if (GTK_IS_WIDGET(g)) gtk_widget_set_opacity(g, o);
    }

    void armGripsHide() {
        if (grips_hide_timeout) g_source_remove(grips_hide_timeout);
        grips_hide_timeout = g_timeout_add(250, +[](gpointer user_data) -> gboolean {
            auto *self = static_cast<Gl3DPanel *>(user_data);
            self->grips_hide_timeout = 0;
            if (self->block_hover <= 0 && !self->resizing) self->setGripsOpacity(ZOOM_OSD_IDLE_OPACITY);
            return G_SOURCE_REMOVE;
        }, this);
    }

    void trackBlockHover(GtkWidget *w) {
        if (!GTK_IS_WIDGET(w)) return;
        GtkEventController *motion = gtk_event_controller_motion_new();
        g_signal_connect(motion, "enter", G_CALLBACK((+[](GtkEventControllerMotion *, double, double, gpointer user_data) {
            auto *self = static_cast<Gl3DPanel *>(user_data);
            self->block_hover++;
            if (self->grips_hide_timeout) g_source_remove(self->grips_hide_timeout);
            self->grips_hide_timeout = 0;
            self->setGripsOpacity(1.0);
        })), this);
        g_signal_connect(motion, "leave", G_CALLBACK((+[](GtkEventControllerMotion *, gpointer user_data) {
            auto *self = static_cast<Gl3DPanel *>(user_data);
            if (self->block_hover > 0) self->block_hover--;
            if (self->block_hover == 0) self->armGripsHide();
        })), this);
        gtk_widget_add_controller(w, motion);
    }

    void buildCompactButton() {
        static const char *const more_icons[] = {
            "view-more-symbolic", "view-more-horizontal-symbolic", "open-menu-symbolic", NULL
        };
        GtkIconTheme *theme = gtk_icon_theme_get_for_display(gdk_display_get_default());
        const char *icon = nullptr;
        for (int i = 0; more_icons[i]; i++)
            if (gtk_icon_theme_has_icon(theme, more_icons[i])) { icon = more_icons[i]; break; }
        compact_btn = gtk_toggle_button_new();
        watchWidget(compact_btn);
        if (icon) gtk_button_set_icon_name(GTK_BUTTON(compact_btn), icon);
        else gtk_button_set_label(GTK_BUTTON(compact_btn), "\u22EF");
        gtk_widget_add_css_class(compact_btn, "osd");
        gl3d_pressed_look(compact_btn);
        gtk_widget_set_valign(compact_btn, GTK_ALIGN_END);
        gtk_widget_set_focusable(compact_btn, FALSE);
        gtk_widget_set_tooltip_text(compact_btn, _("3D tools"));
        gtk_accessible_update_property(GTK_ACCESSIBLE(compact_btn), GTK_ACCESSIBLE_PROPERTY_LABEL, _("3D tools"), -1);
        g_signal_connect(compact_btn, "toggled", G_CALLBACK(+[](GtkToggleButton *b, gpointer user_data) {
            auto *self = static_cast<Gl3DPanel *>(user_data);
            if (GTK_IS_REVEALER(self->compact_rev))
                gtk_revealer_set_reveal_child(GTK_REVEALER(self->compact_rev), gtk_toggle_button_get_active(b));
        }), this);

        compact_scroll = gtk_scrolled_window_new();
        watchWidget(compact_scroll);
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(compact_scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_NEVER);

        gtk_scrolled_window_set_propagate_natural_width(GTK_SCROLLED_WINDOW(compact_scroll), TRUE);
        gtk_scrolled_window_set_max_content_width(GTK_SCROLLED_WINDOW(compact_scroll), 1);
        compact_rev = gtk_revealer_new();
        watchWidget(compact_rev);
        gtk_revealer_set_transition_type(GTK_REVEALER(compact_rev), GTK_REVEALER_TRANSITION_TYPE_SLIDE_RIGHT);
        gtk_revealer_set_transition_duration(GTK_REVEALER(compact_rev), 160);
        gtk_revealer_set_child(GTK_REVEALER(compact_rev), compact_scroll);

        compact_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
        watchWidget(compact_box);
        gtk_widget_set_halign(compact_box, GTK_ALIGN_START);
        gtk_widget_set_valign(compact_box, GTK_ALIGN_END);
        gtk_widget_set_margin_start(compact_box, 6);
        gtk_widget_set_margin_bottom(compact_box, 6);
        gtk_box_append(GTK_BOX(compact_box), compact_btn);
        gtk_box_append(GTK_BOX(compact_box), compact_rev);
        gtk_widget_set_visible(compact_box, FALSE);
        gtk_overlay_add_overlay(GTK_OVERLAY(view_overlay), compact_box);
    }

    void setToolbarCompact(bool compact) {
        if (compact == toolbar_compact || !toolbar_row || !GTK_IS_WIDGET(toolbar) ||
            !GTK_IS_WIDGET(compact_box) || !GTK_IS_WIDGET(compact_scroll)) return;
        toolbar_compact = compact;
        if (compact) {
            gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(toolbar), nullptr);
            gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(compact_scroll), toolbar_row);
        } else {
            gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(compact_btn), FALSE);
            gtk_revealer_set_reveal_child(GTK_REVEALER(compact_rev), FALSE);
            gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(compact_scroll), nullptr);
            gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(toolbar), toolbar_row);
        }
        gtk_widget_set_visible(compact_box, compact);
        gtk_widget_set_visible(toolbar, !compact);
    }

    ~Gl3DPanel() {
        if (anim_tick_id != 0) {
            if (GTK_IS_WIDGET(gl_area)) gtk_widget_remove_tick_callback(gl_area, anim_tick_id);
            anim_tick_id = 0;
        }
        if (anim_play_tick_id != 0) {
            if (GTK_IS_WIDGET(gl_area)) gtk_widget_remove_tick_callback(gl_area, anim_play_tick_id);
            anim_play_tick_id = 0;
        }

        if (gl_menu && GTK_IS_WIDGET(gl_menu)) gtk_widget_unparent(gl_menu);
        unwatchWidget(gl_menu);

        if (compact_scroll && GTK_IS_SCROLLED_WINDOW(compact_scroll))
            gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(compact_scroll), nullptr);
        if (toolbar && GTK_IS_SCROLLED_WINDOW(toolbar))
            gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(toolbar), nullptr);
        unwatchWidget(compact_scroll);
        unwatchWidget(compact_rev);
        unwatchWidget(compact_btn);
        unwatchWidget(compact_box);
        if (toolbar_row) { g_object_unref(toolbar_row); toolbar_row = nullptr; }
        if (GTK_IS_FIXED(canvas_fixed)) {
            if (GTK_IS_WIDGET(view_overlay)) gtk_fixed_remove(GTK_FIXED(canvas_fixed), view_overlay);
            if (GTK_IS_WIDGET(toolbar)) gtk_fixed_remove(GTK_FIXED(canvas_fixed), toolbar);
            for (GtkWidget *&g : resize_grips)
                if (GTK_IS_WIDGET(g)) gtk_fixed_remove(GTK_FIXED(canvas_fixed), g);
            if (GTK_IS_WIDGET(bg_area)) gtk_fixed_remove(GTK_FIXED(canvas_fixed), bg_area);
        }
        for (GtkWidget *&g : resize_grips) unwatchWidget(g);
        unwatchWidget(bg_area);
        if (model_tree_win && GTK_IS_WINDOW(model_tree_win)) {
            gtk_window_destroy(GTK_WINDOW(model_tree_win));
        }
        unwatchWidget(model_tree_win);

        if (zoom_osd_timeout) g_source_remove(zoom_osd_timeout);
        if (grips_hide_timeout) g_source_remove(grips_hide_timeout);
        if (reveal_idle_id) g_source_remove(reveal_idle_id);

        if (color_request) {
            color_request->panel = nullptr;
            g_cancellable_cancel(color_request->cancel);
        }
        if (node_actions) g_object_unref(node_actions);

        unwatchWidget(toolbar);
        unwatchWidget(view_overlay);
        unwatchWidget(gl_area);
        unwatchWidget(canvas_fixed);
    }

    void reposition(double ax, double ay, double aw, double ah) {

        int natural_w = 0;
        if (toolbar_row) gtk_widget_measure(toolbar_row, GTK_ORIENTATION_HORIZONTAL, -1, nullptr, &natural_w, nullptr, nullptr);
        setToolbarCompact(gl3d_toolbar_fit_compact(toolbar_compact, (int)ceil(aw), (int)ceil(ah), natural_w) != 0);
        if (toolbar_compact && GTK_IS_WIDGET(compact_btn) && GTK_IS_SCROLLED_WINDOW(compact_scroll)) {

            int btn_w = 0;
            gtk_widget_measure(compact_btn, GTK_ORIENTATION_HORIZONTAL, -1, nullptr, &btn_w, nullptr, nullptr);
            int max_w = (int)floor(aw) - btn_w - 4 - 6 - 6;
            gtk_scrolled_window_set_max_content_width(GTK_SCROLLED_WINDOW(compact_scroll), max_w < 1 ? 1 : max_w);
        }
        double toolbar_h = toolbar_compact ? 0.0 : TOOLBAR_3D_HEIGHT;
        double gl_h = ah - toolbar_h;
        if (gl_h < 1.0) gl_h = 1.0;
        if (GTK_IS_WIDGET(bg_area)) {
            gtk_fixed_move(GTK_FIXED(canvas_fixed), bg_area, ax, ay);
            gtk_widget_set_size_request(bg_area, (int)ceil(aw), (int)ceil(ah));
        }
        gtk_fixed_move(GTK_FIXED(canvas_fixed), view_overlay, ax, ay);
        gtk_widget_set_size_request(gl_area, (int)ceil(aw), (int)ceil(gl_h));
        gtk_fixed_move(GTK_FIXED(canvas_fixed), toolbar, ax, ay + gl_h);
        gtk_widget_set_size_request(toolbar, (int)ceil(aw), (int)ceil(TOOLBAR_3D_HEIGHT));

        double bottom = ay + ah;
        if (!toolbar_compact && GTK_IS_WIDGET(toolbar)) {
            int tb_nat = 0;
            gtk_widget_measure(toolbar, GTK_ORIENTATION_VERTICAL, (int)ceil(aw), nullptr, &tb_nat, nullptr, nullptr);
            bottom = ay + gl_h + std::max((double)tb_nat, TOOLBAR_3D_HEIGHT);
        }
        if (GTK_IS_WIDGET(bg_area)) gtk_widget_set_size_request(bg_area, (int)ceil(aw), (int)ceil(bottom - ay));

        const double gx[4] = { ax, ax + aw - RESIZE_GRIP_PX, ax, ax + aw - RESIZE_GRIP_PX };
        const double gy[4] = { ay, ay, bottom - RESIZE_GRIP_PX, bottom - RESIZE_GRIP_PX };
        for (int c = 0; c < 4; ++c)
            if (GTK_IS_WIDGET(resize_grips[c])) gtk_fixed_move(GTK_FIXED(canvas_fixed), resize_grips[c], gx[c], gy[c]);
    }

    void handleRealize() {
        [[maybe_unused]] const gint64 t_realize_us = g_get_monotonic_time();
        gtk_gl_area_make_current(GTK_GL_AREA(gl_area));
        if (GError *err = gtk_gl_area_get_error(GTK_GL_AREA(gl_area))) {
            failGl(err->message);
            return;
        }
        if (!annot->mesh_positions || annot->mesh_vertex_count == 0) return;
        [[maybe_unused]] const gint64 t_ctx_us = g_get_monotonic_time();

        program = compile_3d_shader_program(gtk_gl_area_get_api(GTK_GL_AREA(gl_area)));
        if (!program) {
            failGl("shaders not compiled (details above in the log)");
            return;
        }
        [[maybe_unused]] const gint64 t_shader_us = g_get_monotonic_time();
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glGenBuffers(1, &ebo);
        glGenBuffers(1, &cbo);
        glGenBuffers(1, &pbo);
        glGenBuffers(1, &lbo);
        glGenBuffers(1, &tbo);
        glGenBuffers(1, &wbo);
        glGenBuffers(1, &nbo);
        glGenBuffers(1, &mbo);
        glGenBuffers(1, &tbo2);
        glGenBuffers(1, &ubo);

        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(sizeof(float) * 3 * annot->mesh_vertex_count),
                     annot->mesh_positions, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, NULL);
        glEnableVertexAttribArray(0);

        glBindBuffer(GL_ARRAY_BUFFER, cbo);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(3 * annot->mesh_vertex_count),
                     annot->mesh_colors, GL_STATIC_DRAW);
        glVertexAttribPointer(1, 3, GL_UNSIGNED_BYTE, GL_TRUE, 0, NULL);
        glEnableVertexAttribArray(1);

        {

            const bool tex_ok = annot->mesh_texture_rgba && annot->mesh_texture_width && annot->mesh_texture_height
                && annot->mesh_texcoords && annot->mesh_tex_unit_ids && annot->mesh_tex_units
                && annot->mesh_tex_unit_count > 0;
            std::vector<float> uv;
            const float *uv_src = tex_ok ? annot->mesh_texcoords : NULL;
            if (!uv_src) {
                uv.assign((size_t)annot->mesh_vertex_count * 2, 0.0f);
                uv_src = uv.data();
            }
            glBindBuffer(GL_ARRAY_BUFFER, tbo);
            glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(sizeof(float) * 2 * annot->mesh_vertex_count),
                         uv_src, GL_STATIC_DRAW);
            glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 0, NULL);
            glEnableVertexAttribArray(2);

            has_uv2 = tex_ok && annot->mesh_texcoords2;
            glBindBuffer(GL_ARRAY_BUFFER, tbo2);
            glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(sizeof(float) * 2 * annot->mesh_vertex_count),
                         has_uv2 ? annot->mesh_texcoords2 : uv_src, GL_STATIC_DRAW);
            glVertexAttribPointer(5, 2, GL_FLOAT, GL_FALSE, 0, NULL);
            glEnableVertexAttribArray(5);

            std::vector<guint16> no_units;
            const guint16 *ids = tex_ok ? annot->mesh_tex_unit_ids : NULL;
            if (!ids) {
                no_units.assign((size_t)annot->mesh_vertex_count * 2, 0);
                ids = no_units.data();
            }
            glBindBuffer(GL_ARRAY_BUFFER, ubo);
            glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(sizeof(guint16) * 2 * annot->mesh_vertex_count),
                         ids, GL_STATIC_DRAW);
            glVertexAttribPointer(6, 2, GL_UNSIGNED_SHORT, GL_FALSE, 0, NULL);
            glEnableVertexAttribArray(6);

            if (tex_ok) {
                std::vector<float> texels((size_t)annot->mesh_tex_unit_count * 8);
                for (guint32 u = 0; u < annot->mesh_tex_unit_count; u++) {
                    const Annot3DTexUnit &tu = annot->mesh_tex_units[u];
                    float *t = &texels[(size_t)u * 8];
                    t[0] = tu.rect[0]; t[1] = tu.rect[1]; t[2] = tu.rect[2]; t[3] = tu.rect[3];
                    t[4] = tu.repeat_u ? 1.0f : 0.0f; t[5] = tu.repeat_v ? 1.0f : 0.0f;
                    t[6] = (float)tu.blend; t[7] = tu.blend_factor;
                }
                glGenTextures(1, &tex_units_tex);
                glBindTexture(GL_TEXTURE_2D, tex_units_tex);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, 2, (GLsizei)annot->mesh_tex_unit_count, 0,
                             GL_RGBA, GL_FLOAT, texels.data());

                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glBindTexture(GL_TEXTURE_2D, 0);
            }
        }
        {
            std::vector<float> zeros;
            const float *n_src = annot->mesh_normals;
            if (!n_src) {
                zeros.assign((size_t)annot->mesh_vertex_count * 3, 0.0f);
                n_src = zeros.data();
            }
            glBindBuffer(GL_ARRAY_BUFFER, nbo);
            glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(sizeof(float) * 3 * annot->mesh_vertex_count),
                         n_src, GL_STATIC_DRAW);
            glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, 0, NULL);
            glEnableVertexAttribArray(3);

            std::vector<guint16> ids((size_t)annot->mesh_vertex_count, 0);
            has_transparent = false;
            if (annot->mesh_material_ids && annot->mesh_materials && annot->mesh_material_count > 0) {
                for (guint32 v = 0; v < annot->mesh_vertex_count; v++) {
                    guint16 m = annot->mesh_material_ids[v];
                    ids[v] = m < annot->mesh_material_count ? m : 0;
                }
                std::vector<float> texels((size_t)annot->mesh_material_count * 16);
                for (guint32 m = 0; m < annot->mesh_material_count; m++) {
                    const Annot3DMaterial &mt = annot->mesh_materials[m];
                    float *t = &texels[(size_t)m * 16];
                    t[0] = mt.ambient[0];  t[1] = mt.ambient[1];  t[2] = mt.ambient[2];  t[3] = 1.0f;
                    t[4] = mt.specular[0]; t[5] = mt.specular[1]; t[6] = mt.specular[2]; t[7] = mt.reflectivity;
                    t[8] = mt.emissive[0]; t[9] = mt.emissive[1]; t[10] = mt.emissive[2]; t[11] = mt.opacity;
                    t[12] = mt.diffuse[0]; t[13] = mt.diffuse[1]; t[14] = mt.diffuse[2]; t[15] = mt.transparent ? 1.0f : 0.0f;
                    if (mt.transparent) has_transparent = true;
                }
                glGenTextures(1, &material_tex);
                glBindTexture(GL_TEXTURE_2D, material_tex);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, 4, (GLsizei)annot->mesh_material_count, 0,
                             GL_RGBA, GL_FLOAT, texels.data());

                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glBindTexture(GL_TEXTURE_2D, 0);
            }
            glBindBuffer(GL_ARRAY_BUFFER, mbo);
            glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(sizeof(guint16) * annot->mesh_vertex_count),
                         ids.data(), GL_STATIC_DRAW);
            glVertexAttribPointer(4, 1, GL_UNSIGNED_SHORT, GL_FALSE, 0, NULL);
            glEnableVertexAttribArray(4);
        }
        if (tex_units_tex) {
            glGenTextures(1, &texture);
            glBindTexture(GL_TEXTURE_2D, texture);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei)annot->mesh_texture_width,
                         (GLsizei)annot->mesh_texture_height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                         annot->mesh_texture_rgba);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glBindTexture(GL_TEXTURE_2D, 0);
        }

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(sizeof(guint32) * 3 * annot->mesh_triangle_count),
                     annot->mesh_indices, GL_STATIC_DRAW);

        [[maybe_unused]] const gint64 t_vbo_us = g_get_monotonic_time();

        wire_index_count = annot->mesh_triangle_count * 6;
        if (annot->mesh_triangle_count > 0 && annot->mesh_indices) {
            std::vector<guint32> wire_indices(wire_index_count);
            for (guint32 tri = 0; tri < annot->mesh_triangle_count; tri++) {
                guint32 i0 = annot->mesh_indices[tri * 3 + 0];
                guint32 i1 = annot->mesh_indices[tri * 3 + 1];
                guint32 i2 = annot->mesh_indices[tri * 3 + 2];
                wire_indices[tri * 6 + 0] = i0;
                wire_indices[tri * 6 + 1] = i1;
                wire_indices[tri * 6 + 2] = i1;
                wire_indices[tri * 6 + 3] = i2;
                wire_indices[tri * 6 + 4] = i2;
                wire_indices[tri * 6 + 5] = i0;
            }
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, wbo);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(sizeof(guint32) * wire_index_count),
                         wire_indices.data(), GL_STATIC_DRAW);
        }

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, pbo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(sizeof(guint32) * annot->mesh_point_count),
                     annot->mesh_point_indices, GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, lbo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(sizeof(guint32) * 2 * annot->mesh_line_count),
                     annot->mesh_line_indices, GL_STATIC_DRAW);
        glBindVertexArray(0);

        [[maybe_unused]] const gint64 t_wire_us = g_get_monotonic_time();

        float minx = 1e30f, miny = 1e30f, minz = 1e30f;
        float maxx = -1e30f, maxy = -1e30f, maxz = -1e30f;
        for (guint32 v = 0; v < annot->mesh_vertex_count; v++) {
            float vx = annot->mesh_positions[v * 3 + 0];
            float vy = annot->mesh_positions[v * 3 + 1];
            float vz = annot->mesh_positions[v * 3 + 2];
            if (vx < minx) minx = vx;
            if (vx > maxx) maxx = vx;
            if (vy < miny) miny = vy;
            if (vy > maxy) maxy = vy;
            if (vz < minz) minz = vz;
            if (vz > maxz) maxz = vz;
        }
        if (minx > maxx) { minx = -1.0f; maxx = 1.0f; miny = -1.0f; maxy = 1.0f; minz = -1.0f; maxz = 1.0f; }
        float bbox_verts[8 * 3] = {
            minx, miny, minz,
            maxx, miny, minz,
            maxx, maxy, minz,
            minx, maxy, minz,
            minx, miny, maxz,
            maxx, miny, maxz,
            maxx, maxy, maxz,
            minx, maxy, maxz,
        };
        static const guint32 bbox_indices[24] = {
            0,1, 1,2, 2,3, 3,0,
            4,5, 5,6, 6,7, 7,4,
            0,4, 1,5, 2,6, 3,7
        };
        glGenVertexArrays(1, &bbox_vao);
        glGenBuffers(1, &bbox_vbo);
        glGenBuffers(1, &bbox_ebo);
        glBindVertexArray(bbox_vao);
        glBindBuffer(GL_ARRAY_BUFFER, bbox_vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(bbox_verts), bbox_verts, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, NULL);
        glEnableVertexAttribArray(0);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, bbox_ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(bbox_indices), bbox_indices, GL_STATIC_DRAW);
        glBindVertexArray(0);

        index_count = annot->mesh_triangle_count * 3;
        point_index_count = annot->mesh_point_count;
        line_index_count = annot->mesh_line_count * 2;
        node_ranges_drawable = annot_node_ranges_drawable(annot);
        computeNodeCentroids();
        buffers_ready = TRUE;
        [[maybe_unused]] const gint64 t_end_us = g_get_monotonic_time();
        LOG_UI("gl3d realize: %u vertices, %u triangles, %u nodes: %.1f ms on the UI thread "
               "(context %.1f, program %.1f, buffers %.1f, wireframe indices %.1f, bbox+centroids %.1f)",
               annot->mesh_vertex_count, annot->mesh_triangle_count, annot->node_count,
               (t_end_us - t_realize_us) / 1000.0, (t_ctx_us - t_realize_us) / 1000.0,
               (t_shader_us - t_ctx_us) / 1000.0, (t_vbo_us - t_shader_us) / 1000.0,
               (t_wire_us - t_vbo_us) / 1000.0, (t_end_us - t_wire_us) / 1000.0);
    }

    void handleUnrealize() {
        gtk_gl_area_make_current(GTK_GL_AREA(gl_area));
        if (gtk_gl_area_get_error(GTK_GL_AREA(gl_area)) != NULL) return;
        if (buffers_ready) {
            glDeleteVertexArrays(1, &vao);
            glDeleteBuffers(1, &vbo);
            glDeleteBuffers(1, &ebo);
            glDeleteBuffers(1, &cbo);
            glDeleteBuffers(1, &pbo);
            glDeleteBuffers(1, &lbo);
            glDeleteBuffers(1, &tbo);
            glDeleteBuffers(1, &wbo);
            glDeleteBuffers(1, &nbo);
            glDeleteBuffers(1, &mbo);
            glDeleteBuffers(1, &tbo2);
            glDeleteBuffers(1, &ubo);
            if (material_tex) { glDeleteTextures(1, &material_tex); material_tex = 0; }
            if (tex_units_tex) { glDeleteTextures(1, &tex_units_tex); tex_units_tex = 0; }
            glDeleteVertexArrays(1, &bbox_vao);
            glDeleteBuffers(1, &bbox_vbo);
            glDeleteBuffers(1, &bbox_ebo);
            if (texture) { glDeleteTextures(1, &texture); texture = 0; }
            glDeleteProgram(program);
            freeThickLines();
            buffers_ready = FALSE;
        }
    }

    bool nodeOpacityActive() const {
        if (!node_ranges_drawable) return false;
        for (guint32 n = 0; n < annot->node_count; ++n)
            if (annot->nodes[n].visible && nodeOpacity(n) < 0.999f) return true;
        return false;
    }

    float nodeOpacity(guint32 n) const {
        float op = annot->node_opacity ? annot->node_opacity[n] : 1.0f;
        if (n < user_opacity.size()) op *= user_opacity[n];
        return op;
    }

    void computeNodeCentroids() {
        node_centroid.assign((size_t)annot->node_count * 3, 0.0f);
        if (!node_ranges_drawable) return;
        for (guint32 n = 0; n < annot->node_count; ++n) {
            const Annot3DNode &nd = annot->nodes[n];
            double sum[3] = { 0, 0, 0 };
            guint32 cnt = 0;
            for (guint32 i = nd.tri_start * 3; i < (nd.tri_start + nd.tri_count) * 3; ++i) {
                const float *p = &annot->mesh_positions[annot->mesh_indices[i] * 3];
                sum[0] += p[0]; sum[1] += p[1]; sum[2] += p[2];
                ++cnt;
            }
            if (cnt == 0) continue;
            for (int k = 0; k < 3; ++k) node_centroid[n * 3 + k] = (float)(sum[k] / cnt);
        }
    }

    bool drawNodeTriangles(guint32 n, GLenum mode, GLint opLoc, GLint tintLoc) {
        const Annot3DNode &nd = annot->nodes[n];
        if (!nd.visible || nd.tri_count == 0) return false;
        float op = nodeOpacity(n);
        if (op <= 0.001f) return false;
        glUniform1f(opLoc, op);

        if (n < user_tint.size()) glUniform4fv(tintLoc, 1, user_tint[n].data());
        else glUniform4f(tintLoc, 0.0f, 0.0f, 0.0f, 0.0f);
        const void *offset = (const void *)(uintptr_t)(nd.tri_start * 3 * sizeof(guint32));
        glDrawElements(mode, (GLsizei)(nd.tri_count * 3), GL_UNSIGNED_INT, offset);
        return true;
    }

    void renderMeshTriangles(GLenum mode = GL_TRIANGLES) {
        if (node_ranges_drawable) {
            GLint opLoc = glGetUniformLocation(program, "uNodeOpacity");
            GLint tintLoc = glGetUniformLocation(program, "uNodeTint");
            for (guint32 n = 0; n < annot->node_count; ++n) drawNodeTriangles(n, mode, opLoc, tintLoc);
            glUniform1f(opLoc, 1.0f);
            glUniform4f(tintLoc, 0.0f, 0.0f, 0.0f, 0.0f);
        } else if (index_count > 0) {
            glDrawElements(mode, (GLsizei)index_count, GL_UNSIGNED_INT, NULL);
        }
    }

    void renderMeshTrianglesBackToFront(const Transform3D &t) {
        if (!node_ranges_drawable || node_centroid.size() != (size_t)annot->node_count * 3) {
            renderMeshTriangles(GL_TRIANGLES);
            return;
        }
        const float *R = t.R_model;
        std::vector<std::pair<float, guint32>> order;
        order.reserve(annot->node_count);
        for (guint32 n = 0; n < annot->node_count; ++n) {
            const float *c = &node_centroid[n * 3];
            float z = R[6] * (c[0] - t.cx) + R[7] * (c[1] - t.cy) + R[8] * (c[2] - t.cz);
            order.emplace_back(z, n);
        }
        std::stable_sort(order.begin(), order.end(),
                         [](const std::pair<float, guint32> &a, const std::pair<float, guint32> &b) { return a.first < b.first; });
        GLint opLoc = glGetUniformLocation(program, "uNodeOpacity");
        GLint tintLoc = glGetUniformLocation(program, "uNodeTint");
        for (const auto &e : order) drawNodeTriangles(e.second, GL_TRIANGLES, opLoc, tintLoc);
        glUniform1f(opLoc, 1.0f);
        glUniform4f(tintLoc, 0.0f, 0.0f, 0.0f, 0.0f);
    }

    void renderMeshWires() {
        if (node_ranges_drawable) {
            for (guint32 n = 0; n < annot->node_count; ++n) {
                const Annot3DNode &nd = annot->nodes[n];
                if (!nd.visible || nd.tri_count == 0) continue;
                const void *offset = (const void *)(uintptr_t)(nd.tri_start * 6 * sizeof(guint32));
                glDrawElements(GL_LINES, (GLsizei)(nd.tri_count * 6), GL_UNSIGNED_INT, offset);
            }
        } else if (wire_index_count > 0) {
            glDrawElements(GL_LINES, (GLsizei)wire_index_count, GL_UNSIGNED_INT, NULL);
        }
    }

    void drawNodePointsLines(guint32 n, float op, GLint opLoc, GLint tintLoc) {
        const Annot3DNode &nd = annot->nodes[n];
        glUniform1f(opLoc, op);
        if (n < user_tint.size()) glUniform4fv(tintLoc, 1, user_tint[n].data());
        else glUniform4f(tintLoc, 0.0f, 0.0f, 0.0f, 0.0f);

        if (nd.point_count > 0 && point_index_count > 0 &&
            mesh_range_ok(nd.point_start, nd.point_count, point_index_count)) {
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, pbo);
            const void *offset = (const void *)(uintptr_t)(nd.point_start * sizeof(guint32));
            glDrawElements(GL_POINTS, (GLsizei)nd.point_count, GL_UNSIGNED_INT, offset);
        }
        if (nd.line_count > 0 && line_index_count > 0 &&
            mesh_range_ok(nd.line_start, nd.line_count, line_index_count / 2)) {
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, lbo);
            const void *offset = (const void *)(uintptr_t)(nd.line_start * 2 * sizeof(guint32));
            glDrawElements(GL_LINES, (GLsizei)(nd.line_count * 2), GL_UNSIGNED_INT, offset);
        }
    }

    void renderPointLineSets(const Transform3D *t = nullptr) {
        if (annot->node_count > 0 && annot->nodes) {
            GLint opLoc = glGetUniformLocation(program, "uNodeOpacity");
            GLint tintLoc = glGetUniformLocation(program, "uNodeTint");
            GLint passLoc = glGetUniformLocation(program, "uPass");
            std::vector<std::pair<float, guint32>> transparent;
            for (guint32 n = 0; n < annot->node_count; ++n) {
                const Annot3DNode &nd = annot->nodes[n];
                if (!nd.visible || (nd.point_count == 0 && nd.line_count == 0)) continue;
                float op = nodeOpacity(n);
                if (op <= 0.001f) continue;
                if (op < 0.999f) {
                    float z = 0.0f;
                    if (t) {
                        const float *R = t->R_model;
                        float c[3] = { 0.5f * (nd.bbox_min[0] + nd.bbox_max[0]), 0.5f * (nd.bbox_min[1] + nd.bbox_max[1]),
                                       0.5f * (nd.bbox_min[2] + nd.bbox_max[2]) };
                        z = R[6] * (c[0] - t->cx) + R[7] * (c[1] - t->cy) + R[8] * (c[2] - t->cz);
                    }
                    transparent.emplace_back(z, n);
                    continue;
                }
                drawNodePointsLines(n, op, opLoc, tintLoc);
            }
            if (t) renderThickLines(*t, false);
            if (!transparent.empty()) {
                std::stable_sort(transparent.begin(), transparent.end(),
                                 [](const std::pair<float, guint32> &a, const std::pair<float, guint32> &b) { return a.first < b.first; });
                glUniform1i(passLoc, 1);
                glEnable(GL_BLEND);
                glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
                glDepthMask(GL_FALSE);
                for (const auto &e : transparent) drawNodePointsLines(e.second, nodeOpacity(e.second), opLoc, tintLoc);
                if (t) renderThickLines(*t, true);
                glDepthMask(GL_TRUE);
                glDisable(GL_BLEND);
                glUniform1i(passLoc, 2);
            }
            glUniform1f(opLoc, 1.0f);
            glUniform4f(tintLoc, 0.0f, 0.0f, 0.0f, 0.0f);
        } else if (point_index_count > 0 || line_index_count > 0) {
            if (point_index_count > 0) {
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, pbo);
                glDrawElements(GL_POINTS, (GLsizei)point_index_count, GL_UNSIGNED_INT, NULL);
            }
            if (line_index_count > 0) {
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, lbo);
                glDrawElements(GL_LINES, (GLsizei)line_index_count, GL_UNSIGNED_INT, NULL);
            }
        }
    }

    static constexpr float kLinePxPerMm = 96.0f / 25.4f;
    static constexpr float kMaxLinePx = 16.0f;

    bool ensureThickLines() {
        if (thick_program) return true;
        if (thick_tried) return false;
        thick_tried = true;
        if (!annot->mesh_line_widths || line_index_count == 0 || !annot->nodes || annot->node_count == 0) return false;
        const guint32 segs = annot->mesh_line_count;
        thick_node.assign(annot->node_count, false);
        bool any = false;
        for (guint32 n = 0; n < annot->node_count; ++n) {
            const Annot3DNode &nd = annot->nodes[n];
            if (nd.line_count == 0 || !mesh_range_ok(nd.line_start, nd.line_count, segs)) continue;
            for (guint32 s = nd.line_start; s < nd.line_start + nd.line_count; ++s)
                if (annot->mesh_line_widths[s] * kLinePxPerMm > 1.0f) { thick_node[n] = true; any = true; break; }
        }
        if (!any) return false;

        static const char *vs =
            "precision highp float;\n"
            "in vec3 aPos;\n"
            "in vec3 aOther;\n"
            "in vec3 aColor;\n"
            "in float aOffset;\n"
            "uniform mat4 uMVP;\n"
            "uniform float uCamDist;\n"
            "uniform float uDepthR;\n"
            "uniform vec2 uPan;\n"
            "uniform vec2 uViewport;\n"
            "out vec3 vColor;\n"

            "vec4 proj(vec3 p) {\n"
            "    vec3 v = (uMVP * vec4(p, 1.0)).xyz;\n"
            "    float w = uCamDist - v.z;\n"
            "    float zlo = max(-uDepthR, -uCamDist);\n"
            "    float zd = (-v.z - zlo) / (uDepthR - zlo) * 2.0 - 1.0;\n"
            "    return vec4(v.x * uCamDist + uPan.x * w, v.y * uCamDist + uPan.y * w, zd * w, w);\n"
            "}\n"
            "void main() {\n"
            "    vec4 a = proj(aPos);\n"
            "    vec4 b = proj(aOther);\n"
            "    vec2 an = a.xy / max(a.w, 1e-6), bn = b.xy / max(b.w, 1e-6);\n"
            "    vec2 d = (bn - an) * uViewport * 0.5;\n"
            "    float l = length(d);\n"
            "    vec2 n = l > 1e-6 ? vec2(-d.y, d.x) / l : vec2(0.0, 1.0);\n"
            "    a.xy += n * aOffset * 2.0 / uViewport * a.w;\n"
            "    gl_Position = a;\n"
            "    vColor = aColor;\n"
            "}\n";
        static const char *fs =
            "precision highp float;\n"
            "in vec3 vColor;\n"
            "uniform vec4 uNodeTint;\n"
            "uniform float uNodeOpacity;\n"
            "uniform int uPass;\n"
            "uniform vec4 uCustomColor;\n"
            "out vec4 fragColor;\n"
            "void main() {\n"
            "    if (uCustomColor.a > 0.0) { fragColor = uCustomColor; return; }\n"
            "    vec3 base = uNodeTint.a > 0.0 ? uNodeTint.rgb : vColor;\n"
            "    vec3 col = base * vec3(0.15 + 0.30 * 0.85, 0.20 + 0.45 * 0.85, 0.25 + 0.65 * 0.85);\n"
            "    fragColor = vec4(min(col, vec3(1.0)), uPass == 1 ? uNodeOpacity : 1.0);\n"
            "}\n";
        const char *version_line = gtk_gl_area_get_api(GTK_GL_AREA(gl_area)) == GDK_GL_API_GLES ? "#version 300 es\n" : "#version 150\n";
        GLuint v = compile_3d_shader(GL_VERTEX_SHADER, version_line, vs);
        GLuint f = compile_3d_shader(GL_FRAGMENT_SHADER, version_line, fs);
        if (!v || !f) {
            if (v) glDeleteShader(v);
            if (f) glDeleteShader(f);
            return false;
        }
        GLuint prog = glCreateProgram();
        glAttachShader(prog, v);
        glAttachShader(prog, f);
        glBindAttribLocation(prog, 0, "aPos");
        glBindAttribLocation(prog, 1, "aOther");
        glBindAttribLocation(prog, 2, "aColor");
        glBindAttribLocation(prog, 3, "aOffset");
        glLinkProgram(prog);
        glDeleteShader(v);
        glDeleteShader(f);
        GLint linked = 0;
        glGetProgramiv(prog, GL_LINK_STATUS, &linked);
        if (!linked) {
            LOG_UI("3D GL: thick line program link error");
            glDeleteProgram(prog);
            return false;
        }

        std::vector<float> buf;
        gsize bufFloats = 0;
        if (!g_size_checked_mul(&bufFloats, (gsize)segs, (gsize)60)) { glDeleteProgram(prog); return false; }
        buf.assign((size_t)bufFloats, 0.0f);
        const guint32 vcount = annot->mesh_vertex_count;
        for (guint32 s = 0; s < segs; ++s) {
            guint32 ia = annot->mesh_line_indices[s * 2], ib = annot->mesh_line_indices[s * 2 + 1];
            if (ia >= vcount || ib >= vcount) continue;
            float px = annot->mesh_line_widths[s] * kLinePxPerMm;
            float hw = px > 1.0f ? 0.5f * std::min(px, kMaxLinePx) : 0.0f;
            const float *A = &annot->mesh_positions[ia * 3], *B = &annot->mesh_positions[ib * 3];
            float ca[3] = { 1, 1, 1 }, cb[3] = { 1, 1, 1 };
            if (annot->mesh_colors)
                for (int k = 0; k < 3; ++k) { ca[k] = annot->mesh_colors[ia * 3 + k] / 255.0f; cb[k] = annot->mesh_colors[ib * 3 + k] / 255.0f; }

            struct V { const float *p, *o; const float *c; float off; } quad[6] = {
                { A, B, ca, hw }, { A, B, ca, -hw }, { B, A, cb, -hw },
                { B, A, cb, -hw }, { A, B, ca, -hw }, { B, A, cb, hw },
            };
            float *dst = &buf[(size_t)s * 60];
            for (const V &q : quad) {
                for (int k = 0; k < 3; ++k) { dst[k] = q.p[k]; dst[3 + k] = q.o[k]; dst[6 + k] = q.c[k]; }
                dst[9] = q.off;
                dst += 10;
            }
        }
        glGenVertexArrays(1, &thick_vao);
        glGenBuffers(1, &thick_vbo);
        glBindVertexArray(thick_vao);
        glBindBuffer(GL_ARRAY_BUFFER, thick_vbo);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(buf.size() * sizeof(float)), buf.data(), GL_STATIC_DRAW);
        const GLsizei stride = 10 * sizeof(float);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (const void *)0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (const void *)(3 * sizeof(float)));
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, stride, (const void *)(6 * sizeof(float)));
        glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, stride, (const void *)(9 * sizeof(float)));
        for (GLuint a = 0; a < 4; ++a) glEnableVertexAttribArray(a);
        glBindVertexArray(0);
        thick_program = prog;
        return true;
    }

    void freeThickLines() {
        if (thick_program) glDeleteProgram(thick_program);
        if (thick_vao) glDeleteVertexArrays(1, &thick_vao);
        if (thick_vbo) glDeleteBuffers(1, &thick_vbo);
        thick_program = thick_vao = thick_vbo = 0;
        thick_tried = false;
        thick_node.clear();
    }

    void renderThickLines(const Transform3D &t, bool transparentPass, int highlightPass = 0,
                          guint32 first = 0, guint32 end = 0, const uint32_t *order = nullptr) {
        (void)t;
        if (!ensureThickLines()) return;
        float M[16], camDist = 0.0f, depthR = 1.0f, pan[2] = { 0.0f, 0.0f };
        glGetUniformfv(program, glGetUniformLocation(program, "uMVP"), M);
        glGetUniformfv(program, glGetUniformLocation(program, "uCamDist"), &camDist);
        glGetUniformfv(program, glGetUniformLocation(program, "uDepthR"), &depthR);
        glGetUniformfv(program, glGetUniformLocation(program, "uPan"), pan);
        glUseProgram(thick_program);
        glUniformMatrix4fv(glGetUniformLocation(thick_program, "uMVP"), 1, GL_FALSE, M);
        glUniform1f(glGetUniformLocation(thick_program, "uCamDist"), camDist);
        glUniform1f(glGetUniformLocation(thick_program, "uDepthR"), depthR);
        glUniform2f(glGetUniformLocation(thick_program, "uPan"), pan[0], pan[1]);
        glUniform2f(glGetUniformLocation(thick_program, "uViewport"), (float)gtk_widget_get_width(gl_area),
                    (float)gtk_widget_get_height(gl_area));
        glUniform1i(glGetUniformLocation(thick_program, "uPass"), transparentPass ? 1 : 2);
        GLint opLoc = glGetUniformLocation(thick_program, "uNodeOpacity");
        GLint tintLoc = glGetUniformLocation(thick_program, "uNodeTint");
        GLint customLoc = glGetUniformLocation(thick_program, "uCustomColor");
        if (highlightPass) glUniform4f(customLoc, 0.98f, 0.70f, 0.12f, 1.0f);
        else glUniform4f(customLoc, 0.0f, 0.0f, 0.0f, 0.0f);
        glBindVertexArray(thick_vao);
        auto drawNode = [&](guint32 n) {
            const Annot3DNode &nd = annot->nodes[n];
            if (n >= thick_node.size() || !thick_node[n] || !nd.visible) return;
            float op = nodeOpacity(n);
            if (op <= 0.001f) return;
            if (!highlightPass && ((op < 0.999f) != transparentPass)) return;
            glUniform1f(opLoc, op);
            if (n < user_tint.size()) glUniform4fv(tintLoc, 1, user_tint[n].data());
            else glUniform4f(tintLoc, 0.0f, 0.0f, 0.0f, 0.0f);
            glDrawArrays(GL_TRIANGLES, (GLint)(nd.line_start * 6), (GLsizei)(nd.line_count * 6));
        };
        if (highlightPass) {
            for (guint32 k = first; k < end; ++k) drawNode(order ? order[k] : k);
        } else {
            for (guint32 n = 0; n < annot->node_count; ++n) drawNode(n);
        }
        glUseProgram(program);
        glBindVertexArray(vao);
    }

    void setLightingUniforms(const Transform3D &t) {
        const float *Rm = t.R_model;
        float camDist = t.camDist;
        float eye[3] = { t.cx + Rm[6] * camDist, t.cy + Rm[7] * camDist, t.cz + Rm[8] * camDist };
        glUniform3f(glGetUniformLocation(program, "uEye"), eye[0], eye[1], eye[2]);

        float VR[9] = { Rm[0], Rm[3], Rm[6], Rm[1], Rm[4], Rm[7], Rm[2], Rm[5], Rm[8] };
        glUniformMatrix3fv(glGetUniformLocation(program, "uViewRot"), 1, GL_FALSE, VR);

        bool hasMaterials = material_tex != 0;
        glUniform1i(glGetUniformLocation(program, "uHasMaterials"), hasMaterials ? 1 : 0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, material_tex);
        glUniform1i(glGetUniformLocation(program, "uMaterials"), 1);
        glActiveTexture(GL_TEXTURE0);

        GLint types[ANNOT3D_MAX_LIGHTS] = {0};
        float color[ANNOT3D_MAX_LIGHTS * 3] = {0}, pos[ANNOT3D_MAX_LIGHTS * 3] = {0};
        float dir[ANNOT3D_MAX_LIGHTS * 3] = {0}, att[ANNOT3D_MAX_LIGHTS * 3] = {0};
        float spot[ANNOT3D_MAX_LIGHTS * 3] = {0};
        guint32 n = 0;
        if (annot->light_scheme != PDF3D_LS_ARTWORK) {

            Pdf3DRigLight rig[ANNOT3D_MAX_LIGHTS];
            n = (guint32)pdf3d_lighting_rig(annot->light_scheme, rig);
            for (guint32 i = 0; i < n; i++) {
                float f[3] = { rig[i].from[0], rig[i].from[1], rig[i].from[2] };
                float fl = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
                if (fl > 0.0f) { f[0] /= fl; f[1] /= fl; f[2] /= fl; }
                float e[3] = { -f[0], -f[1], -f[2] };
                if (rig[i].in_view) {
                    float m[3];
                    for (int k = 0; k < 3; k++) m[k] = Rm[0 + k] * e[0] + Rm[3 + k] * e[1] + Rm[6 + k] * e[2];
                    memcpy(e, m, sizeof(e));
                }
                types[i] = rig[i].type;
                for (int k = 0; k < 3; k++) {
                    color[i * 3 + k] = rig[i].color[k];
                    dir[i * 3 + k] = e[k];
                }
                att[i * 3 + 0] = 1.0f;
                spot[i * 3 + 0] = -1.0f;

                spot[i * 3 + 2] = 2.0f;
            }
        } else {
            n = annot->mesh_light_count;
            if (n > ANNOT3D_MAX_LIGHTS) n = ANNOT3D_MAX_LIGHTS;
        }
        bool fileLights = n > 0 && !annot->light_user_override;
        glUniform1i(glGetUniformLocation(program, "uLightMode"), fileLights ? 1 : 0);
        glUniform1i(glGetUniformLocation(program, "uLightCount"), (GLint)n);
        for (guint32 i = 0; i < n && annot->light_scheme == PDF3D_LS_ARTWORK; i++) {
            const Annot3DLight &l = annot->mesh_lights[i];
            types[i] = l.type;
            for (int k = 0; k < 3; k++) {
                color[i * 3 + k] = l.color[k] * l.intensity;
                pos[i * 3 + k] = l.position[k];
                dir[i * 3 + k] = l.direction[k];
                att[i * 3 + k] = l.attenuation[k];
            }
            spot[i * 3 + 0] = cosf(l.spot_cutoff);
            spot[i * 3 + 1] = l.spot_exponent;
            spot[i * 3 + 2] = l.specular ? 1.0f : 0.0f;
        }
        glUniform1iv(glGetUniformLocation(program, "uLType"), ANNOT3D_MAX_LIGHTS, types);
        glUniform3fv(glGetUniformLocation(program, "uLColor"), ANNOT3D_MAX_LIGHTS, color);
        glUniform3fv(glGetUniformLocation(program, "uLPos"), ANNOT3D_MAX_LIGHTS, pos);
        glUniform3fv(glGetUniformLocation(program, "uLDir"), ANNOT3D_MAX_LIGHTS, dir);
        glUniform3fv(glGetUniformLocation(program, "uLAtt"), ANNOT3D_MAX_LIGHTS, att);
        glUniform3fv(glGetUniformLocation(program, "uLSpot"), ANNOT3D_MAX_LIGHTS, spot);
    }

    gboolean handleRender() {
        if (!buffers_ready) return TRUE;
        uploadAnimationIfDirty();

        int w = gtk_widget_get_width(gl_area);
        int h = gtk_widget_get_height(gl_area);
        if (w < 1 || h < 1) return TRUE;

        const int px = gtk_widget_get_scale_factor(gl_area);
        glViewport(0, 0, w * px, h * px);

        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClearDepthf(1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);

        Transform3D t;
        compute_3d_transform(annot, &t);

        double scale = annot3d_scale(annot, t, w, h);
        float sx = (float)(scale * 2.0 / w);
        float sy = (float)(scale * 2.0 / h);
        float sz = sx;

        const float *Rm = t.R_model;
        float row0[3] = { Rm[0] * sx, Rm[1] * sx, Rm[2] * sx };
        float row1[3] = { Rm[3] * sy, Rm[4] * sy, Rm[5] * sy };
        float row2[3] = { Rm[6] * sz, Rm[7] * sz, Rm[8] * sz };
        float tx = -(row0[0] * t.cx + row0[1] * t.cy + row0[2] * t.cz);
        float ty = -(row1[0] * t.cx + row1[1] * t.cy + row1[2] * t.cz);
        float tz = -(row2[0] * t.cx + row2[1] * t.cy + row2[2] * t.cz);
        float M[16] = {
            row0[0], row1[0], row2[0], 0.0f,
            row0[1], row1[1], row2[1], 0.0f,
            row0[2], row1[2], row2[2], 0.0f,
            tx,      ty,      tz,      1.0f,
        };

        glUseProgram(program);
        glUniformMatrix4fv(glGetUniformLocation(program, "uMVP"), 1, GL_FALSE, M);
        glUniform1f(glGetUniformLocation(program, "uCamDist"), t.camDist * sz);
        glUniform1f(glGetUniformLocation(program, "uDepthR"), t.depthR * sz);
        glUniform2f(glGetUniformLocation(program, "uPan"), annot->pan_x * (2.0f / (float)w), -annot->pan_y * (2.0f / (float)h));

        float la = annot->light_azimuth, le = annot->light_elevation;
        float lightDir[3] = { cosf(le) * cosf(la), cosf(le) * sinf(la), sinf(le) };
        glUniform3f(glGetUniformLocation(program, "uLightDir"), lightDir[0], lightDir[1], lightDir[2]);
        glUniform1i(glGetUniformLocation(program, "uFlatLight"), annot->light_is_flat ? 1 : 0);
        glUniform1i(glGetUniformLocation(program, "uRenderMode"), annot->render_mode);
        glUniform1i(glGetUniformLocation(program, "uUseCustomColor"), 0);
        glUniform1i(glGetUniformLocation(program, "uHasTexture"), texture ? 1 : 0);
        glUniform1i(glGetUniformLocation(program, "uHasUV2"), has_uv2 ? 1 : 0);

        if (texture) {

            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, tex_units_tex);
            glUniform1i(glGetUniformLocation(program, "uTexUnits"), 2);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, texture);
            glUniform1i(glGetUniformLocation(program, "uTexture"), 0);
        }
        setLightingUniforms(t);
        glUniform1i(glGetUniformLocation(program, "uPass"), 2);
        glUniform1f(glGetUniformLocation(program, "uNodeOpacity"), 1.0f);

        int mode = annot->render_mode;

        if (mode == RENDER3D_BBOX) {

            glBindVertexArray(bbox_vao);
            glUniform1i(glGetUniformLocation(program, "uUseCustomColor"), 1);
            glUniform4f(glGetUniformLocation(program, "uCustomColor"), 0.20f, 0.45f, 0.85f, 1.0f);
            glDrawElements(GL_LINES, 24, GL_UNSIGNED_INT, NULL);
            glBindVertexArray(0);
        } else if (mode == RENDER3D_TRANSPARENT) {

            glEnable(GL_BLEND);
            glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
            glBindVertexArray(vao);
            if (index_count > 0) {
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
                renderMeshTrianglesBackToFront(t);
            }
            glBindVertexArray(0);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        } else if (mode == RENDER3D_WIREFRAME) {
            glBindVertexArray(vao);
            if (wire_index_count > 0) {
                glUniform1i(glGetUniformLocation(program, "uUseCustomColor"), 1);
                glUniform4f(glGetUniformLocation(program, "uCustomColor"), 0.15f, 0.20f, 0.28f, 1.0f);
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, wbo);
                renderMeshWires();
            }
            glBindVertexArray(0);
        } else if (mode == RENDER3D_SHADED_WIREFRAME) {
            glBindVertexArray(vao);
            if (wire_index_count > 0) {
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, wbo);
                renderMeshWires();
            }
            glBindVertexArray(0);
        } else if (mode == RENDER3D_SOLID_WIREFRAME) {
            glBindVertexArray(vao);
            if (index_count > 0) {
                glEnable(GL_POLYGON_OFFSET_FILL);
                glPolygonOffset(1.0f, 1.0f);
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
                renderMeshTriangles(GL_TRIANGLES);
                glDisable(GL_POLYGON_OFFSET_FILL);
            }
            if (wire_index_count > 0) {
                glUniform1i(glGetUniformLocation(program, "uUseCustomColor"), 1);
                glUniform4f(glGetUniformLocation(program, "uCustomColor"), 0.12f, 0.15f, 0.20f, 1.0f);
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, wbo);
                renderMeshWires();
            }
            glBindVertexArray(0);
        } else if (mode == RENDER3D_HIDDEN_WIREFRAME) {
            glBindVertexArray(vao);
            if (index_count > 0) {
                glEnable(GL_POLYGON_OFFSET_FILL);
                glPolygonOffset(1.0f, 1.0f);
                glUniform1i(glGetUniformLocation(program, "uUseCustomColor"), 1);
                glUniform4f(glGetUniformLocation(program, "uCustomColor"), 0.92f, 0.94f, 0.96f, 1.0f);
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
                renderMeshTriangles(GL_TRIANGLES);
                glDisable(GL_POLYGON_OFFSET_FILL);
            }
            if (wire_index_count > 0) {
                glUniform1i(glGetUniformLocation(program, "uUseCustomColor"), 1);
                glUniform4f(glGetUniformLocation(program, "uCustomColor"), 0.10f, 0.15f, 0.25f, 1.0f);
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, wbo);
                renderMeshWires();
            }
            glBindVertexArray(0);
        } else if (mode == RENDER3D_VERTICES || mode == RENDER3D_SHADED_VERTICES) {
            glBindVertexArray(vao);
            if (mode == RENDER3D_VERTICES) {
                glUniform1i(glGetUniformLocation(program, "uUseCustomColor"), 1);
                glUniform4f(glGetUniformLocation(program, "uCustomColor"), 0.15f, 0.20f, 0.28f, 1.0f);
            }
            if (index_count > 0) {
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
                renderMeshTriangles(GL_POINTS);
            }
            glBindVertexArray(0);
        } else {

            glBindVertexArray(vao);
            if (index_count > 0) {
                bool twoPass = has_transparent || nodeOpacityActive();
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
                glUniform1i(glGetUniformLocation(program, "uPass"), twoPass ? 0 : 2);
                renderMeshTriangles(GL_TRIANGLES);
                if (twoPass) {
                    glUniform1i(glGetUniformLocation(program, "uPass"), 1);
                    glEnable(GL_BLEND);

                    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
                    glDepthMask(GL_FALSE);
                    renderMeshTrianglesBackToFront(t);
                    glDepthMask(GL_TRUE);
                    glDisable(GL_BLEND);
                }
                glUniform1i(glGetUniformLocation(program, "uPass"), 2);
            }
            glBindVertexArray(0);
        }

        if (point_index_count > 0 || line_index_count > 0) {
            glBindVertexArray(vao);
            glUniform1i(glGetUniformLocation(program, "uPrimitive"), 1);
            glUniform1i(glGetUniformLocation(program, "uUseCustomColor"), 0);
            renderPointLineSets(&t);
            glUniform1i(glGetUniformLocation(program, "uPrimitive"), 0);
            glBindVertexArray(0);
        }

        if (node_ranges_drawable && selected_node_id >= 0 && annot->nodes && (guint32)selected_node_id < annot->node_count &&
            (wire_index_count > 0 || line_index_count > 0)) {
            guint32 first = (guint32)selected_node_id, end = first + 1;
            const uint32_t *order = nullptr;
            if (tree_order.size() == annot->node_count) {
                order = tree_order.data();
                first = tree_pos[selected_node_id];
                end = first + tree_size[selected_node_id];
            }
            glBindVertexArray(vao);
            glUniform1i(glGetUniformLocation(program, "uUseCustomColor"), 1);
            glUniform4f(glGetUniformLocation(program, "uCustomColor"), 0.98f, 0.70f, 0.12f, 1.0f);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, wbo);

            glLineWidth(2.5f * (float)px);
            for (guint32 k = first; k < end; ++k) {
                const Annot3DNode &snd = annot->nodes[order ? order[k] : k];
                if (!snd.visible || snd.tri_count == 0 || wire_index_count == 0) continue;
                const void *offset = (const void *)(uintptr_t)(snd.tri_start * 6 * sizeof(guint32));
                glDrawElements(GL_LINES, (GLsizei)(snd.tri_count * 6), GL_UNSIGNED_INT, offset);
            }
            if (line_index_count > 0) {
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, lbo);
                for (guint32 k = first; k < end; ++k) {
                    const Annot3DNode &snd = annot->nodes[order ? order[k] : k];
                    if (!snd.visible || snd.line_count == 0 ||
                        !mesh_range_ok(snd.line_start, snd.line_count, line_index_count / 2)) continue;
                    const void *offset = (const void *)(uintptr_t)(snd.line_start * 2 * sizeof(guint32));
                    glDrawElements(GL_LINES, (GLsizei)(snd.line_count * 2), GL_UNSIGNED_INT, offset);
                }
                renderThickLines(t, false, 1, first, end, order);
            }
            glLineWidth(1.0f);
            glUniform1i(glGetUniformLocation(program, "uUseCustomColor"), 0);
            glBindVertexArray(0);
        }

        return TRUE;
    }

    void initAnimation() {
        initKeyAnimation();
        initFrameSequence();
    }

    bool animControls() const { return anim_ready || frame_ready; }

    void initFrameSequence() {
        frame_ready = false;
        frame_shown = -1;
        Annot3DInfo *a = annot;
        if (!a->nodes || a->node_count == 0) return;
        frame_count = model_tree_frame_count(a->nodes[0].name, sizeof(Annot3DNode), a->node_count);
        if (frame_count < 2) return;
        frame_dt = a->frame_dt > 0.0f ? (double)a->frame_dt : 0.04;
        frame_ready = true;
        if (!anim_ready) {
            anim_period = (double)frame_count * frame_dt;
            anim_has_loop = true;
        }
    }

    void applyFramePose() {
        if (!frame_ready || !annot->nodes) return;
        double q = floor(anim_time / frame_dt);
        long k = (long)(q < 0.0 ? 0.0 : q) % (long)frame_count;
        if (k == frame_shown) return;
        size_t n = model_tree_show_frame(annot->nodes[0].name, &annot->nodes[0].visible, sizeof(Annot3DNode),
                                         annot->node_count, (size_t)k);
        if (n < 2) {
            frame_ready = false;
            if (!anim_ready) anim_playing = false;
            return;
        }
        frame_count = n;
        frame_shown = k;
        afterNodeChange();
    }

    void applyAnimationTime() {
        applyAnimationPose();
        applyFramePose();
    }

    void pauseFrameSequence() {
        if (!frame_ready) return;
        frame_shown = -1;
        if (anim_playing) setAnimPlaying(false);
    }

    void initKeyAnimation() {
        anim_ready = false;
        anim_playing = false;
        anim_time = 0.0;
        Annot3DInfo *a = annot;
        if (!a->mesh_anim_tracks || !a->mesh_anim_keys || a->mesh_anim_track_count == 0 || a->mesh_anim_key_count == 0 ||
            !a->nodes || a->node_count == 0 || !a->mesh_positions || a->mesh_vertex_count == 0 || !a->mesh_indices)
            return;

        const U3DAnimTrack *tr = reinterpret_cast<const U3DAnimTrack *>(a->mesh_anim_tracks);
        const U3DAnimKey *keys = reinterpret_cast<const U3DAnimKey *>(a->mesh_anim_keys);
        anim_period = u3d_anim_scene_period(tr, a->mesh_anim_track_count, keys);
        if (!(anim_period > 0.0)) return;
        anim_has_loop = false;
        for (guint32 i = 0; i < a->mesh_anim_track_count; ++i)
            if (tr[i].loop && u3d_anim_track_period(&tr[i], keys) > 0.0) anim_has_loop = true;

        const size_t nv = a->mesh_vertex_count;
        if (!a->mesh_rest_positions) {
            a->mesh_rest_positions = (float *)g_try_malloc(sizeof(float) * 3 * nv);
            if (a->mesh_rest_positions) memcpy(a->mesh_rest_positions, a->mesh_positions, sizeof(float) * 3 * nv);
            if (a->mesh_normals && a->mesh_rest_positions) {
                a->mesh_rest_normals = (float *)g_try_malloc(sizeof(float) * 3 * nv);
                if (a->mesh_rest_normals) memcpy(a->mesh_rest_normals, a->mesh_normals, sizeof(float) * 3 * nv);
                else { g_free(a->mesh_rest_positions); a->mesh_rest_positions = nullptr; }
            }
            if (!a->mesh_rest_positions) return;
        } else {
            memcpy(a->mesh_positions, a->mesh_rest_positions, sizeof(float) * 3 * nv);
            if (a->mesh_normals && a->mesh_rest_normals) memcpy(a->mesh_normals, a->mesh_rest_normals, sizeof(float) * 3 * nv);
        }
        anim_owner.assign(nv, U3D_ANIM_NO_NODE);
        u3d_anim_vertex_owners(reinterpret_cast<const U3DNode *>(a->nodes), a->node_count, a->mesh_indices,
                               a->mesh_triangle_count, a->mesh_point_indices, a->mesh_point_count,
                               a->mesh_line_indices, a->mesh_line_count, (uint32_t)nv, anim_owner.data());
        anim_deltas.assign((size_t)a->node_count * 16, 0.0f);
        anim_scratch.assign((size_t)a->node_count * 9, 0.0f);
        anim_moved.assign(a->node_count, 0);
        anim_ready = true;
        applyAnimationPose();
    }

    void applyAnimationPose() {
        if (!anim_ready) return;
        Annot3DInfo *a = annot;
        const guint32 nc = a->node_count;

        if (!a->mesh_rest_positions || !a->mesh_anim_tracks || !a->nodes || anim_owner.size() != a->mesh_vertex_count ||
            anim_moved.size() != nc) {
            anim_ready = false;
            if (!frame_ready) anim_playing = false;
            return;
        }
        const U3DNode *nodes = reinterpret_cast<const U3DNode *>(a->nodes);
        u3d_anim_scene_deltas(nodes, nc, reinterpret_cast<const U3DAnimTrack *>(a->mesh_anim_tracks), a->mesh_anim_track_count,
                              reinterpret_cast<const U3DAnimKey *>(a->mesh_anim_keys), anim_time, anim_deltas.data(), anim_moved.data());
        u3d_anim_apply(a->mesh_rest_positions, a->mesh_rest_normals, a->mesh_positions, a->mesh_normals, a->mesh_vertex_count,
                       anim_owner.data(), anim_deltas.data(), anim_moved.data(), nc, anim_scratch.data());

        std::vector<float> mn((size_t)nc * 3, 1e30f), mx((size_t)nc * 3, -1e30f);
        for (guint32 v = 0; v < a->mesh_vertex_count; ++v) {
            guint32 n = anim_owner[v];
            if (n >= nc || !anim_moved[n]) continue;
            const float *p = &a->mesh_positions[(size_t)v * 3];
            for (int k = 0; k < 3; ++k) {
                if (p[k] < mn[(size_t)n * 3 + k]) mn[(size_t)n * 3 + k] = p[k];
                if (p[k] > mx[(size_t)n * 3 + k]) mx[(size_t)n * 3 + k] = p[k];
            }
        }
        for (guint32 n = 0; n < nc; ++n) {
            if (!anim_moved[n] || mn[(size_t)n * 3] > mx[(size_t)n * 3]) continue;
            for (int k = 0; k < 3; ++k) {
                a->nodes[n].bbox_min[k] = mn[(size_t)n * 3 + k];
                a->nodes[n].bbox_max[k] = mx[(size_t)n * 3 + k];
            }
        }
        if (node_ranges_drawable) computeNodeCentroids();
        anim_gpu_dirty = true;
    }

    void uploadAnimationIfDirty() {
        if (!anim_gpu_dirty || !anim_ready || !buffers_ready) return;
        anim_gpu_dirty = false;
        const GLsizeiptr bytes = (GLsizeiptr)(sizeof(float) * 3 * annot->mesh_vertex_count);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, bytes, annot->mesh_positions);
        if (annot->mesh_normals) {
            glBindBuffer(GL_ARRAY_BUFFER, nbo);
            glBufferSubData(GL_ARRAY_BUFFER, 0, bytes, annot->mesh_normals);
        }
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    void syncAnimControls() {
        if (!animControls()) return;
        anim_syncing = true;

        if (anim_play_btn && GTK_IS_TOGGLE_BUTTON(anim_play_btn) && anim_ui_playing != (anim_playing ? 1 : 0)) {
            anim_ui_playing = anim_playing ? 1 : 0;
            gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(anim_play_btn), anim_playing);
            const char *icon = anim_playing ? "media-playback-pause-symbolic" : "media-playback-start-symbolic";
            if (gtk_icon_theme_has_icon(gtk_icon_theme_get_for_display(gdk_display_get_default()), icon))
                gtk_button_set_icon_name(GTK_BUTTON(anim_play_btn), icon);
            else
                gtk_button_set_label(GTK_BUTTON(anim_play_btn), anim_playing ? _("Pause") : _("Play"));
            gtk_widget_set_tooltip_text(anim_play_btn, anim_playing ? _("Pause the animation") : _("Play the animation"));
        }

        if (anim_scale && GTK_IS_RANGE(anim_scale)) {
            double v = (!anim_has_loop && anim_time >= anim_period) ? anim_period : fmod(anim_time, anim_period);
            if (gtk_range_get_value(GTK_RANGE(anim_scale)) != v)
                gtk_range_set_value(GTK_RANGE(anim_scale), v);
        }
        anim_syncing = false;
    }

    void setAnimPlaying(bool on) {
        if (!animControls()) return;
        if (on && !anim_playing) {
            anim_playing = true;
            anim_last_us = 0;

            if (!anim_has_loop && anim_time >= anim_period) {
                anim_time = 0.0;
                applyAnimationTime();
                queueRender();
            }
            if (anim_play_tick_id == 0)
                anim_play_tick_id = gtk_widget_add_tick_callback(gl_area, onAnimPlayTick, this, NULL);
            applyFramePose();
        } else if (!on) {
            anim_playing = false;
        }
        syncAnimControls();
    }

    void setAnimTime(double t) {
        if (!animControls() || !(t >= 0.0)) return;
        anim_time = t;
        applyAnimationTime();
        queueRender();
    }

    gboolean handleAnimPlayTick(GdkFrameClock *clock) {
        if (!anim_playing) {
            anim_play_tick_id = 0;
            return G_SOURCE_REMOVE;
        }
        gint64 now = gdk_frame_clock_get_frame_time(clock);
        double dt = anim_last_us ? (double)(now - anim_last_us) / 1e6 : 0.0;
        anim_last_us = now;

        if (dt < 0.0) dt = 0.0;
        if (dt > 0.25) dt = 0.25;
        anim_time += dt;
        if (!anim_has_loop && anim_time >= anim_period) {
            anim_time = anim_period;
            anim_playing = false;
        }
        applyAnimationTime();
        syncAnimControls();
        queueRender();
        if (!anim_playing) {
            anim_play_tick_id = 0;
            return G_SOURCE_REMOVE;
        }
        return G_SOURCE_CONTINUE;
    }

    void startViewAnimation(const float target_R[9], const float *start_R = nullptr) {
        Transform3D t;
        compute_3d_transform(annot, &t);
        const float *from = start_R ? start_R : t.R_model;
        anim_q_start = matrix_to_quat(from);
        anim_q_target = matrix_to_quat(target_R);
        anim_start_time = g_get_monotonic_time();
        anim_active = TRUE;

        annot->user_yaw = 0.0f;
        annot->user_pitch = 0.0f;
        annot->has_view_override = TRUE;
        memcpy(annot->view_override_R, from, sizeof(annot->view_override_R));

        if (anim_tick_id == 0) {
            anim_tick_id = gtk_widget_add_tick_callback(gl_area, onAnimTick, this, NULL);
        }
        queueRender();
    }

    void selectPdfView(int idx) {
        Transform3D before;
        compute_3d_transform(annot, &before);
        if (!annot3d_apply_pdf_view(annot, idx)) return;
        if (frame_ready) {
            frame_shown = -1;
            applyFramePose();
        }
        Transform3D after;
        compute_3d_transform(annot, &after);
        startViewAnimation(after.R_model, before.R_model);
        annot->last_view_preset = -1;
        syncTreeChecks();
        syncToolbarState();
        queueCanvasRedraw();
    }

    void failGl([[maybe_unused]] const char *why) {
        if (gl_failed) return;
        gl_failed = true;
        LOG_UI("3D GL: %s - the model is drawn with the CPU preview", why);
        if (GTK_IS_WIDGET(bg_area)) gtk_widget_set_visible(bg_area, FALSE);
        queueCanvasRedraw();
    }

    void queueRender() {
        if (gl_failed) { queueCanvasRedraw(); return; }
        if (gl_area) gtk_gl_area_queue_render(GTK_GL_AREA(gl_area));
        if (GTK_IS_WIDGET(bg_area)) gtk_widget_queue_draw(bg_area);
    }

    void queueCanvasRedraw() {
        if (!GTK_IS_WIDGET(canvas_fixed)) return;
        GtkWidget *first = gtk_widget_get_first_child(canvas_fixed);
        if (first) gtk_widget_queue_draw(first);
    }

    void syncTreeChecks() {
        if (!annot || !annot->nodes || annot->node_count == 0 || tree_order.size() != annot->node_count) return;
        model_tree_subtree_shown(tree_eff.data(), tree_order.data(), &annot->nodes[0].visible,
                                 sizeof(Annot3DNode), annot->node_count, tree_shown.data());
        if (tree_list_view) applyTreeChecks(tree_list_view);
    }

    void applyTreeChecks(GtkWidget *w) {
        for (GtkWidget *c = gtk_widget_get_first_child(w); c; c = gtk_widget_get_next_sibling(c)) {
            if (g_object_get_data(G_OBJECT(c), "model-tree-check")) {
                setTreeCheck(c);
            } else if (g_object_get_data(G_OBJECT(c), "model-tree-btn")) {

                setTreeRowHighlight(c);
            } else {
                applyTreeChecks(c);
            }
        }
    }

    void setTreeCheck(GtkWidget *chk) {
        guint id1 = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(chk), "node-id"));
        if (id1 == 0 || id1 > tree_shown.size()) return;
        ModelTreeCheck st = model_tree_check_state(tree_shown[id1 - 1], tree_size[id1 - 1]);
        tree_syncing = true;
        gtk_check_button_set_inconsistent(GTK_CHECK_BUTTON(chk), st == MODEL_TREE_CHECK_MIXED);
        gtk_check_button_set_active(GTK_CHECK_BUTTON(chk), st == MODEL_TREE_CHECK_ALL);
        tree_syncing = false;
    }

    void setTreeRowHighlight(GtkWidget *btn) {
        guint id1 = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(btn), "node-id"));
        if (id1 != 0 && (int)id1 - 1 == selected_node_id) gtk_widget_add_css_class(btn, "suggested-action");
        else gtk_widget_remove_css_class(btn, "suggested-action");
    }

    gboolean handleAnimTick(GdkFrameClock *) {
        if (!anim_active) {
            anim_tick_id = 0;
            return G_SOURCE_REMOVE;
        }
        gint64 now = g_get_monotonic_time();
        float progress = (float)(now - anim_start_time) / (float)ANIM_DURATION_US;
        if (progress >= 1.0f) {
            progress = 1.0f;
            anim_active = FALSE;
            anim_tick_id = 0;
        }
        float eased = ease_quartic_in_out(progress);
        Quat q_curr = quat_slerp(anim_q_start, anim_q_target, eased);
        quat_to_matrix(q_curr, annot->view_override_R);
        annot->has_view_override = TRUE;
        annot->user_yaw = 0.0f;
        annot->user_pitch = 0.0f;

        queueRender();
        return anim_active ? G_SOURCE_CONTINUE : G_SOURCE_REMOVE;
    }

    void handleDragBegin(double x, double y, gboolean force_pan = FALSE) {

        if (dragging) return;
        drag_start_x = x;
        drag_start_y = y;
        dragging = TRUE;
        drag_from_middle = force_pan;
        drag_pan = force_pan || annot->tool_mode == 1;
        drag_start_yaw = annot->user_yaw;
        drag_start_pitch = annot->user_pitch;
        drag_start_pan_x = annot->pan_x;
        drag_start_pan_y = annot->pan_y;
    }

    void handleDragUpdate(double offset_x, double offset_y, gboolean from_middle = FALSE) {
        if (!dragging || from_middle != drag_from_middle) return;
        if (drag_pan) {
            annot->pan_x = drag_start_pan_x + (float)offset_x;
            annot->pan_y = drag_start_pan_y + (float)offset_y;
        } else {
            annot->user_yaw = drag_start_yaw + (float)offset_x * ORBIT_3D_SENSITIVITY;
            annot->user_pitch = drag_start_pitch + (float)offset_y * ORBIT_3D_SENSITIVITY;
        }
        queueRender();
    }

    void handleDragEnd(double offset_x, double offset_y, gboolean from_middle = FALSE) {
        if (!dragging || from_middle != drag_from_middle) return;
        dragging = FALSE;
        if (from_middle) {

            if (fabs(offset_x) < 3 && fabs(offset_y) < 3) {
                annot->pan_x = drag_start_pan_x;
                annot->pan_y = drag_start_pan_y;
            }
            queueRender();
            return;
        }
        if (fabs(offset_x) < 3 && fabs(offset_y) < 3) {
            annot->user_yaw = drag_start_yaw;
            annot->user_pitch = drag_start_pitch;
            annot->pan_x = drag_start_pan_x;
            annot->pan_y = drag_start_pan_y;

            setSelectedNode(pickNodeAt(drag_start_x, drag_start_y), true);
        } else if (!drag_pan && annot->last_view_preset >= 0) {

            annot->last_view_preset = -1;
            syncToolbarState();
        }
        queueRender();
    }

    void handleScroll(double dy) {
        setUserZoom(annot->user_zoom_log - dy * ORBIT_3D_ZOOM_STEP);
    }

    void setUserZoom(double zoom_log) {
        annot->user_zoom_log = (float)zoom_log;
        showZoomOsd();
        queueRender();
    }

    void buildZoomOsd() {
        zoom_osd = gtk_button_new_with_label("100%");
        gtk_widget_add_css_class(zoom_osd, "osd");
        gtk_widget_add_css_class(zoom_osd, "gl3d-zoom-osd");
        gtk_widget_set_halign(zoom_osd, GTK_ALIGN_END);
        gtk_widget_set_valign(zoom_osd, GTK_ALIGN_END);
        gtk_widget_set_margin_end(zoom_osd, 8);
        gtk_widget_set_margin_bottom(zoom_osd, 8);
        gtk_widget_set_focusable(zoom_osd, FALSE);
        gtk_widget_set_tooltip_text(zoom_osd, _("Reset zoom to 100%"));
        gtk_widget_set_opacity(zoom_osd, ZOOM_OSD_IDLE_OPACITY);
        g_signal_connect(zoom_osd, "clicked", G_CALLBACK(+[](GtkButton *, gpointer user_data) {
            static_cast<Gl3DPanel *>(user_data)->setUserZoom(0.0);
        }), this);

        GtkEventController *motion = gtk_event_controller_motion_new();
        g_signal_connect(motion, "enter", G_CALLBACK(+[](GtkEventControllerMotion *, double, double, gpointer user_data) {
            auto *self = static_cast<Gl3DPanel *>(user_data);
            self->zoom_osd_hovered = true;
            if (self->zoom_osd_timeout) g_source_remove(self->zoom_osd_timeout);
            self->zoom_osd_timeout = 0;
            gtk_widget_set_opacity(self->zoom_osd, 1.0);
        }), this);
        g_signal_connect(motion, "leave", G_CALLBACK(+[](GtkEventControllerMotion *, gpointer user_data) {
            auto *self = static_cast<Gl3DPanel *>(user_data);
            self->zoom_osd_hovered = false;
            self->armZoomOsdTimeout();
        }), this);
        gtk_widget_add_controller(zoom_osd, motion);
        gtk_overlay_add_overlay(GTK_OVERLAY(view_overlay), zoom_osd);
        zoom_osd_shown_log = annot->user_zoom_log;
    }

    void showZoomOsd() {
        if (!zoom_osd) return;
        char *text = g_strdup_printf("%d%%", (int)lround(exp((double)annot->user_zoom_log) * 100.0));
        gtk_button_set_label(GTK_BUTTON(zoom_osd), text);
        g_free(text);
        zoom_osd_shown_log = annot->user_zoom_log;
        gtk_widget_set_opacity(zoom_osd, 1.0);
        if (!zoom_osd_hovered) armZoomOsdTimeout();
    }

    void armZoomOsdTimeout() {
        if (zoom_osd_timeout) g_source_remove(zoom_osd_timeout);
        zoom_osd_timeout = g_timeout_add(1200, +[](gpointer user_data) -> gboolean {
            auto *self = static_cast<Gl3DPanel *>(user_data);
            self->zoom_osd_timeout = 0;
            gtk_widget_set_opacity(self->zoom_osd, ZOOM_OSD_IDLE_OPACITY);
            return G_SOURCE_REMOVE;
        }, this);
    }

    GtkWidget *makeActionButton(const char *label, int action) {
        GtkWidget *btn = gtk_button_new_with_label(label);
        gtk_widget_add_css_class(btn, "flat");
        g_object_set_data(G_OBJECT(btn), "act3d-code", GINT_TO_POINTER(action));
        g_signal_connect(btn, "clicked", G_CALLBACK(onToolbarClicked), this);
        return btn;
    }

    GtkWidget *makePresetButton(const char *label, int action) {
        GtkWidget *btn = gtk_toggle_button_new_with_label(label);
        gtk_widget_add_css_class(btn, "gl3d-preset");
        g_object_set_data(G_OBJECT(btn), "act3d-code", GINT_TO_POINTER(action));
        g_signal_connect(btn, "clicked", G_CALLBACK(onToolbarClicked), this);
        return btn;
    }

    GtkWidget *makeIconActionButton(const char *const *icons, const char *fallback,
                                     const char *tooltip, int action) {
        GtkWidget *btn = gl3d_icon_button(icons, fallback, tooltip);
        gtk_widget_add_css_class(btn, "flat");
        g_object_set_data(G_OBJECT(btn), "act3d-code", GINT_TO_POINTER(action));
        g_signal_connect(btn, "clicked", G_CALLBACK(onToolbarClicked), this);
        return btn;
    }

    GtkWidget *makeIconToggleButton(const char *const *icons, const char *fallback,
                                     const char *tooltip, int action) {
        GtkWidget *btn = gl3d_icon_toggle_button(icons, fallback, tooltip);
        gl3d_pressed_look(btn);
        g_object_set_data(G_OBJECT(btn), "act3d-code", GINT_TO_POINTER(action));
        g_signal_connect(btn, "clicked", G_CALLBACK(onToolbarClicked), this);
        return btn;
    }

    GtkWidget *addPopoverItem(GtkWidget *box, GtkWidget *popover, const char *label,
                              const char *icon_name, gboolean active, gboolean enabled,
                              GCallback cb, gpointer user_data, int param, bool with_check = true) {
        GtkWidget *btn = gtk_button_new();
        gtk_widget_add_css_class(btn, "flat");
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        gtk_widget_set_halign(row, GTK_ALIGN_START);

        if (with_check) {
            GtkWidget *check = gtk_label_new(active ? "✔" : "  ");
            gtk_widget_set_size_request(check, 14, -1);
            gtk_box_append(GTK_BOX(row), check);
            g_object_set_data(G_OBJECT(btn), "check-label", check);
        } else {
            gtk_widget_add_css_class(btn, "gl3d-menu-item");
            if (active) gtk_widget_add_css_class(btn, "selected");
        }

        if (icon_name) {
            GtkWidget *icon = gtk_image_new_from_icon_name(icon_name);
            gtk_box_append(GTK_BOX(row), icon);
        }

        GtkWidget *lbl = gtk_label_new(label);
        gtk_box_append(GTK_BOX(row), lbl);
        gtk_button_set_child(GTK_BUTTON(btn), row);

        if (!enabled) {

            gtk_widget_set_sensitive(btn, FALSE);
            gtk_widget_add_css_class(row, "dim-label");
            gtk_widget_set_tooltip_text(btn, _("Not available yet"));
        } else {
            g_object_set_data(G_OBJECT(btn), "menu-param", GINT_TO_POINTER(param));
            g_object_set_data(G_OBJECT(btn), "menu-popover", popover);
            g_signal_connect(btn, "clicked", cb, user_data);
        }
        gtk_box_append(GTK_BOX(box), btn);
        return btn;
    }

    void toggleModelTreeWindow() {
        if (model_tree_win && GTK_IS_WINDOW(model_tree_win)) {
            if (gtk_widget_is_visible(model_tree_win)) {
                gtk_widget_set_visible(model_tree_win, FALSE);
                if (tree_btn && GTK_IS_TOGGLE_BUTTON(tree_btn)) {
                    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(tree_btn), FALSE);
                }
            } else {
                gtk_window_present(GTK_WINDOW(model_tree_win));
                if (tree_btn && GTK_IS_TOGGLE_BUTTON(tree_btn)) {
                    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(tree_btn), TRUE);
                }
            }
            return;
        }
        buildModelTreeWindow();
    }

    int pickNodeAt(double x, double y) {
        if (!annot || !annot->nodes || annot->node_count == 0 || !annot->mesh_positions) return -1;
        int w = gtk_widget_get_width(gl_area), h = gtk_widget_get_height(gl_area);
        if (w < 1 || h < 1) return -1;
        Transform3D t;
        compute_3d_transform(annot, &t);
        double scale = annot3d_scale(annot, t, w, h);
        Pick3DView v;
        memcpy(v.R, t.R_model, sizeof(v.R));
        v.c[0] = t.cx; v.c[1] = t.cy; v.c[2] = t.cz;
        v.sx = (float)(scale * 2.0 / w);
        v.sy = (float)(scale * 2.0 / h);
        v.sz = v.sx;
        v.cam = t.camDist * v.sz;
        v.pan[0] = annot->pan_x * (2.0f / (float)w);
        v.pan[1] = -annot->pan_y * (2.0f / (float)h);
        v.w = (float)w; v.h = (float)h;

        float best = -INFINITY;
        int found = -1;
        const guint32 vc = annot->mesh_vertex_count;
        for (guint32 n = 0; n < annot->node_count; ++n) {
            const Annot3DNode &nd = annot->nodes[n];
            if (!nd.visible || nodeOpacity(n) <= 0.001f) continue;
            bool hit = false;

            if (node_ranges_drawable && nd.tri_count > 0 && annot->mesh_indices &&
                (guint64)nd.tri_start + nd.tri_count <= annot->mesh_triangle_count)
                hit |= pick3d_triangles(&v, annot->mesh_positions, vc, annot->mesh_indices,
                                        nd.tri_start, nd.tri_count, (float)x, (float)y, &best) != 0;
            if (nd.point_count > 0 && annot->mesh_point_indices &&
                (guint64)nd.point_start + nd.point_count <= annot->mesh_point_count)
                hit |= pick3d_points(&v, annot->mesh_positions, vc, annot->mesh_point_indices,
                                     nd.point_start, nd.point_count, (float)x, (float)y, 5.0f  , &best) != 0;
            if (nd.line_count > 0 && annot->mesh_line_indices &&
                (guint64)nd.line_start + nd.line_count <= annot->mesh_line_count)
                hit |= pick3d_lines(&v, annot->mesh_positions, vc, annot->mesh_line_indices,
                                    nd.line_start, nd.line_count, (float)x, (float)y, 4.0f  , &best) != 0;
            if (hit) found = (int)n;
        }
        return found;
    }

    bool ensureTreeData() {
        if (!annot || !annot->nodes || annot->node_count == 0) return false;
        if (tree_order.size() == annot->node_count) return true;
        if (!buildTreeData()) return false;
        syncTreeChecks();
        return true;
    }

    void setSelectedNode(int id, bool reveal) {
        if (!annot || !annot->nodes || id >= (int)annot->node_count) id = -1;
        selected_node_id = id;

        ensureTreeData();
        if (reveal && id >= 0) revealTreeNode((guint32)id);
        if (tree_list_view) applyTreeChecks(tree_list_view);
        updateObjectData();
        queueRender();
    }

    int treeRowOf(guint32 id) {
        if (!tree_model) return -1;
        guint n = g_list_model_get_n_items(G_LIST_MODEL(tree_model));
        for (guint i = 0; i < n; ++i) {
            GtkTreeListRow *row = gtk_tree_list_model_get_row(tree_model, i);
            if (!row) continue;
            GObject *item = G_OBJECT(gtk_tree_list_row_get_item(row));
            guint id1 = GPOINTER_TO_UINT(g_object_get_data(item, "node-id"));
            g_object_unref(item);
            g_object_unref(row);
            if (id1 == id + 1) return (int)i;
        }
        return -1;
    }

    void revealTreeNode(guint32 id) {
        if (!tree_model || !tree_list_view || id >= tree_eff.size()) return;
        std::vector<guint32> chain;
        for (int32_t p = tree_eff[id]; p >= 0 && chain.size() <= tree_eff.size(); p = tree_eff[p]) chain.push_back((guint32)p);
        for (size_t k = chain.size(); k-- > 0;) {
            int r = treeRowOf(chain[k]);
            if (r < 0) return;
            GtkTreeListRow *row = gtk_tree_list_model_get_row(tree_model, (guint)r);
            if (row) {
                gtk_tree_list_row_set_expanded(row, TRUE);
                g_object_unref(row);
            }
        }

        if (reveal_idle_id) return;
        reveal_idle_id = g_idle_add(+[](gpointer user_data) -> gboolean {
            auto *self = static_cast<Gl3DPanel *>(user_data);
            self->reveal_idle_id = 0;
            if (self->selected_node_id >= 0 && self->tree_list_view) {
                int row = self->treeRowOf((guint32)self->selected_node_id);
                if (row >= 0) gtk_list_view_scroll_to(GTK_LIST_VIEW(self->tree_list_view), (guint)row, GTK_LIST_SCROLL_NONE, NULL);
            }
            return G_SOURCE_REMOVE;
        }, this);
    }

    bool subtreeBounds(guint32 id, float mn[3], float mx[3]) {
        if (!ensureTreeData()) return false;
        bool any = false;
        for (guint32 k = tree_pos[id], end = tree_pos[id] + tree_size[id]; k < end; ++k) {
            const Annot3DNode &nd = annot->nodes[tree_order[k]];
            if (nd.tri_count == 0 && nd.point_count == 0 && nd.line_count == 0) continue;
            for (int a = 0; a < 3; ++a) {
                if (!any || nd.bbox_min[a] < mn[a]) mn[a] = nd.bbox_min[a];
                if (!any || nd.bbox_max[a] > mx[a]) mx[a] = nd.bbox_max[a];
            }
            any = true;
        }
        return any;
    }

    void zoomToNode(guint32 id) {
        float mn[3], mx[3];
        if (!subtreeBounds(id, mn, mx)) return;
        int w = gtk_widget_get_width(gl_area), h = gtk_widget_get_height(gl_area);
        if (w < 1 || h < 1) return;
        float c[3] = { (mn[0] + mx[0]) * 0.5f, (mn[1] + mx[1]) * 0.5f, (mn[2] + mx[2]) * 0.5f };
        float r = 0.5f * sqrtf((mx[0] - mn[0]) * (mx[0] - mn[0]) + (mx[1] - mn[1]) * (mx[1] - mn[1]) + (mx[2] - mn[2]) * (mx[2] - mn[2]));
        Transform3D t;
        compute_3d_transform(annot, &t);
        if (r < t.radius * 1e-4f) r = t.radius * 1e-4f;

        double unzoomed = annot3d_scale(annot, t, w, h) / exp((double)annot->user_zoom_log);
        double want = ((w < h ? w : h) * 0.38) / r;
        double zl = log(want / unzoomed);
        if (zl > 12.0) zl = 12.0;
        if (zl < -6.0) zl = -6.0;
        setUserZoom(zl);

        annot->pan_x = annot->pan_y = 0.0f;
        double scale = annot3d_scale(annot, t, w, h);
        Pick3DView v;
        memcpy(v.R, t.R_model, sizeof(v.R));
        v.c[0] = t.cx; v.c[1] = t.cy; v.c[2] = t.cz;
        v.sx = (float)(scale * 2.0 / w); v.sy = (float)(scale * 2.0 / h); v.sz = v.sx;
        v.cam = t.camDist * v.sz;
        v.pan[0] = v.pan[1] = 0.0f;
        v.w = (float)w; v.h = (float)h;
        float s[3];
        pick3d_project(&v, c, s);
        annot->pan_x = (float)(w * 0.5 - s[0]);
        annot->pan_y = (float)(h * 0.5 - s[1]);
        queueRender();
    }

    void setSubtreeVisible(guint32 id, guint8 v) {
        if (!ensureTreeData()) return;
        model_tree_set_subtree_visible(tree_order.data(), tree_pos.data(), tree_size.data(), id,
                                       &annot->nodes[0].visible, sizeof(Annot3DNode), v);
    }

    void setSubtreeOpacity(guint32 id, float op) {
        if (!ensureTreeData()) return;
        if (user_opacity.size() != annot->node_count) user_opacity.assign(annot->node_count, 1.0f);
        for (guint32 k = tree_pos[id], end = tree_pos[id] + tree_size[id]; k < end; ++k) user_opacity[tree_order[k]] = op;
    }

    void setSubtreeTint(guint32 id, const std::array<float, 4> &tint) {
        if (!ensureTreeData()) return;
        if (user_tint.size() != annot->node_count) user_tint.assign(annot->node_count, std::array<float, 4>{ 0, 0, 0, 0 });
        for (guint32 k = tree_pos[id], end = tree_pos[id] + tree_size[id]; k < end; ++k) user_tint[tree_order[k]] = tint;
    }

    void afterNodeChange() {
        syncTreeChecks();
        updateObjectData();
        queueRender();
    }

    void buildNodeActions() {
        node_actions = g_simple_action_group_new();
        struct Entry { const char *name; const char *param; void (*fn)(Gl3DPanel *, GVariant *); };
        static const Entry entries[] = {

            { "isolate", nullptr, [](Gl3DPanel *s, GVariant *) {
                s->pauseFrameSequence();
                for (guint32 i = 0; i < s->annot->node_count; ++i) s->annot->nodes[i].visible = 0;
                s->setSubtreeVisible((guint32)s->menu_node_id, 1);
                s->afterNodeChange();
                s->zoomToNode((guint32)s->menu_node_id);
            } },
            { "zoom", nullptr, [](Gl3DPanel *s, GVariant *) { s->zoomToNode((guint32)s->menu_node_id); } },
            { "hide", nullptr, [](Gl3DPanel *s, GVariant *) {
                s->pauseFrameSequence();
                s->setSubtreeVisible((guint32)s->menu_node_id, 0);
                s->afterNodeChange();
            } },
            { "show-all", nullptr, [](Gl3DPanel *s, GVariant *) {
                s->pauseFrameSequence();
                for (guint32 i = 0; i < s->annot->node_count; ++i) s->annot->nodes[i].visible = 1;
                s->afterNodeChange();
            } },

            { "opacity", "i", [](Gl3DPanel *s, GVariant *p) {
                int pct = g_variant_get_int32(p);
                s->setSubtreeOpacity((guint32)s->menu_node_id, CLAMP(pct, 0, 100) / 100.0f);
                s->afterNodeChange();
            } },
            { "color", nullptr, [](Gl3DPanel *s, GVariant *) { s->chooseNodeColor(); } },

            { "reset", nullptr, [](Gl3DPanel *s, GVariant *) {
                s->setSubtreeOpacity((guint32)s->menu_node_id, 1.0f);
                s->setSubtreeTint((guint32)s->menu_node_id, std::array<float, 4>{ 0, 0, 0, 0 });
                s->afterNodeChange();
            } },
        };
        for (const Entry &e : entries) {
            GSimpleAction *act = g_simple_action_new(e.name, e.param ? G_VARIANT_TYPE(e.param) : nullptr);
            g_object_set_data(G_OBJECT(act), "fn", (gpointer)e.fn);
            g_signal_connect(act, "activate", G_CALLBACK(+[](GSimpleAction *a, GVariant *param, gpointer user_data) {
                auto *self = static_cast<Gl3DPanel *>(user_data);

                if (!self->annot || !self->annot->nodes || self->menu_node_id < 0 ||
                    (guint32)self->menu_node_id >= self->annot->node_count) return;
                auto fn = (void (*)(Gl3DPanel *, GVariant *))g_object_get_data(G_OBJECT(a), "fn");
                fn(self, param);
            }), this);
            g_action_map_add_action(G_ACTION_MAP(node_actions), G_ACTION(act));
            g_object_unref(act);
        }
        gtk_widget_insert_action_group(gl_area, "node", G_ACTION_GROUP(node_actions));
    }

    static GMenuModel *nodeMenuModel() {
        GMenu *menu = g_menu_new();
        GMenu *view = g_menu_new();
        g_menu_append(view, _("Isolate"), "node.isolate");
        g_menu_append(view, _("Zoom to"), "node.zoom");
        g_menu_append(view, _("Hide"), "node.hide");
        g_menu_append(view, _("Show all"), "node.show-all");
        g_menu_append_section(menu, NULL, G_MENU_MODEL(view));
        g_object_unref(view);
        GMenu *look = g_menu_new();
        GMenu *opacity = g_menu_new();
        static const int pcts[] = { 100, 75, 50, 25 };
        for (int pct : pcts) {
            char label[16];
            snprintf(label, sizeof(label), "%d%%", pct);
            GMenuItem *it = g_menu_item_new(label, NULL);
            g_menu_item_set_action_and_target_value(it, "node.opacity", g_variant_new_int32(pct));
            g_menu_append_item(opacity, it);
            g_object_unref(it);
        }
        g_menu_append_submenu(look, _("Opacity"), G_MENU_MODEL(opacity));
        g_object_unref(opacity);
        g_menu_append(look, _("Color..."), "node.color");
        g_menu_append(look, _("Reset appearance"), "node.reset");
        g_menu_append_section(menu, NULL, G_MENU_MODEL(look));
        g_object_unref(look);
        return G_MENU_MODEL(menu);
    }

    void popupNodeMenu(int id, GtkWidget *parent, double x, double y) {
        menu_node_id = id;
        GtkWidget *pop = nullptr;
        if (parent == gl_area) {
            if (!gl_menu) {
                GMenuModel *model = nodeMenuModel();
                gl_menu = gtk_popover_menu_new_from_model(model);
                watchWidget(gl_menu);
                g_object_unref(model);
                gtk_widget_set_parent(gl_menu, gl_area);
                gtk_popover_set_has_arrow(GTK_POPOVER(gl_menu), FALSE);
            }
            pop = gl_menu;
        } else {
            pop = GTK_WIDGET(g_object_get_data(G_OBJECT(parent), "node-menu"));
        }
        if (!pop) return;
        GdkRectangle rect = { (int)x, (int)y, 1, 1 };
        gtk_popover_set_pointing_to(GTK_POPOVER(pop), &rect);
        gtk_popover_popup(GTK_POPOVER(pop));
    }

    void chooseNodeColor() {
        if (color_request) return;
        color_request = new ColorRequest{ this, g_cancellable_new() };
        GtkColorDialog *dlg = gtk_color_dialog_new();
        gtk_color_dialog_set_with_alpha(dlg, FALSE);
        GdkRGBA init = { 0.8f, 0.8f, 0.8f, 1.0f };
        if ((guint32)menu_node_id < user_tint.size() && user_tint[menu_node_id][3] > 0.0f) {
            init.red = user_tint[menu_node_id][0];
            init.green = user_tint[menu_node_id][1];
            init.blue = user_tint[menu_node_id][2];
        }

        GtkRoot *root = gtk_widget_get_root(model_tree_win && gtk_widget_get_visible(model_tree_win) ? model_tree_win : gl_area);
        gtk_color_dialog_choose_rgba(dlg, root && GTK_IS_WINDOW(root) ? GTK_WINDOW(root) : nullptr, &init,
                                     color_request->cancel,
            +[](GObject *src, GAsyncResult *res, gpointer user_data) {
                auto *req = static_cast<ColorRequest *>(user_data);
                Gl3DPanel *self = req->panel;

                GdkRGBA *c = gtk_color_dialog_choose_rgba_finish(GTK_COLOR_DIALOG(src), res, nullptr);
                if (c && self && self->menu_node_id >= 0 && self->annot && (guint32)self->menu_node_id < self->annot->node_count) {
                    self->setSubtreeTint((guint32)self->menu_node_id, std::array<float, 4>{ c->red, c->green, c->blue, 1.0f });
                    self->afterNodeChange();
                }
                if (c) gdk_rgba_free(c);
                if (self) self->color_request = nullptr;
                g_object_unref(req->cancel);
                delete req;
                g_object_unref(src);
            }, color_request);
    }

    void updateObjectData() {
        if (!obj_data_label) return;
        if (selected_node_id < 0 || !annot || !annot->nodes || (guint32)selected_node_id >= annot->node_count) {
            gtk_label_set_text(GTK_LABEL(obj_data_label), _("Select a component in the list or click it in the model."));
            return;
        }
        const guint32 id = (guint32)selected_node_id;
        const Annot3DNode &nd = annot->nodes[id];
        GString *s = g_string_new(NULL);
        char *esc = g_markup_escape_text(gl3d_node_label(annot, id).c_str(), -1);
        g_string_append_printf(s, "<b>%s</b>\n", esc);
        g_free(esc);
        bool geom = nd.tri_count || nd.point_count || nd.line_count;
        g_string_append_printf(s, "%s: %s\n", _("Type"), geom ? _("Part") : _("Group"));
        if (nd.tri_count) g_string_append_printf(s, "%s: %u\n", _("Triangles"), nd.tri_count);
        if (nd.point_count) g_string_append_printf(s, "%s: %u\n", _("Points"), nd.point_count);
        if (nd.line_count) g_string_append_printf(s, "%s: %u\n", _("Lines"), nd.line_count);
        if (ensureTreeData()) {
            int32_t p = tree_eff[id];
            if (p >= 0) {
                char *pe = g_markup_escape_text(gl3d_node_label(annot, (guint32)p).c_str(), -1);
                g_string_append_printf(s, "%s: %s\n", _("Parent"), pe);
                g_free(pe);
            }
            if (!tree_children[id].empty())
                g_string_append_printf(s, "%s: %zu (%u %s)\n", _("Children"), tree_children[id].size(),
                                       tree_size[id] - 1, _("in total"));
            guint32 tris = 0;
            for (guint32 k = tree_pos[id], end = tree_pos[id] + tree_size[id]; k < end; ++k) tris += annot->nodes[tree_order[k]].tri_count;

            if (tris != nd.tri_count) g_string_append_printf(s, "%s: %u\n", _("Triangles in subtree"), tris);
        }
        float mn[3], mx[3];
        const bool have_bounds = subtreeBounds(id, mn, mx);

        const bool known_unit = annot->fmt_unit_mm > 0.0f;
        double unit = known_unit ? (double)annot->fmt_unit_mm : 1.0;
        std::string len_suffix, area_suffix, vol_suffix;
        if (known_unit) {
            double max_mm = 0.0;
            if (have_bounds)
                for (int a = 0; a < 3; ++a) max_mm = std::max(max_mm, (double)(mx[a] - mn[a]) * unit);
            const MeasureUnit mu = measure_unit_for_mm(max_mm);
            unit /= mu.mm_per_unit;
            len_suffix = std::string(" ") + mu.length;
            area_suffix = std::string(" ") + mu.area;
            vol_suffix = std::string(" ") + mu.volume;
        }

        if (have_bounds) {
            const double dx = (mx[0] - mn[0]) * unit, dy = (mx[1] - mn[1]) * unit, dz = (mx[2] - mn[2]) * unit;
            g_string_append_printf(s, "%s X: %.4g%s\n", _("Size"), dx, len_suffix.c_str());
            g_string_append_printf(s, "%s Y: %.4g%s\n", _("Size"), dy, len_suffix.c_str());
            g_string_append_printf(s, "%s Z: %.4g%s\n", _("Size"), dz, len_suffix.c_str());
            g_string_append_printf(s, "%s: %.4g%s\n", _("Diagonal"), sqrt(dx * dx + dy * dy + dz * dz), len_suffix.c_str());
        }

        if (node_ranges_drawable && annot->mesh_indices && annot->mesh_positions && ensureTreeData()) {
            double vol = 0.0, area = 0.0;
            bool any = false;
            for (guint32 k = tree_pos[id], end = tree_pos[id] + tree_size[id]; k < end; ++k) {
                const Annot3DNode &pn = annot->nodes[tree_order[k]];
                if (pn.tri_count == 0 || (guint64)pn.tri_start + pn.tri_count > annot->mesh_triangle_count) continue;
                vol += mesh_volume(annot->mesh_positions, annot->mesh_vertex_count, annot->mesh_indices,
                                   pn.tri_start, pn.tri_count);
                area += mesh_area(annot->mesh_positions, annot->mesh_vertex_count, annot->mesh_indices,
                                  pn.tri_start, pn.tri_count);
                any = true;
            }
            if (any) {
                g_string_append_printf(s, "%s: %.4g%s\n", _("Surface area"), area * unit * unit, area_suffix.c_str());
                g_string_append_printf(s, "%s: %.4g%s\n", _("Volume"), vol * unit * unit * unit, vol_suffix.c_str());
            }
        }
        float op = nodeOpacity(id);
        if (op < 0.999f) g_string_append_printf(s, "%s: %d%%\n", _("Opacity"), (int)(op * 100.0f + 0.5f));
        if (s->len && s->str[s->len - 1] == '\n') g_string_truncate(s, s->len - 1);
        gtk_label_set_markup(GTK_LABEL(obj_data_label), s->str);
        g_string_free(s, TRUE);
    }

    bool buildTreeData() {
        guint32 n = annot->node_count;
        std::vector<int32_t> parent(n);
        for (guint32 i = 0; i < n; ++i) parent[i] = annot->nodes[i].parent_id;
        tree_eff.assign(n, -1);
        tree_order.assign(n, 0);
        tree_pos.assign(n, 0);
        tree_size.assign(n, 0);
        tree_shown.assign(n, 0);
        if (!model_tree_effective_parents(parent.data(), n, tree_eff.data()) ||
            !model_tree_preorder(tree_eff.data(), n, tree_order.data(), tree_pos.data(), tree_size.data())) {
            tree_order.clear();
            return false;
        }
        tree_children.assign(n, {});
        for (guint32 i = 0; i < n; ++i)
            if (tree_eff[i] >= 0) tree_children[tree_eff[i]].push_back(i);
        return true;
    }

    static GListModel *treeNodeStore(const std::vector<uint32_t> &ids) {
        GListStore *store = g_list_store_new(G_TYPE_OBJECT);
        for (uint32_t id : ids) {
            GObject *item = G_OBJECT(g_object_new(G_TYPE_OBJECT, NULL));
            g_object_set_data(item, "node-id", GUINT_TO_POINTER(id + 1));
            g_list_store_append(store, item);
            g_object_unref(item);
        }
        return G_LIST_MODEL(store);
    }

    void setTreeExpanded(gboolean expanded) {
        if (!tree_model) return;
        for (guint i = 0; i < g_list_model_get_n_items(G_LIST_MODEL(tree_model)); ++i) {
            GtkTreeListRow *row = gtk_tree_list_model_get_row(tree_model, i);
            if (!row) continue;
            gtk_tree_list_row_set_expanded(row, expanded);
            g_object_unref(row);
        }
    }

    GtkWidget *buildTreeListView() {
        std::vector<uint32_t> roots;
        for (guint32 i = 0; i < (guint32)tree_eff.size(); ++i)
            if (tree_eff[i] < 0) roots.push_back(i);

        tree_model = gtk_tree_list_model_new(treeNodeStore(roots), FALSE, FALSE,
            +[](gpointer item, gpointer user_data) -> GListModel * {
                auto *self = static_cast<Gl3DPanel *>(user_data);
                guint id1 = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(item), "node-id"));
                if (id1 == 0 || id1 > self->tree_children.size() || self->tree_children[id1 - 1].empty()) return nullptr;
                return treeNodeStore(self->tree_children[id1 - 1]);
            }, this, nullptr);

        GtkListItemFactory *factory = gtk_signal_list_item_factory_new();
        g_signal_connect(factory, "setup", G_CALLBACK(+[](GtkSignalListItemFactory *, GObject *obj, gpointer user_data) {
            GtkWidget *expander = gtk_tree_expander_new();
            GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);

            GtkWidget *chk = gtk_check_button_new();
            g_object_set_data(G_OBJECT(chk), "model-tree-check", GINT_TO_POINTER(1));
            g_signal_connect(chk, "toggled", G_CALLBACK(+[](GtkCheckButton *btn, gpointer user_data) {
                auto *self = static_cast<Gl3DPanel *>(user_data);
                if (self->tree_syncing) return;
                guint id1 = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(btn), "node-id"));
                if (id1 == 0 || !self->annot || !self->annot->nodes ||
                    self->tree_order.size() != self->annot->node_count || id1 > self->annot->node_count) return;

                self->pauseFrameSequence();
                model_tree_set_subtree_visible(self->tree_order.data(), self->tree_pos.data(), self->tree_size.data(),
                                               id1 - 1, &self->annot->nodes[0].visible, sizeof(Annot3DNode),
                                               gtk_check_button_get_active(btn) ? 1 : 0);
                self->syncTreeChecks();
                self->queueRender();
            }), user_data);
            gtk_box_append(GTK_BOX(row), chk);

            GtkWidget *row_btn = gtk_button_new();
            gtk_widget_add_css_class(row_btn, "flat");
            gtk_widget_add_css_class(row_btn, "model-tree-name");
            gtk_widget_set_hexpand(row_btn, TRUE);
            GtkWidget *btn_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
            GtkWidget *lbl_name = gtk_label_new(NULL);
            gtk_widget_set_halign(lbl_name, GTK_ALIGN_START);
            gtk_label_set_ellipsize(GTK_LABEL(lbl_name), PANGO_ELLIPSIZE_END);
            gtk_widget_set_hexpand(lbl_name, TRUE);
            gtk_box_append(GTK_BOX(btn_box), lbl_name);
            GtkWidget *lbl_tri = gtk_label_new(NULL);
            gtk_widget_set_tooltip_text(lbl_tri, _("Triangles in this component's mesh (its own geometry, without children)"));
            gtk_widget_add_css_class(lbl_tri, "dim-label");
            gtk_widget_set_halign(lbl_tri, GTK_ALIGN_END);
            gtk_box_append(GTK_BOX(btn_box), lbl_tri);
            gtk_button_set_child(GTK_BUTTON(row_btn), btn_box);
            g_signal_connect(row_btn, "clicked", G_CALLBACK(+[](GtkButton *b, gpointer user_data) {
                auto *self = static_cast<Gl3DPanel *>(user_data);
                guint id1 = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(b), "node-id"));
                if (id1 == 0) return;
                int nid = (int)id1 - 1;
                self->setSelectedNode(self->selected_node_id == nid ? -1 : nid, false);
            }), user_data);
            g_object_set_data(G_OBJECT(row_btn), "model-tree-btn", GINT_TO_POINTER(1));

            GMenuModel *model = nodeMenuModel();
            GtkWidget *menu = gtk_popover_menu_new_from_model(model);
            g_object_unref(model);
            gtk_widget_set_parent(menu, row_btn);
            gtk_popover_set_has_arrow(GTK_POPOVER(menu), FALSE);
            g_object_set_data(G_OBJECT(row_btn), "node-menu", menu);
            GtkGesture *rclick = gtk_gesture_click_new();
            gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(rclick), GDK_BUTTON_SECONDARY);
            g_signal_connect(rclick, "released", G_CALLBACK(+[](GtkGestureClick *g, int, double x, double y, gpointer user_data) {
                auto *self = static_cast<Gl3DPanel *>(user_data);
                GtkWidget *btn = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(g));
                guint id1 = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(btn), "node-id"));
                if (id1 == 0) return;
                self->setSelectedNode((int)id1 - 1, false);
                self->popupNodeMenu((int)id1 - 1, btn, x, y);
            }), user_data);
            gtk_widget_add_controller(row_btn, GTK_EVENT_CONTROLLER(rclick));

            g_signal_connect(row_btn, "destroy", G_CALLBACK(+[](GtkWidget *b, gpointer) {
                GtkWidget *m = GTK_WIDGET(g_object_get_data(G_OBJECT(b), "node-menu"));
                if (m) gtk_widget_unparent(m);
                g_object_set_data(G_OBJECT(b), "node-menu", NULL);
            }), nullptr);
            gtk_box_append(GTK_BOX(row), row_btn);

            gtk_tree_expander_set_child(GTK_TREE_EXPANDER(expander), row);
            g_object_set_data(G_OBJECT(expander), "chk", chk);
            g_object_set_data(G_OBJECT(expander), "btn", row_btn);
            g_object_set_data(G_OBJECT(expander), "name", lbl_name);
            g_object_set_data(G_OBJECT(expander), "tri", lbl_tri);

            gtk_list_item_set_activatable(GTK_LIST_ITEM(obj), FALSE);
            gtk_list_item_set_child(GTK_LIST_ITEM(obj), expander);
        }), this);
        g_signal_connect(factory, "bind", G_CALLBACK(+[](GtkSignalListItemFactory *, GObject *obj, gpointer user_data) {
            auto *self = static_cast<Gl3DPanel *>(user_data);
            GtkListItem *li = GTK_LIST_ITEM(obj);
            GtkWidget *expander = gtk_list_item_get_child(li);
            GtkTreeListRow *row = GTK_TREE_LIST_ROW(gtk_list_item_get_item(li));
            gtk_tree_expander_set_list_row(GTK_TREE_EXPANDER(expander), row);
            GObject *item = G_OBJECT(gtk_tree_list_row_get_item(row));
            guint id1 = GPOINTER_TO_UINT(g_object_get_data(item, "node-id"));
            g_object_unref(item);
            if (id1 == 0 || !self->annot || !self->annot->nodes || id1 > self->annot->node_count) return;
            const Annot3DNode &node = self->annot->nodes[id1 - 1];

            GtkWidget *lbl_tri = GTK_WIDGET(g_object_get_data(G_OBJECT(expander), "tri"));
            gtk_label_set_text(GTK_LABEL(g_object_get_data(G_OBJECT(expander), "name")),
                               gl3d_node_label(self->annot, id1 - 1).c_str());
            if (node.tri_count > 0) {
                char tri_buf[32];
                snprintf(tri_buf, sizeof(tri_buf), "%u \u25b3", node.tri_count);
                gtk_label_set_text(GTK_LABEL(lbl_tri), tri_buf);
            }
            gtk_widget_set_visible(lbl_tri, node.tri_count > 0);

            GtkWidget *chk = GTK_WIDGET(g_object_get_data(G_OBJECT(expander), "chk"));
            g_object_set_data(G_OBJECT(chk), "node-id", GUINT_TO_POINTER(id1));
            g_object_set_data(G_OBJECT(g_object_get_data(G_OBJECT(expander), "btn")), "node-id", GUINT_TO_POINTER(id1));
            self->setTreeCheck(chk);
            self->setTreeRowHighlight(GTK_WIDGET(g_object_get_data(G_OBJECT(expander), "btn")));
        }), this);

        g_signal_connect(factory, "unbind", G_CALLBACK(+[](GtkSignalListItemFactory *, GObject *obj, gpointer) {
            GtkWidget *expander = gtk_list_item_get_child(GTK_LIST_ITEM(obj));
            gtk_tree_expander_set_list_row(GTK_TREE_EXPANDER(expander), NULL);
            g_object_set_data(G_OBJECT(g_object_get_data(G_OBJECT(expander), "chk")), "node-id", NULL);
            g_object_set_data(G_OBJECT(g_object_get_data(G_OBJECT(expander), "btn")), "node-id", NULL);
        }), nullptr);

        tree_list_view = gtk_list_view_new(GTK_SELECTION_MODEL(gtk_no_selection_new(G_LIST_MODEL(tree_model))), factory);
        gtk_widget_add_css_class(tree_list_view, "model-tree");

        for (guint i = 0; i < g_list_model_get_n_items(G_LIST_MODEL(tree_model)); ++i) {
            GtkTreeListRow *row = gtk_tree_list_model_get_row(tree_model, i);
            if (!row) continue;
            if (gtk_tree_list_row_get_depth(row) == 0) gtk_tree_list_row_set_expanded(row, TRUE);
            g_object_unref(row);
        }
        return tree_list_view;
    }

    void appendViewsSection(GtkWidget *root_vbox) {
        if (!annot || !annot->views) return;
        GtkStringList *names = gtk_string_list_new(NULL);
        std::vector<guint32> idx;
        for (guint32 i = 0; i < annot->view_count; ++i) {
            if (!annot->views[i].has_rotation) continue;
            if (annot->views[i].name[0]) {
                gtk_string_list_append(names, annot->views[i].name);
            } else {
                char *nm = g_strdup_printf(_("View %u"), i + 1);
                gtk_string_list_append(names, nm);
                g_free(nm);
            }
            idx.push_back(i);
        }
        if (idx.empty()) {
            g_object_unref(names);
            return;
        }
        gtk_box_append(GTK_BOX(root_vbox), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
        GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        gtk_widget_set_margin_start(box, 12);
        gtk_widget_set_margin_end(box, 12);
        gtk_widget_set_margin_top(box, 6);
        gtk_widget_set_margin_bottom(box, 6);
        GtkWidget *lbl = gtk_label_new(_("Model views"));
        gtk_widget_add_css_class(lbl, "heading");
        gtk_box_append(GTK_BOX(box), lbl);

        const char *const first[] = { _("Choose a view"), NULL };
        gtk_string_list_splice(names, 0, 0, first);
        GtkWidget *dd = gtk_drop_down_new(G_LIST_MODEL(names), NULL);
        gtk_widget_set_hexpand(dd, TRUE);

        gtk_drop_down_set_selected(GTK_DROP_DOWN(dd), 0);

        auto *idx_copy = new std::vector<guint32>(idx);
        g_object_set_data_full(G_OBJECT(dd), "view-idx", idx_copy, +[](gpointer p) { delete static_cast<std::vector<guint32> *>(p); });
        g_signal_connect(dd, "notify::selected", G_CALLBACK(+[](GObject *o, GParamSpec *, gpointer user_data) {
            auto *self = static_cast<Gl3DPanel *>(user_data);
            guint sel = gtk_drop_down_get_selected(GTK_DROP_DOWN(o));
            auto *ids = static_cast<std::vector<guint32> *>(g_object_get_data(o, "view-idx"));
            if (sel == 0 || sel == GTK_INVALID_LIST_POSITION) return;
            sel -= 1;
            if (!ids || sel >= ids->size() || !self->annot || (*ids)[sel] >= self->annot->view_count) return;

            const float *vr = self->annot->views[(*ids)[sel]].rotation;
            float R[9];
            for (int r = 0; r < 3; ++r)
                for (int c = 0; c < 3; ++c) R[r * 3 + c] = vr[c * 3 + r];

            self->annot->pan_x = self->annot->pan_y = 0.0f;
            self->annot->user_zoom_log = 0.0f;
            self->annot->last_view_preset = -1;

            self->annot->u3d_view_fov = self->annot->views[(*ids)[sel]].fov > 0.0f ? self->annot->views[(*ids)[sel]].fov : 0.0f;
            self->startViewAnimation(R);
            self->syncToolbarState();
        }), this);
        gtk_box_append(GTK_BOX(box), dd);
        gtk_box_append(GTK_BOX(root_vbox), box);
    }

    void appendObjectDataSection(GtkWidget *root_vbox) {
        gtk_box_append(GTK_BOX(root_vbox), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
        GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
        gtk_widget_set_margin_start(box, 12);
        gtk_widget_set_margin_end(box, 12);
        gtk_widget_set_margin_top(box, 6);
        gtk_widget_set_margin_bottom(box, 10);
        GtkWidget *title = gtk_label_new(_("Object data"));
        gtk_widget_add_css_class(title, "heading");
        gtk_widget_set_halign(title, GTK_ALIGN_START);
        gtk_box_append(GTK_BOX(box), title);
        obj_data_label = gtk_label_new(NULL);
        gtk_widget_set_tooltip_text(obj_data_label, _("When the file declares its unit, measurements use the most readable one (µm, mm, m, km); otherwise they are in the model's units. "
                                                      "The volume is exact only for closed surfaces (solids)."));
        gtk_label_set_xalign(GTK_LABEL(obj_data_label), 0.0f);
        gtk_label_set_wrap(GTK_LABEL(obj_data_label), TRUE);
        gtk_label_set_selectable(GTK_LABEL(obj_data_label), TRUE);
        gtk_box_append(GTK_BOX(box), obj_data_label);
        gtk_box_append(GTK_BOX(root_vbox), box);
        updateObjectData();
    }

    void buildModelTreeWindow() {
        model_tree_win = gtk_window_new();
        watchWidget(model_tree_win);
        gtk_window_set_title(GTK_WINDOW(model_tree_win), _("3D component tree"));

        gtk_window_set_default_size(GTK_WINDOW(model_tree_win), 380, 680);
        gtk_window_set_modal(GTK_WINDOW(model_tree_win), FALSE);
        gtk_window_set_resizable(GTK_WINDOW(model_tree_win), TRUE);

        GtkRoot *root = gtk_widget_get_root(canvas_fixed);
        if (root && GTK_IS_WINDOW(root)) {
            gtk_window_set_transient_for(GTK_WINDOW(model_tree_win), GTK_WINDOW(root));
        }

        g_signal_connect(model_tree_win, "close-request", G_CALLBACK(+[](GtkWindow *w, gpointer user_data) -> gboolean {
            auto *self = static_cast<Gl3DPanel *>(user_data);
            gtk_widget_set_visible(GTK_WIDGET(w), FALSE);
            if (self->tree_btn && GTK_IS_TOGGLE_BUTTON(self->tree_btn)) {
                gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(self->tree_btn), FALSE);
            }
            return TRUE;
        }), this);

        GtkWidget *root_vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
        gtk_window_set_child(GTK_WINDOW(model_tree_win), root_vbox);

        if (node_actions) gtk_widget_insert_action_group(model_tree_win, "node", G_ACTION_GROUP(node_actions));

        GtkWidget *header_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
        gtk_widget_set_margin_start(header_bar, 12);
        gtk_widget_set_margin_end(header_bar, 12);
        gtk_widget_set_margin_top(header_bar, 10);
        gtk_widget_set_margin_bottom(header_bar, 8);

        char title_buf[128];
        guint32 count = annot ? annot->node_count : 0;
        if (count > 0) snprintf(title_buf, sizeof(title_buf), ngettext("%u component", "%u components", count), count);
        else snprintf(title_buf, sizeof(title_buf), "%s", _("Components"));
        GtkWidget *lbl_title = gtk_label_new(title_buf);
        gtk_widget_add_css_class(lbl_title, "heading");
        gtk_widget_set_halign(lbl_title, GTK_ALIGN_START);
        gtk_box_append(GTK_BOX(header_bar), lbl_title);

        GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_set_hexpand(spacer, TRUE);
        gtk_box_append(GTK_BOX(header_bar), spacer);

        bool have_tree = count > 0 && annot->nodes && buildTreeData();
        if (have_tree) syncTreeChecks();

        if (have_tree) {
            static const char *const show_icons[] = { "view-reveal-symbolic", NULL };
            static const char *const hide_icons[] = { "view-conceal-symbolic", NULL };

            static const char *const expand_icons[] = { "tree-expand-all-symbolic", "pan-down-symbolic", NULL };
            static const char *const collapse_icons[] = { "tree-collapse-all-symbolic", "pan-end-symbolic", NULL };
            GtkWidget *btn_show_all = gl3d_icon_button(show_icons, _("Show all"), _("Show all components"));
            gtk_widget_add_css_class(btn_show_all, "flat");
            g_signal_connect(btn_show_all, "clicked", G_CALLBACK(+[](GtkButton *, gpointer user_data) {
                auto *self = static_cast<Gl3DPanel *>(user_data);
                if (!self->annot || !self->annot->nodes) return;
                self->pauseFrameSequence();
                for (guint32 i = 0; i < self->annot->node_count; ++i) self->annot->nodes[i].visible = 1;
                self->syncTreeChecks();
                self->queueRender();
            }), this);
            gtk_box_append(GTK_BOX(header_bar), btn_show_all);

            GtkWidget *btn_hide_all = gl3d_icon_button(hide_icons, _("Hide all"), _("Hide all components"));
            gtk_widget_add_css_class(btn_hide_all, "flat");
            g_signal_connect(btn_hide_all, "clicked", G_CALLBACK(+[](GtkButton *, gpointer user_data) {
                auto *self = static_cast<Gl3DPanel *>(user_data);
                if (!self->annot || !self->annot->nodes) return;
                self->pauseFrameSequence();
                for (guint32 i = 0; i < self->annot->node_count; ++i) self->annot->nodes[i].visible = 0;
                self->syncTreeChecks();
                self->queueRender();
            }), this);
            gtk_box_append(GTK_BOX(header_bar), btn_hide_all);

            GtkWidget *btn_expand = gl3d_icon_button(expand_icons, _("Expand all"), _("Expand all"));
            gtk_widget_add_css_class(btn_expand, "flat");
            g_signal_connect(btn_expand, "clicked", G_CALLBACK(+[](GtkButton *, gpointer user_data) {
                static_cast<Gl3DPanel *>(user_data)->setTreeExpanded(TRUE);
            }), this);
            gtk_box_append(GTK_BOX(header_bar), btn_expand);
            GtkWidget *btn_collapse = gl3d_icon_button(collapse_icons, _("Collapse all"), _("Collapse all"));
            gtk_widget_add_css_class(btn_collapse, "flat");
            g_signal_connect(btn_collapse, "clicked", G_CALLBACK(+[](GtkButton *, gpointer user_data) {
                static_cast<Gl3DPanel *>(user_data)->setTreeExpanded(FALSE);
            }), this);
            gtk_box_append(GTK_BOX(header_bar), btn_collapse);
        }

        gtk_box_append(GTK_BOX(root_vbox), header_bar);

        gtk_box_append(GTK_BOX(root_vbox), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));

        GtkWidget *scrolled = gtk_scrolled_window_new();
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
        gtk_widget_set_vexpand(scrolled, TRUE);
        gtk_box_append(GTK_BOX(root_vbox), scrolled);

        if (have_tree) {
            gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), buildTreeListView());
            appendViewsSection(root_vbox);
            appendObjectDataSection(root_vbox);
        } else {
            GtkWidget *info_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
            gtk_widget_set_margin_top(info_box, 20);
            gtk_widget_set_margin_bottom(info_box, 20);
            gtk_widget_set_halign(info_box, GTK_ALIGN_CENTER);

            GtkWidget *lbl = gtk_label_new(_("No separate sub-components found in the model."));
            gtk_widget_add_css_class(lbl, "dim-label");
            gtk_box_append(GTK_BOX(info_box), lbl);

            char *mesh_desc = g_strdup_printf(_("Main mesh: %u vertices, %u faces"),
                                              annot ? annot->mesh_vertex_count : 0,
                                              annot ? annot->mesh_triangle_count : 0);
            GtkWidget *sub_lbl = gtk_label_new(mesh_desc);
            g_free(mesh_desc);
            gtk_widget_add_css_class(sub_lbl, "dim-label");
            gtk_box_append(GTK_BOX(info_box), sub_lbl);

            gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), info_box);
        }

        gtk_window_present(GTK_WINDOW(model_tree_win));
        if (tree_btn && GTK_IS_TOGGLE_BUTTON(tree_btn)) {
            gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(tree_btn), TRUE);
        }
    }

    GtkWidget *buildToolbar() {
        GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
        gtk_widget_add_css_class(box, "gl3d-toolbar");
        nav_item_buttons.clear();
        render_item_buttons.clear();

        static const char *const home_icons[] = {
            "go-home-symbolic", "user-home-symbolic", "view-restore-symbolic", "zoom-fit-best-symbolic", NULL
        };
        GtkWidget *home_btn = makeIconActionButton(home_icons, _("Home"), _("Reset to default view"), ACT3D_CENTRA);
        gtk_box_append(GTK_BOX(box), home_btn);

        nav_menu_btn = gtk_menu_button_new();
        gl3d_pressed_look(nav_menu_btn);
        gtk_menu_button_set_icon_name(GTK_MENU_BUTTON(nav_menu_btn), "view-3d-rotate-symbolic");
        gtk_widget_set_tooltip_text(nav_menu_btn, _("Navigation mode (Rotate / Pan)"));

        nav_popover = gtk_popover_new();
        gtk_popover_set_position(GTK_POPOVER(nav_popover), GTK_POS_TOP);
        GtkWidget *nav_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        gtk_widget_set_margin_start(nav_box, 6);
        gtk_widget_set_margin_end(nav_box, 6);
        gtk_widget_set_margin_top(nav_box, 6);
        gtk_widget_set_margin_bottom(nav_box, 6);

        nav_item_buttons.push_back(addPopoverItem(nav_box, nav_popover, _("Rotate"), "view-3d-rotate-symbolic",
                       annot->tool_mode == 0, TRUE, G_CALLBACK(onNavSelected), this, 0, false));
        nav_item_buttons.push_back(addPopoverItem(nav_box, nav_popover, _("Pan (Move)"), "view-3d-pan-symbolic",
                       annot->tool_mode == 1, TRUE, G_CALLBACK(onNavSelected), this, 1, false));

        gtk_popover_set_child(GTK_POPOVER(nav_popover), nav_box);
        gtk_menu_button_set_popover(GTK_MENU_BUTTON(nav_menu_btn), nav_popover);
        gtk_box_append(GTK_BOX(box), nav_menu_btn);

        view_item_buttons.clear();
        views_menu_btn = nullptr;
        std::vector<guint32> custom_views;
        for (guint32 i = 0; annot->pdf_views && i < annot->pdf_view_count; i++)
            if (annot3d_pdf_view_is_custom(annot, i)) custom_views.push_back(i);
        if (!custom_views.empty()) {
            views_menu_btn = gtk_menu_button_new();
            gl3d_pressed_look(views_menu_btn);
            gtk_menu_button_set_label(GTK_MENU_BUTTON(views_menu_btn), _("Views"));
            gtk_widget_set_tooltip_text(views_menu_btn, _("Views defined in the PDF"));
            GtkWidget *views_popover = gtk_popover_new();
            gtk_popover_set_position(GTK_POPOVER(views_popover), GTK_POS_TOP);
            GtkWidget *views_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
            gtk_widget_set_margin_start(views_box, 6);
            gtk_widget_set_margin_end(views_box, 6);
            gtk_widget_set_margin_top(views_box, 6);
            gtk_widget_set_margin_bottom(views_box, 6);
            GtkWidget *views_scroll = gtk_scrolled_window_new();
            gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(views_scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
            gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(views_scroll), TRUE);
            gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(views_scroll), 360);
            gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(views_scroll), views_box);
            for (guint32 i : custom_views) {
                const char *nm = annot->pdf_views[i].name;
                char *label = nm[0] ? g_strdup(nm) : g_strdup_printf(_("View %u"), i + 1);
                view_item_buttons.push_back(addPopoverItem(views_box, views_popover, label, nullptr,
                    annot->pdf_active_view == (int)i, TRUE, G_CALLBACK(onPdfViewSelected), this, (int)i, false));
                g_free(label);
            }
            gtk_popover_set_child(GTK_POPOVER(views_popover), views_scroll);
            gtk_menu_button_set_popover(GTK_MENU_BUTTON(views_menu_btn), views_popover);
            gtk_box_append(GTK_BOX(box), views_menu_btn);
        }

        gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_VERTICAL));

        btn_x = makePresetButton("X", ACT3D_ORTHO_X);
        btn_y = makePresetButton("Y", ACT3D_ORTHO_Y);
        btn_z = makePresetButton("Z", ACT3D_ORTHO_Z);

        btn_iso = makePresetButton(_("Iso"), ACT3D_ISO);
        gtk_widget_set_tooltip_text(btn_x, _("X-axis view"));
        gtk_widget_set_tooltip_text(btn_y, _("Y-axis view"));
        gtk_widget_set_tooltip_text(btn_z, _("Z-axis view"));
        gtk_widget_set_tooltip_text(btn_iso, _("Isometric view"));
        GtkWidget *preset_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_add_css_class(preset_box, "linked");
        gtk_widget_add_css_class(preset_box, "gl3d-presets");
        gtk_box_append(GTK_BOX(preset_box), btn_x);
        gtk_box_append(GTK_BOX(preset_box), btn_y);
        gtk_box_append(GTK_BOX(preset_box), btn_z);
        gtk_box_append(GTK_BOX(preset_box), btn_iso);
        gtk_box_append(GTK_BOX(box), preset_box);

        gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_VERTICAL));

        render_menu_btn = gtk_menu_button_new();
        gl3d_pressed_look(render_menu_btn);
        gtk_menu_button_set_icon_name(GTK_MENU_BUTTON(render_menu_btn), "view-3d-render-symbolic");
        gtk_widget_set_tooltip_text(render_menu_btn, _("Render mode"));

        render_popover = gtk_popover_new();
        gtk_popover_set_position(GTK_POPOVER(render_popover), GTK_POS_TOP);
        GtkWidget *render_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        gtk_widget_set_margin_start(render_box, 6);
        gtk_widget_set_margin_end(render_box, 6);
        gtk_widget_set_margin_top(render_box, 6);
        gtk_widget_set_margin_bottom(render_box, 6);

        struct { const char *name; int mode; } rmodes[] = {
            { _("Shaded"), RENDER3D_SHADED },
            { _("Solid"), RENDER3D_SOLID },
            { _("Transparent"), RENDER3D_TRANSPARENT },
            { _("Solid wireframe"), RENDER3D_SOLID_WIREFRAME },
            { _("Wireframe"), RENDER3D_WIREFRAME },
            { _("Shaded wireframe"), RENDER3D_SHADED_WIREFRAME },
            { _("Hidden wireframe"), RENDER3D_HIDDEN_WIREFRAME },
            { _("Vertices"), RENDER3D_VERTICES },
            { _("Shaded vertices"), RENDER3D_SHADED_VERTICES },
            { _("Bounding box"), RENDER3D_BBOX },
        };
        for (guint i = 0; i < G_N_ELEMENTS(rmodes); i++) {
            render_item_buttons.push_back(addPopoverItem(render_box, render_popover, rmodes[i].name, nullptr,
                           annot->render_mode == rmodes[i].mode, TRUE,
                           G_CALLBACK(onRenderModeSelected), this, rmodes[i].mode));
        }

        gtk_box_append(GTK_BOX(render_box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));

        addPopoverItem(render_box, render_popover, _("Transparent bounding box"), nullptr, FALSE, FALSE, nullptr, nullptr, 0);
        addPopoverItem(render_box, render_popover, _("Transparent bounding box outline"), nullptr, FALSE, FALSE, nullptr, nullptr, 0);
        addPopoverItem(render_box, render_popover, _("Solid outline"), nullptr, FALSE, FALSE, nullptr, nullptr, 0);
        addPopoverItem(render_box, render_popover, _("Illustration"), nullptr, FALSE, FALSE, nullptr, nullptr, 0);
        addPopoverItem(render_box, render_popover, _("Shaded illustration"), nullptr, FALSE, FALSE, nullptr, nullptr, 0);

        gtk_popover_set_child(GTK_POPOVER(render_popover), render_box);
        gtk_menu_button_set_popover(GTK_MENU_BUTTON(render_menu_btn), render_popover);
        gtk_box_append(GTK_BOX(box), render_menu_btn);

        static const char *const light_icons[] = {
            "weather-clear-symbolic", "display-brightness-symbolic", "light-bulb-symbolic", NULL
        };
        light_btn = makeIconToggleButton(light_icons, _("Light"), _("Toggle light shading"), ACT3D_LIGHT_TOGGLE);
        if (const char *found = gtk_button_get_icon_name(GTK_BUTTON(light_btn))) light_scene_icon = found;
        gtk_box_append(GTK_BOX(box), light_btn);

        static const char *const tree_icons[] = {
            "view-list-tree-symbolic", "view-list-symbolic", "format-indent-more-symbolic", NULL
        };
        tree_btn = makeIconToggleButton(tree_icons, _("Tree"), _("3D component tree (Model Tree)"), ACT3D_MODEL_TREE);
        gtk_box_append(GTK_BOX(box), tree_btn);

        anim_play_btn = nullptr;
        anim_scale = nullptr;
        if (animControls()) {
            gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_VERTICAL));
            static const char *const play_icons[] = { "media-playback-start-symbolic", NULL };
            anim_play_btn = makeIconToggleButton(play_icons, _("Play"), _("Play the animation"), ACT3D_ANIM_PLAY);
            gtk_box_append(GTK_BOX(box), anim_play_btn);
            anim_scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.0, anim_period,
                                              anim_ready ? anim_period / 200.0 : frame_dt);
            gtk_scale_set_draw_value(GTK_SCALE(anim_scale), FALSE);
            gtk_widget_set_size_request(anim_scale, 120, -1);
            gtk_widget_set_valign(anim_scale, GTK_ALIGN_CENTER);
            gtk_widget_set_tooltip_text(anim_scale, _("Animation time"));
            g_signal_connect(anim_scale, "value-changed", G_CALLBACK(onAnimScaleChanged), this);
            gtk_box_append(GTK_BOX(box), anim_scale);
        }

        GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_set_hexpand(spacer, TRUE);
        gtk_box_append(GTK_BOX(box), spacer);
        gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_VERTICAL));

        static const char *const download_icons[] = {
            "document-save-as-symbolic", "folder-download-symbolic", "document-save-symbolic", NULL
        };
        gboolean is_u3d = g_strcmp0(annot->stream_format, "U3D") == 0;
        char *download_tooltip = g_strdup_printf(_("Download the 3D model (.%s)"), is_u3d ? "u3d" : "prc");
        gtk_box_append(GTK_BOX(box),
            makeIconActionButton(download_icons, _("Download"), download_tooltip, ACT3D_DOWNLOAD));
        g_free(download_tooltip);

        syncToolbarState();
        return box;
    }

    void syncToolbarState() {

        if (zoom_osd && annot->user_zoom_log != zoom_osd_shown_log) showZoomOsd();
        if (nav_menu_btn) {
            gtk_menu_button_set_icon_name(GTK_MENU_BUTTON(nav_menu_btn),
                annot->tool_mode == 1 ? "view-3d-pan-symbolic" : "view-3d-rotate-symbolic");
            gtk_widget_set_tooltip_text(nav_menu_btn,
                annot->tool_mode == 1 ? _("Mode: Pan") : _("Mode: Rotate"));
        }
        if (render_menu_btn) {
            gtk_menu_button_set_icon_name(GTK_MENU_BUTTON(render_menu_btn), "view-3d-render-symbolic");
        }
        if (light_btn) {
            gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(light_btn), !annot->light_is_flat);

            const char *tip, *icon;
            if (annot->light_is_flat) {
                tip = _("Light: off (flat colors)");
                icon = "light-3d-off-symbolic";
            } else if (annot->light_user_override || !annot3d_has_scene_lights(annot)) {
                tip = _("Light: default light");
                icon = "light-3d-default-symbolic";
            } else {
                tip = annot->light_scheme != PDF3D_LS_ARTWORK ? _("Light: lighting scheme of the PDF view")
                                                               : _("Light: lights of the 3D model");
                icon = light_scene_icon.c_str();
            }
            gtk_button_set_icon_name(GTK_BUTTON(light_btn), icon);
            gtk_widget_set_tooltip_text(light_btn, tip);
        }
        for (GtkWidget *btn : view_item_buttons) {
            int idx = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "menu-param"));
            if (annot->pdf_active_view == idx) gtk_widget_add_css_class(btn, "selected");
            else gtk_widget_remove_css_class(btn, "selected");
        }
        GtkWidget *presets[] = { btn_x, btn_y, btn_z, btn_iso };
        for (int i = 0; i < 4; ++i) {
            if (presets[i])
                gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(presets[i]), annot->last_view_preset == i);
        }
        if (tree_btn && GTK_IS_TOGGLE_BUTTON(tree_btn)) {
            gboolean is_vis = model_tree_win && GTK_IS_WINDOW(model_tree_win) && gtk_widget_is_visible(model_tree_win);
            gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(tree_btn), is_vis);
        }

        for (GtkWidget *btn : nav_item_buttons) {
            int mode = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "menu-param"));
            if (annot->tool_mode == mode) gtk_widget_add_css_class(btn, "selected");
            else gtk_widget_remove_css_class(btn, "selected");
        }

        for (GtkWidget *btn : render_item_buttons) {
            int mode = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "menu-param"));
            GtkWidget *check = GTK_WIDGET(g_object_get_data(G_OBJECT(btn), "check-label"));
            if (check && GTK_IS_LABEL(check)) {
                gtk_label_set_text(GTK_LABEL(check), (annot->render_mode == mode) ? "✔" : "  ");
            }
        }
    }

    void handleViewPreset(int preset) {
        if (annot->last_view_preset == preset) {

            int f = annot->view_preset_flip;
            if (preset == 3) {
                bool flip_yaw = ((f & 1) != 0) == ((f & 2) != 0);
                annot->view_preset_flip = f ^ (flip_yaw ? 1 : 2);
            } else {
                annot->view_preset_flip = f ^ 1;
            }
        } else {
            annot->last_view_preset = preset;
            annot->view_preset_flip = 0;
        }
        float target_R[9];
        get_view_preset_matrix(preset, annot->view_preset_flip, target_R);
        startViewAnimation(target_R);
    }

    void handleToolbarAction(int action) {
        switch (action) {
            case ACT3D_ORTHO_X: handleViewPreset(0); break;
            case ACT3D_ORTHO_Y: handleViewPreset(1); break;
            case ACT3D_ORTHO_Z: handleViewPreset(2); break;
            case ACT3D_ISO:     handleViewPreset(3); break;
            case ACT3D_CENTRA:

                if (annot->pdf_default_view >= 0 && annot->pdf_views) {
                    selectPdfView(annot->pdf_default_view);
                } else {
                    annot3d_center(annot);
                    annot->last_view_preset = -1;
                    queueRender();
                }
                break;
            case ACT3D_NAV_ROTATE:
                annot->tool_mode = 0;
                break;
            case ACT3D_NAV_PAN:
                annot->tool_mode = 1;
                break;
            case ACT3D_LIGHT_TOGGLE:

                if (!annot3d_has_scene_lights(annot)) {
                    annot->light_is_flat = !annot->light_is_flat;
                } else if (annot->light_is_flat) {
                    annot->light_is_flat = FALSE;
                    annot->light_user_override = FALSE;
                } else if (!annot->light_user_override) {
                    annot->light_user_override = TRUE;
                } else {
                    annot->light_is_flat = TRUE;
                }
                queueRender();
                break;
            case ACT3D_MODEL_TREE:
                toggleModelTreeWindow();
                break;
            case ACT3D_DOWNLOAD:
                trigger_export_3d(tab, annot);
                break;
            case ACT3D_ANIM_PLAY:
                setAnimPlaying(!anim_playing);
                break;
        }
        syncToolbarState();
    }

    static void onRealize(GtkWidget *, gpointer user_data) {
        static_cast<Gl3DPanel *>(user_data)->handleRealize();
    }
    static void onUnrealize(GtkWidget *, gpointer user_data) {
        static_cast<Gl3DPanel *>(user_data)->handleUnrealize();
    }
    static gboolean onRender(GtkGLArea *, GdkGLContext *, gpointer user_data) {
        return static_cast<Gl3DPanel *>(user_data)->handleRender();
    }
    static void onDragBegin(GtkGestureDrag *, double x, double y, gpointer user_data) {
        static_cast<Gl3DPanel *>(user_data)->handleDragBegin(x, y);
    }
    static void onDragUpdate(GtkGestureDrag *, double offset_x, double offset_y, gpointer user_data) {
        static_cast<Gl3DPanel *>(user_data)->handleDragUpdate(offset_x, offset_y);
    }
    static void onDragEnd(GtkGestureDrag *, double offset_x, double offset_y, gpointer user_data) {
        static_cast<Gl3DPanel *>(user_data)->handleDragEnd(offset_x, offset_y);
    }
    static void onPanDragBegin(GtkGestureDrag *, double x, double y, gpointer user_data) {
        static_cast<Gl3DPanel *>(user_data)->handleDragBegin(x, y, TRUE);
    }
    static void onPanDragUpdate(GtkGestureDrag *, double offset_x, double offset_y, gpointer user_data) {
        static_cast<Gl3DPanel *>(user_data)->handleDragUpdate(offset_x, offset_y, TRUE);
    }
    static void onPanDragEnd(GtkGestureDrag *, double offset_x, double offset_y, gpointer user_data) {
        static_cast<Gl3DPanel *>(user_data)->handleDragEnd(offset_x, offset_y, TRUE);
    }
    static gboolean onScroll(GtkEventControllerScroll *, double, double dy, gpointer user_data) {
        static_cast<Gl3DPanel *>(user_data)->handleScroll(dy);
        return TRUE;
    }
    static gboolean onAnimTick(GtkWidget *, GdkFrameClock *frame_clock, gpointer user_data) {
        return static_cast<Gl3DPanel *>(user_data)->handleAnimTick(frame_clock);
    }
    static gboolean onAnimPlayTick(GtkWidget *, GdkFrameClock *frame_clock, gpointer user_data) {
        return static_cast<Gl3DPanel *>(user_data)->handleAnimPlayTick(frame_clock);
    }
    static void onAnimScaleChanged(GtkRange *range, gpointer user_data) {
        Gl3DPanel *p = static_cast<Gl3DPanel *>(user_data);
        if (p->anim_syncing) return;
        p->setAnimTime(gtk_range_get_value(range));
    }
    static void onToolbarClicked(GtkButton *button, gpointer user_data) {
        int action = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "act3d-code"));
        static_cast<Gl3DPanel *>(user_data)->handleToolbarAction(action);
    }
    static void onNavSelected(GtkButton *button, gpointer user_data) {
        Gl3DPanel *p = static_cast<Gl3DPanel *>(user_data);
        int mode = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "menu-param"));
        GtkWidget *popover = GTK_WIDGET(g_object_get_data(G_OBJECT(button), "menu-popover"));
        p->annot->tool_mode = mode;
        p->syncToolbarState();
        if (popover) gtk_popover_popdown(GTK_POPOVER(popover));
    }
    static void onPdfViewSelected(GtkButton *button, gpointer user_data) {
        Gl3DPanel *p = static_cast<Gl3DPanel *>(user_data);
        int idx = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "menu-param"));
        GtkWidget *popover = GTK_WIDGET(g_object_get_data(G_OBJECT(button), "menu-popover"));
        if (popover) gtk_popover_popdown(GTK_POPOVER(popover));
        p->selectPdfView(idx);
    }
    static void onRenderModeSelected(GtkButton *button, gpointer user_data) {
        Gl3DPanel *p = static_cast<Gl3DPanel *>(user_data);
        int mode = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "menu-param"));
        GtkWidget *popover = GTK_WIDGET(g_object_get_data(G_OBJECT(button), "menu-popover"));
        p->annot->render_mode = mode;
        p->syncToolbarState();
        if (popover) gtk_popover_popdown(GTK_POPOVER(popover));
        p->queueRender();
    }
};

Gl3DPanel *gl3d_panel_ensure(Tab *tab, Annot3DInfo *annot) {
    if (annot->gl3d_panel) return annot->gl3d_panel;
    annot->gl3d_panel = new Gl3DPanel(tab, annot, tab_get_canvas_fixed(tab));
    return annot->gl3d_panel;
}

void gl3d_panel_reposition(Gl3DPanel *panel, double x, double y, double w, double h) {
    panel->reposition(x, y, w, h);
}

gboolean gl3d_panel_draws_model(Gl3DPanel *panel) {
    return panel && !panel->gl_failed;
}

void gl3d_panel_free(Gl3DPanel *panel) {
    delete panel;
}

void gl3d_annot_apply_default_view(Annot3DInfo *a) {
    if (!a || a->pdf_view_initialized) return;
    a->pdf_view_initialized = TRUE;
    if (a->pdf_default_view >= 0) annot3d_apply_pdf_view(a, a->pdf_default_view);
    else if (a->nodes && a->node_count)
        model_tree_hide_frame_sequence(a->nodes[0].name, &a->nodes[0].visible, sizeof(Annot3DNode), a->node_count);
}
