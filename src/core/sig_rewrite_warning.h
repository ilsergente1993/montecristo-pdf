#ifndef SIG_REWRITE_WARNING_H
#define SIG_REWRITE_WARNING_H

#include <glib.h>
#include <glib/gi18n.h>

static inline int sig_rewrite_count(int counted_at_open, int verified)
{
    int n = counted_at_open > verified ? counted_at_open : verified;
    return n > 0 ? n : 0;
}

static inline char *sig_rewrite_warning_text(int n)
{
    if (n <= 0) return NULL;
    return g_strdup_printf(ngettext("The signature of this document will no longer be valid: "
                                    "this operation rewrites the whole file.",
                                    "The %d signatures of this document will no longer be valid: "
                                    "this operation rewrites the whole file.",
                                    (unsigned long)n),
                           n);
}

#endif
