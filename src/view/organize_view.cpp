#include <cmath>
#include <cstring>

#include <glib/gi18n.h>

#include "../app/app_state.h"
#include "../core/app_log.h"
#include "tall_area.h"
#include "../core/job.h"
#include "../core/queue_supersede.h"
#include "../core/result.h"
#include "../core/tab_full.h"
#include "../app/tab_lifecycle.h"
#include "../model/organize.h"
#include "../model/organize_anim.h"
#include "../model/organize_grid.h"
#include "../ui/toc_panel.h"
#include "../model/tab_layout.h"

#ifdef ENABLE_HARDENING
#define LOG_UI(...) ((void)0)
#else
#define LOG_UI(...) app_log("UI", __VA_ARGS__)
#endif

static const int THUMB_BUCKETS[] = { 64, 96, 128, 160, 192, 256, 320, 384, 512, 640, 768, 1024, 1280, 1536, 2048 };
#define THUMB_BUCKETS_N (int)(sizeof(THUMB_BUCKETS) / sizeof(THUMB_BUCKETS[0]))

#define THUMB_CACHE_MAX_BYTES ((size_t)192 * 1024 * 1024)

static const double SEL_R = 0.15, SEL_G = 0.45, SEL_B = 0.95;

#define DROP_ARROW_W   12
#define DROP_ARROW_H    7
#define DROP_ARROW_GAP  2

struct ThumbEntry {
    cairo_surface_t *surf;
    gboolean pending;
    gboolean failed;
    guint64 last_use;
    size_t bytes;
};

struct OrganizeView {
    Tab *tab;
    GtkWidget *scrolled;
    GtkWidget *area;
    gboolean active;
    OrgGrid grid;
    GHashTable *cache;
    size_t cache_bytes;
    guint64 frame;
    guint generation;
    guint request_idle;
    int drop_gap;

    struct {
        guint tick_id;
        gint64 last_us, shown_us;
        double x, y0, alpha;
    } drop;
    int hover;
    gboolean marks_was_visible;

    struct {
        guint tick_id;
        gint64 start_us;
        int n;
        int *from;
        PagePlanEntry *gone;
        int *gone_at;
        int gone_n;
    } anim;
};

static void thumb_entry_free(gpointer p) {
    ThumbEntry *e = (ThumbEntry *)p;
    if (e->surf) cairo_surface_destroy(e->surf);
    g_free(e);
}

static char *thumb_key(int doc, int page, int rot, const float box[4], int bucket) {
    return g_strdup_printf("%d:%d:%d:%g,%g,%g,%g:%d", doc, page, rot, box[0], box[1], box[2], box[3], bucket);
}

static OrganizeView *view_of(Tab *tab) {
    return (tab && tab->organize) ? tab->organize->view : NULL;
}

static int bucket_for(int px) {
    for (int i = 0; i < THUMB_BUCKETS_N; i++)
        if (THUMB_BUCKETS[i] >= px) return THUMB_BUCKETS[i];
    return THUMB_BUCKETS[THUMB_BUCKETS_N - 1];
}

static int wanted_bucket(OrganizeView *v) {
    int scale = v->area ? gtk_widget_get_scale_factor(v->area) : 1;
    return bucket_for(v->grid.thumb * (scale > 0 ? scale : 1));
}

static void anim_stop(OrganizeView *v);
static void drop_stop(OrganizeView *v);

static GtkAdjustment *vadj_of(OrganizeView *v) {
    return gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(v->scrolled));
}

struct SupersedeCtx {
    OrganizeView *v;
    int doc_id;
};

static int thumb_job_superseded(gpointer item, gpointer user_data) {
    Job *job = (Job *)item;
    SupersedeCtx *ctx = (SupersedeCtx *)user_data;
    if (job->type != JOB_THUMB || job->doc_id != ctx->doc_id) return 0;
    char *key = thumb_key(job->thumb_src_doc_id, job->page_no, job->rotation, job->thumb_box, job->thumb_px);
    ThumbEntry *e = (ThumbEntry *)g_hash_table_lookup(ctx->v->cache, key);
    if (e && !e->surf) g_hash_table_remove(ctx->v->cache, key);
    g_free(key);
    return 1;
}

static void job_free_item(gpointer item) { job_free((Job *)item); }

static void drop_queued_thumbs(Tab *tab, OrganizeView *v) {
    SupersedeCtx ctx = { v, tab->doc_id };
    int dropped = queue_supersede(tab->app->jobs, thumb_job_superseded, job_free_item, &ctx);
    if (dropped) LOG_UI("organize: %d queued thumbnails superseded, doc=%d", dropped, tab->doc_id);
}

static void request_thumbs_now(Tab *tab) {
    OrganizeView *v = view_of(tab);
    if (!v || !v->active || !v->scrolled) return;
    OrganizeState *st = tab->organize;
    drop_queued_thumbs(tab, v);
    v->generation++;

    GtkAdjustment *adj = vadj_of(v);
    double val = gtk_adjustment_get_value(adj), page = gtk_adjustment_get_page_size(adj);
    if (page <= 0) page = gtk_widget_get_height(v->scrolled);
    int first, last;

    org_grid_visible(&v->grid, val - page, val + 2 * page, &first, &last);
    int bucket = wanted_bucket(v);
    int asked = 0;

    int vis_first, vis_last;
    org_grid_visible(&v->grid, val, val + page, &vis_first, &vis_last);
    for (int pass = 0; pass < 2; pass++) {
        for (int i = first; i <= last; i++) {
            gboolean visible = i >= vis_first && i <= vis_last;
            if ((pass == 0) != visible) continue;
            const PagePlanEntry *pe = &st->plan.e[i];
            char *key = thumb_key(pe->src_doc_id, pe->src_page, pe->rot, pe->box, bucket);
            ThumbEntry *e = (ThumbEntry *)g_hash_table_lookup(v->cache, key);
            if (e) {
                g_free(key);
                continue;
            }
            e = g_new0(ThumbEntry, 1);
            e->pending = TRUE;
            g_hash_table_insert(v->cache, key, e);
            Job *job = g_new0(Job, 1);
            job->type = JOB_THUMB;
            job->doc_id = tab->doc_id;
            job->thumb_src_doc_id = pe->src_doc_id;
            job->page_no = pe->src_page;
            job->rotation = pe->rot;
            memcpy(job->thumb_box, pe->box, sizeof job->thumb_box);
            job->thumb_px = bucket;
            job->generation = v->generation;
            tab->app->pushJob(job);
            asked++;
        }
    }
    if (asked) LOG_UI("organize: %d thumbnails requested (bucket %d, gen %u), doc=%d", asked, bucket, v->generation, tab->doc_id);
}

static gboolean request_idle_cb(gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    OrganizeView *v = view_of(tab);
    if (v) v->request_idle = 0;
    request_thumbs_now(tab);
    return G_SOURCE_REMOVE;
}

