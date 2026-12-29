#ifndef TYPES_H
#define TYPES_H

#include "build_variant.h"

#include <gtk/gtk.h>

typedef struct Tab Tab;
typedef struct App App;
typedef struct Gl3DPanel Gl3DPanel;

typedef struct OrganizeState OrganizeState;

#ifdef __cplusplus
extern "C" {
#endif

void app_log(const char *tag, const char *fmt, ...);

#ifdef __cplusplus
}
#endif

#define ORBIT_3D_SENSITIVITY 0.008f
#define ORBIT_3D_ZOOM_STEP 0.05f

typedef struct {
    const char *name;
    double r, g, b;
} PaletteColor;

static const PaletteColor ANNOT_PALETTE[] = {
    { "Giallo",   1.00, 0.92, 0.20 },
    { "Verde",    0.30, 0.85, 0.35 },
    { "Azzurro",  0.25, 0.60, 1.00 },
    { "Rosa",     1.00, 0.45, 0.70 },
    { "Arancio",  1.00, 0.55, 0.10 },
    { "Viola",    0.65, 0.35, 0.90 },
    { "Rosso",    0.90, 0.15, 0.15 },
    { "Nero",     0.10, 0.10, 0.10 },
};
#define ANNOT_PALETTE_N ((int)(sizeof(ANNOT_PALETTE) / sizeof(ANNOT_PALETTE[0])))

typedef struct Annot3DNode {
    char name[128];
    guint32 node_id;
    gint32 parent_id;
    guint32 tri_start;
    guint32 tri_count;
    guint32 point_start;
    guint32 point_count;
    guint32 line_start;
    guint32 line_count;
    float bbox_min[3];
    float bbox_max[3];
    guint8 visible;
} Annot3DNode;

typedef struct Annot3DView {
    char name[128];
    float rotation[9];
    float fov;
    gboolean has_rotation;

    float position[3];
    gboolean has_position;
} Annot3DView;

typedef struct Annot3DMaterial {
    float diffuse[3];
    float ambient[3];
    float specular[3];
    float emissive[3];
    float reflectivity;
    float opacity;
    guint8 transparent;
    guint8 pad[3];
} Annot3DMaterial;

typedef struct Annot3DTexUnit {
    float rect[4];
    guint8 repeat_u;
    guint8 repeat_v;
    guint8 blend;
    guint8 pad;
    float blend_factor;
} Annot3DTexUnit;

typedef struct Annot3DAnimKey {
    float time;
    float location[3];
    float rotation[4];
    float scale[3];
} Annot3DAnimKey;

typedef struct Annot3DAnimTrack {
    guint32 node_id;
    guint32 key_start;
    guint32 key_count;
    float time_scale;
    guint8 loop;
    guint8 playing;
    guint8 pad[2];
    float rest_world[16];
} Annot3DAnimTrack;

#define ANNOT3D_MAX_LIGHTS 8

typedef struct Annot3DLight {
    guint8 type;
    guint8 specular;
    guint8 spot_decay;
    guint8 pad;
    float color[3];
    float intensity;
    float attenuation[3];
    float spot_cutoff;
    float spot_exponent;
    float position[3];
    float direction[3];
} Annot3DLight;

typedef enum {
    PDF3D_MS_NONE = 0,
    PDF3D_MS_M,
    PDF3D_MS_U3D,
} Pdf3DMatrixSource;

typedef enum {
    PDF3D_PROJ_NONE = 0,
    PDF3D_PROJ_PERSPECTIVE,
    PDF3D_PROJ_ORTHO,
} Pdf3DProjection;

typedef enum {
    PDF3D_BIND_MIN = 0, PDF3D_BIND_MAX, PDF3D_BIND_W, PDF3D_BIND_H, PDF3D_BIND_ABSOLUTE,
} Pdf3DBinding;

typedef enum {
    PDF3D_LS_ARTWORK = 0, PDF3D_LS_NONE, PDF3D_LS_WHITE, PDF3D_LS_DAY,
    PDF3D_LS_NIGHT, PDF3D_LS_HARD, PDF3D_LS_PRIMARY, PDF3D_LS_BLUE,
    PDF3D_LS_RED, PDF3D_LS_CUBE, PDF3D_LS_CAD, PDF3D_LS_HEADLAMP,
    PDF3D_LS_COUNT
} Pdf3DLighting;

typedef struct Annot3DPdfNodeState {
    char name[128];
    gint8 visible;
    guint8 pad[3];
    float opacity;
} Annot3DPdfNodeState;

