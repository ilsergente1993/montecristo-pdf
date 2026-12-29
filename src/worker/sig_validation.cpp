#include "sig_validation.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>

#include <openssl/err.h>
#include <openssl/bio.h>
#include <openssl/http.h>
#include <openssl/objects.h>
#include <openssl/ts.h>
#include <openssl/x509v3.h>

#include "sig_net_caps.h"

#if OPENSSL_VERSION_NUMBER < 0x30400000L
#define TS_VERIFY_CTX_set0_imprint TS_VERIFY_CTX_set_imprint
#define TS_VERIFY_CTX_set0_store TS_VERIFY_CTX_set_store
#endif

namespace {

time_t asn1_to_time(const ASN1_TIME *t)
{
    struct tm tm = {};
    if (!t || ASN1_TIME_to_tm(t, &tm) != 1)
        return 0;
#ifdef _WIN32
    return _mkgmtime(&tm);
#else
    return timegm(&tm);
#endif
}

std::string cn(X509 *c)
{
    char buf[256] = "";
    if (c)
        X509_NAME_get_text_by_NID(X509_get_subject_name(c), NID_commonName, buf, sizeof buf);
    return buf;
}

std::string last_ssl_error(const char *fallback)
{
    std::string out;
    const char *data = nullptr;
    int flags = 0;
    while (unsigned long e = ERR_get_error_all(nullptr, nullptr, nullptr, &data, &flags)) {
        const char *r = ERR_reason_error_string(e);
        std::string piece = r ? r : "error";
        if (data && *data && (flags & ERR_TXT_STRING))
            piece += std::string(": ") + data;
        out += (out.empty() ? "" : "; ") + piece;
    }
    return out.empty() ? fallback : out;
}

struct StoreTime {
    X509_STORE *store;
    StoreTime(X509_STORE *s, time_t t) : store(s)
    {
        if (t)
            X509_VERIFY_PARAM_set_time(X509_STORE_get0_param(store), t);
    }
    ~StoreTime() { X509_VERIFY_PARAM_clear_flags(X509_STORE_get0_param(store), X509_V_FLAG_USE_CHECK_TIME); }
};

}

std::string format_time(time_t t)
{
    if (!t)
        return "(none)";
    char buf[32];
    struct tm tm;
#ifdef _WIN32
    gmtime_s(&tm, &t);
#else
    gmtime_r(&t, &tm);
#endif
    strftime(buf, sizeof buf, "%d/%m/%Y %H:%M UTC", &tm);
    return buf;
}

TimestampResult verify_timestamp_token(const Der &token, const Der &data, X509_STORE *tsa_store)
{
    TimestampResult r;
    r.present = true;
    const unsigned char *p = token.data();
    PKCS7 *p7 = d2i_PKCS7(nullptr, &p, (long)token.size());
    TS_TST_INFO *info = p7 ? PKCS7_to_TS_TST_INFO(p7) : nullptr;
    if (!info) {
        r.detail = "unreadable timestamp";
        PKCS7_free(p7);
        return r;
    }

    const X509_ALGOR *alg = TS_MSG_IMPRINT_get_algo(TS_TST_INFO_get_msg_imprint(info));
    const ASN1_OBJECT *oid = nullptr;
    X509_ALGOR_get0(&oid, nullptr, nullptr, alg);
    const EVP_MD *md = EVP_get_digestbyobj(oid);
    unsigned int dlen = 0;
    unsigned char *digest = (unsigned char *)OPENSSL_malloc(EVP_MAX_MD_SIZE);
    if (!md || !EVP_Digest(data.data(), data.size(), digest, &dlen, md, nullptr)) {
        r.detail = "unsupported digest algorithm";
        OPENSSL_free(digest);
        TS_TST_INFO_free(info);
        PKCS7_free(p7);
        return r;
    }

    time_t gen = asn1_to_time(TS_TST_INFO_get_time(info));
    TS_VERIFY_CTX *ctx = TS_VERIFY_CTX_new();
    TS_VERIFY_CTX_set_flags(ctx, TS_VFY_SIGNATURE | TS_VFY_IMPRINT);
    TS_VERIFY_CTX_set0_imprint(ctx, digest, dlen);
    X509_STORE_up_ref(tsa_store);
    TS_VERIFY_CTX_set0_store(ctx, tsa_store);
    {
        StoreTime st(tsa_store, gen);
        r.valid = gen && TS_RESP_verify_token(ctx, p7) == 1;
    }
    if (r.valid)
        r.time = gen;
    else
        r.detail = last_ssl_error("timestamp verification failed");

    STACK_OF(PKCS7_SIGNER_INFO) *sis = PKCS7_get_signer_info(p7);
    if (sis && sk_PKCS7_SIGNER_INFO_num(sis) > 0) {
        X509 *tsa = PKCS7_cert_from_signer_info(p7, sk_PKCS7_SIGNER_INFO_value(sis, 0));
        r.tsa = cn(tsa);
    }
    TS_VERIFY_CTX_free(ctx);
    TS_TST_INFO_free(info);
    PKCS7_free(p7);
    return r;
}

