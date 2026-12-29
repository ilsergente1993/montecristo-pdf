#include "tab_annotations.h"

#include <glib/gi18n.h>
#include <algorithm>
#include <cmath>
#include <type_traits>
#include <utility>
#include <vector>

#include "../core/tab_full.h"
#include "../app/file_watch.h"
#include "../app/open_failure_policy.h"
#include "../core/cli_options.h"
#include "../view/canvas_view.h"
#include "../view/undercover_bin.h"
#include "../app/app_state.h"
#include "../core/job.h"
#include "../core/app_log.h"
#include "../core/document_format.h"
#include "../core/image_limits.h"
#include <glib/gstdio.h>
#include "../render3d/gl3d.h"
#include "../ui/icon_assets.h"
#include "../ui/tab_title.h"
#include "../ui/markup_style_bar.h"
#include "../ui/rich_text_view.h"
#include "../tools/annot_bar.h"
#include "../ui/toolbar_bars.h"
#include "../core/markup_quad_geom.h"
#include "../core/rich_text.h"
#include "../core/cloud_geom.h"
#if defined(PDFVIEWER_WITH_ANNOTATIONS) && defined(PDFVIEWER_WITH_EXTERNAL_LINKS)
#include "../dialogs/link_dialog.h"
#endif
#include "annot_geom.h"
#include "annot_page_space.h"
#include "annot_select.h"
#include "editor_overlay.h"
#include "tab_layout.h"
#include "tab_watermark.h"
#ifdef PDFVIEWER_WITH_ORGANIZE
#include "organize.h"
#endif

static void free_stroke(Stroke *s) {
    g_free(s->pts);
    g_free(s);
}

static void free_text_markup(TextMarkup *m) {
    g_free(m->quads);
    g_free(m);
}

static void free_text_annot(TextAnnot *t) {
    g_free(t->contents);
    g_free(t->rich_contents);
    g_free(t->link_uri);
    annot_image_unref(t->image);
    g_free(t);
}

static void free_field_edit(FormFieldEdit *e) {
    g_free(e->value);
    g_free(e);
}

AnnotImage *annot_image_load_file(const char *path, int *out_w, int *out_h, GError **error) {
    GdkPixbufFormat *format = gdk_pixbuf_get_file_info(path, NULL, NULL);
    if (!format) {
        g_set_error(error, GDK_PIXBUF_ERROR, GDK_PIXBUF_ERROR_UNKNOWN_TYPE, "%s", _("Unsupported image format"));
        return NULL;
    }

    int info_w = 0, info_h = 0;
    gdk_pixbuf_get_file_info(path, &info_w, &info_h);
    GStatBuf st;
    gint64 file_bytes = g_stat(path, &st) == 0 ? (gint64)st.st_size : -1;
    if (!image_limits_ok(info_w, info_h, file_bytes)) {
        g_set_error(error, GDK_PIXBUF_ERROR, GDK_PIXBUF_ERROR_CORRUPT_IMAGE, "%s", _("Image too large"));
        return NULL;
    }
    GdkPixbuf *raw = gdk_pixbuf_new_from_file(path, error);
    if (!raw) return NULL;

    GdkPixbuf *full = gdk_pixbuf_apply_embedded_orientation(raw);
    const char *orientation = gdk_pixbuf_get_option(raw, "orientation");
    gboolean rotated = orientation && g_strcmp0(orientation, "1") != 0;
    g_object_unref(raw);

    char *fmt = gdk_pixbuf_format_get_name(format);
    static const char *const pdfengine_native[] = { "png", "jpeg", "tiff", "gif", "bmp", "pnm", NULL };
    gboolean native = g_strv_contains(pdfengine_native, fmt);

    GBytes *encoded = NULL;
    if (native && !rotated) {
        char *data = NULL;
        gsize len = 0;
        if (g_file_get_contents(path, &data, &len, error)) encoded = g_bytes_new_take(data, len);
    } else {
        char *data = NULL;
        gsize len = 0;
        gboolean ok = g_strcmp0(fmt, "jpeg") == 0
            ? gdk_pixbuf_save_to_buffer(full, &data, &len, "jpeg", error, "quality", "92", NULL)
            : gdk_pixbuf_save_to_buffer(full, &data, &len, "png", error, NULL);
        if (ok) encoded = g_bytes_new_take(data, len);
    }
    g_free(fmt);
    if (!encoded) { g_object_unref(full); return NULL; }

    int w = gdk_pixbuf_get_width(full), h = gdk_pixbuf_get_height(full);
    *out_w = w; *out_h = h;
    int longest = MAX(w, h);
    GdkPixbuf *preview = longest > ANNOT_IMAGE_PREVIEW_MAX
        ? gdk_pixbuf_scale_simple(full, MAX(1, w * ANNOT_IMAGE_PREVIEW_MAX / longest),
                                  MAX(1, h * ANNOT_IMAGE_PREVIEW_MAX / longest), GDK_INTERP_BILINEAR)
        : (GdkPixbuf *)g_object_ref(full);
    g_object_unref(full);
    if (!preview) {
        g_set_error(error, GDK_PIXBUF_ERROR, GDK_PIXBUF_ERROR_INSUFFICIENT_MEMORY, "%s", _("Image too large"));
        g_bytes_unref(encoded);
        return NULL;
    }

    int pw = gdk_pixbuf_get_width(preview), ph = gdk_pixbuf_get_height(preview);
    int n = gdk_pixbuf_get_n_channels(preview), src_stride = gdk_pixbuf_get_rowstride(preview);
    gboolean alpha = gdk_pixbuf_get_has_alpha(preview);
    const guchar *src_pixels = gdk_pixbuf_read_pixels(preview);
    int stride = pw * 4;
    guchar *argb = (guchar *)g_malloc((gsize)stride * ph);
    for (int y = 0; y < ph; y++) {
        const guchar *src = src_pixels + (gsize)y * src_stride;
        guint32 *dst = (guint32 *)(argb + (gsize)y * stride);
        for (int x = 0; x < pw; x++, src += n) {
            guint32 a = alpha ? src[3] : 255;
            guint32 r = src[0] * a / 255, g = src[1] * a / 255, b = src[2] * a / 255;
            dst[x] = (a << 24) | (r << 16) | (g << 8) | b;
        }
    }
    g_object_unref(preview);
    return annot_image_new(encoded, argb, pw, ph, stride);
}

Stroke *deep_copy_strokes(GPtrArray *strokes, int *out_count) {
    int n = (int)strokes->len;
    Stroke *copy = g_new0(Stroke, n);
    for (int i = 0; i < n; i++) {
        Stroke *s = (Stroke *)g_ptr_array_index(strokes, i);
        copy[i] = *s;
        copy[i].pts = (AnnotPt *)g_memdup2(s->pts, sizeof(AnnotPt) * (guint)s->n_pts);
    }
    *out_count = n;
    return copy;
}

TextMarkup *deep_copy_text_markups(GPtrArray *text_markups, int *out_count) {
    int n = (int)text_markups->len;
    TextMarkup *copy = g_new0(TextMarkup, n);
    for (int i = 0; i < n; i++) {
        TextMarkup *m = (TextMarkup *)g_ptr_array_index(text_markups, i);
        copy[i] = *m;
        copy[i].quads = (double *)g_memdup2(m->quads, sizeof(double) * 4 * (guint)m->n_quads);
    }
    *out_count = n;
    return copy;
}

TextAnnot *deep_copy_text_annots(GPtrArray *text_annots, int *out_count) {
    int n = (int)text_annots->len;
    TextAnnot *copy = g_new0(TextAnnot, n);
    for (int i = 0; i < n; i++) {
        TextAnnot *t = (TextAnnot *)g_ptr_array_index(text_annots, i);
        copy[i] = *t;
        copy[i].contents = g_strdup(t->contents);
        copy[i].rich_contents = g_strdup(t->rich_contents);
        copy[i].link_uri = g_strdup(t->link_uri);
        copy[i].image = annot_image_ref(t->image);
    }
    *out_count = n;
    return copy;
}

FormFieldEdit *deep_copy_field_edits(GPtrArray *field_edits, int *out_count) {
    int n = (int)field_edits->len;
    FormFieldEdit *copy = g_new0(FormFieldEdit, n);
    for (int i = 0; i < n; i++) {
        FormFieldEdit *e = (FormFieldEdit *)g_ptr_array_index(field_edits, i);
        copy[i].page_no = e->page_no;
        copy[i].field_index = e->field_index;
        copy[i].value = g_strdup(e->value);
    }
    *out_count = n;
    return copy;
}

struct TabEditSnapshot {
    Stroke *strokes;
    int n_strokes;
    TextMarkup *text_markups;
    int n_text_markups;
    TextAnnot *text_annots;
    int n_text_annots;
    FormFieldEdit *field_edits;
    int n_field_edits;
    gboolean annot_dirty;
    gboolean form_dirty;

    WatermarkConfig *watermark;

    int *deleted_pdf_annots;
    int n_deleted_pdf_annots;
};

static TabEditSnapshot *tab_snapshot_create(Tab *tab) {
    TabEditSnapshot *s = g_new0(TabEditSnapshot, 1);
    s->strokes = deep_copy_strokes(tab->annots.strokes, &s->n_strokes);
    s->text_markups = deep_copy_text_markups(tab->annots.text_markups, &s->n_text_markups);
    s->text_annots = deep_copy_text_annots(tab->annots.text_annots, &s->n_text_annots);
    s->field_edits = deep_copy_field_edits(tab->forms.edits, &s->n_field_edits);
    s->annot_dirty = tab->annots.dirty;
    s->form_dirty = tab->forms.dirty;
    s->watermark = deep_copy_watermark(tab->watermark);
    s->n_deleted_pdf_annots = (int)tab->annots.deleted_pdf_annots->len;
    if (s->n_deleted_pdf_annots > 0)
        s->deleted_pdf_annots = (int *)g_memdup2(tab->annots.deleted_pdf_annots->data,
                                                 sizeof(int) * (guint)s->n_deleted_pdf_annots);
    return s;
}

static void tab_snapshot_free(TabEditSnapshot *s) {
    if (!s) return;
    if (s->strokes) {
        for (int i = 0; i < s->n_strokes; i++) g_free(s->strokes[i].pts);
        g_free(s->strokes);
    }
    if (s->text_markups) {
        for (int i = 0; i < s->n_text_markups; i++) g_free(s->text_markups[i].quads);
        g_free(s->text_markups);
    }
    if (s->text_annots) {
        for (int i = 0; i < s->n_text_annots; i++) {
            g_free(s->text_annots[i].contents);
            g_free(s->text_annots[i].rich_contents);
            annot_image_unref(s->text_annots[i].image);
        }
        g_free(s->text_annots);
    }
    if (s->field_edits) {
        for (int i = 0; i < s->n_field_edits; i++) g_free(s->field_edits[i].value);
        g_free(s->field_edits);
    }
    free_watermark(s->watermark);
    g_free(s->deleted_pdf_annots);
    g_free(s);
}

static void tab_snapshot_restore(Tab *tab, TabEditSnapshot *s) {
    if (!tab || !s) return;

    int hidden_before_n = 0;
    int *hidden_before = tab->buildHiddenAnnotList(&hidden_before_n);
    if (tab->annots.text_annot_editor) tab->closeTextAnnotEditor(FALSE);
    if (tab->forms.editor) tab->closeFieldEditor(FALSE);
    tab->clearAnnotSelection();

    tab->clearAllStrokes();
    for (guint i = 0; i < tab->forms.edits->len; i++) {
        free_field_edit((FormFieldEdit *)g_ptr_array_index(tab->forms.edits, i));
    }
    g_ptr_array_set_size(tab->forms.edits, 0);

    for (int i = 0; i < s->n_strokes; i++) {
        Stroke *copy = (Stroke *)g_memdup2(&s->strokes[i], sizeof(Stroke));
        copy->pts = (AnnotPt *)g_memdup2(s->strokes[i].pts, sizeof(AnnotPt) * (guint)s->strokes[i].n_pts);
        g_ptr_array_add(tab->annots.strokes, copy);
    }
    for (int i = 0; i < s->n_text_markups; i++) {
        TextMarkup *copy = (TextMarkup *)g_memdup2(&s->text_markups[i], sizeof(TextMarkup));
        copy->quads = (double *)g_memdup2(s->text_markups[i].quads, sizeof(double) * 4 * (guint)s->text_markups[i].n_quads);
        g_ptr_array_add(tab->annots.text_markups, copy);
    }
    for (int i = 0; i < s->n_text_annots; i++) {
        TextAnnot *copy = (TextAnnot *)g_memdup2(&s->text_annots[i], sizeof(TextAnnot));
        copy->contents = g_strdup(s->text_annots[i].contents);
        copy->rich_contents = g_strdup(s->text_annots[i].rich_contents);
        copy->link_uri = g_strdup(s->text_annots[i].link_uri);
        copy->image = annot_image_ref(s->text_annots[i].image);
        g_ptr_array_add(tab->annots.text_annots, copy);
    }
    for (int i = 0; i < s->n_field_edits; i++) {
        FormFieldEdit *copy = g_new0(FormFieldEdit, 1);
        copy->page_no = s->field_edits[i].page_no;
        copy->field_index = s->field_edits[i].field_index;
        copy->value = g_strdup(s->field_edits[i].value);
        g_ptr_array_add(tab->forms.edits, copy);
    }

    free_watermark(tab->watermark);
    tab->watermark = deep_copy_watermark(s->watermark);

    g_array_set_size(tab->annots.deleted_pdf_annots, 0);
    if (s->n_deleted_pdf_annots > 0)
        g_array_append_vals(tab->annots.deleted_pdf_annots, s->deleted_pdf_annots, (guint)s->n_deleted_pdf_annots);

    int hidden_after_n = 0;
    int *hidden_after = tab->buildHiddenAnnotList(&hidden_after_n);
    gboolean hidden_changed = hidden_before_n != hidden_after_n ||
        (hidden_after_n > 0 && memcmp(hidden_before, hidden_after, sizeof(int) * (size_t)hidden_after_n) != 0);
    g_free(hidden_before);
    g_free(hidden_after);
    if (hidden_changed) tab->invalidateAllPageRenders();

    tab->annots.dirty = s->annot_dirty;
    tab->forms.dirty = s->form_dirty;
    update_tab_dirty_marker(tab);
    if (tab->ui.drawing_area) gtk_widget_queue_draw(tab->ui.drawing_area);
}

#define MAX_UNDO_LEVELS 50

void Tab::pushUndoCheckpoint() {
    if (!undo_stack) undo_stack = g_ptr_array_new();
    if (!redo_stack) redo_stack = g_ptr_array_new();

    for (guint i = 0; i < redo_stack->len; i++) {
        tab_snapshot_free((TabEditSnapshot *)g_ptr_array_index(redo_stack, i));
    }
    g_ptr_array_set_size(redo_stack, 0);

    if (undo_stack->len >= MAX_UNDO_LEVELS) {
        TabEditSnapshot *oldest = (TabEditSnapshot *)g_ptr_array_index(undo_stack, 0);
        tab_snapshot_free(oldest);
        g_ptr_array_remove_index(undo_stack, 0);
    }

    TabEditSnapshot *snap = tab_snapshot_create(this);
    g_ptr_array_add(undo_stack, snap);
    if (app) toolbar_bars_sync(app);
}

gboolean Tab::undo() {

    if (annots.poly_building) { polyFinish(FALSE); return TRUE; }
    if (!undo_stack || undo_stack->len == 0) return FALSE;

    if (!redo_stack) redo_stack = g_ptr_array_new();
    TabEditSnapshot *curr = tab_snapshot_create(this);
    g_ptr_array_add(redo_stack, curr);

    guint last_idx = undo_stack->len - 1;
    TabEditSnapshot *prev = (TabEditSnapshot *)g_ptr_array_index(undo_stack, last_idx);
    g_ptr_array_remove_index(undo_stack, last_idx);

    tab_snapshot_restore(this, prev);
    tab_snapshot_free(prev);
    if (app) toolbar_bars_sync(app);
    LOG_UI("user interaction: undo executed, doc=%d, remaining undo=%d", doc_id, (int)undo_stack->len);
    return TRUE;
}

gboolean Tab::redo() {
    if (annots.poly_building) polyFinish(TRUE);
    if (!redo_stack || redo_stack->len == 0) return FALSE;

    if (!undo_stack) undo_stack = g_ptr_array_new();
    TabEditSnapshot *curr = tab_snapshot_create(this);
    g_ptr_array_add(undo_stack, curr);

    guint last_idx = redo_stack->len - 1;
    TabEditSnapshot *next = (TabEditSnapshot *)g_ptr_array_index(redo_stack, last_idx);
    g_ptr_array_remove_index(redo_stack, last_idx);

    tab_snapshot_restore(this, next);
    tab_snapshot_free(next);
    if (app) toolbar_bars_sync(app);
    LOG_UI("user interaction: redo executed, doc=%d, remaining redo=%d", doc_id, (int)redo_stack->len);
    return TRUE;
}

void Tab::clearUndoHistory() {
    if (undo_stack) {
        for (guint i = 0; i < undo_stack->len; i++) {
            tab_snapshot_free((TabEditSnapshot *)g_ptr_array_index(undo_stack, i));
        }
        g_ptr_array_set_size(undo_stack, 0);
    }
    if (redo_stack) {
        for (guint i = 0; i < redo_stack->len; i++) {
            tab_snapshot_free((TabEditSnapshot *)g_ptr_array_index(redo_stack, i));
        }
        g_ptr_array_set_size(redo_stack, 0);
    }
    if (app) toolbar_bars_sync(app);
}

void Tab::clearAllStrokes() {
    for (guint i = 0; i < annots.strokes->len; i++) free_stroke((Stroke *)g_ptr_array_index(annots.strokes, i));
    g_ptr_array_set_size(annots.strokes, 0);
    if (annots.text_annot_editor) closeTextAnnotEditor(FALSE);
    for (guint i = 0; i < annots.text_markups->len; i++) free_text_markup((TextMarkup *)g_ptr_array_index(annots.text_markups, i));
    g_ptr_array_set_size(annots.text_markups, 0);
    for (guint i = 0; i < annots.text_annots->len; i++) free_text_annot((TextAnnot *)g_ptr_array_index(annots.text_annots, i));
    g_ptr_array_set_size(annots.text_annots, 0);
}

void Tab::clearAnnotsForReopen() {
    if (annots.text_annot_editor) closeTextAnnotEditor(FALSE);
    for (guint i = 0; i < annots.strokes->len; i++) free_stroke((Stroke *)g_ptr_array_index(annots.strokes, i));
    g_ptr_array_set_size(annots.strokes, 0);
    for (guint i = 0; i < annots.text_markups->len; i++) free_text_markup((TextMarkup *)g_ptr_array_index(annots.text_markups, i));
    g_ptr_array_set_size(annots.text_markups, 0);
    for (guint i = 0; i < annots.text_annots->len; i++) free_text_annot((TextAnnot *)g_ptr_array_index(annots.text_annots, i));
    g_ptr_array_set_size(annots.text_annots, 0);
    g_array_set_size(annots.deleted_pdf_annots, 0);
    g_array_set_size(annots.skew_quads, 0);
    g_array_set_size(annots.flatten_file_objs, 0);
    clearAnnotSelection();

    clearUndoHistory();
}

void Tab::recordDeletedPdfAnnot(int obj_num) {
    if (obj_num <= 0) return;
    for (guint i = 0; i < annots.deleted_pdf_annots->len; i++)
        if (g_array_index(annots.deleted_pdf_annots, int, i) == obj_num) return;
    g_array_append_val(annots.deleted_pdf_annots, obj_num);
}

int *Tab::buildHiddenAnnotList(int *out_count) {
    *out_count = 0;

    GArray *out = NULL;
    #define PDFVIEWER_HIDE_OBJ(num)                                            \
        do {                                                                   \
            int hide_num_ = (num);                                             \
            if (hide_num_ > 0) {                                               \
                if (!out) out = g_array_new(FALSE, FALSE, sizeof(int));        \
                gboolean seen_ = FALSE;                                        \
                for (guint hi_ = 0; hi_ < out->len && !seen_; hi_++)           \
                    seen_ = g_array_index(out, int, hi_) == hide_num_;         \
                if (!seen_) g_array_append_val(out, hide_num_);                \
            }                                                                  \
        } while (0)

    for (guint i = 0; i < annots.strokes->len; i++) {
        Stroke *st = (Stroke *)g_ptr_array_index(annots.strokes, i);
        if (st->from_pdf && st->dirty) PDFVIEWER_HIDE_OBJ(st->pdf_obj_num);
    }
    for (guint i = 0; i < annots.text_markups->len; i++) {
        TextMarkup *m = (TextMarkup *)g_ptr_array_index(annots.text_markups, i);
        if (m->from_pdf && m->dirty) PDFVIEWER_HIDE_OBJ(m->pdf_obj_num);
    }
    for (guint i = 0; i < annots.text_annots->len; i++) {
        TextAnnot *t = (TextAnnot *)g_ptr_array_index(annots.text_annots, i);
        if (t->from_pdf && t->dirty) PDFVIEWER_HIDE_OBJ(t->pdf_obj_num);
    }
    for (guint i = 0; i < annots.deleted_pdf_annots->len; i++)
        PDFVIEWER_HIDE_OBJ(g_array_index(annots.deleted_pdf_annots, int, i));
    #undef PDFVIEWER_HIDE_OBJ

    if (!out) return NULL;
    *out_count = (int)out->len;
    return (int *)g_array_free(out, FALSE);
}

static void mark_from_pdf_dirty(Tab *tab, gboolean *dirty_flag, gboolean from_pdf, int page_no) {
    if (!from_pdf || *dirty_flag) return;
    *dirty_flag = TRUE;
    tab->invalidatePageRender(page_no);
}

void Tab::clearFlattenedAnnotations() {
    clearAllStrokes();

    g_array_set_size(annots.deleted_pdf_annots, 0);
    free_watermark(watermark);
    watermark = NULL;
    clearAnnotSelection();
    clearUndoHistory();
    annots.dirty = FALSE;
    update_tab_dirty_marker(this);
    if (ui.drawing_area) gtk_widget_queue_draw(ui.drawing_area);
}

static_assert(std::is_trivially_copyable<TabFields>::value && std::is_standard_layout<TabFields>::value,
              "TabFields must stay clearable with memset: no non-trivial C++ members");

Tab::Tab(App *app_, const char *path_) {
    memset((void *)static_cast<TabFields *>(this), 0, sizeof(TabFields));
    app = app_;
    doc_id = app_->next_doc_id++;
    path = g_strdup(path_);
    zoom = 1.5f;
    search.cur_hit_page = -1;
    sel.page = -1;
    sel.end_page = -1;
    click_field_page = -1; click_field_index = -1;
    click_text_annot_index = -1;
    annot_select.kind = SEL_ANNOT_NONE; annot_select.index = -1; annot_select.active_handle = -1;
    hover_field_page = -1; hover_field_index = -1;
    forms.editor_page = -1; forms.editor_index = -1;
    forms.focused_page = -1; forms.focused_index = -1;
    forms.js_error_page = -1; forms.js_error_index = -1;
    sigs.focus = -1;
    layout.auto_fit_width = TRUE;
    layout.continuous_mode = app_->open_continuous;
    protected_mode = app_->protected_mode_default;
    annots.erasing = FALSE; annots.erase_pushed_undo = FALSE; annots.erase_page = -1;
    annots.strokes = g_ptr_array_new();
    annots.text_markups = g_ptr_array_new();
    annots.text_annots = g_ptr_array_new();
    annots.text_annot_editor_index = -1;
    ui.gl_3d_widgets = g_ptr_array_new();
    forms.edits = g_ptr_array_new();
    undo_stack = g_ptr_array_new();
    redo_stack = g_ptr_array_new();
    annots.deleted_pdf_annots = g_array_new(FALSE, FALSE, sizeof(int));
    annots.skew_quads = g_array_new(FALSE, FALSE, sizeof(MarkupSkewQuad));
    annots.flatten_file_objs = g_array_new(FALSE, FALSE, sizeof(int));
    annots.color[0] = ANNOT_PALETTE[0].r;
    annots.color[1] = ANNOT_PALETTE[0].g;
    annots.color[2] = ANNOT_PALETTE[0].b;
    annots.markup_width_idx = MARKUP_WIDTH_DEFAULT_IDX;
}

Tab::~Tab() {
    if (layout.resize_debounce_id) g_source_remove(layout.resize_debounce_id);
    if (cover.hint_timer) g_source_remove(cover.hint_timer);
    if (ctrl_zoom_settle_id) g_source_remove(ctrl_zoom_settle_id);
    if (redraw_settle_id) g_source_remove(redraw_settle_id);
    if (pan.tick_id && ui.scrolled) gtk_widget_remove_tick_callback(ui.scrolled, pan.tick_id);
    if (layout.width_tick_id && ui.scrolled) gtk_widget_remove_tick_callback(ui.scrolled, layout.width_tick_id);

    if (ui.scrolled) g_object_remove_weak_pointer(G_OBJECT(ui.scrolled), (gpointer *)&ui.scrolled);
    if (cover.bin) {
        undercover_bin_forget_tab(cover.bin);
        g_object_remove_weak_pointer(G_OBJECT(cover.bin), (gpointer *)&cover.bin);
    }
    freePages();
    tab_watch_stop(this);
    g_free(path);
    g_free(pending_dest_uri);
    g_free(repair.error);
    cli_options_free(cli_view);
    g_free(search.needle);
    stopSelAutoscroll();

    if (sel.range && sel.range->done > 0 && ui.scrolled && app->sel_progress_on && app->loading_doc_id < 0) {
        gtk_widget_set_visible(app->loading_label, FALSE);
        app->sel_progress_on = FALSE;
    }
    freeSelRange();
    for (int i = 0; i < sel.pq_count; i++) g_free(sel.pq[i].quads);
    g_free(sel.pq);
    freeAnnotDragSnapshot();
    g_free(annot_select.refs);
    annot_select.refs = nullptr;
    annot_select.n = annot_select.cap = 0;
    clearUndoHistory();
    g_ptr_array_free(undo_stack, TRUE);
    undo_stack = nullptr;
    g_ptr_array_free(redo_stack, TRUE);
    redo_stack = nullptr;
    clearAllStrokes();
    g_ptr_array_free(annots.strokes, TRUE);
    g_ptr_array_free(annots.text_markups, TRUE);
    g_ptr_array_free(annots.text_annots, TRUE);
    g_ptr_array_free(ui.gl_3d_widgets, TRUE);
    g_ptr_array_free(forms.edits, TRUE);
    g_array_free(annots.deleted_pdf_annots, TRUE);
    g_array_free(annots.skew_quads, TRUE);
    g_free(annot_link_hit.url);
    g_array_free(annots.flatten_file_objs, TRUE);
    free_watermark(watermark);
#ifdef PDFVIEWER_WITH_ORGANIZE
    organize_state_free(organize);
    organize = nullptr;
    organize_ops_tab_closed(app);
#endif
}

