#pragma once
#include <stddef.h>

#define LINKS_PROBE_WINDOW 1024

#define SOURCE_MAX_TOTAL_TEXT ((size_t)64 * 1024 * 1024)

static inline int links_probe_window_end(int probe_pos, int probe_count) {
    return probe_pos + LINKS_PROBE_WINDOW < probe_count ? probe_pos + LINKS_PROBE_WINDOW : probe_count;
}

static inline int source_total_text_exceeded(size_t len) {
    return len > SOURCE_MAX_TOTAL_TEXT;
}
