#ifndef PDFVIEWER_TAB_FULL_H
#define PDFVIEWER_TAB_FULL_H

#include <gtk/gtk.h>

#include "types.h"
#include "sig_types.h"
#include "annot_ref_types.h"
#ifdef PDFVIEWER_WITH_SESSION

#include "doc_state_types.h"
#endif

struct App;

typedef enum {
    ANNOT_TOOL_NONE, ANNOT_TOOL_PEN, ANNOT_TOOL_HIGHLIGHT, ANNOT_TOOL_ERASER,
    ANNOT_TOOL_RECT, ANNOT_TOOL_ELLIPSE, ANNOT_TOOL_LINE, ANNOT_TOOL_ARROW,
    ANNOT_TOOL_POLYGON, ANNOT_TOOL_POLYLINE, ANNOT_TOOL_NOTE, ANNOT_TOOL_FREETEXT,

    ANNOT_TOOL_SELECT,
    ANNOT_TOOL_CLOUD,
} AnnotTool;

struct TabSearch {
    char *needle;
    guint generation;
    int total_hits;
    gboolean done;
    int cur_hit_page;
    int cur_hit_index;

    gboolean case_sensitive;
    gboolean use_regex;

    gboolean whole_word;

    gboolean ignore_accents;

    gboolean in_notes;
    gboolean in_forms;

    int local_hits;
};

struct TabForms {

    GPtrArray *edits;
    gboolean dirty;

    GtkWidget *editor;
    int editor_page, editor_index;

    int focused_page, focused_index;

    int js_error_page, js_error_index;

    GtkWidget *choice_popover;
};

struct TabWidgets {
    GtkWidget *scrolled;
    GtkWidget *canvas_fixed;
    GtkWidget *drawing_area;
    GtkWidget *marks_area;
    GtkWidget *bg_area;

    GPtrArray *gl_3d_widgets;

    guint load3d_tick_id;
    gint64 load3d_tick_us;
    GtkWidget *title;
    GtkWidget *widget;
    GtkWidget *slot;
    GtkWidget *context_popover;

    GtkWidget *context_resource_label;
};

struct TabLayout {
    double canvas_w, canvas_h;

    double left_extra;

    double max_page_dim_pt;

    gboolean continuous_mode;
    gboolean dual_mode;
    int current_row_start;

    gboolean auto_fit_width;
    guint resize_debounce_id;

    guint width_tick_id;
    int fitted_viewport_w;

    gboolean resize_fit_immediately;

    gboolean fit_page_pending;
};

struct TabPan {

    double start_h, start_v;

    gboolean active;
    double target_h, target_v;
    double current_h, current_v;
    gint64 last_tick_us;
    guint tick_id;
};

struct ZoomAnchor {
    int page;
    double x_pt;
    double y_pt;
};

struct TabPinch {

    float start_zoom;
    double center_x;
    double center_y;
    ZoomAnchor anchor;
};

struct SelPageQuads {
    int page;
    int span;
    double ax, ay, bx, by;
    guint gen;
    gboolean ready;
    double *quads;
    int quad_count;
};

struct SelRangeJob {
    gboolean copy;
    int action, kind;
    gboolean all;
    int p0, p1;
    double x0, y0, x1, y1;
    guint gen;
    int done, total;
    GString *text;
    GArray *pages, *counts, *quads;
};

struct TabTextSel {

    gboolean active;
    double start_cx, start_cy;
    int page;
    int end_page;
    double ax, ay, bx, by;
    guint generation;

    SelPageQuads *pq;
    int pq_count, pq_cap;
    gint64 last_request_us;

    guint scroll_tick_id;
    double ptr_vx, ptr_vy;

    gboolean extending;

    gboolean whole_doc;

    SelRangeJob *range;

    gboolean word_pending;
    double word_cx, word_cy;
    GtkWidget *popover;
};

struct TabAnnotSelect {

    SelectedAnnotKind kind;
    int index;

    AnnotRef *refs;
    int n, cap;

    double group_applied_dx, group_applied_dy;

    gboolean group_press_on_member;

    gboolean marquee_active;
    int marquee_page;
    double marquee_x0, marquee_y0, marquee_x1, marquee_y1;

    int active_handle;
    gboolean dragging;

    gboolean click_on_selected_body;

    double handle_drag_start_x0, handle_drag_start_y0, handle_drag_start_x1, handle_drag_start_y1;
    float handle_drag_start_rotation;

