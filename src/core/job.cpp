#include "job.h"
#include "types.h"
#include <glib.h>

const char *job_type_name(JobType t) {
    switch (t) {
        case JOB_OPEN: return "OPEN";
        case JOB_RENDER: return "RENDER";
        case JOB_SEARCH: return "SEARCH";
        case JOB_SELECT: return "SELECT";
        case JOB_TEXT_RECTS: return "TEXT_RECTS";
        case JOB_COPY: return "COPY";
        case JOB_IMAGE_RECTS: return "IMAGE_RECTS";
        case JOB_EXTRACT_IMAGE: return "EXTRACT_IMAGE";
        case JOB_EXTRACT_EXIF: return "EXTRACT_EXIF";
        case JOB_METADATA: return "METADATA";
        case JOB_SAVE_ANNOTATIONS: return "SAVE_ANNOTATIONS";
        case JOB_FLATTEN_ANNOTATIONS: return "FLATTEN_ANNOTATIONS";
        case JOB_FORM_JS_EVENT: return "FORM_JS_EVENT";
        case JOB_SET_PASSWORD: return "SET_PASSWORD";
        case JOB_EXTRACT_SOURCE: return "EXTRACT_SOURCE";
        case JOB_SAVE_SOURCE: return "SAVE_SOURCE";
        case JOB_RESOLVE_DEST: return "RESOLVE_DEST";
        case JOB_VERIFY_SIGNATURES: return "VERIFY_SIGNATURES";
        case JOB_OPTIMIZE: return "OPTIMIZE";
#ifdef PDFVIEWER_WITH_ORGANIZE

        case JOB_PAGES_COPY: return "PAGES_COPY";
        case JOB_OPEN_SOURCE: return "OPEN_SOURCE";
        case JOB_BLANK_SOURCE: return "BLANK_SOURCE";
        case JOB_RELEASE_SOURCE: return "RELEASE_SOURCE";
        case JOB_EXPORT_PAGES_PDF: return "EXPORT_PAGES_PDF";
        case JOB_EXPORT_PAGES_IMAGES: return "EXPORT_PAGES_IMAGES";
#endif
#ifdef PDFVIEWER_WITH_ORGANIZE
        case JOB_THUMB: return "THUMB";
#endif
        case JOB_CLOSE: return "CLOSE";
        case JOB_RELOAD: return "RELOAD";
        case JOB_QUIT: return "QUIT";
    }
    return "?";
}

void job_free(Job *j) {
    if (!j) return;
    g_free(j->path);
    g_free(j->password);
    g_free(j->open_dest_uri);
    g_free(j->needle);
    g_free(j->protect_dest_path);
    g_free(j->optimize_dest_path);
    g_free(j->new_password);
    g_free(j->trust_dir);
    g_free(j->hidden_annots);
    g_free(j->deleted_annots);
#ifdef PDFVIEWER_WITH_ORGANIZE
    g_free(j->page_plan);
    g_free(j->export_prefix);
#endif
    if (j->annot_strokes) {
        for (int i = 0; i < j->annot_stroke_count; ++i) {
            g_free(j->annot_strokes[i].pts);
        }
        g_free(j->annot_strokes);
    }
    if (j->annot_text_markups) {
        for (int i = 0; i < j->annot_text_markup_count; ++i) {
            g_free(j->annot_text_markups[i].quads);
        }
        g_free(j->annot_text_markups);
    }
    if (j->annot_text_annots) {
        for (int i = 0; i < j->annot_text_annot_count; ++i) {
            g_free(j->annot_text_annots[i].contents);
            g_free(j->annot_text_annots[i].rich_contents);
            g_free(j->annot_text_annots[i].link_uri);
            annot_image_unref(j->annot_text_annots[i].image);
        }
        g_free(j->annot_text_annots);
    }
    if (j->field_edits) {
        for (int i = 0; i < j->field_edit_count; ++i) {
            g_free(j->field_edits[i].value);
        }
        g_free(j->field_edits);
    }

    if (j->watermark) {
        g_free(j->watermark->text);
        g_free(j->watermark->page_range);
        g_free(j->watermark);
    }
    if (j->source_edits) {
        for (int i = 0; i < j->source_edit_count; ++i) {
            g_free(j->source_edits[i].text);
        }
        g_free(j->source_edits);
    }
    g_free(j);
}
