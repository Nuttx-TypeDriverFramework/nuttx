#ifndef __INCLUDE_NUTTX_TYPED_WDT_H
#define __INCLUDE_NUTTX_TYPED_WDT_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_wdt
{
  uint32_t v; /* (generation << 16) | slot_index */
} os_wdt;

_Static_assert(sizeof(os_wdt) == 4u, "os_wdt handle must be 4 bytes");

#define OS_WDT_INVALID ((os_wdt){ 0u })

typedef struct os_wdt_alias
{
  const char *name;
  bool        optional;
} os_wdt_alias;

typedef enum os_wdt_caps
{
  OS_WDT_CAP_NONE                = 0u,
  OS_WDT_CAP_WINDOW              = 1u << 0, /* Supports lower feed window (window_min_us > 0) */
  OS_WDT_CAP_PRETIMEOUT_IRQ      = 1u << 1, /* Supports pre-timeout warning interrupt */
  OS_WDT_CAP_STOPPABLE           = 1u << 2, /* Hardware can be disarmed after start */
  OS_WDT_CAP_RECONFIGURE_RUNNING = 1u << 3, /* Safe live reconfiguration while armed */
  OS_WDT_CAP_DEBUG_FREEZE        = 1u << 4, /* Debugger halt freeze supported */
  OS_WDT_CAP_RESET_CAUSE         = 1u << 5  /* Last-reset cause attribution supported */
} os_wdt_caps;

#define OS_WDT_CAP_ALL_MASK \
  (OS_WDT_CAP_WINDOW | OS_WDT_CAP_PRETIMEOUT_IRQ | OS_WDT_CAP_STOPPABLE | \
   OS_WDT_CAP_RECONFIGURE_RUNNING | OS_WDT_CAP_DEBUG_FREEZE | \
   OS_WDT_CAP_RESET_CAUSE)

typedef enum os_wdt_error_detail
{
  OS_WDT_ERR_NONE            = 0u,
  OS_WDT_ERR_TIMEOUT_RANGE   = 1u, /* timeout_us == 0 or outside [min_timeout_us..max_timeout_us] */
  OS_WDT_ERR_WINDOW_INVALID  = 2u, /* window unsupported, >= timeout_us, or below 1 hardware tick */
  OS_WDT_ERR_PRETIMEOUT_UNSUP = 3u, /* pre-timeout unsupported, >= timeout_us, or exceeds HW margin */
  OS_WDT_ERR_ALREADY_RUNNING = 4u, /* start() while running without reconfigure, or close() on armed stoppable WDT */
  OS_WDT_ERR_NOT_RUNNING     = 5u, /* feed() or stop() when watchdog is disarmed */
  OS_WDT_ERR_NON_STOPPABLE   = 6u, /* stop() on hardware without OS_WDT_CAP_STOPPABLE */
  OS_WDT_ERR_HW_SYNC_TIMEOUT = 7u  /* Hardware clock-domain register synchronization timed out */
} os_wdt_error_detail;

static inline os_wdt_error_detail os_wdt_result_detail(os_result res)
{
  return res.domain == OS_DOMAIN_WDT
           ? (os_wdt_error_detail)res.detail
           : OS_WDT_ERR_NONE;
}

typedef struct os_wdt_config
{
  uint32_t timeout_us;    /* Required: [min_timeout_us..max_timeout_us] */
  uint32_t window_min_us; /* Optional: 0 = window off; else 0 < window_min_us < timeout_us */
  uint32_t pretimeout_us; /* Optional: 0 = off; else 0 < pretimeout_us < timeout_us (1 = HW min) */
} os_wdt_config;

_Static_assert(sizeof(os_wdt_config) == 12u, "os_wdt_config must be 12 bytes");

/* Pure immutable hardware capability and boot-time attribution snapshot */

