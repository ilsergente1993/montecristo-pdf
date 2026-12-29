#ifndef CORE_JOB_H
#define CORE_JOB_H

#include "types.h"
#include "optimize_types.h"
#ifdef PDFVIEWER_WITH_ORGANIZE
#include "page_plan_types.h"
#include "page_export_types.h"
#endif

typedef enum {
    JOB_OPEN,
    JOB_RENDER,
    JOB_SEARCH,
    JOB_SELECT,
    JOB_TEXT_RECTS,
    JOB_COPY,
    JOB_IMAGE_RECTS,
    JOB_EXTRACT_IMAGE,
    JOB_EXTRACT_EXIF,
    JOB_METADATA,
    JOB_SAVE_ANNOTATIONS,

    JOB_FLATTEN_ANNOTATIONS,
    JOB_FORM_JS_EVENT,
    JOB_SET_PASSWORD,

    JOB_EXTRACT_SOURCE,
    JOB_SAVE_SOURCE,

    JOB_RESOLVE_DEST,

    JOB_VERIFY_SIGNATURES,

    JOB_OPTIMIZE,
#ifdef PDFVIEWER_WITH_ORGANIZE

    JOB_PAGES_COPY,
    JOB_OPEN_SOURCE,
    JOB_BLANK_SOURCE,
    JOB_RELEASE_SOURCE,
    JOB_EXPORT_PAGES_PDF,
    JOB_EXPORT_PAGES_IMAGES,
#endif
#ifdef PDFVIEWER_WITH_ORGANIZE

    JOB_THUMB,
#endif
    JOB_CLOSE,

    JOB_RELOAD,
    JOB_QUIT
} JobType;

typedef enum {
    SEL_SPAN_PAIR = 0,
    SEL_SPAN_TO_END,
    SEL_SPAN_FROM_START,
    SEL_SPAN_WHOLE,
} SelSpan;

static inline int sel_span_for_page(int page, int first, int last) {
    if (first == last) return SEL_SPAN_PAIR;
    if (page == first) return SEL_SPAN_TO_END;
    if (page == last) return SEL_SPAN_FROM_START;
    return SEL_SPAN_WHOLE;
}

typedef enum {
    SEL_ACTION_NONE = 0,
    SEL_ACTION_MARKUP,
    SEL_ACTION_CLEAR_FORMAT,
} SelAction;

typedef struct {
    int obj_num;
    char *text;
} SourceObjEdit;

typedef struct Job {
    JobType type;
    int doc_id;
    char *path;
    char *password;

    char *open_dest_uri;
    int page_no;
    float zoom;
    int rotation;
    guint generation;

    int *hidden_annots;
    int hidden_annot_count;
    char *needle;
    guint search_generation;
    gboolean search_case_sensitive;
    gboolean search_use_regex;
    gboolean search_whole_word;
    gboolean search_ignore_accents;

    double sel_ax, sel_ay, sel_bx, sel_by;
    guint sel_generation;
    gboolean sel_snap_words;

    int sel_span;
    int sel_end_page;
    int sel_action;
    int sel_action_kind;
    gboolean sel_all;

    int sel_range_first;
    int image_index;
    gboolean image_to_clipboard;

    Stroke *annot_strokes;
    int annot_stroke_count;
    TextMarkup *annot_text_markups;
    int annot_text_markup_count;
    TextAnnot *annot_text_annots;
    int annot_text_annot_count;
    FormFieldEdit *field_edits;
    int field_edit_count;

    int *deleted_annots;
    int deleted_annot_count;

    WatermarkConfig *watermark;
    int watermark_current_page;
    gboolean save_as;

    gboolean safe_rewrite_enabled;

    gboolean repair;

    gboolean force_rewrite;

    int js_target_page_no;
    int js_target_field_index;

    char *protect_dest_path;
    gboolean protect_in_place;
    OptimizeOptions optimize;
    char *optimize_dest_path;
    char *new_password;

    char *trust_dir;
#ifdef PDFVIEWER_WITH_NETWORK

    gboolean sig_online;
#endif

    SourceObjEdit *source_edits;
    int source_edit_count;

#ifdef PDFVIEWER_WITH_ORGANIZE

    PagePlanEntry *page_plan;
    int page_plan_count;

    char *export_prefix;
    int export_format;
    int export_quality;
    int export_dpi;

    double blank_w_pt;
    double blank_h_pt;
#endif
#ifdef PDFVIEWER_WITH_ORGANIZE

    int thumb_src_doc_id;
    float thumb_box[4];
    int thumb_px;
#endif
} Job;

const char *job_type_name(JobType t);

void job_free(Job *j);

#endif
