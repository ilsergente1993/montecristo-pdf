#ifndef PDFVIEWER_MONTE_CRISTO_H
#define PDFVIEWER_MONTE_CRISTO_H

#include <gtk/gtk.h>
#include <math.h>

#include <algorithm>
#include <string>
#include <vector>

#include "../core/platform.h"
#include "anim_budget.h"
#include "wave_ascii.h"

namespace monte_cristo {

constexpr double kPi = 3.14159265358979323846;
constexpr int kGrid = 72;
constexpr double kGrowSeconds = 1.8;
constexpr double kTurnSeconds = 40.0;
constexpr double kPhasePerSecond = 0.6;

constexpr int kDem = 27;
static const short kElevation[kDem][kDem] = {
    {1593, 1625, 1657, 1688, 1755, 1771, 1804, 1826, 1847, 1851, 1855, 1876, 1920, 1941, 1969, 2004, 2012, 2035, 2051, 2071, 2095, 2109, 2115, 2134, 2149, 2145, 2151},
    {1519, 1550, 1587, 1640, 1693, 1712, 1726, 1761, 1768, 1786, 1803, 1834, 1845, 1891, 1944, 1961, 1963, 1968, 2004, 2024, 2056, 2067, 2091, 2109, 2122, 2127, 2124},
    {1466, 1496, 1535, 1593, 1626, 1647, 1666, 1687, 1702, 1720, 1741, 1774, 1803, 1850, 1894, 1903, 1899, 1918, 1948, 1962, 1998, 2009, 2036, 2050, 2067, 2078, 2088},
    {1475, 1496, 1506, 1541, 1568, 1579, 1610, 1638, 1645, 1683, 1717, 1748, 1781, 1820, 1861, 1854, 1844, 1867, 1892, 1914, 1925, 1949, 1962, 1976, 1986, 2004, 2048},
    {1549, 1569, 1547, 1537, 1557, 1579, 1610, 1657, 1701, 1723, 1756, 1781, 1808, 1830, 1844, 1823, 1801, 1814, 1837, 1858, 1869, 1890, 1899, 1911, 1928, 1953, 1986},
    {1551, 1586, 1602, 1608, 1625, 1642, 1674, 1701, 1746, 1749, 1763, 1778, 1797, 1824, 1835, 1818, 1775, 1774, 1790, 1806, 1825, 1834, 1846, 1862, 1876, 1897, 1935},
    {1514, 1550, 1593, 1630, 1672, 1696, 1732, 1739, 1761, 1800, 1796, 1783, 1791, 1807, 1811, 1802, 1787, 1752, 1754, 1764, 1777, 1792, 1800, 1816, 1829, 1848, 1882},
    {1483, 1509, 1553, 1600, 1651, 1691, 1738, 1765, 1787, 1795, 1815, 1826, 1819, 1813, 1798, 1783, 1776, 1743, 1734, 1733, 1735, 1748, 1763, 1785, 1788, 1815, 1830},
    {1454, 1487, 1526, 1565, 1618, 1669, 1718, 1770, 1804, 1845, 1853, 1840, 1856, 1843, 1830, 1815, 1791, 1773, 1733, 1713, 1713, 1718, 1727, 1736, 1750, 1761, 1780},
    {1447, 1474, 1499, 1553, 1593, 1649, 1705, 1750, 1798, 1847, 1870, 1867, 1878, 1871, 1869, 1852, 1809, 1764, 1719, 1704, 1704, 1706, 1709, 1708, 1713, 1715, 1725},
    {1466, 1473, 1495, 1530, 1582, 1638, 1694, 1743, 1776, 1821, 1862, 1890, 1898, 1896, 1900, 1878, 1830, 1774, 1742, 1716, 1700, 1698, 1695, 1696, 1694, 1695, 1692},
    {1491, 1515, 1513, 1547, 1575, 1618, 1666, 1714, 1757, 1815, 1855, 1892, 1905, 1905, 1910, 1908, 1864, 1820, 1780, 1766, 1737, 1700, 1690, 1687, 1688, 1685, 1682},
    {1512, 1558, 1569, 1576, 1600, 1630, 1659, 1701, 1744, 1794, 1848, 1891, 1912, 1916, 1913, 1908, 1886, 1849, 1830, 1795, 1763, 1714, 1692, 1686, 1686, 1680, 1681},
    {1534, 1579, 1594, 1599, 1593, 1611, 1646, 1682, 1728, 1788, 1834, 1882, 1908, 1923, 1925, 1918, 1899, 1873, 1859, 1835, 1782, 1742, 1708, 1704, 1696, 1698, 1701},
    {1540, 1587, 1595, 1585, 1579, 1594, 1627, 1656, 1719, 1768, 1823, 1869, 1897, 1908, 1912, 1908, 1892, 1865, 1843, 1822, 1787, 1760, 1743, 1737, 1741, 1743, 1752},
    {1546, 1579, 1566, 1564, 1577, 1596, 1620, 1655, 1695, 1750, 1801, 1838, 1868, 1882, 1882, 1880, 1855, 1836, 1803, 1779, 1766, 1763, 1767, 1766, 1773, 1785, 1794},
    {1529, 1543, 1545, 1553, 1572, 1590, 1611, 1644, 1675, 1720, 1766, 1799, 1833, 1841, 1835, 1829, 1805, 1778, 1751, 1738, 1729, 1742, 1761, 1775, 1795, 1806, 1821},
    {1510, 1555, 1585, 1578, 1570, 1589, 1606, 1625, 1658, 1698, 1724, 1763, 1787, 1793, 1788, 1782, 1759, 1730, 1707, 1687, 1690, 1722, 1750, 1772, 1799, 1812, 1825},
    {1563, 1596, 1599, 1579, 1577, 1585, 1597, 1620, 1648, 1680, 1708, 1725, 1749, 1750, 1749, 1741, 1726, 1695, 1677, 1662, 1670, 1693, 1722, 1754, 1777, 1789, 1797},
    {1583, 1589, 1588, 1567, 1572, 1582, 1594, 1610, 1625, 1651, 1672, 1700, 1715, 1722, 1718, 1724, 1722, 1719, 1694, 1673, 1656, 1667, 1698, 1725, 1747, 1758, 1756},
    {1571, 1588, 1587, 1566, 1561, 1572, 1582, 1615, 1646, 1675, 1691, 1698, 1694, 1694, 1683, 1699, 1718, 1726, 1707, 1676, 1653, 1657, 1676, 1693, 1705, 1716, 1713},
    {1523, 1552, 1568, 1550, 1544, 1549, 1585, 1618, 1653, 1685, 1699, 1689, 1670, 1662, 1662, 1677, 1691, 1697, 1692, 1681, 1666, 1655, 1656, 1662, 1669, 1679, 1674},
    {1470, 1510, 1511, 1502, 1519, 1529, 1561, 1612, 1643, 1661, 1674, 1671, 1665, 1666, 1656, 1655, 1664, 1670, 1670, 1683, 1690, 1684, 1676, 1671, 1644, 1642, 1644},
    {1444, 1465, 1474, 1511, 1552, 1569, 1546, 1577, 1625, 1649, 1655, 1656, 1649, 1660, 1654, 1648, 1656, 1664, 1683, 1684, 1700, 1714, 1709, 1692, 1668, 1639, 1619},
    {1436, 1446, 1471, 1522, 1562, 1582, 1563, 1573, 1615, 1640, 1637, 1637, 1632, 1637, 1646, 1651, 1661, 1668, 1680, 1695, 1701, 1717, 1743, 1732, 1693, 1653, 1624},
    {1441, 1450, 1480, 1532, 1583, 1611, 1599, 1571, 1592, 1621, 1630, 1634, 1633, 1624, 1632, 1640, 1652, 1670, 1682, 1701, 1714, 1726, 1728, 1745, 1719, 1678, 1633},
    {1440, 1463, 1500, 1546, 1596, 1639, 1636, 1604, 1586, 1595, 1622, 1623, 1621, 1635, 1646, 1657, 1657, 1667, 1682, 1708, 1732, 1748, 1736, 1719, 1718, 1687, 1652},
};

struct Vec { double x, y, z; };

struct Hero {
    std::vector<Vec> verts;
    std::vector<double> body;
    double yaw = 0.95, pitch = 0.36;
    double drag_yaw = 0, drag_pitch = 0;
    double grow = 0;
    double phase = 0;
    gint64 last_us = 0;
    bool dragging = false;
    double zoom = 1.0, base = 0.66;
    WaveStorm storm;
    bool animating = false;
    double interval_ms = 50;
    AnimBudget budget;
};

inline double noise(int a, int b) {
    double s = sin(a * 127.1 + b * 311.7) * 43758.5453;
    return 2.0 * (s - floor(s)) - 1.0;
}

inline double smooth_noise(double x, double y) {
    int i = (int)floor(x), j = (int)floor(y);
    double u = x - i, v = y - j;
    u = u * u * (3 - 2 * u);
    v = v * v * (3 - 2 * v);
    return (noise(i, j) * (1 - u) + noise(i + 1, j) * u) * (1 - v) +
           (noise(i, j + 1) * (1 - u) + noise(i + 1, j + 1) * u) * v;
}

inline double foot(double angle) {
    return 0.92 + 0.04 * sin(2 * angle + 0.6) + 0.04 * sin(3 * angle + 2.0);
}

inline double elevation(double x, double z) {
    double u = CLAMP((x + 1) / 2 * (kDem - 1), 0.0, kDem - 1.001);
    double v = CLAMP((z + 1) / 2 * (kDem - 1), 0.0, kDem - 1.001);
    int i = (int)u, j = (int)v;
    u -= i;
    v -= j;
    return (kElevation[j][i] * (1 - u) + kElevation[j][i + 1] * u) * (1 - v) +
           (kElevation[j + 1][i] * (1 - u) + kElevation[j + 1][i + 1] * u) * v;
}

inline void build(Hero *h) {
    for (int j = 0; j <= kGrid; j++) {
        for (int i = 0; i <= kGrid; i++) {
            double x = -1.0 + i * 2.0 / kGrid, z = -1.0 + j * 2.0 / kGrid;
            double in = 1.0 - hypot(x, z) / foot(atan2(z, x));
            double y = 0;
            if (in > 0) {

                double rise = std::min(1.0, in * 2.0);
                rise = rise * rise * (3 - 2 * rise);
                double e = CLAMP((elevation(x, z) - 1480) / 445, 0.0, 1.1);

                double ridge = 1.0 - 2.0 * fabs(smooth_noise(x * 5.5 + 3, z * 5.5)) +
                               0.5 * (1.0 - 2.0 * fabs(smooth_noise(x * 12, z * 12 + 7)));
                y = rise * (1.00 * pow(e, 2.3) + 0.085 * ridge * (0.25 + 0.75 * e) + 0.05);
            }
            h->verts.push_back({x, std::max(0.0, y), z});
            h->body.push_back(wave_smoothstep(0.0, 0.22, in));
        }
    }
}

struct Camera {
    double cy, sy, cp, sp, cx, cz, scale;
    Camera(const Hero *h, int w, int hgt)
        : cy(cos(h->yaw)), sy(sin(h->yaw)), cp(cos(h->pitch)), sp(sin(h->pitch)), cx(w / 2.0), cz(hgt * h->base),
          scale(std::min(w / 3.6, hgt / 1.95) * h->zoom) {}
    Vec view(Vec p) const {
        double x = p.x * cy + p.z * sy, z = -p.x * sy + p.z * cy;
        return {x, p.y * cp - z * sp, p.y * sp + z * cp};
    }
    Vec project(Vec p) const {
        Vec v = view(p);
        double k = scale * 6.0 / (6.0 - v.z);
        return {cx + v.x * k, cz - v.y * k, v.z};
    }
};

struct Raster {
    int w, h;
    std::vector<float> light, depth;
    double at(double u, double v) const {
        if (u < 0 || v < 0 || u >= 1 || v >= 1) return 0.0;
        return light[(int)(v * h) * w + (int)(u * w)];
    }
};

inline void render(Raster &out, const Hero *h, const Camera &cam, double px_w, double px_h) {
    const double lift = 1.0 - pow(1.0 - h->grow, 3);
    const int W = out.w, H = out.h, n = kGrid + 1;
    out.light.assign(W * H, 0.0f);
    out.depth.assign(W * H, -1e9f);
    std::vector<Vec> pts, eye;
    pts.reserve(h->verts.size());
    eye.reserve(h->verts.size());
    for (Vec v : h->verts) {
        v.y *= lift;
        eye.push_back(cam.view(v));
        Vec p = cam.project(v);
        pts.push_back({p.x * W / px_w, p.y * H / px_h, p.z});
    }
    auto face = [&](int a, int b, int c) {
        double solid = (h->body[a] + h->body[b] + h->body[c]) / 3;
        if (solid <= 0) return;
        const Vec &p = pts[a], &q = pts[b], &r = pts[c];
        double area = (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x);
        if (fabs(area) < 1e-9) return;
        Vec e = {eye[b].x - eye[a].x, eye[b].y - eye[a].y, eye[b].z - eye[a].z};
        Vec f = {eye[c].x - eye[a].x, eye[c].y - eye[a].y, eye[c].z - eye[a].z};
        Vec m = {e.y * f.z - e.z * f.y, e.z * f.x - e.x * f.z, e.x * f.y - e.y * f.x};
        double len = sqrt(m.x * m.x + m.y * m.y + m.z * m.z);
        if (len <= 0) return;

        double lum = 0.23 + 0.86 * pow(std::max(0.0, (-0.84 * m.x + 0.40 * m.y + 0.36 * m.z) / len), 1.6);

        const Vec &g0 = h->verts[a], &g1 = h->verts[b], &g2 = h->verts[c];
        Vec s1 = {g1.x - g0.x, g1.y - g0.y, g1.z - g0.z}, s2 = {g2.x - g0.x, g2.y - g0.y, g2.z - g0.z};
        Vec t = {s1.y * s2.z - s1.z * s2.y, s1.z * s2.x - s1.x * s2.z, s1.x * s2.y - s1.y * s2.x};
        double up = fabs(t.y) / std::max(1e-12, sqrt(t.x * t.x + t.y * t.y + t.z * t.z));
        lum *= (1.0 - 0.45 * CLAMP((0.46 - up) / 0.14, 0.0, 1.0)) * solid;
        int x0 = std::max(0, (int)floor(std::min({p.x, q.x, r.x}))), x1 = std::min(W - 1, (int)std::max({p.x, q.x, r.x}));
        int y0 = std::max(0, (int)floor(std::min({p.y, q.y, r.y}))), y1 = std::min(H - 1, (int)std::max({p.y, q.y, r.y}));
        for (int y = y0; y <= y1; y++) {
            for (int x = x0; x <= x1; x++) {
                double X = x + 0.5, Y = y + 0.5;
                double u = ((q.x - X) * (r.y - Y) - (q.y - Y) * (r.x - X)) / area;
                double v = ((r.x - X) * (p.y - Y) - (r.y - Y) * (p.x - X)) / area;
                double w = 1 - u - v;
                if (u < 0 || v < 0 || w < 0) continue;
                float z = (float)(u * p.z + v * q.z + w * r.z);
                if (z <= out.depth[y * W + x]) continue;
                out.depth[y * W + x] = z;
                out.light[y * W + x] = (float)std::min(1.0, lum);
            }
        }
    };
    for (int j = 0; j < kGrid; j++) {
        for (int i = 0; i < kGrid; i++) {
            int a = j * n + i;
            face(a, a + n, a + 1);
            face(a + 1, a + n, a + n + 1);
        }
    }
}

constexpr double kLabelPx = 10.0;
constexpr int kPlacesMinWidth = 800;

inline const char *seen_from(double yaw) {
    static const char *const names[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    double bearing = atan2(-sin(yaw), -cos(yaw));
    return names[(int)floor(bearing / (kPi / 4) + 0.5 + 8) % 8];
}

class Labels {
public:
    Labels(GtkWidget *area, const Hero *h, const Camera &cam, int w, const GdkRGBA &fg) : fg_(fg) {
        layout_ = gtk_widget_create_pango_layout(area, NULL);
        font_ = pango_font_description_copy(pango_context_get_font_description(gtk_widget_get_pango_context(area)));
        pango_font_description_set_absolute_size(font_, kLabelPx * PANGO_SCALE);

        char seen[32];
        g_snprintf(seen, sizeof(seen), "Seen from %s", seen_from(h->yaw));
        const char *const lines[] = {"MONTECRISTO", "1928 m / 6325 ft", "Gran Sasso, Abruzzo, Italy", "42.4114 N  13.5776 E", seen};
        for (int i = 0; i < (int)G_N_ELEMENTS(lines); i++) add(14, 12 + i * (kLabelPx + 4), lines[i], i == 0, 0);
        if (w < kPlacesMinWidth) return;

        const struct { double x, z, lift; const char *text; } places[] = {
            {0.0, 0.0, 30, "Summit 1928 m"},
            {0.605, 0.132, 90, "Valico di Montecristo 1775 m"},
        };
        for (const auto &pl : places) {
            int i = (int)((pl.x + 1) / 2 * kGrid + 0.5), j = (int)((pl.z + 1) / 2 * kGrid + 0.5);
            const Vec &p = h->verts[j * (kGrid + 1) + i];
            if (cam.view({p.x, 0, p.z}).z < -0.05) continue;
            Vec at = cam.project(p);
            add(at.x + 5, at.y - pl.lift - 3, pl.text, false, pl.lift);
        }
    }
    ~Labels() {
        pango_font_description_free(font_);
        g_object_unref(layout_);
    }
    Labels(const Labels &) = delete;
    Labels &operator=(const Labels &) = delete;

    bool covers(double x, double y) const {
        for (const Item &it : items_)
            if (x > it.x - 6 && x < it.x + it.w + 6 && y > it.y - 3 && y < it.y + it.h + 3) return true;
        return false;
    }

    void draw(cairo_t *cr, double opacity) {
        for (const Item &it : items_) {
            cairo_set_source_rgba(cr, fg_.red, fg_.green, fg_.blue, MIN(0.95, fg_.alpha * 3.0) * opacity);
            if (it.stem > 0) {
                double x = floor(it.x - 5) + 0.5;
                cairo_set_line_width(cr, 1.0);
                cairo_move_to(cr, x, it.y + 3);
                cairo_line_to(cr, x, it.y + 3 + it.stem);
                cairo_stroke(cr);
            }
            set(it.text.c_str(), it.bold);
            cairo_move_to(cr, it.x, it.y);
            pango_cairo_show_layout(cr, layout_);
        }
    }

private:
    struct Item { double x, y, w, h, stem; std::string text; bool bold; };

    void set(const char *text, bool bold) {
        pango_font_description_set_weight(font_, bold ? PANGO_WEIGHT_BOLD : PANGO_WEIGHT_NORMAL);
        pango_layout_set_font_description(layout_, font_);
        pango_layout_set_text(layout_, text, -1);
    }
    void add(double x, double y, const char *text, bool bold, double stem) {
        int w = 0, h = 0;
        set(text, bold);
        pango_layout_get_pixel_size(layout_, &w, &h);
        items_.push_back({x, y, (double)w, (double)h, stem, text, bold});
    }

    GdkRGBA fg_;
    PangoLayout *layout_;
    PangoFontDescription *font_;
    std::vector<Item> items_;
};

inline void on_draw(GtkDrawingArea *area, cairo_t *cr, int w, int hgt, gpointer data) {
    Hero *h = (Hero *)data;
    if (w <= 0 || hgt <= 0) return;
    const gint64 started = g_get_monotonic_time();
    Raster img;
    img.w = std::max(1, w / 2);
    img.h = std::max(1, hgt / 4);
    const Camera cam(h, w, hgt);
    render(img, h, cam, w, hgt);

    GdkRGBA fg;
    gtk_widget_get_color(GTK_WIDGET(area), &fg);
    const WaveMountainColors colors = wave_mountain_colors(fg);
    const WaveImageFrame whole = {0.0, 1.0, 0.0, 1.0};

    WaveStorm storm = h->storm;
    if (!h->animating || h->phase <= 0) storm.base = storm.gain = 0.0;
    auto lum_at = [&img](double u, double v) { return img.at(u, v); };
    Labels labels(GTK_WIDGET(area), h, cam, w, fg);
    wave_draw_cells(area, cr, w, hgt, [&](int x, int y, double nx, double ny, double *val, GdkRGBA *color) {
        if (labels.covers(nx * w, ny * hgt)) return;
        wave_cell_mountain(lum_at, storm, &whole, x, y, nx, ny, h->phase, &colors, val, color);
    });
    labels.draw(cr, h->grow);
    if (h->animating) h->budget.add((g_get_monotonic_time() - started) / 1000.0, h->interval_ms);
}

inline bool power_saver_on() {
#ifdef _WIN32
    return platform_power_saver_on() != 0;
#else
    static GPowerProfileMonitor *monitor = g_power_profile_monitor_dup_default();
    return monitor && g_power_profile_monitor_get_power_saver_enabled(monitor);
#endif
}

inline bool must_stop(const Hero *h) {
    return h->budget.still() || (h->budget.window_start() && power_saver_on());
}

inline gboolean on_tick(GtkWidget *area, GdkFrameClock *clock, gpointer data) {
    Hero *h = (Hero *)data;
    gint64 now = gdk_frame_clock_get_frame_time(clock);
    if (h->last_us && now - h->last_us < h->budget.interval(h->interval_ms) * 1000 - 2000) return G_SOURCE_CONTINUE;
    if (must_stop(h)) {
        h->animating = false;
        h->grow = 1.0;
        gtk_widget_queue_draw(area);
        return G_SOURCE_REMOVE;
    }
    double dt = h->last_us ? std::min(0.2, (now - h->last_us) / 1e6) : 0;
    h->last_us = now;
    h->grow = std::min(1.0, h->grow + dt / kGrowSeconds);
    h->phase += dt * kPhasePerSecond;
    if (!h->dragging) h->yaw += dt * 2 * kPi / kTurnSeconds;
    gtk_widget_queue_draw(area);
    return G_SOURCE_CONTINUE;
}

inline void on_drag_begin(GtkGestureDrag *, double, double, gpointer data) {
    Hero *h = (Hero *)data;
    h->dragging = true;
    h->drag_yaw = h->yaw;
    h->drag_pitch = h->pitch;
}

inline void on_drag_update(GtkGestureDrag *gesture, double dx, double dy, gpointer data) {
    Hero *h = (Hero *)data;
    h->yaw = h->drag_yaw + dx * 0.010;

    h->pitch = CLAMP(h->drag_pitch + dy * 0.008, 0.15, 1.35);
    gtk_widget_queue_draw(gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gesture)));
}