typedef struct Annot3DPdfView {
    char name[128];
    char u3d_path[128];
    guint8 ms;
    guint8 projection;
    guint8 binding;
    gboolean has_c2w;

    float c2w[12];
    float co;
    float fov;
    float ortho_scale;
    gboolean has_bg;
    float bg[3];
    gint8 render_mode;
    gint8 lighting;
    guint8 pad[2];
    guint32 na_start;
    guint32 na_count;
} Annot3DPdfView;

typedef struct {

    double x0, y0, x1, y1;
    double orig_x0, orig_y0, orig_x1, orig_y1;
    gboolean has_orig_rect;

    GBytes *data;
    gsize size;
    char *stream_format;
    char *mesh_error;

    gint64 load_shown_us;

    float *mesh_texcoords;
    guint8 *mesh_texture_rgba;
    guint32 mesh_texture_width, mesh_texture_height;

    Annot3DTexUnit *mesh_tex_units;
    guint32 mesh_tex_unit_count;
    guint16 *mesh_tex_unit_ids;
    float *mesh_texcoords2;
    float *mesh_positions;
    guint32 *mesh_indices;
    guint8 *mesh_colors;
    guint32 mesh_vertex_count;
    guint32 mesh_triangle_count;

    guint32 *mesh_point_indices;
    guint32 mesh_point_count;
    guint32 *mesh_line_indices;
    guint32 mesh_line_count;

    float *mesh_normals;
    guint16 *mesh_material_ids;
    Annot3DMaterial *mesh_materials;
    guint32 mesh_material_count;
    Annot3DLight mesh_lights[ANNOT3D_MAX_LIGHTS];
    guint32 mesh_light_count;
    float view_rotation[9];
    gboolean has_view_rotation;

    guint32 fmt_version_minimal;
    guint32 fmt_version_authoring;
    guint32 fmt_file_structure_count;
    guint32 fmt_color_count;
    guint32 fmt_material_count;
    guint32 fmt_style_count;
    float fmt_unit_mm;
    guint32 brep_faces_done;
    guint32 brep_faces_failed;
    guint32 brep_bodies_unavailable;
    guint32 mesh_proprietary_count;

    guint32 fmt_ecma_version;
    guint64 fmt_ecma_declared_size;
    gboolean fmt_has_file_header;

    Annot3DNode *nodes;
    guint32 node_count;
    Annot3DView *views;
    guint32 view_count;
    int current_view_index;
    float user_yaw, user_pitch;
    float user_zoom_log;
    Gl3DPanel *gl3d_panel;
    gboolean has_view_override;
    float view_override_R[9];
    int spin_axis;
    float spin_R[9];
    gboolean has_spin_R;
    int tool_mode;
    float pan_x, pan_y;
    gboolean light_is_flat;

    gboolean light_user_override;
    float light_azimuth, light_elevation;
    int render_mode;
    int last_view_preset;
    int view_preset_flip;

    Annot3DPdfView *pdf_views;
    guint32 pdf_view_count;
    Annot3DPdfNodeState *pdf_view_nodes;
    guint32 pdf_view_node_count;
    int pdf_default_view;

    float frame_dt;

    gboolean uses_javascript;

    int pdf_active_view;
    gboolean pdf_view_initialized;

    float *mesh_line_widths;

    gboolean has_pdf_R;
    float pdf_R[9];
    gboolean has_orbit_center;
    float orbit_center[3];

    gboolean has_pdf_cam_pos;
    float pdf_cam_pos[3];

    int pdf_u3d_view;

    float u3d_view_fov;
    int light_scheme;
    gboolean has_bg_color;
    float bg_color[3];

    float *node_opacity;

    Annot3DAnimTrack *mesh_anim_tracks;
    guint32 mesh_anim_track_count;
    Annot3DAnimKey *mesh_anim_keys;
    guint32 mesh_anim_key_count;
    float *mesh_rest_positions;
    float *mesh_rest_normals;
} Annot3DInfo;

typedef enum {
    RENDER3D_SHADED = 0,
    RENDER3D_SOLID,
    RENDER3D_TRANSPARENT,
    RENDER3D_WIREFRAME,
    RENDER3D_SHADED_WIREFRAME,
    RENDER3D_SOLID_WIREFRAME,
    RENDER3D_HIDDEN_WIREFRAME,
    RENDER3D_VERTICES,
    RENDER3D_SHADED_VERTICES,
    RENDER3D_BBOX,
} RenderMode3D;