static void schedule_requests(Tab *tab) {
    OrganizeView *v = view_of(tab);
    if (!v || !v->active || v->request_idle) return;
    v->request_idle = g_idle_add(request_idle_cb, tab);
}

static void insets(Tab *tab, double *top, double *bottom) {
    *top = tab->cover.bin ? gtk_widget_get_margin_top(tab->cover.bin) : 0;
    *bottom = tab->cover.bin ? gtk_widget_get_margin_bottom(tab->cover.bin) : 0;
}

static double view_width(OrganizeView *v) {
    double w = v->area ? gtk_widget_get_width(v->area) : 0;
    if (w <= 0 && v->scrolled) w = gtk_widget_get_width(v->scrolled);
    return w > 0 ? w : 800;
}

static void relayout(Tab *tab) {
    OrganizeView *v = view_of(tab);
    if (!v || !v->area) return;
    OrganizeState *st = tab->organize;
    double w = view_width(v), top, bottom;
    insets(tab, &top, &bottom);
    if (st->thumb_px <= 0) st->thumb_px = ORG_THUMB_DEFAULT;
    st->thumb_px = org_grid_thumb_clamp(st->thumb_px, w);
    org_grid_layout(&v->grid, w, st->plan.n, st->thumb_px, top, bottom);
    int h = (int)ceil(org_grid_height(&v->grid));
    int cur_h = -1;
    gtk_widget_get_size_request(v->area, NULL, &cur_h);
    if (cur_h != h) gtk_widget_set_size_request(v->area, -1, h);
    gtk_widget_queue_draw(v->area);
}

static void apply_zoom(Tab *tab, int new_thumb, double anchor_vy) {
    OrganizeView *v = view_of(tab);
    OrganizeState *st = tab->organize;
    if (!v || new_thumb == st->thumb_px) return;
    anim_stop(v);
    GtkAdjustment *adj = vadj_of(v);
    double val = gtk_adjustment_get_value(adj);
    double cy = val + anchor_vy;

    double sy = v->grid.cell_h + ORG_GRID_GAP;
    double base = v->grid.top + ORG_GRID_PAD;
    double rowf = (cy - base) / sy;
    int idx = v->grid.n > 0 ? (int)floor(rowf < 0 ? 0 : rowf) * v->grid.cols : 0;
    if (idx >= v->grid.n) idx = v->grid.n - 1;
    double frac = rowf - floor(rowf < 0 ? 0 : rowf);

    LOG_UI("organize: zoom %d -> %d px, doc=%d", st->thumb_px, new_thumb, tab->doc_id);
    st->thumb_px = new_thumb;
    relayout(tab);

    if (idx >= 0) {
        double x, y;
        org_grid_cell(&v->grid, idx, &x, &y);
        double target = y + frac * (v->grid.cell_h + ORG_GRID_GAP) - anchor_vy;

        double page = gtk_adjustment_get_page_size(adj);
        double upper = fmax(org_grid_height(&v->grid), page);
        target = CLAMP(target, 0.0, fmax(0.0, upper - page));
        gtk_adjustment_configure(adj, target, 0, upper, gtk_adjustment_get_step_increment(adj),
                                 gtk_adjustment_get_page_increment(adj), page);
    }
    update_status(tab->app);
    schedule_requests(tab);
}

static void anim_free(OrganizeView *v) {
    g_clear_pointer(&v->anim.from, g_free);
    g_clear_pointer(&v->anim.gone, g_free);
    g_clear_pointer(&v->anim.gone_at, g_free);
    v->anim.gone_n = 0;
    v->anim.n = 0;
}

static void anim_stop(OrganizeView *v) {
    if (!v) return;
    gboolean was = v->anim.tick_id != 0;
    if (was && v->area) gtk_widget_remove_tick_callback(v->area, v->anim.tick_id);
    v->anim.tick_id = 0;
    anim_free(v);
    if (was && v->area) gtk_widget_queue_draw(v->area);
}

static gint64 frame_time_us(GtkWidget *w) {
    GdkFrameClock *fc = w ? gtk_widget_get_frame_clock(w) : NULL;
    return fc ? gdk_frame_clock_get_frame_time(fc) : g_get_monotonic_time();
}

static double anim_t(OrganizeView *v) {
    if (!v->anim.tick_id) return 1.0;
    double p = org_anim_progress(frame_time_us(v->area) - v->anim.start_us, ORG_ANIM_DURATION_US);
    return org_anim_ease_out_cubic(p);
}

static gboolean anim_tick(GtkWidget *w, GdkFrameClock *clock, gpointer user_data) {
    OrganizeView *v = (OrganizeView *)user_data;
    gtk_widget_queue_draw(w);
    if (gdk_frame_clock_get_frame_time(clock) - v->anim.start_us < ORG_ANIM_DURATION_US) return G_SOURCE_CONTINUE;

    v->anim.tick_id = 0;
    anim_free(v);
    return G_SOURCE_REMOVE;
}

void organize_view_anim_stop(Tab *tab) {
    anim_stop(view_of(tab));
}

void organize_view_animate(Tab *tab, const PagePlan *old, const int *old_to_new, const int *new_to_old) {
    OrganizeView *v = view_of(tab);
    if (!v) return;
    anim_stop(v);
    if (!v->active || !v->area || !gtk_widget_get_mapped(v->area)) return;
    OrganizeState *st = tab->organize;
    int n = st->plan.n;
    if (org_anim_map_is_identity(new_to_old, n, old->n)) return;
    gboolean enabled = TRUE;
    g_object_get(gtk_widget_get_settings(v->area), "gtk-enable-animations", &enabled, NULL);
    if (!enabled) return;
    v->anim.from = (int *)g_memdup2(new_to_old, (gsize)MAX(n, 1) * sizeof(int));
    int gone = 0;
    for (int j = 0; j < old->n; j++) gone += old_to_new[j] < 0 ? 1 : 0;
    if (gone > 0) {
        v->anim.gone = g_new(PagePlanEntry, gone);
        v->anim.gone_at = g_new(int, gone);
        for (int j = 0, k = 0; j < old->n; j++) {
            if (old_to_new[j] >= 0) continue;
            v->anim.gone[k] = old->e[j];
            v->anim.gone_at[k++] = j;
        }
    }
    v->anim.gone_n = gone;
    v->anim.n = n;
    v->anim.start_us = frame_time_us(v->area);
    v->anim.tick_id = gtk_widget_add_tick_callback(v->area, anim_tick, v, NULL);
    LOG_UI("organize: reorder animation, %d pages (%d gone), doc=%d", n, gone, tab->doc_id);
}

static void rounded_rect(cairo_t *cr, double x, double y, double w, double h, double r) {
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -G_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, G_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, G_PI / 2, G_PI);
    cairo_arc(cr, x + r, y + r, r, G_PI, 3 * G_PI / 2);
    cairo_close_path(cr);
}

