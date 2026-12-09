#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/usb/usb_internal.h>

#include <nuttx/typed/platform.h>
#include <string.h>

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
#  define USB_DEV_HAVE_DMA 1
#else
#  define USB_DEV_HAVE_DMA 0
#endif

_Static_assert(sizeof(os_usb_dev) == 4u,
               "os_usb_dev handle must be 4 bytes");
_Static_assert(sizeof(usb_dev_sync_priv) <=
               sizeof(((struct os_usb_dev_port *)0)->sync_storage),
               "os_usb_dev_port.sync_storage too small for usb_dev_sync_priv");
_Static_assert(_Alignof(usb_dev_sync_priv) <= _Alignof(uint64_t),
               "os_usb_dev_port.sync_storage alignment mismatch");

static os_typed_registry g_usb_dev_registry = OS_TYPED_REGISTRY_INIT;

/* =========================================================================
 * Gate 6 DTB Configuration Validation
 * ========================================================================= */

static bool is_zero_or_pow2_u16(uint16_t v)
{
  return v == 0u || (v & (uint16_t)(v - 1u)) == 0u;
}

#if USB_DEV_HAVE_DMA
static bool ranges_overlap(uintptr_t a, uint32_t a_len,
                           uintptr_t b, uint32_t b_len)
{
  if (a_len == 0u || b_len == 0u)
    {
      return false;
    }
  if (a > UINTPTR_MAX - (uintptr_t)(a_len - 1u) ||
      b > UINTPTR_MAX - (uintptr_t)(b_len - 1u))
    {
      return true;
    }
  return !(a + (uintptr_t)(a_len - 1u) < b ||
           b + (uintptr_t)(b_len - 1u) < a);
}
#endif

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

static bool validate_family_config(const os_usb_dev_family_config_t *cfg,
                                   const os_usb_udc_backend_ops *ops)
{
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
      !is_zero_or_pow2_u16(cfg->dma.tx_align_bytes) ||
      !is_zero_or_pow2_u16(cfg->dma.rx_align_bytes) ||
      cfg->max_endpoints < 2u ||
      cfg->max_endpoints > OS_USB_DEV_MAX_ENDPOINTS)
    {
      return false;
    }

  dma_align = os_typed_dma_align_bytes();
  dma_align = dma_align > 0u ? dma_align : 1u;
  if (cfg->ep0_buf == NULL || cfg->ep0_buf_bytes < OS_USB_EP0_MPS ||
      ((uintptr_t)cfg->ep0_buf % dma_align) != 0u ||
      (cfg->ep0_buf_bytes % dma_align) != 0u ||
      (uintptr_t)cfg->ep0_buf >
        UINTPTR_MAX - (uintptr_t)(cfg->ep0_buf_bytes - 1u))
    {
      return false;
    }

  use_dma = (cfg->dma.tx_mode == OS_TRANSPORT_DMA);
  if (use_dma)
    {
#if !USB_DEV_HAVE_DMA
      return false;
#else
      uint32_t b2b_min = 3u * OS_USB_SETUP_PKT_BYTES; /* 24 B DWC2 STUPCNT=3 */
      uint32_t min_setup = dma_align > b2b_min ? dma_align : b2b_min;

      if (ops->ep_tx_dma == NULL || ops->ep_rx_dma == NULL ||
          cfg->setup_dma_buf == NULL || cfg->setup_dma_buf_bytes < min_setup ||
          ((uintptr_t)cfg->setup_dma_buf % dma_align) != 0u ||
          (cfg->setup_dma_buf_bytes % dma_align) != 0u ||
          ranges_overlap((uintptr_t)cfg->setup_dma_buf,
                         cfg->setup_dma_buf_bytes,
                         (uintptr_t)cfg->ep0_buf, cfg->ep0_buf_bytes))
        {
          return false;
        }
#endif
    }
  else if (ops->ep_tx_irq == NULL || ops->ep_rx_irq == NULL)
    {
      return false;
    }

  if (cfg->device_desc.data == NULL ||
      cfg->device_desc.len != OS_USB_DEV_DESC_LEN ||
      cfg->device_desc.data[OS_USB_DESC_OFF_LENGTH] != OS_USB_DEV_DESC_LEN ||
      cfg->device_desc.data[OS_USB_DESC_OFF_TYPE] != OS_USB_DESC_DEVICE ||
      !validate_config_desc(&cfg->fs_config_desc))
    {
      return false;
    }

  if (cfg->hs_capable
        ? (!validate_config_desc(&cfg->hs_config_desc) ||
           !validate_dev_qualifier(&cfg->device_qualifier_desc))
        : ((cfg->hs_config_desc.len != 0u &&
            !validate_config_desc(&cfg->hs_config_desc)) ||
           (cfg->device_qualifier_desc.len != 0u &&
            !validate_dev_qualifier(&cfg->device_qualifier_desc))))
    {
      return false;
    }

  if (cfg->bos_desc.len != 0u &&
      (cfg->bos_desc.data == NULL ||
       cfg->bos_desc.len < OS_USB_BOS_DESC_HDR_LEN ||
       cfg->bos_desc.data[OS_USB_DESC_OFF_LENGTH] != OS_USB_BOS_DESC_HDR_LEN ||
       cfg->bos_desc.data[OS_USB_DESC_OFF_TYPE] != OS_USB_DESC_BOS ||
       (uint32_t)os_usb_get_le16(&cfg->bos_desc.data[2]) != cfg->bos_desc.len))
    {
      return false;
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
      return false;
    }

  return validate_string_table(
    &cfg->string_table, cfg->device_desc.data[OS_USB_DEV_DESC_OFF_ISERIAL]);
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

