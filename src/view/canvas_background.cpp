#include "canvas_background.h"

#include <math.h>
#include <string.h>

#include "../core/app_log.h"
#include "../core/image_limits.h"
#include <glib/gstdio.h>
#include "../core/tab_full.h"
#include "../app/app_state.h"

#define CANVAS_BG_IMAGE_MAX 3840

static cairo_surface_t *load_image_surface(const char *path) {
    GError *error = NULL;

    int info_w = 0, info_h = 0;
    gdk_pixbuf_get_file_info(path, &info_w, &info_h);
    GStatBuf st;
    gint64 file_bytes = g_stat(path, &st) == 0 ? (gint64)st.st_size : -1;
    if (!image_limits_ok(info_w, info_h, file_bytes)) {
        g_message("canvas background: %s too large (%dx%d)", path, info_w, info_h);
        return NULL;
    }
    GdkPixbuf *raw = gdk_pixbuf_new_from_file(path, &error);
    if (!raw) {
        g_message("canvas background: cannot read %s: %s", path, error ? error->message : "?");
        g_clear_error(&error);
        return NULL;
    }
    GdkPixbuf *full = gdk_pixbuf_apply_embedded_orientation(raw);
    g_object_unref(raw);

    int w = gdk_pixbuf_get_width(full), h = gdk_pixbuf_get_height(full);
    int longest = MAX(w, h);
    if (longest > CANVAS_BG_IMAGE_MAX) {
        GdkPixbuf *small = gdk_pixbuf_scale_simple(full, MAX(1, (int)((gint64)w * CANVAS_BG_IMAGE_MAX / longest)),
                                                   MAX(1, (int)((gint64)h * CANVAS_BG_IMAGE_MAX / longest)),
                                                   GDK_INTERP_BILINEAR);
        g_object_unref(full);
        full = small;
        if (!full) return NULL;
        w = gdk_pixbuf_get_width(full);
        h = gdk_pixbuf_get_height(full);
    }

    cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
    if (cairo_surface_status(surf) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(surf);
        g_object_unref(full);
        return NULL;
    }

    int n = gdk_pixbuf_get_n_channels(full), src_stride = gdk_pixbuf_get_rowstride(full);
    gboolean alpha = gdk_pixbuf_get_has_alpha(full);
    const guchar *src_pixels = gdk_pixbuf_read_pixels(full);
    unsigned char *dst_pixels = cairo_image_surface_get_data(surf);
    int dst_stride = cairo_image_surface_get_stride(surf);
    for (int y = 0; y < h; y++) {
        const guchar *src = src_pixels + (gsize)y * src_stride;
        guint32 *dst = (guint32 *)(dst_pixels + (gsize)y * dst_stride);
        for (int x = 0; x < w; x++, src += n) {
            guint32 a = alpha ? src[3] : 255;
            guint32 r = src[0] * a / 255, g = src[1] * a / 255, b = src[2] * a / 255;
            dst[x] = (a << 24) | (r << 16) | (g << 8) | b;
        }
    }
    cairo_surface_mark_dirty(surf);
    g_object_unref(full);
    return surf;
}

typedef struct {
    char *path;
    guint generation;
} BgLoad;

static void bg_load_free(gpointer data) {
    BgLoad *load = (BgLoad *)data;
    g_free(load->path);
    g_free(load);
}

static void bg_load_thread(GTask *task, gpointer, gpointer task_data, GCancellable *) {
    cairo_surface_t *surf = load_image_surface(((BgLoad *)task_data)->path);
    g_task_return_pointer(task, surf, surf ? (GDestroyNotify)cairo_surface_destroy : NULL);
}

static void bg_load_done(GObject *, GAsyncResult *res, gpointer user_data) {
    App *app = (App *)user_data;
    BgLoad *load = (BgLoad *)g_task_get_task_data(G_TASK(res));
    cairo_surface_t *surf = (cairo_surface_t *)g_task_propagate_pointer(G_TASK(res), NULL);

    if (app->ui_torn_down || load->generation != app->canvas_bg_generation) {
        if (surf) cairo_surface_destroy(surf);
        return;
    }
    app->canvas_bg_surface = surf;
    canvas_bg_changed(app);
}

