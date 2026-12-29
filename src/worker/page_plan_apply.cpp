#include "page_plan_apply.h"
#include "page_load.h"

#include <glib.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <vector>

struct PendingLink {
    pdf_obj *link;
    pdf_obj *page;
    int target_num;
    pdf_obj *rest;
};

struct GraftSlot {
    int doc_id;
    pdf_document *src;
    pdf_graft_map *map;

    GHashTable *fields;

    GHashTable *page_map;
    GPtrArray *links;
    int acro_done;
};

struct GraftMaps {
    GraftSlot *s;
    int n, cap;
};

static void drop_obj_value(gpointer key, gpointer val, gpointer user) {
    (void)key;
    pdf_drop_obj((fz_context *)user, (pdf_obj *)val);
}

static void graft_maps_drop(fz_context *ctx, GraftMaps *m) {
    for (int i = 0; i < m->n; i++) {
        GraftSlot *s = &m->s[i];
        if (s->map) pdf_drop_graft_map(ctx, s->map);
        if (s->fields) {
            g_hash_table_foreach(s->fields, drop_obj_value, ctx);
            g_hash_table_destroy(s->fields);
        }
        if (s->page_map) {
            g_hash_table_foreach(s->page_map, drop_obj_value, ctx);
            g_hash_table_destroy(s->page_map);
        }
        if (s->links) {
            for (guint k = 0; k < s->links->len; k++) {
                PendingLink *pl = (PendingLink *)g_ptr_array_index(s->links, k);
                pdf_drop_obj(ctx, pl->link);
                pdf_drop_obj(ctx, pl->page);
                pdf_drop_obj(ctx, pl->rest);
                g_free(pl);
            }
            g_ptr_array_free(s->links, TRUE);
        }
    }
    g_free(m->s);
    m->s = NULL;
    m->n = m->cap = 0;
}

static GraftSlot *graft_maps_get(fz_context *ctx, GraftMaps *m, pdf_document *dst, int doc_id,
                                 PagePlanLookupFn lookup, void *user) {
    for (int i = 0; i < m->n; i++)
        if (m->s[i].doc_id == doc_id) return &m->s[i];
    fz_document *fdoc = lookup ? lookup(doc_id, user) : NULL;
    if (!fdoc) fz_throw(ctx, FZ_ERROR_ARGUMENT, "source document %d is not open", doc_id);
    pdf_document *src = pdf_document_from_fz_document(ctx, fdoc);
    if (!src) fz_throw(ctx, FZ_ERROR_ARGUMENT, "source document %d is not a PDF", doc_id);
    if (m->n == m->cap) {
        m->cap = m->cap ? m->cap * 2 : 4;
        m->s = (GraftSlot *)g_realloc(m->s, (size_t)m->cap * sizeof(GraftSlot));
    }
    GraftSlot *s = &m->s[m->n];
    s->doc_id = doc_id;
    s->src = src;
    s->map = NULL;
    s->fields = g_hash_table_new(g_direct_hash, g_direct_equal);
    s->page_map = g_hash_table_new(g_direct_hash, g_direct_equal);
    s->links = g_ptr_array_new();
    s->acro_done = 0;
    m->n++;
    s->map = pdf_new_graft_map(ctx, dst);
    return s;
}

static int link_is_internal(fz_context *ctx, pdf_obj *annot) {
    if (pdf_dict_get(ctx, annot, PDF_NAME(Dest))) return 1;
    pdf_obj *a = pdf_dict_get(ctx, annot, PDF_NAME(A));
    if (!a) return 0;
    pdf_obj *s = pdf_dict_get(ctx, a, PDF_NAME(S));
    return pdf_name_eq(ctx, s, PDF_NAME(GoTo)) || pdf_dict_get(ctx, a, PDF_NAME(Next)) != NULL;
}

static int action_is_internal(fz_context *ctx, pdf_obj *act) {
    if (!pdf_is_dict(ctx, act)) return 0;
    return pdf_name_eq(ctx, pdf_dict_get(ctx, act, PDF_NAME(S)), PDF_NAME(GoTo))
           || pdf_dict_get(ctx, act, PDF_NAME(Next)) != NULL;
}

static pdf_obj *link_dest_array(fz_context *ctx, pdf_document *src, pdf_obj *annot) {
    pdf_obj *dest = pdf_dict_get(ctx, annot, PDF_NAME(Dest));
    if (!dest) {
        pdf_obj *a = pdf_dict_get(ctx, annot, PDF_NAME(A));
        if (!pdf_is_dict(ctx, a) || !pdf_name_eq(ctx, pdf_dict_get(ctx, a, PDF_NAME(S)), PDF_NAME(GoTo))
            || pdf_dict_get(ctx, a, PDF_NAME(Next)))
            return NULL;
        dest = pdf_dict_get(ctx, a, PDF_NAME(D));
    }
    if (pdf_is_name(ctx, dest) || pdf_is_string(ctx, dest)) {
        pdf_obj *found = NULL;
        fz_var(found);
        fz_try(ctx) found = pdf_lookup_dest(ctx, src, dest);
        fz_catch(ctx) found = NULL;
        dest = found;
    }
    if (pdf_is_dict(ctx, dest)) dest = pdf_dict_get(ctx, dest, PDF_NAME(D));
    if (!pdf_is_array(ctx, dest) || pdf_array_len(ctx, dest) < 1) return NULL;
    pdf_obj *page = pdf_array_get(ctx, dest, 0);
    return pdf_is_indirect(ctx, page) && pdf_to_num(ctx, page) > 0 ? dest : NULL;
}

static int index_of_num(GHashTable *idx, int num) {
    gpointer v;
    if (num <= 0 || !g_hash_table_lookup_extended(idx, GINT_TO_POINTER(num), NULL, &v)) return -1;
    return GPOINTER_TO_INT(v);
}

static int is_field_key(fz_context *ctx, pdf_obj *key) {
    static const char *const names[] = { "FT", "T", "TU", "TM", "Ff", "V", "DV", "DA", "Q", "MaxLen",
                                         "Opt", "TI", "I", "DS", "RV", "Lock", "SV", NULL };
    const char *k = pdf_to_name(ctx, key);
    for (int i = 0; names[i]; i++)
        if (!strcmp(k, names[i])) return 1;
    return 0;
}

static int is_field_aa_key(fz_context *ctx, pdf_obj *key) {
    const char *k = pdf_to_name(ctx, key);
    return !strcmp(k, "K") || !strcmp(k, "F") || !strcmp(k, "V") || !strcmp(k, "C");
}

static pdf_obj *dst_acroform_fields(fz_context *ctx, pdf_document *dst) {
    pdf_obj *root = pdf_dict_get(ctx, pdf_trailer(ctx, dst), PDF_NAME(Root));
    pdf_obj *acro = pdf_dict_get(ctx, root, PDF_NAME(AcroForm));
    if (!pdf_is_dict(ctx, acro)) acro = pdf_dict_put_dict(ctx, root, PDF_NAME(AcroForm), 4);
    pdf_obj *volatile fields = pdf_dict_get(ctx, acro, PDF_NAME(Fields));
    if (!pdf_is_array(ctx, fields)) fields = pdf_dict_put_array(ctx, acro, PDF_NAME(Fields), 8);
    return fields;
}

