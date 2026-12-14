#include <nuttx/config.h>

#include <drivers/typed/usb/usb_class_common.h>
#include <string.h>

typedef struct usb_class_probe_ctx
{
  os_typed_cb_ctx           base;
  uint8_t                  *port_base;
  size_t                    zero_bytes;
  os_usb_dev_port          *parent;
  os_usb_function          *fn;
  os_typed_listener_slot   *listener_slot;
  usb_class_init_port_fn    init_port;
  usb_class_cleanup_port_fn cleanup_port;
  os_typed_cb_ctx          *user_ctx;
  usb_class_extra_busy_fn   extra_busy_locked;
  usb_class_rereg_fn        on_rereg_locked;
} usb_class_probe_ctx;

static bool is_valid_fs_bulk_mps(uint16_t mps)
{
  return mps == 8u || mps == 16u || mps == 32u || mps == 64u;
}

uint32_t usb_class_align_up_u32(uint32_t value, uint32_t align)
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

bool usb_class_buf_valid(const uint8_t *buf,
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

void usb_class_close_ep_pair(os_usb_dev_port *parent,
                             uint8_t ep_in,
                             uint32_t ep_in_gen,
                             uint8_t ep_out,
                             uint32_t ep_out_gen,
                             bool abort_first)
{
  if (parent == NULL)
    {
      return;
    }

  if (abort_first)
    {
      os_usb_dev_ep_abort(parent, ep_in, ep_in_gen);
      os_usb_dev_ep_abort(parent, ep_out, ep_out_gen);
    }

  os_usb_dev_ep_close(parent, ep_in, ep_in_gen);
  os_usb_dev_ep_close(parent, ep_out, ep_out_gen);
}

bool usb_class_parent_hs_capable(const struct os_device_desc *parent_dev)
{
  const os_usb_dev_family_config_t *pcfg;

  if (parent_dev == NULL || parent_dev->family_config == NULL)
    {
      return false;
    }

  pcfg =
    (const os_usb_dev_family_config_t *)(uintptr_t)parent_dev->family_config;
  return pcfg->hs_capable;
}

bool usb_class_validate_bulk_mps(uint16_t fs_mps,
                                 uint16_t hs_mps,
                                 bool parent_hs,
                                 bool use_dma,
                                 uint32_t dma_align)
{
  if (!is_valid_fs_bulk_mps(fs_mps) || hs_mps < fs_mps)
    {
      return false;
    }

  if (parent_hs)
    {
      if (hs_mps != OS_USB_HS_BULK_MPS)
        {
          return false;
        }
    }
  else if (!is_valid_fs_bulk_mps(hs_mps) && hs_mps != OS_USB_HS_BULK_MPS)
    {
      return false;
    }

  if (use_dma &&
      (dma_align == 0u ||
       ((uint32_t)fs_mps % dma_align) != 0u ||
       ((uint32_t)hs_mps % dma_align) != 0u))
    {
      return false;
    }

  return true;
}

bool usb_class_check_no_buf_overlap(const usb_class_buf_span *spans,
                                    size_t count)
{
  size_t i;
  size_t j;

  for (i = 0u; i < count; i++)
    {
      for (j = i + 1u; j < count; j++)
        {
          if (os_typed_spans_overlap((uintptr_t)spans[i].ptr,
                                     (size_t)spans[i].bytes,
                                     (uintptr_t)spans[j].ptr,
                                     (size_t)spans[j].bytes))
            {
              return false;
            }
        }
    }

  return true;
}

static os_result usb_class_probe_init_inplace(os_typed_dev_sync *sync,
                                              os_typed_cb_ctx *cb_ctx)
{
  usb_class_probe_ctx *pctx = OS_CONTAINER_OF(cb_ctx, usb_class_probe_ctx,
                                              base);
  os_result res;

  /* Zero class port payload strictly before registering with parent UDC. */
  memset(pctx->port_base, 0, pctx->zero_bytes);

  res = os_typed_listener_slot_init(pctx->listener_slot);
  if (res.code != OS_OK)
    {
      return usb_class_norm_res(res);
    }

  res = pctx->init_port(sync, pctx->parent, pctx->user_ctx);
  if (res.code != OS_OK)
    {
      os_typed_listener_slot_destroy(pctx->listener_slot);
      memset(pctx->port_base, 0, pctx->zero_bytes);
      return usb_class_norm_res(res);
    }

  res = os_usb_dev_register_function(pctx->parent, pctx->fn);
  if (res.code != OS_OK)
    {
      if (pctx->cleanup_port != NULL)
        {
          pctx->cleanup_port(sync, pctx->user_ctx);
        }
      os_typed_listener_slot_destroy(pctx->listener_slot);
      memset(pctx->port_base, 0, pctx->zero_bytes);
      return usb_class_norm_res(res);
    }

  return OS_RESULT_OK;
}

static void usb_class_probe_destroy_inplace(os_typed_dev_sync *sync,
                                            os_typed_cb_ctx *cb_ctx)
{
  usb_class_probe_ctx *pctx = OS_CONTAINER_OF(cb_ctx, usb_class_probe_ctx,
                                              base);

  (void)os_usb_dev_unregister_function(pctx->parent, pctx->fn);
  if (pctx->cleanup_port != NULL)
    {
      pctx->cleanup_port(sync, pctx->user_ctx);
    }
  os_typed_listener_slot_destroy(pctx->listener_slot);
  memset(pctx->port_base, 0, pctx->zero_bytes);
}

static bool usb_class_probe_is_busy_locked(const os_typed_dev_sync *sync,
                                           const os_typed_cb_ctx *cb_ctx)
{
  const usb_class_probe_ctx *pctx =
    OS_CONTAINER_OF(cb_ctx, usb_class_probe_ctx, base);

  if (os_typed_listener_slot_is_busy_locked(pctx->listener_slot))
    {
      return true;
    }

  return pctx->extra_busy_locked != NULL &&
         pctx->extra_busy_locked(sync, pctx->user_ctx);
}

static os_result usb_class_probe_apply_locked(os_typed_dev_sync *sync,
                                              os_typed_cb_ctx *cb_ctx,
                                              bool is_rereg)
{
  usb_class_probe_ctx *pctx = OS_CONTAINER_OF(cb_ctx, usb_class_probe_ctx,
                                              base);

  if (!is_rereg)
    {
      return OS_RESULT_OK;
    }

  return pctx->on_rereg_locked != NULL
           ? pctx->on_rereg_locked(sync, pctx->user_ctx)
           : usb_class_res(OS_ALREADY_EXISTS);
}

static const os_typed_reg_ops g_usb_class_reg_ops =
{
  .init_inplace    = usb_class_probe_init_inplace,
  .destroy_inplace = usb_class_probe_destroy_inplace,
  .is_busy_locked  = usb_class_probe_is_busy_locked,
  .apply_locked    = usb_class_probe_apply_locked
};

os_result usb_class_probe_register(os_typed_registry *reg,
                                   uint8_t *port_base,
                                   size_t zero_bytes,
                                   size_t sync_offset,
                                   os_usb_dev_port *parent,
                                   os_usb_function *fn,
                                   os_typed_listener_slot *listener_slot,
                                   usb_class_init_port_fn init_port,
                                   usb_class_cleanup_port_fn cleanup_port,
                                   os_typed_cb_ctx *user_ctx,
                                   usb_class_extra_busy_fn extra_busy_locked,
                                   usb_class_rereg_fn on_rereg_locked)
{
  os_typed_dev_sync *sync =
    (os_typed_dev_sync *)(uintptr_t)(port_base + sync_offset);
  usb_class_probe_ctx pctx;

  pctx.base._tag = 0u;
  pctx.port_base = port_base;
  pctx.zero_bytes = zero_bytes;
  pctx.parent = parent;
  pctx.fn = fn;
  pctx.listener_slot = listener_slot;
  pctx.init_port = init_port;
  pctx.cleanup_port = cleanup_port;
  pctx.user_ctx = user_ctx;
  pctx.extra_busy_locked = extra_busy_locked;
  pctx.on_rereg_locked = on_rereg_locked;

  return os_typed_reg_register_or_update(reg, sync, OS_DOMAIN_USB,
                                         &g_usb_class_reg_ops, &pctx.base);
}

void usb_class_reset_pass1_drain(os_typed_dev_sync *sync,
                                 os_usb_dev_port *parent,
                                 os_usb_function *fn,
                                 os_typed_listener_slot *listener_slot)
{
  if (!os_typed_dev_is_inited_or_ready_acq(&sync->slot_state))
    {
      return;
    }

  if (parent != NULL)
    {
      (void)os_usb_dev_unregister_function(parent, fn);
    }

  os_typed_reg_reset_pass1_drain(sync, listener_slot);
}

os_result usb_class_gate_acquire(os_typed_fifo_gate *gate,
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

static bool usb_stream_tx_still_busy_locked(os_typed_wait_queue *q,
                                            uintptr_t arg)
{
  const usb_stream_tx_ctx *ctx = (const usb_stream_tx_ctx *)arg;
  (void)q;
  return !(*ctx->tx_completed) &&
         *ctx->configured &&
         !(*ctx->tx_disconnected) &&
         *ctx->conn_gen == ctx->start_conn_gen &&
         (ctx->extra_gen == NULL ||
          *ctx->extra_gen == ctx->start_extra_gen) &&
         !os_typed_session_is_aborted_locked(ctx->session, ctx->start_abort);
}

os_result usb_stream_tx_wait(const usb_stream_tx_ctx *ctx,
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
  if (ctx->extra_gen != NULL && *ctx->extra_gen != ctx->start_extra_gen)
    {
      spin_unlock_irqrestore(&ctx->session->lock, flags);
      return usb_class_res(ctx->extra_gen_err_code);
    }

  *ctx->tx_ep_busy = true;
  *ctx->tx_completed = false;
  *ctx->tx_disconnected = false;
  *ctx->tx_status = OS_RESULT_OK;
  spin_unlock_irqrestore(&ctx->session->lock, flags);

  res = os_usb_dev_ep_tx(ctx->parent, ctx->ep_in, ctx->start_ep_gen,
                         tx_ptr, tx_len);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&ctx->session->lock);
      if (*ctx->conn_gen == ctx->start_conn_gen)
        {
          *ctx->tx_ep_busy = false;
        }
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
  if (!(*ctx->configured) || *ctx->tx_disconnected ||
      *ctx->conn_gen != ctx->start_conn_gen)
    {
      if (*ctx->conn_gen == ctx->start_conn_gen)
        {
          *ctx->tx_ep_busy = false;
        }
      res = usb_class_res(OS_DISCONNECTED);
    }
  else if (*ctx->tx_completed)
    {
      res = usb_class_norm_res(*ctx->tx_status);
    }
  else if (ctx->extra_gen != NULL && *ctx->extra_gen != ctx->start_extra_gen)
    {
      need_abort = true;
      res = usb_class_res(ctx->extra_gen_err_code);
    }
  else if (os_typed_session_is_aborted_locked(ctx->session, ctx->start_abort))
    {
      need_abort = true;
      res = usb_class_res(OS_CANCELLED);
    }
  else
    {
      need_abort = true;
    }
  spin_unlock_irqrestore(&ctx->session->lock, flags);

  if (need_abort)
    {
      os_usb_dev_ep_abort(ctx->parent, ctx->ep_in, ctx->start_ep_gen);
      flags = spin_lock_irqsave(&ctx->session->lock);
      if (*ctx->conn_gen == ctx->start_conn_gen)
        {
          *ctx->tx_ep_busy = false;
        }
      spin_unlock_irqrestore(&ctx->session->lock, flags);
    }

  return res;
}

os_result usb_stream_send_buf(const usb_stream_tx_ctx *ctx,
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
  uint32_t chunk_max;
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

  chunk_max = (tx_buf_bytes / (uint32_t)active_mps) * (uint32_t)active_mps;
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

  *out_sent = total;
  return res;
}
