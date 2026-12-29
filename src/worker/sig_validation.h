#pragma once

#include <ctime>
#include <string>
#include <vector>

#include <openssl/cms.h>
#include <openssl/ocsp.h>
#include <openssl/x509.h>

using Der = std::vector<unsigned char>;

struct TimestampResult {
    bool present = false;
    bool valid = false;
    time_t time = 0;
    std::string tsa;
    std::string detail;
};

TimestampResult verify_timestamp_token(const Der &token, const Der &data, X509_STORE *tsa_store);

TimestampResult verify_signature_timestamp(CMS_ContentInfo *cms, X509_STORE *tsa_store);

struct RevocationData {
    std::vector<OCSP_BASICRESP *> ocsps;
    std::vector<X509_CRL *> crls;
    STACK_OF(X509) *certs = nullptr;

    std::vector<OCSP_BASICRESP *> net_ocsps;
    std::vector<X509_CRL *> net_crls;

    int net_timeout_s = 6;
    int net_max_requests = 8;
    int net_budget_s = 20;
    int net_requests = 0;
    time_t net_deadline = 0;
    RevocationData();
    ~RevocationData();
    RevocationData(const RevocationData &) = delete;
    RevocationData &operator=(const RevocationData &) = delete;
    void add_ocsp_response(const Der &der);
    void add_crl(const Der &der);
    void add_cert(const Der &der);
};

void collect_adbe_revocation(CMS_ContentInfo *cms, RevocationData &out);

struct TrustVerdict {
    enum Status {
        Trusted,
        NotTrusted,
        ExpiredNoPoe,
        Revoked,
    } status = NotTrusted;
    bool at_poe = false;
    std::string detail;

    enum Rev { RevUnknown, RevGood, RevRevokedAfterPoe } revocation = RevUnknown;
    std::string revocation_detail;
};

TrustVerdict verify_signer(CMS_ContentInfo *cms, X509_STORE *store, time_t poe, time_t claimed, RevocationData &rev,
                           bool online);

struct RevocationResult {
    enum Status { Unknown, Good, RevokedAfterPoe, Revoked } status = Unknown;
    time_t revoked_at = 0;
    std::string detail;

    enum Source { NoSource, Embedded, Network } source = NoSource;
    std::string responder;
    bool online_failed = false;
};
RevocationResult check_revocation(CMS_ContentInfo *cms, X509_STORE *store, time_t chain_time, time_t poe,
                                  RevocationData &rev, bool online);

std::string format_time(time_t t);

#ifdef PDFVIEWER_WITH_NETWORK

bool sig_net_address_is_public(const unsigned char *raw, size_t len);

bool sig_net_url_allowed(const std::string &url, std::string &host, std::string &port, std::string &path);

void sig_net_cache_clear();
#endif