double point_to_segment_dist(double px, double py, double ax, double ay, double bx, double by) {
    double dx = bx - ax, dy = by - ay;
    double len2 = dx * dx + dy * dy;
    double t = len2 > 0 ? ((px - ax) * dx + (py - ay) * dy) / len2 : 0;
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    double cx = ax + t * dx, cy = ay + t * dy;
    double ex = px - cx, ey = py - cy;
    return sqrt(ex * ex + ey * ey);
}

static double stroke_hit_distance(const Stroke *s, double px, double py) {
    double best = 1e9;

    double half_w = s->cloud > 0 ? cloud_radius(s->width_pt, s->cloud) : s->width_pt / 2.0;
    double test_px = px, test_py = py;
    if (fabs(s->rotation) > 0.001f && s->n_pts > 0) {
        double minx = s->pts[0].x, maxx = s->pts[0].x, miny = s->pts[0].y, maxy = s->pts[0].y;
        for (int k = 1; k < s->n_pts; k++) {
            minx = fmin(minx, s->pts[k].x); maxx = fmax(maxx, s->pts[k].x);
            miny = fmin(miny, s->pts[k].y); maxy = fmax(maxy, s->pts[k].y);
        }
        double scx = (minx + maxx) / 2.0, scy = (miny + maxy) / 2.0;
        double cos_neg = cos(-s->rotation), sin_neg = sin(-s->rotation);
        double rx = px - scx, ry = py - scy;
        test_px = scx + rx * cos_neg - ry * sin_neg;
        test_py = scy + rx * sin_neg + ry * cos_neg;
    }

    if (s->shape == ANNOT_SHAPE_RECT && s->n_pts >= 2) {
        double x0 = fmin(s->pts[0].x, s->pts[1].x), x1 = fmax(s->pts[0].x, s->pts[1].x);
        double y0 = fmin(s->pts[0].y, s->pts[1].y), y1 = fmax(s->pts[0].y, s->pts[1].y);
        double corners[4][2] = { {x0,y0}, {x1,y0}, {x1,y1}, {x0,y1} };
        for (int e = 0; e < 4; e++) {
            double d = point_to_segment_dist(test_px, test_py, corners[e][0], corners[e][1],
                corners[(e + 1) % 4][0], corners[(e + 1) % 4][1]) - half_w;
            if (d < 0) d = 0;
            if (d < best) best = d;
        }
        return best;
    }

    for (int k = 0; k + 1 < s->n_pts; k++) {
        double d = point_to_segment_dist(test_px, test_py, s->pts[k].x, s->pts[k].y,
                                          s->pts[k + 1].x, s->pts[k + 1].y) - half_w;
        if (d < 0) d = 0;
        if (d < best) best = d;
    }

    if (s->shape == ANNOT_SHAPE_POLYGON && s->n_pts >= 3) {
        double d = point_to_segment_dist(test_px, test_py, s->pts[s->n_pts - 1].x, s->pts[s->n_pts - 1].y,
                                          s->pts[0].x, s->pts[0].y) - half_w;
        if (d < 0) d = 0;
        if (d < best) best = d;
    }
    return best;
}

static const double STROKE_HIT_TOLERANCE_PT = 6.0;

int Tab::findStrokeAt(int page_no, double px, double py) {
    int best = -1;
    double best_dist = STROKE_HIT_TOLERANCE_PT;
    for (guint i = 0; i < annots.strokes->len; i++) {
        Stroke *s = (Stroke *)g_ptr_array_index(annots.strokes, i);
        if (s->page_no != page_no) continue;
        double d = stroke_hit_distance(s, px, py);
        if (d < best_dist) { best_dist = d; best = (int)i; }
    }
    return best;
}

static gboolean point_in_rect(double px, double py, double x0, double y0, double x1, double y1) {
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
    return px >= x0 && px <= x1 && py >= y0 && py <= y1;
}

#define MARKUP_MIN_SLIVER_PT 1.0

static int subtract_cuts(const double *quads, int n, const double *cuts, int n_cuts, double min_frac,
                         double **out, gboolean *changed, std::vector<int> *breaks = nullptr) {
    const double EPS = 1e-6;
    std::vector<double> res;
    gboolean gap = FALSE;
    *changed = FALSE;
    for (int q = 0; q < n; q++) {
        const double *r = &quads[q * 4];
        double qx0 = fmin(r[0], r[2]), qx1 = fmax(r[0], r[2]);
        double qy0 = fmin(r[1], r[3]), qy1 = fmax(r[1], r[3]);
        std::vector<std::pair<double, double>> pieces = { { qx0, qx1 } };
        gboolean cut_here = FALSE;
        for (int c = 0; c < n_cuts; c++) {
            const double *k = &cuts[c * 4];
            double cy0 = fmin(k[1], k[3]), cy1 = fmax(k[1], k[3]);
            double ov = fmin(qy1, cy1) - fmax(qy0, cy0);
            double h = fmin(qy1 - qy0, cy1 - cy0);
            if (ov <= 0 || h <= 0 || ov / h < min_frac) continue;
            double cx0 = fmin(k[0], k[2]), cx1 = fmax(k[0], k[2]);
            std::vector<std::pair<double, double>> next;
            for (auto &pc : pieces) {
                if (cx1 <= pc.first || cx0 >= pc.second) { next.push_back(pc); continue; }
                cut_here = TRUE;
                if (cx0 > pc.first) next.push_back({ pc.first, cx0 });
                if (cx1 < pc.second) next.push_back({ cx1, pc.second });
            }
            pieces.swap(next);
        }
        if (cut_here) *changed = TRUE;
        gboolean kept_any = FALSE;
        for (auto &pc : pieces) {
            if (cut_here && pc.second - pc.first < MARKUP_MIN_SLIVER_PT) continue;
            if (pc.first > qx0 + EPS) gap = TRUE;
            if (gap && !res.empty() && breaks) breaks->push_back((int)(res.size() / 4));
            gap = FALSE;
            res.push_back(pc.first); res.push_back(qy0); res.push_back(pc.second); res.push_back(qy1);
            if (pc.second < qx1 - EPS) gap = TRUE;
            kept_any = TRUE;
        }
        if (!kept_any) gap = TRUE;
    }
    int count = (int)(res.size() / 4);
    *out = count > 0 ? (double *)g_memdup2(res.data(), sizeof(double) * res.size()) : NULL;
    return count;
}

static double *inflate_rects(const double *rects, int n, double pad) {
    double *o = (double *)g_memdup2(rects, sizeof(double) * 4 * (guint)n);
    for (int i = 0; i < n; i++) {
        double *r = &o[i * 4];
        double lo = fmin(r[0], r[2]) - pad, hi = fmax(r[0], r[2]) + pad;
        r[0] = lo; r[2] = hi;
    }
    return o;
}

static gboolean markup_cut_changes(const TextMarkup *m, const double *cuts, int n_cuts, double min_frac) {
    double *left = NULL; gboolean changed = FALSE;
    subtract_cuts(m->quads, m->n_quads, cuts, n_cuts, min_frac, &left, &changed);
    g_free(left);
    return changed;
}

int Tab::cutTextMarkups(int page_no, const double *cuts, int n_cuts, double min_frac, int only_kind,
                        gboolean *undo_pushed) {
    gboolean local_pushed = FALSE;
    if (!undo_pushed) undo_pushed = &local_pushed;
    int changed_count = 0;
    for (guint i = annots.text_markups->len; i > 0; i--) {
        TextMarkup *m = (TextMarkup *)g_ptr_array_index(annots.text_markups, i - 1);
        if (m->page_no != page_no) continue;
        if (only_kind >= 0 && (int)m->kind != only_kind) continue;
        double *left = NULL; gboolean changed = FALSE;
        std::vector<int> breaks;
        int n = subtract_cuts(m->quads, m->n_quads, cuts, n_cuts, min_frac, &left, &changed, &breaks);
        if (!changed) { g_free(left); continue; }
        if (!*undo_pushed) { pushUndoCheckpoint(); *undo_pushed = TRUE; }
        changed_count++;
        if (n == 0) { removeTextMarkupAt(i - 1); continue; }

        breaks.push_back(n);
        int first_end = breaks[0];
        for (size_t b = 0; b + 1 < breaks.size(); b++) {
            int from = breaks[b], to = breaks[b + 1];
            TextMarkup *part = g_new0(TextMarkup, 1);
            part->page_no = m->page_no;
            part->kind = m->kind;
            part->color[0] = m->color[0]; part->color[1] = m->color[1]; part->color[2] = m->color[2];
            part->width_pt = m->width_pt;
            part->n_quads = to - from;
            part->quads = (double *)g_memdup2(left + 4 * from, sizeof(double) * 4 * (guint)(to - from));
            g_ptr_array_add(annots.text_markups, part);
        }
        g_free(m->quads);
        m->quads = left;
        m->n_quads = first_end;
        mark_from_pdf_dirty(this, &m->dirty, m->from_pdf, m->page_no);
    }
    if (changed_count > 0) {
        annots.dirty = TRUE;
        update_tab_dirty_marker(this);
        invalidatePageRender(page_no);
        if (ui.drawing_area) gtk_widget_queue_draw(ui.drawing_area);
    }
    return changed_count;
}

static gboolean same_markup_style(const TextMarkup *m, TextMarkupKind kind, const double *color, double width_pt) {
    return m->kind == kind
        && fabs(m->color[0] - color[0]) < 1e-3 && fabs(m->color[1] - color[1]) < 1e-3
        && fabs(m->color[2] - color[2]) < 1e-3
        && (kind == TEXT_MARKUP_HIGHLIGHT || fabs(m->width_pt - width_pt) < 1e-3);
}

void Tab::addTextMarkupFromSelection(TextMarkupKind kind) {
    runSelAction(SEL_ACTION_MARKUP, (int)kind);
}

void Tab::runSelAction(int action, int kind) {
    if (!hasTextSelection()) return;
    int p0, p1; double x0, y0, x1, y1;
    selOrdered(&p0, &x0, &y0, &p1, &x1, &y1);
    if (selAllPagesReady()) {
        std::vector<int> pg, cnt;
        std::vector<double> q;
        for (int p = p0; p <= p1; p++) {
            int n = 0;
            const double *qq = selQuadsForPage(p, &n);
            if (n <= 0) continue;
            pg.push_back(p);
            cnt.push_back(n);
            q.insert(q.end(), qq, qq + 4 * n);
        }
        applySelAction(action, kind, (int)pg.size(), pg.data(), cnt.data(), q.data());
        return;
    }
    startSelRange(FALSE, action, kind);
}

void Tab::applySelAction(int action, int kind_i, int n_pages, const int *pages_in, const int *counts, const double *all_quads) {
    if (n_pages <= 0) return;

    std::vector<const double *> pq(n_pages);
    for (int i = 0, off = 0; i < n_pages; i++) { pq[i] = all_quads + 4 * off; off += counts[i]; }

    if (action == SEL_ACTION_CLEAR_FORMAT) {

        gboolean undo_pushed = FALSE;
        int n = 0;
        for (int i = 0; i < n_pages; i++)
            n += cutTextMarkups(pages_in[i], pq[i], counts[i], 0.5, -1, &undo_pushed);
        if (n > 0) {
            LOG_UI("user interaction: clear text markup formatting over selection, %d markups, %d pages, doc=%d",
                   n, n_pages, doc_id);
            gtk_widget_queue_draw(ui.drawing_area);
        }
        return;
    }
    if (action != SEL_ACTION_MARKUP) return;

    TextMarkupKind kind = (TextMarkupKind)kind_i;
    int width_idx = (annots.markup_width_idx >= 0 && annots.markup_width_idx < MARKUP_WIDTHS_N)
        ? annots.markup_width_idx : MARKUP_WIDTH_DEFAULT_IDX;
    double width_pt = MARKUP_WIDTHS[width_idx];
    gboolean undo_pushed = FALSE;

    gboolean all_covered = TRUE;
    for (int pi = 0; pi < n_pages && all_covered; pi++) {
        std::vector<double> covered;
        for (guint i = 0; i < annots.text_markups->len; i++) {
            TextMarkup *m = (TextMarkup *)g_ptr_array_index(annots.text_markups, i);
            if (m->page_no != pages_in[pi] || !same_markup_style(m, kind, annots.color, width_pt)) continue;
            covered.insert(covered.end(), m->quads, m->quads + 4 * m->n_quads);
        }
        if (covered.empty()) { all_covered = FALSE; break; }
        double *rest = NULL; gboolean chg = FALSE;
        int n_rest = subtract_cuts(pq[pi], counts[pi], covered.data(), (int)(covered.size() / 4), 0.5, &rest, &chg);
        g_free(rest);
        if (!(chg && n_rest == 0)) all_covered = FALSE;
    }
    if (all_covered) {
        [[maybe_unused]] int n = 0;
        for (int pi = 0; pi < n_pages; pi++)
            n += cutTextMarkups(pages_in[pi], pq[pi], counts[pi], 0.5, kind, &undo_pushed);
        LOG_UI("user interaction: text markup toggled off, kind=%d, %d pages from %d, %d markups, doc=%d",
               kind, n_pages, pages_in[0], n, doc_id);
        gtk_widget_queue_draw(ui.drawing_area);
        return;
    }

    pushUndoCheckpoint();
    undo_pushed = TRUE;

    for (int pi = 0; pi < n_pages; pi++) {
        int page_no = pages_in[pi];
        const double *sq = pq[pi];
        int sn = counts[pi];

        std::vector<double> quads(sq, sq + 4 * sn);
        double *near_sel = inflate_rects(sq, sn, 1.5);
        for (guint i = annots.text_markups->len; i > 0; i--) {
            TextMarkup *m = (TextMarkup *)g_ptr_array_index(annots.text_markups, i - 1);
            if (m->page_no != page_no || !same_markup_style(m, kind, annots.color, width_pt)) continue;
            if (!markup_cut_changes(m, near_sel, sn, 0.5)) continue;
            double *left = NULL; gboolean chg = FALSE;
            int n_left = subtract_cuts(m->quads, m->n_quads, sq, sn, 0.5, &left, &chg);
            if (n_left > 0) quads.insert(quads.end(), left, left + 4 * n_left);
            g_free(left);
            removeTextMarkupAt(i - 1);
        }
        g_free(near_sel);

        cutTextMarkups(page_no, sq, sn, 0.5, kind, &undo_pushed);

        TextMarkup *m = g_new0(TextMarkup, 1);
        m->page_no = page_no;
        m->kind = kind;
        m->color[0] = annots.color[0];
        m->color[1] = annots.color[1];
        m->color[2] = annots.color[2];
        m->width_pt = width_pt;
        m->n_quads = (int)(quads.size() / 4);
        m->quads = (double *)g_memdup2(quads.data(), sizeof(double) * quads.size());
        g_ptr_array_add(annots.text_markups, m);
        LOG_UI("user interaction: text markup added, kind=%d, page=%d, doc=%d, %d line-rects, %gpt",
               kind, page_no, doc_id, m->n_quads, m->width_pt);
    }
    annots.dirty = TRUE;
    update_tab_dirty_marker(this);
    gtk_widget_queue_draw(ui.drawing_area);
}

void Tab::addTextMarkupKindOver(guint idx, TextMarkupKind kind) {
    if (idx >= annots.text_markups->len) return;
    TextMarkup *old = (TextMarkup *)g_ptr_array_index(annots.text_markups, idx);
    if (old->kind == kind) return;
    pushUndoCheckpoint();
    gboolean undo_pushed = TRUE;
    int page = old->page_no, n = old->n_quads;
    double *quads = (double *)g_memdup2(old->quads, sizeof(double) * 4 * (guint)n);

    double color[3] = { annots.color[0], annots.color[1], annots.color[2] };
    int width_idx = (annots.markup_width_idx >= 0 && annots.markup_width_idx < MARKUP_WIDTHS_N)
        ? annots.markup_width_idx : MARKUP_WIDTH_DEFAULT_IDX;
    double width_pt = MARKUP_WIDTHS[width_idx];
    cutTextMarkups(page, quads, n, 0.5, kind, &undo_pushed);
    TextMarkup *m = g_new0(TextMarkup, 1);
    m->page_no = page;
    m->kind = kind;
    m->color[0] = color[0]; m->color[1] = color[1]; m->color[2] = color[2];
    m->width_pt = width_pt;
    m->n_quads = n;
    m->quads = quads;
    g_ptr_array_add(annots.text_markups, m);
    annots.dirty = TRUE;
    update_tab_dirty_marker(this);
    LOG_UI("user interaction: text markup kind=%d added over existing markup, page=%d, doc=%d", kind, page, doc_id);
    gtk_widget_queue_draw(ui.drawing_area);
}

int Tab::findTextMarkupAt(int page_no, double px, double py) {
    for (guint i = 0; i < annots.text_markups->len; i++) {
        TextMarkup *m = (TextMarkup *)g_ptr_array_index(annots.text_markups, i);
        if (m->page_no != page_no) continue;
        for (int q = 0; q < m->n_quads; q++) {
            double *r = &m->quads[q * 4];
            if (point_in_rect(px, py, r[0], r[1], r[2], r[3])) return (int)i;
        }
    }
    return -1;
}

void Tab::removeTextMarkupAt(guint idx) {
    TextMarkup *m = (TextMarkup *)g_ptr_array_index(annots.text_markups, idx);
    int obj_num = m->from_pdf ? m->pdf_obj_num : 0;
    int page = m->page_no;
    g_ptr_array_remove_index(annots.text_markups, idx);
    free_text_markup(m);
    if (obj_num > 0) {

        recordDeletedPdfAnnot(obj_num);
        invalidatePageRender(page);
    }
    annots.dirty = TRUE;
    update_tab_dirty_marker(this);
}

static guint collect_formatting_markups(Tab *tab, int page_no, double px, double py, GArray *out) {
    gboolean by_selection = tab->hasTextSelection();
    guint found = 0;
    for (guint i = 0; i < tab->annots.text_markups->len; i++) {
        TextMarkup *m = (TextMarkup *)g_ptr_array_index(tab->annots.text_markups, i);

        int sel_n = 0;
        const double *sel_q = by_selection ? tab->selQuadsForPage(m->page_no, &sel_n) : NULL;
        if (by_selection ? sel_n <= 0 : m->page_no != page_no) continue;
        gboolean hit = FALSE;
        for (int q = 0; q < m->n_quads && !hit; q++) {
            const double *r = &m->quads[q * 4];
            if (by_selection) {

                hit = markup_cut_changes(m, sel_q, sel_n, 0.5);
                break;
            } else {
                hit = point_in_rect(px, py, r[0], r[1], r[2], r[3]);
            }
        }
        if (!hit) continue;
        found++;
        if (out) g_array_append_val(out, i);
    }
    return found;
}

gboolean Tab::hasTextMarkupFormatting(int page_no, double px, double py) {
    return collect_formatting_markups(this, page_no, px, py, NULL) > 0;
}

int Tab::clearTextMarkupFormatting(int page_no, double px, double py) {
    if (hasTextSelection()) {

        runSelAction(SEL_ACTION_CLEAR_FORMAT, 0);
        return 0;
    }
    GArray *idx = g_array_new(FALSE, FALSE, sizeof(guint));
    collect_formatting_markups(this, page_no, px, py, idx);
    if (idx->len > 0) pushUndoCheckpoint();
    for (int k = (int)idx->len - 1; k >= 0; k--)
        removeTextMarkupAt(g_array_index(idx, guint, k));
    int removed = (int)idx->len;
    g_array_free(idx, TRUE);
    if (removed > 0) {
        LOG_UI("user interaction: clear text markup formatting, %d removed, page=%d, doc=%d",
               removed, page_no, doc_id);
        gtk_widget_queue_draw(ui.drawing_area);
    }
    return removed;
}

static gboolean text_annot_contains(const TextAnnot *t, double px, double py) {
    double test_px = px, test_py = py;
    if (fabs(t->rotation) > 0.001f) {
        double cx = (t->x0 + t->x1) / 2.0, cy = (t->y0 + t->y1) / 2.0;
        double cos_neg = cos(-t->rotation), sin_neg = sin(-t->rotation);
        double rx = px - cx, ry = py - cy;
        test_px = cx + rx * cos_neg - ry * sin_neg;
        test_py = cy + rx * sin_neg + ry * cos_neg;
    }
    return point_in_rect(test_px, test_py, t->x0, t->y0, t->x1, t->y1);
}

int Tab::findTextAnnotAt(int page_no, double px, double py) {
    for (guint i = 0; i < annots.text_annots->len; i++) {
        TextAnnot *t = (TextAnnot *)g_ptr_array_index(annots.text_annots, i);
        if (t->page_no != page_no) continue;
        if (text_annot_contains(t, px, py)) return (int)i;
    }
    return -1;
}

void Tab::removeTextAnnotAt(guint idx) {
    if (annots.text_annot_editor && annots.text_annot_editor_index == (int)idx) closeTextAnnotEditor(FALSE);
    TextAnnot *t = (TextAnnot *)g_ptr_array_index(annots.text_annots, idx);
    int obj_num = t->from_pdf ? t->pdf_obj_num : 0;
    int page = t->page_no;
    g_ptr_array_remove_index(annots.text_annots, idx);
    free_text_annot(t);
    annotSelectionRemoved(SEL_ANNOT_TEXT_ANNOT, (int)idx);
    if (obj_num > 0) {
        recordDeletedPdfAnnot(obj_num);
        invalidatePageRender(page);
    }
    annots.dirty = TRUE;
    update_tab_dirty_marker(this);
}

void Tab::removeStrokeAt(guint idx) {
    Stroke *s = (Stroke *)g_ptr_array_index(annots.strokes, idx);
    int obj_num = s->from_pdf ? s->pdf_obj_num : 0;
    int page = s->page_no;
    g_ptr_array_remove_index(annots.strokes, idx);
    free_stroke(s);
    annotSelectionRemoved(SEL_ANNOT_STROKE, (int)idx);
    if (obj_num > 0) {
        recordDeletedPdfAnnot(obj_num);

        for (guint i = annots.strokes->len; i > 0; i--) {
            Stroke *sib = (Stroke *)g_ptr_array_index(annots.strokes, i - 1);
            if (!sib->from_pdf || sib->pdf_obj_num != obj_num) continue;
            g_ptr_array_remove_index(annots.strokes, i - 1);
            free_stroke(sib);
            annotSelectionRemoved(SEL_ANNOT_STROKE, (int)(i - 1));
        }
        invalidatePageRender(page);
    }
    annots.dirty = TRUE;
    update_tab_dirty_marker(this);
}

int Tab::findAnyAnnotAt(int page_no, double px, double py, SelectedAnnotKind *out_kind) {
    int idx = findTextAnnotAt(page_no, px, py);
    if (idx >= 0) { *out_kind = SEL_ANNOT_TEXT_ANNOT; return idx; }

    idx = findStrokeAt(page_no, px, py);
    if (idx >= 0) { *out_kind = SEL_ANNOT_STROKE; return idx; }
    *out_kind = SEL_ANNOT_NONE;
    return -1;
}

gboolean Tab::selectedAnnotBBoxOrFalse(double *x0, double *y0, double *x1, double *y1, int *page_no) {
    switch (annot_select.kind) {
        case SEL_ANNOT_STROKE: {
            if ((guint)annot_select.index >= annots.strokes->len) return FALSE;
            Stroke *s = (Stroke *)g_ptr_array_index(annots.strokes, annot_select.index);
            *page_no = s->page_no;
            double minx = s->pts[0].x, maxx = s->pts[0].x, miny = s->pts[0].y, maxy = s->pts[0].y;
            for (int i = 1; i < s->n_pts; i++) {
                minx = fmin(minx, s->pts[i].x); maxx = fmax(maxx, s->pts[i].x);
                miny = fmin(miny, s->pts[i].y); maxy = fmax(maxy, s->pts[i].y);
            }
            *x0 = minx; *y0 = miny; *x1 = maxx; *y1 = maxy;
            return TRUE;
        }
        case SEL_ANNOT_TEXT_ANNOT: {
            if ((guint)annot_select.index >= annots.text_annots->len) return FALSE;
            TextAnnot *t = (TextAnnot *)g_ptr_array_index(annots.text_annots, annot_select.index);
            *page_no = t->page_no;
            *x0 = t->x0; *y0 = t->y0; *x1 = t->x1; *y1 = t->y1;
            return TRUE;
        }
        default:
            return FALSE;
    }
}

void Tab::clearAnnotSelection() {
    annot_select.kind = SEL_ANNOT_NONE;
    annot_select.index = -1;
    annot_select.n = 0;
    annot_select.group_press_on_member = FALSE;
    annot_select.group_applied_dx = annot_select.group_applied_dy = 0.0;
    annot_select.marquee_active = FALSE;
    annot_select.active_handle = -1;
    annot_select.dragging = FALSE;
    freeAnnotDragSnapshot();
    if (ui.drawing_area) gtk_widget_queue_draw(ui.drawing_area);
}

