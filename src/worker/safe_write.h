#ifndef PDFVIEWER_SAFE_WRITE_H
#define PDFVIEWER_SAFE_WRITE_H

#include <glib.h>
#include <glib/gstdio.h>
#include <errno.h>
#include <stdlib.h>
#include <fcntl.h>
#ifndef _WIN32
#include <unistd.h>
#else
#include <io.h>
#endif
#include <mupdf/fitz.h>

static inline char *worker_real_path(const char *path) {
#ifndef _WIN32
    if (g_file_test(path, G_FILE_TEST_IS_SYMLINK)) {
        char *real = realpath(path, NULL);
        if (real) {
            char *copy = g_strdup(real);
            free(real);
            return copy;
        }
    }
#endif
    return g_strdup(path);
}

static inline char *worker_temp_path_for(const char *dest) {
    char *real = worker_real_path(dest);
    char *tmp = g_strdup_printf("%s.pdfviewer-tmp", real);
    g_free(real);
    return tmp;
}

static inline gint64 worker_file_size(const char *path) {
    GStatBuf st;
    return g_stat(path, &st) == 0 ? (gint64)st.st_size : -1;
}

static inline void worker_truncate_back(const char *path, gint64 size) {
    if (size <= 0 || worker_file_size(path) <= size) return;
#ifdef _WIN32
    int fd = g_open(path, _O_RDWR | _O_BINARY, 0);
    if (fd < 0) return;
    if (_chsize_s(fd, size) != 0) {   }
#else
    int fd = g_open(path, O_RDWR, 0);
    if (fd < 0) return;
    if (ftruncate(fd, (off_t)size) != 0) {   }
#endif
    g_close(fd, NULL);
}

static inline void worker_copy_file_mode(const char *from, const char *to) {
#ifndef _WIN32
    GStatBuf st;
    if (g_stat(from, &st) != 0) return;
    if (chown(to, st.st_uid, st.st_gid) != 0) {   }
    g_chmod(to, st.st_mode & 07777);
#else
    (void)from;
    (void)to;
#endif
}

typedef void (*WorkerWriteFn)(fz_context *ctx, const char *path, void *data);

static inline void worker_write_or_unlink(fz_context *ctx, const char *path, WorkerWriteFn write_fn, void *data) {
    fz_try(ctx) {
        write_fn(ctx, path, data);
    }
    fz_catch(ctx) {
        g_unlink(path);
        fz_rethrow(ctx);
    }
}

static inline void worker_write_replacing(fz_context *ctx, const char *dest, WorkerWriteFn write_fn, void *data) {
    char *tmp = worker_temp_path_for(dest);
    char *real = worker_real_path(dest);
    fz_try(ctx) {
        worker_write_or_unlink(ctx, tmp, write_fn, data);
        worker_copy_file_mode(dest, tmp);
        if (g_rename(tmp, real) != 0) {
            int e = errno;
            g_unlink(tmp);
            fz_throw(ctx, FZ_ERROR_SYSTEM, "cannot replace %s: %s", dest, g_strerror(e));
        }
    }
    fz_always(ctx) {
        g_free(tmp);
        g_free(real);
    }
    fz_catch(ctx) {
        fz_rethrow(ctx);
    }
}

#endif
