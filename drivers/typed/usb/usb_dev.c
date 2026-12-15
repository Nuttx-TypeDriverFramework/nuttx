#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/usb/usb_internal.h>

#include <nuttx/typed/platform.h>
#include <string.h>

_Static_assert(sizeof(os_usb_dev) == 4u,
               "os_usb_dev handle must be 4 bytes");
_Static_assert(offsetof(usb_dev_sync_priv, sync) == 0u,
               "usb_dev_sync_priv.sync must start at offset 0");
_Static_assert(sizeof(usb_dev_sync_priv) <=
                 sizeof(((struct os_usb_dev_port *)0)->sync_storage),
               "os_usb_dev_port.sync_storage too small for usb_dev_sync_priv");
_Static_assert(_Alignof(usb_dev_sync_priv) <= _Alignof(uint64_t),
               "os_usb_dev_port.sync_storage alignment mismatch");
_Static_assert(OS_USB_DEV_MAX_SERIAL_LEN <= 126u,
               "OS_USB_DEV_MAX_SERIAL_LEN must fit USB string bLength (<= 254)");

typedef struct usb_dev_reg_ctx
{
  os_typed_cb_ctx                   base;
  const os_device_desc             *dev;
  os_usb_udc_backend               *hw;
  const os_usb_dev_family_config_t *cfg;
} usb_dev_reg_ctx;

static os_typed_registry g_usb_dev_registry = OS_TYPED_REGISTRY_INIT;

/* =========================================================================
 * Gate 6 DTB Configuration Validation
 * ========================================================================= */

static bool validate_config_desc(const os_dtb_bytes *d)
{
  return d != NULL && d->data != NULL && d->len >= OS_USB_CFG_DESC_LEN &&
         d->data[OS_USB_DESC_OFF_LENGTH] == OS_USB_CFG_DESC_LEN &&
         d->data[OS_USB_DESC_OFF_TYPE] == OS_USB_DESC_CONFIGURATION &&
         (uint32_t)os_usb_get_le16(&d->data[OS_USB_CFG_DESC_OFF_TOTLEN]) ==
           d->len;
}

static bool validate_dev_qualifier(const os_dtb_bytes *d)
{
  return d != NULL && d->data != NULL && d->len == OS_USB_DEV_QUAL_DESC_LEN &&
         d->data[OS_USB_DESC_OFF_LENGTH] == OS_USB_DEV_QUAL_DESC_LEN &&
         d->data[OS_USB_DESC_OFF_TYPE] == OS_USB_DESC_DEVICE_QUALIFIER;
}

static bool validate_string_table(const os_dtb_bytes *table, uint8_t i_serial)
{
  uint32_t off = 0u;
  uint32_t count = 0u;

  if (table == NULL || table->data == NULL || table->len < 4u)
    {
      return false;
    }
  while (off < table->len)
    {
      uint8_t b_len;
      if (off + 2u > table->len)
        {
          return false;
        }
      b_len = table->data[off + OS_USB_DESC_OFF_LENGTH];
      if (b_len < 2u || (b_len & 1u) != 0u ||
          table->data[off + OS_USB_DESC_OFF_TYPE] != OS_USB_DESC_STRING ||
          off + (uint32_t)b_len > table->len)
        {
          return false;
        }
      off += (uint32_t)b_len;
      count++;
    }
  return count > 0u && (i_serial == 0u || (uint32_t)i_serial < count);
}

static os_result validate_family_config(const os_usb_dev_family_config_t *cfg,
                                        const os_usb_udc_backend *hw)
{
  const os_usb_udc_backend_ops *ops = hw != NULL ? hw->ops : NULL;
  uint32_t dma_align;
  bool use_dma;

  if (cfg == NULL || ops == NULL ||
      ops->start == NULL || ops->stop == NULL ||
      ops->set_address == NULL || ops->ep0_arm_setup == NULL ||
      ops->ep_open == NULL || ops->ep_close == NULL ||
      ops->ep_stall == NULL || ops->ep_is_stalled == NULL ||
      ops->ep_abort == NULL ||
      cfg->dma.tx_mode != cfg->dma.rx_mode ||
      (cfg->dma.tx_mode != OS_TRANSPORT_IRQ &&
       cfg->dma.tx_mode != OS_TRANSPORT_DMA) ||
      !os_typed_is_pow2_or_zero_u16(cfg->dma.tx_align_bytes) ||
      !os_typed_is_pow2_or_zero_u16(cfg->dma.rx_align_bytes) ||
      cfg->max_endpoints < 2u ||
      cfg->max_endpoints > OS_USB_DEV_MAX_ENDPOINTS)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  if (cfg->dma.allow_bounce)
    {
      return usb_dev_res(OS_CONFIG_CONFLICT);
    }

  dma_align = os_typed_dma_align_bytes();
  dma_align = dma_align > 0u ? dma_align : 1u;
  if (cfg->ep0_buf == NULL || cfg->ep0_buf_bytes < OS_USB_EP0_MPS ||
      ((uintptr_t)cfg->ep0_buf % dma_align) != 0u ||
      (cfg->ep0_buf_bytes % dma_align) != 0u ||
      (cfg->ep0_buf_bytes % OS_USB_EP0_MPS) != 0u ||
      (uintptr_t)cfg->ep0_buf >
        UINTPTR_MAX - (uintptr_t)(cfg->ep0_buf_bytes - 1u))
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  use_dma = (cfg->dma.tx_mode == OS_TRANSPORT_DMA);
  if (use_dma)
    {
#if !USB_DEV_HAVE_DMA
      return usb_dev_res(OS_UNSUPPORTED);
#else
      uint32_t setup_slots =
        hw->min_setup_slots > 0u ? (uint32_t)hw->min_setup_slots : 1u;
      uint32_t b2b_min = setup_slots * OS_USB_SETUP_PKT_BYTES;
      uint32_t min_setup = dma_align > b2b_min ? dma_align : b2b_min;

      if (ops->ep_tx_dma == NULL || ops->ep_rx_dma == NULL ||
          cfg->setup_dma_buf == NULL || cfg->setup_dma_buf_bytes < min_setup ||
          ((uintptr_t)cfg->setup_dma_buf % dma_align) != 0u ||
          (cfg->setup_dma_buf_bytes % dma_align) != 0u ||
          os_typed_spans_overlap((uintptr_t)cfg->setup_dma_buf,
                                 (size_t)cfg->setup_dma_buf_bytes,
                                 (uintptr_t)cfg->ep0_buf,
                                 (size_t)cfg->ep0_buf_bytes))
        {
          return usb_dev_res(OS_INVALID_ARGUMENT);
        }
#endif
    }
  else if (ops->ep_tx_irq == NULL || ops->ep_rx_irq == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  if (cfg->device_desc.data == NULL ||
      cfg->device_desc.len != OS_USB_DEV_DESC_LEN ||
      cfg->device_desc.data[OS_USB_DESC_OFF_LENGTH] != OS_USB_DEV_DESC_LEN ||
      cfg->device_desc.data[OS_USB_DESC_OFF_TYPE] != OS_USB_DESC_DEVICE ||
      cfg->device_desc.data[7] != OS_USB_EP0_MPS ||
      !validate_config_desc(&cfg->fs_config_desc) ||
      cfg->fs_config_desc.data[5] == 0u)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  if (cfg->hs_capable
        ? (!validate_config_desc(&cfg->hs_config_desc) ||
           !validate_dev_qualifier(&cfg->device_qualifier_desc))
        : ((cfg->hs_config_desc.len != 0u &&
            !validate_config_desc(&cfg->hs_config_desc)) ||
           (cfg->device_qualifier_desc.len != 0u &&
            !validate_dev_qualifier(&cfg->device_qualifier_desc))))
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  if ((cfg->hs_capable || cfg->hs_config_desc.len != 0u) &&
      cfg->hs_config_desc.data[5] != cfg->fs_config_desc.data[5])
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  if (cfg->bos_desc.len != 0u &&
      (cfg->bos_desc.data == NULL ||
       cfg->bos_desc.len < OS_USB_BOS_DESC_HDR_LEN ||
       cfg->bos_desc.data[OS_USB_DESC_OFF_LENGTH] != OS_USB_BOS_DESC_HDR_LEN ||
       cfg->bos_desc.data[OS_USB_DESC_OFF_TYPE] != OS_USB_DESC_BOS ||
       (uint32_t)os_usb_get_le16(&cfg->bos_desc.data[2]) != cfg->bos_desc.len))
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  if (cfg->msos20_desc.len != 0u &&
      (cfg->msos20_desc.data == NULL || cfg->msos20_desc.len < 10u ||
       cfg->msos20_vendor_code == 0u ||
       os_usb_get_le16(&cfg->msos20_desc.data[0]) != 10u ||
       os_usb_get_le16(&cfg->msos20_desc.data[2]) !=
         OS_USB_MSOS20_SET_HEADER_DESC ||
       (uint32_t)os_usb_get_le16(&cfg->msos20_desc.data[8]) !=
         cfg->msos20_desc.len))
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  return validate_string_table(
           &cfg->string_table,
           cfg->device_desc.data[OS_USB_DEV_DESC_OFF_ISERIAL])
           ? OS_RESULT_OK
           : usb_dev_res(OS_INVALID_ARGUMENT);
}

/* =========================================================================
 * Port Lookup, Reference Acquisition & State Snapshot Helpers
 * ========================================================================= */

static inline bool phase_is_live(os_usb_dev_phase ph)
{
  return ph != OS_USB_DEV_PHASE_UNINIT && ph != OS_USB_DEV_PHASE_RESETTING;
}

os_usb_dev_port *os_usb_dev_port_from_device(const os_device_desc *dev)
{
  os_usb_dev_instance *inst;

  if (dev == NULL || dev->family != OS_FAMILY_USB_DEV || dev->runtime == NULL)
    {
      return NULL;
    }
  inst = (os_usb_dev_instance *)(uintptr_t)dev->runtime;
  return phase_is_live(usb_dev_phase_load_acq(&inst->port)) ? &inst->port
                                                            : NULL;
}

static os_result usb_dev_resolve_port(const struct os_device_desc *dev,
                                      const os_usb_dev_alias *alias,
                                      const char *path,
                                      bool allow_isr,
                                      bool allow_resetting,
                                      os_usb_dev_port **out_port)
{
  const os_device_desc *resolved = dev;
  os_usb_dev_port *port;
  usb_dev_sync_priv *priv;
  os_usb_dev_phase ph;
  os_result res;
  irqstate_t flags;
  bool ok;

  *out_port = NULL;
  if (!allow_isr && os_typed_in_bad_thread_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }

  if (resolved == NULL)
    {
      if (alias != NULL)
        {
          if (alias->name == NULL || alias->name[0] == '\0')
            {
              return usb_dev_res(OS_INVALID_ARGUMENT);
            }
          res = os_platform_resolve_alias(alias->name, alias->optional,
                                          OS_FAMILY_USB_DEV, &resolved);
        }
      else if (path != NULL)
        {
          res = os_platform_resolve_path(path, OS_FAMILY_USB_DEV, &resolved);
        }
      else
        {
          return usb_dev_res(OS_INVALID_ARGUMENT);
        }
      if (res.code != OS_OK)
        {
          return usb_dev_norm_res(res);
        }
    }

  if (resolved == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }
  if (resolved->family != OS_FAMILY_USB_DEV)
    {
      return usb_dev_res(OS_TYPE_MISMATCH);
    }
  if (os_device_state_load_acq(resolved) != OS_DEVICE_STATE_READY ||
      resolved->runtime == NULL)
    {
      return usb_dev_res(OS_UNAVAILABLE);
    }

  port = &((os_usb_dev_instance *)(uintptr_t)resolved->runtime)->port;
  ph = usb_dev_phase_load_acq(port);
  if (ph == OS_USB_DEV_PHASE_UNINIT)
    {
      return usb_dev_res(OS_UNAVAILABLE);
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  ph = usb_dev_phase_load_rlx(port);
  ok = ph != OS_USB_DEV_PHASE_UNINIT &&
       (allow_resetting ||
        (ph != OS_USB_DEV_PHASE_RESETTING && port->hw != NULL &&
         port->dev == resolved));
  spin_unlock_irqrestore(&priv->lock, flags);
  if (!ok)
    {
      return usb_dev_res(OS_UNAVAILABLE);
    }

  *out_port = port;
  return OS_RESULT_OK;
}

static os_result usb_dev_acquire_handle_port(os_usb_dev handle,
                                             bool allow_isr,
                                             os_usb_dev_port **out_port)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_typed_reg_node *node;
  os_usb_dev_port *port;
  usb_dev_sync_priv *priv;
  os_result res = OS_RESULT_OK;
  irqstate_t rflags;
  irqstate_t flags;

  *out_port = NULL;
  if (!allow_isr && os_typed_in_bad_thread_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }
  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return usb_dev_res(OS_NOT_FOUND);
    }

  rflags = spin_lock_irqsave(&g_usb_dev_registry.lock);
  node = os_typed_reg_find_locked(&g_usb_dev_registry, slot);
  if (node == NULL)
    {
      spin_unlock_irqrestore(&g_usb_dev_registry.lock, rflags);
      return usb_dev_res(OS_NOT_FOUND);
    }
  priv = OS_CONTAINER_OF(node, usb_dev_sync_priv, sync.reg_node);
  port = usb_dev_port_from_priv(priv);
  if (!phase_is_live(usb_dev_phase_load_acq(port)))
    {
      spin_unlock_irqrestore(&g_usb_dev_registry.lock, rflags);
      return usb_dev_res(OS_NOT_FOUND);
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (!phase_is_live(usb_dev_phase_load_rlx(port)) ||
      port->hw == NULL || port->dev == NULL ||
      os_device_state_load_acq(port->dev) != OS_DEVICE_STATE_READY)
    {
      res = usb_dev_res(OS_NOT_FOUND);
    }
  else if (!os_typed_drain_try_enter_locked(&priv->port_ref))
    {
      res = usb_dev_res(OS_BUSY);
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_usb_dev_registry.lock, rflags);

  if (res.code == OS_OK)
    {
      *out_port = port;
    }
  return res;
}

static os_result usb_dev_acquire_handle_op(os_usb_dev handle,
                                           bool allow_isr,
                                           os_usb_dev_port **out_port)
{
  os_usb_dev_port *port = NULL;
  usb_dev_sync_priv *priv;
  os_result res = usb_dev_acquire_handle_port(handle, allow_isr, &port);

  if (res.code != OS_OK)
    {
      return res;
    }
  priv = usb_dev_priv(port);
  res = os_typed_session_acquire_op(&priv->sync.session, handle.v,
                                    OS_DOMAIN_USB, allow_isr, NULL);
  if (res.code != OS_OK)
    {
      os_typed_drain_leave(&priv->port_ref, &priv->lock);
      return res;
    }
  *out_port = port;
  return OS_RESULT_OK;
}

static void usb_dev_release_handle_op(os_usb_dev_port *port)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);

  os_typed_session_release_op(&priv->sync.session);
  os_typed_drain_leave(&priv->port_ref, &priv->lock);
}

