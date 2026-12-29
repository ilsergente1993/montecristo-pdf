#ifndef PDFVIEWER_SECURITY_H
#define PDFVIEWER_SECURITY_H

#if defined(_MSC_VER)
    #define ALWAYS_INLINE __forceinline
#elif defined(__GNUC__) || defined(__clang__)
    #define ALWAYS_INLINE inline __attribute__((always_inline))
#else
    #define ALWAYS_INLINE inline
#endif

#ifdef ENABLE_HARDENING
    #include "obfuscated_string.h"
    #define PROTECT_STR(s) OBFUSCATED_STRING(s)
#else
    #define PROTECT_STR(s) (s)
#endif

#ifdef __cplusplus
extern "C" {
#endif

void security_init_anti_debug(void);

#ifdef __cplusplus
}
#endif

#endif
