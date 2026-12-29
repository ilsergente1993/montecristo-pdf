#ifndef APP_LOG_H
#define APP_LOG_H

#include <glib.h>

#ifdef __cplusplus
extern "C" {
#endif

void app_log_init(void);
void app_log(const char *tag, const char *fmt, ...);

#ifdef __cplusplus
}
#endif

#ifdef ENABLE_HARDENING
#define LOG_UI(...) ((void)0)
#define LOG_WORKER(...) ((void)0)
#else
#define LOG_UI(...) app_log("UI", __VA_ARGS__)
#define LOG_WORKER(...) app_log("WORKER", __VA_ARGS__)
#endif

#endif
