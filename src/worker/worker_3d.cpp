#include <glib.h>
#include <glib/gi18n.h>
#include <mupdf/fitz.h>
#include <mupdf/pdf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cmath>
#include "../core/types.h"
#include "../core/job.h"
#include "../core/result.h"
#include "../core/constants.h"
#include "../core/app_log.h"
#include "worker_globals.h"
#include "mesh_dup.h"
#include "worker_internal.h"
#ifndef G_OS_WIN32
#include <signal.h>
#endif
#include "../core/platform.h"
#include "../render3d/mc3d.h"
#include "../render3d/mc3d_isolated.h"
#include "../render3d/helper_guard.h"
#include "../render3d/mesh_index_guard.h"
#include "pdf3d_views.h"
#include "pdfengine_worker.h"
#include "worker_3d_limits.h"
#include "helper_mem_limit.h"
#include "license_3d_state.h"

typedef struct {
    gboolean computing;
    gboolean done;
    gboolean ok;
    gboolean timed_out;

    MC3DScene scene;

    int fail_code;
    char *error;
} MeshOutcome;

typedef struct {
    int refs;
    GBytes *bytes;
    const guint8 *data;
    gsize size;
    gboolean is_prc;
    MeshOutcome out;
} SharedStream;

static GMutex g_x3d_lock;

static GHashTable *g_x3d_by_num;

static GHashTable *g_job_streams;

static GHashTable *g_pending_slots;

static int g_x3d_doc_id = -1;
static guint64 g_x3d_doc_bytes;

static void mesh_outcome_clear(MeshOutcome *o) {
    if (o->done) mc3d_free(&o->scene);
    g_free(o->error);
    memset(o, 0, sizeof(*o));
}

static void shared_stream_release(SharedStream *s) {
    if (!s) return;
    g_mutex_lock(&g_x3d_lock);
    gboolean last = --s->refs == 0;
    g_mutex_unlock(&g_x3d_lock);
    if (!last) return;
    mesh_outcome_clear(&s->out);
    g_bytes_unref(s->bytes);
    g_free(s);
}

static void drop_doc_streams(void) {
    GList *vals = NULL;
    g_mutex_lock(&g_x3d_lock);
    if (g_x3d_by_num) {
        vals = g_hash_table_get_values(g_x3d_by_num);
        g_hash_table_steal_all(g_x3d_by_num);
    }
    g_mutex_unlock(&g_x3d_lock);
    for (GList *l = vals; l; l = l->next) shared_stream_release((SharedStream *)l->data);
    g_list_free(vals);
}

static SharedStream *shared_stream_lookup_ref(int num) {
    if (num <= 0) return NULL;
    g_mutex_lock(&g_x3d_lock);
    SharedStream *s = g_x3d_by_num ? (SharedStream *)g_hash_table_lookup(g_x3d_by_num, GINT_TO_POINTER(num)) : NULL;
    if (s) s->refs++;
    g_mutex_unlock(&g_x3d_lock);
    return s;
}

static SharedStream *shared_stream_new(GBytes *bytes, gboolean is_prc, int num) {
    SharedStream *s = g_new0(SharedStream, 1);
    s->refs = 1;
    s->bytes = bytes;
    s->data = (const guint8 *)g_bytes_get_data(bytes, &s->size);
    s->is_prc = is_prc;
    g_mutex_lock(&g_x3d_lock);
    if (num > 0 && g_x3d_by_num) {
        s->refs++;
        g_hash_table_insert(g_x3d_by_num, GINT_TO_POINTER(num), s);
    }
    g_mutex_unlock(&g_x3d_lock);
    return s;
}

void worker_3d_extract_end(void) {
    drop_doc_streams();
    g_x3d_doc_id = -1;
}

static char *pending_slot_key(int doc_id, int page_no, int annot_index) {
    return g_strdup_printf("%d:%d:%d", doc_id, page_no, annot_index);
}

static void push_job_with_stream(U3DJob *job, SharedStream *s) {
    g_mutex_lock(&g_x3d_lock);
    if (!g_job_streams) g_job_streams = g_hash_table_new(g_direct_hash, g_direct_equal);
    if (!g_pending_slots) g_pending_slots = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    g_hash_table_insert(g_job_streams, job, s);
    char *key = pending_slot_key(job->doc_id, job->page_no, job->annot_index);
    int queued = GPOINTER_TO_INT(g_hash_table_lookup(g_pending_slots, key));
    g_hash_table_insert(g_pending_slots, key, GINT_TO_POINTER(queued + 1));
    g_mutex_unlock(&g_x3d_lock);
    job->queued_us = g_get_monotonic_time();
    g_async_queue_push(g_u3d_jobs, job);
}

static SharedStream *take_job_stream(const U3DJob *job, gboolean *superseded) {
    *superseded = FALSE;
    g_mutex_lock(&g_x3d_lock);
    SharedStream *s = g_job_streams ? (SharedStream *)g_hash_table_lookup(g_job_streams, job) : NULL;
    if (s) g_hash_table_remove(g_job_streams, job);
    if (g_pending_slots) {
        char *key = pending_slot_key(job->doc_id, job->page_no, job->annot_index);
        int left = GPOINTER_TO_INT(g_hash_table_lookup(g_pending_slots, key)) - 1;
        if (left > 0) {
            *superseded = TRUE;
            g_hash_table_insert(g_pending_slots, key, GINT_TO_POINTER(left));
        } else {
            g_hash_table_remove(g_pending_slots, key);
            g_free(key);
        }
    }
    g_mutex_unlock(&g_x3d_lock);
    return s;
}

enum { STREAM_READ_OK = 0, STREAM_READ_TOO_BIG, STREAM_READ_NOMEM };

static int read_3dd_stream_capped(pdf_obj *dd, gsize cap, guint8 **out, gsize *out_len) {
    *out = NULL;
    *out_len = 0;
    fz_stream *stm = NULL;
    guint8 *buf = NULL;
    gsize len = 0, capacity = 0;
    int status = STREAM_READ_OK;
    fz_var(stm);
    fz_var(buf);
    fz_var(len);
    fz_var(capacity);
    fz_var(status);
    fz_try(g_ctx) {
        stm = pdf_open_stream(g_ctx, dd);
        for (;;) {
            if (len == capacity) {
                gsize next = pdf3d_next_capacity(capacity, cap);
                if (next <= capacity) { status = STREAM_READ_TOO_BIG; break; }
                guint8 *grown = (guint8 *)g_try_realloc(buf, next);
                if (!grown) { status = STREAM_READ_NOMEM; break; }
                buf = grown;
                capacity = next;
            }
            size_t n = fz_read(g_ctx, stm, buf + len, capacity - len);
            if (n == 0) break;
            len += n;
            if (len > cap) { status = STREAM_READ_TOO_BIG; break; }
        }
    }
    fz_always(g_ctx) {
        fz_drop_stream(g_ctx, stm);
    }
    fz_catch(g_ctx) {
        g_free(buf);
        fz_rethrow(g_ctx);
    }
    if (status != STREAM_READ_OK || len == 0) {
        g_free(buf);
        *out_len = status == STREAM_READ_OK ? 0 : len;
        return status;
    }

    guint8 *shrunk = (guint8 *)g_try_realloc(buf, len);
    *out = shrunk ? shrunk : buf;
    *out_len = len;
    return STREAM_READ_OK;
}

static gboolean annot_is_richmedia_3d(pdf_annot *a) {
    gboolean res = FALSE;
    fz_var(res);
    fz_try(g_ctx) {
        pdf_obj *obj = pdf_annot_obj(g_ctx, a);
        pdf_obj *st = pdf_dict_gets(g_ctx, obj, "Subtype");
        if (pdf_is_name(g_ctx, st) && strcmp(pdf_to_name(g_ctx, st), "RichMedia") == 0) {
            pdf_obj *cfgs = pdf_dict_getp(g_ctx, obj, "RichMediaContent/Configurations");
            pdf_obj *cfg = pdf_is_array(g_ctx, cfgs) ? pdf_array_get(g_ctx, cfgs, 0) : NULL;
            pdf_obj *cs = cfg ? pdf_dict_gets(g_ctx, cfg, "Subtype") : NULL;
            res = cs && pdf_is_name(g_ctx, cs) && strcmp(pdf_to_name(g_ctx, cs), "3D") == 0;
        }
    }
    fz_catch(g_ctx) { res = FALSE; }
    return res;
}

