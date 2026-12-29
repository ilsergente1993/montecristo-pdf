#include "tab_hover.h"
#include "link_actions.h"
#include "link_policy.h"

#include <glib/gi18n.h>
#include <string.h>

#include <cmath>
#include <cairo.h>

#include "../core/types.h"
#include "../core/tab_full.h"
#include "../app/app_state.h"
#include "../core/job.h"
#include "../core/app_log.h"
#include "../core/document_format.h"
#include "../render3d/gl3d.h"
#include "tab_layout.h"
#include "tab_annotations.h"

static inline gboolean point_in_rect(double px, double py, double x0, double y0, double x1, double y1) {
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
    return px >= x0 && px <= x1 && py >= y0 && py <= y1;
}

static void rotate_cursor_arrowhead_path(cairo_t *cr, double cx, double cy, double r,
                                          double angle, double tangent,
                                          double len, double half_width) {
    cairo_save(cr);
    cairo_translate(cr, cx + r * cos(angle), cy + r * sin(angle));
    cairo_rotate(cr, tangent);

    cairo_move_to(cr, 0, 0);
    cairo_line_to(cr, -len, -half_width);
    cairo_line_to(cr, -len, half_width);
    cairo_close_path(cr);
    cairo_restore(cr);
}

static GdkCursor *get_rotate_cursor(void) {
    static GdkCursor *cursor = NULL;
    if (cursor) return cursor;

    const int size = 32;
    cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, size, size);
    cairo_t *cr = cairo_create(surf);

    const double cx = size / 2.0, cy = size / 2.0;
    const double DEG = G_PI / 180.0;
    const double r = 11.0;
    const double head_len = 5.0;
    const double head_half = 3.2;
    const double body_width = 2.0;
    const double halo_width = 2.4;
    const double pivot_r = 1.7;

    const double gap_deg = 28.0;
    const double a_start = (90 + gap_deg) * DEG;
    const double a_end = (90 - gap_deg + 360) * DEG;

    const double trim = head_len / r;

    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);

    for (int pass = 0; pass < 2; pass++) {
        const gboolean halo = (pass == 0);
        if (halo) cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.95);
        else      cairo_set_source_rgba(cr, 0.1, 0.1, 0.1, 1.0);

        cairo_set_line_width(cr, halo ? body_width + halo_width : body_width);
        cairo_arc(cr, cx, cy, r, a_start + trim, a_end - trim);
        cairo_stroke(cr);

        cairo_set_line_width(cr, halo_width);
        rotate_cursor_arrowhead_path(cr, cx, cy, r, a_end, a_end + 90 * DEG, head_len, head_half);
        if (halo) cairo_stroke_preserve(cr);
        cairo_fill(cr);
        rotate_cursor_arrowhead_path(cr, cx, cy, r, a_start, a_start - 90 * DEG, head_len, head_half);
        if (halo) cairo_stroke_preserve(cr);
        cairo_fill(cr);

        cairo_arc(cr, cx, cy, pivot_r, 0, 2 * G_PI);
        if (halo) cairo_stroke_preserve(cr);
        cairo_fill(cr);
    }

    cairo_destroy(cr);

    gsize stride = cairo_image_surface_get_stride(surf);
    guchar *data = cairo_image_surface_get_data(surf);
    GBytes *bytes = g_bytes_new(data, (gsize)size * stride);

    GdkTexture *tex = gdk_memory_texture_new(size, size, GDK_MEMORY_DEFAULT, bytes, stride);
    g_bytes_unref(bytes);
    cairo_surface_destroy(surf);

    GdkCursor *fallback = gdk_cursor_new_from_name("all-scroll", NULL);
    cursor = gdk_cursor_new_from_texture(tex, size / 2, size / 2, fallback);
    if (fallback) g_object_unref(fallback);
    g_object_unref(tex);
    return cursor;
}

