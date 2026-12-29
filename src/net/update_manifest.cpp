#include "update_manifest.h"

#include <openssl/evp.h>

#include <cctype>
#include <cstdlib>
#include <cstring>

bool update_signature_ok(const unsigned char *data, size_t len, const unsigned char *sig, size_t sig_len,
                         const unsigned char *pub, size_t pub_len)
{
    if (!data || !sig || !pub || sig_len != 64 || pub_len != 32)
        return false;
    EVP_PKEY *key = EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, nullptr, pub, pub_len);
    if (!key)
        return false;
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    bool ok = ctx && EVP_DigestVerifyInit(ctx, nullptr, nullptr, nullptr, key) == 1
              && EVP_DigestVerify(ctx, sig, sig_len, data, len) == 1;
    EVP_MD_CTX_free(ctx);
    EVP_PKEY_free(key);
    return ok;
}

bool update_base64_decode(const std::string &in, std::string &out)
{
    out.clear();
    unsigned acc = 0;
    int bits = 0;
    size_t pad = 0;
    for (char c : in) {
        int v;
        if (c >= 'A' && c <= 'Z')
            v = c - 'A';
        else if (c >= 'a' && c <= 'z')
            v = c - 'a' + 26;
        else if (c >= '0' && c <= '9')
            v = c - '0' + 52;
        else if (c == '+')
            v = 62;
        else if (c == '/')
            v = 63;
        else if (c == '=') {
            pad++;
            continue;
        } else if (c == ' ' || c == '\r' || c == '\n' || c == '\t')
            continue;
        else
            return false;
        if (pad)
            return false;
        acc = (acc << 6) | (unsigned)v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back((char)((acc >> bits) & 0xFF));
        }
    }
    return pad <= 2;
}

static bool version_valid(const std::string &v)
{
    if (v.empty() || v.size() > 32 || !isdigit((unsigned char)v[0]))
        return false;
    for (char c : v)
        if (!(isalnum((unsigned char)c) || c == '.' || c == '+' || c == '~' || c == '-'))
            return false;
    return true;
}

bool update_manifest_version(const std::string &json, const char *platform, std::string &version)
{
    version.clear();
    size_t plats = json.find("\"platforms\"");
    if (plats == std::string::npos)
        return false;
    size_t key = json.find(std::string("\"") + platform + "\"", plats);
    if (key == std::string::npos)
        return false;
    size_t open = json.find('{', key);
    size_t close = open == std::string::npos ? open : json.find('}', open);
    if (close == std::string::npos)
        return false;
    size_t v = json.find("\"version\"", open);
    if (v == std::string::npos || v > close)
        return false;
    size_t colon = json.find(':', v);
    if (colon == std::string::npos || colon > close)
        return false;
    size_t q1 = json.find('"', colon);
    size_t q2 = q1 == std::string::npos ? q1 : json.find('"', q1 + 1);
    if (q2 == std::string::npos || q2 > close)
        return false;
    std::string candidate = json.substr(q1 + 1, q2 - q1 - 1);
    if (!version_valid(candidate))
        return false;
    version = candidate;
    return true;
}

int update_version_compare(const char *a, const char *b)
{
    for (int i = 0; i < 6; i++) {
        long x = 0, y = 0;
        if (*a) {
            x = strtol(a, nullptr, 10);
            while (isdigit((unsigned char)*a))
                a++;
            if (*a == '.')
                a++;
            else
                a = "";
        }
        if (*b) {
            y = strtol(b, nullptr, 10);
            while (isdigit((unsigned char)*b))
                b++;
            if (*b == '.')
                b++;
            else
                b = "";
        }
        if (x != y)
            return x < y ? -1 : 1;
    }
    return 0;
}
