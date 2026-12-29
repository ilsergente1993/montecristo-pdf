#include "sig_verify.h"

#include <glib.h>

extern "C" {
#include <mupdf/helpers/pkcs7-openssl.h>
}
#include "page_load.h"

#include <openssl/asn1.h>
#include <openssl/bio.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/pkcs7.h>
#include <openssl/cms.h>
#include <openssl/x509.h>
#include <openssl/x509_vfy.h>
#include <openssl/x509v3.h>

#include <stdio.h>
#include <string.h>
#include <time.h>

#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "sig_net_caps.h"
#include "sig_revisions.h"
#include "sig_validation.h"

struct SigTrustStore {
    X509_STORE *store;
    int count;
    std::set<std::string> user_digests;
    std::set<std::string> eu_digests;
};

SigTrustStore *sig_trust_store_new(void) {
    SigTrustStore *s = new SigTrustStore();
    s->store = X509_STORE_new();
    if (!s->store) {
        delete s;
        return NULL;
    }

    X509_STORE_set_flags(s->store, X509_V_FLAG_PARTIAL_CHAIN);
    return s;
}

void sig_trust_store_free(SigTrustStore *store) {
    if (!store) return;
    X509_STORE_free(store->store);
    delete store;
}

int sig_trust_store_count(const SigTrustStore *store) {
    return store ? store->count : 0;
}

static int store_add_x509(SigTrustStore *store, X509 *cert, SigAnchorOrigin origin) {
    int ok = X509_STORE_add_cert(store->store, cert);
    ERR_clear_error();
    if (ok) {
        store->count++;
        unsigned char md[EVP_MAX_MD_SIZE];
        unsigned int mdlen = 0;
        if (X509_digest(cert, EVP_sha256(), md, &mdlen) == 1) {
            std::string d((const char *)md, mdlen);
            if (origin == SIG_ANCHOR_EU_LIST) store->eu_digests.insert(d);
            else store->user_digests.insert(d);
        }
    }
    return ok ? 1 : 0;
}

static int store_add_buffer(SigTrustStore *store, const char *data, size_t len, SigAnchorOrigin origin) {
    if (!data || len == 0 || len > SIG_MAX_TRUST_FILE_BYTES) return 0;
    int added = 0;
    BIO *bio = BIO_new_mem_buf(data, (int)len);
    if (!bio) return 0;

    X509 *cert;
    int seen = 0;
    while (seen < SIG_MAX_TRUST_CERTS_PER_SOURCE && (cert = PEM_read_bio_X509(bio, NULL, NULL, NULL)) != NULL) {
        seen++;
        added += store_add_x509(store, cert, origin);
        X509_free(cert);
    }
    ERR_clear_error();

    if (seen == 0) {
        BIO_reset(bio);
        cert = d2i_X509_bio(bio, NULL);
        if (cert) {
            added += store_add_x509(store, cert, origin);
            X509_free(cert);
        }
        ERR_clear_error();
    }
    BIO_free(bio);
    return added;
}

int sig_trust_store_add_pem_data(SigTrustStore *store, const char *data, size_t len, SigAnchorOrigin origin) {
    if (!store) return 0;
    return store_add_buffer(store, data, len, origin);
}

int sig_trust_store_add_file(SigTrustStore *store, const char *path) {
    if (!store || !path) return 0;

    gchar *data = NULL;
    gsize len = 0;
    if (!g_file_get_contents(path, &data, &len, NULL)) return 0;
    int added = store_add_buffer(store, data, (size_t)len, SIG_ANCHOR_USER_FOLDER);
    g_free(data);
    return added;
}

int sig_trust_store_add_dir(SigTrustStore *store, const char *dir) {
    if (!store || !dir) return 0;
    GDir *d = g_dir_open(dir, 0, NULL);
    if (!d) return 0;

    int total = 0, files = 0;
    const gchar *name;

    while ((name = g_dir_read_name(d)) != NULL && files < 1024) {
        gchar *full = g_build_filename(dir, name, NULL);
        if (g_file_test(full, G_FILE_TEST_IS_REGULAR)) {
            files++;
            total += sig_trust_store_add_file(store, full);
        }
        g_free(full);
    }
    g_dir_close(d);
    return total;
}

static int64_t asn1_time_to_unix(const ASN1_TIME *t) {
    ASN1_TIME *epoch = ASN1_TIME_set(NULL, 0);
    if (!epoch) return 0;
    int days = 0, secs = 0;
    int64_t out = 0;
    if (ASN1_TIME_diff(&days, &secs, epoch, t)) out = (int64_t)days * 86400 + secs;
    ASN1_STRING_free(epoch);
    return out;
}

