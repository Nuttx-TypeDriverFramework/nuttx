#ifndef __DRIVERS_TYPED_USB_USB_INTERNAL_H
#define __DRIVERS_TYPED_USB_USB_INTERNAL_H

#include <drivers/typed/core/internal.h>
#include <nuttx/typed/backend/usb_dev.h>
#include <nuttx/typed/backend/usb_dev_storage.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct usb_dev_event_waiter
{
  os_usb_dev_listener          listener;
  struct usb_dev_event_waiter *next_waiter;
  os_usb_dev_port             *port;
  sem_t                        sem;
  uint32_t                     captured_events;
  uint32_t                     captured_seq;
  bool                         signaled;
  bool                         reset_aborted;
} usb_dev_event_waiter;

typedef struct usb_dev_sync_priv
{
  spinlock_t            lock;
  mutex_t               lifecycle_lock;
  sem_t                 unwatch_quiesce_sem;
  sem_t                 reset_quiesce_sem;
  os_usb_dev_listener  *watchers_head;
  usb_dev_event_waiter *waiters_head;
  os_usb_dev_port      *next_port;
  uint32_t              last_event_mask;
  uint32_t              active_waiters;
  uint32_t              watcher_count;
  bool                  reset_waiting;
} usb_dev_sync_priv;

static inline os_result usb_dev_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_USB, 0u, 0u);
}

static inline os_result usb_dev_norm_res(os_result res)
{
  if (res.code != OS_OK && res.domain == 0u)
    {
      res.domain = OS_DOMAIN_USB;
    }

  return res;
}

static inline usb_dev_sync_priv *usb_dev_priv(os_usb_dev_port *port)
{
  return (usb_dev_sync_priv *)(uintptr_t)port->sync_storage;
}

/* Internal helpers shared between usb_dev.c and usb_ep0.c */

void usb_dev_notify_events(os_usb_dev_port *port, uint32_t events);
void usb_dev_close_all_non_ep0(os_usb_dev_port *port);
void usb_dev_release_ep_dma(os_usb_dev_port *port,
                            bool is_in,
                            uint8_t ep_num,
                            uint32_t valid_bytes,
                            bool hardware_quiesced);
void usb_dev_release_setup_dma(os_usb_dev_port *port);
os_result usb_dev_rearm_setup(os_usb_dev_port *port);
os_usb_function *usb_dev_find_function_by_iface(os_usb_dev_port *port,
                                                uint8_t iface);
os_usb_function *usb_dev_find_function_by_ep(os_usb_dev_port *port,
                                             uint8_t ep_addr);

/* EP0 state machine entrypoints implemented in usb_ep0.c */

void usb_ep0_reset(os_usb_dev_port *port);
void usb_ep0_handle_setup(os_usb_dev_port *port, const uint8_t setup_8b[8]);
void usb_ep0_on_in_done(os_usb_dev_port *port, uint32_t xferred);
void usb_ep0_on_out_done(os_usb_dev_port *port, uint32_t xferred);

#endif /* __DRIVERS_TYPED_USB_USB_INTERNAL_H */
