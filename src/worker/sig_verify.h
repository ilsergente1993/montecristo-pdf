#ifndef SIG_VERIFY_H
#define SIG_VERIFY_H

#include <stddef.h>
#include <stdint.h>

#include <mupdf/fitz.h>
#include <mupdf/pdf.h>

#include "../core/sig_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SIG_MAX_SIGNATURES 64
#define SIG_MAX_FIELDS_VISITED 8192
#define SIG_MAX_FIELD_DEPTH 16
#define SIG_MAX_PKCS7_BYTES (1024 * 1024)

#define SIG_MAX_TRUST_FILE_BYTES (16 * 1024 * 1024)

#define SIG_MAX_TRUST_CERTS_PER_SOURCE 8192

#define SIG_MAX_PAGES_SCANNED 500

typedef struct SigTrustStore SigTrustStore;

SigTrustStore *sig_trust_store_new(void);
void sig_trust_store_free(SigTrustStore *store);

int sig_trust_store_add_pem_data(SigTrustStore *store, const char *data, size_t len, SigAnchorOrigin origin);

int sig_trust_store_add_file(SigTrustStore *store, const char *path);

int sig_trust_store_add_dir(SigTrustStore *store, const char *dir);

int sig_trust_store_count(const SigTrustStore *store);

SigTrust sig_check_trust(const SigTrustStore *store, const unsigned char *pkcs7, size_t len,
                         int64_t at_time, int64_t *signing_time_out);

SigTrust sig_check_trust_origin(const SigTrustStore *store, const unsigned char *pkcs7, size_t len,
                                int64_t at_time, int64_t *signing_time_out, SigAnchorOrigin *origin_out);

int sig_document_has_signature_fields(fz_context *ctx, pdf_document *doc);

int sig_count_signed_fields(fz_context *ctx, pdf_document *doc);

int sig_verify_document(fz_context *ctx, pdf_document *doc, const SigTrustStore *store,
                        SigInfo *out, int max);

int sig_verify_document_with_tsa(fz_context *ctx, pdf_document *doc, const SigTrustStore *store,
                                 const SigTrustStore *tsa, SigInfo *out, int max);

int sig_verify_document_online(fz_context *ctx, pdf_document *doc, const SigTrustStore *store,
                               const SigTrustStore *tsa, SigInfo *out, int max, int online);

#ifdef __cplusplus
}
#endif

#endif
