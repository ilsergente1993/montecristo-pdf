#ifndef PDFVIEWER_TAB_ORDER_H
#define PDFVIEWER_TAB_ORDER_H

static inline int tab_order_insert_pos(const double *mids, int n, double x) {
    int p = 0;
    while (p < n && mids[p] <= x) p++;
    return p;
}

#endif
