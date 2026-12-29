#include "exif_reader.h"

#include <glib/gi18n.h>
#include <string.h>

typedef struct {
    const guint8 *base;
    gsize size;
    gboolean little_endian;
} ExifCtx;

static guint16 exif_u16(const ExifCtx *ex, guint32 off) {
    if ((guint64)off + 2 > ex->size) return 0;
    const guint8 *p = ex->base + off;
    return ex->little_endian ? (guint16)(p[0] | (p[1] << 8)) : (guint16)((p[0] << 8) | p[1]);
}

static guint32 exif_u32(const ExifCtx *ex, guint32 off) {
    if ((guint64)off + 4 > ex->size) return 0;
    const guint8 *p = ex->base + off;
    return ex->little_endian
        ? (guint32)(p[0] | (p[1] << 8) | (p[2] << 16) | ((guint32)p[3] << 24))
        : (guint32)(((guint32)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]);
}

typedef struct {
    guint16 tag;
    guint16 type;
    guint32 count;
    guint32 value_off;
} ExifEntry;

static guint32 exif_type_size(guint16 type) {
    switch (type) {
        case 1: case 2: case 6: case 7: return 1;
        case 3: case 8: return 2;
        case 4: case 9: return 4;
        case 5: case 10: return 8;
        default: return 0;
    }
}

static const guint8 *exif_entry_data_ptr(const ExifCtx *ex, const ExifEntry *e, guint32 *out_len) {
    *out_len = 0;
    guint32 comp_size = exif_type_size(e->type);
    if (comp_size == 0 || e->count == 0) return NULL;
    guint64 total = (guint64)comp_size * e->count;
    guint32 off = (total <= 4) ? e->value_off : exif_u32(ex, e->value_off);
    if ((guint64)off + total > ex->size) return NULL;
    *out_len = (guint32)total;
    return ex->base + off;
}

static char *exif_entry_ascii(const ExifCtx *ex, const ExifEntry *e) {
    guint32 len = 0;
    const guint8 *p = exif_entry_data_ptr(ex, e, &len);
    if (!p || len == 0) return NULL;
    guint32 n = 0;
    while (n < len && p[n] != 0) n++;
    if (n == 0) return NULL;
    char *s = g_strndup((const char *)p, n);
    g_strchomp(s);
    if (!s[0]) { g_free(s); return NULL; }
    return s;
}

static gboolean exif_entry_uint(const ExifCtx *ex, const ExifEntry *e, guint32 *out) {
    if (e->type == 3 && e->count >= 1) { *out = exif_u16(ex, e->value_off); return TRUE; }
    if (e->type == 4 && e->count >= 1) { *out = exif_u32(ex, e->value_off); return TRUE; }
    return FALSE;
}

static gboolean exif_entry_rational(const ExifCtx *ex, const ExifEntry *e, guint32 index, double *out) {
    if (e->type != 5 && e->type != 10) return FALSE;
    guint32 len = 0;
    const guint8 *p = exif_entry_data_ptr(ex, e, &len);
    if (!p) return FALSE;
    guint32 rel = index * 8;
    if ((guint64)rel + 8 > len) return FALSE;
    guint32 base_off = (guint32)(p - ex->base) + rel;
    guint32 num_bits = exif_u32(ex, base_off);
    guint32 den_bits = exif_u32(ex, base_off + 4);
    if (e->type == 10) {
        gint32 num = (gint32)num_bits, den = (gint32)den_bits;
        if (den == 0) return FALSE;
        *out = (double)num / (double)den;
    } else {
        if (den_bits == 0) return FALSE;
        *out = (double)num_bits / (double)den_bits;
    }
    return TRUE;
}

static GArray *exif_read_ifd(const ExifCtx *ex, guint32 ifd_offset) {
    guint16 count = exif_u16(ex, ifd_offset);
    if (count == 0 || (guint64)ifd_offset + 2 + (guint64)count * 12 > ex->size) return NULL;
    GArray *entries = g_array_sized_new(FALSE, FALSE, sizeof(ExifEntry), count);
    for (guint16 i = 0; i < count; i++) {
        guint32 eoff = ifd_offset + 2 + (guint32)i * 12;
        ExifEntry e;
        e.tag = exif_u16(ex, eoff);
        e.type = exif_u16(ex, eoff + 2);
        e.count = exif_u32(ex, eoff + 4);
        e.value_off = eoff + 8;
        g_array_append_val(entries, e);
    }
    return entries;
}

