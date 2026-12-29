#include "pdf3d_views.h"
#include "../render3d/pdf3d_view_math.h"

#include <glib.h>
#include <math.h>
#include <string.h>

static void copy_text(fz_context *ctx, pdf_obj *o, char *dst, size_t n) {
    dst[0] = '\0';
    if (!pdf_is_string(ctx, o)) return;
    const char *s = pdf_to_text_string(ctx, o);
    if (!s) return;
    size_t len = strlen(s);
    if (len >= n) {
        len = n - 1;
        while (len > 0 && ((unsigned char)s[len] & 0xC0) == 0x80) len--;
    }
    memcpy(dst, s, len);
    dst[len] = '\0';
    if (!g_utf8_validate(dst, -1, NULL)) {
        char *fixed = g_utf8_make_valid(dst, -1);
        g_strlcpy(dst, fixed, n);

        size_t l = strlen(dst);
        if (l == n - 1) {
            while (l > 0 && ((unsigned char)dst[l] & 0xC0) == 0x80) l--;
            if (l > 0 && ((unsigned char)dst[l] & 0x80)) dst[l] = '\0';
        }
        g_free(fixed);
    }
}

static gboolean get_number(fz_context *ctx, pdf_obj *o, double *out) {
    if (!pdf_is_number(ctx, o)) return FALSE;
    double v = pdf_to_real(ctx, o);
    if (!pdf3d_finite(v)) return FALSE;
    *out = v;
    return TRUE;
}

static const char *get_name(fz_context *ctx, pdf_obj *o) {
    return pdf_is_name(ctx, o) ? pdf_to_name(ctx, o) : NULL;
}

static int binding_from_name(const char *s) {
    if (!s) return PDF3D_BIND_MIN;
    if (strcmp(s, "W") == 0) return PDF3D_BIND_W;
    if (strcmp(s, "H") == 0) return PDF3D_BIND_H;
    if (strcmp(s, "Max") == 0) return PDF3D_BIND_MAX;
    return PDF3D_BIND_MIN;
}

static void read_projection(fz_context *ctx, pdf_obj *p, Annot3DPdfView *v) {
    if (!pdf_is_dict(ctx, p)) return;
    const char *sub = get_name(ctx, pdf_dict_gets(ctx, p, "Subtype"));
    if (!sub) return;
    double d;
    if (strcmp(sub, "P") == 0) {

        if (!get_number(ctx, pdf_dict_gets(ctx, p, "FOV"), &d) || !(d > 0.01 && d < 179.0)) return;
        v->projection = PDF3D_PROJ_PERSPECTIVE;
        v->fov = (float)(d * G_PI / 180.0);
        v->binding = (guint8)binding_from_name(get_name(ctx, pdf_dict_gets(ctx, p, "PS")));
    } else if (strcmp(sub, "O") == 0) {
        pdf_obj *os = pdf_dict_gets(ctx, p, "OS");
        d = 1.0;
        if (os && (!get_number(ctx, os, &d) || !(d > 1e-30))) return;
        v->projection = PDF3D_PROJ_ORTHO;
        v->ortho_scale = (float)d;

        const char *ob = get_name(ctx, pdf_dict_gets(ctx, p, "OB"));
        v->binding = !ob || strcmp(ob, "Absolute") == 0 ? (guint8)PDF3D_BIND_ABSOLUTE : (guint8)binding_from_name(ob);
    }
}

static void read_background(fz_context *ctx, pdf_obj *bg, Annot3DPdfView *v) {
    if (!pdf_is_dict(ctx, bg)) return;
    const char *sub = get_name(ctx, pdf_dict_gets(ctx, bg, "Subtype"));
    if (sub && strcmp(sub, "SC") != 0) return;
    const char *cs = get_name(ctx, pdf_dict_gets(ctx, bg, "CS"));
    if (cs && strcmp(cs, "DeviceRGB") != 0) return;
    float c[3] = { 1.0f, 1.0f, 1.0f };
    pdf_obj *arr = pdf_dict_gets(ctx, bg, "C");
    if (arr) {
        if (!pdf_is_array(ctx, arr) || pdf_array_len(ctx, arr) < 3) return;
        for (int k = 0; k < 3; k++) {
            double d;
            if (!get_number(ctx, pdf_array_get(ctx, arr, k), &d)) return;
            c[k] = (float)CLAMP(d, 0.0, 1.0);
        }
    }
    v->has_bg = TRUE;
    memcpy(v->bg, c, sizeof(c));
}

