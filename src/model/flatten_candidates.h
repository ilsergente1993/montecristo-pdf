#ifndef MODEL_FLATTEN_CANDIDATES_H
#define MODEL_FLATTEN_CANDIDATES_H

static inline int flatten_item_is_written(int from_pdf, int dirty) { return !from_pdf || dirty; }

static inline int flatten_stroke_is_candidate(int from_pdf, int dirty, int n_pts, int in_progress) {
    return !in_progress && n_pts >= 2 && flatten_item_is_written(from_pdf, dirty);
}

static inline int flatten_markup_is_candidate(int from_pdf, int dirty, int n_quads) {
    return n_quads > 0 && flatten_item_is_written(from_pdf, dirty);
}

static inline int flatten_file_has_candidate(const int *file_objs, int n_file, const int *deleted, int n_deleted) {
    for (int i = 0; i < n_file; i++) {
        int gone = 0;
        for (int k = 0; k < n_deleted && !gone; k++) gone = file_objs[i] > 0 && deleted[k] == file_objs[i];
        if (!gone) return 1;
    }
    return 0;
}

#endif
