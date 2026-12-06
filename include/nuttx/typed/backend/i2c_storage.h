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

typedef struct os_i2c_slave_session os_i2c_slave_session;

struct os_i2c_bus
{
  const os_device_desc *dev;
  os_i2c_backend *hw;
  os_i2c_family_config_t config;
  uint32_t open_count;
  os_i2c_slave_session *sessions_head;
  os_i2c_slave_session *active_session;
  bool xfer_active;
  bool xfer_dma_mode;
  bool xfer_launching_step;
  bool xfer_pending_step_done;
  volatile bool poll_abort;
  bool dma_stream_open;
  bool initialized;
  bool registered;
  os_result xfer_status;
  os_result xfer_pending_status;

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

  _Alignas(uint64_t) uint64_t sync_storage[24];
};

_Static_assert(sizeof(((struct os_i2c_bus *)0)->sync_storage) ==
                 24u * sizeof(uint64_t),
               "os_i2c_bus.sync_storage must be 192 bytes");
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