TimestampResult verify_signature_timestamp(CMS_ContentInfo *cms, X509_STORE *tsa_store)
{
    TimestampResult r;
    STACK_OF(CMS_SignerInfo) *sis = CMS_get0_SignerInfos(cms);
    if (!sis || sk_CMS_SignerInfo_num(sis) < 1)
        return r;
    CMS_SignerInfo *si = sk_CMS_SignerInfo_value(sis, 0);
    int idx = CMS_unsigned_get_attr_by_NID(si, NID_id_smime_aa_timeStampToken, -1);
    if (idx < 0)
        return r;
    const ASN1_TYPE *t = X509_ATTRIBUTE_get0_type(CMS_unsigned_get_attr(si, idx), 0);
    if (!t || t->type != V_ASN1_SEQUENCE) {
        r.present = true;
        r.detail = "malformed timeStampToken attribute";
        return r;
    }

    const unsigned char *tp = ASN1_STRING_get0_data(t->value.sequence);
    Der token(tp, tp + ASN1_STRING_length(t->value.sequence));

    ASN1_OCTET_STRING *sig = CMS_SignerInfo_get0_signature(si);
    const unsigned char *sp = ASN1_STRING_get0_data(sig);
    Der data(sp, sp + ASN1_STRING_length(sig));
    return verify_timestamp_token(token, data, tsa_store);
}

RevocationData::RevocationData() : certs(sk_X509_new_null()) {}

RevocationData::~RevocationData()
{
    for (OCSP_BASICRESP *b : ocsps)
        OCSP_BASICRESP_free(b);
    for (X509_CRL *c : crls)
        X509_CRL_free(c);
    for (OCSP_BASICRESP *b : net_ocsps)
        OCSP_BASICRESP_free(b);
    for (X509_CRL *c : net_crls)
        X509_CRL_free(c);
    sk_X509_pop_free(certs, X509_free);
}

void RevocationData::add_ocsp_response(const Der &der)
{
    const unsigned char *p = der.data();
    OCSP_RESPONSE *resp = d2i_OCSP_RESPONSE(nullptr, &p, (long)der.size());
    if (!resp)
        return;
    if (OCSP_response_status(resp) == OCSP_RESPONSE_STATUS_SUCCESSFUL)
        if (OCSP_BASICRESP *b = OCSP_response_get1_basic(resp))
            ocsps.push_back(b);
    OCSP_RESPONSE_free(resp);
}

void RevocationData::add_crl(const Der &der)
{
    const unsigned char *p = der.data();
    if (X509_CRL *c = d2i_X509_CRL(nullptr, &p, (long)der.size()))
        crls.push_back(c);
}

void RevocationData::add_cert(const Der &der)
{
    const unsigned char *p = der.data();
    if (X509 *c = d2i_X509(nullptr, &p, (long)der.size()))
        sk_X509_push(certs, c);
}

void collect_adbe_revocation(CMS_ContentInfo *cms, RevocationData &out)
{
    STACK_OF(CMS_SignerInfo) *sis = CMS_get0_SignerInfos(cms);
    if (!sis || sk_CMS_SignerInfo_num(sis) < 1)
        return;
    CMS_SignerInfo *si = sk_CMS_SignerInfo_value(sis, 0);
    ASN1_OBJECT *oid = OBJ_txt2obj("1.2.840.113583.1.1.8", 1);
    int idx = CMS_signed_get_attr_by_OBJ(si, oid, -1);
    ASN1_OBJECT_free(oid);
    if (idx < 0)
        return;
    const ASN1_TYPE *t = X509_ATTRIBUTE_get0_type(CMS_signed_get_attr(si, idx), 0);
    if (!t || t->type != V_ASN1_SEQUENCE)
        return;

    const unsigned char *p = ASN1_STRING_get0_data(t->value.sequence);
    const unsigned char *end = p + ASN1_STRING_length(t->value.sequence);
    long len;
    int tag, cls;

    if (ASN1_get_object(&p, &len, &tag, &cls, end - p) & 0x80 || tag != V_ASN1_SEQUENCE)
        return;
    end = p + len;
    while (p < end) {
        const unsigned char *item = p;
        if (ASN1_get_object(&p, &len, &tag, &cls, end - p) & 0x80 || cls != V_ASN1_CONTEXT_SPECIFIC)
            return;
        const unsigned char *item_end = p + len;
        (void)item;

        const unsigned char *q = p;
        long slen;
        int stag, scls;
        if (!(ASN1_get_object(&q, &slen, &stag, &scls, item_end - q) & 0x80) && stag == V_ASN1_SEQUENCE) {
            const unsigned char *seq_end = q + slen;
            while (q < seq_end) {
                const unsigned char *elem = q;
                long elen;
                int etag, ecls;
                if (ASN1_get_object(&q, &elen, &etag, &ecls, seq_end - q) & 0x80)
                    break;
                q += elen;
                Der der(elem, q);
                if (tag == 0)
                    out.add_crl(der);
                else if (tag == 1)
                    out.add_ocsp_response(der);
            }
        }
        p = item_end;
    }
}