static ThumbEntry *best_entry(OrganizeView *v, const PagePlanEntry *pe, int bucket) {
    char *key = thumb_key(pe->src_doc_id, pe->src_page, pe->rot, pe->box, bucket);
    ThumbEntry *e = (ThumbEntry *)g_hash_table_lookup(v->cache, key);
    g_free(key);
    if (e && e->surf) return e;
    ThumbEntry *fallback = e;
    for (int b = THUMB_BUCKETS_N - 1; b >= 0; b--) {
        if (THUMB_BUCKETS[b] == bucket) continue;
        key = thumb_key(pe->src_doc_id, pe->src_page, pe->rot, pe->box, THUMB_BUCKETS[b]);
        ThumbEntry *o = (ThumbEntry *)g_hash_table_lookup(v->cache, key);
        g_free(key);
        if (o && o->surf) return o;
    }
    return fallback;
}

struct DrawCtx {
    Tab *tab;
    OrganizeView *v;
    const OrgGrid *g;
    GdkRGBA fg;
    int bucket;
    gboolean covered, window_active;
    PangoLayout *layout;
};

static void draw_cell(cairo_t *cr, DrawCtx *c, const PagePlanEntry *pe, int index, int label, double x, double y,
                      gboolean ticked, gboolean highlighted) {
    const OrgGrid *g = c->g;
    OrganizeView *v = c->v;
    Tab *tab = c->tab;
    const GdkRGBA &fg = c->fg;
    gboolean hovered = index >= 0 && index == v->hover;

    if (ticked || highlighted) {
        rounded_rect(cr, x, y, g->cell_w, g->cell_h, 6);
        cairo_set_source_rgba(cr, SEL_R, SEL_G, SEL_B, ticked ? 0.16 : 0.06);
        cairo_fill_preserve(cr);
        if (highlighted) {
            cairo_set_line_width(cr, 2.5);
            cairo_set_source_rgba(cr, SEL_R, SEL_G, SEL_B, 0.95);
            cairo_stroke(cr);
        } else {
            cairo_new_path(cr);
        }
    } else if (hovered) {
        rounded_rect(cr, x, y, g->cell_w, g->cell_h, 6);
        cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, 0.07);
        cairo_fill(cr);
    }

    double cx0, cy0, bx, by;
    org_grid_cell(g, 0, &cx0, &cy0);
    org_grid_thumb_box(g, 0, &bx, &by);
    bx += x - cx0;
    by += y - cy0;
    ThumbEntry *e = best_entry(v, pe, c->bucket);
    double pw, ph;
    if (e && e->surf) {
        pw = cairo_image_surface_get_width(e->surf);
        ph = cairo_image_surface_get_height(e->surf);
        e->last_use = v->frame;
    } else if (pe->src_doc_id == tab->doc_id && tab->pages && pe->src_page < tab->page_count) {

        pw = tab->pages[pe->src_page].w_pt + pe->box[PAGE_SIDE_LEFT] + pe->box[PAGE_SIDE_RIGHT];
        ph = tab->pages[pe->src_page].h_pt + pe->box[PAGE_SIDE_TOP] + pe->box[PAGE_SIDE_BOTTOM];
        if (pe->rot & 1) { double t = pw; pw = ph; ph = t; }
    } else {
        pw = 1.0; ph = 1.414;
        if (pe->rot & 1) { double t = pw; pw = ph; ph = t; }
    }
    if (pw <= 0 || ph <= 0) { pw = 1.0; ph = 1.414; }
    double s = fmin(g->thumb / pw, g->thumb / ph);
    double dw = pw * s, dh = ph * s;
    double dx = bx + (g->thumb - dw) / 2.0, dy = by + (g->thumb - dh) / 2.0;

    gboolean show = e && e->surf && (!c->covered || (c->window_active && hovered));
    if (show) {
        cairo_save(cr);
        cairo_rectangle(cr, dx, dy, dw, dh);
        cairo_clip(cr);
        cairo_translate(cr, dx, dy);
        cairo_scale(cr, dw / pw, dh / ph);
        cairo_set_source_surface(cr, e->surf, 0, 0);
        cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_GOOD);
        cairo_paint(cr);
        cairo_restore(cr);
    } else {
        cairo_rectangle(cr, dx, dy, dw, dh);
        if (c->covered) cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, 0.18);
        else cairo_set_source_rgb(cr, 1, 1, 1);
        cairo_fill(cr);
        if (e && e->failed) {

            cairo_set_source_rgba(cr, 0.75, 0.2, 0.2, 0.8);
            cairo_set_line_width(cr, 2);
            cairo_move_to(cr, dx + dw * 0.3, dy + dh * 0.4);
            cairo_line_to(cr, dx + dw * 0.7, dy + dh * 0.6);
            cairo_move_to(cr, dx + dw * 0.7, dy + dh * 0.4);
            cairo_line_to(cr, dx + dw * 0.3, dy + dh * 0.6);
            cairo_stroke(cr);
        }
    }
    cairo_rectangle(cr, dx + 0.5, dy + 0.5, dw - 1, dh - 1);
    cairo_set_line_width(cr, 1);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.25);
    cairo_stroke(cr);

    gboolean strong = ticked || highlighted;
    char num[16];
    snprintf(num, sizeof(num), "%d", label);
    pango_layout_set_text(c->layout, num, -1);
    PangoFontDescription *fd = pango_font_description_new();
    pango_font_description_set_weight(fd, strong ? PANGO_WEIGHT_BOLD : PANGO_WEIGHT_NORMAL);
    pango_layout_set_font_description(c->layout, fd);
    pango_font_description_free(fd);
    int tw, th;
    pango_layout_get_pixel_size(c->layout, &tw, &th);
    cairo_move_to(cr, x + (g->cell_w - tw) / 2.0, by + g->thumb + (ORG_LABEL_H + ORG_CELL_PAD - th) / 2.0);
    cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, strong ? 1.0 : 0.8);
    pango_cairo_show_layout(cr, c->layout);

    double kx, ky;
    org_grid_check_box(g, 0, &kx, &ky);
    kx += x - cx0;
    ky += y - cy0;
    rounded_rect(cr, kx, ky, ORG_CHECK_SIZE, ORG_CHECK_SIZE, 4);
    if (ticked) {
        cairo_set_source_rgb(cr, SEL_R, SEL_G, SEL_B);
        cairo_fill(cr);
        cairo_set_source_rgb(cr, 1, 1, 1);
        cairo_set_line_width(cr, 2);
        cairo_move_to(cr, kx + 4.5, ky + 9.5);
        cairo_line_to(cr, kx + 7.5, ky + 12.5);
        cairo_line_to(cr, kx + 13.5, ky + 5.5);
        cairo_stroke(cr);
    } else {
        cairo_set_source_rgba(cr, 1, 1, 1, 0.9);
        cairo_fill_preserve(cr);
        cairo_set_source_rgba(cr, 0, 0, 0, hovered ? 0.6 : 0.35);
        cairo_set_line_width(cr, 1.5);
        cairo_stroke(cr);
    }
}

