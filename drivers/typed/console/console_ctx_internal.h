#ifndef __DRIVERS_TYPED_CONSOLE_CTX_INTERNAL_H
#define __DRIVERS_TYPED_CONSOLE_CTX_INTERNAL_H

/* Strictly header-only base helpers shared by console transport adapters
 * (uart_console.c, usb_serial.c). Zero link-time edge to console.c.
 */

#include <drivers/typed/core/internal.h>
#include <nuttx/typed/backend/console_transport.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum os_console_bind_state
{
  OS_CONSOLE_BIND_UNBOUND = 0u,
  OS_CONSOLE_BIND_OPENING = 1u,
  OS_CONSOLE_BIND_BOUND   = 2u,
  OS_CONSOLE_BIND_CLOSING = 3u
};

typedef struct os_console_transport_base
{
  spinlock_t              lock;
  os_typed_drain_ref      ops_ref;
  os_console_rx_listener *console_rx;
  uint32_t                handle;
  uint8_t                 bind_state;
  uint8_t                 lock_state;
  uint8_t                 domain;
} os_console_transport_base;

static inline void os_console_ctx_ensure_lock(os_console_transport_base *base)
{
  for (; ; )
    {
      uint8_t st = __atomic_load_n(&base->lock_state, __ATOMIC_ACQUIRE);
      if (st == 2u)
        {
          return;
        }
      if (st == 0u &&
          __atomic_compare_exchange_n(&base->lock_state, &st, 1u, false,
                                      __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
        {
          spin_lock_init(&base->lock);
          os_typed_drain_init(&base->ops_ref);
          __atomic_store_n(&base->lock_state, 2u, __ATOMIC_RELEASE);
          return;
        }
      os_typed_force_wait_backoff();
    }
}

static inline os_result os_console_ctx_begin_open(
  os_console_transport_base *base, uint8_t domain)
{
  irqstate_t flags;

  os_console_ctx_ensure_lock(base);
  flags = spin_lock_irqsave(&base->lock);
  if (base->bind_state != (uint8_t)OS_CONSOLE_BIND_UNBOUND ||
      !os_typed_drain_is_idle_locked(&base->ops_ref))
    {
      spin_unlock_irqrestore(&base->lock, flags);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }
  base->bind_state = (uint8_t)OS_CONSOLE_BIND_OPENING;
  spin_unlock_irqrestore(&base->lock, flags);
  return OS_RESULT_OK;
}

static inline void os_console_ctx_abort_open(os_console_transport_base *base)
{
  irqstate_t flags = spin_lock_irqsave(&base->lock);
  base->bind_state = (uint8_t)OS_CONSOLE_BIND_UNBOUND;
  spin_unlock_irqrestore(&base->lock, flags);
}

static inline void os_console_ctx_commit_open_locked(
  os_console_transport_base *base, uint8_t domain, uint32_t handle)
{
  os_typed_drain_init(&base->ops_ref);
  base->console_rx = NULL;
  base->domain = domain;
  base->handle = handle;
  base->bind_state = (uint8_t)OS_CONSOLE_BIND_BOUND;
}

static inline os_result os_console_ctx_enter_op_ex_locked(
  os_console_transport_base *base, uint8_t domain, uint32_t handle,
  bool allow_closing, irqstate_t *out_flags)
{
  irqstate_t flags;
  bool state_ok;

  if (__atomic_load_n(&base->lock_state, __ATOMIC_ACQUIRE) != 2u)
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }
  flags = spin_lock_irqsave(&base->lock);
  state_ok = (base->bind_state == (uint8_t)OS_CONSOLE_BIND_BOUND) ||
             (allow_closing &&
              base->bind_state == (uint8_t)OS_CONSOLE_BIND_CLOSING);
  if (!state_ok || domain == 0u || base->domain != domain ||
      handle == 0u || handle != base->handle ||
      !os_typed_drain_try_enter_locked(&base->ops_ref))
    {
      spin_unlock_irqrestore(&base->lock, flags);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }
  *out_flags = flags;
  return OS_RESULT_OK;
}

static inline os_result os_console_ctx_enter_op_locked(
  os_console_transport_base *base, uint8_t domain, uint32_t handle,
  irqstate_t *out_flags)
{
  return os_console_ctx_enter_op_ex_locked(base, domain, handle, false,
                                           out_flags);
}

static inline os_result os_console_ctx_enter_op(
  os_console_transport_base *base, uint8_t domain, uint32_t handle)
{
  irqstate_t flags = 0u;
  os_result res = os_console_ctx_enter_op_locked(base, domain, handle, &flags);
  if (res.code == OS_OK)
    {
      spin_unlock_irqrestore(&base->lock, flags);
    }
  return res;
}

static inline void os_console_ctx_leave_op(os_console_transport_base *base)
{
  os_typed_drain_leave(&base->ops_ref, &base->lock);
}

static inline os_result os_console_ctx_begin_close(
  os_console_transport_base *base, uint8_t domain, uint32_t handle,
  os_typed_wait_queue *poll_waitq)
{
  os_typed_waiter *ready = NULL;
  irqstate_t flags;

  if (__atomic_load_n(&base->lock_state, __ATOMIC_ACQUIRE) != 2u)
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }
  flags = spin_lock_irqsave(&base->lock);
  if (domain != 0u && base->domain == domain &&
      handle != 0u && handle == base->handle &&
      base->bind_state == (uint8_t)OS_CONSOLE_BIND_CLOSING)
    {
      spin_unlock_irqrestore(&base->lock, flags);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }
  if (domain == 0u || base->domain != domain ||
      handle == 0u || handle != base->handle ||
      base->bind_state != (uint8_t)OS_CONSOLE_BIND_BOUND)
    {
      spin_unlock_irqrestore(&base->lock, flags);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }
  base->bind_state = (uint8_t)OS_CONSOLE_BIND_CLOSING;
  if (poll_waitq != NULL)
    {
      ready = os_typed_wq_harvest_all_locked(poll_waitq,
                                             OS_TYPED_WAIT_CANCELLED);
    }
  spin_unlock_irqrestore(&base->lock, flags);
  os_typed_wq_post(ready);
  return OS_RESULT_OK;
}