static void annot_sel_reserve(Tab *tab, int need) {
    if (tab->annot_select.cap >= need) return;
    int cap = tab->annot_select.cap > 0 ? tab->annot_select.cap : 8;
    while (cap < need) cap *= 2;
    tab->annot_select.refs = g_renew(AnnotRef, tab->annot_select.refs, cap);
    tab->annot_select.cap = cap;
}

static void annot_sel_sync_primary(Tab *tab) {
    if (tab->annot_select.kind == SEL_ANNOT_NONE || tab->annot_select.index < 0) {
        tab->annot_select.n = 0;
        return;
    }
    if (annot_refs_find(tab->annot_select.refs, tab->annot_select.n, (int)tab->annot_select.kind, tab->annot_select.index) >= 0)
        return;
    annot_sel_reserve(tab, 1);
    tab->annot_select.refs[0].kind = (int)tab->annot_select.kind;
    tab->annot_select.refs[0].index = tab->annot_select.index;
    tab->annot_select.n = 1;
}

int Tab::selectedAnnotCount() {
    annot_sel_sync_primary(this);
    return annot_select.n;
}

gboolean Tab::selectionHasKind(SelectedAnnotKind kind) {
    annot_sel_sync_primary(this);
    for (int i = 0; i < annot_select.n; i++)
        if (annot_select.refs[i].kind == (int)kind) return TRUE;
    return FALSE;
}

gboolean Tab::isAnnotSelected(SelectedAnnotKind kind, int index) {
    annot_sel_sync_primary(this);
    return annot_refs_find(annot_select.refs, annot_select.n, (int)kind, index) >= 0;
}

void Tab::selectAnnotOnly(SelectedAnnotKind kind, int index) {
    if (kind == SEL_ANNOT_NONE || index < 0) {
        annot_select.kind = SEL_ANNOT_NONE;
        annot_select.index = -1;
        annot_select.n = 0;
        return;
    }
    annot_sel_reserve(this, 1);
    annot_select.refs[0].kind = (int)kind;
    annot_select.refs[0].index = index;
    annot_select.n = 1;
    annot_select.kind = kind;
    annot_select.index = index;
}

int Tab::annotPageOf(SelectedAnnotKind kind, int index) {
    if (index < 0) return -1;
    switch (kind) {
        case SEL_ANNOT_STROKE:
            return (guint)index < annots.strokes->len ? ((Stroke *)g_ptr_array_index(annots.strokes, index))->page_no : -1;
        case SEL_ANNOT_TEXT_ANNOT:
            return (guint)index < annots.text_annots->len ? ((TextAnnot *)g_ptr_array_index(annots.text_annots, index))->page_no : -1;
        default:
            return -1;
    }
}

void Tab::addAnnotToSelection(SelectedAnnotKind kind, int index) {
    if (annotPageOf(kind, index) < 0) return;
    if (selectedAnnotCount() > 0 && annotPageOf(annot_select.kind, annot_select.index) != annotPageOf(kind, index)) {

        selectAnnotOnly(kind, index);
        return;
    }
    if (annot_refs_find(annot_select.refs, annot_select.n, (int)kind, index) < 0) {
        annot_sel_reserve(this, annot_select.n + 1);
        annot_select.refs[annot_select.n].kind = (int)kind;
        annot_select.refs[annot_select.n].index = index;
        annot_select.n++;
    }
    annot_select.kind = kind;
    annot_select.index = index;
}

void Tab::toggleAnnotInSelection(SelectedAnnotKind kind, int index) {
    if (annotPageOf(kind, index) < 0) return;
    int pos = selectedAnnotCount() > 0 ? annot_refs_find(annot_select.refs, annot_select.n, (int)kind, index) : -1;
    if (pos < 0) {
        addAnnotToSelection(kind, index);
        return;
    }
    annot_select.n = annot_refs_remove_pos(annot_select.refs, annot_select.n, pos);
    if (annot_select.n == 0) {
        annot_select.kind = SEL_ANNOT_NONE;
        annot_select.index = -1;
    } else if (annot_select.kind == kind && annot_select.index == index) {
        annot_select.kind = (SelectedAnnotKind)annot_select.refs[annot_select.n - 1].kind;
        annot_select.index = annot_select.refs[annot_select.n - 1].index;
    }
}

void Tab::annotSelectionRemoved(SelectedAnnotKind kind, int index) {
    if (annot_select.kind == SEL_ANNOT_NONE && annot_select.n == 0) return;
    annot_sel_sync_primary(this);
    gboolean primary_gone = annot_select.kind == kind && annot_select.index == index;
    int prim_idx = annot_select.index;
    if (annot_select.kind == kind && prim_idx > index) prim_idx--;
    annot_select.n = annot_refs_after_removal(annot_select.refs, annot_select.n, (int)kind, index);
    if (annot_select.n == 0) {
        annot_select.kind = SEL_ANNOT_NONE;
        annot_select.index = -1;
        annot_select.active_handle = -1;
        annot_select.dragging = FALSE;
    } else if (primary_gone) {
        annot_select.kind = (SelectedAnnotKind)annot_select.refs[annot_select.n - 1].kind;
        annot_select.index = annot_select.refs[annot_select.n - 1].index;
    } else {
        annot_select.index = prim_idx;
    }
}

static gboolean annot_ref_geometry(Tab *tab, const AnnotRef &r, double *x0, double *y0, double *x1, double *y1,
                                   float *rot, int *page_no) {
    *rot = 0;
    if (r.index < 0) return FALSE;
    switch ((SelectedAnnotKind)r.kind) {
        case SEL_ANNOT_STROKE: {
            if ((guint)r.index >= tab->annots.strokes->len) return FALSE;
            Stroke *s = (Stroke *)g_ptr_array_index(tab->annots.strokes, r.index);
            if (s->n_pts <= 0) return FALSE;
            annot_xy_bbox((const double *)s->pts, s->n_pts, x0, y0, x1, y1);
            *rot = s->rotation;
            *page_no = s->page_no;
            return TRUE;
        }
        case SEL_ANNOT_TEXT_ANNOT: {
            if ((guint)r.index >= tab->annots.text_annots->len) return FALSE;
            TextAnnot *t = (TextAnnot *)g_ptr_array_index(tab->annots.text_annots, r.index);
            *x0 = fmin(t->x0, t->x1); *x1 = fmax(t->x0, t->x1);
            *y0 = fmin(t->y0, t->y1); *y1 = fmax(t->y0, t->y1);
            *rot = t->rotation;
            *page_no = t->page_no;
            return TRUE;
        }
        default:
            return FALSE;
    }
}

gboolean Tab::annotRefGeometry(SelectedAnnotKind kind, int index, double *x0, double *y0, double *x1, double *y1,
                               float *rot, int *page_no) {
    AnnotRef r = { (int)kind, index };
    return annot_ref_geometry(this, r, x0, y0, x1, y1, rot, page_no);
}

gboolean Tab::selectionBBox(double *x0, double *y0, double *x1, double *y1, int *page_no) {
    if (selectedAnnotCount() == 0) return FALSE;
    double u[4] = { 0, 0, 0, 0 };
    int have = 0, pg = -1;
    for (int i = 0; i < annot_select.n; i++) {
        double a, b, c, d; float rot; int p;
        if (!annot_ref_geometry(this, annot_select.refs[i], &a, &b, &c, &d, &rot, &p)) continue;
        if (pg < 0) pg = p;
        if (p != pg) continue;
        double ra, rb, rc, rd;
        annot_rotated_rect_bbox(a, b, c, d, rot, &ra, &rb, &rc, &rd);
        annot_rect_union(u, &have, ra, rb, rc, rd);
    }
    if (!have) return FALSE;
    *x0 = u[0]; *y0 = u[1]; *x1 = u[2]; *y1 = u[3];
    *page_no = pg;
    return TRUE;
}

gboolean Tab::selectedAnnotHitAt(int page_no, double px, double py, SelectedAnnotKind *out_kind, int *out_index) {
    if (selectedAnnotCount() == 0) return FALSE;
    for (int i = annot_select.n - 1; i >= 0; i--) {
        const AnnotRef r = annot_select.refs[i];
        if (annotPageOf((SelectedAnnotKind)r.kind, r.index) != page_no) continue;
        gboolean hit = FALSE;
        if (r.kind == SEL_ANNOT_STROKE)
            hit = stroke_hit_distance((Stroke *)g_ptr_array_index(annots.strokes, r.index), px, py) < STROKE_HIT_TOLERANCE_PT;
        else if (r.kind == SEL_ANNOT_TEXT_ANNOT)
            hit = text_annot_contains((TextAnnot *)g_ptr_array_index(annots.text_annots, r.index), px, py);
        if (hit) { *out_kind = (SelectedAnnotKind)r.kind; *out_index = r.index; return TRUE; }
    }
    return FALSE;
}

void Tab::moveSelectedAnnotsBy(double dx, double dy) {
    if (dx == 0.0 && dy == 0.0) return;
    if (selectedAnnotCount() == 0) return;
    for (int i = 0; i < annot_select.n; i++) {
        const AnnotRef r = annot_select.refs[i];
        if (r.index < 0) continue;
        if (r.kind == SEL_ANNOT_STROKE && (guint)r.index < annots.strokes->len) {
            Stroke *s = (Stroke *)g_ptr_array_index(annots.strokes, r.index);
            mark_from_pdf_dirty(this, &s->dirty, s->from_pdf, s->page_no);
            annot_xy_translate((double *)s->pts, s->n_pts, dx, dy);
        } else if (r.kind == SEL_ANNOT_TEXT_ANNOT && (guint)r.index < annots.text_annots->len) {
            TextAnnot *t = (TextAnnot *)g_ptr_array_index(annots.text_annots, r.index);
            mark_from_pdf_dirty(this, &t->dirty, t->from_pdf, t->page_no);
            t->x0 += dx; t->x1 += dx; t->y0 += dy; t->y1 += dy;
        }
    }
}

int Tab::moveFlightPage() {
    if (!annot_select.dragging || annot_select.active_handle != -2 || annot_select.marquee_active) return -1;
    if (selectedAnnotCount() == 0) return -1;
    int pg = annotPageOf(annot_select.kind, annot_select.index);
    return (pg >= 0 && pg < page_count) ? pg : -1;
}

gboolean Tab::dropSelectionOnPage() {
    if (!pages || page_count <= 0 || selectedAnnotCount() == 0) return FALSE;
    std::vector<AnnotRef> mv;
    double u[4] = { 0, 0, 0, 0 };
    int have = 0, from = -1;
    for (int i = 0; i < annot_select.n; i++) {
        const AnnotRef r = annot_select.refs[i];
        if (r.kind != SEL_ANNOT_STROKE && r.kind != SEL_ANNOT_TEXT_ANNOT) continue;
        double a, b, c, d; float rot; int p;
        if (!annot_ref_geometry(this, r, &a, &b, &c, &d, &rot, &p)) continue;
        if (from < 0) from = p;
        if (p != from) continue;
        double ra, rb, rc, rd;
        annot_rotated_rect_bbox(a, b, c, d, rot, &ra, &rb, &rc, &rd);
        annot_rect_union(u, &have, ra, rb, rc, rd);
        mv.push_back(r);
    }
    if (mv.empty() || from < 0 || from >= page_count) return FALSE;

    std::vector<AnnotPageBox> boxes((size_t)page_count);
    for (int i = 0; i < page_count; i++) {
        boxes[(size_t)i].x_off = pages[i].x_offset;
        boxes[(size_t)i].y_off = pages[i].y_offset;
        boxes[(size_t)i].w_pt = pages[i].w_pt;
        boxes[(size_t)i].h_pt = pages[i].h_pt;
    }
    int inside = 0;
    int dest = annot_page_at_point(boxes.data(), page_count, rotation, zoom, annot_select.drag_cursor_cx, annot_select.drag_cursor_cy, &inside);
    if (dest < 0) return FALSE;
    if (inside && dest == from) return FALSE;

    double tx = 0.0, ty = 0.0;
    if (dest != from) annot_page_shift(rotation, zoom, &boxes[(size_t)from], &boxes[(size_t)dest], &tx, &ty);
    double sx, sy;
    annot_clamp_shift(u[0] + tx, u[1] + ty, u[2] + tx, u[3] + ty,
                      boxes[(size_t)dest].w_pt, boxes[(size_t)dest].h_pt, &sx, &sy);
    tx += sx; ty += sy;
    if (dest == from && fabs(tx) < 1e-9 && fabs(ty) < 1e-9) return FALSE;

    gboolean any_from_pdf = FALSE;
    auto shift_stroke = [&](Stroke *s) {
        annot_xy_translate((double *)s->pts, s->n_pts, tx, ty);
        s->page_no = dest;
        if (s->from_pdf) { s->dirty = TRUE; any_from_pdf = TRUE; }
    };
    for (const AnnotRef &r : mv) {
        if (r.kind == SEL_ANNOT_STROKE) {
            Stroke *s = (Stroke *)g_ptr_array_index(annots.strokes, r.index);
            shift_stroke(s);

            if (s->from_pdf && s->pdf_obj_num > 0 && dest != from) {
                for (guint k = 0; k < annots.strokes->len; k++) {
                    Stroke *sib = (Stroke *)g_ptr_array_index(annots.strokes, k);
                    if (sib == s || !sib->from_pdf || sib->pdf_obj_num != s->pdf_obj_num || sib->page_no != from) continue;
                    if (isAnnotSelected(SEL_ANNOT_STROKE, (int)k)) continue;
                    shift_stroke(sib);
                }
            }
        } else {
            TextAnnot *t = (TextAnnot *)g_ptr_array_index(annots.text_annots, r.index);
            t->x0 += tx; t->x1 += tx; t->y0 += ty; t->y1 += ty;
            t->page_no = dest;
            if (t->from_pdf) { t->dirty = TRUE; any_from_pdf = TRUE; }
        }
    }

    if (any_from_pdf) {
        invalidatePageRender(from);
        if (dest != from) invalidatePageRender(dest);
    }
    LOG_UI("user interaction: select-tool drop, %d object(s) page %d -> %d (%s), shift %.2f,%.2f, doc=%d",
           (int)mv.size(), from, dest, inside ? "over page" : "outside pages, nearest + clamp", tx, ty, doc_id);
    if (ui.drawing_area) gtk_widget_queue_draw(ui.drawing_area);
    return TRUE;
}

int Tab::addAnnotsTouchingRect(int page_no, double x0, double y0, double x1, double y1) {
    if (page_no < 0) return 0;
    if (selectedAnnotCount() > 0 && annotPageOf(annot_select.kind, annot_select.index) != page_no)
        selectAnnotOnly(SEL_ANNOT_NONE, -1);
    int added = 0;
    for (guint i = 0; i < annots.strokes->len; i++) {
        Stroke *s = (Stroke *)g_ptr_array_index(annots.strokes, i);
        if (s->page_no != page_no || s->n_pts <= 0) continue;
        if (isAnnotSelected(SEL_ANNOT_STROKE, (int)i)) continue;
        std::vector<double> xy((const double *)s->pts, (const double *)s->pts + 2 * s->n_pts);
        if (fabs(s->rotation) > 0.001f) annot_xy_rotate(xy.data(), s->n_pts, s->rotation);
        double hw = s->cloud > 0 ? cloud_radius(s->width_pt, s->cloud) : s->width_pt / 2.0;
        gboolean hit;
        if ((s->shape == ANNOT_SHAPE_RECT || s->shape == ANNOT_SHAPE_ELLIPSE) && s->n_pts >= 2) {
            double bx0, by0, bx1, by1;
            annot_xy_bbox(xy.data(), 2, &bx0, &by0, &bx1, &by1);
            double c[8] = { bx0, by0, bx1, by0, bx1, by1, bx0, by1 };
            hit = annot_polyline_touches_rect(c, 4, 1, x0 - hw, y0 - hw, x1 + hw, y1 + hw);
        } else {
            hit = annot_polyline_touches_rect(xy.data(), s->n_pts, s->shape == ANNOT_SHAPE_POLYGON,
                                              x0 - hw, y0 - hw, x1 + hw, y1 + hw);
        }
        if (hit) { addAnnotToSelection(SEL_ANNOT_STROKE, (int)i); added++; }
    }
    for (guint i = 0; i < annots.text_annots->len; i++) {
        TextAnnot *t = (TextAnnot *)g_ptr_array_index(annots.text_annots, i);
        if (t->page_no != page_no || isAnnotSelected(SEL_ANNOT_TEXT_ANNOT, (int)i)) continue;
        double bx0, by0, bx1, by1;
        annot_rotated_rect_bbox(t->x0, t->y0, t->x1, t->y1, t->rotation, &bx0, &by0, &bx1, &by1);
        if (annot_rects_touch(bx0, by0, bx1, by1, x0, y0, x1, y1)) {
            addAnnotToSelection(SEL_ANNOT_TEXT_ANNOT, (int)i);
            added++;
        }
    }
    return added;
}

void Tab::freeAnnotDragSnapshot() {
    g_free(annot_select.drag_snapshot_pts);
    annot_select.drag_snapshot_pts = NULL;
    annot_select.drag_snapshot_n_pts = 0;
}

void Tab::beginAnnotDragSnapshot() {
    pushUndoCheckpoint();
    freeAnnotDragSnapshot();
    switch (annot_select.kind) {
        case SEL_ANNOT_STROKE: {
            if ((guint)annot_select.index >= annots.strokes->len) return;
            Stroke *s = (Stroke *)g_ptr_array_index(annots.strokes, annot_select.index);
            annot_select.drag_snapshot_n_pts = s->n_pts;
            annot_select.drag_snapshot_pts = (AnnotPt *)g_memdup2(s->pts, sizeof(AnnotPt) * (guint)s->n_pts);
            break;
        }
        default: break;
    }
}

void Tab::deleteSelectedAnnot() {
    if (selectedAnnotCount() == 0) return;
    pushUndoCheckpoint();
    for (int guard = annot_select.n + 64; annot_select.n > 0 && guard > 0; guard--) {
        int best = 0;
        for (int i = 1; i < annot_select.n; i++)
            if (annot_select.refs[i].index > annot_select.refs[best].index) best = i;
        const AnnotRef r = annot_select.refs[best];
        gboolean valid = FALSE;
        switch ((SelectedAnnotKind)r.kind) {
            case SEL_ANNOT_STROKE:
                if (r.index >= 0 && (guint)r.index < annots.strokes->len) { removeStrokeAt((guint)r.index); valid = TRUE; }
                break;
            case SEL_ANNOT_TEXT_ANNOT:
                if (r.index >= 0 && (guint)r.index < annots.text_annots->len) { removeTextAnnotAt((guint)r.index); valid = TRUE; }
                break;
            default: break;
        }

        if (!valid) annot_select.n = annot_refs_remove_pos(annot_select.refs, annot_select.n, best);
    }
    clearAnnotSelection();
}

static void free_copy_item(AnnotCopyItem *it) {
    if (it->stroke) { g_free(it->stroke->pts); g_free(it->stroke); }
    if (it->annot) {
        g_free(it->annot->contents);
        g_free(it->annot->rich_contents);
        annot_image_unref(it->annot->image);
        g_free(it->annot);
    }
    *it = AnnotCopyItem{};
}

static void clipboard_clear(App *a) {
    for (int i = 0; i < a->clipboard_n; i++) free_copy_item(&a->clipboard_items[i]);
    g_free(a->clipboard_items);
    a->clipboard_items = NULL;
    a->clipboard_n = 0;
}

static gboolean clone_annot_for_clipboard(Tab *tab, const AnnotRef &r, AnnotCopyItem *out) {
    *out = AnnotCopyItem{};
    if (r.index < 0) return FALSE;
    switch ((SelectedAnnotKind)r.kind) {
        case SEL_ANNOT_STROKE: {
            if ((guint)r.index >= tab->annots.strokes->len) return FALSE;
            const Stroke *s = (const Stroke *)g_ptr_array_index(tab->annots.strokes, r.index);
            Stroke *copy = g_new0(Stroke, 1);
            *copy = *s;
            copy->pts = (AnnotPt *)g_memdup2(s->pts, sizeof(AnnotPt) * (guint)s->n_pts);
            copy->from_pdf = FALSE; copy->dirty = FALSE; copy->pdf_obj_num = 0;
            out->kind = SEL_ANNOT_STROKE; out->stroke = copy;
            return TRUE;
        }
        case SEL_ANNOT_TEXT_ANNOT: {
            if ((guint)r.index >= tab->annots.text_annots->len) return FALSE;
            const TextAnnot *t = (const TextAnnot *)g_ptr_array_index(tab->annots.text_annots, r.index);
            TextAnnot *copy = g_new0(TextAnnot, 1);
            *copy = *t;
            copy->contents = g_strdup(t->contents);
            copy->rich_contents = g_strdup(t->rich_contents);
            copy->link_uri = g_strdup(t->link_uri);
            copy->image = annot_image_ref(t->image);
            copy->from_pdf = FALSE; copy->dirty = FALSE; copy->pdf_obj_num = 0;
            out->kind = SEL_ANNOT_TEXT_ANNOT; out->annot = copy;
            return TRUE;
        }
        default:
            return FALSE;
    }
}

static std::vector<AnnotRef> selected_in_stacking_order(Tab *tab) {
    std::vector<AnnotRef> v;
    int n = tab->selectedAnnotCount();
    for (int i = 0; i < n; i++) v.push_back(tab->annot_select.refs[i]);
    std::sort(v.begin(), v.end(), [](const AnnotRef &a, const AnnotRef &b) {
        return a.kind != b.kind ? a.kind < b.kind : a.index < b.index;
    });
    return v;
}

void Tab::copySelectedAnnotToClipboard() {
    App *a = app;
    clipboard_clear(a);
    std::vector<AnnotRef> refs = selected_in_stacking_order(this);
    if (refs.empty()) return;
    AnnotCopyItem *items = g_new0(AnnotCopyItem, refs.size());
    int n = 0;
    for (const AnnotRef &r : refs)
        if (clone_annot_for_clipboard(this, r, &items[n])) n++;
    if (n == 0) { g_free(items); return; }
    a->clipboard_items = items;
    a->clipboard_n = n;
    LOG_UI("user interaction: copy annotation(s), count=%d, doc=%d", n, doc_id);
}

static gboolean annot_extent(SelectedAnnotKind kind, const Stroke *s,
                             const TextAnnot *t, double *minx, double *miny, double *w, double *h) {
    switch (kind) {
        case SEL_ANNOT_STROKE: {
            if (!s || s->n_pts <= 0) return FALSE;
            static_assert(sizeof(AnnotPt) == 2 * sizeof(double), "annot_geom.h reads AnnotPt as pairs of doubles");
            double x0, y0, x1, y1;
            annot_xy_bbox((const double *)s->pts, s->n_pts, &x0, &y0, &x1, &y1);
            *minx = x0; *miny = y0; *w = x1 - x0; *h = y1 - y0;
            return TRUE;
        }
        case SEL_ANNOT_TEXT_ANNOT:
            if (!t) return FALSE;
            *minx = fmin(t->x0, t->x1); *miny = fmin(t->y0, t->y1);
            *w = fabs(t->x1 - t->x0); *h = fabs(t->y1 - t->y0);
            return TRUE;
        default:
            return FALSE;
    }
}

static gboolean items_extent(const AnnotCopyItem *items, int n, double *minx, double *miny, double *w, double *h) {
    double u[4] = { 0, 0, 0, 0 };
    int have = 0;
    for (int i = 0; i < n; i++) {
        double x, y, ww, hh;
        if (!annot_extent(items[i].kind, items[i].stroke, items[i].annot, &x, &y, &ww, &hh)) continue;
        annot_rect_union(u, &have, x, y, x + ww, y + hh);
    }
    if (!have) return FALSE;
    *minx = u[0]; *miny = u[1]; *w = u[2] - u[0]; *h = u[3] - u[1];
    return TRUE;
}

static int append_annot_copy(Tab *tab, const AnnotCopyItem &it, int page_no, double dx, double dy) {
    switch (it.kind) {
        case SEL_ANNOT_STROKE: {
            if (!it.stroke || it.stroke->n_pts <= 0) return -1;
            Stroke *s = g_new0(Stroke, 1);
            *s = *it.stroke;
            s->page_no = page_no;
            s->pts = (AnnotPt *)g_memdup2(it.stroke->pts, sizeof(AnnotPt) * (guint)it.stroke->n_pts);
            annot_xy_translate((double *)s->pts, s->n_pts, dx, dy);
            s->from_pdf = FALSE; s->dirty = FALSE; s->pdf_obj_num = 0;
            g_ptr_array_add(tab->annots.strokes, s);
            return (int)tab->annots.strokes->len - 1;
        }
        case SEL_ANNOT_TEXT_ANNOT: {
            if (!it.annot) return -1;
            TextAnnot *t = g_new0(TextAnnot, 1);
            *t = *it.annot;
            t->page_no = page_no;
            t->x0 += dx; t->x1 += dx; t->y0 += dy; t->y1 += dy;
            t->contents = g_strdup(it.annot->contents);
            t->rich_contents = g_strdup(it.annot->rich_contents);
            t->link_uri = g_strdup(it.annot->link_uri);
            t->image = annot_image_ref(it.annot->image);
            t->from_pdf = FALSE; t->dirty = FALSE; t->pdf_obj_num = 0;
            g_ptr_array_add(tab->annots.text_annots, t);
            return (int)tab->annots.text_annots->len - 1;
        }
        default:
            return -1;
    }
}