static void append_kv(GPtrArray *labels, GPtrArray *values, const char *label, char *value_owned) {
    if (!value_owned) return;
    g_ptr_array_add(labels, g_strdup(label));
    g_ptr_array_add(values, value_owned);
}

#define EXIF_GENERIC_MAX_ITEMS 16
static char *exif_entry_generic_value(const ExifCtx *ex, const ExifEntry *e) {
    if (e->type == 2) {
        char *s = exif_entry_ascii(ex, e);
        return s ? s : g_strdup(_("(empty)"));
    }
    if (e->type == 5 || e->type == 10) {
        guint32 n = MIN(e->count, EXIF_GENERIC_MAX_ITEMS);
        GString *s = g_string_new(NULL);
        for (guint32 i = 0; i < n; i++) {
            double v;
            if (i > 0) g_string_append(s, ", ");
            if (exif_entry_rational(ex, e, i, &v)) g_string_append_printf(s, "%g", v);
            else g_string_append(s, "?");
        }
        if (e->count > n) g_string_append_printf(s, _(", … (%u values total)"), e->count);
        return g_string_free(s, FALSE);
    }
    guint32 comp = exif_type_size(e->type);
    if (comp > 0 && comp <= 4 && e->type != 7) {
        guint32 len = 0;
        const guint8 *p = exif_entry_data_ptr(ex, e, &len);
        if (!p) return g_strdup("?");
        guint32 base_off = (guint32)(p - ex->base);
        guint32 n = MIN(e->count, EXIF_GENERIC_MAX_ITEMS);
        GString *s = g_string_new(NULL);
        for (guint32 i = 0; i < n; i++) {
            guint32 off = base_off + i * comp;
            if (i > 0) g_string_append(s, ", ");
            if (comp == 1) g_string_append_printf(s, "%u", (unsigned)ex->base[off]);
            else if (comp == 2) g_string_append_printf(s, "%u", exif_u16(ex, off));
            else g_string_append_printf(s, "%u", exif_u32(ex, off));
        }
        if (e->count > n) g_string_append_printf(s, _(", … (%u values total)"), e->count);
        return g_string_free(s, FALSE);
    }

    guint32 len = 0;
    const guint8 *p = exif_entry_data_ptr(ex, e, &len);
    if (!p || len == 0) return g_strdup(_("(empty)"));
    guint32 show = MIN(len, 24);
    GString *s = g_string_new(NULL);
    for (guint32 i = 0; i < show; i++) g_string_append_printf(s, "%02X ", p[i]);
    if (len > show) g_string_append_printf(s, _("… (%u bytes total)"), len);
    return g_string_free(s, FALSE);
}

static const char *exif_orientation_name(guint32 v) {
    switch (v) {
        case 1: return _("Normal");
        case 2: return _("Flipped horizontally");
        case 3: return _("Rotated 180°");
        case 4: return _("Flipped vertically");
        case 5: return _("Flipped and rotated 90° (counter-clockwise)");
        case 6: return _("Rotated 90° (clockwise)");
        case 7: return _("Flipped and rotated 90° (clockwise)");
        case 8: return _("Rotated 90° (counter-clockwise)");
        default: return NULL;
    }
}

static char *format_exposure_time(double v) {
    if (v <= 0) return NULL;
    if (v < 1.0) {
        double denom = 1.0 / v;
        return g_strdup_printf("1/%.0f s", denom);
    }
    return g_strdup_printf("%.1f s", v);
}