static void draw_cell_alpha(cairo_t *cr, DrawCtx *c, const PagePlanEntry *pe, int index, int label, double x,
                            double y, gboolean ticked, gboolean highlighted, double alpha) {
    if (alpha >= 1.0) {
        draw_cell(cr, c, pe, index, label, x, y, ticked, highlighted);
        return;
    }
    if (alpha <= 0.0) return;
    cairo_push_group(cr);
    draw_cell(cr, c, pe, index, label, x, y, ticked, highlighted);
    cairo_pop_group_to_source(cr);
    cairo_paint_with_alpha(cr, alpha);
}

static void on_draw(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer user_data) {
    (void)width; (void)height;
    Tab *tab = (Tab *)user_data;
    OrganizeView *v = view_of(tab);
    if (!v || !v->active) return;
    OrganizeState *st = tab->organize;
    v->frame++;

    DrawCtx c;
    c.tab = tab;
    c.v = v;
    c.g = &v->grid;
    gtk_widget_get_color(GTK_WIDGET(area), &c.fg);
    c.bucket = wanted_bucket(v);

    c.covered = tab->cover.active;
    GtkRoot *root = gtk_widget_get_root(GTK_WIDGET(area));
    c.window_active = root && GTK_IS_WINDOW(root) && gtk_window_is_active(GTK_WINDOW(root));
    c.layout = gtk_widget_create_pango_layout(GTK_WIDGET(area), NULL);

    double cx0, cy0, cx1, cy1;
    cairo_clip_extents(cr, &cx0, &cy0, &cx1, &cy1);
    const OrgGrid *g = &v->grid;
    int n = st->plan.n;

    if (v->anim.tick_id && v->anim.n != n) anim_stop(v);

    if (!v->anim.tick_id) {
        int first, last;
        org_grid_visible(g, cy0, cy1, &first, &last);
        for (int i = first; i <= last; i++) {
            double x, y;
            org_grid_cell(g, i, &x, &y);
            draw_cell(cr, &c, &st->plan.e[i], i, i + 1, x, y, st->sel.sel[i] != 0, i == st->sel.highlight);
        }
    } else {
        double t = anim_t(v);

        for (int k = 0; k < v->anim.gone_n; k++) {
            double x, y;
            org_grid_cell(g, v->anim.gone_at[k], &x, &y);
            if (y > cy1 || y + g->cell_h < cy0) continue;
            draw_cell_alpha(cr, &c, &v->anim.gone[k], -1, v->anim.gone_at[k] + 1, x, y, FALSE, FALSE, 1.0 - t);
        }
        for (int pass = 0; pass < 2; pass++) {
            for (int i = 0; i < n; i++) {
                int from = v->anim.from[i];
                gboolean moving = from >= 0 && from != i;
                if ((pass == 1) != moving) continue;
                double x, y;
                org_grid_cell(g, i, &x, &y);
                double alpha = 1.0;
                if (moving) {
                    double ox, oy;
                    org_grid_cell(g, from, &ox, &oy);
                    x = org_anim_lerp(ox, x, t);
                    y = org_anim_lerp(oy, y, t);
                } else if (from < 0) {
                    alpha = t;
                }
                if (y > cy1 || y + g->cell_h < cy0) continue;
                draw_cell_alpha(cr, &c, &st->plan.e[i], i, i + 1, x, y, st->sel.sel[i] != 0,
                                i == st->sel.highlight, alpha);
            }
        }
    }
    g_object_unref(c.layout);

    if (v->drop_gap >= 0) {
        double lx, ly0, ly1;
        org_grid_gap_line(g, v->drop_gap, &lx, &ly0, &ly1);
        double alpha = 1.0;
        if (v->drop.tick_id) {
            if (v->drop.y0 == ly0) lx = v->drop.x;
            alpha = v->drop.alpha;
        }
        cairo_set_source_rgba(cr, SEL_R, SEL_G, SEL_B, alpha);
        cairo_set_line_width(cr, 3);
        cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        cairo_move_to(cr, lx, ly0);
        cairo_line_to(cr, lx, ly1);
        cairo_stroke(cr);
        double ay = ly1 + DROP_ARROW_GAP;
        cairo_move_to(cr, lx, ay);
        cairo_line_to(cr, lx + DROP_ARROW_W / 2.0, ay + DROP_ARROW_H);
        cairo_line_to(cr, lx - DROP_ARROW_W / 2.0, ay + DROP_ARROW_H);
        cairo_close_path(cr);
        cairo_fill(cr);
    }
}

static void selection_changed(Tab *tab) {
    organize_changed(tab);
    update_status(tab->app);
}

static void on_click_pressed(GtkGestureClick *gesture, int n_press, double x, double y, gpointer user_data) {
    (void)n_press;
    Tab *tab = (Tab *)user_data;
    OrganizeView *v = view_of(tab);
    if (!v || !v->active) return;
    OrganizeState *st = tab->organize;
    anim_stop(v);
    gtk_widget_grab_focus(v->area);
    GdkModifierType mods = gtk_event_controller_get_current_event_state(GTK_EVENT_CONTROLLER(gesture));
    gboolean shift = (mods & GDK_SHIFT_MASK) != 0;

    int k = org_grid_check_at(&v->grid, x, y);
    if (k >= 0) {
        LOG_UI("user interaction: organize checkbox %d shift=%d, doc=%d", k, shift, tab->doc_id);
        page_select_tick(&st->sel, k, shift);
        selection_changed(tab);
        return;
    }

    int i = org_grid_index_at(&v->grid, x, y);
    if (i < 0 || (!shift && i == st->sel.highlight)) return;
    LOG_UI("user interaction: organize highlight %d shift=%d, doc=%d", i, shift, tab->doc_id);
    page_select_thumb_click(&st->sel, i, shift);
    selection_changed(tab);
}

static void on_right_click(GtkGestureClick *, int, double x, double y, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    OrganizeView *v = view_of(tab);
    if (!v || !v->active) return;
    anim_stop(v);
    int i = org_grid_index_at(&v->grid, x, y);

    if (i >= 0 && page_select_context(&tab->organize->sel, i) == 0) selection_changed(tab);

    organize_show_context_menu(tab, i, x, y);
}

static void on_motion(GtkEventControllerMotion *, double x, double y, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    OrganizeView *v = view_of(tab);
    if (!v) return;
    int i = org_grid_index_at(&v->grid, x, y);
    if (i != v->hover) {
        v->hover = i;
        gtk_widget_queue_draw(v->area);
    }
}

static void on_leave(GtkEventControllerMotion *, gpointer user_data) {
    OrganizeView *v = view_of((Tab *)user_data);
    if (v && v->hover != -1) {
        v->hover = -1;
        gtk_widget_queue_draw(v->area);
    }
}

