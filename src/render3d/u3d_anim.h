#ifndef U3D_ANIM_H
#define U3D_ANIM_H

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "u3d_bridge.h"

#define U3D_ANIM_NO_NODE 0xFFFFFFFFu

#define U3D_ANIM_MIN_DURATION 0.001

static inline void u3d_m4_identity(float m[16]) {
    memset(m, 0, 16 * sizeof(float));
    m[0] = m[5] = m[10] = m[15] = 1.0f;
}

static inline void u3d_m4_mul(float o[16], const float a[16], const float b[16]) {
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) {
            double s = 0.0;
            for (int k = 0; k < 4; k++) s += (double)a[4 * r + k] * (double)b[4 * k + c];
            o[4 * r + c] = (float)s;
        }
}

static inline int u3d_m4_invert(float o[16], const float m[16]) {
    double a[4][8];
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) {
            double v = m[4 * r + c];
            if (!isfinite(v)) return 0;
            a[r][c] = v;
            a[r][4 + c] = (r == c) ? 1.0 : 0.0;
        }
    for (int col = 0; col < 4; col++) {
        int piv = col;
        for (int r = col + 1; r < 4; r++)
            if (fabs(a[r][col]) > fabs(a[piv][col])) piv = r;
        if (fabs(a[piv][col]) < 1e-12) return 0;
        if (piv != col)
            for (int c = 0; c < 8; c++) { double t = a[col][c]; a[col][c] = a[piv][c]; a[piv][c] = t; }
        double inv = 1.0 / a[col][col];
        for (int c = 0; c < 8; c++) a[col][c] *= inv;
        for (int r = 0; r < 4; r++) {
            if (r == col) continue;
            double f = a[r][col];
            if (f == 0.0) continue;
            for (int c = 0; c < 8; c++) a[r][c] -= f * a[col][c];
        }
    }
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) o[4 * r + c] = (float)a[r][4 + c];
    return 1;
}

typedef struct {
    float location[3];
    float rotation[4];
    float scale[3];
} U3DAnimPose;

static inline void u3d_anim_key_pose(const U3DAnimKey *k, U3DAnimPose *p) {
    memcpy(p->location, k->location, sizeof(p->location));
    memcpy(p->rotation, k->rotation, sizeof(p->rotation));
    memcpy(p->scale, k->scale, sizeof(p->scale));
}

static inline void u3d_anim_eval_keys(const U3DAnimKey *keys, uint32_t n, double t, U3DAnimPose *out) {
    if (n == 0) {
        memset(out, 0, sizeof(*out));
        out->rotation[0] = 1.0f;
        out->scale[0] = out->scale[1] = out->scale[2] = 1.0f;
        return;
    }
    if (n == 1 || !(t > (double)keys[0].time)) { u3d_anim_key_pose(&keys[0], out); return; }
    if (t >= (double)keys[n - 1].time) { u3d_anim_key_pose(&keys[n - 1], out); return; }
    uint32_t lo = 0, hi = n - 1;
    while (hi - lo > 1) {
        uint32_t mid = lo + (hi - lo) / 2;
        if ((double)keys[mid].time <= t) lo = mid; else hi = mid;
    }
    const U3DAnimKey *a = &keys[lo], *b = &keys[hi];
    double dt = (double)b->time - (double)a->time;
    if (!(dt > 0.0)) { u3d_anim_key_pose(a, out); return; }
    float f = (float)((t - (double)a->time) / dt);
    for (int i = 0; i < 3; i++) {
        out->location[i] = a->location[i] + f * (b->location[i] - a->location[i]);
        out->scale[i] = a->scale[i] + f * (b->scale[i] - a->scale[i]);
    }

    const float *q1 = a->rotation;
    float q2[4] = { b->rotation[0], b->rotation[1], b->rotation[2], b->rotation[3] };
    float cosom = q1[0] * q2[0] + q1[1] * q2[1] + q1[2] * q2[2] + q1[3] * q2[3];
    if (cosom < 0.0f) {
        cosom = -cosom;
        for (int i = 0; i < 4; i++) q2[i] = -q2[i];
    }
    float s0 = 1.0f - f, s1 = f;
    if ((1.0f - cosom) > 1e-6f) {
        float omega = acosf(cosom > 1.0f ? 1.0f : cosom);
        float sinom = sinf(omega);
        if (sinom != 0.0f) {
            s0 = sinf((1.0f - f) * omega) / sinom;
            s1 = sinf(f * omega) / sinom;
        }
    }
    for (int i = 0; i < 4; i++) out->rotation[i] = s0 * q1[i] + s1 * q2[i];
}

