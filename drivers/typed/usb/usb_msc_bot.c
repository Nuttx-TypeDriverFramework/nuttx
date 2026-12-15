#include <nuttx/config.h>

#include <drivers/typed/usb/usb_ep_halt_internal.h>
#include <drivers/typed/usb/usb_msc_internal.h>

#include <string.h>

static inline uint32_t msc_ep_gen_locked(const struct os_usb_msc_port *port,
                                         uint8_t ep_addr)
{
  return ep_addr == os_usb_ep_addr_in(port->config.ep_bulk_in)
           ? port->ep_in_gen
           : port->ep_out_gen;
}

static inline bool msc_stall_err_is_fatal(uint16_t code)
{
  return code != OS_OK && code != OS_CANCELLED &&
         code != OS_DISCONNECTED && code != OS_UNAVAILABLE;
}

static void msc_stage_stall_csw_locked(struct os_usb_msc_port *port,
                                       const uint8_t csw[OS_USB_MSC_CSW_LEN],
                                       uint8_t stall_ep_addr,
                                       os_usb_dev_port **out_parent,
                                       uint32_t *out_ep_gen,
                                       uint32_t *out_halt_seq)
{
  *out_parent = port->parent;
  *out_ep_gen = msc_ep_gen_locked(port, stall_ep_addr);
  *out_halt_seq = port->parent != NULL
                    ? usb_dev_ep_halt_seq_acq(port->parent, stall_ep_addr)
                    : 0u;
  memcpy(port->csw_pending_buf, csw, OS_USB_MSC_CSW_LEN);
  port->csw_pending = true;
  port->stalled_ep_addr = stall_ep_addr;
  port->bot_stage = (uint8_t)MSC_BOT_STALL_WAIT_CLEAR;
}

static void msc_stall_ep_external(struct os_usb_msc_port *port,
                                  os_usb_dev_port *parent,
                                  uint8_t stall_ep_addr,
                                  uint32_t ep_gen,
                                  uint32_t halt_seq,
                                  uint32_t conn_gen)
{
  os_result sres;

  if (parent == NULL || stall_ep_addr == 0u)
    {
      return;
    }

  sres = usb_dev_ep_set_stall_if_seq(parent, stall_ep_addr, ep_gen, halt_seq);
  if (msc_stall_err_is_fatal(sres.code))
    {
      msc_enter_need_reset(port, true, conn_gen, true);
    }
}

typedef struct msc_await_pred_arg
{
  const msc_xfer_ctx *ctx;
  bool                is_in;
} msc_await_pred_arg;

typedef struct msc_small_in_plan
{
  uint32_t residue;
  uint8_t  status;
  uint8_t  stall_ep;
  bool     send_data;
} msc_small_in_plan;

static void msc_reset_bot_fields_locked(struct os_usb_msc_port *port,
                                        msc_bot_stage next_stage)
{
  port->bot_stage = (uint8_t)next_stage;
  port->bot_reset_received = false;
  port->need_reset_in_halted = false;
  port->need_reset_out_halted = false;
  port->stalled_ep_addr = 0u;
  port->csw_pending = false;
  port->cbw_ready = false;
  port->cbw_rx_len = 0u;
  port->data_in_done = false;
  port->data_out_done = false;
  port->csw_in_flight = false;
  msc_priv(port)->ep_out_armed = false;
}

static bool msc_eval_small_in_plan(const struct os_usb_msc_port *port,
                                   const msc_cbw_info *info,
                                   uint32_t d_len,
                                   uint16_t active_mps,
                                   msc_small_in_plan *plan)
{
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  uint8_t ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);

  plan->send_data = false;

  /* Case 1 (Hn == Dn) or Case 2 (Hn < Di) */
  if (info->h_len == 0u)
    {
      plan->residue = 0u;
      plan->status = d_len == 0u ? OS_USB_MSC_CSW_STATUS_PASSED
                                 : OS_USB_MSC_CSW_STATUS_PHASE_ERROR;
      plan->stall_ep = 0u;
      return false;
    }

  /* Case 10 (Ho != Di) */
  if (!info->h_is_in)
    {
      plan->residue = info->h_len;
      plan->status = OS_USB_MSC_CSW_STATUS_PHASE_ERROR;
      plan->stall_ep = ep_out;
      return false;
    }

  /* Case 4 (Hi > Dn) */
  if (d_len == 0u)
    {
      plan->residue = info->h_len;
      plan->status = OS_USB_MSC_CSW_STATUS_PASSED;
      plan->stall_ep = ep_in;
      return false;
    }

  /* Case 7 (Hi < Di): stall Bulk IN + PHASE_ERROR */
  if (info->h_len < d_len)
    {
      plan->residue = info->h_len;
      plan->status = OS_USB_MSC_CSW_STATUS_PHASE_ERROR;
      plan->stall_ep = ep_in;
      return false;
    }

  /* Case 6 (Hi == Di) or Case 5 (Hi > Di; stall if ended on exact MPS) */
  plan->residue = info->h_len - d_len;
  plan->status = OS_USB_MSC_CSW_STATUS_PASSED;
  plan->stall_ep = (plan->residue > 0u && active_mps > 0u &&
                    (d_len % (uint32_t)active_mps) == 0u)
                     ? ep_in
                     : 0u;
  plan->send_data = true;
  return true;
}

static uint8_t msc_nodata_stall_ep(const struct os_usb_msc_port *port,
                                   const msc_cbw_info *info)
{
  if (info->h_len == 0u)
    {
      return 0u;
    }

  return info->h_is_in ? os_usb_ep_addr_in(port->config.ep_bulk_in)
                       : os_usb_ep_addr_out(port->config.ep_bulk_out);
}

