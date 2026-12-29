#ifndef SIG_DISPLAY_H
#define SIG_DISPLAY_H

#include "sig_types.h"

typedef enum {
    SIG_DISPLAY_TRUSTED = 0,
    SIG_DISPLAY_UNTRUSTED,
    SIG_DISPLAY_UNVERIFIABLE,
    SIG_DISPLAY_CHANGED_AFTER,
    SIG_DISPLAY_ALTERED
} SigDisplay;

static inline SigDisplay sig_display_of(const SigInfo *s) {
    if (s->status == SIG_STATUS_ALTERED) return SIG_DISPLAY_ALTERED;
    if (s->status == SIG_STATUS_UNVERIFIABLE) return SIG_DISPLAY_UNVERIFIABLE;
    if (s->changes_forbidden || (s->changed_after && !s->changes_analyzed)) return SIG_DISPLAY_CHANGED_AFTER;
    return s->status == SIG_STATUS_TRUSTED ? SIG_DISPLAY_TRUSTED : SIG_DISPLAY_UNTRUSTED;
}

static inline SigDisplay sig_display_worst(const SigInfo *s, int n) {
    SigDisplay worst = SIG_DISPLAY_TRUSTED;
    for (int i = 0; i < n; i++) {
        SigDisplay d = sig_display_of(&s[i]);
        if (d > worst) worst = d;
    }
    return worst;
}

static inline const char *sig_display_icon(SigDisplay d) {
    switch (d) {
        case SIG_DISPLAY_TRUSTED:       return "sig-trusted";
        case SIG_DISPLAY_UNTRUSTED:     return "sig-untrusted";
        case SIG_DISPLAY_UNVERIFIABLE:  return "sig-unverifiable";
        case SIG_DISPLAY_CHANGED_AFTER: return "sig-changed";
        case SIG_DISPLAY_ALTERED:       return "sig-altered";
    }
    return "sig-unverifiable";
}

static inline void sig_display_rgb(SigDisplay d, double *r, double *g, double *b) {
    switch (d) {
        case SIG_DISPLAY_TRUSTED:       *r = 0.18; *g = 0.62; *b = 0.35; return;
        case SIG_DISPLAY_UNTRUSTED:     *r = 0.90; *g = 0.62; *b = 0.10; return;
        case SIG_DISPLAY_CHANGED_AFTER: *r = 0.93; *g = 0.42; *b = 0.10; return;
        case SIG_DISPLAY_ALTERED:       *r = 0.82; *g = 0.15; *b = 0.15; return;
        case SIG_DISPLAY_UNVERIFIABLE:  break;
    }
    *r = 0.50; *g = 0.50; *b = 0.55;
}

static inline const char *sig_display_css_class(SigDisplay d) {
    switch (d) {
        case SIG_DISPLAY_TRUSTED:       return "sig-trusted";
        case SIG_DISPLAY_UNTRUSTED:     return "sig-untrusted";
        case SIG_DISPLAY_CHANGED_AFTER: return "sig-changed";
        case SIG_DISPLAY_ALTERED:       return "sig-altered";
        case SIG_DISPLAY_UNVERIFIABLE:  break;
    }
    return "sig-unverifiable";
}

#endif