static GdkCursor *get_eraser_cursor(void) {
    static GdkCursor *cursor = NULL;
    if (cursor) return cursor;

    const int icon = 24, pad = 4, size = icon + 2 * pad;
    GdkCursor *fallback = gdk_cursor_new_from_name("crosshair", NULL);
    GdkPixbuf *pb = gdk_pixbuf_new_from_resource_at_scale(
        "/org/pdfviewer/icons/scalable/actions/annot-eraser-symbolic.svg", icon, icon, TRUE, NULL);
    if (!pb) {
        cursor = fallback;
        return cursor;
    }

    int pw = gdk_pixbuf_get_width(pb), ph = gdk_pixbuf_get_height(pb);
    int n = gdk_pixbuf_get_n_channels(pb), pstride = gdk_pixbuf_get_rowstride(pb);
    gboolean alpha = gdk_pixbuf_get_has_alpha(pb);
    const guchar *pixels = gdk_pixbuf_read_pixels(pb);
    cairo_surface_t *icon_surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, pw, ph);
    cairo_surface_flush(icon_surf);
    guchar *dst_base = cairo_image_surface_get_data(icon_surf);
    int dst_stride = cairo_image_surface_get_stride(icon_surf);
    for (int y = 0; y < ph; y++) {
        const guchar *src = pixels + (gsize)y * pstride;
        guint32 *dst = (guint32 *)(dst_base + (gsize)y * dst_stride);
        for (int x = 0; x < pw; x++, src += n) {
            guint32 a = alpha ? src[3] : 255;
            dst[x] = (a << 24) | ((src[0] * a / 255) << 16) | ((src[1] * a / 255) << 8) | (src[2] * a / 255);
        }
    }
    cairo_surface_mark_dirty(icon_surf);
    g_object_unref(pb);

    cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, size, size);
    cairo_t *cr = cairo_create(surf);
    cairo_set_source_rgb(cr, 1, 1, 1);
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            if (!dx && !dy) continue;
            cairo_mask_surface(cr, icon_surf, pad + dx, pad + dy);
        }
    cairo_set_source_surface(cr, icon_surf, pad, pad);
    cairo_paint(cr);
    cairo_destroy(cr);
    cairo_surface_destroy(icon_surf);

    gsize stride = cairo_image_surface_get_stride(surf);
    GBytes *bytes = g_bytes_new(cairo_image_surface_get_data(surf), (gsize)size * stride);
    GdkTexture *tex = gdk_memory_texture_new(size, size, GDK_MEMORY_DEFAULT, bytes, stride);
    g_bytes_unref(bytes);
    cairo_surface_destroy(surf);

    cursor = gdk_cursor_new_from_texture(tex, pad + 6, pad + 18, fallback);
    if (fallback) g_object_unref(fallback);
    g_object_unref(tex);
    return cursor;
}

const char *Tab::toolCursorName() const {
    if (annots.tool == ANNOT_TOOL_NONE) return NULL;
    return annots.tool == ANNOT_TOOL_ERASER ? "eraser" : "crosshair";
}

void Tab::applyCursor(const char *cursor_name) {

    if (g_strcmp0(cursor_name, last_cursor_name) == 0) return;

    if (g_strcmp0(cursor_name, "rotate") == 0)
        gtk_widget_set_cursor(ui.drawing_area, get_rotate_cursor());
    else if (g_strcmp0(cursor_name, "eraser") == 0)
        gtk_widget_set_cursor(ui.drawing_area, get_eraser_cursor());
    else
        gtk_widget_set_cursor_from_name(ui.drawing_area, cursor_name);
    last_cursor_name = cursor_name;
}

ImageInfo *Tab::findImageAt(int page_no, double px, double py) {
    if (page_no < 0 || page_no >= page_count) return NULL;
    PageInfo *p = &pages[page_no];
    for (int i = 0; i < p->image_count; i++) {
        ImageInfo *im = &p->images[i];
        double x0 = im->x0 < im->x1 ? im->x0 : im->x1, x1 = im->x0 < im->x1 ? im->x1 : im->x0;
        double y0 = im->y0 < im->y1 ? im->y0 : im->y1, y1 = im->y0 < im->y1 ? im->y1 : im->y0;
        if (px >= x0 && px <= x1 && py >= y0 && py <= y1) return im;
    }
    return NULL;
}

