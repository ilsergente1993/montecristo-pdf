#include "document_format.h"
#include "build_variant.h"
#include <glib/gi18n.h>
#include <string.h>

static const char *const DOC_FORMAT_NAMES[DOC_FORMAT_COUNT - 1] = {
    "PDF", "EPUB", "XPS", "CBZ", "FictionBook", "SVG"
};

static const gboolean FORMAT_FEATURE_MATRIX[DOC_FORMAT_COUNT][FEATURE_COUNT] = {

           { TRUE,     TRUE,      TRUE,           TRUE,   TRUE,  TRUE  },
           { FALSE,    FALSE,     TRUE,           TRUE,   TRUE,  FALSE },
           { FALSE,    FALSE,     TRUE,           TRUE,   TRUE,  FALSE },
           { FALSE,    FALSE,     FALSE,          FALSE,  FALSE, FALSE },
           { FALSE,    FALSE,     TRUE,           TRUE,   TRUE,  FALSE },
           { FALSE,    FALSE,     TRUE,           TRUE,   TRUE,  FALSE },
           { FALSE,    FALSE,     TRUE,           TRUE,   TRUE,  FALSE },
};

const char *doc_format_name(DocFormat fmt) {
    if (fmt < 0 || fmt >= DOC_FORMAT_COUNT || fmt == DOC_FORMAT_OTHER) return _("other");
    return DOC_FORMAT_NAMES[fmt];
}

DocFormat doc_format_from_name(const char *name) {
    if (!name) return DOC_FORMAT_OTHER;
    if (g_str_has_prefix(name, "PDF")) return DOC_FORMAT_PDF;
    if (g_str_has_prefix(name, "EPUB")) return DOC_FORMAT_EPUB;
    if (g_str_has_prefix(name, "XPS")) return DOC_FORMAT_XPS;
    if (g_str_has_prefix(name, "CBZ")) return DOC_FORMAT_CBZ;
    if (g_str_has_prefix(name, "FictionBook")) return DOC_FORMAT_FB2;
    if (g_str_has_prefix(name, "SVG")) return DOC_FORMAT_SVG;
    return DOC_FORMAT_OTHER;
}

DocFormat doc_format_from_path_and_name(const char *path, const char *name) {
    DocFormat fmt = doc_format_from_name(name);
    if (fmt != DOC_FORMAT_OTHER) return fmt;

    if (path) {
        const char *dot = strrchr(path, '.');
        if (dot) {
            if (g_ascii_strcasecmp(dot, ".cbz") == 0) return DOC_FORMAT_CBZ;
            if (g_ascii_strcasecmp(dot, ".svg") == 0) return DOC_FORMAT_SVG;
        }
    }
    return DOC_FORMAT_OTHER;
}

gboolean format_supports(DocFormat fmt, Feature feat) {
    if (fmt < 0 || fmt >= DOC_FORMAT_COUNT) return FALSE;

#ifndef PDFVIEWER_WITH_3D
    if (feat == FEATURE_3D_ANNOTS) return FALSE;
#endif
#ifndef PDFVIEWER_WITH_FORMS
    if (feat == FEATURE_FORMS) return FALSE;
#endif
#ifndef PDFVIEWER_WITH_ANNOTATIONS

    if (feat == FEATURE_ANNOTATE) return FALSE;
#endif

    return FORMAT_FEATURE_MATRIX[fmt][feat];
}
