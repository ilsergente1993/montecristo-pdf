#ifndef PDFVIEWER_PDF3D_VIEW_MATH_H
#define PDFVIEWER_PDF3D_VIEW_MATH_H

#include <math.h>
#include <string.h>

#include "../core/types.h"

static inline int pdf3d_render_mode_from_name(const char *s) {
    static const struct { const char *name; int mode; } map[] = {
        { "Solid", RENDER3D_SHADED },
        { "SolidWireframe", RENDER3D_SOLID_WIREFRAME },
        { "Transparent", RENDER3D_TRANSPARENT },
        { "TransparentWireframe", RENDER3D_TRANSPARENT },
        { "BoundingBox", RENDER3D_BBOX },
        { "TransparentBoundingBox", RENDER3D_BBOX },
        { "TransparentBoundingBoxOutline", RENDER3D_BBOX },
        { "Wireframe", RENDER3D_WIREFRAME },
        { "ShadedWireframe", RENDER3D_SHADED_WIREFRAME },
        { "HiddenWireframe", RENDER3D_HIDDEN_WIREFRAME },
        { "Vertices", RENDER3D_VERTICES },
        { "ShadedVertices", RENDER3D_SHADED_VERTICES },
        { "Illustration", RENDER3D_SOLID },
        { "SolidOutline", RENDER3D_SHADED },
        { "ShadedIllustration", RENDER3D_SHADED },
    };
    if (!s) return -1;
    for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++)
        if (strcmp(s, map[i].name) == 0) return map[i].mode;
    return -1;
}

static inline int pdf3d_lighting_from_name(const char *s) {
    static const char *const names[PDF3D_LS_COUNT] = {
        "Artwork", "None", "White", "Day", "Night", "Hard",
        "Primary", "Blue", "Red", "Cube", "CAD", "Headlamp",
    };
    if (!s) return -1;
    for (int i = 0; i < PDF3D_LS_COUNT; i++)
        if (strcmp(s, names[i]) == 0) return i;
    return -1;
}

static inline int pdf3d_finite(double v) { return v == v && v < 1e30 && v > -1e30; }

static inline int pdf3d_c2w_sanitize(const double in[12], float out[12]) {
    for (int i = 0; i < 12; i++)
        if (!pdf3d_finite(in[i])) return 0;
    double z[3] = { in[6], in[7], in[8] };
    double zl = sqrt(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]);
    if (!(zl > 1e-12)) return 0;
    for (int k = 0; k < 3; k++) z[k] /= zl;
    double y[3] = { in[3], in[4], in[5] };
    double yz = y[0] * z[0] + y[1] * z[1] + y[2] * z[2];
    for (int k = 0; k < 3; k++) y[k] -= yz * z[k];
    double yl = sqrt(y[0] * y[0] + y[1] * y[1] + y[2] * y[2]);
    if (!(yl > 1e-9 * (fabs(in[3]) + fabs(in[4]) + fabs(in[5]) + 1e-300))) return 0;
    for (int k = 0; k < 3; k++) y[k] /= yl;
    double x[3] = { y[1] * z[2] - y[2] * z[1], y[2] * z[0] - y[0] * z[2], y[0] * z[1] - y[1] * z[0] };
    for (int k = 0; k < 3; k++) {
        out[k] = (float)x[k];
        out[3 + k] = (float)y[k];
        out[6 + k] = (float)z[k];
        out[9 + k] = (float)in[9 + k];
    }
    return 1;
}

static inline void pdf3d_c2w_view_rows(const float c2w[12], float R[9]) {
    for (int k = 0; k < 3; k++) {
        R[k] = -c2w[k];
        R[3 + k] = c2w[3 + k];
        R[6 + k] = -c2w[6 + k];
    }
}

static inline float pdf3d_orbit_center(const float c2w[12], float co, const float model_center[3], float out[3]) {
    const float *z = &c2w[6], *pos = &c2w[9];
    float d = co;
    if (!(d > 0.0f)) {
        d = (model_center[0] - pos[0]) * z[0] + (model_center[1] - pos[1]) * z[1] + (model_center[2] - pos[2]) * z[2];
    }
    if (!(d > 0.0f) || !pdf3d_finite(d)) {
        memcpy(out, model_center, sizeof(float) * 3);
        return 0.0f;
    }
    for (int k = 0; k < 3; k++) out[k] = pos[k] + d * z[k];
    return d;
}

static inline double pdf3d_projection_px_per_unit(int projection, int binding, double fov, double ortho_scale,
                                                  double dist, double w, double h) {
    double dim = w < h ? w : h;
    if (binding == PDF3D_BIND_MAX) dim = w > h ? w : h;
    else if (binding == PDF3D_BIND_W) dim = w;
    else if (binding == PDF3D_BIND_H) dim = h;
    if (!(dim > 0.0)) return 0.0;
    if (projection == PDF3D_PROJ_PERSPECTIVE) {

        if (!(fov > 1e-4 && fov < 3.1)) return 0.0;
        if (!(dist > 0.0) || !pdf3d_finite(dist)) return 0.0;
        return (dim / 2.0) / (dist * tan(fov / 2.0));
    }
    if (projection == PDF3D_PROJ_ORTHO) {
        if (!(ortho_scale > 0.0) || !pdf3d_finite(ortho_scale)) return 0.0;
        return dim * ortho_scale;
    }
    return 0.0;
}