void Tab::insertAnnotCopies(const AnnotCopyItem *items, int n, int page_no, double px, double py) {
    double minx, miny, w, h;
    if (!items || n <= 0 || !items_extent(items, n, &minx, &miny, &w, &h)) return;
    pushUndoCheckpoint();
    clearAnnotSelection();
    double dx = px - minx, dy = py - miny;
    int added = 0;
    for (int i = 0; i < n; i++) {
        int idx = append_annot_copy(this, items[i], page_no, dx, dy);
        if (idx < 0) continue;
        addAnnotToSelection(items[i].kind, idx);
        added++;
    }
    if (added == 0) return;
    annot_select.active_handle = -1;
    annot_select.dragging = FALSE;
    annots.dirty = TRUE;
    update_tab_dirty_marker(this);
    if (ui.drawing_area) gtk_widget_queue_draw(ui.drawing_area);
}

void Tab::insertAnnotCopy(SelectedAnnotKind kind, const Stroke *src_s,
                          const TextAnnot *src_t, int page_no, double px, double py) {
    AnnotCopyItem it;
    it.kind = kind;
    it.stroke = (Stroke *)src_s;
    it.annot = (TextAnnot *)src_t;
    insertAnnotCopies(&it, 1, page_no, px, py);
}

void Tab::pasteAnnotFromClipboard(int page_no, double px, double py) {
    App *a = app;
    if (a->clipboard_n <= 0) return;
    insertAnnotCopies(a->clipboard_items, a->clipboard_n, page_no, px, py);
    LOG_UI("user interaction: paste annotation(s), count=%d, page=%d, doc=%d", a->clipboard_n, page_no, doc_id);
}

gboolean Tab::pasteAnnotAtViewCenter() {
    App *a = app;
    if (!a || a->clipboard_n <= 0 || page_count <= 0 || !doc_loaded) return FALSE;
    double minx, miny, w, h;
    if (!items_extent(a->clipboard_items, a->clipboard_n, &minx, &miny, &w, &h))
        return FALSE;

    GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    double cx = gtk_adjustment_get_value(hadj) + gtk_adjustment_get_page_size(hadj) / 2.0;
    double cy = gtk_adjustment_get_value(vadj) + gtk_adjustment_get_page_size(vadj) / 2.0;
    int page_no = pageAt(cx, cy);
    double px, py;
    if (page_no >= 0 && page_no < page_count) {
        canvasPointToPage(page_no, cx, cy, &px, &py);
    } else {
        page_no = CLAMP(currentTopPage(), 0, page_count - 1);
        px = pages[page_no].w_pt / 2.0;
        py = pages[page_no].h_pt / 2.0;
    }
    double tx = px - w / 2.0, ty = py - h / 2.0;
    tx = fmax(0.0, fmin(tx, pages[page_no].w_pt - w));
    ty = fmax(0.0, fmin(ty, pages[page_no].h_pt - h));
    pasteAnnotFromClipboard(page_no, tx, ty);
    return TRUE;
}

gboolean Tab::duplicateSelectedAnnot() {
    if (selectedAnnotCount() == 0) return FALSE;
    int page_no = annotPageOf(annot_select.kind, annot_select.index);
    if (page_no < 0 || page_no >= page_count) return FALSE;
    std::vector<AnnotRef> refs = selected_in_stacking_order(this);
    std::vector<AnnotCopyItem> items;
    for (const AnnotRef &r : refs) {
        if (annotPageOf((SelectedAnnotKind)r.kind, r.index) != page_no) continue;
        AnnotCopyItem it{};
        it.kind = (SelectedAnnotKind)r.kind;

        if (r.kind == SEL_ANNOT_STROKE) it.stroke = (Stroke *)g_ptr_array_index(annots.strokes, r.index);
        else if (r.kind == SEL_ANNOT_TEXT_ANNOT) it.annot = (TextAnnot *)g_ptr_array_index(annots.text_annots, r.index);
        else continue;
        items.push_back(it);
    }
    double minx, miny, w, h;
    if (items.empty() || !items_extent(items.data(), (int)items.size(), &minx, &miny, &w, &h)) return FALSE;
    double ox, oy;
    annot_duplicate_offset(minx, miny, minx + w, miny + h, pages[page_no].w_pt, pages[page_no].h_pt, &ox, &oy);
    insertAnnotCopies(items.data(), (int)items.size(), page_no, minx + ox, miny + oy);
    LOG_UI("user interaction: duplicate annotation(s), count=%d, page=%d, doc=%d", (int)items.size(), page_no, doc_id);
    return TRUE;
}

static gboolean group_can_rotate(Tab *tab) {
    int n = tab->selectedAnnotCount();
    for (int i = 0; i < n; i++)
        if (tab->annot_select.refs[i].kind == SEL_ANNOT_STROKE || tab->annot_select.refs[i].kind == SEL_ANNOT_TEXT_ANNOT) return TRUE;
    return FALSE;
}

static gboolean rotate_group_cw90(Tab *tab) {
    double bx0, by0, bx1, by1; int pg;
    if (!tab->selectionBBox(&bx0, &by0, &bx1, &by1, &pg) || !group_can_rotate(tab)) return FALSE;
    double cx = (bx0 + bx1) / 2.0, cy = (by0 + by1) / 2.0;
    tab->pushUndoCheckpoint();
    int n = tab->selectedAnnotCount();
    for (int i = 0; i < n; i++) {
        const AnnotRef r = tab->annot_select.refs[i];
        if (r.kind == SEL_ANNOT_STROKE && r.index >= 0 && (guint)r.index < tab->annots.strokes->len) {
            Stroke *s = (Stroke *)g_ptr_array_index(tab->annots.strokes, r.index);
            double *xy = (double *)s->pts;
            if (s->shape != ANNOT_SHAPE_RECT && s->shape != ANNOT_SHAPE_ELLIPSE) {
                annot_xy_rotate(xy, s->n_pts, s->rotation);
                s->rotation = 0.0f;
            }
            annot_xy_rotate_cw90_about(xy, s->n_pts, cx, cy);
            mark_from_pdf_dirty(tab, &s->dirty, s->from_pdf, s->page_no);
        } else if (r.kind == SEL_ANNOT_TEXT_ANNOT && r.index >= 0 && (guint)r.index < tab->annots.text_annots->len) {
            TextAnnot *t = (TextAnnot *)g_ptr_array_index(tab->annots.text_annots, r.index);
            annot_rect_rotate_center_cw90(&t->x0, &t->y0, &t->x1, &t->y1, cx, cy);
            if (t->kind == TEXT_ANNOT_IMAGE || t->kind == TEXT_ANNOT_FREETEXT)
                t->rotation = annot_normalize_rotation((double)t->rotation + G_PI / 2.0);
            mark_from_pdf_dirty(tab, &t->dirty, t->from_pdf, t->page_no);
        }
    }
    tab->annot_select.active_handle = -1;
    tab->annot_select.dragging = FALSE;
    tab->annots.dirty = TRUE;
    update_tab_dirty_marker(tab);
    LOG_UI("user interaction: rotate %d selected annotations 90 deg clockwise, doc=%d", n, tab->doc_id);
    if (tab->ui.drawing_area) gtk_widget_queue_draw(tab->ui.drawing_area);
    return TRUE;
}

gboolean Tab::canRotateSelectedAnnot() {
    if (selectedAnnotCount() > 1) return group_can_rotate(this);
    if (annot_select.index < 0) return FALSE;
    switch (annot_select.kind) {
        case SEL_ANNOT_STROKE:
            return (guint)annot_select.index < annots.strokes->len
                && ((Stroke *)g_ptr_array_index(annots.strokes, annot_select.index))->n_pts > 0;
        case SEL_ANNOT_TEXT_ANNOT:
            return (guint)annot_select.index < annots.text_annots->len
                && (((TextAnnot *)g_ptr_array_index(annots.text_annots, annot_select.index))->kind == TEXT_ANNOT_IMAGE
                    || ((TextAnnot *)g_ptr_array_index(annots.text_annots, annot_select.index))->kind == TEXT_ANNOT_FREETEXT);
        default:
            return FALSE;
    }
}

gboolean Tab::rotateSelectedAnnotCW90() {
    if (!canRotateSelectedAnnot()) return FALSE;
    if (selectedAnnotCount() > 1) return rotate_group_cw90(this);
    pushUndoCheckpoint();
    if (annot_select.kind == SEL_ANNOT_STROKE) {
        Stroke *s = (Stroke *)g_ptr_array_index(annots.strokes, annot_select.index);
        double *xy = (double *)s->pts;
        if (s->shape == ANNOT_SHAPE_RECT || s->shape == ANNOT_SHAPE_ELLIPSE) {

            annot_xy_rotate_cw90(xy, s->n_pts);
        } else {

            annot_xy_rotate(xy, s->n_pts, s->rotation);
            annot_xy_rotate_cw90(xy, s->n_pts);
            s->rotation = 0.0f;
        }
        mark_from_pdf_dirty(this, &s->dirty, s->from_pdf, s->page_no);
    } else {
        TextAnnot *t = (TextAnnot *)g_ptr_array_index(annots.text_annots, annot_select.index);
        t->rotation = annot_normalize_rotation((double)t->rotation + G_PI / 2.0);
        mark_from_pdf_dirty(this, &t->dirty, t->from_pdf, t->page_no);
    }
    annot_select.active_handle = -1;
    annot_select.dragging = FALSE;
    annots.dirty = TRUE;
    update_tab_dirty_marker(this);
    LOG_UI("user interaction: rotate selected annotation 90 deg clockwise, kind=%d, doc=%d", annot_select.kind, doc_id);
    if (ui.drawing_area) gtk_widget_queue_draw(ui.drawing_area);
    return TRUE;
}

static void link_text_size(GtkWidget *widget, const char *text, double max_w, double *w, double *h) {
    const double scale = 10.0;
    PangoLayout *layout = gtk_widget_create_pango_layout(widget, text);
    PangoFontDescription *fd = pango_font_description_new();
    pango_font_description_set_family(fd, rich_text_font_family());
    pango_font_description_set_absolute_size(fd, rich_text_base_font_px(scale) * PANGO_SCALE);
    pango_layout_set_font_description(layout, fd);
    pango_font_description_free(fd);
    pango_layout_set_width(layout, (int)(max_w * scale * PANGO_SCALE));
    pango_layout_set_wrap(layout, PANGO_WRAP_WORD_CHAR);
    int pw = 0, ph = 0;
    pango_layout_get_size(layout, &pw, &ph);
    g_object_unref(layout);
    *w = fmin(max_w, (double)pw / PANGO_SCALE / scale * 1.04 + 4.0);
    *h = (double)ph / PANGO_SCALE / scale + 3.0;
}

static void link_annot_fill(Tab *tab, TextAnnot *t, const char *text, const char *url) {
    g_free(t->contents);
    g_free(t->rich_contents);
    g_free(t->link_uri);
    t->contents = g_strdup(text);
    RichTextWriter *wr = rich_text_writer_new();
    rich_text_writer_append(wr, text, -1, RICH_TEXT_UNDERLINE);
    t->rich_contents = rich_text_writer_finish(wr);
    t->link_uri = g_strdup(url);
    double page_w = tab->pages[t->page_no].w_pt, w, h;
    link_text_size(tab->ui.drawing_area, text, fmax(20.0, page_w - 20.0), &w, &h);
    t->x0 = CLAMP(t->x0, 0.0, fmax(0.0, page_w - w));
    t->x1 = t->x0 + w;
    t->y1 = t->y0 + h;
}

void Tab::insertLinkAnnot(const char *text, const char *url) {
    if (!text || !*text || !url || !*url || page_count <= 0) return;

    GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    double cx = gtk_adjustment_get_value(hadj) + gtk_adjustment_get_page_size(hadj) / 2.0;
    double cy = gtk_adjustment_get_value(vadj) + gtk_adjustment_get_page_size(vadj) / 2.0;
    int page_no = pageAt(cx, cy);
    double px, py;
    if (page_no >= 0 && page_no < page_count) {
        canvasPointToPage(page_no, cx, cy, &px, &py);
    } else {
        page_no = CLAMP(currentTopPage(), 0, page_count - 1);
        px = pages[page_no].w_pt / 2.0;
        py = pages[page_no].h_pt / 2.0;
    }

    closeTextAnnotEditor(TRUE);
    polyFinish(TRUE);
    pushUndoCheckpoint();
    TextAnnot *t = g_new0(TextAnnot, 1);
    t->page_no = page_no;
    t->kind = TEXT_ANNOT_FREETEXT;
    t->color[0] = 0x11 / 255.0; t->color[1] = 0x55 / 255.0; t->color[2] = 0xcc / 255.0;
    t->x0 = px; t->y0 = py;
    link_annot_fill(this, t, text, url);
    double w = t->x1 - t->x0, h = t->y1 - t->y0;
    t->x0 = CLAMP(px - w / 2.0, 0.0, fmax(0.0, pages[page_no].w_pt - w));
    t->x1 = t->x0 + w;
    t->y0 = py - h / 2.0; t->y1 = t->y0 + h;
    g_ptr_array_add(annots.text_annots, t);
    annots.dirty = TRUE;
    update_tab_dirty_marker(this);

    if (annots.tool == ANNOT_TOOL_SELECT) clearAnnotSelection();
    annots.tool = ANNOT_TOOL_SELECT;
    selectAnnotOnly(SEL_ANNOT_TEXT_ANNOT, (int)annots.text_annots->len - 1);
    LOG_UI("user interaction: link inserted, page=%d, doc=%d", page_no, doc_id);
#ifdef PDFVIEWER_WITH_ANNOTATIONS
    if (app) toolbar_bars_sync(app);
#endif
    if (ui.drawing_area) gtk_widget_queue_draw(ui.drawing_area);
}

void Tab::editLinkAnnot(int index, const char *text, const char *url) {
    if (index < 0 || index >= (int)annots.text_annots->len || !text || !*text || !url || !*url) return;
    TextAnnot *t = (TextAnnot *)g_ptr_array_index(annots.text_annots, index);
    if (!t->link_uri) return;
    gboolean same_text = g_strcmp0(t->contents, text) == 0;
    if (same_text && g_strcmp0(t->link_uri, url) == 0) return;
    pushUndoCheckpoint();
    if (same_text) {
        g_free(t->link_uri);
        t->link_uri = g_strdup(url);
    } else {
        link_annot_fill(this, t, text, url);
    }
    mark_from_pdf_dirty(this, &t->dirty, t->from_pdf, t->page_no);
    annots.dirty = TRUE;
    update_tab_dirty_marker(this);
    LOG_UI("user interaction: link edited, page=%d, doc=%d", t->page_no, doc_id);
    if (ui.drawing_area) gtk_widget_queue_draw(ui.drawing_area);
}

void Tab::insertImageAnnot(AnnotImage *img, int natural_w, int natural_h) {
    if (!img || page_count <= 0 || natural_w <= 0 || natural_h <= 0) return;

    GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    double cx = gtk_adjustment_get_value(hadj) + gtk_adjustment_get_page_size(hadj) / 2.0;
    double cy = gtk_adjustment_get_value(vadj) + gtk_adjustment_get_page_size(vadj) / 2.0;
    int page_no = pageAt(cx, cy);
    double px, py;
    if (page_no >= 0 && page_no < page_count) {
        canvasPointToPage(page_no, cx, cy, &px, &py);
    } else {
        page_no = CLAMP(currentTopPage(), 0, page_count - 1);
        px = pages[page_no].w_pt / 2.0;
        py = pages[page_no].h_pt / 2.0;
    }

    double w = natural_w * 72.0 / 96.0, h = natural_h * 72.0 / 96.0;
    double fit = fmin(1.0, fmin(pages[page_no].w_pt * 0.5 / w, pages[page_no].h_pt * 0.5 / h));
    w *= fit; h *= fit;

    pushUndoCheckpoint();
    TextAnnot *t = g_new0(TextAnnot, 1);
    t->page_no = page_no;
    t->kind = TEXT_ANNOT_IMAGE;
    t->x0 = px - w / 2.0; t->x1 = px + w / 2.0;
    t->y0 = py - h / 2.0; t->y1 = py + h / 2.0;
    t->contents = g_strdup("");
    t->image = annot_image_ref(img);
    g_ptr_array_add(annots.text_annots, t);
    annots.dirty = TRUE;
    update_tab_dirty_marker(this);

    if (annots.tool == ANNOT_TOOL_SELECT) clearAnnotSelection();
    annots.tool = ANNOT_TOOL_SELECT;
    selectAnnotOnly(SEL_ANNOT_TEXT_ANNOT, (int)annots.text_annots->len - 1);
    LOG_UI("user interaction: image inserted (%dx%d px), page=%d, doc=%d", natural_w, natural_h, page_no, doc_id);
#ifdef PDFVIEWER_WITH_ANNOTATIONS
    if (app) toolbar_bars_sync(app);
#endif
    if (ui.drawing_area) gtk_widget_queue_draw(ui.drawing_area);
}

void Tab::applyRectToSelectedAnnot(double x0, double y0, double x1, double y1) {
    double ox0 = annot_select.handle_drag_start_x0, oy0 = annot_select.handle_drag_start_y0;
    double ox1 = annot_select.handle_drag_start_x1, oy1 = annot_select.handle_drag_start_y1;
    double ow = ox1 - ox0, oh = oy1 - oy0;
    double nw = x1 - x0, nh = y1 - y0;

    gboolean really_moved = fabs(x0 - ox0) > 0.01 || fabs(y0 - oy0) > 0.01 ||
                            fabs(x1 - ox1) > 0.01 || fabs(y1 - oy1) > 0.01;

    switch (annot_select.kind) {
        case SEL_ANNOT_STROKE: {
            if ((guint)annot_select.index >= annots.strokes->len) return;
            Stroke *s = (Stroke *)g_ptr_array_index(annots.strokes, annot_select.index);
            if (!annot_select.drag_snapshot_pts || annot_select.drag_snapshot_n_pts != s->n_pts) return;
            if (really_moved) mark_from_pdf_dirty(this, &s->dirty, s->from_pdf, s->page_no);
            for (int i = 0; i < s->n_pts; i++) {
                if (ow > 0.0001) {
                    s->pts[i].x = x0 + (annot_select.drag_snapshot_pts[i].x - ox0) / ow * nw;
                } else {
                    s->pts[i].x = (s->n_pts == 2) ? (i == 0 ? x0 : x1) : (x0 + x1) / 2.0;
                }
                if (oh > 0.0001) {
                    s->pts[i].y = y0 + (annot_select.drag_snapshot_pts[i].y - oy0) / oh * nh;
                } else {
                    s->pts[i].y = (s->n_pts == 2) ? (i == 0 ? y0 : y1) : (y0 + y1) / 2.0;
                }
            }
            break;
        }
        case SEL_ANNOT_TEXT_ANNOT: {
            if ((guint)annot_select.index >= annots.text_annots->len) return;
            TextAnnot *t = (TextAnnot *)g_ptr_array_index(annots.text_annots, annot_select.index);
            if (really_moved) mark_from_pdf_dirty(this, &t->dirty, t->from_pdf, t->page_no);
            t->x0 = fmin(x0, x1); t->x1 = fmax(x0, x1);
            t->y0 = fmin(y0, y1); t->y1 = fmax(y0, y1);
            break;
        }
        default: break;
    }
}

void Tab::setSelectedAnnotRotation(float rotation_rad) {
    if (annot_select.kind == SEL_ANNOT_NONE || annot_select.index < 0) return;
    pushUndoCheckpoint();
    switch (annot_select.kind) {
        case SEL_ANNOT_STROKE:
            if ((guint)annot_select.index < annots.strokes->len) {
                Stroke *s = (Stroke *)g_ptr_array_index(annots.strokes, annot_select.index);
                s->rotation = rotation_rad;
                mark_from_pdf_dirty(this, &s->dirty, s->from_pdf, s->page_no);
            }
            break;
        case SEL_ANNOT_TEXT_ANNOT:
            if ((guint)annot_select.index < annots.text_annots->len) {
                TextAnnot *t = (TextAnnot *)g_ptr_array_index(annots.text_annots, annot_select.index);
                t->rotation = rotation_rad;
                mark_from_pdf_dirty(this, &t->dirty, t->from_pdf, t->page_no);
            }
            break;
        default: break;
    }
}

static int nearest_width_idx(double width_pt) {
    int best = 0;
    for (int i = 1; i < MARKUP_WIDTHS_N; i++)
        if (fabs(MARKUP_WIDTHS[i] - width_pt) < fabs(MARKUP_WIDTHS[best] - width_pt)) best = i;
    return best;
}

void Tab::pullStyleFromSelection() {
    if (annots.tool != ANNOT_TOOL_SELECT || annot_select.kind == SEL_ANNOT_NONE || annot_select.index < 0) return;
    const double *color = NULL;
    double width_pt = -1;
    switch (annot_select.kind) {
        case SEL_ANNOT_STROKE:
            if ((guint)annot_select.index >= annots.strokes->len) return;
            {
                Stroke *s = (Stroke *)g_ptr_array_index(annots.strokes, annot_select.index);
                color = s->color;
                if (!s->is_highlight) width_pt = s->width_pt;
            }
            break;
        case SEL_ANNOT_TEXT_ANNOT:
            if ((guint)annot_select.index >= annots.text_annots->len) return;
            color = ((TextAnnot *)g_ptr_array_index(annots.text_annots, annot_select.index))->color;
            break;
        default: return;
    }
    annots.color[0] = color[0]; annots.color[1] = color[1]; annots.color[2] = color[2];
    if (width_pt >= 0) annots.markup_width_idx = nearest_width_idx(width_pt);
    if (app) toolbar_bars_sync(app);
}

void Tab::applyStyleToSelection(gboolean color, gboolean width) {
    if (annots.tool != ANNOT_TOOL_SELECT || selectedAnnotCount() == 0) return;
    gboolean changed = FALSE;
    gboolean pushed = FALSE;
    for (int i = 0; i < annot_select.n; i++) {
        const AnnotRef r = annot_select.refs[i];
        if (r.index < 0) continue;
        switch ((SelectedAnnotKind)r.kind) {
            case SEL_ANNOT_STROKE:
                if ((guint)r.index < annots.strokes->len) {
                    Stroke *s = (Stroke *)g_ptr_array_index(annots.strokes, r.index);
                    if (!color && (width ? s->is_highlight : TRUE)) break;
                    if (!pushed) { pushUndoCheckpoint(); pushed = TRUE; }
                    if (color) { s->color[0] = annots.color[0]; s->color[1] = annots.color[1]; s->color[2] = annots.color[2]; }
                    if (width && !s->is_highlight) s->width_pt = MARKUP_WIDTHS[annots.markup_width_idx];
                    mark_from_pdf_dirty(this, &s->dirty, s->from_pdf, s->page_no);
                    changed = TRUE;
                }
                break;
            case SEL_ANNOT_TEXT_ANNOT:
                if (color && (guint)r.index < annots.text_annots->len) {
                    TextAnnot *t = (TextAnnot *)g_ptr_array_index(annots.text_annots, r.index);
                    if (!pushed) { pushUndoCheckpoint(); pushed = TRUE; }
                    t->color[0] = annots.color[0]; t->color[1] = annots.color[1]; t->color[2] = annots.color[2];
                    mark_from_pdf_dirty(this, &t->dirty, t->from_pdf, t->page_no);
                    changed = TRUE;
                }
                break;
            default: break;
        }
    }
    if (!changed) return;
    annots.dirty = TRUE;
    update_tab_dirty_marker(this);
    LOG_UI("user interaction: style of %d selected annotation(s) changed (color=%d, width=%d), doc=%d", annot_select.n, color, width, doc_id);
    if (ui.drawing_area) gtk_widget_queue_draw(ui.drawing_area);
}

void annot_selection_handle_positions(double x0, double y0, double x1, double y1, float rotation_rad,
                                       gboolean show_resize, gboolean show_rotate,
                                       double out[9][2], int *out_n) {
    double cx = (x0 + x1) / 2.0, cy = (y0 + y1) / 2.0;
    double hw = (x1 - x0) / 2.0, hh = (y1 - y0) / 2.0;
    double c = cos(rotation_rad), s = sin(rotation_rad);
    int n = 0;
    if (show_resize) {
        static const double local[8][2] = {
            {-1,-1}, {0,-1}, {1,-1}, {1,0}, {1,1}, {0,1}, {-1,1}, {-1,0},
        };
        for (int i = 0; i < 8; i++) {
            double lx = local[i][0] * hw, ly = local[i][1] * hh;
            out[n][0] = cx + lx * c - ly * s;
            out[n][1] = cy + lx * s + ly * c;
            n++;
        }
    }
    if (show_rotate) {
        const double rotate_offset_pt = 24.0;
        double lx = 0, ly = -hh - rotate_offset_pt;
        out[n][0] = cx + lx * c - ly * s;
        out[n][1] = cy + lx * s + ly * c;
        n++;
    }
    *out_n = n;
}

const char *annot_selection_handle_cursor(int handle_index, float rotation_rad, int page_rotation) {
    if (handle_index < 0 || handle_index > 7) return "move";
    double angle = (handle_index * 45.0 + 225.0) * (G_PI / 180.0);
    angle += rotation_rad;
    angle += (page_rotation & 3) * (G_PI / 2.0);
    while (angle < 0) angle += G_PI;
    while (angle >= G_PI) angle -= G_PI;
    if (angle < G_PI / 8.0 || angle >= 7.0 * G_PI / 8.0) return "ew-resize";
    if (angle < 3.0 * G_PI / 8.0) return "nwse-resize";
    if (angle < 5.0 * G_PI / 8.0) return "ns-resize";
    return "nesw-resize";
}

static gboolean is_two_point_shape(AnnotShapeKind shape) {
    return shape == ANNOT_SHAPE_RECT || shape == ANNOT_SHAPE_ELLIPSE ||
           shape == ANNOT_SHAPE_LINE || shape == ANNOT_SHAPE_ARROW;
}

