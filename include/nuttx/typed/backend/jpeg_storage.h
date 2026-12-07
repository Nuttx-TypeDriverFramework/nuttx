#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_JPEG_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_JPEG_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/jpeg_storage.h> may only be included by generated firmware code or the kernel jpeg family runtime."
#endif

#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#include <nuttx/typed/backend/jpeg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_jpeg_session;

struct os_jpeg_dev
{
  const os_device_desc   *dev;
  os_jpeg_backend        *hw;
  os_jpeg_family_config_t config;
  os_jpeg_info            info;

  struct os_jpeg_session *sessions_head;
  uint16_t                open_count;
  bool                    initialized;
  bool                    registered;
  bool                    faulted;

  /* Active job state (guarded by priv->lock; cancel mirrored lock-free) */
  bool                    job_active;
  bool                    job_cancel_req;

  /* Cumulative runtime telemetry (guarded by priv->lock) */
  uint64_t                decode_count;
  uint64_t                encode_count;
  uint64_t                pixel_count;
  uint32_t                error_count;
  uint32_t                abort_count;
  uint32_t                timeout_count;

  _Alignas(uint64_t) uint64_t sync_storage[24];
};

_Static_assert(sizeof(((struct os_jpeg_dev *)0)->sync_storage) ==
                 24u * sizeof(uint64_t),
               "os_jpeg_dev.sync_storage must be 192 bytes");
_Static_assert((offsetof(struct os_jpeg_dev, sync_storage) %
                _Alignof(uint64_t)) == 0u,
               "os_jpeg_dev.sync_storage must be 8-byte aligned");

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_JPEG_STORAGE_H */