inline void on_drag_end(GtkGestureDrag *, double, double, gpointer data) { ((Hero *)data)->dragging = false; }

inline bool animations_enabled(GtkWidget *w) {
    gboolean on = TRUE;
    g_object_get(gtk_widget_get_settings(w), "gtk-enable-animations", &on, NULL);
    return on;
}

inline GtkWidget *create(int width, int height, double zoom = 1.0, double base = 0.66, bool animated = true) {
    Hero *h = new Hero;
    h->zoom = zoom;
    h->base = base;

    h->storm.period = 2.6;
    h->storm.base = 0.42;
    h->storm.gain = 1.9;
    build(h);
    GtkWidget *area = gtk_drawing_area_new();
    g_object_set_data_full(G_OBJECT(area), "monte-cristo", h, [](gpointer p) { delete (Hero *)p; });
    gtk_widget_add_css_class(area, "mono-data");
    gtk_widget_add_css_class(area, "wave-hero");
    gtk_widget_set_size_request(area, width, height);
    gtk_widget_set_cursor_from_name(area, "grab");
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(area), on_draw, h, NULL);

    GtkGesture *drag = gtk_gesture_drag_new();
    g_signal_connect(drag, "drag-begin", G_CALLBACK(on_drag_begin), h);
    g_signal_connect(drag, "drag-update", G_CALLBACK(on_drag_update), h);
    g_signal_connect(drag, "drag-end", G_CALLBACK(on_drag_end), h);
    gtk_widget_add_controller(area, GTK_EVENT_CONTROLLER(drag));

    h->animating = animated && animations_enabled(area);
    if (h->animating) gtk_widget_add_tick_callback(area, on_tick, h, NULL);
    else h->grow = 1.0;
    return area;
}

}

#endif
