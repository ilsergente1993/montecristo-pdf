#ifndef PDFVIEWER_WAVE_ASCII_H
#define PDFVIEWER_WAVE_ASCII_H

#include <gtk/gtk.h>
#include <math.h>
#include <pango/pangocairo.h>

#include <vector>

static const char WAVE_RAMP[] = " .:-=+*#%@";
#define WAVE_RAMP_N ((int)(sizeof(WAVE_RAMP) - 1))

static inline double wave_sin(double x) {
    enum { N = 4096 };
    static const std::vector<float> table = [] {
        std::vector<float> t(N);
        for (int i = 0; i < N; i++) t[i] = (float)sin((i + 0.5) * 2 * G_PI / N);
        return t;
    }();
    return table[(size_t)((gint64)(x * (N / (2 * G_PI)) + 1048576.0 * N) & (N - 1))];
}

static inline double wave_fbm(double x, double y) {
    double v = 0.0, amp = 0.55, fx = 1.0, fy = 1.0;
    for (int o = 0; o < 4; o++) {
        v += amp * wave_sin(x * fx * 1.31 + wave_sin(y * fy * 0.71 + o * 1.7 + G_PI_2)) *
                    wave_sin(y * fy * 0.93 - x * fx * 0.29 + o * 2.3 + G_PI_2);
        fx *= 1.93;
        fy *= 1.87;
        amp *= 0.56;
    }
    return v;
}

struct WaveMetrics {
    cairo_scaled_font_t *scaled_font;
    int cell_w, cell_h;
    int cached_width, cached_height;
};

static inline void wave_metrics_free(gpointer data) {
    WaveMetrics *m = (WaveMetrics *)data;
    if (m->scaled_font) cairo_scaled_font_destroy(m->scaled_font);
    g_free(m);
}

static inline WaveMetrics *wave_metrics_for(GtkWidget *area) {
    WaveMetrics *m = (WaveMetrics *)g_object_get_data(G_OBJECT(area), "wave-metrics");
    if (!m) {
        m = g_new0(WaveMetrics, 1);
        g_object_set_data_full(G_OBJECT(area), "wave-metrics", m, wave_metrics_free);
    }
    return m;
}

static inline void wave_refresh_metrics(GtkDrawingArea *area, WaveMetrics *m, int width, int height) {
    PangoLayout *probe = gtk_widget_create_pango_layout(GTK_WIDGET(area), "M");
    int cell_w, cell_h;
    pango_layout_get_pixel_size(probe, &cell_w, &cell_h);
    g_object_unref(probe);
    if (cell_w <= 0) cell_w = 8;
    if (cell_h <= 0) cell_h = 16;

    cairo_scaled_font_t *scaled_font = NULL;
    PangoContext *ctx = gtk_widget_get_pango_context(GTK_WIDGET(area));
    PangoFontDescription *desc = pango_context_get_font_description(ctx);
    PangoFontMap *font_map = pango_context_get_font_map(ctx);
    PangoFont *font = desc && font_map ? pango_font_map_load_font(font_map, ctx, desc) : NULL;
    if (font && PANGO_IS_CAIRO_FONT(font)) {
        scaled_font = pango_cairo_font_get_scaled_font(PANGO_CAIRO_FONT(font));
        if (scaled_font) cairo_scaled_font_reference(scaled_font);
    }
    if (font) g_object_unref(font);

    if (m->scaled_font) cairo_scaled_font_destroy(m->scaled_font);
    m->scaled_font = scaled_font;
    m->cell_w = cell_w;
    m->cell_h = cell_h;
    m->cached_width = width;
    m->cached_height = height;
}

static inline gboolean wave_colors_equal(const GdkRGBA *a, const GdkRGBA *b) {
    const double eps = 1e-6;
    return fabs(a->red - b->red) < eps && fabs(a->green - b->green) < eps &&
           fabs(a->blue - b->blue) < eps && fabs(a->alpha - b->alpha) < eps;
}

static const double WAVE_GUST_SWEEP = 0.55;
static const double WAVE_SNOW_SPEED = 0.6;
static const int WAVE_SNOW_UPWIND = 8;
static const double WAVE_FLAKE_SPEED = 28.0;