static void msc_arm_cbw(struct os_usb_msc_port *port)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);
  uint32_t start_conn_gen = 0u;
  uint8_t attempt;
  irqstate_t flags;

  for (attempt = 0u; attempt < 4u; attempt++)
    {
      os_usb_dev_port *parent = NULL;
      uint32_t ep_out_gen = 0u;
      uint32_t halt_seq = 0u;
      uint32_t conn_gen = 0u;
      uint16_t mps = 0u;
      os_result rres;

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (port->configured &&
          port->bot_stage == (uint8_t)MSC_BOT_WAIT_CBW &&
          !priv->ep_out_armed &&
          !port->cbw_ready &&
          port->active_mps > 0u &&
          port->parent != NULL &&
          (attempt == 0u || port->conn_gen == start_conn_gen))
        {
          parent = port->parent;
          ep_out_gen = port->ep_out_gen;
          halt_seq = usb_dev_ep_halt_seq_acq(parent, ep_out);
          conn_gen = port->conn_gen;
          if (attempt == 0u)
            {
              start_conn_gen = conn_gen;
            }
          mps = port->active_mps;
          priv->ep_out_armed = true;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      if (parent == NULL)
        {
          return;
        }

      /* Arm exact active_mps (FS=64B, HS=512B) into DMA-aligned cbw_csw_buf so
       * full-packet OUT DMA never overruns the 31B CBW payload boundary.
       */
      rres = usb_dev_ep_rx_if_seq(parent,
                                  ep_out,
                                  ep_out_gen,
                                  port->config.cbw_csw_buf,
                                  (uint32_t)mps,
                                  halt_seq);
      if (rres.code == OS_OK)
        {
          return;
        }

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (port->conn_gen == conn_gen &&
          port->bot_stage == (uint8_t)MSC_BOT_WAIT_CBW)
        {
          priv->ep_out_armed = false;
        }
      if (rres.code == OS_UNAVAILABLE &&
          port->configured &&
          port->conn_gen == start_conn_gen &&
          port->bot_stage == (uint8_t)MSC_BOT_WAIT_CBW &&
          !priv->ep_out_armed &&
          !port->cbw_ready &&
          usb_dev_ep_halt_seq_acq(parent, ep_out) != halt_seq)
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          continue;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      if (rres.code != OS_DISCONNECTED && rres.code != OS_UNAVAILABLE)
        {
          msc_enter_need_reset(port, true, conn_gen, true);
        }
      return;
    }
}

static void msc_handle_in_tx_submit_fail(struct os_usb_msc_port *port,
                                         uint32_t conn_gen,
                                         msc_bot_stage expected_stage,
                                         os_result tx_res)
{
  if (tx_res.code != OS_DISCONNECTED)
    {
      msc_enter_need_reset(port, true, conn_gen, true);
      return;
    }

  {
    usb_msc_sync_priv *priv = msc_priv(port);
    os_typed_waiter *wake = NULL;
    irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);

    if (msc_is_conn_live_locked(port, conn_gen) &&
        port->bot_stage == (uint8_t)expected_stage)
      {
        port->csw_in_flight = false;
        port->csw_pending = false;
        port->stalled_ep_addr = 0u;
        wake = msc_wake_bot_locked(priv, OS_TYPED_WAIT_WOKEN);
      }
    spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    os_typed_wq_post(wake);
  }
}

static os_result msc_submit_csw_tx(struct os_usb_msc_port *port,
                                   const uint8_t csw[OS_USB_MSC_CSW_LEN],
                                   uint32_t conn_gen,
                                   bool count_error)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  os_usb_dev_port *parent;
  uint32_t ep_in_gen;
  uint32_t halt_seq;
  os_result tx_res;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (count_error)
    {
      port->error_count++;
    }
  if (!msc_is_conn_live_locked(port, conn_gen) ||
      os_typed_session_is_resetting_locked(&priv->sync.session) ||
      port->parent == NULL)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return usb_class_res(OS_DISCONNECTED);
    }

  parent = port->parent;
  ep_in_gen = port->ep_in_gen;
  halt_seq = usb_dev_ep_halt_seq_acq(parent, ep_in);
  port->csw_pending = false;
  port->stalled_ep_addr = 0u;
  port->bot_stage = (uint8_t)MSC_BOT_SEND_CSW;
  port->csw_in_flight = true;
  memcpy(port->config.cbw_csw_buf, csw, OS_USB_MSC_CSW_LEN);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  tx_res = usb_dev_ep_tx_if_seq(parent, ep_in, ep_in_gen,
                                port->config.cbw_csw_buf,
                                OS_USB_MSC_CSW_LEN,
                                halt_seq);
  if (tx_res.code != OS_OK)
    {
      msc_handle_in_tx_submit_fail(port, conn_gen, MSC_BOT_SEND_CSW, tx_res);
      return usb_class_norm_res(tx_res);
    }

  return OS_RESULT_OK;
}

bool msc_parse_cbw(uint32_t rx_len,
                   const uint8_t cbw[OS_USB_MSC_CBW_LEN],
                   msc_cbw_info *out)
{
  uint32_t sig;
  uint8_t cbw_flags;
  uint8_t lun;
  uint8_t cb_len;

  if (rx_len != OS_USB_MSC_CBW_LEN || cbw == NULL || out == NULL)
    {
      return false;
    }

  sig = os_usb_get_le32(&cbw[0]);
  cbw_flags = cbw[12];
  lun = cbw[13];
  cb_len = cbw[14];

  if (sig != OS_USB_MSC_CBW_SIG || lun != 0u ||
      cb_len == 0u || cb_len > 16u ||
      (cbw_flags & 0x7Fu) != 0u)
    {
      return false;
    }

  out->tag = os_usb_get_le32(&cbw[4]);
  out->h_len = os_usb_get_le32(&cbw[8]);
  out->h_is_in = (cbw_flags & OS_USB_MSC_CBW_FLAG_DATA_IN) != 0u;
  out->cdb = &cbw[15];
  out->cb_len = cb_len;
  out->opcode = cbw[15];
  return true;
}