namespace {

struct Chain {
    bool ok = false;
    int error = 0;
    std::string anchor;
    STACK_OF(X509) *certs = nullptr;
    ~Chain() { sk_X509_pop_free(certs, X509_free); }
};

void verify_chain(X509 *leaf, STACK_OF(X509) *untrusted, X509_STORE *store, time_t at, Chain &out)
{
    X509_STORE_CTX *ctx = X509_STORE_CTX_new();
    X509_STORE_CTX_init(ctx, store, leaf, untrusted);
    X509_STORE_CTX_set_flags(ctx, X509_V_FLAG_PARTIAL_CHAIN);
    if (at)
        X509_STORE_CTX_set_time(ctx, 0, at);
    out.ok = X509_verify_cert(ctx) == 1;
    out.error = X509_STORE_CTX_get_error(ctx);
    if (out.ok) {
        out.certs = X509_STORE_CTX_get1_chain(ctx);
        X509 *a = sk_X509_value(out.certs, sk_X509_num(out.certs) - 1);
        out.anchor = cn(a);
    }
    X509_STORE_CTX_free(ctx);
    ERR_clear_error();
}

struct CertStatus {
    enum { Unknown, Good, Revoked } status = Unknown;
    time_t revoked_at = 0, this_update = 0;
    std::string source;
    bool network = false;
    std::string host;
    bool online_tried = false;
};

bool ocsp_responder_ok(OCSP_BASICRESP *bs, const std::vector<X509 *> &ancestors, STACK_OF(X509) *untrusted,
                       X509_STORE *store, std::string &why)
{
    X509 *issuer = ancestors.front();

    if (OCSP_basic_verify(bs, untrusted, store, OCSP_NOVERIFY) != 1) {
        why = "response signature: " + last_ssl_error("not valid");
        return false;
    }
    X509 *signer = nullptr;
    if (OCSP_resp_get0_signer(bs, &signer, untrusted) != 1 || !signer) {
        why = "responder not found";
        return false;
    }
    if (X509_cmp(signer, issuer) == 0)
        return true;
    time_t produced = asn1_to_time(OCSP_resp_get0_produced_at(bs));
    bool usable = (X509_get_extension_flags(signer) & EXFLAG_XKUSAGE)
                  && (X509_get_extended_key_usage(signer) & XKU_OCSP_SIGN)
                  && X509_cmp_time(X509_get0_notBefore(signer), &produced) <= 0
                  && X509_cmp_time(X509_get0_notAfter(signer), &produced) >= 0;
    bool delegated = false;
    for (X509 *a : ancestors)
        if (usable && X509_check_issued(a, signer) == X509_V_OK && X509_verify(signer, X509_get0_pubkey(a)) == 1) {
            delegated = true;
            break;
        }
    ERR_clear_error();
    if (!delegated)
        why = "responder " + cn(signer) + " not authorized to answer for " + cn(issuer);
    return delegated;
}

bool status_from_ocsp(OCSP_BASICRESP *bs, X509 *cert, const std::vector<X509 *> &ancestors,
                      STACK_OF(X509) *untrusted, X509_STORE *store, CertStatus &out, bool require_current = false)
{
    X509 *issuer = ancestors.front();
    for (int i = 0, n = OCSP_resp_count(bs); i < n; i++) {
        OCSP_SINGLERESP *single = OCSP_resp_get0(bs, i);
        const OCSP_CERTID *cid = OCSP_SINGLERESP_get0_id(single);
        ASN1_OBJECT *md_oid = nullptr;
        OCSP_id_get0_info(nullptr, &md_oid, nullptr, nullptr, const_cast<OCSP_CERTID *>(cid));
        const EVP_MD *md = EVP_get_digestbyobj(md_oid);
        OCSP_CERTID *mine = md ? OCSP_cert_to_id(md, cert, issuer) : nullptr;
        bool match = mine && OCSP_id_cmp(mine, cid) == 0;
        OCSP_CERTID_free(mine);
        if (!match)
            continue;

        std::string why;
        if (!ocsp_responder_ok(bs, ancestors, untrusted, store, why)) {
            if (getenv("SIG_PROBE_DEBUG"))
                fprintf(stderr, "[debug] OCSP for %s discarded: %s\n", cn(cert).c_str(), why.c_str());
            continue;
        }
        int reason = 0;
        ASN1_GENERALIZEDTIME *rev = nullptr, *thisupd = nullptr, *nextupd = nullptr;
        int st = OCSP_single_get0_status(single, &reason, &rev, &thisupd, &nextupd);
        if (require_current && OCSP_check_validity(thisupd, nextupd, 300, 8 * 86400) != 1) {
            ERR_clear_error();
            continue;
        }
        out.this_update = asn1_to_time(thisupd);
        if (st == V_OCSP_CERTSTATUS_GOOD)
            out.status = CertStatus::Good;
        else if (st == V_OCSP_CERTSTATUS_REVOKED) {
            out.status = CertStatus::Revoked;
            out.revoked_at = asn1_to_time(rev);
        } else
            continue;
        return true;
    }
    return false;
}

bool status_from_crl(X509_CRL *crl, X509 *cert, X509 *issuer, CertStatus &out, bool require_current = false)
{
    if (X509_NAME_cmp(X509_CRL_get_issuer(crl), X509_get_issuer_name(cert)) != 0)
        return false;

    if (require_current) {
        const ASN1_TIME *next = X509_CRL_get0_nextUpdate(crl);
        if (next && X509_cmp_time(next, nullptr) < 0)
            return false;
    }
    if (X509_CRL_verify(crl, X509_get0_pubkey(issuer)) != 1) {
        ERR_clear_error();
        return false;
    }
    out.this_update = asn1_to_time(X509_CRL_get0_lastUpdate(crl));
    X509_REVOKED *rev = nullptr;
    if (X509_CRL_get0_by_cert(crl, &rev, cert) == 1) {
        out.status = CertStatus::Revoked;
        out.revoked_at = asn1_to_time(X509_REVOKED_get0_revocationDate(rev));
    } else {
        out.status = CertStatus::Good;
    }
    return true;
}

#ifdef PDFVIEWER_WITH_NETWORK

const size_t NET_MAX_OCSP_BYTES = 64 * 1024;
const size_t NET_MAX_CRL_BYTES = 8 * 1024 * 1024;
const size_t NET_MAX_URL_LEN = 1024;
const size_t NET_CACHE_MAX_ENTRIES = 64;

const int NET_AF_UNSPEC = 0;
const int NET_SOCK_STREAM = 1;

std::mutex g_net_cache_mutex;
std::map<std::string, Der> g_net_cache;

bool net_cache_get(const std::string &key, Der &out)
{
    std::lock_guard<std::mutex> lock(g_net_cache_mutex);
    auto it = g_net_cache.find(key);
    if (it == g_net_cache.end())
        return false;
    out = it->second;
    return true;
}

void net_cache_put(const std::string &key, const Der &der)
{
    std::lock_guard<std::mutex> lock(g_net_cache_mutex);
    if (g_net_cache.size() >= NET_CACHE_MAX_ENTRIES)
        g_net_cache.clear();
    g_net_cache[key] = der;
}

void net_cache_drop(const std::string &key)
{
    std::lock_guard<std::mutex> lock(g_net_cache_mutex);
    g_net_cache.erase(key);
}

bool v4_is_public(const unsigned char *a)
{
    if (a[0] == 0 || a[0] == 10 || a[0] == 127)
        return false;
    if (a[0] == 100 && (a[1] & 0xC0) == 64)
        return false;
    if (a[0] == 169 && a[1] == 254)
        return false;
    if (a[0] == 172 && (a[1] & 0xF0) == 16)
        return false;
    if (a[0] == 192 && a[1] == 168)
        return false;
    if (a[0] == 192 && a[1] == 0 && (a[2] == 0 || a[2] == 2))
        return false;
    if (a[0] == 198 && (a[1] & 0xFE) == 18)
        return false;
    if ((a[0] == 198 && a[1] == 51 && a[2] == 100) || (a[0] == 203 && a[1] == 0 && a[2] == 113))
        return false;
    if (a[0] >= 224)
        return false;
    return true;
}

struct DnsJob {
    std::mutex m;
    std::condition_variable cv;
    bool done = false;
    bool abandoned = false;
    int ok = 0;
    BIO_ADDRINFO *res = nullptr;
    std::string host, port;
};

BIO_ADDRINFO *net_resolve(const std::string &host, const std::string &port, int wait_s)
{
    auto job = std::make_shared<DnsJob>();
    job->host = host;
    job->port = port;
    try {
        std::thread([job] {
            BIO_ADDRINFO *r = nullptr;
            int ok = BIO_lookup_ex(job->host.c_str(), job->port.c_str(), BIO_LOOKUP_CLIENT, NET_AF_UNSPEC,
                                   NET_SOCK_STREAM, 0, &r);
            ERR_clear_error();
            std::lock_guard<std::mutex> lk(job->m);
            if (job->abandoned) {
                if (ok && r)
                    BIO_ADDRINFO_free(r);
                return;
            }
            job->ok = ok;
            job->res = r;
            job->done = true;
            job->cv.notify_all();
        }).detach();
    } catch (...) {
        return nullptr;
    }
    std::unique_lock<std::mutex> lk(job->m);
    if (!job->cv.wait_for(lk, std::chrono::seconds(wait_s > 0 ? wait_s : 0), [&] { return job->done; })) {
        job->abandoned = true;
        return nullptr;
    }
    BIO_ADDRINFO *r = job->ok ? job->res : nullptr;
    job->res = nullptr;
    return r;
}

BIO *net_connect(const std::string &host, const std::string &port, int timeout_s, time_t deadline)
{
    time_t now0 = time(nullptr);
    time_t dns_until = sig_net_attempt_until(now0, timeout_s, deadline);
    BIO_ADDRINFO *res = net_resolve(host, port, (int)(dns_until > now0 ? dns_until - now0 : 0));
    if (!res) {
        if (getenv("SIG_PROBE_DEBUG"))
            fprintf(stderr, "[debug] %s: name resolution failed or timed out\n", host.c_str());
        return nullptr;
    }
    bool all_public = res != nullptr;
    for (const BIO_ADDRINFO *ai = res; ai && all_public; ai = BIO_ADDRINFO_next(ai)) {
        unsigned char raw[16];
        size_t len = sizeof raw;
        if (!BIO_ADDR_rawaddress(BIO_ADDRINFO_address(ai), raw, &len)) {
            all_public = false;
        } else {
            bool ok = sig_net_address_is_public(raw, len);
#ifdef SIG_NET_ALLOW_LOOPBACK_FOR_TESTS

            ok = ok || (len == 4 && raw[0] == 127);
#endif
            all_public = ok;
        }
    }
    if (!all_public) {
        if (getenv("SIG_PROBE_DEBUG"))
            fprintf(stderr, "[debug] %s refused: it resolves to a non-public address\n", host.c_str());
        BIO_ADDRINFO_free(res);
        return nullptr;
    }
    BIO *out = nullptr;
    int tried = 0;
    for (const BIO_ADDRINFO *ai = res; ai && !out; ai = BIO_ADDRINFO_next(ai)) {
        time_t t0 = time(nullptr);
        if (!sig_net_may_try(tried, t0, deadline))
            break;
        tried++;
        time_t until = sig_net_attempt_until(t0, timeout_s, deadline);
        int sock = BIO_socket(BIO_ADDRINFO_family(ai), BIO_ADDRINFO_socktype(ai), BIO_ADDRINFO_protocol(ai), 0);
        if (sock == -1)
            continue;

        bool started = BIO_connect(sock, BIO_ADDRINFO_address(ai), BIO_SOCK_NONBLOCK) == 1 || BIO_sock_should_retry(-1);
        if (started && BIO_socket_wait(sock, 0, until) == 1 && BIO_sock_error(sock) == 0) {
            out = BIO_new_socket(sock, BIO_CLOSE);
            if (out)
                BIO_set_nbio(out, 1);
            else
                BIO_closesocket(sock);
        } else {
            BIO_closesocket(sock);
        }
    }
    if (!out && getenv("SIG_PROBE_DEBUG"))
        fprintf(stderr, "[debug] %s:%s: connection failed (%s)\n", host.c_str(), port.c_str(),
                last_ssl_error("?").c_str());
    ERR_clear_error();
    BIO_ADDRINFO_free(res);
    return out;
}

bool net_transfer(RevocationData &rev, const std::string &url, const char *content_type, BIO *req,
                  const char *expected_type, size_t max_len, Der &out)
{
    std::string host, port, path;
    if (!sig_net_url_allowed(url, host, port, path))
        return false;
    time_t now = time(nullptr);
    if (!rev.net_deadline)
        rev.net_deadline = now + rev.net_budget_s;
    if (rev.net_requests >= rev.net_max_requests || now >= rev.net_deadline)
        return false;
    rev.net_requests++;
    int timeout = (int)std::min<time_t>(rev.net_timeout_s, rev.net_deadline - now);

    BIO *conn = net_connect(host, port, timeout, rev.net_deadline);
    if (!conn)
        return false;

    now = time(nullptr);
    if (now >= rev.net_deadline) {
        BIO_free_all(conn);
        return false;
    }
    timeout = (int)std::min<time_t>(timeout, rev.net_deadline - now);

    BIO *resp = OSSL_HTTP_transfer(nullptr, host.c_str(), port.c_str(), path.c_str(), 0, nullptr, nullptr, conn,
                                   conn, nullptr, nullptr, 0, nullptr, content_type, req, expected_type, 1,
                                   max_len, timeout, 0);
    bool ok = false;
    if (resp) {
        char buf[4096];
        int n;
        while (out.size() <= max_len && (n = BIO_read(resp, buf, sizeof buf)) > 0)
            out.insert(out.end(), buf, buf + n);
        ok = !out.empty() && out.size() <= max_len;
        BIO_free(resp);
    } else if (getenv("SIG_PROBE_DEBUG")) {
        fprintf(stderr, "[debug] %s: request failed (%s)\n", url.c_str(), last_ssl_error("?").c_str());
    }
    BIO_free_all(conn);
    ERR_clear_error();
    if (!ok)
        out.clear();
    return ok;
}

std::string ocsp_cache_key(const std::string &url, OCSP_CERTID *id)
{
    unsigned char *der = nullptr;
    int len = i2d_OCSP_CERTID(id, &der);
    std::string key = "ocsp " + url + " ";
    if (len > 0)
        key.append((const char *)der, (size_t)len);
    OPENSSL_free(der);
    return key;
}

OCSP_BASICRESP *basic_of(const Der &der)
{
    const unsigned char *p = der.data();
    OCSP_RESPONSE *resp = d2i_OCSP_RESPONSE(nullptr, &p, (long)der.size());
    OCSP_BASICRESP *bs = nullptr;
    if (resp && OCSP_response_status(resp) == OCSP_RESPONSE_STATUS_SUCCESSFUL)
        bs = OCSP_response_get1_basic(resp);
    OCSP_RESPONSE_free(resp);
    ERR_clear_error();
    return bs;
}

bool status_from_network_ocsp(X509 *cert, const std::vector<X509 *> &ancestors, STACK_OF(X509) *untrusted,
                              X509_STORE *store, RevocationData &rev, CertStatus &s)
{
    X509 *issuer = ancestors.front();
    STACK_OF(OPENSSL_STRING) *urls = X509_get1_ocsp(cert);
    bool found = false;
    for (int i = 0; urls && i < sk_OPENSSL_STRING_num(urls) && !found; i++) {
        std::string url = sk_OPENSSL_STRING_value(urls, i);
        std::string host, port, path;
        if (!sig_net_url_allowed(url, host, port, path))
            continue;
        OCSP_CERTID *id = OCSP_cert_to_id(EVP_sha1(), cert, issuer);
        if (!id)
            continue;
        std::string key = ocsp_cache_key(url, id);
        Der der;
        bool cached = net_cache_get(key, der);
        OCSP_REQUEST *req = nullptr;
        if (!cached) {
            req = OCSP_REQUEST_new();
            OCSP_CERTID *rid = OCSP_CERTID_dup(id);
            if (!req || !rid || !OCSP_request_add0_id(req, rid)) {
                OCSP_CERTID_free(rid);
                OCSP_REQUEST_free(req);
                OCSP_CERTID_free(id);
                continue;
            }
            OCSP_request_add1_nonce(req, nullptr, -1);
            BIO *req_bio = BIO_new(BIO_s_mem());
            i2d_OCSP_REQUEST_bio(req_bio, req);
            net_transfer(rev, url, "application/ocsp-request", req_bio, "application/ocsp-response",
                         NET_MAX_OCSP_BYTES, der);
            BIO_free(req_bio);
        }
        OCSP_CERTID_free(id);
        OCSP_BASICRESP *bs = der.empty() ? nullptr : basic_of(der);

        if (bs && req && OCSP_check_nonce(req, bs) == 0) {
            OCSP_BASICRESP_free(bs);
            bs = nullptr;
        }
        OCSP_REQUEST_free(req);
        ERR_clear_error();
        if (!bs) {
            if (cached)
                net_cache_drop(key);
            continue;
        }
        rev.net_ocsps.push_back(bs);
        if (status_from_ocsp(bs, cert, ancestors, untrusted, store, s, true)) {
            s.source = "online OCSP (" + host + ")";
            s.network = true;
            s.host = host;
            found = true;
            if (!cached)
                net_cache_put(key, der);
        } else if (cached) {
            net_cache_drop(key);
        }
    }
    X509_email_free(urls);
    return found;
}

std::vector<std::string> crl_urls(X509 *cert)
{
    std::vector<std::string> out;
    STACK_OF(DIST_POINT) *dps = (STACK_OF(DIST_POINT) *)X509_get_ext_d2i(cert, NID_crl_distribution_points, nullptr, nullptr);
    for (int i = 0; dps && i < sk_DIST_POINT_num(dps); i++) {
        DIST_POINT *dp = sk_DIST_POINT_value(dps, i);
        if (!dp->distpoint || dp->distpoint->type != 0)
            continue;
        GENERAL_NAMES *names = dp->distpoint->name.fullname;
        for (int j = 0; j < sk_GENERAL_NAME_num(names); j++) {
            GENERAL_NAME *gn = sk_GENERAL_NAME_value(names, j);
            if (gn->type == GEN_URI)
                out.emplace_back((const char *)ASN1_STRING_get0_data(gn->d.uniformResourceIdentifier),
                                 (size_t)ASN1_STRING_length(gn->d.uniformResourceIdentifier));
        }
    }
    sk_DIST_POINT_pop_free(dps, DIST_POINT_free);
    return out;
}

bool status_from_network_crl(X509 *cert, X509 *issuer, RevocationData &rev, CertStatus &s)
{
    for (const std::string &url : crl_urls(cert)) {
        std::string host, port, path;
        if (!sig_net_url_allowed(url, host, port, path))
            continue;
        std::string key = "crl " + url;
        Der der;
        bool cached = net_cache_get(key, der);
        if (!cached && !net_transfer(rev, url, nullptr, nullptr, nullptr, NET_MAX_CRL_BYTES, der))
            continue;
        const unsigned char *p = der.data();
        X509_CRL *crl = d2i_X509_CRL(nullptr, &p, (long)der.size());
        ERR_clear_error();
        if (!crl) {
            if (cached)
                net_cache_drop(key);
            continue;
        }
        rev.net_crls.push_back(crl);
        if (status_from_crl(crl, cert, issuer, s, true)) {
            s.source = "online CRL (" + host + ")";
            s.network = true;
            s.host = host;
            if (!cached)
                net_cache_put(key, der);
            return true;
        }
        if (cached)
            net_cache_drop(key);
    }
    return false;
}

#endif

CertStatus cert_status(X509 *cert, const std::vector<X509 *> &ancestors, STACK_OF(X509) *untrusted,
                       X509_STORE *store, RevocationData &rev, bool online)
{
    X509 *issuer = ancestors.front();
    CertStatus s;
    for (OCSP_BASICRESP *bs : rev.ocsps)
        if (status_from_ocsp(bs, cert, ancestors, untrusted, store, s)) {
            s.source = "embedded OCSP";
            return s;
        }
    for (X509_CRL *crl : rev.crls)
        if (status_from_crl(crl, cert, issuer, s)) {
            s.source = "embedded CRL";
            return s;
        }
    if (getenv("SIG_PROBE_DEBUG"))
        fprintf(stderr, "[debug] no embedded proof for %s (issuer %s): %zu OCSP, %zu CRL tried\n",
                cn(cert).c_str(), cn(issuer).c_str(), rev.ocsps.size(), rev.crls.size());
#ifdef PDFVIEWER_WITH_NETWORK
    if (!online)
        return s;
    s.online_tried = true;
    if (!status_from_network_ocsp(cert, ancestors, untrusted, store, rev, s))
        status_from_network_crl(cert, issuer, rev, s);
#else
    (void)online;
#endif
    return s;
}

}