struct WaveStorm {
    double period = 6.0;
    double base = 0.3;
    double gain = 1.0;
};

struct WaveImageFrame {
    double u0, us;
    double v0, vs;
};

static inline double wave_smoothstep(double e0, double e1, double x) {
    double k = CLAMP((x - e0) / (e1 - e0), 0.0, 1.0);
    return k * k * (3.0 - 2.0 * k);
}

static inline double wave_hash01(int x, int y) {
    guint32 h = (guint32)x * 374761393u + (guint32)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (h & 0xFFFFFF) / 16777216.0;
}

static inline double wave_wind(double nx, double t, const WaveStorm &storm) {
    double s = fmod(t, storm.period) / storm.period;
    double front = -0.4 + s * (1.8 / WAVE_GUST_SWEEP);
    double gust = nx < front ? exp(-(front - nx) / 0.45) : exp(-(nx - front) / 0.05);
    return storm.base + (1.0 - storm.base) * gust;
}

struct WaveMountainColors {
    GdkRGBA dim, base, snow, bright;
};

static inline WaveMountainColors wave_mountain_colors(const GdkRGBA &fg) {
    WaveMountainColors c = {fg, fg, fg, fg};
    c.dim.alpha = fg.alpha * 0.65;
    c.snow.alpha = MIN(1.0, fg.alpha * 2.2);
    c.bright.alpha = MIN(1.0, fg.alpha * 3.5);
    return c;
}

template <typename Lum>
static inline void wave_cell_mountain(const Lum &lum_at, const WaveStorm &storm, const WaveImageFrame *f, int x, int y, double nx, double ny,
                               double t, const WaveMountainColors *c, double *out_val, GdkRGBA *out_color) {
    double u = f->u0 + nx * f->us;
    double v = f->v0 + ny * f->vs;
    double lum = lum_at(u, v);
    double snow_here = wave_smoothstep(0.5, 0.85, lum);
    double base = pow(CLAMP((lum - 0.06) / 0.85, 0.0, 1.0), 0.75);

    double wind = wave_wind(nx, t, storm);

    double src = 0.0, fall = 1.0;
    for (int k = 0; k < WAVE_SNOW_UPWIND; k++) {
        double sk = (k == 0 ? snow_here : wave_smoothstep(0.5, 0.85, lum_at(u - k * 0.028, v + k * 0.007))) * fall;
        if (sk > src) src = sk;
        fall *= 0.8;
    }

    const double seen = base + 0.05;
    double drift = 0.0;
    if (src * wind > 0.04 && src * wind * 1.6 * storm.gain > seen) {
        double sx = nx - t * WAVE_SNOW_SPEED;
        double n = (wave_fbm(sx * 5.0, ny * 18.0 + 0.6 * sin(nx * 4.0 + t * 0.7)) + 1.0) / 2.0;
        drift = src * wind * wave_smoothstep(0.35, 0.8, n) * 1.6 * storm.gain;
    }

    double right = wave_smoothstep(0.4, 0.6, u) * (1.0 - wave_smoothstep(0.3, 0.5, v));
    if (right > 0.0) {
        double rsrc = 0.0, rfall = 1.0;
        for (int k = 1; k <= WAVE_SNOW_UPWIND; k++) {
            double mk = wave_smoothstep(0.1, 0.3, lum_at(u - k * 0.03, v + k * 0.012)) * rfall;
            if (mk > rsrc) rsrc = mk;
            rfall *= 0.72;
        }
        if (rsrc * wind > 0.04 && right * rsrc * wind * 2.0 * storm.gain > MAX(drift, seen)) {
            double sx = nx - t * WAVE_SNOW_SPEED * 0.7;
            double n = (wave_fbm(sx * 2.2, ny * 22.0 - t * 0.3) + 1.0) / 2.0;
            drift = MAX(drift, right * rsrc * wind * wave_smoothstep(0.55, 0.9, n) * 2.0 * storm.gain);
        }
    }

    double gust = (wind - storm.base) / (1.0 - storm.base);
    if (storm.gain > 1.0 && gust > 0.06 && MIN(1.0, storm.gain - 1.0) * gust * 1.15 > MAX(drift, seen)) {
        double sx = nx - t * WAVE_SNOW_SPEED * 1.9;
        double n = (wave_fbm(sx * 2.6 + 11.0, ny * 15.0 - nx * 1.5) + 1.0) / 2.0;
        double veil = MIN(1.0, storm.gain - 1.0) * gust * wave_smoothstep(0.50, 0.95, n) * 1.15;
        drift = MAX(drift, base > 0.2 ? veil * 0.85 : veil);
    }

    double flake = 0.0;
    if (base < 0.2) {
        int fx = (int)floor(x - t * WAVE_FLAKE_SPEED * (0.6 + 0.6 * wind));
        int fy = (int)floor(y - t * 2.0);
        if (wave_hash01(fx, fy) < (0.015 + 0.06 * (wind - storm.base)) * storm.gain) {
            flake = wind > 0.6 ? 0.35 : 0.15;
        }
    }

    double val = base;
    *out_color = base < 0.35 ? c->dim : c->base;
    if (drift > seen) {
        val = drift;
        *out_color = drift > 0.75 ? c->bright : c->snow;
    }
    if (flake > val) {
        val = flake;
        *out_color = c->snow;
    }
    *out_val = CLAMP(val, 0.0, 1.0);
}