    struct AnnotPt *drag_snapshot_pts;
    int drag_snapshot_n_pts;

    double anchor_px, anchor_py;

    double drag_cursor_cx, drag_cursor_cy;
};

struct TabAnnotEdit {

    GPtrArray *strokes;
    AnnotTool tool;
    double color[3];
    gboolean drawing;

    gboolean erasing;
    gboolean erase_pushed_undo;
    int erase_page;
    double erase_last_px, erase_last_py;

    gboolean poly_building = FALSE;
    double poly_cursor_x = 0, poly_cursor_y = 0;
    gboolean dirty;

    GPtrArray *text_markups;

    int markup_width_idx;

    int clear_format_page;
    double clear_format_px, clear_format_py;
    GPtrArray *text_annots;

    GtkWidget *text_annot_editor;
    int text_annot_editor_index;

    GArray *deleted_pdf_annots;

    GArray *skew_quads;

    GArray *flatten_file_objs;
};

struct TabSigs {

    SigInfo *list;
    int count;
    gboolean checked;

    int focus;

    gboolean bar_autoopened;
#ifdef PDFVIEWER_WITH_NETWORK

    gboolean online_pending;
#endif
};

struct TabCover {

    GtkWidget *bin;
    gboolean active;
    gboolean band;
    gboolean pointer_in;
    double x, y;

    GtkWidget *hint;
    guint hint_timer;
};

struct TabFields {
    struct App *app;

    int doc_id;
    char *path;
    struct FileWatch *watch;
    gboolean doc_loaded;
    DocFormat format;
    int page_count;
    float zoom;

    gboolean zoom_render_dirty;

    int rotation;
    guint generation;

    int render_scale;
    PageInfo *pages;
    TabLayout layout;

#ifdef PDFVIEWER_WITH_SESSION

    DocState session;
#endif

    TocEntry **toc;
    int toc_count;
    gboolean toc_open;

    TabWidgets ui;

    TabPan pan;

    guint ctrl_zoom_settle_id = 0;
    guint redraw_settle_id = 0;

    TabPinch pinch;

    TabSearch search;

    ToolbarBarId open_toolbar_bar;

#ifdef PDFVIEWER_WITH_ORGANIZE

    OrganizeState *organize;

    gboolean organize_after_save;

    gboolean organize_leave_after_save;
#endif

    TabTextSel sel;

    int menu_image_page;
    int menu_image_index;

    LinkInfo *click_link;

    LinkInfo annot_link_hit;

    char *pending_dest_uri;

    struct CliOptions *cli_view;
    Annot3DInfo *click_3d_annot;

    int click_field_page, click_field_index;

    int click_text_annot_index;

    SelectedAnnotKind click_any_annot_kind;
    int click_any_annot_index;

    TabAnnotSelect annot_select;

    int paste_annot_page;
    double paste_annot_px, paste_annot_py;

    gboolean protected_mode;
    GtkWidget *protected_banner;

    GtkWidget *js3d_banner;

    gboolean is_orbiting_3d;
    float orbit_start_yaw, orbit_start_pitch;

    Annot3DInfo *hover_3d_annot;

    int hover_field_page, hover_field_index;

    double last_pointer_x, last_pointer_y;
    gboolean has_pointer;

    gint64 canvas_press_time;
    double canvas_press_x, canvas_press_y;

    gboolean ctrl_down;

    const char *last_cursor_name;

    TabAnnotEdit annots;

    gboolean is_encrypted;

    int signed_count;

    struct {

        char *error;
        gboolean error_pending;
        gboolean error_repairable;
        gboolean error_after_save;
        gboolean repair_failed;
        gboolean repairing;

        gboolean repaired;
        gboolean by_user;

        gboolean unsaved;

        int close_after_save;
        int pages_failed;
    } repair;

    TabSigs sigs;

    TabCover cover;

    TabForms forms;

    WatermarkConfig *watermark;

    GPtrArray *undo_stack;
    GPtrArray *redo_stack;
};

struct Tab : TabFields {

    Tab(App *app, const char *path);
    ~Tab();

    void clearSearch();
    void startSearch(const char *needle);
    void addSearchHits(int page_no, double *hits, int n);
    void searchLocalText(const char *needle);
    void gotoHit(int page_no, int hit_index);
    void gotoAdjacentHit(int dir);

    void clearAllStrokes();

    void clearFlattenedAnnotations();

    void clearAnnotsForReopen();

