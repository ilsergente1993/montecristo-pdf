#ifndef PDFVIEWER_MODEL_TREE_H
#define PDFVIEWER_MODEL_TREE_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static inline int model_tree_effective_parents(const int32_t *parent, size_t n, int32_t *eff) {

    uint8_t *state = (uint8_t *)calloc(n ? n : 1, 1);
    if (!state) return 0;
    for (size_t i = 0; i < n; ++i) {
        int32_t p = parent[i];
        eff[i] = (p >= 0 && (size_t)p < n && (size_t)p != i) ? p : -1;
    }
    for (size_t i = 0; i < n; ++i) {
        if (state[i]) continue;
        size_t cur = i;
        for (;;) {
            state[cur] = 1;
            int32_t p = eff[cur];
            if (p < 0 || state[p] == 2) break;
            if (state[p] == 1) { eff[cur] = -1; break; }
            cur = (size_t)p;
        }
        for (cur = i; state[cur] == 1;) {
            state[cur] = 2;
            if (eff[cur] < 0) break;
            cur = (size_t)eff[cur];
        }
    }
    free(state);
    return 1;
}

static inline int model_tree_preorder(const int32_t *eff, size_t n,
                                      uint32_t *order, uint32_t *pos, uint32_t *size) {
    int32_t *first_child = (int32_t *)malloc(sizeof(int32_t) * (n ? n : 1));
    int32_t *next_sibling = (int32_t *)malloc(sizeof(int32_t) * (n ? n : 1));
    uint32_t *stack = (uint32_t *)malloc(sizeof(uint32_t) * (n ? n : 1));
    if (!first_child || !next_sibling || !stack) {
        free(first_child); free(next_sibling); free(stack);
        return 0;
    }
    for (size_t i = 0; i < n; ++i) first_child[i] = -1;

    for (size_t j = n; j-- > 0;) {
        next_sibling[j] = -1;
        if (eff[j] >= 0) {
            next_sibling[j] = first_child[eff[j]];
            first_child[eff[j]] = (int32_t)j;
        }
    }
    size_t k = 0;
    for (size_t r = 0; r < n; ++r) {
        if (eff[r] >= 0) continue;
        size_t sp = 0;
        stack[sp++] = (uint32_t)r;
        while (sp > 0) {
            uint32_t v = stack[--sp];
            pos[v] = (uint32_t)k;
            order[k++] = v;

            size_t mark = sp;
            for (int32_t c = first_child[v]; c >= 0; c = next_sibling[c]) stack[sp++] = (uint32_t)c;
            for (size_t a = mark, b = sp; a + 1 < b; ++a, --b) {
                uint32_t t = stack[a]; stack[a] = stack[b - 1]; stack[b - 1] = t;
            }
        }
    }
    for (size_t i = 0; i < n; ++i) size[i] = 1;
    for (size_t j = k; j-- > 0;) {
        uint32_t v = order[j];
        if (eff[v] >= 0) size[eff[v]] += size[v];
    }
    free(first_child); free(next_sibling); free(stack);
    return 1;
}

static inline void model_tree_subtree_shown(const int32_t *eff, const uint32_t *order,
                                            const uint8_t *visible, size_t stride,
                                            size_t n, uint32_t *shown) {
    for (size_t i = 0; i < n; ++i) shown[i] = visible[i * stride] ? 1u : 0u;
    for (size_t j = n; j-- > 0;) {
        uint32_t v = order[j];
        if (eff[v] >= 0) shown[eff[v]] += shown[v];
    }
}

typedef enum ModelTreeCheck {
    MODEL_TREE_CHECK_NONE = 0,
    MODEL_TREE_CHECK_ALL = 1,
    MODEL_TREE_CHECK_MIXED = 2,
} ModelTreeCheck;

static inline ModelTreeCheck model_tree_check_state(uint32_t shown, uint32_t size) {
    if (shown == 0) return MODEL_TREE_CHECK_NONE;
    return shown >= size ? MODEL_TREE_CHECK_ALL : MODEL_TREE_CHECK_MIXED;
}

static inline void model_tree_set_subtree_visible(const uint32_t *order, const uint32_t *pos,
                                                  const uint32_t *size, uint32_t root,
                                                  uint8_t *visible, size_t stride, uint8_t value) {
    for (uint32_t k = pos[root], end = pos[root] + size[root]; k < end; ++k)
        visible[(size_t)order[k] * stride] = value;
}

static inline long model_tree_frame_number(const char *name) {
    if (strncmp(name, "Frame_", 6) != 0 || !name[6]) return -1;
    long v = 0;
    for (const char *p = name + 6; *p; ++p) {
        if (*p < '0' || *p > '9' || v > 100000000L) return -1;
        v = v * 10 + (*p - '0');
    }
    return v;
}

static inline size_t model_tree_hide_frame_sequence(const char *names, uint8_t *visible,
                                                    size_t stride, size_t n) {
    long first = -1, other = -1;
    for (size_t i = 0; i < n; ++i) {
        long f = model_tree_frame_number(names + i * stride);
        if (f < 0) continue;
        if (first < 0 || f < first) {
            if (first >= 0) other = first;
            first = f;
        } else if (f != first) {
            other = f;
        }
    }
    if (first < 0 || other < 0) return 0;
    size_t hidden = 0;
    for (size_t i = 0; i < n; ++i) {
        long f = model_tree_frame_number(names + i * stride);
        if (f < 0 || f == first) continue;
        visible[i * stride] = 0;
        ++hidden;
    }
    return hidden;
}

static inline size_t model_tree_frame_count(const char *names, size_t stride, size_t n) {
    size_t count = 0;
    long prev = -1;
    for (;;) {
        long next = -1;
        for (size_t i = 0; i < n; ++i) {
            long f = model_tree_frame_number(names + i * stride);
            if (f > prev && (next < 0 || f < next)) next = f;
        }
        if (next < 0) return count;
        prev = next;
        ++count;
    }
}

static inline size_t model_tree_show_frame(const char *names, uint8_t *visible, size_t stride,
                                           size_t n, size_t k) {
    size_t count = model_tree_frame_count(names, stride, n);
    if (count < 2) return 0;
    if (k >= count) k = count - 1;
    long target = -1;
    for (size_t step = 0; step <= k; ++step) {
        long next = -1;
        for (size_t i = 0; i < n; ++i) {
            long f = model_tree_frame_number(names + i * stride);
            if (f > target && (next < 0 || f < next)) next = f;
        }
        target = next;
    }
    for (size_t i = 0; i < n; ++i) {
        long f = model_tree_frame_number(names + i * stride);
        if (f < 0) continue;
        visible[i * stride] = (f == target) ? 1 : 0;
    }
    return count;
}

#endif