static gboolean action_has_js(pdf_obj *action, int depth) {
    if (!action || depth > 8) return FALSE;
    if (pdf_is_array(g_ctx, action)) {
        int n = pdf_array_len(g_ctx, action);
        for (int i = 0; i < n && i < 64; i++)
            if (action_has_js(pdf_array_get(g_ctx, action, i), depth + 1)) return TRUE;
        return FALSE;
    }
    if (!pdf_is_dict(g_ctx, action)) return FALSE;
    pdf_obj *s = pdf_dict_gets(g_ctx, action, "S");
    if (pdf_is_name(g_ctx, s) && strcmp(pdf_to_name(g_ctx, s), "JavaScript") == 0) return TRUE;
    return action_has_js(pdf_dict_gets(g_ctx, action, "Next"), depth + 1);
}

static gboolean dict_actions_have_js(pdf_obj *d) {
    if (!pdf_is_dict(g_ctx, d)) return FALSE;
    if (action_has_js(pdf_dict_gets(g_ctx, d, "A"), 0)) return TRUE;
    pdf_obj *aa = pdf_dict_gets(g_ctx, d, "AA");
    if (!pdf_is_dict(g_ctx, aa)) return FALSE;
    int n = pdf_dict_len(g_ctx, aa);
    for (int i = 0; i < n && i < 64; i++)
        if (action_has_js(pdf_dict_get_val(g_ctx, aa, i), 0)) return TRUE;
    return FALSE;
}

static gboolean page_has_js(pdf_page *ppage) {
    gboolean res = FALSE;
    fz_var(res);
    fz_try(g_ctx) {
        if (dict_actions_have_js(ppage->obj)) res = TRUE;
        pdf_obj *annots = pdf_dict_gets(g_ctx, ppage->obj, "Annots");
        int n = pdf_is_array(g_ctx, annots) ? pdf_array_len(g_ctx, annots) : 0;
        for (int i = 0; i < n && !res; i++)
            if (dict_actions_have_js(pdf_array_get(g_ctx, annots, i))) res = TRUE;
    }
    fz_catch(g_ctx) { res = FALSE; }
    return res;
}

static gboolean annot_model_has_js(pdf_obj *annot) {
    gboolean res = FALSE;
    fz_var(res);
    fz_try(g_ctx) {
        pdf_obj *dd = pdf_dict_gets(g_ctx, annot, "3DD");
        if (pdf_dict_gets(g_ctx, dd, "OnInstantiate")) res = TRUE;
        else if (pdf_dict_getp(g_ctx, dd, "3DD/OnInstantiate")) res = TRUE;
        pdf_obj *scripts = pdf_dict_getp(g_ctx, annot, "RichMediaSettings/Activation/Scripts");
        if (pdf_is_array(g_ctx, scripts) && pdf_array_len(g_ctx, scripts) > 0) res = TRUE;
        if (dict_actions_have_js(annot)) res = TRUE;
    }
    fz_catch(g_ctx) { res = FALSE; }
    return res;
}

static pdf_obj *richmedia_3d_stream(pdf_obj *annot, const char **format) {
    *format = NULL;
    pdf_obj *cfgs = pdf_dict_getp(g_ctx, annot, "RichMediaContent/Configurations");
    pdf_obj *cfg = pdf_is_array(g_ctx, cfgs) ? pdf_array_get(g_ctx, cfgs, 0) : NULL;
    pdf_obj *insts = cfg ? pdf_dict_gets(g_ctx, cfg, "Instances") : NULL;
    int n = pdf_is_array(g_ctx, insts) ? pdf_array_len(g_ctx, insts) : 0;
    for (int i = 0; i < n; i++) {
        pdf_obj *inst = pdf_array_get(g_ctx, insts, i);
        pdf_obj *ist = pdf_dict_gets(g_ctx, inst, "Subtype");
        if (!pdf_is_name(g_ctx, ist) || strcmp(pdf_to_name(g_ctx, ist), "3D") != 0) continue;
        pdf_obj *fs = pdf_dict_gets(g_ctx, inst, "Asset");
        pdf_obj *st = pdf_dict_getp(g_ctx, fs, "EF/F");
        if (!pdf_is_stream(g_ctx, st)) continue;

        pdf_obj *sub = pdf_dict_gets(g_ctx, st, "Subtype");
        const char *sn = pdf_is_name(g_ctx, sub) ? pdf_to_name(g_ctx, sub) : NULL;
        if (sn) {

            size_t l = strlen(sn);
            if (l >= 3 && g_ascii_strcasecmp(sn + l - 3, "u3d") == 0) *format = "U3D";
            else if (l >= 3 && g_ascii_strcasecmp(sn + l - 3, "prc") == 0) *format = "PRC";
        }
        if (!*format) {
            pdf_obj *nm = pdf_dict_gets(g_ctx, fs, "UF");
            if (!nm) nm = pdf_dict_gets(g_ctx, fs, "F");
            const char *s = nm && pdf_is_string(g_ctx, nm) ? pdf_to_text_string(g_ctx, nm) : NULL;
            size_t l = s ? strlen(s) : 0;
            if (l >= 4 && g_ascii_strcasecmp(s + l - 4, ".u3d") == 0) *format = "U3D";
            else if (l >= 4 && g_ascii_strcasecmp(s + l - 4, ".prc") == 0) *format = "PRC";
        }
        if (!*format) {

            fz_buffer *b = NULL;
            fz_var(b);
            fz_try(g_ctx) {
                b = pdf_load_stream(g_ctx, st);
                const unsigned char *p = NULL;
                size_t len = fz_buffer_storage(g_ctx, b, (unsigned char **)&p);
                if (len >= 4 && memcmp(p, "U3D", 3) == 0) *format = "U3D";
                else if (len >= 3 && memcmp(p, "PRC", 3) == 0) *format = "PRC";
            }
            fz_always(g_ctx) { fz_drop_buffer(g_ctx, b); }
            fz_catch(g_ctx) { fz_rethrow(g_ctx); }
        }
        return st;
    }
    return NULL;
}