static void add_top_level_field(fz_context *ctx, pdf_document *dst, pdf_obj *field) {
    pdf_obj *fields = dst_acroform_fields(ctx, dst);
    const char *name = pdf_dict_get_text_string(ctx, field, PDF_NAME(T));
    if (name && *name) {
        char *base = g_strdup(name);
        char *cand = g_strdup(base);
        fz_var(cand);
        int volatile suffix = 0;
        fz_try(ctx) {
            for (;;) {
                int clash = 0;
                for (int i = 0, len = pdf_array_len(ctx, fields); i < len && !clash; i++) {
                    pdf_obj *f = pdf_array_get(ctx, fields, i);
                    if (pdf_is_dict(ctx, f) && !strcmp(pdf_dict_get_text_string(ctx, f, PDF_NAME(T)), cand)) clash = 1;
                }
                if (!clash) break;
                g_free(cand);
                cand = g_strdup_printf("%s_%d", base, ++suffix);
            }
            if (suffix > 0) pdf_dict_put_text_string(ctx, field, PDF_NAME(T), cand);
        }
        fz_always(ctx) {
            g_free(base);
            g_free(cand);
        }
        fz_catch(ctx) fz_rethrow(ctx);
    }
    pdf_array_push(ctx, fields, field);
}

static void merge_acroform_defaults(fz_context *ctx, GraftSlot *slot, pdf_document *dst) {
    if (slot->acro_done) return;
    slot->acro_done = 1;
    pdf_obj *sacro = pdf_dict_getp(ctx, pdf_trailer(ctx, slot->src), "Root/AcroForm");
    if (!pdf_is_dict(ctx, sacro)) return;
    pdf_obj *droot = pdf_dict_get(ctx, pdf_trailer(ctx, dst), PDF_NAME(Root));
    pdf_obj *dacro = pdf_dict_get(ctx, droot, PDF_NAME(AcroForm));
    if (!pdf_is_dict(ctx, dacro)) dacro = pdf_dict_put_dict(ctx, droot, PDF_NAME(AcroForm), 4);
    if (!pdf_dict_get(ctx, dacro, PDF_NAME(DA)) && pdf_dict_get(ctx, sacro, PDF_NAME(DA)))
        pdf_dict_put_drop(ctx, dacro, PDF_NAME(DA), pdf_graft_mapped_object(ctx, slot->map, pdf_dict_get(ctx, sacro, PDF_NAME(DA))));
    if (pdf_to_bool(ctx, pdf_dict_get(ctx, sacro, PDF_NAME(NeedAppearances))))
        pdf_dict_put_bool(ctx, dacro, PDF_NAME(NeedAppearances), 1);
    pdf_obj *sdr = pdf_dict_get(ctx, sacro, PDF_NAME(DR));
    if (!pdf_is_dict(ctx, sdr)) return;
    pdf_obj *ddr = pdf_dict_get(ctx, dacro, PDF_NAME(DR));
    if (!pdf_is_dict(ctx, ddr)) ddr = pdf_dict_put_dict(ctx, dacro, PDF_NAME(DR), 4);
    for (int k = 0, nk = pdf_dict_len(ctx, sdr); k < nk; k++) {
        pdf_obj *cat = pdf_dict_get_key(ctx, sdr, k);
        pdf_obj *sub = pdf_dict_get_val(ctx, sdr, k);
        if (!pdf_is_dict(ctx, sub)) continue;
        pdf_obj *dsub = pdf_dict_get(ctx, ddr, cat);
        if (!pdf_is_dict(ctx, dsub)) dsub = pdf_dict_put_dict(ctx, ddr, cat, pdf_dict_len(ctx, sub));
        for (int j = 0, nj = pdf_dict_len(ctx, sub); j < nj; j++) {
            pdf_obj *name = pdf_dict_get_key(ctx, sub, j);
            if (!pdf_dict_get(ctx, dsub, name))
                pdf_dict_put_drop(ctx, dsub, name, pdf_graft_mapped_object(ctx, slot->map, pdf_dict_get_val(ctx, sub, j)));
        }
    }
}

static void put_grafted(fz_context *ctx, GraftSlot *slot, pdf_document *dst, pdf_obj *d, pdf_obj *key, pdf_obj *val) {
    if (pdf_name_eq(ctx, key, PDF_NAME(A)) && action_is_internal(ctx, val)) return;
    if (pdf_name_eq(ctx, key, PDF_NAME(AA)) && pdf_is_dict(ctx, val)) {
        pdf_obj *aa = pdf_new_dict(ctx, dst, pdf_dict_len(ctx, val));
        fz_try(ctx) {
            for (int k = 0, nk = pdf_dict_len(ctx, val); k < nk; k++) {
                pdf_obj *act = pdf_dict_get_val(ctx, val, k);
                if (action_is_internal(ctx, act)) continue;
                pdf_dict_put_drop(ctx, aa, pdf_dict_get_key(ctx, val, k), pdf_graft_mapped_object(ctx, slot->map, act));
            }
            pdf_dict_put(ctx, d, key, aa);
        }
        fz_always(ctx) pdf_drop_obj(ctx, aa);
        fz_catch(ctx) fz_rethrow(ctx);
        return;
    }
    pdf_dict_put_drop(ctx, d, key, pdf_graft_mapped_object(ctx, slot->map, val));
}

#define FIELD_PARENT_MAX_DEPTH 64