static int64_t pkcs7_signing_time(PKCS7 *p7) {
    STACK_OF(PKCS7_SIGNER_INFO) *sis = PKCS7_get_signer_info(p7);
    if (!sis || sk_PKCS7_SIGNER_INFO_num(sis) < 1) return 0;
    PKCS7_SIGNER_INFO *si = sk_PKCS7_SIGNER_INFO_value(sis, 0);
    const ASN1_TYPE *attr = PKCS7_get_signed_attribute(si, NID_pkcs9_signingTime);
    if (!attr) return 0;
    if (attr->type != V_ASN1_UTCTIME && attr->type != V_ASN1_GENERALIZEDTIME) return 0;
    return asn1_time_to_unix(attr->value.utctime);
}

static SigAnchorOrigin anchor_origin_of(const SigTrustStore *store, X509_STORE_CTX *ctx) {
    STACK_OF(X509) *chain = X509_STORE_CTX_get0_chain(ctx);
    int n = chain ? sk_X509_num(chain) : 0;
    if (!store || n < 1) return SIG_ANCHOR_USER_FOLDER;
    unsigned char md[EVP_MAX_MD_SIZE];
    unsigned int mdlen = 0;
    if (X509_digest(sk_X509_value(chain, n - 1), EVP_sha256(), md, &mdlen) != 1) return SIG_ANCHOR_USER_FOLDER;
    std::string d((const char *)md, mdlen);
    if (store->user_digests.count(d)) return SIG_ANCHOR_USER_FOLDER;
    return store->eu_digests.count(d) ? SIG_ANCHOR_EU_LIST : SIG_ANCHOR_USER_FOLDER;
}

SigTrust sig_check_trust(const SigTrustStore *store, const unsigned char *pkcs7, size_t len,
                         int64_t at_time, int64_t *signing_time_out) {
    return sig_check_trust_origin(store, pkcs7, len, at_time, signing_time_out, NULL);
}

SigTrust sig_check_trust_origin(const SigTrustStore *store, const unsigned char *pkcs7, size_t len,
                                int64_t at_time, int64_t *signing_time_out, SigAnchorOrigin *origin_out) {
    if (signing_time_out) *signing_time_out = 0;
    if (origin_out) *origin_out = SIG_ANCHOR_NONE;
    if (!pkcs7 || len == 0 || len > SIG_MAX_PKCS7_BYTES) return SIG_TRUST_ERROR;

    SigTrust result = SIG_TRUST_ERROR;
    BIO *bio = BIO_new_mem_buf(pkcs7, (int)len);
    PKCS7 *p7 = bio ? d2i_PKCS7_bio(bio, NULL) : NULL;
    STACK_OF(X509) *signers = NULL;
    X509_STORE_CTX *ctx = NULL;

    X509_STORE *empty = NULL;

    if (!p7 || !PKCS7_type_is_signed(p7)) goto done;

    {
        int64_t stime = pkcs7_signing_time(p7);
        if (signing_time_out) *signing_time_out = stime;

        signers = PKCS7_get0_signers(p7, NULL, 0);
        if (!signers || sk_X509_num(signers) < 1) {
            result = SIG_TRUST_NO_CERTIFICATE;
            goto done;
        }
        X509 *leaf = sk_X509_value(signers, 0);

        uint32_t ku = X509_get_key_usage(leaf);
        if (ku != UINT32_MAX && !(ku & (KU_DIGITAL_SIGNATURE | KU_NON_REPUDIATION))) {
            result = SIG_TRUST_NOT_FOR_SIGNING;
            goto done;
        }

        X509_STORE *st = store ? store->store : NULL;
        if (!st) {
            empty = X509_STORE_new();
            st = empty;
        }
        ctx = X509_STORE_CTX_new();
        if (!ctx || !st) goto done;

        if (!X509_STORE_CTX_init(ctx, st, leaf, p7->d.sign->cert)) goto done;

        int64_t when = at_time ? at_time : (int64_t)time(NULL);
        X509_STORE_CTX_set_time(ctx, 0, (time_t)when);

        X509_STORE_CTX_set_flags(ctx, X509_V_FLAG_PARTIAL_CHAIN);

        if (X509_verify_cert(ctx) == 1) {
            result = SIG_TRUST_TRUSTED;
            if (origin_out) *origin_out = anchor_origin_of(store, ctx);
        } else {
            switch (X509_STORE_CTX_get_error(ctx)) {
            case X509_V_ERR_DEPTH_ZERO_SELF_SIGNED_CERT:
                result = SIG_TRUST_SELF_SIGNED;
                break;
            case X509_V_ERR_SELF_SIGNED_CERT_IN_CHAIN:
            case X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT:
            case X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT_LOCALLY:
                result = SIG_TRUST_UNKNOWN_ISSUER;
                break;
            case X509_V_ERR_CERT_HAS_EXPIRED:
            case X509_V_ERR_CERT_NOT_YET_VALID:
                result = SIG_TRUST_OUT_OF_VALIDITY;
                break;
            default:
                result = SIG_TRUST_ERROR;
                break;
            }
        }
    }

done:
    ERR_clear_error();
    X509_STORE_CTX_free(ctx);
    X509_STORE_free(empty);
    if (signers) sk_X509_free(signers);
    PKCS7_free(p7);
    BIO_free(bio);
    return result;
}