Annot3DInfo *worker_extract_3d_annots(fz_document *doc, fz_page *page, int doc_id, int page_no, int *out_count) {
    *out_count = 0;

    if (doc_id != g_x3d_doc_id || page_no == 0) {
        g_x3d_doc_id = doc_id;
        g_x3d_doc_bytes = 0;
        drop_doc_streams();
        g_mutex_lock(&g_x3d_lock);
        if (!g_x3d_by_num) g_x3d_by_num = g_hash_table_new(g_direct_hash, g_direct_equal);
        g_mutex_unlock(&g_x3d_lock);
    }

    pdf_document *pdoc = pdf_document_from_fz_document(g_ctx, doc);
    pdf_page *ppage = pdf_page_from_fz_page(g_ctx, page);
    if (!pdoc || !ppage) return NULL;

    int total = 0;
    for (pdf_annot *a = pdf_first_annot(g_ctx, ppage); a; a = pdf_next_annot(g_ctx, a))
        if (pdf_annot_type(g_ctx, a) == PDF_ANNOT_3D || annot_is_richmedia_3d(a)) total++;
    if (total == 0) return NULL;

    fz_rect page_mediabox;
    fz_matrix page_ctm = fz_identity;
    fz_try(g_ctx) {
        pdf_page_transform(g_ctx, ppage, &page_mediabox, &page_ctm);
    }
    fz_catch(g_ctx) {
        page_ctm = fz_identity;
        LOG_WORKER("3D annot: pdf_page_transform failed on page=%d, using identity", page_no);
    }

    Annot3DInfo *arr = g_new0(Annot3DInfo, total);
    int idx = 0;
    const gboolean page_js = page_has_js(ppage);
    for (pdf_annot *a = pdf_first_annot(g_ctx, ppage); a && idx < total; a = pdf_next_annot(g_ctx, a)) {
        gboolean rich = annot_is_richmedia_3d(a);
        if (pdf_annot_type(g_ctx, a) != PDF_ANNOT_3D && !rich) continue;

        Annot3DInfo *info = &arr[idx++];

        info->light_azimuth = 1.005f;
        info->light_elevation = 0.86f;
        info->spin_axis = -1;
        info->pdf_active_view = -1;
        info->pdf_u3d_view = -1;
        info->uses_javascript = page_js || annot_model_has_js(pdf_annot_obj(g_ctx, a));

        pdf3d_read_views(g_ctx, pdf_annot_obj(g_ctx, a), info);

        SharedStream *shared = NULL;
        fz_var(shared);
        fz_var(arr);
        fz_var(idx);
        fz_var(a);
        fz_try(g_ctx) {
            pdf_obj *obj = pdf_annot_obj(g_ctx, a);

            fz_rect rect = fz_transform_rect(
                pdf_to_rect(g_ctx, pdf_dict_gets(g_ctx, obj, "Rect")), page_ctm);
            info->x0 = rect.x0; info->y0 = rect.y0;
            info->x1 = rect.x1; info->y1 = rect.y1;

            pdf_obj *dd = pdf_dict_gets(g_ctx, obj, "3DD");
            const char *rich_format = NULL;
            if (rich) {

                dd = richmedia_3d_stream(obj, &rich_format);
                if (!dd) info->mesh_error = g_strdup(_("the RichMedia annotation does not contain any readable 3D asset"));
            }
            if (pdf_is_stream(g_ctx, dd)) {

                pdf_obj *subtype = pdf_dict_gets(g_ctx, dd, "Subtype");
                const char *subtype_name = rich ? rich_format
                    : (pdf_is_name(g_ctx, subtype) ? pdf_to_name(g_ctx, subtype) : NULL);

                gboolean wants_job = g_strcmp0(subtype_name, "U3D") == 0 || g_strcmp0(subtype_name, "PRC") == 0;

                int num = pdf_to_num(g_ctx, dd);
                shared = wants_job ? shared_stream_lookup_ref(num) : NULL;
                guint8 *owned = NULL;
                gsize len = 0;
                int status = STREAM_READ_OK;
                if (shared) len = shared->size;
                else status = read_3dd_stream_capped(dd, (gsize)PDF3D_MAX_STREAM_BYTES, &owned, &len);

                guint64 cost = pdf3d_annot_stream_cost(len, shared != NULL);

                info->stream_format = g_strdup(subtype_name ? subtype_name : "?");
                if (status == STREAM_READ_TOO_BIG) {
                    info->mesh_error = g_strdup_printf(
                        rich ? _("the 3D asset exceeds the limit of %u MiB once decompressed and was not loaded")
                             : _("the /3DD stream exceeds the limit of %u MiB once decompressed and was not loaded"),
                        (unsigned)(PDF3D_MAX_STREAM_BYTES / PDF3D_MIB));
                } else if (status == STREAM_READ_NOMEM) {
                    info->mesh_error = g_strdup(rich ? _("insufficient memory to read the 3D asset")
                                                     : _("insufficient memory to read the /3DD stream"));
                } else if (len == 0) {

                    info->mesh_error = g_strdup(rich ? _("the 3D asset is present but empty (0 bytes)")
                                                     : _("the /3DD stream is present but empty (0 bytes)"));
                } else if (!pdf3d_budget_take(&g_x3d_doc_bytes, cost, PDF3D_MAX_DOC_STREAM_BYTES)) {
                    info->mesh_error = g_strdup_printf(
                        _("the 3D models of this document exceed %u MiB in total; this one was not loaded"),
                        (unsigned)(PDF3D_MAX_DOC_STREAM_BYTES / PDF3D_MIB));
                } else {

                    if (shared) {
                        info->data = g_bytes_ref(shared->bytes);
                    } else {
                        GBytes *bytes = g_bytes_new_take(owned, len);
                        owned = NULL;
                        if (wants_job) {
                            info->data = g_bytes_ref(bytes);
                            shared = shared_stream_new(bytes, g_strcmp0(subtype_name, "PRC") == 0, num);
                        } else {
                            info->data = bytes;
                        }
                    }
                    info->size = len;
                }
                g_free(owned);
                if (shared && !info->data) {
                    shared_stream_release(shared);
                    shared = NULL;
                }
            }
        }
        fz_catch(g_ctx) {

            const char *why = fz_caught_message(g_ctx);
            LOG_WORKER("3D annot: failed to read rect/stream: %s", why);
            shared_stream_release(shared);
            shared = NULL;
            g_free(info->mesh_error);
            info->mesh_error = g_strdup_printf(rich ? _("unable to read the 3D asset from the PDF: %s")
                                                    : _("unable to read the /3DD stream from the PDF: %s"),
                                               why ? why : _("unknown reason"));
        }

        gboolean is_u3d = info->data && g_strcmp0(info->stream_format, "U3D") == 0;
        gboolean is_prc = info->data && g_strcmp0(info->stream_format, "PRC") == 0;
        if ((is_u3d || is_prc) && shared) {
            U3DJob *job = g_new0(U3DJob, 1);
            job->doc_id = doc_id;
            job->page_no = page_no;
            job->annot_index = idx - 1;
            job->data = NULL;
            job->size = info->size;
            job->is_prc = is_prc;
            job->base_dir = worker_doc_dir_copy(doc_id);
            push_job_with_stream(job, shared);
            shared = NULL;
        } else if (info->data) {
            LOG_WORKER("3D annot: doc=%d page=%d annot=%d /3DD format not supported (%s, only U3D/PRC)",
                       doc_id, page_no, idx - 1, info->stream_format ? info->stream_format : "?");

            info->mesh_error = g_strdup_printf(
                _("the model is in format %s, which this viewer cannot read "
                "(supported formats: U3D/ECMA-363 and PRC/ISO 14739)"),
                info->stream_format ? info->stream_format : _("unknown"));
        } else if (!info->mesh_error) {

            info->mesh_error = g_strdup(_("the 3D annotation does not contain any model (/3DD missing or not a stream)"));
        }
        shared_stream_release(shared);
    }

    *out_count = idx;
    return arr;
}

static char *g_u3d_helper_path;
static char *g_prc_helper_path;

static char *helper_path_for(const char *dir, const char *base_name) {
    char *helper_name = g_strconcat(base_name, platform_exe_suffix(), NULL);
    if (!dir) return helper_name;
    char *path = g_build_filename(dir, helper_name, NULL);
    g_free(helper_name);
    return path;
}

void init_u3d_helper_path(void) {
    char *dir = platform_exe_dir();
    g_u3d_helper_path = helper_path_for(dir, "u3d_worker_helper");
    g_prc_helper_path = helper_path_for(dir, "prc_worker_helper");
    if (!dir) {

        return;
    }

#ifdef _WIN32
    platform_setenv("G_SPAWN_WIN32_HELPER_DIR", dir, 0);
#endif
    free(dir);
}

