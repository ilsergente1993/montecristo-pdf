#pragma once

#include <string>
#include <vector>

extern "C" {
#include "mupdf/fitz.h"
#include "mupdf/pdf.h"
}

enum class ChangeKind {
    Extension,
    Signature,
    FormFill,
    Annotation,
    Metadata,
    Unused,
    Forbidden,
};

struct Change {
    int num;
    ChangeKind kind;
    std::string what;
};

struct RevisionReport {
    bool analyzed = false;
    std::string error;
    int docmdp = 0;
    std::vector<Change> changes;
    bool permitted = true;

    bool trailing_data = false;
};

RevisionReport analyze_revisions(fz_context *ctx, pdf_document *doc, pdf_obj *field, int64_t signed_end);

extern const char *(*sig_revisions_translate)(const char *msgid);

const char *change_kind_label(ChangeKind k);
