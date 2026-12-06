#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/usb/usb_internal.h>

#include <nuttx/typed/platform.h>
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
#  include <nuttx/typed/dma.h>
#endif
#include <string.h>

static inline uint32_t usb_dev_dma_align_bytes(void)
{
  return os_typed_dma_align_bytes();
}

_Static_assert(sizeof(os_usb_dev) == 4u,
               "os_usb_dev handle must be 4 bytes");
_Static_assert(sizeof(usb_dev_sync_priv) <=
               sizeof(((struct os_usb_dev_port *)0)->sync_storage),
               "os_usb_dev_port.sync_storage too small for usb_dev_sync_priv");
_Static_assert(_Alignof(usb_dev_sync_priv) <= _Alignof(uint64_t),
               "os_usb_dev_port.sync_storage alignment mismatch");

#define USB_DEV_WATCHER_BATCH 8u

static spinlock_t g_usb_list_lock = SP_UNLOCKED;
static os_usb_dev_port *g_usb_ports_head;
static uint16_t g_next_usb_slot;

/* =========================================================================
 * Gate 6 DTB Configuration Validation
 * ========================================================================= */

static bool validate_config_desc(const os_dtb_bytes *desc)
{
  if (desc == NULL || desc->data == NULL || desc->len < OS_USB_CFG_DESC_LEN)
    {
      return false;
    }

  if (desc->data[OS_USB_DESC_OFF_LENGTH] != OS_USB_CFG_DESC_LEN ||
      desc->data[OS_USB_DESC_OFF_TYPE] != OS_USB_DESC_CONFIGURATION)
    {
      return false;
    }

  if ((uint32_t)os_usb_get_le16(&desc->data[OS_USB_CFG_DESC_OFF_TOTLEN]) !=
      desc->len)
    {
      return false;
    }

  return true;
}

static bool validate_string_table(const os_dtb_bytes *table,
                                  uint8_t i_serial,
                                  uint32_t *out_count)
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
      uint8_t b_type;

      if (off + 2u > table->len)
        {
          return false;
        }

      b_len = table->data[off + OS_USB_DESC_OFF_LENGTH];
      b_type = table->data[off + OS_USB_DESC_OFF_TYPE];
      if (b_len < 2u || (b_len & 1u) != 0u ||
          b_type != OS_USB_DESC_STRING ||
          off + (uint32_t)b_len > table->len)
        {
          return false;
        }

      off += (uint32_t)b_len;
      count++;
    }

  if (count == 0u)
    {
      return false;
    }

  if (i_serial != 0u && (uint32_t)i_serial >= count)
    {
      return false;
    }

  if (out_count != NULL)
    {
      *out_count = count;
    }

  return true;
}

static bool validate_family_config(const os_usb_dev_family_config_t *cfg,
                                   const os_usb_udc_backend_ops *ops)
{
  uint8_t i_serial;
  bool use_dma;

  if (cfg == NULL || ops == NULL)
    {
      return false;
    }

  if (ops->start == NULL || ops->stop == NULL ||
      ops->set_address == NULL || ops->ep0_arm_setup == NULL ||
      ops->ep_open == NULL || ops->ep_close == NULL ||
      ops->ep_stall == NULL || ops->ep_is_stalled == NULL ||
      ops->ep_abort == NULL)
    {
      return false;
    }

  if (cfg->dma.tx_mode != cfg->dma.rx_mode)
    {
      return false;
    }

  if (cfg->dma.tx_mode != OS_TRANSPORT_IRQ &&
      cfg->dma.tx_mode != OS_TRANSPORT_DMA)
    {
      return false;
    }

  use_dma = (cfg->dma.tx_mode == OS_TRANSPORT_DMA);
  {
    uint32_t dma_align = usb_dev_dma_align_bytes();

    if (use_dma)
      {
        uint32_t min_setup_bytes = dma_align > OS_USB_SETUP_PKT_BYTES
                                     ? dma_align
                                     : OS_USB_SETUP_PKT_BYTES;

        if (ops->ep_tx_dma == NULL || ops->ep_rx_dma == NULL)
          {
            return false;
          }

        if (cfg->setup_dma_buf == NULL ||
            cfg->setup_dma_buf_bytes < min_setup_bytes ||
            ((uintptr_t)cfg->setup_dma_buf % dma_align) != 0u ||
            (cfg->setup_dma_buf_bytes % dma_align) != 0u)
          {
            return false;
          }
      }
    else
      {
        if (ops->ep_tx_irq == NULL || ops->ep_rx_irq == NULL)
          {
            return false;
          }
      }

    if (cfg->ep0_buf == NULL ||
        cfg->ep0_buf_bytes < OS_USB_EP0_MPS ||
        ((uintptr_t)cfg->ep0_buf % dma_align) != 0u ||
        (cfg->ep0_buf_bytes % dma_align) != 0u)
      {
        return false;
      }
  }

  if (cfg->max_endpoints < 2u || cfg->max_endpoints > OS_USB_DEV_MAX_ENDPOINTS)
    {
      return false;
    }

  /* Device descriptor: exact 18 bytes */
  if (cfg->device_desc.data == NULL ||
      cfg->device_desc.len != OS_USB_DEV_DESC_LEN ||
      cfg->device_desc.data[OS_USB_DESC_OFF_LENGTH] != OS_USB_DEV_DESC_LEN ||
      cfg->device_desc.data[OS_USB_DESC_OFF_TYPE] != OS_USB_DESC_DEVICE)
    {
      return false;
    }

  /* FS configuration descriptor is always mandatory */
  if (!validate_config_desc(&cfg->fs_config_desc))
    {
      return false;
    }

  /* HS configuration and Device Qualifier validation */
  if (cfg->hs_capable)
    {
      if (!validate_config_desc(&cfg->hs_config_desc))
        {
          return false;
        }

      if (cfg->device_qualifier_desc.data == NULL ||
          cfg->device_qualifier_desc.len != OS_USB_DEV_QUAL_DESC_LEN ||
          cfg->device_qualifier_desc.data[OS_USB_DESC_OFF_LENGTH] !=
            OS_USB_DEV_QUAL_DESC_LEN ||
          cfg->device_qualifier_desc.data[OS_USB_DESC_OFF_TYPE] !=
            OS_USB_DESC_DEVICE_QUALIFIER)
        {
          return false;
        }
    }
  else
    {
      if (cfg->hs_config_desc.len != 0u &&
          !validate_config_desc(&cfg->hs_config_desc))
        {
          return false;
        }

      if (cfg->device_qualifier_desc.len != 0u)
        {
          if (cfg->device_qualifier_desc.data == NULL ||
              cfg->device_qualifier_desc.len != OS_USB_DEV_QUAL_DESC_LEN ||
              cfg->device_qualifier_desc.data[OS_USB_DESC_OFF_LENGTH] !=
                OS_USB_DEV_QUAL_DESC_LEN ||
              cfg->device_qualifier_desc.data[OS_USB_DESC_OFF_TYPE] !=
                OS_USB_DESC_DEVICE_QUALIFIER)
            {
              return false;
            }
        }
    }

  /* Optional BOS descriptor */
  if (cfg->bos_desc.len != 0u)
    {
      if (cfg->bos_desc.data == NULL ||
          cfg->bos_desc.len < OS_USB_BOS_DESC_HDR_LEN ||
          cfg->bos_desc.data[OS_USB_DESC_OFF_LENGTH] !=
            OS_USB_BOS_DESC_HDR_LEN ||
          cfg->bos_desc.data[OS_USB_DESC_OFF_TYPE] != OS_USB_DESC_BOS ||
          (uint32_t)os_usb_get_le16(&cfg->bos_desc.data[2]) !=
            cfg->bos_desc.len)
        {
          return false;
        }
    }

  /* Optional MS OS 2.0 descriptor set */
  if (cfg->msos20_desc.len != 0u)
    {
      if (cfg->msos20_desc.data == NULL ||
          cfg->msos20_desc.len < 10u ||
          cfg->msos20_vendor_code == 0u ||
          os_usb_get_le16(&cfg->msos20_desc.data[0]) != 10u ||
          os_usb_get_le16(&cfg->msos20_desc.data[2]) !=
            OS_USB_MSOS20_SET_HEADER_DESC ||
          (uint32_t)os_usb_get_le16(&cfg->msos20_desc.data[8]) !=
            cfg->msos20_desc.len)
        {
          return false;
        }
    }

  /* Packed string_table frame scan & iSerialNumber bounds check */
  i_serial = cfg->device_desc.data[OS_USB_DEV_DESC_OFF_ISERIAL];
  if (!validate_string_table(&cfg->string_table, i_serial, NULL))
    {
      return false;
    }

  return true;
}

/* =========================================================================
 * Port Lookup & State Helpers
 * ========================================================================= */

static inline bool is_port_ready(const os_usb_dev_port *port)
{
  return port != NULL &&
         port->initialized &&
         port->registered &&
         !port->resetting &&
         port->hw != NULL &&
         port->dev != NULL &&
         port->dev->state == OS_DEVICE_STATE_READY;
}

