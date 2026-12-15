#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_MTD_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_MTD_H

#include <nuttx/typed/mtd.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_mtd_family_config_t
{
  uint32_t flags;
} os_mtd_family_config_t;

typedef struct os_mtd_port os_mtd_port;
typedef struct os_mtd_backend os_mtd_backend;

typedef struct os_mtd_backend_ops
{
  /* Thread-context SMP Backend IRQ-Quiesce Contract (see platform.h):
   * close() (and thread-context abort() when hardware DMA/IRQs are halted)
   * MUST mask affected hardware IRQ source(s) and invoke
   * os_device_irq_synchronize_all(dev) before returning.
   */
  os_result (*open)(os_mtd_backend *hw);
  void (*close)(os_mtd_backend *hw);
  /* Optional: called unlocked to cancel an in-flight indirect read/write/erase.
   * Suppressed while entering XIP; xip_enter() backends poll
   * os_mtd_backend_is_closing() instead.
   */
  void (*abort)(os_mtd_backend *hw);
  os_result (*get_info)(os_mtd_backend *hw, os_mtd_info *out);
  os_result (*read)(os_mtd_backend *hw,
                    uint64_t offset,
                    uint8_t *buf,
                    uint32_t len,
                    os_deadline deadline);
  os_result (*write)(os_mtd_backend *hw,
                     uint64_t offset,
                     const uint8_t *buf,
                     uint32_t len,
                     os_deadline deadline);
  os_result (*erase)(os_mtd_backend *hw,
                     uint64_t offset,
                     uint64_t len,
                     os_deadline deadline);

  /* Optional paired hooks (both non-NULL or both NULL). Backend owns any MPU
   * mapping and D/I-cache maintenance across XIP entry/exit. If xip_exit()
   * returns failure during os_mtd_close(), core keeps XIP active, cancels the
   * close, and leaves peripheral clocks enabled (skipping close()).
   */
  os_result (*xip_enter)(os_mtd_backend *hw,
                         os_mtd_xip_view *out,
                         os_deadline deadline);
  os_result (*xip_exit)(os_mtd_backend *hw);
} os_mtd_backend_ops;

struct os_mtd_backend
{
  const os_mtd_backend_ops *ops;
  os_mtd_port              *owner;
};

os_result os_mtd_register_device(const os_device_desc *dev,
                                 os_mtd_backend *hw);
bool os_mtd_backend_is_closing(const os_mtd_port *port);
void os_mtd_family_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_MTD_H */
