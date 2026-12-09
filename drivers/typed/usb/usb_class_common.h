#ifndef __DRIVERS_TYPED_USB_USB_CLASS_COMMON_H
#define __DRIVERS_TYPED_USB_USB_CLASS_COMMON_H

#include <drivers/typed/core/internal.h>
#include <nuttx/typed/backend/usb_dev.h>
#include <nuttx/typed/backend/usb_dev_storage.h>
#include <nuttx/typed/usb_spec.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

_Static_assert(sizeof(bool) == 1u,
               "bool must support 1-byte lock-free __atomic ops");

static inline os_result usb_class_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_USB, 0u, 0u);
}

static inline os_result usb_class_norm_res(os_result res)
{
  return os_typed_norm_res(res, OS_DOMAIN_USB);
}

static inline os_result usb_class_teardown_res_locked(
  const os_typed_session *s)
{
  return usb_class_res(os_typed_session_is_resetting_locked(s)
                         ? OS_UNAVAILABLE
                         : OS_CANCELLED);
}

static inline bool usb_class_init_load_acq(const bool *flag)
{
  return __atomic_load_n(flag, __ATOMIC_ACQUIRE);
}

static inline bool usb_class_init_load_rlx(const bool *flag)
{
  return __atomic_load_n(flag, __ATOMIC_RELAXED);
}

static inline void usb_class_init_store_rel(bool *flag, bool val)
{
  __atomic_store_n(flag, val, __ATOMIC_RELEASE);
}

/* Query whether a live parent USB device controller uses DMA mode without
 * leaking dev->parent->family_config into USB class drivers.
 */
static inline bool os_usb_dev_uses_dma(const os_usb_dev_port *port)
{
  return port != NULL &&
         __atomic_load_n(&port->phase, __ATOMIC_ACQUIRE) !=
           OS_USB_DEV_PHASE_UNINIT &&
         port->use_dma;
}

static inline bool usb_class_ep_num_valid(uint8_t ep_num)
{
  return ep_num > 0u && ep_num < OS_USB_DEV_MAX_ENDPOINTS;
}

static inline uint32_t usb_class_align_up_u32(uint32_t value, uint32_t align)
{
  uint32_t rem;

  if (align <= 1u)
    {
      return value;
    }

  rem = value % align;
  if (rem == 0u)
    {
      return value;
    }

  return (value > UINT32_MAX - (align - rem)) ? 0u : (value + (align - rem));
}

static inline bool usb_class_buf_valid(const uint8_t *buf,
                                       uint32_t bytes,
                                       uint32_t min_bytes,
                                       uint32_t ptr_align,
                                       uint32_t size_align)
{
  uintptr_t addr;

  if (buf == NULL || min_bytes == 0u || ptr_align == 0u || bytes < min_bytes)
    {
      return false;
    }

  addr = (uintptr_t)buf;
  if ((addr % (uintptr_t)ptr_align) != 0u ||
      addr > UINTPTR_MAX - (uintptr_t)(bytes - 1u))
    {
      return false;
    }

  return size_align == 0u || (bytes % size_align) == 0u;
}

static inline uint16_t usb_class_active_mps(os_usb_speed speed,
                                            uint16_t fs_mps,
                                            uint16_t hs_mps)
{
  return (speed == OS_USB_SPEED_HIGH) ? hs_mps : fs_mps;
}

static inline uint16_t usb_class_max_mps(uint16_t fs_mps, uint16_t hs_mps)
{
  return hs_mps > fs_mps ? hs_mps : fs_mps;
}

static inline void usb_class_close_ep_pair(os_usb_dev_port *parent,
                                           uint8_t ep_in,
                                           uint8_t ep_out,
                                           bool abort_first)
{
  if (parent == NULL)
    {
      return;
    }

  if (abort_first)
    {
      os_usb_dev_ep_abort(parent, ep_in);
      os_usb_dev_ep_abort(parent, ep_out);
    }

  os_usb_dev_ep_close(parent, ep_in);
  os_usb_dev_ep_close(parent, ep_out);
}

/* =========================================================================
 * Registry Probe / Publish / Single-Lock Open Helpers
 * =========================================================================
 */