static void read_nodes(fz_context *ctx, pdf_obj *na, Annot3DPdfView *v, GArray *nodes) {
    v->na_start = nodes->len;
    if (!pdf_is_array(ctx, na)) return;
    int n = pdf_array_len(ctx, na);
    for (int i = 0; i < n && v->na_count < PDF3D_MAX_NODES_PER_VIEW && nodes->len < PDF3D_MAX_NODES_TOTAL; i++) {
        pdf_obj *nd = pdf_array_get(ctx, na, i);
        if (!pdf_is_dict(ctx, nd)) continue;
        Annot3DPdfNodeState st;
        memset(&st, 0, sizeof(st));
        copy_text(ctx, pdf_dict_gets(ctx, nd, "N"), st.name, sizeof(st.name));
        if (!st.name[0]) continue;
        pdf_obj *vis = pdf_dict_gets(ctx, nd, "V");
        st.visible = pdf_is_bool(ctx, vis) ? (pdf_to_bool(ctx, vis) ? 1 : 0) : -1;
        double d;
        st.opacity = get_number(ctx, pdf_dict_gets(ctx, nd, "O"), &d) ? (float)CLAMP(d, 0.0, 1.0) : -1.0f;
        if (st.visible < 0 && st.opacity < 0.0f) continue;
        g_array_append_val(nodes, st);
        v->na_count++;
    }
}

static gboolean read_view(fz_context *ctx, pdf_obj *dict, Annot3DPdfView *v, GArray *nodes, char **in_name) {
    *in_name = NULL;
    if (!pdf_is_dict(ctx, dict)) return FALSE;
    memset(v, 0, sizeof(*v));
    v->render_mode = -1;
    v->lighting = -1;

    char in_buf[128];
    copy_text(ctx, pdf_dict_gets(ctx, dict, "IN"), in_buf, sizeof(in_buf));
    copy_text(ctx, pdf_dict_gets(ctx, dict, "XN"), v->name, sizeof(v->name));
    if (!v->name[0]) g_strlcpy(v->name, in_buf, sizeof(v->name));
    if (in_buf[0]) *in_name = g_strdup(in_buf);

    const char *ms = get_name(ctx, pdf_dict_gets(ctx, dict, "MS"));
    if (ms && strcmp(ms, "M") == 0) {
        pdf_obj *m = pdf_dict_gets(ctx, dict, "C2W");
        double raw[12];
        gboolean ok = pdf_is_array(ctx, m) && pdf_array_len(ctx, m) == 12;
        for (int k = 0; ok && k < 12; k++) ok = get_number(ctx, pdf_array_get(ctx, m, k), &raw[k]);

        if (ok && pdf3d_c2w_sanitize(raw, v->c2w)) {
            v->ms = PDF3D_MS_M;
            v->has_c2w = TRUE;
            double co;
            if (get_number(ctx, pdf_dict_gets(ctx, dict, "CO"), &co) && co > 0.0) v->co = (float)co;
        }
    } else if (ms && strcmp(ms, "U3D") == 0) {
        v->ms = PDF3D_MS_U3D;

        pdf_obj *path = pdf_dict_gets(ctx, dict, "U3DPath");
        if (pdf_is_array(ctx, path) && pdf_array_len(ctx, path) > 0)
            path = pdf_array_get(ctx, path, pdf_array_len(ctx, path) - 1);
        copy_text(ctx, path, v->u3d_path, sizeof(v->u3d_path));
    }

    read_projection(ctx, pdf_dict_gets(ctx, dict, "P"), v);
    read_background(ctx, pdf_dict_gets(ctx, dict, "BG"), v);

    pdf_obj *rm = pdf_dict_gets(ctx, dict, "RM");
    if (pdf_is_dict(ctx, rm)) v->render_mode = (gint8)pdf3d_render_mode_from_name(get_name(ctx, pdf_dict_gets(ctx, rm, "Subtype")));
    pdf_obj *ls = pdf_dict_gets(ctx, dict, "LS");
    if (pdf_is_dict(ctx, ls)) v->lighting = (gint8)pdf3d_lighting_from_name(get_name(ctx, pdf_dict_gets(ctx, ls, "Subtype")));

    read_nodes(ctx, pdf_dict_gets(ctx, dict, "NA"), v, nodes);
    return TRUE;
}

