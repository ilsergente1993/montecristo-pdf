#ifndef HELPER_MEM_LIMIT_H
#define HELPER_MEM_LIMIT_H

#include <stdlib.h>

#define HELPER_MEM_LIMIT_ENV "PDF3D_HELPER_MEM_LIMIT"

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>

static inline int helper_mem_limit_self_apply(void) {
    char buf[32];
    DWORD n = GetEnvironmentVariableA(HELPER_MEM_LIMIT_ENV, buf, (DWORD)sizeof(buf));
    if (n == 0 || n >= sizeof(buf)) return 0;
    char *end = NULL;
    unsigned long long limit = strtoull(buf, &end, 10);
    if (!end || *end != '\0' || limit == 0) return 0;
    HANDLE job = CreateJobObjectW(NULL, NULL);
    if (!job) return -1;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION info;
    ZeroMemory(&info, sizeof(info));
    info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_PROCESS_MEMORY;
    info.ProcessMemoryLimit = (SIZE_T)limit;
    if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &info, sizeof(info))
        || !AssignProcessToJobObject(job, GetCurrentProcess())) {
        CloseHandle(job);
        return -1;
    }
    return 1;
}
#else

static inline int helper_mem_limit_self_apply(void) { return 0; }
#endif

#ifndef HELPER_MEM_LIMIT_SELF_ONLY

#include <gio/gio.h>

#ifndef _WIN32
#  include <sys/resource.h>
#endif

typedef struct {
#ifdef _WIN32
    HANDLE job;
#else
    int unused;
#endif
} HelperMemLimit;

#ifndef _WIN32

static inline void helper_mem_limit_child_setup(gpointer data) {
    const guint64 *limit = (const guint64 *)data;
    struct rlimit rl;
    if (getrlimit(RLIMIT_AS, &rl) != 0) return;
    rlim_t want = (rlim_t)*limit;
    if (rl.rlim_max != RLIM_INFINITY && rl.rlim_max < want) want = rl.rlim_max;
    rl.rlim_cur = want;
    rl.rlim_max = want;
    setrlimit(RLIMIT_AS, &rl);
}
#endif

static inline void helper_mem_limit_prepare(GSubprocessLauncher *launcher, const guint64 *limit) {
#ifndef _WIN32
    g_subprocess_launcher_set_child_setup(launcher, helper_mem_limit_child_setup, (gpointer)limit, NULL);
#else

    char buf[32];
    g_snprintf(buf, sizeof(buf), "%" G_GUINT64_FORMAT, *limit);
    g_subprocess_launcher_setenv(launcher, HELPER_MEM_LIMIT_ENV, buf, TRUE);
#endif
}

static inline gboolean helper_mem_limit_attach(GSubprocess *proc, guint64 limit, HelperMemLimit *ml, char **why) {
    *why = NULL;
#ifdef _WIN32
    ml->job = NULL;
    const char *ident = g_subprocess_get_identifier(proc);
    DWORD pid = ident ? (DWORD)strtoul(ident, NULL, 10) : 0;
    if (!pid) {
        *why = g_strdup("process id not available (already exited?)");
        return FALSE;
    }
    HANDLE ph = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE, pid);
    if (!ph) {
        *why = g_strdup_printf("OpenProcess failed (error %lu)", (unsigned long)GetLastError());
        return FALSE;
    }
    HANDLE job = CreateJobObjectW(NULL, NULL);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION info;
    ZeroMemory(&info, sizeof(info));
    info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_PROCESS_MEMORY;
    info.ProcessMemoryLimit = (SIZE_T)limit;
    BOOL ok = job && SetInformationJobObject(job, JobObjectExtendedLimitInformation, &info, sizeof(info))
              && AssignProcessToJobObject(job, ph);
    DWORD err = GetLastError();
    CloseHandle(ph);
    if (!ok) {
        if (job) CloseHandle(job);
        *why = g_strdup_printf("Job object not applied (error %lu)", (unsigned long)err);
        return FALSE;
    }
    ml->job = job;
    return TRUE;
#else
    (void)proc;
    (void)limit;
    ml->unused = 0;
    return TRUE;
#endif
}

static inline void helper_mem_limit_release(HelperMemLimit *ml) {
#ifdef _WIN32
    if (ml->job) CloseHandle(ml->job);
    ml->job = NULL;
#else
    (void)ml;
#endif
}

#endif

#endif
