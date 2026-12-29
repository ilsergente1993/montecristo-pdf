#ifndef PDFVIEWER_ORGANIZE_ANIM_H
#define PDFVIEWER_ORGANIZE_ANIM_H

#include <math.h>
#include <stdlib.h>

#include "page_plan.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ORG_ANIM_DURATION_US 200000

static inline double org_anim_progress(long long elapsed_us, long long duration_us) {
    if (duration_us <= 0 || elapsed_us >= duration_us) return 1.0;
    if (elapsed_us <= 0) return 0.0;
    return (double)elapsed_us / (double)duration_us;
}

static inline double org_anim_ease_out_cubic(double t) {
    if (t <= 0) return 0.0;
    if (t >= 1) return 1.0;
    double u = 1.0 - t;
    return 1.0 - u * u * u;
}

static inline double org_anim_lerp(double a, double b, double t) {
    return a + (b - a) * t;
}

#define ORG_DROP_FOLLOW_TAU_S 0.045
#define ORG_DROP_FADE_US 140000

static inline double org_anim_follow(double cur, double target, double dt_s, double tau_s) {
    double d = target - cur;
    if (d > -0.25 && d < 0.25) return target;
    if (dt_s <= 0) return cur;
    if (tau_s <= 0) return target;
    return cur + d * (1.0 - exp(-dt_s / tau_s));
}

static inline double org_anim_smoothstep(double t) {
    if (t <= 0) return 0.0;
    if (t >= 1) return 1.0;
    return t * t * (3.0 - 2.0 * t);
}

static inline int org_anim_uid_map(const PagePlanEntry *old_e, int old_n, const PagePlanEntry *new_e, int new_n,
                                   int *old_to_new, int *new_to_old) {
    if (old_to_new) for (int j = 0; j < old_n; j++) old_to_new[j] = -1;
    if (new_to_old) for (int i = 0; i < new_n; i++) new_to_old[i] = -1;
    unsigned max = 0;
    for (int j = 0; j < old_n; j++) if (old_e[j].uid > max) max = old_e[j].uid;
    if (max == 0 || new_n <= 0) return 1;

    int *where = (int *)malloc(((size_t)max + 1) * sizeof(int));
    if (!where) return 0;
    for (unsigned u = 0; u <= max; u++) where[u] = -1;
    for (int j = 0; j < old_n; j++) if (old_e[j].uid) where[old_e[j].uid] = j;
    for (int i = 0; i < new_n; i++) {
        unsigned u = new_e[i].uid;
        if (u == 0 || u > max || where[u] < 0) continue;
        int j = where[u];
        where[u] = -1;
        if (old_to_new) old_to_new[j] = i;
        if (new_to_old) new_to_old[i] = j;
    }
    free(where);
    return 1;
}

static inline int org_anim_map_is_identity(const int *new_to_old, int new_n, int old_n) {
    if (new_n != old_n) return 0;
    for (int i = 0; i < new_n; i++) if (new_to_old[i] != i) return 0;
    return 1;
}

#ifdef __cplusplus
}
#endif

#endif
