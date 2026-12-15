#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_SPI_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_SPI_H

#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/spi.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OS_SPI_POLL_FASTPATH_BYTES 8u

typedef struct os_spi_family_config_t
{
  uint32_t max_hz;
  uint32_t max_sessions; /* 0 = unlimited; non-zero = optional soft cap */
  os_family_dma_caps dma;
} os_spi_family_config_t;

typedef struct os_spi_bus os_spi_bus;
typedef struct os_spi_backend os_spi_backend;

typedef struct os_spi_backend_ops
{
  os_result (*configure)(os_spi_backend *hw,
                         const os_spi_slave_config *slave,
                         uint32_t *out_actual_hz);
  os_result (*set_cs)(os_spi_backend *hw, uint32_t cs_id, bool active);

  /* Three-tier transfer primitives: unused transport slots may be NULL.
   * xfer_poll() MUST poll abort_flag via os_typed_abort_requested(abort_flag)
   * (<nuttx/typed/backend/sync.h>) for SMP acquire visibility.
   */
  os_result (*xfer_poll)(os_spi_backend *hw,
                         const uint8_t *tx_buf,
                         uint8_t *rx_buf,
                         uint32_t len,
                         os_deadline deadline,
                         const volatile bool *abort_flag);
  os_result (*xfer_irq)(os_spi_backend *hw,
                        const uint8_t *tx_buf,
                        uint8_t *rx_buf,
                        uint32_t len);
  os_result (*xfer_dma)(os_spi_backend *hw,
                        uintptr_t tx_dma_addr,
                        bool tx_inc,
                        uintptr_t rx_dma_addr,
                        bool rx_inc,
                        uint32_t len,
                        bool is_last_chunk);

  /* Thread-context SMP Backend IRQ-Quiesce Contract (see platform.h):
   * abort() and shutdown() MUST mask affected hardware interrupt source(s)
   * and invoke os_device_irq_synchronize_all(dev) before returning.
   */
  void (*abort)(os_spi_backend *hw);
  os_result (*shutdown)(os_spi_backend *hw);
} os_spi_backend_ops;

struct os_spi_backend
{
  const os_spi_backend_ops *ops;
  os_spi_bus               *owner; /* Bound by os_spi_register_device() */
};

os_result os_spi_register_device(const os_device_desc *dev,
                                 os_spi_backend *hw);
void os_spi_backend_transfer_done(os_spi_bus *bus, os_result status);
void os_spi_family_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_SPI_H */