    void recordDeletedPdfAnnot(int obj_num);

    int *buildHiddenAnnotList(int *out_count);

    void invalidatePageRender(int page_no);
    void invalidateAllPageRenders();
    int findStrokeAt(int page_no, double px, double py);
    void removeStrokeAt(guint idx);

    void annotDragBegin(double x, double y, gboolean extend = FALSE);
    void annotDragUpdate(double offset_x, double offset_y);
    void annotDragEnd();
    void polyFinish(gboolean commit);

    void pullStyleFromSelection();
    void applyStyleToSelection(gboolean color, gboolean width);
    void polyUpdateCursor(double cx, double cy);

    void addTextMarkupFromSelection(TextMarkupKind kind);
    int findTextMarkupAt(int page_no, double px, double py);
    void removeTextMarkupAt(guint idx);

    int cutTextMarkups(int page_no, const double *cuts, int n_cuts, double min_frac, int only_kind = -1,
                       gboolean *undo_pushed = NULL);

    void addTextMarkupKindOver(guint idx, TextMarkupKind kind);

    gboolean hasTextMarkupFormatting(int page_no, double px, double py);
    int clearTextMarkupFormatting(int page_no, double px, double py);

    int findTextAnnotAt(int page_no, double px, double py);
    void removeTextAnnotAt(guint idx);
    void openTextAnnotEditor(int index);
    void closeTextAnnotEditor(gboolean commit);
    void repositionTextAnnotEditor();

    int findAnyAnnotAt(int page_no, double px, double py, SelectedAnnotKind *out_kind);
    gboolean selectedAnnotBBoxOrFalse(double *x0, double *y0, double *x1, double *y1, int *page_no);
    void clearAnnotSelection();
    void deleteSelectedAnnot();
    void copySelectedAnnotToClipboard();
    void pasteAnnotFromClipboard(int page_no, double px, double py);

    gboolean pasteAnnotAtViewCenter();
    gboolean duplicateSelectedAnnot();
    gboolean canRotateSelectedAnnot();
    gboolean rotateSelectedAnnotCW90();

    void insertAnnotCopies(const AnnotCopyItem *items, int n, int page_no, double px, double py);
    void insertAnnotCopy(SelectedAnnotKind kind, const Stroke *s,
                         const TextAnnot *t, int page_no, double px, double py);

    int selectedAnnotCount();
    gboolean isAnnotSelected(SelectedAnnotKind kind, int index);
    gboolean selectionHasKind(SelectedAnnotKind kind);

    gboolean annotRefGeometry(SelectedAnnotKind kind, int index, double *x0, double *y0, double *x1, double *y1,
                              float *rot, int *page_no);
    void selectAnnotOnly(SelectedAnnotKind kind, int index);
    void toggleAnnotInSelection(SelectedAnnotKind kind, int index);
    void addAnnotToSelection(SelectedAnnotKind kind, int index);
    void annotSelectionRemoved(SelectedAnnotKind kind, int index);
    gboolean selectionBBox(double *x0, double *y0, double *x1, double *y1, int *page_no);

    int annotPageOf(SelectedAnnotKind kind, int index);

    gboolean hasSingleAnnotSelection() { return selectedAnnotCount() == 1; }

    gboolean selectedAnnotHitAt(int page_no, double px, double py, SelectedAnnotKind *out_kind, int *out_index);

    int addAnnotsTouchingRect(int page_no, double x0, double y0, double x1, double y1);

    void moveSelectedAnnotsBy(double dx, double dy);

    int moveFlightPage();
    gboolean dropSelectionOnPage();

    void insertImageAnnot(AnnotImage *img, int natural_w, int natural_h);

    void insertLinkAnnot(const char *text, const char *url);
    void editLinkAnnot(int index, const char *text, const char *url);

    void applyRectToSelectedAnnot(double x0, double y0, double x1, double y1);
    void setSelectedAnnotRotation(float rotation_rad);

    void beginAnnotDragSnapshot();
    void freeAnnotDragSnapshot();

    void setWatermark(const WatermarkConfig *cfg);
    void clearWatermark();

    gboolean watermarkAppliesToPage(int page_no);

    void pushUndoCheckpoint();
    gboolean undo();
    gboolean redo();
    void clearUndoHistory();
    gboolean canUndo() const { return undo_stack != NULL && undo_stack->len > 0; }
    gboolean canRedo() const { return redo_stack != NULL && redo_stack->len > 0; }