[[maybe_unused]] static const char *pdfviewer_annot_tool_name(AnnotTool tool) {
    switch (tool) {
        case ANNOT_TOOL_PEN: return "pen stroke";
        case ANNOT_TOOL_HIGHLIGHT: return "highlighter stroke";
        case ANNOT_TOOL_RECT: return "rectangle";
        case ANNOT_TOOL_ELLIPSE: return "ellipse";
        case ANNOT_TOOL_LINE: return "line";
        case ANNOT_TOOL_ARROW: return "arrow";
        case ANNOT_TOOL_POLYGON: return "polygon";
        case ANNOT_TOOL_POLYLINE: return "polyline";
        case ANNOT_TOOL_CLOUD: return "cloud";
        default: return "shape";
    }
}

static void cloud_complete(Tab *tab, Stroke *s, double px, double py) {
    double tol = 8.0 / (tab->zoom > 0.01f ? tab->zoom : 1.0f);
    double ax = s->pts[0].x, ay = s->pts[0].y;
    if (fabs(px - ax) < tol || fabs(py - ay) < tol) return;
    const AnnotPt r[4] = { { ax, ay }, { px, ay }, { px, py }, { ax, py } };
    memcpy(s->pts, r, sizeof(r));
    s->n_pts = 4;
    tab->polyFinish(TRUE);
}

static AnnotShapeKind shape_for_tool(AnnotTool tool) {
    switch (tool) {
        case ANNOT_TOOL_RECT: return ANNOT_SHAPE_RECT;
        case ANNOT_TOOL_ELLIPSE: return ANNOT_SHAPE_ELLIPSE;
        case ANNOT_TOOL_LINE: return ANNOT_SHAPE_LINE;
        case ANNOT_TOOL_ARROW: return ANNOT_SHAPE_ARROW;
        case ANNOT_TOOL_POLYGON:
        case ANNOT_TOOL_CLOUD: return ANNOT_SHAPE_POLYGON;
        case ANNOT_TOOL_POLYLINE: return ANNOT_SHAPE_POLYLINE;
        default: return ANNOT_SHAPE_FREEHAND;
    }
}

static int erase_text_markups_along(Tab *tab, int page, double x0, double y0, double x1, double y1) {
    double r = fmax(1.0, 6.0 / (tab->zoom > 0.01f ? tab->zoom : 1.0f));
    int steps = (int)ceil(hypot(x1 - x0, y1 - y0) / r);
    if (steps < 1) steps = 1;
    std::vector<double> cuts;
    for (int i = 0; i <= steps; i++) {
        double t = (double)i / steps;
        double cx = x0 + (x1 - x0) * t, cy = y0 + (y1 - y0) * t;
        cuts.push_back(cx - r); cuts.push_back(cy - r);
        cuts.push_back(cx + r); cuts.push_back(cy + r);
    }
    return tab->cutTextMarkups(page, cuts.data(), (int)(cuts.size() / 4), 0.05, -1, &tab->annots.erase_pushed_undo);
}

void Tab::annotDragBegin(double x, double y, gboolean extend) {
    sel.start_cx = x;
    sel.start_cy = y;
    int page_no = pageAt(x, y);
    double px, py;
    canvasPointToPage(page_no, x, y, &px, &py);

    if (annots.tool == ANNOT_TOOL_SELECT) {
        annots.drawing = FALSE;
        annot_select.dragging = FALSE;
        annot_select.active_handle = -1;
        annot_select.click_on_selected_body = FALSE;

        canvasPointToPageUnclamped(page_no, x, y, &px, &py);
        annot_select.anchor_px = px;
        annot_select.anchor_py = py;
        annot_select.marquee_active = FALSE;
        annot_select.group_press_on_member = FALSE;
        annot_select.group_applied_dx = annot_select.group_applied_dy = 0.0;

        if (extend) {
            SelectedAnnotKind ekind;
            int eidx = findAnyAnnotAt(page_no, px, py, &ekind);
            if (eidx >= 0) {
                toggleAnnotInSelection(ekind, eidx);
                pullStyleFromSelection();
                LOG_UI("user interaction: select-tool shift-click, kind=%d, index=%d, now %d selected, doc=%d",
                       ekind, eidx, selectedAnnotCount(), doc_id);
            } else if (page_no >= 0 && page_no < page_count) {
                annot_select.marquee_active = TRUE;
                annot_select.marquee_page = page_no;
                annot_select.marquee_x0 = annot_select.marquee_x1 = px;
                annot_select.marquee_y0 = annot_select.marquee_y1 = py;
            }
            gtk_widget_queue_draw(ui.drawing_area);
            return;
        }

        if (selectedAnnotCount() > 1) {
            SelectedAnnotKind mk; int mi;
            if (selectedAnnotHitAt(page_no, px, py, &mk, &mi)) {
                annot_select.kind = mk;
                annot_select.index = mi;
                double gx0, gy0, gx1, gy1; int gp;
                if (selectionBBox(&gx0, &gy0, &gx1, &gy1, &gp)) {
                    annot_select.handle_drag_start_x0 = gx0; annot_select.handle_drag_start_y0 = gy0;
                    annot_select.handle_drag_start_x1 = gx1; annot_select.handle_drag_start_y1 = gy1;
                    annot_select.handle_drag_start_rotation = 0;
                    pushUndoCheckpoint();
                    freeAnnotDragSnapshot();
                    annot_select.active_handle = -2;
                    annot_select.dragging = TRUE;
                    annot_select.group_press_on_member = TRUE;
                    LOG_UI("user interaction: select-tool group grabbed (%d annotations), doc=%d", selectedAnnotCount(), doc_id);
                    gtk_widget_queue_draw(ui.drawing_area);
                    return;
                }
            }
        }

        double sx0, sy0, sx1, sy1; int sel_page;
        if (annot_select.kind != SEL_ANNOT_NONE &&
            selectedAnnotCount() == 1 &&
            selectedAnnotBBoxOrFalse(&sx0, &sy0, &sx1, &sy1, &sel_page) &&
            sel_page >= 0 && sel_page < page_count) {
            float rot = 0;
            gboolean show_resize = TRUE, show_rotate = TRUE;
            if (annot_select.kind == SEL_ANNOT_TEXT_ANNOT) {
                TextAnnot *t = (TextAnnot *)g_ptr_array_index(annots.text_annots, annot_select.index);
                rot = t->rotation;
                if (t->kind == TEXT_ANNOT_NOTE) { show_resize = FALSE; show_rotate = FALSE; }
            } else if (annot_select.kind == SEL_ANNOT_STROKE) {
                rot = ((Stroke *)g_ptr_array_index(annots.strokes, annot_select.index))->rotation;
            }

            double handles[9][2]; int n_handles;
            annot_selection_handle_positions(sx0, sy0, sx1, sy1, rot, show_resize, show_rotate, handles, &n_handles);

            auto to_canvas = [&](double p_x, double p_y, double *c_x, double *c_y) {
                double rxp, ryp;
                rotate_page_point(rotation, pages[sel_page].w_pt, pages[sel_page].h_pt, p_x, p_y, &rxp, &ryp);
                *c_x = pages[sel_page].x_offset + rxp * zoom;
                *c_y = pages[sel_page].y_offset + ryp * zoom;
            };

            int hit = -1;

            if (show_rotate && n_handles > (show_resize ? 8 : 0)) {
                int r_idx = n_handles - 1;
                double rhx, rhy;
                to_canvas(handles[r_idx][0], handles[r_idx][1], &rhx, &rhy);
                double d2 = (x - rhx) * (x - rhx) + (y - rhy) * (y - rhy);
                if (d2 <= 14.0 * 14.0) {
                    hit = r_idx;
                }
            }

            if (hit < 0 && show_resize && n_handles >= 8) {
                for (int i = 0; i < 8; i++) {
                    double hx, hy;
                    to_canvas(handles[i][0], handles[i][1], &hx, &hy);
                    double d2 = (x - hx) * (x - hx) + (y - hy) * (y - hy);
                    if (d2 <= 12.0 * 12.0) {
                        hit = i;
                        break;
                    }
                }
            }

            if (hit >= 0) {
                annot_select.active_handle = (show_resize && hit < 8) ? hit : 8;
                annot_select.dragging = TRUE;
                annot_select.handle_drag_start_x0 = sx0; annot_select.handle_drag_start_y0 = sy0;
                annot_select.handle_drag_start_x1 = sx1; annot_select.handle_drag_start_y1 = sy1;
                annot_select.handle_drag_start_rotation = rot;
                canvasPointToPageUnclamped(sel_page, x, y, &annot_select.anchor_px, &annot_select.anchor_py);
                beginAnnotDragSnapshot();
                LOG_UI("user interaction: select-tool handle %d grabbed, kind=%d, doc=%d", annot_select.active_handle, annot_select.kind, doc_id);
                return;
            }

            double spx, spy;
            canvasPointToPageUnclamped(sel_page, x, y, &spx, &spy);
            double test_px = spx, test_py = spy;
            if (fabs(rot) > 0.001f) {
                double cx = (sx0 + sx1) / 2.0, cy = (sy0 + sy1) / 2.0;
                double cos_neg = cos(-rot), sin_neg = sin(-rot);
                double rx = spx - cx, ry = spy - cy;
                test_px = cx + rx * cos_neg - ry * sin_neg;
                test_py = cy + rx * sin_neg + ry * cos_neg;
            }

            double c_pts[4][2];
            if (show_resize) {
                to_canvas(handles[0][0], handles[0][1], &c_pts[0][0], &c_pts[0][1]);
                to_canvas(handles[2][0], handles[2][1], &c_pts[1][0], &c_pts[1][1]);
                to_canvas(handles[4][0], handles[4][1], &c_pts[2][0], &c_pts[2][1]);
                to_canvas(handles[6][0], handles[6][1], &c_pts[3][0], &c_pts[3][1]);
            } else {
                to_canvas(sx0, sy0, &c_pts[0][0], &c_pts[0][1]);
                to_canvas(sx1, sy0, &c_pts[1][0], &c_pts[1][1]);
                to_canvas(sx1, sy1, &c_pts[2][0], &c_pts[2][1]);
                to_canvas(sx0, sy1, &c_pts[3][0], &c_pts[3][1]);
            }
            double min_border_dist = 1e9;
            for (int e = 0; e < 4; e++) {
                double d = point_to_segment_dist(x, y, c_pts[e][0], c_pts[e][1],
                                                 c_pts[(e + 1) % 4][0], c_pts[(e + 1) % 4][1]);
                if (d < min_border_dist) min_border_dist = d;
            }

            if (point_in_rect(test_px, test_py, sx0, sy0, sx1, sy1) || min_border_dist <= 8.0) {
                annot_select.active_handle = -2;
                annot_select.dragging = TRUE;

                annot_select.click_on_selected_body = TRUE;
                annot_select.handle_drag_start_x0 = sx0; annot_select.handle_drag_start_y0 = sy0;
                annot_select.handle_drag_start_x1 = sx1; annot_select.handle_drag_start_y1 = sy1;
                annot_select.handle_drag_start_rotation = rot;
                annot_select.anchor_px = spx;
                annot_select.anchor_py = spy;
                beginAnnotDragSnapshot();
                return;
            }
        }

        SelectedAnnotKind kind;
        int idx = findAnyAnnotAt(page_no, px, py, &kind);
        if (idx >= 0) {
            selectAnnotOnly(kind, idx);
            double bx0, by0, bx1, by1; int bp;
            if (selectedAnnotBBoxOrFalse(&bx0, &by0, &bx1, &by1, &bp)) {
                annot_select.active_handle = -2;
                annot_select.dragging = TRUE;
                annot_select.handle_drag_start_x0 = bx0; annot_select.handle_drag_start_y0 = by0;
                annot_select.handle_drag_start_x1 = bx1; annot_select.handle_drag_start_y1 = by1;
                annot_select.handle_drag_start_rotation = (kind == SEL_ANNOT_STROKE)
                    ? ((Stroke *)g_ptr_array_index(annots.strokes, idx))->rotation
                    : (kind == SEL_ANNOT_TEXT_ANNOT ? ((TextAnnot *)g_ptr_array_index(annots.text_annots, idx))->rotation : 0);
                beginAnnotDragSnapshot();

                if (kind == SEL_ANNOT_TEXT_ANNOT &&
                    ((TextAnnot *)g_ptr_array_index(annots.text_annots, idx))->kind == TEXT_ANNOT_NOTE)
                    annot_select.click_on_selected_body = TRUE;
            }
            LOG_UI("user interaction: select-tool select annot, kind=%d, index=%d, page=%d, doc=%d",
                   kind, idx, page_no, doc_id);
            gtk_widget_queue_draw(ui.drawing_area);
            return;
        }

        clearAnnotSelection();
        return;
    }

    if (annots.tool == ANNOT_TOOL_ERASER) {
        annots.drawing = FALSE;
        annots.erasing = page_no >= 0;
        annots.erase_page = page_no;
        annots.erase_last_px = px; annots.erase_last_py = py;
        annots.erase_pushed_undo = FALSE;
        int idx = findStrokeAt(page_no, px, py);
        if (idx >= 0) {
            LOG_UI("user interaction: erase stroke %d on page %d, doc=%d", idx, page_no, doc_id);
            pushUndoCheckpoint();
            removeStrokeAt((guint)idx);
            gtk_widget_queue_draw(ui.drawing_area);
            return;
        }
        if (erase_text_markups_along(this, page_no, px, py, px, py) > 0) {
            LOG_UI("user interaction: erase text markup span on page %d, doc=%d", page_no, doc_id);
            return;
        }
        int tidx = findTextAnnotAt(page_no, px, py);
        if (tidx >= 0) {
            LOG_UI("user interaction: erase text annot %d on page %d, doc=%d", tidx, page_no, doc_id);
            pushUndoCheckpoint();
            removeTextAnnotAt((guint)tidx);
            gtk_widget_queue_draw(ui.drawing_area);
        }
        return;
    }

    if (annots.tool == ANNOT_TOOL_NOTE || annots.tool == ANNOT_TOOL_FREETEXT) {
        annots.drawing = FALSE;
        pushUndoCheckpoint();
        gboolean is_note = annots.tool == ANNOT_TOOL_NOTE;
        TextAnnot *t = g_new0(TextAnnot, 1);
        t->page_no = page_no;
        t->kind = is_note ? TEXT_ANNOT_NOTE : TEXT_ANNOT_FREETEXT;
        t->x0 = px; t->y0 = py;
        t->x1 = px + (is_note ? 18.0 : 180.0);
        t->y1 = py + (is_note ? 18.0 : 60.0);
        t->color[0] = annots.color[0]; t->color[1] = annots.color[1]; t->color[2] = annots.color[2];
        t->contents = g_strdup("");
        g_ptr_array_add(annots.text_annots, t);
        annots.dirty = TRUE;
        update_tab_dirty_marker(this);
        LOG_UI("user interaction: %s placed, page=%d, doc=%d", is_note ? "note" : "freetext", page_no, doc_id);
        openTextAnnotEditor((int)annots.text_annots->len - 1);

        annots.tool = ANNOT_TOOL_SELECT;
        selectAnnotOnly(SEL_ANNOT_TEXT_ANNOT, (int)annots.text_annots->len - 1);
        toolbar_bars_sync(app);
        gtk_widget_queue_draw(ui.drawing_area);
        return;
    }

    if (annots.poly_building && annots.strokes->len > 0) {
        annots.drawing = FALSE;
        Stroke *ps = (Stroke *)g_ptr_array_index(annots.strokes, annots.strokes->len - 1);
        double tol = 8.0 / (zoom > 0.01f ? zoom : 1.0f);
        AnnotPt last = ps->pts[ps->n_pts - 1];
        AnnotPt first = ps->pts[0];
        if (page_no != ps->page_no) return;
        if (ps->cloud > 0) {
            cloud_complete(this, ps, px, py);
            return;
        }
        if (fabs(px - last.x) < tol && fabs(py - last.y) < tol) {
            polyFinish(TRUE);
            return;
        }
        if (ps->shape == ANNOT_SHAPE_POLYGON && ps->n_pts >= 3 &&
            fabs(px - first.x) < tol && fabs(py - first.y) < tol) {
            polyFinish(TRUE);
            return;
        }
        if (ps->n_pts == ps->cap_pts) {
            ps->cap_pts *= 2;
            ps->pts = g_renew(AnnotPt, ps->pts, ps->cap_pts);
        }
        ps->pts[ps->n_pts].x = px;
        ps->pts[ps->n_pts].y = py;
        ps->n_pts++;
        gtk_widget_queue_draw(ui.drawing_area);
        return;
    }

    {
        SelectedAnnotKind kind;

        int idx = findAnyAnnotAt(page_no, px, py, &kind);
        if (idx >= 0) {
            annots.drawing = FALSE;
            selectAnnotOnly(kind, idx);
            annots.tool = ANNOT_TOOL_SELECT;

#ifdef PDFVIEWER_WITH_ANNOTATIONS
            if (app) toolbar_bars_open(app, TOOLBAR_BAR_ANNOT);
#endif
            LOG_UI("user interaction: drawing tool switched to select on existing annot, kind=%d, index=%d, page=%d, doc=%d",
                   kind, idx, page_no, doc_id);
            gtk_widget_queue_draw(ui.drawing_area);
            return;
        }
    }

    pushUndoCheckpoint();
    Stroke *s = g_new0(Stroke, 1);
    s->page_no = page_no;
    s->is_highlight = (annots.tool == ANNOT_TOOL_HIGHLIGHT);
    s->shape = shape_for_tool(annots.tool);
    s->cloud = annots.tool == ANNOT_TOOL_CLOUD ? CLOUD_INTENSITY_DEFAULT : 0.0f;
    s->color[0] = annots.color[0];
    s->color[1] = annots.color[1];
    s->color[2] = annots.color[2];
    int width_idx = (annots.markup_width_idx >= 0 && annots.markup_width_idx < MARKUP_WIDTHS_N)
        ? annots.markup_width_idx : MARKUP_WIDTH_DEFAULT_IDX;
    s->width_pt = s->is_highlight ? 10.0 : MARKUP_WIDTHS[width_idx];
    s->cap_pts = 32;
    s->pts = g_new(AnnotPt, s->cap_pts);
    s->pts[0].x = px;
    s->pts[0].y = py;
    s->n_pts = 1;
    if (is_two_point_shape(s->shape)) {

        s->pts[1] = s->pts[0];
        s->n_pts = 2;
    }
    g_ptr_array_add(annots.strokes, s);
    if (s->shape == ANNOT_SHAPE_POLYGON || s->shape == ANNOT_SHAPE_POLYLINE) {

        annots.poly_building = TRUE;
        annots.poly_cursor_x = px;
        annots.poly_cursor_y = py;
        annots.drawing = FALSE;
        gtk_widget_queue_draw(ui.drawing_area);
        LOG_UI("user interaction: %s begin, page=%d, doc=%d", pdfviewer_annot_tool_name(annots.tool), page_no, doc_id);
        return;
    }
    annots.drawing = TRUE;
    LOG_UI("user interaction: %s begin, page=%d, doc=%d", pdfviewer_annot_tool_name(annots.tool), page_no, doc_id);
}

void Tab::polyFinish(gboolean commit) {
    if (!annots.poly_building) return;
    annots.poly_building = FALSE;
    annots.drawing = FALSE;
    if (annots.strokes->len == 0) return;
    Stroke *s = (Stroke *)g_ptr_array_index(annots.strokes, annots.strokes->len - 1);
    int min_pts = (s->shape == ANNOT_SHAPE_POLYGON) ? 3 : 2;
    if (!commit || s->n_pts < min_pts) {
        g_ptr_array_remove_index(annots.strokes, annots.strokes->len - 1);
        free_stroke(s);
    } else {
        annots.dirty = TRUE;
        update_tab_dirty_marker(this);
        LOG_UI("user interaction: %s end, %d points, page=%d, doc=%d",
               pdfviewer_annot_tool_name(annots.tool), s->n_pts, s->page_no, doc_id);
    }
    gtk_widget_queue_draw(ui.drawing_area);

    if (!commit && app) toolbar_bars_sync(app);
}

void Tab::polyUpdateCursor(double cx, double cy) {
    if (!annots.poly_building || annots.strokes->len == 0) return;
    Stroke *s = (Stroke *)g_ptr_array_index(annots.strokes, annots.strokes->len - 1);
    canvasPointToPage(s->page_no, cx, cy, &annots.poly_cursor_x, &annots.poly_cursor_y);
    gtk_widget_queue_draw(ui.drawing_area);
}

void Tab::annotDragUpdate(double offset_x, double offset_y) {
    if (annots.poly_building && annots.strokes->len > 0 &&
        ((Stroke *)g_ptr_array_index(annots.strokes, annots.strokes->len - 1))->cloud > 0) {
        polyUpdateCursor(sel.start_cx + offset_x, sel.start_cy + offset_y);
        return;
    }
    if (annots.erasing) {
        double px, py;
        canvasPointToPage(annots.erase_page, sel.start_cx + offset_x, sel.start_cy + offset_y, &px, &py);
        erase_text_markups_along(this, annots.erase_page, annots.erase_last_px, annots.erase_last_py, px, py);
        annots.erase_last_px = px; annots.erase_last_py = py;
        return;
    }
    if (annot_select.marquee_active) {
        double px, py;
        canvasPointToPageUnclamped(annot_select.marquee_page, sel.start_cx + offset_x, sel.start_cy + offset_y, &px, &py);
        annot_select.marquee_x1 = px; annot_select.marquee_y1 = py;
        gtk_widget_queue_draw(ui.drawing_area);
        return;
    }
    if (annot_select.dragging) {
        annot_select.drag_cursor_cx = sel.start_cx + offset_x;
        annot_select.drag_cursor_cy = sel.start_cy + offset_y;
    }
    if (annot_select.dragging && annot_select.active_handle == -2 && selectedAnnotCount() > 1) {

        double gx0, gy0, gx1, gy1; int gp;
        if (!selectionBBox(&gx0, &gy0, &gx1, &gy1, &gp)) return;
        double px, py;
        canvasPointToPageUnclamped(gp, sel.start_cx + offset_x, sel.start_cy + offset_y, &px, &py);
        double dx = px - annot_select.anchor_px, dy = py - annot_select.anchor_py;
        moveSelectedAnnotsBy(dx - annot_select.group_applied_dx, dy - annot_select.group_applied_dy);
        annot_select.group_applied_dx = dx; annot_select.group_applied_dy = dy;
        gtk_widget_queue_draw(ui.drawing_area);
        return;
    }
    if (annot_select.dragging) {
        double bx0, by0, bx1, by1; int sp;
        if (!selectedAnnotBBoxOrFalse(&bx0, &by0, &bx1, &by1, &sp)) return;
        double cx = sel.start_cx + offset_x, cy = sel.start_cy + offset_y;
        double px, py;

        canvasPointToPageUnclamped(sp, cx, cy, &px, &py);
        double dx = px - annot_select.anchor_px, dy = py - annot_select.anchor_py;

        if (annot_select.active_handle == -2) {
            applyRectToSelectedAnnot(annot_select.handle_drag_start_x0 + dx, annot_select.handle_drag_start_y0 + dy,
                                      annot_select.handle_drag_start_x1 + dx, annot_select.handle_drag_start_y1 + dy);
        } else if (annot_select.active_handle >= 0 && annot_select.active_handle <= 7) {
            double rot = annot_select.handle_drag_start_rotation;
            double cos_r = cos(rot);
            double sin_r = sin(rot);

            double ldx = dx * cos_r + dy * sin_r;
            double ldy = -dx * sin_r + dy * cos_r;

            double orig_w = annot_select.handle_drag_start_x1 - annot_select.handle_drag_start_x0;
            double orig_h = annot_select.handle_drag_start_y1 - annot_select.handle_drag_start_y0;
            double lx0 = -orig_w / 2.0, lx1 = orig_w / 2.0;
            double ly0 = -orig_h / 2.0, ly1 = orig_h / 2.0;

            switch (annot_select.active_handle) {
                case 0: lx0 += ldx; ly0 += ldy; break;
                case 1: ly0 += ldy; break;
                case 2: lx1 += ldx; ly0 += ldy; break;
                case 3: lx1 += ldx; break;
                case 4: lx1 += ldx; ly1 += ldy; break;
                case 5: ly1 += ldy; break;
                case 6: lx0 += ldx; ly1 += ldy; break;
                case 7: lx0 += ldx; break;
            }

            const double min_size = 4.0;
            if (lx1 - lx0 < min_size) {
                if (annot_select.active_handle == 0 || annot_select.active_handle == 6 || annot_select.active_handle == 7) {
                    lx0 = lx1 - min_size;
                } else if (annot_select.active_handle == 2 || annot_select.active_handle == 3 || annot_select.active_handle == 4) {
                    lx1 = lx0 + min_size;
                }
            }
            if (ly1 - ly0 < min_size) {
                if (annot_select.active_handle == 0 || annot_select.active_handle == 1 || annot_select.active_handle == 2) {
                    ly0 = ly1 - min_size;
                } else if (annot_select.active_handle == 4 || annot_select.active_handle == 5 || annot_select.active_handle == 6) {
                    ly1 = ly0 + min_size;
                }
            }

            double d_lcx = (lx0 + lx1) / 2.0;
            double d_lcy = (ly0 + ly1) / 2.0;
            double nlw = lx1 - lx0;
            double nlh = ly1 - ly0;

            double orig_cx = (annot_select.handle_drag_start_x0 + annot_select.handle_drag_start_x1) / 2.0;
            double orig_cy = (annot_select.handle_drag_start_y0 + annot_select.handle_drag_start_y1) / 2.0;
            double ncx = orig_cx + d_lcx * cos_r - d_lcy * sin_r;
            double ncy = orig_cy + d_lcx * sin_r + d_lcy * cos_r;

            double nx0 = ncx - nlw / 2.0;
            double nx1 = ncx + nlw / 2.0;
            double ny0 = ncy - nlh / 2.0;
            double ny1 = ncy + nlh / 2.0;

            applyRectToSelectedAnnot(nx0, ny0, nx1, ny1);
        } else if (annot_select.active_handle == 8) {
            double cx0 = (annot_select.handle_drag_start_x0 + annot_select.handle_drag_start_x1) / 2.0;
            double cy0 = (annot_select.handle_drag_start_y0 + annot_select.handle_drag_start_y1) / 2.0;
            double ang_start = atan2(annot_select.anchor_py - cy0, annot_select.anchor_px - cx0);
            double ang_cur = atan2(py - cy0, px - cx0);
            setSelectedAnnotRotation(annot_select.handle_drag_start_rotation + (float)(ang_cur - ang_start));
        }
        gtk_widget_queue_draw(ui.drawing_area);
        return;
    }
    if (!annots.drawing || annots.strokes->len == 0) return;
    Stroke *s = (Stroke *)g_ptr_array_index(annots.strokes, annots.strokes->len - 1);
    double cx = sel.start_cx + offset_x;
    double cy = sel.start_cy + offset_y;
    double px, py;
    canvasPointToPage(s->page_no, cx, cy, &px, &py);

    if (is_two_point_shape(s->shape)) {

        s->pts[1].x = px;
        s->pts[1].y = py;
        gtk_widget_queue_draw(ui.drawing_area);
        return;
    }

    AnnotPt last = s->pts[s->n_pts - 1];
    if (fabs(px - last.x) < 0.5 && fabs(py - last.y) < 0.5) return;

    if (s->n_pts == s->cap_pts) {
        s->cap_pts *= 2;
        s->pts = g_renew(AnnotPt, s->pts, s->cap_pts);
    }
    s->pts[s->n_pts].x = px;
    s->pts[s->n_pts].y = py;
    s->n_pts++;
    gtk_widget_queue_draw(ui.drawing_area);
}

