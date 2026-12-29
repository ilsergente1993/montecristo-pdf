#include "update_https.h"

#include <openssl/bio.h>
#include <openssl/err.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#ifdef _WIN32
void update_system_roots(std::vector<std::string> &der_certs);
#endif

namespace {

std::string ssl_err()
{
    unsigned long e = ERR_peek_last_error();
    char buf[160] = "?";
    if (e)
        ERR_error_string_n(e, buf, sizeof buf);
    return buf;
}

SSL_CTX *make_ctx(std::string &err)
{
    SSL_CTX *ctx = SSL_CTX_new(TLS_client_method());
    if (!ctx) {
        err = "SSL_CTX_new: " + ssl_err();
        return nullptr;
    }
    SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION);
    SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, nullptr);
#ifdef SSL_OP_IGNORE_UNEXPECTED_EOF

    SSL_CTX_set_options(ctx, SSL_OP_IGNORE_UNEXPECTED_EOF);
#endif
#ifdef _WIN32

    X509_STORE *store = SSL_CTX_get_cert_store(ctx);
    std::vector<std::string> roots;
    update_system_roots(roots);
    size_t added = 0;
    for (const std::string &der : roots) {
        const unsigned char *p = (const unsigned char *)der.data();
        X509 *x = d2i_X509(nullptr, &p, (long)der.size());
        if (x) {
            if (X509_STORE_add_cert(store, x) == 1)
                added++;
            X509_free(x);
        }
    }
    ERR_clear_error();
    if (added == 0) {
        err = "no system root certificates";
        SSL_CTX_free(ctx);
        return nullptr;
    }
#else

    SSL_CTX_set_default_verify_paths(ctx);
    static const char *const bundles[] = {
        "/etc/ssl/certs/ca-certificates.crt", "/etc/pki/tls/certs/ca-bundle.crt",
        "/etc/ssl/ca-bundle.pem",             "/etc/ssl/cert.pem",
    };
    for (const char *b : bundles)
        SSL_CTX_load_verify_locations(ctx, b, nullptr);
    ERR_clear_error();
#endif
    return ctx;
}

int connect_socket(const char *host, const char *port, time_t until, std::string &err)
{
    BIO_ADDRINFO *res = nullptr;

    if (!BIO_lookup_ex(host, port, BIO_LOOKUP_CLIENT, 0, 1, 0, &res) || !res) {
        err = std::string("resolving ") + host + " failed";
        ERR_clear_error();
        return -1;
    }
    int sock = -1;
    for (const BIO_ADDRINFO *ai = res; ai && sock < 0; ai = BIO_ADDRINFO_next(ai)) {
        if (time(nullptr) >= until)
            break;
        int s = BIO_socket(BIO_ADDRINFO_family(ai), BIO_ADDRINFO_socktype(ai), BIO_ADDRINFO_protocol(ai), 0);
        if (s == -1)
            continue;
        bool started = BIO_connect(s, BIO_ADDRINFO_address(ai), BIO_SOCK_NONBLOCK) == 1 || BIO_sock_should_retry(-1);
        if (started && BIO_socket_wait(s, 0, until) == 1 && BIO_sock_error(s) == 0)
            sock = s;
        else
            BIO_closesocket(s);
    }
    BIO_ADDRINFO_free(res);
    ERR_clear_error();
    if (sock < 0)
        err = std::string("connecting to ") + host + " failed or timed out";
    return sock;
}

bool wait_for(SSL *ssl, int sock, int ret, time_t until, bool &fatal, std::string &err)
{
    int e = SSL_get_error(ssl, ret);
    if (e == SSL_ERROR_WANT_READ || e == SSL_ERROR_WANT_WRITE) {
        if (time(nullptr) < until && BIO_socket_wait(sock, e == SSL_ERROR_WANT_READ, until) > 0)
            return true;
        err = "timed out";
        fatal = true;
        return false;
    }
    fatal = true;
    err = "TLS: " + ssl_err();
    return false;
}

std::string lower(std::string s)
{
    for (char &c : s)
        c = (char)tolower((unsigned char)c);
    return s;
}

bool decode_chunked(const std::string &in, std::string &out, size_t max)
{
    size_t pos = 0;
    for (;;) {
        size_t eol = in.find("\r\n", pos);
        if (eol == std::string::npos)
            return false;
        size_t size = strtoul(in.substr(pos, eol - pos).c_str(), nullptr, 16);
        pos = eol + 2;
        if (size == 0)
            return true;
        if (size > max || out.size() + size > max || pos + size + 2 > in.size())
            return false;
        out.append(in, pos, size);
        pos += size;
        if (in.compare(pos, 2, "\r\n") != 0)
            return false;
        pos += 2;
    }
}

