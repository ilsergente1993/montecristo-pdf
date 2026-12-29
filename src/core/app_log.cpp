#include "app_log.h"
#include <stdio.h>
#include <cstdarg>

#ifndef ENABLE_HARDENING
#include "app_log_file.h"
#include "platform.h"
#include <glib/gstdio.h>
#include <fcntl.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#include <sys/ioctl.h>
#endif

static gint64 g_log_t0;

#define APP_LOG_FILE_CAP ((gint64)64 * 1024 * 1024)

static int g_tee_read_fd = -1;
static int g_tee_console_fd = -1;
static int g_tee_file_fd = -1;
static gint64 g_tee_file_bytes;

static void write_all(int fd, const char *buf, size_t n) {
    while (n > 0) {
#ifdef _WIN32
        int w = _write(fd, buf, (unsigned)n);
#else
        ssize_t w = write(fd, buf, n);
#endif
        if (w <= 0) return;
        buf += w;
        n -= (size_t)w;
    }
}

static gpointer tee_thread(gpointer) {
    char buf[4096];
    for (;;) {
#ifdef _WIN32
        int n = _read(g_tee_read_fd, buf, sizeof(buf));
#else
        ssize_t n = read(g_tee_read_fd, buf, sizeof(buf));
#endif
        if (n <= 0) break;
        if (g_tee_console_fd >= 0) write_all(g_tee_console_fd, buf, (size_t)n);
        if (g_tee_file_fd >= 0) {
            if (g_tee_file_bytes + n <= APP_LOG_FILE_CAP) {
                write_all(g_tee_file_fd, buf, (size_t)n);
                g_tee_file_bytes += n;
            } else {
                static const char note[] = "\n[log truncated: over 64 MB, the rest goes to the console only]\n";
                write_all(g_tee_file_fd, note, sizeof(note) - 1);
#ifdef _WIN32
                _close(g_tee_file_fd);
#else
                close(g_tee_file_fd);
#endif
                g_tee_file_fd = -1;
            }
        }
    }
    return NULL;
}

static void tee_drain_at_exit(void) {
    fflush(stdout);
    fflush(stderr);
    for (int i = 0; i < 30; i++) {
        long avail = 0;
#ifdef _WIN32
        DWORD a = 0;
        if (!PeekNamedPipe((HANDLE)_get_osfhandle(g_tee_read_fd), NULL, 0, NULL, &a, NULL)) return;
        avail = (long)a;
#else
        int a = 0;
        if (ioctl(g_tee_read_fd, FIONREAD, &a) != 0) return;
        avail = a;
#endif
        if (avail == 0) break;
        g_usleep(10 * 1000);
    }
    g_usleep(20 * 1000);
}

