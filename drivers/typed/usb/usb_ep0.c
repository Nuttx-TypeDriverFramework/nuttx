#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/usb/usb_internal.h>

#include <string.h>

/* =========================================================================
 * EP0 Control State Helpers (All Entrypoints Run Under bus_ref)
 * ========================================================================= */

void usb_ep0_reset_locked(os_usb_dev_port *port,
                          bool clear_setup_armed,
                          bool restore_pending_addr)
{
  if (restore_pending_addr && port->has_pending_address &&
      usb_dev_is_connected_locked(port) && port->hw != NULL &&
      port->hw->ops != NULL && port->hw->ops->set_address != NULL &&
      port->hw->set_address_pre_status)
    {
      (void)port->hw->ops->set_address(port->hw, port->address);
    }
  port->has_pending_address = false;
  port->pending_address = 0u;
  port->ep0_stage = OS_USB_EP0_IDLE;
  memset(&port->ep0_setup, 0, sizeof(port->ep0_setup));
  port->ep0_in_ptr = NULL;
  port->ep0_in_rem = 0u;
  port->ep0_out_expected = 0u;
  port->ep0_out_received = 0u;
  port->ep0_out_fn = NULL;
  port->ep0_in_need_zlp = false;
  port->ep0_in_other_speed = false;
  if (clear_setup_armed)
    {
      port->ep0_setup_armed = false;
    }
}

void usb_ep0_stall(os_usb_dev_port *port)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  bool active;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  active = usb_dev_is_connected_locked(port);
  if (active)
    {
      port->ep0_stall_count++;
      usb_ep0_reset_locked(port, true, true);
      if (port->hw != NULL && port->hw->ops != NULL)
        {
          (void)port->hw->ops->ep_stall(port->hw, os_usb_ep_addr_in(0u), true);
          (void)port->hw->ops->ep_stall(port->hw, os_usb_ep_addr_out(0u), true);
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  if (active)
    {
      (void)usb_dev_arm_setup(port);
    }
}

static bool ep0_set_stage(os_usb_dev_port *port, os_usb_ep0_stage stage)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  irqstate_t flags = spin_lock_irqsave(&priv->lock);
  bool active = usb_dev_is_connected_locked(port);

  if (active)
    {
      port->ep0_stage = stage;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  return active;
}

static void ep0_maybe_arm_setup(os_usb_dev_port *port, os_usb_ep0_stage stage)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  irqstate_t flags = spin_lock_irqsave(&priv->lock);
  bool need = usb_dev_is_connected_locked(port) &&
              port->ep0_stage == stage && !port->ep0_setup_armed;

  spin_unlock_irqrestore(&priv->lock, flags);
  if (need)
    {
      (void)usb_dev_arm_setup(port);
    }
}

static void ep0_transmit_status_in(os_usb_dev_port *port)
{
  if (usb_dev_ep0_tx(port, NULL, 0u).code != OS_OK)
    {
      usb_ep0_stall(port);
      return;
    }
  ep0_maybe_arm_setup(port, OS_USB_EP0_STATUS_IN);
}

static void ep0_send_status_in(os_usb_dev_port *port)
{
  if (!ep0_set_stage(port, OS_USB_EP0_STATUS_IN))
    {
      return;
    }
  ep0_transmit_status_in(port);
}

static void ep0_arm_status_out(os_usb_dev_port *port)
{
  if (!ep0_set_stage(port, OS_USB_EP0_STATUS_OUT))
    {
      return;
    }
  /* DMA mode arms a full 64 B ep0_buf slot to absorb any preemptive SETUP */
  if (usb_dev_ep0_rx(port, 0u, port->use_dma ? OS_USB_EP0_MPS : 0u).code !=
      OS_OK)
    {
      usb_ep0_stall(port);
    }
}