template <typename CellFn>
static inline void wave_draw_cells(GtkDrawingArea *area, cairo_t *cr, int width, int height, const CellFn &cell) {
    WaveMetrics *m = wave_metrics_for(GTK_WIDGET(area));
    if (!m->scaled_font || m->cached_width != width || m->cached_height != height) {
        wave_refresh_metrics(area, m, width, height);
    }
    int cell_w = m->cell_w;
    int cell_h = m->cell_h;

    int cols = width / cell_w;
    int rows = height / cell_h;
    if (cols < 1) cols = 1;
    if (rows < 1) rows = 1;

    if (cols > 640) cols = 640;
    if (rows > 320) rows = 320;

    cairo_font_extents_t fext = {};
    if (m->scaled_font) {
        cairo_set_scaled_font(cr, m->scaled_font);
        cairo_scaled_font_extents(m->scaled_font, &fext);
    } else {

        cairo_select_font_face(cr, "monospace", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr, cell_h * 0.85);
        cairo_font_extents(cr, &fext);
    }
    double baseline = fext.ascent > 0 ? fext.ascent : cell_h * 0.8;

    unsigned long ramp_glyph[WAVE_RAMP_N] = {};
    cairo_scaled_font_t *font = cairo_get_scaled_font(cr);
    for (int i = 0; i < WAVE_RAMP_N; i++) {
        cairo_glyph_t *g = NULL;
        int n = 0;
        if (cairo_scaled_font_text_to_glyphs(font, 0, 0, WAVE_RAMP + i, 1, &g, &n, NULL, NULL, NULL) ==
                CAIRO_STATUS_SUCCESS && n > 0)
            ramp_glyph[i] = g[0].index;
        cairo_glyph_free(g);
    }

    struct Batch {
        GdkRGBA color;
        std::vector<cairo_glyph_t> glyphs;
    };
    std::vector<Batch> batches;
    size_t last = 0;
    for (int y = 0; y < rows; y++) {

        double ny = (y + 0.5) / rows;
        for (int x = 0; x < cols; x++) {
            double nx = (x + 0.5) / cols;
            double val = 0;
            GdkRGBA color = {};
            cell(x, y, nx, ny, &val, &color);
            int idx = CLAMP((int)(val * WAVE_RAMP_N), 0, WAVE_RAMP_N - 1);
            if (idx == 0) continue;
            if (last >= batches.size() || !wave_colors_equal(&batches[last].color, &color)) {
                for (last = 0; last < batches.size(); last++)
                    if (wave_colors_equal(&batches[last].color, &color)) break;
                if (last == batches.size()) batches.push_back(Batch{color, {}});
            }
            batches[last].glyphs.push_back({ramp_glyph[idx], (double)x * cell_w, y * cell_h + baseline});
        }
    }
    for (const Batch &b : batches) {
        gdk_cairo_set_source_rgba(cr, &b.color);
        cairo_show_glyphs(cr, b.glyphs.data(), (int)b.glyphs.size());
    }
}

#endif
