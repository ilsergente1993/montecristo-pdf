#ifndef SIG_TYPES_H
#define SIG_TYPES_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SIG_STATUS_TRUSTED,
    SIG_STATUS_UNTRUSTED,
    SIG_STATUS_ALTERED,
    SIG_STATUS_UNVERIFIABLE
} SigStatus;

typedef enum {
    SIG_TRUST_TRUSTED,
    SIG_TRUST_SELF_SIGNED,
    SIG_TRUST_UNKNOWN_ISSUER,
    SIG_TRUST_OUT_OF_VALIDITY,
    SIG_TRUST_NO_CERTIFICATE,
    SIG_TRUST_ERROR,
    SIG_TRUST_REVOKED,
    SIG_TRUST_NOT_FOR_SIGNING
} SigTrust;

typedef enum {
    SIG_ANCHOR_NONE = 0,
    SIG_ANCHOR_USER_FOLDER,
    SIG_ANCHOR_EU_LIST
} SigAnchorOrigin;

typedef enum {
    SIG_REVOCATION_UNKNOWN,
    SIG_REVOCATION_GOOD,
    SIG_REVOCATION_REVOKED_AFTER_PROOF,
    SIG_REVOCATION_REVOKED
} SigRevocation;

typedef enum {
    SIG_REVSRC_NONE = 0,
    SIG_REVSRC_EMBEDDED,
    SIG_REVSRC_ONLINE
} SigRevocationSource;

typedef struct {
    char field_name[128];
    char signer_cn[256];
    char signer_org[256];
    char signer_country[8];
    int64_t signing_time;
    int changed_after;
    SigStatus status;
    SigTrust trust;
    SigAnchorOrigin anchor_origin;
    int digest_ok;

    int page_no;
    double x0, y0, x1, y1;
    int visible;

    int changes_analyzed;
    int changes_forbidden;
    int changes_count;
    int annotations_after;
    int trailing_data;
    int docmdp;
    char change_detail[160];

    int64_t proven_time;
    int trusted_at_proven_time;
    char tsa_name[96];

    SigRevocation revocation;
    int64_t revoked_at;
    SigRevocationSource revocation_source;
    char revocation_responder[96];
    int online_checked;
    int online_failed;
} SigInfo;

#ifdef __cplusplus
}
#endif

#endif
