#ifndef PDFVIEWER_ANIM_BUDGET_H
#define PDFVIEWER_ANIM_BUDGET_H

constexpr double kAnimMaxShare = 0.30;
constexpr double kAnimWindowMs = 2000.0;
constexpr int kAnimWarmup = 3;

struct AnimBudget {
    enum Level { FULL = 0, HALF = 1, STILL = 2 };
    Level level = FULL;
    int warmup = kAnimWarmup;
    int frames = 0;
    double spent_ms = 0;

    double interval(double base_ms) const { return level == HALF ? base_ms * 2 : base_ms; }
    bool still() const { return level == STILL; }

    bool window_start() const { return frames == 0; }

    void add(double draw_ms, double base_ms) {
        if (level == STILL) return;
        if (warmup > 0) {
            warmup--;
            return;
        }
        frames++;
        spent_ms += draw_ms;
        const double span = frames * interval(base_ms);
        if (span < kAnimWindowMs) return;
        if (spent_ms > span * kAnimMaxShare) level = level == FULL ? HALF : STILL;
        frames = 0;
        spent_ms = 0;
    }
};

#endif