#ifdef PDFVIEWER_WITH_NETWORK

bool sig_net_address_is_public(const unsigned char *a, size_t len)
{
    if (len == 4)
        return v4_is_public(a);
    if (len != 16)
        return false;
    static const unsigned char zero[16] = {};

    static const unsigned char mapped[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF};
    static const unsigned char nat64[12] = {0, 0x64, 0xFF, 0x9B, 0, 0, 0, 0, 0, 0, 0, 0};
    if (!memcmp(a, mapped, 12) || !memcmp(a, nat64, 12))
        return v4_is_public(a + 12);
    if (!memcmp(a, zero, 12))
        return false;
    if ((a[0] & 0xFE) == 0xFC)
        return false;
    if (a[0] == 0xFE && (a[1] & 0x80) == 0x80)
        return false;
    if (a[0] == 0xFF)
        return false;
    if (a[0] == 0x20 && a[1] == 0x01 && a[2] == 0x0D && a[3] == 0xB8)
        return false;
    if (a[0] == 0x01 && a[1] == 0x00 && !memcmp(a + 2, zero, 6))
        return false;

    if ((a[0] == 0x20 && a[1] == 0x02) || (a[0] == 0x20 && a[1] == 0x01 && a[2] == 0 && a[3] == 0))
        return false;
    return true;
}

