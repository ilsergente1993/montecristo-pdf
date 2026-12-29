#ifndef PDF3D_VIEWS_H
#define PDF3D_VIEWS_H

#include <mupdf/fitz.h>
#include <mupdf/pdf.h>

#include "../core/types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PDF3D_MAX_VIEWS 256
#define PDF3D_MAX_NODES_PER_VIEW 4096
#define PDF3D_MAX_NODES_TOTAL 65536

#define PDF3D_FRAME_DT_DEFAULT 0.04
#define PDF3D_SCRIPT_READ_MAX (64 * 1024)
double pdf3d_parse_delta_time(const char *text, size_t len);

void pdf3d_read_views(fz_context *ctx, pdf_obj *annot, Annot3DInfo *info);

#ifdef __cplusplus
}
#endif

#endif
