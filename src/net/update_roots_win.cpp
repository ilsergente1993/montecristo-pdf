#ifdef _WIN32

#include <windows.h>
#include <wincrypt.h>

#include <string>
#include <vector>

void update_system_roots(std::vector<std::string> &der_certs)
{
    HCERTSTORE store = CertOpenSystemStoreA(0, "ROOT");
    if (!store)
        return;
    PCCERT_CONTEXT ctx = nullptr;
    while ((ctx = CertEnumCertificatesInStore(store, ctx)) != nullptr)
        der_certs.emplace_back((const char *)ctx->pbCertEncoded, (size_t)ctx->cbCertEncoded);
    CertCloseStore(store, 0);
}

#endif
