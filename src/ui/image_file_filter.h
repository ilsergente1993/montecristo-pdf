#pragma once

#include <gtk/gtk.h>
#include <gdk-pixbuf/gdk-pixbuf.h>

static inline void image_file_filter_add_pixbuf_formats(GtkFileFilter *filter) {
    GSList *formats = gdk_pixbuf_get_formats();
    for (GSList *f = formats; f; f = f->next) {
        gchar **mimes = gdk_pixbuf_format_get_mime_types((GdkPixbufFormat *)f->data);
        for (gchar **m = mimes; m && *m; m++) gtk_file_filter_add_mime_type(filter, *m);
        g_strfreev(mimes);
    }
    g_slist_free(formats);
}