void Tab::requestImageRectsForPage(int page_no) {
    if (page_no < 0 || page_no >= page_count) return;
    PageInfo *p = &pages[page_no];
    if (p->images_loaded || p->images_pending) return;
    p->images_pending = TRUE;
    LOG_UI("request image rects: doc=%d page=%d", doc_id, page_no);
    Job *job = g_new0(Job, 1);
    job->type = JOB_IMAGE_RECTS;
    job->doc_id = doc_id;
    job->page_no = page_no;
    app->pushJob(job);
}

void Tab::requestTextRectsForPage(int page_no) {
    if (page_no < 0 || page_no >= page_count) return;
    PageInfo *p = &pages[page_no];
    if (p->text_rects_loaded || p->text_rects_pending) return;
    p->text_rects_pending = TRUE;
    LOG_UI("request text rects: doc=%d page=%d", doc_id, page_no);
    Job *job = g_new0(Job, 1);
    job->type = JOB_TEXT_RECTS;
    job->doc_id = doc_id;
    job->page_no = page_no;
    app->pushJob(job);
}

void Tab::updateHoverCursor(double x, double y) {
    last_pointer_x = x;
    last_pointer_y = y;
    has_pointer = TRUE;

    const char *cursor_name = NULL;
    if (annots.tool == ANNOT_TOOL_SELECT) {
        int page_no = pageAt(x, y);
        double px, py;
        canvasPointToPageUnclamped(page_no, x, y, &px, &py);

        if (annot_select.dragging) {
            if (annot_select.active_handle == 8) {
                cursor_name = "rotate";
            } else if (annot_select.active_handle >= 0 && annot_select.active_handle <= 7) {

                cursor_name = annot_selection_handle_cursor(annot_select.active_handle, annot_select.handle_drag_start_rotation, rotation);
            } else if (annot_select.active_handle == -2) {
                cursor_name = "move";
            }
        } else {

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

                if (show_rotate && n_handles > (show_resize ? 8 : 0)) {
                    int rot_idx = n_handles - 1;
                    double rhx, rhy;
                    to_canvas(handles[rot_idx][0], handles[rot_idx][1], &rhx, &rhy);
                    double dist2 = (x - rhx) * (x - rhx) + (y - rhy) * (y - rhy);
                    if (dist2 <= 14.0 * 14.0) {
                        cursor_name = "rotate";
                    }
                }

                if (!cursor_name && show_resize && n_handles >= 8) {
                    for (int i = 0; i < 8; i++) {
                        double hx, hy;
                        to_canvas(handles[i][0], handles[i][1], &hx, &hy);
                        double dist2 = (x - hx) * (x - hx) + (y - hy) * (y - hy);
                        if (dist2 <= 12.0 * 12.0) {
                            cursor_name = annot_selection_handle_cursor(i, rot, rotation);
                            break;
                        }
                    }
                }

                if (!cursor_name) {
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
                    double min_dist = 1e9;
                    for (int e = 0; e < 4; e++) {
                        double d = point_to_segment_dist(x, y, c_pts[e][0], c_pts[e][1],
                                                         c_pts[(e + 1) % 4][0], c_pts[(e + 1) % 4][1]);
                        if (d < min_dist) min_dist = d;
                    }

                    double spx, spy;
                    canvasPointToPageUnclamped(sel_page, x, y, &spx, &spy);
                    double test_spx = spx, test_spy = spy;
                    if (fabs(rot) > 0.001f) {
                        double cx = (sx0 + sx1) / 2.0, cy = (sy0 + sy1) / 2.0;
                        double cos_neg = cos(-rot), sin_neg = sin(-rot);
                        double rx = spx - cx, ry = spy - cy;
                        test_spx = cx + rx * cos_neg - ry * sin_neg;
                        test_spy = cy + rx * sin_neg + ry * cos_neg;
                    }
                    gboolean inside_box = point_in_rect(test_spx, test_spy, sx0, sy0, sx1, sy1);

                    if (min_dist <= 8.0 || inside_box) {
                        cursor_name = "move";
                    }
                }
            }

            if (!cursor_name && page_no >= 0 && page_no < page_count && selectedAnnotCount() > 1) {
                SelectedAnnotKind mk; int mi;
                if (selectedAnnotHitAt(page_no, px, py, &mk, &mi)) cursor_name = "move";
            }

            if (!cursor_name && page_no >= 0 && page_no < page_count) {
                SelectedAnnotKind hit_k;
                if (findAnyAnnotAt(page_no, px, py, &hit_k) >= 0) {
                    cursor_name = "pointer";
                } else {
                    cursor_name = "default";
                }
            }
        }
        if (!cursor_name) cursor_name = "default";
    } else if (annots.tool != ANNOT_TOOL_NONE) {
        cursor_name = toolCursorName();
    } else {
        int page_no = pageAt(x, y);
        double px, py;
        canvasPointToPage(page_no, x, y, &px, &py);

        LinkInfo *link = protected_mode ? NULL : findLinkAt(page_no, px, py);
        Annot3DInfo *annot3d = (protected_mode || link) ? NULL : find3DAnnotAt(page_no, px, py);
        hover_3d_annot = annot3d;

        FormFieldInfo *field = (protected_mode || link || annot3d || !format_supports(format, FEATURE_FORMS))
            ? NULL : findFormFieldAt(page_no, px, py);
        int new_hover_field_page = field ? page_no : -1;
        int new_hover_field_index = field ? (int)(field - pages[page_no].form_fields) : -1;
        if (new_hover_field_page != hover_field_page || new_hover_field_index != hover_field_index) {
            hover_field_page = new_hover_field_page;
            hover_field_index = new_hover_field_index;
            gtk_widget_queue_draw(ui.drawing_area);

            gtk_widget_set_tooltip_text(ui.drawing_area,
                (field && field->tooltip && field->tooltip[0]) ? field->tooltip : NULL);
        }

        if (!protected_mode) requestImageRectsForPage(page_no);

        if (link || annot3d) {
            cursor_name = "pointer";
        } else if (field && !field->is_read_only) {

            cursor_name = (field->kind == FORM_FIELD_TEXT) ? "text" : "pointer";
        } else {
            cursor_name = NULL;
            if (format_supports(format, FEATURE_TEXT_SELECTION) && page_no >= 0 && page_no < page_count) {
                PageInfo *p = &pages[page_no];
                if (p->text_rects_loaded) {
                    if (p->hasSelectableTextAt(px, py)) cursor_name = "text";
                } else {
                    requestTextRectsForPage(page_no);
                }
            }
        }
    }

    if (annots.text_annot_editor && annots.text_annot_editor_index >= 0 &&
        annots.text_annot_editor_index < (int)annots.text_annots->len) {
        const TextAnnot *t = (const TextAnnot *)g_ptr_array_index(annots.text_annots, annots.text_annot_editor_index);
        int page_no = pageAt(x, y);
        double px, py;
        canvasPointToPage(page_no, x, y, &px, &py);
        double cx = (t->x0 + t->x1) / 2.0, cy = (t->y0 + t->y1) / 2.0;
        double co = cos(-t->rotation), si = sin(-t->rotation);
        double qx = cx + (px - cx) * co - (py - cy) * si, qy = cy + (px - cx) * si + (py - cy) * co;
        if (t->kind == TEXT_ANNOT_FREETEXT && t->page_no == page_no &&
            qx >= t->x0 && qx <= t->x1 && qy >= t->y0 && qy <= t->y1) cursor_name = "text";
    }

