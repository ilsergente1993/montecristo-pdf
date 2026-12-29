#ifndef PDFVIEWER_IMAGE_LIMITS_H
#define PDFVIEWER_IMAGE_LIMITS_H

#include <stdint.h>

#define IMAGE_LIMIT_MAX_SIDE   32768
#define IMAGE_LIMIT_MAX_PIXELS (200LL * 1000000)
#define IMAGE_LIMIT_MAX_FILE   (512LL * 1024 * 1024)

static inline int image_limits_ok(int64_t w, int64_t h, int64_t file_bytes) {
    if (w <= 0 || h <= 0) return 0;
    if (w > IMAGE_LIMIT_MAX_SIDE || h > IMAGE_LIMIT_MAX_SIDE) return 0;
    if (w * h > IMAGE_LIMIT_MAX_PIXELS) return 0;
    if (file_bytes > IMAGE_LIMIT_MAX_FILE) return 0;
    return 1;
}

static inline int64_t image_limits_rgba_bytes(int64_t w, int64_t h) {
    if (w <= 0 || h <= 0) return 0;
    if (w > INT64_MAX / 4 / h) return INT64_MAX;
    return w * h * 4;
}

#endif