void msc_enter_need_reset(struct os_usb_msc_port *port,
                          bool check_gen,
                          uint32_t conn_gen,
                          bool abort_eps)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  uint8_t ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);
  os_usb_dev_port *parent = NULL;
  uint32_t ep_in_gen = 0u;
  uint32_t ep_out_gen = 0u;
  uint32_t in_seq = 0u;
  uint32_t out_seq = 0u;
  os_typed_waiter *wake = NULL;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (port->configured &&
      (!check_gen || port->conn_gen == conn_gen))
    {
      port->error_count = os_typed_sat_add_u32(port->error_count, 1u);
      msc_reset_bot_fields_locked(port, MSC_BOT_NEED_RESET);
      port->need_reset_in_halted = true;
      port->need_reset_out_halted = true;
      port->conn_gen++;
      wake = msc_wake_bot_locked(priv, OS_TYPED_WAIT_WOKEN);
      parent = port->parent;
      ep_in_gen = port->ep_in_gen;
      ep_out_gen = port->ep_out_gen;
      if (parent != NULL)
        {
          in_seq = usb_dev_ep_halt_seq_acq(parent, ep_in);
          out_seq = usb_dev_ep_halt_seq_acq(parent, ep_out);
        }
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (parent != NULL)
    {
      uint32_t stall_errs = 0u;
      os_result sres_in;
      os_result sres_out;

      if (abort_eps)
        {
          (void)usb_dev_ep_abort_if_seq(parent, ep_in, ep_in_gen, in_seq);
          (void)usb_dev_ep_abort_if_seq(parent, ep_out, ep_out_gen, out_seq);
        }
      sres_in = usb_dev_ep_set_stall_if_seq(parent, ep_in, ep_in_gen, in_seq);
      sres_out = usb_dev_ep_set_stall_if_seq(parent, ep_out, ep_out_gen,
                                             out_seq);
      if (msc_stall_err_is_fatal(sres_in.code))
        {
          stall_errs++;
        }
      if (msc_stall_err_is_fatal(sres_out.code))
        {
          stall_errs++;
        }
      if (stall_errs > 0u)
        {
          flags = spin_lock_irqsave(&priv->sync.session.lock);
          port->error_count = os_typed_sat_add_u32(port->error_count,
                                                   stall_errs);
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
        }
    }

  os_typed_wq_post(wake);
}

/* =========================================================================
 * Idle Empty-Slot Non-Blocking BOT Response Helpers
 * ========================================================================= */

static void msc_idle_finish_csw(struct os_usb_msc_port *port,
                                uint32_t tag,
                                uint32_t residue,
                                uint8_t status,
                                uint8_t stall_ep_addr,
                                uint32_t conn_gen)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t csw[OS_USB_MSC_CSW_LEN];
  bool is_err = (status != OS_USB_MSC_CSW_STATUS_PASSED);
  irqstate_t flags;

  msc_encode_csw(csw, tag, residue, status);

  if (stall_ep_addr != 0u)
    {
      os_usb_dev_port *parent = NULL;
      uint32_t ep_gen = 0u;
      uint32_t halt_seq = 0u;
      os_typed_waiter *wake = NULL;

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (msc_is_conn_live_locked(port, conn_gen))
        {
          if (is_err)
            {
              port->error_count++;
            }
          msc_stage_stall_csw_locked(port, csw, stall_ep_addr,
                                     &parent, &ep_gen, &halt_seq);
          wake = msc_wake_bot_locked(priv, OS_TYPED_WAIT_WOKEN);
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      msc_stall_ep_external(port, parent, stall_ep_addr, ep_gen, halt_seq,
                            conn_gen);
      os_typed_wq_post(wake);
      return;
    }

  (void)msc_submit_csw_tx(port, csw, conn_gen, is_err);
}

void msc_idle_complete_nodata(struct os_usb_msc_port *port,
                              const msc_cbw_info *info,
                              uint8_t status,
                              uint32_t conn_gen)
{
  msc_idle_finish_csw(port, info->tag, info->h_len, status,
                      msc_nodata_stall_ep(port, info), conn_gen);
}

void msc_idle_send_data_in(struct os_usb_msc_port *port,
                           const msc_cbw_info *info,
                           const uint8_t *data,
                           uint32_t d_len,
                           uint16_t active_mps,
                           uint32_t conn_gen)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  msc_small_in_plan plan;
  uint8_t csw[OS_USB_MSC_CSW_LEN];
  os_usb_dev_port *parent;
  uint32_t ep_in_gen;
  uint32_t halt_seq;
  os_result tx_res;
  irqstate_t flags;

  if (!msc_eval_small_in_plan(port, info, d_len, active_mps, &plan))
    {
      msc_idle_finish_csw(port, info->tag, plan.residue, plan.status,
                          plan.stall_ep, conn_gen);
      return;
    }

  msc_encode_csw(csw, info->tag, plan.residue, plan.status);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!msc_is_conn_live_locked(port, conn_gen) ||
      d_len > port->config.io_buf_bytes ||
      port->parent == NULL)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  parent = port->parent;
  ep_in_gen = port->ep_in_gen;
  halt_seq = usb_dev_ep_halt_seq_acq(parent, ep_in);
  memcpy(port->config.io_buf, data, d_len);
  memcpy(port->csw_pending_buf, csw, OS_USB_MSC_CSW_LEN);
  port->csw_pending = true;
  port->stalled_ep_addr = plan.stall_ep;
  port->bot_stage = (uint8_t)MSC_BOT_DATA_IN;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  tx_res = usb_dev_ep_tx_if_seq(parent, ep_in, ep_in_gen,
                                port->config.io_buf, d_len, halt_seq);
  if (tx_res.code != OS_OK)
    {
      msc_handle_in_tx_submit_fail(port, conn_gen, MSC_BOT_DATA_IN, tx_res);
    }
}

/* =========================================================================
 * USB Composite Function Callbacks (Protected by Core v3 Disconnect-First)
 * ========================================================================= */

static void msc_handle_disconnect_or_reset(struct os_usb_msc_port *port)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  os_typed_waiter *wake;
  bool was_configured;
  irqstate_t flags;

  if (!os_typed_dev_is_inited_or_ready_acq(&priv->sync.slot_state))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  was_configured = port->configured;
  port->configured = false;
  port->active_mps = 0u;
  port->ep_in_gen = 0u;
  port->ep_out_gen = 0u;
  port->prevent_removal = false;
  msc_reset_bot_fields_locked(port, MSC_BOT_IDLE);
  port->conn_gen++;
  port->reset_count++;
  wake = msc_wake_bot_locked(priv, OS_TYPED_WAIT_WOKEN);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake);
  msc_abort_block_unlocked(port);

  if (was_configured)
    {
      msc_emit_event(port, OS_USB_MSC_EV_DISCONNECTED);
    }
}