namespace {

void copy_str(char *dst, size_t cap, const char *src) {
    g_strlcpy(dst, src ? src : "", cap);
}

struct DocTimestamp {
    int64_t end;
    time_t time;
};

struct Walk {
    fz_context *ctx;
    pdf_document *doc;
    const SigTrustStore *store;
    pdf_pkcs7_verifier *verifier;
    SigInfo *out;
    int max;
    int n;
    int visited;

    int page_budget;

    X509_STORE *tsa;
    const std::vector<DocTimestamp> *doc_ts;
    RevocationData *rev;
    bool online;
    std::set<int> seen;
};

bool owns_widget(fz_context *ctx, pdf_obj *field, pdf_obj *widget_obj) {
    int wn = pdf_to_num(ctx, widget_obj);
    if (wn <= 0) return false;
    if (pdf_to_num(ctx, field) == wn) return true;
    pdf_obj *kids = pdf_dict_get(ctx, field, PDF_NAME(Kids));
    int nk = pdf_array_len(ctx, kids);
    for (int i = 0; i < nk; i++)
        if (pdf_to_num(ctx, pdf_array_get(ctx, kids, i)) == wn) return true;
    return false;
}

bool locate_on_page(fz_context *ctx, pdf_document *doc, pdf_obj *field, int pno, SigInfo &info) {
    volatile bool found = false;
    pdf_page *page = NULL;
    fz_var(page);
    fz_try(ctx) {
        page = page_load_pdf(ctx, doc, pno);
        for (pdf_annot *w = pdf_first_widget(ctx, page); w && !found; w = pdf_next_widget(ctx, w)) {
            if (!owns_widget(ctx, field, pdf_annot_obj(ctx, w))) continue;

            fz_rect r = pdf_bound_widget(ctx, w);
            info.page_no = pno;
            info.x0 = r.x0; info.y0 = r.y0; info.x1 = r.x1; info.y1 = r.y1;

            info.visible = (r.x1 - r.x0 >= 2.0f && r.y1 - r.y0 >= 2.0f) ? 1 : 0;

            int flags = pdf_annot_flags(ctx, w);
            if (flags & (PDF_ANNOT_IS_HIDDEN | PDF_ANNOT_IS_NO_VIEW)) info.visible = 0;
            found = true;
        }
    }
    fz_always(ctx) {
        fz_drop_page(ctx, (fz_page *)page);
    }
    fz_catch(ctx) {
        found = false;
    }
    return found;
}

void locate_signature(fz_context *ctx, pdf_document *doc, pdf_obj *field, SigInfo &info, int &page_budget) {
    info.page_no = -1;
    info.visible = 0;

    pdf_obj *p = pdf_dict_get(ctx, field, PDF_NAME(P));
    if (!p) {
        pdf_obj *kids = pdf_dict_get(ctx, field, PDF_NAME(Kids));
        if (pdf_array_len(ctx, kids) > 0) p = pdf_dict_get(ctx, pdf_array_get(ctx, kids, 0), PDF_NAME(P));
    }
    if (p) {
        volatile int pno = -1;
        fz_try(ctx) { pno = pdf_lookup_page_number(ctx, doc, p); }
        fz_catch(ctx) { pno = -1; }
        if (pno >= 0) {
            if (page_budget > 0) page_budget--;
            if (locate_on_page(ctx, doc, field, pno, info)) return;
        }
    }

    volatile int total = 0;
    fz_try(ctx) { total = pdf_count_pages(ctx, doc); }
    fz_catch(ctx) { total = 0; }
    if (total > SIG_MAX_PAGES_SCANNED) total = SIG_MAX_PAGES_SCANNED;
    for (int pno = 0; pno < total && page_budget > 0; pno++) {
        page_budget--;
        if (locate_on_page(ctx, doc, field, pno, info)) return;
    }
}

extern "C" bool sig_byte_ranges_check(const int64_t *off, const uint64_t *len, int n, int64_t file_size,
                                       int64_t *end) {
    int64_t far_end = 0, prev_end = 0;
    bool ok = n > 0;
    for (int i = 0; ok && i < n; i++) {
        if (off[i] < 0 || len[i] > (uint64_t)INT64_MAX) { ok = false; break; }
        int64_t l = (int64_t)len[i];
        if (off[i] > INT64_MAX - l) { ok = false; break; }
        int64_t e = off[i] + l;
        if (file_size >= 0 && e > file_size) { ok = false; break; }
        if (i > 0 && off[i] < prev_end) { ok = false; break; }
        prev_end = e;
        if (e > far_end) far_end = e;
    }
    if (end) *end = ok ? far_end : 0;
    return ok;
}

int read_byte_ranges(fz_context *ctx, pdf_document *doc, pdf_obj *field, int64_t *off, uint64_t *len) {
    fz_range ranges[8];
    int nr = pdf_signature_byte_range(ctx, doc, field, NULL);
    if (nr <= 0 || nr > 8) return 0;
    pdf_signature_byte_range(ctx, doc, field, ranges);
    for (int i = 0; i < nr; i++) { off[i] = ranges[i].offset; len[i] = ranges[i].length; }
    return nr;
}

int64_t signed_end_of(fz_context *ctx, pdf_document *doc, pdf_obj *field) {
    int64_t off[8];
    uint64_t len[8];
    int nr = read_byte_ranges(ctx, doc, field, off, len);
    int64_t end = 0;
    if (nr <= 0 || !sig_byte_ranges_check(off, len, nr, doc->file_size > 0 ? doc->file_size : -1, &end)) return 0;
    return end;
}

bool byte_ranges_well_formed(fz_context *ctx, pdf_document *doc, pdf_obj *field) {
    int64_t off[8];
    uint64_t len[8];
    int nr = read_byte_ranges(ctx, doc, field, off, len);
    if (nr <= 0) return true;
    return sig_byte_ranges_check(off, len, nr, doc->file_size > 0 ? doc->file_size : -1, NULL);
}

void verify_one_after(Walk &w, pdf_obj *field, SigInfo &info, pdf_signature_error dig,
                      const unsigned char *contents, size_t clen, int64_t end) {

    if (dig == PDF_SIGNATURE_ERROR_OKAY && end > 0) {
        RevisionReport rep = analyze_revisions(w.ctx, w.doc, field, end);
        info.changes_analyzed = rep.analyzed ? 1 : 0;
        info.changes_forbidden = (rep.analyzed && !rep.permitted) ? 1 : 0;
        info.changes_count = (int)rep.changes.size();
        info.trailing_data = rep.trailing_data ? 1 : 0;
        info.docmdp = rep.docmdp;
        for (const Change &c : rep.changes)
            if (c.kind == ChangeKind::Annotation) info.annotations_after++;
        if (!rep.analyzed) {
            copy_str(info.change_detail, sizeof(info.change_detail), rep.error.c_str());
        } else {
            for (const Change &c : rep.changes)
                if (c.kind == ChangeKind::Forbidden) {
                    copy_str(info.change_detail, sizeof(info.change_detail), c.what.c_str());
                    break;
                }
        }
    }

    int64_t stime = 0;
    SigAnchorOrigin origin = SIG_ANCHOR_NONE;
    info.trust = sig_check_trust_origin(w.store, contents, clen, 0, &stime, &origin);
    info.signing_time = stime;

    const unsigned char *p = contents;
    CMS_ContentInfo *cms = (contents && clen) ? d2i_CMS_ContentInfo(NULL, &p, (long)clen) : NULL;
    ERR_clear_error();
    if (cms) {

        TimestampResult ts = verify_signature_timestamp(cms, w.tsa);
        time_t poe = ts.valid ? ts.time : 0;
        if (ts.valid) copy_str(info.tsa_name, sizeof(info.tsa_name), ts.tsa.c_str());
        for (const DocTimestamp &d : *w.doc_ts)
            if (d.end >= end && (!poe || d.time < poe)) poe = d.time;
        info.proven_time = (int64_t)poe;

        if (info.trust == SIG_TRUST_OUT_OF_VALIDITY && poe) {
            if (sig_check_trust_origin(w.store, contents, clen, (int64_t)poe, NULL, &origin) == SIG_TRUST_TRUSTED) {
                info.trust = SIG_TRUST_TRUSTED;
                info.trusted_at_proven_time = 1;
            }
        }

        if (info.trust == SIG_TRUST_TRUSTED && w.store) {
            collect_adbe_revocation(cms, *w.rev);
            RevocationResult r = check_revocation(cms, w.store->store,
                                                  info.trusted_at_proven_time ? poe : 0, poe, *w.rev, w.online);
            info.revoked_at = (int64_t)r.revoked_at;
            info.revocation_source = r.source == RevocationResult::Network    ? SIG_REVSRC_ONLINE
                                     : r.source == RevocationResult::Embedded ? SIG_REVSRC_EMBEDDED
                                                                              : SIG_REVSRC_NONE;
            copy_str(info.revocation_responder, sizeof(info.revocation_responder), r.responder.c_str());
            info.online_failed = r.online_failed ? 1 : 0;
            switch (r.status) {
                case RevocationResult::Good:            info.revocation = SIG_REVOCATION_GOOD; break;
                case RevocationResult::RevokedAfterPoe: info.revocation = SIG_REVOCATION_REVOKED_AFTER_PROOF; break;
                case RevocationResult::Revoked:
                    info.revocation = SIG_REVOCATION_REVOKED;
                    info.trust = SIG_TRUST_REVOKED;
                    break;
                case RevocationResult::Unknown:         info.revocation = SIG_REVOCATION_UNKNOWN; break;
            }
        }
        CMS_ContentInfo_free(cms);
    }
    info.online_checked = w.online ? 1 : 0;

    info.anchor_origin = (info.trust == SIG_TRUST_TRUSTED) ? origin : SIG_ANCHOR_NONE;

    if (dig == PDF_SIGNATURE_ERROR_DIGEST_FAILURE) {
        info.status = SIG_STATUS_ALTERED;
    } else if (dig != PDF_SIGNATURE_ERROR_OKAY) {
        info.status = SIG_STATUS_UNVERIFIABLE;
    } else {
        info.status = (info.trust == SIG_TRUST_TRUSTED) ? SIG_STATUS_TRUSTED : SIG_STATUS_UNTRUSTED;
    }
}

void verify_one(Walk &w, pdf_obj *field) {
    fz_context *ctx = w.ctx;
    SigInfo info;
    memset(&info, 0, sizeof(info));
    info.status = SIG_STATUS_UNVERIFIABLE;
    info.trust = SIG_TRUST_ERROR;
    info.page_no = -1;

    char *contents = NULL;
    size_t clen = 0;
    int64_t end = 0;
    pdf_signature_error dig = PDF_SIGNATURE_ERROR_UNKNOWN;
    int read_ok = 0;
    fz_var(contents);
    fz_var(clen);
    fz_var(end);
    fz_var(dig);
    fz_var(read_ok);
    fz_try(ctx) {
        char *name = pdf_load_field_name(ctx, field);
        copy_str(info.field_name, sizeof(info.field_name), name);
        fz_free(ctx, name);

        pdf_pkcs7_distinguished_name *dn = pdf_signature_get_signatory(ctx, w.verifier, w.doc, field);
        if (dn) {
            copy_str(info.signer_cn, sizeof(info.signer_cn), dn->cn);
            copy_str(info.signer_org, sizeof(info.signer_org), dn->o);
            copy_str(info.signer_country, sizeof(info.signer_country), dn->c);
            pdf_signature_drop_distinguished_name(ctx, dn);
        }

        dig = pdf_check_digest(ctx, w.verifier, w.doc, field);

        if (!strcmp(pdf_to_name(ctx, pdf_dict_get(ctx, pdf_dict_get(ctx, field, PDF_NAME(V)), PDF_NAME(SubFilter))),
                    "adbe.pkcs7.sha1"))
            dig = PDF_SIGNATURE_ERROR_UNKNOWN;
        if (!byte_ranges_well_formed(ctx, w.doc, field))
            dig = PDF_SIGNATURE_ERROR_UNKNOWN;
        info.digest_ok = (dig == PDF_SIGNATURE_ERROR_OKAY);
        info.changed_after = pdf_signature_incremental_change_since_signing(ctx, w.doc, field) ? 1 : 0;
        end = signed_end_of(ctx, w.doc, field);

        locate_signature(ctx, w.doc, field, info, w.page_budget);

        clen = pdf_signature_contents(ctx, w.doc, field, &contents);
        read_ok = 1;
    }
    fz_catch(ctx) {

        info.status = SIG_STATUS_UNVERIFIABLE;
    }

    if (read_ok)
        verify_one_after(w, field, info, dig, (const unsigned char *)contents, clen, end);
    fz_free(ctx, contents);
    w.out[w.n++] = info;
}

pdf_obj *inherited(fz_context *ctx, pdf_obj *node, pdf_obj *key) {
    pdf_obj *v = NULL;
    fz_var(v);
    fz_try(ctx) { v = pdf_dict_get_inheritable(ctx, node, key); }
    fz_catch(ctx) { v = NULL; }
    return v;
}

bool is_signed(fz_context *ctx, pdf_document *doc, pdf_obj *node) {
    int s = 0;
    fz_var(s);
    fz_try(ctx) { s = pdf_signature_is_signed(ctx, doc, node); }
    fz_catch(ctx) { s = 0; }
    return s != 0;
}

void walk_fields(Walk &w, pdf_obj *node, int depth) {
    fz_context *ctx = w.ctx;
    if (!node || depth > SIG_MAX_FIELD_DEPTH) return;
    if (w.n >= w.max || w.n >= SIG_MAX_SIGNATURES) return;
    if (++w.visited > SIG_MAX_FIELDS_VISITED) return;
    if (!pdf_is_dict(ctx, node)) return;

    int num = pdf_to_num(ctx, node);
    if (num > 0 && !w.seen.insert(num).second) return;

    pdf_obj *ft = inherited(ctx, node, PDF_NAME(FT));
    if (pdf_name_eq(ctx, ft, PDF_NAME(Sig)) && is_signed(ctx, w.doc, node)) {
        verify_one(w, node);

        return;
    }

    pdf_obj *kids = pdf_dict_get(ctx, node, PDF_NAME(Kids));
    int nk = pdf_array_len(ctx, kids);
    for (int i = 0; i < nk; i++) walk_fields(w, pdf_array_get(ctx, kids, i), depth + 1);
}

}