static int resolve_view_ref(fz_context *ctx, pdf_obj *ref, GArray *views, GArray *nodes,
                            GPtrArray *in_names, const int *va_map, int va_len) {
    if (!ref) return -1;
    if (pdf_is_int(ctx, ref)) {
        int i = pdf_to_int(ctx, ref);
        return (i >= 0 && i < va_len) ? va_map[i] : -1;
    }
    if (pdf_is_string(ctx, ref)) {
        char want[128];
        copy_text(ctx, ref, want, sizeof(want));
        for (guint i = 0; i < in_names->len; i++) {
            const char *s = (const char *)g_ptr_array_index(in_names, i);
            if (s && strcmp(s, want) == 0) return (int)i;
        }
        return -1;
    }
    const char *nm = get_name(ctx, ref);
    if (nm) {

        int first = -1, last = -1;
        for (int i = 0; i < va_len; i++) {
            if (va_map[i] < 0) continue;
            if (first < 0) first = va_map[i];
            last = va_map[i];
        }
        if (strcmp(nm, "F") == 0) return first;
        if (strcmp(nm, "L") == 0) return last;
        return -1;
    }
    if (pdf_is_dict(ctx, ref) && views->len < PDF3D_MAX_VIEWS) {
        Annot3DPdfView v;
        char *in_name = NULL;
        if (read_view(ctx, ref, &v, nodes, &in_name)) {
            g_array_append_val(views, v);
            g_ptr_array_add(in_names, in_name);
            return (int)views->len - 1;
        }
    }
    return -1;
}

static void resolve_absolute_scale(Annot3DPdfView *v, double short_side_pt) {
    if (v->projection != PDF3D_PROJ_ORTHO || v->binding != PDF3D_BIND_ABSOLUTE) return;
    v->binding = PDF3D_BIND_MIN;
    if (short_side_pt > 0.0 && pdf3d_finite(short_side_pt)) v->ortho_scale = (float)(v->ortho_scale / short_side_pt);
    else v->projection = PDF3D_PROJ_NONE;
}

static gboolean ident_char(char c) {
    return g_ascii_isalnum(c) || c == '_' || c == '$';
}

double pdf3d_parse_delta_time(const char *text, size_t len) {
    static const char key[] = "deltaTime";
    const size_t klen = sizeof(key) - 1;
    if (!text) return PDF3D_FRAME_DT_DEFAULT;
    if (len > PDF3D_SCRIPT_READ_MAX) len = PDF3D_SCRIPT_READ_MAX;
    for (size_t i = 0; i + klen <= len; i++) {
        if (memcmp(text + i, key, klen) != 0) continue;
        if (i > 0 && ident_char(text[i - 1])) continue;
        size_t j = i + klen;
        while (j < len && (text[j] == ' ' || text[j] == '	')) j++;
        if (j >= len || text[j] != '=' || (j + 1 < len && text[j + 1] == '=')) continue;
        j++;
        while (j < len && (text[j] == ' ' || text[j] == '	')) j++;
        char num[32];
        size_t n = 0;
        while (j < len && n < sizeof(num) - 1 &&
               (g_ascii_isdigit(text[j]) || text[j] == '.' || text[j] == '-' || text[j] == '+' ||
                text[j] == 'e' || text[j] == 'E'))
            num[n++] = text[j++];
        num[n] = '\0';
        char *end = NULL;
        double d = g_ascii_strtod(num, &end);
        if (n > 0 && end && *end == '\0' && pdf3d_finite(d) && d >= 0.001 && d <= 10.0) return d;
        return PDF3D_FRAME_DT_DEFAULT;
    }
    return PDF3D_FRAME_DT_DEFAULT;
}

static double read_frame_dt(fz_context *ctx, pdf_obj *dd) {
    fz_buffer *volatile buf = NULL;
    double dt = PDF3D_FRAME_DT_DEFAULT;
    fz_try(ctx) {
        pdf_obj *oi = pdf_is_stream(ctx, dd) ? pdf_dict_gets(ctx, dd, "OnInstantiate") : NULL;
        if (oi && pdf_is_stream(ctx, oi)) {
            buf = pdf_load_stream(ctx, oi);
            unsigned char *data = NULL;
            size_t n = fz_buffer_storage(ctx, buf, &data);
            if (data) dt = pdf3d_parse_delta_time((const char *)data, n);
        }
    }
    fz_always(ctx) {
        fz_drop_buffer(ctx, buf);
    }
    fz_catch(ctx) {
        dt = PDF3D_FRAME_DT_DEFAULT;
    }
    return dt;
}