static os_result msc_fn_set_config(os_usb_function *fn,
                                   bool active,
                                   os_usb_speed speed)
{
  struct os_usb_msc_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_msc_port, fn);
  usb_msc_sync_priv *priv = msc_priv(port);
  os_usb_dev_port *parent;
  os_typed_waiter *wake;
  uint32_t ep_in_gen = 0u;
  uint32_t ep_out_gen = 0u;
  uint16_t active_mps;
  uint8_t ep_in;
  uint8_t ep_out;
  os_result res;
  irqstate_t flags;

  if (!active)
    {
      msc_handle_disconnect_or_reset(port);
      return OS_RESULT_OK;
    }

  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state))
    {
      return usb_class_res(OS_UNAVAILABLE);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state) ||
      os_typed_session_is_resetting_locked(&priv->sync.session) ||
      port->parent == NULL)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return usb_class_res(OS_UNAVAILABLE);
    }
  parent = port->parent;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  active_mps = usb_class_active_mps(speed, port->config.fs_mps,
                                    port->config.hs_mps);
  if (active_mps == 0u ||
      (uint32_t)active_mps > port->config.cbw_csw_bytes ||
      (uint32_t)active_mps > port->config.io_buf_bytes)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);

  res = os_usb_dev_ep_open(parent, fn, ep_in,
                           OS_USB_EP_TYPE_BULK, active_mps, &ep_in_gen);
  if (res.code != OS_OK)
    {
      return usb_class_norm_res(res);
    }

  res = os_usb_dev_ep_open(parent, fn, ep_out,
                           OS_USB_EP_TYPE_BULK, active_mps, &ep_out_gen);
  if (res.code != OS_OK)
    {
      os_usb_dev_ep_close(parent, ep_in, ep_in_gen);
      return usb_class_norm_res(res);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state) ||
      os_typed_session_is_resetting_locked(&priv->sync.session))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      usb_class_close_ep_pair(parent, ep_in, ep_in_gen, ep_out, ep_out_gen,
                              false);
      return usb_class_res(OS_UNAVAILABLE);
    }
  port->configured = true;
  port->active_mps = active_mps;
  port->ep_in_gen = ep_in_gen;
  port->ep_out_gen = ep_out_gen;
  msc_reset_bot_fields_locked(port, MSC_BOT_WAIT_CBW);
  port->conn_gen++;
  wake = msc_wake_bot_locked(priv, OS_TYPED_WAIT_WOKEN);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake);
  msc_arm_cbw(port);
  return OS_RESULT_OK;
}

static os_result msc_fn_class_setup(os_usb_function *fn,
                                    const os_usb_setup_packet *setup,
                                    uint8_t *data,
                                    uint32_t data_len,
                                    uint32_t *out_len)
{
  struct os_usb_msc_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_msc_port, fn);
  usb_msc_sync_priv *priv = msc_priv(port);
  irqstate_t flags;

  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state))
    {
      return usb_class_res(OS_UNAVAILABLE);
    }

  if (setup == NULL || out_len == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  *out_len = 0u;
  if (setup->w_index != (uint16_t)port->config.first_interface)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  /* GET_MAX_LUN (0xFE): single LUN -> 1 byte 0x00 */
  if (setup->b_request == OS_USB_MSC_REQ_GET_MAX_LUN)
    {
      if (setup->bm_request_type !=
            (OS_USB_REQ_DIR_IN | OS_USB_REQ_TYPE_CLASS |
             OS_USB_REQ_RECIP_INTERFACE) ||
          setup->w_value != 0u ||
          setup->w_length != 1u ||
          data == NULL || data_len < 1u)
        {
          return usb_class_res(OS_INVALID_ARGUMENT);
        }

      data[0] = 0x00u;
      *out_len = 1u;
      return OS_RESULT_OK;
    }

  /* BULK_ONLY_MASS_STORAGE_RESET (0xFF): BOT 1.0 §5.3.4 / §6.6.1 */
  if (setup->b_request == OS_USB_MSC_REQ_BOT_RESET)
    {
      uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
      uint8_t ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);
      os_usb_dev_port *abort_parent = NULL;
      uint32_t ep_in_gen = 0u;
      uint32_t ep_out_gen = 0u;
      os_typed_waiter *wake;
      bool need_arm = false;

      if (setup->bm_request_type !=
            (OS_USB_REQ_DIR_OUT | OS_USB_REQ_TYPE_CLASS |
             OS_USB_REQ_RECIP_INTERFACE) ||
          setup->w_value != 0u ||
          setup->w_length != 0u)
        {
          return usb_class_res(OS_INVALID_ARGUMENT);
        }

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (port->parent != NULL)
        {
          usb_dev_ep_bump_halt_seq(port->parent, ep_in);
          usb_dev_ep_bump_halt_seq(port->parent, ep_out);
        }
      port->reset_count++;
      if (port->bot_stage == (uint8_t)MSC_BOT_NEED_RESET)
        {
          port->bot_reset_received = true;
          if (port->configured)
            {
              abort_parent = port->parent;
              ep_in_gen = port->ep_in_gen;
              ep_out_gen = port->ep_out_gen;
            }
          if (!port->need_reset_in_halted && !port->need_reset_out_halted)
            {
              port->bot_stage = (uint8_t)MSC_BOT_WAIT_CBW;
              port->bot_reset_received = false;
              priv->ep_out_armed = false;
              need_arm = true;
            }
        }
      else if (port->configured)
        {
          bool out_stalled =
            (port->bot_stage == (uint8_t)MSC_BOT_STALL_WAIT_CLEAR &&
             port->stalled_ep_addr == ep_out);

          msc_reset_bot_fields_locked(
            port, out_stalled ? MSC_BOT_NEED_RESET : MSC_BOT_WAIT_CBW);
          port->conn_gen++;
          abort_parent = port->parent;
          ep_in_gen = port->ep_in_gen;
          ep_out_gen = port->ep_out_gen;
          if (out_stalled)
            {
              port->bot_reset_received = true;
              port->need_reset_out_halted = true;
            }
          else
            {
              need_arm = true;
            }
        }
      wake = msc_wake_bot_locked(priv, OS_TYPED_WAIT_WOKEN);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      if (abort_parent != NULL)
        {
          os_usb_dev_ep_abort(abort_parent, ep_in, ep_in_gen);
          os_usb_dev_ep_abort(abort_parent, ep_out, ep_out_gen);
        }

      os_typed_wq_post(wake);
      if (need_arm)
        {
          msc_arm_cbw(port);
        }
      return OS_RESULT_OK;
    }

  return usb_class_res(OS_UNSUPPORTED);
}

