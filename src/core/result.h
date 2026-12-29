#ifndef CORE_RESULT_H
#define CORE_RESULT_H

#include "types.h"
#include "sig_types.h"

typedef enum {
    RESULT_OPENED,
    RESULT_OPEN_PROGRESS,
    RESULT_RENDERED,
    RESULT_SEARCH,
    RESULT_SEARCH_PROGRESS,
    RESULT_SELECTION,
    RESULT_TEXT_RECTS,
    RESULT_COPY,
    RESULT_IMAGE_RECTS,
    RESULT_IMAGE_DATA,
    RESULT_EXIF_DATA,
    RESULT_METADATA,
    RESULT_SAVED,
    RESULT_3D_MESH,
    RESULT_FORM_JS_EVENT,
    RESULT_PROTECTED,

    RESULT_SOURCE_PROGRESS,
    RESULT_SOURCE_TEXT,
    RESULT_SOURCE_SAVED,

    RESULT_DEST_RESOLVED,

    RESULT_SIGNATURES,

    RESULT_OPTIMIZED,
#ifdef PDFVIEWER_WITH_ORGANIZE

    RESULT_PAGES_COPIED,
    RESULT_SOURCE_OPENED,
    RESULT_PAGES_EXPORTED,
#endif
#ifdef PDFVIEWER_WITH_ORGANIZE

    RESULT_THUMB,
#endif
} ResultType;

typedef struct Result {
    ResultType type;
    int doc_id;
    char *error;

    DocFormat format;
    int page_count;
    char *title;
    gboolean needs_password;
    gboolean password_wrong;

    gboolean is_reopen_refresh;

    int render_errors;

    int render_aborted;

    gboolean is_encrypted;

    int signed_count;

    gboolean open_repairable;
    gboolean repaired_on_open;
    gboolean repaired_by_user;
    int repair_pages_failed;
    double *page_w_pt;
    double *page_h_pt;
    LinkInfo **page_links;
    int *page_link_counts;
    Annot3DInfo **page_3d_annots;
    int *page_3d_annot_counts;
    FormFieldInfo **page_form_fields;
    int *page_form_field_counts;

    Stroke **page_strokes;
    int *page_stroke_counts;
    TextMarkup **page_text_markups;
    int *page_text_markup_counts;
    TextAnnot **page_text_annots;
    int *page_text_annot_counts;

    GArray *flatten_objs;
    TocEntry **toc;
    int toc_count;

    int initial_page;
    double initial_y;
    double initial_zoom;

    int open_progress_pct;

    gboolean open_progress_repair;

    guint generation;
    int page_no;
    unsigned char *pixels;
    int width, height, stride;
    float render_zoom;

    guint search_generation;
    double *hits;
    int hit_count;
    int total_hits;
    int search_progress_pct;
    int search_scanned_pages;
    int search_total_pages;

    guint sel_generation;
    double *sel_quads;
    int sel_quad_count;

    gboolean sel_snapped;
    double sel_snap_ax, sel_snap_ay, sel_snap_bx, sel_snap_by;

    int sel_action;
    int sel_action_kind;
    int *sel_range_pages;
    int *sel_range_counts;
    int sel_range_n;

    int sel_chunk_end;

    guint image_rects_generation;
    double *image_rects;
    int image_rect_count;
    int image_index;

    double *text_rects;
    int text_rect_count;

    char *copied_text;

    unsigned char *image_png_data;
    size_t image_png_size;
    gboolean image_to_clipboard;

    char **meta_labels;
    char **meta_values;
    int meta_count;

    char **exif_labels;
    char **exif_values;
    int exif_count;

    gboolean save_success;
    gboolean save_as;

    gboolean flattened;

    gboolean needs_save_as_dialog;
#ifdef PDFVIEWER_WITH_ORGANIZE

    gboolean pages_changed;

    int pages_written;
#endif

    gboolean protect_is_removal;
    gboolean protect_in_place;
    char *protect_dest_path;

    gint64 optimize_size_before;
    gint64 optimize_size_after;
    gboolean optimize_kept_original;
    gboolean optimize_xfa_kept;
    int optimize_images_not_reencoded;
    gboolean optimize_was_repaired;
    int optimize_old_versions;
    char *optimize_dest_path;

    SigInfo *signatures;
    int signature_count;

    int annot_index;
    float *mesh_positions;
    guint32 *mesh_indices;
    guint8 *mesh_colors;
    guint mesh_vertex_count;
    guint mesh_triangle_count;

    guint32 *mesh_point_indices;
    guint32 mesh_point_count;
    guint32 *mesh_line_indices;
    guint32 mesh_line_count;
    float *mesh_line_widths;

    float *mesh_normals;
    guint16 *mesh_material_ids;
    Annot3DMaterial *mesh_materials;
    guint32 mesh_material_count;
    Annot3DLight mesh_lights[ANNOT3D_MAX_LIGHTS];
    guint32 mesh_light_count;
    float mesh_view_rotation[9];
    gboolean mesh_has_view_rotation;
    char *mesh_error;

    float *mesh_texcoords;
    guint8 *mesh_texture_rgba;
    guint32 mesh_texture_width, mesh_texture_height;

    Annot3DTexUnit *mesh_tex_units;
    guint32 mesh_tex_unit_count;
    guint16 *mesh_tex_unit_ids;
    float *mesh_texcoords2;

    Annot3DAnimTrack *mesh_anim_tracks;
    guint32 mesh_anim_track_count;
    Annot3DAnimKey *mesh_anim_keys;
    guint32 mesh_anim_key_count;

    guint32 mesh_fmt_version_minimal;
    guint32 mesh_fmt_version_authoring;
    guint32 mesh_fmt_file_structure_count;
    guint32 mesh_fmt_color_count;
    guint32 mesh_fmt_material_count;
    guint32 mesh_fmt_style_count;
    float mesh_fmt_unit_mm;
    guint32 mesh_brep_faces_done;
    guint32 mesh_brep_faces_failed;
    guint32 mesh_brep_bodies_unavailable;
    guint32 mesh_proprietary_count;
    guint32 mesh_fmt_ecma_version;
    guint64 mesh_fmt_ecma_declared_size;
    gboolean mesh_fmt_has_file_header;

    gboolean mesh_has_light;
    float mesh_light_azimuth, mesh_light_elevation;

    Annot3DNode *mesh_nodes;
    guint32 mesh_node_count;
    Annot3DView *mesh_views;
    guint32 mesh_view_count;

    int js_target_page_no;
    int js_target_field_index;
    gboolean js_target_rejected;
    char *js_target_corrected_value;
    FormFieldEdit *js_updated_fields;
    int js_updated_field_count;
    char *js_alert_message;

    int source_progress_pct;

    char *source_text;
    SourceObjRange *source_ranges;
    int source_range_count;
    int *source_page_to_line;
    int source_page_to_line_count;

    gboolean source_save_success;
    int source_error_obj_num;

#ifdef PDFVIEWER_WITH_ORGANIZE

    int thumb_src_doc_id;
    int thumb_rot;
    float thumb_box[4];
    int thumb_px;
#endif
} Result;

void result_free(Result *r);

void result_free_links(Result *r);
void result_free_3d_annots(Result *r);
void result_free_form_fields(Result *r);
void result_free_text_annots(Result *r);
void result_free_strokes(Result *r);
void result_free_text_markups(Result *r);
void result_free_form_js_event(Result *r);

#endif
