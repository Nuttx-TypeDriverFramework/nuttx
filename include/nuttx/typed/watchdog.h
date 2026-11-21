/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_WATCHDOG_H
#define __INCLUDE_NUTTX_TYPED_WATCHDOG_H

typedef struct os_watchdog_capabilities os_watchdog_capabilities;
typedef struct os_watchdog_config os_watchdog_config;
typedef struct os_watchdog_session os_watchdog_session;
typedef struct os_watchdog_state os_watchdog_state;

#include <nuttx/typed/types.h>

#ifdef __cplusplus
extern "C" {
#define OS_TYPED_HEADER_ASSERT(e, m) static_assert(e, m)
#define OS_TYPED_HEADER_ALIGNOF(t) alignof(t)
#define OS_TYPED_HEADER_ALIGNAS(n) alignas(n)
#else
#define OS_TYPED_HEADER_ASSERT(e, m) _Static_assert(e, m)
#define OS_TYPED_HEADER_ALIGNOF(t) _Alignof(t)
#define OS_TYPED_HEADER_ALIGNAS(n) _Alignas(n)
#endif

typedef struct os_watchdog_capabilities { os_abi_header abi; uint64_t minimum_timeout_ns; uint64_t maximum_timeout_ns; uint64_t resolution_ns; uint32_t stoppable;  uint32_t window_supported; uint32_t reconfigure_while_running; uint32_t continues_in_sleep; } os_watchdog_capabilities;
typedef struct os_watchdog_config { os_abi_header abi; uint64_t timeout_ns; uint64_t earliest_feed_ns;  uint64_t maximum_error_ns; } os_watchdog_config;
typedef struct os_watchdog_session os_watchdog_session;
typedef struct os_watchdog_state { os_abi_header abi; uint64_t actual_timeout_ns; uint64_t actual_earliest_feed_ns; uint64_t last_feed_monotonic_ns; uint64_t next_feed_earliest_ns; uint64_t next_feed_latest_ns; uint32_t running; uint32_t reset_cause;  uint32_t time_bounds_valid; uint32_t owner_present; } os_watchdog_state;

os_result os_watchdog_close(os_watchdog_session *, os_deadline);
os_result os_watchdog_feed(os_watchdog_session *);
os_result os_watchdog_get_capabilities(os_watchdog_session *, os_watchdog_capabilities *out);
os_result os_watchdog_get_state(os_watchdog_session *, os_watchdog_state *out);
os_result os_watchdog_open(const char *, uint32_t open_flags, os_watchdog_session **out);
os_result os_watchdog_reconfigure(os_watchdog_session *, const os_watchdog_config *);
os_result os_watchdog_release(os_watchdog_session *);
os_result os_watchdog_start(os_watchdog_session *, const os_watchdog_config *);
os_result os_watchdog_stop(os_watchdog_session *, os_deadline);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
