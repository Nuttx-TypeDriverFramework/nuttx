#ifndef __DRIVERS_TYPED_USB_USB_INTERNAL_H
#define __DRIVERS_TYPED_USB_USB_INTERNAL_H

#include <drivers/typed/core/internal.h>
#include <nuttx/typed/backend/usb_dev.h>
#include <nuttx/typed/backend/usb_dev_storage.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

_Static_assert(sizeof(os_usb_device_state) == 1u ||
               sizeof(os_usb_device_state) == 2u ||
               sizeof(os_usb_device_state) == 4u,
               "os_usb_device_state must support lock-free __atomic ops");
_Static_assert(sizeof(os_usb_speed) == 1u ||
               sizeof(os_usb_speed) == 2u ||
               sizeof(os_usb_speed) == 4u,
               "os_usb_speed must support lock-free __atomic ops");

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

#define USB_DEV_SYNC_LOCK_MAGIC UINT32_C(0x5553424C)

typedef struct usb_dev_sync_priv
{
  spinlock_t            lock;
  os_typed_session      session;
  os_typed_pi_lock      lifecycle_lock;
  os_typed_drain_ref    bus_ref;   /* ISR upcalls + non-EP0 DMA prepare/release */
  os_typed_drain_ref    port_ref;  /* Lifecycle/waiter callers + ISR get_info() */
  os_typed_reg_node     reg_node;
  os_typed_watcher_list watchers;
  usb_dev_event_waiter *waiters_head;
  uint32_t              last_event_mask;
  uint32_t              lock_inited; /* USB_DEV_SYNC_LOCK_MAGIC once initialized */
} usb_dev_sync_priv;

static inline os_result usb_dev_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_USB, 0u, 0u);
}

static inline os_result usb_dev_norm_res(os_result res)
{
  return os_typed_norm_res(res, OS_DOMAIN_USB);
}

static inline usb_dev_sync_priv *usb_dev_priv(os_usb_dev_port *port)
{
  return (usb_dev_sync_priv *)(uintptr_t)port->sync_storage;
}

static inline os_usb_dev_port *usb_dev_port_from_priv(usb_dev_sync_priv *priv)
{
  return (os_usb_dev_port *)(uintptr_t)(
    (uintptr_t)priv - offsetof(struct os_usb_dev_port, sync_storage));
}

/* Unified atomic accessors (ALL reads/writes of phase, state, speed use these) */

static inline os_usb_dev_phase usb_dev_phase_load_acq(const os_usb_dev_port *p)
{
  return __atomic_load_n(&p->phase, __ATOMIC_ACQUIRE);
}

static inline os_usb_dev_phase usb_dev_phase_load_rlx(const os_usb_dev_port *p)
{
  return __atomic_load_n(&p->phase, __ATOMIC_RELAXED);
}

static inline void usb_dev_phase_store_rel(os_usb_dev_port *p,
                                           os_usb_dev_phase v)
{
  __atomic_store_n(&p->phase, v, __ATOMIC_RELEASE);
}

static inline os_usb_device_state usb_dev_state_load_acq(
  const os_usb_dev_port *p)
{
  return __atomic_load_n(&p->state, __ATOMIC_ACQUIRE);
}

static inline void usb_dev_state_store_rel(os_usb_dev_port *p,
                                           os_usb_device_state v)
{
  __atomic_store_n(&p->state, v, __ATOMIC_RELEASE);
}

static inline os_usb_speed usb_dev_speed_load_acq(const os_usb_dev_port *p)
{
  return __atomic_load_n(&p->speed, __ATOMIC_ACQUIRE);
}

static inline void usb_dev_speed_store_rel(os_usb_dev_port *p, os_usb_speed v)
{
  __atomic_store_n(&p->speed, v, __ATOMIC_RELEASE);
}

static inline bool usb_dev_is_connected_locked(const os_usb_dev_port *port)
{
  return port != NULL &&
         usb_dev_phase_load_rlx(port) == OS_USB_DEV_PHASE_CONNECTED;
}