bool sig_net_url_allowed(const std::string &url, std::string &host, std::string &port, std::string &path)
{
    if (url.size() > NET_MAX_URL_LEN || url.compare(0, 7, "http://") != 0)
        return false;
    for (unsigned char c : url)
        if (c <= 0x20 || c >= 0x7F)
            return false;
    char *h = nullptr, *p = nullptr, *pa = nullptr, *user = nullptr, *query = nullptr, *frag = nullptr;
    int ssl = 0, pnum = 0;
    bool ok = OSSL_HTTP_parse_url(url.c_str(), &ssl, &user, &h, &p, &pnum, &pa, &query, &frag) == 1;
    ERR_clear_error();
    ok = ok && !ssl && !(user && *user) && h && *h && pnum > 0 && pnum < 65536;

    if (ok) {
        std::string authority = url.substr(7, url.find_first_of("/?#", 7) - 7);
        size_t colon = authority.rfind(':');
        if (colon != std::string::npos && authority.find(']', colon) == std::string::npos) {
            std::string digits = authority.substr(colon + 1);
            char *end = nullptr;
            long v = strtol(digits.c_str(), &end, 10);
            ok = !digits.empty() && end && !*end && v > 0 && v < 65536;
        }
    }
    if (ok) {
        host = h;

        if (host.size() > 2 && host.front() == '[' && host.back() == ']')
            host = host.substr(1, host.size() - 2);
        port = p ? p : "80";
        path = pa && *pa ? pa : "/";
        if (query && *query)
            path += std::string("?") + query;
    }
    OPENSSL_free(user);
    OPENSSL_free(h);
    OPENSSL_free(p);
    OPENSSL_free(pa);
    OPENSSL_free(query);
    OPENSSL_free(frag);
    return ok;
}