static os_result resolve_port_from_device(const struct os_device_desc *dev,
                                          bool allow_resetting,
                                          os_usb_dev_port **out_port)
{
  os_usb_dev_port *port;
  os_usb_dev_phase ph;

  *out_port = NULL;
  if (dev == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }
  if (dev->family != OS_FAMILY_USB_DEV)
    {
      return usb_dev_res(OS_TYPE_MISMATCH);
    }
  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return usb_dev_res(OS_UNAVAILABLE);
    }

  port = &((os_usb_dev_instance *)(uintptr_t)dev->runtime)->port;
  ph = usb_dev_phase_load_acq(port);
  if (ph == OS_USB_DEV_PHASE_UNINIT ||
      (!allow_resetting &&
       (ph == OS_USB_DEV_PHASE_RESETTING || port->hw == NULL ||
        port->dev != dev)))
    {
      return usb_dev_res(OS_UNAVAILABLE);
    }

  *out_port = port;
  return OS_RESULT_OK;
}

static os_result resolve_port_named(const os_usb_dev_alias *alias,
                                    const char *path,
                                    bool allow_isr,
                                    bool allow_resetting,
                                    os_usb_dev_port **out_port)
{
  const os_device_desc *dev = NULL;
  os_result res;

  *out_port = NULL;
  if (!allow_isr && os_typed_in_bad_thread_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }
  if (alias != NULL)
    {
      if (alias->name == NULL || alias->name[0] == '\0')
        {
          return usb_dev_res(OS_INVALID_ARGUMENT);
        }
      res = os_platform_resolve_alias(alias->name, alias->optional,
                                      OS_FAMILY_USB_DEV, &dev);
    }
  else if (path != NULL)
    {
      res = os_platform_resolve_path(path, OS_FAMILY_USB_DEV, &dev);
    }
  else
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  return res.code == OS_OK
           ? resolve_port_from_device(dev, allow_resetting, out_port)
           : usb_dev_norm_res(res);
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
  priv = OS_CONTAINER_OF(node, usb_dev_sync_priv, reg_node);
  port = usb_dev_port_from_priv(priv);
  if (port->hw == NULL || port->dev == NULL ||
      port->dev->state != OS_DEVICE_STATE_READY ||
      !phase_is_live(usb_dev_phase_load_acq(port)))
    {
      spin_unlock_irqrestore(&g_usb_dev_registry.lock, rflags);
      return usb_dev_res(OS_NOT_FOUND);
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (!phase_is_live(usb_dev_phase_load_rlx(port)))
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
  res = os_typed_session_acquire_op(&priv->session, handle.v,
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

  os_typed_session_release_op(&priv->session);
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
      flags = spin_lock_irqsave(&priv->session.lock);
      valid = os_typed_session_is_active_locked(&priv->session) &&
              priv->session.slot == slot && priv->session.generation == gen;
      spin_unlock_irqrestore(&priv->session.lock, flags);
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
}

static uint32_t usb_dev_steady_events_locked(const os_usb_dev_port *port)
{
  os_usb_device_state st;

  if (!usb_dev_is_connected_locked(port))
    {
      return OS_USB_DEV_EV_DISCONNECTED;
    }
  st = usb_dev_state_load_acq(port);
  return OS_USB_DEV_EV_CONNECTED |
         (st == OS_USB_STATE_CONFIGURED ? OS_USB_DEV_EV_CONFIGURED : 0u) |
         (st == OS_USB_STATE_SUSPENDED ? OS_USB_DEV_EV_SUSPENDED : 0u);
}

/* =========================================================================
 * Persistent EP0/SETUP DMA & Endpoint Slot Helpers
 * ========================================================================= */

static os_result usb_dev_dma_sync(uintptr_t cpu_addr, size_t len,
                                  os_dma_sync_op op)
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

static void usb_dev_dma_release(os_dma_mapping *map, bool complete,
                                uint32_t valid_bytes)
{
#if USB_DEV_HAVE_DMA
  if (os_dma_mapping_is_active(map))
    {
      if (complete)
        {
          (void)os_dma_mapping_complete(map, valid_bytes, true);
        }
      (void)os_dma_mapping_release(map);
    }
#else
  (void)complete;
  (void)valid_bytes;
  if (map != NULL)
    {
      *map = OS_DMA_MAPPING_NONE;
    }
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

  /* 4. Single shared bus address & bus-alias non-overlap check */
  if (res.code == OS_OK &&
      (tx_info.bus_addr != ep0_info.bus_addr ||
       ranges_overlap(setup_info.bus_addr, cfg->setup_dma_buf_bytes,
                      ep0_info.bus_addr, cfg->ep0_buf_bytes)))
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

static os_result usb_dev_ep0_invalidate_rx_chunk(const os_usb_dev_port *port,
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

static void usb_dev_detach_slot_locked(os_usb_dev_port *port, bool is_in,
                                       uint8_t ep_num, os_dma_mapping *out_map)
{
  os_usb_ep_slot *slot = usb_dev_ep_slot_ptr(port, is_in, ep_num);

  if (slot->hw_open || os_dma_mapping_is_active(&slot->dma))
    {
      bool was_open = slot->hw_open;
      slot->hw_open = false;
      slot->owner = NULL;
      if (was_open && port->hw != NULL && port->hw->ops != NULL)
        {
          uint8_t addr = is_in ? os_usb_ep_addr_in(ep_num)
                               : os_usb_ep_addr_out(ep_num);
          port->hw->ops->ep_abort(port->hw, addr);
          port->hw->ops->ep_close(port->hw, addr);
        }
      *out_map = slot->dma;
      slot->dma = OS_DMA_MAPPING_NONE;
    }
}

void usb_dev_close_all_non_ep0(os_usb_dev_port *port)
{
  usb_dev_sync_priv *priv;
  uint8_t ep;

  if (port == NULL || port->hw == NULL || port->hw->ops == NULL ||
      usb_dev_phase_load_acq(port) == OS_USB_DEV_PHASE_UNINIT)
    {
      return;
    }

  priv = usb_dev_priv(port);
  for (ep = 1u; ep < port->config.max_endpoints; ep++)
    {
      os_dma_mapping in_map = OS_DMA_MAPPING_NONE;
      os_dma_mapping out_map = OS_DMA_MAPPING_NONE;
      irqstate_t flags = spin_lock_irqsave(&priv->lock);

      if (usb_dev_phase_load_rlx(port) != OS_USB_DEV_PHASE_UNINIT)
        {
          usb_dev_detach_slot_locked(port, true, ep, &in_map);
          usb_dev_detach_slot_locked(port, false, ep, &out_map);
        }
      spin_unlock_irqrestore(&priv->lock, flags);

      usb_dev_dma_release(&in_map, false, 0u);
      usb_dev_dma_release(&out_map, false, 0u);
    }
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
                                               bool irq_enabled,
                                               bool notify_watchers)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  irqstate_t flags;
  uint8_t idx;

  if (irq_enabled)
    {
      os_device_irq_disable(port->dev);
    }

  /* Drain bus_ref (ISRs + non-EP0 DMA), then abort EP0 before hw->stop() */
  flags = spin_lock_irqsave(&priv->lock);
  os_typed_drain_wait_locked(&priv->bus_ref, &priv->lock, &flags);
  usb_dev_ep0_abort_locked(port, true, true);
  spin_unlock_irqrestore(&priv->lock, flags);

  usb_dev_close_all_non_ep0(port);
  port->hw->ops->stop(port->hw);

  /* RM0468 DWC2 EP0 has no EPDIS flow: unbind persistent DMA AFTER stop() */
  usb_dev_unbind_ep0_dma(port);

  flags = spin_lock_irqsave(&priv->lock);
  usb_ep0_reset_locked(port, true);
  usb_dev_state_store_rel(port, OS_USB_STATE_DETACHED);
  port->pre_suspend_state = OS_USB_STATE_DETACHED;
  usb_dev_speed_store_rel(port, OS_USB_SPEED_UNKNOWN);
  port->configuration = 0u;
  port->address = 0u;
  port->remote_wakeup_enabled = false;
  port->ep0_gen++;
  spin_unlock_irqrestore(&priv->lock, flags);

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

  if (notify_watchers)
    {
      usb_dev_notify_events(port, OS_USB_DEV_EV_DISCONNECTED);
    }
}

/* =========================================================================
 * UDC Backend Registration & 6-Step Family Reset
 * ========================================================================= */

static bool usb_dev_node_in_reg_locked(const os_typed_reg_node *target)
{
  const os_typed_reg_node *cur;

  for (cur = g_usb_dev_registry.head; cur != NULL; cur = cur->next)
    {
      if (cur == target)
        {
          return true;
        }
    }
  return false;
}

os_usb_dev_port *os_usb_udc_register(const os_device_desc *dev,
                                     os_usb_udc_backend *hw)
{
  const os_usb_dev_family_config_t *cfg;
  os_usb_dev_port *port;
  usb_dev_sync_priv *priv;
  os_typed_pi_lock pre_lifecycle_lock;
  uint16_t slot;
  irqstate_t rflags;
  irqstate_t sflags;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context() ||
      dev == NULL || hw == NULL || hw->ops == NULL ||
      dev->family != OS_FAMILY_USB_DEV ||
      dev->family_config == NULL || dev->runtime == NULL)
    {
      return NULL;
    }

  cfg = (const os_usb_dev_family_config_t *)(uintptr_t)dev->family_config;
  if (!validate_family_config(cfg, hw->ops))
    {
      return NULL;
    }

  if (os_typed_pi_lock_init(&pre_lifecycle_lock).code != OS_OK)
    {
      return NULL;
    }

  port = &((os_usb_dev_instance *)(uintptr_t)dev->runtime)->port;
  priv = usb_dev_priv(port);

  rflags = spin_lock_irqsave(&g_usb_dev_registry.lock);
  if (g_usb_dev_registry.resetting ||
      usb_dev_phase_load_acq(port) != OS_USB_DEV_PHASE_UNINIT ||
      g_usb_dev_registry.next_slot == UINT16_MAX ||
      usb_dev_node_in_reg_locked(&priv->reg_node))
    {
      spin_unlock_irqrestore(&g_usb_dev_registry.lock, rflags);
      os_typed_pi_lock_destroy(&pre_lifecycle_lock);
      return NULL;
    }

  slot = (uint16_t)(g_usb_dev_registry.next_slot + 1u);
  if (priv->lock_inited != USB_DEV_SYNC_LOCK_MAGIC)
    {
      spin_lock_init(&priv->lock);
      (void)os_typed_session_init(&priv->session, slot);
      priv->lock_inited = USB_DEV_SYNC_LOCK_MAGIC;
    }
  else
    {
      sflags = spin_lock_irqsave(&priv->session.lock);
      if (os_typed_session_is_busy_for_reregister_locked(&priv->session))
        {
          spin_unlock_irqrestore(&priv->session.lock, sflags);
          spin_unlock_irqrestore(&g_usb_dev_registry.lock, rflags);
          os_typed_pi_lock_destroy(&pre_lifecycle_lock);
          return NULL;
        }
      os_typed_session_reinit_locked(&priv->session, slot);
      spin_unlock_irqrestore(&priv->session.lock, sflags);
    }

  flags = spin_lock_irqsave(&priv->lock);
  /* Preserve phase, state, speed and sync_storage across reset/re-register. */
  memset(port, 0, offsetof(struct os_usb_dev_port, phase));
  port->dev = dev;
  port->hw = hw;
  port->config = *cfg;
  port->use_dma = (cfg->dma.tx_mode == OS_TRANSPORT_DMA);
  port->i_serial_number = cfg->device_desc.data[OS_USB_DEV_DESC_OFF_ISERIAL];
  port->self_powered = (cfg->fs_config_desc.data[7] & 0x40u) != 0u;
  usb_dev_state_store_rel(port, OS_USB_STATE_DETACHED);
  usb_dev_speed_store_rel(port, OS_USB_SPEED_UNKNOWN);

  os_typed_drain_init(&priv->bus_ref);
  os_typed_drain_init(&priv->port_ref);
  os_typed_watcher_list_init(&priv->watchers);
  priv->waiters_head = NULL;
  priv->last_event_mask = 0u;
  priv->lifecycle_lock = pre_lifecycle_lock;

  g_usb_dev_registry.next_slot = slot;
  priv->reg_node.slot = slot;
  priv->reg_node.next = g_usb_dev_registry.head;
  g_usb_dev_registry.head = &priv->reg_node;

  usb_dev_phase_store_rel(port, OS_USB_DEV_PHASE_STOPPED);
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_usb_dev_registry.lock, rflags);
  return port;
}

static void usb_dev_wake_all_waiters_locked(usb_dev_sync_priv *priv,
                                            irqstate_t *flags_io)
{
  while (priv->waiters_head != NULL)
    {
      usb_dev_event_waiter *wake_list[OS_TYPED_WATCHER_BATCH];
      os_typed_watcher_node *pin_nodes[OS_TYPED_WATCHER_BATCH];
      uint32_t wake_count = 0u;
      uint32_t pin_count = 0u;
      uint32_t idx;

      while (priv->waiters_head != NULL &&
             wake_count < OS_TYPED_WATCHER_BATCH)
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
          wake_list[wake_count++] = w;
        }
      spin_unlock_irqrestore(&priv->lock, *flags_io);

      if (wake_count == 0u)
        {
          os_typed_force_wait_backoff();
          *flags_io = spin_lock_irqsave(&priv->lock);
          continue;
        }

      for (idx = 0u; idx < wake_count; idx++)
        {
          (void)nxsem_post(&wake_list[idx]->sem);
        }

      *flags_io = spin_lock_irqsave(&priv->lock);
      os_typed_watcher_list_unpin_batch_unlock(&priv->watchers, pin_nodes,
                                               pin_count, &priv->lock,
                                               *flags_io);
      *flags_io = spin_lock_irqsave(&priv->lock);
    }
}

