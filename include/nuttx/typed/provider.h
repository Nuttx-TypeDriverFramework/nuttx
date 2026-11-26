#ifndef __INCLUDE_NUTTX_TYPED_PROVIDER_H
#define __INCLUDE_NUTTX_TYPED_PROVIDER_H

#include <nuttx/typed/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Direct device hardware resource kinds */

#define OS_RESOURCE_CLOCK   1u
#define OS_RESOURCE_PIN     2u
#define OS_RESOURCE_IRQ     3u

typedef struct os_device_resource
{
  uint16_t kind;
  os_device_id provider_device_id;
  const void *config;
} os_device_resource;

/* 1. Clock Provider */

typedef struct os_clock_provider_ops
{
  os_result (*enable)(void *context, const void *config);
  os_result (*disable)(void *context, const void *config);
  os_result (*get_rate_hz)(void *context, const void *config,
                           uint32_t *out_hz);
} os_clock_provider_ops;

os_result os_clock_provider_register(os_device_id provider_device_id,
                                     const os_clock_provider_ops *ops,
                                     void *context);
os_result os_clock_get_rate_hz(os_device_id provider_device_id,
                               const void *config, uint32_t *out_hz);

/* 2. Pin / GPIO Mux Provider */

typedef struct os_pin_provider_ops
{
  os_result (*apply)(void *context, const void *config);
  os_result (*release)(void *context, const void *config);
} os_pin_provider_ops;

os_result os_pin_provider_register(os_device_id provider_device_id,
                                   const os_pin_provider_ops *ops,
                                   void *context);

/* 3. Interrupt Controller Provider */

typedef void (*os_irq_handler)(void *arg);

typedef struct os_irq_provider_ops
{
  os_result (*enable)(void *context, const void *config);
  os_result (*disable)(void *context, const void *config);
  os_result (*attach)(void *context, const void *config,
                      os_irq_handler handler, void *arg);
} os_irq_provider_ops;

os_result os_irq_provider_register(os_device_id provider_device_id,
                                   const os_irq_provider_ops *ops,
                                   void *context);
os_result os_irq_attach(os_device_id provider_device_id, const void *config,
                        os_irq_handler handler, void *arg);
os_result os_irq_enable(os_device_id provider_device_id, const void *config);
os_result os_irq_disable(os_device_id provider_device_id, const void *config);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_PROVIDER_H */
