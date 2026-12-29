#ifndef TEXTURE_ATLAS_PACK_H
#define TEXTURE_ATLAS_PACK_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#define ATLAS_MAX_SIDE 4096u

typedef struct {
    uint32_t w, h;
    uint32_t x, y;
} AtlasRect;

static inline uint32_t atlas_scaled(uint32_t v, uint32_t div) {
    return (uint32_t)(((uint64_t)v + div - 1) / div);
}

static inline int atlas_pack_shelf(AtlasRect *r, size_t n, uint32_t max_side, uint32_t *total_w, uint32_t *total_h) {
    uint64_t cur_x = 0, cur_y = 0, row_h = 0, tw = 0, th = 0;
    for (size_t i = 0; i < n; i++) {
        if (r[i].w > max_side || r[i].h > max_side) return 0;
        if (cur_x + r[i].w > max_side && cur_x > 0) {
            cur_y += row_h;
            cur_x = 0;
            row_h = 0;
        }
        r[i].x = (uint32_t)cur_x;
        r[i].y = (uint32_t)cur_y;
        cur_x += r[i].w;
        if (r[i].h > row_h) row_h = r[i].h;
        if (cur_x > tw) tw = cur_x;
        if (cur_y + row_h > th) th = cur_y + row_h;
        if (th > max_side) return 0;
    }
    *total_w = (uint32_t)tw;
    *total_h = (uint32_t)th;
    return 1;
}

static inline uint32_t atlas_choose_divisor_bordered(const uint32_t *ws, const uint32_t *hs, size_t n, uint32_t border,
                                                     uint32_t max_side, AtlasRect *r, uint32_t *total_w,
                                                     uint32_t *total_h) {
    for (uint32_t div = 1; div <= max_side; div *= 2) {
        for (size_t i = 0; i < n; i++) {
            r[i].w = atlas_scaled(ws[i], div) + 2 * border;
            r[i].h = atlas_scaled(hs[i], div) + 2 * border;
        }
        if (atlas_pack_shelf(r, n, max_side, total_w, total_h)) return div;
        if (div > max_side / 2) break;
    }
    return 0;
}

static inline uint32_t atlas_choose_divisor(const uint32_t *ws, const uint32_t *hs, size_t n, uint32_t max_side,
                                            AtlasRect *r, uint32_t *total_w, uint32_t *total_h) {
    return atlas_choose_divisor_bordered(ws, hs, n, 0, max_side, r, total_w, total_h);
}

static inline void atlas_downscale_rgba(const uint8_t *src, uint32_t w, uint32_t h, uint32_t div,
                                        uint8_t *dst, size_t dst_stride) {
    uint32_t dw = atlas_scaled(w, div), dh = atlas_scaled(h, div);
    for (uint32_t oy = 0; oy < dh; oy++) {
        uint32_t y0 = oy * div, y1 = y0 + div < h ? y0 + div : h;
        for (uint32_t ox = 0; ox < dw; ox++) {
            uint32_t x0 = ox * div, x1 = x0 + div < w ? x0 + div : w;
            uint64_t sum[4] = {0, 0, 0, 0};
            for (uint32_t y = y0; y < y1; y++)
                for (uint32_t x = x0; x < x1; x++)
                    for (int c = 0; c < 4; c++) sum[c] += src[((size_t)y * w + x) * 4 + c];
            uint64_t count = (uint64_t)(y1 - y0) * (x1 - x0);
            for (int c = 0; c < 4; c++)
                dst[(size_t)oy * dst_stride + (size_t)ox * 4 + c] = (uint8_t)((sum[c] + count / 2) / count);
        }
    }
}

#define ATLAS_BORDER 1u

static inline void atlas_blit_bordered(const uint8_t *src, uint32_t w, uint32_t h, int repeat_u, int repeat_v,
                                       uint8_t *dst, size_t dst_stride) {
    if (w == 0 || h == 0) return;
    for (uint32_t oy = 0; oy < h + 2; oy++) {
        uint32_t sy;
        if (oy == 0) sy = repeat_v ? h - 1 : 0;
        else if (oy == h + 1) sy = repeat_v ? 0 : h - 1;
        else sy = oy - 1;
        uint8_t *row = dst + (size_t)oy * dst_stride;
        const uint8_t *srow = src + (size_t)sy * w * 4;
        for (int c = 0; c < 4; c++) {
            row[c] = srow[(size_t)(repeat_u ? w - 1 : 0) * 4 + c];
            row[(size_t)(w + 1) * 4 + c] = srow[(size_t)(repeat_u ? 0 : w - 1) * 4 + c];
        }
        for (uint32_t x = 0; x < w * 4; x++) row[4 + x] = srow[x];
    }
}

static inline void atlas_inner_rect(const AtlasRect *r, uint32_t border, uint32_t total_w, uint32_t total_h,
                                    float out[4]) {
    out[0] = (float)(r->x + border) / (float)total_w;
    out[1] = (float)(r->y + border) / (float)total_h;
    out[2] = (float)(r->w - 2 * border) / (float)total_w;
    out[3] = (float)(r->h - 2 * border) / (float)total_h;
}

static inline float tex_wrap_coord(float t, int repeat) {
    if (!(t == t) || t > 1e30f || t < -1e30f) return 0.0f;
    if (repeat) return t - floorf(t);
    return t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
}

static inline void tex_unit_atlas_uv(const float rect[4], int repeat_u, int repeat_v, float u, float v, float out[2]) {
    out[0] = rect[0] + tex_wrap_coord(u, repeat_u) * rect[2];
    out[1] = rect[1] + tex_wrap_coord(v, repeat_v) * rect[3];
}

#define TEX_BLEND_MULTIPLY 0
#define TEX_BLEND_ADD 1
#define TEX_BLEND_REPLACE 2
#define TEX_BLEND_BLEND 3

static inline void tex_blend_rgb(const float base[3], const float tex[4], int mode, float factor, float out[3]) {
    float f = factor < 0.0f ? tex[3] : factor;
    for (int c = 0; c < 3; c++) {
        float r;
        switch (mode) {
        case TEX_BLEND_ADD: r = base[c] + tex[c]; if (r > 1.0f) r = 1.0f; break;
        case TEX_BLEND_REPLACE: r = tex[c]; break;
        case TEX_BLEND_BLEND: r = tex[c] * f + base[c] * (1.0f - f); break;
        default: r = base[c] * tex[c]; break;
        }
        out[c] = r;
    }
}

#endif