static inline void u3d_anim_pose_matrix(const U3DAnimPose *p, float m[16]) {
    double w = p->rotation[0], x = p->rotation[1], y = p->rotation[2], z = p->rotation[3];
    double len = sqrt(w * w + x * x + y * y + z * z);
    if (len > 1e-12) { w /= len; x /= len; y /= len; z /= len; } else { w = 1.0; x = y = z = 0.0; }
    double x2 = x + x, y2 = y + y, z2 = z + z;
    double xx = x * x2, xy = x * y2, xz = x * z2, yy = y * y2, yz = y * z2, zz = z * z2;
    double wx = w * x2, wy = w * y2, wz = w * z2;

    double r[9] = { 1.0 - (yy + zz), xy + wz, xz - wy,
                    xy - wz, 1.0 - (xx + zz), yz + wx,
                    xz + wy, yz - wx, 1.0 - (xx + yy) };
    u3d_m4_identity(m);
    for (int row = 0; row < 3; row++)
        for (int col = 0; col < 3; col++) m[4 * row + col] = (float)(r[3 * row + col] * (double)p->scale[row]);
    m[12] = p->location[0];
    m[13] = p->location[1];
    m[14] = p->location[2];
}

static inline double u3d_anim_local_time(const U3DAnimTrack *tr, const U3DAnimKey *keys, double world_s) {
    const U3DAnimKey *k = keys + tr->key_start;
    double first = k[0].time, dur = (double)k[tr->key_count - 1].time - first;
    if (!(dur > U3D_ANIM_MIN_DURATION)) return first;
    double x = (double)tr->time_scale * world_s;
    if (!isfinite(x)) return first;
    if (tr->loop) {
        x = fmod(x, dur);
        if (x < 0.0) x += dur;
    } else if (x < 0.0) {
        x = 0.0;
    } else if (x > dur) {
        x = dur;
    }
    return first + x;
}

static inline double u3d_anim_track_period(const U3DAnimTrack *tr, const U3DAnimKey *keys) {
    if (tr->key_count == 0) return 0.0;
    const U3DAnimKey *k = keys + tr->key_start;
    double dur = (double)k[tr->key_count - 1].time - (double)k[0].time;
    double ts = fabs((double)tr->time_scale);
    if (!(dur > U3D_ANIM_MIN_DURATION) || !(ts > 1e-9)) return 0.0;
    return dur / ts;
}

static inline double u3d_anim_scene_period(const U3DAnimTrack *tracks, uint32_t track_count, const U3DAnimKey *keys) {
    double best = 0.0;
    for (uint32_t i = 0; i < track_count; i++) {
        double p = u3d_anim_track_period(&tracks[i], keys);
        if (p > best) best = p;
    }
    return best > 1e6 ? 1e6 : best;
}

static inline int u3d_anim_node_delta(const U3DAnimTrack *tr, const U3DAnimKey *keys, double world_s, float delta[16]) {
    if (tr->key_count == 0) return 0;
    float winv[16], c[16], t1[16];
    if (!u3d_m4_invert(winv, tr->rest_world)) return 0;
    U3DAnimPose pose;
    u3d_anim_eval_keys(keys + tr->key_start, tr->key_count, u3d_anim_local_time(tr, keys, world_s), &pose);
    u3d_anim_pose_matrix(&pose, c);
    u3d_m4_mul(t1, winv, c);
    u3d_m4_mul(delta, t1, tr->rest_world);
    for (int i = 0; i < 16; i++)
        if (!isfinite(delta[i])) return 0;
    return 1;
}