static inline float pdf3d_fov_cam_dist(float radius, float fov, float frame) {
    if (!(radius > 0.0f) || !(frame > 0.0f) || !(fov > 1e-4f && fov < 3.1f)) return 0.0f;
    float d = radius / (2.0f * frame * tanf(fov * 0.5f));
    if (!(d == d)) return 0.0f;
    if (d < 1.5f * radius) d = 1.5f * radius;
    if (d > 1.0e4f * radius) d = 1.0e4f * radius;
    return d;
}

static inline float pdf3d_u3d_camera_fov(const Annot3DInfo *a) {
    if (a->u3d_view_fov > 0.0f) return a->u3d_view_fov;
    if (a->has_pdf_R || !a->views || a->view_count == 0) return 0.0f;
    if (a->pdf_u3d_view >= 0 && (guint32)a->pdf_u3d_view < a->view_count) return a->views[a->pdf_u3d_view].fov;
    if (a->has_view_rotation) return a->views[0].fov;
    return 0.0f;
}

typedef struct Pdf3DRigLight {
    int type;
    int in_view;
    float color[3];
    float from[3];
} Pdf3DRigLight;

static inline int pdf3d_lighting_rig(int scheme, Pdf3DRigLight out[8]) {
    static const float key[3] = { -0.6f, 0.7f, 0.8f };
    static const float fill[3] = { 0.8f, 0.1f, 0.6f };
    static const float top[3] = { 0.2f, 0.9f, -0.4f };
    static const float head[3] = { 0.0f, 0.0f, 1.0f };
    int n = 0;
#define PDF3D_RIG(t, v, r, g, b, d) do { \
        out[n].type = (t); out[n].in_view = (v); \
        out[n].color[0] = (r); out[n].color[1] = (g); out[n].color[2] = (b); \
        out[n].from[0] = (d)[0]; out[n].from[1] = (d)[1]; out[n].from[2] = (d)[2]; n++; } while (0)
#define PDF3D_RIG3(r0, g0, b0, r1, g1, b1, r2, g2, b2) do { \
        PDF3D_RIG(1, 1, r0, g0, b0, key); PDF3D_RIG(1, 1, r1, g1, b1, fill); PDF3D_RIG(1, 1, r2, g2, b2, top); } while (0)
    static const float zero[3] = { 0.0f, 0.0f, 0.0f };
    switch (scheme) {
        case PDF3D_LS_WHITE:   PDF3D_RIG3(0.55f, 0.55f, 0.55f, 0.45f, 0.45f, 0.45f, 0.35f, 0.35f, 0.35f); break;
        case PDF3D_LS_DAY:     PDF3D_RIG3(0.62f, 0.60f, 0.55f, 0.45f, 0.45f, 0.45f, 0.40f, 0.42f, 0.45f); break;
        case PDF3D_LS_NIGHT:   PDF3D_RIG3(0.55f, 0.50f, 0.15f, 0.15f, 0.50f, 0.50f, 0.15f, 0.20f, 0.65f); break;
        case PDF3D_LS_HARD:
            PDF3D_RIG3(0.50f, 0.50f, 0.50f, 0.40f, 0.40f, 0.40f, 0.30f, 0.30f, 0.30f);
            PDF3D_RIG(0, 0, 0.45f, 0.45f, 0.45f, zero);
            break;
        case PDF3D_LS_PRIMARY: PDF3D_RIG3(0.75f, 0.0f, 0.0f, 0.0f, 0.75f, 0.0f, 0.0f, 0.0f, 0.75f); break;
        case PDF3D_LS_BLUE:    PDF3D_RIG3(0.15f, 0.25f, 0.60f, 0.12f, 0.20f, 0.50f, 0.10f, 0.15f, 0.35f); break;
        case PDF3D_LS_RED:     PDF3D_RIG3(0.60f, 0.18f, 0.12f, 0.50f, 0.14f, 0.10f, 0.35f, 0.10f, 0.08f); break;
        case PDF3D_LS_CUBE: {

            static const float axes[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
            for (int i = 0; i < 6; i++) PDF3D_RIG(1, 0, 0.38f, 0.38f, 0.38f, axes[i]);
            break;
        }
        case PDF3D_LS_CAD:
            PDF3D_RIG3(0.40f, 0.40f, 0.40f, 0.32f, 0.32f, 0.32f, 0.25f, 0.25f, 0.25f);
            PDF3D_RIG(1, 1, 0.40f, 0.40f, 0.40f, head);
            break;
        case PDF3D_LS_HEADLAMP:
            PDF3D_RIG(1, 1, 0.85f, 0.85f, 0.85f, head);
            PDF3D_RIG(0, 0, 0.25f, 0.25f, 0.25f, zero);
            break;
        default: break;
    }
#undef PDF3D_RIG3
#undef PDF3D_RIG
    return n;
}

#endif