#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS

    if (ctrl_down && !protected_mode) {
        int page_no = pageAt(x, y);
        double px, py;
        canvasPointToPage(page_no, x, y, &px, &py);
        if (linkedTextAt(page_no, px, py) >= 0) cursor_name = "pointer";
    }
#endif

    applyCursor(cursor_name);
}

static void on_external_link_confirmed(GObject *source, GAsyncResult *res, gpointer user_data) {
    char *url = (char *)user_data;
    GtkAlertDialog *dialog = GTK_ALERT_DIALOG(source);
    int choice = gtk_alert_dialog_choose_finish(dialog, res, NULL);
    if (choice == 1) {
        LOG_UI("user interaction: confirmed opening external link %s", url);
        GtkUriLauncher *launcher = gtk_uri_launcher_new(url);
        gtk_uri_launcher_launch(launcher, NULL, NULL, NULL, NULL);
        g_object_unref(launcher);
    } else {
        LOG_UI("user interaction: declined opening external link %s", url);
    }
    g_free(url);
}

static void ask_and_launch_uri(App *app, const char *question, const char *shown, const char *url) {
    char *detail = link_policy_display_text(shown, 300);
    GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", question);
    gtk_alert_dialog_set_detail(dialog, detail);
    const char *buttons[] = { _("Cancel"), _("Open"), NULL };
    gtk_alert_dialog_set_buttons(dialog, buttons);
    gtk_alert_dialog_set_cancel_button(dialog, 0);
    gtk_alert_dialog_set_default_button(dialog, 1);
    gtk_alert_dialog_choose(dialog, GTK_WINDOW(app->window), NULL,
                             on_external_link_confirmed, g_strdup(url));
    g_object_unref(dialog);
    g_free(detail);
}

