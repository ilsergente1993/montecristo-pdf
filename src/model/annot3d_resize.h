#ifndef PDFVIEWER_ANNOT3D_RESIZE_H
#define PDFVIEWER_ANNOT3D_RESIZE_H

enum {
    ANNOT3D_CORNER_NW = 0,
    ANNOT3D_CORNER_NE = 1,
    ANNOT3D_CORNER_SW = 2,
    ANNOT3D_CORNER_SE = 3,
};

static inline void annot3d_resize_rect(const double start[4], int corner, double dx, double dy,
                                       const double bounds[4], double min_w, double min_h,
                                       double out[4]) {
    double x0 = start[0], y0 = start[1], x1 = start[2], y1 = start[3];
    const int left = corner == ANNOT3D_CORNER_NW || corner == ANNOT3D_CORNER_SW;
    const int top = corner == ANNOT3D_CORNER_NW || corner == ANNOT3D_CORNER_NE;
    if (left) {
        double nx = x0 + dx;
        double lo = x0 < bounds[0] ? x0 : bounds[0];
        if (nx < lo) nx = lo;
        if (nx > x1 - min_w) nx = x1 - min_w;
        x0 = nx;
    } else {
        double nx = x1 + dx;
        double hi = x1 > bounds[2] ? x1 : bounds[2];
        if (nx > hi) nx = hi;
        if (nx < x0 + min_w) nx = x0 + min_w;
        x1 = nx;
    }
    if (top) {
        double ny = y0 + dy;
        double lo = y0 < bounds[1] ? y0 : bounds[1];
        if (ny < lo) ny = lo;
        if (ny > y1 - min_h) ny = y1 - min_h;
        y0 = ny;
    } else {
        double ny = y1 + dy;
        double hi = y1 > bounds[3] ? y1 : bounds[3];
        if (ny > hi) ny = hi;
        if (ny < y0 + min_h) ny = y0 + min_h;
        y1 = ny;
    }
    out[0] = x0; out[1] = y0; out[2] = x1; out[3] = y1;
}

#endif