static inline os_result usb_class_check_probe_locked(
  const os_typed_registry *reg,
  os_typed_dev_sync *sync,
  const os_typed_listener_slot *listener_slot,
  bool lock_ready,
  const bool *initialized_flag)
{
  if (reg->resetting)
    {
      return usb_class_res(OS_BUSY);
    }

  if (usb_class_init_load_acq(initialized_flag))
    {
      bool in_reg = sync->reg_node.slot != 0u &&
                    os_typed_reg_find_locked(reg, sync->reg_node.slot) ==
                      &sync->reg_node;
      if (!in_reg)
        {
          return usb_class_res(OS_BUSY);
        }

      {
        irqstate_t sflags = spin_lock_irqsave(&sync->session.lock);
        bool busy = (sync->session.slot == 0u) ||
                    os_typed_session_is_busy_for_reregister_locked(
                      &sync->session) ||
                    os_typed_listener_slot_is_busy_locked(listener_slot);
        spin_unlock_irqrestore(&sync->session.lock, sflags);
        return usb_class_res(busy ? OS_BUSY : OS_ALREADY_EXISTS);
      }
    }

  if (lock_ready)
    {
      irqstate_t sflags = spin_lock_irqsave(&sync->session.lock);
      bool busy = os_typed_session_is_busy_for_reregister_locked(
                    &sync->session) ||
                  os_typed_listener_slot_is_busy_locked(listener_slot);
      spin_unlock_irqrestore(&sync->session.lock, sflags);
      if (busy)
        {
          return usb_class_res(OS_BUSY);
        }
    }

  return OS_RESULT_OK;
}

static inline void usb_class_claim_session_locked(
  os_typed_dev_sync *sync,
  bool *lock_ready,
  bool *initialized_flag)
{
  irqstate_t sflags;

  sync->reg_node.next = NULL;
  sync->reg_node.slot = 0u;
  if (!(*lock_ready))
    {
      (void)os_typed_session_init(&sync->session, 0u);
      sflags = spin_lock_irqsave(&sync->session.lock);
      os_typed_session_mark_force_reset_locked(&sync->session);
      spin_unlock_irqrestore(&sync->session.lock, sflags);
      *lock_ready = true;
    }
  else
    {
      sflags = spin_lock_irqsave(&sync->session.lock);
      os_typed_session_reinit_locked(&sync->session, 0u);
      os_typed_session_mark_force_reset_locked(&sync->session);
      spin_unlock_irqrestore(&sync->session.lock, sflags);
    }

  usb_class_init_store_rel(initialized_flag, true);
}

static inline void usb_class_unclaim_probe_slot(
  os_typed_registry *reg,
  os_typed_dev_sync *sync,
  bool *initialized_flag)
{
  irqstate_t rflags;
  irqstate_t sflags;

  os_typed_session_destroy(&sync->session);
  rflags = spin_lock_irqsave(&reg->lock);
  sflags = spin_lock_irqsave(&sync->session.lock);
  usb_class_init_store_rel(initialized_flag, false);
  spin_unlock_irqrestore(&sync->session.lock, sflags);
  spin_unlock_irqrestore(&reg->lock, rflags);
}

static inline os_result usb_class_open_device_immediate(
  os_typed_registry *reg,
  const struct os_device_desc *dev,
  os_family_kind expected_family,
  size_t sync_offset,
  uint32_t *out_handle_u32)
{
  os_typed_dev_sync *sync;
  os_result res;

  if (out_handle_u32 != NULL)
    {
      *out_handle_u32 = 0u;
    }

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || out_handle_u32 == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  if (dev->family != expected_family)
    {
      return usb_class_res(OS_TYPE_MISMATCH);
    }

  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return usb_class_res(OS_UNAVAILABLE);
    }

  sync = (os_typed_dev_sync *)(uintptr_t)((uintptr_t)dev->runtime +
                                          sync_offset);
  res = os_typed_reg_open_immediate(reg, sync, OS_DOMAIN_USB, out_handle_u32);
  return res.code == OS_NOT_FOUND ? usb_class_res(OS_UNAVAILABLE) : res;
}

/* =========================================================================
 * Unified Teardown-Safe Listener Update (Consistent Close vs Reset Codes)
 * =========================================================================
 */

typedef os_typed_listener_slot *(*usb_class_slot_fn)(os_typed_dev_sync *sync);
typedef void (*usb_class_listener_apply_fn)(os_typed_dev_sync *sync,
                                            uintptr_t ctx);

static inline os_result usb_class_classify_teardown(os_typed_registry *reg,
                                                    uint32_t handle_u32,
                                                    os_result fallback)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_typed_reg_node *node;
  irqstate_t rflags;

  if (!os_handle_unpack(handle_u32, &slot, &gen))
    {
      return usb_class_res(OS_NOT_FOUND);
    }

  rflags = spin_lock_irqsave(&reg->lock);
  node = os_typed_reg_find_locked(reg, slot);
  if (node == NULL)
    {
      spin_unlock_irqrestore(&reg->lock, rflags);
      return usb_class_res(OS_NOT_FOUND);
    }

  {
    os_typed_dev_sync *sync = OS_CONTAINER_OF(node, os_typed_dev_sync,
                                              reg_node);
    irqstate_t sflags = spin_lock_irqsave(&sync->session.lock);
    os_result res = fallback;

    if (sync->session.slot != slot || sync->session.generation != gen ||
        !os_typed_session_has_handle_locked(&sync->session))
      {
        res = usb_class_res(OS_NOT_FOUND);
      }
    else if (os_typed_session_is_resetting_locked(&sync->session))
      {
        res = usb_class_res(OS_UNAVAILABLE);
      }
    spin_unlock_irqrestore(&sync->session.lock, sflags);
    spin_unlock_irqrestore(&reg->lock, rflags);
    return res;
  }
}

