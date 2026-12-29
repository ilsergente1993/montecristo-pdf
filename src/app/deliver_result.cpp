#include "deliver_result.h"
#include "../model/tab_watermark.h"

#include <glib/gi18n.h>
#include <gtk/gtk.h>

#include "../core/types.h"
#include "../core/tab_full.h"
#include "app_state.h"
#include "file_watch.h"
#include "../worker/render_abort.h"
#include "document_open.h"
#include "open_failure_policy.h"
#include "cli_apply.h"
#include "app_persistence.h"
#ifdef PDFVIEWER_WITH_SESSION
#include "doc_state.h"
#endif
#include "tab_lifecycle.h"
#include "open_failure.h"
#include "../model/tab_annotations.h"
#include "../core/job.h"
#include "../core/result.h"
#include "../core/document_format.h"
#include "../core/app_log.h"
#include "../core/constants.h"
#include "../dialogs/metadata_dialog.h"
#include "../dialogs/exif_dialog.h"
#include "../tools/annot_bar.h"
#include "../tools/protect_bar.h"
#include "../ui/toolbar_bars.h"
#include "../tools/source_window.h"
#include "../ui/toc_panel.h"
#include "../model/tab_hover.h"
#include "../render3d/gl3d.h"
#ifdef PDFVIEWER_WITH_ORGANIZE
#include "organize_jobs.h"
#include "../model/organize.h"
#include "../tools/organize_bar.h"
#endif

#include "../core/markup_quad_geom.h"

extern void update_search_label(App *app);

extern "C" void trigger_save_as_dialog(App *app, Tab *tab);

void move_tab_to_new_window_after_save(App *app, Tab *tab);

extern "C" void print_after_save(App *app, Tab *tab);

extern "C" void print_take_result(Result *r);

static int app_batch_index_for_doc(App *app, int doc_id) {
    if (!app->open_batch_doc_ids || app->open_batch_total <= 1) return -1;
    for (guint i = 0; i < app->open_batch_doc_ids->len; i++) {
        if (g_array_index(app->open_batch_doc_ids, int, i) == doc_id) {
            return (int)i + 1;
        }
    }
    return -1;
}

static void app_update_open_progress_ui(App *app, int doc_id, int pct) {
    int batch_idx = app_batch_index_for_doc(app, doc_id);
    char label[128];
    if (batch_idx > 0 && app->open_batch_total > 1) {
        snprintf(label, sizeof(label), _("Opening PDF %d of %d - Loading %d%%"),
                 batch_idx, app->open_batch_total, pct);
        gtk_label_set_text(GTK_LABEL(app->loading_label), label);
        gtk_widget_set_visible(app->loading_label, TRUE);
    } else if (app->open_batch_total > 1) {
        int current_idx = app->open_batch_completed + 1;
        if (current_idx > app->open_batch_total) current_idx = app->open_batch_total;
        snprintf(label, sizeof(label), _("Opening PDF %d of %d - Loading %d%%"),
                 current_idx, app->open_batch_total, pct);
        gtk_label_set_text(GTK_LABEL(app->loading_label), label);
        gtk_widget_set_visible(app->loading_label, TRUE);
    } else {
        if (doc_id == app->loading_doc_id || app->loading_doc_id < 0) {
            snprintf(label, sizeof(label), _("Loading %d%%"), pct);
            gtk_label_set_text(GTK_LABEL(app->loading_label), label);
            gtk_widget_set_visible(app->loading_label, TRUE);
        }
    }
}

static void app_finish_doc_open(App *app, int doc_id) {
    if (app->open_batch_total > 1) {
        app->open_batch_completed++;
        if (app->open_batch_completed >= app->open_batch_total) {

            gtk_widget_set_visible(app->loading_label, FALSE);
            app->open_batch_total = 0;
            app->open_batch_completed = 0;
            if (app->open_batch_doc_ids) g_array_set_size(app->open_batch_doc_ids, 0);
            app->loading_doc_id = -1;
        } else {

            int next_idx = app->open_batch_completed + 1;
            char label[128];
            snprintf(label, sizeof(label), _("Opening PDF %d of %d - Loading 0%%"),
                     next_idx, app->open_batch_total);
            gtk_label_set_text(GTK_LABEL(app->loading_label), label);
            gtk_widget_set_visible(app->loading_label, TRUE);
        }
    } else {
        if (doc_id == app->loading_doc_id || app->loading_doc_id < 0) {
            gtk_widget_set_visible(app->loading_label, FALSE);
            app->loading_doc_id = -1;
        }
    }
}

