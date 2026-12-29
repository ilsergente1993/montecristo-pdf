#ifndef WORKER_GLOBALS_H
#define WORKER_GLOBALS_H

#include <glib.h>
#include <mupdf/fitz.h>

#include "../core/types.h"

extern fz_context *g_ctx;
extern GHashTable *g_docs;

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    gboolean quit;
    int doc_id;
    int page_no;
    int annot_index;
    guint8 *data;
    gsize size;
    gboolean is_prc;

    char *base_dir;
    gint64 queued_us;
} U3DJob;

void u3d_job_free(U3DJob *j);

extern GAsyncQueue *g_u3d_jobs;

void free_annot3d_fields(Annot3DInfo *a);
void free_form_field_info(FormFieldInfo *f);

#ifdef __cplusplus
}
#endif

#endif
