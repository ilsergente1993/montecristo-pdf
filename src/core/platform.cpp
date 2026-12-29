#include "platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#  include <windows.h>
#  include <io.h>
#  include <fcntl.h>
#else
#  include <unistd.h>
#endif

#ifdef _WIN32

static char *utf8_from_wide(const wchar_t *w) {
    if (!w) return NULL;
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    if (n <= 0) return NULL;
    char *out = (char *)malloc((size_t)n);
    if (!out) return NULL;
    if (WideCharToMultiByte(CP_UTF8, 0, w, -1, out, n, NULL, NULL) <= 0) {
        free(out);
        return NULL;
    }
    return out;
}

static wchar_t *wide_from_utf8(const char *s) {
    if (!s) return NULL;
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    if (n <= 0) return NULL;
    wchar_t *out = (wchar_t *)malloc(sizeof(wchar_t) * (size_t)n);
    if (!out) return NULL;
    if (MultiByteToWideChar(CP_UTF8, 0, s, -1, out, n) <= 0) {
        free(out);
        return NULL;
    }
    return out;
}
#endif

char *platform_exe_path(void) {
#ifdef _WIN32

    DWORD cap = 512;
    for (;;) {
        wchar_t *buf = (wchar_t *)malloc(sizeof(wchar_t) * cap);
        if (!buf) return NULL;
        DWORD n = GetModuleFileNameW(NULL, buf, cap);
        if (n == 0) {
            free(buf);
            return NULL;
        }
        if (n < cap) {
            char *out = utf8_from_wide(buf);
            free(buf);
            return out;
        }
        free(buf);
        if (cap >= 32768) return NULL;
        cap *= 2;
    }
#else
    size_t cap = 512;
    for (;;) {
        char *buf = (char *)malloc(cap);
        if (!buf) return NULL;
        ssize_t n = readlink("/proc/self/exe", buf, cap - 1);
        if (n < 0) {
            free(buf);
            return NULL;
        }
        if ((size_t)n < cap - 1) {
            buf[n] = '\0';
            return buf;
        }

        free(buf);
        if (cap >= 65536) return NULL;
        cap *= 2;
    }
#endif
}

char *platform_exe_dir(void) {
    char *path = platform_exe_path();
    if (!path) return NULL;

    char *last = NULL;
    for (char *p = path; *p; p++) {
#ifdef _WIN32
        if (*p == '\\' || *p == '/') last = p;
#else
        if (*p == '/') last = p;
#endif
    }
    if (!last) {
        free(path);
        return NULL;
    }

    if (last == path) last[1] = '\0';
    else *last = '\0';
    return path;
}

const char *platform_exe_suffix(void) {
#ifdef _WIN32
    return ".exe";
#else
    return "";
#endif
}

int platform_setenv(const char *name, const char *value, int overwrite) {
    if (!name || !value) return 0;
#ifdef _WIN32
    if (!overwrite) {

        wchar_t *wname_probe = wide_from_utf8(name);
        if (!wname_probe) return 0;
        DWORD existing = GetEnvironmentVariableW(wname_probe, NULL, 0);
        free(wname_probe);
        if (existing > 0) return 1;
    }

    wchar_t *wname = wide_from_utf8(name);
    wchar_t *wvalue = wide_from_utf8(value);
    if (!wname || !wvalue) {
        free(wname);
        free(wvalue);
        return 0;
    }

    int ok = SetEnvironmentVariableW(wname, wvalue) ? 1 : 0;
    if (_wputenv_s(wname, wvalue) != 0) ok = 0;

    free(wname);
    free(wvalue);
    return ok;
#else
    return setenv(name, value, overwrite) == 0 ? 1 : 0;
#endif
}

