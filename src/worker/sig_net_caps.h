#pragma once
#include <stddef.h>
#include <time.h>

#define SIG_DSS_MAX_STREAM_BYTES (8u * 1024 * 1024)
#define SIG_DSS_MAX_TOTAL_BYTES (32u * 1024 * 1024)
#define SIG_DSS_MAX_ARRAY_ITEMS 256

static inline size_t sig_dss_stream_cap(size_t budget) {
    return budget < SIG_DSS_MAX_STREAM_BYTES ? budget : (size_t)SIG_DSS_MAX_STREAM_BYTES;
}

static inline int sig_dss_charge(size_t len, size_t cap, size_t *budget) {
    if (len > cap || len > *budget) return 0;
    *budget -= len;
    return 1;
}

#define SIG_NET_MAX_CONNECT_ADDRS 4

static inline int sig_net_may_try(int tried, time_t now, time_t deadline) {
    return tried < SIG_NET_MAX_CONNECT_ADDRS && now < deadline;
}

static inline time_t sig_net_attempt_until(time_t now, int timeout_s, time_t deadline) {
    time_t t = now + timeout_s;
    return t < deadline ? t : deadline;
}
