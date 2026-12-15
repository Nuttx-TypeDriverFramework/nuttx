#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_CRC_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_CRC_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/crc_storage.h> may only be included by generated firmware code or the kernel crc family runtime."
#endif

#include <nuttx/config.h>

#include <nuttx/typed/backend/crc.h>
#include <stddef.h>
#include <stdint.h>

#ifndef CONFIG_OS_CRC_SLICE_BYTES
#  define CONFIG_OS_CRC_SLICE_BYTES 4096u
#endif

_Static_assert((CONFIG_OS_CRC_SLICE_BYTES >= 64u) &&
                 (CONFIG_OS_CRC_SLICE_BYTES <= 65536u),
               "CONFIG_OS_CRC_SLICE_BYTES must be in [64..65536]");

#ifdef __cplusplus
extern "C" {
#endif

struct os_crc_dev
{
  os_crc_backend *hw;
  os_crc_info     info;

  /* Cumulative runtime telemetry (guarded by priv->msess.lock) */
  uint64_t        total_bytes;
  uint64_t        op_count;
  uint64_t        slice_count;
  uint32_t        error_count;
  uint32_t        cancel_count;
  uint32_t        timeout_count;

  _Alignas(uint64_t) uint64_t sync_storage[sizeof(uintptr_t) == 4u ? 24u : 30u];
};

_Static_assert(sizeof(((struct os_crc_dev *)0)->sync_storage) ==
                 (sizeof(uintptr_t) == 4u ? 24u : 30u) * sizeof(uint64_t),
               "os_crc_dev.sync_storage size mismatch");
_Static_assert((offsetof(struct os_crc_dev, sync_storage) %
                _Alignof(uint64_t)) == 0u,
               "os_crc_dev.sync_storage must be 8-byte aligned");

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_CRC_STORAGE_H */