extern "C" gboolean deliver_result(gpointer user_data) {
    Result *r = (Result *)user_data;

    if (r->type == RESULT_RENDERED && r->generation == PRINT_GENERATION) {
        print_take_result(r);
        result_free(r);
        return G_SOURCE_REMOVE;
    }
    GtkWindow *win = gtk_application_get_active_window(GTK_APPLICATION(g_application_get_default()));
    App *app = win ? (App *)g_object_get_data(G_OBJECT(win), "app") : NULL;
    if (!app) {
        result_free(r);
        return G_SOURCE_REMOVE;
    }

    if (r->type == RESULT_SOURCE_PROGRESS) {
        source_window_handle_progress_result(app, r);
        g_free(r);
        return G_SOURCE_REMOVE;
    }
    if (r->type == RESULT_SOURCE_TEXT) {
        LOG_UI("deliver result SOURCE_TEXT: doc=%d error=%s", r->doc_id, r->error ? r->error : "(none)");
        source_window_handle_extract_result(app, r);
        result_free(r);
        return G_SOURCE_REMOVE;
    }
    if (r->type == RESULT_SOURCE_SAVED) {
        LOG_UI("deliver result SOURCE_SAVED: doc=%d error=%s", r->doc_id, r->error ? r->error : "(none)");
        source_window_handle_save_result(app, r);
        g_free(r->error);
        g_free(r);
        return G_SOURCE_REMOVE;
    }

#ifdef PDFVIEWER_WITH_ORGANIZE

    if (r->type == RESULT_PAGES_COPIED || r->type == RESULT_SOURCE_OPENED || r->type == RESULT_PAGES_EXPORTED) {
        if (r->type == RESULT_PAGES_COPIED) organize_on_pages_copied(app, r);
        else if (r->type == RESULT_SOURCE_OPENED) organize_on_source_opened(app, r);
        else organize_on_pages_exported(app, r);
        result_free(r);
        return G_SOURCE_REMOVE;
    }
#endif

    Tab *tab = app->tabByDocId(r->doc_id);
    if (!tab) {
        LOG_UI("discard result for closed doc=%d", r->doc_id);

        if (r->type == RESULT_OPENED) {
            app_finish_doc_open(app, r->doc_id);
        } else if (r->doc_id == app->loading_doc_id && app->open_batch_total <= 1) {
            gtk_widget_set_visible(app->loading_label, FALSE);
            app->loading_doc_id = -1;
        }
        result_free(r);
        return G_SOURCE_REMOVE;
    }

    if (r->type == RESULT_OPEN_PROGRESS) {
        if (r->open_progress_repair) open_failure_repair_progress(app, r->doc_id, r->open_progress_pct);
        else app_update_open_progress_ui(app, r->doc_id, r->open_progress_pct);
        g_free(r);
        return G_SOURCE_REMOVE;
    }

    if (r->type == RESULT_SEARCH_PROGRESS) {
        Tab *active_tab = app->activeTab();
        if (active_tab && active_tab->doc_id == r->doc_id &&
            active_tab->search.generation == r->search_generation &&
            !active_tab->search.done && app->loading_doc_id < 0) {
            char label[64];
            snprintf(label, sizeof(label), _("Searching %d%% (%d/%d)"),
                     r->search_progress_pct, r->search_scanned_pages, r->search_total_pages);
            gtk_label_set_text(GTK_LABEL(app->loading_label), label);
            gtk_widget_set_visible(app->loading_label, TRUE);
        }
        g_free(r);
        return G_SOURCE_REMOVE;
    }

    if (r->type == RESULT_OPENED) {
        LOG_UI("deliver result OPENED: doc=%d error=%s needs_password=%d", r->doc_id,
               r->error ? r->error : "(none)", r->needs_password);

        app_finish_doc_open(app, r->doc_id);

        if (r->doc_id == app->deferred_open_lead_doc && (r->error || r->needs_password)) app_open_deferred_kick(app);
        if (r->error) {

            app->hideError();
            tab->doc_loaded = FALSE;
            open_failure_on_error(app, tab, r);
            sync_settings_ui(app);
        } else if (r->needs_password) {
            app->hideError();
            tab->doc_loaded = FALSE;
            sync_settings_ui(app);
            prompt_for_password(app, tab, r->password_wrong);
        } else {
            app->hideError();

            float saved_zoom = tab->zoom;
            double saved_scroll_y = 0;
            if (r->is_reopen_refresh && tab->ui.scrolled) {
                GtkAdjustment *old_vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));
                saved_scroll_y = gtk_adjustment_get_value(old_vadj);
            }
            tab->freePages();

            if (r->is_reopen_refresh) tab->clearAnnotsForReopen();
            tab->doc_loaded = TRUE;
            tab_watch_note_loaded(tab);
#ifdef PDFVIEWER_WITH_SESSION

            if (!r->is_reopen_refresh && !r->repaired_by_user) doc_state_touch(tab->path);
#endif
            tab->format = r->format;
            tab->is_encrypted = r->is_encrypted;
            tab->signed_count = r->signed_count;
            tab->page_count = r->page_count;
            tab->pages = g_new0(PageInfo, tab->page_count);
            tab->layout.max_page_dim_pt = 0;
            gboolean js3d_found = FALSE;
            for (int i = 0; i < tab->page_count; i++) {
                tab->pages[i].w_pt = r->page_w_pt[i];
                tab->pages[i].h_pt = r->page_h_pt[i];
                tab->layout.max_page_dim_pt = fmax(tab->layout.max_page_dim_pt, fmax(r->page_w_pt[i], r->page_h_pt[i]));
                if (r->page_links) {
                    tab->pages[i].links = r->page_links[i];
                    tab->pages[i].link_count = r->page_link_counts[i];
                    r->page_links[i] = NULL;
                }
                if (r->page_3d_annots) {
                    tab->pages[i].annots3d = r->page_3d_annots[i];
                    tab->pages[i].annot3d_count = r->page_3d_annot_counts[i];
                    r->page_3d_annots[i] = NULL;

                    for (int k = 0; k < tab->pages[i].annot3d_count; k++)
                        if (tab->pages[i].annots3d && tab->pages[i].annots3d[k].uses_javascript) js3d_found = TRUE;
                }
                if (r->page_form_fields) {
                    tab->pages[i].form_fields = r->page_form_fields[i];
                    tab->pages[i].form_field_count = r->page_form_field_counts[i];
                    r->page_form_fields[i] = NULL;
                }

                if (r->page_text_annots && r->page_text_annots[i]) {
                    for (int k = 0; k < r->page_text_annot_counts[i]; k++) {
                        TextAnnot *src = &r->page_text_annots[i][k];
                        TextAnnot *t = g_new0(TextAnnot, 1);
                        *t = *src;
                        t->contents = g_strdup(src->contents);
                        t->rich_contents = g_strdup(src->rich_contents);
                        t->link_uri = g_strdup(src->link_uri);
                        t->image = annot_image_ref(src->image);
                        g_ptr_array_add(tab->annots.text_annots, t);
                    }
                }

                if (r->page_strokes && r->page_strokes[i]) {
                    for (int k = 0; k < r->page_stroke_counts[i]; k++) {
                        Stroke *src = &r->page_strokes[i][k];
                        Stroke *st = g_new0(Stroke, 1);
                        *st = *src;
                        st->pts = (AnnotPt *)g_memdup2(src->pts, sizeof(AnnotPt) * (guint)src->n_pts);
                        g_ptr_array_add(tab->annots.strokes, st);
                    }
                }
                if (r->page_text_markups && r->page_text_markups[i]) {
                    for (int k = 0; k < r->page_text_markup_counts[i]; k++) {
                        TextMarkup *src = &r->page_text_markups[i][k];
                        TextMarkup *m = g_new0(TextMarkup, 1);
                        *m = *src;
                        m->quads = (double *)g_memdup2(src->quads, sizeof(double) * 4 * (guint)src->n_quads);
                        m->src_corners = NULL;

                        if (src->src_corners) {
                            for (int q = 0; q < src->n_quads; q++) {
                                const double *c = &src->src_corners[q * 8];
                                if (markup_quad_is_axis_aligned(c)) continue;
                                MarkupSkewQuad e;
                                e.page_no = src->page_no;
                                memcpy(e.c, c, sizeof(e.c));
                                markup_quad_bbox(c, e.bbox);
                                g_array_append_val(tab->annots.skew_quads, e);
                            }
                        }
                        g_ptr_array_add(tab->annots.text_markups, m);
                    }
                }
            }
            if (tab->js3d_banner) gtk_widget_set_visible(tab->js3d_banner, js3d_found);

            g_array_set_size(tab->annots.flatten_file_objs, 0);
            if (r->flatten_objs && r->flatten_objs->len > 0)
                g_array_append_vals(tab->annots.flatten_file_objs, r->flatten_objs->data, r->flatten_objs->len);

            if (r->is_reopen_refresh) {

                tab->zoom = saved_zoom;
            } else if (app->open_zoom_mode == OPEN_ZOOM_ACTUAL) {

                tab->layout.auto_fit_width = FALSE;
                tab->zoom = (float)ZOOM_DPI_SCALE;
                if (tab->layout.max_page_dim_pt * tab->zoom > MAX_PAGE_RENDER_PX)
                    tab->zoom = (float)(MAX_PAGE_RENDER_PX / tab->layout.max_page_dim_pt);
            } else {

                double page0_w = tab->page_count > 0 ? r->page_w_pt[0] : 0;
                if (page0_w > 1.0) {
                    tab->zoom = (float)((app->viewport_width_hint - 24) / page0_w);
                    if (tab->zoom < 0.2f) tab->zoom = 0.2f;
                    if (tab->zoom > 4.0f) tab->zoom = 4.0f;

                    if (tab->layout.max_page_dim_pt * tab->zoom > MAX_PAGE_RENDER_PX)
                        tab->zoom = (float)(MAX_PAGE_RENDER_PX / tab->layout.max_page_dim_pt);
                } else {
                    tab->zoom = 1.5f;
                }

                if (app->open_zoom_mode == OPEN_ZOOM_FIT_PAGE) {
                    tab->layout.auto_fit_width = FALSE;
                    tab->layout.fit_page_pending = TRUE;
                }
            }
            tab->toc = r->toc;
            tab->toc_count = r->toc_count;
            r->toc = NULL; r->toc_count = 0;

            tab->generation++;
            tab->relayout();
            gtk_label_set_text(GTK_LABEL(tab->ui.title), r->title);
            LOG_UI("document ready: doc=%d, %d pages, initial zoom=%.3f, canvas=%.0fx%.0f",
                   tab->doc_id, tab->page_count, tab->zoom, tab->layout.canvas_w, tab->layout.canvas_h);

            GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(tab->ui.scrolled));

            gtk_adjustment_set_value(vadj, r->is_reopen_refresh ? saved_scroll_y : 0);

            gboolean dest_was_requested = tab->pending_dest_uri != NULL;
            g_clear_pointer(&tab->pending_dest_uri, g_free);
            if (dest_was_requested && r->initial_page < 0) {
                LOG_UI("opened with destination not found: doc=%d", tab->doc_id);

                app->showError(_("The linked document does not contain the destination specified by the link"));
            }
            if (r->initial_page >= 0) {
                tab->layout.fit_page_pending = FALSE;
                if (r->initial_zoom > 0) {
                    tab->layout.auto_fit_width = FALSE;
                    tab->setZoom((float)r->initial_zoom);
                }
                LOG_UI("opened with destination: doc=%d -> page=%d y=%.1f zoom=%.3f",
                       tab->doc_id, r->initial_page, r->initial_y, r->initial_zoom);
                tab->gotoPageY(r->initial_page, r->initial_y);
            }