void confirm_and_open_external_link(App *app, const char *url) {
    if (!link_policy_web_uri_allowed(url)) {
        char *shown = link_policy_display_text(url, 120);
        LOG_UI("user interaction: external link refused, scheme not allowed: %s", shown);
        char *msg = g_strdup_printf(_("This link points to an address this viewer doesn't open "
                                      "(only http, https and mailto): %s"), shown);
        app->showError(msg);
        g_free(msg);
        g_free(shown);
        return;
    }
    LOG_UI("user interaction: link click, asking to confirm external url=%s", url);
    ask_and_launch_uri(app, _("Open this link in the browser?"), url, url);
}

void confirm_and_open_local_file(App *app, const char *path) {
    char *uri = path ? g_filename_to_uri(path, NULL, NULL) : NULL;
    if (!uri) {
        app->showError(_("File path can't be represented as a URI"));
        return;
    }
    LOG_UI("user interaction: asking to confirm opening with the system's program: %s", path);
    ask_and_launch_uri(app, _("Open this file with the system's program?"), path, uri);
    g_free(uri);
}

void Tab::followLink(LinkInfo *link) {

    if (protected_mode) {
        LOG_UI("user interaction: link follow ignored (Protected Mode), doc=%d", doc_id);
        return;
    }

    link_follow(app, this, link);
}

typedef struct {
    App *app;
    GBytes *data;
} ExportU3DRequest;

static void on_export_3d_response(GObject *source, GAsyncResult *res, gpointer user_data) {
    ExportU3DRequest *req = (ExportU3DRequest *)user_data;
    GtkFileDialog *dialog = GTK_FILE_DIALOG(source);
    GFile *file = gtk_file_dialog_save_finish(dialog, res, NULL);
    if (file) {
        char *path = g_file_get_path(file);
        if (path) {
            GError *error = NULL;
            gsize size = 0;
            const char *bytes = (const char *)g_bytes_get_data(req->data, &size);
            if (g_file_set_contents(path, bytes, (gssize)size, &error)) {
                LOG_UI("user interaction: exported 3D model to %s (%zu bytes)", path, size);
            } else {
                LOG_UI("export failed: %s", error ? error->message : "?");
                char *msg = g_strdup_printf(_("Couldn't export the 3D model: %s"),
                                            error ? error->message : "?");
                req->app->showError(msg);
                g_free(msg);
                g_clear_error(&error);
            }
            g_free(path);
        } else {

            LOG_UI("export failed: destination is not a local file");
            req->app->showError(_("Export failed: the destination must be a local file."));
        }
        g_object_unref(file);
    } else {
        LOG_UI("user interaction: export dialog cancelled");
    }
    g_bytes_unref(req->data);
    g_free(req);
}

