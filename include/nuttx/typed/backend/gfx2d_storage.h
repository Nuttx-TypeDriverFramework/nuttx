#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_GFX2D_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_GFX2D_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/gfx2d_storage.h> may only be included by generated firmware code or the kernel gfx2d family runtime."
#endif

#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#include <nuttx/typed/backend/gfx2d.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifndef CONFIG_OS_GFX2D_BATCH_CHUNK
#  define CONFIG_OS_GFX2D_BATCH_CHUNK 16u
#endif

_Static_assert((CONFIG_OS_GFX2D_BATCH_CHUNK >= 1u) &&
                 (CONFIG_OS_GFX2D_BATCH_CHUNK <= 64u),
               "CONFIG_OS_GFX2D_BATCH_CHUNK must be in [1..64]");

#ifdef __cplusplus
extern "C" {
#endif

struct os_gfx2d_session;

struct os_gfx2d_dev
{
  const os_device_desc    *dev;
  os_gfx2d_backend        *hw;
  os_gfx2d_family_config_t config;
  os_gfx2d_info            info;

  struct os_gfx2d_session *sessions_head;
  uint16_t                 open_count;
  bool                     initialized;
  bool                     registered;
  bool                     faulted;

  /* Active ISR-chained chunk state (guarded by priv->lock) */
  uint32_t                 chunk_index;
  uint32_t                 chunk_len;
  uint32_t                 chunk_completed;
  bool                     batch_active;
  bool                     batch_hw_running;
  bool                     batch_cancel_req;
  os_result                batch_err;

  /* Cumulative runtime telemetry (guarded by priv->lock) */
  uint64_t                 op_count;
  uint64_t                 batch_count;
  uint64_t                 pixel_count;
  uint32_t                 error_count;
  uint32_t                 abort_count;
  uint32_t                 timeout_count;

  /* Device-owned resolved chunk window (zero stack/heap on hot path) */
  os_gfx2d_hw_op           chunk_ops[CONFIG_OS_GFX2D_BATCH_CHUNK];

  _Alignas(uint64_t) uint64_t sync_storage[24];
};

_Static_assert(sizeof(((struct os_gfx2d_dev *)0)->sync_storage) ==
                 24u * sizeof(uint64_t),
               "os_gfx2d_dev.sync_storage must be 192 bytes");
_Static_assert((offsetof(struct os_gfx2d_dev, sync_storage) %
                _Alignof(uint64_t)) == 0u,
               "os_gfx2d_dev.sync_storage must be 8-byte aligned");

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_GFX2D_STORAGE_H */
