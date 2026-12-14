#ifndef __HOST_INCLUDE_TIME_H
#define __HOST_INCLUDE_TIME_H

#if defined(__clang__)
#  pragma clang system_header
#endif

#include_next <time.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef CLOCK_REALTIME
#  define CLOCK_REALTIME 0
typedef int clockid_t;
int clock_settime(clockid_t clockid, const struct timespec *tp);
#endif

#ifdef __cplusplus
}
#endif

#endif /* __HOST_INCLUDE_TIME_H */
