#ifndef __DRIVERS_TYPED_TESTS_HOST_RUNTIME_H
#define __DRIVERS_TYPED_TESTS_HOST_RUNTIME_H

#include <stdint.h>
#include <time.h>

uint64_t host_qpc_now_ns(void);
uint32_t host_abstime_to_timeout_ms_at(const struct timespec *abstime,
                                       uint64_t now_ns);

#endif /* __DRIVERS_TYPED_TESTS_HOST_RUNTIME_H */