static inline void os_console_ctx_cancel_close(os_console_transport_base *base)
{
  irqstate_t flags = spin_lock_irqsave(&base->lock);
  base->bind_state = (uint8_t)OS_CONSOLE_BIND_BOUND;
  spin_unlock_irqrestore(&base->lock, flags);
}

static inline void os_console_ctx_drain_and_finish_close(
  os_console_transport_base *base)
{
  irqstate_t flags = spin_lock_irqsave(&base->lock);
  os_typed_drain_wait_locked(&base->ops_ref, &base->lock, &flags);
  base->handle = 0u;
  base->domain = 0u;
  base->console_rx = NULL;
  base->bind_state = (uint8_t)OS_CONSOLE_BIND_UNBOUND;
  spin_unlock_irqrestore(&base->lock, flags);
}

static inline void os_console_ctx_dispatch_rx(os_console_transport_base *base,
                                              uint8_t domain)
{
  os_console_rx_listener *cb = NULL;
  void (*fn)(os_console_rx_listener *listener) = NULL;
  irqstate_t flags;

  flags = spin_lock_irqsave(&base->lock);
  if (base->bind_state == (uint8_t)OS_CONSOLE_BIND_BOUND &&
      base->domain == domain &&
      base->console_rx != NULL &&
      base->console_rx->on_rx_ready != NULL)
    {
      cb = base->console_rx;
      fn = cb->on_rx_ready;
    }
  spin_unlock_irqrestore(&base->lock, flags);

  if (cb != NULL)
    {
      fn(cb);
    }
}

#endif /* __DRIVERS_TYPED_CONSOLE_CTX_INTERNAL_H */
