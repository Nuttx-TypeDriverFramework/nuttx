#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/usb/usb_internal.h>

#include <string.h>

/* Persistent non-zero endpoint open and halt epochs (never reset across
 * os_usb_dev_family_reset() so stale callers/stalls always fail closed).
 */
static uint32_t g_usb_dev_ep_gen_seq;
static uint32_t g_usb_dev_halt_seq_seed;

static void usb_dev_ep_bump_slot_halt_seq(os_usb_ep_slot *slot)
{
  uint32_t cur = __atomic_load_n(&slot->halt_seq, __ATOMIC_ACQUIRE);

  for (;;)
    {
      uint32_t next =
        os_typed_seq_bump_nonzero_u32_atomic(&g_usb_dev_halt_seq_seed);
      if (next == cur)
        {
          continue;
        }
      if (__atomic_compare_exchange_n(&slot->halt_seq, &cur, next, false,
                                      __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
        {
          return;
        }
    }
}

static bool usb_dev_ep_gen_ready_locked(os_usb_dev_port *port,
                                        bool is_in,
                                        uint8_t ep_num,
                                        uint32_t ep_gen)
{
  const os_usb_ep_slot *slot;

  if (ep_num == 0u || ep_num >= port->config.max_endpoints || ep_gen == 0u ||
      !usb_dev_ep_ready_locked(port, is_in, ep_num))
    {
      return false;
    }

  slot = usb_dev_ep_slot_ptr(port, is_in, ep_num);
  return slot->open_gen == ep_gen;
}

static inline bool usb_dev_slot_is_busy_locked(const os_usb_ep_slot *slot)
{
  return slot->xfer_active || slot->aborting != 0u ||
         os_dma_mapping_is_active(&slot->dma);
}

static bool usb_dev_ep_teardown_busy_locked(os_typed_wait_queue *q,
                                            uintptr_t arg)
{
  const usb_dev_sync_priv *priv =
    OS_CONTAINER_OF(q, usb_dev_sync_priv, ep_stop_waiters);

  (void)arg;
  return priv->ep_teardown_active;
}

uint32_t usb_dev_ep_halt_seq_acq(const os_usb_dev_port *port, uint8_t ep_addr)
{
  uint8_t ep_num = os_usb_ep_num(ep_addr);
  const usb_dev_sync_priv *priv;
  const os_usb_ep_slot *slot;

  if (port == NULL || ep_num == 0u || ep_num >= OS_USB_DEV_MAX_ENDPOINTS ||
      usb_dev_phase_load_acq(port) == OS_USB_DEV_PHASE_UNINIT)
    {
      return 0u;
    }

  priv = usb_dev_priv_const(port);
  if (ep_num >= __atomic_load_n(&priv->max_endpoints_atomic, __ATOMIC_ACQUIRE))
    {
      return 0u;
    }

  slot = os_usb_ep_is_in(ep_addr) ? &port->ep_in[ep_num]
                                  : &port->ep_out[ep_num];
  return __atomic_load_n(&slot->halt_seq, __ATOMIC_ACQUIRE);
}

void usb_dev_ep_bump_halt_seq(os_usb_dev_port *port, uint8_t ep_addr)
{
  uint8_t ep_num = os_usb_ep_num(ep_addr);
  const usb_dev_sync_priv *priv;

  if (port == NULL || ep_num == 0u || ep_num >= OS_USB_DEV_MAX_ENDPOINTS ||
      usb_dev_phase_load_acq(port) == OS_USB_DEV_PHASE_UNINIT)
    {
      return;
    }

  priv = usb_dev_priv_const(port);
  if (ep_num >= __atomic_load_n(&priv->max_endpoints_atomic, __ATOMIC_ACQUIRE))
    {
      return;
    }

  usb_dev_ep_bump_slot_halt_seq(
    usb_dev_ep_slot_ptr(port, os_usb_ep_is_in(ep_addr), ep_num));
}

void usb_dev_detach_slot_locked(os_usb_dev_port *port,
                                bool is_in,
                                uint8_t ep_num,
                                bool pin_bus_ref,
                                os_dma_mapping *out_map,
                                bool *out_has_bus_ref)
{
  os_usb_ep_slot *slot = usb_dev_ep_slot_ptr(port, is_in, ep_num);

  memset(out_map, 0, sizeof(*out_map));
  if (out_has_bus_ref != NULL)
    {
      *out_has_bus_ref = false;
    }

  if (slot->hw_open || slot->xfer_active || slot->aborting != 0u ||
      os_dma_mapping_is_active(&slot->dma))
    {
      if (slot->hw_open && port->hw != NULL && port->hw->ops != NULL)
        {
          uint8_t addr = is_in ? os_usb_ep_addr_in(ep_num)
                               : os_usb_ep_addr_out(ep_num);
          port->hw->ops->ep_abort(port->hw, addr);
          port->hw->ops->ep_close(port->hw, addr);
        }
      slot->hw_open = false;
      slot->xfer_active = false;
      slot->aborting = 0u;
      slot->owner = NULL;
      slot->xfer_len = 0u;
      slot->open_gen =
        os_typed_seq_bump_nonzero_u32_atomic(&g_usb_dev_ep_gen_seq);
      usb_dev_ep_bump_slot_halt_seq(slot);
      if (os_dma_mapping_is_active(&slot->dma))
        {
          usb_dev_sync_priv *priv = usb_dev_priv(port);
          if (!pin_bus_ref || os_typed_drain_try_enter_locked(&priv->bus_ref))
            {
              *out_map = slot->dma;
              memset(&slot->dma, 0, sizeof(slot->dma));
              if (pin_bus_ref && out_has_bus_ref != NULL)
                {
                  *out_has_bus_ref = true;
                }
            }
        }
    }
}

void usb_dev_close_all_non_ep0(os_usb_dev_port *port)
{
  usb_dev_sync_priv *priv;
  uint8_t ep;

  if (port == NULL || usb_dev_phase_load_acq(port) == OS_USB_DEV_PHASE_UNINIT)
    {
      return;
    }

  priv = usb_dev_priv(port);
  for (ep = 1u; ep < OS_USB_DEV_MAX_ENDPOINTS; ep++)
    {
      os_dma_mapping in_map;
      os_dma_mapping out_map;
      bool done = false;
      irqstate_t flags;

      memset(&in_map, 0, sizeof(in_map));
      memset(&out_map, 0, sizeof(out_map));
      flags = spin_lock_irqsave(&priv->lock);
      if (usb_dev_phase_load_rlx(port) == OS_USB_DEV_PHASE_UNINIT ||
          ep >= port->config.max_endpoints)
        {
          done = true;
        }
      else
        {
          usb_dev_detach_slot_locked(port, true, ep, false, &in_map, NULL);
          usb_dev_detach_slot_locked(port, false, ep, false, &out_map, NULL);
        }
      spin_unlock_irqrestore(&priv->lock, flags);

      (void)usb_dev_dma_release(&in_map, false, 0u);
      (void)usb_dev_dma_release(&out_map, false, 0u);
      if (done)
        {
          break;
        }
    }
}

os_result os_usb_dev_ep_open(os_usb_dev_port *port,
                             os_usb_function *owner,
                             uint8_t ep_addr,
                             os_usb_ep_type type,
                             uint16_t mps,
                             uint32_t *out_ep_gen)
{
  usb_dev_sync_priv *priv;
  os_usb_ep_slot *slot;
  uint8_t ep_num = os_usb_ep_num(ep_addr);
  bool is_in = os_usb_ep_is_in(ep_addr);
  uint32_t opened_gen = 0u;
  irqstate_t flags;
  os_result res;

  if (out_ep_gen != NULL)
    {
      *out_ep_gen = 0u;
    }

  if (port == NULL || owner == NULL || out_ep_gen == NULL ||
      ep_num == 0u || ep_num >= OS_USB_DEV_MAX_ENDPOINTS || mps == 0u)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  if (usb_dev_phase_load_acq(port) == OS_USB_DEV_PHASE_UNINIT)
    {
      return usb_dev_res(OS_UNAVAILABLE);
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (usb_dev_phase_load_rlx(port) == OS_USB_DEV_PHASE_UNINIT)
    {
      res = usb_dev_res(OS_UNAVAILABLE);
    }
  else if (ep_num >= port->config.max_endpoints)
    {
      res = usb_dev_res(OS_INVALID_ARGUMENT);
    }
  else if (!usb_dev_is_connected_locked(port) || port->hw == NULL ||
           port->hw->ops == NULL || owner->parent != port)
    {
      res = usb_dev_res(OS_UNAVAILABLE);
    }
  else
    {
      slot = usb_dev_ep_slot_ptr(port, is_in, ep_num);
      if (slot->hw_open || usb_dev_slot_is_busy_locked(slot))
        {
          res = usb_dev_res(OS_BUSY);
        }
      else
        {
          res = port->hw->ops->ep_open(port->hw, ep_addr, type, mps);
          if (res.code == OS_OK)
            {
              opened_gen =
                os_typed_seq_bump_nonzero_u32_atomic(&g_usb_dev_ep_gen_seq);
              slot->owner = owner;
              slot->hw_open = true;
              slot->xfer_active = false;
              slot->xfer_len = 0u;
              slot->open_gen = opened_gen;
              usb_dev_ep_bump_slot_halt_seq(slot);
            }
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (res.code == OS_OK)
    {
      *out_ep_gen = opened_gen;
    }
  return usb_dev_norm_res(res);
}

static os_result usb_dev_ep_stop_one(os_usb_dev_port *port,
                                     uint8_t ep_addr,
                                     uint32_t ep_gen,
                                     bool do_close,
                                     bool check_seq,
                                     uint32_t expected_halt_seq)
{
  usb_dev_sync_priv *priv;
  uint8_t ep_num = os_usb_ep_num(ep_addr);
  bool is_in = os_usb_ep_is_in(ep_addr);
  bool in_thread = !os_typed_in_bad_thread_context();
  const os_device_desc *sync_dev = NULL;
  os_typed_waiter *port_wake = NULL;
  os_dma_mapping map;
  bool has_bus_ref = false;
  bool has_port_ref = false;
  bool inc_aborting = false;
  os_usb_dev_phase ph;
  os_result res;
  irqstate_t flags;

  if (port == NULL || ep_num == 0u || ep_num >= OS_USB_DEV_MAX_ENDPOINTS)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  if (usb_dev_phase_load_acq(port) == OS_USB_DEV_PHASE_UNINIT)
    {
      return usb_dev_res(OS_UNAVAILABLE);
    }

  if (ep_gen == 0u)
    {
      return usb_dev_res(OS_DISCONNECTED);
    }

  if (check_seq && expected_halt_seq == 0u)
    {
      return usb_dev_res(OS_CANCELLED);
    }

  os_usb_ep_slot *slot = NULL;
  memset(&map, 0, sizeof(map));
  res = usb_dev_res(OS_DISCONNECTED);
  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  ph = usb_dev_phase_load_rlx(port);
  if (ph == OS_USB_DEV_PHASE_UNINIT)
    {
      res = usb_dev_res(OS_UNAVAILABLE);
    }
  else if (ep_num >= port->config.max_endpoints)
    {
      res = usb_dev_res(OS_INVALID_ARGUMENT);
    }
  else
    {
      slot = usb_dev_ep_slot_ptr(port, is_in, ep_num);
      if (ph == OS_USB_DEV_PHASE_CONNECTED)
        {
          if (port->hw != NULL && port->hw->ops != NULL &&
              slot->hw_open && slot->open_gen == ep_gen)
            {
              if (check_seq &&
                  __atomic_load_n(&slot->halt_seq, __ATOMIC_ACQUIRE) !=
                    expected_halt_seq)
                {
                  res = usb_dev_res(OS_CANCELLED);
                }
              else
                {
                  bool ready_to_stop = true;
                  if (in_thread)
                    {
                      if ((!do_close && slot->aborting == UINT8_MAX) ||
                          !os_typed_drain_try_enter_locked(&priv->port_ref))
                        {
                          res = usb_dev_res(OS_BUSY);
                          ready_to_stop = false;
                        }
                      else if (!os_typed_drain_try_enter_locked(&priv->bus_ref))
                        {
                          port_wake = os_typed_drain_leave_locked(&priv->port_ref);
                          res = usb_dev_res(OS_BUSY);
                          ready_to_stop = false;
                        }
                      else
                        {
                          has_port_ref = true;
                          has_bus_ref = true;
                          if (!do_close)
                            {
                              slot->aborting++;
                              inc_aborting = true;
                            }
                          sync_dev = port->dev;
                        }
                    }
                  if (ready_to_stop)
                    {
                      if (do_close)
                        {
                          usb_dev_detach_slot_locked(port, is_in, ep_num,
                                                     !in_thread, &map,
                                                     in_thread ? NULL
                                                               : &has_bus_ref);
                        }
                      else
                        {
                          slot->xfer_active = false;
                          slot->xfer_len = 0u;
                          port->hw->ops->ep_abort(port->hw, ep_addr);
                          if (os_dma_mapping_is_active(&slot->dma) &&
                              (in_thread ||
                               os_typed_drain_try_enter_locked(&priv->bus_ref)))
                            {
                              map = slot->dma;
                              memset(&slot->dma, 0, sizeof(slot->dma));
                              has_bus_ref = true;
                            }
                        }
                      res = OS_RESULT_OK;
                    }
                }
            }
        }
      else if (ph == OS_USB_DEV_PHASE_STOPPING ||
               (ph == OS_USB_DEV_PHASE_RESETTING && priv->ep_teardown_active))
        {
          /* A thread currently inside a serialized UDC upcall (e.g. set_config()
           * rollback) holds priv->bus_ref, which disconnect() is waiting to drain;
           * waiting on ep_stop_waiters here would self-deadlock.
           */
          bool in_upcall = in_thread && priv->upcall_depth > 0u &&
                           priv->upcall_tid == os_typed_thread_self();
          if (in_thread && !in_upcall && priv->ep_teardown_active &&
              os_typed_drain_try_enter_locked(&priv->port_ref))
            {
              while (priv->ep_teardown_active)
                {
                  os_typed_wq_wait_force_locked(&priv->ep_stop_waiters,
                                                &priv->lock, &flags, 0u,
                                                usb_dev_ep_teardown_busy_locked,
                                                0u);
                }
              port_wake = os_typed_drain_leave_locked(&priv->port_ref);
            }
        }
      else if (ph == OS_USB_DEV_PHASE_RESETTING)
        {
          if (port->hw != NULL && port->hw->ops != NULL &&
              slot->hw_open && slot->open_gen == ep_gen &&
              (!check_seq ||
               __atomic_load_n(&slot->halt_seq, __ATOMIC_ACQUIRE) ==
                 expected_halt_seq))
            {
              slot->xfer_active = false;
              slot->xfer_len = 0u;
              port->hw->ops->ep_abort(port->hw, ep_addr);
            }
          if (in_thread && port->dev != NULL &&
              os_typed_drain_try_enter_locked(&priv->port_ref))
            {
              sync_dev = port->dev;
              has_port_ref = true;
            }
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  os_typed_drain_post(port_wake);

  if (sync_dev != NULL)
    {
      (void)os_device_irq_synchronize_all(sync_dev);
    }
  (void)usb_dev_dma_release(&map, false, 0u);
  if (inc_aborting || has_bus_ref || has_port_ref)
    {
      os_typed_waiter *bus_wake = NULL;
      os_typed_waiter *ep_port_wake = NULL;

      flags = spin_lock_irqsave(&priv->lock);
      if (inc_aborting && slot->open_gen == ep_gen && slot->aborting > 0u)
        {
          slot->aborting--;
        }
      if (has_bus_ref)
        {
          bus_wake = os_typed_drain_leave_locked(&priv->bus_ref);
        }
      if (has_port_ref)
        {
          ep_port_wake = os_typed_drain_leave_locked(&priv->port_ref);
        }
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_drain_post(bus_wake);
      os_typed_drain_post(ep_port_wake);
    }
  return res;
}

void os_usb_dev_ep_close(os_usb_dev_port *port,
                         uint8_t ep_addr,
                         uint32_t ep_gen)
{
  (void)usb_dev_ep_stop_one(port, ep_addr, ep_gen, true, false, 0u);
}

void os_usb_dev_ep_abort(os_usb_dev_port *port,
                         uint8_t ep_addr,
                         uint32_t ep_gen)
{
  (void)usb_dev_ep_stop_one(port, ep_addr, ep_gen, false, false, 0u);
}

os_result usb_dev_ep_abort_if_seq(os_usb_dev_port *port,
                                  uint8_t ep_addr,
                                  uint32_t ep_gen,
                                  uint32_t expected_halt_seq)
{
  return usb_dev_ep_stop_one(port, ep_addr, ep_gen, false, true,
                             expected_halt_seq);
}

static os_result usb_dev_ep_submit(os_usb_dev_port *port,
                                   bool is_in,
                                   uint8_t ep_addr,
                                   uint32_t ep_gen,
                                   const uint8_t *tx_buf,
                                   uint8_t *rx_buf,
                                   uint32_t len,
                                   bool check_seq,
                                   uint32_t expected_halt_seq)
{
  usb_dev_sync_priv *priv;
  os_usb_ep_slot *slot;
  uint8_t ep_num = os_usb_ep_num(ep_addr);
#if USB_DEV_HAVE_DMA
  uint32_t snap_gen = 0u;
  uint8_t master_id = 0u;
  uint16_t raw_align = 0u;
#endif
  irqstate_t flags;
  os_result res;

  if (port == NULL || ep_num == 0u || ep_num >= OS_USB_DEV_MAX_ENDPOINTS ||
      os_usb_ep_is_in(ep_addr) != is_in ||
      (len > 0u && (is_in ? (tx_buf == NULL) : (rx_buf == NULL))))
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  if (usb_dev_phase_load_acq(port) == OS_USB_DEV_PHASE_UNINIT)
    {
      return usb_dev_res(OS_UNAVAILABLE);
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (usb_dev_phase_load_rlx(port) == OS_USB_DEV_PHASE_UNINIT)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_res(OS_UNAVAILABLE);
    }
  if (ep_num >= port->config.max_endpoints)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }
  if (!usb_dev_ep_gen_ready_locked(port, is_in, ep_num, ep_gen))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_res(OS_DISCONNECTED);
    }

  slot = usb_dev_ep_slot_ptr(port, is_in, ep_num);
  if (check_seq &&
      (expected_halt_seq == 0u ||
       __atomic_load_n(&slot->halt_seq, __ATOMIC_ACQUIRE) !=
         expected_halt_seq))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_res(OS_UNAVAILABLE);
    }
  if (!port->use_dma || len == 0u)
    {
      if (usb_dev_slot_is_busy_locked(slot))
        {
          res = usb_dev_res(OS_BUSY);
        }
      else if (port->use_dma)
        {
          res = is_in ? port->hw->ops->ep_tx_dma(port->hw, ep_addr, 0u, 0u)
                      : port->hw->ops->ep_rx_dma(port->hw, ep_addr, 0u, 0u);
        }
      else
        {
          res = is_in
                  ? port->hw->ops->ep_tx_irq(port->hw, ep_addr, tx_buf, len)
                  : port->hw->ops->ep_rx_irq(port->hw, ep_addr, rx_buf, len);
        }
      if (res.code == OS_OK)
        {
          slot->xfer_active = true;
          slot->xfer_len = len;
        }
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_norm_res(res);
    }

#if !USB_DEV_HAVE_DMA
  spin_unlock_irqrestore(&priv->lock, flags);
  return usb_dev_res(OS_UNSUPPORTED);
#else
  if (usb_dev_slot_is_busy_locked(slot) ||
      !os_typed_drain_try_enter_locked(&priv->bus_ref))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_res(OS_BUSY);
    }
  snap_gen = slot->open_gen;
  master_id = is_in ? port->config.dma.tx_master_id
                    : port->config.dma.rx_master_id;
  raw_align = is_in ? port->config.dma.tx_align_bytes
                    : port->config.dma.rx_align_bytes;
  spin_unlock_irqrestore(&priv->lock, flags);

  {
    os_dma_mapping map;
    os_dma_mapping_info info;
    os_typed_waiter *ready;
    uint16_t hw_align = raw_align > 1u ? raw_align : 1u;

    memset(&map, 0, sizeof(map));
    memset(&info, 0, sizeof(info));

    if (is_in)
      {
        uint16_t eff_align =
          (((uintptr_t)tx_buf % (uintptr_t)hw_align) == 0u) ? 1u : hw_align;
        res = os_dma_prepare_tx(master_id, tx_buf, len, eff_align, false, &map);
      }
    else
      {
        res = os_dma_prepare_rx(master_id, rx_buf, len, hw_align, false, &map);
      }
    if (res.code == OS_OK)
      {
        res = os_dma_mapping_get_info(&map, &info);
      }
    if (res.code == OS_OK && (info.bus_addr % (uintptr_t)hw_align) != 0u)
      {
        res = usb_dev_res(OS_ALIGNMENT_ERROR);
      }
    if (res.code != OS_OK)
      {
        goto fail_dma;
      }

    flags = spin_lock_irqsave(&priv->lock);
    slot = usb_dev_ep_slot_ptr(port, is_in, ep_num);
    if (!usb_dev_ep_gen_ready_locked(port, is_in, ep_num, snap_gen))
      {
        res = usb_dev_res(OS_DISCONNECTED);
      }
    else if (check_seq &&
             __atomic_load_n(&slot->halt_seq, __ATOMIC_ACQUIRE) !=
               expected_halt_seq)
      {
        res = usb_dev_res(OS_UNAVAILABLE);
      }
    else if (usb_dev_slot_is_busy_locked(slot))
      {
        res = usb_dev_res(OS_BUSY);
      }
    else
      {
        slot->dma = map;
        res = is_in
                ? port->hw->ops->ep_tx_dma(port->hw, ep_addr,
                                           info.bus_addr, len)
                : port->hw->ops->ep_rx_dma(port->hw, ep_addr,
                                           info.bus_addr, len);
        if (res.code == OS_OK)
          {
            slot->xfer_active = true;
            slot->xfer_len = 0u;
            ready = os_typed_drain_leave_locked(&priv->bus_ref);
            spin_unlock_irqrestore(&priv->lock, flags);
            os_typed_drain_post(ready);
            return OS_RESULT_OK;
          }
        memset(&slot->dma, 0, sizeof(slot->dma));
      }
    spin_unlock_irqrestore(&priv->lock, flags);

fail_dma:
    (void)usb_dev_dma_release(&map, false, 0u);
    os_typed_drain_leave(&priv->bus_ref, &priv->lock);
    return usb_dev_norm_res(res);
  }
#endif
}

os_result os_usb_dev_ep_tx(os_usb_dev_port *port,
                           uint8_t ep_in,
                           uint32_t ep_gen,
                           const uint8_t *buf,
                           uint32_t len)
{
  return usb_dev_ep_submit(port, true, ep_in, ep_gen, buf, NULL, len,
                           false, 0u);
}

os_result os_usb_dev_ep_rx(os_usb_dev_port *port,
                           uint8_t ep_out,
                           uint32_t ep_gen,
                           uint8_t *buf,
                           uint32_t max_len)
{
  return usb_dev_ep_submit(port, false, ep_out, ep_gen, NULL, buf, max_len,
                           false, 0u);
}

os_result usb_dev_ep_tx_if_seq(os_usb_dev_port *port,
                               uint8_t ep_in,
                               uint32_t ep_gen,
                               const uint8_t *buf,
                               uint32_t len,
                               uint32_t expected_halt_seq)
{
  return usb_dev_ep_submit(port, true, ep_in, ep_gen, buf, NULL, len,
                           true, expected_halt_seq);
}

os_result usb_dev_ep_rx_if_seq(os_usb_dev_port *port,
                               uint8_t ep_out,
                               uint32_t ep_gen,
                               uint8_t *buf,
                               uint32_t max_len,
                               uint32_t expected_halt_seq)
{
  return usb_dev_ep_submit(port, false, ep_out, ep_gen, NULL, buf, max_len,
                           true, expected_halt_seq);
}

static os_result usb_dev_ep_stall_impl(os_usb_dev_port *port,
                                       uint8_t ep_addr,
                                       uint32_t ep_gen,
                                       bool stall,
                                       bool check_seq,
                                       uint32_t expected_halt_seq)
{
  usb_dev_sync_priv *priv;
  uint8_t ep_num = os_usb_ep_num(ep_addr);
  bool is_in = os_usb_ep_is_in(ep_addr);
  irqstate_t flags;
  os_result res;

  if (port == NULL || ep_num == 0u || ep_num >= OS_USB_DEV_MAX_ENDPOINTS)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  if (usb_dev_phase_load_acq(port) == OS_USB_DEV_PHASE_UNINIT)
    {
      return usb_dev_res(OS_UNAVAILABLE);
    }

  if (check_seq && expected_halt_seq == 0u)
    {
      return usb_dev_res(OS_CANCELLED);
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (usb_dev_phase_load_rlx(port) == OS_USB_DEV_PHASE_UNINIT)
    {
      res = usb_dev_res(OS_UNAVAILABLE);
    }
  else if (ep_num >= port->config.max_endpoints)
    {
      res = usb_dev_res(OS_INVALID_ARGUMENT);
    }
  else if (!usb_dev_ep_gen_ready_locked(port, is_in, ep_num, ep_gen))
    {
      res = usb_dev_res(OS_DISCONNECTED);
    }
  else
    {
      const os_usb_ep_slot *slot = usb_dev_ep_slot_ptr(port, is_in, ep_num);
      if (check_seq &&
          __atomic_load_n(&slot->halt_seq, __ATOMIC_ACQUIRE) !=
            expected_halt_seq)
        {
          res = usb_dev_res(OS_CANCELLED);
        }
      else
        {
          res = port->hw->ops->ep_stall(port->hw, ep_addr, stall);
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  return usb_dev_norm_res(res);
}

os_result os_usb_dev_ep_stall(os_usb_dev_port *port,
                              uint8_t ep_addr,
                              uint32_t ep_gen,
                              bool stall)
{
  return usb_dev_ep_stall_impl(port, ep_addr, ep_gen, stall, false, 0u);
}

os_result usb_dev_ep_set_stall_if_seq(os_usb_dev_port *port,
                                      uint8_t ep_addr,
                                      uint32_t ep_gen,
                                      uint32_t expected_halt_seq)
{
  return usb_dev_ep_stall_impl(port, ep_addr, ep_gen, true,
                               true, expected_halt_seq);
}

os_result usb_dev_ep_feature_halt_ep0(
  os_usb_dev_port *port,
  uint8_t ep_addr,
  bool set,
  os_usb_function **out_owner,
  void (**out_clear_cb)(os_usb_function *fn, uint8_t ep_addr))
{
  usb_dev_sync_priv *priv;
  uint8_t ep_num = os_usb_ep_num(ep_addr);
  bool is_in = os_usb_ep_is_in(ep_addr);
  irqstate_t flags;
  os_result res;

  *out_owner = NULL;
  *out_clear_cb = NULL;
  if (port == NULL || ep_num == 0u || ep_num >= OS_USB_DEV_MAX_ENDPOINTS)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  if (usb_dev_phase_load_acq(port) == OS_USB_DEV_PHASE_UNINIT)
    {
      return usb_dev_res(OS_UNAVAILABLE);
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (ep_num >= port->config.max_endpoints)
    {
      res = usb_dev_res(OS_INVALID_ARGUMENT);
    }
  else if (!usb_dev_ep_ready_locked(port, is_in, ep_num))
    {
      res = usb_dev_res(OS_UNAVAILABLE);
    }
  else
    {
      os_usb_ep_slot *slot = usb_dev_ep_slot_ptr(port, is_in, ep_num);
      res = port->hw->ops->ep_stall(port->hw, ep_addr, set);
      if (res.code == OS_OK && !set)
        {
          usb_dev_ep_bump_slot_halt_seq(slot);
          if (usb_dev_is_connected_locked(port) &&
              slot->hw_open && slot->owner != NULL &&
              slot->owner->parent == port && slot->owner->ops != NULL)
            {
              *out_owner = slot->owner;
              *out_clear_cb = slot->owner->ops->on_ep_clear_halt;
            }
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  return usb_dev_norm_res(res);
}

static void usb_dev_on_ep_done(os_usb_dev_port *port,
                               bool is_in,
                               uint8_t ep_addr,
                               uint32_t xferred)
{
  usb_dev_sync_priv *priv;
  uint8_t ep_num = os_usb_ep_num(ep_addr);
  os_dma_mapping map;
  os_usb_function *fn = NULL;
  void (*cb)(os_usb_function *, uint8_t, uint32_t, uint32_t, os_result) = NULL;
  os_result rel_res;
  os_result status;
  uint32_t snap_gen = 0u;
  uint32_t snap_xfer_len = 0u;
  uint32_t max_len;
  bool use_dma = false;
  bool had_map;
  irqstate_t flags;

  if (ep_num >= OS_USB_DEV_MAX_ENDPOINTS || !usb_dev_bus_enter(port))
    {
      return;
    }

  priv = usb_dev_priv(port);
  if (ep_num == 0u)
    {
      if (is_in)
        {
          if (usb_dev_is_connected(port))
            {
              usb_ep0_on_in_done(port, xferred);
            }
          goto out_leave;
        }
      else
        {
          os_usb_ep0_stage stage = OS_USB_EP0_IDLE;
          uint32_t rx_off = 0u;
          uint32_t cap = 0u;
          bool active;

          flags = spin_lock_irqsave(&priv->lock);
          active = usb_dev_is_connected_locked(port);
          if (active)
            {
              port->ep0_setup_armed = false;
              stage = port->ep0_stage;
              rx_off = port->ep0_out_received;
              use_dma = port->use_dma;
              cap = port->config.ep0_buf_bytes;
            }
          spin_unlock_irqrestore(&priv->lock, flags);
          if (!active)
            {
              goto out_leave;
            }

          if (use_dma && stage == OS_USB_EP0_DATA_OUT && xferred > 0u)
            {
              uint32_t inv_len =
                (xferred < OS_USB_EP0_MPS && rx_off <= cap &&
                 OS_USB_EP0_MPS <= cap - rx_off)
                  ? OS_USB_EP0_MPS : xferred;
              if (usb_dev_ep0_invalidate_rx_chunk(port, rx_off, inv_len).code !=
                  OS_OK)
                {
                  usb_ep0_stall(port);
                  goto out_leave;
                }
            }
          if (usb_dev_is_connected(port))
            {
              usb_ep0_on_out_done(port, xferred);
            }
          goto out_leave;
        }
    }

  memset(&map, 0, sizeof(map));
  flags = spin_lock_irqsave(&priv->lock);
  if (usb_dev_phase_load_rlx(port) == OS_USB_DEV_PHASE_UNINIT ||
      ep_num >= port->config.max_endpoints)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      goto out_leave;
    }
  {
    os_usb_ep_slot *slot = usb_dev_ep_slot_ptr(port, is_in, ep_num);
    if (!slot->xfer_active || slot->aborting != 0u)
      {
        spin_unlock_irqrestore(&priv->lock, flags);
        goto out_leave;
      }
    slot->xfer_active = false;
    use_dma = port->use_dma;
    snap_gen = slot->open_gen;
    snap_xfer_len = slot->xfer_len;
    slot->xfer_len = 0u;
    map = slot->dma;
    memset(&slot->dma, 0, sizeof(slot->dma));
  }
  spin_unlock_irqrestore(&priv->lock, flags);

  had_map = use_dma && os_dma_mapping_is_active(&map);
  max_len = had_map ? map.length : snap_xfer_len;
  rel_res = usb_dev_dma_release(&map, xferred <= max_len, xferred);
  status = (xferred > max_len) ? usb_dev_res(OS_IO_ERROR) : rel_res;
  if (status.code != OS_OK)
    {
      xferred = 0u;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (usb_dev_phase_load_rlx(port) != OS_USB_DEV_PHASE_UNINIT &&
      ep_num < port->config.max_endpoints)
    {
      os_usb_ep_slot *slot = usb_dev_ep_slot_ptr(port, is_in, ep_num);
      if (slot->open_gen == snap_gen && slot->aborting == 0u)
        {
          if (status.code != OS_OK)
            {
              usb_dev_sat_inc_ep_error_locked(port);
            }
          if (usb_dev_is_connected_locked(port) &&
              slot->hw_open &&
              slot->owner != NULL && slot->owner->parent == port &&
              slot->owner->ops != NULL)
            {
              fn = slot->owner;
              cb = is_in ? fn->ops->on_ep_in_done : fn->ops->on_ep_out_done;
            }
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (cb != NULL)
    {
      cb(fn, ep_addr, snap_gen, xferred, status);
    }

out_leave:
  usb_dev_bus_leave(port);
}

void os_usb_udc_on_ep_in_done(os_usb_dev_port *port,
                              uint8_t ep_in,
                              uint32_t xferred)
{
  usb_dev_on_ep_done(port, true, ep_in, xferred);
}

void os_usb_udc_on_ep_out_done(os_usb_dev_port *port,
                               uint8_t ep_out,
                               uint32_t xferred)
{
  usb_dev_on_ep_done(port, false, ep_out, xferred);
}