static void usb_dev_end_ctrl_op(os_usb_dev_port *port)
{
  os_typed_pi_lock_release(&usb_dev_priv(port)->lifecycle_lock);
  usb_dev_release_handle_op(port);
}

static os_result usb_dev_begin_ctrl_op(os_usb_dev handle,
                                       os_usb_dev_port **out_port)
{
  os_usb_dev_port *port = NULL;
  usb_dev_sync_priv *priv;
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_result res;
  irqstate_t flags;
  bool valid;

  *out_port = NULL;
  res = usb_dev_acquire_handle_op(handle, false, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = usb_dev_priv(port);
  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                 OS_DEADLINE_INFINITE, OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      usb_dev_release_handle_op(port);
      return usb_dev_norm_res(res);
    }

  valid = os_handle_unpack(handle.v, &slot, &gen);
  if (valid)
    {
      flags = spin_lock_irqsave(&priv->lock);
      valid = phase_is_live(usb_dev_phase_load_rlx(port));
      spin_unlock_irqrestore(&priv->lock, flags);
    }
  if (valid)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      valid = os_typed_session_accepts_user_io_locked(&priv->sync.session) &&
              priv->sync.session.slot == slot &&
              priv->sync.session.generation == gen;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }
  if (!valid)
    {
      usb_dev_end_ctrl_op(port);
      return usb_dev_res(OS_NOT_FOUND);
    }

  *out_port = port;
  return OS_RESULT_OK;
}

static bool usb_dev_enter_port_ref_force_locked(os_usb_dev_port *port,
                                                irqstate_t *flags_io,
                                                os_usb_dev_phase *out_phase)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);

  for (;;)
    {
      os_usb_dev_phase ph = usb_dev_phase_load_rlx(port);
      if (out_phase != NULL)
        {
          *out_phase = ph;
        }
      if (ph == OS_USB_DEV_PHASE_UNINIT)
        {
          return false;
        }
      if (os_typed_drain_try_enter_locked(&priv->port_ref))
        {
          return true;
        }
      spin_unlock_irqrestore(&priv->lock, *flags_io);
      os_typed_force_wait_backoff();
      *flags_io = spin_lock_irqsave(&priv->lock);
    }
}

static void fill_state_info_locked(const os_usb_dev_port *port,
                                   os_usb_dev_state_info *out)
{
  out->state = usb_dev_state_load_acq(port);
  out->speed = usb_dev_speed_load_acq(port);
  out->soft_connected = usb_dev_is_connected_locked(port);
  out->configuration = port->configuration;
  out->function_count = port->function_count;
  out->event_seq = port->event_seq;
  out->reset_count = port->reset_count;
  out->ep0_setup_count = port->ep0_setup_count;
  out->ep0_stall_count = port->ep0_stall_count;
  out->ep_error_count = port->ep_error_count;
}

static uint32_t usb_dev_steady_events_locked(const os_usb_dev_port *port)
{
  os_usb_device_state st;

  if (!usb_dev_is_connected_locked(port))
    {
      return OS_USB_DEV_EV_DISCONNECTED;
    }
  st = usb_dev_state_load_acq(port);
  if (st == OS_USB_STATE_DETACHED)
    {
      return OS_USB_DEV_EV_DISCONNECTED;
    }
  return OS_USB_DEV_EV_CONNECTED |
         (st == OS_USB_STATE_CONFIGURED ? OS_USB_DEV_EV_CONFIGURED : 0u) |
         (st == OS_USB_STATE_SUSPENDED ? OS_USB_DEV_EV_SUSPENDED : 0u);
}

/* =========================================================================
 * Persistent EP0/SETUP DMA & Internal Port Helpers
 * ========================================================================= */

os_result usb_dev_dma_release(os_dma_mapping *map,
                              bool complete,
                              uint32_t valid_bytes)
{
#if USB_DEV_HAVE_DMA
  os_result first_err = OS_RESULT_OK;

  if (os_dma_mapping_is_active(map))
    {
      os_result r;
      if (complete)
        {
          r = os_dma_mapping_complete(map, valid_bytes, true);
          if (r.code != OS_OK)
            {
              first_err = usb_dev_norm_res(r);
            }
        }
      r = os_dma_mapping_release(map);
      if (first_err.code == OS_OK && r.code != OS_OK)
        {
          first_err = usb_dev_norm_res(r);
        }
    }
  return first_err;
#else
  (void)complete;
  (void)valid_bytes;
  if (map != NULL)
    {
      *map = OS_DMA_MAPPING_NONE;
    }
  return OS_RESULT_OK;
#endif
}