static void ep0_send_next_in_chunk(os_usb_dev_port *port)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  const uint8_t *tx_ptr = NULL;
  uint32_t chunk = 0u;
  bool patch_other = false;
  bool active;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  active = usb_dev_is_connected_locked(port);
  if (active)
    {
      chunk = port->ep0_in_rem > OS_USB_EP0_MPS
                ? OS_USB_EP0_MPS : port->ep0_in_rem;
      tx_ptr = port->ep0_in_ptr;
      patch_other = port->ep0_in_other_speed;
      port->ep0_in_other_speed = false;
      port->ep0_stage = OS_USB_EP0_DATA_IN;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  if (!active)
    {
      return;
    }

  if (patch_other)
    {
      memmove(port->config.ep0_buf, tx_ptr, chunk);
      if (chunk >= 2u)
        {
          port->config.ep0_buf[OS_USB_DESC_OFF_TYPE] =
            OS_USB_DESC_OTHER_SPEED_CONFIGURATION;
        }
      tx_ptr = port->config.ep0_buf;
    }
  if (usb_dev_ep0_tx(port, tx_ptr, chunk).code != OS_OK)
    {
      usb_ep0_stall(port);
    }
}

static void ep0_start_in(os_usb_dev_port *port, const uint8_t *data,
                         uint32_t len, bool is_other_speed)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  uint32_t req_len = 0u;
  uint32_t xfer_len = 0u;
  bool active;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  active = usb_dev_is_connected_locked(port);
  if (active)
    {
      req_len = port->ep0_setup.w_length;
      if (req_len > 0u)
        {
          xfer_len = len < req_len ? len : req_len;
          port->ep0_in_ptr = data;
          port->ep0_in_rem = xfer_len;
          port->ep0_in_other_speed = is_other_speed;
          port->ep0_in_need_zlp = (xfer_len > 0u) && (xfer_len < req_len) &&
                                  ((xfer_len % OS_USB_EP0_MPS) == 0u);
          if (xfer_len == 0u)
            {
              port->ep0_stage = OS_USB_EP0_DATA_IN;
            }
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  if (!active)
    {
      return;
    }
  if (req_len == 0u)
    {
      ep0_send_status_in(port);
      return;
    }
  if (xfer_len == 0u)
    {
      if (usb_dev_ep0_tx(port, NULL, 0u).code != OS_OK)
        {
          usb_ep0_stall(port);
          return;
        }
    }
  else
    {
      ep0_send_next_in_chunk(port);
    }
  ep0_maybe_arm_setup(port, OS_USB_EP0_DATA_IN);
}

static void ep0_arm_next_out_chunk(os_usb_dev_port *port)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  uint32_t expected = 0u;
  uint32_t received = 0u;
  uint32_t arm_len;
  bool active;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  active = usb_dev_is_connected_locked(port) &&
           port->ep0_stage == OS_USB_EP0_DATA_OUT &&
           port->ep0_out_fn != NULL;
  if (active)
    {
      expected = port->ep0_out_expected;
      received = port->ep0_out_received;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  if (!active)
    {
      return;
    }

  if (port->use_dma)
    {
      arm_len = OS_USB_EP0_MPS;
      if (received > port->config.ep0_buf_bytes ||
          OS_USB_EP0_MPS > port->config.ep0_buf_bytes - received)
        {
          usb_ep0_stall(port);
          return;
        }
    }
  else
    {
      uint32_t rem = expected - received;
      arm_len = rem > OS_USB_EP0_MPS ? OS_USB_EP0_MPS : rem;
    }

  if (usb_dev_ep0_rx(port, received, arm_len).code != OS_OK)
    {
      usb_ep0_stall(port);
    }
}

/* =========================================================================
 * Descriptor Lookup & Standard Chapter 9 Requests
 * ========================================================================= */

static bool find_string_desc(const os_dtb_bytes *table, uint8_t index,
                             const uint8_t **out_ptr, uint32_t *out_len)
{
  uint32_t off = 0u;
  uint32_t cur = 0u;

  while (off < table->len)
    {
      uint8_t b_len = table->data[off + OS_USB_DESC_OFF_LENGTH];
      if (cur == (uint32_t)index)
        {
          *out_ptr = table->data + off;
          *out_len = (uint32_t)b_len;
          return true;
        }
      off += (uint32_t)b_len;
      cur++;
    }
  return false;
}

static void ep0_handle_get_descriptor(os_usb_dev_port *port,
                                      const os_usb_setup_packet *s)
{
  const os_usb_dev_family_config_t *cfg = &port->config;
  uint8_t dtype = (uint8_t)(s->w_value >> 8);
  uint8_t didx = (uint8_t)(s->w_value & 0xFFu);
  os_usb_speed spd = usb_dev_speed_load_acq(port);
  const uint8_t *ptr = NULL;
  uint32_t len = 0u;
  bool other_spd = false;

  if (dtype != OS_USB_DESC_STRING && (didx != 0u || s->w_index != 0u))
    {
      usb_ep0_stall(port);
      return;
    }

  switch (dtype)
    {
      case OS_USB_DESC_DEVICE:
        ptr = cfg->device_desc.data;
        len = cfg->device_desc.len;
        break;

      case OS_USB_DESC_CONFIGURATION:
        {
          const os_dtb_bytes *d =
            (spd == OS_USB_SPEED_HIGH && cfg->hs_config_desc.len > 0u)
              ? &cfg->hs_config_desc : &cfg->fs_config_desc;
          ptr = d->data;
          len = d->len;
          break;
        }

      case OS_USB_DESC_STRING:
        if (didx != 0u && didx == port->i_serial_number &&
            port->serial_desc_len > 0u)
          {
            ptr = port->serial_desc;
            len = (uint32_t)port->serial_desc_len;
          }
        else if (!find_string_desc(&cfg->string_table, didx, &ptr, &len))
          {
            ptr = NULL;
          }
        break;

      case OS_USB_DESC_DEVICE_QUALIFIER:
        if (cfg->device_qualifier_desc.len == OS_USB_DEV_QUAL_DESC_LEN)
          {
            ptr = cfg->device_qualifier_desc.data;
            len = cfg->device_qualifier_desc.len;
          }
        break;

      case OS_USB_DESC_OTHER_SPEED_CONFIGURATION:
        if (cfg->hs_capable && cfg->hs_config_desc.len > 0u)
          {
            const os_dtb_bytes *d = (spd == OS_USB_SPEED_HIGH)
                                      ? &cfg->fs_config_desc
                                      : &cfg->hs_config_desc;
            ptr = d->data;
            len = d->len;
            other_spd = true;
          }
        break;

      case OS_USB_DESC_BOS:
        if (cfg->bos_desc.len > 0u)
          {
            ptr = cfg->bos_desc.data;
            len = cfg->bos_desc.len;
          }
        break;

      default:
        break;
    }

  if (ptr == NULL)
    {
      usb_ep0_stall(port);
      return;
    }
  ep0_start_in(port, ptr, len, other_spd);
}

static void ep0_handle_get_status(os_usb_dev_port *port,
                                  const os_usb_setup_packet *s)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  uint8_t recip = s->bm_request_type & OS_USB_REQ_RECIP_MASK;
  uint16_t status = 0u;
  bool connected;
  bool valid = false;
  irqstate_t flags;

  if ((s->bm_request_type & OS_USB_REQ_DIR_MASK) != OS_USB_REQ_DIR_IN ||
      s->w_value != 0u || s->w_length != 2u)
    {
      usb_ep0_stall(port);
      return;
    }

  flags = spin_lock_irqsave(&priv->lock);
  connected = usb_dev_is_connected_locked(port);
  if (connected)
    {
      if (recip == OS_USB_REQ_RECIP_DEVICE && s->w_index == 0u)
        {
          status = (uint16_t)((port->self_powered ? 0x0001u : 0u) |
                              (port->remote_wakeup_enabled ? 0x0002u : 0u));
          valid = true;
        }
      else if (recip == OS_USB_REQ_RECIP_INTERFACE &&
               usb_dev_state_load_acq(port) == OS_USB_STATE_CONFIGURED &&
               s->w_index <= 0xFFu &&
               usb_dev_find_function_by_iface(port, (uint8_t)s->w_index) !=
                 NULL)
        {
          valid = true;
        }
      else if (recip == OS_USB_REQ_RECIP_ENDPOINT &&
               (s->w_index & 0xFF70u) == 0u)
        {
          uint8_t ep_addr = (uint8_t)(s->w_index & 0xFFu);
          uint8_t ep_num = os_usb_ep_num(ep_addr);
          if (ep_num < port->config.max_endpoints &&
              usb_dev_ep_ready_locked(port, os_usb_ep_is_in(ep_addr), ep_num) &&
              (ep_num == 0u ||
               usb_dev_state_load_acq(port) == OS_USB_STATE_CONFIGURED))
            {
              valid = true;
              status = port->hw->ops->ep_is_stalled(port->hw, ep_addr)
                         ? 0x0001u : 0u;
            }
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (!connected)
    {
      return;
    }
  if (!valid)
    {
      usb_ep0_stall(port);
      return;
    }
  os_usb_put_le16(port->config.ep0_buf, status);
  ep0_start_in(port, port->config.ep0_buf, 2u, false);
}

static void ep0_handle_feature(os_usb_dev_port *port,
                               const os_usb_setup_packet *s,
                               bool set)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  uint8_t recip = s->bm_request_type & OS_USB_REQ_RECIP_MASK;
  irqstate_t flags;

  if ((s->bm_request_type & OS_USB_REQ_DIR_MASK) != OS_USB_REQ_DIR_OUT ||
      s->w_length != 0u)
    {
      goto stall;
    }

  if (recip == OS_USB_REQ_RECIP_DEVICE)
    {
      bool active;
      if (s->w_value != OS_USB_FEAT_DEVICE_REMOTE_WAKEUP || s->w_index != 0u ||
          (port->config.fs_config_desc.data[7] & 0x20u) == 0u)
        {
          goto stall;
        }
      flags = spin_lock_irqsave(&priv->lock);
      active = usb_dev_is_connected_locked(port);
      if (active)
        {
          port->remote_wakeup_enabled = set;
        }
      spin_unlock_irqrestore(&priv->lock, flags);
      if (active)
        {
          ep0_send_status_in(port);
        }
      return;
    }

  if (recip == OS_USB_REQ_RECIP_ENDPOINT &&
      s->w_value == OS_USB_FEAT_ENDPOINT_HALT)
    {
      uint8_t ep_addr = (uint8_t)(s->w_index & 0xFFu);
      uint8_t ep_num = os_usb_ep_num(ep_addr);
      os_usb_function *owner = NULL;
      void (*cb)(os_usb_function *, uint8_t) = NULL;

      if ((s->w_index & 0xFF70u) != 0u || ep_num >= port->config.max_endpoints)
        {
          goto stall;
        }
      if (ep_num == 0u)
        {
          if (set)
            {
              goto stall;
            }
          (void)usb_dev_ep0_stall(port, ep_addr, false);
          ep0_send_status_in(port);
          return;
        }
      if (usb_dev_state_load_acq(port) != OS_USB_STATE_CONFIGURED ||
          usb_dev_ep_feature_halt_ep0(port, ep_addr, set,
                                      &owner, &cb).code != OS_OK)
        {
          goto stall;
        }
      if (!set && cb != NULL)
        {
          cb(owner, ep_addr);
        }
      if (usb_dev_is_connected(port))
        {
          ep0_send_status_in(port);
        }
      return;
    }

stall:
  usb_ep0_stall(port);
}

static void ep0_deactivate_functions(os_usb_dev_port *port, uint8_t count,
                                     os_usb_speed spd)
{
  uint8_t idx;

  for (idx = 0u; idx < count; idx++)
    {
      os_usb_function *fn = port->functions[idx];
      if (fn != NULL && fn->ops != NULL && fn->ops->set_config != NULL)
        {
          (void)fn->ops->set_config(fn, false, spd);
        }
    }
}

static bool ep0_commit_config_state(os_usb_dev_port *port, uint8_t cfg_val)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  irqstate_t flags = spin_lock_irqsave(&priv->lock);
  bool active = usb_dev_is_connected_locked(port);

  if (active)
    {
      port->configuration = cfg_val;
      usb_dev_state_store_rel(
        port, cfg_val != 0u
                ? OS_USB_STATE_CONFIGURED
                : (port->address != 0u ? OS_USB_STATE_ADDRESS
                                       : OS_USB_STATE_DEFAULT));
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  return active;
}

static void ep0_handle_set_configuration(os_usb_dev_port *port,
                                         const os_usb_setup_packet *s)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  os_usb_speed spd = usb_dev_speed_load_acq(port);
  uint8_t expected = port->config.fs_config_desc.data[5];
  uint8_t cfg_val = (uint8_t)s->w_value;
  uint8_t cur_cfg;
  uint8_t idx;
  bool active;
  bool bad_state = false;
  irqstate_t flags;

  expected = expected != 0u ? expected : 1u;
  if (s->bm_request_type != 0x00u || s->w_index != 0u || s->w_length != 0u ||
      s->w_value > 0xFFu || (cfg_val != 0u && cfg_val != expected))
    {
      usb_ep0_stall(port);
      return;
    }

  flags = spin_lock_irqsave(&priv->lock);
  active = usb_dev_is_connected_locked(port);
  cur_cfg = port->configuration;
  if (active)
    {
      os_usb_device_state st = usb_dev_state_load_acq(port);
      bad_state = (st != OS_USB_STATE_ADDRESS &&
                   st != OS_USB_STATE_CONFIGURED);
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  if (!active)
    {
      return;
    }
  if (bad_state)
    {
      usb_ep0_stall(port);
      return;
    }

  /* functions[] is immutable while bus_ref > 0 (zero stack snapshot) */
  if (cur_cfg != 0u)
    {
      ep0_deactivate_functions(port, port->function_count, spd);
      if (!usb_dev_is_connected(port))
        {
          return;
        }
      usb_dev_close_all_non_ep0(port);
    }

  if (cfg_val == 0u)
    {
      if (ep0_commit_config_state(port, 0u))
        {
          ep0_send_status_in(port);
        }
      return;
    }

  for (idx = 0u; idx < port->function_count; idx++)
    {
      os_usb_function *fn = port->functions[idx];
      if (fn != NULL && fn->ops != NULL && fn->ops->set_config != NULL &&
          fn->ops->set_config(fn, true, spd).code != OS_OK)
        {
          ep0_deactivate_functions(port, idx, spd);
          if (usb_dev_is_connected(port))
            {
              usb_dev_close_all_non_ep0(port);
              if (ep0_commit_config_state(port, 0u))
                {
                  usb_ep0_stall(port);
                }
            }
          return;
        }
    }

  if (ep0_commit_config_state(port, cfg_val))
    {
      ep0_send_status_in(port);
      if (usb_dev_is_connected(port))
        {
          usb_dev_notify_events(port, OS_USB_DEV_EV_CONFIGURED);
        }
    }
}

static void ep0_handle_standard(os_usb_dev_port *port,
                                const os_usb_setup_packet *s)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  irqstate_t flags;

  switch (s->b_request)
    {
      case OS_USB_REQ_GET_STATUS:
        ep0_handle_get_status(port, s);
        return;

      case OS_USB_REQ_CLEAR_FEATURE:
      case OS_USB_REQ_SET_FEATURE:
        ep0_handle_feature(port, s, s->b_request == OS_USB_REQ_SET_FEATURE);
        return;

      case OS_USB_REQ_SET_ADDRESS:
        {
          uint8_t addr = (uint8_t)s->w_value;
          os_result res;
          bool active;

          if (s->bm_request_type != 0x00u || s->w_value > 127u ||
              s->w_index != 0u || s->w_length != 0u)
            {
              goto stall;
            }
          /* Controllers with set_address_pre_status latch the address register
           * before Status IN; others apply pending_address when Status IN ends.
           */
          flags = spin_lock_irqsave(&priv->lock);
          active = usb_dev_is_connected_locked(port);
          if (!active)
            {
              res = usb_dev_res(OS_DISCONNECTED);
            }
          else if (port->configuration != 0u)
            {
              res = usb_dev_res(OS_UNSUPPORTED);
            }
          else if (port->hw->set_address_pre_status)
            {
              res = port->hw->ops->set_address(port->hw, addr);
            }
          else
            {
              res = OS_RESULT_OK;
            }
          if (active && res.code == OS_OK)
            {
              port->pending_address = addr;
              port->has_pending_address = true;
              port->ep0_stage = OS_USB_EP0_STATUS_IN;
            }
          spin_unlock_irqrestore(&priv->lock, flags);
          if (!active)
            {
              return;
            }
          if (res.code != OS_OK)
            {
              goto stall;
            }
          ep0_transmit_status_in(port);
          return;
        }

      case OS_USB_REQ_GET_DESCRIPTOR:
        if (s->bm_request_type != 0x80u)
          {
            goto stall;
          }
        ep0_handle_get_descriptor(port, s);
        return;

      case OS_USB_REQ_GET_CONFIGURATION:
        {
          uint8_t cfg_val;
          bool active;
          if (s->bm_request_type != 0x80u || s->w_value != 0u ||
              s->w_index != 0u || s->w_length != 1u)
            {
              goto stall;
            }
          flags = spin_lock_irqsave(&priv->lock);
          active = usb_dev_is_connected_locked(port);
          cfg_val = port->configuration;
          spin_unlock_irqrestore(&priv->lock, flags);
          if (active)
            {
              port->config.ep0_buf[0] = cfg_val;
              ep0_start_in(port, port->config.ep0_buf, 1u, false);
            }
          return;
        }

      case OS_USB_REQ_SET_CONFIGURATION:
        ep0_handle_set_configuration(port, s);
        return;

      case OS_USB_REQ_GET_INTERFACE:
      case OS_USB_REQ_SET_INTERFACE:
        {
          bool is_get = (s->b_request == OS_USB_REQ_GET_INTERFACE);
          os_usb_function *fn;
          uint8_t alt = is_get ? 0u : (uint8_t)s->w_value;

          if (usb_dev_state_load_acq(port) != OS_USB_STATE_CONFIGURED ||
              s->w_index > 0xFFu ||
              (is_get ? (s->bm_request_type != 0x81u || s->w_value != 0u ||
                         s->w_length != 1u)
                      : (s->bm_request_type != 0x01u || s->w_value > 0xFFu ||
                         s->w_length != 0u)))
            {
              goto stall;
            }
          fn = usb_dev_find_function_by_iface(port, (uint8_t)s->w_index);
          if (fn == NULL)
            {
              goto stall;
            }
          if (is_get)
            {
              if (fn->ops != NULL && fn->ops->get_interface != NULL)
                {
                  os_result r = fn->ops->get_interface(fn, (uint8_t)s->w_index,
                                                       &alt);
                  if (!usb_dev_is_connected(port))
                    {
                      return;
                    }
                  if (r.code != OS_OK)
                    {
                      goto stall;
                    }
                }
              port->config.ep0_buf[0] = alt;
              ep0_start_in(port, port->config.ep0_buf, 1u, false);
            }
          else
            {
              if (fn->ops != NULL && fn->ops->set_interface != NULL)
                {
                  os_result r = fn->ops->set_interface(fn, (uint8_t)s->w_index,
                                                       alt);
                  if (!usb_dev_is_connected(port))
                    {
                      return;
                    }
                  if (r.code != OS_OK)
                    {
                      goto stall;
                    }
                }
              else if (alt != 0u)
                {
                  goto stall;
                }
              ep0_send_status_in(port);
            }
          return;
        }

      default:
        break;
    }

stall:
  usb_ep0_stall(port);
}

