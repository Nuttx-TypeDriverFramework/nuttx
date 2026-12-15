#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_JPEG_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_JPEG_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/jpeg_storage.h> may only be included by generated firmware code or the kernel jpeg family runtime."
#endif

#include <nuttx/typed/backend/jpeg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_jpeg_dev
{
  os_jpeg_backend *hw;
  os_jpeg_info     info;
  bool             faulted;

  /* Active job state (guarded by priv->msess.lock; cancel lives in priv->cancel_flag) */
  bool             job_active;

  /* Cumulative runtime telemetry (guarded by priv->msess.lock) */
  uint64_t         decode_count;
  uint64_t         encode_count;
  uint64_t         pixel_count;
  uint32_t         error_count;
  uint32_t         abort_count;
  uint32_t         timeout_count;

  _Alignas(uint64_t) uint64_t sync_storage[sizeof(uintptr_t) == 4u ? 24u : 30u];
};

_Static_assert(sizeof(((struct os_jpeg_dev *)0)->sync_storage) ==
                 (sizeof(uintptr_t) == 4u ? 24u : 30u) * sizeof(uint64_t),
               "os_jpeg_dev.sync_storage size mismatch");
_Static_assert((offsetof(struct os_jpeg_dev, sync_storage) %
                _Alignof(uint64_t)) == 0u,
               "os_jpeg_dev.sync_storage must be 8-byte aligned");

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_JPEG_STORAGE_H */