static inline void u3d_anim_scene_deltas(const U3DNode *nodes, uint32_t node_count, const U3DAnimTrack *tracks,
                                         uint32_t track_count, const U3DAnimKey *keys, double world_s, float *out_delta,
                                         uint8_t *out_moved) {
    for (uint32_t n = 0; n < node_count; n++) {
        u3d_m4_identity(out_delta + 16 * (size_t)n);
        out_moved[n] = 0;
    }

    for (uint32_t i = 0; i < track_count; i++) {
        uint32_t n = tracks[i].node_id;
        if (n >= node_count) continue;
        float d[16];
        if (!u3d_anim_node_delta(&tracks[i], keys, world_s, d)) continue;
        memcpy(out_delta + 16 * (size_t)n, d, sizeof(d));
        out_moved[n] = 2;
    }
    for (uint32_t n = 0; n < node_count; n++) {
        int32_t p = nodes[n].parent_id;
        int has_parent = p >= 0 && (uint32_t)p < n;
        int mine = out_moved[n] == 2;
        int parent_moved = has_parent && out_moved[p];
        if (mine && parent_moved) {
            float t[16];
            u3d_m4_mul(t, out_delta + 16 * (size_t)n, out_delta + 16 * (size_t)p);
            memcpy(out_delta + 16 * (size_t)n, t, sizeof(t));
        } else if (!mine && parent_moved) {
            memcpy(out_delta + 16 * (size_t)n, out_delta + 16 * (size_t)p, 16 * sizeof(float));
        }
        out_moved[n] = (mine || parent_moved) ? 1 : 0;
    }
}

static inline uint32_t u3d_anim_sanitize(U3DAnimTrack *tracks, uint32_t track_count, const U3DAnimKey *keys,
                                         uint32_t key_count, uint32_t node_count) {
    uint32_t fixes = 0;
    for (uint32_t i = 0; i < track_count; i++) {
        U3DAnimTrack *t = &tracks[i];
        int ok = t->key_count > 0 && t->node_id < node_count && t->key_start <= key_count &&
                 t->key_count <= key_count - t->key_start;
        for (uint32_t k = 0; ok && k < t->key_count; k++) {
            const U3DAnimKey *a = &keys[t->key_start + k];
            ok = isfinite(a->time) && (k == 0 || a->time >= keys[t->key_start + k - 1].time);
            for (int j = 0; j < 3 && ok; j++) ok = isfinite(a->location[j]) && isfinite(a->scale[j]);
            for (int j = 0; j < 4 && ok; j++) ok = isfinite(a->rotation[j]);
        }
        if (ok) {
            float inv[16];
            ok = u3d_m4_invert(inv, t->rest_world);
        }
        if (!ok) {
            if (t->key_count) fixes++;
            t->key_count = 0;
            continue;
        }
        if (!isfinite(t->time_scale)) { t->time_scale = 0.0f; fixes++; }
        t->loop = t->loop ? 1 : 0;
        t->playing = t->playing ? 1 : 0;
    }
    return fixes;
}

static inline void u3d_anim_vertex_owners(const U3DNode *nodes, uint32_t node_count, const uint32_t *indices,
                                          uint32_t tri_count, const uint32_t *points, uint32_t point_count,
                                          const uint32_t *lines, uint32_t line_count, uint32_t vertex_count,
                                          uint32_t *owner) {
    for (uint32_t v = 0; v < vertex_count; v++) owner[v] = U3D_ANIM_NO_NODE;
    for (uint32_t n = 0; n < node_count; n++) {
        const U3DNode *nd = &nodes[n];
        if (indices && nd->tri_start <= tri_count && nd->tri_count <= tri_count - nd->tri_start)
            for (uint64_t k = 3ull * nd->tri_start; k < 3ull * ((uint64_t)nd->tri_start + nd->tri_count); k++) {
                uint32_t v = indices[k];
                if (v < vertex_count && owner[v] == U3D_ANIM_NO_NODE) owner[v] = n;
            }
        if (points && nd->point_start <= point_count && nd->point_count <= point_count - nd->point_start)
            for (uint32_t k = nd->point_start; k < nd->point_start + nd->point_count; k++) {
                uint32_t v = points[k];
                if (v < vertex_count && owner[v] == U3D_ANIM_NO_NODE) owner[v] = n;
            }
        if (lines && nd->line_start <= line_count && nd->line_count <= line_count - nd->line_start)
            for (uint64_t k = 2ull * nd->line_start; k < 2ull * ((uint64_t)nd->line_start + nd->line_count); k++) {
                uint32_t v = lines[k];
                if (v < vertex_count && owner[v] == U3D_ANIM_NO_NODE) owner[v] = n;
            }
    }
}

