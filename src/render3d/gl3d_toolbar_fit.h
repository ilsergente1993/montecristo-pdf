#ifndef GL3D_TOOLBAR_FIT_H
#define GL3D_TOOLBAR_FIT_H

#define GL3D_TOOLBAR_FIT_MIN_H 150
#define GL3D_TOOLBAR_FIT_HYST 8

static inline int gl3d_toolbar_fit_compact(int compact_now, int rect_w, int rect_h, int natural_w) {
    if (!compact_now)
        return (rect_w < natural_w || rect_h < GL3D_TOOLBAR_FIT_MIN_H) ? 1 : 0;
    return (rect_w >= natural_w + GL3D_TOOLBAR_FIT_HYST &&
            rect_h >= GL3D_TOOLBAR_FIT_MIN_H + GL3D_TOOLBAR_FIT_HYST) ? 0 : 1;
}

#endif