static pdf_obj *ensure_dst_field(fz_context *ctx, GraftSlot *slot, pdf_document *dst, pdf_obj *srcf, int merged,
                                 int depth) {
    int num = pdf_to_num(ctx, srcf);
    gpointer have;
    if (num > 0 && g_hash_table_lookup_extended(slot->fields, GINT_TO_POINTER(num), NULL, &have))
        return (pdf_obj *)have;

    pdf_obj *d = pdf_add_new_dict(ctx, dst, pdf_dict_len(ctx, srcf));
    pdf_obj *held = NULL;
    fz_var(held);
    fz_try(ctx) {
        for (int volatile k = 0, nk = pdf_dict_len(ctx, srcf); k < nk; k++) {
            pdf_obj *key = pdf_dict_get_key(ctx, srcf, k);
            pdf_obj *val = pdf_dict_get_val(ctx, srcf, k);
            if (pdf_name_eq(ctx, key, PDF_NAME(Kids)) || pdf_name_eq(ctx, key, PDF_NAME(Parent))) continue;
            if (merged) {
                if (pdf_name_eq(ctx, key, PDF_NAME(AA)) && pdf_is_dict(ctx, val)) {
                    pdf_obj *aa = NULL;
                    fz_var(aa);
                    fz_try(ctx) {
                        for (int j = 0, nj = pdf_dict_len(ctx, val); j < nj; j++) {
                            pdf_obj *ak = pdf_dict_get_key(ctx, val, j);
                            pdf_obj *act = pdf_dict_get_val(ctx, val, j);
                            if (!is_field_aa_key(ctx, ak) || action_is_internal(ctx, act)) continue;
                            if (!aa) aa = pdf_new_dict(ctx, dst, 4);
                            pdf_dict_put_drop(ctx, aa, ak, pdf_graft_mapped_object(ctx, slot->map, act));
                        }
                        if (aa) pdf_dict_put(ctx, d, key, aa);
                    }
                    fz_always(ctx) pdf_drop_obj(ctx, aa);
                    fz_catch(ctx) fz_rethrow(ctx);
                    continue;
                }
                if (!is_field_key(ctx, key)) continue;
            }
            put_grafted(ctx, slot, dst, pdf_resolve_indirect(ctx, d), key, val);
        }
        pdf_obj *dd = pdf_resolve_indirect(ctx, d);
        pdf_obj *parent = merged ? NULL : pdf_dict_get(ctx, srcf, PDF_NAME(Parent));
        if (pdf_is_dict(ctx, parent) && depth < FIELD_PARENT_MAX_DEPTH) {
            pdf_obj *pd = ensure_dst_field(ctx, slot, dst, parent, 0, depth + 1);
            pdf_dict_put(ctx, dd, PDF_NAME(Parent), pd);
            pdf_obj *kids = pdf_dict_get(ctx, pd, PDF_NAME(Kids));
            if (!pdf_is_array(ctx, kids)) kids = pdf_dict_put_array(ctx, pd, PDF_NAME(Kids), 2);
            pdf_array_push(ctx, kids, d);
        } else {
            add_top_level_field(ctx, dst, d);
        }

        int key = num > 0 ? num : 0x40000000 + (int)g_hash_table_size(slot->fields);
        g_hash_table_insert(slot->fields, GINT_TO_POINTER(key), pdf_keep_obj(ctx, d));
        held = d;
    }
    fz_always(ctx) {
        pdf_drop_obj(ctx, d);
    }
    fz_catch(ctx) fz_rethrow(ctx);
    return held;
}

static int split_merged_widget(fz_context *ctx, pdf_document *doc, pdf_obj *widget) {
    pdf_obj *fields = pdf_dict_getp(ctx, pdf_trailer(ctx, doc), "Root/AcroForm/Fields");
    if (!pdf_is_array(ctx, fields)) return 0;
    int num = pdf_to_num(ctx, widget);
    int pos = -1;
    for (int i = 0, len = pdf_array_len(ctx, fields); i < len; i++)
        if (num > 0 && pdf_to_num(ctx, pdf_array_get(ctx, fields, i)) == num) { pos = i; break; }
    if (pos < 0) return 0;

    pdf_obj *parent = pdf_add_new_dict(ctx, doc, 8);
    fz_try(ctx) {
        pdf_obj *w = pdf_resolve_indirect(ctx, widget);
        pdf_obj *p = pdf_resolve_indirect(ctx, parent);

        for (int k = 0, nk = pdf_dict_len(ctx, w); k < nk; k++) {
            pdf_obj *key = pdf_dict_get_key(ctx, w, k);
            pdf_obj *val = pdf_dict_get_val(ctx, w, k);
            if (is_field_key(ctx, key)) {
                pdf_dict_put(ctx, p, key, val);
            } else if (pdf_name_eq(ctx, key, PDF_NAME(AA)) && pdf_is_dict(ctx, val)) {
                pdf_obj *faa = NULL;
                for (int j = 0, nj = pdf_dict_len(ctx, val); j < nj; j++) {
                    pdf_obj *ak = pdf_dict_get_key(ctx, val, j);
                    if (!is_field_aa_key(ctx, ak)) continue;
                    if (!faa) faa = pdf_dict_put_dict(ctx, p, key, 4);
                    pdf_dict_put(ctx, faa, ak, pdf_dict_get_val(ctx, val, j));
                }
            }
        }
        for (int k = pdf_dict_len(ctx, w) - 1; k >= 0; k--) {
            pdf_obj *key = pdf_dict_get_key(ctx, w, k);
            if (is_field_key(ctx, key)) pdf_dict_del(ctx, w, key);
        }
        pdf_obj *waa = pdf_dict_get(ctx, w, PDF_NAME(AA));
        if (pdf_is_dict(ctx, waa)) {
            for (int j = pdf_dict_len(ctx, waa) - 1; j >= 0; j--) {
                pdf_obj *ak = pdf_dict_get_key(ctx, waa, j);
                if (is_field_aa_key(ctx, ak)) pdf_dict_del(ctx, waa, ak);
            }
            if (pdf_dict_len(ctx, waa) == 0) pdf_dict_del(ctx, w, PDF_NAME(AA));
        }
        pdf_dict_put(ctx, w, PDF_NAME(Parent), parent);
        pdf_obj *kids = pdf_dict_put_array(ctx, p, PDF_NAME(Kids), 2);
        pdf_array_push(ctx, kids, widget);
        pdf_array_put(ctx, fields, pos, parent);
    }
    fz_always(ctx) pdf_drop_obj(ctx, parent);
    fz_catch(ctx) fz_rethrow(ctx);
    return 1;
}