static gboolean on_scroll(GtkEventControllerScroll *ctrl, double dx, double dy, gpointer user_data) {
    (void)dx;
    Tab *tab = (Tab *)user_data;
    OrganizeView *v = view_of(tab);
    if (!v || !v->active) return FALSE;
    GdkModifierType mods = gtk_event_controller_get_current_event_state(GTK_EVENT_CONTROLLER(ctrl));
    if (!(mods & GDK_CONTROL_MASK)) return FALSE;
    double px = 0, py = 0;
    GdkEvent *ev = gtk_event_controller_get_current_event(GTK_EVENT_CONTROLLER(ctrl));
    if (ev) gdk_event_get_position(ev, &px, &py);

    graphene_point_t in = GRAPHENE_POINT_INIT((float)px, (float)py), out;
    GtkNative *native = gtk_widget_get_native(v->scrolled);
    double anchor = gtk_widget_get_height(v->scrolled) / 2.0;
    if (native) {
        double nx, ny;
        gtk_native_get_surface_transform(native, &nx, &ny);
        in.x -= (float)nx;
        in.y -= (float)ny;
        if (gtk_widget_compute_point(GTK_WIDGET(native), v->scrolled, &in, &out)) anchor = out.y;
    }
    int t = org_grid_zoom_scale(tab->organize->thumb_px, view_width(v), exp(-dy * 0.15));
    apply_zoom(tab, t, anchor);
    return TRUE;
}

static void on_area_resize(GtkDrawingArea *, int, int, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    OrganizeView *v = view_of(tab);
    if (!v || !v->active) return;
    int cols = v->grid.cols;
    double w = v->grid.view_w;
    relayout(tab);
    if (cols != v->grid.cols || w != v->grid.view_w) {
        anim_stop(v);
        update_status(tab->app);
        schedule_requests(tab);
    }
}

static void on_vadj_changed(GtkAdjustment *, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    schedule_requests(tab);
    update_status(tab->app);
}

static void on_insets_changed(GObject *, GParamSpec *, gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    OrganizeView *v = view_of(tab);
    if (!v || !v->active) return;
    relayout(tab);
    schedule_requests(tab);
}

static void on_window_active(GObject *, GParamSpec *, gpointer area) {
    gtk_widget_queue_draw(GTK_WIDGET(area));
}

static void build_widgets(Tab *tab, OrganizeView *v) {
    GtkWidget *overlay = tab->ui.scrolled ? gtk_widget_get_parent(tab->ui.scrolled) : NULL;
    if (!overlay || !GTK_IS_OVERLAY(overlay)) return;

    v->area = tall_area_new(on_draw, tab);
    g_object_add_weak_pointer(G_OBJECT(v->area), (gpointer *)&v->area);
    gtk_widget_set_hexpand(v->area, TRUE);
    gtk_widget_set_focusable(v->area, TRUE);
    gtk_widget_set_focus_on_click(v->area, TRUE);
    g_signal_connect(v->area, "resize", G_CALLBACK(on_area_resize), tab);

    v->scrolled = gtk_scrolled_window_new();
    g_object_add_weak_pointer(G_OBJECT(v->scrolled), (gpointer *)&v->scrolled);
    tall_area_follow(v->area, GTK_SCROLLED_WINDOW(v->scrolled));
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(v->scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(v->scrolled), v->area);

    if (GtkWidget *vp = gtk_scrolled_window_get_child(GTK_SCROLLED_WINDOW(v->scrolled)))
        if (GTK_IS_VIEWPORT(vp)) gtk_viewport_set_scroll_to_focus(GTK_VIEWPORT(vp), FALSE);
    gtk_widget_set_hexpand(v->scrolled, TRUE);
    gtk_widget_set_vexpand(v->scrolled, TRUE);
    gtk_widget_set_visible(v->scrolled, FALSE);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), v->scrolled);

    g_signal_connect(vadj_of(v), "value-changed", G_CALLBACK(on_vadj_changed), tab);
    g_signal_connect(vadj_of(v), "notify::page-size", G_CALLBACK(on_insets_changed), tab);

    GtkGesture *click = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(click), GDK_BUTTON_PRIMARY);
    g_signal_connect(click, "pressed", G_CALLBACK(on_click_pressed), tab);
    gtk_widget_add_controller(v->area, GTK_EVENT_CONTROLLER(click));

    GtkGesture *right = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(right), GDK_BUTTON_SECONDARY);
    g_signal_connect(right, "pressed", G_CALLBACK(on_right_click), tab);
    gtk_widget_add_controller(v->area, GTK_EVENT_CONTROLLER(right));

    GtkEventController *motion = gtk_event_controller_motion_new();
    g_signal_connect(motion, "motion", G_CALLBACK(on_motion), tab);
    g_signal_connect(motion, "leave", G_CALLBACK(on_leave), tab);
    gtk_widget_add_controller(v->area, motion);

    organize_dnd_attach(tab, v->area);

    GtkEventController *scroll = gtk_event_controller_scroll_new(GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
    gtk_event_controller_set_propagation_phase(scroll, GTK_PHASE_CAPTURE);
    g_signal_connect(scroll, "scroll", G_CALLBACK(on_scroll), tab);
    gtk_widget_add_controller(v->scrolled, scroll);

    if (tab->cover.bin) {
        g_signal_connect(tab->cover.bin, "notify::margin-top", G_CALLBACK(on_insets_changed), tab);
        g_signal_connect(tab->cover.bin, "notify::margin-bottom", G_CALLBACK(on_insets_changed), tab);
    }

    if (tab->app && tab->app->window)
        g_signal_connect_object(tab->app->window, "notify::is-active", G_CALLBACK(on_window_active), v->area,
                                (GConnectFlags)0);
}

void organize_view_sync_chrome(App *app) {
    if (!app || app->ui_torn_down) return;
    if (!organize_view_active(app->activeTab())) return;
    GtkWidget *off[] = {
        app->fit_width_btn, app->fit_page_btn, app->toc_toggle_btn,
        app->rotate_left_item, app->rotate_right_item, app->continuous_check, app->dual_check,
        app->print_item,
    };
    for (GtkWidget *w : off)
        if (w) gtk_widget_set_sensitive(w, FALSE);
}

static void sync_chrome_for(Tab *tab) {
    App *app = tab ? tab->app : NULL;
    if (!app || app->ui_torn_down || app->activeTab() != tab) return;
    sync_settings_ui(app);
    ui_toc_sync(app);
}

gboolean organize_view_active(Tab *tab) {
    OrganizeView *v = view_of(tab);
    return v && v->active;
}

void organize_view_enter(Tab *tab) {
    OrganizeState *st = organize_state_ensure(tab);
    if (!st) return;
    if (!st->view) {
        OrganizeView *v = g_new0(OrganizeView, 1);
        v->tab = tab;
        v->cache = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, thumb_entry_free);
        v->drop_gap = -1;
        v->hover = -1;
        st->view = v;
    }
    OrganizeView *v = st->view;
    if (!v->scrolled) build_widgets(tab, v);
    if (!v->scrolled) return;
    if (v->active) return;
    LOG_UI("organize: enter grid mode, doc=%d pages=%d", tab->doc_id, st->plan.n);

    tab->closeFieldEditor(TRUE);
    tab->closeTextAnnotEditor(TRUE);
    if (tab->sel.popover) gtk_popover_popdown(GTK_POPOVER(tab->sel.popover));

    v->active = TRUE;
    v->marks_was_visible = tab->ui.marks_area && gtk_widget_get_visible(tab->ui.marks_area);
    if (tab->ui.scrolled) gtk_widget_set_visible(tab->ui.scrolled, FALSE);
    if (tab->ui.marks_area) gtk_widget_set_visible(tab->ui.marks_area, FALSE);
    gtk_widget_set_visible(v->scrolled, TRUE);
    relayout(tab);
    gtk_widget_grab_focus(v->area);
    update_status(tab->app);
    sync_chrome_for(tab);
    schedule_requests(tab);
}