void sig_net_cache_clear()
{
    std::lock_guard<std::mutex> lock(g_net_cache_mutex);
    g_net_cache.clear();
}

#endif

namespace {

RevocationResult revocation_of_chain(STACK_OF(X509) *chain, STACK_OF(X509) *untrusted, X509_STORE *store,
                                     time_t poe, RevocationData &rev, bool online)
{
    RevocationResult out;
    bool all_good = true, after_poe = false;
    std::string note;
    int n = sk_X509_num(chain);
    for (int i = 0; i + 1 < n; i++) {
        X509 *cert = sk_X509_value(chain, i);
        std::vector<X509 *> ancestors;
        for (int j = i + 1; j < n; j++)
            ancestors.push_back(sk_X509_value(chain, j));
        CertStatus s = cert_status(cert, ancestors, untrusted, store, rev, online);
        std::string who = i == 0 ? "signer" : "intermediate CA " + cn(cert);
        if (s.status != CertStatus::Unknown) {
            if (s.network) {
                out.source = RevocationResult::Network;
                if (out.responder.empty())
                    out.responder = s.host;
            } else if (out.source == RevocationResult::NoSource) {
                out.source = RevocationResult::Embedded;
            }
        } else if (s.online_tried) {
            out.online_failed = true;
        }
        if (s.status == CertStatus::Revoked) {

            out.source = s.network ? RevocationResult::Network : RevocationResult::Embedded;
            out.responder = s.host;
            if (poe && s.revoked_at > poe) {
                after_poe = true;
                out.revoked_at = s.revoked_at;
                note = who + " revoked on " + format_time(s.revoked_at) + ", after the timestamp (" + s.source + ")";
                continue;
            }
            out.status = RevocationResult::Revoked;
            out.revoked_at = s.revoked_at;
            out.detail = who + " revoked on " + format_time(s.revoked_at) + " (" + s.source + ")";
            return out;
        }
        if (s.status == CertStatus::Unknown) {
            all_good = false;
            if (note.empty())
                note = "revocation status of the " + who + " not verified"
                       + (s.online_tried ? " (no embedded proof, and no usable answer from the network)"
                                         : " (no proof embedded in the document)");
        } else if (i == 0 && note.empty()) {
            note = "signer not revoked as of " + format_time(s.this_update) + " (" + s.source + ")";
        }
    }
    out.status = after_poe ? RevocationResult::RevokedAfterPoe
                 : all_good ? RevocationResult::Good
                            : RevocationResult::Unknown;
    out.detail = note;
    return out;
}

}