    void freePages();
    void get3DAnnotCanvasRect(int page_no, Annot3DInfo *a, double *ax, double *ay, double *aw, double *ah);
    double annot3dLeftOverflow() const;
    void reposition3DGlWidgets();
    void relayout();
    int pageAtY(double y);
    int pageAt(double x, double y);
    int currentTopPage();

    void requestRenderPage(int page_no, gboolean urgent = FALSE);
    void ensureVisiblePagesRendered();

    double pageRenderScale(const PageInfo *p) const;

    void syncRenderScale();

    void releasePageSurfacesOutside(int keep_lo, int keep_hi);

    void trimPageSurfaces(int keep_lo, int keep_hi);

    size_t estimateMemoryBytes() const;

    void scrollToPage(int page_no);
    void gotoPageY(int page_no, double y_pt);
#ifdef PDFVIEWER_WITH_SESSION

    void restoreScroll(int page_no, double y_pt, double x_pt);
#endif
    void smoothScrollTo(double target_v);
    void goPrev();
    void goNext();

    gboolean arrowKey(guint keyval);

    void setZoom(float new_zoom);
    void setZoomAt(float new_zoom, double vx, double vy);
    float clampZoom(float z) const;
    ZoomAnchor zoomAnchorAt(double vx, double vy);
    void applyZoomAnchor(const ZoomAnchor &a, double vx, double vy);
    void previewFitWidth();
    void zoomIn();
    void zoomOut();
    void fitWidth();
    void fitPage();
    void setContinuousMode(gboolean continuous);
    void setDualMode(gboolean dual);
    void setRotation(int new_rotation);
    void applyPageGap();
    void rotateLeft();
    void rotateRight();

    void clearSelection();
    void canvasPointToPage(int page_no, double cx, double cy, double *out_x, double *out_y);

    void canvasPointToPageUnclamped(int page_no, double cx, double cy, double *out_x, double *out_y);
    void requestSelectUpdate(gboolean force);
    void selectWordAt(double cx, double cy);

    void selOrdered(int *p0, double *x0, double *y0, int *p1, double *x1, double *y1);
    gboolean hasTextSelection();

    const double *selQuadsForPage(int page_no, int *n);

    void ensureSelPage(int page_no, gboolean force);

    void setSelFocusAtCanvas(double cx, double cy);

    gboolean selAllPagesReady();
    void startSelAutoscroll();
    void stopSelAutoscroll();
    void updateSelPointer(double cx, double cy);

    int selSpanForPage(int page_no);

    gboolean selectAllText();

    void startSelRange(gboolean copy, int action, int kind);
    void selRangeChunkDone(struct Result *r);
    void freeSelRange();

    void applySelAction(int action, int kind, int n_pages, const int *pages, const int *counts, const double *quads);

    void runSelAction(int action, int kind);
    LinkInfo *findLinkAt(int page_no, double px, double py);

    int linkedTextAt(int page_no, double px, double py);
    LinkInfo *annotLinkInfo(int index);
    void openAnnotLink(int index);
    void setCtrlDown(gboolean down);
    Annot3DInfo *find3DAnnotAt(int page_no, double px, double py);
    ImageInfo *findImageAt(int page_no, double px, double py);
    FormFieldInfo *findFormFieldAt(int page_no, double px, double py);
    void requestTextRectsForPage(int page_no);
    void requestImageRectsForPage(int page_no);
    void updateHoverCursor(double x, double y);

    void applyCursor(const char *cursor_name);

    const char *toolCursorName() const;
    void followLink(LinkInfo *link);
    void triggerCopy();
    void triggerSaveImage(int page_no, int image_index, gboolean to_clipboard = FALSE);
    void triggerShowExif(int page_no, int image_index);

    const char *effectiveFieldValue(int page_no, int field_index);
    void setFieldEditValue(int page_no, int field_index, const char *value);

    void applyFieldEditValue(int page_no, int field_index, const char *value);

    void triggerFormJSEvent(int page_no, int field_index);
    void clearAllFieldEdits();
    void toggleFormFieldAt(int page_no, int field_index);
    void triggerEditFormField(int page_no, int field_index);
    void closeFieldEditor(gboolean commit);
    void openChoiceFieldPopover(int page_no, int field_index);
    void triggerPushButton(int page_no, int field_index);
    void focusNextFormField(int dir);
    void activateFocusedFormField();
};

#endif
