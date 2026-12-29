#ifndef PDFVIEWER_PLATFORM_H
#define PDFVIEWER_PLATFORM_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

char *platform_exe_path(void);

char *platform_exe_dir(void);

const char *platform_exe_suffix(void);

int platform_setenv(const char *name, const char *value, int overwrite);

char *platform_write_temp_file(const char *prefix, const void *data, size_t size);

int platform_remove_file(const char *path);

long platform_get_pid(void);

int platform_power_saver_on(void);

void platform_set_stdout_binary(void);

char *platform_real_path(const char *path);

#ifdef __cplusplus
}
#endif

#endif