bool usb_dev_bus_enter(os_usb_dev_port *port)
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
  if (ok && !os_typed_in_bad_thread_context())
    {
      uintptr_t self = os_typed_thread_self();
      if (priv->upcall_depth == 0u)
        {
          priv->upcall_tid = self;
          priv->upcall_depth = 1u;
        }
      else if (priv->upcall_tid == self && priv->upcall_depth < UINT16_MAX)
        {
          priv->upcall_depth++;
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  return ok;
}

void usb_dev_bus_leave(os_usb_dev_port *port)
{
  usb_dev_sync_priv *priv;
  os_typed_waiter *ready;
  irqstate_t flags;

  if (port == NULL)
    {
      return;
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (!os_typed_in_bad_thread_context() &&
      priv->upcall_depth > 0u &&
      priv->upcall_tid == os_typed_thread_self())
    {
      priv->upcall_depth--;
      if (priv->upcall_depth == 0u)
        {
          priv->upcall_tid = 0u;
        }
    }
  ready = os_typed_drain_leave_locked(&priv->bus_ref);
  spin_unlock_irqrestore(&priv->lock, flags);
  os_typed_drain_post(ready);
}

bool usb_dev_ep_ready_locked(const os_usb_dev_port *port,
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

void usb_dev_ep0_abort_locked(os_usb_dev_port *port,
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

os_result usb_dev_dma_sync(uintptr_t cpu_addr, size_t len, os_dma_sync_op op)
{
#if USB_DEV_HAVE_DMA
  return usb_dev_norm_res(os_dma_sync_range(cpu_addr, len, op));
#else
  (void)cpu_addr;
  (void)len;
  (void)op;
  return usb_dev_res(OS_UNSUPPORTED);
#endif
}

static os_result usb_dev_bind_ep0_dma(os_usb_dev_port *port)
{
#if !USB_DEV_HAVE_DMA
  return port->use_dma ? usb_dev_res(OS_UNSUPPORTED) : OS_RESULT_OK;
#else
  const os_usb_dev_family_config_t *cfg = &port->config;
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  uint16_t tx_align = cfg->dma.tx_align_bytes > 1u
                        ? cfg->dma.tx_align_bytes : 1u;
  uint16_t rx_align = cfg->dma.rx_align_bytes > 1u
                        ? cfg->dma.rx_align_bytes : 1u;
  os_dma_mapping tx_probe = OS_DMA_MAPPING_NONE;
  os_dma_mapping setup_map = OS_DMA_MAPPING_NONE;
  os_dma_mapping ep0_map = OS_DMA_MAPPING_NONE;
  os_dma_mapping_info tx_info;
  os_dma_mapping_info setup_info;
  os_dma_mapping_info ep0_info;
  irqstate_t flags;
  os_result res;

  memset(&tx_info, 0, sizeof(tx_info));
  memset(&setup_info, 0, sizeof(setup_info));
  memset(&ep0_info, 0, sizeof(ep0_info));

  if (!port->use_dma)
    {
      return OS_RESULT_OK;
    }

  /* 1. TX probe FIRST: validates tx_master_id (incl. 0), READ access,
   *    tx_align, WB clean op, and executes CLEAN. Kept active until ep0_map
   *    succeeds so g_os_dma_active_mappings never transiently drops to 0.
   */
  res = os_dma_prepare_tx(cfg->dma.tx_master_id, cfg->ep0_buf,
                          cfg->ep0_buf_bytes, tx_align, false, &tx_probe);
  if (res.code != OS_OK)
    {
      return usb_dev_norm_res(res);
    }
  res = os_dma_mapping_get_info(&tx_probe, &tx_info);
  if (res.code == OS_OK && (tx_info.bus_addr % (uintptr_t)tx_align) != 0u)
    {
      res = usb_dev_res(OS_ALIGNMENT_ERROR);
    }

  /* 2. Persistent setup_dma_buf RX mapping (INVALIDATE) */
  if (res.code == OS_OK)
    {
      res = os_dma_prepare_rx(cfg->dma.rx_master_id, cfg->setup_dma_buf,
                              cfg->setup_dma_buf_bytes, rx_align, false,
                              &setup_map);
    }
  if (res.code == OS_OK)
    {
      res = os_dma_mapping_get_info(&setup_map, &setup_info);
    }

  /* 3. Persistent ep0_buf RX mapping SECOND (CLEAN -> INVALIDATE order) */
  if (res.code == OS_OK)
    {
      res = os_dma_prepare_rx(cfg->dma.rx_master_id, cfg->ep0_buf,
                              cfg->ep0_buf_bytes, rx_align, false, &ep0_map);
    }
  if (res.code == OS_OK)
    {
      res = os_dma_mapping_get_info(&ep0_map, &ep0_info);
    }

  /* 4. Reject sentinel 0 bus address, check shared EP0 alias & non-overlap */
  if (res.code == OS_OK &&
      (setup_info.bus_addr == 0u || ep0_info.bus_addr == 0u ||
       tx_info.bus_addr != ep0_info.bus_addr ||
       os_typed_spans_overlap(setup_info.bus_addr,
                              (size_t)cfg->setup_dma_buf_bytes,
                              ep0_info.bus_addr,
                              (size_t)cfg->ep0_buf_bytes)))
    {
      res = usb_dev_res(OS_CONFIG_CONFLICT);
    }
  if (res.code != OS_OK)
    {
      usb_dev_dma_release(&ep0_map, false, 0u);
      usb_dev_dma_release(&setup_map, false, 0u);
      usb_dev_dma_release(&tx_probe, false, 0u);
      return usb_dev_norm_res(res);
    }

  (void)os_dma_mapping_release(&tx_probe);
  flags = spin_lock_irqsave(&priv->lock);
  port->setup_dma_map = setup_map;
  port->ep0_dma_map = ep0_map;
  port->setup_dma_addr = setup_info.bus_addr;
  port->ep0_dma_addr = ep0_info.bus_addr;
  spin_unlock_irqrestore(&priv->lock, flags);
  return OS_RESULT_OK;
#endif
}

static void usb_dev_unbind_ep0_dma(os_usb_dev_port *port)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  os_dma_mapping ep0_map;
  os_dma_mapping setup_map;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  ep0_map = port->ep0_dma_map;
  setup_map = port->setup_dma_map;
  port->ep0_dma_map = OS_DMA_MAPPING_NONE;
  port->setup_dma_map = OS_DMA_MAPPING_NONE;
  port->ep0_dma_addr = 0u;
  port->setup_dma_addr = 0u;
  spin_unlock_irqrestore(&priv->lock, flags);

  usb_dev_dma_release(&ep0_map, false, 0u);
  usb_dev_dma_release(&setup_map, false, 0u);
}

os_result usb_dev_ep0_invalidate_rx_chunk(const os_usb_dev_port *port,
                                          uint32_t off,
                                          uint32_t len)
{
#if !USB_DEV_HAVE_DMA
  (void)port;
  (void)off;
  (void)len;
  return usb_dev_res(OS_UNSUPPORTED);
#else
  uint32_t cap = port->config.ep0_buf_bytes;
  uint32_t line = os_dma_cache_line_bytes();
  uint32_t start;
  uint32_t end;

  if (len == 0u)
    {
      return OS_RESULT_OK;
    }
  if (off >= cap || len > cap - off)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  start = off;
  end = off + len;
  if (line > 1u && (line & (line - 1u)) == 0u)
    {
      start &= ~(line - 1u);
      end = (end > UINT32_MAX - (line - 1u))
              ? cap : ((end + (line - 1u)) & ~(line - 1u));
    }
  if (end > cap)
    {
      end = cap;
    }

  return usb_dev_dma_sync((uintptr_t)(port->config.ep0_buf + start),
                          (size_t)(end - start), OS_DMA_SYNC_INVALIDATE);
#endif
}

static bool reset_rearm_allowed_locked(const os_usb_dev_port *port,
                                       bool check_reset,
                                       uint32_t expected_gen)
{
  if (!usb_dev_is_connected_locked(port))
    {
      return false;
    }
  return !check_reset ||
         (usb_dev_state_load_acq(port) == OS_USB_STATE_DEFAULT &&
          port->ep0_stage == OS_USB_EP0_IDLE &&
          !port->ep0_setup_armed &&
          port->ep0_gen == expected_gen);
}

static os_result usb_dev_arm_setup_impl(os_usb_dev_port *port,
                                        bool check_reset,
                                        uint32_t expected_gen)
{
  usb_dev_sync_priv *priv;
  irqstate_t flags;
  os_result res;
  bool ok;

  if (port == NULL || port->hw == NULL || port->hw->ops == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  ok = reset_rearm_allowed_locked(port, check_reset, expected_gen);
  spin_unlock_irqrestore(&priv->lock, flags);
  if (!ok)
    {
      return usb_dev_res(OS_UNAVAILABLE);
    }

  if (port->use_dma)
    {
      res = usb_dev_dma_sync((uintptr_t)port->config.setup_dma_buf,
                             (size_t)port->config.setup_dma_buf_bytes,
                             OS_DMA_SYNC_INVALIDATE);
      if (res.code != OS_OK)
        {
          return res;
        }
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (!reset_rearm_allowed_locked(port, check_reset, expected_gen))
    {
      res = usb_dev_res(OS_UNAVAILABLE);
    }
  else
    {
      res = port->hw->ops->ep0_arm_setup(
              port->hw, port->use_dma ? port->setup_dma_addr : 0u);
      if (res.code == OS_OK)
        {
          port->ep0_setup_armed = true;
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  return usb_dev_norm_res(res);
}

os_result usb_dev_arm_setup(os_usb_dev_port *port)
{
  return usb_dev_arm_setup_impl(port, false, 0u);
}

os_result usb_dev_ep0_tx(os_usb_dev_port *port,
                         const uint8_t *buf,
                         uint32_t len)
{
  const os_usb_dev_family_config_t *cfg;
  usb_dev_sync_priv *priv;
  irqstate_t flags;
  os_result res;
  uint32_t off = 0u;

  if (port == NULL || port->hw == NULL || port->hw->ops == NULL ||
      (len > 0u && buf == NULL))
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  cfg = &port->config;
  if (port->use_dma && len > 0u)
    {
      uint32_t tx_align = cfg->dma.tx_align_bytes > 1u
                            ? (uint32_t)cfg->dma.tx_align_bytes : 1u;
      uintptr_t base = (uintptr_t)cfg->ep0_buf;
      uintptr_t src = (uintptr_t)buf;

      if (len > cfg->ep0_buf_bytes)
        {
          return usb_dev_res(OS_INVALID_ARGUMENT);
        }
      if (!usb_dev_is_connected(port))
        {
          return usb_dev_res(OS_DISCONNECTED);
        }
      if (src >= base && (src - base) <= (uintptr_t)(cfg->ep0_buf_bytes - len) &&
          ((src - base) % (uintptr_t)tx_align) == 0u)
        {
          off = (uint32_t)(src - base);
        }
      else
        {
          memmove(cfg->ep0_buf, buf, len);
        }

      res = usb_dev_dma_sync((uintptr_t)(cfg->ep0_buf + off), (size_t)len,
                             OS_DMA_SYNC_CLEAN);
      if (res.code != OS_OK)
        {
          return res;
        }
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (!usb_dev_is_connected_locked(port))
    {
      res = usb_dev_res(OS_DISCONNECTED);
    }
  else if (port->use_dma)
    {
      res = port->hw->ops->ep_tx_dma(
              port->hw, os_usb_ep_addr_in(0u),
              len > 0u ? (port->ep0_dma_addr + (uintptr_t)off) : 0u, len);
    }
  else
    {
      res = port->hw->ops->ep_tx_irq(port->hw, os_usb_ep_addr_in(0u), buf, len);
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  return usb_dev_norm_res(res);
}

os_result usb_dev_ep0_rx(os_usb_dev_port *port, uint32_t off, uint32_t len)
{
  usb_dev_sync_priv *priv;
  uint32_t cap;
  irqstate_t flags;
  os_result res;

  if (port == NULL || port->hw == NULL || port->hw->ops == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }
  cap = port->config.ep0_buf_bytes;
  if (off > cap || len > cap - off)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  /* off == 0u invalidates the ENTIRE ep0_buf to discard any dirty lines left
   * behind by an aborted multi-chunk class_setup IN response.
   */
  if (port->use_dma)
    {
      res = usb_dev_ep0_invalidate_rx_chunk(port, off == 0u ? 0u : off,
                                            off == 0u ? cap : len);
      if (res.code != OS_OK)
        {
          return res;
        }
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (!usb_dev_is_connected_locked(port))
    {
      res = usb_dev_res(OS_DISCONNECTED);
    }
  else
    {
      port->ep0_setup_armed = false;
      res = port->use_dma
              ? port->hw->ops->ep_rx_dma(
                  port->hw, os_usb_ep_addr_out(0u),
                  off < cap ? (port->ep0_dma_addr + (uintptr_t)off) : 0u, len)
              : port->hw->ops->ep_rx_irq(
                  port->hw, os_usb_ep_addr_out(0u),
                  len > 0u ? (port->config.ep0_buf + off) : NULL, len);
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  return usb_dev_norm_res(res);
}

os_result usb_dev_ep0_stall(os_usb_dev_port *port, uint8_t ep_addr, bool stall)
{
  usb_dev_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (port == NULL || port->hw == NULL || port->hw->ops == NULL ||
      os_usb_ep_num(ep_addr) != 0u)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  res = usb_dev_is_connected_locked(port)
          ? port->hw->ops->ep_stall(port->hw, ep_addr, stall)
          : usb_dev_res(OS_UNAVAILABLE);
  spin_unlock_irqrestore(&priv->lock, flags);
  return usb_dev_norm_res(res);
}

/* =========================================================================
 * Multi-Observer Dispatch & Sole Hardware Teardown
 * ========================================================================= */

void usb_dev_notify_events(os_usb_dev_port *port, uint32_t events)
{
  usb_dev_sync_priv *priv;
  os_typed_watcher_cursor cursor;
  bool has_batch = false;
  irqstate_t flags;

  if (port == NULL || events == 0u ||
      usb_dev_phase_load_acq(port) == OS_USB_DEV_PHASE_UNINIT)
    {
      return;
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (usb_dev_phase_load_rlx(port) != OS_USB_DEV_PHASE_UNINIT)
    {
      port->event_seq++;
      priv->last_event_mask = events;
      has_batch =
        (usb_dev_phase_load_rlx(port) != OS_USB_DEV_PHASE_RESETTING) &&
        os_typed_watcher_cursor_begin_locked(&priv->watchers, &cursor, events);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  while (has_batch)
    {
      uint32_t idx;
      for (idx = 0u; idx < cursor.count; idx++)
        {
          os_usb_dev_listener *l =
            OS_CONTAINER_OF(cursor.batch[idx], os_usb_dev_listener, node);
          if (l->on_event != NULL)
            {
              l->on_event(l, cursor.hits[idx]);
            }
        }
      flags = spin_lock_irqsave(&priv->lock);
      if (usb_dev_phase_load_rlx(port) == OS_USB_DEV_PHASE_RESETTING)
        {
          os_typed_watcher_cursor_end_unlock(&priv->watchers, &cursor,
                                             &priv->lock, flags);
          break;
        }
      has_batch = os_typed_watcher_cursor_next_unlock(&priv->watchers, &cursor,
                                                      &priv->lock, flags);
    }
}

/* Caller holds lifecycle_lock and owns hardware teardown. */
static void usb_dev_quiesce_and_stop_hw_locked(os_usb_dev_port *port,
                                               bool irq_enabled)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  os_typed_waiter *ep_stop_ready;
  irqstate_t flags;
  uint8_t idx;

  if (irq_enabled)
    {
      os_device_irq_disable(port->dev);
      (void)os_device_irq_synchronize_all(port->dev);
    }

  /* Drain bus_ref (ISRs + non-EP0 DMA), then abort EP0 before hw->stop() */
  flags = spin_lock_irqsave(&priv->lock);
  os_typed_drain_wait_locked(&priv->bus_ref, &priv->lock, &flags);
  usb_dev_ep0_abort_locked(port, true, true);
  spin_unlock_irqrestore(&priv->lock, flags);

  usb_dev_close_all_non_ep0(port);
  port->hw->ops->stop(port->hw);

  /* Some controllers lack an independent EP0 disable handshake, so unbind
   * persistent EP0/SETUP DMA mappings strictly after hw->ops->stop().
   */
  usb_dev_unbind_ep0_dma(port);

  flags = spin_lock_irqsave(&priv->lock);
  usb_ep0_reset_locked(port, true, false);
  usb_dev_state_store_rel(port, OS_USB_STATE_DETACHED);
  port->pre_suspend_state = OS_USB_STATE_DETACHED;
  usb_dev_speed_store_rel(port, OS_USB_SPEED_UNKNOWN);
  port->configuration = 0u;
  port->address = 0u;
  port->remote_wakeup_enabled = false;
  port->ep0_gen++;
  priv->ep_teardown_active = false;
  ep_stop_ready = os_typed_wq_harvest_all_locked(&priv->ep_stop_waiters,
                                                 OS_TYPED_WAIT_WOKEN);
  spin_unlock_irqrestore(&priv->lock, flags);

  os_typed_wq_post(ep_stop_ready);

  for (idx = 0u; idx < port->function_count; idx++)
    {
      os_usb_function *fn = port->functions[idx];
      if (fn != NULL && fn->ops != NULL && fn->ops->on_reset != NULL)
        {
          fn->ops->on_reset(fn);
        }
    }

  os_device_clock_disable(port->dev);

  flags = spin_lock_irqsave(&priv->lock);
  if (usb_dev_phase_load_rlx(port) == OS_USB_DEV_PHASE_STOPPING)
    {
      usb_dev_phase_store_rel(port, OS_USB_DEV_PHASE_STOPPED);
    }
  spin_unlock_irqrestore(&priv->lock, flags);
}

/* =========================================================================
 * UDC Backend Registration & Two-Pass Family Reset
 * ========================================================================= */

static os_result usb_dev_reg_init_inplace(os_typed_dev_sync *sync,
                                          os_typed_cb_ctx *cb_ctx)
{
  usb_dev_sync_priv *priv = OS_CONTAINER_OF(sync, usb_dev_sync_priv, sync);

  (void)cb_ctx;
  if (!priv->port_lock_ready)
    {
      spin_lock_init(&priv->lock);
      priv->port_lock_ready = true;
    }

  return usb_dev_norm_res(os_typed_pi_lock_init(&priv->lifecycle_lock));
}

static void usb_dev_reg_destroy_inplace(os_typed_dev_sync *sync,
                                        os_typed_cb_ctx *cb_ctx)
{
  usb_dev_sync_priv *priv = OS_CONTAINER_OF(sync, usb_dev_sync_priv, sync);

  (void)cb_ctx;
  os_typed_pi_lock_destroy(&priv->lifecycle_lock);
}

static os_result usb_dev_reg_apply_locked(os_typed_dev_sync *sync,
                                          os_typed_cb_ctx *cb_ctx,
                                          bool is_rereg)
{
  const usb_dev_reg_ctx *rctx =
    OS_CONTAINER_OF(cb_ctx, usb_dev_reg_ctx, base);
  usb_dev_sync_priv *priv = OS_CONTAINER_OF(sync, usb_dev_sync_priv, sync);
  os_usb_dev_port *port = usb_dev_port_from_priv(priv);
  os_usb_dev_port *cur_owner;
  os_usb_udc_backend *old_hw = NULL;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  if (is_rereg)
    {
      if (usb_dev_phase_load_rlx(port) != OS_USB_DEV_PHASE_STOPPED ||
          port->function_count != 0u ||
          !os_typed_drain_is_idle_locked(&priv->port_ref) ||
          !os_typed_drain_is_idle_locked(&priv->bus_ref) ||
          priv->watchers.head != NULL ||
          priv->watchers.active_dispatches > 0u ||
          priv->waiters_head != NULL ||
          priv->ep_teardown_active ||
          !os_typed_wq_empty_locked(&priv->ep_stop_waiters))
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          return usb_dev_res(OS_BUSY);
        }
      old_hw = port->hw;
    }
  else if (usb_dev_phase_load_rlx(port) != OS_USB_DEV_PHASE_UNINIT)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_res(OS_BUSY);
    }

  cur_owner = __atomic_load_n(&rctx->hw->owner, __ATOMIC_ACQUIRE);
  if (cur_owner != NULL && cur_owner != port)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_res(OS_BUSY);
    }

  if (old_hw != NULL && old_hw != rctx->hw)
    {
      __atomic_store_n(&old_hw->owner, NULL, __ATOMIC_RELEASE);
    }

  /* Preserve phase, state, speed and sync_storage across reset/re-register. */
  memset(port, 0, offsetof(struct os_usb_dev_port, phase));
  port->dev = rctx->dev;
  port->hw = rctx->hw;
  port->config = *rctx->cfg;
  port->use_dma = (rctx->cfg->dma.tx_mode == OS_TRANSPORT_DMA);
  port->i_serial_number =
    rctx->cfg->device_desc.data[OS_USB_DEV_DESC_OFF_ISERIAL];
  port->self_powered = (rctx->cfg->fs_config_desc.data[7] & 0x40u) != 0u;
  usb_dev_state_store_rel(port, OS_USB_STATE_DETACHED);
  usb_dev_speed_store_rel(port, OS_USB_SPEED_UNKNOWN);

  if (!is_rereg)
    {
      os_typed_drain_init(&priv->bus_ref);
      os_typed_drain_init(&priv->port_ref);
      os_typed_watcher_list_init(&priv->watchers);
      os_typed_wq_init(&priv->ep_stop_waiters);
      priv->ep_teardown_active = false;
    }
  priv->upcall_tid = 0u;
  priv->upcall_depth = 0u;
  priv->waiters_head = NULL;
  priv->last_event_mask = 0u;
  __atomic_store_n(&priv->max_endpoints_atomic, rctx->cfg->max_endpoints,
                   __ATOMIC_RELEASE);

  __atomic_store_n(&rctx->hw->owner, port, __ATOMIC_RELEASE);
  usb_dev_phase_store_rel(port, OS_USB_DEV_PHASE_STOPPED);
  spin_unlock_irqrestore(&priv->lock, flags);
  return OS_RESULT_OK;
}

static const os_typed_reg_ops g_usb_dev_reg_ops =
{
  .init_inplace    = usb_dev_reg_init_inplace,
  .destroy_inplace = usb_dev_reg_destroy_inplace,
  .is_busy_locked  = NULL,
  .apply_locked    = usb_dev_reg_apply_locked
};

os_result os_usb_dev_register_device(const os_device_desc *dev,
                                     os_usb_udc_backend *hw)
{
  const os_usb_dev_family_config_t *cfg;
  os_usb_dev_port *port;
  usb_dev_sync_priv *priv;
  usb_dev_reg_ctx rctx;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }
  if (dev == NULL || hw == NULL || hw->ops == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(os_typed_validate_reg_dev(dev, OS_FAMILY_USB_DEV, OS_DOMAIN_USB));

  cfg = (const os_usb_dev_family_config_t *)(uintptr_t)dev->family_config;
  res = validate_family_config(cfg, hw);
  if (res.code != OS_OK)
    {
      return res;
    }

  port = &((os_usb_dev_instance *)(uintptr_t)dev->runtime)->port;
  priv = usb_dev_priv(port);
  rctx.base._tag = 0u;
  rctx.dev = dev;
  rctx.hw = hw;
  rctx.cfg = cfg;
  return os_typed_reg_register_or_update(&g_usb_dev_registry, &priv->sync,
                                         OS_DOMAIN_USB, &g_usb_dev_reg_ops,
                                         &rctx.base);
}

static void usb_dev_wake_all_waiters_locked(usb_dev_sync_priv *priv,
                                            irqstate_t *flags_io)
{
  while (priv->waiters_head != NULL)
    {
      os_typed_waiter *ready = NULL;
      os_typed_waiter **ready_tail = &ready;
      os_typed_watcher_node *pin_nodes[OS_TYPED_WATCHER_BATCH];
      uint32_t pin_count = 0u;

      while (priv->waiters_head != NULL &&
             pin_count < OS_TYPED_WATCHER_BATCH)
        {
          usb_dev_event_waiter *w = priv->waiters_head;
          if (!os_typed_watcher_list_pin_locked(&priv->watchers,
                                                &w->listener.node))
            {
              break;
            }
          priv->waiters_head = w->next_waiter;
          w->next_waiter = NULL;
          w->reset_aborted = true;
          pin_nodes[pin_count++] = &w->listener.node;
          if (!os_typed_waiter_is_harvested(&w->base))
            {
              w->base.outcome = (uint8_t)OS_TYPED_WAIT_CANCELLED;
              w->base.next = NULL;
              *ready_tail = &w->base;
              ready_tail = &w->base.next;
            }
        }
      spin_unlock_irqrestore(&priv->lock, *flags_io);

      if (pin_count == 0u)
        {
          os_typed_force_wait_backoff();
          *flags_io = spin_lock_irqsave(&priv->lock);
          continue;
        }

      os_typed_wq_post(ready);

      *flags_io = spin_lock_irqsave(&priv->lock);
      os_typed_watcher_list_unpin_batch_unlock(&priv->watchers, pin_nodes,
                                               pin_count, &priv->lock,
                                               *flags_io);
      *flags_io = spin_lock_irqsave(&priv->lock);
    }
}

static void usb_dev_reset_pass2(os_typed_dev_sync *sync)
{
  usb_dev_sync_priv *priv = OS_CONTAINER_OF(sync, usb_dev_sync_priv, sync);
  os_usb_dev_port *cur = usb_dev_port_from_priv(priv);
  os_usb_dev_phase prev_phase;
  bool need_teardown;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  prev_phase = usb_dev_phase_load_rlx(cur);
  if (prev_phase == OS_USB_DEV_PHASE_UNINIT)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return;
    }

  need_teardown = (prev_phase == OS_USB_DEV_PHASE_CONNECTED);
  usb_dev_phase_store_rel(cur, OS_USB_DEV_PHASE_RESETTING);
  os_typed_watcher_list_drain_all_locked(&priv->watchers, &priv->lock, &flags);
  usb_dev_wake_all_waiters_locked(priv, &flags);
  os_typed_drain_wait_locked(&priv->port_ref, &priv->lock, &flags);
  spin_unlock_irqrestore(&priv->lock, flags);

  os_typed_session_wait_quiesce_force(&priv->sync.session);
  os_typed_session_finish_close(&priv->sync.session);

  if (need_teardown)
    {
      os_typed_pi_lock_acquire_force(&priv->lifecycle_lock);
      usb_dev_quiesce_and_stop_hw_locked(cur, true);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
    }

  for (;;)
    {
      irqstate_t rflags = spin_lock_irqsave(&g_usb_dev_registry.lock);
      flags = spin_lock_irqsave(&priv->lock);
      if (os_typed_drain_is_idle_locked(&priv->port_ref) &&
          os_typed_drain_is_idle_locked(&priv->bus_ref) &&
          priv->watchers.active_dispatches == 0u &&
          priv->watchers.head == NULL)
        {
          if (cur->hw != NULL)
            {
              __atomic_store_n(&cur->hw->owner, NULL, __ATOMIC_RELEASE);
            }
          __atomic_store_n(&priv->sync.slot_state,
                           (uint8_t)OS_TYPED_SLOT_EMPTY,
                           __ATOMIC_RELEASE);
          usb_dev_phase_store_rel(cur, OS_USB_DEV_PHASE_UNINIT);
          spin_unlock_irqrestore(&priv->lock, flags);
          spin_unlock_irqrestore(&g_usb_dev_registry.lock, rflags);
          break;
        }
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_usb_dev_registry.lock, rflags);

      flags = spin_lock_irqsave(&priv->lock);
      if (!os_typed_drain_is_idle_locked(&priv->port_ref))
        {
          os_typed_drain_wait_locked(&priv->port_ref, &priv->lock, &flags);
        }
      else if (!os_typed_drain_is_idle_locked(&priv->bus_ref))
        {
          os_typed_drain_wait_locked(&priv->bus_ref, &priv->lock, &flags);
        }
      else if (priv->watchers.active_dispatches > 0u ||
               priv->watchers.head != NULL)
        {
          os_typed_watcher_list_drain_all_locked(&priv->watchers,
                                                 &priv->lock, &flags);
        }
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  os_typed_watcher_list_destroy(&priv->watchers);
  os_typed_session_destroy(&priv->sync.session);
  os_typed_pi_lock_destroy(&priv->lifecycle_lock);
}

void os_usb_dev_family_reset(void)
{
  os_typed_reg_reset_two_pass(&g_usb_dev_registry, NULL, NULL,
                              usb_dev_reset_pass2, NULL);
}

/* =========================================================================
 * Public Controller Session & Control API
 * ========================================================================= */

static os_result usb_dev_open_port(os_usb_dev_port *port, os_usb_dev *out)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  uint32_t handle_u32 = 0u;
  os_result res = OS_RESULT_OK;
  irqstate_t flags;
  bool live;

  flags = spin_lock_irqsave(&priv->lock);
  if (!phase_is_live(usb_dev_phase_load_rlx(port)))
    {
      res = usb_dev_res(OS_UNAVAILABLE);
    }
  else if (!os_typed_drain_try_enter_locked(&priv->port_ref))
    {
      res = usb_dev_res(OS_BUSY);
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_typed_reg_begin_open(&g_usb_dev_registry, &priv->sync,
                                OS_DOMAIN_USB, &handle_u32);
  if (res.code == OS_NOT_FOUND)
    {
      res = usb_dev_res(OS_UNAVAILABLE);
    }
  else if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      live = phase_is_live(usb_dev_phase_load_rlx(port));
      spin_unlock_irqrestore(&priv->lock, flags);
      if (!live || !os_typed_session_commit_open(&priv->sync.session))
        {
          os_typed_session_abort_open(&priv->sync.session);
          res = usb_dev_res(OS_UNAVAILABLE);
        }
      else
        {
          out->v = handle_u32;
        }
    }

  os_typed_drain_leave(&priv->port_ref, &priv->lock);
  return res;
}

os_result os_usb_dev_open_device(const struct os_device_desc *dev,
                                 os_usb_dev *out)
{
  os_usb_dev_port *port = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_USB_DEV_INVALID;
    }
  if (os_typed_in_bad_thread_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }
  if (out == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }
  res = usb_dev_resolve_port(dev, NULL, NULL, false, false, &port);
  return res.code == OS_OK ? usb_dev_open_port(port, out) : res;
}

os_result os_usb_dev_open(const os_usb_dev_alias *alias, os_usb_dev *out)
{
  os_usb_dev_port *port = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_USB_DEV_INVALID;
    }
  if (os_typed_in_bad_thread_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }
  if (out == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }
  res = usb_dev_resolve_port(NULL, alias, NULL, false, false, &port);
  return res.code == OS_OK ? usb_dev_open_port(port, out) : res;
}

os_result os_usb_dev_open_path(const char *path, os_usb_dev *out)
{
  os_usb_dev_port *port = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_USB_DEV_INVALID;
    }
  if (os_typed_in_bad_thread_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }
  if (out == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }
  res = usb_dev_resolve_port(NULL, NULL, path, false, false, &port);
  return res.code == OS_OK ? usb_dev_open_port(port, out) : res;
}

os_result os_usb_dev_close(os_usb_dev dev, os_deadline deadline)
{
  os_usb_dev_port *port = NULL;
  usb_dev_sync_priv *priv;
  os_result res = usb_dev_acquire_handle_port(dev, false, &port);
  irqstate_t flags;
  bool live;

  if (res.code != OS_OK)
    {
      return res;
    }

  priv = usb_dev_priv(port);
  res = os_typed_session_begin_close(&priv->sync.session, dev.v, OS_DOMAIN_USB);
  if (res.code == OS_OK)
    {
      res = os_typed_session_wait_quiesce(&priv->sync.session, deadline,
                                          OS_DOMAIN_USB);
    }
  if (res.code != OS_OK)
    {
      goto out_ref;
    }

  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock, deadline,
                                 OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      os_typed_session_cancel_close(&priv->sync.session);
      res = res.code == OS_BUSY ? usb_dev_res(OS_TIMEOUT)
                                : usb_dev_norm_res(res);
      goto out_ref;
    }

  flags = spin_lock_irqsave(&priv->lock);
  live = phase_is_live(usb_dev_phase_load_rlx(port));
  spin_unlock_irqrestore(&priv->lock, flags);

  os_typed_pi_lock_release(&priv->lifecycle_lock);
  if (!live)
    {
      os_typed_session_cancel_close(&priv->sync.session);
      res = usb_dev_res(OS_NOT_FOUND);
    }
  else
    {
      /* Preserve current CONNECTED / STOPPED live bus state on close() */
      os_typed_session_finish_close(&priv->sync.session);
    }

out_ref:
  os_typed_drain_leave(&priv->port_ref, &priv->lock);
  return res;
}

os_result os_usb_dev_get_info(os_usb_dev dev, os_usb_dev_info *out)
{
  os_usb_dev_port *port = NULL;
  usb_dev_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  if (out == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }
  memset(out, 0, sizeof(*out));
  res = usb_dev_acquire_handle_op(dev, true, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (!phase_is_live(usb_dev_phase_load_rlx(port)))
    {
      res = usb_dev_res(OS_NOT_FOUND);
    }
  else
    {
      const uint8_t *dd = port->config.device_desc.data;
      const uint8_t *cd = port->config.fs_config_desc.data;
      out->vid = os_usb_get_le16(&dd[8]);
      out->pid = os_usb_get_le16(&dd[10]);
      out->bcd_device = os_usb_get_le16(&dd[12]);
      out->ep0_mps = (uint16_t)dd[7];
      out->max_speed = port->config.hs_capable ? OS_USB_SPEED_HIGH
                                               : OS_USB_SPEED_FULL;
      out->max_endpoints = port->config.max_endpoints;
      out->num_functions = port->function_count;
      out->self_powered = port->self_powered;
      out->remote_wakeup_capable = (cd[7] & 0x20u) != 0u;
      out->dma_enabled = port->use_dma;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  usb_dev_release_handle_op(port);
  return res;
}

static void usb_dev_connect_restore_stopped(os_usb_dev_port *port)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  usb_dev_state_store_rel(port, OS_USB_STATE_DETACHED);
  if (usb_dev_phase_load_rlx(port) == OS_USB_DEV_PHASE_STARTING)
    {
      usb_dev_phase_store_rel(port, OS_USB_DEV_PHASE_STOPPED);
    }
  spin_unlock_irqrestore(&priv->lock, flags);
}

os_result os_usb_dev_connect(os_usb_dev dev)
{
  os_usb_dev_port *port = NULL;
  usb_dev_sync_priv *priv;
  os_usb_dev_phase ph;
  uintptr_t setup_dma_addr;
  os_result res = usb_dev_begin_ctrl_op(dev, &port);
  bool notify_connected = false;
  irqstate_t flags;

  if (res.code != OS_OK)
    {
      return res;
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  ph = usb_dev_phase_load_rlx(port);
  if (ph == OS_USB_DEV_PHASE_STOPPED)
    {
      usb_dev_phase_store_rel(port, OS_USB_DEV_PHASE_STARTING);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (ph != OS_USB_DEV_PHASE_STOPPED)
    {
      res = (ph == OS_USB_DEV_PHASE_CONNECTED)
              ? OS_RESULT_OK
              : usb_dev_res(phase_is_live(ph) ? OS_BUSY : OS_NOT_FOUND);
      goto out_end;
    }

  res = os_device_clock_enable(port->dev);
  if (res.code != OS_OK)
    {
      usb_dev_connect_restore_stopped(port);
      res = usb_dev_norm_res(res);
      goto out_end;
    }

  res = usb_dev_bind_ep0_dma(port);
  if (res.code != OS_OK)
    {
      os_device_clock_disable(port->dev);
      usb_dev_connect_restore_stopped(port);
      goto out_end;
    }

  flags = spin_lock_irqsave(&priv->lock);
  usb_ep0_reset_locked(port, true, false);
  usb_dev_state_store_rel(port, OS_USB_STATE_DETACHED);
  port->pre_suspend_state = OS_USB_STATE_DETACHED;
  usb_dev_speed_store_rel(port, OS_USB_SPEED_UNKNOWN);
  port->configuration = 0u;
  port->address = 0u;
  port->remote_wakeup_enabled = false;
  setup_dma_addr = port->use_dma ? port->setup_dma_addr : 0u;
  spin_unlock_irqrestore(&priv->lock, flags);

  res = port->hw->ops->start(port->hw, setup_dma_addr);
  if (res.code != OS_OK)
    {
      /* Unbind DMA + disable clock FIRST, restore STARTING -> STOPPED LAST */
      usb_dev_unbind_ep0_dma(port);
      os_device_clock_disable(port->dev);
      usb_dev_connect_restore_stopped(port);
      res = usb_dev_norm_res(res);
      goto out_end;
    }

  flags = spin_lock_irqsave(&priv->lock);
  ph = usb_dev_phase_load_rlx(port);
  if (ph == OS_USB_DEV_PHASE_STARTING)
    {
      usb_dev_state_store_rel(port, OS_USB_STATE_ATTACHED);
      usb_dev_phase_store_rel(port, OS_USB_DEV_PHASE_CONNECTED);
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  if (ph != OS_USB_DEV_PHASE_STARTING)
    {
      usb_dev_quiesce_and_stop_hw_locked(port, false);
      res = usb_dev_res(OS_UNAVAILABLE);
      goto out_end;
    }

  res = os_device_irq_enable(port->dev);
  if (res.code != OS_OK)
    {
      bool own_stop;
      flags = spin_lock_irqsave(&priv->lock);
      own_stop = usb_dev_is_connected_locked(port);
      if (own_stop)
        {
          usb_dev_begin_stopping_locked(port, priv);
        }
      spin_unlock_irqrestore(&priv->lock, flags);
      if (own_stop)
        {
          usb_dev_quiesce_and_stop_hw_locked(port, false);
        }
      res = usb_dev_norm_res(res);
      goto out_end;
    }

  notify_connected = true;

out_end:
  os_typed_pi_lock_release(&priv->lifecycle_lock);
  if (notify_connected)
    {
      usb_dev_notify_events(port, OS_USB_DEV_EV_CONNECTED);
    }
  usb_dev_release_handle_op(port);
  return res;
}

os_result os_usb_dev_disconnect(os_usb_dev dev)
{
  os_usb_dev_port *port = NULL;
  usb_dev_sync_priv *priv;
  os_usb_dev_phase ph;
  os_result res = usb_dev_begin_ctrl_op(dev, &port);
  bool own_stop = false;
  irqstate_t flags;

  if (res.code != OS_OK)
    {
      return res;
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  ph = usb_dev_phase_load_rlx(port);
  if (!phase_is_live(ph))
    {
      res = usb_dev_res(OS_NOT_FOUND);
    }
  else
    {
      own_stop = (ph == OS_USB_DEV_PHASE_CONNECTED);
      if (own_stop)
        {
          usb_dev_begin_stopping_locked(port, priv);
        }
      res = OS_RESULT_OK;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (own_stop)
    {
      usb_dev_quiesce_and_stop_hw_locked(port, true);
    }
  os_typed_pi_lock_release(&priv->lifecycle_lock);
  if (own_stop)
    {
      usb_dev_notify_events(port, OS_USB_DEV_EV_DISCONNECTED);
    }
  usb_dev_release_handle_op(port);
  return res;
}

os_result os_usb_dev_set_serial_string(os_usb_dev dev,
                                       const char *ascii_serial)
{
  os_usb_dev_port *port = NULL;
  usb_dev_sync_priv *priv;
  os_usb_dev_phase ph;
  size_t len = 0u;
  size_t idx;
  os_result res;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }
  if (ascii_serial != NULL)
    {
      while (ascii_serial[len] != '\0')
        {
          uint8_t ch = (uint8_t)ascii_serial[len];
          if (ch < 0x20u || ch > 0x7Eu || ++len > OS_USB_DEV_MAX_SERIAL_LEN)
            {
              return usb_dev_res(OS_INVALID_ARGUMENT);
            }
        }
      if (len == 0u)
        {
          return usb_dev_res(OS_INVALID_ARGUMENT);
        }
    }

  res = usb_dev_begin_ctrl_op(dev, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  ph = usb_dev_phase_load_rlx(port);
  if (!phase_is_live(ph))
    {
      res = usb_dev_res(OS_NOT_FOUND);
    }
  else if (ph != OS_USB_DEV_PHASE_STOPPED)
    {
      res = usb_dev_res(OS_BUSY);
    }
  else if (port->i_serial_number == 0u)
    {
      res = usb_dev_res(OS_UNSUPPORTED);
    }
  else if (ascii_serial == NULL)
    {
      port->serial_desc_len = 0u;
      memset(port->serial_desc, 0, sizeof(port->serial_desc));
    }
  else
    {
      uint8_t dlen = (uint8_t)(2u + len * 2u);
      port->serial_desc[0] = dlen;
      port->serial_desc[1] = OS_USB_DESC_STRING;
      for (idx = 0u; idx < len; idx++)
        {
          port->serial_desc[2u + idx * 2u] = (uint8_t)ascii_serial[idx];
          port->serial_desc[2u + idx * 2u + 1u] = 0u;
        }
      port->serial_desc_len = dlen;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  usb_dev_end_ctrl_op(port);
  return res;
}

/* =========================================================================
 * Observation, Multi-Watcher & Cursor-Safe Wait Event API
 * ========================================================================= */

static os_result usb_dev_get_state_port(os_usb_dev_port *port,
                                        os_usb_dev_state_info *out)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  os_result res = OS_RESULT_OK;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  if (phase_is_live(usb_dev_phase_load_rlx(port)))
    {
      fill_state_info_locked(port, out);
    }
  else
    {
      res = usb_dev_res(OS_UNAVAILABLE);
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  return res;
}

os_result os_usb_dev_get_state_device(const struct os_device_desc *dev,
                                      os_usb_dev_state_info *out)
{
  os_usb_dev_port *port = NULL;
  os_result res;

  if (out == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }
  memset(out, 0, sizeof(*out));
  res = usb_dev_resolve_port(dev, NULL, NULL, true, false, &port);
  return res.code == OS_OK ? usb_dev_get_state_port(port, out) : res;
}

os_result os_usb_dev_get_state(const os_usb_dev_alias *alias,
                               os_usb_dev_state_info *out)
{
  os_usb_dev_port *port = NULL;
  os_result res;

  if (out == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }
  memset(out, 0, sizeof(*out));
  res = usb_dev_resolve_port(NULL, alias, NULL, true, false, &port);
  return res.code == OS_OK ? usb_dev_get_state_port(port, out) : res;
}

os_result os_usb_dev_get_state_path(const char *path,
                                    os_usb_dev_state_info *out)
{
  os_usb_dev_port *port = NULL;
  os_result res;

  if (out == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }
  memset(out, 0, sizeof(*out));
  res = usb_dev_resolve_port(NULL, NULL, path, true, false, &port);
  return res.code == OS_OK ? usb_dev_get_state_port(port, out) : res;
}

static os_result usb_dev_watch_port(os_usb_dev_port *port,
                                    os_usb_dev_listener *listener,
                                    uint32_t event_mask,
                                    os_usb_dev_state_info *out_initial)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  os_result res;
  irqstate_t flags;

  if (listener == NULL || listener->on_event == NULL || event_mask == 0u ||
      (event_mask & ~(uint32_t)OS_USB_DEV_EV_ALL) != 0u)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }
  flags = spin_lock_irqsave(&priv->lock);
  if (!phase_is_live(usb_dev_phase_load_rlx(port)))
    {
      res = usb_dev_res(OS_UNAVAILABLE);
    }
  else
    {
      res = os_typed_watcher_list_add_locked(&priv->watchers, &listener->node,
                                             event_mask, OS_DOMAIN_USB);
      if (res.code == OS_OK && out_initial != NULL)
        {
          fill_state_info_locked(port, out_initial);
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  return res;
}

os_result os_usb_dev_watch_device(const struct os_device_desc *dev,
                                  os_usb_dev_listener *listener,
                                  uint32_t event_mask,
                                  os_usb_dev_state_info *out_initial)
{
  os_usb_dev_port *port = NULL;
  os_result res;

  if (out_initial != NULL)
    {
      memset(out_initial, 0, sizeof(*out_initial));
    }
  res = usb_dev_resolve_port(dev, NULL, NULL, false, false, &port);
  return res.code == OS_OK
           ? usb_dev_watch_port(port, listener, event_mask, out_initial) : res;
}

os_result os_usb_dev_watch(const os_usb_dev_alias *alias,
                           os_usb_dev_listener *listener,
                           uint32_t event_mask,
                           os_usb_dev_state_info *out_initial)
{
  os_usb_dev_port *port = NULL;
  os_result res;

  if (out_initial != NULL)
    {
      memset(out_initial, 0, sizeof(*out_initial));
    }
  res = usb_dev_resolve_port(NULL, alias, NULL, false, false, &port);
  return res.code == OS_OK
           ? usb_dev_watch_port(port, listener, event_mask, out_initial) : res;
}

os_result os_usb_dev_watch_path(const char *path,
                                os_usb_dev_listener *listener,
                                uint32_t event_mask,
                                os_usb_dev_state_info *out_initial)
{
  os_usb_dev_port *port = NULL;
  os_result res;

  if (out_initial != NULL)
    {
      memset(out_initial, 0, sizeof(*out_initial));
    }
  res = usb_dev_resolve_port(NULL, NULL, path, false, false, &port);
  return res.code == OS_OK
           ? usb_dev_watch_port(port, listener, event_mask, out_initial) : res;
}

static os_result usb_dev_unwatch_port(os_usb_dev_port *port,
                                      os_usb_dev_listener *listener)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  os_typed_waiter *ready;
  os_usb_dev_phase ph = OS_USB_DEV_PHASE_UNINIT;
  bool found;
  irqstate_t flags;

  if (listener == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  /* Permitted during RESETTING (while phase != UNINIT) to drain active cb */
  flags = spin_lock_irqsave(&priv->lock);
  if (!usb_dev_enter_port_ref_force_locked(port, &flags, &ph))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_res(OS_UNAVAILABLE);
    }
  found = os_typed_watcher_list_detach_and_drain_locked(
            &priv->watchers, &listener->node, &priv->lock, &flags);
  if (!found && ph == OS_USB_DEV_PHASE_RESETTING)
    {
      os_typed_watcher_list_wait_idle_locked(&priv->watchers,
                                             &priv->lock, &flags);
    }
  ready = os_typed_drain_leave_locked(&priv->port_ref);
  spin_unlock_irqrestore(&priv->lock, flags);
  os_typed_drain_post(ready);

  if (found)
    {
      return OS_RESULT_OK;
    }
  return usb_dev_res(ph == OS_USB_DEV_PHASE_RESETTING ? OS_UNAVAILABLE
                                                      : OS_NOT_FOUND);
}

os_result os_usb_dev_unwatch_device(const struct os_device_desc *dev,
                                    os_usb_dev_listener *listener)
{
  os_usb_dev_port *port = NULL;
  os_result res = usb_dev_resolve_port(dev, NULL, NULL, false, true, &port);
  return res.code == OS_OK ? usb_dev_unwatch_port(port, listener) : res;
}

os_result os_usb_dev_unwatch(const os_usb_dev_alias *alias,
                             os_usb_dev_listener *listener)
{
  os_usb_dev_port *port = NULL;
  os_result res = usb_dev_resolve_port(NULL, alias, NULL, false, true, &port);
  return res.code == OS_OK ? usb_dev_unwatch_port(port, listener) : res;
}

os_result os_usb_dev_unwatch_path(const char *path,
                                  os_usb_dev_listener *listener)
{
  os_usb_dev_port *port = NULL;
  os_result res = usb_dev_resolve_port(NULL, NULL, path, false, true, &port);
  return res.code == OS_OK ? usb_dev_unwatch_port(port, listener) : res;
}

static void usb_dev_unlink_waiter_locked(usb_dev_sync_priv *priv,
                                         usb_dev_event_waiter *w)
{
  usb_dev_event_waiter **wpp;

  for (wpp = &priv->waiters_head; *wpp != NULL; wpp = &(*wpp)->next_waiter)
    {
      if (*wpp == w)
        {
          *wpp = w->next_waiter;
          w->next_waiter = NULL;
          break;
        }
    }
}

static void wait_event_on_cb(os_usb_dev_listener *self, uint32_t events)
{
  usb_dev_event_waiter *w =
    OS_CONTAINER_OF(self, usb_dev_event_waiter, listener);
  usb_dev_sync_priv *priv = usb_dev_priv(w->port);
  os_typed_waiter *ready = NULL;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  w->captured_events |= events;
  w->captured_seq = w->port->event_seq;
  w->signaled = true;
  if (!os_typed_waiter_is_harvested(&w->base))
    {
      usb_dev_unlink_waiter_locked(priv, w);
      w->base.outcome = (uint8_t)OS_TYPED_WAIT_WOKEN;
      w->base.next = NULL;
      ready = &w->base;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  os_typed_wq_post(ready);
}

static os_result usb_dev_wait_event_port(os_usb_dev_port *port,
                                         uint32_t event_mask,
                                         uint32_t *inout_seq,
                                         os_deadline deadline,
                                         uint32_t *out_events)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  usb_dev_event_waiter waiter;
  os_typed_waiter *ready = NULL;
  os_result res;
  bool aborted;
  bool got;
  bool harvested;
  uint32_t captured_ev;
  uint32_t captured_seq;
  irqstate_t flags;

  if (event_mask == 0u ||
      (event_mask & ~(uint32_t)OS_USB_DEV_EV_ALL) != 0u ||
      out_events == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  *out_events = 0u;
  memset(&waiter, 0, sizeof(waiter));
  waiter.listener.on_event = wait_event_on_cb;
  waiter.port = port;
  if (!os_typed_waiter_init(&waiter.base, 0u))
    {
      return usb_dev_res(OS_NO_MEMORY);
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (!phase_is_live(usb_dev_phase_load_rlx(port)))
    {
      res = usb_dev_res(OS_UNAVAILABLE);
      goto fail_unlock;
    }
  if (inout_seq != NULL && port->event_seq != *inout_seq)
    {
      uint32_t hit =
        (usb_dev_steady_events_locked(port) | priv->last_event_mask) &
        event_mask;
      if (hit != 0u)
        {
          *inout_seq = port->event_seq;
          *out_events = hit;
          res = OS_RESULT_OK;
          goto fail_unlock;
        }
    }
  if (!os_typed_drain_try_enter_locked(&priv->port_ref))
    {
      res = usb_dev_res(OS_BUSY);
      goto fail_unlock;
    }
  res = os_typed_watcher_list_add_locked(&priv->watchers,
                                         &waiter.listener.node,
                                         event_mask, OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      ready = os_typed_drain_leave_locked(&priv->port_ref);
      goto fail_unlock;
    }

  waiter.next_waiter = priv->waiters_head;
  priv->waiters_head = &waiter;
  spin_unlock_irqrestore(&priv->lock, flags);

  res = os_typed_sem_wait_deadline(&waiter.base.sem, deadline, OS_DOMAIN_USB);

  /* Strict Unlink -> Detach -> Drain -> Release Fence before destroying waiter */
  flags = spin_lock_irqsave(&priv->lock);
  usb_dev_unlink_waiter_locked(priv, &waiter);
  (void)os_typed_watcher_list_detach_locked(&priv->watchers,
                                            &waiter.listener.node);
  os_typed_watcher_list_drain_node_locked(&priv->watchers,
                                          &waiter.listener.node,
                                          &priv->lock, &flags);
  aborted = waiter.reset_aborted;
  got = waiter.signaled;
  captured_ev = waiter.captured_events;
  captured_seq = waiter.captured_seq;
  harvested = os_typed_waiter_is_harvested(&waiter.base);
  ready = os_typed_drain_leave_locked(&priv->port_ref);
  spin_unlock_irqrestore(&priv->lock, flags);

  if (res.code != OS_OK && harvested)
    {
      os_typed_sem_drain_guaranteed_post(&waiter.base.sem);
    }
  os_typed_waiter_destroy(&waiter.base);
  os_typed_drain_post(ready);

  if (aborted)
    {
      return usb_dev_res(OS_UNAVAILABLE);
    }
  if (got)
    {
      if (inout_seq != NULL)
        {
          *inout_seq = captured_seq;
        }
      *out_events = captured_ev;
      return OS_RESULT_OK;
    }
  return res;

fail_unlock:
  spin_unlock_irqrestore(&priv->lock, flags);
  os_typed_waiter_destroy(&waiter.base);
  os_typed_drain_post(ready);
  return res;
}

os_result os_usb_dev_wait_event_device(const struct os_device_desc *dev,
                                       uint32_t event_mask,
                                       uint32_t *inout_seq,
                                       os_deadline deadline,
                                       uint32_t *out_events)
{
  os_usb_dev_port *port = NULL;
  os_result res;

  if (out_events != NULL)
    {
      *out_events = 0u;
    }
  res = usb_dev_resolve_port(dev, NULL, NULL, false, false, &port);
  return res.code == OS_OK
           ? usb_dev_wait_event_port(port, event_mask, inout_seq,
                                     deadline, out_events) : res;
}

os_result os_usb_dev_wait_event(const os_usb_dev_alias *alias,
                                uint32_t event_mask,
                                uint32_t *inout_seq,
                                os_deadline deadline,
                                uint32_t *out_events)
{
  os_usb_dev_port *port = NULL;
  os_result res;

  if (out_events != NULL)
    {
      *out_events = 0u;
    }
  res = usb_dev_resolve_port(NULL, alias, NULL, false, false, &port);
  return res.code == OS_OK
           ? usb_dev_wait_event_port(port, event_mask, inout_seq,
                                     deadline, out_events) : res;
}

os_result os_usb_dev_wait_event_path(const char *path,
                                     uint32_t event_mask,
                                     uint32_t *inout_seq,
                                     os_deadline deadline,
                                     uint32_t *out_events)
{
  os_usb_dev_port *port = NULL;
  os_result res;

  if (out_events != NULL)
    {
      *out_events = 0u;
    }
  res = usb_dev_resolve_port(NULL, NULL, path, false, false, &port);
  return res.code == OS_OK
           ? usb_dev_wait_event_port(port, event_mask, inout_seq,
                                     deadline, out_events) : res;
}

/* =========================================================================
 * Composite Function Registry & Lookup (Disconnect-First)
 * ========================================================================= */

static int find_fn_index_locked(const os_usb_dev_port *port,
                                const os_usb_function *fn)
{
  uint8_t idx;

  for (idx = 0u; idx < port->function_count; idx++)
    {
      if (port->functions[idx] == fn)
        {
          return (int)idx;
        }
    }
  return -1;
}

static os_result validate_fn_slot_locked(const os_usb_dev_port *port,
                                         const os_usb_function *fn)
{
  os_usb_dev_phase ph = usb_dev_phase_load_rlx(port);
  uint8_t idx;

  if (!phase_is_live(ph))
    {
      return usb_dev_res(OS_UNAVAILABLE);
    }
  if (ph != OS_USB_DEV_PHASE_STOPPED)
    {
      return usb_dev_res(OS_BUSY);
    }
  for (idx = 0u; idx < port->function_count; idx++)
    {
      const os_usb_function *ex = port->functions[idx];
      if (ex == fn)
        {
          return usb_dev_res(OS_ALREADY_EXISTS);
        }
      if (ex != NULL &&
          (uint32_t)ex->first_interface <
            (uint32_t)fn->first_interface + fn->interface_count &&
          (uint32_t)fn->first_interface <
            (uint32_t)ex->first_interface + ex->interface_count)
        {
          return usb_dev_res(OS_CONFIG_CONFLICT);
        }
    }
  return port->function_count < OS_USB_DEV_MAX_FUNCTIONS
           ? OS_RESULT_OK : usb_dev_res(OS_NO_MEMORY);
}

os_result os_usb_dev_register_function(os_usb_dev_port *port,
                                       os_usb_function *fn)
{
  usb_dev_sync_priv *priv;
  os_usb_dev_phase ph;
  irqstate_t flags;
  os_result res = OS_RESULT_OK;

  if (os_typed_in_bad_thread_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }
  if (port == NULL || fn == NULL || fn->ops == NULL ||
      fn->interface_count == 0u ||
      (uint32_t)fn->first_interface + (uint32_t)fn->interface_count > 256u)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }
  if (usb_dev_phase_load_acq(port) == OS_USB_DEV_PHASE_UNINIT)
    {
      return usb_dev_res(OS_UNAVAILABLE);
    }

  /* Fast-fail BEFORE blocking on lifecycle_lock if not STOPPED */
  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  ph = usb_dev_phase_load_rlx(port);
  if (!phase_is_live(ph))
    {
      res = usb_dev_res(OS_UNAVAILABLE);
    }
  else if (ph != OS_USB_DEV_PHASE_STOPPED ||
           !os_typed_drain_try_enter_locked(&priv->port_ref))
    {
      res = usb_dev_res(OS_BUSY);
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                 OS_DEADLINE_INFINITE, OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      os_typed_drain_leave(&priv->port_ref, &priv->lock);
      return usb_dev_norm_res(res);
    }

  flags = spin_lock_irqsave(&priv->lock);
  res = validate_fn_slot_locked(port, fn);
  spin_unlock_irqrestore(&priv->lock, flags);
  if (res.code != OS_OK)
    {
      goto out_unlock;
    }

  /* Execute bind() BEFORE inserting into port->functions[] (zero rollback) */
  fn->parent = port;
  if (fn->ops->bind != NULL)
    {
      res = fn->ops->bind(fn, port);
      if (res.code != OS_OK)
        {
          fn->parent = NULL;
          res = usb_dev_norm_res(res);
          goto out_unlock;
        }
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (usb_dev_phase_load_rlx(port) == OS_USB_DEV_PHASE_STOPPED)
    {
      port->functions[port->function_count++] = fn;
    }
  else
    {
      fn->parent = NULL;
      res = usb_dev_res(OS_UNAVAILABLE);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

out_unlock:
  os_typed_pi_lock_release(&priv->lifecycle_lock);
  os_typed_drain_leave(&priv->port_ref, &priv->lock);
  return res;
}

os_result os_usb_dev_unregister_function(os_usb_dev_port *port,
                                         os_usb_function *fn)
{
  usb_dev_sync_priv *priv;
  os_usb_dev_phase ph;
  const os_device_desc *sync_dev = NULL;
  os_dma_mapping batch[4];
  uint32_t batch_count = 0u;
  uint32_t k;
  void (*reset_cb)(os_usb_function *fn) = NULL;
  bool notify_disconnected = false;
  bool call_reset = false;
  irqstate_t flags;
  int fn_idx;
  uint8_t ep;
  uint8_t j;

  if (os_typed_in_bad_thread_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }
  if (port == NULL || fn == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }
  if (usb_dev_phase_load_acq(port) == OS_USB_DEV_PHASE_UNINIT)
    {
      if (fn->parent == port)
        {
          fn->parent = NULL;
        }
      return usb_dev_res(OS_UNAVAILABLE);
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (!usb_dev_enter_port_ref_force_locked(port, &flags, NULL))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      if (fn->parent == port)
        {
          fn->parent = NULL;
        }
      return usb_dev_res(OS_UNAVAILABLE);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  /* Force-acquire so -ECANCELED during teardown never leaves dangling fn */
  os_typed_pi_lock_acquire_force(&priv->lifecycle_lock);

  flags = spin_lock_irqsave(&priv->lock);
  fn_idx = find_fn_index_locked(port, fn);
  if (fn_idx < 0)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      os_typed_drain_leave(&priv->port_ref, &priv->lock);
      return usb_dev_res(OS_NOT_FOUND);
    }

  ph = usb_dev_phase_load_rlx(port);
  if (ph == OS_USB_DEV_PHASE_CONNECTED)
    {
      usb_dev_begin_stopping_locked(port, priv);
      notify_disconnected = true;
      spin_unlock_irqrestore(&priv->lock, flags);
      usb_dev_quiesce_and_stop_hw_locked(port, true);
      flags = spin_lock_irqsave(&priv->lock);
    }
  else if (ph == OS_USB_DEV_PHASE_RESETTING)
    {
      os_typed_drain_wait_locked(&priv->bus_ref, &priv->lock, &flags);
      sync_dev = port->dev;
      if (port->ep0_out_fn == fn)
        {
          port->ep0_out_fn = NULL;
        }
      for (ep = 1u; ep < port->config.max_endpoints; ep++)
        {
          uint8_t dir;
          for (dir = 0u; dir < 2u; dir++)
            {
              bool is_in = (dir == 0u);
              os_usb_ep_slot *slot = usb_dev_ep_slot_ptr(port, is_in, ep);
              if (slot->owner == fn)
                {
                  os_dma_mapping m;
                  usb_dev_detach_slot_locked(port, is_in, ep, false, &m, NULL);
                  if (os_dma_mapping_is_active(&m))
                    {
                      batch[batch_count++] = m;
                      if (batch_count == 4u)
                        {
                          spin_unlock_irqrestore(&priv->lock, flags);
                          if (sync_dev != NULL)
                            {
                              (void)os_device_irq_synchronize_all(sync_dev);
                            }
                          for (k = 0u; k < batch_count; k++)
                            {
                              (void)usb_dev_dma_release(&batch[k], false, 0u);
                            }
                          batch_count = 0u;
                          flags = spin_lock_irqsave(&priv->lock);
                        }
                    }
                }
            }
        }
      reset_cb = (fn->ops != NULL) ? fn->ops->on_reset : NULL;
      call_reset = (reset_cb != NULL);
    }

  fn_idx = find_fn_index_locked(port, fn);
  if (fn_idx >= 0)
    {
      for (j = (uint8_t)fn_idx; j + 1u < port->function_count; j++)
        {
          port->functions[j] = port->functions[j + 1u];
        }
      port->functions[--port->function_count] = NULL;
    }
  fn->parent = NULL;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (sync_dev != NULL)
    {
      (void)os_device_irq_synchronize_all(sync_dev);
    }
  for (k = 0u; k < batch_count; k++)
    {
      (void)usb_dev_dma_release(&batch[k], false, 0u);
    }
  if (call_reset)
    {
      reset_cb(fn);
    }

  os_typed_pi_lock_release(&priv->lifecycle_lock);
  if (notify_disconnected)
    {
      usb_dev_notify_events(port, OS_USB_DEV_EV_DISCONNECTED);
    }
  os_typed_drain_leave(&priv->port_ref, &priv->lock);
  return OS_RESULT_OK;
}

os_usb_function *usb_dev_find_function_by_iface(const os_usb_dev_port *port,
                                                uint8_t iface)
{
  uint8_t idx;

  for (idx = 0u; port != NULL && idx < port->function_count; idx++)
    {
      os_usb_function *fn = port->functions[idx];
      if (fn != NULL && iface >= fn->first_interface &&
          (uint32_t)iface < (uint32_t)fn->first_interface + fn->interface_count)
        {
          return fn;
        }
    }
  return NULL;
}

os_usb_function *usb_dev_find_function_by_ep(const os_usb_dev_port *port,
                                             uint8_t ep_addr)
{
  uint8_t ep_num = os_usb_ep_num(ep_addr);
  const os_usb_ep_slot *slot;
  os_usb_function *fn;

  if (port == NULL || ep_num == 0u || ep_num >= port->config.max_endpoints)
    {
      return NULL;
    }
  slot = os_usb_ep_is_in(ep_addr) ? &port->ep_in[ep_num]
                                  : &port->ep_out[ep_num];
  fn = slot->hw_open ? slot->owner : NULL;
  return (fn != NULL && fn->parent == port) ? fn : NULL;
}

os_usb_speed os_usb_dev_get_speed(const os_usb_dev_port *port)
{
  return port != NULL ? usb_dev_speed_load_acq(port) : OS_USB_SPEED_UNKNOWN;
}

bool os_usb_dev_is_configured(const os_usb_dev_port *port)
{
  return port != NULL &&
         usb_dev_state_load_acq(port) == OS_USB_STATE_CONFIGURED;
}

bool os_usb_dev_uses_dma(const os_usb_dev_port *port)
{
  usb_dev_sync_priv *priv;
  irqstate_t flags;
  bool uses_dma = false;

  if (port == NULL || usb_dev_phase_load_acq(port) == OS_USB_DEV_PHASE_UNINIT)
    {
      return false;
    }

  priv = usb_dev_priv((os_usb_dev_port *)(uintptr_t)port);
  flags = spin_lock_irqsave(&priv->lock);
  if (usb_dev_phase_load_rlx(port) != OS_USB_DEV_PHASE_UNINIT)
    {
      uses_dma = port->use_dma;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  return uses_dma;
}

/* =========================================================================
 * UDC ISR Upcall Entrypoints (All Guarded by bus_ref)
 * ========================================================================= */

static void usb_dev_bus_reset_common(os_usb_dev_port *port, bool is_disconnect,
                                     os_usb_speed speed)
{
  usb_dev_sync_priv *priv;
  uint32_t gen = 0u;
  uint8_t idx;
  bool active;
  irqstate_t flags;

  if (!usb_dev_bus_enter(port))
    {
      return;
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  active = usb_dev_is_connected_locked(port);
  if (active)
    {
      os_usb_device_state target = is_disconnect ? OS_USB_STATE_DETACHED
                                                 : OS_USB_STATE_DEFAULT;
      usb_dev_ep0_abort_locked(port, true, true);
      port->address = 0u;
      usb_ep0_reset_locked(port, true, !is_disconnect);
      usb_dev_state_store_rel(port, target);
      port->pre_suspend_state = target;
      if (is_disconnect)
        {
          usb_dev_speed_store_rel(port, OS_USB_SPEED_UNKNOWN);
        }
      else
        {
          if (speed != OS_USB_SPEED_UNKNOWN)
            {
              usb_dev_speed_store_rel(port, speed);
            }
          port->reset_count++;
        }
      port->configuration = 0u;
      port->address = 0u;
      port->remote_wakeup_enabled = false;
      gen = ++port->ep0_gen;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (active)
    {
      usb_dev_close_all_non_ep0(port);
      for (idx = 0u; idx < port->function_count; idx++)
        {
          os_usb_function *fn = port->functions[idx];
          if (fn != NULL && fn->ops != NULL && fn->ops->on_reset != NULL)
            {
              fn->ops->on_reset(fn);
            }
        }
      if (!is_disconnect)
        {
          (void)usb_dev_arm_setup_impl(port, true, gen);
        }
      if (usb_dev_is_connected(port))
        {
          usb_dev_notify_events(port, is_disconnect
                                        ? OS_USB_DEV_EV_DISCONNECTED
                                        : OS_USB_DEV_EV_RESET);
        }
    }

  usb_dev_bus_leave(port);
}

void os_usb_udc_on_reset(os_usb_dev_port *port, os_usb_speed speed)
{
  usb_dev_bus_reset_common(port, false, speed);
}

void os_usb_udc_on_disconnect(os_usb_dev_port *port)
{
  usb_dev_bus_reset_common(port, true, OS_USB_SPEED_UNKNOWN);
}

static void usb_dev_power_event(os_usb_dev_port *port, bool is_suspend)
{
  usb_dev_sync_priv *priv;
  irqstate_t flags;
  bool changed = false;

  if (!usb_dev_bus_enter(port))
    {
      return;
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (usb_dev_is_connected_locked(port))
    {
      os_usb_device_state st = usb_dev_state_load_acq(port);
      if (is_suspend && st != OS_USB_STATE_SUSPENDED &&
          st != OS_USB_STATE_DETACHED)
        {
          port->pre_suspend_state = st;
          usb_dev_state_store_rel(port, OS_USB_STATE_SUSPENDED);
          changed = true;
        }
      else if (!is_suspend && st == OS_USB_STATE_SUSPENDED)
        {
          usb_dev_state_store_rel(
            port, port->pre_suspend_state != OS_USB_STATE_DETACHED
                    ? port->pre_suspend_state : OS_USB_STATE_DEFAULT);
          changed = true;
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (changed && usb_dev_is_connected(port))
    {
      usb_dev_notify_events(port, is_suspend ? OS_USB_DEV_EV_SUSPENDED
                                             : OS_USB_DEV_EV_RESUMED);
    }
  usb_dev_bus_leave(port);
}

void os_usb_udc_on_suspend(os_usb_dev_port *port)
{
  usb_dev_power_event(port, true);
}

void os_usb_udc_on_resume(os_usb_dev_port *port)
{
  usb_dev_power_event(port, false);
}

void os_usb_udc_on_setup(os_usb_dev_port *port,
                         const uint8_t setup_8b[OS_USB_SETUP_PKT_BYTES])
{
  usb_dev_sync_priv *priv;
  uint8_t raw[OS_USB_SETUP_PKT_BYTES];
  bool active;
  bool wrong_mode = false;
  irqstate_t flags;

  if (!usb_dev_bus_enter(port))
    {
      return;
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  active = usb_dev_is_connected_locked(port);
  if (active)
    {
      if (port->use_dma)
        {
          wrong_mode = true;
          port->ep0_setup_armed = false;
          port->ep0_gen++;
          usb_dev_sat_inc_ep_error_locked(port);
        }
      else if (setup_8b == NULL)
        {
          active = false;
        }
      else
        {
          port->ep0_setup_armed = false;
          port->ep0_gen++;
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wrong_mode)
    {
      usb_ep0_stall(port);
    }
  else if (active && usb_dev_is_connected(port))
    {
      memcpy(raw, setup_8b, sizeof(raw));
      usb_ep0_handle_setup(port, raw);
    }

  usb_dev_bus_leave(port);
}

void os_usb_udc_on_setup_dma(os_usb_dev_port *port, uintptr_t setup_bus_addr)
{
  usb_dev_sync_priv *priv;
  const uint8_t *src = NULL;
  uint8_t *inv_base = NULL;
  uint32_t inv_bytes = 0u;
  uint8_t raw[OS_USB_SETUP_PKT_BYTES];
  bool active;
  bool fault = false;
  irqstate_t flags;

  if (!usb_dev_bus_enter(port))
    {
      return;
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  active = usb_dev_is_connected_locked(port);
  if (active)
    {
      port->ep0_setup_armed = false;
      port->ep0_gen++;
      if (!port->use_dma || setup_bus_addr == 0u)
        {
          fault = true;
          usb_dev_sat_inc_ep_error_locked(port);
        }
      else
        {
          uintptr_t sbase = port->setup_dma_addr;
          uintptr_t ebase = port->ep0_dma_addr;
          uint32_t sbytes = port->config.setup_dma_buf_bytes;
          uint32_t ebytes = port->config.ep0_buf_bytes;

          if (sbytes >= OS_USB_SETUP_PKT_BYTES && setup_bus_addr >= sbase)
            {
              uintptr_t off = setup_bus_addr - sbase;
              if ((off & 7u) == 0u &&
                  off <= (uintptr_t)(sbytes - OS_USB_SETUP_PKT_BYTES))
                {
                  src = port->config.setup_dma_buf + off;
                  inv_base = port->config.setup_dma_buf;
                  inv_bytes = sbytes;
                }
            }
          if (src == NULL && ebytes >= OS_USB_SETUP_PKT_BYTES &&
              setup_bus_addr >= ebase)
            {
              uintptr_t off = setup_bus_addr - ebase;
              if (off <= (uintptr_t)(ebytes - OS_USB_SETUP_PKT_BYTES))
                {
                  src = port->config.ep0_buf + off;
                  inv_base = port->config.ep0_buf;
                  inv_bytes = ebytes;
                }
            }
          if (src == NULL)
            {
              fault = true;
              usb_dev_sat_inc_ep_error_locked(port);
            }
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (!active)
    {
      goto out_leave;
    }
  if (fault)
    {
      usb_ep0_stall(port);
      goto out_leave;
    }

  if (usb_dev_dma_sync((uintptr_t)inv_base, (size_t)inv_bytes,
                       OS_DMA_SYNC_INVALIDATE).code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      if (usb_dev_phase_load_rlx(port) != OS_USB_DEV_PHASE_UNINIT)
        {
          usb_dev_sat_inc_ep_error_locked(port);
        }
      spin_unlock_irqrestore(&priv->lock, flags);
      usb_ep0_stall(port);
      goto out_leave;
    }

  if (usb_dev_is_connected(port))
    {
      memcpy(raw, src, sizeof(raw));
      usb_ep0_handle_setup(port, raw);
    }

out_leave:
  usb_dev_bus_leave(port);
}