#ifdef PDFVIEWER_WITH_SESSION

            if (!r->is_reopen_refresh && !dest_was_requested && r->initial_page < 0) {
                DocState st = doc_state_get(tab->path);
                if (st.valid) {
                    tab->layout.fit_page_pending = FALSE;
                    tab->rotation = st.rotation;
                    tab->layout.continuous_mode = st.continuous;
                    tab->layout.dual_mode = st.dual;
                    tab->toc_open = st.toc_open;
                    if (st.fit_width) {

                        tab->relayout();
                        tab->fitWidth();
                    } else if (st.zoom > 0) {

                        tab->setZoom((float)st.zoom);
                    }

                    tab->layout.auto_fit_width = st.fit_width;
                    tab->generation++;
                    tab->relayout();
                    if (st.page >= 0 && st.page < tab->page_count) {

                        tab->restoreScroll(st.page, st.y_pt, st.x_pt);
                    }
                    LOG_UI("session restored: doc=%d -> page=%d y_pt=%.1f x_pt=%.1f zoom=%.3f fit_w=%d rot=%d",
                           tab->doc_id, st.page, st.y_pt, st.x_pt, st.zoom, st.fit_width, st.rotation);

                    st.zoom = tab->zoom;
                    tab->session = st;
                }
            }
#endif

            if (!r->is_reopen_refresh) cli_apply_pending(app, tab);

            if (tab->layout.fit_page_pending && gtk_widget_get_height(tab->ui.scrolled) > 0) {
                tab->layout.fit_page_pending = FALSE;
                tab->fitPage();
            }
            tab->ensureVisiblePagesRendered();
            gtk_widget_queue_draw(tab->ui.marks_area);

            toolbar_bars_sync(app);
            sync_settings_ui(app);
            ui_toc_sync(app);
            sync_window_title(app);

            open_failure_on_opened(app, tab, r);
            update_tab_dirty_marker(tab);

            if (app->verify_signatures_on_open && tab->format == DOC_FORMAT_PDF) {
                Job *vj = g_new0(Job, 1);
                vj->type = JOB_VERIFY_SIGNATURES;
                vj->doc_id = tab->doc_id;
                vj->trust_dir = app_trusted_roots_dir();
#ifdef PDFVIEWER_WITH_NETWORK

                vj->sig_online = app->sig_online_enabled && app->sig_online_auto;
#endif
                app->pushJob(vj);
            }
        }

    } else if (r->type == RESULT_DEST_RESOLVED) {

        if (!tab->doc_loaded || !tab->pages) {
            LOG_UI("discard dest result: doc=%d not yet loaded", r->doc_id);
        } else if (r->initial_page >= 0 && r->initial_page < tab->page_count) {
            if (r->initial_zoom > 0) {
                tab->layout.auto_fit_width = FALSE;
                tab->setZoom((float)r->initial_zoom);
            }
            LOG_UI("jump to destination in open tab: doc=%d -> page=%d y=%.1f",
                   r->doc_id, r->initial_page, r->initial_y);
            tab->gotoPageY(r->initial_page, r->initial_y);
            tab->ensureVisiblePagesRendered();
        } else {
            LOG_UI("destination not found in document: doc=%d", r->doc_id);
            app->showError(_("The linked document does not contain the destination specified by the link"));
        }
    } else if (r->type == RESULT_SEARCH) {
        if (r->search_generation != tab->search.generation || !tab->pages) {
            LOG_UI("discard stale search result: doc=%d gen=%u current_gen=%u",
                   r->doc_id, r->search_generation, tab->search.generation);
        } else if (r->page_no < 0) {
            tab->search.done = TRUE;
            tab->search.total_hits = r->total_hits + tab->search.local_hits;

            if (tab->search.cur_hit_page < 0) {
                for (int pg = 0; pg < tab->page_count; pg++) {
                    if (tab->pages[pg].hit_count > 0) { tab->gotoHit(pg, 0); break; }
                }
            }
            if (app->loading_doc_id < 0 && app->activeTab() == tab) {
                gtk_widget_set_visible(app->loading_label, FALSE);
            }
            if (r->error) {
                LOG_UI("search failed: doc=%d: %s", r->doc_id, r->error);

                if (app->activeTab() == tab) gtk_label_set_text(GTK_LABEL(app->search_label), r->error);
            } else {
                LOG_UI("search finished: doc=%d, %d hits", r->doc_id, r->total_hits);
                update_search_label(app);
            }
        } else if (r->page_no < tab->page_count) {

            tab->addSearchHits(r->page_no, r->hits, r->hit_count);
            r->hits = NULL;
            tab->search.total_hits += r->hit_count;
            LOG_UI("search hits: doc=%d page=%d count=%d", r->doc_id, r->page_no, r->hit_count);

            if (tab->search.cur_hit_page < 0) tab->gotoHit(r->page_no, 0);
            gtk_widget_queue_draw(tab->ui.drawing_area);
            gtk_widget_queue_draw(tab->ui.marks_area);
            update_search_label(app);
            ui_toc_update_search_counts(app);
        }
    } else if (r->type == RESULT_SELECTION) {

        SelPageQuads *e = NULL;
        if (r->sel_action) {
            tab->selRangeChunkDone(r);
        } else if (tab->sel.page >= 0) {
            for (int i = 0; i < tab->sel.pq_count; i++)
                if (tab->sel.pq[i].page == r->page_no) e = &tab->sel.pq[i];
        }
        if (r->sel_action) {

        } else if (!e || e->gen != r->sel_generation) {
            LOG_UI("discard stale selection result: doc=%d page=%d gen=%u",
                   r->doc_id, r->page_no, r->sel_generation);
        } else {
            g_free(e->quads);
            e->quads = r->sel_quads;
            e->quad_count = r->sel_quad_count;
            e->ready = TRUE;
            r->sel_quads = NULL;
            if (r->sel_snapped) {
                tab->sel.ax = r->sel_snap_ax; tab->sel.ay = r->sel_snap_ay;
                tab->sel.bx = r->sel_snap_bx; tab->sel.by = r->sel_snap_by;
                e->ax = tab->sel.ax; e->ay = tab->sel.ay; e->bx = tab->sel.bx; e->by = tab->sel.by;
            }
            gtk_widget_queue_draw(tab->ui.drawing_area);
        }
    } else if (r->type == RESULT_TEXT_RECTS) {
        if (tab->pages && r->page_no >= 0 && r->page_no < tab->page_count) {
            PageInfo *p = &tab->pages[r->page_no];
            g_free(p->text_rects);
            p->text_rects = r->text_rects;
            p->text_rect_count = r->text_rect_count;
            r->text_rects = NULL;
            p->text_rects_pending = FALSE;
            p->text_rects_loaded = TRUE;

            if (tab->has_pointer) tab->updateHoverCursor(tab->last_pointer_x, tab->last_pointer_y);
        }
    } else if (r->type == RESULT_COPY) {

        tab->selRangeChunkDone(r);
    } else if (r->type == RESULT_IMAGE_RECTS) {
        if (tab->pages && r->page_no >= 0 && r->page_no < tab->page_count) {
            PageInfo *p = &tab->pages[r->page_no];
            g_free(p->images);
            p->images = NULL;
            p->image_count = r->image_rect_count;
            if (p->image_count > 0) {
                p->images = g_new(ImageInfo, p->image_count);
                for (int k = 0; k < p->image_count; k++) {
                    p->images[k].x0 = r->image_rects[k * 4 + 0];
                    p->images[k].y0 = r->image_rects[k * 4 + 1];
                    p->images[k].x1 = r->image_rects[k * 4 + 2];
                    p->images[k].y1 = r->image_rects[k * 4 + 3];
                }
            }
            p->images_pending = FALSE;
            p->images_loaded = TRUE;
        }
    } else if (r->type == RESULT_IMAGE_DATA) {
        if (r->error || !r->image_png_data) {
            LOG_UI("%s image failed: doc=%d page=%d index=%d: %s",
                   r->image_to_clipboard ? "copy" : "save",
                   r->doc_id, r->page_no, r->image_index, r->error ? r->error : "?");
        } else if (r->image_to_clipboard) {
            GBytes *bytes = g_bytes_new_take(r->image_png_data, r->image_png_size);
            r->image_png_data = NULL;
            GError *error = NULL;
            GdkTexture *texture = gdk_texture_new_from_bytes(bytes, &error);
            g_bytes_unref(bytes);
            if (texture) {
                GdkClipboard *clipboard = gdk_display_get_clipboard(gtk_widget_get_display(app->window));
                gdk_clipboard_set_texture(clipboard, texture);
                g_object_unref(texture);
                LOG_UI("user interaction: copied image to clipboard, doc=%d page=%d index=%d (%zu bytes)",
                       r->doc_id, r->page_no, r->image_index, r->image_png_size);
            } else {
                LOG_UI("copy image failed: doc=%d page=%d index=%d: %s",
                       r->doc_id, r->page_no, r->image_index, error ? error->message : "?");
                g_clear_error(&error);
            }
        } else {
            SaveImageRequest *req = g_new0(SaveImageRequest, 1);
            req->data = r->image_png_data;
            req->size = r->image_png_size;
            r->image_png_data = NULL;

            GtkFileDialog *dialog = gtk_file_dialog_new();
            gtk_file_dialog_set_title(dialog, _("Save image"));
            gtk_file_dialog_set_initial_name(dialog, "");

            GtkFileFilter *filter = gtk_file_filter_new();
            gtk_file_filter_add_pattern(filter, "*.png");
            gtk_file_filter_set_name(filter, _("PNG files"));
            GListStore *filters = g_list_store_new(GTK_TYPE_FILE_FILTER);
            g_list_store_append(filters, filter);
            gtk_file_dialog_set_filters(dialog, G_LIST_MODEL(filters));
            g_object_unref(filter);
            g_object_unref(filters);

            gtk_file_dialog_save(dialog, GTK_WINDOW(tab->app->window), NULL, on_save_image_response, req);
        }
    } else if (r->type == RESULT_EXIF_DATA) {

        show_exif_window(app, r->error, r->exif_labels, r->exif_values, r->exif_count);
    } else if (r->type == RESULT_METADATA) {
        show_metadata_window(app, tab, r->meta_labels, r->meta_values, r->meta_count);
    } else if (r->type == RESULT_SAVED) {
        if (r->error) {
            char msg[512];
            snprintf(msg, sizeof(msg), "%s: %s", r->flattened ? _("Embed annotations failed") : _("Save failed"), r->error);
            app->showError(msg);
            LOG_UI("deliver result SAVED: doc=%d FAILED (flattened=%d, needs_save_as_dialog=%d): %s",
                   r->doc_id, r->flattened, r->needs_save_as_dialog, r->error);

            if (r->needs_save_as_dialog) trigger_save_as_dialog(app, tab);
            if (app->move_after_save_pending && app->move_after_save_doc_id == r->doc_id) app->move_after_save_pending = FALSE;
            if (app->print_after_save_pending && app->print_after_save_doc_id == r->doc_id) app->print_after_save_pending = FALSE;
            app->saveFinished(r->doc_id, FALSE);
#ifdef PDFVIEWER_WITH_ORGANIZE
            organize_bar_on_saved(app, tab, FALSE);
#endif
            tab->repair.close_after_save = REPAIRED_CLOSE_NOTHING;
        } else {

            if (!r->save_as) {
                if (r->flattened) {

                    tab->clearFlattenedAnnotations();
                } else {
                    tab->annots.dirty = FALSE;

                    if (tab->watermark) {
                        free_watermark(tab->watermark);
                        tab->watermark = NULL;
                        tab->clearUndoHistory();
                        tab->invalidateAllPageRenders();
                    }
                }
                tab->forms.dirty = FALSE;
                update_tab_dirty_marker(tab);
            }

            {
                RepairState rs = { tab->repair.repaired, tab->repair.by_user, tab->repair.unsaved, tab->repair.pages_failed };
                RepairState rs_after = repair_state_after_save_as(rs);
                if (r->save_as && rs_after.unsaved != rs.unsaved) {
                    tab->repair.unsaved = rs_after.unsaved;
                    update_tab_dirty_marker(tab);
                    open_failure_sync_status(app);
                }
            }
            LOG_UI("deliver result SAVED: doc=%d OK (save_as=%d, flattened=%d)", r->doc_id, r->save_as, r->flattened);
#ifdef PDFVIEWER_WITH_ORGANIZE

            if (r->pages_changed) organize_on_pages_saved(app, tab, r);
#endif

            app->saveFinished(r->doc_id, !r->save_as && !r->flattened);
#ifdef PDFVIEWER_WITH_ORGANIZE

            organize_bar_on_saved(app, tab, !r->save_as && !r->flattened);
#endif

            if (app->move_after_save_pending && app->move_after_save_doc_id == r->doc_id && !r->save_as && !r->flattened) {
                app->move_after_save_pending = FALSE;
                move_tab_to_new_window_after_save(app, tab);
            } else if (app->print_after_save_pending && app->print_after_save_doc_id == r->doc_id) {

                app->print_after_save_pending = FALSE;
                if (!r->save_as && !r->flattened) print_after_save(app, tab);
            } else if (tab->repair.close_after_save) {

                int close_after = tab->repair.close_after_save;
                tab->repair.close_after_save = REPAIRED_CLOSE_NOTHING;
                LOG_UI("close tab after saving the repaired document, doc=%d", r->doc_id);
                close_tab_discard(app, tab);
                if (close_after == REPAIRED_CLOSE_WINDOW || close_after == REPAIRED_CLOSE_QUIT)
                    window_close_later(app, close_after == REPAIRED_CLOSE_QUIT);
            }
        }
    } else if (r->type == RESULT_SIGNATURES) {

        g_free(tab->sigs.list);
        tab->sigs.list = r->signatures;
        tab->sigs.count = r->signature_count;
        tab->sigs.checked = TRUE;
        tab->sigs.focus = -1;
#ifdef PDFVIEWER_WITH_NETWORK
        tab->sigs.online_pending = FALSE;
#endif
        r->signatures = NULL;
        LOG_UI("deliver result SIGNATURES: doc=%d, %d signature(s)", r->doc_id, tab->sigs.count);
        for (int i = 0; i < tab->sigs.count; i++) {
            [[maybe_unused]] const SigInfo *s = &tab->sigs.list[i];
            LOG_UI("  signature %d \"%s\": signer=\"%s\" status=%d trust=%d digest_ok=%d changed_after=%d",
                   i, s->field_name, s->signer_cn, (int)s->status, (int)s->trust, s->digest_ok, s->changed_after);
        }

        if (tab->sigs.count > 0 && !tab->sigs.bar_autoopened && tab == app->activeTab() &&
            tab->open_toolbar_bar == TOOLBAR_BAR_NONE) {
            tab->sigs.bar_autoopened = TRUE;
            toolbar_bars_open(app, TOOLBAR_BAR_PROTECT);
        }
        toolbar_bars_sync(app);
    } else if (r->type == RESULT_OPTIMIZED) {

        LOG_UI("deliver result OPTIMIZED: doc=%d %" G_GINT64_FORMAT " -> %" G_GINT64_FORMAT " error=%s",
               r->doc_id, r->optimize_size_before, r->optimize_size_after, r->error ? r->error : "(none)");
        GtkAlertDialog *dialog;
        if (r->error) {
            dialog = gtk_alert_dialog_new("%s", _("Optimization failed"));
            gtk_alert_dialog_set_detail(dialog, r->error);
        } else if (r->optimize_kept_original) {
            dialog = gtk_alert_dialog_new("%s", _("The file is already optimized"));
            gtk_alert_dialog_set_detail(dialog, _("The optimized copy was not smaller, so the original file was kept unchanged."));
        } else {
            char *before = g_format_size((guint64)r->optimize_size_before);
            char *after = g_format_size((guint64)r->optimize_size_after);
            int saved = r->optimize_size_before > 0
                ? (int)(100 - (100 * r->optimize_size_after + r->optimize_size_before / 2) / r->optimize_size_before) : 0;

            char *detail = saved >= 0 ? g_strdup_printf(_("From %s to %s (%d%% smaller)."), before, after, saved)
                                      : g_strdup_printf(_("From %s to %s (%d%% larger)."), before, after, -saved);
            if (r->optimize_dest_path) {
                char *with_path = g_strdup_printf(_("%s Saved as %s."), detail, r->optimize_dest_path);
                g_free(detail);
                detail = with_path;
            }
            if (r->optimize_xfa_kept) {
                char *with_xfa = g_strdup_printf("%s\n\n%s", detail,
                    _("This is a dynamic XFA form: its XFA data, scripts included, was kept, because removing it would empty the form."));
                g_free(detail);
                detail = with_xfa;
            }

            char *extra[3] = { NULL, NULL, NULL };
            if (r->optimize_images_not_reencoded > 0)
                extra[0] = g_strdup_printf(_("JBIG2 or JPEG 2000 images that could not be converted and were left unchanged: %d."),
                                           r->optimize_images_not_reencoded);
            if (r->optimize_was_repaired)
                extra[1] = g_strdup(_("The file structure was damaged and has been rebuilt."));
            if (r->optimize_old_versions > 0)
                extra[2] = g_strdup_printf(_("Earlier saved versions inside the file, not kept: %d."), r->optimize_old_versions);
            for (char *line : extra) {
                if (!line) continue;
                char *joined = g_strdup_printf("%s\n\n%s", detail, line);
                g_free(detail);
                g_free(line);
                detail = joined;
            }
            dialog = gtk_alert_dialog_new("%s", _("Document optimized"));
            gtk_alert_dialog_set_detail(dialog, detail);
            g_free(detail);
            g_free(after);
            g_free(before);
        }
        gtk_alert_dialog_show(dialog, GTK_WINDOW(app->window));
        g_object_unref(dialog);
    } else if (r->type == RESULT_PROTECTED) {

        LOG_UI("deliver result PROTECTED: doc=%d in_place=%d error=%s", r->doc_id, r->protect_in_place,
               r->error ? r->error : "(none)");
        protect_bar_notify_result(app, r->doc_id, r->protect_is_removal, r->protect_in_place,
                                  r->protect_dest_path, r->error);
    } else if (r->type == RESULT_3D_MESH) {

        if (tab->pages && r->page_no >= 0 && r->page_no < tab->page_count) {
            PageInfo *p = &tab->pages[r->page_no];
            if (r->annot_index >= 0 && r->annot_index < p->annot3d_count) {
                Annot3DInfo *a = &p->annots3d[r->annot_index];
                [[maybe_unused]] const gint64 t_mesh_us = g_get_monotonic_time();

                a->fmt_ecma_version = r->mesh_fmt_ecma_version;
                a->fmt_ecma_declared_size = r->mesh_fmt_ecma_declared_size;
                a->fmt_has_file_header = r->mesh_fmt_has_file_header;
                if (r->mesh_positions) {
                    g_free(a->mesh_positions);
                    g_free(a->mesh_indices);
                    g_free(a->mesh_colors);
                    g_free(a->mesh_point_indices);
                    g_free(a->mesh_line_indices);
                    g_free(a->mesh_line_widths);
                    a->mesh_positions = r->mesh_positions;
                    a->mesh_indices = r->mesh_indices;
                    a->mesh_colors = r->mesh_colors;
                    a->mesh_point_indices = r->mesh_point_indices;
                    a->mesh_point_count = r->mesh_point_count;
                    a->mesh_line_indices = r->mesh_line_indices;
                    a->mesh_line_count = r->mesh_line_count;
                    a->mesh_line_widths = r->mesh_line_widths;
                    g_free(a->nodes);
                    g_free(a->views);
                    g_free(a->node_opacity);
                    a->node_opacity = NULL;
                    a->nodes = r->mesh_nodes;
                    a->node_count = r->mesh_node_count;
                    a->views = r->mesh_views;
                    a->view_count = r->mesh_view_count;
                    r->mesh_nodes = NULL;
                    r->mesh_views = NULL;
                    g_free(a->mesh_texcoords);
                    g_free(a->mesh_texture_rgba);
                    a->mesh_texcoords = r->mesh_texcoords;
                    a->mesh_texture_rgba = r->mesh_texture_rgba;
                    a->mesh_texture_width = r->mesh_texture_width;
                    a->mesh_texture_height = r->mesh_texture_height;
                    g_free(a->mesh_tex_units);
                    g_free(a->mesh_tex_unit_ids);
                    g_free(a->mesh_texcoords2);
                    a->mesh_tex_units = r->mesh_tex_units;
                    a->mesh_tex_unit_count = r->mesh_tex_unit_count;
                    a->mesh_tex_unit_ids = r->mesh_tex_unit_ids;
                    a->mesh_texcoords2 = r->mesh_texcoords2;
                    r->mesh_tex_units = NULL;
                    r->mesh_tex_unit_ids = NULL;
                    r->mesh_texcoords2 = NULL;

                    g_free(a->mesh_anim_tracks);
                    g_free(a->mesh_anim_keys);
                    g_free(a->mesh_rest_positions);
                    g_free(a->mesh_rest_normals);
                    a->mesh_anim_tracks = r->mesh_anim_tracks;
                    a->mesh_anim_track_count = r->mesh_anim_track_count;
                    a->mesh_anim_keys = r->mesh_anim_keys;
                    a->mesh_anim_key_count = r->mesh_anim_key_count;
                    a->mesh_rest_positions = NULL;
                    a->mesh_rest_normals = NULL;
                    r->mesh_anim_tracks = NULL;
                    r->mesh_anim_keys = NULL;
                    g_free(a->mesh_normals);
                    g_free(a->mesh_material_ids);
                    g_free(a->mesh_materials);
                    a->mesh_normals = r->mesh_normals;
                    a->mesh_material_ids = r->mesh_material_ids;
                    a->mesh_materials = r->mesh_materials;
                    a->mesh_material_count = r->mesh_material_count;
                    memcpy(a->mesh_lights, r->mesh_lights, sizeof(a->mesh_lights));
                    a->mesh_light_count = r->mesh_light_count;
                    r->mesh_normals = NULL;
                    r->mesh_material_ids = NULL;
                    r->mesh_materials = NULL;
                    a->mesh_vertex_count = r->mesh_vertex_count;
                    a->mesh_triangle_count = r->mesh_triangle_count;
                    if (r->mesh_has_view_rotation) {
                        memcpy(a->view_rotation, r->mesh_view_rotation, sizeof(a->view_rotation));
                        a->has_view_rotation = TRUE;
                    }

                    if (r->mesh_has_light) {
                        a->light_azimuth = r->mesh_light_azimuth;
                        a->light_elevation = r->mesh_light_elevation;
                    }
                    a->fmt_version_minimal = r->mesh_fmt_version_minimal;
                    a->fmt_version_authoring = r->mesh_fmt_version_authoring;
                    a->fmt_file_structure_count = r->mesh_fmt_file_structure_count;
                    a->fmt_color_count = r->mesh_fmt_color_count;
                    a->fmt_material_count = r->mesh_fmt_material_count;
                    a->fmt_style_count = r->mesh_fmt_style_count;
                    a->fmt_unit_mm = r->mesh_fmt_unit_mm;
                    a->brep_faces_done = r->mesh_brep_faces_done;
                    a->brep_faces_failed = r->mesh_brep_faces_failed;
                    a->brep_bodies_unavailable = r->mesh_brep_bodies_unavailable;
                    a->mesh_proprietary_count = r->mesh_proprietary_count;
                    r->mesh_positions = NULL;
                    r->mesh_indices = NULL;
                    r->mesh_colors = NULL;
                    r->mesh_point_indices = NULL;
                    r->mesh_line_indices = NULL;
                    r->mesh_line_widths = NULL;
                    r->mesh_texcoords = NULL;
                    r->mesh_texture_rgba = NULL;
                    g_free(a->mesh_error);
                    a->mesh_error = NULL;
                    a->load_shown_us = 0;
                    LOG_UI("deliver result 3D_MESH: doc=%d page=%d annot=%d, %u vertices, %u faces",
                           r->doc_id, r->page_no, r->annot_index, a->mesh_vertex_count, a->mesh_triangle_count);

                    gl3d_annot_apply_default_view(a);

                    if (!tab->protected_mode) {
                        gboolean is_new_panel = (a->gl3d_panel == NULL);
                        Gl3DPanel *panel = gl3d_panel_ensure(tab, a);
                        if (is_new_panel) g_ptr_array_add(tab->ui.gl_3d_widgets, panel);
                        tab->reposition3DGlWidgets();
                    }
                    LOG_UI("deliver result 3D_MESH: doc=%d page=%d annot=%d, delivery on the UI thread %.1f ms",
                           r->doc_id, r->page_no, r->annot_index, (g_get_monotonic_time() - t_mesh_us) / 1000.0);
                } else {

                    g_free(a->mesh_error);

                    a->mesh_error = g_strdup(r->mesh_error ? r->mesh_error : _("mesh extraction failed"));
                    a->load_shown_us = 0;
                    LOG_UI("deliver result 3D_MESH: doc=%d page=%d annot=%d, failed: %s",
                           r->doc_id, r->page_no, r->annot_index, a->mesh_error ? a->mesh_error : "?");
                }
                gtk_widget_queue_draw(tab->ui.drawing_area);
            }
        }
    } else if (r->type == RESULT_FORM_JS_EVENT) {

        if (tab->pages && r->js_target_page_no >= 0 && r->js_target_page_no < tab->page_count) {
            if (r->js_target_rejected) {
                tab->forms.js_error_page = r->js_target_page_no;
                tab->forms.js_error_index = r->js_target_field_index;
                if (tab->ui.drawing_area) gtk_widget_queue_draw(tab->ui.drawing_area);
                LOG_UI("deliver result FORM_JS_EVENT: doc=%d field (page %d idx %d) rejected by Validate",
                       r->doc_id, r->js_target_page_no, r->js_target_field_index);
            } else if (r->js_target_corrected_value) {
                tab->applyFieldEditValue(r->js_target_page_no, r->js_target_field_index, r->js_target_corrected_value);
                LOG_UI("deliver result FORM_JS_EVENT: doc=%d field (page %d idx %d) corrected by Validate: %s",
                       r->doc_id, r->js_target_page_no, r->js_target_field_index, r->js_target_corrected_value);
            }
            for (int i = 0; i < r->js_updated_field_count; i++) {
                FormFieldEdit *e = &r->js_updated_fields[i];
                if (e->page_no >= 0 && e->page_no < tab->page_count)
                    tab->applyFieldEditValue(e->page_no, e->field_index, e->value);
            }
            if (r->js_updated_field_count > 0) {
                LOG_UI("deliver result FORM_JS_EVENT: doc=%d, %d fields recalculated by Calculate/Format",
                       r->doc_id, r->js_updated_field_count);
            }
        }

        if (r->js_alert_message) {
            LOG_UI("deliver result FORM_JS_EVENT: doc=%d app.alert(): %s", r->doc_id, r->js_alert_message);
            GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", r->js_alert_message);
            gtk_alert_dialog_show(dialog, GTK_WINDOW(app->window));
            g_object_unref(dialog);
        }
#ifdef PDFVIEWER_WITH_ORGANIZE
    } else if (r->type == RESULT_THUMB) {

        organize_view_deliver_thumb(tab, r);
#endif
    } else {
        if (tab->pages && r->page_no < tab->page_count) {
            tab->pages[r->page_no].pending = FALSE;
            tab->pages[r->page_no].urgent_requested = FALSE;
        }
        if (r->generation == tab->generation && tab->pages) {
            LOG_UI("deliver result RENDERED: doc=%d page=%d gen=%u error=%s",
                   r->doc_id, r->page_no, r->generation, r->error ? r->error : "(none)");

            if (r->doc_id == app->deferred_open_lead_doc) app_open_deferred_kick(app);
            PageInfo *rp = (r->page_no < tab->page_count) ? &tab->pages[r->page_no] : NULL;

            const gboolean suspect = r->error || r->render_errors > 0;

            if (suspect && rp && r->render_aborted != RENDER_ABORT_TIMEOUT && rp->render_retries < PAGE_RENDER_MAX_RETRIES) {
                rp->render_retries++;
                LOG_UI("render retry: doc=%d page=%d attempt=%d error=%s mupdf_errors=%d", r->doc_id, r->page_no,
                       rp->render_retries, r->error ? r->error : "(none)", r->render_errors);
                tab->ensureVisiblePagesRendered();
            } else if (r->error && rp && !rp->render_1x && tab->pageRenderScale(rp) > 1.0) {

                rp->render_1x = TRUE;
                LOG_UI("render falls back to 1x: doc=%d page=%d error=%s", r->doc_id, r->page_no, r->error);
                tab->ensureVisiblePagesRendered();
            } else if (r->error) {
                char msg[512];
                if (r->render_aborted == RENDER_ABORT_TIMEOUT)
                    snprintf(msg, sizeof(msg), _("Page %d is too complex to render at this zoom (stopped after %d s): zoom out to see it."),
                             r->page_no + 1, RENDER_TIMEOUT_MS / 1000);
                else
                    snprintf(msg, sizeof(msg), _("Unable to render page %d: %s"), r->page_no + 1, r->error);
                app->showError(msg);
            } else {
                app->hideError();
                PageInfo *p = &tab->pages[r->page_no];
                if (!suspect) p->render_retries = 0;
                else LOG_UI("render kept with errors: doc=%d page=%d mupdf_errors=%d", r->doc_id, r->page_no, r->render_errors);
                if (p->surface) cairo_surface_destroy(p->surface);
                p->surface = cairo_image_surface_create_for_data(
                    r->pixels, CAIRO_FORMAT_ARGB32, r->width, r->height, r->stride);

                p->surface_rotation = tab->rotation;
                p->surface_zoom = r->render_zoom;
                p->surface_generation = r->generation;

                static const cairo_user_data_key_t key = {};
                cairo_surface_set_user_data(p->surface, &key, r->pixels, g_free);
                r->pixels = NULL;

                gtk_widget_queue_draw(tab->ui.drawing_area);
                tab->ensureVisiblePagesRendered();
            }
        } else {
            LOG_UI("discard stale result: doc=%d page=%d result_gen=%u current_gen=%u",
                   r->doc_id, r->page_no, r->generation, tab->generation);

            if (tab->pages) tab->ensureVisiblePagesRendered();
        }
    }

    result_free(r);
    return G_SOURCE_REMOVE;
}
