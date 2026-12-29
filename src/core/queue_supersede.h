#ifndef PDFVIEWER_QUEUE_SUPERSEDE_H
#define PDFVIEWER_QUEUE_SUPERSEDE_H

#include <glib.h>

static inline int queue_supersede_locked(GAsyncQueue *q,
                                         int (*is_superseded)(gpointer item, gpointer user_data),
                                         void (*free_item)(gpointer item), gpointer user_data) {
    int dropped = 0;

    GPtrArray *keep = g_ptr_array_new();
    gpointer item;
    while ((item = g_async_queue_try_pop_unlocked(q)) != NULL) {
        if (is_superseded(item, user_data)) {
            dropped++;
            if (free_item) free_item(item);
        } else {
            g_ptr_array_add(keep, item);
        }
    }

    for (guint i = 0; i < keep->len; i++) g_async_queue_push_unlocked(q, g_ptr_array_index(keep, i));
    g_ptr_array_free(keep, TRUE);
    return dropped;
}

static inline int queue_supersede(GAsyncQueue *q,
                                  int (*is_superseded)(gpointer item, gpointer user_data),
                                  void (*free_item)(gpointer item), gpointer user_data) {
    g_async_queue_lock(q);
    int dropped = queue_supersede_locked(q, is_superseded, free_item, user_data);
    g_async_queue_unlock(q);
    return dropped;
}

#endif
