#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_SPI_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_SPI_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/spi_storage.h> may only be included by generated firmware code or the kernel SPI family runtime."
#endif

#include <nuttx/typed/backend/spi.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OS_SPI_MAX_SLAVE_SESSIONS 8u

typedef struct os_spi_session_slot
{
  os_spi_slave_config slave;
  uint32_t active_ops;
  uint32_t abort_seq;
  uint16_t generation;
  bool open;
  bool closing;
} os_spi_session_slot;

struct os_spi_bus
{
  const os_device_desc *dev;
  os_spi_backend *hw;
  os_spi_family_config_t config;
  os_spi_slave_config applied_slave;
  uint32_t actual_hz;
  uint32_t open_count;
  uint16_t active_session_idx;
  uint16_t bus_index;
  bool has_applied_slave;
  bool xfer_active;
  bool initialized;
  bool registered;
  os_result xfer_status;
  os_spi_session_slot sessions[OS_SPI_MAX_SLAVE_SESSIONS];
  _Alignas(uintptr_t) uintptr_t sync_storage[64];
};

typedef struct os_spi_dev
{
  struct os_spi_bus bus;
} os_spi_dev;

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_SPI_STORAGE_H */