static os_usb_dev_port *find_port_by_slot(uint16_t slot)
{
  irqstate_t flags = spin_lock_irqsave(&g_usb_list_lock);
  os_usb_dev_port *cur = g_usb_ports_head;

  while (cur != NULL)
    {
      if (cur->slot_index == slot)
        {
          spin_unlock_irqrestore(&g_usb_list_lock, flags);
          return cur;
        }
      cur = usb_dev_priv(cur)->next_port;
    }

  spin_unlock_irqrestore(&g_usb_list_lock, flags);
  return NULL;
}

os_usb_dev_port *os_usb_dev_port_from_device(const os_device_desc *dev)
{
  os_usb_dev_instance *inst;

  if (dev == NULL || dev->family != OS_FAMILY_USB_DEV || dev->runtime == NULL)
    {
      return NULL;
    }

  inst = (os_usb_dev_instance *)(uintptr_t)dev->runtime;
  if (!inst->port.initialized || !inst->port.registered || inst->port.resetting)
    {
      return NULL;
    }

  return &inst->port;
}

static os_result resolve_port_from_alias(const os_usb_dev_alias *alias,
                                         os_usb_dev_port **out_port)
{
  const os_device_desc *dev = NULL;
  os_usb_dev_port *port;
  os_result res;

  if (out_port != NULL)
    {
      *out_port = NULL;
    }

  if (alias == NULL || alias->name == NULL || alias->name[0] == '\0' ||
      out_port == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_USB_DEV, &dev);
  if (res.code != OS_OK)
    {
      return usb_dev_norm_res(res);
    }

  port = os_usb_dev_port_from_device(dev);
  if (!is_port_ready(port))
    {
      return usb_dev_res(OS_UNAVAILABLE);
    }

  *out_port = port;
  return OS_RESULT_OK;
}

static os_result resolve_port_from_path(const char *path,
                                        os_usb_dev_port **out_port)
{
  const os_device_desc *dev = NULL;
  os_usb_dev_port *port;
  os_result res;

  if (out_port != NULL)
    {
      *out_port = NULL;
    }

  if (path == NULL || out_port == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_USB_DEV, &dev);
  if (res.code != OS_OK)
    {
      return usb_dev_norm_res(res);
    }

  port = os_usb_dev_port_from_device(dev);
  if (!is_port_ready(port))
    {
      return usb_dev_res(OS_UNAVAILABLE);
    }

  *out_port = port;
  return OS_RESULT_OK;
}

static os_result validate_handle_locked(os_usb_dev handle,
                                        os_usb_dev_port **out_port)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_usb_dev_port *port;
  usb_dev_sync_priv *priv;
  irqstate_t flags;

  *out_port = NULL;
  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return usb_dev_res(OS_NOT_FOUND);
    }

  port = find_port_by_slot(slot);
  if (!is_port_ready(port))
    {
      return usb_dev_res(OS_NOT_FOUND);
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (!port->open || port->generation != gen || port->resetting)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_res(OS_NOT_FOUND);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  *out_port = port;
  return OS_RESULT_OK;
}

static void fill_state_info_locked(const os_usb_dev_port *port,
                                   os_usb_dev_state_info *out)
{
  out->state = port->state;
  out->speed = port->speed;
  out->soft_connected = port->soft_connected;
  out->configuration = port->configuration;
  out->function_count = port->function_count;
  out->event_seq = port->event_seq;
  out->reset_count = port->reset_count;
  out->ep0_setup_count = port->ep0_setup_count;
  out->ep0_stall_count = port->ep0_stall_count;
}

static uint32_t usb_dev_steady_events_locked(const os_usb_dev_port *port)
{
  uint32_t ev = 0u;

  if (port->soft_connected)
    {
      ev |= OS_USB_DEV_EV_CONNECTED;
      if (port->state == OS_USB_STATE_CONFIGURED)
        {
          ev |= OS_USB_DEV_EV_CONFIGURED;
        }
      else if (port->state == OS_USB_STATE_SUSPENDED)
        {
          ev |= OS_USB_DEV_EV_SUSPENDED;
        }
    }
  else
    {
      ev |= OS_USB_DEV_EV_DISCONNECTED;
    }

  return ev;
}

/* =========================================================================
 * Kernel-Managed DMA Helpers (Setup Buffer & Endpoint Slots)
 * ========================================================================= */

static os_result usb_dev_prepare_setup_dma(os_usb_dev_port *port,
                                           uintptr_t *out_dma_addr)
{
  os_dma_mapping map = OS_DMA_MAPPING_NONE;
  os_dma_mapping_info info;
  uint16_t align;
  os_result res;

  *out_dma_addr = 0u;
  if (!port->use_dma)
    {
      return OS_RESULT_OK;
    }

  if (port->setup_dma_active && os_dma_mapping_is_active(&port->setup_dma_map))
    {
      *out_dma_addr = port->setup_dma_addr;
      return OS_RESULT_OK;
    }

  align = port->config.dma.rx_align_bytes > 0u
            ? port->config.dma.rx_align_bytes
            : 1u;
  /* USB UDC completion/reset/disconnect releases run in USB OTG ISR context,
   * so all USB DMA mappings MUST be zero-copy (allow_bounce = false).
   */
  res = os_dma_prepare_rx(port->config.dma.rx_master_id,
                          port->config.setup_dma_buf,
                          port->config.setup_dma_buf_bytes,
                          align,
                          false,
                          &map);
  if (res.code != OS_OK)
    {
      return usb_dev_norm_res(res);
    }

  res = os_dma_mapping_get_info(&map, &info);
  if (res.code != OS_OK)
    {
      (void)os_dma_mapping_release(&map);
      return usb_dev_norm_res(res);
    }

  port->setup_dma_map = map;
  port->setup_dma_addr = info.bus_addr;
  port->setup_dma_active = true;
  *out_dma_addr = info.bus_addr;
  return OS_RESULT_OK;
}

void usb_dev_release_setup_dma(os_usb_dev_port *port)
{
  if (port == NULL)
    {
      return;
    }

  if (port->setup_dma_active && os_dma_mapping_is_active(&port->setup_dma_map))
    {
      os_dma_mapping map = port->setup_dma_map;
      port->setup_dma_map = OS_DMA_MAPPING_NONE;
      port->setup_dma_addr = 0u;
      port->setup_dma_active = false;
      (void)os_dma_mapping_release(&map);
    }
}