static_assert(sizeof(Annot3DMaterial) == sizeof(MC3DMaterial), "Annot3DMaterial and MC3DMaterial must match");
static_assert(sizeof(Annot3DLight) == sizeof(MC3DLight), "Annot3DLight and MC3DLight must match");
static_assert(sizeof(Annot3DTexUnit) == sizeof(MC3DTexUnit), "Annot3DTexUnit and MC3DTexUnit must match");
static_assert(sizeof(Annot3DAnimKey) == sizeof(MC3DAnimKey), "Annot3DAnimKey and MC3DAnimKey must match");
static_assert(sizeof(Annot3DAnimTrack) == sizeof(MC3DAnimTrack), "Annot3DAnimTrack and MC3DAnimTrack must match");
static_assert(offsetof(Annot3DAnimTrack, rest_world) == offsetof(MC3DAnimTrack, rest_world), "Annot3DAnimTrack and MC3DAnimTrack must match");
static_assert(sizeof(Annot3DNode) == sizeof(MC3DNode), "Annot3DNode and MC3DNode must match");
static_assert(offsetof(Annot3DNode, visible) == offsetof(MC3DNode, visible), "Annot3DNode and MC3DNode must match");
static_assert(ANNOT3D_MAX_LIGHTS == MC3D_ISOLATED_MAX_LIGHTS, "ANNOT3D_MAX_LIGHTS and MC3D_ISOLATED_MAX_LIGHTS must match");

#define U3D_ISOLATED_TIMEOUT_SECONDS 5

#define PRC_ISOLATED_TIMEOUT_SECONDS 15

typedef struct {
    const char *name;
    MC3DFormat format;
    const char *tmp_prefix;
    int timeout_seconds;
    const char *msg_spawn;
    const char *msg_comm;
    const char *msg_timeout;
    const char *msg_signal;
    const char *msg_exit;
    const char *msg_nodata;

    const char *msg_short;
    const char *msg_inconsistent;
    const char *msg_no_reason;

    guint64 max_payload;
} IsolatedKind;

#define MSG_RESPONSE_TOO_LARGE N_("the %s reader process sent a response larger than %u MiB, which was discarded")

[[maybe_unused]] static const char *const HELPER_REASONS[] = {
    N_("the /3DD stream is empty: there is no model to read"),
    N_("insufficient memory to read the /3DD stream"),
    N_("incomplete read of the temporary file with the model data"),
    N_("unable to open the temporary file with the U3D data"),
    N_("unable to open the temporary file with the PRC data"),
};

static char *helper_reason_translated(const char *text, size_t len) {
    char *raw = g_strndup(text, len);
    if (!raw[0]) return raw;
    char *out = g_strdup(_(raw));
    g_free(raw);
    return out;
}

static const IsolatedKind U3D_ISOLATED = {
    "U3D", MC3D_FORMAT_U3D, "u3d_isolated", U3D_ISOLATED_TIMEOUT_SECONDS,
    N_("unable to start the U3D reader process (%s): %s"),
    N_("communication with the U3D reader process failed: %s"),
    N_("reading the U3D file exceeded %ds and was interrupted (file too large/complex, or a loop in the decoder)"),
    N_("reading the U3D file failed: %s (signal %d). The file is likely corrupt or uses a part "
       "of the format the decoder does not handle; the rest of the document was not affected."),
    N_("the U3D reader process terminated with no result (code %d)"),
    N_("the U3D reader process returned no data"),
    N_("response from the U3D reader process too short or empty"),
    N_("inconsistent response from the U3D reader process (unexpected mesh size)"),
    N_("U3D mesh extraction failed (no reason reported by the reader process)"),
    MC3D_ISOLATED_MAX_PAYLOAD_BYTES,
};

static const IsolatedKind PRC_ISOLATED = {
    "PRC", MC3D_FORMAT_PRC, "prc_isolated", PRC_ISOLATED_TIMEOUT_SECONDS,
    N_("unable to start the PRC reader process (%s): %s"),
    N_("communication with the PRC reader process failed: %s"),
    N_("reading the PRC file exceeded %ds and was interrupted (file too large/complex, or a loop in the decoder)"),
    N_("reading the PRC file failed: %s (signal %d). The file is likely corrupt or uses a part "
       "of the format the decoder does not handle; the rest of the document was not affected."),
    N_("the PRC reader process terminated with no result (code %d)"),
    N_("the PRC reader process returned no data"),
    N_("response from the PRC reader process too short or empty"),
    N_("inconsistent response from the PRC reader process (unexpected mesh size)"),
    NULL,
    MC3D_ISOLATED_MAX_PAYLOAD_BYTES,
};

typedef struct {
    GSubprocess *proc;
    volatile gint *done;

    gboolean *timed_out;
    const IsolatedKind *kind;
    int timeout_seconds;
} IsolatedWatchdogArgs;

#define U3D_ISOLATED_TIMEOUT_MAX_SECONDS 30
static int isolated_timeout_for(const IsolatedKind *kind, gsize size) {
    if (kind != &U3D_ISOLATED) return kind->timeout_seconds;
    gsize mib = size / PDF3D_MIB;
    gsize t = (gsize)kind->timeout_seconds + mib * 3 / 2;
    return t > U3D_ISOLATED_TIMEOUT_MAX_SECONDS ? U3D_ISOLATED_TIMEOUT_MAX_SECONDS : (int)t;
}

static gpointer isolated_watchdog_thread(gpointer data) {
    IsolatedWatchdogArgs *args = (IsolatedWatchdogArgs *)data;
    for (int i = 0; i < args->timeout_seconds * 10 && !g_atomic_int_get(args->done); i++)
        g_usleep(100000);
    if (!g_atomic_int_get(args->done)) {
        LOG_WORKER("%s isolated: helper exceeded %ds, killing it", args->kind->name, args->timeout_seconds);
        *args->timed_out = TRUE;
        g_subprocess_force_exit(args->proc);
    }
    g_free(args);
    return NULL;
}

static gboolean helper_read_stdout_capped(GSubprocess *proc, gsize cap, GBytes **out, gboolean *too_big, GError **error) {
    *out = NULL;
    *too_big = FALSE;
    GInputStream *in = g_subprocess_get_stdout_pipe(proc);
    guint8 *buf = NULL;
    gsize len = 0, capacity = 0;
    for (;;) {
        if (len == capacity) {
            gsize next = pdf3d_next_capacity(capacity, cap);
            if (next <= capacity) { *too_big = TRUE; break; }
            guint8 *grown = (guint8 *)g_try_realloc(buf, next);
            if (!grown) {
                g_free(buf);
                g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NO_SPACE, _("insufficient memory for the response"));
                return FALSE;
            }
            buf = grown;
            capacity = next;
        }
        gssize n = g_input_stream_read(in, buf + len, capacity - len, NULL, error);
        if (n < 0) {
            g_free(buf);
            return FALSE;
        }
        if (n == 0) break;
        len += (gsize)n;
        if (len > cap) { *too_big = TRUE; break; }
    }
    if (*too_big) {
        g_free(buf);
        return TRUE;
    }
    if (len == 0) {
        g_free(buf);
        *out = g_bytes_new(NULL, 0);
    } else {
        *out = g_bytes_new_take(buf, len);
    }
    return TRUE;
}

static GBytes *isolated_helper_run(const IsolatedKind *kind, const char *helper_path,
                                   const guint8 *data, gsize size, const char *base_dir,
                                   char **error_out, gboolean *timed_out_out) {
    if (error_out) *error_out = NULL;
    if (timed_out_out) *timed_out_out = FALSE;

    char *tmpPath = platform_write_temp_file(kind->tmp_prefix, data, size);
    if (!tmpPath) {
        if (error_out) *error_out = g_strdup(_("unable to create the temporary file for isolated reading"));
        return NULL;
    }

    GError *error = NULL;

    guint64 mem_limit = pdf3d_helper_memory_limit();

    GSubprocessLauncher *launcher = g_subprocess_launcher_new(
#ifdef ENABLE_HARDENING
        (GSubprocessFlags)(G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE));
#else
        G_SUBPROCESS_FLAGS_STDOUT_PIPE);
