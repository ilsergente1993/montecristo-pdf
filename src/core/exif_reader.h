#ifndef CORE_EXIF_READER_H
#define CORE_EXIF_READER_H

#include <glib.h>

#ifdef __cplusplus
extern "C" {
#endif

gboolean exif_parse_jpeg(const guint8 *data, gsize size, GPtrArray *labels, GPtrArray *values);

#ifdef __cplusplus
}
#endif

#endif