static inline bool usb_dev_is_connected(const os_usb_dev_port *port)
{
  return port != NULL &&
         usb_dev_phase_load_acq(port) == OS_USB_DEV_PHASE_CONNECTED;
}

static inline bool usb_dev_bus_enter(os_usb_dev_port *port)
{
  usb_dev_sync_priv *priv;
  irqstate_t flags;
  bool ok;

  if (port == NULL ||
      usb_dev_phase_load_acq(port) != OS_USB_DEV_PHASE_CONNECTED)
    {
      return false;
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  ok = (usb_dev_phase_load_rlx(port) == OS_USB_DEV_PHASE_CONNECTED) &&
       os_typed_drain_try_enter_locked(&priv->bus_ref);
  spin_unlock_irqrestore(&priv->lock, flags);
  return ok;
}

static inline void usb_dev_bus_leave(os_usb_dev_port *port)
{
  if (port != NULL)
    {
      usb_dev_sync_priv *priv = usb_dev_priv(port);
      os_typed_drain_leave(&priv->bus_ref, &priv->lock);
    }
}

static inline os_usb_ep_slot *usb_dev_ep_slot_ptr(os_usb_dev_port *port,
                                                  bool is_in,
                                                  uint8_t ep_num)
{
  return is_in ? &port->ep_in[ep_num] : &port->ep_out[ep_num];
}

static inline bool usb_dev_ep_ready_locked(const os_usb_dev_port *port,
                                           bool is_in,
                                           uint8_t ep_num)
{
  const os_usb_ep_slot *slot;

  if (port == NULL ||
      usb_dev_phase_load_rlx(port) != OS_USB_DEV_PHASE_CONNECTED ||
      port->hw == NULL || port->hw->ops == NULL)
    {
      return false;
    }

  if (ep_num == 0u)
    {
      return true;
    }

  slot = is_in ? &port->ep_in[ep_num] : &port->ep_out[ep_num];
  return slot->hw_open && slot->owner != NULL;
}

static inline void usb_dev_ep0_abort_locked(os_usb_dev_port *port,
                                            bool abort_in,
                                            bool abort_out)
{
  if (port != NULL &&
      usb_dev_phase_load_rlx(port) != OS_USB_DEV_PHASE_UNINIT &&
      port->hw != NULL && port->hw->ops != NULL &&
      port->hw->ops->ep_abort != NULL)
    {
      if (abort_in)
        {
          port->hw->ops->ep_abort(port->hw, os_usb_ep_addr_in(0u));
        }
      if (abort_out)
        {
          port->hw->ops->ep_abort(port->hw, os_usb_ep_addr_out(0u));
        }
    }
}

/* Internal helpers implemented in usb_dev.c (shared with usb_ep0.c) */

void usb_dev_notify_events(os_usb_dev_port *port, uint32_t events);
void usb_dev_close_all_non_ep0(os_usb_dev_port *port);
os_result usb_dev_arm_setup(os_usb_dev_port *port);
os_result usb_dev_ep0_tx(os_usb_dev_port *port,
                         const uint8_t *buf,
                         uint32_t len);
os_result usb_dev_ep0_rx(os_usb_dev_port *port, uint32_t off, uint32_t len);
os_result usb_dev_ep0_stall(os_usb_dev_port *port,
                            uint8_t ep_addr,
                            bool stall);
os_usb_function *usb_dev_find_function_by_iface(const os_usb_dev_port *port,
                                                uint8_t iface);
os_usb_function *usb_dev_find_function_by_ep(const os_usb_dev_port *port,
                                             uint8_t ep_addr);

/* EP0 state machine entrypoints implemented in usb_ep0.c */

void usb_ep0_reset_locked(os_usb_dev_port *port, bool clear_setup_armed);
void usb_ep0_stall(os_usb_dev_port *port);
void usb_ep0_handle_setup(os_usb_dev_port *port, const uint8_t setup_8b[8]);
void usb_ep0_on_in_done(os_usb_dev_port *port, uint32_t xferred);
void usb_ep0_on_out_done(os_usb_dev_port *port, uint32_t xferred);

#endif /* __DRIVERS_TYPED_USB_USB_INTERNAL_H */