#endif
    helper_mem_limit_prepare(launcher, &mem_limit);

    g_subprocess_launcher_setenv(launcher, helper_guard_env_name(), helper_guard_token(), TRUE);
    GSubprocess *proc = g_subprocess_launcher_spawn(launcher,

        &error, helper_path, tmpPath, base_dir, NULL);
    g_object_unref(launcher);
    if (!proc) {
        LOG_WORKER("%s isolated: failed to spawn helper (%s): %s",
                   kind->name, helper_path, error ? error->message : "?");
        if (error_out) *error_out = g_strdup_printf(_(kind->msg_spawn),
                                                      helper_path, error ? error->message : _("unknown reason"));
        g_clear_error(&error);
        platform_remove_file(tmpPath);
        free(tmpPath);
        return NULL;
    }

    HelperMemLimit mem_job;
    char *mem_why = NULL;
    if (!helper_mem_limit_attach(proc, mem_limit, &mem_job, &mem_why))
        LOG_WORKER("%s isolated: memory limit of %u MiB not applied, helper runs without it: %s",
                   kind->name, (unsigned)(mem_limit / PDF3D_MIB), mem_why ? mem_why : "?");
    g_free(mem_why);

    volatile gint watchdog_done = 0;
    IsolatedWatchdogArgs *wd_args = g_new0(IsolatedWatchdogArgs, 1);
    wd_args->proc = proc;
    wd_args->done = &watchdog_done;
    gboolean timed_out = FALSE;
    wd_args->timed_out = &timed_out;
    wd_args->kind = kind;
    const int run_timeout = isolated_timeout_for(kind, size);
    wd_args->timeout_seconds = run_timeout;
    GThread *watchdog = g_thread_new("isolated-watchdog", isolated_watchdog_thread, wd_args);

    GBytes *stdout_bytes = NULL;
    gboolean too_big = FALSE;
    gsize response_cap = (gsize)(kind->max_payload + PDF3D_RESPONSE_MARGIN_BYTES);
    gboolean comm_ok = helper_read_stdout_capped(proc, response_cap, &stdout_bytes, &too_big, &error);
    if (!comm_ok || too_big) g_subprocess_force_exit(proc);
    g_subprocess_wait(proc, NULL, NULL);
    g_atomic_int_set(&watchdog_done, 1);
    g_thread_join(watchdog);
    helper_mem_limit_release(&mem_job);
    platform_remove_file(tmpPath);
    free(tmpPath);
    if (timed_out_out) *timed_out_out = timed_out;

    if (!comm_ok && timed_out) {
        g_clear_error(&error);
        comm_ok = TRUE;
    }
    if (!comm_ok) {
        LOG_WORKER("%s isolated: reading the response failed: %s", kind->name, error ? error->message : "?");
        if (error_out) *error_out = g_strdup_printf(_(kind->msg_comm),
                                                      error ? error->message : _("unknown reason"));
        g_clear_error(&error);
        g_object_unref(proc);
        return NULL;
    }
    if (too_big) {
        LOG_WORKER("%s isolated: response over %" G_GSIZE_FORMAT " bytes, helper stopped", kind->name, response_cap);
        if (error_out) *error_out = g_strdup_printf(_(MSG_RESPONSE_TOO_LARGE), kind->name,
                                                      (unsigned)(kind->max_payload / PDF3D_MIB));
        g_object_unref(proc);
        return NULL;
    }

    if (!g_subprocess_get_successful(proc)) {

        if (timed_out) {
            LOG_WORKER("%s isolated: helper exceeded %ds and was killed - falling back to placeholder",
                       kind->name, run_timeout);
            if (error_out) *error_out = g_strdup_printf(_(kind->msg_timeout), run_timeout);
#ifndef G_OS_WIN32

        } else if (g_subprocess_get_if_signaled(proc)) {
            int sig = g_subprocess_get_term_sig(proc);

            const char *what;
            switch (sig) {
                case SIGSEGV: what = "invalid memory access in the decoder"; break;
                case SIGBUS:  what = "misaligned memory access in the decoder"; break;
                case SIGFPE:  what = "invalid arithmetic operation in the decoder"; break;
                case SIGABRT: what = "the decoder aborted execution (internal assertion)"; break;
                case SIGKILL: what = "the process was terminated by the system (out of memory?)"; break;
                default:      what = "the process was terminated by a signal"; break;
            }
            LOG_WORKER("%s isolated: helper killed by signal %d (%s) - falling back to placeholder",
                       kind->name, sig, what);
            if (error_out) *error_out = g_strdup_printf(_(kind->msg_signal), _(what), sig);
#endif
        } else {
            int status = g_subprocess_get_exit_status(proc);
            LOG_WORKER("%s isolated: helper exited with status %d - falling back to placeholder", kind->name, status);
            if (error_out) *error_out = g_strdup_printf(_(kind->msg_exit), status);
        }
        if (stdout_bytes) g_bytes_unref(stdout_bytes);
        g_object_unref(proc);
        return NULL;
    }

    g_object_unref(proc);
    if (!stdout_bytes && error_out) *error_out = g_strdup(_(kind->msg_nodata));
    return stdout_bytes;
}

static gboolean mc3d_load_isolated(const IsolatedKind *kind, const char *helper_path, const guint8 *data, gsize size,
                                   const char *base_dir, MC3DScene *out, int *fail_code, char **error_out,
                                   gboolean *timed_out) {
    mc3d_scene_init(out, kind->format);
    *fail_code = MC3D_ERR_UNREADABLE;
    GBytes *stdout_bytes = isolated_helper_run(kind, helper_path, data, size, base_dir, error_out, timed_out);
    if (!stdout_bytes) return FALSE;

    gsize len = 0;
    const guint8 *p = (const guint8 *)g_bytes_get_data(stdout_bytes, &len);
    MC3DParseResult res;
    mc3d_isolated_parse(p, len, kind->format, kind->max_payload, out, &res);
    gboolean ok = FALSE;
    switch (res.status) {
        case MC3D_PARSE_OK:
            if (res.tex_unit_fixes)
                LOG_WORKER("%s isolated: %u fixes to the texture units of the response", kind->name, res.tex_unit_fixes);
            if (res.anim_fixes)
                LOG_WORKER("%s isolated: %u fixes to the animation tracks of the response", kind->name, res.anim_fixes);

            if (kind->format == MC3D_FORMAT_PRC)
                for (guint32 i = 0; i < out->node_count; i++)
                    if (!out->nodes[i].name[0])
                        g_snprintf(out->nodes[i].name, sizeof(out->nodes[i].name), _("Component %zu"), (size_t)i + 1);
            *fail_code = MC3D_OK;
            ok = TRUE;
            break;
        case MC3D_PARSE_FAILURE:
            *fail_code = res.error_code;

            if (error_out) {
                if (res.error_text) *error_out = helper_reason_translated(res.error_text, res.error_text_len);
                else if (kind->msg_no_reason) *error_out = g_strdup(_(kind->msg_no_reason));
            }
            break;
        case MC3D_PARSE_TOO_SHORT:
            if (error_out) *error_out = g_strdup(_(kind->msg_short));
            break;
        case MC3D_PARSE_TEXTURE_TOO_LARGE:

            if (error_out) *error_out = g_strdup_printf(
                _("the U3D reader process sent a %ux%u texture, over the %ux%u limit"),
                res.texture_width, res.texture_height, MC3D_ISOLATED_MAX_TEXTURE_SIDE, MC3D_ISOLATED_MAX_TEXTURE_SIDE);
            break;
        case MC3D_PARSE_NO_MEMORY:
            if (error_out) *error_out = g_strdup(_("insufficient memory for the extracted mesh"));
            break;
        case MC3D_PARSE_INCONSISTENT:
        default:
            if (error_out) *error_out = g_strdup(_(kind->msg_inconsistent));
            break;
    }
    g_bytes_unref(stdout_bytes);
    return ok;
}

static Pdf3dStrikeTable g_strikes;
static GHashTable *g_doc_timeouts;

static GMutex g_outcome_lock;
static GCond g_outcome_cond;

static GMutex g_license_lock;
static GHashTable *g_license_by_doc;
static GHashTable *g_deferred;
static void (*g_license_request_cb)(int doc_id);

typedef struct {
    int state;
    gboolean requested;
} LicEntry;