void trigger_export_3d(Tab *tab, Annot3DInfo *annot) {
    if (!annot->data) {
        LOG_UI("user interaction: download /3D annotation with no extractable data, doc=%d", tab->doc_id);
        return;
    }
    LOG_UI("user interaction: download /3D annotation, doc=%d, exporting %zu bytes, format=%s",
           tab->doc_id, annot->size, annot->stream_format ? annot->stream_format : "?");

    ExportU3DRequest *req = g_new0(ExportU3DRequest, 1);
    req->app = tab->app;
    req->data = g_bytes_ref(annot->data);

    gboolean is_u3d = g_strcmp0(annot->stream_format, "U3D") == 0;
    const char *ext = is_u3d ? "u3d" : "prc";
    char *initial_name = g_strdup_printf(_("model.%s"), ext);
    char *pattern = g_strdup_printf("*.%s", ext);
    char *filter_name = g_strdup_printf(_("%s files"), is_u3d ? "U3D" : "PRC");

    GtkFileDialog *dialog = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dialog, _("Export 3D model"));
    gtk_file_dialog_set_initial_name(dialog, initial_name);

    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_add_pattern(filter, pattern);
    gtk_file_filter_set_name(filter, filter_name);
    GListStore *filters = g_list_store_new(GTK_TYPE_FILE_FILTER);
    g_list_store_append(filters, filter);
    gtk_file_dialog_set_filters(dialog, G_LIST_MODEL(filters));
    g_object_unref(filter);
    g_object_unref(filters);
    g_free(initial_name);
    g_free(pattern);
    g_free(filter_name);

    gtk_file_dialog_save(dialog, GTK_WINDOW(tab->app->window), NULL, on_export_3d_response, req);
}

static App *app_from_toplevels(void) {
    GListModel *tops = gtk_window_get_toplevels();
    guint n = g_list_model_get_n_items(tops);
    App *app = NULL;
    for (guint i = 0; i < n && !app; i++) {
        GObject *w = (GObject *)g_list_model_get_item(tops, i);
        app = (App *)g_object_get_data(w, "app");
        g_object_unref(w);
    }
    return app;
}

void on_save_image_response(GObject *source, GAsyncResult *res, gpointer user_data) {
    SaveImageRequest *req = (SaveImageRequest *)user_data;
    GtkFileDialog *dialog = GTK_FILE_DIALOG(source);
    GFile *file = gtk_file_dialog_save_finish(dialog, res, NULL);
    if (file) {
        char *path = g_file_get_path(file);
        App *app = app_from_toplevels();
        if (path) {
            GError *error = NULL;
            if (g_file_set_contents(path, (const char *)req->data, (gssize)req->size, &error)) {
                LOG_UI("user interaction: saved image to %s (%zu bytes)", path, req->size);
            } else {
                LOG_UI("save image failed: %s", error ? error->message : "?");
                char *msg = g_strdup_printf(_("Couldn't save the image: %s"),
                                            error ? error->message : "?");
                if (app) app->showError(msg);
                g_free(msg);
                g_clear_error(&error);
            }
            g_free(path);
        } else {

            LOG_UI("save image failed: destination is not a local file");
            if (app) app->showError(_("Saving the image failed: the destination must be a local file."));
        }
        g_object_unref(file);
    } else {
        LOG_UI("user interaction: save image dialog cancelled");
    }
    g_free(req->data);
    g_free(req);
}