namespace {

std::vector<unsigned char> stream_bytes(fz_context *ctx, pdf_obj *ref, size_t &budget) {
    size_t cap = sig_dss_stream_cap(budget);
    fz_stream *stm = NULL;
    fz_buffer *buf = NULL;
    fz_var(stm);
    fz_var(buf);
    fz_try(ctx) {
        stm = pdf_open_stream(ctx, ref);
        buf = fz_new_buffer(ctx, 4096);

        unsigned char chunk[4096];
        size_t got;
        while ((got = fz_read(ctx, stm, chunk, sizeof chunk)) > 0) {
            fz_append_data(ctx, buf, chunk, got);
            if (fz_buffer_storage(ctx, buf, NULL) > cap) break;
        }
    }
    fz_always(ctx) { fz_drop_stream(ctx, stm); }
    fz_catch(ctx) { fz_drop_buffer(ctx, buf); buf = NULL; }
    unsigned char *data = NULL;
    size_t len = buf ? fz_buffer_storage(ctx, buf, &data) : 0;
    std::vector<unsigned char> out;
    if (sig_dss_charge(len, cap, &budget)) out.assign(data, data + len);
    fz_drop_buffer(ctx, buf);
    return out;
}

void collect_dss(fz_context *ctx, pdf_document *doc, RevocationData &rev) {
    pdf_obj *dss = pdf_dict_gets(ctx, pdf_dict_get(ctx, pdf_trailer(ctx, doc), PDF_NAME(Root)), "DSS");
    if (!dss) return;
    size_t budget = SIG_DSS_MAX_TOTAL_BYTES;
    pdf_obj *arr;
    arr = pdf_dict_gets(ctx, dss, "Certs");
    for (int i = 0, n = pdf_array_len(ctx, arr); i < n && i < SIG_DSS_MAX_ARRAY_ITEMS && budget > 0; i++)
        rev.add_cert(stream_bytes(ctx, pdf_array_get(ctx, arr, i), budget));
    arr = pdf_dict_gets(ctx, dss, "OCSPs");
    for (int i = 0, n = pdf_array_len(ctx, arr); i < n && i < SIG_DSS_MAX_ARRAY_ITEMS && budget > 0; i++)
        rev.add_ocsp_response(stream_bytes(ctx, pdf_array_get(ctx, arr, i), budget));
    arr = pdf_dict_gets(ctx, dss, "CRLs");
    for (int i = 0, n = pdf_array_len(ctx, arr); i < n && i < SIG_DSS_MAX_ARRAY_ITEMS && budget > 0; i++)
        rev.add_crl(stream_bytes(ctx, pdf_array_get(ctx, arr, i), budget));
}

bool read_doc_timestamp(fz_context *ctx, pdf_document *doc, pdf_obj *field, std::vector<unsigned char> &token,
                        std::vector<unsigned char> &data, int64_t &end) {
    char *contents = NULL;
    size_t clen = 0;
    fz_stream *stm = NULL;
    fz_buffer *buf = NULL;
    int ok = 0;
    fz_var(contents);
    fz_var(clen);
    fz_var(stm);
    fz_var(buf);
    fz_var(ok);
    fz_try(ctx) {
        clen = pdf_signature_contents(ctx, doc, field, &contents);
        end = signed_end_of(ctx, doc, field);
        stm = pdf_signature_hash_bytes(ctx, doc, field);
        buf = fz_read_all(ctx, stm, 0);
        ok = clen > 0 && clen <= SIG_MAX_PKCS7_BYTES && end > 0;
    }
    fz_always(ctx) { fz_drop_stream(ctx, stm); }
    fz_catch(ctx) { ok = 0; }
    if (ok) {
        unsigned char *d = NULL;
        size_t n = fz_buffer_storage(ctx, buf, &d);
        token.assign((unsigned char *)contents, (unsigned char *)contents + clen);
        data.assign(d, d + n);
    }
    fz_drop_buffer(ctx, buf);
    fz_free(ctx, contents);
    return ok != 0;
}

void collect_doc_timestamps(fz_context *ctx, pdf_document *doc, pdf_obj *node, int depth, int &visited,
                            X509_STORE *tsa, std::vector<DocTimestamp> &out) {
    if (!node || depth > SIG_MAX_FIELD_DEPTH || ++visited > SIG_MAX_FIELDS_VISITED) return;
    if (!pdf_is_dict(ctx, node) || out.size() >= SIG_MAX_SIGNATURES) return;
    pdf_obj *vt = pdf_dict_get(ctx, inherited(ctx, node, PDF_NAME(V)), PDF_NAME(Type));
    if (pdf_name_eq(ctx, inherited(ctx, node, PDF_NAME(FT)), PDF_NAME(Sig)) && pdf_is_name(ctx, vt)
        && !strcmp(pdf_to_name(ctx, vt), "DocTimeStamp")) {
        std::vector<unsigned char> token, data;
        int64_t end = 0;
        if (read_doc_timestamp(ctx, doc, node, token, data, end)) {
            TimestampResult ts = verify_timestamp_token(token, data, tsa);
            if (ts.valid) out.push_back({end, ts.time});
        }
        return;
    }
    pdf_obj *kids = pdf_dict_get(ctx, node, PDF_NAME(Kids));
    for (int i = 0, nk = pdf_array_len(ctx, kids); i < nk; i++)
        collect_doc_timestamps(ctx, doc, pdf_array_get(ctx, kids, i), depth + 1, visited, tsa, out);
}

pdf_pkcs7_verifier *new_verifier(fz_context *ctx) {
    pdf_pkcs7_verifier *v = NULL;
    fz_var(v);
    fz_try(ctx) { v = pkcs7_openssl_new_verifier(ctx); }
    fz_catch(ctx) { v = NULL; }
    return v;
}

}