static void copy_page_annots(fz_context *ctx, GraftSlot *slot, pdf_document *dst,
                             pdf_obj *src_page, pdf_obj *dst_page) {
    pdf_obj *annots = pdf_dict_get(ctx, src_page, PDF_NAME(Annots));
    int n = pdf_array_len(ctx, annots);
    if (n <= 0) return;

    int *src_nums = (int *)g_new0(int, n);
    pdf_obj **refs = g_new0(pdf_obj *, n);
    pdf_obj **link_dest = g_new0(pdf_obj *, n);
    pdf_obj *new_annots = NULL;
    GHashTable *num_idx = g_hash_table_new(g_direct_hash, g_direct_equal);
    fz_var(new_annots);

    fz_try(ctx) {
        for (int i = n - 1; i >= 0; i--) {
            src_nums[i] = pdf_to_num(ctx, pdf_array_get(ctx, annots, i));
            if (src_nums[i] > 0) g_hash_table_insert(num_idx, GINT_TO_POINTER(src_nums[i]), GINT_TO_POINTER(i));
        }

        for (int i = 0; i < n; i++) {
            pdf_obj *a = pdf_array_get(ctx, annots, i);
            if (!pdf_is_dict(ctx, a)) continue;
            pdf_obj *sub = pdf_dict_get(ctx, a, PDF_NAME(Subtype));
            if (pdf_name_eq(ctx, sub, PDF_NAME(Popup))) continue;
            if (pdf_name_eq(ctx, sub, PDF_NAME(Widget))) {
                if (!slot && !pdf_is_dict(ctx, pdf_dict_get(ctx, a, PDF_NAME(Parent))) && !split_merged_widget(ctx, dst, a))
                    continue;
            } else if (slot && pdf_name_eq(ctx, sub, PDF_NAME(Link)) && link_is_internal(ctx, a)) {
                link_dest[i] = link_dest_array(ctx, slot->src, a);
                if (!link_dest[i]) continue;
            }
            refs[i] = pdf_add_new_dict(ctx, dst, pdf_dict_len(ctx, a));
        }
        for (int i = 0; i < n; i++) {
            pdf_obj *a = pdf_array_get(ctx, annots, i);
            if (refs[i] || !pdf_is_dict(ctx, a)) continue;
            if (!pdf_name_eq(ctx, pdf_dict_get(ctx, a, PDF_NAME(Subtype)), PDF_NAME(Popup))) continue;
            int parent = index_of_num(num_idx, pdf_to_num(ctx, pdf_dict_get(ctx, a, PDF_NAME(Parent))));
            if (parent >= 0 && refs[parent]) refs[i] = pdf_add_new_dict(ctx, dst, pdf_dict_len(ctx, a));
        }

        new_annots = pdf_new_array(ctx, dst, n);
        for (volatile int i = 0; i < n; i++) {
            if (!refs[i]) continue;
            pdf_obj *a = pdf_array_get(ctx, annots, i);
            pdf_obj *d = pdf_resolve_indirect(ctx, refs[i]);
            int is_widget = pdf_name_eq(ctx, pdf_dict_get(ctx, a, PDF_NAME(Subtype)), PDF_NAME(Widget));
            volatile int merged = is_widget && slot && !pdf_is_dict(ctx, pdf_dict_get(ctx, a, PDF_NAME(Parent)));
            int len = pdf_dict_len(ctx, a);
            for (volatile int k = 0; k < len; k++) {
                pdf_obj *key = pdf_dict_get_key(ctx, a, k);
                pdf_obj *val = pdf_dict_get_val(ctx, a, k);
                if (pdf_name_eq(ctx, key, PDF_NAME(P))) {
                    pdf_dict_put(ctx, d, key, dst_page);
                } else if (pdf_name_eq(ctx, key, PDF_NAME(StructParent))) {
                    continue;
                } else if (link_dest[i] && (pdf_name_eq(ctx, key, PDF_NAME(Dest)) || pdf_name_eq(ctx, key, PDF_NAME(A)))) {
                    continue;
                } else if (pdf_name_eq(ctx, key, PDF_NAME(Popup)) || pdf_name_eq(ctx, key, PDF_NAME(IRT))
                           || (pdf_name_eq(ctx, key, PDF_NAME(Parent)) && !is_widget)) {
                    int j = index_of_num(num_idx, pdf_to_num(ctx, val));
                    if (j >= 0 && refs[j]) pdf_dict_put(ctx, d, key, refs[j]);
                } else if (is_widget && slot && pdf_name_eq(ctx, key, PDF_NAME(Parent))) {
                    continue;
                } else if (merged && is_field_key(ctx, key)) {
                    continue;
                } else if (merged && pdf_name_eq(ctx, key, PDF_NAME(AA)) && pdf_is_dict(ctx, val)) {

                    pdf_obj *waa = NULL;
                    fz_var(waa);
                    fz_try(ctx) {
                        for (int j = 0, nj = pdf_dict_len(ctx, val); j < nj; j++) {
                            pdf_obj *ak = pdf_dict_get_key(ctx, val, j);
                            pdf_obj *act = pdf_dict_get_val(ctx, val, j);
                            if (is_field_aa_key(ctx, ak) || action_is_internal(ctx, act)) continue;
                            if (!waa) waa = pdf_new_dict(ctx, dst, 4);
                            pdf_dict_put_drop(ctx, waa, ak, pdf_graft_mapped_object(ctx, slot->map, act));
                        }
                        if (waa) pdf_dict_put(ctx, d, key, waa);
                    }
                    fz_always(ctx) pdf_drop_obj(ctx, waa);
                    fz_catch(ctx) fz_rethrow(ctx);
                } else if (slot) {
                    put_grafted(ctx, slot, dst, d, key, val);
                } else {
                    pdf_dict_put(ctx, d, key, val);
                }
            }
            if (is_widget && slot) {
                merge_acroform_defaults(ctx, slot, dst);
                pdf_obj *field = merged ? ensure_dst_field(ctx, slot, dst, a, 1, 0)
                                        : ensure_dst_field(ctx, slot, dst, pdf_dict_get(ctx, a, PDF_NAME(Parent)), 0, 0);
                pdf_dict_put(ctx, d, PDF_NAME(Parent), field);
                pdf_obj *kids = pdf_dict_get(ctx, field, PDF_NAME(Kids));
                if (!pdf_is_array(ctx, kids)) kids = pdf_dict_put_array(ctx, field, PDF_NAME(Kids), 2);
                pdf_array_push(ctx, kids, refs[i]);
            } else if (is_widget) {
                pdf_obj *parent = pdf_dict_get(ctx, a, PDF_NAME(Parent));
                pdf_obj *kids = pdf_dict_get(ctx, parent, PDF_NAME(Kids));
                if (!pdf_is_array(ctx, kids)) kids = pdf_dict_put_array(ctx, parent, PDF_NAME(Kids), 2);
                pdf_array_push(ctx, kids, refs[i]);
            }
            if (link_dest[i]) {
                PendingLink *pl = g_new0(PendingLink, 1);
                pl->link = pdf_keep_obj(ctx, refs[i]);
                pl->page = pdf_keep_obj(ctx, dst_page);
                pl->target_num = pdf_to_num(ctx, pdf_array_get(ctx, link_dest[i], 0));
                pl->rest = pdf_copy_array(ctx, link_dest[i]);
                pdf_array_delete(ctx, pl->rest, 0);
                g_ptr_array_add(slot->links, pl);
            }
            pdf_array_push(ctx, new_annots, refs[i]);
        }
        if (pdf_array_len(ctx, new_annots) > 0) pdf_dict_put(ctx, dst_page, PDF_NAME(Annots), new_annots);
    }
    fz_always(ctx) {
        for (int i = 0; i < n; i++) pdf_drop_obj(ctx, refs[i]);
        g_free(refs);
        g_free(link_dest);
        g_free(src_nums);
        g_hash_table_destroy(num_idx);
        pdf_drop_obj(ctx, new_annots);
    }
    fz_catch(ctx) {
        fz_rethrow(ctx);
    }
}

static void resolve_pending_links(fz_context *ctx, GraftMaps *maps, pdf_document *dst) {
    for (int s = 0; s < maps->n; s++) {
        GraftSlot *slot = &maps->s[s];
        for (guint k = 0; k < slot->links->len; k++) {
            PendingLink *pl = (PendingLink *)g_ptr_array_index(slot->links, k);
            pdf_obj *target = (pdf_obj *)g_hash_table_lookup(slot->page_map, GINT_TO_POINTER(pl->target_num));
            if (target) {
                pdf_obj *arr = pdf_new_array(ctx, dst, 1 + pdf_array_len(ctx, pl->rest));
                fz_try(ctx) {
                    pdf_array_push(ctx, arr, target);
                    for (int j = 0, nj = pdf_array_len(ctx, pl->rest); j < nj; j++)
                        pdf_array_push(ctx, arr, pdf_array_get(ctx, pl->rest, j));
                    pdf_dict_put(ctx, pl->link, PDF_NAME(Dest), arr);
                }
                fz_always(ctx) pdf_drop_obj(ctx, arr);
                fz_catch(ctx) fz_rethrow(ctx);
            } else {
                pdf_obj *annots = pdf_dict_get(ctx, pl->page, PDF_NAME(Annots));
                int num = pdf_to_num(ctx, pl->link);
                for (int j = 0, nj = pdf_array_len(ctx, annots); j < nj; j++)
                    if (pdf_to_num(ctx, pdf_array_get(ctx, annots, j)) == num) {
                        pdf_array_delete(ctx, annots, j);
                        break;
                    }
            }
        }
    }
}

