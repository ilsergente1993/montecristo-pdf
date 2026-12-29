#include <glib.h>
#include <glib/gi18n.h>
#include <mupdf/fitz.h>
#include <mupdf/pdf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/types.h"
#include "../core/job.h"
#include "../core/result.h"
#include "../core/constants.h"
#include "../core/app_log.h"
#include "worker_globals.h"
#include "worker_internal.h"
#include "worker_caps.h"
#include "page_load.h"

typedef struct {
    fz_rect rect;
    LinkActionKind action;
    char *action_name;
    char *target_path;
    gboolean new_window;
    gboolean matched;
} LinkProbe;

static void free_link_probes(LinkProbe *probes, int count) {
    if (!probes) return;
    for (int i = 0; i < count; i++) {
        g_free(probes[i].action_name);
        g_free(probes[i].target_path);
    }
    g_free(probes);
}

char *worker_filespec_path(pdf_obj *fs) {
    if (!fs) return NULL;
    if (pdf_is_string(g_ctx, fs)) {
        const char *s = pdf_to_text_string(g_ctx, fs);
        return (s && *s) ? g_strdup(s) : NULL;
    }
    if (!pdf_is_dict(g_ctx, fs)) return NULL;
    pdf_obj *keys[] = { PDF_NAME(UF), PDF_NAME(F), PDF_NAME(Unix), PDF_NAME(DOS), PDF_NAME(Mac) };
    for (int i = 0; i < (int)(sizeof(keys) / sizeof(keys[0])); i++) {
        pdf_obj *v = pdf_dict_get(g_ctx, fs, keys[i]);
        if (pdf_is_string(g_ctx, v)) {
            const char *s = pdf_to_text_string(g_ctx, v);
            if (s && *s) return g_strdup(s);
        }
    }
    return NULL;
}

LinkActionKind link_action_kind_from_name(const char *s) {
    if (!s) return LINK_ACTION_NONE;
    if (!strcmp(s, "GoTo")) return LINK_ACTION_GOTO;
    if (!strcmp(s, "GoToR")) return LINK_ACTION_GOTOR;
    if (!strcmp(s, "Launch")) return LINK_ACTION_LAUNCH;
    if (!strcmp(s, "URI")) return LINK_ACTION_URI;
    if (!strcmp(s, "Named")) return LINK_ACTION_NAMED;
    if (!strcmp(s, "GoToE")) return LINK_ACTION_GOTOE;
    if (!strcmp(s, "ResetForm")) return LINK_ACTION_RESETFORM;
    if (!strcmp(s, "SubmitForm")) return LINK_ACTION_SUBMITFORM;
    return LINK_ACTION_OTHER;
}