void organize_view_leave(Tab *tab) {
    OrganizeView *v = view_of(tab);
    if (!v || !v->active) return;
    LOG_UI("organize: leave grid mode, doc=%d", tab->doc_id);
    anim_stop(v);
    drop_stop(v);
    v->active = FALSE;
    v->drop_gap = -1;
    v->hover = -1;
    if (v->request_idle) {
        g_source_remove(v->request_idle);
        v->request_idle = 0;
    }
    if (tab->app && tab->app->jobs) drop_queued_thumbs(tab, v);
    if (v->scrolled) gtk_widget_set_visible(v->scrolled, FALSE);
    if (tab->ui.scrolled) gtk_widget_set_visible(tab->ui.scrolled, TRUE);
    if (tab->ui.marks_area && v->marks_was_visible) gtk_widget_set_visible(tab->ui.marks_area, TRUE);
    if (tab->ui.drawing_area) gtk_widget_queue_draw(tab->ui.drawing_area);
    update_status(tab->app);
    sync_chrome_for(tab);
}

void organize_view_free(OrganizeState *st) {
    if (!st || !st->view) return;
    OrganizeView *v = st->view;
    if (v->request_idle) g_source_remove(v->request_idle);
    anim_stop(v);
    drop_stop(v);
    if (v->area) g_object_remove_weak_pointer(G_OBJECT(v->area), (gpointer *)&v->area);
    if (v->scrolled) g_object_remove_weak_pointer(G_OBJECT(v->scrolled), (gpointer *)&v->scrolled);
    g_hash_table_destroy(v->cache);
    g_free(v);
    st->view = NULL;
}

void organize_view_refresh(Tab *tab) {
    OrganizeView *v = view_of(tab);
    if (!v || !v->active) return;
    if (v->hover >= tab->organize->plan.n) v->hover = -1;
    relayout(tab);
    schedule_requests(tab);
}

void organize_view_forget_doc(Tab *tab, int doc_id) {
    OrganizeView *v = view_of(tab);
    if (!v) return;
    GHashTableIter it;
    gpointer k, val;
    [[maybe_unused]] int dropped = 0;
    g_hash_table_iter_init(&it, v->cache);
    while (g_hash_table_iter_next(&it, &k, &val)) {
        int doc = -1;
        if (sscanf((const char *)k, "%d:", &doc) != 1 || doc != doc_id) continue;
        ThumbEntry *e = (ThumbEntry *)val;
        if (e->surf) v->cache_bytes -= e->bytes;
        g_hash_table_iter_remove(&it);
        dropped++;
    }
    LOG_UI("organize: %d thumbnails of doc=%d forgotten", dropped, doc_id);
    if (v->active && v->area) gtk_widget_queue_draw(v->area);
}

static void prune_cache(OrganizeView *v) {
    if (v->cache_bytes <= THUMB_CACHE_MAX_BYTES) return;
    GPtrArray *keys = g_ptr_array_new();
    GHashTableIter it;
    gpointer k, val;
    g_hash_table_iter_init(&it, v->cache);
    while (g_hash_table_iter_next(&it, &k, &val)) {
        ThumbEntry *e = (ThumbEntry *)val;
        if (e->surf && e->last_use < v->frame) g_ptr_array_add(keys, k);
    }
    g_ptr_array_sort_with_data(keys, [](gconstpointer a, gconstpointer b, gpointer d) -> gint {
        GHashTable *cache = (GHashTable *)d;
        const ThumbEntry *ea = (const ThumbEntry *)g_hash_table_lookup(cache, *(const char *const *)a);
        const ThumbEntry *eb = (const ThumbEntry *)g_hash_table_lookup(cache, *(const char *const *)b);
        return ea->last_use < eb->last_use ? -1 : ea->last_use > eb->last_use ? 1 : 0;
    }, v->cache);
    [[maybe_unused]] int dropped = 0;
    for (guint i = 0; i < keys->len && v->cache_bytes > THUMB_CACHE_MAX_BYTES * 3 / 4; i++) {
        ThumbEntry *e = (ThumbEntry *)g_hash_table_lookup(v->cache, g_ptr_array_index(keys, i));
        v->cache_bytes -= e->bytes;
        g_hash_table_remove(v->cache, g_ptr_array_index(keys, i));
        dropped++;
    }
    g_ptr_array_free(keys, TRUE);
    LOG_UI("organize: thumbnail cache pruned (%d dropped, %zu KB left)", dropped, v->cache_bytes / 1024);
}

void organize_view_deliver_thumb(Tab *tab, Result *r) {
    OrganizeView *v = view_of(tab);
    if (!v) return;
    char *key = thumb_key(r->thumb_src_doc_id, r->page_no, r->thumb_rot, r->thumb_box, r->thumb_px);
    ThumbEntry *e = (ThumbEntry *)g_hash_table_lookup(v->cache, key);
    if (!e) {

        e = g_new0(ThumbEntry, 1);
        g_hash_table_insert(v->cache, key, e);
    } else {
        g_free(key);
    }
    e->pending = FALSE;
    if (r->error || !r->pixels) {
        e->failed = TRUE;
    } else {
        if (e->surf) {
            v->cache_bytes -= e->bytes;
            cairo_surface_destroy(e->surf);
        }
        e->surf = cairo_image_surface_create_for_data(r->pixels, CAIRO_FORMAT_ARGB32, r->width, r->height, r->stride);
        static const cairo_user_data_key_t pixels_key = {};
        cairo_surface_set_user_data(e->surf, &pixels_key, r->pixels, g_free);
        r->pixels = NULL;
        e->bytes = (size_t)r->stride * (size_t)r->height;
        e->failed = FALSE;
        v->cache_bytes += e->bytes;
        prune_cache(v);
    }
    if (v->active && v->area) gtk_widget_queue_draw(v->area);
}

