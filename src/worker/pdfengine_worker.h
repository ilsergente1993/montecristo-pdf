#ifndef PDFENGINE_WORKER_H
#define PDFENGINE_WORKER_H

#include <glib.h>
#include "../core/types.h"
#include "../core/job.h"
#include "../core/result.h"
#include "worker_globals.h"

GThread *pdfengine_worker_start(GAsyncQueue *jobs);

void init_u3d_helper_path(void);

gpointer u3d_worker_main(gpointer user_data);

void worker_main_init(GAsyncQueue *jobs);

void worker_cleanup(void);

#endif