void os_usb_dev_family_reset(void)
{
  irqstate_t rflags;
  os_typed_reg_node *node;
  os_typed_waiter *reset_ready;

  if (os_typed_in_bad_thread_context())
    {
      return;
    }

  rflags = spin_lock_irqsave(&g_usb_dev_registry.lock);
  if (g_usb_dev_registry.resetting)
    {
      os_typed_wq_wait_force_locked(&g_usb_dev_registry.reset_waiters,
                                    &g_usb_dev_registry.lock, &rflags, 0u,
                                    os_typed_reg_is_resetting_locked, 0u);
    }
  g_usb_dev_registry.resetting = true;
  node = g_usb_dev_registry.head;
  g_usb_dev_registry.head = NULL;
  g_usb_dev_registry.next_slot = 0u;
  spin_unlock_irqrestore(&g_usb_dev_registry.lock, rflags);

  while (node != NULL)
    {
      os_typed_reg_node *next = node->next;
      usb_dev_sync_priv *priv =
        OS_CONTAINER_OF(node, usb_dev_sync_priv, reg_node);
      os_usb_dev_port *cur = usb_dev_port_from_priv(priv);
      bool need_teardown;
      irqstate_t flags;

      node->next = NULL;
      node->slot = 0u;
      if (usb_dev_phase_load_acq(cur) == OS_USB_DEV_PHASE_UNINIT)
        {
          node = next;
          continue;
        }

      /* Step 1: Close session admission */
      flags = spin_lock_irqsave(&priv->session.lock);
      os_typed_session_mark_force_reset_locked(&priv->session);
      spin_unlock_irqrestore(&priv->session.lock, flags);

      /* Step 2: Enter RESETTING, drain watchers, wake blocked wait_event */
      flags = spin_lock_irqsave(&priv->lock);
      need_teardown =
        (usb_dev_phase_load_rlx(cur) == OS_USB_DEV_PHASE_CONNECTED);
      usb_dev_phase_store_rel(cur, OS_USB_DEV_PHASE_RESETTING);
      os_typed_watcher_list_drain_all_locked(&priv->watchers,
                                             &priv->lock, &flags);
      usb_dev_wake_all_waiters_locked(priv, &flags);

      /* Step 3 (no lifecycle_lock): wait ONLY for port_ref == 0 */
      os_typed_drain_wait_locked(&priv->port_ref, &priv->lock, &flags);
      spin_unlock_irqrestore(&priv->lock, flags);

      os_typed_session_wait_quiesce_force(&priv->session);
      os_typed_session_finish_close(&priv->session);

      /* Step 4 (with lifecycle_lock): stop hardware once if owned */
      if (need_teardown)
        {
          os_typed_pi_lock_acquire_force(&priv->lifecycle_lock);
          usb_dev_quiesce_and_stop_hw_locked(cur, true, false);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
        }

      /* Step 5 (single-lock loop): confirm all refs & watchers idle -> UNINIT */
      flags = spin_lock_irqsave(&priv->lock);
      for (;;)
        {
          if (!os_typed_drain_is_idle_locked(&priv->port_ref))
            {
              os_typed_drain_wait_locked(&priv->port_ref, &priv->lock, &flags);
              continue;
            }
          if (!os_typed_drain_is_idle_locked(&priv->bus_ref))
            {
              os_typed_drain_wait_locked(&priv->bus_ref, &priv->lock, &flags);
              continue;
            }
          if (priv->watchers.active_dispatches > 0u ||
              priv->watchers.head != NULL)
            {
              os_typed_watcher_list_drain_all_locked(&priv->watchers,
                                                     &priv->lock, &flags);
              continue;
            }
          break;
        }
      usb_dev_phase_store_rel(cur, OS_USB_DEV_PHASE_UNINIT);
      spin_unlock_irqrestore(&priv->lock, flags);

      /* Step 6: Destroy the 3 remaining sync primitives (preserve locks) */
      os_typed_watcher_list_destroy(&priv->watchers);
      os_typed_session_destroy(&priv->session);
      os_typed_pi_lock_destroy(&priv->lifecycle_lock);
      node = next;
    }

  rflags = spin_lock_irqsave(&g_usb_dev_registry.lock);
  g_usb_dev_registry.resetting = false;
  reset_ready = os_typed_wq_harvest_all_locked(
    &g_usb_dev_registry.reset_waiters, OS_TYPED_WAIT_WOKEN);
  spin_unlock_irqrestore(&g_usb_dev_registry.lock, rflags);
  os_typed_wq_post(reset_ready);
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

  res = os_typed_session_begin_open(&priv->session, &handle_u32, OS_DOMAIN_USB);
  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      live = phase_is_live(usb_dev_phase_load_rlx(port));
      spin_unlock_irqrestore(&priv->lock, flags);
      if (!live || !os_typed_session_commit_open(&priv->session))
        {
          os_typed_session_abort_open(&priv->session);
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
  res = resolve_port_from_device(dev, false, &port);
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
  res = resolve_port_named(alias, NULL, false, false, &port);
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
  res = resolve_port_named(NULL, path, false, false, &port);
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
  res = os_typed_session_begin_close(&priv->session, dev.v, OS_DOMAIN_USB);
  if (res.code == OS_OK)
    {
      res = os_typed_session_wait_quiesce(&priv->session, deadline,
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
      os_typed_session_cancel_close(&priv->session);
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
      os_typed_session_cancel_close(&priv->session);
      res = usb_dev_res(OS_NOT_FOUND);
    }
  else
    {
      /* Preserve current CONNECTED / STOPPED live bus state on close() */
      os_typed_session_finish_close(&priv->session);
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
  res = usb_dev_acquire_handle_op(dev, true, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = usb_dev_priv(port);
  memset(out, 0, sizeof(*out));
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
  usb_ep0_reset_locked(port, true);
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
      usb_dev_quiesce_and_stop_hw_locked(port, false, false);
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
          usb_dev_phase_store_rel(port, OS_USB_DEV_PHASE_STOPPING);
        }
      spin_unlock_irqrestore(&priv->lock, flags);
      if (own_stop)
        {
          usb_dev_quiesce_and_stop_hw_locked(port, false, false);
        }
      res = usb_dev_norm_res(res);
      goto out_end;
    }

  usb_dev_notify_events(port, OS_USB_DEV_EV_CONNECTED);

out_end:
  usb_dev_end_ctrl_op(port);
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
          usb_dev_phase_store_rel(port, OS_USB_DEV_PHASE_STOPPING);
        }
      res = OS_RESULT_OK;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (own_stop)
    {
      usb_dev_quiesce_and_stop_hw_locked(port, true, true);
    }
  usb_dev_end_ctrl_op(port);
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
  os_result res = (out == NULL) ? usb_dev_res(OS_INVALID_ARGUMENT)
                                : resolve_port_from_device(dev, false, &port);
  return res.code == OS_OK ? usb_dev_get_state_port(port, out) : res;
}

os_result os_usb_dev_get_state(const os_usb_dev_alias *alias,
                               os_usb_dev_state_info *out)
{
  os_usb_dev_port *port = NULL;
  os_result res = (out == NULL)
                    ? usb_dev_res(OS_INVALID_ARGUMENT)
                    : resolve_port_named(alias, NULL, true, false, &port);
  return res.code == OS_OK ? usb_dev_get_state_port(port, out) : res;
}

os_result os_usb_dev_get_state_path(const char *path,
                                    os_usb_dev_state_info *out)
{
  os_usb_dev_port *port = NULL;
  os_result res = (out == NULL)
                    ? usb_dev_res(OS_INVALID_ARGUMENT)
                    : resolve_port_named(NULL, path, true, false, &port);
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

  if (listener == NULL || listener->on_event == NULL || event_mask == 0u)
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
  os_result res = os_typed_in_bad_thread_context()
                    ? usb_dev_res(OS_INVALID_CONTEXT)
                    : resolve_port_from_device(dev, false, &port);
  return res.code == OS_OK
           ? usb_dev_watch_port(port, listener, event_mask, out_initial) : res;
}

os_result os_usb_dev_watch(const os_usb_dev_alias *alias,
                           os_usb_dev_listener *listener,
                           uint32_t event_mask,
                           os_usb_dev_state_info *out_initial)
{
  os_usb_dev_port *port = NULL;
  os_result res = resolve_port_named(alias, NULL, false, false, &port);
  return res.code == OS_OK
           ? usb_dev_watch_port(port, listener, event_mask, out_initial) : res;
}

os_result os_usb_dev_watch_path(const char *path,
                                os_usb_dev_listener *listener,
                                uint32_t event_mask,
                                os_usb_dev_state_info *out_initial)
{
  os_usb_dev_port *port = NULL;
  os_result res = resolve_port_named(NULL, path, false, false, &port);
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
  os_result res = os_typed_in_bad_thread_context()
                    ? usb_dev_res(OS_INVALID_CONTEXT)
                    : resolve_port_from_device(dev, true, &port);
  return res.code == OS_OK ? usb_dev_unwatch_port(port, listener) : res;
}

os_result os_usb_dev_unwatch(const os_usb_dev_alias *alias,
                             os_usb_dev_listener *listener)
{
  os_usb_dev_port *port = NULL;
  os_result res = resolve_port_named(alias, NULL, false, true, &port);
  return res.code == OS_OK ? usb_dev_unwatch_port(port, listener) : res;
}

os_result os_usb_dev_unwatch_path(const char *path,
                                  os_usb_dev_listener *listener)
{
  os_usb_dev_port *port = NULL;
  os_result res = resolve_port_named(NULL, path, false, true, &port);
  return res.code == OS_OK ? usb_dev_unwatch_port(port, listener) : res;
}

static void wait_event_on_cb(os_usb_dev_listener *self, uint32_t events)
{
  usb_dev_event_waiter *w =
    OS_CONTAINER_OF(self, usb_dev_event_waiter, listener);
  usb_dev_sync_priv *priv = usb_dev_priv(w->port);
  bool should_post = false;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  w->captured_events |= events;
  w->captured_seq = w->port->event_seq;
  if (!w->signaled)
    {
      w->signaled = true;
      should_post = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  if (should_post)
    {
      (void)nxsem_post(&w->sem);
    }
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
  usb_dev_event_waiter **wpp;
  os_result res;
  bool aborted;
  bool got;
  uint32_t captured_ev;
  uint32_t captured_seq;
  irqstate_t flags;

  if (event_mask == 0u || out_events == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  *out_events = 0u;
  memset(&waiter, 0, sizeof(waiter));
  waiter.listener.on_event = wait_event_on_cb;
  waiter.port = port;
  if (nxsem_init(&waiter.sem, 0, 0) != 0)
    {
      return usb_dev_res(OS_NO_MEMORY);
    }
  (void)nxsem_set_protocol(&waiter.sem, SEM_PRIO_NONE);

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

  res = os_typed_sem_wait_deadline(&waiter.sem, deadline, OS_DOMAIN_USB);

  /* Strict Unlink -> Detach -> Drain before destroying stack waiter */
  flags = spin_lock_irqsave(&priv->lock);
  for (wpp = &priv->waiters_head; *wpp != NULL; wpp = &(*wpp)->next_waiter)
    {
      if (*wpp == &waiter)
        {
          *wpp = waiter.next_waiter;
          waiter.next_waiter = NULL;
          break;
        }
    }
  (void)os_typed_watcher_list_detach_locked(&priv->watchers,
                                            &waiter.listener.node);
  os_typed_watcher_list_drain_node_locked(&priv->watchers,
                                          &waiter.listener.node,
                                          &priv->lock, &flags);
  aborted = waiter.reset_aborted;
  got = waiter.signaled;
  captured_ev = waiter.captured_events;
  captured_seq = waiter.captured_seq;
  ready = os_typed_drain_leave_locked(&priv->port_ref);
  spin_unlock_irqrestore(&priv->lock, flags);

  (void)nxsem_destroy(&waiter.sem);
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
  (void)nxsem_destroy(&waiter.sem);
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
  res = os_typed_in_bad_thread_context()
          ? usb_dev_res(OS_INVALID_CONTEXT)
          : resolve_port_from_device(dev, false, &port);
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
  res = resolve_port_named(alias, NULL, false, false, &port);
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
  res = resolve_port_named(NULL, path, false, false, &port);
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
      fn->interface_count == 0u)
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
      usb_dev_phase_store_rel(port, OS_USB_DEV_PHASE_STOPPING);
      spin_unlock_irqrestore(&priv->lock, flags);
      usb_dev_quiesce_and_stop_hw_locked(port, true, true);
      flags = spin_lock_irqsave(&priv->lock);
    }
  else if (ph == OS_USB_DEV_PHASE_RESETTING)
    {
      os_typed_drain_wait_locked(&priv->bus_ref, &priv->lock, &flags);
      /* Clear software pointers while preserving slot->hw_open & slot->dma
       * for family_reset() Step 4 (R6-BUG-3).
       */
      if (port->ep0_out_fn == fn)
        {
          port->ep0_out_fn = NULL;
        }
      for (ep = 1u; ep < port->config.max_endpoints; ep++)
        {
          if (port->ep_in[ep].owner == fn)
            {
              port->ep_in[ep].owner = NULL;
            }
          if (port->ep_out[ep].owner == fn)
            {
              port->ep_out[ep].owner = NULL;
            }
        }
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

  os_typed_pi_lock_release(&priv->lifecycle_lock);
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

/* =========================================================================
 * Non-EP0 Kernel-Managed Endpoint Open / Close / TX / RX / Stall / Abort
 * ========================================================================= */

os_result os_usb_dev_ep_open(os_usb_dev_port *port, os_usb_function *owner,
                             uint8_t ep_addr, os_usb_ep_type type, uint16_t mps)
{
  usb_dev_sync_priv *priv;
  os_usb_ep_slot *slot;
  uint8_t ep_num = os_usb_ep_num(ep_addr);
  bool is_in = os_usb_ep_is_in(ep_addr);
  irqstate_t flags;
  os_result res;

  if (port == NULL || owner == NULL || ep_num == 0u || mps == 0u ||
      usb_dev_phase_load_acq(port) == OS_USB_DEV_PHASE_UNINIT ||
      port->hw == NULL || ep_num >= port->config.max_endpoints)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  slot = usb_dev_ep_slot_ptr(port, is_in, ep_num);
  if (!usb_dev_is_connected_locked(port) || port->hw == NULL ||
      port->hw->ops == NULL || owner->parent != port)
    {
      res = usb_dev_res(OS_UNAVAILABLE);
    }
  else if (slot->hw_open || os_dma_mapping_is_active(&slot->dma))
    {
      res = usb_dev_res(OS_BUSY);
    }
  else
    {
      res = port->hw->ops->ep_open(port->hw, ep_addr, type, mps);
      if (res.code == OS_OK)
        {
          slot->owner = owner;
          slot->hw_open = true;
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  return usb_dev_norm_res(res);
}

static void usb_dev_ep_stop_one(os_usb_dev_port *port, uint8_t ep_addr,
                                bool do_close)
{
  usb_dev_sync_priv *priv;
  uint8_t ep_num = os_usb_ep_num(ep_addr);
  bool is_in = os_usb_ep_is_in(ep_addr);
  os_dma_mapping map = OS_DMA_MAPPING_NONE;
  bool has_bus_ref = false;
  irqstate_t flags;

  if (port == NULL || ep_num == 0u ||
      usb_dev_phase_load_acq(port) == OS_USB_DEV_PHASE_UNINIT ||
      port->hw == NULL || ep_num >= port->config.max_endpoints)
    {
      return;
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (usb_dev_is_connected_locked(port) &&
      port->hw != NULL && port->hw->ops != NULL)
    {
      os_usb_ep_slot *slot = usb_dev_ep_slot_ptr(port, is_in, ep_num);
      if (slot->hw_open)
        {
          if (do_close)
            {
              slot->hw_open = false;
              slot->owner = NULL;
            }
          port->hw->ops->ep_abort(port->hw, ep_addr);
          if (do_close)
            {
              port->hw->ops->ep_close(port->hw, ep_addr);
            }
          /* Keep bus_ref across release; on overflow retain slot->dma for stop */
          if (os_dma_mapping_is_active(&slot->dma) &&
              os_typed_drain_try_enter_locked(&priv->bus_ref))
            {
              map = slot->dma;
              slot->dma = OS_DMA_MAPPING_NONE;
              has_bus_ref = true;
            }
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  usb_dev_dma_release(&map, false, 0u);
  if (has_bus_ref)
    {
      os_typed_drain_leave(&priv->bus_ref, &priv->lock);
    }
}

void os_usb_dev_ep_close(os_usb_dev_port *port, uint8_t ep_addr)
{
  usb_dev_ep_stop_one(port, ep_addr, true);
}

void os_usb_dev_ep_abort(os_usb_dev_port *port, uint8_t ep_addr)
{
  usb_dev_ep_stop_one(port, ep_addr, false);
}

static os_result usb_dev_ep_submit(os_usb_dev_port *port, bool is_in,
                                   uint8_t ep_addr, const uint8_t *tx_buf,
                                   uint8_t *rx_buf, uint32_t len)
{
  usb_dev_sync_priv *priv;
  os_usb_ep_slot *slot;
  uint8_t ep_num = os_usb_ep_num(ep_addr);
  irqstate_t flags;
  os_result res;

  if (port == NULL || ep_num == 0u || os_usb_ep_is_in(ep_addr) != is_in ||
      (len > 0u && (is_in ? (tx_buf == NULL) : (rx_buf == NULL))) ||
      usb_dev_phase_load_acq(port) == OS_USB_DEV_PHASE_UNINIT ||
      port->hw == NULL || ep_num >= port->config.max_endpoints)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  priv = usb_dev_priv(port);
  if (!port->use_dma || len == 0u)
    {
      flags = spin_lock_irqsave(&priv->lock);
      slot = usb_dev_ep_slot_ptr(port, is_in, ep_num);
      if (!usb_dev_ep_ready_locked(port, is_in, ep_num))
        {
          res = usb_dev_res(OS_DISCONNECTED);
        }
      else if (port->use_dma && os_dma_mapping_is_active(&slot->dma))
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
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_norm_res(res);
    }

#if !USB_DEV_HAVE_DMA
  return usb_dev_res(OS_UNSUPPORTED);
#else
  {
    const os_usb_dev_family_config_t *cfg = &port->config;
    os_dma_mapping map = OS_DMA_MAPPING_NONE;
    os_dma_mapping_info info;
    os_typed_waiter *ready;
    uint16_t hw_align;

    memset(&info, 0, sizeof(info));

    flags = spin_lock_irqsave(&priv->lock);
    slot = usb_dev_ep_slot_ptr(port, is_in, ep_num);
    if (!usb_dev_ep_ready_locked(port, is_in, ep_num))
      {
        res = usb_dev_res(OS_DISCONNECTED);
      }
    else if (os_dma_mapping_is_active(&slot->dma) ||
             !os_typed_drain_try_enter_locked(&priv->bus_ref))
      {
        res = usb_dev_res(OS_BUSY);
      }
    else
      {
        res = OS_RESULT_OK;
      }
    spin_unlock_irqrestore(&priv->lock, flags);
    if (res.code != OS_OK)
      {
        return res;
      }

    if (is_in)
      {
        uint16_t eff_align;
        hw_align = cfg->dma.tx_align_bytes > 1u
                     ? cfg->dma.tx_align_bytes : 1u;
        eff_align = (((uintptr_t)tx_buf % (uintptr_t)hw_align) == 0u)
                      ? 1u : hw_align;
        res = os_dma_prepare_tx(cfg->dma.tx_master_id, tx_buf, len,
                                eff_align, false, &map);
      }
    else
      {
        hw_align = cfg->dma.rx_align_bytes > 1u
                     ? cfg->dma.rx_align_bytes : 1u;
        res = os_dma_prepare_rx(cfg->dma.rx_master_id, rx_buf, len,
                                hw_align, false, &map);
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
    if (!usb_dev_ep_ready_locked(port, is_in, ep_num))
      {
        res = usb_dev_res(OS_DISCONNECTED);
      }
    else if (os_dma_mapping_is_active(&slot->dma))
      {
        res = usb_dev_res(OS_BUSY);
      }
    else
      {
        slot->dma = map;
        res = is_in
                ? port->hw->ops->ep_tx_dma(port->hw, ep_addr, info.bus_addr, len)
                : port->hw->ops->ep_rx_dma(port->hw, ep_addr, info.bus_addr, len);
        if (res.code == OS_OK)
          {
            ready = os_typed_drain_leave_locked(&priv->bus_ref);
            spin_unlock_irqrestore(&priv->lock, flags);
            os_typed_drain_post(ready);
            return OS_RESULT_OK;
          }
        slot->dma = OS_DMA_MAPPING_NONE;
      }
    spin_unlock_irqrestore(&priv->lock, flags);

fail_dma:
    usb_dev_dma_release(&map, false, 0u);
    os_typed_drain_leave(&priv->bus_ref, &priv->lock);
    return usb_dev_norm_res(res);
  }
#endif
}

os_result os_usb_dev_ep_tx(os_usb_dev_port *port, uint8_t ep_in,
                           const uint8_t *buf, uint32_t len)
{
  return usb_dev_ep_submit(port, true, ep_in, buf, NULL, len);
}

os_result os_usb_dev_ep_rx(os_usb_dev_port *port, uint8_t ep_out,
                           uint8_t *buf, uint32_t max_len)
{
  return usb_dev_ep_submit(port, false, ep_out, NULL, buf, max_len);
}

os_result os_usb_dev_ep_stall(os_usb_dev_port *port, uint8_t ep_addr,
                              bool stall)
{
  usb_dev_sync_priv *priv;
  uint8_t ep_num = os_usb_ep_num(ep_addr);
  irqstate_t flags;
  os_result res;

  if (port == NULL || ep_num == 0u ||
      usb_dev_phase_load_acq(port) == OS_USB_DEV_PHASE_UNINIT ||
      port->hw == NULL || ep_num >= port->config.max_endpoints)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  res = usb_dev_ep_ready_locked(port, os_usb_ep_is_in(ep_addr), ep_num)
          ? port->hw->ops->ep_stall(port->hw, ep_addr, stall)
          : usb_dev_res(OS_UNAVAILABLE);
  spin_unlock_irqrestore(&priv->lock, flags);
  return usb_dev_norm_res(res);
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
      usb_ep0_reset_locked(port, true);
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

  os_typed_drain_leave(&priv->bus_ref, &priv->lock);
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
  os_typed_drain_leave(&priv->bus_ref, &priv->lock);
}

void os_usb_udc_on_suspend(os_usb_dev_port *port)
{
  usb_dev_power_event(port, true);
}

void os_usb_udc_on_resume(os_usb_dev_port *port)
{
  usb_dev_power_event(port, false);
}

void os_usb_udc_on_setup(os_usb_dev_port *port, const uint8_t *setup_8b)
{
  usb_dev_sync_priv *priv;
  const uint8_t *src = setup_8b;
  uint8_t raw[OS_USB_SETUP_PKT_BYTES];
  bool active;
  irqstate_t flags;

  if (!usb_dev_bus_enter(port))
    {
      return;
    }

  priv = usb_dev_priv(port);
  if (!port->use_dma && setup_8b == NULL)
    {
      goto out_leave;
    }

  /* Disarm & advance ep0_gen BEFORE unlocked os_dma_sync_range() */
  flags = spin_lock_irqsave(&priv->lock);
  active = usb_dev_is_connected_locked(port);
  if (active)
    {
      port->ep0_setup_armed = false;
      port->ep0_gen++;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  if (!active)
    {
      goto out_leave;
    }

  if (port->use_dma)
    {
      uintptr_t hint = (uintptr_t)setup_8b;
      uintptr_t sbase = port->setup_dma_addr;
      uintptr_t ebase = port->ep0_dma_addr;
      uint32_t sbytes = port->config.setup_dma_buf_bytes;
      uint32_t ebytes = port->config.ep0_buf_bytes;
      bool from_ep0 = false;
      os_result sres;

      src = port->config.setup_dma_buf;
      if (setup_8b != NULL)
        {
          if (hint >= sbase &&
              (hint - sbase) <= (uintptr_t)(sbytes - OS_USB_SETUP_PKT_BYTES))
            {
              uintptr_t off = hint - sbase;
              if (off <= 16u && (off & 7u) == 0u)
                {
                  src = port->config.setup_dma_buf + off;
                }
            }
          else if (hint >= ebase &&
                   (hint - ebase) <=
                     (uintptr_t)(ebytes - OS_USB_SETUP_PKT_BYTES))
            {
              src = port->config.ep0_buf + (hint - ebase);
              from_ep0 = true;
            }
        }

      sres = usb_dev_dma_sync(
               (uintptr_t)(from_ep0 ? port->config.ep0_buf
                                    : port->config.setup_dma_buf),
               (size_t)(from_ep0 ? ebytes : sbytes),
               OS_DMA_SYNC_INVALIDATE);
      if (sres.code != OS_OK)
        {
          usb_ep0_stall(port);
          goto out_leave;
        }
    }

  if (usb_dev_is_connected(port))
    {
      memcpy(raw, src, sizeof(raw));
      usb_ep0_handle_setup(port, raw);
    }

out_leave:
  os_typed_drain_leave(&priv->bus_ref, &priv->lock);
}

static void usb_dev_on_ep_done(os_usb_dev_port *port, bool is_in,
                               uint8_t ep_addr, uint32_t xferred)
{
  usb_dev_sync_priv *priv;
  uint8_t ep_num = os_usb_ep_num(ep_addr);
  os_dma_mapping map;
  os_usb_function *fn = NULL;
  void (*cb)(os_usb_function *, uint8_t, uint32_t) = NULL;
  irqstate_t flags;

  if (!usb_dev_bus_enter(port))
    {
      return;
    }

  priv = usb_dev_priv(port);
  if (ep_num >= port->config.max_endpoints)
    {
      goto out_leave;
    }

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
          bool active;

          flags = spin_lock_irqsave(&priv->lock);
          active = usb_dev_is_connected_locked(port);
          if (active)
            {
              port->ep0_setup_armed = false;
              stage = port->ep0_stage;
              rx_off = port->ep0_out_received;
            }
          spin_unlock_irqrestore(&priv->lock, flags);
          if (!active)
            {
              goto out_leave;
            }

          if (port->use_dma && stage == OS_USB_EP0_DATA_OUT && xferred > 0u)
            {
              uint32_t cap = port->config.ep0_buf_bytes;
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

  flags = spin_lock_irqsave(&priv->lock);
  {
    os_usb_ep_slot *slot = usb_dev_ep_slot_ptr(port, is_in, ep_num);
    map = slot->dma;
    slot->dma = OS_DMA_MAPPING_NONE;
  }
  spin_unlock_irqrestore(&priv->lock, flags);

  usb_dev_dma_release(&map, true, xferred);

  flags = spin_lock_irqsave(&priv->lock);
  if (usb_dev_is_connected_locked(port))
    {
      os_usb_ep_slot *slot = usb_dev_ep_slot_ptr(port, is_in, ep_num);
      if (slot->hw_open && slot->owner != NULL &&
          slot->owner->parent == port && slot->owner->ops != NULL)
        {
          fn = slot->owner;
          cb = is_in ? fn->ops->on_ep_in_done : fn->ops->on_ep_out_done;
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (cb != NULL)
    {
      cb(fn, ep_addr, xferred);
    }

out_leave:
  os_typed_drain_leave(&priv->bus_ref, &priv->lock);
}

void os_usb_udc_on_ep_in_done(os_usb_dev_port *port, uint8_t ep_in,
                              uint32_t xferred)
{
  usb_dev_on_ep_done(port, true, ep_in, xferred);
}

void os_usb_udc_on_ep_out_done(os_usb_dev_port *port, uint8_t ep_out,
                               uint32_t xferred)
{
  usb_dev_on_ep_done(port, false, ep_out, xferred);
}