os_result usb_dev_rearm_setup(os_usb_dev_port *port)
{
  uintptr_t setup_dma_addr = 0u;
  os_result res;

  if (port == NULL || port->hw == NULL || port->hw->ops == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  res = usb_dev_prepare_setup_dma(port, &setup_dma_addr);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = port->hw->ops->ep0_arm_setup(port->hw, setup_dma_addr);
  if (res.code != OS_OK)
    {
      usb_dev_release_setup_dma(port);
      return usb_dev_norm_res(res);
    }

  return OS_RESULT_OK;
}

void usb_dev_release_ep_dma(os_usb_dev_port *port,
                            bool is_in,
                            uint8_t ep_num,
                            uint32_t valid_bytes,
                            bool hardware_quiesced)
{
  usb_dev_sync_priv *priv;
  os_dma_mapping map;
  irqstate_t flags;

  if (port == NULL || !port->initialized || ep_num >= OS_USB_DEV_MAX_ENDPOINTS)
    {
      return;
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (is_in)
    {
      map = port->ep_in_dma[ep_num];
      port->ep_in_dma[ep_num] = OS_DMA_MAPPING_NONE;
    }
  else
    {
      map = port->ep_out_dma[ep_num];
      port->ep_out_dma[ep_num] = OS_DMA_MAPPING_NONE;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (!os_dma_mapping_is_active(&map))
    {
      return;
    }

  if (hardware_quiesced)
    {
      (void)os_dma_mapping_complete(&map, valid_bytes, true);
    }

  (void)os_dma_mapping_release(&map);
}

void usb_dev_close_all_non_ep0(os_usb_dev_port *port)
{
  usb_dev_sync_priv *priv;
  uint8_t ep;

  if (port == NULL || !port->initialized || port->hw == NULL ||
      port->hw->ops == NULL)
    {
      return;
    }

  priv = usb_dev_priv(port);
  for (ep = 1u; ep < port->config.max_endpoints; ep++)
    {
      os_dma_mapping in_map = OS_DMA_MAPPING_NONE;
      os_dma_mapping out_map = OS_DMA_MAPPING_NONE;
      irqstate_t flags = spin_lock_irqsave(&priv->lock);

      if (port->ep_in_open[ep] || os_dma_mapping_is_active(&port->ep_in_dma[ep]))
        {
          port->ep_in_open[ep] = false;
          port->ep_in_owner[ep] = NULL;
          port->hw->ops->ep_abort(port->hw, os_usb_ep_addr_in(ep));
          port->hw->ops->ep_close(port->hw, os_usb_ep_addr_in(ep));
          in_map = port->ep_in_dma[ep];
          port->ep_in_dma[ep] = OS_DMA_MAPPING_NONE;
        }

      if (port->ep_out_open[ep] || os_dma_mapping_is_active(&port->ep_out_dma[ep]))
        {
          port->ep_out_open[ep] = false;
          port->ep_out_owner[ep] = NULL;
          port->hw->ops->ep_abort(port->hw, os_usb_ep_addr_out(ep));
          port->hw->ops->ep_close(port->hw, os_usb_ep_addr_out(ep));
          out_map = port->ep_out_dma[ep];
          port->ep_out_dma[ep] = OS_DMA_MAPPING_NONE;
        }

      spin_unlock_irqrestore(&priv->lock, flags);

      if (os_dma_mapping_is_active(&in_map))
        {
          (void)os_dma_mapping_release(&in_map);
        }
      if (os_dma_mapping_is_active(&out_map))
        {
          (void)os_dma_mapping_release(&out_map);
        }
    }
}

/* =========================================================================
 * Multi-Observer Safe Snapshot Dispatch
 * ========================================================================= */

void usb_dev_notify_events(os_usb_dev_port *port, uint32_t events)
{
  usb_dev_sync_priv *priv;
  os_usb_dev_listener *cbs[USB_DEV_WATCHER_BATCH];
  uint32_t hits[USB_DEV_WATCHER_BATCH];
  os_usb_dev_listener *cur;
  uint32_t wake = 0u;
  irqstate_t flags;

  if (port == NULL || !port->initialized || events == 0u)
    {
      return;
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  port->event_seq++;
  priv->last_event_mask = events;

  cur = priv->watchers_head;
  if (cur == NULL)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return;
    }

  /* Hold callback_running across the entire chunked traversal so no listener
   * node can be unlinked or freed while we advance cur->next.
   */
  port->callback_running++;

  while (cur != NULL)
    {
      uint32_t count = 0u;
      uint32_t i;

      while (cur != NULL && count < USB_DEV_WATCHER_BATCH)
        {
          uint32_t matched = cur->mask & events;
          if (cur->on_event != NULL && matched != 0u)
            {
              cbs[count] = cur;
              hits[count] = matched;
              count++;
            }
          cur = cur->next;
        }

      if (count == 0u)
        {
          break;
        }

      spin_unlock_irqrestore(&priv->lock, flags);

      for (i = 0u; i < count; i++)
        {
          cbs[i]->on_event(cbs[i], hits[i]);
        }

      flags = spin_lock_irqsave(&priv->lock);
    }

  if (port->callback_running > 0u)
    {
      port->callback_running--;
    }
  if (port->callback_running == 0u && port->unwatch_waiters > 0u)
    {
      wake = port->unwatch_waiters;
      port->unwatch_waiters = 0u;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  while (wake > 0u)
    {
      (void)nxsem_post(&priv->unwatch_quiesce_sem);
      wake--;
    }
}

/* =========================================================================
 * Internal Disconnect Helper
 * ========================================================================= */

static void usb_dev_do_disconnect(os_usb_dev_port *port, bool notify_watchers)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  os_usb_function *fns[OS_USB_DEV_MAX_FUNCTIONS];
  uint8_t fn_count;
  uint8_t i;
  irqstate_t flags;

  if (!port->soft_connected)
    {
      return;
    }

  os_device_irq_disable(port->dev);
  port->hw->ops->stop(port->hw);

  /* Clean up EP0 and non-EP0 DMA mappings and endpoints */
  port->hw->ops->ep_abort(port->hw, os_usb_ep_addr_in(0u));
  port->hw->ops->ep_abort(port->hw, os_usb_ep_addr_out(0u));
  usb_dev_release_ep_dma(port, true, 0u, 0u, false);
  usb_dev_release_ep_dma(port, false, 0u, 0u, false);
  usb_dev_close_all_non_ep0(port);
  usb_dev_release_setup_dma(port);
  usb_ep0_reset(port);

  flags = spin_lock_irqsave(&priv->lock);
  port->soft_connected = false;
  port->state = OS_USB_STATE_DETACHED;
  port->pre_suspend_state = OS_USB_STATE_DETACHED;
  port->speed = OS_USB_SPEED_UNKNOWN;
  port->configuration = 0u;
  port->address = 0u;
  port->remote_wakeup_enabled = false;
  port->conn_generation++;
  fn_count = port->function_count;
  for (i = 0u; i < fn_count && i < OS_USB_DEV_MAX_FUNCTIONS; i++)
    {
      fns[i] = port->functions[i];
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  for (i = 0u; i < fn_count; i++)
    {
      if (fns[i] != NULL && fns[i]->ops != NULL && fns[i]->ops->on_reset != NULL)
        {
          fns[i]->ops->on_reset(fns[i]);
        }
    }

  os_device_clock_disable(port->dev);

  if (notify_watchers)
    {
      usb_dev_notify_events(port, OS_USB_DEV_EV_DISCONNECTED);
    }
}

/* =========================================================================
 * UDC Backend Registration & Family Reset
 * ========================================================================= */

os_usb_dev_port *os_usb_udc_register(const os_device_desc *dev,
                                     os_usb_udc_backend *hw)
{
  os_usb_dev_instance *inst;
  os_usb_dev_port *port;
  usb_dev_sync_priv *priv;
  const os_usb_dev_family_config_t *cfg;
  irqstate_t flags;

  if (dev == NULL || hw == NULL || hw->ops == NULL ||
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

  inst = (os_usb_dev_instance *)(uintptr_t)dev->runtime;
  port = &inst->port;
  memset(port, 0, sizeof(*port));

  port->dev = dev;
  port->hw = hw;
  port->config = *cfg;
  port->use_dma = (cfg->dma.tx_mode == OS_TRANSPORT_DMA);
  port->i_serial_number = cfg->device_desc.data[OS_USB_DEV_DESC_OFF_ISERIAL];
  port->self_powered = (cfg->fs_config_desc.data[7] & 0x40u) != 0u;
  port->state = OS_USB_STATE_DETACHED;
  port->speed = OS_USB_SPEED_UNKNOWN;
  port->generation = 1u;

  priv = usb_dev_priv(port);
  spin_lock_init(&priv->lock);
  if (nxmutex_init(&priv->lifecycle_lock) != 0)
    {
      return NULL;
    }
  if (nxsem_init(&priv->unwatch_quiesce_sem, 0, 0) != 0)
    {
      (void)nxmutex_destroy(&priv->lifecycle_lock);
      return NULL;
    }
  if (nxsem_init(&priv->reset_quiesce_sem, 0, 0) != 0)
    {
      (void)nxsem_destroy(&priv->unwatch_quiesce_sem);
      (void)nxmutex_destroy(&priv->lifecycle_lock);
      return NULL;
    }
  (void)nxsem_set_protocol(&priv->unwatch_quiesce_sem, SEM_PRIO_NONE);
  (void)nxsem_set_protocol(&priv->reset_quiesce_sem, SEM_PRIO_NONE);

  flags = spin_lock_irqsave(&g_usb_list_lock);
  port->slot_index = g_next_usb_slot++;
  priv->next_port = g_usb_ports_head;
  g_usb_ports_head = port;
  port->initialized = true;
  port->registered = true;
  spin_unlock_irqrestore(&g_usb_list_lock, flags);

  return port;
}

void os_usb_dev_family_reset(void)
{
  os_usb_dev_port *head;
  os_usb_dev_port *cur;
  irqstate_t flags;

  flags = spin_lock_irqsave(&g_usb_list_lock);
  head = g_usb_ports_head;
  g_usb_ports_head = NULL;
  g_next_usb_slot = 0u;
  spin_unlock_irqrestore(&g_usb_list_lock, flags);

  cur = head;
  while (cur != NULL)
    {
      usb_dev_sync_priv *priv = usb_dev_priv(cur);
      os_usb_dev_port *next = priv->next_port;
      usb_dev_event_waiter *wake_list[USB_DEV_WATCHER_BATCH];

      priv->next_port = NULL;

      /* Step 1: Mark resetting, wait for any in-flight notify traversal, and
       * force-wake all blocked wait_event callers in bounded chunks with
       * OS_UNAVAILABLE before stopping hardware or destroying primitives.
       */
      flags = spin_lock_irqsave(&priv->lock);
      cur->resetting = true;
      cur->registered = false;
      cur->open = false;
      cur->generation = os_handle_next_gen(cur->generation);

      while (cur->callback_running > 0u)
        {
          cur->unwatch_waiters++;
          spin_unlock_irqrestore(&priv->lock, flags);
          (void)nxsem_wait_uninterruptible(&priv->unwatch_quiesce_sem);
          flags = spin_lock_irqsave(&priv->lock);
        }

      priv->watchers_head = NULL;
      priv->watcher_count = 0u;

      if (priv->waiters_head != NULL)
        {
          uint32_t unwatch_wake = 0u;

          cur->callback_running++;
          while (priv->waiters_head != NULL)
            {
              uint32_t wake_count = 0u;
              uint32_t i;

              while (priv->waiters_head != NULL &&
                     wake_count < USB_DEV_WATCHER_BATCH)
                {
                  usb_dev_event_waiter *w = priv->waiters_head;
                  priv->waiters_head = w->next_waiter;
                  w->next_waiter = NULL;
                  w->reset_aborted = true;
                  wake_list[wake_count++] = w;
                }
              spin_unlock_irqrestore(&priv->lock, flags);

              for (i = 0u; i < wake_count; i++)
                {
                  (void)nxsem_post(&wake_list[i]->sem);
                }

              flags = spin_lock_irqsave(&priv->lock);
            }

          if (cur->callback_running > 0u)
            {
              cur->callback_running--;
            }
          if (cur->callback_running == 0u && cur->unwatch_waiters > 0u)
            {
              unwatch_wake = cur->unwatch_waiters;
              cur->unwatch_waiters = 0u;
            }
          spin_unlock_irqrestore(&priv->lock, flags);

          while (unwatch_wake > 0u)
            {
              (void)nxsem_post(&priv->unwatch_quiesce_sem);
              unwatch_wake--;
            }

          flags = spin_lock_irqsave(&priv->lock);
        }

      /* Step 2: Wait for all active wait_event callers and callbacks to exit */
      while (priv->active_waiters > 0u)
        {
          priv->reset_waiting = true;
          spin_unlock_irqrestore(&priv->lock, flags);
          (void)nxsem_wait_uninterruptible(&priv->reset_quiesce_sem);
          flags = spin_lock_irqsave(&priv->lock);
        }
      priv->reset_waiting = false;
      while (cur->callback_running > 0u)
        {
          cur->unwatch_waiters++;
          spin_unlock_irqrestore(&priv->lock, flags);
          (void)nxsem_wait_uninterruptible(&priv->unwatch_quiesce_sem);
          flags = spin_lock_irqsave(&priv->lock);
        }
      spin_unlock_irqrestore(&priv->lock, flags);

      /* Step 3: Soft-disconnect hardware, release DMA, disable IRQ & clocks */
      (void)nxmutex_lock(&priv->lifecycle_lock);
      usb_dev_do_disconnect(cur, false);
      (void)nxmutex_unlock(&priv->lifecycle_lock);

      cur->initialized = false;
      (void)nxsem_destroy(&priv->reset_quiesce_sem);
      (void)nxsem_destroy(&priv->unwatch_quiesce_sem);
      (void)nxmutex_destroy(&priv->lifecycle_lock);

      cur = next;
    }
}

/* =========================================================================
 * Public Controller Session & Control API
 * ========================================================================= */

static os_result usb_dev_open_port(os_usb_dev_port *port, os_usb_dev *out)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  irqstate_t flags;
  uint16_t gen;

  flags = spin_lock_irqsave(&priv->lock);
  if (!port->registered || port->resetting)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_res(OS_UNAVAILABLE);
    }
  if (port->open)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_res(OS_BUSY);
    }

  port->open = true;
  port->generation = os_handle_next_gen(port->generation);
  gen = port->generation;
  spin_unlock_irqrestore(&priv->lock, flags);

  out->v = os_handle_pack(port->slot_index, gen);
  return OS_RESULT_OK;
}

os_result os_usb_dev_open(const os_usb_dev_alias *alias, os_usb_dev *out)
{
  os_usb_dev_port *port = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_USB_DEV_INVALID;
    }

  if (up_interrupt_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }

  if (out == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  res = resolve_port_from_alias(alias, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return usb_dev_open_port(port, out);
}

os_result os_usb_dev_open_path(const char *path, os_usb_dev *out)
{
  os_usb_dev_port *port = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_USB_DEV_INVALID;
    }

  if (up_interrupt_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }

  if (out == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  res = resolve_port_from_path(path, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return usb_dev_open_port(port, out);
}

os_result os_usb_dev_close(os_usb_dev dev)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_usb_dev_port *port;
  usb_dev_sync_priv *priv;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(dev.v, &slot, &gen))
    {
      return usb_dev_res(OS_NOT_FOUND);
    }

  port = find_port_by_slot(slot);
  if (!is_port_ready(port))
    {
      return usb_dev_res(OS_NOT_FOUND);
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (!port->open || port->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_res(OS_NOT_FOUND);
    }

  /* Release control ownership while preserving current soft_connected state */
  port->open = false;
  port->generation = os_handle_next_gen(port->generation);
  spin_unlock_irqrestore(&priv->lock, flags);
  return OS_RESULT_OK;
}

os_result os_usb_dev_connect(os_usb_dev dev)
{
  os_usb_dev_port *port = NULL;
  usb_dev_sync_priv *priv;
  uintptr_t setup_dma_addr = 0u;
  os_result res;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }

  res = validate_handle_locked(dev, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = usb_dev_priv(port);
  (void)nxmutex_lock(&priv->lifecycle_lock);

  /* Re-verify handle under lifecycle lock */
  res = validate_handle_locked(dev, &port);
  if (res.code != OS_OK)
    {
      (void)nxmutex_unlock(&priv->lifecycle_lock);
      return res;
    }

  if (port->soft_connected)
    {
      (void)nxmutex_unlock(&priv->lifecycle_lock);
      return OS_RESULT_OK;
    }

  res = os_device_clock_enable(port->dev);
  if (res.code != OS_OK)
    {
      (void)nxmutex_unlock(&priv->lifecycle_lock);
      return usb_dev_norm_res(res);
    }

  res = usb_dev_prepare_setup_dma(port, &setup_dma_addr);
  if (res.code != OS_OK)
    {
      os_device_clock_disable(port->dev);
      (void)nxmutex_unlock(&priv->lifecycle_lock);
      return res;
    }

  usb_ep0_reset(port);
  flags = spin_lock_irqsave(&priv->lock);
  port->soft_connected = true;
  port->state = OS_USB_STATE_ATTACHED;
  port->speed = OS_USB_SPEED_UNKNOWN;
  port->configuration = 0u;
  port->address = 0u;
  port->remote_wakeup_enabled = false;
  spin_unlock_irqrestore(&priv->lock, flags);

  res = port->hw->ops->start(port->hw, setup_dma_addr);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      port->soft_connected = false;
      port->state = OS_USB_STATE_DETACHED;
      spin_unlock_irqrestore(&priv->lock, flags);

      usb_dev_release_setup_dma(port);
      os_device_clock_disable(port->dev);
      (void)nxmutex_unlock(&priv->lifecycle_lock);
      return usb_dev_norm_res(res);
    }

  res = os_device_irq_enable(port->dev);
  if (res.code != OS_OK)
    {
      port->hw->ops->stop(port->hw);

      flags = spin_lock_irqsave(&priv->lock);
      port->soft_connected = false;
      port->state = OS_USB_STATE_DETACHED;
      spin_unlock_irqrestore(&priv->lock, flags);

      usb_dev_release_setup_dma(port);
      os_device_clock_disable(port->dev);
      (void)nxmutex_unlock(&priv->lifecycle_lock);
      return usb_dev_norm_res(res);
    }

  (void)nxmutex_unlock(&priv->lifecycle_lock);
  usb_dev_notify_events(port, OS_USB_DEV_EV_CONNECTED);
  return OS_RESULT_OK;
}

os_result os_usb_dev_disconnect(os_usb_dev dev)
{
  os_usb_dev_port *port = NULL;
  usb_dev_sync_priv *priv;
  os_result res;

  if (up_interrupt_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }

  res = validate_handle_locked(dev, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = usb_dev_priv(port);
  (void)nxmutex_lock(&priv->lifecycle_lock);

  res = validate_handle_locked(dev, &port);
  if (res.code != OS_OK)
    {
      (void)nxmutex_unlock(&priv->lifecycle_lock);
      return res;
    }

  usb_dev_do_disconnect(port, true);
  (void)nxmutex_unlock(&priv->lifecycle_lock);
  return OS_RESULT_OK;
}

os_result os_usb_dev_set_serial_string(os_usb_dev dev,
                                       const char *ascii_serial)
{
  os_usb_dev_port *port = NULL;
  usb_dev_sync_priv *priv;
  size_t len = 0u;
  size_t i;
  os_result res;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }

  res = validate_handle_locked(dev, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (ascii_serial != NULL)
    {
      while (ascii_serial[len] != '\0')
        {
          uint8_t ch = (uint8_t)ascii_serial[len];
          if (ch < 0x20u || ch > 0x7Eu)
            {
              return usb_dev_res(OS_INVALID_ARGUMENT);
            }
          len++;
          if (len > OS_USB_DEV_MAX_SERIAL_LEN)
            {
              return usb_dev_res(OS_INVALID_ARGUMENT);
            }
        }

      if (len == 0u)
        {
          return usb_dev_res(OS_INVALID_ARGUMENT);
        }
    }

  priv = usb_dev_priv(port);
  (void)nxmutex_lock(&priv->lifecycle_lock);

  res = validate_handle_locked(dev, &port);
  if (res.code != OS_OK)
    {
      (void)nxmutex_unlock(&priv->lifecycle_lock);
      return res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (port->soft_connected)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxmutex_unlock(&priv->lifecycle_lock);
      return usb_dev_res(OS_BUSY);
    }

  if (ascii_serial == NULL)
    {
      port->serial_desc_len = 0u;
      memset(port->serial_desc, 0, sizeof(port->serial_desc));
    }
  else
    {
      uint8_t desc_len = (uint8_t)(2u + len * 2u);
      port->serial_desc[0] = desc_len;
      port->serial_desc[1] = OS_USB_DESC_STRING;
      for (i = 0u; i < len; i++)
        {
          port->serial_desc[2u + i * 2u] = (uint8_t)ascii_serial[i];
          port->serial_desc[2u + i * 2u + 1u] = 0u;
        }
      port->serial_desc_len = desc_len;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  (void)nxmutex_unlock(&priv->lifecycle_lock);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Observation, Multi-Watcher & Cursor-Safe Wait Event API
 * ========================================================================= */

static os_result usb_dev_get_state_port(os_usb_dev_port *port,
                                        os_usb_dev_state_info *out)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  fill_state_info_locked(port, out);
  spin_unlock_irqrestore(&priv->lock, flags);
  return OS_RESULT_OK;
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

  res = resolve_port_from_alias(alias, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return usb_dev_get_state_port(port, out);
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

  res = resolve_port_from_path(path, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return usb_dev_get_state_port(port, out);
}

static os_result usb_dev_watch_port(os_usb_dev_port *port,
                                    os_usb_dev_listener *listener,
                                    uint32_t event_mask,
                                    os_usb_dev_state_info *out_initial)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  os_usb_dev_listener *cur;
  irqstate_t flags;

  if (listener == NULL || listener->on_event == NULL || event_mask == 0u)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (!port->registered || port->resetting)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_res(OS_UNAVAILABLE);
    }

  cur = priv->watchers_head;
  while (cur != NULL)
    {
      if (cur == listener)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          return usb_dev_res(OS_ALREADY_EXISTS);
        }
      cur = cur->next;
    }

  listener->mask = event_mask;
  listener->next = priv->watchers_head;
  priv->watchers_head = listener;
  priv->watcher_count++;

  if (out_initial != NULL)
    {
      fill_state_info_locked(port, out_initial);
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  return OS_RESULT_OK;
}

os_result os_usb_dev_watch(const os_usb_dev_alias *alias,
                           os_usb_dev_listener *listener,
                           uint32_t event_mask,
                           os_usb_dev_state_info *out_initial)
{
  os_usb_dev_port *port = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }

  res = resolve_port_from_alias(alias, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return usb_dev_watch_port(port, listener, event_mask, out_initial);
}

os_result os_usb_dev_watch_path(const char *path,
                                os_usb_dev_listener *listener,
                                uint32_t event_mask,
                                os_usb_dev_state_info *out_initial)
{
  os_usb_dev_port *port = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }

  res = resolve_port_from_path(path, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return usb_dev_watch_port(port, listener, event_mask, out_initial);
}

static os_result usb_dev_unwatch_port(os_usb_dev_port *port,
                                      os_usb_dev_listener *listener)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  os_usb_dev_listener **pp;
  bool found = false;
  irqstate_t flags;

  if (listener == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&priv->lock);
  while (port->callback_running > 0u)
    {
      port->unwatch_waiters++;
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxsem_wait_uninterruptible(&priv->unwatch_quiesce_sem);
      flags = spin_lock_irqsave(&priv->lock);
    }

  pp = &priv->watchers_head;
  while (*pp != NULL)
    {
      if (*pp == listener)
        {
          *pp = listener->next;
          listener->next = NULL;
          listener->mask = 0u;
          if (priv->watcher_count > 0u)
            {
              priv->watcher_count--;
            }
          found = true;
          break;
        }
      pp = &(*pp)->next;
    }

  spin_unlock_irqrestore(&priv->lock, flags);
  return found ? OS_RESULT_OK : usb_dev_res(OS_NOT_FOUND);
}

os_result os_usb_dev_unwatch(const os_usb_dev_alias *alias,
                             os_usb_dev_listener *listener)
{
  os_usb_dev_port *port = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }

  res = resolve_port_from_alias(alias, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return usb_dev_unwatch_port(port, listener);
}

os_result os_usb_dev_unwatch_path(const char *path,
                                  os_usb_dev_listener *listener)
{
  os_usb_dev_port *port = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }

  res = resolve_port_from_path(path, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return usb_dev_unwatch_port(port, listener);
}

static void wait_event_on_cb(os_usb_dev_listener *self, uint32_t events)
{
  usb_dev_event_waiter *w =
    OS_CONTAINER_OF(self, usb_dev_event_waiter, listener);
  os_usb_dev_port *port = w->port;
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  bool should_post = false;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  w->captured_events |= events;
  w->captured_seq = port->event_seq;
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
  os_result wait_res;
  os_usb_dev_listener **lpp;
  usb_dev_event_waiter **wpp;
  bool aborted;
  bool got;
  bool wake_reset = false;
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
  if (!port->registered || port->resetting)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxsem_destroy(&waiter.sem);
      return usb_dev_res(OS_UNAVAILABLE);
    }

  /* Cursor check: eliminate connect()->wait_event() missed-edge TOCTOU */
  if (inout_seq != NULL && port->event_seq != *inout_seq)
    {
      uint32_t hit =
        (usb_dev_steady_events_locked(port) | priv->last_event_mask) &
        event_mask;
      if (hit != 0u)
        {
          *inout_seq = port->event_seq;
          *out_events = hit;
          spin_unlock_irqrestore(&priv->lock, flags);
          (void)nxsem_destroy(&waiter.sem);
          return OS_RESULT_OK;
        }
    }

  waiter.listener.mask = event_mask;
  waiter.listener.next = priv->watchers_head;
  priv->watchers_head = &waiter.listener;
  priv->watcher_count++;

  waiter.next_waiter = priv->waiters_head;
  priv->waiters_head = &waiter;
  priv->active_waiters++;
  spin_unlock_irqrestore(&priv->lock, flags);

  wait_res = os_typed_sem_wait_deadline(&waiter.sem, deadline, OS_DOMAIN_USB);

  /* Mandatory quiesce & unwatch BEFORE destroying stack-allocated waiter */
  flags = spin_lock_irqsave(&priv->lock);

  while (port->callback_running > 0u)
    {
      port->unwatch_waiters++;
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxsem_wait_uninterruptible(&priv->unwatch_quiesce_sem);
      flags = spin_lock_irqsave(&priv->lock);
    }

  lpp = &priv->watchers_head;
  while (*lpp != NULL)
    {
      if (*lpp == &waiter.listener)
        {
          *lpp = waiter.listener.next;
          waiter.listener.next = NULL;
          waiter.listener.mask = 0u;
          if (priv->watcher_count > 0u)
            {
              priv->watcher_count--;
            }
          break;
        }
      lpp = &(*lpp)->next;
    }

  wpp = &priv->waiters_head;
  while (*wpp != NULL)
    {
      if (*wpp == &waiter)
        {
          *wpp = waiter.next_waiter;
          waiter.next_waiter = NULL;
          break;
        }
      wpp = &(*wpp)->next_waiter;
    }

  aborted = waiter.reset_aborted;
  got = waiter.signaled;
  captured_ev = waiter.captured_events;
  captured_seq = waiter.captured_seq;

  if (priv->active_waiters > 0u)
    {
      priv->active_waiters--;
    }
  if (priv->reset_waiting && priv->active_waiters == 0u)
    {
      priv->reset_waiting = false;
      wake_reset = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  (void)nxsem_destroy(&waiter.sem);

  if (wake_reset)
    {
      (void)nxsem_post(&priv->reset_quiesce_sem);
    }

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

  return wait_res;
}

os_result os_usb_dev_wait_event(const os_usb_dev_alias *alias,
                                uint32_t event_mask,
                                uint32_t *inout_seq,
                                os_deadline deadline,
                                uint32_t *out_events)
{
  os_usb_dev_port *port = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }

  res = resolve_port_from_alias(alias, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return usb_dev_wait_event_port(port, event_mask, inout_seq,
                                 deadline, out_events);
}

os_result os_usb_dev_wait_event_path(const char *path,
                                     uint32_t event_mask,
                                     uint32_t *inout_seq,
                                     os_deadline deadline,
                                     uint32_t *out_events)
{
  os_usb_dev_port *port = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return usb_dev_res(OS_INVALID_CONTEXT);
    }

  res = resolve_port_from_path(path, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return usb_dev_wait_event_port(port, event_mask, inout_seq,
                                 deadline, out_events);
}

/* =========================================================================
 * Composite Function Registry & Lookup
 * ========================================================================= */

os_result os_usb_dev_register_function(os_usb_dev_port *port,
                                       os_usb_function *fn)
{
  usb_dev_sync_priv *priv;
  uint8_t i;
  irqstate_t flags;
  os_result res;

  if (port == NULL || !port->initialized || !port->registered ||
      fn == NULL || fn->ops == NULL || fn->interface_count == 0u)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (port->soft_connected)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_res(OS_BUSY);
    }

  for (i = 0u; i < port->function_count; i++)
    {
      os_usb_function *existing = port->functions[i];
      if (existing == fn)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          return usb_dev_res(OS_ALREADY_EXISTS);
        }
      if (existing != NULL)
        {
          uint32_t a0 = existing->first_interface;
          uint32_t a1 = a0 + existing->interface_count;
          uint32_t b0 = fn->first_interface;
          uint32_t b1 = b0 + fn->interface_count;
          if (a0 < b1 && b0 < a1)
            {
              spin_unlock_irqrestore(&priv->lock, flags);
              return usb_dev_res(OS_CONFIG_CONFLICT);
            }
        }
    }

  if (port->function_count >= OS_USB_DEV_MAX_FUNCTIONS)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_res(OS_NO_MEMORY);
    }

  fn->parent = port;
  port->functions[port->function_count++] = fn;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (fn->ops->bind != NULL)
    {
      res = fn->ops->bind(fn, port);
      if (res.code != OS_OK)
        {
          (void)os_usb_dev_unregister_function(port, fn);
          return usb_dev_norm_res(res);
        }
    }

  return OS_RESULT_OK;
}