void Tab::annotDragEnd() {

    if (annots.poly_building && annots.strokes->len > 0) {
        Stroke *s = (Stroke *)g_ptr_array_index(annots.strokes, annots.strokes->len - 1);
        if (s->cloud > 0) {
            cloud_complete(this, s, annots.poly_cursor_x, annots.poly_cursor_y);
            return;
        }
    }
    if (annots.erasing) { annots.erasing = FALSE; return; }
    if (annot_select.marquee_active) {

        annot_select.marquee_active = FALSE;
        int added = addAnnotsTouchingRect(annot_select.marquee_page, annot_select.marquee_x0, annot_select.marquee_y0, annot_select.marquee_x1, annot_select.marquee_y1);
        if (added > 0) pullStyleFromSelection();
        LOG_UI("user interaction: select-tool marquee added %d annotation(s), now %d selected, doc=%d",
               added, selectedAnnotCount(), doc_id);
        gtk_widget_queue_draw(ui.drawing_area);
        return;
    }
    if (annot_select.dragging && annot_select.active_handle == -2 && selectedAnnotCount() > 1) {
        annot_select.dragging = FALSE;
        annot_select.active_handle = -1;
        gboolean moved = fabs(annot_select.group_applied_dx) > 0.01 || fabs(annot_select.group_applied_dy) > 0.01;
        if (moved) {
            dropSelectionOnPage();
            annots.dirty = TRUE;
            update_tab_dirty_marker(this);
            LOG_UI("user interaction: select-tool group move end (%d annotations), doc=%d", selectedAnnotCount(), doc_id);
        } else if (annot_select.group_press_on_member) {

            selectAnnotOnly(annot_select.kind, annot_select.index);
            pullStyleFromSelection();
        }
        annot_select.group_press_on_member = FALSE;
        annot_select.group_applied_dx = annot_select.group_applied_dy = 0.0;
        freeAnnotDragSnapshot();
        gtk_widget_queue_draw(ui.drawing_area);
        return;
    }
    if (annot_select.dragging) {
        annot_select.dragging = FALSE;
        gboolean was_body_move = (annot_select.active_handle == -2);
        gboolean changed = FALSE;
        double x0, y0, x1, y1; int sp;
        if (selectedAnnotBBoxOrFalse(&x0, &y0, &x1, &y1, &sp)) {
            if (fabs(x0 - annot_select.handle_drag_start_x0) > 0.01 || fabs(y0 - annot_select.handle_drag_start_y0) > 0.01 ||
                fabs(x1 - annot_select.handle_drag_start_x1) > 0.01 || fabs(y1 - annot_select.handle_drag_start_y1) > 0.01)
                changed = TRUE;
        }
        float cur_rot = 0;
        if (annot_select.kind == SEL_ANNOT_STROKE && (guint)annot_select.index < annots.strokes->len)
            cur_rot = ((Stroke *)g_ptr_array_index(annots.strokes, annot_select.index))->rotation;
        else if (annot_select.kind == SEL_ANNOT_TEXT_ANNOT && (guint)annot_select.index < annots.text_annots->len)
            cur_rot = ((TextAnnot *)g_ptr_array_index(annots.text_annots, annot_select.index))->rotation;
        if (fabs(cur_rot - annot_select.handle_drag_start_rotation) > 0.001f) changed = TRUE;

        annot_select.active_handle = -1;

        if (!changed && was_body_move && annot_select.click_on_selected_body
            && annot_select.kind == SEL_ANNOT_TEXT_ANNOT) {
            freeAnnotDragSnapshot();
            openTextAnnotEditor(annot_select.index);
            return;
        }

        if (changed) {
            annots.dirty = TRUE;
            update_tab_dirty_marker(this);

            if (annot_select.kind == SEL_ANNOT_TEXT_ANNOT && (guint)annot_select.index < annots.text_annots->len) {
                TextAnnot *t = (TextAnnot *)g_ptr_array_index(annots.text_annots, annot_select.index);
                double rx0 = fmin(t->x0, t->x1), rx1 = fmax(t->x0, t->x1);
                double ry0 = fmin(t->y0, t->y1), ry1 = fmax(t->y0, t->y1);
                t->x0 = rx0; t->x1 = rx1;
                t->y0 = ry0; t->y1 = ry1;
                if (t->from_pdf) t->dirty = TRUE;
            }
            if (was_body_move) dropSelectionOnPage();
            LOG_UI("user interaction: select-tool move/resize/rotate end, kind=%d, doc=%d", annot_select.kind, doc_id);
        }
        freeAnnotDragSnapshot();
        return;
    }
    if (!annots.drawing) return;
    annots.drawing = FALSE;
    if (annots.strokes->len == 0) return;
    Stroke *s = (Stroke *)g_ptr_array_index(annots.strokes, annots.strokes->len - 1);
    if (is_two_point_shape(s->shape)) {
        double dx = s->pts[1].x - s->pts[0].x, dy = s->pts[1].y - s->pts[0].y;
        if (fabs(dx) < 2.0 && fabs(dy) < 2.0) {

            g_ptr_array_remove_index(annots.strokes, annots.strokes->len - 1);
            free_stroke(s);
            return;
        }
    } else if (s->n_pts < 2) {

        g_ptr_array_remove_index(annots.strokes, annots.strokes->len - 1);
        free_stroke(s);
        return;
    }
    annots.dirty = TRUE;
    update_tab_dirty_marker(this);
    LOG_UI("user interaction: %s end, %d points, page=%d, doc=%d",
           pdfviewer_annot_tool_name(annots.tool), s->n_pts, s->page_no, doc_id);
}

void on_pointer_motion(GtkEventControllerMotion *ctrl, double x, double y, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    if (!tab->doc_loaded) return;

    if (tab->pan.active) return;

    if (tab->annots.poly_building) tab->polyUpdateCursor(x, y);
    tab->ctrl_down = (gtk_event_controller_get_current_event_state(GTK_EVENT_CONTROLLER(ctrl)) & GDK_CONTROL_MASK) != 0;
    tab->updateHoverCursor(x, y);
}

static GtkTextView *find_child_text_view(GtkWidget *w);
static gboolean is_double_click_since(GtkWidget *w, gint64 since);
static void schedule_editor_word_pick(Tab *tab, GtkWidget *tv, double x, double y);

static gboolean press_inside_open_text_box(Tab *tab, double x, double y) {
    int i = tab->annots.text_annot_editor_index;
    if (!tab->annots.text_annot_editor || i < 0 || i >= (int)tab->annots.text_annots->len) return FALSE;
    const TextAnnot *t = (const TextAnnot *)g_ptr_array_index(tab->annots.text_annots, i);
    if (t->kind != TEXT_ANNOT_FREETEXT || tab->pageAt(x, y) != t->page_no) return FALSE;
    double px, py;
    tab->canvasPointToPage(t->page_no, x, y, &px, &py);
    double cx = (t->x0 + t->x1) / 2.0, cy = (t->y0 + t->y1) / 2.0;
    double co = cos(-t->rotation), si = sin(-t->rotation);
    double qx = cx + (px - cx) * co - (py - cy) * si, qy = cy + (px - cx) * si + (py - cy) * co;
    return qx >= t->x0 && qx <= t->x1 && qy >= t->y0 && qy <= t->y1;
}

void on_select_begin(GtkGestureDrag *gesture, double x, double y, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    if (!tab->doc_loaded) return;
    const gint64 previous_press = tab->canvas_press_time;
    if (gtk_gesture_single_get_current_button(GTK_GESTURE_SINGLE(gesture)) == GDK_BUTTON_PRIMARY) {
        tab->canvas_press_time = g_get_monotonic_time();
        tab->canvas_press_x = x;
        tab->canvas_press_y = y;
    }

    guint button = gtk_gesture_single_get_current_button(GTK_GESTURE_SINGLE(gesture));
    if (button != GDK_BUTTON_PRIMARY) return;

#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS

    if (gtk_event_controller_get_current_event_state(GTK_EVENT_CONTROLLER(gesture)) & GDK_CONTROL_MASK) {
        int page = tab->pageAt(x, y);
        double lx, ly;
        tab->canvasPointToPage(page, x, y, &lx, &ly);
        int linked = tab->linkedTextAt(page, lx, ly);
        if (linked >= 0) {
            gtk_gesture_set_state(GTK_GESTURE(gesture), GTK_EVENT_SEQUENCE_DENIED);
            tab->openAnnotLink(linked);
            return;
        }
    }
#endif

    if (press_inside_open_text_box(tab, x, y)) {
        GtkWidget *tv = GTK_WIDGET(find_child_text_view(tab->annots.text_annot_editor));
        if (tv) {
            gtk_widget_grab_focus(tv);
            if (is_double_click_since(tv, previous_press)) schedule_editor_word_pick(tab, tv, x, y);
        }
        LOG_UI("user interaction: press inside the open text box reached the page, doc=%d", tab->doc_id);
        gtk_gesture_set_state(GTK_GESTURE(gesture), GTK_EVENT_SEQUENCE_DENIED);
        return;
    }

    if (tab->annots.text_annot_editor) {
        int closed_idx = tab->annots.text_annot_editor_index;
        tab->closeTextAnnotEditor(TRUE);
        tab->selectAnnotOnly(SEL_ANNOT_TEXT_ANNOT, closed_idx);
        tab->annots.tool = ANNOT_TOOL_SELECT;
        tab->pullStyleFromSelection();
        if (tab->app) toolbar_bars_sync(tab->app);
        gtk_widget_queue_draw(tab->ui.drawing_area);
        return;
    }

    if (tab->annots.tool != ANNOT_TOOL_NONE) {
        tab->clearSelection();
        {
            GdkModifierType mods = gtk_event_controller_get_current_event_state(GTK_EVENT_CONTROLLER(gesture));
            tab->annotDragBegin(x, y, (mods & GDK_SHIFT_MASK) != 0);
        }
        tab->pullStyleFromSelection();
        return;
    }

    {
        GdkModifierType mods = gtk_event_controller_get_current_event_state(GTK_EVENT_CONTROLLER(gesture));
        if ((mods & GDK_SHIFT_MASK) && tab->sel.page >= 0 && format_supports(tab->format, FEATURE_TEXT_SELECTION)) {
            tab->click_link = NULL;
            tab->click_3d_annot = NULL;
            tab->click_field_page = -1;
            tab->click_field_index = -1;
            tab->click_text_annot_index = -1;
            tab->click_any_annot_index = -1;
            tab->sel.word_pending = FALSE;
            tab->sel.start_cx = x;
            tab->sel.start_cy = y;
            tab->sel.extending = TRUE;
            tab->sel.active = TRUE;
            tab->setSelFocusAtCanvas(x, y);
            tab->requestSelectUpdate(TRUE);
            tab->updateSelPointer(x, y);
            tab->startSelAutoscroll();
            LOG_UI("user interaction: shift-click extends selection, doc=%d pages=%d-%d",
                   tab->doc_id, tab->sel.page, tab->sel.end_page);
            return;
        }
    }

    tab->clearSelection();
    tab->sel.start_cx = x;
    tab->sel.start_cy = y;
    tab->sel.page = tab->pageAt(x, y);
    tab->sel.end_page = tab->sel.page;
    tab->canvasPointToPage(tab->sel.page, x, y, &tab->sel.ax, &tab->sel.ay);
    tab->sel.bx = tab->sel.ax;
    tab->sel.by = tab->sel.ay;

    tab->click_link = (!tab->protected_mode && format_supports(tab->format, FEATURE_LINKS))
        ? tab->findLinkAt(tab->sel.page, tab->sel.ax, tab->sel.ay) : NULL;
    tab->click_3d_annot = (!tab->protected_mode && !tab->click_link)
        ? tab->find3DAnnotAt(tab->sel.page, tab->sel.ax, tab->sel.ay) : NULL;

    tab->click_field_page = -1;
    tab->click_field_index = -1;
    if (!tab->protected_mode && !tab->click_link && !tab->click_3d_annot && format_supports(tab->format, FEATURE_FORMS)) {
        FormFieldInfo *field = tab->findFormFieldAt(tab->sel.page, tab->sel.ax, tab->sel.ay);
        if (field) {
            tab->click_field_page = tab->sel.page;
            tab->click_field_index = (int)(field - tab->pages[tab->sel.page].form_fields);
        }
    }

    tab->click_text_annot_index = -1;
    if (!tab->protected_mode && !tab->click_link && !tab->click_3d_annot && tab->click_field_page < 0
        && format_supports(tab->format, FEATURE_ANNOTATE)) {
        tab->click_text_annot_index = tab->findTextAnnotAt(tab->sel.page, tab->sel.ax, tab->sel.ay);
    }

    tab->click_any_annot_index = -1;
    if (!tab->protected_mode && !tab->click_link && !tab->click_3d_annot && tab->click_field_page < 0
        && tab->click_text_annot_index < 0 && format_supports(tab->format, FEATURE_ANNOTATE)) {

        tab->click_any_annot_index = tab->findAnyAnnotAt(tab->sel.page, tab->sel.ax, tab->sel.ay, &tab->click_any_annot_kind);
    }

    if (tab->click_3d_annot) {

        tab->is_orbiting_3d = TRUE;
        tab->orbit_start_yaw = tab->click_3d_annot->user_yaw;
        tab->orbit_start_pitch = tab->click_3d_annot->user_pitch;
        LOG_UI("user interaction: 3D orbit begin, doc=%d page=%d", tab->doc_id, tab->sel.page);
        return;
    }

    if (!format_supports(tab->format, FEATURE_TEXT_SELECTION)) return;

    tab->sel.active = TRUE;
    tab->updateSelPointer(x, y);
    tab->startSelAutoscroll();
    LOG_UI("user interaction: selection begin, doc=%d page=%d", tab->doc_id, tab->sel.page);
}

void on_select_update(GtkGestureDrag *gesture, double offset_x, double offset_y, gpointer user_data) {
    (void)gesture;
    Tab *tab = (Tab *)user_data;
    if (tab->annots.tool != ANNOT_TOOL_NONE) { tab->annotDragUpdate(offset_x, offset_y); return; }
    if (tab->is_orbiting_3d) {
        Annot3DInfo *a = tab->click_3d_annot;
        a->user_yaw = tab->orbit_start_yaw + (float)offset_x * ORBIT_3D_SENSITIVITY;
        a->user_pitch = tab->orbit_start_pitch + (float)offset_y * ORBIT_3D_SENSITIVITY;
        gtk_widget_queue_draw(tab->ui.drawing_area);
        return;
    }
    if (!tab->sel.active) return;

    double cx = tab->sel.start_cx + offset_x;
    double cy = tab->sel.start_cy + offset_y;
    tab->updateSelPointer(cx, cy);
    tab->setSelFocusAtCanvas(cx, cy);
    tab->requestSelectUpdate(FALSE);
}

static void on_3d_error_dialog_done(GObject *source, GAsyncResult *res, gpointer user_data) {
    char *detail = (char *)user_data;
    GError *error = NULL;
    int choice = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), res, &error);
    if (error) {

        g_clear_error(&error);
    } else if (choice == 1) {
        GdkDisplay *display = gdk_display_get_default();
        if (display) gdk_clipboard_set_text(gdk_display_get_clipboard(display), detail);
        LOG_UI("user interaction: copied 3D error detail to clipboard");
    }
    g_free(detail);
}

static void show_3d_error_dialog(Tab *tab, Annot3DInfo *annot3d, int page) {

    char *size_str = g_strdup_printf("%" G_GSIZE_FORMAT, annot3d->size);
    char *detail = annot3d->stream_format
        ? g_strdup_printf(_("%s\n\nFormat declared in the PDF: %s\nSize of the /3DD stream: %s bytes"),
                          annot3d->mesh_error, annot3d->stream_format, size_str)
        : g_strdup(annot3d->mesh_error);
    g_free(size_str);

    if (tab->path && page >= 0) {
        char *base = g_path_get_basename(tab->path);
        char *file_line = g_strdup_printf(_("File: %s, page %d"), base, page + 1);
        char *with_file = g_strdup_printf("%s\n%s", detail, file_line);
        g_free(detail);
        g_free(file_line);
        g_free(base);
        detail = with_file;
    }

    GtkAlertDialog *err_dialog = gtk_alert_dialog_new("%s", _("Unable to display the 3D model"));
    gtk_alert_dialog_set_detail(err_dialog, detail);
    const char *buttons[] = { _("Close"), _("Copy details"), NULL };
    gtk_alert_dialog_set_buttons(err_dialog, buttons);
    gtk_alert_dialog_set_default_button(err_dialog, 0);
    gtk_alert_dialog_set_cancel_button(err_dialog, 0);
    gtk_alert_dialog_choose(err_dialog, GTK_WINDOW(tab->app->window), NULL,
                            on_3d_error_dialog_done, detail);
    g_object_unref(err_dialog);
}

void on_select_end(GtkGestureDrag *gesture, double offset_x, double offset_y, gpointer user_data) {
    (void)gesture;
    Tab *tab = (Tab *)user_data;
    if (tab->annots.tool != ANNOT_TOOL_NONE) { tab->annotDragEnd(); return; }

    if (tab->is_orbiting_3d) {
        tab->is_orbiting_3d = FALSE;

        if (fabs(offset_x) < 3 && fabs(offset_y) < 3) {
            Annot3DInfo *annot3d = tab->click_3d_annot;
            annot3d->user_yaw = tab->orbit_start_yaw;
            annot3d->user_pitch = tab->orbit_start_pitch;

            if (annot3d->mesh_error) {
                LOG_UI("user interaction: click on failed 3D placeholder, doc=%d page=%d", tab->doc_id, tab->sel.page);
                show_3d_error_dialog(tab, annot3d, tab->sel.page);
            }
            tab->clearSelection();
        } else {
            LOG_UI("user interaction: 3D orbit end, doc=%d page=%d", tab->doc_id, tab->sel.page);
        }
        return;
    }
    if (!tab->sel.active) return;
    tab->sel.active = FALSE;
    tab->stopSelAutoscroll();
    gboolean word_pending = tab->sel.word_pending;
    tab->sel.word_pending = FALSE;
    gboolean extending = tab->sel.extending;
    tab->sel.extending = FALSE;
    if (extending && fabs(offset_x) < 3 && fabs(offset_y) < 3) {

        tab->requestSelectUpdate(TRUE);
        return;
    }

    if (fabs(offset_x) < 3 && fabs(offset_y) < 3) {
        LinkInfo *link = tab->click_link;
        int field_page = tab->click_field_page, field_index = tab->click_field_index;
        int text_annot_idx = tab->click_text_annot_index;
        SelectedAnnotKind any_annot_kind = tab->click_any_annot_kind;
        int any_annot_idx = tab->click_any_annot_index;
        tab->clearSelection();
        if (word_pending && !link && text_annot_idx < 0 && any_annot_idx < 0 && field_page < 0) {
            tab->selectWordAt(tab->sel.word_cx, tab->sel.word_cy);
        } else if (link) {
            tab->followLink(link);
        } else if (text_annot_idx >= 0) {
            tab->openTextAnnotEditor(text_annot_idx);
        } else if (any_annot_idx >= 0) {
            tab->selectAnnotOnly(any_annot_kind, any_annot_idx);
            tab->annots.tool = ANNOT_TOOL_SELECT;
            tab->pullStyleFromSelection();

#ifdef PDFVIEWER_WITH_ANNOTATIONS
            if (tab->app) toolbar_bars_open(tab->app, TOOLBAR_BAR_ANNOT);
#endif
            LOG_UI("user interaction: click on existing annot switched to select, kind=%d, index=%d, doc=%d",
                   any_annot_kind, any_annot_idx, tab->doc_id);
            gtk_widget_queue_draw(tab->ui.drawing_area);
        } else if (field_page >= 0) {
            FormFieldInfo *field = &tab->pages[field_page].form_fields[field_index];
            if (!field->is_read_only) {
                tab->forms.focused_page = field_page;
                tab->forms.focused_index = field_index;
                if (field->kind == FORM_FIELD_CHECKBOX || field->kind == FORM_FIELD_RADIOBUTTON) {
                    tab->toggleFormFieldAt(field_page, field_index);
                } else if (field->kind == FORM_FIELD_TEXT) {
                    tab->triggerEditFormField(field_page, field_index);
                } else if (field->kind == FORM_FIELD_COMBOBOX || field->kind == FORM_FIELD_LISTBOX) {
                    tab->openChoiceFieldPopover(field_page, field_index);
                } else if (field->kind == FORM_FIELD_BUTTON) {
                    tab->triggerPushButton(field_page, field_index);
                }
            }
        }
        return;
    }
    double cx = tab->sel.start_cx + offset_x;
    double cy = tab->sel.start_cy + offset_y;
    tab->setSelFocusAtCanvas(cx, cy);
    tab->requestSelectUpdate(TRUE);
    LOG_UI("user interaction: selection end, doc=%d pages=%d-%d", tab->doc_id, tab->sel.page, tab->sel.end_page);
}

void Tab::updateSelPointer(double cx, double cy) {
    if (!ui.scrolled) return;
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(ui.scrolled));
    sel.ptr_vx = cx - gtk_adjustment_get_value(hadj);
    sel.ptr_vy = cy - gtk_adjustment_get_value(vadj);
}

void Tab::triggerCopy() {
    startSelRange(TRUE, SEL_ACTION_NONE, 0);
}

void Tab::triggerSaveImage(int page_no, int image_index, gboolean to_clipboard) {
    if (page_no < 0 || page_no >= page_count || image_index < 0) return;
    LOG_UI("user interaction: %s image requested, doc=%d page=%d index=%d",
           to_clipboard ? "copy" : "save", doc_id, page_no, image_index);
    Job *job = g_new0(Job, 1);
    job->type = JOB_EXTRACT_IMAGE;
    job->doc_id = doc_id;
    job->page_no = page_no;
    job->image_index = image_index;
    job->image_to_clipboard = to_clipboard;
    app->pushJob(job);
}

void Tab::triggerShowExif(int page_no, int image_index) {
    if (page_no < 0 || page_no >= page_count || image_index < 0) return;
    LOG_UI("user interaction: exif data requested, doc=%d page=%d index=%d", doc_id, page_no, image_index);
    Job *job = g_new0(Job, 1);
    job->type = JOB_EXTRACT_EXIF;
    job->doc_id = doc_id;
    job->page_no = page_no;
    job->image_index = image_index;
    app->pushJob(job);
}

static gboolean idle_remove_text_annot_editor(gpointer user_data) {
    GtkWidget *w = (GtkWidget *)user_data;
    GtkWidget *fixed = gtk_widget_get_parent(w);
    if (fixed) gtk_fixed_remove(GTK_FIXED(fixed), w);
    return G_SOURCE_REMOVE;
}

static GtkTextView *find_child_text_view(GtkWidget *w) {
    if (!w) return NULL;
    if (GTK_IS_TEXT_VIEW(w)) return GTK_TEXT_VIEW(w);
    for (GtkWidget *child = gtk_widget_get_first_child(w); child; child = gtk_widget_get_next_sibling(child)) {
        GtkTextView *tv = find_child_text_view(child);
        if (tv) return tv;
    }
    return NULL;
}

static void grab_text_annot_editor_focus(GtkWidget *root) {
    GtkTextView *tv = find_child_text_view(root);
    if (tv && GTK_IS_WIDGET(tv)) gtk_widget_grab_focus(GTK_WIDGET(tv));
}

static gboolean idle_grab_text_annot_editor_focus(gpointer user_data) {
    GtkWidget *w = (GtkWidget *)user_data;
    if (editor_overlay_alive(w)) grab_text_annot_editor_focus(w);
    return G_SOURCE_REMOVE;
}

static void on_text_annot_editor_mapped(GtkWidget *w, gpointer user_data) {
    (void)user_data;
    grab_text_annot_editor_focus(w);
    g_signal_handlers_disconnect_by_func(w, (gpointer)on_text_annot_editor_mapped, user_data);
}

