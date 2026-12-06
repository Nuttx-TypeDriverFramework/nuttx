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

struct os_mtd_port
{
  const os_device_desc *dev;
  os_mtd_backend *hw;
  os_mtd_family_config_t config;
  uint32_t active_ops;
  uint16_t slot_index;
  uint16_t generation;
  bool open;
  bool closing;
  bool xip_active;
  bool initialized;
  bool registered;
  _Alignas(uint64_t) uint64_t sync_storage[32];
};

_Static_assert(sizeof(((struct os_mtd_port *)0)->sync_storage) ==
                 32u * sizeof(uint64_t),
               "os_mtd_port.sync_storage must be 256 bytes");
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