static void msc_fn_on_ep_in_done(os_usb_function *fn,
                                 uint8_t ep_in,
                                 uint32_t ep_gen,
                                 uint32_t xferred,
                                 os_result status)
{
  struct os_usb_msc_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_msc_port, fn);
  usb_msc_sync_priv *priv = msc_priv(port);
  os_usb_dev_port *stall_parent = NULL;
  uint32_t stall_ep_gen = 0u;
  uint32_t stall_halt_seq = 0u;
  os_typed_waiter *wake = NULL;
  uint8_t csw_copy[OS_USB_MSC_CSW_LEN];
  uint8_t stall_ep = 0u;
  uint32_t conn_gen = 0u;
  bool rearm_cbw = false;
  bool idle_send_csw = false;
  irqstate_t flags;

  (void)xferred;
  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state) ||
      ep_in != os_usb_ep_addr_in(port->config.ep_bulk_in))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!port->configured || port->ep_in_gen != ep_gen)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  conn_gen = port->conn_gen;
  if (status.code != OS_OK)
    {
      port->csw_in_flight = false;
      port->csw_pending = false;
      wake = msc_wake_bot_locked(priv, OS_TYPED_WAIT_WOKEN);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_wq_post(wake);
      msc_enter_need_reset(port, true, conn_gen, true);
      return;
    }

  if (port->bot_stage == (uint8_t)MSC_BOT_SEND_CSW)
    {
      port->csw_in_flight = false;
      port->bot_stage = (uint8_t)MSC_BOT_WAIT_CBW;
      rearm_cbw = true;
      wake = msc_wake_bot_locked(priv, OS_TYPED_WAIT_WOKEN);
    }
  else if (port->bot_stage == (uint8_t)MSC_BOT_DATA_IN)
    {
      if (port->csw_pending)
        {
          if (port->stalled_ep_addr != 0u)
            {
              stall_ep = port->stalled_ep_addr;
              stall_parent = port->parent;
              stall_ep_gen = msc_ep_gen_locked(port, stall_ep);
              stall_halt_seq = stall_parent != NULL
                                 ? usb_dev_ep_halt_seq_acq(stall_parent,
                                                           stall_ep)
                                 : 0u;
              port->bot_stage = (uint8_t)MSC_BOT_STALL_WAIT_CLEAR;
              wake = msc_wake_bot_locked(priv, OS_TYPED_WAIT_WOKEN);
            }
          else
            {
              memcpy(csw_copy, port->csw_pending_buf, OS_USB_MSC_CSW_LEN);
              port->csw_pending = false;
              port->bot_stage = (uint8_t)MSC_BOT_SEND_CSW;
              port->csw_in_flight = true;
              idle_send_csw = true;
            }
        }
      else
        {
          port->data_in_done = true;
          wake = msc_wake_bot_locked(priv, OS_TYPED_WAIT_WOKEN);
        }
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  msc_stall_ep_external(port, stall_parent, stall_ep, stall_ep_gen,
                        stall_halt_seq, conn_gen);

  os_typed_wq_post(wake);

  if (idle_send_csw)
    {
      (void)msc_submit_csw_tx(port, csw_copy, conn_gen, false);
    }
  else if (rearm_cbw)
    {
      msc_arm_cbw(port);
    }
}