void Tab::closeTextAnnotEditor(gboolean commit) {
    if (!annots.text_annot_editor) return;
    GtkWidget *w = annots.text_annot_editor;
    int idx = annots.text_annot_editor_index;
    if (commit && idx >= 0 && idx < (int)annots.text_annots->len) {
        GtkTextView *tv = find_child_text_view(w);
        if (tv) {
            GtkTextBuffer *buf = gtk_text_view_get_buffer(tv);
            GtkTextIter start, end;
            gtk_text_buffer_get_bounds(buf, &start, &end);
            char *text = gtk_text_buffer_get_text(buf, &start, &end, FALSE);
            TextAnnot *t = (TextAnnot *)g_ptr_array_index(annots.text_annots, idx);

            gboolean rich = t->kind == TEXT_ANNOT_FREETEXT;
            char *rc = rich ? rich_text_view_serialize(tv) : NULL;
            gboolean changed = rich
                ? g_strcmp0((const char *)g_object_get_data(G_OBJECT(tv), "rt-orig-text"), text) != 0
                  || g_strcmp0((const char *)g_object_get_data(G_OBJECT(tv), "rt-orig-rich"), rc) != 0
                : g_strcmp0(t->contents, text) != 0;
            if (changed) {
                pushUndoCheckpoint();
                g_free(t->contents);
                t->contents = text;
                if (rich) {
                    g_free(t->rich_contents);
                    t->rich_contents = rc;
                    rc = NULL;
                }

                mark_from_pdf_dirty(this, &t->dirty, t->from_pdf, t->page_no);
                annots.dirty = TRUE;
                update_tab_dirty_marker(this);
                LOG_UI("user interaction: text annot commit, doc=%d page=%d index=%d", doc_id, t->page_no, idx);
            } else {
                g_free(text);
            }
            g_free(rc);
        }
    }
    g_object_remove_weak_pointer(G_OBJECT(w), (gpointer *)&annots.text_annot_editor);
    annots.text_annot_editor = NULL;
    annots.text_annot_editor_index = -1;
    editor_overlay_forget_tab(w, this);
    editor_overlay_drop_focus(w);
    gtk_widget_set_visible(w, FALSE);
    editor_overlay_idle(idle_remove_text_annot_editor, w);
    if (ui.drawing_area) gtk_widget_queue_draw(ui.drawing_area);
}

static void on_text_annot_editor_focus_leave(GtkEventControllerFocus *ctrl, gpointer user_data) {
    if (gtk_event_controller_focus_contains_focus(ctrl)) return;
    ((Tab *)user_data)->closeTextAnnotEditor(TRUE);
}

static gboolean on_text_annot_editor_key_pressed(GtkEventControllerKey *ctrl, guint keyval, guint keycode,
                                                  GdkModifierType state, gpointer user_data) {
    (void)ctrl; (void)keycode; (void)state;
    Tab *tab = (Tab *)user_data;
    if (keyval == GDK_KEY_Escape) {
        tab->closeTextAnnotEditor(FALSE);
        if (tab->ui.drawing_area) gtk_widget_grab_focus(tab->ui.drawing_area);
        return TRUE;
    }
    return FALSE;
}

struct NoteResizeData {
    Tab *tab;
    GtkWidget *card;
    double orig_x;
    double orig_y;
    double orig_w;
    double orig_h;
    gboolean flipped_y;
    double start_fx;
    double start_fy;
    double last_dx;
    double last_dy;
};

static gboolean note_pointer_in_fixed(GtkGesture *gesture, Tab *tab, double x, double y, double *fx, double *fy) {
    GtkWidget *grip = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gesture));
    graphene_point_t in = GRAPHENE_POINT_INIT((float)x, (float)y), out;
    if (!grip || !tab->ui.canvas_fixed || !gtk_widget_compute_point(grip, tab->ui.canvas_fixed, &in, &out)) return FALSE;
    *fx = out.x;
    *fy = out.y;
    return TRUE;
}

static void on_note_resize_drag_begin(GtkGestureDrag *gesture, double start_x, double start_y, gpointer user_data) {
    NoteResizeData *d = (NoteResizeData *)user_data;
    int w = gtk_widget_get_width(d->card);
    int h = gtk_widget_get_height(d->card);
    if (w > 0) d->orig_w = w;
    if (h > 0) d->orig_h = h;
    double cx, cy;
    gtk_fixed_get_child_position(GTK_FIXED(d->tab->ui.canvas_fixed), d->card, &cx, &cy);
    d->orig_x = cx;
    d->orig_y = cy;
    if (!note_pointer_in_fixed(GTK_GESTURE(gesture), d->tab, start_x, start_y, &d->start_fx, &d->start_fy)) {
        d->start_fx = start_x;
        d->start_fy = start_y;
    }
    d->last_dx = d->last_dy = 0;
}

static void on_note_resize_drag_update(GtkGestureDrag *gesture, double offset_x, double offset_y, gpointer user_data) {
    NoteResizeData *d = (NoteResizeData *)user_data;
    double sx, sy, fx, fy;
    gtk_gesture_drag_get_start_point(gesture, &sx, &sy);
    if (note_pointer_in_fixed(GTK_GESTURE(gesture), d->tab, sx + offset_x, sy + offset_y, &fx, &fy)) {
        offset_x = fx - d->start_fx;
        offset_y = fy - d->start_fy;
    }
    d->last_dx = offset_x;
    d->last_dy = offset_y;
    double new_w = fmax(180.0, d->orig_w + offset_x);
    if (!d->flipped_y) {
        double new_h = fmax(100.0, d->orig_h + offset_y);
        gtk_widget_set_size_request(d->card, (int)new_w, (int)new_h);
    } else {

        double new_h = fmax(100.0, d->orig_h - offset_y);
        double new_y = d->orig_y - (new_h - d->orig_h);
        gtk_fixed_move(GTK_FIXED(d->tab->ui.canvas_fixed), d->card, d->orig_x, new_y);
        gtk_widget_set_size_request(d->card, (int)new_w, (int)new_h);
    }
}

static void on_note_resize_drag_end(GtkGestureDrag *gesture, double offset_x, double offset_y, gpointer user_data) {
    (void)gesture; (void)offset_x; (void)offset_y;
    NoteResizeData *d = (NoteResizeData *)user_data;
    if (d->flipped_y) {
        double new_h = fmax(100.0, d->orig_h - d->last_dy);
        d->orig_y = d->orig_y - (new_h - d->orig_h);
        d->orig_h = new_h;
    }
}

static void on_note_resize_grip_draw(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer user_data) {
    (void)area; (void)user_data;
    cairo_set_source_rgba(cr, 0.5, 0.5, 0.5, 0.6);
    cairo_set_line_width(cr, 1.2);
    cairo_move_to(cr, width - 2, height - 10);
    cairo_line_to(cr, width - 10, height - 2);
    cairo_move_to(cr, width - 2, height - 6);
    cairo_line_to(cr, width - 6, height - 2);
    cairo_move_to(cr, width - 2, height - 2);
    cairo_line_to(cr, width - 2, height - 2);
    cairo_stroke(cr);
}

static void on_note_dot_draw(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer user_data) {
    (void)area;
    const double *col = (const double *)user_data;
    double r = (fmin(width, height) - 2.0) / 2.0;
    if (r <= 0) r = 4.0;
    cairo_arc(cr, width / 2.0, height / 2.0, r, 0, 2 * M_PI);
    cairo_set_source_rgb(cr, col[0], col[1], col[2]);
    cairo_fill_preserve(cr);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.35);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
}

struct NoteColorPickData {
    Tab *tab;
    int annot_index;
    GtkWidget *dot_widget;
};

struct NoteColorRequest {
    App *app;
    int doc_id;
    int annot_index;
    int page_no;
    double x0, y0;
    GWeakRef dot;
};

static void on_note_color_chosen_finish(GObject *source_object, GAsyncResult *res, gpointer user_data) {
    NoteColorRequest *req = (NoteColorRequest *)user_data;
    GdkRGBA *rgba = gtk_color_dialog_choose_rgba_finish(GTK_COLOR_DIALOG(source_object), res, NULL);
    Tab *tab = rgba && !req->app->ui_torn_down ? req->app->tabByDocId(req->doc_id) : NULL;
    if (tab && req->annot_index < (int)tab->annots.text_annots->len) {
        TextAnnot *t = (TextAnnot *)g_ptr_array_index(tab->annots.text_annots, req->annot_index);
        if (t->kind == TEXT_ANNOT_NOTE && t->page_no == req->page_no && t->x0 == req->x0 && t->y0 == req->y0) {
            t->color[0] = (double)rgba->red;
            t->color[1] = (double)rgba->green;
            t->color[2] = (double)rgba->blue;
            mark_from_pdf_dirty(tab, &t->dirty, t->from_pdf, t->page_no);
            tab->annots.dirty = TRUE;
            update_tab_dirty_marker(tab);
            LOG_UI("user interaction: note color changed, doc=%d index=%d", tab->doc_id, req->annot_index);
            GtkWidget *dot = (GtkWidget *)g_weak_ref_get(&req->dot);
            if (dot) {
                gtk_widget_queue_draw(dot);
                g_object_unref(dot);
            }
            if (tab->ui.drawing_area) gtk_widget_queue_draw(tab->ui.drawing_area);
        }
    }
    if (rgba) gdk_rgba_free(rgba);
    g_weak_ref_clear(&req->dot);
    delete req;
}

static void on_note_dot_clicked(GtkGestureClick *gesture, int n_press, double x, double y, gpointer user_data) {
    (void)gesture; (void)n_press; (void)x; (void)y;
    NoteColorPickData *orig = (NoteColorPickData *)user_data;
    if (orig->annot_index < 0 || orig->annot_index >= (int)orig->tab->annots.text_annots->len) return;
    TextAnnot *t = (TextAnnot *)g_ptr_array_index(orig->tab->annots.text_annots, orig->annot_index);

    NoteColorRequest *req = new NoteColorRequest{ orig->tab->app, orig->tab->doc_id, orig->annot_index,
                                                  t->page_no, t->x0, t->y0, {} };
    g_weak_ref_init(&req->dot, orig->dot_widget);

    GtkColorDialog *dialog = gtk_color_dialog_new();
    gtk_color_dialog_set_title(dialog, _("Note color"));
    gtk_color_dialog_set_with_alpha(dialog, FALSE);

    GdkRGBA initial_rgba = { (float)t->color[0], (float)t->color[1], (float)t->color[2], 1.0f };
    GtkRoot *root = gtk_widget_get_root(orig->dot_widget);
    GtkWindow *win = GTK_IS_WINDOW(root) ? GTK_WINDOW(root) : NULL;
    gtk_color_dialog_choose_rgba(dialog, win, &initial_rgba, NULL, on_note_color_chosen_finish, req);
    g_object_unref(dialog);
}

static void on_note_delete_clicked(GtkButton *b, gpointer user_data) {
    (void)b;
    Tab *tab = (Tab *)user_data;
    int idx = tab->annots.text_annot_editor_index;
    if (idx >= 0 && idx < (int)tab->annots.text_annots->len) {
        tab->removeTextAnnotAt((guint)idx);
        if (tab->ui.drawing_area) gtk_widget_queue_draw(tab->ui.drawing_area);
    }
}

static void note_card_placement(Tab *tab, TextAnnot *t, double aw, double ah,
                                double *out_x, double *out_y, gboolean *out_flipped_y) {
    PageInfo *p = &tab->pages[t->page_no];
    double rx0, ry0, rx1, ry1;
    rotate_page_rect(tab->rotation, p->w_pt, p->h_pt, t->x0, t->y0, t->x1, t->y1, &rx0, &ry0, &rx1, &ry1);
    double ax = p->x_offset + rx0 * tab->zoom + 18 * tab->zoom + 4;
    double ay = p->y_offset + ry0 * tab->zoom + 4;
    gboolean flipped_y = FALSE;
    if (ax + aw > p->x_offset + (p->w_pt * tab->zoom) && (p->x_offset + rx0 * tab->zoom - aw - 4) >= p->x_offset) {
        ax = p->x_offset + rx0 * tab->zoom - aw - 4;
    }
    if (ay + ah > p->y_offset + (p->h_pt * tab->zoom) && (p->y_offset + ry0 * tab->zoom - ah - 4) >= p->y_offset) {
        ay = p->y_offset + ry0 * tab->zoom - ah - 4;
        flipped_y = TRUE;
    }
    *out_x = ax;
    *out_y = ay;
    *out_flipped_y = flipped_y;
}

static void place_freetext_editor(Tab *tab, TextAnnot *t, GtkWidget *editor) {
    PageInfo *p = &tab->pages[t->page_no];

    GtkTextView *tv = find_child_text_view(editor);
    if (tv) {
        rich_text_view_set_base_font(tv, rich_text_base_font_px(tab->zoom), t->color);
    }
    double rx0, ry0, rx1, ry1;
    rotate_page_rect(tab->rotation, p->w_pt, p->h_pt, t->x0, t->y0, t->x1, t->y1, &rx0, &ry0, &rx1, &ry1);

    double bw = fabs(t->x1 - t->x0) * tab->zoom, bh = fabs(t->y1 - t->y0) * tab->zoom;
    double uw = fmax(bw, 20.0);
    double uh = fmax(bh, 14.0);
    double cx = p->x_offset + (rx0 + rx1) / 2.0 * tab->zoom;
    double cy = p->y_offset + (ry0 + ry1) / 2.0 * tab->zoom;
    gtk_widget_set_size_request(editor, (int)uw, (int)uh);

    graphene_point_t c = GRAPHENE_POINT_INIT((float)cx, (float)cy);

    graphene_point_t back = GRAPHENE_POINT_INIT((float)(-bw / 2.0), (float)(-bh / 2.0));
    GskTransform *tr = gsk_transform_translate(NULL, &c);

    tr = gsk_transform_rotate(tr, (tab->rotation & 3) * 90.0f + (float)(t->rotation * 180.0 / G_PI));
    tr = gsk_transform_translate(tr, &back);
    gtk_fixed_set_child_transform(GTK_FIXED(tab->ui.canvas_fixed), editor, tr);
    gsk_transform_unref(tr);
}

void Tab::repositionTextAnnotEditor() {
    if (!annots.text_annot_editor || annots.text_annot_editor_index < 0 || annots.text_annot_editor_index >= (int)annots.text_annots->len) return;
    TextAnnot *t = (TextAnnot *)g_ptr_array_index(annots.text_annots, annots.text_annot_editor_index);
    if (t->page_no < 0 || t->page_no >= page_count) return;

    if (t->kind == TEXT_ANNOT_NOTE) {
        int req_w = 0, req_h = 0;
        gtk_widget_get_size_request(annots.text_annot_editor, &req_w, &req_h);
        double ax, ay;
        gboolean flipped_y;
        note_card_placement(this, t, req_w, req_h, &ax, &ay, &flipped_y);
        gtk_fixed_move(GTK_FIXED(ui.canvas_fixed), annots.text_annot_editor, ax, ay);
        NoteResizeData *rd = (NoteResizeData *)g_object_get_data(G_OBJECT(annots.text_annot_editor), "note-resize-data");
        if (rd) {
            rd->orig_x = ax;
            rd->orig_y = ay;
            rd->flipped_y = flipped_y;
        }
    } else {
        place_freetext_editor(this, t, annots.text_annot_editor);
    }
}

#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS

static void on_link_editor_motion(GtkEventControllerMotion *ctrl, double, double, gpointer user_data) {
    ((Tab *)user_data)->setCtrlDown(
        (gtk_event_controller_get_current_event_state(GTK_EVENT_CONTROLLER(ctrl)) & GDK_CONTROL_MASK) != 0);
}

static void on_link_editor_pressed(GtkGestureClick *gesture, int, double, double, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    if (!(gtk_event_controller_get_current_event_state(GTK_EVENT_CONTROLLER(gesture)) & GDK_CONTROL_MASK)) return;
    gtk_gesture_set_state(GTK_GESTURE(gesture), GTK_EVENT_SEQUENCE_CLAIMED);
    tab->openAnnotLink(tab->annots.text_annot_editor_index);
}
#endif

void Tab::setCtrlDown(gboolean down) {
    ctrl_down = down;
    if (!doc_loaded) return;
    if (has_pointer) updateHoverCursor(last_pointer_x, last_pointer_y);
#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS
    int i = annots.text_annot_editor_index;
    if (annots.text_annot_editor && i >= 0 && i < (int)annots.text_annots->len &&
        ((TextAnnot *)g_ptr_array_index(annots.text_annots, i))->link_uri &&
        GTK_IS_SCROLLED_WINDOW(annots.text_annot_editor)) {
        GtkWidget *tv = gtk_scrolled_window_get_child(GTK_SCROLLED_WINDOW(annots.text_annot_editor));
        if (tv) gtk_widget_set_cursor_from_name(tv, down && !protected_mode ? "pointer" : "text");
    }
#endif
}

static gboolean select_word_in_text_view(GtkTextView *tv, double x, double y) {
    int bx, by;
    gtk_text_view_window_to_buffer_coords(tv, GTK_TEXT_WINDOW_WIDGET, (int)x, (int)y, &bx, &by);
    GtkTextIter start;
    if (!gtk_text_view_get_iter_at_location(tv, &start, bx, by) || !gtk_text_iter_inside_word(&start)) return FALSE;
    GtkTextIter end = start;
    if (!gtk_text_iter_starts_word(&start)) gtk_text_iter_backward_word_start(&start);
    gtk_text_iter_forward_word_end(&end);
    gtk_text_buffer_select_range(gtk_text_view_get_buffer(tv), &end, &start);
    return TRUE;
}

static gboolean is_double_click_since(GtkWidget *w, gint64 since) {
    int dclick_ms = 400;
    g_object_get(gtk_widget_get_settings(w), "gtk-double-click-time", &dclick_ms, NULL);
    return since != 0 && g_get_monotonic_time() - since <= (gint64)dclick_ms * 1000;
}

struct EditorWordPick {
    GtkWidget *canvas;
    double x, y;
    int ticks;
};

static gboolean editor_word_pick_tick(GtkWidget *tv, GdkFrameClock *, gpointer user_data) {
    EditorWordPick *pick = (EditorWordPick *)user_data;
    if (++pick->ticks < 2 || gtk_widget_get_width(tv) <= 0) return pick->ticks < 30 ? G_SOURCE_CONTINUE : G_SOURCE_REMOVE;
    graphene_point_t in = GRAPHENE_POINT_INIT((float)pick->x, (float)pick->y), out;
    if (gtk_widget_compute_point(pick->canvas, tv, &in, &out)) {
        gboolean found = select_word_in_text_view(GTK_TEXT_VIEW(tv), out.x, out.y);
        (void)found;
        LOG_UI("user interaction: double click in a text box, at=%.0f,%.0f word selected=%d", out.x, out.y, found);
    }
    return G_SOURCE_REMOVE;
}

static void schedule_editor_word_pick(Tab *tab, GtkWidget *tv, double x, double y) {
    gtk_widget_add_tick_callback(tv, editor_word_pick_tick, new EditorWordPick{ tab->ui.drawing_area, x, y, 0 },
                                 [](gpointer p) { delete (EditorWordPick *)p; });
}

static void on_editor_second_press(GtkGestureClick *gesture, int n_press, double x, double y, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    GtkWidget *tv = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gesture));
    gint64 since = tab->canvas_press_time;
    tab->canvas_press_time = 0;
    if (n_press != 1 || !is_double_click_since(tv, since)) return;
    graphene_point_t in = GRAPHENE_POINT_INIT((float)tab->canvas_press_x, (float)tab->canvas_press_y), out;
    if (!gtk_widget_compute_point(tab->ui.drawing_area, tv, &in, &out) || fabs(out.x - x) > 8 || fabs(out.y - y) > 8) return;
    schedule_editor_word_pick(tab, tv, tab->canvas_press_x, tab->canvas_press_y);
}

void Tab::openTextAnnotEditor(int index) {
    if (index < 0 || index >= (int)annots.text_annots->len) return;
    if (annots.text_annot_editor && annots.text_annot_editor_index == index) return;
    closeTextAnnotEditor(TRUE);

    TextAnnot *t = (TextAnnot *)g_ptr_array_index(annots.text_annots, index);
    if (t->page_no < 0 || t->page_no >= page_count) return;
    if (t->kind == TEXT_ANNOT_IMAGE) return;
    PageInfo *p = &pages[t->page_no];

    double rx0, ry0, rx1, ry1;
    rotate_page_rect(rotation, p->w_pt, p->h_pt, t->x0, t->y0, t->x1, t->y1, &rx0, &ry0, &rx1, &ry1);
    double ax = p->x_offset + rx0 * zoom;
    double ay = p->y_offset + ry0 * zoom;
    double aw, ah;

    GtkWidget *root_widget = NULL;
    GtkWidget *tv = gtk_text_view_new();
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(tv), GTK_WRAP_WORD_CHAR);
    GtkTextBuffer *buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv));
    if (t->kind == TEXT_ANNOT_FREETEXT) {

        rich_text_view_enable_formatting(GTK_TEXT_VIEW(tv));
        rich_text_view_load(GTK_TEXT_VIEW(tv), t->rich_contents, t->contents);

        GtkTextIter bs, be;
        gtk_text_buffer_get_bounds(buf, &bs, &be);
        g_object_set_data_full(G_OBJECT(tv), "rt-orig-text", gtk_text_buffer_get_text(buf, &bs, &be, FALSE), g_free);
        g_object_set_data_full(G_OBJECT(tv), "rt-orig-rich", rich_text_view_serialize(GTK_TEXT_VIEW(tv)), g_free);
    } else {
        gtk_text_buffer_set_text(buf, t->contents ? t->contents : "", -1);
    }

    if (t->kind == TEXT_ANNOT_NOTE) {
        aw = 240; ah = 150;
        gboolean flipped_y = FALSE;
        note_card_placement(this, t, aw, ah, &ax, &ay, &flipped_y);

        GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
        gtk_widget_add_css_class(card, "note-popup");

        GtkWidget *header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
        gtk_widget_add_css_class(header, "note-popup-header");

        GtkWidget *dot = gtk_drawing_area_new();
        gtk_widget_set_size_request(dot, 12, 12);
        gtk_widget_set_valign(dot, GTK_ALIGN_CENTER);
        gtk_widget_set_margin_start(dot, 2);
        gtk_widget_set_margin_end(dot, 4);
        gtk_widget_set_cursor_from_name(dot, "pointer");
        gtk_widget_set_tooltip_text(dot, _("Change note color..."));
        gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(dot), on_note_dot_draw, t->color, NULL);

        NoteColorPickData *pick_data = g_new0(NoteColorPickData, 1);
        pick_data->tab = this;
        pick_data->annot_index = index;
        pick_data->dot_widget = dot;
        g_object_set_data_full(G_OBJECT(dot), "note-color-pick-data", pick_data, g_free);

        GtkGesture *click = gtk_gesture_click_new();
        g_signal_connect(click, "released", G_CALLBACK(on_note_dot_clicked), pick_data);
        gtk_widget_add_controller(dot, GTK_EVENT_CONTROLLER(click));

        gtk_box_append(GTK_BOX(header), dot);

        GtkWidget *title = gtk_label_new(_("Note"));
        gtk_widget_add_css_class(title, "note-popup-title");
        gtk_box_append(GTK_BOX(header), title);

        GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_set_hexpand(spacer, TRUE);
        gtk_box_append(GTK_BOX(header), spacer);

        GtkWidget *del_btn = icon_asset_button("annot-clear", _("Delete note"));
        gtk_widget_add_css_class(del_btn, "note-popup-btn");
        g_signal_connect(del_btn, "clicked", G_CALLBACK(on_note_delete_clicked), this);
        gtk_box_append(GTK_BOX(header), del_btn);

        gtk_box_append(GTK_BOX(card), header);

        GtkWidget *scroll = gtk_scrolled_window_new();
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
        gtk_widget_add_css_class(scroll, "note-popup-body");
        gtk_widget_set_vexpand(scroll, TRUE);
        gtk_text_view_set_top_margin(GTK_TEXT_VIEW(tv), 4);
        gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(tv), 4);
        gtk_text_view_set_left_margin(GTK_TEXT_VIEW(tv), 6);
        gtk_text_view_set_right_margin(GTK_TEXT_VIEW(tv), 6);
        gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), tv);
        gtk_box_append(GTK_BOX(card), scroll);

        GtkWidget *footer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_add_css_class(footer, "note-popup-footer");

        GtkWidget *footer_spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_set_hexpand(footer_spacer, TRUE);
        gtk_box_append(GTK_BOX(footer), footer_spacer);

        GtkWidget *grip = gtk_drawing_area_new();
        gtk_widget_add_css_class(grip, "note-popup-grip");
        gtk_widget_set_size_request(grip, 14, 14);
        gtk_widget_set_cursor_from_name(grip, "nwse-resize");
        gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(grip), on_note_resize_grip_draw, NULL, NULL);

        NoteResizeData *resize_data = g_new0(NoteResizeData, 1);
        resize_data->tab = this;
        resize_data->card = card;
        resize_data->orig_x = ax;
        resize_data->orig_y = ay;
        resize_data->orig_w = aw;
        resize_data->orig_h = ah;
        resize_data->flipped_y = flipped_y;
        g_object_set_data_full(G_OBJECT(card), "note-resize-data", resize_data, g_free);

        GtkGesture *drag = gtk_gesture_drag_new();
        g_signal_connect(drag, "drag-begin", G_CALLBACK(on_note_resize_drag_begin), resize_data);
        g_signal_connect(drag, "drag-update", G_CALLBACK(on_note_resize_drag_update), resize_data);
        g_signal_connect(drag, "drag-end", G_CALLBACK(on_note_resize_drag_end), resize_data);
        gtk_widget_add_controller(grip, GTK_EVENT_CONTROLLER(drag));

        gtk_box_append(GTK_BOX(footer), grip);
        gtk_box_append(GTK_BOX(card), footer);

        gtk_widget_set_size_request(card, (int)aw, (int)ah);
        root_widget = card;
    } else {
        aw = fmax((rx1 - rx0) * zoom, 120.0);
        ah = fmax((ry1 - ry0) * zoom, 40.0);

        GtkWidget *scroll = gtk_scrolled_window_new();
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
        gtk_widget_add_css_class(scroll, "freetext-editor");
        gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), tv);
        gtk_widget_set_size_request(scroll, (int)aw, (int)ah);
        root_widget = scroll;
    }

    GtkEventController *focus_ctrl = gtk_event_controller_focus_new();
    g_signal_connect(focus_ctrl, "leave", G_CALLBACK(on_text_annot_editor_focus_leave), this);
    gtk_widget_add_controller(root_widget, focus_ctrl);
    GtkEventController *key_ctrl = gtk_event_controller_key_new();
    g_signal_connect(key_ctrl, "key-pressed", G_CALLBACK(on_text_annot_editor_key_pressed), this);
    gtk_widget_add_controller(tv, key_ctrl);
    GtkGesture *second_press = gtk_gesture_click_new();
    gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(second_press), GTK_PHASE_CAPTURE);
    g_signal_connect(second_press, "pressed", G_CALLBACK(on_editor_second_press), this);
    gtk_widget_add_controller(tv, GTK_EVENT_CONTROLLER(second_press));
