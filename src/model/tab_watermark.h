#ifndef PDFVIEWER_TAB_WATERMARK_H
#define PDFVIEWER_TAB_WATERMARK_H

#include <math.h>

#include "../core/types.h"

#ifdef __cplusplus
extern "C" {
#endif

WatermarkConfig *deep_copy_watermark(const WatermarkConfig *src);

void free_watermark(WatermarkConfig *w);

gboolean watermark_page_in_range(const char *range, int page_no_1based);

const char *watermark_preview_font_family(const char *short_name);

typedef void (*WatermarkTileFn)(double x, double y, void *user);
void watermark_tile_foreach(const WatermarkConfig *wm, double text_w, double page_w, double page_h,
                            WatermarkTileFn cb, void *user);

#define WATERMARK_REFERENCE_DIAGONAL_PT 1031.09

static inline double watermark_effective_size_pt(const WatermarkConfig *wm, double page_w, double page_h) {
    if (!wm->scale_to_page || page_w <= 0 || page_h <= 0) return wm->font_size_pt;
    return wm->font_size_pt * sqrt(page_w * page_w + page_h * page_h) / WATERMARK_REFERENCE_DIAGONAL_PT;
}

#ifdef __cplusplus
}
#endif

#endif
