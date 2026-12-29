#ifndef WORKER_3D_LIMITS_H
#define WORKER_3D_LIMITS_H

#include <stddef.h>
#include <stdint.h>

#define PDF3D_MIB (1024ull * 1024ull)

#define PDF3D_MAX_STREAM_BYTES (256ull * PDF3D_MIB)

#define PDF3D_MAX_DOC_STREAM_BYTES (1024ull * PDF3D_MIB)

#define PDF3D_HELPER_MEMORY_LIMIT_64 (2048ull * PDF3D_MIB)
#define PDF3D_HELPER_MEMORY_LIMIT_32 (1536ull * PDF3D_MIB)

#define PDF3D_RESPONSE_MARGIN_BYTES (1ull * PDF3D_MIB)

#define PDF3D_STREAM_TIMEOUT_STRIKES 2u
#define PDF3D_DOC_TIMEOUT_STRIKES 3u

static inline uint64_t pdf3d_helper_memory_limit(void) {
    return sizeof(void *) >= 8 ? PDF3D_HELPER_MEMORY_LIMIT_64 : PDF3D_HELPER_MEMORY_LIMIT_32;
}

static inline size_t pdf3d_next_capacity(size_t cur, size_t cap) {
    size_t limit = cap + 1;
    if (cur >= limit) return cur;
    size_t next = cur ? (cur > limit / 2 ? limit : cur * 2) : (size_t)64 * 1024;
    return next > limit ? limit : next;
}

static inline int pdf3d_budget_take(uint64_t *used, uint64_t len, uint64_t budget) {
    if (*used > budget || len > budget - *used) return 0;
    *used += len;
    return 1;
}

static inline uint64_t pdf3d_annot_stream_cost(uint64_t len, int already_shared) {
    return already_shared ? 0 : len;
}

static inline uint64_t pdf3d_fingerprint(const void *data, size_t size) {
    const unsigned char *p = (const unsigned char *)data;
    uint64_t h = 1469598103934665603ull;
    for (size_t i = 0; i < size; i++) {
        h ^= p[i];
        h *= 1099511628211ull;
    }
    return h;
}

#define PDF3D_STRIKE_SLOTS 32
typedef struct {
    uint64_t fp;
    uint64_t size;
    uint32_t strikes;
} Pdf3dStrike;
typedef struct {
    Pdf3dStrike e[PDF3D_STRIKE_SLOTS];
    unsigned next;
} Pdf3dStrikeTable;

static inline Pdf3dStrike *pdf3d_strikes_find(Pdf3dStrikeTable *t, uint64_t fp, uint64_t size) {
    for (int i = 0; i < PDF3D_STRIKE_SLOTS; i++)
        if (t->e[i].strikes && t->e[i].fp == fp && t->e[i].size == size) return &t->e[i];
    return NULL;
}

static inline uint32_t pdf3d_strikes_get(Pdf3dStrikeTable *t, uint64_t fp, uint64_t size) {
    Pdf3dStrike *s = pdf3d_strikes_find(t, fp, size);
    return s ? s->strikes : 0;
}

static inline void pdf3d_strikes_add(Pdf3dStrikeTable *t, uint64_t fp, uint64_t size) {
    Pdf3dStrike *s = pdf3d_strikes_find(t, fp, size);
    if (!s) {
        s = &t->e[t->next % PDF3D_STRIKE_SLOTS];
        t->next = (t->next + 1) % PDF3D_STRIKE_SLOTS;
        s->fp = fp;
        s->size = size;
        s->strikes = 0;
    }
    if (s->strikes < UINT32_MAX) s->strikes++;
}

static inline void pdf3d_strikes_clear(Pdf3dStrikeTable *t, uint64_t fp, uint64_t size) {
    Pdf3dStrike *s = pdf3d_strikes_find(t, fp, size);
    if (s) s->strikes = 0;
}

enum {
    PDF3D_RUN = 0,
    PDF3D_SKIP_STREAM,
    PDF3D_SKIP_DOC,
};

static inline int pdf3d_timeout_policy(uint32_t stream_strikes, uint32_t doc_consecutive_timeouts) {
    if (stream_strikes >= PDF3D_STREAM_TIMEOUT_STRIKES) return PDF3D_SKIP_STREAM;
    if (doc_consecutive_timeouts >= PDF3D_DOC_TIMEOUT_STRIKES) return PDF3D_SKIP_DOC;
    return PDF3D_RUN;
}

#define PDF3D_URGENCY_OTHER_DOC ((int64_t)1 << 40)
static inline int64_t pdf3d_job_urgency(int doc_id, int page_no, int focus_doc, int focus_page) {
    int64_t dist = page_no > focus_page ? (int64_t)page_no - focus_page : (int64_t)focus_page - page_no;
    return (doc_id == focus_doc ? 0 : PDF3D_URGENCY_OTHER_DOC) + dist;
}

#define PDF3D_MAX_READER_THREADS 4
static inline int pdf3d_reader_threads(unsigned processors) {
    unsigned n = processors / 2;
    return n < 1 ? 1 : (n > PDF3D_MAX_READER_THREADS ? PDF3D_MAX_READER_THREADS : (int)n);
}

#endif