typedef enum {
    DOC_FORMAT_PDF,
    DOC_FORMAT_EPUB,
    DOC_FORMAT_XPS,
    DOC_FORMAT_CBZ,
    DOC_FORMAT_FB2,
    DOC_FORMAT_SVG,
    DOC_FORMAT_OTHER,
    DOC_FORMAT_COUNT
} DocFormat;

typedef enum {

    LINK_ACTION_NONE = 0,
    LINK_ACTION_GOTO,
    LINK_ACTION_GOTOR,
    LINK_ACTION_LAUNCH,
    LINK_ACTION_URI,
    LINK_ACTION_NAMED,
    LINK_ACTION_GOTOE,

    LINK_ACTION_RESETFORM,
    LINK_ACTION_SUBMITFORM,
    LINK_ACTION_OTHER,
} LinkActionKind;

typedef struct LinkInfo {
    double x0, y0, x1, y1;
    gboolean is_external;
    char *url;
    int target_page;
    double target_y;

    LinkActionKind action;

    char *action_name;

    char *target_path;

    char *dest_uri;

    gboolean new_window;
} LinkInfo;

typedef struct ImageInfo {
    double x0, y0, x1, y1;
} ImageInfo;

typedef enum {
    FORM_FIELD_UNKNOWN,
    FORM_FIELD_BUTTON,
    FORM_FIELD_TEXT,
    FORM_FIELD_CHECKBOX,
    FORM_FIELD_RADIOBUTTON,
    FORM_FIELD_COMBOBOX,
    FORM_FIELD_LISTBOX,
    FORM_FIELD_SIGNATURE,
} FormFieldType;

typedef struct {

    LinkActionKind kind;

    char *name;

    char *target_path;

    char *dest_uri;

    char *uri;

    int target_page;
    double target_y;
    gboolean new_window;

    char **reset_fields;
    int reset_field_count;

    gboolean reset_exclude;
} FormAction;

typedef struct {
    double x0, y0, x1, y1;
    FormFieldType kind;
    char *name;
    char *value;
    char *on_value;
    char **options;
    int option_count;
    gboolean is_read_only;
    gboolean is_required;
    gboolean is_multiline;
    int max_len;
    gboolean is_password;
    gboolean is_comb;
    gboolean is_multiselect;

    gboolean radios_in_unison;

    gboolean is_file_select;
    int quadding;
    char *tooltip;

    char *default_value;

    FormAction action;
} FormFieldInfo;

typedef struct TocEntry {
    char *title;
    gboolean is_external;
    char *url;
    int target_page;
    double target_y;
    gboolean is_open;
    struct TocEntry **children;
    int n_children;
} TocEntry;

typedef struct {
    int obj_num;
    int start_line;
    int dict_end_line;
    int end_line;
    gboolean is_stream;

    gboolean is_unprintable;
} SourceObjRange;

typedef enum {
    ANNOT_SHAPE_FREEHAND = 0,
    ANNOT_SHAPE_RECT,
    ANNOT_SHAPE_ELLIPSE,
    ANNOT_SHAPE_LINE,
    ANNOT_SHAPE_ARROW,
    ANNOT_SHAPE_POLYGON,
    ANNOT_SHAPE_POLYLINE,
} AnnotShapeKind;

typedef enum {
    SEL_ANNOT_NONE,
    SEL_ANNOT_STROKE,

    SEL_ANNOT_TEXT_ANNOT,
} SelectedAnnotKind;

typedef enum {
    TOOLBAR_BAR_NONE = 0,
    TOOLBAR_BAR_SEARCH,
#ifdef PDFVIEWER_WITH_ANNOTATIONS
    TOOLBAR_BAR_ANNOT,
#endif
    TOOLBAR_BAR_PROTECT,

#ifdef PDFVIEWER_WITH_ORGANIZE
    TOOLBAR_BAR_ORGANIZE,
#endif
    TOOLBAR_BAR_COUNT
} ToolbarBarId;

typedef struct {
    int page_no;
    gboolean is_highlight;
    double color[3];
    double width_pt;
    int cap_pts;
    struct AnnotPt *pts;
    int n_pts;
    AnnotShapeKind shape;

    float rotation;

    float cloud;

    gboolean from_pdf;
    gboolean dirty;
    int pdf_obj_num;
} Stroke;