namespace {

bool has_signature_field(fz_context *ctx, pdf_obj *node, int depth, int &visited, std::set<int> &seen) {
    if (!node || depth > SIG_MAX_FIELD_DEPTH || ++visited > SIG_MAX_FIELDS_VISITED) return false;
    if (!pdf_is_dict(ctx, node)) return false;
    int num = pdf_to_num(ctx, node);
    if (num > 0 && !seen.insert(num).second) return false;
    if (pdf_name_eq(ctx, inherited(ctx, node, PDF_NAME(FT)), PDF_NAME(Sig))
        && pdf_is_dict(ctx, inherited(ctx, node, PDF_NAME(V))))
        return true;
    pdf_obj *kids = pdf_dict_get(ctx, node, PDF_NAME(Kids));
    for (int i = 0, nk = pdf_array_len(ctx, kids); i < nk; i++)
        if (has_signature_field(ctx, pdf_array_get(ctx, kids, i), depth + 1, visited, seen)) return true;
    return false;
}

void count_signed(fz_context *ctx, pdf_document *doc, pdf_obj *node, int depth, int &visited,
                  std::set<int> &seen, int &n) {
    if (!node || depth > SIG_MAX_FIELD_DEPTH || n >= SIG_MAX_SIGNATURES) return;
    if (++visited > SIG_MAX_FIELDS_VISITED) return;
    if (!pdf_is_dict(ctx, node)) return;
    int num = pdf_to_num(ctx, node);
    if (num > 0 && !seen.insert(num).second) return;
    if (pdf_name_eq(ctx, inherited(ctx, node, PDF_NAME(FT)), PDF_NAME(Sig))
        && is_signed(ctx, doc, node)) {
        n++;
        return;
    }
    pdf_obj *kids = pdf_dict_get(ctx, node, PDF_NAME(Kids));
    for (int i = 0, nk = pdf_array_len(ctx, kids); i < nk; i++)
        count_signed(ctx, doc, pdf_array_get(ctx, kids, i), depth + 1, visited, seen, n);
}

}