static cairo_surface_t *current_image(App *app) {
    if (!app->canvas_bg_image || !*app->canvas_bg_image) return NULL;
    if (g_strcmp0(app->canvas_bg_surface_path, app->canvas_bg_image) != 0) {
        canvas_bg_free(app);
        app->canvas_bg_surface_path = g_strdup(app->canvas_bg_image);
        BgLoad *load = g_new0(BgLoad, 1);
        load->path = g_strdup(app->canvas_bg_image);
        load->generation = app->canvas_bg_generation;
        GTask *task = g_task_new(NULL, NULL, bg_load_done, app);
        g_task_set_task_data(task, load, bg_load_free);
        g_task_run_in_thread(task, bg_load_thread);
        g_object_unref(task);
    }
    return app->canvas_bg_surface;
}

#define PARALLAX_FACTOR      0.15
#define PARALLAX_MAX_TRAVEL  0.25

static double parallax_axis(GtkAdjustment *adj, double viewport, double *travel) {
    *travel = 0;
    if (!adj) return 0;
    double scrollable = gtk_adjustment_get_upper(adj) - gtk_adjustment_get_lower(adj) - gtk_adjustment_get_page_size(adj);
    if (scrollable <= 0) return 0;
    *travel = floor(fmin(scrollable * PARALLAX_FACTOR, viewport * PARALLAX_MAX_TRAVEL));
    return *travel * (gtk_adjustment_get_value(adj) - gtk_adjustment_get_lower(adj)) / scrollable;
}

typedef struct {
    cairo_surface_t *surf;
    guint generation;
    int w, h, sf;
} FillCache;

static void fill_cache_free(gpointer data) {
    FillCache *c = (FillCache *)data;
    if (c->surf) cairo_surface_destroy(c->surf);
    g_free(c);
}

static cairo_surface_t *fill_surface(GtkWidget *area, App *app, cairo_surface_t *img, int w, int h) {
    int sf = gtk_widget_get_scale_factor(area);
    FillCache *c = (FillCache *)g_object_get_data(G_OBJECT(area), "canvas-bg-fill");
    if (c && c->surf && c->generation == app->canvas_bg_generation && c->w == w && c->h == h && c->sf == sf)
        return c->surf;
    if (!c) {
        c = g_new0(FillCache, 1);
        g_object_set_data_full(G_OBJECT(area), "canvas-bg-fill", c, fill_cache_free);
    }
    if (c->surf) cairo_surface_destroy(c->surf);
    c->surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w * sf, h * sf);
    cairo_surface_set_device_scale(c->surf, sf, sf);
    c->generation = app->canvas_bg_generation;
    c->w = w; c->h = h; c->sf = sf;

    double iw = cairo_image_surface_get_width(img), ih = cairo_image_surface_get_height(img);
    double s = fmax(w / iw, h / ih);
    cairo_t *cr = cairo_create(c->surf);
    cairo_translate(cr, (w - iw * s) / 2.0, (h - ih * s) / 2.0);
    cairo_scale(cr, s, s);
    cairo_set_source_surface(cr, img, 0, 0);

    cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_BILINEAR);
    cairo_pattern_set_extend(cairo_get_source(cr), CAIRO_EXTEND_PAD);
    cairo_paint(cr);
    cairo_destroy(cr);
    return c->surf;
}

