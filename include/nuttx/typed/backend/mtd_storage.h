#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_MTD_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_MTD_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/mtd_storage.h> may only be included by generated firmware code or the kernel MTD family runtime."
#endif

#include <nuttx/typed/backend/mtd.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OS_MTD_SYNC_STORAGE_WORDS (sizeof(uintptr_t) == 4u ? 20u : 28u)

struct os_mtd_port
{
  const os_device_desc *dev;
  os_mtd_backend *hw;
  os_mtd_family_config_t config;
  uint64_t read_bytes;
  uint64_t write_bytes;
  uint64_t erase_bytes;
  uint32_t error_count;
  _Alignas(uint64_t) uint64_t sync_storage[OS_MTD_SYNC_STORAGE_WORDS];
};

_Static_assert((offsetof(struct os_mtd_port, sync_storage) %
                 _Alignof(uint64_t)) == 0u,
               "os_mtd_port.sync_storage must be 8-byte aligned");

typedef struct os_mtd_dev
{
  struct os_mtd_port port;
} os_mtd_dev;

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_MTD_STORAGE_H */
