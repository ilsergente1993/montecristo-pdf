#ifndef PDFVIEWER_CLOUD_GEOM_H
#define PDFVIEWER_CLOUD_GEOM_H

#include <math.h>

#define CLOUD_INTENSITY_DEFAULT 1.0f

#define CLOUD_MAX_PUFFS 20000

typedef void (*CloudEmit)(void *user, int is_move, const double *p);

static inline double cloud_radius(double border, double intensity) {
    return intensity * 4.0f + border * 0.5f;
}

struct CloudPt { float x, y; };

struct CloudState {
    CloudPt data[5];
    int len;
    float spacing, radius, phase;
    CloudEmit emit;
    void *user;
};

static const float CLOUD_PI = 3.14159265f;

static inline void cloud_arc_seg(CloudState *c, float r, float xc, float yc, float th0, float th1, int move) {
    float x1 = xc + r * cosf(th0), y1 = yc + r * sinf(th0);
    float x4 = xc + r * cosf(th1), y4 = yc + r * sinf(th1);
    float ax = x1 - xc, ay = y1 - yc, bx = x4 - xc, by = y4 - yc;
    float q1 = ax * ax + ay * ay;
    float q2 = q1 + ax * bx + ay * by;
    float k2 = (4.0f / 3.0f) * (sqrtf(2 * q1 * q2) - q2) / (ax * by - ay * bx);
    float x2 = xc + ax - k2 * ay, y2 = yc + ay + k2 * ax;
    float x3 = xc + bx + k2 * by, y3 = yc + by - k2 * bx;
    if (move) {
        double m[2] = { x1, -y1 };
        c->emit(c->user, 1, m);
    }
    double p[6] = { x2, -y2, x3, -y3, x4, -y4 };
    c->emit(c->user, 0, p);
}

static inline void cloud_arc(CloudState *c, float r, float xc, float yc, float th0, float th1, int move) {
    float d = th0 - th1;
    if (d > CLOUD_PI / 4) {
        cloud_arc(c, r, xc, yc, th0, th0 - d / 2, move);
        cloud_arc(c, r, xc, yc, th0 - d / 2, th1, 0);
    } else {
        cloud_arc_seg(c, r, xc, yc, th0, th1, move);
    }
}

static inline float cloud_intersect(CloudPt p0, CloudPt p1, float r, int sel) {
    float dx = p1.x - p0.x, dy = p1.y - p0.y;
    float d = sqrtf(dx * dx + dy * dy);
    if (d >= r + r || d <= 0) return 0;
    float a = d / 2, h = sqrtf(r * r - a * a);
    float x3 = (p0.x + p1.x) / 2 - h * (p1.y - p0.y) / d;
    float y3 = (p0.y + p1.y) / 2 + h * (p1.x - p0.x) / d;
    CloudPt o = sel == 0 ? p1 : p0;
    return atan2f(y3 - o.y, x3 - o.x);
}

static inline void cloud_puff(CloudState *c, CloudPt a, CloudPt b, CloudPt cc) {
    float th0 = cloud_intersect(a, b, c->radius, 0);
    float th1 = cloud_intersect(b, cc, c->radius, 1);
    while (th1 > th0) th1 -= CLOUD_PI * 2;

    cloud_arc(c, c->radius, b.x, b.y, th0, th1, 1);
    cloud_arc_seg(c, c->radius, b.x, b.y, th1, th1 - CLOUD_PI / 8, 0);
}

static inline void cloud_add(CloudState *c, float x, float y) {
    if (c->len < 5) {
        c->data[c->len].x = x;
        c->data[c->len].y = y;
        c->len++;
    } else {
        c->data[2] = c->data[3];
        c->data[3] = c->data[4];
        c->data[4].x = x;
        c->data[4].y = y;
    }
    if (c->len >= 3) cloud_puff(c, c->data[c->len - 3], c->data[c->len - 2], c->data[c->len - 1]);
}

static inline void cloud_add_line(CloudState *c, float x0, float y0, float x1, float y1) {
    float dx = x1 - x0, dy = y1 - y0;
    float total = hypotf(dx, dy);
    float used = 0;
    if (c->phase == 0) cloud_add(c, x0, y0);
    while (total - used > c->spacing - c->phase) {
        used += c->spacing - c->phase;
        float t = used / total;
        cloud_add(c, x0 + dx * t, y0 + dy * t);
        c->phase = 0;
    }
    c->phase += total - used;
}

static inline void cloud_end(CloudState *c) {
    CloudPt *d = c->data;
    switch (c->len) {
    case 2: cloud_puff(c, d[0], d[1], d[0]); cloud_puff(c, d[1], d[0], d[1]); break;
    case 3: cloud_puff(c, d[1], d[2], d[0]); cloud_puff(c, d[2], d[0], d[1]); break;
    case 4: cloud_puff(c, d[2], d[3], d[0]); cloud_puff(c, d[3], d[0], d[1]); break;
    case 5: cloud_puff(c, d[3], d[4], d[0]); cloud_puff(c, d[4], d[0], d[1]); break;
    default: break;
    }
}

static inline int cloud_winding(const double *xy, int n) {
    float mid_y = 0, min_x = 0, area = 0;
    for (int i = 0; i <= n; i++) {
        float x = (float)xy[2 * (i % n)];
        if (x < min_x || i == 0) min_x = x;
        mid_y += (float)-xy[2 * (i % n) + 1];
    }
    mid_y /= n + 1;
    float qx = (float)xy[0], qy = (float)-xy[1];
    for (int i = 1; i <= n; i++) {
        float rx = (float)xy[2 * (i % n)], ry = (float)-xy[2 * (i % n) + 1];
        if ((ry > mid_y && mid_y > qy) || (ry < mid_y && mid_y < qy)) {
            int w = ry > mid_y ? 1 : -1;
            float x = rx + (qx - rx) * (ry - mid_y) / (ry - qy);
            area += (x - min_x) * w;
        }
        qx = rx;
        qy = ry;
    }
    return area < 0;
}

static inline int cloud_polygon_path(const double *xy, int n, double border, double intensity,
                                     CloudEmit emit, void *user) {
    if (n < 3 || !(intensity > 0)) return 0;
    CloudState c = {};

    c.spacing = (float)intensity * 6.666667f + (float)border * 0.8333333f;
    c.radius = (float)intensity * 4.0f + (float)border * 0.5f;
    c.emit = emit;
    c.user = user;
    double perimeter = 0;
    for (int i = 0; i < n; i++)
        perimeter += hypot(xy[2 * ((i + 1) % n)] - xy[2 * i], xy[2 * ((i + 1) % n) + 1] - xy[2 * i + 1]);
    if (!(perimeter / c.spacing <= CLOUD_MAX_PUFFS)) return 0;

    int i0 = 0, i1 = n + 1, is = 1;
    if (!cloud_winding(xy, n)) { i0 = n; i1 = -1; is = -1; }
    float fx = 0, fy = 0, lx = 0, ly = 0;
    for (int i = i0; i != i1; i += is) {
        float x = (float)xy[2 * (i % n)], y = (float)-xy[2 * (i % n) + 1];
        if (i == i0) { fx = x; fy = y; }
        else cloud_add_line(&c, lx, ly, x, y);
        lx = x;
        ly = y;
    }
    cloud_add_line(&c, lx, ly, fx, fy);
    cloud_end(&c);
    return 1;
}

#endif
