#ifndef REPAIR_STREAM_H
#define REPAIR_STREAM_H

#include <mupdf/fitz.h>

typedef void (*RepairProgressFn)(int pct, void *data);

typedef struct {
    fz_stream *chain;
    int64_t size;
    int64_t max_pos;
    int counting;
    int last_pct;
    RepairProgressFn on_progress;
    void *data;
    unsigned char buf[8192];
} RepairStreamState;

static inline void repair_stream_report(RepairStreamState *st, int64_t pos) {
    if (!st->counting || st->size <= 0) return;
    if (pos > st->max_pos) st->max_pos = pos;
    int pct = (int)(st->max_pos * 100 / st->size);
    if (pct > 100) pct = 100;
    if (pct > st->last_pct) {
        st->last_pct = pct;
        if (st->on_progress) st->on_progress(pct, st->data);
    }
}

static inline int repair_stream_next(fz_context *ctx, fz_stream *stm, size_t len) {
    RepairStreamState *st = (RepairStreamState *)stm->state;
    if (len > sizeof(st->buf) || len == 0) len = sizeof(st->buf);
    size_t n = fz_read(ctx, st->chain, st->buf, len);
    stm->rp = st->buf;
    stm->wp = st->buf + n;
    stm->pos += (int64_t)n;
    repair_stream_report(st, stm->pos);
    if (n == 0) return EOF;
    return *stm->rp++;
}

static inline void repair_stream_seek(fz_context *ctx, fz_stream *stm, int64_t offset, int whence) {
    RepairStreamState *st = (RepairStreamState *)stm->state;
    fz_seek(ctx, st->chain, offset, whence);
    stm->pos = fz_tell(ctx, st->chain);
    stm->rp = st->buf;
    stm->wp = st->buf;
}

static inline void repair_stream_drop(fz_context *ctx, void *state) {
    RepairStreamState *st = (RepairStreamState *)state;
    fz_drop_stream(ctx, st->chain);
    fz_free(ctx, st);
}

static inline fz_stream *repair_stream_open(fz_context *ctx, const char *path, RepairProgressFn on_progress,
                                            void *data, RepairStreamState **state_out) {
    fz_stream *file = fz_open_file(ctx, path);
    RepairStreamState *st = NULL;
    fz_try(ctx) {
        st = (RepairStreamState *)fz_malloc_struct(ctx, RepairStreamState);
        fz_seek(ctx, file, 0, SEEK_END);
        st->size = fz_tell(ctx, file);
        fz_seek(ctx, file, 0, SEEK_SET);
    }
    fz_catch(ctx) {
        fz_free(ctx, st);
        fz_drop_stream(ctx, file);
        fz_rethrow(ctx);
    }
    st->chain = file;
    st->last_pct = -1;
    st->on_progress = on_progress;
    st->data = data;

    fz_stream *stm = fz_new_stream(ctx, st, repair_stream_next, repair_stream_drop);
    stm->seek = repair_stream_seek;
    if (state_out) *state_out = st;
    return stm;
}

static inline void repair_stream_start(RepairStreamState *st) {
    if (!st) return;
    st->counting = 1;
    st->max_pos = 0;
    st->last_pct = -1;
}

#endif
