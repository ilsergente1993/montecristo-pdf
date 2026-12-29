#include "tab_watermark.h"

#include <glib.h>

#include "../core/tab_full.h"

extern "C" {

WatermarkConfig *deep_copy_watermark(const WatermarkConfig *src) {
    (void)src;
    return NULL;
}

void free_watermark(WatermarkConfig *w) {

    (void)w;
}

gboolean watermark_page_in_range(const char *range, int page_no_1based) {
    (void)range; (void)page_no_1based;
    return FALSE;
}

const char *watermark_preview_font_family(const char *short_name) {
    (void)short_name;

    return "Sans";
}

void watermark_tile_foreach(const WatermarkConfig *wm, double text_w, double page_w, double page_h,
                            WatermarkTileFn cb, void *user) {

    (void)wm; (void)text_w; (void)page_w; (void)page_h; (void)cb; (void)user;
}

}

void Tab::setWatermark(const WatermarkConfig *cfg) { (void)cfg; }

void Tab::clearWatermark() {}

gboolean Tab::watermarkAppliesToPage(int page_no) {
    (void)page_no;
    return FALSE;
}
