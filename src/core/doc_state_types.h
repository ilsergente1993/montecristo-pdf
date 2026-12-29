#ifndef PDFVIEWER_DOC_STATE_TYPES_H
#define PDFVIEWER_DOC_STATE_TYPES_H

#include <glib.h>

typedef struct {

    gint64 opened_at;
    int page;

    double y_pt;

    double x_pt;
    double zoom;
    gboolean fit_width;
    int rotation;
    gboolean continuous;
    gboolean dual;
    gboolean toc_open;
    gboolean valid;
} DocState;

#endif