int sig_count_signed_fields(fz_context *ctx, pdf_document *doc) {
    if (!ctx || !doc) return 0;

    int n = 0, visited = 0;
    std::set<int> seen;
    fz_try(ctx) {
        pdf_obj *fields = pdf_dict_getp(ctx, pdf_trailer(ctx, doc), "Root/AcroForm/Fields");
        for (int i = 0, nf = pdf_array_len(ctx, fields); i < nf; i++)
            count_signed(ctx, doc, pdf_array_get(ctx, fields, i), 0, visited, seen, n);
    }
    fz_catch(ctx) {

    }
    return n;
}

int sig_document_has_signature_fields(fz_context *ctx, pdf_document *doc) {
    if (!ctx || !doc) return 0;
    pdf_obj *fields = pdf_dict_getp(ctx, pdf_trailer(ctx, doc), "Root/AcroForm/Fields");
    std::set<int> seen;
    int visited = 0;
    for (int i = 0, nf = pdf_array_len(ctx, fields); i < nf; i++)
        if (has_signature_field(ctx, pdf_array_get(ctx, fields, i), 0, visited, seen)) return 1;
    return 0;
}

int sig_verify_document(fz_context *ctx, pdf_document *doc, const SigTrustStore *store,
                        SigInfo *out, int max) {
    return sig_verify_document_with_tsa(ctx, doc, store, NULL, out, max);
}