RevocationResult check_revocation(CMS_ContentInfo *cms, X509_STORE *store, time_t chain_time, time_t poe,
                                  RevocationData &rev, bool online)
{
    RevocationResult out;
    STACK_OF(CMS_SignerInfo) *sis = CMS_get0_SignerInfos(cms);
    if (!sis || sk_CMS_SignerInfo_num(sis) != 1)
        return out;
    STACK_OF(X509) *embedded = CMS_get1_certs(cms);
    CMS_set1_signers_certs(cms, embedded, 0);
    X509 *signer = nullptr;
    CMS_SignerInfo_get0_algs(sk_CMS_SignerInfo_value(sis, 0), nullptr, &signer, nullptr, nullptr);
    STACK_OF(X509) *untrusted = sk_X509_dup(embedded);
    for (int i = 0; i < sk_X509_num(rev.certs); i++)
        sk_X509_push(untrusted, sk_X509_value(rev.certs, i));
    Chain chain;
    if (signer)
        verify_chain(signer, untrusted, store, chain_time, chain);
    if (chain.ok)
        out = revocation_of_chain(chain.certs, untrusted, store, poe, rev, online);
    else
        out.detail = "the chain cannot be rebuilt for the revocation check";
    sk_X509_free(untrusted);
    sk_X509_pop_free(embedded, X509_free);
    return out;
}