#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS
    if (t->link_uri) {
        GtkEventController *link_motion = gtk_event_controller_motion_new();
        g_signal_connect(link_motion, "motion", G_CALLBACK(on_link_editor_motion), this);
        gtk_widget_add_controller(tv, link_motion);
        GtkGesture *link_click = gtk_gesture_click_new();
        gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(link_click), GTK_PHASE_CAPTURE);
        g_signal_connect(link_click, "pressed", G_CALLBACK(on_link_editor_pressed), this);
        gtk_widget_add_controller(tv, GTK_EVENT_CONTROLLER(link_click));
    }
#endif

    gtk_fixed_put(GTK_FIXED(ui.canvas_fixed), root_widget, ax, ay);
    if (t->kind == TEXT_ANNOT_FREETEXT) place_freetext_editor(this, t, root_widget);
    annots.text_annot_editor = root_widget;

    g_object_add_weak_pointer(G_OBJECT(root_widget), (gpointer *)&annots.text_annot_editor);
    annots.text_annot_editor_index = index;

    g_signal_connect(root_widget, "map", G_CALLBACK(on_text_annot_editor_mapped), NULL);
    editor_overlay_idle(idle_grab_text_annot_editor_focus, root_widget);

    if (has_pointer) updateHoverCursor(last_pointer_x, last_pointer_y);
    LOG_UI("user interaction: text annot edit begin, doc=%d page=%d kind=%d index=%d",
           doc_id, t->page_no, t->kind, index);
}

static void on_copy_menu_clicked(GtkButton *b, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    if (tab->sel.popover) gtk_popover_popdown(GTK_POPOVER(tab->sel.popover));
    (void)b;
    tab->triggerCopy();
}

static void on_select_all_menu_clicked(GtkButton *b, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    if (tab->sel.popover) gtk_popover_popdown(GTK_POPOVER(tab->sel.popover));
    (void)b;
    tab->selectAllText();
}

static void on_save_image_menu_clicked(GtkButton *b, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    if (tab->sel.popover) gtk_popover_popdown(GTK_POPOVER(tab->sel.popover));
    (void)b;
    tab->triggerSaveImage(tab->menu_image_page, tab->menu_image_index);
}

static void on_copy_image_menu_clicked(GtkButton *b, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    if (tab->sel.popover) gtk_popover_popdown(GTK_POPOVER(tab->sel.popover));
    (void)b;
    tab->triggerSaveImage(tab->menu_image_page, tab->menu_image_index, TRUE);
}

static void on_show_exif_menu_clicked(GtkButton *b, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    if (tab->sel.popover) gtk_popover_popdown(GTK_POPOVER(tab->sel.popover));
    (void)b;
    tab->triggerShowExif(tab->menu_image_page, tab->menu_image_index);
}

[[maybe_unused]] static void on_markup_style_color_picked(double r, double g, double b, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    annot_color_set(tab, r, g, b);
    toolbar_bars_sync(tab->app);
    LOG_UI("user interaction: text markup color -> rgb(%.0f,%.0f,%.0f), doc=%d",
           r * 255, g * 255, b * 255, tab->doc_id);
}

[[maybe_unused]] static void on_existing_markup_color_picked(double r, double g, double b, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    int idx = tab->findTextMarkupAt(tab->annots.clear_format_page, tab->annots.clear_format_px, tab->annots.clear_format_py);
    if (idx < 0) return;
    TextMarkup *m = (TextMarkup *)g_ptr_array_index(tab->annots.text_markups, idx);
    tab->pushUndoCheckpoint();
    m->color[0] = r; m->color[1] = g; m->color[2] = b;
    mark_from_pdf_dirty(tab, &m->dirty, m->from_pdf, m->page_no);
    tab->annots.dirty = TRUE;
    update_tab_dirty_marker(tab);
    gtk_widget_queue_draw(tab->ui.drawing_area);
    LOG_UI("user interaction: existing text markup color -> rgb(%.0f,%.0f,%.0f), doc=%d",
           r * 255, g * 255, b * 255, tab->doc_id);
}

[[maybe_unused]] static void on_existing_markup_width_picked(int width_idx, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    int idx = tab->findTextMarkupAt(tab->annots.clear_format_page, tab->annots.clear_format_px, tab->annots.clear_format_py);
    if (idx < 0) return;
    TextMarkup *m = (TextMarkup *)g_ptr_array_index(tab->annots.text_markups, idx);
    if (m->kind == TEXT_MARKUP_HIGHLIGHT) return;
    tab->pushUndoCheckpoint();
    m->width_pt = MARKUP_WIDTHS[width_idx];
    mark_from_pdf_dirty(tab, &m->dirty, m->from_pdf, m->page_no);
    tab->annots.dirty = TRUE;
    update_tab_dirty_marker(tab);
    gtk_widget_queue_draw(tab->ui.drawing_area);
    LOG_UI("user interaction: existing text markup width -> %gpt, doc=%d", MARKUP_WIDTHS[width_idx], tab->doc_id);
}

[[maybe_unused]] static void on_markup_style_width_picked(int width_idx, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    tab->annots.markup_width_idx = width_idx;
    LOG_UI("user interaction: text markup width -> %gpt, doc=%d", MARKUP_WIDTHS[width_idx], tab->doc_id);
}

static void on_text_markup_menu_clicked(GtkButton *b, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    TextMarkupKind kind = (TextMarkupKind)GPOINTER_TO_INT(g_object_get_data(G_OBJECT(b), "markup-kind"));
    if (tab->sel.popover) gtk_popover_popdown(GTK_POPOVER(tab->sel.popover));
    tab->addTextMarkupFromSelection(kind);
    tab->clearSelection();
}

static void on_copy_annot_menu_clicked(GtkButton *b, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    if (tab->sel.popover) gtk_popover_popdown(GTK_POPOVER(tab->sel.popover));
    (void)b;
    tab->copySelectedAnnotToClipboard();
}

static void on_duplicate_annot_menu_clicked(GtkButton *b, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    if (tab->sel.popover) gtk_popover_popdown(GTK_POPOVER(tab->sel.popover));
    (void)b;
    LOG_UI("user interaction: duplicate selected annotation (context menu), kind=%d, doc=%d",
           tab->annot_select.kind, tab->doc_id);
    tab->duplicateSelectedAnnot();
}

static void on_rotate_annot_menu_clicked(GtkButton *b, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    if (tab->sel.popover) gtk_popover_popdown(GTK_POPOVER(tab->sel.popover));
    (void)b;
    tab->rotateSelectedAnnotCW90();
}

static void on_delete_annot_menu_clicked(GtkButton *b, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    if (tab->sel.popover) gtk_popover_popdown(GTK_POPOVER(tab->sel.popover));
    (void)b;
    LOG_UI("user interaction: delete selected annotation (context menu), kind=%d, doc=%d",
           tab->annot_select.kind, tab->doc_id);
    tab->deleteSelectedAnnot();
    if (tab->ui.drawing_area) gtk_widget_queue_draw(tab->ui.drawing_area);
}

static void on_clear_formatting_menu_clicked(GtkButton *b, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    if (tab->sel.popover) gtk_popover_popdown(GTK_POPOVER(tab->sel.popover));
    (void)b;
    tab->clearTextMarkupFormatting(tab->annots.clear_format_page, tab->annots.clear_format_px, tab->annots.clear_format_py);
}

static void on_markup_convert_menu_clicked(GtkButton *b, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    TextMarkupKind kind = (TextMarkupKind)GPOINTER_TO_INT(g_object_get_data(G_OBJECT(b), "markup-kind"));
    if (tab->sel.popover) gtk_popover_popdown(GTK_POPOVER(tab->sel.popover));
    int idx = tab->findTextMarkupAt(tab->annots.clear_format_page, tab->annots.clear_format_px, tab->annots.clear_format_py);
    if (idx >= 0) tab->addTextMarkupKindOver((guint)idx, kind);
}

static void on_paste_annot_menu_clicked(GtkButton *b, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    if (tab->sel.popover) gtk_popover_popdown(GTK_POPOVER(tab->sel.popover));
    (void)b;
    tab->pasteAnnotFromClipboard(tab->paste_annot_page, tab->paste_annot_px, tab->paste_annot_py);
}

#if defined(PDFVIEWER_WITH_ANNOTATIONS) && defined(PDFVIEWER_WITH_EXTERNAL_LINKS)

struct LinkEditRequest {
    App *app;
    int doc_id, index;
};

static void on_link_edited(const char *text, const char *url, gpointer user_data) {
    LinkEditRequest *req = (LinkEditRequest *)user_data;
    if (Tab *tab = req->app->tabByDocId(req->doc_id)) tab->editLinkAnnot(req->index, text, url);
}

static void on_open_link_menu_clicked(GtkButton *b, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    GtkWidget *popover = gtk_widget_get_ancestor(GTK_WIDGET(b), GTK_TYPE_POPOVER);
    if (popover) gtk_popover_popdown(GTK_POPOVER(popover));
    tab->openAnnotLink(tab->annot_select.index);
}

static void on_edit_link_menu_clicked(GtkButton *b, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    int index = tab->annot_select.index;
    GtkWidget *popover = gtk_widget_get_ancestor(GTK_WIDGET(b), GTK_TYPE_POPOVER);
    if (popover) gtk_popover_popdown(GTK_POPOVER(popover));
    if (index < 0 || index >= (int)tab->annots.text_annots->len) return;
    TextAnnot *t = (TextAnnot *)g_ptr_array_index(tab->annots.text_annots, index);
    GtkRoot *root = gtk_widget_get_root(tab->ui.drawing_area);
    show_link_dialog(GTK_IS_WINDOW(root) ? GTK_WINDOW(root) : NULL, _("Edit link"), t->contents, t->link_uri,
                     on_link_edited, new LinkEditRequest{ tab->app, tab->doc_id, index },
                     [](gpointer p) { delete (LinkEditRequest *)p; });
}
#endif

void on_canvas_double_click(GtkGestureClick *gesture, int n_press, double x, double y, gpointer user_data) {
    (void)gesture;
    Tab *tab = (Tab *)user_data;
    if (!tab->doc_loaded) return;

    tab->sel.word_pending = FALSE;
    if (n_press == 2 && tab->annots.tool == ANNOT_TOOL_NONE && !tab->annots.text_annot_editor
        && format_supports(tab->format, FEATURE_TEXT_SELECTION)) {
        tab->sel.word_pending = TRUE;
        tab->sel.word_cx = x;
        tab->sel.word_cy = y;
    }
    if (n_press == 2 && tab->annot_select.kind == SEL_ANNOT_TEXT_ANNOT && tab->annot_select.index >= 0
        && tab->selectedAnnotCount() == 1) {
        tab->openTextAnnotEditor(tab->annot_select.index);

        if (tab->annots.text_annot_editor && tab->annots.text_annot_editor_index == tab->annot_select.index) {
            GtkWidget *tv = GTK_IS_SCROLLED_WINDOW(tab->annots.text_annot_editor)
                ? gtk_scrolled_window_get_child(GTK_SCROLLED_WINDOW(tab->annots.text_annot_editor)) : NULL;
            if (tv && GTK_IS_TEXT_VIEW(tv)) schedule_editor_word_pick(tab, tv, x, y);
        }
    }
}

void on_right_click(GtkGestureClick *gesture, int n_press, double x, double y, gpointer user_data) {
    (void)gesture; (void)n_press;
    Tab *tab = (Tab *)user_data;
    if (!tab->doc_loaded) return;

    if (tab->annots.text_annot_editor) {
        tab->closeTextAnnotEditor(TRUE);
    }

    gboolean has_selection = tab->hasTextSelection();

    int page_no = tab->pageAt(x, y);
    double px, py;
    tab->canvasPointToPage(page_no, x, y, &px, &py);
    ImageInfo *image = tab->protected_mode ? NULL : tab->findImageAt(page_no, px, py);

    gboolean has_selected_annot = tab->annot_select.kind != SEL_ANNOT_NONE;
    gboolean can_paste_annot = !tab->protected_mode && format_supports(tab->format, FEATURE_ANNOTATE)
        && tab->app->clipboard_n > 0;

    gboolean can_clear_formatting = !tab->protected_mode
        && tab->hasTextMarkupFormatting(page_no, px, py);

    gboolean can_select_all = tab->doc_loaded && format_supports(tab->format, FEATURE_TEXT_SELECTION);

    if (!has_selection && !image && !has_selected_annot && !can_paste_annot
        && !can_clear_formatting && !can_select_all) return;

    int under_markup = (can_clear_formatting && !has_selection && format_supports(tab->format, FEATURE_ANNOTATE))
        ? tab->findTextMarkupAt(page_no, px, py) : -1;
    if (under_markup >= 0) {
        tab->annots.clear_format_page = page_no;
        tab->annots.clear_format_px = px;
        tab->annots.clear_format_py = py;
    }

    if (!tab->sel.popover) {
        tab->sel.popover = gtk_popover_new();
        gtk_widget_set_parent(tab->sel.popover, tab->ui.drawing_area);
        undercover_watch_popover(tab->sel.popover, tab);
    }
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(box, "menu-page");

    gboolean can_markup = has_selection && !tab->protected_mode && format_supports(tab->format, FEATURE_ANNOTATE);
#ifdef PDFVIEWER_WITH_ANNOTATIONS
    if (can_markup) {
        GtkWidget *style_bar = ui_markup_style_bar_new(tab->annots.color, tab->annots.markup_width_idx,
                                                       on_markup_style_color_picked,
                                                       on_markup_style_width_picked, tab);
        gtk_box_append(GTK_BOX(box), style_bar);
        gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    }
    if (under_markup >= 0) {
        TextMarkup *um = (TextMarkup *)g_ptr_array_index(tab->annots.text_markups, under_markup);
        GtkWidget *style_bar = ui_markup_style_bar_new(um->color, nearest_width_idx(um->width_pt),
                                                       on_existing_markup_color_picked,
                                                       on_existing_markup_width_picked, tab);
        gtk_box_append(GTK_BOX(box), style_bar);
        gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    }
#endif

    if (has_selection) {
        GtkWidget *copy_item = icon_asset_menu_item_with_shortcut("menu-copy", _("Copy"), "Ctrl+C");
        g_signal_connect(copy_item, "clicked", G_CALLBACK(on_copy_menu_clicked), tab);
        gtk_box_append(GTK_BOX(box), copy_item);
    }
    if (can_select_all && under_markup < 0) {
        GtkWidget *select_all_item = icon_asset_menu_item_with_shortcut("menu-select-all", _("Select all"), "Ctrl+A");
        g_signal_connect(select_all_item, "clicked", G_CALLBACK(on_select_all_menu_clicked), tab);
        gtk_box_append(GTK_BOX(box), select_all_item);
    }
    if (has_selection) {

        if (can_markup) {
            gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
            struct { const char *icon_id; const char *label; const char *shortcut; TextMarkupKind kind; } items[] = {
                { "annot-highlight", _("Highlight text"), "Ctrl+H", TEXT_MARKUP_HIGHLIGHT },
                { "menu-underline", _("Underline"), "Ctrl+U", TEXT_MARKUP_UNDERLINE },
                { "menu-strikeout", _("Strikethrough"), "Ctrl+Shift+X", TEXT_MARKUP_STRIKEOUT },
                { "menu-squiggly", _("Squiggly underline"), "Ctrl+Shift+U", TEXT_MARKUP_SQUIGGLY },
            };
            for (auto &it : items) {
                GtkWidget *item = icon_asset_menu_item_with_shortcut(it.icon_id, it.label, it.shortcut);
                g_object_set_data(G_OBJECT(item), "markup-kind", GINT_TO_POINTER(it.kind));
                g_signal_connect(item, "clicked", G_CALLBACK(on_text_markup_menu_clicked), tab);
                gtk_box_append(GTK_BOX(box), item);
            }
        }
    }
    if (image) {
        tab->menu_image_page = page_no;
        tab->menu_image_index = (int)(image - tab->pages[page_no].images);
        if (has_selection || can_select_all) gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));

        GtkWidget *copy_image_item = icon_asset_menu_item("menu-copy-image", _("Copy image"));
        g_signal_connect(copy_image_item, "clicked", G_CALLBACK(on_copy_image_menu_clicked), tab);
        gtk_box_append(GTK_BOX(box), copy_image_item);

        GtkWidget *save_item = icon_asset_menu_item("menu-save-image", _("Save image..."));
        g_signal_connect(save_item, "clicked", G_CALLBACK(on_save_image_menu_clicked), tab);
        gtk_box_append(GTK_BOX(box), save_item);

        GtkWidget *exif_item = icon_asset_menu_item("menu-properties", _("Show image metadata"));
        g_signal_connect(exif_item, "clicked", G_CALLBACK(on_show_exif_menu_clicked), tab);
        gtk_box_append(GTK_BOX(box), exif_item);
    }
    if (has_selected_annot || can_paste_annot) {
        if (has_selection || image || can_select_all) gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    }
    if (has_selected_annot) {
        GtkWidget *copy_annot_item = icon_asset_menu_item_with_shortcut("menu-copy", _("Copy"), "Ctrl+C");
        g_signal_connect(copy_annot_item, "clicked", G_CALLBACK(on_copy_annot_menu_clicked), tab);
        gtk_box_append(GTK_BOX(box), copy_annot_item);
    }
    if (can_paste_annot) {

        tab->paste_annot_page = page_no;
        tab->paste_annot_px = px;
        tab->paste_annot_py = py;

        GtkWidget *paste_item = icon_asset_menu_item_with_shortcut("menu-paste", _("Paste"), "Ctrl+V");
        g_signal_connect(paste_item, "clicked", G_CALLBACK(on_paste_annot_menu_clicked), tab);
        gtk_box_append(GTK_BOX(box), paste_item);
    }
    if (has_selected_annot) {
        GtkWidget *duplicate_annot_item = icon_asset_menu_item_with_shortcut("menu-copy", _("Duplicate"), "Ctrl+D");
        g_signal_connect(duplicate_annot_item, "clicked", G_CALLBACK(on_duplicate_annot_menu_clicked), tab);
        gtk_box_append(GTK_BOX(box), duplicate_annot_item);

        if (tab->canRotateSelectedAnnot()) {
            GtkWidget *rotate_annot_item = icon_asset_menu_item_with_shortcut("menu-rotate-right", _("Rotate 90° clockwise"), "Ctrl+R");
            g_signal_connect(rotate_annot_item, "clicked", G_CALLBACK(on_rotate_annot_menu_clicked), tab);
            gtk_box_append(GTK_BOX(box), rotate_annot_item);
        }

#if defined(PDFVIEWER_WITH_ANNOTATIONS) && defined(PDFVIEWER_WITH_EXTERNAL_LINKS)
        if (tab->selectedAnnotCount() == 1 && tab->annot_select.kind == SEL_ANNOT_TEXT_ANNOT &&
            ((TextAnnot *)g_ptr_array_index(tab->annots.text_annots, tab->annot_select.index))->link_uri) {
            GtkWidget *open_item = icon_asset_menu_item("annot-link", _("Open link"));
            g_signal_connect(open_item, "clicked", G_CALLBACK(on_open_link_menu_clicked), tab);
            gtk_box_append(GTK_BOX(box), open_item);
            GtkWidget *link_item = icon_asset_menu_item("annot-link", _("Edit link..."));
            g_signal_connect(link_item, "clicked", G_CALLBACK(on_edit_link_menu_clicked), tab);
            gtk_box_append(GTK_BOX(box), link_item);
        }
#endif

        GtkWidget *delete_annot_item = icon_asset_menu_item_with_shortcut("annot-clear", _("Delete"), "Canc");
        g_signal_connect(delete_annot_item, "clicked", G_CALLBACK(on_delete_annot_menu_clicked), tab);
        gtk_box_append(GTK_BOX(box), delete_annot_item);
    }
    if (can_clear_formatting) {

        tab->annots.clear_format_page = page_no;
        tab->annots.clear_format_px = px;
        tab->annots.clear_format_py = py;

        GtkWidget *last = gtk_widget_get_last_child(box);
        if (last && !GTK_IS_SEPARATOR(last))
            gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));

        if (under_markup >= 0) {
            gboolean present[4] = { FALSE, FALSE, FALSE, FALSE };
            for (guint i = 0; i < tab->annots.text_markups->len; i++) {
                TextMarkup *pm = (TextMarkup *)g_ptr_array_index(tab->annots.text_markups, i);
                if (pm->page_no != page_no || (int)pm->kind < 0 || (int)pm->kind > 3) continue;
                for (int q = 0; q < pm->n_quads; q++) {
                    const double *r = &pm->quads[q * 4];
                    if (point_in_rect(px, py, r[0], r[1], r[2], r[3])) { present[pm->kind] = TRUE; break; }
                }
            }
            struct { const char *icon_id; const char *label; TextMarkupKind kind; } kinds[] = {
                { "annot-highlight", _("Highlight text"), TEXT_MARKUP_HIGHLIGHT },
                { "menu-underline", _("Underline"), TEXT_MARKUP_UNDERLINE },
                { "menu-strikeout", _("Strikethrough"), TEXT_MARKUP_STRIKEOUT },
                { "menu-squiggly", _("Squiggly underline"), TEXT_MARKUP_SQUIGGLY },
            };
            for (auto &it : kinds) {
                GtkWidget *item = icon_asset_menu_item(it.icon_id, it.label);
                if (present[it.kind]) {
                    gtk_widget_set_sensitive(item, FALSE);
                    gtk_box_append(GTK_BOX(box), item);
                    continue;
                }
                g_object_set_data(G_OBJECT(item), "markup-kind", GINT_TO_POINTER(it.kind));
                g_signal_connect(item, "clicked", G_CALLBACK(on_markup_convert_menu_clicked), tab);
                gtk_box_append(GTK_BOX(box), item);
            }
            gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
        }

        GtkWidget *clear_format_item = icon_asset_menu_item("annot-eraser", _("Clear formatting"));
        g_signal_connect(clear_format_item, "clicked", G_CALLBACK(on_clear_formatting_menu_clicked), tab);
        gtk_box_append(GTK_BOX(box), clear_format_item);
    }
    gtk_popover_set_child(GTK_POPOVER(tab->sel.popover), box);

    GdkRectangle pointer_rect = { (int)x, (int)y, 1, 1 };
    gtk_popover_set_pointing_to(GTK_POPOVER(tab->sel.popover), &pointer_rect);
    gtk_popover_popup(GTK_POPOVER(tab->sel.popover));
    LOG_UI("user interaction: open context menu (copy=%d, save_image=%d, clear_format=%d), doc=%d",
           has_selection, image != NULL, can_clear_formatting, tab->doc_id);
}

void on_protected_mode_disable_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    Tab *tab = (Tab *)user_data;
    LOG_UI("user interaction: Protected Mode disabled for this PDF, doc=%d", tab->doc_id);
    tab->protected_mode = FALSE;
    gtk_widget_set_visible(tab->protected_banner, FALSE);

    if (tab->pages) {
        for (int i = 0; i < tab->page_count; i++) {
            PageInfo *p = &tab->pages[i];
            for (int j = 0; j < p->annot3d_count; j++) {
                Annot3DInfo *a = &p->annots3d[j];
                if (a->mesh_positions && !a->gl3d_panel) {
                    Gl3DPanel *panel = gl3d_panel_ensure(tab, a);
                    g_ptr_array_add(tab->ui.gl_3d_widgets, panel);
                }
            }
        }
        tab->reposition3DGlWidgets();
    }
    gtk_widget_queue_draw(tab->ui.drawing_area);
}

void update_tab_dirty_marker(Tab *tab) {

    if (tab->app && tab->app->ui_torn_down) return;

    gboolean dirty = tab->annots.dirty || tab->forms.dirty;
#ifdef PDFVIEWER_WITH_ORGANIZE

    dirty = dirty || organize_has_changes(tab);
#endif

    RepairState rs = { tab->repair.repaired, tab->repair.by_user, tab->repair.unsaved, tab->repair.pages_failed };
    dirty = dirty || repair_counts_as_modified(rs, OPEN_FAILURE_CAN_SAVE);
    gboolean show_save = dirty || repair_shows_save_button(rs, tab->doc_loaded, OPEN_FAILURE_CAN_SAVE);
    char *base = g_path_get_basename(tab->path);
    gtk_label_set_text(GTK_LABEL(tab->ui.title), base);
    tab_title_set_dirty(gtk_widget_get_parent(tab->ui.title), dirty);
    g_free(base);

    if (tab->app && tab->app->activeTab() == tab) {
        tab->app->syncSaveButton(show_save);

        toolbar_bars_sync(tab->app);
    }
}