static int graft_page_with_annots(fz_context *ctx, pdf_document *dst, GraftSlot *slot, int page_from) {
    pdf_graft_mapped_page(ctx, slot->map, -1, slot->src, page_from);
    int idx = pdf_count_pages(ctx, dst) - 1;
    pdf_obj *src_page = pdf_lookup_page_obj(ctx, slot->src, page_from);
    pdf_obj *dst_page = pdf_lookup_page_obj(ctx, dst, idx);
    int src_num = pdf_to_num(ctx, src_page);
    if (src_num > 0 && !g_hash_table_contains(slot->page_map, GINT_TO_POINTER(src_num)))
        g_hash_table_insert(slot->page_map, GINT_TO_POINTER(src_num), pdf_keep_obj(ctx, dst_page));
    copy_page_annots(ctx, slot, dst, src_page, dst_page);
    return idx;
}

static int duplicate_page(fz_context *ctx, pdf_document *doc, int page_from) {
    pdf_obj *src = pdf_lookup_page_obj(ctx, doc, page_from);
    pdf_flatten_inheritable_page_items(ctx, src);
    pdf_obj *ref = NULL;
    fz_var(ref);
    int idx = -1;
    fz_try(ctx) {
        int len = pdf_dict_len(ctx, src);
        ref = pdf_add_new_dict(ctx, doc, len);
        pdf_obj *d = pdf_resolve_indirect(ctx, ref);
        for (int k = 0; k < len; k++) {
            pdf_obj *key = pdf_dict_get_key(ctx, src, k);

            if (pdf_name_eq(ctx, key, PDF_NAME(Parent)) || pdf_name_eq(ctx, key, PDF_NAME(Annots))
                || pdf_name_eq(ctx, key, PDF_NAME(StructParents)) || pdf_name_eq(ctx, key, PDF_NAME(B)))
                continue;
            pdf_dict_put(ctx, d, key, pdf_dict_get_val(ctx, src, k));
        }
        copy_page_annots(ctx, NULL, doc, src, ref);
        pdf_insert_page(ctx, doc, -1, ref);
        idx = pdf_count_pages(ctx, doc) - 1;
    }
    fz_always(ctx) {
        pdf_drop_obj(ctx, ref);
    }
    fz_catch(ctx) {
        fz_rethrow(ctx);
    }
    return idx;
}

static void add_rotation(fz_context *ctx, pdf_document *doc, int idx, int quarters) {
    quarters = ((quarters % 4) + 4) % 4;
    if (quarters == 0) return;
    pdf_obj *page = pdf_lookup_page_obj(ctx, doc, idx);
    int cur = pdf_to_int(ctx, pdf_dict_get_inheritable(ctx, page, PDF_NAME(Rotate)));

    cur = ((cur % 360) + 360) % 360;
    cur = cur - cur % 90;
    pdf_dict_put_int(ctx, page, PDF_NAME(Rotate), (cur + quarters * 90) % 360);
}

static void remove_outside(fz_context *ctx, pdf_document *doc, int idx, fz_rect media, fz_rect crop) {
    pdf_page *pg = page_load_pdf(ctx, doc, idx);
    fz_try(ctx) {
        fz_matrix ctm;
        pdf_page_transform(ctx, pg, NULL, &ctm);
        const fz_rect strips[4] = {
            { media.x0, media.y0, crop.x0, media.y1 },
            { crop.x1, media.y0, media.x1, media.y1 },
            { crop.x0, media.y0, crop.x1, crop.y0 },
            { crop.x0, crop.y1, crop.x1, media.y1 },
        };
        int any = 0;
        for (const fz_rect &r : strips) {
            if (r.x1 - r.x0 <= 0 || r.y1 - r.y0 <= 0) continue;
            pdf_annot *a = pdf_create_annot(ctx, pg, PDF_ANNOT_REDACT);
            pdf_set_annot_rect(ctx, a, fz_transform_rect(r, ctm));
            pdf_drop_annot(ctx, a);
            any = 1;
        }
        if (any) {
            pdf_redact_options ro = { 0, PDF_REDACT_IMAGE_PIXELS, PDF_REDACT_LINE_ART_REMOVE_IF_COVERED,
                                      PDF_REDACT_TEXT_REMOVE };
            pdf_redact_page(ctx, doc, pg, &ro);
        }
    }
    fz_always(ctx) fz_drop_page(ctx, &pg->super);
    fz_catch(ctx) fz_rethrow(ctx);
}

static void add_box(fz_context *ctx, pdf_document *doc, int idx, const float box[4], int crop_remove) {
    if (box[0] == 0 && box[1] == 0 && box[2] == 0 && box[3] == 0) return;
    pdf_obj *page = pdf_lookup_page_obj(ctx, doc, idx);
    int cur = pdf_to_int(ctx, pdf_dict_get_inheritable(ctx, page, PDF_NAME(Rotate)));
    cur = ((cur % 360) + 360) % 360;
    int quarters = (cur - cur % 90) / 90;
    float side[4];
    for (int shown = 0; shown < 4; shown++) side[page_side_before_rotation(shown, quarters)] = box[shown];

    fz_rect media = pdf_to_rect(ctx, pdf_dict_get_inheritable(ctx, page, PDF_NAME(MediaBox)));
    pdf_obj *crop_obj = pdf_dict_get_inheritable(ctx, page, PDF_NAME(CropBox));
    fz_rect crop = crop_obj ? fz_intersect_rect(pdf_to_rect(ctx, crop_obj), media) : media;
    crop.y1 += side[PAGE_SIDE_TOP];
    crop.x1 += side[PAGE_SIDE_RIGHT];
    crop.y0 -= side[PAGE_SIDE_BOTTOM];
    crop.x0 -= side[PAGE_SIDE_LEFT];
    if (crop.x1 - crop.x0 < 1 || crop.y1 - crop.y0 < 1)
        fz_throw(ctx, FZ_ERROR_ARGUMENT, "page %d: crop leaves nothing", idx + 1);
    media = fz_union_rect(media, crop);
    pdf_dict_put_rect(ctx, page, PDF_NAME(MediaBox), media);
    pdf_dict_put_rect(ctx, page, PDF_NAME(CropBox), crop);
    if (crop_remove && (box[0] < 0 || box[1] < 0 || box[2] < 0 || box[3] < 0)) {
        remove_outside(ctx, doc, idx, media, crop);
        page = pdf_lookup_page_obj(ctx, doc, idx);
        pdf_dict_put_rect(ctx, page, PDF_NAME(MediaBox), crop);
    }
    pdf_obj *others[] = { PDF_NAME(TrimBox), PDF_NAME(BleedBox), PDF_NAME(ArtBox) };
    for (pdf_obj *key : others) {
        pdf_obj *o = pdf_dict_get(ctx, page, key);
        if (o) pdf_dict_put_rect(ctx, page, key, fz_intersect_rect(pdf_to_rect(ctx, o), crop));
    }
}

