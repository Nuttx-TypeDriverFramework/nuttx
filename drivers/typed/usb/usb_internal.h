#ifndef __DRIVERS_TYPED_USB_USB_INTERNAL_H
#define __DRIVERS_TYPED_USB_USB_INTERNAL_H

#include <drivers/typed/core/thread_internal.h>
#include <drivers/typed/platform/platform_internal.h>
#include <drivers/typed/usb/usb_ep_halt_internal.h>
#include <nuttx/typed/backend/usb_dev.h>
#include <nuttx/typed/backend/usb_dev_storage.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef CONFIG_OS_DMA
#  define USB_DEV_HAVE_DMA 1
#else
#  define USB_DEV_HAVE_DMA 0
#endif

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
  os_typed_waiter              base;
  struct usb_dev_event_waiter *next_waiter;
  os_usb_dev_port             *port;
  uint32_t                     captured_events;
  uint32_t                     captured_seq;
  bool                         signaled;
  bool                         reset_aborted;
} usb_dev_event_waiter;

typedef struct usb_dev_sync_priv
{
  os_typed_dev_sync     sync;            /* MUST remain first member */
  spinlock_t            lock;
  os_typed_pi_lock      lifecycle_lock;
  os_typed_drain_ref    bus_ref;         /* ISR upcalls + non-EP0 DMA prepare/release */
  os_typed_drain_ref    port_ref;        /* Lifecycle/waiter callers + ISR get_info() */
  os_typed_watcher_list watchers;
  os_typed_wait_queue   ep_stop_waiters;
  usb_dev_event_waiter *waiters_head;
  uintptr_t             upcall_tid;
  uint32_t              last_event_mask;
  uint16_t              upcall_depth;
  bool                  port_lock_ready;
  bool                  ep_teardown_active;
  uint8_t               max_endpoints_atomic;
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

static inline const usb_dev_sync_priv *usb_dev_priv_const(
  const os_usb_dev_port *port)
{
  return (const usb_dev_sync_priv *)(uintptr_t)port->sync_storage;
}

static inline os_usb_dev_port *usb_dev_port_from_priv(usb_dev_sync_priv *priv)
{
  return (os_usb_dev_port *)(uintptr_t)(
    (uintptr_t)priv - offsetof(struct os_usb_dev_port, sync_storage));
}

static inline os_usb_dev_port *usb_dev_port_from_sync(os_typed_dev_sync *sync)
{
  return usb_dev_port_from_priv(OS_CONTAINER_OF(sync, usb_dev_sync_priv, sync));
}

os_result usb_dev_dma_release(os_dma_mapping *map,
                              bool complete,
                              uint32_t valid_bytes);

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

static inline void usb_dev_begin_stopping_locked(os_usb_dev_port *port,
                                                 usb_dev_sync_priv *priv)
{
  priv->ep_teardown_active = true;
  usb_dev_phase_store_rel(port, OS_USB_DEV_PHASE_STOPPING);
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

bool usb_dev_bus_enter(os_usb_dev_port *port);
void usb_dev_bus_leave(os_usb_dev_port *port);

static inline os_usb_ep_slot *usb_dev_ep_slot_ptr(os_usb_dev_port *port,
                                                  bool is_in,
                                                  uint8_t ep_num)
{
  return is_in ? &port->ep_in[ep_num] : &port->ep_out[ep_num];
}

bool usb_dev_ep_ready_locked(const os_usb_dev_port *port,
                             bool is_in,
                             uint8_t ep_num);
void usb_dev_ep0_abort_locked(os_usb_dev_port *port,
                              bool abort_in,
                              bool abort_out);

static inline void usb_dev_sat_inc_ep_error_locked(os_usb_dev_port *port)
{
  if (port->ep_error_count < UINT32_MAX)
    {
      port->ep_error_count++;
    }
}

/* Internal helpers implemented in usb_dev.c */

os_result usb_dev_dma_sync(uintptr_t cpu_addr,
                           size_t len,
                           os_dma_sync_op op);
os_result usb_dev_ep0_invalidate_rx_chunk(const os_usb_dev_port *port,
                                          uint32_t off,
                                          uint32_t len);
void usb_dev_notify_events(os_usb_dev_port *port, uint32_t events);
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

/* Internal non-EP0 slot helpers implemented in usb_dev_ep.c */

void usb_dev_detach_slot_locked(os_usb_dev_port *port,
                                bool is_in,
                                uint8_t ep_num,
                                bool pin_bus_ref,
                                os_dma_mapping *out_map,
                                bool *out_has_bus_ref);
void usb_dev_close_all_non_ep0(os_usb_dev_port *port);
os_result usb_dev_ep_feature_halt_ep0(
  os_usb_dev_port *port,
  uint8_t ep_addr,
  bool set,
  os_usb_function **out_owner,
  void (**out_clear_cb)(os_usb_function *fn, uint8_t ep_addr));

/* EP0 state machine entrypoints implemented in usb_ep0.c */

void usb_ep0_reset_locked(os_usb_dev_port *port,
                          bool clear_setup_armed,
                          bool restore_pending_addr);
void usb_ep0_stall(os_usb_dev_port *port);
void usb_ep0_handle_setup(os_usb_dev_port *port, const uint8_t setup_8b[8]);
void usb_ep0_on_in_done(os_usb_dev_port *port, uint32_t xferred);
void usb_ep0_on_out_done(os_usb_dev_port *port, uint32_t xferred);

#endif /* __DRIVERS_TYPED_USB_USB_INTERNAL_H */