os_result os_usb_dev_unregister_function(os_usb_dev_port *port,
                                         os_usb_function *fn)
{
  usb_dev_sync_priv *priv;
  uint8_t i;
  irqstate_t flags;

  if (port == NULL || !port->initialized || fn == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  for (i = 0u; i < port->function_count; i++)
    {
      if (port->functions[i] == fn)
        {
          uint8_t j;
          for (j = i; j + 1u < port->function_count; j++)
            {
              port->functions[j] = port->functions[j + 1u];
            }
          port->functions[port->function_count - 1u] = NULL;
          port->function_count--;
          fn->parent = NULL;
          spin_unlock_irqrestore(&priv->lock, flags);
          return OS_RESULT_OK;
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  return usb_dev_res(OS_NOT_FOUND);
}

os_usb_function *usb_dev_find_function_by_iface(os_usb_dev_port *port,
                                                uint8_t iface)
{
  uint8_t i;

  if (port == NULL)
    {
      return NULL;
    }

  for (i = 0u; i < port->function_count; i++)
    {
      os_usb_function *fn = port->functions[i];
      if (fn != NULL &&
          iface >= fn->first_interface &&
          (uint32_t)iface <
            (uint32_t)fn->first_interface + (uint32_t)fn->interface_count)
        {
          return fn;
        }
    }

  return NULL;
}

os_usb_function *usb_dev_find_function_by_ep(os_usb_dev_port *port,
                                             uint8_t ep_addr)
{
  uint8_t ep_num = os_usb_ep_num(ep_addr);

  if (port == NULL || ep_num == 0u || ep_num >= port->config.max_endpoints)
    {
      return NULL;
    }

  if (os_usb_ep_is_in(ep_addr))
    {
      return port->ep_in_open[ep_num] ? port->ep_in_owner[ep_num] : NULL;
    }

  return port->ep_out_open[ep_num] ? port->ep_out_owner[ep_num] : NULL;
}

os_usb_speed os_usb_dev_get_speed(const os_usb_dev_port *port)
{
  return port != NULL ? port->speed : OS_USB_SPEED_UNKNOWN;
}

bool os_usb_dev_is_configured(const os_usb_dev_port *port)
{
  return port != NULL && port->state == OS_USB_STATE_CONFIGURED;
}

/* =========================================================================
 * Kernel-Managed Endpoint Open / Close / TX / RX / Stall / Abort (ADR-005)
 * ========================================================================= */

os_result os_usb_dev_ep_open(os_usb_dev_port *port,
                             os_usb_function *owner,
                             uint8_t ep_addr,
                             os_usb_ep_type type,
                             uint16_t mps)
{
  uint8_t ep_num = os_usb_ep_num(ep_addr);
  bool is_in = os_usb_ep_is_in(ep_addr);
  os_result res;

  if (port == NULL || !port->initialized || port->hw == NULL ||
      owner == NULL || ep_num == 0u ||
      ep_num >= port->config.max_endpoints || mps == 0u)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  if (is_in && port->ep_in_open[ep_num])
    {
      return usb_dev_res(OS_BUSY);
    }
  if (!is_in && port->ep_out_open[ep_num])
    {
      return usb_dev_res(OS_BUSY);
    }

  res = port->hw->ops->ep_open(port->hw, ep_addr, type, mps);
  if (res.code != OS_OK)
    {
      return usb_dev_norm_res(res);
    }

  if (is_in)
    {
      port->ep_in_owner[ep_num] = owner;
      port->ep_in_open[ep_num] = true;
    }
  else
    {
      port->ep_out_owner[ep_num] = owner;
      port->ep_out_open[ep_num] = true;
    }

  return OS_RESULT_OK;
}

void os_usb_dev_ep_close(os_usb_dev_port *port, uint8_t ep_addr)
{
  usb_dev_sync_priv *priv;
  uint8_t ep_num = os_usb_ep_num(ep_addr);
  bool is_in = os_usb_ep_is_in(ep_addr);
  os_dma_mapping map = OS_DMA_MAPPING_NONE;
  irqstate_t flags;

  if (port == NULL || !port->initialized || port->hw == NULL ||
      ep_num == 0u || ep_num >= port->config.max_endpoints)
    {
      return;
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (is_in)
    {
      port->ep_in_open[ep_num] = false;
      port->ep_in_owner[ep_num] = NULL;
      port->hw->ops->ep_abort(port->hw, ep_addr);
      port->hw->ops->ep_close(port->hw, ep_addr);
      map = port->ep_in_dma[ep_num];
      port->ep_in_dma[ep_num] = OS_DMA_MAPPING_NONE;
    }
  else
    {
      port->ep_out_open[ep_num] = false;
      port->ep_out_owner[ep_num] = NULL;
      port->hw->ops->ep_abort(port->hw, ep_addr);
      port->hw->ops->ep_close(port->hw, ep_addr);
      map = port->ep_out_dma[ep_num];
      port->ep_out_dma[ep_num] = OS_DMA_MAPPING_NONE;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (os_dma_mapping_is_active(&map))
    {
      (void)os_dma_mapping_release(&map);
    }
}

os_result os_usb_dev_ep_tx(os_usb_dev_port *port,
                           uint8_t ep_in,
                           const uint8_t *buf,
                           uint32_t len)
{
  usb_dev_sync_priv *priv;
  uint8_t ep_num = os_usb_ep_num(ep_in);
  os_dma_mapping map = OS_DMA_MAPPING_NONE;
  os_dma_mapping_info info;
  uint16_t hw_align;
  uint16_t eff_align;
  irqstate_t flags;
  os_result res;

  if (port == NULL || !port->initialized || port->hw == NULL ||
      !os_usb_ep_is_in(ep_in) || ep_num >= port->config.max_endpoints)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  if (len > 0u && buf == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  priv = usb_dev_priv(port);

  if (!port->use_dma)
    {
      flags = spin_lock_irqsave(&priv->lock);
      if (ep_num != 0u && !port->ep_in_open[ep_num])
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          return usb_dev_res(OS_DISCONNECTED);
        }
      res = port->hw->ops->ep_tx_irq(port->hw, ep_in, buf, len);
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_norm_res(res);
    }

  /* DMA mode: ZLP requires no memory transfer or DMA mapping */
  if (len == 0u)
    {
      flags = spin_lock_irqsave(&priv->lock);
      if (ep_num != 0u && !port->ep_in_open[ep_num])
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          return usb_dev_res(OS_DISCONNECTED);
        }
      if (os_dma_mapping_is_active(&port->ep_in_dma[ep_num]))
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          return usb_dev_res(OS_BUSY);
        }
      res = port->hw->ops->ep_tx_dma(port->hw, ep_in, 0u, 0u);
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_norm_res(res);
    }

  /* Pre-check before preparing DMA mapping */
  flags = spin_lock_irqsave(&priv->lock);
  if (ep_num != 0u && !port->ep_in_open[ep_num])
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_res(OS_DISCONNECTED);
    }
  if (os_dma_mapping_is_active(&port->ep_in_dma[ep_num]))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_res(OS_BUSY);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  hw_align = port->config.dma.tx_align_bytes > 0u
               ? port->config.dma.tx_align_bytes
               : 1u;
  eff_align = (((uintptr_t)buf % (uintptr_t)hw_align) == 0u) ? 1u : hw_align;

  res = os_dma_prepare_tx(port->config.dma.tx_master_id,
                          buf,
                          len,
                          eff_align,
                          false,
                          &map);
  if (res.code != OS_OK)
    {
      return usb_dev_norm_res(res);
    }

  res = os_dma_mapping_get_info(&map, &info);
  if (res.code != OS_OK)
    {
      (void)os_dma_mapping_release(&map);
      return usb_dev_norm_res(res);
    }

  /* Atomically re-verify endpoint state, install DMA mapping, and arm HW */
  flags = spin_lock_irqsave(&priv->lock);
  if (ep_num != 0u && !port->ep_in_open[ep_num])
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)os_dma_mapping_release(&map);
      return usb_dev_res(OS_DISCONNECTED);
    }
  if (os_dma_mapping_is_active(&port->ep_in_dma[ep_num]))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)os_dma_mapping_release(&map);
      return usb_dev_res(OS_BUSY);
    }

  port->ep_in_dma[ep_num] = map;
  res = port->hw->ops->ep_tx_dma(port->hw, ep_in, info.bus_addr, len);
  if (res.code != OS_OK)
    {
      port->ep_in_dma[ep_num] = OS_DMA_MAPPING_NONE;
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)os_dma_mapping_release(&map);
      return usb_dev_norm_res(res);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  return OS_RESULT_OK;
}