static void on_bg_draw(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer user_data) {
    App *app = (App *)user_data;
    if (app->canvas_bg_mode == CANVAS_BG_THEME) return;

    if (app->canvas_bg_mode == CANVAS_BG_COLOR) {
        gdk_cairo_set_source_rgba(cr, &app->canvas_bg_color);
        cairo_paint(cr);
        return;
    }

    cairo_surface_t *img = current_image(app);
    if (!img) return;
    double iw = cairo_image_surface_get_width(img), ih = cairo_image_surface_get_height(img);

    GtkAdjustment *hadj = NULL, *vadj = NULL;
    if (app->canvas_bg_parallax) {
        hadj = (GtkAdjustment *)g_object_get_data(G_OBJECT(area), "canvas-bg-hadj");
        vadj = (GtkAdjustment *)g_object_get_data(G_OBJECT(area), "canvas-bg-vadj");
    }
    double tx, ty;
    double ox = parallax_axis(hadj, width, &tx);
    double oy = parallax_axis(vadj, height, &ty);

    double sf = gtk_widget_get_scale_factor(GTK_WIDGET(area));
    cairo_save(cr);
    switch (app->canvas_bg_fit) {
        case CANVAS_BG_FIT_TILE: {
            double sx = hadj ? gtk_adjustment_get_value(hadj) * PARALLAX_FACTOR * sf : 0;
            double sy = vadj ? gtk_adjustment_get_value(vadj) * PARALLAX_FACTOR * sf : 0;
            cairo_scale(cr, 1.0 / sf, 1.0 / sf);
            cairo_set_source_surface(cr, img, -round(fmod(sx, iw)), -round(fmod(sy, ih)));
            cairo_pattern_set_extend(cairo_get_source(cr), CAIRO_EXTEND_REPEAT);
            break;
        }
        case CANVAS_BG_FIT_CENTER:

            cairo_scale(cr, 1.0 / sf, 1.0 / sf);
            cairo_set_source_surface(cr, img, round(((width + tx) * sf - iw) / 2.0 - ox * sf),
                                     round(((height + ty) * sf - ih) / 2.0 - oy * sf));
            break;
        default:
            cairo_set_source_surface(cr, fill_surface(GTK_WIDGET(area), app, img, width + (int)tx, height + (int)ty),
                                     -round(ox), -round(oy));
            break;
    }
    cairo_paint(cr);
    cairo_restore(cr);
}

static void on_scroll_for_parallax(GtkAdjustment *, gpointer area) {
    App *app = (App *)g_object_get_data(G_OBJECT(area), "canvas-bg-app");
    if (app && app->canvas_bg_parallax && app->canvas_bg_mode == CANVAS_BG_IMAGE)
        gtk_widget_queue_draw(GTK_WIDGET(area));
}

GtkWidget *canvas_bg_area_new(App *app, GtkWidget *scrolled) {
    GtkWidget *area = gtk_drawing_area_new();
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(area), on_bg_draw, app, NULL);
    gtk_widget_set_hexpand(area, TRUE);
    gtk_widget_set_vexpand(area, TRUE);
    gtk_widget_set_can_target(area, FALSE);
    g_object_set_data(G_OBJECT(area), "canvas-bg-app", app);

    const char *keys[] = { "canvas-bg-hadj", "canvas-bg-vadj" };
    GtkAdjustment *adjs[] = { gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(scrolled)),
                              gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scrolled)) };
    for (int i = 0; i < 2; i++) {
        g_object_set_data_full(G_OBJECT(area), keys[i], g_object_ref(adjs[i]), g_object_unref);
        g_signal_connect_object(adjs[i], "value-changed", G_CALLBACK(on_scroll_for_parallax), area, (GConnectFlags)0);
    }
    return area;
}

void canvas_bg_changed(App *app) {
    for (guint i = 0; i < app->tabs->len; i++) {
        Tab *t = (Tab *)g_ptr_array_index(app->tabs, i);
        if (t->ui.bg_area) gtk_widget_queue_draw(t->ui.bg_area);
    }
}

void canvas_bg_free(App *app) {
    app->canvas_bg_generation++;
    if (app->canvas_bg_surface) cairo_surface_destroy(app->canvas_bg_surface);
    app->canvas_bg_surface = NULL;
    g_free(app->canvas_bg_surface_path);
    app->canvas_bg_surface_path = NULL;
}