static LicEntry *license_entry(int doc_id) {
    if (!g_license_by_doc)
        g_license_by_doc = g_hash_table_new_full(g_direct_hash, g_direct_equal, NULL, g_free);
    LicEntry *e = (LicEntry *)g_hash_table_lookup(g_license_by_doc, GINT_TO_POINTER(doc_id));
    if (!e) {
        e = g_new0(LicEntry, 1);
        e->state = PDF3D_LICENSE_UNKNOWN;
        g_hash_table_insert(g_license_by_doc, GINT_TO_POINTER(doc_id), e);
    }
    return e;
}

static gboolean license_request_idle(gpointer data) {
    int doc_id = GPOINTER_TO_INT(data);
    void (*cb)(int) = g_license_request_cb;
    if (cb) cb(doc_id);
    return G_SOURCE_REMOVE;
}

extern "C" void pdf3d_license_set_request_cb(void (*cb)(int doc_id)) {
    g_mutex_lock(&g_license_lock);
    g_license_request_cb = cb;
    g_mutex_unlock(&g_license_lock);
}

extern "C" void pdf3d_license_set_state(int doc_id, int state) {
    g_mutex_lock(&g_license_lock);
    license_entry(doc_id)->state = state;
    GQueue *q = g_deferred ? (GQueue *)g_hash_table_lookup(g_deferred, GINT_TO_POINTER(doc_id)) : NULL;
    if (q) g_hash_table_steal(g_deferred, GINT_TO_POINTER(doc_id));
    g_mutex_unlock(&g_license_lock);

    if (q) {
        U3DJob *j;
        while ((j = (U3DJob *)g_queue_pop_head(q))) g_async_queue_push(g_u3d_jobs, j);
        g_queue_free(q);
    }
}

static int license_state(int doc_id) {
    g_mutex_lock(&g_license_lock);
    int s = license_entry(doc_id)->state;
    g_mutex_unlock(&g_license_lock);
    return s;
}

static gboolean license_try_defer(U3DJob *job) {
    g_mutex_lock(&g_license_lock);
    LicEntry *e = license_entry(job->doc_id);
    if (e->state != PDF3D_LICENSE_UNKNOWN) {
        g_mutex_unlock(&g_license_lock);
        return FALSE;
    }
    if (!e->requested) {
        e->requested = TRUE;
        if (!g_license_request_cb) {
            e->state = PDF3D_LICENSE_DECLINED;
            g_mutex_unlock(&g_license_lock);
            return FALSE;
        }
        g_idle_add(license_request_idle, GINT_TO_POINTER(job->doc_id));
    }
    if (!g_deferred) g_deferred = g_hash_table_new(g_direct_hash, g_direct_equal);
    GQueue *q = (GQueue *)g_hash_table_lookup(g_deferred, GINT_TO_POINTER(job->doc_id));
    if (!q) {
        q = g_queue_new();
        g_hash_table_insert(g_deferred, GINT_TO_POINTER(job->doc_id), q);
    }
    g_queue_push_tail(q, job);
    g_mutex_unlock(&g_license_lock);
    return TRUE;
}

static void license_free_deferred(void) {
    g_mutex_lock(&g_license_lock);
    if (g_deferred) {
        GHashTableIter it;
        gpointer v;
        g_hash_table_iter_init(&it, g_deferred);
        while (g_hash_table_iter_next(&it, NULL, &v)) {
            GQueue *q = (GQueue *)v;
            U3DJob *j;
            while ((j = (U3DJob *)g_queue_pop_head(q))) u3d_job_free(j);
            g_queue_free(q);
        }
        g_hash_table_remove_all(g_deferred);
    }
    g_mutex_unlock(&g_license_lock);
}

static gboolean mesh_outcome_ensure(const U3DJob *job, SharedStream *s) {
    MeshOutcome *o = &s->out;
    const guint64 fp = pdf3d_fingerprint(s->data, s->size);
    g_mutex_lock(&g_outcome_lock);
    while (o->computing) g_cond_wait(&g_outcome_cond, &g_outcome_lock);
    if (o->done) {
        g_mutex_unlock(&g_outcome_lock);
        return FALSE;
    }
    o->computing = TRUE;
    if (!g_doc_timeouts) g_doc_timeouts = g_hash_table_new(g_direct_hash, g_direct_equal);
    guint32 strikes = pdf3d_strikes_get(&g_strikes, fp, s->size);
    guint32 doc_row = GPOINTER_TO_UINT(g_hash_table_lookup(g_doc_timeouts, GINT_TO_POINTER(job->doc_id)));
    int policy = pdf3d_timeout_policy(strikes, doc_row);
    g_mutex_unlock(&g_outcome_lock);

    if (policy == PDF3D_SKIP_STREAM) {
        o->error = g_strdup_printf(_("reading this 3D model already exceeded the time limit %u times and was not retried"),
                                   strikes);
    } else if (policy == PDF3D_SKIP_DOC) {
        o->error = g_strdup_printf(_("not read: %u 3D models of this document in a row exceeded the time limit"),
                                   doc_row);
    } else if (license_state(job->doc_id) != PDF3D_LICENSE_ACCEPTED) {

        o->error = g_strdup(_("3D modules not enabled: their licence was not accepted"));
    } else if (s->is_prc) {

        o->ok = mc3d_load_isolated(&PRC_ISOLATED, g_prc_helper_path, s->data, s->size, NULL, &o->scene, &o->fail_code,
                                   &o->error, &o->timed_out);
    } else {
        o->ok = mc3d_load_isolated(&U3D_ISOLATED, g_u3d_helper_path, s->data, s->size, job->base_dir, &o->scene,
                                   &o->fail_code, &o->error, &o->timed_out);
    }

    g_mutex_lock(&g_outcome_lock);
    if (policy == PDF3D_RUN) {
        if (o->timed_out) {
            pdf3d_strikes_add(&g_strikes, fp, s->size);
            g_hash_table_insert(g_doc_timeouts, GINT_TO_POINTER(job->doc_id),
                                GUINT_TO_POINTER(GPOINTER_TO_UINT(g_hash_table_lookup(g_doc_timeouts, GINT_TO_POINTER(job->doc_id))) + 1));
        } else {
            pdf3d_strikes_clear(&g_strikes, fp, s->size);
            g_hash_table_remove(g_doc_timeouts, GINT_TO_POINTER(job->doc_id));
        }
    }
    o->done = TRUE;
    o->computing = FALSE;
    g_cond_broadcast(&g_outcome_cond);
    g_mutex_unlock(&g_outcome_lock);
    return TRUE;
}

static gint g_focus_doc = -1;
static gint g_focus_page = 0;

extern "C" void pdf3d_set_focus(int doc_id, int page_no) {
    g_atomic_int_set(&g_focus_doc, doc_id);
    g_atomic_int_set(&g_focus_page, page_no);
}

static gint64 job_urgency(const U3DJob *j) {
    return pdf3d_job_urgency(j->doc_id, j->page_no, g_atomic_int_get(&g_focus_doc), g_atomic_int_get(&g_focus_page));
}

static U3DJob *take_most_urgent(GList **pending) {
    GList *best = *pending;
    for (GList *l = (*pending)->next; l; l = l->next) {
        const U3DJob *a = (const U3DJob *)l->data, *b = (const U3DJob *)best->data;
        gint64 ua = job_urgency(a), ub = job_urgency(b);
        if (ua < ub || (ua == ub && a->queued_us < b->queued_us)) best = l;
    }
    U3DJob *job = (U3DJob *)best->data;
    *pending = g_list_delete_link(*pending, best);
    return job;
}

static GMutex g_slot_lock;
static GCond g_slot_cond;
static int g_slots_busy;

