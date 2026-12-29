#include "types.h"

void free_toc_entry(TocEntry *e) {
    if (!e) return;
    for (int i = 0; i < e->n_children; i++) {
        free_toc_entry(e->children[i]);
    }
    g_free(e->children);
    g_free(e->title);
    g_free(e->url);
    g_free(e);
}

void free_toc_entries(TocEntry **entries, int count) {
    if (!entries) return;
    for (int i = 0; i < count; i++) {
        free_toc_entry(entries[i]);
    }
    g_free(entries);
}

void free_link_info_fields(LinkInfo *l) {
    if (!l) return;
    g_free(l->url);
    g_free(l->action_name);
    g_free(l->target_path);
    g_free(l->dest_uri);
}

AnnotImage *annot_image_new(GBytes *encoded, guchar *argb, int width, int height, int stride) {
    AnnotImage *img = g_new0(AnnotImage, 1);
    img->ref_count = 1;
    img->encoded = encoded;
    img->argb = argb;
    img->width = width;
    img->height = height;
    img->stride = stride;
    return img;
}

AnnotImage *annot_image_ref(AnnotImage *img) {
    if (img) g_atomic_int_inc(&img->ref_count);
    return img;
}

void annot_image_unref(AnnotImage *img) {
    if (!img || !g_atomic_int_dec_and_test(&img->ref_count)) return;
    if (img->encoded) g_bytes_unref(img->encoded);
    g_free(img->argb);
    g_free(img);
}