static LinkProbe *worker_probe_link_actions(fz_page *page, int *out_count) {
    *out_count = 0;
    pdf_page *ppage = pdf_page_from_fz_page(g_ctx, page);
    if (!ppage) return NULL;

    pdf_obj *annots = pdf_dict_get(g_ctx, ppage->obj, PDF_NAME(Annots));
    int n = pdf_array_len(g_ctx, annots);
    if (n <= 0) return NULL;

    fz_rect page_box;
    volatile fz_matrix page_ctm = fz_identity;
    volatile gboolean have_ctm = FALSE;
    fz_try(g_ctx) {
        fz_matrix tmp;
        pdf_page_transform(g_ctx, ppage, &page_box, &tmp);

        page_ctm.a = tmp.a; page_ctm.b = tmp.b; page_ctm.c = tmp.c;
        page_ctm.d = tmp.d; page_ctm.e = tmp.e; page_ctm.f = tmp.f;
        have_ctm = TRUE;
    }
    fz_catch(g_ctx) {
        have_ctm = FALSE;
    }
    if (!have_ctm) return NULL;

    LinkProbe *arr = g_new0(LinkProbe, n);
    volatile int idx = 0;
    for (volatile int i = 0; i < n; i++) {
        fz_try(g_ctx) {
            pdf_obj *annot = pdf_array_get(g_ctx, annots, i);
            pdf_obj *rect_obj = pdf_dict_get(g_ctx, annot, PDF_NAME(Rect));
            if (pdf_name_eq(g_ctx, pdf_dict_get(g_ctx, annot, PDF_NAME(Subtype)), PDF_NAME(Link)) && rect_obj) {
                LinkProbe *p = &arr[idx++];
                fz_matrix ctm;
                ctm.a = page_ctm.a; ctm.b = page_ctm.b; ctm.c = page_ctm.c;
                ctm.d = page_ctm.d; ctm.e = page_ctm.e; ctm.f = page_ctm.f;
                p->rect = fz_transform_rect(pdf_to_rect(g_ctx, rect_obj), ctm);

                if (pdf_dict_get(g_ctx, annot, PDF_NAME(Dest))) {
                    p->action = LINK_ACTION_GOTO;
                    p->action_name = g_strdup("Dest");
                } else {

                    pdf_obj *action = pdf_dict_get(g_ctx, annot, PDF_NAME(A));
                    if (!action)
                        action = pdf_dict_geta(g_ctx, pdf_dict_get(g_ctx, annot, PDF_NAME(AA)),
                                               PDF_NAME(U), PDF_NAME(D));
                    const char *s = pdf_to_name(g_ctx, pdf_dict_get(g_ctx, action, PDF_NAME(S)));
                    if (s && *s) {
                        p->action = link_action_kind_from_name(s);
                        p->action_name = g_strdup(s);
                        if (p->action == LINK_ACTION_GOTOR || p->action == LINK_ACTION_LAUNCH) {
                            p->target_path = worker_filespec_path(pdf_dict_get(g_ctx, action, PDF_NAME(F)));

                            if (!p->target_path && p->action == LINK_ACTION_LAUNCH)
                                p->target_path = worker_filespec_path(
                                    pdf_dict_get(g_ctx, pdf_dict_gets(g_ctx, action, "Win"), PDF_NAME(F)));
                            p->new_window = pdf_dict_get_bool(g_ctx, action, PDF_NAME(NewWindow)) ? TRUE : FALSE;
                        }
                    }
                }
            }
        }
        fz_catch(g_ctx) {

            fz_report_error(g_ctx);
        }
    }

    if (idx == 0) { g_free(arr); return NULL; }
    *out_count = idx;
    return arr;
}

static gboolean link_rect_matches(fz_rect a, fz_rect b) {
    const float eps = 0.01f;
    return fabsf(a.x0 - b.x0) < eps && fabsf(a.y0 - b.y0) < eps &&
           fabsf(a.x1 - b.x1) < eps && fabsf(a.y1 - b.y1) < eps;
}

static char *link_dest_fragment(const char *uri) {
    if (!uri) return NULL;
    const char *hash = strchr(uri, '#');
    return (hash && hash[1]) ? g_strdup(hash) : NULL;
}