void pdf3d_read_views(fz_context *ctx, pdf_obj *annot, Annot3DInfo *info) {
    info->frame_dt = (float)PDF3D_FRAME_DT_DEFAULT;
    info->pdf_views = NULL;
    info->pdf_view_count = 0;
    info->pdf_view_nodes = NULL;
    info->pdf_view_node_count = 0;
    info->pdf_default_view = -1;

    GArray *views = g_array_new(FALSE, TRUE, sizeof(Annot3DPdfView));
    GArray *nodes = g_array_new(FALSE, TRUE, sizeof(Annot3DPdfNodeState));
    GPtrArray *in_names = g_ptr_array_new_with_free_func(g_free);

    int *volatile va_map = NULL;
    volatile int va_len = 0;
    volatile int def = -1;

    fz_try(ctx) {
        pdf_obj *dd = pdf_dict_gets(ctx, annot, "3DD");
        info->frame_dt = (float)read_frame_dt(ctx, dd);
        pdf_obj *va = pdf_is_stream(ctx, dd) ? pdf_dict_gets(ctx, dd, "VA") : NULL;

        pdf_obj *rm_views = pdf_dict_getp(ctx, annot, "RichMediaContent/Views");
        if (!va && pdf_is_array(ctx, rm_views)) va = rm_views;
        if (pdf_is_array(ctx, va)) {
            va_len = pdf_array_len(ctx, va);
            if (va_len > PDF3D_MAX_VIEWS) va_len = PDF3D_MAX_VIEWS;
            va_map = g_new(int, va_len > 0 ? va_len : 1);
            for (int i = 0; i < va_len; i++) {
                Annot3DPdfView v;
                char *in_name = NULL;
                va_map[i] = -1;
                if (read_view(ctx, pdf_array_get(ctx, va, i), &v, nodes, &in_name)) {
                    g_array_append_val(views, v);
                    g_ptr_array_add(in_names, in_name);
                    va_map[i] = (int)views->len - 1;
                }
            }
        }

        pdf_obj *v3 = pdf_dict_gets(ctx, annot, "3DV");
        const char *v3name = get_name(ctx, v3);
        if (v3 && !(v3name && strcmp(v3name, "D") == 0))
            def = resolve_view_ref(ctx, v3, views, nodes, in_names, va_map, va_len);
        if (def < 0 && pdf_is_stream(ctx, dd))
            def = resolve_view_ref(ctx, pdf_dict_gets(ctx, dd, "DV"), views, nodes, in_names, va_map, va_len);

        pdf_obj *rm_act = pdf_dict_getp(ctx, annot, "RichMediaSettings/Activation/View");
        if (def < 0 && rm_act && pdf_is_dict(ctx, rm_act) && va == rm_views) {
            for (int i = 0; i < va_len; i++)
                if (va_map[i] >= 0 && pdf_objcmp_resolve(ctx, pdf_array_get(ctx, va, i), rm_act) == 0) def = va_map[i];
        }
        if (def < 0 && views->len > 0) def = 0;

        fz_rect rect = pdf_dict_get_rect(ctx, annot, PDF_NAME(Rect));
        double rw = fabs((double)rect.x1 - rect.x0), rh = fabs((double)rect.y1 - rect.y0);
        for (guint i = 0; i < views->len; i++)
            resolve_absolute_scale(&g_array_index(views, Annot3DPdfView, i), rw < rh ? rw : rh);
    }
    fz_catch(ctx) {

        g_array_set_size(views, 0);
        g_array_set_size(nodes, 0);
        def = -1;
    }

    g_free(va_map);
    g_ptr_array_free(in_names, TRUE);
    if (views->len > 0) {
        info->pdf_view_count = views->len;
        info->pdf_views = (Annot3DPdfView *)g_array_free(views, FALSE);
        info->pdf_default_view = def;
    } else {
        g_array_free(views, TRUE);
    }

    if (nodes->len > 0 && info->pdf_views) {
        info->pdf_view_node_count = nodes->len;
        info->pdf_view_nodes = (Annot3DPdfNodeState *)g_array_free(nodes, FALSE);
    } else {
        g_array_free(nodes, TRUE);
    }
}
