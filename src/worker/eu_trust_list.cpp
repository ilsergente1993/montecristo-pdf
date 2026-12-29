#include "eu_trust_list.h"

#include <gio/gio.h>
#include <string.h>

#include "sig_verify.h"

#define EU_RESOURCE_PREFIX "/org/pdfviewer/trust/"

static int load_resource(SigTrustStore *store, const char *name) {
    if (!store) return 0;
    GError *err = NULL;
    char *path = g_strconcat(EU_RESOURCE_PREFIX, name, NULL);
    GBytes *bytes = g_resources_lookup_data(path, G_RESOURCE_LOOKUP_FLAGS_NONE, &err);
    g_free(path);
    if (!bytes) {
        g_clear_error(&err);
        return 0;
    }
    gsize len = 0;
    const char *data = (const char *)g_bytes_get_data(bytes, &len);
    int added = sig_trust_store_add_pem_data(store, data, len, SIG_ANCHOR_EU_LIST);
    g_bytes_unref(bytes);
    return added;
}

int eu_trust_list_load_cas(SigTrustStore *store) { return load_resource(store, "eu-qualified-cas.pem"); }
int eu_trust_list_load_tsa(SigTrustStore *store) { return load_resource(store, "eu-tsa.pem"); }

static EuTrustListInfo g_info;
static int g_info_ok;
static gsize g_info_once;

static void read_info_once(void) {
    memset(&g_info, 0, sizeof(g_info));
    g_info_ok = 0;
    GBytes *bytes = g_resources_lookup_data(EU_RESOURCE_PREFIX "eu-trust-list.ini", G_RESOURCE_LOOKUP_FLAGS_NONE, NULL);
    if (!bytes) return;
    gsize len = 0;
    const char *data = (const char *)g_bytes_get_data(bytes, &len);
    GKeyFile *kf = g_key_file_new();
    if (len < 65536 && g_key_file_load_from_data(kf, data, (gssize)len, G_KEY_FILE_NONE, NULL)) {
        char *gen = g_key_file_get_string(kf, "eu-trust-list", "generated", NULL);
        GDateTime *dt = gen ? g_date_time_new_from_iso8601(gen, NULL) : NULL;
        if (dt) {
            g_info.generated = g_date_time_to_unix(dt);
            g_date_time_unref(dt);
            g_info.cas = g_key_file_get_integer(kf, "eu-trust-list", "cas", NULL);
            g_info.tsa = g_key_file_get_integer(kf, "eu-trust-list", "tsa", NULL);
            g_info.lotl_sequence = g_key_file_get_integer(kf, "eu-trust-list", "lotl_sequence", NULL);
            char *un = g_key_file_get_string(kf, "eu-trust-list", "lists_unavailable", NULL);
            if (un) g_strlcpy(g_info.unavailable, un, sizeof(g_info.unavailable));
            g_free(un);
            g_info_ok = 1;
        }
        g_free(gen);
    }
    g_key_file_free(kf);
    g_bytes_unref(bytes);
    if (!g_info_ok) memset(&g_info, 0, sizeof(g_info));
}

int eu_trust_list_info(EuTrustListInfo *out) {
    if (g_once_init_enter(&g_info_once)) {
        read_info_once();
        g_once_init_leave(&g_info_once, 1);
    }
    if (out) *out = g_info;
    return g_info_ok;
}

int eu_trust_list_age_days(int64_t now) {
    EuTrustListInfo info;
    if (!eu_trust_list_info(&info) || info.generated <= 0 || now < info.generated) return -1;
    return (int)((now - info.generated) / 86400);
}