int sig_verify_document_with_tsa(fz_context *ctx, pdf_document *doc, const SigTrustStore *store,
                                 const SigTrustStore *tsa, SigInfo *out, int max) {
    return sig_verify_document_online(ctx, doc, store, tsa, out, max, 0);
}

int sig_verify_document_online(fz_context *ctx, pdf_document *doc, const SigTrustStore *store,
                               const SigTrustStore *tsa, SigInfo *out, int max, int online) {
    if (!ctx || !doc || !out || max <= 0) return 0;

    X509_STORE *tsa_store = tsa ? tsa->store : NULL;
    X509_STORE *empty_tsa = NULL;
    if (!tsa_store) tsa_store = empty_tsa = X509_STORE_new();
    if (!tsa_store) return 0;

    pdf_obj *fields = pdf_dict_getp(ctx, pdf_trailer(ctx, doc), "Root/AcroForm/Fields");
    int nf = pdf_array_len(ctx, fields);

    RevocationData rev;
    collect_dss(ctx, doc, rev);
    std::vector<DocTimestamp> doc_ts;
    int visited = 0;
    for (int i = 0; i < nf; i++)
        collect_doc_timestamps(ctx, doc, pdf_array_get(ctx, fields, i), 0, visited, tsa_store, doc_ts);

#ifdef PDFVIEWER_WITH_NETWORK
    bool use_network = online != 0;
#else
    (void)online;
    bool use_network = false;
#endif
    Walk w = {ctx, doc, store, NULL, out, max, 0, 0, SIG_MAX_PAGES_SCANNED, tsa_store, &doc_ts, &rev, use_network, {}};
    pdf_pkcs7_verifier *verifier = new_verifier(ctx);
    if (verifier) {
        w.verifier = verifier;
        for (int i = 0; i < nf; i++) walk_fields(w, pdf_array_get(ctx, fields, i), 0);
        pdf_drop_verifier(ctx, verifier);
    }
    X509_STORE_free(empty_tsa);
    return w.n;
}