gboolean organize_view_zoom(Tab *tab, OrganizeZoom how) {
    OrganizeView *v = view_of(tab);
    if (!v || !v->active) return FALSE;
    OrganizeState *st = tab->organize;
    double w = view_width(v);
    int t = st->thumb_px;
    switch (how) {
        case ORGANIZE_ZOOM_IN: t = org_grid_zoom_step(t, w, +1); break;
        case ORGANIZE_ZOOM_OUT: t = org_grid_zoom_step(t, w, -1); break;
        case ORGANIZE_ZOOM_FIT_WIDTH: t = org_grid_thumb_max(w); break;
        case ORGANIZE_ZOOM_FIT_PAGE: {
            double top, bottom;
            insets(tab, &top, &bottom);
            double h = gtk_adjustment_get_page_size(vadj_of(v));
            if (h <= 0) h = gtk_widget_get_height(v->scrolled);
            t = org_grid_thumb_fit_height(w, h, top, bottom);
            break;
        }
    }
    double top, bottom;
    insets(tab, &top, &bottom);
    double anchor = top + (gtk_widget_get_height(v->scrolled) - top - bottom) / 2.0;
    apply_zoom(tab, t, anchor);
    return TRUE;
}

static void scroll_to_index(Tab *tab, int index) {
    OrganizeView *v = view_of(tab);
    if (!v || v->grid.n <= 0) return;
    index = CLAMP(index, 0, v->grid.n - 1);
    double x, y;
    org_grid_cell(&v->grid, index, &x, &y);

    gtk_adjustment_set_value(vadj_of(v), y - v->grid.top - ORG_GRID_PAD);
}

void organize_view_reveal(Tab *tab, int index) {
    OrganizeView *v = view_of(tab);
    if (!v || !v->active || index < 0 || index >= v->grid.n) return;
    double x, y;
    org_grid_cell(&v->grid, index, &x, &y);
    GtkAdjustment *adj = vadj_of(v);
    double top = gtk_adjustment_get_value(adj) + v->grid.top, bottom = gtk_adjustment_get_value(adj) + gtk_adjustment_get_page_size(adj);
    if (y >= top && y + v->grid.cell_h <= bottom) return;
    scroll_to_index(tab, index);
}

gboolean organize_view_goto(Tab *tab, int index) {
    OrganizeView *v = view_of(tab);
    if (!v || !v->active) return FALSE;
    OrganizeState *st = tab->organize;
    if (index >= 0 && index < st->plan.n) {
        page_select_highlight(&st->sel, index);
        scroll_to_index(tab, index);
        selection_changed(tab);
    }
    return TRUE;
}

gboolean organize_view_step(Tab *tab, int dir) {
    OrganizeView *v = view_of(tab);
    if (!v || !v->active) return FALSE;
    GtkAdjustment *adj = vadj_of(v);
    gtk_adjustment_set_value(adj, gtk_adjustment_get_value(adj) + dir * (v->grid.cell_h + ORG_GRID_GAP));
    return TRUE;
}

gboolean organize_view_update_status(App *app, Tab *tab) {
    OrganizeView *v = view_of(tab);
    if (!v || !v->active) return FALSE;
    OrganizeState *st = tab->organize;
    int n = st->plan.n;

    int cur = st->sel.highlight >= 0 && st->sel.highlight < n ? st->sel.highlight : -1;
    for (int i = 0; cur < 0 && i < n; i++)
        if (st->sel.sel[i]) cur = i;
    if (cur < 0) {
        GtkAdjustment *adj = vadj_of(v);
        double val = gtk_adjustment_get_value(adj) + v->grid.top;
        int first, last;
        org_grid_visible(&v->grid, val, val + 1 + gtk_adjustment_get_page_size(adj), &first, &last);
        cur = first <= last ? first : 0;
    }
    int digits = 1;
    for (int k = n; k >= 10; k /= 10) digits++;
    gtk_editable_set_width_chars(GTK_EDITABLE(app->page_entry), digits);
    gtk_editable_set_max_width_chars(GTK_EDITABLE(app->page_entry), digits);
    char label[64];
    if (!gtk_editable_label_get_editing(GTK_EDITABLE_LABEL(app->page_entry))) {
        snprintf(label, sizeof(label), "%d", n > 0 ? cur + 1 : 0);
        gtk_editable_set_text(GTK_EDITABLE(app->page_entry), label);
    }
    snprintf(label, sizeof(label), "/ %d", n);
    gtk_label_set_text(GTK_LABEL(app->page_total_label), label);
    snprintf(label, sizeof(label), "%d%%", org_grid_zoom_pct(st->thumb_px, view_width(v)));
    gtk_label_set_text(GTK_LABEL(app->zoom_label), label);
    return TRUE;
}

void organize_view_select_all(Tab *tab) {
    OrganizeState *st = tab ? tab->organize : NULL;
    if (!st) return;
    LOG_UI("user interaction: organize select all, doc=%d", tab->doc_id);
    page_select_all(&st->sel);
    selection_changed(tab);
}

void organize_view_select_parity(Tab *tab, gboolean odd) {
    OrganizeState *st = tab ? tab->organize : NULL;
    if (!st) return;
    LOG_UI("user interaction: organize select %s pages, doc=%d", odd ? "odd" : "even", tab->doc_id);
    page_select_parity(&st->sel, odd ? 1 : 0);
    selection_changed(tab);
}

void organize_view_select_none(Tab *tab) {
    OrganizeState *st = tab ? tab->organize : NULL;
    if (!st) return;
    page_select_clear(&st->sel);
    selection_changed(tab);
}

int organize_view_insert_gap(Tab *tab) {
    OrganizeState *st = tab ? tab->organize : NULL;
    if (!st) return -1;
    for (int i = st->plan.n - 1; i >= 0; i--)
        if (st->sel.sel[i]) return i + 1;
    if (st->sel.highlight >= 0 && st->sel.highlight < st->plan.n) return st->sel.highlight + 1;
    return st->plan.n;
}

static int paste_gap(OrganizeState *st) {
    for (int i = st->plan.n - 1; i >= 0; i--)
        if (st->sel.sel[i]) return i + 1;
    if (st->sel.highlight >= 0 && st->sel.highlight < st->plan.n) return st->sel.highlight + 1;
    return st->plan.n;
}