static void u3d_run_job(U3DJob *job) {

    gboolean superseded = FALSE;
    SharedStream *stream = take_job_stream(job, &superseded);
    if (superseded) {
        LOG_WORKER("%s thread: doc=%d page=%d annot=%d superseded by a newer job, skipped",
                   job->is_prc ? "PRC" : "U3D", job->doc_id, job->page_no, job->annot_index);
        shared_stream_release(stream);
        u3d_job_free(job);
        return;
    }

    MeshOutcome missing;
    memset(&missing, 0, sizeof(missing));
    MeshOutcome *outcome = &missing;
    [[maybe_unused]] const gint64 t_start_us = g_get_monotonic_time();
    [[maybe_unused]] gboolean computed_here = FALSE;
    if (stream) {
        computed_here = mesh_outcome_ensure(job, stream);
        outcome = &stream->out;
    } else {
        missing.done = TRUE;
        missing.error = g_strdup(_("the 3D model data is no longer available"));
    }

    const MC3DScene &sc = outcome->scene;
    gboolean ok = outcome->ok;
    const float *positions = NULL;
    const guint32 *indices = NULL;

    const guint8 *colors = NULL;
    guint32 vertex_count = 0, triangle_count = 0;
    const guint32 *point_indices = NULL, *line_indices = NULL;
    guint32 point_count = 0, line_count = 0;
    const float *line_widths = NULL;
    const MC3DNode *mesh_nodes = NULL;
    guint32 mesh_node_count = 0;
    const MC3DView *mesh_views = NULL;
    guint32 mesh_view_count = 0;
    gboolean has_view_rotation = FALSE;
    float view_rotation[9] = {0};
    const float *texcoords = NULL;
    const guint8 *texture_rgba = NULL;
    guint32 texture_width = 0, texture_height = 0;
    const MC3DTexUnit *tex_units = NULL;
    const guint16 *tex_unit_ids = NULL;
    const float *texcoords2 = NULL;
    guint32 tex_unit_count = 0;
    const float *normals = NULL;
    const guint16 *material_ids = NULL;
    const MC3DMaterial *materials = NULL;
    guint32 material_count = 0;
    const MC3DLight *lights = NULL;
    guint32 light_count = 0;

    const MC3DFormatInfo &info = sc.info;
    const float fmt_unit_mm = ok ? sc.unit_mm : 0.0f;
    const gboolean has_light = sc.has_default_light;
    const float light_azimuth = sc.default_light_azimuth, light_elevation = sc.default_light_elevation;

    char *load_error = NULL;
    if (ok) {
        positions = sc.positions; indices = sc.indices; colors = sc.colors;
        vertex_count = sc.vertex_count; triangle_count = sc.triangle_count;
        point_indices = sc.point_indices; point_count = sc.point_count;
        line_indices = sc.line_indices; line_count = sc.line_count;
        line_widths = sc.line_widths;
        mesh_nodes = sc.nodes; mesh_node_count = sc.node_count;
        mesh_views = sc.views; mesh_view_count = sc.view_count;
        has_view_rotation = sc.has_view_rotation;
        if (has_view_rotation) memcpy(view_rotation, sc.view_rotation, sizeof(view_rotation));
        texcoords = sc.texcoords;
        texture_rgba = sc.texture_rgba;
        texture_width = sc.texture_width;
        texture_height = sc.texture_height;
        tex_units = sc.tex_units;
        tex_unit_count = sc.tex_unit_count;
        tex_unit_ids = sc.tex_unit_ids;
        texcoords2 = sc.texcoords2;
        normals = sc.normals;
        if (sc.material_ids && sc.materials) {
            material_ids = sc.material_ids;
            materials = sc.materials;
            material_count = sc.material_count;
        }
        lights = sc.lights;
        light_count = sc.light_count <= ANNOT3D_MAX_LIGHTS ? sc.light_count : ANNOT3D_MAX_LIGHTS;
    } else if (outcome->error) {
        load_error = g_strdup(outcome->error);
    } else if (job->is_prc) {
        if (outcome->fail_code == MC3D_ERR_NO_GEOMETRY)
            load_error = g_strdup(_("the model contains only exact geometry (B-rep) without triangles, and the viewer cannot compute them yet"));
        else if (outcome->fail_code == MC3D_ERR_OUT_OF_MEMORY)

            load_error = g_strdup_printf(
                _("the 3D model is too large: reading it needs more than the %u MiB of memory allowed to the PRC reader"),
                (unsigned)(pdf3d_helper_memory_limit() / PDF3D_MIB));
        else
            load_error = g_strdup(_("the PRC file is corrupt or uses an unsupported structure"));
    }

    if (ok && vertex_count == 0 && (triangle_count || point_count || line_count)) {
        ok = FALSE;
        load_error = g_strdup(_("the 3D model has faces but no vertices"));
    }

    LOG_WORKER("%s thread: doc=%d page=%d annot=%d %s (%u vertices, %u faces)%s%s",
               job->is_prc ? "PRC" : "U3D", job->doc_id, job->page_no, job->annot_index,
               ok ? "extracted" : "failed", vertex_count, triangle_count,
               load_error ? " - " : "", load_error ? load_error : "");

    [[maybe_unused]] const gint64 t_read_done_us = g_get_monotonic_time();
    LOG_WORKER("%s thread: doc=%d page=%d annot=%d times: queue %.0f ms, read %.0f ms%s",
               job->is_prc ? "PRC" : "U3D", job->doc_id, job->page_no, job->annot_index,
               (t_start_us - job->queued_us) / 1000.0, (t_read_done_us - t_start_us) / 1000.0,
               computed_here ? "" : " (result of a stream already read)");

    Result *r = g_new0(Result, 1);
    r->type = RESULT_3D_MESH;
    r->doc_id = job->doc_id;
    r->page_no = job->page_no;
    r->annot_index = job->annot_index;

    r->mesh_fmt_ecma_version = info.u3d_file_version;
    r->mesh_fmt_ecma_declared_size = info.u3d_declared_file_size;
    r->mesh_fmt_has_file_header = info.u3d_has_file_header ? TRUE : FALSE;
    r->mesh_has_light = has_light;
    r->mesh_light_azimuth = light_azimuth;
    r->mesh_light_elevation = light_elevation;

    gboolean copy_failed = FALSE;
    if (ok) {
        r->mesh_positions = (float *)mesh_try_dup(positions, sizeof(float) * 3 * vertex_count, &copy_failed);
        r->mesh_indices = (guint32 *)mesh_try_dup(indices, sizeof(guint32) * 3 * triangle_count, &copy_failed);
        if (colors) {
            r->mesh_colors = (guint8 *)mesh_try_dup(colors, sizeof(guint8) * 3 * vertex_count, &copy_failed);
        } else if (vertex_count) {
            r->mesh_colors = (guint8 *)mesh_try_fill(sizeof(guint8) * 3 * vertex_count, 0xFF, &copy_failed);
        }
        r->mesh_vertex_count = vertex_count;
        r->mesh_triangle_count = triangle_count;
        if (point_count) r->mesh_point_indices = (guint32 *)mesh_try_dup(point_indices, sizeof(guint32) * point_count, &copy_failed);
        r->mesh_point_count = point_count;
        if (line_count) r->mesh_line_indices = (guint32 *)mesh_try_dup(line_indices, sizeof(guint32) * 2 * line_count, &copy_failed);
        r->mesh_line_count = line_count;
        if (line_count && line_widths)
            r->mesh_line_widths = (float *)mesh_try_dup(line_widths, sizeof(float) * line_count, &copy_failed);
    }
    if (ok && copy_failed) {
        mesh_result_drop_buffers(r);
        ok = FALSE;
        g_free(load_error);
        load_error = g_strdup(_("insufficient memory for the extracted mesh"));
        LOG_WORKER("%s thread: doc=%d page=%d annot=%d mesh copy failed (memory)",
                   job->is_prc ? "PRC" : "U3D", job->doc_id, job->page_no, job->annot_index);
    }
    if (ok) {

        size_t bad_prims = mesh_index_guard(r->mesh_indices, triangle_count, 3, vertex_count)
                         + mesh_index_guard(r->mesh_point_indices, point_count, 1, vertex_count)
                         + mesh_index_guard(r->mesh_line_indices, line_count, 2, vertex_count);
        if (bad_prims)
            LOG_WORKER("%s thread: %zu primitives with indices outside the %u vertices, made degenerate",
                       job->is_prc ? "PRC" : "U3D", bad_prims, vertex_count);
        if (mesh_node_count) {
            r->mesh_nodes = (Annot3DNode *)mesh_try_dup(mesh_nodes, sizeof(Annot3DNode) * mesh_node_count, &copy_failed);
            r->mesh_node_count = mesh_node_count;
        }
        if (mesh_view_count) {

            Annot3DView *v = (Annot3DView *)mesh_try_fill(sizeof(Annot3DView) * mesh_view_count, 0, &copy_failed);
            if (v) {
                for (guint32 i = 0; i < mesh_view_count; i++) {
                    memcpy(v[i].name, mesh_views[i].name, sizeof(v[i].name));
                    memcpy(v[i].rotation, mesh_views[i].rotation, sizeof(v[i].rotation));
                    v[i].fov = mesh_views[i].fov;
                    v[i].has_rotation = mesh_views[i].has_rotation ? TRUE : FALSE;

                    const float *p = mesh_views[i].position;
                    if (mesh_views[i].has_camera && std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2])) {
                        memcpy(v[i].position, p, sizeof(v[i].position));
                        v[i].has_position = TRUE;
                    }
                }
            }
            r->mesh_views = v;
            r->mesh_view_count = mesh_view_count;
        }
        if (has_view_rotation) {
            memcpy(r->mesh_view_rotation, view_rotation, sizeof(r->mesh_view_rotation));
            r->mesh_has_view_rotation = TRUE;
        }

        if (texcoords && texture_rgba && texture_width && texture_height && tex_units && tex_unit_ids
            && tex_unit_count) {
            r->mesh_texcoords = (float *)mesh_try_dup(texcoords, sizeof(float) * 2 * vertex_count, &copy_failed);
            r->mesh_texture_rgba = (guint8 *)mesh_try_dup(texture_rgba, (gsize)texture_width * texture_height * 4, &copy_failed);
            r->mesh_texture_width = texture_width;
            r->mesh_texture_height = texture_height;
            r->mesh_tex_units = (Annot3DTexUnit *)mesh_try_dup(tex_units, sizeof(Annot3DTexUnit) * tex_unit_count, &copy_failed);
            r->mesh_tex_unit_count = tex_unit_count;
            r->mesh_tex_unit_ids = (guint16 *)mesh_try_dup(tex_unit_ids, sizeof(guint16) * 2 * vertex_count, &copy_failed);
            if (texcoords2)
                r->mesh_texcoords2 = (float *)mesh_try_dup(texcoords2, sizeof(float) * 2 * vertex_count, &copy_failed);
        }

        if (sc.anim_tracks && sc.anim_keys && sc.anim_track_count && sc.anim_key_count) {
            r->mesh_anim_tracks = (Annot3DAnimTrack *)mesh_try_dup(sc.anim_tracks, sizeof(Annot3DAnimTrack) * sc.anim_track_count, &copy_failed);
            r->mesh_anim_keys = (Annot3DAnimKey *)mesh_try_dup(sc.anim_keys, sizeof(Annot3DAnimKey) * sc.anim_key_count, &copy_failed);
            r->mesh_anim_track_count = sc.anim_track_count;
            r->mesh_anim_key_count = sc.anim_key_count;
        }
        if (normals) r->mesh_normals = (float *)mesh_try_dup(normals, sizeof(float) * 3 * vertex_count, &copy_failed);
        if (material_count) {
            r->mesh_material_ids = (guint16 *)mesh_try_dup(material_ids, sizeof(guint16) * vertex_count, &copy_failed);
            r->mesh_materials = (Annot3DMaterial *)mesh_try_dup(materials, sizeof(Annot3DMaterial) * material_count, &copy_failed);
            r->mesh_material_count = material_count;
        }
        if (light_count) {
            memcpy(r->mesh_lights, lights, sizeof(Annot3DLight) * light_count);
            r->mesh_light_count = light_count;
        }
        r->mesh_fmt_version_minimal = info.prc_minimal_version_for_read;
        r->mesh_fmt_version_authoring = info.prc_authoring_version;
        r->mesh_fmt_file_structure_count = info.prc_file_structure_count;
        r->mesh_fmt_color_count = info.prc_color_count;
        r->mesh_fmt_material_count = info.prc_material_count;
        r->mesh_fmt_style_count = info.prc_style_count;
        r->mesh_fmt_unit_mm = fmt_unit_mm;
        r->mesh_brep_faces_done = info.prc_brep_faces_done;
        r->mesh_brep_faces_failed = info.prc_brep_faces_failed;
        r->mesh_brep_bodies_unavailable = info.prc_brep_bodies_unavailable;

        r->mesh_proprietary_count = info.u3d_proprietary_mesh_count;

        if (copy_failed) {
            mesh_result_drop_buffers(r);
            ok = FALSE;
            load_error = g_strdup(_("insufficient memory for the extracted mesh"));
            LOG_WORKER("%s thread: doc=%d page=%d annot=%d mesh copy failed (memory)",
                       job->is_prc ? "PRC" : "U3D", job->doc_id, job->page_no, job->annot_index);
        }
    }
    if (!ok) {
        r->mesh_error = load_error ? load_error : g_strdup(_("mesh extraction failed"));
    }
    LOG_WORKER("%s thread: doc=%d page=%d annot=%d copies for the UI %.0f ms",
               job->is_prc ? "PRC" : "U3D", job->doc_id, job->page_no, job->annot_index,
               (g_get_monotonic_time() - t_read_done_us) / 1000.0);
    post_result(r);

    shared_stream_release(stream);
    g_free(missing.error);
}