static void check_entries(fz_context *ctx, const PagePlanEntry *e, int n) {
    if (n <= 0) fz_throw(ctx, FZ_ERROR_ARGUMENT, "a PDF needs at least one page");
    for (int i = 0; i < n; i++)
        if (e[i].src_page < 0) fz_throw(ctx, FZ_ERROR_ARGUMENT, "invalid page %d in plan entry %d", e[i].src_page, i);
}

pdf_document *page_plan_build_doc(fz_context *ctx, const PagePlanEntry *e, int n,
                                  PagePlanLookupFn lookup, void *user) {
    check_entries(ctx, e, n);
    pdf_document *dst = pdf_create_document(ctx);
    GraftMaps maps = { NULL, 0, 0 };
    fz_try(ctx) {
        for (int i = 0; i < n; i++) {
            GraftSlot *slot = graft_maps_get(ctx, &maps, dst, e[i].src_doc_id, lookup, user);
            if (e[i].src_page >= pdf_count_pages(ctx, slot->src))
                fz_throw(ctx, FZ_ERROR_ARGUMENT, "page %d out of range in document %d", e[i].src_page, e[i].src_doc_id);
            int idx = graft_page_with_annots(ctx, dst, slot, e[i].src_page);
            add_box(ctx, dst, idx, e[i].box, e[i].crop_remove);
            add_rotation(ctx, dst, idx, e[i].rot);
        }
        resolve_pending_links(ctx, &maps, dst);
    }
    fz_always(ctx) {
        graft_maps_drop(ctx, &maps);
    }
    fz_catch(ctx) {
        pdf_drop_document(ctx, dst);
        fz_rethrow(ctx);
    }
    return dst;
}

static void restore_root_keys(fz_context *ctx, pdf_document *doc, pdf_obj *saved) {
    pdf_obj *root = pdf_dict_get(ctx, pdf_trailer(ctx, doc), PDF_NAME(Root));
    int len = pdf_dict_len(ctx, saved);
    for (int k = 0; k < len; k++) {
        pdf_obj *key = pdf_dict_get_key(ctx, saved, k);
        pdf_obj *val = pdf_dict_get_val(ctx, saved, k);
        if (pdf_name_eq(ctx, key, PDF_NAME(Names))) {

            pdf_obj *names = pdf_dict_get(ctx, root, PDF_NAME(Names));
            if (!names) {
                names = pdf_dict_put_dict(ctx, root, PDF_NAME(Names), 4);
            }
            int nl = pdf_dict_len(ctx, val);
            for (int j = 0; j < nl; j++) {
                pdf_obj *nk = pdf_dict_get_key(ctx, val, j);
                if (pdf_name_eq(ctx, nk, PDF_NAME(Dests))) continue;
                if (!pdf_dict_get(ctx, names, nk)) pdf_dict_put(ctx, names, nk, pdf_dict_get_val(ctx, val, j));
            }
            if (pdf_dict_len(ctx, names) == 0) pdf_dict_del(ctx, root, PDF_NAME(Names));
            continue;
        }
        if (!pdf_dict_get(ctx, root, key)) pdf_dict_put(ctx, root, key, val);
    }
}

struct NumPair { int key; pdf_obj *val; };
static int cmp_num_pair(const void *a, const void *b) {
    int ka = ((const NumPair *)a)->key, kb = ((const NumPair *)b)->key;
    return ka < kb ? -1 : ka > kb;
}

static void sort_parent_tree(fz_context *ctx, pdf_document *doc) {
    pdf_obj *root = pdf_dict_get(ctx, pdf_trailer(ctx, doc), PDF_NAME(Root));
    pdf_obj *pt = pdf_dict_getp(ctx, root, "StructTreeRoot/ParentTree");
    pdf_obj *nums = pdf_dict_get(ctx, pt, PDF_NAME(Nums));
    int len = pdf_array_len(ctx, nums) / 2;
    if (len <= 1) return;
    NumPair *p = g_new(NumPair, len);
    for (int i = 0; i < len; i++) {
        p[i].key = pdf_array_get_int(ctx, nums, 2 * i);
        p[i].val = pdf_keep_obj(ctx, pdf_array_get(ctx, nums, 2 * i + 1));
    }
    qsort(p, (size_t)len, sizeof(NumPair), cmp_num_pair);
    fz_try(ctx) {
        pdf_obj *out = pdf_dict_put_array(ctx, pt, PDF_NAME(Nums), 2 * len);
        for (int i = 0; i < len; i++) {
            if (i > 0 && p[i].key == p[i - 1].key) {

                if (pdf_is_null(ctx, pdf_array_get(ctx, out, pdf_array_len(ctx, out) - 1)) && !pdf_is_null(ctx, p[i].val))
                    pdf_array_put(ctx, out, pdf_array_len(ctx, out) - 1, p[i].val);
                continue;
            }
            pdf_array_push_int(ctx, out, p[i].key);
            pdf_array_push(ctx, out, p[i].val ? p[i].val : PDF_NULL);
        }
        pdf_obj *limits = pdf_dict_get(ctx, pt, PDF_NAME(Limits));
        if (limits) {
            pdf_array_put_int(ctx, limits, 0, p[0].key);
            pdf_array_put_int(ctx, limits, 1, p[len - 1].key);
        }
    }
    fz_always(ctx) {
        for (int i = 0; i < len; i++) pdf_drop_obj(ctx, p[i].val);
        g_free(p);
    }
    fz_catch(ctx) {
        fz_rethrow(ctx);
    }
}

#define PRUNE_MAX_DEPTH 10000

struct PruneFrame {
    pdf_obj *kids;
    int j;
    int num;
};

static int prune_enter(fz_context *ctx, pdf_obj *field, GHashTable *on_pages, GHashTable *seen,
                       std::vector<PruneFrame> &stack, int *res) {
    *res = 0;
    if (!pdf_is_dict(ctx, field)) return 1;
    int num = pdf_to_num(ctx, field);
    gpointer prev;
    if (num > 0) {
        if (g_hash_table_lookup_extended(seen, GINT_TO_POINTER(num), NULL, &prev)) {
            *res = GPOINTER_TO_INT(prev) - 1;
            return 1;
        }
        g_hash_table_insert(seen, GINT_TO_POINTER(num), GINT_TO_POINTER(1));
    }
    pdf_obj *kids = pdf_dict_get(ctx, field, PDF_NAME(Kids));
    if (pdf_is_array(ctx, kids) && pdf_array_len(ctx, kids) > 0) {
        if ((int)stack.size() >= PRUNE_MAX_DEPTH) return 1;
        PruneFrame f = { kids, pdf_array_len(ctx, kids) - 1, num };
        stack.push_back(f);
        return 0;
    }
    if (pdf_name_eq(ctx, pdf_dict_get(ctx, field, PDF_NAME(Subtype)), PDF_NAME(Widget)))
        *res = !g_hash_table_contains(on_pages, GINT_TO_POINTER(pdf_to_num(ctx, field)));
    if (num > 0) g_hash_table_insert(seen, GINT_TO_POINTER(num), GINT_TO_POINTER(1 + *res));
    return 1;
}