gboolean organize_view_handle_key(Tab *tab, guint keyval, GdkModifierType state) {
    OrganizeView *v = view_of(tab);
    if (!v || !v->active) return FALSE;

    GtkRoot *root = v->area ? gtk_widget_get_root(v->area) : NULL;
    GtkWidget *focus = root ? gtk_root_get_focus(root) : NULL;
    if (focus && (GTK_IS_EDITABLE(focus) || GTK_IS_TEXT_VIEW(focus))) return FALSE;
    if (state & (GDK_ALT_MASK | GDK_SUPER_MASK)) return FALSE;
    OrganizeState *st = tab->organize;
    gboolean ctrl = (state & GDK_CONTROL_MASK) != 0, shift = (state & GDK_SHIFT_MASK) != 0;

    int selected = organize_target_count(tab);

    if (ctrl) {
        switch (keyval) {
            case GDK_KEY_a: case GDK_KEY_A:
                if (shift) return FALSE;
                organize_view_select_all(tab);
                return TRUE;
            case GDK_KEY_z: case GDK_KEY_Z:
                if (shift) organize_redo(tab); else organize_undo(tab);
                return TRUE;
            case GDK_KEY_y: case GDK_KEY_Y:
                organize_redo(tab);
                return TRUE;
            case GDK_KEY_c: case GDK_KEY_C:
                if (selected) organize_op_copy(tab);
                return TRUE;
            case GDK_KEY_v: case GDK_KEY_V:
                organize_op_paste(tab, paste_gap(st));
                return TRUE;
            case GDK_KEY_d: case GDK_KEY_D:
                if (selected) organize_op_duplicate(tab);
                return TRUE;
            case GDK_KEY_r: case GDK_KEY_R:
                if (selected) organize_op_rotate(tab, shift ? -1 : +1);
                return TRUE;
            case GDK_KEY_plus: case GDK_KEY_equal: case GDK_KEY_KP_Add:
                organize_view_zoom(tab, ORGANIZE_ZOOM_IN);
                return TRUE;
            case GDK_KEY_minus: case GDK_KEY_KP_Subtract:
                organize_view_zoom(tab, ORGANIZE_ZOOM_OUT);
                return TRUE;

            case GDK_KEY_f: case GDK_KEY_F:
            case GDK_KEY_g: case GDK_KEY_G:
            case GDK_KEY_h: case GDK_KEY_H:
            case GDK_KEY_u: case GDK_KEY_U:
            case GDK_KEY_k: case GDK_KEY_K:
            case GDK_KEY_x: case GDK_KEY_X:
                return TRUE;
            default:
                return FALSE;
        }
    }

    switch (keyval) {
        case GDK_KEY_Escape:

            if (page_select_count(&st->sel) > 0) {
                organize_view_select_none(tab);
                return TRUE;
            }
            if (st->sel.highlight >= 0) {
                page_select_highlight(&st->sel, -1);
                selection_changed(tab);
                return TRUE;
            }
            return FALSE;
        case GDK_KEY_Delete: case GDK_KEY_KP_Delete:
            if (selected) organize_op_delete(tab);
            return TRUE;
        case GDK_KEY_Page_Down: organize_view_step(tab, +1); return TRUE;
        case GDK_KEY_Page_Up: organize_view_step(tab, -1); return TRUE;
        case GDK_KEY_Home: scroll_to_index(tab, 0); return TRUE;
        case GDK_KEY_End: scroll_to_index(tab, st->plan.n - 1); return TRUE;
        case GDK_KEY_plus: case GDK_KEY_equal: case GDK_KEY_KP_Add:
            organize_view_zoom(tab, ORGANIZE_ZOOM_IN);
            return TRUE;
        case GDK_KEY_minus: case GDK_KEY_KP_Subtract:
            organize_view_zoom(tab, ORGANIZE_ZOOM_OUT);
            return TRUE;

        case GDK_KEY_Tab: case GDK_KEY_ISO_Left_Tab:
            return TRUE;
        default:
            return FALSE;
    }
}

GtkWidget *organize_view_canvas(Tab *tab) {
    OrganizeView *v = view_of(tab);
    return (v && v->active) ? v->area : NULL;
}

GtkWidget *organize_view_scrolled(Tab *tab) {
    OrganizeView *v = view_of(tab);
    return (v && v->active) ? v->scrolled : NULL;
}

int organize_view_index_at(Tab *tab, double x, double y) {
    OrganizeView *v = view_of(tab);
    return (v && v->active) ? org_grid_index_at(&v->grid, x, y) : -1;
}

int organize_view_gap_at(Tab *tab, double x, double y) {
    OrganizeView *v = view_of(tab);
    return (v && v->active) ? org_grid_gap_at(&v->grid, x, y) : -1;
}

static void drop_stop(OrganizeView *v) {
    if (v->drop.tick_id && v->area) gtk_widget_remove_tick_callback(v->area, v->drop.tick_id);
    v->drop.tick_id = 0;
}

static gboolean drop_tick(GtkWidget *w, GdkFrameClock *clock, gpointer user_data) {
    OrganizeView *v = (OrganizeView *)user_data;
    if (v->drop_gap < 0) {
        v->drop.tick_id = 0;
        return G_SOURCE_REMOVE;
    }
    gint64 now = gdk_frame_clock_get_frame_time(clock);
    double dt = (now - v->drop.last_us) / 1e6;
    v->drop.last_us = now;
    double tx, ty0, ty1;
    org_grid_gap_line(&v->grid, v->drop_gap, &tx, &ty0, &ty1);
    if (v->drop.y0 != ty0) {
        v->drop.x = tx;
        v->drop.y0 = ty0;
    } else {
        v->drop.x = org_anim_follow(v->drop.x, tx, dt, ORG_DROP_FOLLOW_TAU_S);
    }
    v->drop.alpha = org_anim_smoothstep(org_anim_progress(now - v->drop.shown_us, ORG_DROP_FADE_US));
    gtk_widget_queue_draw(w);
    if (v->drop.x != tx || v->drop.alpha < 1.0) return G_SOURCE_CONTINUE;

    v->drop.tick_id = 0;
    return G_SOURCE_REMOVE;
}

void organize_view_set_drop_gap(Tab *tab, int gap) {
    OrganizeView *v = view_of(tab);
    if (!v || v->drop_gap == gap) return;
    int old_gap = v->drop_gap;
    gboolean was_shown = old_gap >= 0;
    v->drop_gap = gap;
    if (!v->area) return;
    gtk_widget_queue_draw(v->area);
    if (gap < 0) {
        drop_stop(v);
        return;
    }
    gboolean enabled = TRUE;
    g_object_get(gtk_widget_get_settings(v->area), "gtk-enable-animations", &enabled, NULL);
    if (!enabled || !gtk_widget_get_mapped(v->area)) return;

    gint64 now = g_get_monotonic_time();
    if (!was_shown) {

        double ty1;
        org_grid_gap_line(&v->grid, gap, &v->drop.x, &v->drop.y0, &ty1);
        v->drop.alpha = 0.0;
        v->drop.shown_us = now;
        drop_stop(v);
    }
    if (!v->drop.tick_id) {

        if (was_shown) {
            double ty1;
            org_grid_gap_line(&v->grid, old_gap, &v->drop.x, &v->drop.y0, &ty1);
            v->drop.alpha = 1.0;
            v->drop.shown_us = now - ORG_DROP_FADE_US;
        }
        v->drop.last_us = now;
        v->drop.tick_id = gtk_widget_add_tick_callback(v->area, drop_tick, v, NULL);
    }
}

int organize_view_check_at(Tab *tab, double x, double y) {
    OrganizeView *v = view_of(tab);
    return (v && v->active) ? org_grid_check_at(&v->grid, x, y) : -1;
}

cairo_surface_t *organize_view_thumb_surface(Tab *tab, int index) {
    OrganizeView *v = view_of(tab);
    if (!v || index < 0 || index >= tab->organize->plan.n) return NULL;
    ThumbEntry *e = best_entry(v, &tab->organize->plan.e[index], wanted_bucket(v));
    return (e && e->surf) ? e->surf : NULL;
}
