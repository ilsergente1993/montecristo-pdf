#ifndef PDFVIEWER_UPDATE_MANIFEST_H
#define PDFVIEWER_UPDATE_MANIFEST_H

#include <cstddef>
#include <string>

bool update_signature_ok(const unsigned char *data, size_t len, const unsigned char *sig, size_t sig_len,
                         const unsigned char *pub, size_t pub_len);

bool update_base64_decode(const std::string &in, std::string &out);

bool update_manifest_version(const std::string &json, const char *platform, std::string &version);

int update_version_compare(const char *a, const char *b);

#endif
