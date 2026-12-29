#include "security.h"

#ifdef ENABLE_HARDENING

#if defined(_WIN32)
    #include <windows.h>
    typedef BOOL (WINAPI *pfnCheckRemoteDebuggerPresent)(HANDLE, PBOOL);
#elif defined(__linux__)

#endif

void security_init_anti_debug(void)
{

#if defined(_WIN32)

    if (IsDebuggerPresent()) {
        ExitProcess(1);
    }

    HMODULE hK32 = GetModuleHandleA("kernel32.dll");
    if (hK32) {
        pfnCheckRemoteDebuggerPresent pCheck =
            reinterpret_cast<pfnCheckRemoteDebuggerPresent>(reinterpret_cast<void *>(GetProcAddress(hK32, "CheckRemoteDebuggerPresent")));
        BOOL remoteDebugger = FALSE;
        if (pCheck && pCheck(GetCurrentProcess(), &remoteDebugger) && remoteDebugger) {
            ExitProcess(1);
        }
    }
#elif defined(__linux__)

#endif
}

#else

void security_init_anti_debug(void)
{
}

#endif