static void msc_fn_on_ep_out_done(os_usb_function *fn,
                                  uint8_t ep_out,
                                  uint32_t ep_gen,
                                  uint32_t xferred,
                                  os_result status)
{
  struct os_usb_msc_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_msc_port, fn);
  usb_msc_sync_priv *priv = msc_priv(port);
  os_typed_waiter *wake = NULL;
  uint8_t cbw_copy[OS_USB_MSC_CBW_LEN];
  uint16_t active_mps = 0u;
  uint32_t conn_gen = 0u;
  bool handle_idle_cbw = false;
  irqstate_t flags;

  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state) ||
      ep_out != os_usb_ep_addr_out(port->config.ep_bulk_out))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!port->configured || port->ep_out_gen != ep_gen ||
      os_typed_session_is_resetting_locked(&priv->sync.session))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }
  priv->ep_out_armed = false;

  if (status.code != OS_OK)
    {
      conn_gen = port->conn_gen;
      port->cbw_ready = false;
      wake = msc_wake_bot_locked(priv, OS_TYPED_WAIT_WOKEN);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_wq_post(wake);
      msc_enter_need_reset(port, true, conn_gen, true);
      return;
    }

  if (port->bot_stage == (uint8_t)MSC_BOT_WAIT_CBW)
    {
      os_typed_session_state st =
        os_typed_session_state_locked(&priv->sync.session);
      bool latch_for_session = (st == OS_TYPED_SESS_OPEN ||
                                ((st == OS_TYPED_SESS_OPENING ||
                                  st == OS_TYPED_SESS_CLOSING) &&
                                 priv->accepting_cbw));

      if (!latch_for_session)
        {
          if (xferred == OS_USB_MSC_CBW_LEN)
            {
              memcpy(cbw_copy, port->config.cbw_csw_buf, OS_USB_MSC_CBW_LEN);
            }
          port->bot_stage = (uint8_t)MSC_BOT_CBW_READY;
          port->idle_cbw_running++;
          active_mps = port->active_mps;
          conn_gen = port->conn_gen;
          handle_idle_cbw = true;
        }
      else
        {
          port->cbw_rx_len = xferred;
          if (xferred == OS_USB_MSC_CBW_LEN)
            {
              memcpy(port->cbw_raw, port->config.cbw_csw_buf,
                     OS_USB_MSC_CBW_LEN);
            }
          port->cbw_ready = true;
          port->bot_stage = (uint8_t)MSC_BOT_CBW_READY;
          wake = msc_wake_bot_locked(priv, OS_TYPED_WAIT_WOKEN);
        }
    }
  else if (port->bot_stage == (uint8_t)MSC_BOT_DATA_OUT)
    {
      port->data_out_done = true;
      port->data_out_xferred = xferred;
      wake = msc_wake_bot_locked(priv, OS_TYPED_WAIT_WOKEN);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (handle_idle_cbw)
    {
      msc_idle_handle_cbw(port, xferred, cbw_copy, active_mps, conn_gen);

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (port->idle_cbw_running > 0u)
        {
          port->idle_cbw_running--;
        }
      if (port->idle_cbw_running == 0u)
        {
          wake = msc_wake_bot_locked(priv, OS_TYPED_WAIT_WOKEN);
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }

  os_typed_wq_post(wake);
}

static void msc_fn_on_ep_clear_halt(os_usb_function *fn, uint8_t ep_addr)
{
  struct os_usb_msc_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_msc_port, fn);
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  uint8_t ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);
  os_usb_dev_port *restall_parent = NULL;
  uint32_t restall_ep_gen = 0u;
  uint32_t restall_halt_seq = 0u;
  os_typed_waiter *wake = NULL;
  uint8_t csw_copy[OS_USB_MSC_CSW_LEN];
  uint32_t conn_gen = 0u;
  bool send_csw = false;
  bool arm_cbw = false;
  irqstate_t flags;

  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state) ||
      (ep_addr != ep_in && ep_addr != ep_out))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!port->configured)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  conn_gen = port->conn_gen;
  if (port->bot_stage == (uint8_t)MSC_BOT_NEED_RESET)
    {
      if (!port->bot_reset_received)
        {
          /* BOT 1.0 §6.6.1: keep STALL until Reset Recovery BOT_RESET arrives */
          restall_parent = port->parent;
          restall_ep_gen = msc_ep_gen_locked(port, ep_addr);
          restall_halt_seq = restall_parent != NULL
                               ? usb_dev_ep_halt_seq_acq(restall_parent,
                                                         ep_addr)
                               : 0u;
        }
      else
        {
          if (ep_addr == ep_in)
            {
              port->need_reset_in_halted = false;
            }
          else
            {
              port->need_reset_out_halted = false;
            }

          if (!port->need_reset_in_halted && !port->need_reset_out_halted)
            {
              port->bot_stage = (uint8_t)MSC_BOT_WAIT_CBW;
              port->bot_reset_received = false;
              priv->ep_out_armed = false;
              arm_cbw = true;
              wake = msc_wake_bot_locked(priv, OS_TYPED_WAIT_WOKEN);
            }
        }
    }
  else if (port->bot_stage == (uint8_t)MSC_BOT_STALL_WAIT_CLEAR &&
           port->csw_pending &&
           ep_addr == port->stalled_ep_addr)
    {
      memcpy(csw_copy, port->csw_pending_buf, OS_USB_MSC_CSW_LEN);
      port->csw_pending = false;
      port->stalled_ep_addr = 0u;
      port->bot_stage = (uint8_t)MSC_BOT_SEND_CSW;
      port->csw_in_flight = true;
      send_csw = true;
    }
  else if (port->bot_stage == (uint8_t)MSC_BOT_WAIT_CBW &&
           ep_addr == ep_out &&
           !priv->ep_out_armed &&
           !port->cbw_ready)
    {
      arm_cbw = true;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  msc_stall_ep_external(port, restall_parent, ep_addr, restall_ep_gen,
                        restall_halt_seq, conn_gen);

  os_typed_wq_post(wake);

  if (send_csw)
    {
      (void)msc_submit_csw_tx(port, csw_copy, conn_gen, false);
    }
  else if (arm_cbw)
    {
      msc_arm_cbw(port);
    }
}

static void msc_fn_on_reset(os_usb_function *fn)
{
  msc_handle_disconnect_or_reset(
    OS_CONTAINER_OF(fn, struct os_usb_msc_port, fn));
}

const os_usb_function_ops g_usb_msc_fn_ops =
{
  .bind = NULL,
  .set_config = msc_fn_set_config,
  .set_interface = NULL,
  .get_interface = NULL,
  .class_setup = msc_fn_class_setup,
  .on_ep_in_done = msc_fn_on_ep_in_done,
  .on_ep_out_done = msc_fn_on_ep_out_done,
  .on_ep_clear_halt = msc_fn_on_ep_clear_halt,
  .on_reset = msc_fn_on_reset
};

/* =========================================================================
 * Unified Blocking BOT Data-Stage & CSW Primitives
 * ========================================================================= */

static bool msc_xfer_still_waiting_locked(os_typed_wait_queue *q,
                                          uintptr_t arg)
{
  usb_msc_sync_priv *priv = OS_CONTAINER_OF(q, usb_msc_sync_priv, bot_waiters_q);
  const struct os_usb_msc_port *port = msc_port_from_priv(priv);
  const msc_await_pred_arg *pa = (const msc_await_pred_arg *)arg;
  bool done = pa->is_in ? port->data_in_done : port->data_out_done;

  return msc_is_conn_live_locked(port, pa->ctx->conn_gen) &&
         !msc_is_xfer_cancelled_locked(port, pa->ctx) &&
         !done;
}

static bool msc_csw_still_waiting_locked(os_typed_wait_queue *q,
                                         uintptr_t arg)
{
  usb_msc_sync_priv *priv = OS_CONTAINER_OF(q, usb_msc_sync_priv, bot_waiters_q);
  const struct os_usb_msc_port *port = msc_port_from_priv(priv);
  const msc_xfer_ctx *ctx = (const msc_xfer_ctx *)arg;

  return port->csw_in_flight &&
         msc_is_conn_live_locked(port, ctx->conn_gen) &&
         !msc_is_xfer_cancelled_locked(port, ctx);
}

