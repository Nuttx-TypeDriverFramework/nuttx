#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_SPI_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_SPI_H

#include <nuttx/typed/platform.h>
#include <nuttx/typed/spi.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_spi_family_config_t
{
  uint32_t max_hz;
  uint32_t max_sessions;
  bool use_dma;
} os_spi_family_config_t;

typedef struct os_spi_bus os_spi_bus;
typedef struct os_spi_backend os_spi_backend;

typedef struct os_spi_backend_ops
{
  os_result (*configure)(os_spi_backend *hw,
                         const os_spi_slave_config *slave,
                         uint32_t *out_actual_hz);
  os_result (*set_cs)(os_spi_backend *hw, uint32_t cs_id, bool active);
  os_result (*transfer_start)(os_spi_backend *hw,
                              const uint8_t *tx_buf,
                              uint8_t *rx_buf,
                              uint32_t len);
  void (*transfer_stop)(os_spi_backend *hw);
  os_result (*shutdown)(os_spi_backend *hw);
} os_spi_backend_ops;

struct os_spi_backend
{
  const os_spi_backend_ops *ops;
};

os_spi_bus *os_spi_backend_register(const os_device_desc *dev,
                                    os_spi_backend *hw);
void os_spi_backend_transfer_done(os_spi_bus *bus, os_result status);
void os_spi_family_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_SPI_H */
