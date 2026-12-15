#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_GPIO_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_GPIO_H

#include <nuttx/typed/gpio.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum os_gpio_phys_edge
{
  OS_GPIO_PHYS_EDGE_NONE    = 0u,
  OS_GPIO_PHYS_EDGE_RISING  = 1u << 0,
  OS_GPIO_PHYS_EDGE_FALLING = 1u << 1,
  OS_GPIO_PHYS_EDGE_BOTH    = (1u << 0) | (1u << 1)
} os_gpio_phys_edge;

typedef struct os_gpio_family_config_t
{
  uint32_t          caps;              /* os_gpio_caps */
  uint32_t          debounce_ms;       /* 0 = no software debounce */
  os_gpio_direction initial_direction;
  os_gpio_drive     initial_drive;
  os_gpio_pull      initial_pull;
  os_gpio_level     initial_level;
  bool              active_low;
} os_gpio_family_config_t;

typedef struct os_gpio_dev os_gpio_dev;
typedef struct os_gpio_backend os_gpio_backend;

/* read_phys, write_phys, and toggle_phys execute with allow_isr = true.
 * When toggle_phys == NULL, the family core holds a leaf spinlock across
 * read_phys and write_phys for read-modify-write atomicity. read_phys may
 * also execute from timer-ISR context during software debounce evaluation.
 * set_irq_edge and shutdown are invoked strictly in thread context.
 * SMP Backend IRQ-Quiesce Contract (see platform.h): set_irq_edge() when
 * disabling edges (OS_GPIO_PHYS_EDGE_NONE) and shutdown() MUST mask affected
 * hardware IRQ source(s) and invoke os_device_irq_synchronize_all(dev) before
 * returning.
 */
typedef struct os_gpio_backend_ops
{
  os_result (*read_phys)(os_gpio_backend *hw, bool *out_high);
  os_result (*write_phys)(os_gpio_backend *hw, bool high);
  os_result (*toggle_phys)(os_gpio_backend *hw);
  os_result (*set_irq_edge)(os_gpio_backend *hw, uint32_t phys_edge_mask);
  os_result (*shutdown)(os_gpio_backend *hw);
} os_gpio_backend_ops;

struct os_gpio_backend
{
  const os_gpio_backend_ops *ops;
  os_gpio_dev               *owner; /* Bound by os_gpio_register_device() */
};

os_result os_gpio_register_device(const os_device_desc *dev,
                                  os_gpio_backend *hw);

/* ISR-safe edge notification. Pass OS_GPIO_PHYS_EDGE_RISING or
 * OS_GPIO_PHYS_EDGE_FALLING when hardware latched a distinct single edge so
 * narrow pulses (debounce_ms == 0) are not dropped; pass
 * OS_GPIO_PHYS_EDGE_NONE on shared dual-edge pending hardware to infer from
 * current_phys_high.
 * SMP Lock-Order Contract: backends MUST NOT hold any spinlock across
 * os_gpio_backend_irq_event() (debounce arming acquires NuttX Level-2
 * enter_critical_section()).
 */
void os_gpio_backend_irq_event(os_gpio_dev *line,
                               os_gpio_phys_edge latched_edge,
                               bool current_phys_high);
void os_gpio_family_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_GPIO_H */