os_result os_usb_dev_ep_rx(os_usb_dev_port *port,
                           uint8_t ep_out,
                           uint8_t *buf,
                           uint32_t max_len)
{
  usb_dev_sync_priv *priv;
  uint8_t ep_num = os_usb_ep_num(ep_out);
  os_dma_mapping map = OS_DMA_MAPPING_NONE;
  os_dma_mapping_info info;
  uint16_t hw_align;
  irqstate_t flags;
  os_result res;

  if (port == NULL || !port->initialized || port->hw == NULL ||
      os_usb_ep_is_in(ep_out) || ep_num >= port->config.max_endpoints)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  if (max_len > 0u && buf == NULL)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  priv = usb_dev_priv(port);

  if (!port->use_dma)
    {
      flags = spin_lock_irqsave(&priv->lock);
      if (ep_num != 0u && !port->ep_out_open[ep_num])
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          return usb_dev_res(OS_DISCONNECTED);
        }
      res = port->hw->ops->ep_rx_irq(port->hw, ep_out, buf, max_len);
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_norm_res(res);
    }

  /* DMA mode: ZLP requires no memory transfer or DMA mapping */
  if (max_len == 0u)
    {
      flags = spin_lock_irqsave(&priv->lock);
      if (ep_num != 0u && !port->ep_out_open[ep_num])
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          return usb_dev_res(OS_DISCONNECTED);
        }
      if (os_dma_mapping_is_active(&port->ep_out_dma[ep_num]))
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          return usb_dev_res(OS_BUSY);
        }
      res = port->hw->ops->ep_rx_dma(port->hw, ep_out, 0u, 0u);
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_norm_res(res);
    }

  /* Pre-check before preparing DMA mapping */
  flags = spin_lock_irqsave(&priv->lock);
  if (ep_num != 0u && !port->ep_out_open[ep_num])
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_res(OS_DISCONNECTED);
    }
  if (os_dma_mapping_is_active(&port->ep_out_dma[ep_num]))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_dev_res(OS_BUSY);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  hw_align = port->config.dma.rx_align_bytes > 0u
               ? port->config.dma.rx_align_bytes
               : 1u;

  res = os_dma_prepare_rx(port->config.dma.rx_master_id,
                          buf,
                          max_len,
                          hw_align,
                          false,
                          &map);
  if (res.code != OS_OK)
    {
      return usb_dev_norm_res(res);
    }

  res = os_dma_mapping_get_info(&map, &info);
  if (res.code != OS_OK)
    {
      (void)os_dma_mapping_release(&map);
      return usb_dev_norm_res(res);
    }

  /* Atomically re-verify endpoint state, install DMA mapping, and arm HW */
  flags = spin_lock_irqsave(&priv->lock);
  if (ep_num != 0u && !port->ep_out_open[ep_num])
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)os_dma_mapping_release(&map);
      return usb_dev_res(OS_DISCONNECTED);
    }
  if (os_dma_mapping_is_active(&port->ep_out_dma[ep_num]))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)os_dma_mapping_release(&map);
      return usb_dev_res(OS_BUSY);
    }

  port->ep_out_dma[ep_num] = map;
  res = port->hw->ops->ep_rx_dma(port->hw, ep_out, info.bus_addr, max_len);
  if (res.code != OS_OK)
    {
      port->ep_out_dma[ep_num] = OS_DMA_MAPPING_NONE;
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)os_dma_mapping_release(&map);
      return usb_dev_norm_res(res);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  return OS_RESULT_OK;
}

