#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_I2C_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_I2C_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/i2c_storage.h> may only be included by generated firmware code or the kernel I2C family runtime."
#endif

#include <nuttx/typed/backend/i2c.h>
#include <nuttx/typed/dma.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_i2c_bus
{
  const os_device_desc *dev;
  os_i2c_backend *hw;
  os_i2c_family_config_t config;
  bool dma_stream_open;

  /* Dynamic diagnostic counters */
  uint32_t tx_count;
  uint32_t nack_addr_count;
  uint32_t nack_data_count;
  uint32_t arlo_count;
  uint32_t berr_count;
  uint32_t timeout_count;
  uint32_t recover_count;

  /* Family-managed half-duplex DMA streaming state */
  os_i2c_step_desc cur_msg_base;
  uint32_t xfer_total;
  uint32_t xfer_done;
  uint32_t step_len;
  os_dma_stream dma_stream;
  os_dma_mapping_info dma_seg;

  _Alignas(uint64_t) uint64_t sync_storage[sizeof(uintptr_t) == 4u ? 24u : 38u];
};

_Static_assert(sizeof(((struct os_i2c_bus *)0)->sync_storage) ==
                 (sizeof(uintptr_t) == 4u ? 24u : 38u) * sizeof(uint64_t),
               "os_i2c_bus.sync_storage size mismatch");
_Static_assert((offsetof(struct os_i2c_bus, sync_storage) %
                 _Alignof(uint64_t)) == 0u,
               "os_i2c_bus.sync_storage must be 8-byte aligned");

typedef struct os_i2c_dev
{
  struct os_i2c_bus bus;
} os_i2c_dev;

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_I2C_STORAGE_H */
