#include "tab_watermark.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

#include "../core/tab_full.h"
#include "tab_annotations.h"

WatermarkConfig *deep_copy_watermark(const WatermarkConfig *src) {
    if (!src) return NULL;
    WatermarkConfig *copy = g_new0(WatermarkConfig, 1);
    *copy = *src;
    copy->text = g_strdup(src->text);
    copy->page_range = g_strdup(src->page_range);
    return copy;
}

void free_watermark(WatermarkConfig *w) {
    if (!w) return;
    g_free(w->text);
    g_free(w->page_range);
    g_free(w);
}

gboolean watermark_page_in_range(const char *range, int page_no_1based) {
    if (!range || !*range) return FALSE;
    gboolean found = FALSE;
    char **tokens = g_strsplit(range, ",", -1);
    for (int i = 0; tokens[i] && !found; i++) {
        char *tok = g_strstrip(tokens[i]);
        if (!*tok) continue;
        char *dash = strchr(tok, '-');
        if (dash) {
            *dash = '\0';
            char *end_ptr_a, *end_ptr_b;
            long a = strtol(tok, &end_ptr_a, 10);
            long b = strtol(dash + 1, &end_ptr_b, 10);
            if (end_ptr_a == tok || end_ptr_b == dash + 1) continue;
            if (a > b) { long t = a; a = b; b = t; }
            if (page_no_1based >= a && page_no_1based <= b) found = TRUE;
        } else {
            char *end_ptr;
            long a = strtol(tok, &end_ptr, 10);
            if (end_ptr == tok) continue;
            if (page_no_1based == a) found = TRUE;
        }
    }
    g_strfreev(tokens);
    return found;
}

const char *watermark_preview_font_family(const char *short_name) {
    if (strcmp(short_name, "HeBo") == 0) return "sans-serif bold";
    if (strcmp(short_name, "TiRo") == 0) return "serif";
    if (strcmp(short_name, "Cour") == 0) return "monospace";
    return "sans-serif";
}

void Tab::setWatermark(const WatermarkConfig *cfg) {
    pushUndoCheckpoint();
    free_watermark(watermark);
    watermark = deep_copy_watermark(cfg);
    annots.dirty = TRUE;
    update_tab_dirty_marker(this);
    if (ui.drawing_area) gtk_widget_queue_draw(ui.drawing_area);
}

void Tab::clearWatermark() {
    if (!watermark) return;
    pushUndoCheckpoint();
    free_watermark(watermark);
    watermark = NULL;
    annots.dirty = TRUE;
    update_tab_dirty_marker(this);
    if (ui.drawing_area) gtk_widget_queue_draw(ui.drawing_area);
}

gboolean Tab::watermarkAppliesToPage(int page_no) {
    if (!watermark) return FALSE;
    switch (watermark->page_mode) {
        case WATERMARK_PAGES_ALL: return TRUE;
        case WATERMARK_PAGES_CURRENT: return page_no == currentTopPage();
        case WATERMARK_PAGES_RANGE: return watermark_page_in_range(watermark->page_range, page_no + 1);
    }
    return FALSE;
}