static inline int u3d_anim_normal_matrix(const float d[16], float nm[9]) {
    double a = d[0], b = d[1], c = d[2], e = d[4], f = d[5], g = d[6], h = d[8], i = d[9], j = d[10];
    double c00 = f * j - g * i, c01 = g * h - e * j, c02 = e * i - f * h;
    double det = a * c00 + b * c01 + c * c02;
    if (!isfinite(det) || fabs(det) < 1e-18) return 0;
    double s = 1.0 / det;

    nm[0] = (float)(c00 * s);
    nm[1] = (float)(c01 * s);
    nm[2] = (float)(c02 * s);
    nm[3] = (float)((c * i - b * j) * s);
    nm[4] = (float)((a * j - c * h) * s);
    nm[5] = (float)((b * h - a * i) * s);
    nm[6] = (float)((b * g - c * f) * s);
    nm[7] = (float)((c * e - a * g) * s);
    nm[8] = (float)((a * f - b * e) * s);
    return 1;
}

static inline void u3d_anim_apply(const float *rest_pos, const float *rest_nrm, float *pos, float *nrm,
                                  uint32_t vertex_count, const uint32_t *owner, const float *deltas,
                                  const uint8_t *moved, uint32_t node_count, float *scratch) {
    if (rest_nrm && nrm)
        for (uint32_t n = 0; n < node_count; n++) {
            if (!moved[n]) continue;
            float *m = scratch + 9 * (size_t)n;
            if (!u3d_anim_normal_matrix(deltas + 16 * (size_t)n, m)) {
                memset(m, 0, 9 * sizeof(float));
                m[0] = m[4] = m[8] = 1.0f;
            }
        }
    for (uint32_t v = 0; v < vertex_count; v++) {
        uint32_t n = owner[v];
        if (n >= node_count || !moved[n]) continue;
        const float *d = deltas + 16 * (size_t)n;
        const float *p = rest_pos + 3 * (size_t)v;
        pos[3 * (size_t)v + 0] = p[0] * d[0] + p[1] * d[4] + p[2] * d[8] + d[12];
        pos[3 * (size_t)v + 1] = p[0] * d[1] + p[1] * d[5] + p[2] * d[9] + d[13];
        pos[3 * (size_t)v + 2] = p[0] * d[2] + p[1] * d[6] + p[2] * d[10] + d[14];
        if (rest_nrm && nrm) {
            const float *q = rest_nrm + 3 * (size_t)v;
            if (q[0] == 0.0f && q[1] == 0.0f && q[2] == 0.0f) continue;
            const float *m = scratch + 9 * (size_t)n;
            float x = q[0] * m[0] + q[1] * m[3] + q[2] * m[6];
            float y = q[0] * m[1] + q[1] * m[4] + q[2] * m[7];
            float z = q[0] * m[2] + q[1] * m[5] + q[2] * m[8];
            float len = sqrtf(x * x + y * y + z * z);
            if (len > 1e-20f && isfinite(len)) {
                nrm[3 * (size_t)v + 0] = x / len;
                nrm[3 * (size_t)v + 1] = y / len;
                nrm[3 * (size_t)v + 2] = z / len;
            }
        }
    }
}

#endif