TrustVerdict verify_signer(CMS_ContentInfo *cms, X509_STORE *store, time_t poe, time_t claimed, RevocationData &rev,
                           bool online)
{
    TrustVerdict v;
    STACK_OF(CMS_SignerInfo) *sis = CMS_get0_SignerInfos(cms);
    if (!sis || sk_CMS_SignerInfo_num(sis) != 1) {
        v.detail = "the signature does not have exactly one signer";
        return v;
    }
    CMS_SignerInfo *si = sk_CMS_SignerInfo_value(sis, 0);
    STACK_OF(X509) *embedded = CMS_get1_certs(cms);
    CMS_set1_signers_certs(cms, embedded, 0);
    X509 *signer = nullptr;
    CMS_SignerInfo_get0_algs(si, nullptr, &signer, nullptr, nullptr);
    if (!signer) {
        v.detail = "the signer's certificate is not included in the signature";
        sk_X509_pop_free(embedded, X509_free);
        return v;
    }
    uint32_t ku = X509_get_key_usage(signer);
    if (ku != UINT32_MAX && !(ku & (KU_DIGITAL_SIGNATURE | KU_NON_REPUDIATION))) {
        v.detail = "the certificate is not enabled for signing (keyUsage)";
        sk_X509_pop_free(embedded, X509_free);
        return v;
    }

    STACK_OF(X509) *untrusted = sk_X509_dup(embedded);
    for (int i = 0; i < sk_X509_num(rev.certs); i++)
        sk_X509_push(untrusted, sk_X509_value(rev.certs, i));

    Chain chain;
    verify_chain(signer, untrusted, store, 0, chain);
    if (!chain.ok && chain.error == X509_V_ERR_CERT_HAS_EXPIRED) {
        if (poe) {
            Chain at_poe;
            verify_chain(signer, untrusted, store, poe, at_poe);
            if (at_poe.ok) {
                std::swap(chain.certs, at_poe.certs);
                chain.ok = true;
                chain.anchor = at_poe.anchor;
                v.at_poe = true;
            }
        }
        if (!chain.ok) {
            v.status = TrustVerdict::ExpiredNoPoe;
            v.detail = poe ? "certificate expired, and not valid at the timestamp date either"
                           : "certificate expired, and no valid timestamp proves that the signature is earlier";

            if (claimed) {
                Chain at_claim;
                verify_chain(signer, untrusted, store, claimed, at_claim);
                v.detail += at_claim.ok ? "; the chain was valid at the date claimed by the signer ("
                                              + format_time(claimed) + "), which however is not proven"
                                        : "; the chain was not valid at the date claimed by the signer either";
            }
        }
    } else if (!chain.ok) {
        v.detail = X509_verify_cert_error_string(chain.error);
    }

    if (chain.ok) {
        v.status = TrustVerdict::Trusted;
        v.detail = "chain up to " + chain.anchor + (v.at_poe ? ", verified at the timestamp date" : "");
        RevocationResult r = revocation_of_chain(chain.certs, untrusted, store, poe, rev, online);
        v.revocation_detail = r.detail;
        if (r.status == RevocationResult::Revoked)
            v.status = TrustVerdict::Revoked;
        else
            v.revocation = r.status == RevocationResult::Good              ? TrustVerdict::RevGood
                           : r.status == RevocationResult::RevokedAfterPoe ? TrustVerdict::RevRevokedAfterPoe
                                                                            : TrustVerdict::RevUnknown;
    }
    sk_X509_free(untrusted);
    sk_X509_pop_free(embedded, X509_free);
    return v;
}