static inline os_result usb_class_update_listener(
  os_typed_registry *reg,
  uint32_t handle_u32,
  bool is_detach,
  usb_class_slot_fn slot_fn,
  os_typed_listener_detach_fn detach_locked_fn,
  usb_class_listener_apply_fn install_locked_fn,
  uintptr_t install_ctx)
{
  os_typed_dev_sync *sync = NULL;
  os_typed_listener_slot *slot;
  irqstate_t flags = 0u;
  os_result res;

  res = os_typed_reg_acquire_op(reg, handle_u32, OS_DOMAIN_USB,
                                false, true, NULL, &sync);
  if (res.code != OS_OK)
    {
      if (is_detach)
        {
          return os_typed_reg_drain_listener_on_teardown(
            reg, handle_u32, OS_DOMAIN_USB, detach_locked_fn);
        }

      return res.code == OS_CANCELLED
               ? usb_class_classify_teardown(reg, handle_u32, res)
               : res;
    }

  slot = slot_fn(sync);
  res = os_typed_listener_slot_begin_update(slot, &sync->session,
                                            OS_DOMAIN_USB, &flags);
  if (res.code != OS_OK)
    {
      if (is_detach &&
          (res.code == OS_CANCELLED || res.code == OS_UNAVAILABLE))
        {
          flags = spin_lock_irqsave(&sync->session.lock);
          (void)detach_locked_fn(sync);
          os_typed_listener_slot_drain_locked(slot, &sync->session.lock,
                                              &flags);
          res = usb_class_teardown_res_locked(&sync->session);
          spin_unlock_irqrestore(&sync->session.lock, flags);
        }

      os_typed_session_release_op(&sync->session);
      return res;
    }

  (void)detach_locked_fn(sync);
  os_typed_listener_slot_drain_locked(slot, &sync->session.lock, &flags);

  if (os_typed_session_is_active_locked(&sync->session))
    {
      if (install_locked_fn != NULL)
        {
          install_locked_fn(sync, install_ctx);
        }
      res = OS_RESULT_OK;
    }
  else
    {
      res = usb_class_teardown_res_locked(&sync->session);
    }

  os_typed_listener_slot_end_update(slot, &sync->session.lock, flags);
  os_typed_session_release_op(&sync->session);
  return res;
}

/* =========================================================================
 * Shared Fair FIFO Gate & Stream EP IN TX Waiter (usb_serial / usb_bulk)
 * =========================================================================
 */

typedef struct usb_stream_tx_ctx
{
  os_typed_session    *session;
  os_typed_wait_queue *tx_ep_wq;
  os_usb_dev_port     *parent;
  const bool          *configured;
  const uint32_t      *conn_gen;
  bool                *tx_ep_busy;
  bool                *tx_completed;
  bool                *tx_disconnected;
  uint32_t             start_abort;
  uint32_t             start_conn_gen;
  uint8_t              ep_in;
} usb_stream_tx_ctx;

static inline os_result usb_class_gate_acquire(
  os_typed_fifo_gate *gate,
  os_typed_session *session,
  const bool *configured,
  uint32_t start_abort,
  os_deadline deadline,
  os_typed_fifo_gate_check_fn check_fn,
  uintptr_t tag)
{
  os_result res;
  irqstate_t flags;

  res = os_typed_fifo_gate_acquire(gate, &session->lock, tag, start_abort,
                                   deadline, OS_DOMAIN_USB, check_fn);
  if (res.code == OS_OK)
    {
      return OS_RESULT_OK;
    }

  flags = spin_lock_irqsave(&session->lock);
  if (os_typed_session_is_aborted_locked(session, start_abort))
    {
      res = usb_class_res(OS_CANCELLED);
    }
  else if (res.code == OS_BUSY || !(*configured))
    {
      res = usb_class_res(OS_DISCONNECTED);
    }
  spin_unlock_irqrestore(&session->lock, flags);
  return res;
}

