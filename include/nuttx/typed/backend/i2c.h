#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_I2C_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_I2C_H

#include <nuttx/typed/dma.h>
#include <nuttx/typed/i2c.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OS_I2C_DMA_MIN_BYTES 16u

typedef struct os_i2c_family_config_t
{
  uint32_t speed_hz;
  uint32_t max_sessions; /* 0 = unlimited; non-zero = optional soft cap */
  bool auto_recover;
  os_family_dma_caps dma;
} os_i2c_family_config_t;

typedef enum os_i2c_step_flags
{
  OS_I2C_STEP_NONE   = 0u,
  OS_I2C_STEP_START  = 1u << 0,
  OS_I2C_STEP_RELOAD = 1u << 1,
  OS_I2C_STEP_STOP   = 1u << 2
} os_i2c_step_flags;

typedef struct os_i2c_step_desc
{
  uint16_t addr;
  os_i2c_msg_dir dir;
  uint32_t step_flags;
  uint32_t len;
} os_i2c_step_desc;

typedef struct os_i2c_bus os_i2c_bus;
typedef struct os_i2c_backend os_i2c_backend;

typedef struct os_i2c_backend_ops
{
  /* Three-tier transfer step primitives: unused transport slots may be NULL.
   * step_poll() and recover_bus() MUST poll abort_flag via
   * os_typed_abort_requested(abort_flag) (<nuttx/typed/backend/sync.h>) for
   * SMP acquire visibility.
   */
  os_result (*step_poll)(os_i2c_backend *hw,
                         const os_i2c_step_desc *step,
                         const uint8_t *tx_buf,
                         uint8_t *rx_buf,
                         os_deadline deadline,
                         const volatile bool *abort_flag);
  os_result (*step_irq)(os_i2c_backend *hw,
                        const os_i2c_step_desc *step,
                        const uint8_t *tx_buf,
                        uint8_t *rx_buf);
  os_result (*step_dma)(os_i2c_backend *hw,
                        const os_i2c_step_desc *step,
                        uintptr_t safe_dma_addr);

  os_result (*recover_bus)(os_i2c_backend *hw,
                           os_deadline deadline,
                           const volatile bool *abort_flag);
  /* allow_isr = true: may be called without holding the bus FIFO gate. */
  bool (*is_bus_busy)(os_i2c_backend *hw);
  /* Thread-context SMP Backend IRQ-Quiesce Contract (see platform.h):
   * abort() and shutdown() MUST mask affected hardware interrupt source(s)
   * and invoke os_device_irq_synchronize_all(dev) before returning.
   */
  void (*abort)(os_i2c_backend *hw);
  os_result (*shutdown)(os_i2c_backend *hw);
} os_i2c_backend_ops;

struct os_i2c_backend
{
  const os_i2c_backend_ops *ops;
  os_i2c_bus               *owner; /* Bound by os_i2c_register_device() */
};

os_result os_i2c_register_device(const os_device_desc *dev,
                                 os_i2c_backend *hw);
void os_i2c_backend_step_done(os_i2c_bus *bus, os_result status);
void os_i2c_family_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_I2C_H */