/* =========================================================================
 * Vendor (MS OS 2.0) & Class Requests
 * ========================================================================= */

static void ep0_handle_vendor(os_usb_dev_port *port,
                              const os_usb_setup_packet *s)
{
  const os_usb_dev_family_config_t *cfg = &port->config;

  if (s->bm_request_type == 0xC0u && cfg->msos20_desc.len > 0u &&
      cfg->msos20_vendor_code != 0u && s->b_request == cfg->msos20_vendor_code &&
      s->w_value == 0u && s->w_index == OS_USB_MSOS20_INDEX_GET_DESC_SET)
    {
      ep0_start_in(port, cfg->msos20_desc.data, cfg->msos20_desc.len, false);
      return;
    }
  usb_ep0_stall(port);
}

static void ep0_handle_class(os_usb_dev_port *port,
                             const os_usb_setup_packet *s)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  uint8_t recip = s->bm_request_type & OS_USB_REQ_RECIP_MASK;
  bool dir_in = (s->bm_request_type & OS_USB_REQ_DIR_MASK) == OS_USB_REQ_DIR_IN;
  os_usb_function *fn = NULL;
  bool active;
  bool armed_out = false;
  uint32_t out_len = 0u;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  active = usb_dev_is_connected_locked(port);
  if (active && s->w_index <= 0xFFu)
    {
      if (recip == OS_USB_REQ_RECIP_INTERFACE &&
          usb_dev_state_load_acq(port) == OS_USB_STATE_CONFIGURED)
        {
          fn = usb_dev_find_function_by_iface(port, (uint8_t)s->w_index);
        }
      else if (recip == OS_USB_REQ_RECIP_ENDPOINT &&
               (s->w_index & 0xFF70u) == 0u)
        {
          fn = usb_dev_find_function_by_ep(port, (uint8_t)s->w_index);
        }
    }
  if (fn == NULL || fn->ops == NULL || fn->ops->class_setup == NULL)
    {
      fn = NULL;
    }
  else if (!dir_in && s->w_length > 0u)
    {
      if ((uint32_t)s->w_length > port->config.ep0_buf_bytes)
        {
          fn = NULL;
        }
      else
        {
          port->ep0_out_expected = (uint32_t)s->w_length;
          port->ep0_out_received = 0u;
          port->ep0_out_fn = fn;
          port->ep0_stage = OS_USB_EP0_DATA_OUT;
          armed_out = true;
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (!active)
    {
      return;
    }
  if (fn == NULL)
    {
      usb_ep0_stall(port);
      return;
    }
  if (armed_out)
    {
      ep0_arm_next_out_chunk(port);
      return;
    }

  if (dir_in)
    {
      uint32_t cap = s->w_length < port->config.ep0_buf_bytes
                       ? (uint32_t)s->w_length : port->config.ep0_buf_bytes;
      os_result r = fn->ops->class_setup(fn, s, port->config.ep0_buf,
                                         cap, &out_len);
      if (usb_dev_is_connected(port))
        {
          if (r.code == OS_OK && out_len <= cap)
            {
              ep0_start_in(port, port->config.ep0_buf, out_len, false);
            }
          else
            {
              usb_ep0_stall(port);
            }
        }
      return;
    }

  {
    os_result r = fn->ops->class_setup(fn, s, NULL, 0u, &out_len);
    if (usb_dev_is_connected(port))
      {
        if (r.code == OS_OK)
          {
            ep0_send_status_in(port);
          }
        else
          {
            usb_ep0_stall(port);
          }
      }
  }
}

/* =========================================================================
 * Internal EP0 Entrypoints Called From usb_dev.c
 * ========================================================================= */

void usb_ep0_handle_setup(os_usb_dev_port *port, const uint8_t setup_8b[8])
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  os_usb_setup_packet s;
  bool active;
  irqstate_t flags;

  os_usb_parse_setup(setup_8b, &s);

  flags = spin_lock_irqsave(&priv->lock);
  active = usb_dev_is_connected_locked(port);
  if (active)
    {
      if (port->ep0_stage != OS_USB_EP0_IDLE || port->has_pending_address)
        {
          usb_dev_ep0_abort_locked(port, true, true);
          usb_ep0_reset_locked(port, true, true);
        }
      port->ep0_setup = s;
      port->ep0_setup_count++;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  if (!active)
    {
      return;
    }

  switch (s.bm_request_type & OS_USB_REQ_TYPE_MASK)
    {
      case OS_USB_REQ_TYPE_STANDARD:
        ep0_handle_standard(port, &s);
        return;

      case OS_USB_REQ_TYPE_VENDOR:
        ep0_handle_vendor(port, &s);
        return;

      case OS_USB_REQ_TYPE_CLASS:
        ep0_handle_class(port, &s);
        return;

      default:
        usb_ep0_stall(port);
        return;
    }
}

void usb_ep0_on_in_done(os_usb_dev_port *port, uint32_t xferred)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  uint32_t rem = 0u;
  bool send_zlp = false;
  bool rearm = false;
  bool is_data_in = false;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  if (usb_dev_is_connected_locked(port))
    {
      if (port->ep0_stage == OS_USB_EP0_STATUS_IN)
        {
          bool keep_armed = port->use_dma && port->ep0_setup_armed;
          bool had_pending = port->has_pending_address;
          uint8_t pending_addr = port->pending_address;
          port->has_pending_address = false;
          port->pending_address = 0u;
          usb_ep0_reset_locked(port, !keep_armed, false);
          if (had_pending && port->hw != NULL && port->hw->ops != NULL)
            {
              bool commit = port->hw->set_address_pre_status;
              if (!commit && port->hw->ops->set_address != NULL)
                {
                  commit = (port->hw->ops->set_address(
                              port->hw, pending_addr).code == OS_OK);
                }
              if (commit)
                {
                  port->address = pending_addr;
                  if (port->configuration == 0u)
                    {
                      usb_dev_state_store_rel(port, pending_addr != 0u
                                                      ? OS_USB_STATE_ADDRESS
                                                      : OS_USB_STATE_DEFAULT);
                    }
                }
            }
          rearm = !keep_armed;
        }
      else if (port->ep0_stage == OS_USB_EP0_DATA_IN)
        {
          is_data_in = true;
          if (xferred > port->ep0_in_rem)
            {
              xferred = port->ep0_in_rem;
            }
          if (xferred > 0u)
            {
              port->ep0_in_ptr += xferred;
            }
          port->ep0_in_rem -= xferred;
          rem = port->ep0_in_rem;
          if (rem == 0u && port->ep0_in_need_zlp)
            {
              port->ep0_in_need_zlp = false;
              send_zlp = true;
            }
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (rearm)
    {
      (void)usb_dev_arm_setup(port);
      return;
    }
  if (!is_data_in)
    {
      return;
    }
  if (rem > 0u)
    {
      ep0_send_next_in_chunk(port);
    }
  else if (send_zlp)
    {
      if (usb_dev_ep0_tx(port, NULL, 0u).code != OS_OK)
        {
          usb_ep0_stall(port);
        }
    }
  else
    {
      ep0_arm_status_out(port);
    }
}

void usb_ep0_on_out_done(os_usb_dev_port *port, uint32_t xferred)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  os_usb_function *fn = NULL;
  os_usb_setup_packet setup_copy;
  uint32_t snap_gen = 0u;
  uint32_t rx_total = 0u;
  bool rearm = false;
  bool arm_more = false;
  bool stall = false;
  irqstate_t flags;

  memset(&setup_copy, 0, sizeof(setup_copy));
  flags = spin_lock_irqsave(&priv->lock);
  if (usb_dev_is_connected_locked(port))
    {
      os_usb_ep0_stage stage = port->ep0_stage;
      if (stage == OS_USB_EP0_STATUS_OUT)
        {
          usb_ep0_reset_locked(port, true, false);
          rearm = true;
        }
      else if (stage == OS_USB_EP0_DATA_IN && xferred == 0u)
        {
          /* Premature Status OUT ZLP during DATA_IN aborts remaining IN */
          usb_dev_ep0_abort_locked(port, true, false);
          usb_ep0_reset_locked(port, true, false);
          rearm = true;
        }
      else if (stage == OS_USB_EP0_DATA_OUT)
        {
          uint32_t rem = port->ep0_out_expected - port->ep0_out_received;
          if (xferred > rem)
            {
              stall = true;
            }
          else
            {
              port->ep0_out_received += xferred;
              rx_total = port->ep0_out_received;
              if (rx_total < port->ep0_out_expected &&
                  xferred == OS_USB_EP0_MPS)
                {
                  arm_more = true;
                }
              else if (port->ep0_out_fn != NULL &&
                       port->ep0_out_fn->ops != NULL &&
                       port->ep0_out_fn->ops->class_setup != NULL)
                {
                  fn = port->ep0_out_fn;
                  setup_copy = port->ep0_setup;
                  snap_gen = port->ep0_gen;
                }
              else
                {
                  stall = true;
                }
            }
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (rearm)
    {
      (void)usb_dev_arm_setup(port);
    }
  else if (arm_more)
    {
      ep0_arm_next_out_chunk(port);
    }
  else if (fn != NULL)
    {
      uint32_t out_len = 0u;
      bool still_owner;
      os_result r = fn->ops->class_setup(fn, &setup_copy, port->config.ep0_buf,
                                         rx_total, &out_len);
      flags = spin_lock_irqsave(&priv->lock);
      still_owner = usb_dev_is_connected_locked(port) &&
                    port->ep0_stage == OS_USB_EP0_DATA_OUT &&
                    port->ep0_out_fn == fn &&
                    port->ep0_gen == snap_gen;
      if (still_owner)
        {
          port->ep0_out_fn = NULL;
          port->ep0_out_expected = 0u;
          port->ep0_out_received = 0u;
        }
      spin_unlock_irqrestore(&priv->lock, flags);
      if (still_owner)
        {
          if (r.code == OS_OK)
            {
              ep0_send_status_in(port);
            }
          else
            {
              usb_ep0_stall(port);
            }
        }
    }
  else if (stall)
    {
      usb_ep0_stall(port);
    }
}
