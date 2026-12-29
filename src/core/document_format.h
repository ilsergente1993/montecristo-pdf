#ifndef CORE_DOCUMENT_FORMAT_H
#define CORE_DOCUMENT_FORMAT_H

#include <glib.h>
#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    FEATURE_ANNOTATE,
    FEATURE_3D_ANNOTS,
    FEATURE_TEXT_SELECTION,
    FEATURE_SEARCH,
    FEATURE_LINKS,
    FEATURE_FORMS,
    FEATURE_COUNT
} Feature;

const char *doc_format_name(DocFormat fmt);
DocFormat doc_format_from_name(const char *name);

DocFormat doc_format_from_path_and_name(const char *path, const char *name);
gboolean format_supports(DocFormat fmt, Feature feat);

#ifdef __cplusplus
}
#endif

#endif
