#include "tab_watermark.h"

#include <cmath>

void watermark_tile_foreach(const WatermarkConfig *wm, double text_w, double page_w, double page_h,
                            WatermarkTileFn cb, void *user) {
    static const double GAP_X[] = { 4.0, 2.0, 1.0 };
    static const double GAP_Y[] = { 3.5, 2.2, 1.4 };
    int d = wm->tile_density < 0 ? 0 : wm->tile_density > 2 ? 2 : wm->tile_density;
    double step_x = text_w + wm->font_size_pt * GAP_X[d];
    double step_y = wm->font_size_pt * GAP_Y[d];
    if (step_x < 1.0 || step_y < 1.0) return;
    double r = 0.5 * hypot(page_w, page_h);
    double a = wm->rotation_deg * G_PI / 180.0, ca = cos(a), sa = sin(a);
    int rows = (int)ceil(r / step_y), cols = (int)ceil(r / step_x) + 1;
    long emitted = 0;
    for (int j = -rows; j <= rows; j++) {
        double off = (j & 1) ? step_x / 2.0 : 0.0;
        for (int i = -cols; i <= cols; i++) {
            double x = i * step_x + off, y = j * step_y;

            double px = x * ca - y * sa, py = x * sa + y * ca;
            if (fabs(px) > page_w / 2.0 + text_w / 2.0 || fabs(py) > page_h / 2.0 + wm->font_size_pt) continue;
            if (++emitted > 20000) return;
            cb(x, y, user);
        }
    }
}
