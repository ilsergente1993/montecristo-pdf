#ifndef PDFVIEWER_HELPER_GUARD_H
#define PDFVIEWER_HELPER_GUARD_H

#ifdef __cplusplus
extern "C" {
#endif

const char *helper_guard_env_name(void);

const char *helper_guard_token(void);

int helper_guard_ok(void);

#ifdef __cplusplus
}
#endif

#endif