bool parse_response(const std::string &raw, size_t max_body, UpdateHttpsResponse &out, std::string &err)
{
    size_t head_end = raw.find("\r\n\r\n");
    if (head_end == std::string::npos || raw.compare(0, 5, "HTTP/") != 0) {
        err = "malformed HTTP response";
        return false;
    }
    size_t sp = raw.find(' ');
    out.status = sp == std::string::npos ? 0 : atoi(raw.c_str() + sp + 1);
    bool chunked = false;
    long content_length = -1;
    size_t pos = raw.find("\r\n") + 2;
    while (pos < head_end + 2 && pos < raw.size()) {
        size_t eol = raw.find("\r\n", pos);
        if (eol == std::string::npos || eol == pos)
            break;
        std::string line = raw.substr(pos, eol - pos);
        pos = eol + 2;
        size_t colon = line.find(':');
        if (colon == std::string::npos)
            continue;
        std::string name = lower(line.substr(0, colon));
        size_t v = colon + 1;
        while (v < line.size() && (line[v] == ' ' || line[v] == '\t'))
            v++;
        std::string value = line.substr(v);
        if (name == "transfer-encoding" && lower(value).find("chunked") != std::string::npos)
            chunked = true;
        else if (name == "content-length")
            content_length = atol(value.c_str());
        else if (name == "x-signature-ed25519")
            out.signature_header = value;
    }
    std::string body = raw.substr(head_end + 4);
    if (chunked) {
        if (!decode_chunked(body, out.body, max_body)) {
            err = "chunked body incomplete or too large";
            return false;
        }
    } else {
        if (content_length >= 0 && (size_t)content_length != body.size()) {
            err = "incomplete body";
            return false;
        }
        if (body.size() > max_body) {
            err = "body too large";
            return false;
        }
        out.body = body;
    }
    return true;
}

}

bool update_https_get(const char *host, const char *path, const std::string &user_agent, int timeout_s,
                      size_t max_body, UpdateHttpsResponse &out, std::string &err)
{
    out = UpdateHttpsResponse();
    time_t until = time(nullptr) + timeout_s;
    SSL_CTX *ctx = make_ctx(err);
    if (!ctx)
        return false;
    SSL *ssl = nullptr;
    int sock = connect_socket(host, "443", until, err);
    bool ok = false;
    if (sock >= 0 && (ssl = SSL_new(ctx)) != nullptr) {
        SSL_set_fd(ssl, sock);
        SSL_set_tlsext_host_name(ssl, host);
        SSL_set1_host(ssl, host);
        bool fatal = false;
        int r;
        while ((r = SSL_connect(ssl)) != 1 && wait_for(ssl, sock, r, until, fatal, err)) {
        }
        if (r == 1 && SSL_get_verify_result(ssl) == X509_V_OK) {
            std::string req = std::string("GET ") + path + " HTTP/1.1\r\nHost: " + host + "\r\nUser-Agent: "
                              + user_agent + "\r\nAccept: application/json\r\nAccept-Encoding: identity\r\n"
                              + "Connection: close\r\n\r\n";
            size_t sent = 0;
            while (!fatal && sent < req.size()) {
                int w = SSL_write(ssl, req.data() + sent, (int)(req.size() - sent));
                if (w > 0)
                    sent += (size_t)w;
                else if (!wait_for(ssl, sock, w, until, fatal, err))
                    break;
            }
            std::string raw;
            bool eof = false;
            char buf[4096];
            while (!fatal && sent == req.size() && !eof) {
                if (raw.size() > max_body + 8192) {
                    err = "response too large";
                    fatal = true;
                    break;
                }
                int n = SSL_read(ssl, buf, sizeof buf);
                if (n > 0) {
                    raw.append(buf, (size_t)n);
                    continue;
                }
                int e = SSL_get_error(ssl, n);
                if (e == SSL_ERROR_ZERO_RETURN || (e == SSL_ERROR_SYSCALL && ERR_peek_error() == 0))
                    eof = true;
                else if (!wait_for(ssl, sock, n, until, fatal, err))
                    break;
            }
            if (eof && !fatal)
                ok = parse_response(raw, max_body, out, err);
            else if (err.empty())
                err = "read interrupted";
        } else if (err.empty()) {
            err = r == 1 ? "certificate not verified" : "TLS handshake failed";
        }
    } else if (err.empty()) {
        err = "unable to create the socket or SSL object";
    }
    if (ssl)
        SSL_free(ssl);
    if (sock >= 0)
        BIO_closesocket(sock);
    SSL_CTX_free(ctx);
    ERR_clear_error();
    return ok;
}
