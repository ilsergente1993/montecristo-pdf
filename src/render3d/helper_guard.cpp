#include "helper_guard.h"

const char *helper_guard_env_name(void) { return "MC3D_SESSION"; }

const char *helper_guard_token(void) { return "public-build"; }

int helper_guard_ok(void) { return 1; }
