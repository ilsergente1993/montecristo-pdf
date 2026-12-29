#ifndef PDFVIEWER_ORGANIZE_DND_MATH_H
#define PDFVIEWER_ORGANIZE_DND_MATH_H

#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ORG_DND_SCROLL_ZONE 56.0

#define ORG_DND_SCROLL_MAX 1600.0

static inline int org_dnd_past_threshold(double dx, double dy, double thr) {
    if (thr < 0) thr = 0;
    return dx * dx + dy * dy > thr * thr;
}

static inline int org_dnd_move_changes_order(const unsigned char *sel, int n, int gap) {
    if (!sel || n <= 0 || gap < 0 || gap > n) return 0;
    int c = 0, before = 0;
    for (int i = 0; i < n; i++) {
        if (!sel[i]) continue;
        c++;
        if (i < gap) before++;
    }
    if (c == 0) return 0;
    int at = gap - before;
    for (int i = 0; i < n; i++) {
        int in_block = i >= at && i < at + c;
        if ((sel[i] != 0) != in_block) return 1;
    }
    return 0;
}

static inline double org_dnd_autoscroll_speed(double y, double lo, double hi, double zone, double vmax) {
    if (hi <= lo || zone <= 0 || vmax <= 0) return 0;
    double half = (hi - lo) / 2.0;
    if (zone > half) zone = half;
    double d_top = y - lo, d_bot = hi - y;
    if (d_top < zone) {
        double f = d_top <= 0 ? 1.0 : (zone - d_top) / zone;
        return -vmax * f * f;
    }
    if (d_bot < zone) {
        double f = d_bot <= 0 ? 1.0 : (zone - d_bot) / zone;
        return vmax * f * f;
    }
    return 0;
}

#ifdef __cplusplus
}
#endif

#endif