LinkInfo *worker_extract_links(fz_document *doc, fz_page *page, int *out_count) {
    *out_count = 0;
    fz_link *volatile links = NULL;
    fz_try(g_ctx) {
        links = fz_load_links(g_ctx, page);
    }
    fz_catch(g_ctx) {
        return NULL;
    }

    int probe_count = 0;
    LinkProbe *probes = worker_probe_link_actions(page, &probe_count);
    if (!links && probe_count == 0) return NULL;

    int total = 0;
    for (fz_link *l = links; l; l = l->next) total++;

    LinkInfo *arr = g_new0(LinkInfo, (guint)(total + probe_count));
    volatile int idx = 0;

    volatile int probe_pos = 0;
    for (fz_link *volatile l = links; l; l = l->next) {
        if (!l->uri || !*l->uri) continue;
        LinkInfo *info = &arr[idx];
        info->x0 = l->rect.x0; info->y0 = l->rect.y0;
        info->x1 = l->rect.x1; info->y1 = l->rect.y1;
        info->target_page = -1;

        const int probe_end = links_probe_window_end(probe_pos, probe_count);
        for (int p = probe_pos; p < probe_end; p++) {
            if (probes[p].matched || !link_rect_matches(probes[p].rect, l->rect)) continue;
            probes[p].matched = TRUE;
            probe_pos = p + 1;
            info->action = probes[p].action;
            info->action_name = g_strdup(probes[p].action_name);
            info->target_path = g_strdup(probes[p].target_path);
            info->new_window = probes[p].new_window;

            if (probes[p].action == LINK_ACTION_GOTOR)
                info->dest_uri = link_dest_fragment(l->uri);
            break;
        }

        if (fz_is_external_link(g_ctx, l->uri)) {
            info->is_external = TRUE;
            info->url = g_strdup(l->uri);
        } else {
            volatile gboolean resolved = FALSE;
            volatile fz_location loc = { 0, 0 };
            volatile float xp = 0, yp = 0;
            fz_try(g_ctx) {
                fz_location tmp = fz_resolve_link(g_ctx, doc, l->uri, (float *)&xp, (float *)&yp);

                loc.chapter = tmp.chapter;
                loc.page = tmp.page;
                resolved = TRUE;
            }
            fz_catch(g_ctx) {
                resolved = FALSE;
            }
            if (resolved && loc.page >= 0) {
                volatile int target_page = -1;
                fz_location loc_copy;
                loc_copy.chapter = loc.chapter;
                loc_copy.page = loc.page;
                fz_try(g_ctx) {
                    target_page = fz_page_number_from_location(g_ctx, doc, loc_copy);
                }
                fz_catch(g_ctx) {
                    target_page = -1;
                }
                info->target_page = target_page;
                info->target_y = isnan(yp) ? 0 : (double)yp;
            }
        }
        idx++;
    }
    fz_drop_link(g_ctx, links);

    for (int p = 0; p < probe_count; p++) {
        if (probes[p].matched || probes[p].action == LINK_ACTION_NONE) continue;
        LinkInfo *info = &arr[idx++];
        info->x0 = probes[p].rect.x0; info->y0 = probes[p].rect.y0;
        info->x1 = probes[p].rect.x1; info->y1 = probes[p].rect.y1;
        info->target_page = -1;
        info->action = probes[p].action;
        info->action_name = g_strdup(probes[p].action_name);
        info->target_path = g_strdup(probes[p].target_path);
        info->new_window = probes[p].new_window;
    }
    free_link_probes(probes, probe_count);

    if (idx == 0) { g_free(arr); return NULL; }
    *out_count = idx;
    return arr;
}

#define TOC_MAX_NODES 20000
#define TOC_MAX_DEPTH 64

static int worker_resolve_toc_target_page(fz_document *doc, fz_location loc) {
    volatile int target_page = -1;
    fz_try(g_ctx) {
        target_page = fz_page_number_from_location(g_ctx, doc, loc);
    }
    fz_catch(g_ctx) {
        target_page = -1;
    }
    return target_page;
}

static TocEntry **worker_build_toc_siblings(fz_document *doc, fz_outline *first, int depth, int *budget, int *out_count) {
    GPtrArray *arr = g_ptr_array_new();
    for (fz_outline *o = first; o && *budget > 0; o = o->next) {
        (*budget)--;
        TocEntry *e = g_new0(TocEntry, 1);
        e->title = g_strdup((o->title && *o->title) ? o->title : _("(untitled)"));
        e->target_page = -1;
        e->is_open = o->is_open ? TRUE : FALSE;

        if (o->uri && *o->uri) {
            if (fz_is_external_link(g_ctx, o->uri)) {
                e->is_external = TRUE;
                e->url = g_strdup(o->uri);
            } else if (o->page.page >= 0) {
                fz_location loc;
                loc.chapter = o->page.chapter;
                loc.page = o->page.page;
                e->target_page = worker_resolve_toc_target_page(doc, loc);
                e->target_y = isnan(o->y) ? 0 : (double)o->y;
            }
        }

        if (o->down && depth < TOC_MAX_DEPTH) {
            int child_count = 0;
            e->children = worker_build_toc_siblings(doc, o->down, depth + 1, budget, &child_count);
            e->n_children = child_count;
        }
        g_ptr_array_add(arr, e);
    }
    *out_count = (int)arr->len;
    if (arr->len == 0) { g_ptr_array_free(arr, TRUE); return NULL; }
    return (TocEntry **)g_ptr_array_free(arr, FALSE);
}

