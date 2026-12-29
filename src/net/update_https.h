#ifndef PDFVIEWER_UPDATE_HTTPS_H
#define PDFVIEWER_UPDATE_HTTPS_H

#include <string>

struct UpdateHttpsResponse {
    int status = 0;
    std::string signature_header;
    std::string body;
};

bool update_https_get(const char *host, const char *path, const std::string &user_agent, int timeout_s,
                      size_t max_body, UpdateHttpsResponse &out, std::string &err);

#endif
