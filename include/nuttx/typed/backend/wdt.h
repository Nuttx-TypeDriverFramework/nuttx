#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_WDT_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_WDT_H

#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/wdt.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_wdt_dev;
struct os_wdt_backend;

typedef struct os_wdt_family_config_t
{
  uint32_t flags; /* Reserved (0); satisfies ISO C11 non-empty struct */
} os_wdt_family_config_t;

typedef struct os_wdt_hw_timing
{
  uint32_t actual_timeout_us;
  uint32_t actual_window_min_us;
  uint32_t actual_pretimeout_us;
} os_wdt_hw_timing;

typedef struct os_wdt_backend_ops
{
  /* Optional (NULL allowed). Thread context under lifecycle_lock.
   * Core invokes session_open() ONLY when !hw_powered (idempotent across
   * non-stoppable detach/re-open), and session_close() ONLY when
   * hw_powered && !running (never gates clock/IRQ of an armed watchdog).
   * SMP Backend IRQ-Quiesce Contract (see platform.h): session_close() MUST
   * mask affected hardware IRQ source(s) and invoke
   * os_device_irq_synchronize_all(dev) before returning.
   */

  os_result (*session_open)(struct os_wdt_backend *backend);
  void      (*session_close)(struct os_wdt_backend *backend);

  /* Required. Thread context ONLY, NO spinlock held (may poll HW sync flags).
   * Validates HW bounds, programs registers, arms HW, fills *out_timing.
   */

  os_result (*start)(struct os_wdt_backend *backend,
                     const os_wdt_config *cfg,
                     os_wdt_hw_timing *out_timing);

  /* Required. O(1), non-blocking, ISR-safe (invoked under session.lock). */

  os_result (*feed)(struct os_wdt_backend *backend);

  /* Required iff OS_WDT_CAP_STOPPABLE is set; MUST be NULL otherwise.
   * Thread context only. Per SMP Backend IRQ-Quiesce Contract (platform.h),
   * MUST mask affected hardware pretimeout IRQ source(s) and invoke
   * os_device_irq_synchronize_all(dev) before returning.
   */

  os_result (*stop)(struct os_wdt_backend *backend);
} os_wdt_backend_ops;

typedef struct os_wdt_backend
{
  const os_wdt_backend_ops *ops;
  os_wdt_info               info;  /* Immutable hardware capability and reset-cause snapshot */
  struct os_wdt_dev        *owner; /* Bound by os_wdt_register_device() */
} os_wdt_backend;

os_result os_wdt_register_device(const os_device_desc *dev,
                                 os_wdt_backend *backend);
void      os_wdt_family_reset(void);
void      os_wdt_backend_on_pretimeout(os_wdt_backend *backend);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_WDT_H */
