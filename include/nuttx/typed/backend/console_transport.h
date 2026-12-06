#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_CONSOLE_TRANSPORT_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_CONSOLE_TRANSPORT_H

/* Transport-agnostic byte-stream contract for /dev/console (zero void*). */

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_console_rx_listener
{
  void (*on_rx_ready)(struct os_console_rx_listener *self);
} os_console_rx_listener;

typedef struct os_console_transport_caps
{
  uint32_t baudrate;
  bool     rx_enabled;
} os_console_transport_caps;

typedef struct os_console_transport_ops
{
  os_result (*open_device)(const struct os_device_desc *dev,
                           uint32_t *out_handle,
                           os_console_transport_caps *out_caps);
  os_result (*close)(uint32_t handle, os_deadline deadline);
  os_result (*write)(uint32_t handle,
                     const uint8_t *buf,
                     uint32_t len,
                     os_deadline deadline,
                     uint32_t *out_sent);
  os_result (*read)(uint32_t handle,
                    uint8_t *buf,
                    uint32_t len,
                    os_deadline deadline,
                    uint32_t *out_read);
  os_result (*drain)(uint32_t handle, os_deadline deadline);
  os_result (*set_rx_listener)(uint32_t handle,
                               os_console_rx_listener *listener);
} os_console_transport_ops;

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_CONSOLE_TRANSPORT_H */