static int prune_field(fz_context *ctx, pdf_obj *field, GHashTable *on_pages, GHashTable *seen) {
    std::vector<PruneFrame> stack;
    int res;
    if (prune_enter(ctx, field, on_pages, seen, stack, &res)) return res;
    for (;;) {
        PruneFrame &top = stack.back();
        if (top.j >= 0) {
            if (prune_enter(ctx, pdf_array_get(ctx, top.kids, top.j), on_pages, seen, stack, &res)) {
                if (res) pdf_array_delete(ctx, top.kids, top.j);
                top.j--;
            }
            continue;
        }
        res = pdf_array_len(ctx, top.kids) == 0;
        if (top.num > 0) g_hash_table_insert(seen, GINT_TO_POINTER(top.num), GINT_TO_POINTER(1 + res));
        stack.pop_back();
        if (stack.empty()) return res;
        PruneFrame &parent = stack.back();
        if (res) pdf_array_delete(ctx, parent.kids, parent.j);
        parent.j--;
    }
}

static void prune_acroform(fz_context *ctx, pdf_document *doc) {
    pdf_obj *fields = pdf_dict_getp(ctx, pdf_trailer(ctx, doc), "Root/AcroForm/Fields");
    if (!pdf_is_array(ctx, fields) || pdf_array_len(ctx, fields) == 0) return;
    GHashTable *on_pages = g_hash_table_new(g_direct_hash, g_direct_equal);
    GHashTable *seen = g_hash_table_new(g_direct_hash, g_direct_equal);
    fz_try(ctx) {
        int pages = pdf_count_pages(ctx, doc);
        for (int i = 0; i < pages; i++) {
            pdf_obj *annots = pdf_dict_get(ctx, pdf_lookup_page_obj(ctx, doc, i), PDF_NAME(Annots));
            for (int j = 0, len = pdf_array_len(ctx, annots); j < len; j++)
                g_hash_table_add(on_pages, GINT_TO_POINTER(pdf_to_num(ctx, pdf_array_get(ctx, annots, j))));
        }
        for (int j = pdf_array_len(ctx, fields) - 1; j >= 0; j--)
            if (prune_field(ctx, pdf_array_get(ctx, fields, j), on_pages, seen)) pdf_array_delete(ctx, fields, j);
    }
    fz_always(ctx) {
        g_hash_table_destroy(on_pages);
        g_hash_table_destroy(seen);
    }
    fz_catch(ctx) {
        fz_rethrow(ctx);
    }
}

struct LabelRange { int start; pdf_obj *spec; };

static void collect_label_ranges(fz_context *ctx, pdf_obj *node, std::vector<LabelRange> &out, int depth) {
    if (!pdf_is_dict(ctx, node) || depth > 16) return;
    pdf_obj *nums = pdf_dict_get(ctx, node, PDF_NAME(Nums));
    for (int i = 0, len = pdf_array_len(ctx, nums) / 2; i < len && out.size() < 100000; i++) {
        pdf_obj *spec = pdf_array_get(ctx, nums, 2 * i + 1);
        out.push_back({ pdf_array_get_int(ctx, nums, 2 * i), pdf_is_dict(ctx, spec) ? spec : NULL });
    }
    pdf_obj *kids = pdf_dict_get(ctx, node, PDF_NAME(Kids));
    for (int i = 0, len = pdf_array_len(ctx, kids); i < len; i++)
        collect_label_ranges(ctx, pdf_array_get(ctx, kids, i), out, depth + 1);
}

static bool label_range_less(const LabelRange &a, const LabelRange &b) { return a.start < b.start; }

static void adapt_page_labels(fz_context *ctx, pdf_document *doc, pdf_obj *saved_root, const int *origin, int n) {
    pdf_obj *old_tree = pdf_dict_get(ctx, saved_root, PDF_NAME(PageLabels));
    if (!pdf_is_dict(ctx, old_tree)) return;
    std::vector<LabelRange> ranges;
    collect_label_ranges(ctx, old_tree, ranges, 0);
    if (ranges.empty()) return;
    std::stable_sort(ranges.begin(), ranges.end(), label_range_less);

    struct Src { int range, offset; };
    std::vector<Src> src(n);
    for (int i = 0; i < n; i++) {
        if (origin[i] < 0) {
            src[i] = { -2, i };
            continue;
        }
        int r = -1;
        for (int k = 0; k < (int)ranges.size(); k++)
            if (ranges[k].start <= origin[i]) r = k; else break;
        src[i] = { r, r >= 0 ? origin[i] - ranges[r].start : origin[i] };
    }

    pdf_obj *root = pdf_dict_get(ctx, pdf_trailer(ctx, doc), PDF_NAME(Root));
    pdf_obj *labels = pdf_new_dict(ctx, doc, 1);
    fz_try(ctx) {
        pdf_obj *nums = pdf_dict_put_array(ctx, labels, PDF_NAME(Nums), 4);
        for (volatile int i = 0; i < n; i++) {
            if (i > 0 && src[i].range == src[i - 1].range && src[i].offset == src[i - 1].offset + 1) continue;
            pdf_obj *volatile spec = src[i].range >= 0 ? ranges[src[i].range].spec : NULL;
            pdf_obj *volatile d = spec ? pdf_copy_dict(ctx, spec) : pdf_new_dict(ctx, doc, 2);
            fz_try(ctx) {
                int st = spec && pdf_dict_get(ctx, spec, PDF_NAME(St)) ? pdf_to_int(ctx, pdf_dict_get(ctx, spec, PDF_NAME(St))) : 1;
                if (!spec) pdf_dict_put(ctx, d, PDF_NAME(S), PDF_NAME(D));
                pdf_dict_put_int(ctx, d, PDF_NAME(St), st + src[i].offset);
                pdf_array_push_int(ctx, nums, i);
                pdf_array_push(ctx, nums, d);
            }
            fz_always(ctx) pdf_drop_obj(ctx, d);
            fz_catch(ctx) fz_rethrow(ctx);
        }
        pdf_dict_put(ctx, root, PDF_NAME(PageLabels), labels);
    }
    fz_always(ctx) pdf_drop_obj(ctx, labels);
    fz_catch(ctx) fz_rethrow(ctx);
}