typedef enum {
    TEXT_MARKUP_HIGHLIGHT,
    TEXT_MARKUP_UNDERLINE,
    TEXT_MARKUP_STRIKEOUT,
    TEXT_MARKUP_SQUIGGLY,
} TextMarkupKind;

static const double MARKUP_WIDTHS[] = { 0.5, 1.0, 1.5, 2.5, 4.0 };
#define MARKUP_WIDTHS_N ((int)(sizeof(MARKUP_WIDTHS) / sizeof(MARKUP_WIDTHS[0])))
#define MARKUP_WIDTH_DEFAULT_IDX 1

#define TEXT_MARKUP_HIGHLIGHT_ALPHA 0.55
static inline double text_markup_highlight_radius(double w_pt, double h_pt) {
    double r = h_pt * 0.10;
    if (r > 2.0) r = 2.0;
    if (r > w_pt / 2.0) r = w_pt / 2.0;
    if (r > h_pt / 2.0) r = h_pt / 2.0;
    return r < 0.0 ? 0.0 : r;
}

typedef struct {
    int page_no;
    TextMarkupKind kind;
    double color[3];

    double width_pt;

    double *quads;
    int n_quads;

    gboolean from_pdf;
    gboolean dirty;
    int pdf_obj_num;

    double *src_corners;
} TextMarkup;

typedef enum {
    TEXT_ANNOT_NOTE,
    TEXT_ANNOT_FREETEXT,

    TEXT_ANNOT_IMAGE,
} TextAnnotKind;

#define ANNOT_IMAGE_PREVIEW_MAX 2048
typedef struct AnnotImage {
    gint ref_count;
    GBytes *encoded;
    int width, height, stride;
    guchar *argb;
} AnnotImage;

AnnotImage *annot_image_new(GBytes *encoded, guchar *argb, int width, int height, int stride);
AnnotImage *annot_image_ref(AnnotImage *img);
void annot_image_unref(AnnotImage *img);

typedef struct {
    int page_no;
    TextAnnotKind kind;
    double x0, y0, x1, y1;
    double color[3];
    char *contents;

    char *rich_contents;

    char *link_uri;

    AnnotImage *image;

    float rotation;

    gboolean from_pdf;
    gboolean dirty;
    int pdf_obj_num;
} TextAnnot;

typedef struct {
    SelectedAnnotKind kind;
    Stroke *stroke;
    TextAnnot *annot;
} AnnotCopyItem;

typedef struct {
    int page_no;
    int field_index;
    char *name;
    char *value;
} FormFieldEdit;

typedef enum {
    WATERMARK_PAGES_ALL,
    WATERMARK_PAGES_CURRENT,
    WATERMARK_PAGES_RANGE,
} WatermarkPageMode;

typedef struct {
    char *text;

    char font_short_name[8];
    double font_size_pt;
    double color[3];
    double opacity;
    double rotation_deg;
    WatermarkPageMode page_mode;
    char *page_range;

    gboolean tiled;
    int tile_density;

    gboolean scale_to_page;
} WatermarkConfig;

typedef struct PageInfo {
    double w_pt, h_pt;
    double y_offset;
    double x_offset;
    double w_px, h_px;
    cairo_surface_t *surface;
    int surface_rotation;

    double surface_zoom;

    gboolean render_1x;

    guint surface_generation;
    gboolean pending;

    int render_retries;

    gboolean urgent_requested;
    double *hits;
    int hit_count;
    LinkInfo *links;
    int link_count;
    Annot3DInfo *annots3d;
    int annot3d_count;
    FormFieldInfo *form_fields;
    int form_field_count;
    ImageInfo *images;
    int image_count;
    gboolean images_pending;
    gboolean images_loaded;
    double *text_rects;
    int text_rect_count;
    gboolean text_rects_pending;
    gboolean text_rects_loaded;
# ifdef __cplusplus
    bool hasSelectableTextAt(double px, double py) const {
        for (int i = 0; i < text_rect_count; i++) {
            double x0 = text_rects[i * 4 + 0], y0 = text_rects[i * 4 + 1];
            double x1 = text_rects[i * 4 + 2], y1 = text_rects[i * 4 + 3];
            if (px >= x0 && px <= x1 && py >= y0 && py <= y1) return true;
        }
        return false;
    }
# endif
} PageInfo;

typedef struct AnnotPt {
    double x, y;
} AnnotPt;

void free_toc_entry(TocEntry *e);
void free_toc_entries(TocEntry **entries, int count);

void free_link_info_fields(LinkInfo *l);

#endif