os_result msc_start_data_xfer(struct os_usb_msc_port *port,
                              bool is_in,
                              const uint8_t *tx_buf,
                              uint8_t *rx_buf,
                              uint32_t len,
                              const msc_xfer_ctx *ctx)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_addr = is_in ? os_usb_ep_addr_in(port->config.ep_bulk_in)
                          : os_usb_ep_addr_out(port->config.ep_bulk_out);
  uint8_t stage = is_in ? (uint8_t)MSC_BOT_DATA_IN : (uint8_t)MSC_BOT_DATA_OUT;
  os_usb_dev_port *parent;
  uint32_t halt_seq;
  os_result res;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!msc_is_conn_live_locked(port, ctx->conn_gen) || port->parent == NULL)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return usb_class_res(OS_DISCONNECTED);
    }
  if (msc_is_xfer_cancelled_locked(port, ctx))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return usb_class_res(OS_CANCELLED);
    }

  parent = port->parent;
  halt_seq = usb_dev_ep_halt_seq_acq(parent, ep_addr);
  port->bot_stage = stage;
  if (is_in)
    {
      port->data_in_done = false;
    }
  else
    {
      port->data_out_done = false;
      port->data_out_xferred = 0u;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  /* BOT fixed-length data phase: never send extra trailing ZLP */
  res = is_in
          ? usb_dev_ep_tx_if_seq(parent, ep_addr, ctx->ep_in_gen,
                                 tx_buf, len, halt_seq)
          : usb_dev_ep_rx_if_seq(parent, ep_addr, ctx->ep_out_gen,
                                 rx_buf, len, halt_seq);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (port->conn_gen == ctx->conn_gen && port->bot_stage == stage)
        {
          port->bot_stage = (uint8_t)MSC_BOT_CBW_READY;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return usb_class_norm_res(res);
    }

  return OS_RESULT_OK;
}

os_result msc_await_data_xfer(struct os_usb_msc_port *port,
                              bool is_in,
                              const msc_xfer_ctx *ctx,
                              os_deadline deadline,
                              uint32_t *out_xferred)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_addr = is_in ? os_usb_ep_addr_in(port->config.ep_bulk_in)
                          : os_usb_ep_addr_out(port->config.ep_bulk_out);
  uint32_t ep_gen = is_in ? ctx->ep_in_gen : ctx->ep_out_gen;
  bool *done_flag = is_in ? &port->data_in_done : &port->data_out_done;
  msc_await_pred_arg pred_arg;
  irqstate_t flags;

  pred_arg.ctx = ctx;
  pred_arg.is_in = is_in;
  if (out_xferred != NULL)
    {
      *out_xferred = 0u;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  for (; ; )
    {
      os_result wres;
      bool disc = !msc_is_conn_live_locked(port, ctx->conn_gen);
      bool canc = msc_is_xfer_cancelled_locked(port, ctx);

      if (disc)
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          return usb_class_res(OS_DISCONNECTED);
        }
      if (canc)
        {
          os_usb_dev_port *parent = port->parent;
          uint32_t halt_seq = parent != NULL
                                ? usb_dev_ep_halt_seq_acq(parent, ep_addr)
                                : 0u;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          if (parent != NULL)
            {
              (void)usb_dev_ep_abort_if_seq(parent, ep_addr, ep_gen, halt_seq);
            }
          flags = spin_lock_irqsave(&priv->sync.session.lock);
          if (msc_is_conn_live_locked(port, ctx->conn_gen))
            {
              *done_flag = false;
            }
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          return usb_class_res(OS_CANCELLED);
        }
      if (*done_flag)
        {
          if (!is_in && out_xferred != NULL)
            {
              *out_xferred = port->data_out_xferred;
            }
          *done_flag = false;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          return OS_RESULT_OK;
        }

      wres = os_typed_wq_wait_deadline_locked(
        &priv->bot_waiters_q, &priv->sync.session.lock, &flags, 0u,
        msc_xfer_still_waiting_locked, (uintptr_t)&pred_arg, deadline,
        OS_DOMAIN_USB);
      if (wres.code != OS_OK)
        {
          bool done;
          uint32_t got = port->data_out_xferred;
          os_usb_dev_port *parent = port->parent;
          uint32_t halt_seq = 0u;
          bool do_abort;

          disc = !msc_is_conn_live_locked(port, ctx->conn_gen);
          canc = msc_is_xfer_cancelled_locked(port, ctx);
          done = !disc && !canc && *done_flag;
          do_abort = !done && !disc && parent != NULL;
          if (do_abort)
            {
              halt_seq = usb_dev_ep_halt_seq_acq(parent, ep_addr);
            }
          if (done)
            {
              *done_flag = false;
            }
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          if (do_abort)
            {
              (void)usb_dev_ep_abort_if_seq(parent, ep_addr, ep_gen, halt_seq);
              flags = spin_lock_irqsave(&priv->sync.session.lock);
              if (msc_is_conn_live_locked(port, ctx->conn_gen))
                {
                  *done_flag = false;
                }
              spin_unlock_irqrestore(&priv->sync.session.lock, flags);
            }
          if (done)
            {
              if (!is_in && out_xferred != NULL)
                {
                  *out_xferred = got;
                }
              return OS_RESULT_OK;
            }
          if (disc)
            {
              return usb_class_res(OS_DISCONNECTED);
            }
          return canc ? usb_class_res(OS_CANCELLED) : wres;
        }
    }
}

os_result msc_wait_data_xfer(struct os_usb_msc_port *port,
                             bool is_in,
                             const uint8_t *tx_buf,
                             uint8_t *rx_buf,
                             uint32_t len,
                             const msc_xfer_ctx *ctx,
                             os_deadline deadline,
                             uint32_t *out_xferred)
{
  os_result res;

  if (out_xferred != NULL)
    {
      *out_xferred = 0u;
    }

  res = msc_start_data_xfer(port, is_in, tx_buf, rx_buf, len, ctx);
  if (res.code != OS_OK)
    {
      return res;
    }

  return msc_await_data_xfer(port, is_in, ctx, deadline, out_xferred);
}

