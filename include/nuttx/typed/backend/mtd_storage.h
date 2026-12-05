#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_MTD_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_MTD_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/mtd_storage.h> may only be included by generated firmware code or the kernel MTD family runtime."
#endif

#include <nuttx/typed/backend/mtd.h>
#include <stdbool.h>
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
  _Alignas(uintptr_t) uintptr_t sync_storage[64];
};

typedef struct os_mtd_dev
{
  struct os_mtd_port port;
} os_mtd_dev;

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_MTD_STORAGE_H */
