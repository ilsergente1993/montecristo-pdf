#ifndef PDFVIEWER_PAGE_PLAN_H
#define PDFVIEWER_PAGE_PLAN_H

#include <stdlib.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#include "../core/page_plan_types.h"

static inline int page_plan_entry_has_box(const PagePlanEntry *e) {
    return e->box[0] != 0 || e->box[1] != 0 || e->box[2] != 0 || e->box[3] != 0;
}

static inline int page_plan_box_rect(const float box[4], float *x0, float *y0, float *x1, float *y1) {
    *y0 -= box[PAGE_SIDE_TOP];
    *x1 += box[PAGE_SIDE_RIGHT];
    *y1 += box[PAGE_SIDE_BOTTOM];
    *x0 -= box[PAGE_SIDE_LEFT];
    return *x1 - *x0 >= 1 && *y1 - *y0 >= 1;
}

static inline int page_side_before_rotation(int shown, int quarters) {
    return (((shown - quarters) % 4) + 4) % 4;
}

typedef struct {
    PagePlanEntry *e;
    int n;
    int cap;
    unsigned next_uid;
} PagePlan;

static inline int page_plan_reserve(PagePlan *p, int cap) {
    if (cap <= p->cap) return 1;
    int nc = p->cap ? p->cap : 16;
    while (nc < cap) nc *= 2;
    PagePlanEntry *ne = (PagePlanEntry *)realloc(p->e, (size_t)nc * sizeof(PagePlanEntry));
    if (!ne) return 0;
    p->e = ne;
    p->cap = nc;
    return 1;
}

static inline void page_plan_free(PagePlan *p) {
    free(p->e);
    p->e = NULL;
    p->n = p->cap = 0;
    p->next_uid = 0;
}

static inline int page_plan_init_identity(PagePlan *p, int doc_id, int n) {
    p->n = 0;
    if (!page_plan_reserve(p, n > 0 ? n : 1)) return 0;
    for (int i = 0; i < n; i++) {
        p->e[i].src_doc_id = doc_id;
        p->e[i].src_page = i;
        p->e[i].rot = 0;
        p->e[i].uid = (unsigned)i + 1;
        memset(p->e[i].box, 0, sizeof p->e[i].box);
        p->e[i].crop_remove = 0;
    }
    p->n = n;
    p->next_uid = (unsigned)(n > 0 ? n : 0) + 1;
    return 1;
}

static inline int page_plan_is_identity(const PagePlan *p, int doc_id, int n) {
    if (p->n != n) return 0;
    for (int i = 0; i < n; i++)
        if (p->e[i].src_doc_id != doc_id || p->e[i].src_page != i || p->e[i].rot != 0
            || page_plan_entry_has_box(&p->e[i]))
            return 0;
    return 1;
}

static inline int page_plan_copy(PagePlan *dst, const PagePlan *src) {
    dst->n = 0;
    if (!page_plan_reserve(dst, src->n > 0 ? src->n : 1)) return 0;
    if (src->n) memcpy(dst->e, src->e, (size_t)src->n * sizeof(PagePlanEntry));
    dst->n = src->n;
    dst->next_uid = src->next_uid;
    return 1;
}

static inline int page_sel_count(const unsigned char *sel, int n) {
    int c = 0;
    for (int i = 0; i < n; i++) c += sel[i] ? 1 : 0;
    return c;
}

static inline int page_plan_delete(PagePlan *p, unsigned char *sel) {
    int out = 0, removed = 0;
    for (int i = 0; i < p->n; i++) {
        if (sel[i]) { removed++; continue; }
        p->e[out++] = p->e[i];
    }
    p->n = out;
    memset(sel, 0, (size_t)(out + removed));
    return removed;
}

static inline void page_plan_set_box(PagePlan *p, const unsigned char *sel, const float shown[4], int crop_remove) {
    for (int i = 0; i < p->n; i++) {
        if (!sel[i]) continue;
        p->e[i].crop_remove = crop_remove;
        for (int side = 0; side < 4; side++)
            p->e[i].box[page_side_before_rotation(side, p->e[i].rot)] = shown[side];
    }
}

static inline void page_plan_rotate(PagePlan *p, const unsigned char *sel, int quarters) {
    for (int i = 0; i < p->n; i++)
        if (sel[i]) p->e[i].rot = (((p->e[i].rot + quarters) % 4) + 4) % 4;
}

static inline int page_plan_insert(PagePlan *p, unsigned char *sel, int gap,
                                   const PagePlanEntry *src, int count) {
    if (count <= 0) return 1;
    if (gap < 0) gap = 0;
    if (gap > p->n) gap = p->n;
    if (!page_plan_reserve(p, p->n + count)) return 0;
    memmove(p->e + gap + count, p->e + gap, (size_t)(p->n - gap) * sizeof(PagePlanEntry));
    memcpy(p->e + gap, src, (size_t)count * sizeof(PagePlanEntry));
    if (p->next_uid == 0) p->next_uid = 1;
    for (int k = 0; k < count; k++) p->e[gap + k].uid = p->next_uid++;
    p->n += count;
    for (int i = 0; i < p->n; i++) sel[i] = (i >= gap && i < gap + count) ? 1 : 0;
    return 1;
}

static inline int page_plan_duplicate(PagePlan *p, unsigned char *sel) {
    int c = page_sel_count(sel, p->n);
    if (c == 0) return 1;
    PagePlanEntry *copies = (PagePlanEntry *)malloc((size_t)c * sizeof(PagePlanEntry));
    if (!copies) return 0;
    int k = 0, last = -1;
    for (int i = 0; i < p->n; i++)
        if (sel[i]) { copies[k++] = p->e[i]; last = i; }
    int ok = page_plan_insert(p, sel, last + 1, copies, c);
    free(copies);
    return ok;
}

static inline int page_plan_reverse(PagePlan *p, const unsigned char *sel) {
    int i = 0, j = p->n - 1, moved = 0;
    for (;;) {
        while (i < j && !sel[i]) i++;
        while (i < j && !sel[j]) j--;
        if (i >= j) break;
        PagePlanEntry t = p->e[i];
        p->e[i] = p->e[j];
        p->e[j] = t;
        moved += 2;
        i++;
        j--;
    }
    return moved;
}

static inline int page_plan_move(PagePlan *p, unsigned char *sel, int gap) {
    int c = page_sel_count(sel, p->n);
    if (c == 0) return -1;
    if (gap < 0) gap = 0;
    if (gap > p->n) gap = p->n;
    PagePlanEntry *tmp = (PagePlanEntry *)malloc((size_t)p->n * sizeof(PagePlanEntry));
    if (!tmp) return -1;

    int before = 0;
    for (int i = 0; i < gap; i++) before += sel[i] ? 1 : 0;
    int at = gap - before;
    int k = 0;
    for (int i = 0; i < p->n; i++) {
        if (sel[i]) continue;
        if (k == at) break;
        tmp[k++] = p->e[i];
    }

    int out = at;
    for (int i = 0; i < p->n; i++)
        if (sel[i]) tmp[out++] = p->e[i];
    int seen = 0;
    for (int i = 0; i < p->n; i++) {
        if (sel[i]) continue;
        if (seen++ < at) continue;
        tmp[out++] = p->e[i];
    }
    memcpy(p->e, tmp, (size_t)p->n * sizeof(PagePlanEntry));
    free(tmp);
    for (int i = 0; i < p->n; i++) sel[i] = (i >= at && i < at + c) ? 1 : 0;
    return at;
}

#ifdef __cplusplus
}
#endif

#endif