static void parse_exif_subifd(const ExifCtx *ex, GArray *sub, GPtrArray *labels, GPtrArray *values) {
    for (guint i = 0; i < sub->len; i++) {
        ExifEntry *e = &g_array_index(sub, ExifEntry, i);
        switch (e->tag) {
            case 0x9003: append_kv(labels, values, _("Original capture date"), exif_entry_ascii(ex, e)); break;
            case 0x9004: append_kv(labels, values, _("Digitization date"), exif_entry_ascii(ex, e)); break;
            case 0x829A: { double v; if (exif_entry_rational(ex, e, 0, &v)) append_kv(labels, values, _("Exposure time"), format_exposure_time(v)); break; }
            case 0x829D: { double v; if (exif_entry_rational(ex, e, 0, &v)) append_kv(labels, values, _("Aperture (f-number)"), g_strdup_printf("f/%.1f", v)); break; }
            case 0x8827: { guint32 v; if (exif_entry_uint(ex, e, &v)) append_kv(labels, values, _("ISO sensitivity"), g_strdup_printf("ISO %u", v)); break; }
            case 0x920A: { double v; if (exif_entry_rational(ex, e, 0, &v)) append_kv(labels, values, _("Focal length"), g_strdup_printf("%.1f mm", v)); break; }
            case 0xA405: { guint32 v; if (exif_entry_uint(ex, e, &v)) append_kv(labels, values, _("35mm equivalent focal length"), g_strdup_printf("%u mm", v)); break; }
            case 0x9209: { guint32 v; if (exif_entry_uint(ex, e, &v)) append_kv(labels, values, _("Flash"), g_strdup(v & 1 ? _("Fired") : _("Not fired"))); break; }
            case 0x9207: { guint32 v; if (exif_entry_uint(ex, e, &v)) {
                static const char *const names[] = { N_("Unknown"), N_("Average"), N_("Center-weighted average"), N_("Spot"),
                    N_("Multi-spot"), N_("Multi-zone"), N_("Partial") };
                append_kv(labels, values, _("Metering mode"), g_strdup(v < G_N_ELEMENTS(names) ? _(names[v]) : _("Other")));
                } break; }
            case 0xA002: { guint32 v; if (exif_entry_uint(ex, e, &v)) append_kv(labels, values, _("Width (EXIF)"), g_strdup_printf("%u px", v)); break; }
            case 0xA003: { guint32 v; if (exif_entry_uint(ex, e, &v)) append_kv(labels, values, _("Height (EXIF)"), g_strdup_printf("%u px", v)); break; }
            case 0xA434: append_kv(labels, values, _("Lens"), exif_entry_ascii(ex, e)); break;

            default:
                g_ptr_array_add(labels, g_strdup_printf(_("EXIF tag 0x%04X"), e->tag));
                g_ptr_array_add(values, exif_entry_generic_value(ex, e));
                break;
        }
    }
}

static gboolean exif_gps_dms_to_decimal(const ExifCtx *ex, const ExifEntry *e, double *out) {
    double deg = 0, min = 0, sec = 0;
    if (!exif_entry_rational(ex, e, 0, &deg)) return FALSE;
    if (!exif_entry_rational(ex, e, 1, &min)) return FALSE;
    if (!exif_entry_rational(ex, e, 2, &sec)) return FALSE;
    *out = deg + min / 60.0 + sec / 3600.0;
    return TRUE;
}

static void parse_gps_ifd(const ExifCtx *ex, GArray *gps, GPtrArray *labels, GPtrArray *values) {
    char *lat_ref = NULL, *lon_ref = NULL;
    gboolean have_lat = FALSE, have_lon = FALSE;
    double lat = 0, lon = 0;
    for (guint i = 0; i < gps->len; i++) {
        ExifEntry *e = &g_array_index(gps, ExifEntry, i);
        switch (e->tag) {
            case 0x0001: lat_ref = exif_entry_ascii(ex, e); break;
            case 0x0002: have_lat = exif_gps_dms_to_decimal(ex, e, &lat); break;
            case 0x0003: lon_ref = exif_entry_ascii(ex, e); break;
            case 0x0004: have_lon = exif_gps_dms_to_decimal(ex, e, &lon); break;
            case 0x0006: {
                double alt;
                if (exif_entry_rational(ex, e, 0, &alt))
                    append_kv(labels, values, _("GPS altitude"), g_strdup_printf("%.1f m", alt));
                break;
            }

            default:
                g_ptr_array_add(labels, g_strdup_printf(_("GPS tag 0x%04X"), e->tag));
                g_ptr_array_add(values, exif_entry_generic_value(ex, e));
                break;
        }
    }
    if (have_lat && lat_ref && (lat_ref[0] == 'S' || lat_ref[0] == 's')) lat = -lat;
    if (have_lon && lon_ref && (lon_ref[0] == 'W' || lon_ref[0] == 'w')) lon = -lon;
    if (have_lat && have_lon) {
        append_kv(labels, values, _("GPS position"), g_strdup_printf("%.6f, %.6f", lat, lon));
    }
    g_free(lat_ref);
    g_free(lon_ref);
}