void page_plan_apply(fz_context *ctx, pdf_document *doc, int doc_id, const PagePlanEntry *e, int n,
                     PagePlanLookupFn lookup, void *user) {
    check_entries(ctx, e, n);
    int orig = pdf_count_pages(ctx, doc);
    int *list = g_new(int, n);
    int *origin = g_new(int, n);
    unsigned char *used = g_new0(unsigned char, orig > 0 ? orig : 1);
    GraftMaps maps = { NULL, 0, 0 };
    pdf_obj *saved_root = NULL;
    fz_var(saved_root);

    fz_try(ctx) {

        int extra = 0;
        for (int i = 0; i < n; i++) {
            origin[i] = e[i].src_doc_id == doc_id ? e[i].src_page : -1;
            if (e[i].src_doc_id == doc_id) {
                int p = e[i].src_page;
                if (p >= orig) fz_throw(ctx, FZ_ERROR_ARGUMENT, "page %d out of range (document has %d)", p, orig);
                if (!used[p]) {
                    used[p] = 1;
                    list[i] = p;
                } else {
                    list[i] = duplicate_page(ctx, doc, p);
                    extra++;
                }
            } else {
                GraftSlot *slot = graft_maps_get(ctx, &maps, doc, e[i].src_doc_id, lookup, user);
                if (slot->src == doc) fz_throw(ctx, FZ_ERROR_ARGUMENT, "document %d listed under two ids", doc_id);
                if (e[i].src_page >= pdf_count_pages(ctx, slot->src))
                    fz_throw(ctx, FZ_ERROR_ARGUMENT, "page %d out of range in document %d", e[i].src_page, e[i].src_doc_id);
                list[i] = graft_page_with_annots(ctx, doc, slot, e[i].src_page);
                extra++;
            }
        }

        resolve_pending_links(ctx, &maps, doc);

        int same_order = extra == 0 && n == orig;
        for (int i = 0; same_order && i < n; i++) same_order = list[i] == i;
        if (!same_order) {
            pdf_obj *root = pdf_dict_get(ctx, pdf_trailer(ctx, doc), PDF_NAME(Root));
            saved_root = pdf_copy_dict(ctx, root);
            int has_struct = pdf_dict_get(ctx, root, PDF_NAME(StructTreeRoot)) != NULL;
            pdf_rearrange_pages(ctx, doc, n, list,
                                has_struct ? PDF_CLEAN_STRUCTURE_KEEP : PDF_CLEAN_STRUCTURE_DROP);
            restore_root_keys(ctx, doc, saved_root);
            adapt_page_labels(ctx, doc, saved_root, origin, n);
            if (has_struct) sort_parent_tree(ctx, doc);
            prune_acroform(ctx, doc);
        }

        for (int i = 0; i < n; i++) {
            add_box(ctx, doc, i, e[i].box, e[i].crop_remove);
            add_rotation(ctx, doc, i, e[i].rot);
        }
    }
    fz_always(ctx) {
        graft_maps_drop(ctx, &maps);
        pdf_drop_obj(ctx, saved_root);
        g_free(list);
        g_free(origin);
        g_free(used);
    }
    fz_catch(ctx) {
        fz_rethrow(ctx);
    }
}

void page_plan_save_copy(fz_context *ctx, pdf_document *doc, int doc_id, const PagePlanEntry *e, int n,
                         PagePlanLookupFn lookup, void *user, const char *path,
                         const pdf_write_options *opts) {

    int had_journal = doc->journal != NULL;

    volatile int incremental_sections = -1;
    if (!had_journal) pdf_enable_journal(ctx, doc);
    pdf_begin_operation(ctx, doc, "Organize pages");
    fz_try(ctx) {
        page_plan_apply(ctx, doc, doc_id, e, n, lookup, user);
        incremental_sections = doc->num_incremental_sections;
        pdf_save_document(ctx, doc, path, opts);
    }
    fz_always(ctx) {
        if (incremental_sections >= 0) doc->num_incremental_sections = incremental_sections;

        pdf_abandon_operation(ctx, doc);

        pdf_drop_page_tree_internal(ctx, doc);
        pdf_sync_open_pages(ctx, doc);
        fz_empty_store(ctx);
        if (!had_journal) {
            pdf_drop_journal(ctx, doc->journal);
            doc->journal = NULL;
        }
    }
    fz_catch(ctx) {
        fz_rethrow(ctx);
    }
}

int page_plan_export_images(fz_context *ctx, const PagePlanEntry *e, int n,
                            PagePlanLookupFn lookup, void *user, const char *dir,
                            const char *prefix, int format, int quality, int dpi) {
    if (n <= 0) return 0;
    if (dpi < 10) dpi = 10;
    if (dpi > 1200) dpi = 1200;
    if (quality < 1) quality = 1;
    if (quality > 100) quality = 100;
    volatile int written = 0;

    for (volatile int i = 0; i < n; i++) {
        fz_document *doc = lookup ? lookup(e[i].src_doc_id, user) : NULL;
        if (!doc) fz_throw(ctx, FZ_ERROR_ARGUMENT, "source document %d is not open", e[i].src_doc_id);
        fz_page *page = NULL;
        fz_pixmap *pix = NULL;
        char name[1024];
        page_export_file_name(name, sizeof(name), prefix, i, n, format);
        char *file = g_build_filename(dir, name, NULL);
        fz_var(page);
        fz_var(pix);
        fz_try(ctx) {
            page = page_load(ctx, doc, e[i].src_page);
            float z = (float)dpi / 72.0f;

            fz_matrix ctm = fz_concat(fz_scale(z, z), fz_rotate((float)(((e[i].rot % 4) + 4) % 4) * 90.0f));
            fz_rect b = fz_bound_page(ctx, page);
            if (!page_plan_box_rect(e[i].box, &b.x0, &b.y0, &b.x1, &b.y1))
                fz_throw(ctx, FZ_ERROR_ARGUMENT, "page %d: crop leaves nothing", i + 1);
            fz_rect r = fz_transform_rect(b, ctm);
            if (r.x1 - r.x0 > 30000 || r.y1 - r.y0 > 30000)
                fz_throw(ctx, FZ_ERROR_LIMIT, "page %d too large at %d dpi", i + 1, dpi);

            pix = fz_new_pixmap_with_bbox(ctx, fz_device_rgb(ctx), fz_round_rect(r), NULL, 0);
            fz_clear_pixmap_with_value(ctx, pix, 0xFF);
            fz_device *dev = fz_new_draw_device(ctx, ctm, pix);
            fz_try(ctx) {
                fz_run_page(ctx, page, dev, fz_identity, NULL);
                fz_close_device(ctx, dev);
            }
            fz_always(ctx) fz_drop_device(ctx, dev);
            fz_catch(ctx) fz_rethrow(ctx);
            if (format == PAGE_EXPORT_JPEG) fz_save_pixmap_as_jpeg(ctx, pix, file, quality);
            else if (format == PAGE_EXPORT_PNM) fz_save_pixmap_as_pnm(ctx, pix, file);
            else fz_save_pixmap_as_png(ctx, pix, file);
            written++;
        }
        fz_always(ctx) {
            fz_drop_pixmap(ctx, pix);
            fz_drop_page(ctx, page);
            g_free(file);
        }
        fz_catch(ctx) {
            fz_rethrow(ctx);
        }
    }
    return written;
}
