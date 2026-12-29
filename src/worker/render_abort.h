#ifndef PDFVIEWER_RENDER_ABORT_H
#define PDFVIEWER_RENDER_ABORT_H

#include <glib.h>

#define RENDER_ABORT_NONE 0
#define RENDER_ABORT_STALE 1
#define RENDER_ABORT_TIMEOUT 2

#define RENDER_TIMEOUT_MS 20000

#define RENDER_GENERATION_AUX ((guint)-2)

gboolean worker_render_active(int *doc_id, guint *generation, gint64 *start_us);

void worker_render_abort(int reason);

void worker_render_quit(void);

#endif