gboolean exif_parse_jpeg(const guint8 *data, gsize size, GPtrArray *labels, GPtrArray *values) {
    if (!data || size < 4 || data[0] != 0xFF || data[1] != 0xD8) return FALSE;

    const guint8 *tiff_base = NULL;
    gsize tiff_size = 0;
    gsize pos = 2;
    while (pos + 4 <= size) {
        if (data[pos] != 0xFF) { pos++; continue; }
        guint8 marker = data[pos + 1];
        if (marker == 0xFF) { pos++; continue; }
        if (marker == 0x01 || (marker >= 0xD0 && marker <= 0xD9)) { pos += 2; continue; }
        if (pos + 4 > size) break;
        guint16 seg_len = (guint16)((data[pos + 2] << 8) | data[pos + 3]);
        if (seg_len < 2 || pos + 2 + seg_len > size) break;
        if (marker == 0xE1 && seg_len >= 8 && memcmp(data + pos + 4, "Exif\0\0", 6) == 0) {
            tiff_base = data + pos + 4 + 6;
            tiff_size = seg_len - 2 - 6;
            break;
        }
        if (marker == 0xDA) break;
        pos += 2 + seg_len;
    }
    if (!tiff_base || tiff_size < 8) return FALSE;

    ExifCtx ex;
    ex.base = tiff_base;
    ex.size = tiff_size;
    if (memcmp(tiff_base, "II", 2) == 0) ex.little_endian = TRUE;
    else if (memcmp(tiff_base, "MM", 2) == 0) ex.little_endian = FALSE;
    else return FALSE;

    if (exif_u16(&ex, 2) != 42) return FALSE;
    guint32 ifd0_offset = exif_u32(&ex, 4);
    if (ifd0_offset == 0) return FALSE;

    GArray *ifd0 = exif_read_ifd(&ex, ifd0_offset);
    if (!ifd0) return FALSE;

    gsize rows_before = labels->len;
    guint32 exif_ifd_offset = 0, gps_ifd_offset = 0;
    for (guint i = 0; i < ifd0->len; i++) {
        ExifEntry *e = &g_array_index(ifd0, ExifEntry, i);
        switch (e->tag) {
            case 0x010F: append_kv(labels, values, _("Camera manufacturer"), exif_entry_ascii(&ex, e)); break;
            case 0x0110: append_kv(labels, values, _("Camera model"), exif_entry_ascii(&ex, e)); break;
            case 0x0131: append_kv(labels, values, _("Software"), exif_entry_ascii(&ex, e)); break;
            case 0x0132: append_kv(labels, values, _("Date and time"), exif_entry_ascii(&ex, e)); break;
            case 0x0112: { guint32 v; if (exif_entry_uint(&ex, e, &v)) {
                const char *name = exif_orientation_name(v);
                append_kv(labels, values, _("Orientation"), name ? g_strdup(name) : g_strdup_printf(_("Unknown (%u)"), v));
                } break; }

            case 0x8769: exif_entry_uint(&ex, e, &exif_ifd_offset); break;
            case 0x8825: exif_entry_uint(&ex, e, &gps_ifd_offset); break;

            default:
                g_ptr_array_add(labels, g_strdup_printf(_("IFD0 tag 0x%04X"), e->tag));
                g_ptr_array_add(values, exif_entry_generic_value(&ex, e));
                break;
        }
    }

    guint32 ifd1_offset = exif_u32(&ex, ifd0_offset + 2 + (guint32)ifd0->len * 12);
    g_array_free(ifd0, TRUE);

    if (exif_ifd_offset > 0 && exif_ifd_offset < ex.size) {
        GArray *sub = exif_read_ifd(&ex, exif_ifd_offset);
        if (sub) { parse_exif_subifd(&ex, sub, labels, values); g_array_free(sub, TRUE); }
    }
    if (gps_ifd_offset > 0 && gps_ifd_offset < ex.size) {
        GArray *gps = exif_read_ifd(&ex, gps_ifd_offset);
        if (gps) { parse_gps_ifd(&ex, gps, labels, values); g_array_free(gps, TRUE); }
    }

    if (ifd1_offset > 0 && ifd1_offset < ex.size) {
        GArray *ifd1 = exif_read_ifd(&ex, ifd1_offset);
        if (ifd1) {
            for (guint i = 0; i < ifd1->len; i++) {
                ExifEntry *e = &g_array_index(ifd1, ExifEntry, i);
                g_ptr_array_add(labels, g_strdup_printf(_("Thumbnail tag 0x%04X"), e->tag));
                g_ptr_array_add(values, exif_entry_generic_value(&ex, e));
            }
            g_array_free(ifd1, TRUE);
        }
    }

    return labels->len > rows_before;
}
