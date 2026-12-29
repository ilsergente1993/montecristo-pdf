#ifndef EU_TRUST_LIST_H
#define EU_TRUST_LIST_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct SigTrustStore SigTrustStore;

typedef struct {
    int64_t generated;
    int cas;
    int tsa;
    int lotl_sequence;
    char unavailable[64];
} EuTrustListInfo;

int eu_trust_list_info(EuTrustListInfo *out);

int eu_trust_list_age_days(int64_t now);

#define EU_TRUST_LIST_STALE_DAYS 180

int eu_trust_list_load_cas(SigTrustStore *store);

int eu_trust_list_load_tsa(SigTrustStore *store);

#ifdef __cplusplus
}
#endif

#endif