static void u3d_pool_run(gpointer data, gpointer) {
    u3d_run_job((U3DJob *)data);
    g_mutex_lock(&g_slot_lock);
    g_slots_busy--;
    g_cond_broadcast(&g_slot_cond);
    g_mutex_unlock(&g_slot_lock);
}

gpointer u3d_worker_main(gpointer user_data) {
    GAsyncQueue *jobs = (GAsyncQueue *)user_data;

    const int nthreads = pdf3d_reader_threads(g_get_num_processors());
    GThreadPool *pool = g_thread_pool_new(u3d_pool_run, NULL, nthreads, FALSE, NULL);
    GList *pending = NULL;
    gboolean quit = FALSE;

    LOG_WORKER("U3D thread started (%d reader threads)", nthreads);
    while (!quit) {
        if (!pending) {
            U3DJob *first = (U3DJob *)g_async_queue_pop(jobs);
            pending = g_list_append(pending, first);
        }
        while (U3DJob *more = (U3DJob *)g_async_queue_try_pop(jobs)) pending = g_list_append(pending, more);

        for (GList *l = pending; l; l = l->next) {
            if (((U3DJob *)l->data)->quit) {
                LOG_WORKER("U3D thread: QUIT job received, exiting");
                quit = TRUE;
                break;
            }
        }
        if (quit) break;

        for (GList *l = pending; l;) {
            GList *next = l->next;
            if (license_try_defer((U3DJob *)l->data)) pending = g_list_delete_link(pending, l);
            l = next;
        }
        if (!pending) continue;

        g_mutex_lock(&g_slot_lock);
        while (g_slots_busy >= nthreads) g_cond_wait(&g_slot_cond, &g_slot_lock);
        g_mutex_unlock(&g_slot_lock);

        U3DJob *job = take_most_urgent(&pending);
        g_mutex_lock(&g_slot_lock);
        g_slots_busy++;
        g_mutex_unlock(&g_slot_lock);
        g_thread_pool_push(pool, job, NULL);
    }

    for (GList *l = pending; l; l = l->next) u3d_job_free((U3DJob *)l->data);
    g_list_free(pending);
    license_free_deferred();
    g_thread_pool_free(pool, FALSE, TRUE);

    LOG_WORKER("U3D thread exiting");
    return NULL;
}