TocEntry **worker_extract_toc(fz_document *doc, int *out_count) {
    *out_count = 0;
    fz_outline *volatile outline = NULL;
    fz_try(g_ctx) {
        outline = fz_load_outline(g_ctx, doc);
    }
    fz_catch(g_ctx) {
        return NULL;
    }
    if (!outline) return NULL;

    int budget = TOC_MAX_NODES;
    TocEntry **result = worker_build_toc_siblings(doc, outline, 0, &budget, out_count);
    fz_drop_outline(g_ctx, outline);
    return result;
}

void worker_resolve_dest_into(fz_document *doc, const char *dest_uri, int page_count, Result *r) {
    r->initial_page = -1;
    if (!doc || !dest_uri || !*dest_uri) return;

    gboolean named_dest = strstr(dest_uri, "nameddest=") != NULL;

    volatile int dest_page = -1;
    volatile double dest_y = 0, dest_zoom = 0;
    fz_try(g_ctx) {
        fz_link_dest dest = fz_resolve_link_dest(g_ctx, doc, dest_uri);
        if (dest.loc.page >= 0) {
            fz_location loc;
            loc.chapter = dest.loc.chapter;
            loc.page = dest.loc.page;
            dest_page = fz_page_number_from_location(g_ctx, doc, loc);
            dest_y = isnan(dest.y) ? 0 : (double)dest.y;

            if (dest.type == FZ_LINK_DEST_XYZ && !isnan(dest.zoom) && dest.zoom > 0 && dest.zoom != 100)
                dest_zoom = (double)dest.zoom / 100.0;
        }
    }
    fz_catch(g_ctx) {
        dest_page = -1;
        LOG_WORKER("destination '%s' not resolvable: %s", dest_uri, fz_caught_message(g_ctx));
    }
    if (dest_page < 0 || dest_page >= page_count) return;

    if (!named_dest && dest_y != 0) {
        volatile double converted = dest_y;
        fz_page *volatile page = NULL;
        fz_try(g_ctx) {
            page = page_load(g_ctx, doc, dest_page);
            pdf_page *ppage = pdf_page_from_fz_page(g_ctx, page);
            if (ppage) {
                fz_rect page_box;
                fz_matrix page_ctm;
                pdf_page_transform(g_ctx, ppage, &page_box, &page_ctm);
                converted = (double)fz_transform_point_xy(0, (float)dest_y, page_ctm).y;
            } else {
                fz_rect bounds = fz_bound_page(g_ctx, page);
                converted = (double)(bounds.y1 - bounds.y0) - dest_y;
            }
        }
        fz_catch(g_ctx) {
            converted = 0;
            LOG_WORKER("destination '%s': coordinate conversion failed, using page start", dest_uri);
        }
        fz_drop_page(g_ctx, page);
        dest_y = converted < 0 ? 0 : converted;
    }

    r->initial_page = dest_page;
    r->initial_y = dest_y;
    r->initial_zoom = dest_zoom;
}

void worker_do_resolve_dest(int doc_id, const char *dest_uri) {
    fz_document *doc = worker_lookup_doc(doc_id);
    Result *r = g_new0(Result, 1);
    r->type = RESULT_DEST_RESOLVED;
    r->doc_id = doc_id;
    r->initial_page = -1;
    if (doc) {
        volatile int page_count = 0;
        fz_try(g_ctx) {
            page_count = fz_count_pages(g_ctx, doc);
        }
        fz_catch(g_ctx) {
            page_count = 0;
        }
        worker_resolve_dest_into(doc, dest_uri, page_count, r);
    }
    LOG_WORKER("RESOLVE_DEST: doc=%d dest=%s -> page=%d", doc_id, dest_uri ? dest_uri : "(none)", r->initial_page);
    post_result(r);
}