static inline bool usb_stream_tx_still_busy_locked(os_typed_wait_queue *q,
                                                   uintptr_t arg)
{
  const usb_stream_tx_ctx *ctx = (const usb_stream_tx_ctx *)arg;
  (void)q;
  return !(*ctx->tx_completed) &&
         *ctx->configured &&
         !(*ctx->tx_disconnected) &&
         *ctx->conn_gen == ctx->start_conn_gen &&
         !os_typed_session_is_aborted_locked(ctx->session, ctx->start_abort);
}

static inline os_result usb_stream_tx_wait(const usb_stream_tx_ctx *ctx,
                                           const uint8_t *tx_ptr,
                                           uint32_t tx_len,
                                           os_deadline deadline)
{
  os_result res;
  irqstate_t flags;
  bool need_abort = false;

  flags = spin_lock_irqsave(&ctx->session->lock);
  if (os_typed_session_is_aborted_locked(ctx->session, ctx->start_abort))
    {
      spin_unlock_irqrestore(&ctx->session->lock, flags);
      return usb_class_res(OS_CANCELLED);
    }
  if (!(*ctx->configured) || *ctx->conn_gen != ctx->start_conn_gen)
    {
      spin_unlock_irqrestore(&ctx->session->lock, flags);
      return usb_class_res(OS_DISCONNECTED);
    }

  *ctx->tx_ep_busy = true;
  *ctx->tx_completed = false;
  *ctx->tx_disconnected = false;
  spin_unlock_irqrestore(&ctx->session->lock, flags);

  res = os_usb_dev_ep_tx(ctx->parent, ctx->ep_in, tx_ptr, tx_len);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&ctx->session->lock);
      *ctx->tx_ep_busy = false;
      spin_unlock_irqrestore(&ctx->session->lock, flags);
      return usb_class_norm_res(res);
    }

  flags = spin_lock_irqsave(&ctx->session->lock);
  res = os_typed_wq_wait_deadline_locked(ctx->tx_ep_wq,
                                         &ctx->session->lock,
                                         &flags,
                                         0u,
                                         &usb_stream_tx_still_busy_locked,
                                         (uintptr_t)ctx,
                                         deadline,
                                         OS_DOMAIN_USB);
  if (*ctx->tx_completed)
    {
      res = OS_RESULT_OK;
    }
  else if (!(*ctx->configured) || *ctx->tx_disconnected ||
           *ctx->conn_gen != ctx->start_conn_gen)
    {
      *ctx->tx_ep_busy = false;
      res = usb_class_res(OS_DISCONNECTED);
    }
  else if (os_typed_session_is_aborted_locked(ctx->session, ctx->start_abort))
    {
      *ctx->tx_ep_busy = false;
      need_abort = true;
      res = usb_class_res(OS_CANCELLED);
    }
  else
    {
      *ctx->tx_ep_busy = false;
      need_abort = true;
    }
  spin_unlock_irqrestore(&ctx->session->lock, flags);

  if (need_abort)
    {
      os_usb_dev_ep_abort(ctx->parent, ctx->ep_in);
    }

  return res;
}

static inline os_result usb_stream_send_buf(const usb_stream_tx_ctx *ctx,
                                            uint8_t *tx_buf,
                                            uint32_t tx_buf_bytes,
                                            uint16_t active_mps,
                                            const uint8_t *src,
                                            uint32_t len,
                                            bool auto_zlp,
                                            bool send_empty_zlp,
                                            os_deadline deadline,
                                            uint32_t *out_sent)
{
  uint32_t total = 0u;
  os_result res = OS_RESULT_OK;

  if (len == 0u)
    {
      if (send_empty_zlp)
        {
          res = usb_stream_tx_wait(ctx, NULL, 0u, deadline);
        }
      *out_sent = 0u;
      return res;
    }

  if (active_mps == 0u)
    {
      *out_sent = 0u;
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  {
    uint32_t chunk_max = (tx_buf_bytes / (uint32_t)active_mps) *
                         (uint32_t)active_mps;
    if (chunk_max == 0u)
      {
        *out_sent = 0u;
        return usb_class_res(OS_INVALID_ARGUMENT);
      }

    while (total < len)
      {
        uint32_t rem = len - total;
        uint32_t chunk = rem > chunk_max ? chunk_max : rem;

        memcpy(tx_buf, src + total, chunk);
        res = usb_stream_tx_wait(ctx, tx_buf, chunk, deadline);
        if (res.code != OS_OK)
          {
            break;
          }
        total += chunk;
      }

    if (res.code == OS_OK && auto_zlp &&
        (len % (uint32_t)active_mps) == 0u)
      {
        res = usb_stream_tx_wait(ctx, NULL, 0u, deadline);
      }
  }

  *out_sent = total;
  return res;
}

#endif /* __DRIVERS_TYPED_USB_USB_CLASS_COMMON_H */