char *platform_write_temp_file(const char *prefix, const void *data, size_t size) {
    if (!data && size > 0) return NULL;
    if (!prefix) prefix = "pdfviewer";

#ifdef _WIN32

    DWORD need = GetTempPathW(0, NULL);
    if (need == 0) return NULL;
    wchar_t *dir = (wchar_t *)malloc((size_t)(need + 1) * sizeof(wchar_t));
    if (!dir) return NULL;
    DWORD dn = GetTempPathW(need + 1, dir);
    if (dn == 0 || dn > need) { free(dir); return NULL; }

    wchar_t *wprefix = wide_from_utf8(prefix);
    if (!wprefix) { free(dir); return NULL; }

    if (dn > MAX_PATH - 14) {
        static volatile LONG seq = 0;
        size_t cap = (size_t)dn + wcslen(wprefix) + 64;
        wchar_t *lp = (wchar_t *)malloc(cap * sizeof(wchar_t));
        if (!lp) { free(wprefix); free(dir); return NULL; }
        HANDLE h = INVALID_HANDLE_VALUE;
        for (int attempt = 0; attempt < 100 && h == INVALID_HANDLE_VALUE; attempt++) {
            const wchar_t *pre = wcsncmp(dir, L"\\\\?\\", 4) == 0 ? L"" : L"\\\\?\\";
            swprintf(lp, cap, L"%ls%ls%ls%lx%lx.tmp", pre, dir, wprefix,
                     (unsigned long)GetCurrentProcessId(),
                     (unsigned long)(GetTickCount() + (DWORD)InterlockedIncrement(&seq) * 7919u));
            h = CreateFileW(lp, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        }
        free(wprefix);
        free(dir);
        if (h == INVALID_HANDLE_VALUE) { free(lp); return NULL; }
        int lok = 1;
        const unsigned char *lpd = (const unsigned char *)data;
        size_t lleft = size;
        while (lleft > 0 && lok) {
            DWORD chunk = lleft > (1u << 30) ? (1u << 30) : (DWORD)lleft, wr = 0;
            if (!WriteFile(h, lpd, chunk, &wr, NULL) || wr == 0) lok = 0;
            lpd += wr;
            lleft -= wr;
        }
        if (!CloseHandle(h)) lok = 0;
        char *lout = lok ? utf8_from_wide(lp) : NULL;
        if (!lout) DeleteFileW(lp);
        free(lp);
        return lout;
    }

    wchar_t path[MAX_PATH + 1];
    UINT ok = GetTempFileNameW(dir, wprefix, 0, path);
    free(wprefix);
    free(dir);
    if (ok == 0) return NULL;

    FILE *f = _wfopen(path, L"wb");
    if (!f) {
        DeleteFileW(path);
        return NULL;
    }
    int wrote_ok = (size == 0) || (fwrite(data, 1, size, f) == size);
    if (fclose(f) != 0) wrote_ok = 0;
    if (!wrote_ok) {
        DeleteFileW(path);
        return NULL;
    }
    char *out = utf8_from_wide(path);
    if (!out) DeleteFileW(path);
    return out;
#else
    const char *tmpdir = getenv("TMPDIR");
    if (!tmpdir || !*tmpdir) tmpdir = "/tmp";

    size_t len = strlen(tmpdir) + 1 + strlen(prefix) + 8;
    char *path = (char *)malloc(len);
    if (!path) return NULL;
    snprintf(path, len, "%s/%s_XXXXXX", tmpdir, prefix);

    int fd = mkstemp(path);
    if (fd < 0) {
        free(path);
        return NULL;
    }

    int wrote_ok = 1;
    const unsigned char *p = (const unsigned char *)data;
    size_t left = size;
    while (left > 0) {
        ssize_t n = write(fd, p, left);
        if (n <= 0) { wrote_ok = 0; break; }
        p += n;
        left -= (size_t)n;
    }
    if (close(fd) != 0) wrote_ok = 0;
    if (!wrote_ok) {
        unlink(path);
        free(path);
        return NULL;
    }
    return path;
#endif
}

int platform_remove_file(const char *path) {
    if (!path) return 0;
#ifdef _WIN32
    wchar_t *wpath = wide_from_utf8(path);
    if (!wpath) return 0;
    int ok = DeleteFileW(wpath) ? 1 : 0;
    free(wpath);
    return ok;
#else
    return unlink(path) == 0 ? 1 : 0;
#endif
}

long platform_get_pid(void) {
#ifdef _WIN32
    return (long)GetCurrentProcessId();
#else
    return (long)getpid();
#endif
}

int platform_power_saver_on(void) {
#ifdef _WIN32
    SYSTEM_POWER_STATUS st;
    return GetSystemPowerStatus(&st) && st.SystemStatusFlag == 1;
#else
    return 0;
#endif
}

void platform_set_stdout_binary(void) {
#ifdef _WIN32
    fflush(stdout);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
}

char *platform_real_path(const char *path) {
#ifdef _WIN32

    if (!path) return NULL;
    wchar_t *wpath = wide_from_utf8(path);
    if (!wpath) return NULL;

    HANDLE h = CreateFileW(wpath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    free(wpath);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    DWORD n = GetFinalPathNameByHandleW(h, NULL, 0, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    wchar_t *buf = n ? (wchar_t *)malloc(sizeof(wchar_t) * (n + 1)) : NULL;
    DWORD got = buf ? GetFinalPathNameByHandleW(h, buf, n + 1, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS) : 0;
    CloseHandle(h);
    if (!got || got > n) {
        free(buf);
        return NULL;
    }

    const wchar_t *p = buf;
    wchar_t *unc = NULL;
    if (wcsncmp(p, L"\\\\?\\UNC\\", 8) == 0) {
        size_t len = wcslen(p + 8);
        unc = (wchar_t *)malloc(sizeof(wchar_t) * (len + 3));
        if (unc) {
            unc[0] = L'\\';
            unc[1] = L'\\';
            memcpy(unc + 2, p + 8, sizeof(wchar_t) * (len + 1));
        }
        p = unc;
    } else if (wcsncmp(p, L"\\\\?\\", 4) == 0) {
        p += 4;
    }
    char *out = p ? utf8_from_wide(p) : NULL;
    free(unc);
    free(buf);
    return out;
#else

    (void)path;
    return NULL;
#endif
}