static int open_log_file(char **path_out) {
    GPtrArray *dirs = g_ptr_array_new_with_free_func(g_free);
    const char *env = g_getenv("MONTECRISTO_LOG_DIR");
    if (env && *env) g_ptr_array_add(dirs, g_strdup(env));
    char *exe_dir = platform_exe_dir();
    if (exe_dir) {
        g_ptr_array_add(dirs, g_build_filename(exe_dir, "logs", NULL));
        free(exe_dir);
    }
    g_ptr_array_add(dirs, g_build_filename(g_get_user_cache_dir(), "montecristo", "logs", NULL));

    GDateTime *now = g_date_time_new_now_local();
    char *base = app_log_file_basename(now, (int)platform_get_pid());
    g_date_time_unref(now);

    int fd = -1;
    for (guint i = 0; i < dirs->len && fd < 0; i++) {
        const char *dir = (const char *)g_ptr_array_index(dirs, i);
        if (g_mkdir_with_parents(dir, 0755) != 0) continue;
        char *path = g_build_filename(dir, base, NULL);
#ifdef _WIN32
        fd = g_open(path, O_WRONLY | O_CREAT | O_TRUNC | O_BINARY | O_NOINHERIT, 0644);
#else
        fd = g_open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
#endif
        if (fd < 0) {
            g_free(path);
            continue;
        }
        *path_out = path;

        GDir *d = g_dir_open(dir, 0, NULL);
        if (d) {
            GPtrArray *names = g_ptr_array_new_with_free_func(g_free);
            const char *nm;
            while ((nm = g_dir_read_name(d))) g_ptr_array_add(names, g_strdup(nm));
            g_dir_close(d);
            GPtrArray *old = app_log_files_to_prune((const char *const *)names->pdata, names->len, APP_LOG_FILE_KEEP);
            for (guint k = 0; k < old->len; k++) {
                char *p = g_build_filename(dir, (const char *)g_ptr_array_index(old, k), NULL);
                g_remove(p);
                g_free(p);
            }
            g_ptr_array_unref(old);
            g_ptr_array_unref(names);
        }

        char *latest_txt = g_build_filename(dir, "latest.txt", NULL);
        char *content = g_strdup_printf("%s\n", path);
        g_file_set_contents(latest_txt, content, -1, NULL);
        g_free(content);
        g_free(latest_txt);
#ifndef _WIN32
        char *latest_log = g_build_filename(dir, "latest.log", NULL);
        g_remove(latest_log);
        if (symlink(base, latest_log) != 0) {   }
        g_free(latest_log);
#endif
    }
    g_free(base);
    g_ptr_array_unref(dirs);
    return fd;
}

static void start_console_tee(void) {
    char *path = NULL;
    g_tee_file_fd = open_log_file(&path);
    if (g_tee_file_fd < 0) {
        fprintf(stderr, "Log: unable to create the log file, console only\n");
        return;
    }

    int fds[2];
#ifdef _WIN32

    if (_pipe(fds, 64 * 1024, _O_BINARY | _O_NOINHERIT) != 0) goto fail;
    SetHandleInformation((HANDLE)_get_osfhandle(fds[1]), HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    {

        int err_fd = _fileno(stderr);
        g_tee_console_fd = (err_fd >= 0 && _get_osfhandle(err_fd) != -1) ? _dup(err_fd) : -1;
    }
    fflush(stdout);
    fflush(stderr);
    if (_dup2(fds[1], 1) != 0 || _dup2(fds[1], 2) != 0) goto fail;
    _close(fds[1]);

    SetStdHandle(STD_OUTPUT_HANDLE, (HANDLE)_get_osfhandle(1));
    SetStdHandle(STD_ERROR_HANDLE, (HANDLE)_get_osfhandle(2));
#else
    if (pipe(fds) != 0) goto fail;
    fcntl(fds[0], F_SETFD, FD_CLOEXEC);
    g_tee_console_fd = fcntl(2, F_DUPFD_CLOEXEC, 3);
    fflush(stdout);
    fflush(stderr);
    if (dup2(fds[1], 1) < 0 || dup2(fds[1], 2) < 0) goto fail;
    close(fds[1]);
#endif
    g_tee_read_fd = fds[0];

    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    g_thread_unref(g_thread_new("log-tee", tee_thread, NULL));
    atexit(tee_drain_at_exit);
    fprintf(stderr, "Log: %s\n", path);
    g_free(path);
    return;

fail:
    fprintf(stderr, "Log: unable to copy the console to the file %s\n", path);
    g_free(path);
}
#endif

void app_log_init(void) {
#ifndef ENABLE_HARDENING
    g_log_t0 = g_get_monotonic_time();
    start_console_tee();
#endif
}

void app_log(const char *tag, const char *fmt, ...) {
#ifdef ENABLE_HARDENING
    (void)tag;
    (void)fmt;
#else
    gint64 now = g_get_monotonic_time();
    double elapsed_ms = (now - g_log_t0) / 1000.0;
    va_list ap;
    va_start(ap, fmt);
    char *msg = g_strdup_vprintf(fmt, ap);
    va_end(ap);

    char *line = g_strdup_printf("[%9.3f] [%-6s] %s\n", elapsed_ms, tag, msg);
    fputs(line, stderr);
    g_free(line);
    g_free(msg);
#endif
}
