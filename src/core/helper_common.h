#ifndef PDFVIEWER_HELPER_COMMON_H
#define PDFVIEWER_HELPER_COMMON_H

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <vector>
#include <cwctype>
#endif

static inline bool helper_write_full(const void *buf, size_t n) {
    return n == 0 || fwrite(buf, 1, n, stdout) == n;
}

static inline unsigned char *helper_read_input(FILE *f, size_t *size, const char **error) {
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (len <= 0) {
        fclose(f);
        *error = "the /3DD stream is empty: there is no model to read";
        return NULL;
    }
    unsigned char *buf = (unsigned char *)malloc((size_t)len);
    if (!buf) {
        fclose(f);
        *error = "insufficient memory to read the /3DD stream";
        return NULL;
    }
    size_t got = fread(buf, 1, (size_t)len, f);
    fclose(f);
    if ((long)got != len) {
        free(buf);
        *error = "incomplete read of the temporary file with the model data";
        return NULL;
    }
    *size = (size_t)len;
    return buf;
}

#ifdef _WIN32

static inline std::vector<std::wstring> helper_win_parse_command_line(const wchar_t *cmd) {
    std::vector<std::wstring> args;
    std::wstring cur;
    bool inQuotes = false;
    bool haveArg = false;
    const wchar_t *p = cmd ? cmd : L"";
    while (iswspace((wint_t)*p)) ++p;
    while (*p) {
        if (!inQuotes && iswspace((wint_t)*p)) {
            if (haveArg) { args.push_back(cur); cur.clear(); haveArg = false; }
            while (iswspace((wint_t)*p)) ++p;
            continue;
        }
        haveArg = true;
        if (*p == L'\\') {
            size_t nbs = 0;
            while (*p == L'\\') { ++nbs; ++p; }
            if (*p == L'"') {
                cur.append(nbs / 2, L'\\');
                if (nbs % 2) { cur.push_back(L'"'); ++p; }
                else { inQuotes = !inQuotes; ++p; }
            } else {
                cur.append(nbs, L'\\');
            }
        } else if (*p == L'"') {
            if (inQuotes && p[1] == L'"') { cur.push_back(L'"'); p += 2; }
            else { inQuotes = !inQuotes; ++p; }
        } else {
            cur.push_back(*p);
            ++p;
        }
    }
    if (haveArg) args.push_back(cur);
    return args;
}

static inline std::string helper_win_wide_to_utf8(const std::wstring &w) {
    if (w.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), NULL, 0, NULL, NULL);
    if (n <= 0) return std::string();
    std::string out((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &out[0], n, NULL, NULL);
    return out;
}
#endif

#endif