typedef struct os_wdt_info
{
  uint32_t min_timeout_us;       /* Shortest programmable timeout in microseconds */
  uint32_t max_timeout_us;       /* Longest programmable timeout in microseconds */
  uint32_t clock_hz;             /* Nominal watchdog input clock frequency in Hz */
  uint32_t caps;                 /* Bitmask of os_wdt_caps */
  uint32_t clock_tolerance_ppm;  /* Worst-case input clock drift in ppm (0 for crystal/PLL) */
  bool     caused_last_reset;    /* True if this watchdog triggered the most recent system reset */
  bool     debug_freeze_enabled; /* True if debug-halt freeze was enabled by hardware config */
  uint8_t  reserved[2];          /* Explicit zero-initialized ABI padding */
} os_wdt_info;

_Static_assert(sizeof(os_wdt_info) == 24u, "os_wdt_info must be 24 bytes");

/* Live runtime status and cumulative telemetry snapshot */

typedef struct os_wdt_state
{
  _Alignas(8) uint64_t last_feed_us;     /* Monotonic timestamp of last start/feed in us (0 if never started) */
  uint64_t             feed_count;       /* Cumulative successful os_wdt_feed() calls since boot */
  uint32_t             timeout_us;       /* Achieved hardware timeout in us (0 while disarmed) */
  uint32_t             window_min_us;    /* Achieved lower feed window in us (0 if disabled/disarmed) */
  uint32_t             pretimeout_us;    /* Achieved pre-timeout warning margin in us (0 if off/disarmed) */
  uint32_t             pretimeout_count; /* Cumulative pre-timeout warning interrupts since boot */
  bool                 running;          /* True while hardware downcounter is armed */
  uint8_t              reserved[7];      /* Explicit zero-initialized ABI padding */
} os_wdt_state;

_Static_assert(sizeof(os_wdt_state) == 40u, "os_wdt_state must be 40 bytes");
_Static_assert(_Alignof(os_wdt_state) == 8u, "os_wdt_state must be 8-byte aligned");

typedef struct os_wdt_pretimeout_event
{
  _Alignas(8) uint64_t timestamp_ns; /* Monotonic timestamp when pre-timeout interrupt fired */
  uint32_t             remaining_us; /* Estimated time left before hardware reset (= achieved pretimeout_us) */
  uint32_t             seq;          /* Monotonic pre-timeout sequence number (1, 2, ...) */
} os_wdt_pretimeout_event;

_Static_assert(sizeof(os_wdt_pretimeout_event) == 16u,
               "os_wdt_pretimeout_event must be 16 bytes");
_Static_assert(_Alignof(os_wdt_pretimeout_event) == 8u,
               "os_wdt_pretimeout_event must be 8-byte aligned");

typedef struct os_wdt_pretimeout_listener
{
  void (*on_pretimeout)(struct os_wdt_pretimeout_listener *self,
                        const os_wdt_pretimeout_event *event);
} os_wdt_pretimeout_listener;

/* Exclusive single-supervisor session lifecycle (thread context only) */

os_result os_wdt_open(const os_wdt_alias *alias, os_wdt *out);
os_result os_wdt_open_path(const char *path, os_wdt *out);
os_result os_wdt_open_device(const struct os_device_desc *dev, os_wdt *out);
os_result os_wdt_close(os_wdt wdt, os_deadline deadline);

/* Immutable capability and live telemetry snapshots (O(1), ISR-safe) */

os_result os_wdt_get_info(os_wdt wdt, os_wdt_info *out);
os_result os_wdt_get_state(os_wdt wdt, os_wdt_state *out);

/* Watchdog control */

os_result os_wdt_start(os_wdt wdt, const os_wdt_config *cfg);
os_result os_wdt_feed(os_wdt wdt);
os_result os_wdt_stop(os_wdt wdt);

/* Intrusive pre-timeout emergency hook (thread-only Detach->Drain->Install; invoked in ISR) */

os_result os_wdt_set_pretimeout_listener(os_wdt wdt,
                                         os_wdt_pretimeout_listener *listener);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_WDT_H */
