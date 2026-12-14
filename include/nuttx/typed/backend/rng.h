#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_RNG_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_RNG_H

#include <nuttx/typed/platform.h>
#include <nuttx/typed/rng.h>
#include <nuttx/typed/types.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_rng_dev     os_rng_dev;
typedef struct os_rng_backend os_rng_backend;

typedef struct os_rng_family_config_t
{
  uint32_t flags; /* Reserved (0); satisfies ISO C11 non-empty struct */
} os_rng_family_config_t;

typedef struct os_rng_slice_diag
{
  uint32_t seed_errors;  /* Seed/health errors seen during slice (recovered or fatal) */
  uint32_t clock_errors; /* Clock errors seen during slice */
} os_rng_slice_diag;

typedef struct os_rng_backend_ops
{
  /* Optional; thread context serialized under lifecycle_lock (open_count 0->1 / 1->0).
   * Backends with IsSessionParked=true enable peripheral clock & RNG core in
   * session_open and deinit + gate off peripheral clock in session_close.
   */
  os_result (*session_open)(os_rng_backend *backend);
  void      (*session_close)(os_rng_backend *backend);

  /* Required; thread context serialized under hw_lock (PI mutex):
   * Fill buf[0..len-1] (0 < len <= slice_bytes) with hardware entropy bytes.
   * Per-word fault-first & deadline ordering contract:
   *   1. Check clock-monitor fault FIRST -> diag->clock_errors++ and
   *      return OS_IO_ERROR + OS_RNG_ERR_CLOCK_ERROR (never masked as OS_BUSY).
   *   2. Check entropy seed/health fault SECOND -> diag->seed_errors++:
   *      - Under OS_DEADLINE_IMMEDIATE (0): MUST NOT perform blocking recovery
   *        or clear a latched seed fault indicator (even when the live status
   *        has cleared); return OS_IO_ERROR + OS_RNG_ERR_SEED_ERROR immediately.
   *      - Under finite/infinite deadline: check finite deadline expiry first,
   *        then run bounded hardware reinitialization recovery (max 3 retries).
   *   3. If no entropy word is ready: under OS_DEADLINE_IMMEDIATE return
   *      OS_BUSY; if a finite deadline has expired return OS_TIMEOUT.
   *   4. On hardware wait timeout: check finite deadline expiry BEFORE advancing
   *      the bounded internal stall watchdog (never infinite spin under
   *      OS_DEADLINE_INFINITE -> OS_IO_ERROR + OS_RNG_ERR_HW_FAULT).
   * Populate *diag (if non-NULL) with transient or fatal seed/clock error counts.
   */
  os_result (*generate)(os_rng_backend *backend,
                        uint8_t *buf,
                        size_t len,
                        os_deadline deadline,
                        os_rng_slice_diag *diag);
} os_rng_backend_ops;

struct os_rng_backend
{
  const os_rng_backend_ops *ops;
  os_rng_info               info;  /* Immutable metadata populated before register; core reads caps & word_bytes */
  struct os_rng_dev        *owner; /* Bound by os_rng_register_device() */
};

os_result os_rng_register_device(const os_device_desc *dev,
                                 os_rng_backend *backend);
void      os_rng_family_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_RNG_H */