os_result msc_finish_csw(struct os_usb_msc_port *port,
                         uint32_t tag,
                         uint32_t residue,
                         uint8_t status,
                         uint8_t stall_ep_addr,
                         const msc_xfer_ctx *ctx,
                         os_deadline deadline)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  uint8_t csw[OS_USB_MSC_CSW_LEN];
  bool is_err = (status != OS_USB_MSC_CSW_STATUS_PASSED);
  os_result res;
  irqstate_t flags;

  msc_encode_csw(csw, tag, residue, status);

  if (stall_ep_addr != 0u)
    {
      os_usb_dev_port *parent = NULL;
      uint32_t ep_gen = 0u;
      uint32_t halt_seq = 0u;

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (is_err)
        {
          port->error_count++;
        }
      if (!msc_is_conn_live_locked(port, ctx->conn_gen) ||
          os_typed_session_is_resetting_locked(&priv->sync.session))
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          return usb_class_res(OS_DISCONNECTED);
        }
      msc_stage_stall_csw_locked(port, csw, stall_ep_addr,
                                 &parent, &ep_gen, &halt_seq);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      msc_stall_ep_external(port, parent, stall_ep_addr, ep_gen, halt_seq,
                            ctx->conn_gen);
      return OS_RESULT_OK;
    }

  res = msc_submit_csw_tx(port, csw, ctx->conn_gen, is_err);
  if (res.code != OS_OK)
    {
      return res;
    }

  /* Wait for CSW IN completion (on_ep_in_done auto-rearms next CBW) */
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  for (; ; )
    {
      os_result wres;
      bool disc = !msc_is_conn_live_locked(port, ctx->conn_gen);
      bool done = !port->csw_in_flight;
      bool canc = msc_is_xfer_cancelled_locked(port, ctx);

      if (disc)
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          return usb_class_res(OS_DISCONNECTED);
        }
      if (done)
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          return OS_RESULT_OK;
        }
      if (canc)
        {
          os_usb_dev_port *parent = port->parent;
          uint32_t halt_seq = parent != NULL
                                ? usb_dev_ep_halt_seq_acq(parent, ep_in)
                                : 0u;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          if (parent != NULL)
            {
              (void)usb_dev_ep_abort_if_seq(parent, ep_in, ctx->ep_in_gen,
                                            halt_seq);
            }
          flags = spin_lock_irqsave(&priv->sync.session.lock);
          if (msc_is_conn_live_locked(port, ctx->conn_gen))
            {
              port->csw_in_flight = false;
            }
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          return usb_class_res(OS_CANCELLED);
        }

      wres = os_typed_wq_wait_deadline_locked(
        &priv->bot_waiters_q, &priv->sync.session.lock, &flags, 0u,
        msc_csw_still_waiting_locked, (uintptr_t)ctx, deadline, OS_DOMAIN_USB);
      if (wres.code != OS_OK)
        {
          os_usb_dev_port *parent = port->parent;
          uint32_t halt_seq = 0u;

          disc = !msc_is_conn_live_locked(port, ctx->conn_gen);
          done = !port->csw_in_flight;
          canc = msc_is_xfer_cancelled_locked(port, ctx);
          if (!disc && !done && parent != NULL)
            {
              halt_seq = usb_dev_ep_halt_seq_acq(parent, ep_in);
            }
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          if (disc)
            {
              return usb_class_res(OS_DISCONNECTED);
            }
          if (done)
            {
              return OS_RESULT_OK;
            }
          if (parent != NULL)
            {
              (void)usb_dev_ep_abort_if_seq(parent, ep_in, ctx->ep_in_gen,
                                            halt_seq);
            }
          flags = spin_lock_irqsave(&priv->sync.session.lock);
          if (msc_is_conn_live_locked(port, ctx->conn_gen))
            {
              port->csw_in_flight = false;
            }
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          return canc ? usb_class_res(OS_CANCELLED) : wres;
        }
    }
}

os_result msc_complete_small_in(struct os_usb_msc_port *port,
                                const msc_cbw_info *info,
                                const uint8_t *payload,
                                uint32_t d_len,
                                const msc_xfer_ctx *ctx)
{
  msc_small_in_plan plan;
  os_result tx_res;

  if (msc_eval_small_in_plan(port, info, d_len, ctx->active_mps, &plan))
    {
      memcpy(port->config.io_buf, payload, d_len);
      tx_res = msc_wait_data_in(port, port->config.io_buf, d_len,
                                ctx, ctx->deadline);
      if (tx_res.code != OS_OK)
        {
          return tx_res;
        }
    }

  return msc_finish_csw(port, info->tag, plan.residue, plan.status,
                        plan.stall_ep, ctx, ctx->deadline);
}

os_result msc_complete_nodata(struct os_usb_msc_port *port,
                              const msc_cbw_info *info,
                              uint8_t status,
                              const msc_xfer_ctx *ctx)
{
  return msc_finish_csw(port, info->tag, info->h_len, status,
                        msc_nodata_stall_ep(port, info), ctx, ctx->deadline);
}

os_result msc_recv_write_chunk(struct os_usb_msc_port *port,
                               uint8_t *dst_buf,
                               uint32_t chunk_bytes,
                               bool first_rx_started,
                               const msc_xfer_ctx *ctx,
                               os_deadline chunk_dl,
                               uint32_t *inout_rx_total,
                               bool *out_short_pkt)
{
  uint32_t dma_align = os_typed_dma_align_bytes();
  uint32_t mps = (uint32_t)ctx->active_mps;
  uint32_t chunk_rx = 0u;
  bool await_first = first_rx_started;

  *out_short_pkt = false;

  while (chunk_rx < chunk_bytes)
    {
      uint32_t got = 0u;
      uint32_t rem = chunk_bytes - chunk_rx;
      uint32_t take;
      bool bounce = false;
      os_result wres;

      if (await_first)
        {
          await_first = false;
          wres = msc_await_data_out(port, ctx, chunk_dl, &got);
        }
      else if ((chunk_rx % dma_align) == 0u &&
               mps > 0u && rem >= mps && (rem % mps) == 0u)
        {
          wres = msc_wait_data_out(port, dst_buf + chunk_rx, rem,
                                   ctx, chunk_dl, &got);
        }
      else
        {
          /* Unaligned short-packet tail: receive safely into cbw_csw_buf */
          bounce = true;
          wres = msc_wait_data_out(port, port->config.cbw_csw_buf, mps,
                                   ctx, chunk_dl, &got);
        }

      if (wres.code != OS_OK)
        {
          return wres;
        }

      take = got < rem ? got : rem;
      if (bounce && take > 0u)
        {
          memcpy(dst_buf + chunk_rx, port->config.cbw_csw_buf, take);
        }
      chunk_rx += take;
      *inout_rx_total += take;

      if (got == 0u || (chunk_rx < chunk_bytes && mps > 0u && (got % mps) != 0u))
        {
          *out_short_pkt = true;
          return OS_RESULT_OK;
        }
    }

  return OS_RESULT_OK;
}