os_result os_usb_dev_ep_stall(os_usb_dev_port *port,
                              uint8_t ep_addr,
                              bool stall)
{
  uint8_t ep_num = os_usb_ep_num(ep_addr);

  if (port == NULL || !port->initialized || port->hw == NULL ||
      ep_num >= port->config.max_endpoints)
    {
      return usb_dev_res(OS_INVALID_ARGUMENT);
    }

  return usb_dev_norm_res(port->hw->ops->ep_stall(port->hw, ep_addr, stall));
}

void os_usb_dev_ep_abort(os_usb_dev_port *port, uint8_t ep_addr)
{
  usb_dev_sync_priv *priv;
  uint8_t ep_num = os_usb_ep_num(ep_addr);
  bool is_in = os_usb_ep_is_in(ep_addr);
  os_dma_mapping map = OS_DMA_MAPPING_NONE;
  irqstate_t flags;

  if (port == NULL || !port->initialized || port->hw == NULL ||
      ep_num >= port->config.max_endpoints)
    {
      return;
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  port->hw->ops->ep_abort(port->hw, ep_addr);
  if (is_in)
    {
      map = port->ep_in_dma[ep_num];
      port->ep_in_dma[ep_num] = OS_DMA_MAPPING_NONE;
    }
  else
    {
      map = port->ep_out_dma[ep_num];
      port->ep_out_dma[ep_num] = OS_DMA_MAPPING_NONE;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (os_dma_mapping_is_active(&map))
    {
      (void)os_dma_mapping_release(&map);
    }
}

/* =========================================================================
 * UDC ISR Upcall Entrypoints
 * ========================================================================= */

void os_usb_udc_on_reset(os_usb_dev_port *port, os_usb_speed speed)
{
  usb_dev_sync_priv *priv;
  os_usb_function *fns[OS_USB_DEV_MAX_FUNCTIONS];
  uint8_t fn_count;
  uint8_t i;
  irqstate_t flags;

  if (port == NULL || !port->initialized || !port->soft_connected)
    {
      return;
    }

  priv = usb_dev_priv(port);

  /* Abort & release EP0 and all non-EP0 endpoints and DMA mappings */
  port->hw->ops->ep_abort(port->hw, os_usb_ep_addr_in(0u));
  port->hw->ops->ep_abort(port->hw, os_usb_ep_addr_out(0u));
  usb_dev_release_ep_dma(port, true, 0u, 0u, false);
  usb_dev_release_ep_dma(port, false, 0u, 0u, false);
  usb_dev_close_all_non_ep0(port);
  usb_dev_release_setup_dma(port);
  usb_ep0_reset(port);

  flags = spin_lock_irqsave(&priv->lock);
  port->state = OS_USB_STATE_DEFAULT;
  port->pre_suspend_state = OS_USB_STATE_DEFAULT;
  if (speed != OS_USB_SPEED_UNKNOWN)
    {
      port->speed = speed;
    }
  port->configuration = 0u;
  port->address = 0u;
  port->remote_wakeup_enabled = false;
  port->conn_generation++;
  port->reset_count++;
  fn_count = port->function_count;
  for (i = 0u; i < fn_count && i < OS_USB_DEV_MAX_FUNCTIONS; i++)
    {
      fns[i] = port->functions[i];
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  for (i = 0u; i < fn_count; i++)
    {
      if (fns[i] != NULL && fns[i]->ops != NULL && fns[i]->ops->on_reset != NULL)
        {
          fns[i]->ops->on_reset(fns[i]);
        }
    }

  (void)usb_dev_rearm_setup(port);
  usb_dev_notify_events(port, OS_USB_DEV_EV_RESET);
}

void os_usb_udc_on_disconnect(os_usb_dev_port *port)
{
  usb_dev_sync_priv *priv;
  os_usb_function *fns[OS_USB_DEV_MAX_FUNCTIONS];
  uint8_t fn_count;
  uint8_t i;
  irqstate_t flags;

  if (port == NULL || !port->initialized)
    {
      return;
    }

  priv = usb_dev_priv(port);

  port->hw->ops->ep_abort(port->hw, os_usb_ep_addr_in(0u));
  port->hw->ops->ep_abort(port->hw, os_usb_ep_addr_out(0u));
  usb_dev_release_ep_dma(port, true, 0u, 0u, false);
  usb_dev_release_ep_dma(port, false, 0u, 0u, false);
  usb_dev_close_all_non_ep0(port);
  usb_dev_release_setup_dma(port);
  usb_ep0_reset(port);

  flags = spin_lock_irqsave(&priv->lock);
  port->state = OS_USB_STATE_DETACHED;
  port->pre_suspend_state = OS_USB_STATE_DETACHED;
  port->speed = OS_USB_SPEED_UNKNOWN;
  port->configuration = 0u;
  port->address = 0u;
  port->remote_wakeup_enabled = false;
  port->conn_generation++;
  fn_count = port->function_count;
  for (i = 0u; i < fn_count && i < OS_USB_DEV_MAX_FUNCTIONS; i++)
    {
      fns[i] = port->functions[i];
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  for (i = 0u; i < fn_count; i++)
    {
      if (fns[i] != NULL && fns[i]->ops != NULL && fns[i]->ops->on_reset != NULL)
        {
          fns[i]->ops->on_reset(fns[i]);
        }
    }

  usb_dev_notify_events(port, OS_USB_DEV_EV_DISCONNECTED);
}

void os_usb_udc_on_suspend(os_usb_dev_port *port)
{
  usb_dev_sync_priv *priv;
  irqstate_t flags;
  bool changed = false;

  if (port == NULL || !port->initialized || !port->soft_connected)
    {
      return;
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (port->state != OS_USB_STATE_SUSPENDED &&
      port->state != OS_USB_STATE_DETACHED)
    {
      port->pre_suspend_state = port->state;
      port->state = OS_USB_STATE_SUSPENDED;
      changed = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (changed)
    {
      usb_dev_notify_events(port, OS_USB_DEV_EV_SUSPENDED);
    }
}

void os_usb_udc_on_resume(os_usb_dev_port *port)
{
  usb_dev_sync_priv *priv;
  irqstate_t flags;
  bool changed = false;

  if (port == NULL || !port->initialized || !port->soft_connected)
    {
      return;
    }

  priv = usb_dev_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (port->state == OS_USB_STATE_SUSPENDED)
    {
      port->state = port->pre_suspend_state != OS_USB_STATE_DETACHED
                      ? port->pre_suspend_state
                      : OS_USB_STATE_DEFAULT;
      changed = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (changed)
    {
      usb_dev_notify_events(port, OS_USB_DEV_EV_RESUMED);
    }
}

void os_usb_udc_on_setup(os_usb_dev_port *port, const uint8_t *setup_8b)
{
  uint8_t raw[8];
  const uint8_t *src;

  if (port == NULL || !port->initialized || !port->soft_connected)
    {
      return;
    }

  if (port->use_dma)
    {
      usb_dev_sync_priv *priv = usb_dev_priv(port);
      os_dma_mapping ep0_out_map;
      irqstate_t flags;
      uintptr_t hint = (uintptr_t)setup_8b;
      uintptr_t setup_bus_addr = 0u;
      uint32_t setup_bus_len = 0u;
      uintptr_t ep0_bus_addr = 0u;
      uint32_t ep0_bus_len = 0u;
      const uint8_t *ep0_rx_cpu = port->config.ep0_buf;

      if (port->setup_dma_active && os_dma_mapping_is_active(&port->setup_dma_map))
        {
          os_dma_mapping map = port->setup_dma_map;
          os_dma_mapping_info setup_info;
          setup_bus_addr = port->setup_dma_addr;
          setup_bus_len = port->config.setup_dma_buf_bytes;
          if (os_dma_mapping_get_info(&map, &setup_info).code == OS_OK)
            {
              setup_bus_addr = setup_info.bus_addr;
              if (setup_info.length > 0u)
                {
                  setup_bus_len = setup_info.length;
                }
            }
          port->setup_dma_map = OS_DMA_MAPPING_NONE;
          port->setup_dma_addr = 0u;
          port->setup_dma_active = false;
          (void)os_dma_mapping_complete(&map,
                                        port->config.setup_dma_buf_bytes,
                                        true);
          (void)os_dma_mapping_release(&map);
        }

      /* If Host preempted an active EP0 DATA_OUT or STATUS_OUT with a new
       * SETUP, DWC2 DMA writes the 8B SETUP packet at DOEPDMA0 inside ep0_buf;
       * record its DMA bus_addr/len, then invalidate and release ep_out_dma[0]
       * before reading the SETUP packet via the CPU address.
       */
      flags = spin_lock_irqsave(&priv->lock);
      ep0_out_map = port->ep_out_dma[0];
      port->ep_out_dma[0] = OS_DMA_MAPPING_NONE;
      spin_unlock_irqrestore(&priv->lock, flags);

      if (os_dma_mapping_is_active(&ep0_out_map))
        {
          os_dma_mapping_info ep0_info;
          uint32_t valid_len = OS_USB_EP0_MPS;
          if (os_dma_mapping_get_info(&ep0_out_map, &ep0_info).code == OS_OK)
            {
              ep0_bus_addr = ep0_info.bus_addr;
              if (ep0_info.length > 0u)
                {
                  valid_len = ep0_info.length;
                  ep0_bus_len = ep0_info.length;
                }
              else
                {
                  ep0_bus_len = valid_len;
                }
              if (port->ep0_stage == OS_USB_EP0_DATA_OUT &&
                  port->ep0_out_received <= port->config.ep0_buf_bytes)
                {
                  ep0_rx_cpu = port->config.ep0_buf + port->ep0_out_received;
                }
            }
          (void)os_dma_mapping_complete(&ep0_out_map, valid_len, true);
          (void)os_dma_mapping_release(&ep0_out_map);
        }

      src = port->config.setup_dma_buf;
      if (setup_8b != NULL)
        {
          bool matched = false;

          if (port->config.setup_dma_buf != NULL &&
              setup_bus_addr != 0u &&
              setup_bus_len >= 8u &&
              port->config.setup_dma_buf_bytes >= 8u &&
              hint >= setup_bus_addr)
            {
              uintptr_t off = hint - setup_bus_addr;
              uint32_t max_span = setup_bus_len < port->config.setup_dma_buf_bytes
                                    ? setup_bus_len
                                    : port->config.setup_dma_buf_bytes;
              if (off <= (uintptr_t)16u &&
                  off <= (uintptr_t)(max_span - 8u) &&
                  (off & (uintptr_t)7u) == 0u)
                {
                  src = port->config.setup_dma_buf + off;
                  matched = true;
                }
            }

          if (!matched &&
              ep0_rx_cpu != NULL &&
              ep0_bus_addr != 0u &&
              ep0_bus_len >= 8u &&
              hint >= ep0_bus_addr)
            {
              uintptr_t off = hint - ep0_bus_addr;
              uintptr_t cpu_rem = (uintptr_t)(port->config.ep0_buf +
                                              port->config.ep0_buf_bytes -
                                              ep0_rx_cpu);
              uintptr_t max_span = (uintptr_t)ep0_bus_len < cpu_rem
                                     ? (uintptr_t)ep0_bus_len
                                     : cpu_rem;
              if (max_span >= 8u && off <= max_span - 8u)
                {
                  src = ep0_rx_cpu + off;
                }
            }
        }
    }
  else
    {
      src = setup_8b;
    }

  if (src == NULL)
    {
      return;
    }

  memcpy(raw, src, sizeof(raw));
  usb_ep0_handle_setup(port, raw);
}

void os_usb_udc_on_ep_in_done(os_usb_dev_port *port,
                              uint8_t ep_in,
                              uint32_t xferred)
{
  uint8_t ep_num = os_usb_ep_num(ep_in);
  os_usb_function *fn;

  if (port == NULL || !port->initialized ||
      ep_num >= port->config.max_endpoints)
    {
      return;
    }

  usb_dev_release_ep_dma(port, true, ep_num, xferred, true);

  if (ep_num == 0u)
    {
      usb_ep0_on_in_done(port, xferred);
      return;
    }

  fn = port->ep_in_open[ep_num] ? port->ep_in_owner[ep_num] : NULL;
  if (fn != NULL && fn->ops != NULL && fn->ops->on_ep_in_done != NULL)
    {
      fn->ops->on_ep_in_done(fn, ep_in, xferred);
    }
}

void os_usb_udc_on_ep_out_done(os_usb_dev_port *port,
                               uint8_t ep_out,
                               uint32_t xferred)
{
  uint8_t ep_num = os_usb_ep_num(ep_out);
  os_usb_function *fn;

  if (port == NULL || !port->initialized ||
      ep_num >= port->config.max_endpoints)
    {
      return;
    }

  usb_dev_release_ep_dma(port, false, ep_num, xferred, true);

  if (ep_num == 0u)
    {
      usb_ep0_on_out_done(port, xferred);
      return;
    }

  fn = port->ep_out_open[ep_num] ? port->ep_out_owner[ep_num] : NULL;
  if (fn != NULL && fn->ops != NULL && fn->ops->on_ep_out_done != NULL)
    {
      fn->ops->on_ep_out_done(fn, ep_out, xferred);
    }
}
