#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/usb/usb_internal.h>

#include <string.h>

/* =========================================================================
 * EP0 Control State Helpers
 * ========================================================================= */

void usb_ep0_reset(os_usb_dev_port *port)
{
  if (port == NULL)
    {
      return;
    }

  port->ep0_stage = OS_USB_EP0_IDLE;
  memset(&port->ep0_setup, 0, sizeof(port->ep0_setup));
  port->ep0_in_ptr = NULL;
  port->ep0_in_rem = 0u;
  port->ep0_in_sent = 0u;
  port->ep0_in_need_zlp = false;
  port->ep0_in_other_speed = false;
  port->ep0_out_expected = 0u;
  port->ep0_out_received = 0u;
  port->ep0_out_fn = NULL;
}

static void ep0_return_to_idle(os_usb_dev_port *port)
{
  usb_ep0_reset(port);
  (void)usb_dev_rearm_setup(port);
}

static void ep0_stall(os_usb_dev_port *port)
{
  port->ep0_stall_count++;
  usb_ep0_reset(port);
  (void)port->hw->ops->ep_stall(port->hw, os_usb_ep_addr_in(0u), true);
  (void)port->hw->ops->ep_stall(port->hw, os_usb_ep_addr_out(0u), true);
  (void)usb_dev_rearm_setup(port);
}

static void ep0_send_status_in(os_usb_dev_port *port)
{
  os_result res;

  port->ep0_stage = OS_USB_EP0_STATUS_IN;
  res = os_usb_dev_ep_tx(port, os_usb_ep_addr_in(0u), NULL, 0u);
  if (res.code != OS_OK)
    {
      ep0_stall(port);
      return;
    }

  if (port->ep0_stage == OS_USB_EP0_STATUS_IN && !port->setup_dma_active)
    {
      (void)usb_dev_rearm_setup(port);
    }
}

static void ep0_arm_status_out(os_usb_dev_port *port)
{
  os_result res;

  port->ep0_stage = OS_USB_EP0_STATUS_OUT;
  if (port->use_dma)
    {
      usb_dev_release_setup_dma(port);
      res = os_usb_dev_ep_rx(port,
                             os_usb_ep_addr_out(0u),
                             port->config.ep0_buf,
                             OS_USB_EP0_MPS);
    }
  else
    {
      res = os_usb_dev_ep_rx(port, os_usb_ep_addr_out(0u), NULL, 0u);
    }
  if (res.code != OS_OK)
    {
      ep0_stall(port);
    }
}

static void ep0_send_next_in_chunk(os_usb_dev_port *port)
{
  uint32_t chunk;
  const uint8_t *tx_ptr;
  os_result res;

  chunk = port->ep0_in_rem > OS_USB_EP0_MPS
            ? OS_USB_EP0_MPS
            : port->ep0_in_rem;
  tx_ptr = port->ep0_in_ptr;

  /* OTHER_SPEED_CONFIGURATION: patch only byte 1 (bDescriptorType = 0x07)
   * inside the first 64B packet via ep0_buf; all subsequent chunks stream
   * zero-copy directly from the original config descriptor with zero 512B cap.
   */
  if (port->ep0_in_other_speed && port->ep0_in_sent == 0u)
    {
      memcpy(port->config.ep0_buf, tx_ptr, chunk);
      if (chunk >= 2u)
        {
          port->config.ep0_buf[OS_USB_DESC_OFF_TYPE] =
            OS_USB_DESC_OTHER_SPEED_CONFIGURATION;
        }
      tx_ptr = port->config.ep0_buf;
    }
  else if (port->use_dma && chunk > 0u &&
           ((((uintptr_t)tx_ptr) & 3u) != 0u ||
            (tx_ptr >= port->serial_desc &&
             tx_ptr < port->serial_desc + sizeof(port->serial_desc))))
    {
      /* Copy unaligned source (e.g. 2B-aligned string_table frame) or port-resident
       * serial_desc (which may live outside USB DMA windows such as DTCM) into
       * 32B-aligned DMA-reachable ep0_buf.
       */
      memcpy(port->config.ep0_buf, tx_ptr, chunk);
      tx_ptr = port->config.ep0_buf;
    }

  port->ep0_stage = OS_USB_EP0_DATA_IN;
  res = os_usb_dev_ep_tx(port, os_usb_ep_addr_in(0u), tx_ptr, chunk);
  if (res.code != OS_OK)
    {
      ep0_stall(port);
    }
}

static void ep0_start_in(os_usb_dev_port *port,
                         const uint8_t *data,
                         uint32_t len,
                         bool is_other_speed)
{
  uint32_t req_len = port->ep0_setup.w_length;
  uint32_t xfer_len;

  if (req_len == 0u)
    {
      ep0_send_status_in(port);
      return;
    }

  xfer_len = len < req_len ? len : req_len;
  port->ep0_in_ptr = data;
  port->ep0_in_rem = xfer_len;
  port->ep0_in_sent = 0u;
  port->ep0_in_other_speed = is_other_speed;
  port->ep0_in_need_zlp =
    (xfer_len > 0u) && (xfer_len < req_len) &&
    ((xfer_len % OS_USB_EP0_MPS) == 0u);

  if (xfer_len == 0u)
    {
      port->ep0_stage = OS_USB_EP0_DATA_IN;
      if (os_usb_dev_ep_tx(port, os_usb_ep_addr_in(0u), NULL, 0u).code != OS_OK)
        {
          ep0_stall(port);
          return;
        }
    }
  else
    {
      ep0_send_next_in_chunk(port);
    }

  /* Keep Setup DMA armed during DATA_IN so preemptive SETUP works cleanly */
  if (port->ep0_stage == OS_USB_EP0_DATA_IN && !port->setup_dma_active)
    {
      (void)usb_dev_rearm_setup(port);
    }
}

static void ep0_arm_next_out_chunk(os_usb_dev_port *port)
{
  uint32_t rem = port->ep0_out_expected - port->ep0_out_received;
  uint32_t chunk = rem > OS_USB_EP0_MPS ? OS_USB_EP0_MPS : rem;
  uint32_t arm_len = chunk;
  os_result res;

  if (port->use_dma)
    {
      /* DWC2 stm32h7xx_ll_usb.c forces DOEPTSIZ0.XFRSIZ = 64 for EP0 OUT
       * (xfer_len > 0). Always arm a full 64B packet and verify bounds so
       * the entire 64B span fits in ep0_buf and is D-Cache invalidated.
       */
      arm_len = OS_USB_EP0_MPS;
      if (port->ep0_out_received + OS_USB_EP0_MPS > port->config.ep0_buf_bytes)
        {
          ep0_stall(port);
          return;
        }
    }

  port->ep0_stage = OS_USB_EP0_DATA_OUT;
  res = os_usb_dev_ep_rx(port,
                         os_usb_ep_addr_out(0u),
                         port->config.ep0_buf + port->ep0_out_received,
                         arm_len);
  if (res.code != OS_OK)
    {
      ep0_stall(port);
    }
}

/* =========================================================================
 * Descriptor Lookup Helpers
 * ========================================================================= */

static bool find_string_desc(const os_dtb_bytes *table,
                             uint8_t index,
                             const uint8_t **out_ptr,
                             uint32_t *out_len)
{
  uint32_t off = 0u;
  uint32_t cur_idx = 0u;

  while (off < table->len)
    {
      uint8_t b_len = table->data[off + OS_USB_DESC_OFF_LENGTH];
      if (cur_idx == (uint32_t)index)
        {
          *out_ptr = table->data + off;
          *out_len = (uint32_t)b_len;
          return true;
        }
      off += (uint32_t)b_len;
      cur_idx++;
    }

  return false;
}

static void ep0_handle_get_descriptor(os_usb_dev_port *port,
                                      const os_usb_setup_packet *s)
{
  const os_usb_dev_family_config_t *cfg = &port->config;
  uint8_t desc_type = (uint8_t)(s->w_value >> 8);
  uint8_t desc_idx = (uint8_t)(s->w_value & 0xFFu);

  switch (desc_type)
    {
      case OS_USB_DESC_DEVICE:
        if (desc_idx != 0u)
          {
            ep0_stall(port);
            return;
          }
        ep0_start_in(port, cfg->device_desc.data, cfg->device_desc.len, false);
        return;

      case OS_USB_DESC_CONFIGURATION:
        {
          const os_dtb_bytes *d;
          if (desc_idx != 0u)
            {
              ep0_stall(port);
              return;
            }
          if (port->speed == OS_USB_SPEED_HIGH && cfg->hs_config_desc.len > 0u)
            {
              d = &cfg->hs_config_desc;
            }
          else
            {
              d = &cfg->fs_config_desc;
            }
          ep0_start_in(port, d->data, d->len, false);
          return;
        }

      case OS_USB_DESC_STRING:
        {
          const uint8_t *ptr = NULL;
          uint32_t len = 0u;

          if (desc_idx != 0u &&
              desc_idx == port->i_serial_number &&
              port->serial_desc_len > 0u)
            {
              ep0_start_in(port, port->serial_desc,
                           (uint32_t)port->serial_desc_len, false);
              return;
            }

          if (!find_string_desc(&cfg->string_table, desc_idx, &ptr, &len))
            {
              ep0_stall(port);
              return;
            }
          ep0_start_in(port, ptr, len, false);
          return;
        }

      case OS_USB_DESC_DEVICE_QUALIFIER:
        if (desc_idx != 0u ||
            cfg->device_qualifier_desc.len != OS_USB_DEV_QUAL_DESC_LEN)
          {
            ep0_stall(port);
            return;
          }
        ep0_start_in(port, cfg->device_qualifier_desc.data,
                     cfg->device_qualifier_desc.len, false);
        return;

      case OS_USB_DESC_OTHER_SPEED_CONFIGURATION:
        {
          const os_dtb_bytes *other;
          if (desc_idx != 0u || !cfg->hs_capable ||
              cfg->hs_config_desc.len == 0u)
            {
              ep0_stall(port);
              return;
            }
          other = (port->speed == OS_USB_SPEED_HIGH)
                    ? &cfg->fs_config_desc
                    : &cfg->hs_config_desc;
          ep0_start_in(port, other->data, other->len, true);
          return;
        }

      case OS_USB_DESC_BOS:
        if (desc_idx != 0u || cfg->bos_desc.len == 0u)
          {
            ep0_stall(port);
            return;
          }
        ep0_start_in(port, cfg->bos_desc.data, cfg->bos_desc.len, false);
        return;

      default:
        ep0_stall(port);
        return;
    }
}

/* =========================================================================
 * Standard Requests (USB 2.0 Chapter 9)
 * ========================================================================= */

static void ep0_handle_get_status(os_usb_dev_port *port,
                                  const os_usb_setup_packet *s)
{
  uint8_t recip = s->bm_request_type & OS_USB_REQ_RECIP_MASK;
  uint16_t status = 0u;

  if ((s->bm_request_type & OS_USB_REQ_DIR_MASK) != OS_USB_REQ_DIR_IN ||
      s->w_value != 0u || s->w_length != 2u)
    {
      ep0_stall(port);
      return;
    }

  switch (recip)
    {
      case OS_USB_REQ_RECIP_DEVICE:
        if (s->w_index != 0u)
          {
            ep0_stall(port);
            return;
          }
        if (port->self_powered)
          {
            status |= 0x0001u;
          }
        if (port->remote_wakeup_enabled)
          {
            status |= 0x0002u;
          }
        break;

      case OS_USB_REQ_RECIP_INTERFACE:
        if (port->state != OS_USB_STATE_CONFIGURED ||
            s->w_index > 0xFFu ||
            usb_dev_find_function_by_iface(port, (uint8_t)s->w_index) == NULL)
          {
            ep0_stall(port);
            return;
          }
        status = 0u;
        break;

      case OS_USB_REQ_RECIP_ENDPOINT:
        {
          uint8_t ep_addr = (uint8_t)(s->w_index & 0xFFu);
          uint8_t ep_num = os_usb_ep_num(ep_addr);
          bool is_in = os_usb_ep_is_in(ep_addr);

          if ((s->w_index & 0xFF70u) != 0u ||
              ep_num >= port->config.max_endpoints)
            {
              ep0_stall(port);
              return;
            }

          if (ep_num != 0u)
            {
              bool open = is_in ? port->ep_in_open[ep_num]
                                : port->ep_out_open[ep_num];
              if (port->state != OS_USB_STATE_CONFIGURED || !open)
                {
                  ep0_stall(port);
                  return;
                }
            }

          if (port->hw->ops->ep_is_stalled(port->hw, ep_addr))
            {
              status |= 0x0001u;
            }
          break;
        }

      default:
        ep0_stall(port);
        return;
    }

  os_usb_put_le16(port->config.ep0_buf, status);
  ep0_start_in(port, port->config.ep0_buf, 2u, false);
}

static void ep0_handle_feature(os_usb_dev_port *port,
                               const os_usb_setup_packet *s,
                               bool set)
{
  uint8_t recip = s->bm_request_type & OS_USB_REQ_RECIP_MASK;

  if ((s->bm_request_type & OS_USB_REQ_DIR_MASK) != OS_USB_REQ_DIR_OUT ||
      s->w_length != 0u)
    {
      ep0_stall(port);
      return;
    }

  if (recip == OS_USB_REQ_RECIP_DEVICE)
    {
      if (s->w_value == OS_USB_FEAT_DEVICE_REMOTE_WAKEUP && s->w_index == 0u)
        {
          port->remote_wakeup_enabled = set;
          ep0_send_status_in(port);
          return;
        }
      ep0_stall(port);
      return;
    }

  if (recip == OS_USB_REQ_RECIP_ENDPOINT &&
      s->w_value == OS_USB_FEAT_ENDPOINT_HALT)
    {
      uint8_t ep_addr = (uint8_t)(s->w_index & 0xFFu);
      uint8_t ep_num = os_usb_ep_num(ep_addr);
      bool is_in = os_usb_ep_is_in(ep_addr);

      if ((s->w_index & 0xFF70u) != 0u || ep_num >= port->config.max_endpoints)
        {
          ep0_stall(port);
          return;
        }

      if (ep_num == 0u)
        {
          if (!set)
            {
              (void)port->hw->ops->ep_stall(port->hw, ep_addr, false);
              ep0_send_status_in(port);
              return;
            }
          ep0_stall(port);
          return;
        }

      if (port->state != OS_USB_STATE_CONFIGURED)
        {
          ep0_stall(port);
          return;
        }

      if (is_in ? !port->ep_in_open[ep_num] : !port->ep_out_open[ep_num])
        {
          ep0_stall(port);
          return;
        }

      if (port->hw->ops->ep_stall(port->hw, ep_addr, set).code != OS_OK)
        {
          ep0_stall(port);
          return;
        }

      if (!set)
        {
          os_usb_function *owner = is_in ? port->ep_in_owner[ep_num]
                                         : port->ep_out_owner[ep_num];
          if (owner != NULL && owner->ops != NULL &&
              owner->ops->on_ep_clear_halt != NULL)
            {
              owner->ops->on_ep_clear_halt(owner, ep_addr);
            }
        }

      ep0_send_status_in(port);
      return;
    }

  ep0_stall(port);
}

static void ep0_handle_set_configuration(os_usb_dev_port *port,
                                         const os_usb_setup_packet *s)
{
  usb_dev_sync_priv *priv = usb_dev_priv(port);
  uint8_t expected_cfg;
  uint8_t cfg_val;
  uint8_t i;
  irqstate_t flags;

  if (s->bm_request_type != 0x00u || s->w_index != 0u || s->w_length != 0u ||
      s->w_value > 0xFFu)
    {
      ep0_stall(port);
      return;
    }

  expected_cfg = port->config.fs_config_desc.data[5];
  if (expected_cfg == 0u)
    {
      expected_cfg = 1u;
    }
  cfg_val = (uint8_t)s->w_value;

  if (cfg_val != 0u && cfg_val != expected_cfg)
    {
      ep0_stall(port);
      return;
    }

  /* Deactivate existing configuration first */
  if (port->configuration != 0u)
    {
      for (i = 0u; i < port->function_count; i++)
        {
          os_usb_function *fn = port->functions[i];
          if (fn != NULL && fn->ops != NULL && fn->ops->set_config != NULL)
            {
              (void)fn->ops->set_config(fn, false, port->speed);
            }
        }
      usb_dev_close_all_non_ep0(port);
    }

  if (cfg_val == 0u)
    {
      flags = spin_lock_irqsave(&priv->lock);
      port->configuration = 0u;
      port->state = port->address != 0u
                      ? OS_USB_STATE_ADDRESS
                      : OS_USB_STATE_DEFAULT;
      spin_unlock_irqrestore(&priv->lock, flags);
      ep0_send_status_in(port);
      return;
    }

  /* Activate all registered composite functions at the negotiated speed */
  for (i = 0u; i < port->function_count; i++)
    {
      os_usb_function *fn = port->functions[i];
      if (fn != NULL && fn->ops != NULL && fn->ops->set_config != NULL)
        {
          os_result res = fn->ops->set_config(fn, true, port->speed);
          if (res.code != OS_OK)
            {
              uint8_t j;
              for (j = 0u; j < i; j++)
                {
                  os_usb_function *prev = port->functions[j];
                  if (prev != NULL && prev->ops != NULL &&
                      prev->ops->set_config != NULL)
                    {
                      (void)prev->ops->set_config(prev, false, port->speed);
                    }
                }
              usb_dev_close_all_non_ep0(port);
              flags = spin_lock_irqsave(&priv->lock);
              port->configuration = 0u;
              port->state = port->address != 0u
                              ? OS_USB_STATE_ADDRESS
                              : OS_USB_STATE_DEFAULT;
              spin_unlock_irqrestore(&priv->lock, flags);
              ep0_stall(port);
              return;
            }
        }
    }

  flags = spin_lock_irqsave(&priv->lock);
  port->configuration = cfg_val;
  port->state = OS_USB_STATE_CONFIGURED;
  spin_unlock_irqrestore(&priv->lock, flags);

  ep0_send_status_in(port);
  usb_dev_notify_events(port, OS_USB_DEV_EV_CONFIGURED);
}

static void ep0_handle_standard(os_usb_dev_port *port,
                                const os_usb_setup_packet *s)
{
  switch (s->b_request)
    {
      case OS_USB_REQ_GET_STATUS:
        ep0_handle_get_status(port, s);
        return;

      case OS_USB_REQ_CLEAR_FEATURE:
        ep0_handle_feature(port, s, false);
        return;

      case OS_USB_REQ_SET_FEATURE:
        ep0_handle_feature(port, s, true);
        return;

      case OS_USB_REQ_SET_ADDRESS:
        {
          usb_dev_sync_priv *priv = usb_dev_priv(port);
          irqstate_t flags;
          uint8_t addr;

          if (s->bm_request_type != 0x00u || s->w_value > 127u ||
              s->w_index != 0u || s->w_length != 0u)
            {
              ep0_stall(port);
              return;
            }

          addr = (uint8_t)s->w_value;

          /* DWC2 Iron Rule: hw->ops->set_address() MUST be called BEFORE
           * transmitting the Status IN ZLP!
           */
          if (port->hw->ops->set_address(port->hw, addr).code != OS_OK)
            {
              ep0_stall(port);
              return;
            }

          flags = spin_lock_irqsave(&priv->lock);
          port->address = addr;
          if (port->configuration == 0u)
            {
              port->state = addr != 0u
                              ? OS_USB_STATE_ADDRESS
                              : OS_USB_STATE_DEFAULT;
            }
          spin_unlock_irqrestore(&priv->lock, flags);

          ep0_send_status_in(port);
          return;
        }

      case OS_USB_REQ_GET_DESCRIPTOR:
        if (s->bm_request_type != 0x80u)
          {
            ep0_stall(port);
            return;
          }
        ep0_handle_get_descriptor(port, s);
        return;

      case OS_USB_REQ_GET_CONFIGURATION:
        if (s->bm_request_type != 0x80u || s->w_value != 0u ||
            s->w_index != 0u || s->w_length != 1u)
          {
            ep0_stall(port);
            return;
          }
        port->config.ep0_buf[0] = port->configuration;
        ep0_start_in(port, port->config.ep0_buf, 1u, false);
        return;

      case OS_USB_REQ_SET_CONFIGURATION:
        ep0_handle_set_configuration(port, s);
        return;

      case OS_USB_REQ_GET_INTERFACE:
        {
          os_usb_function *fn;
          uint8_t alt = 0u;

          if (s->bm_request_type != 0x81u || s->w_value != 0u ||
              s->w_length != 1u || s->w_index > 0xFFu ||
              port->state != OS_USB_STATE_CONFIGURED)
            {
              ep0_stall(port);
              return;
            }

          fn = usb_dev_find_function_by_iface(port, (uint8_t)s->w_index);
          if (fn == NULL)
            {
              ep0_stall(port);
              return;
            }

          if (fn->ops != NULL && fn->ops->get_interface != NULL)
            {
              if (fn->ops->get_interface(fn, (uint8_t)s->w_index, &alt).code !=
                  OS_OK)
                {
                  ep0_stall(port);
                  return;
                }
            }

          port->config.ep0_buf[0] = alt;
          ep0_start_in(port, port->config.ep0_buf, 1u, false);
          return;
        }

      case OS_USB_REQ_SET_INTERFACE:
        {
          os_usb_function *fn;
          uint8_t alt;

          if (s->bm_request_type != 0x01u || s->w_length != 0u ||
              s->w_index > 0xFFu || s->w_value > 0xFFu ||
              port->state != OS_USB_STATE_CONFIGURED)
            {
              ep0_stall(port);
              return;
            }

          fn = usb_dev_find_function_by_iface(port, (uint8_t)s->w_index);
          if (fn == NULL)
            {
              ep0_stall(port);
              return;
            }

          alt = (uint8_t)s->w_value;
          if (fn->ops != NULL && fn->ops->set_interface != NULL)
            {
              if (fn->ops->set_interface(fn, (uint8_t)s->w_index, alt).code !=
                  OS_OK)
                {
                  ep0_stall(port);
                  return;
                }
            }
          else if (alt != 0u)
            {
              ep0_stall(port);
              return;
            }

          ep0_send_status_in(port);
          return;
        }

      default:
        ep0_stall(port);
        return;
    }
}

/* =========================================================================
 * Vendor Requests (Single-Source MS OS 2.0)
 * ========================================================================= */

static void ep0_handle_vendor(os_usb_dev_port *port,
                              const os_usb_setup_packet *s)
{
  const os_usb_dev_family_config_t *cfg = &port->config;

  if (s->bm_request_type == 0xC0u &&
      cfg->msos20_desc.len > 0u &&
      cfg->msos20_vendor_code != 0u &&
      s->b_request == cfg->msos20_vendor_code &&
      s->w_value == 0u &&
      s->w_index == OS_USB_MSOS20_INDEX_GET_DESC_SET)
    {
      ep0_start_in(port, cfg->msos20_desc.data, cfg->msos20_desc.len, false);
      return;
    }

  ep0_stall(port);
}

/* =========================================================================
 * Class Requests (Interface / Endpoint Function Routing)
 * ========================================================================= */

static void ep0_handle_class(os_usb_dev_port *port,
                             const os_usb_setup_packet *s)
{
  uint8_t recip = s->bm_request_type & OS_USB_REQ_RECIP_MASK;
  os_usb_function *fn = NULL;

  if (recip == OS_USB_REQ_RECIP_INTERFACE)
    {
      if (s->w_index <= 0xFFu)
        {
          fn = usb_dev_find_function_by_iface(port, (uint8_t)s->w_index);
        }
    }
  else if (recip == OS_USB_REQ_RECIP_ENDPOINT)
    {
      if (s->w_index <= 0xFFu)
        {
          fn = usb_dev_find_function_by_ep(port, (uint8_t)s->w_index);
        }
    }

  if (fn == NULL || fn->ops == NULL || fn->ops->class_setup == NULL)
    {
      ep0_stall(port);
      return;
    }

  if ((s->bm_request_type & OS_USB_REQ_DIR_MASK) == OS_USB_REQ_DIR_IN)
    {
      uint32_t cap = s->w_length < port->config.ep0_buf_bytes
                       ? (uint32_t)s->w_length
                       : port->config.ep0_buf_bytes;
      uint32_t out_len = 0u;
      os_result res = fn->ops->class_setup(fn, s, port->config.ep0_buf,
                                           cap, &out_len);
      if (res.code != OS_OK || out_len > cap)
        {
          ep0_stall(port);
          return;
        }
      ep0_start_in(port, port->config.ep0_buf, out_len, false);
      return;
    }

  /* Host-to-Device (OUT) class request */
  if (s->w_length == 0u)
    {
      uint32_t out_len = 0u;
      os_result res = fn->ops->class_setup(fn, s, NULL, 0u, &out_len);
      if (res.code != OS_OK)
        {
          ep0_stall(port);
          return;
        }
      ep0_send_status_in(port);
      return;
    }

  if ((uint32_t)s->w_length > port->config.ep0_buf_bytes)
    {
      ep0_stall(port);
      return;
    }

  port->ep0_out_expected = (uint32_t)s->w_length;
  port->ep0_out_received = 0u;
  port->ep0_out_fn = fn;
  ep0_arm_next_out_chunk(port);
}

/* =========================================================================
 * Public Internal EP0 Entrypoints
 * ========================================================================= */

void usb_ep0_handle_setup(os_usb_dev_port *port, const uint8_t setup_8b[8])
{
  os_usb_setup_packet s;

  /* New SETUP preempts any stale EP0 transfer or STALL */
  if (port->ep0_stage != OS_USB_EP0_IDLE)
    {
      port->hw->ops->ep_abort(port->hw, os_usb_ep_addr_in(0u));
      port->hw->ops->ep_abort(port->hw, os_usb_ep_addr_out(0u));
      usb_dev_release_ep_dma(port, true, 0u, 0u, false);
      usb_dev_release_ep_dma(port, false, 0u, 0u, false);
      usb_ep0_reset(port);
    }

  s.bm_request_type = setup_8b[0];
  s.b_request = setup_8b[1];
  s.w_value = os_usb_get_le16(&setup_8b[2]);
  s.w_index = os_usb_get_le16(&setup_8b[4]);
  s.w_length = os_usb_get_le16(&setup_8b[6]);

  port->ep0_setup = s;
  port->ep0_setup_count++;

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
        ep0_stall(port);
        return;
    }
}

void usb_ep0_on_in_done(os_usb_dev_port *port, uint32_t xferred)
{
  if (port->ep0_stage == OS_USB_EP0_STATUS_IN)
    {
      if (port->use_dma && port->setup_dma_active)
        {
          usb_ep0_reset(port);
        }
      else
        {
          ep0_return_to_idle(port);
        }
      return;
    }

  if (port->ep0_stage != OS_USB_EP0_DATA_IN)
    {
      return;
    }

  if (xferred > port->ep0_in_rem)
    {
      xferred = port->ep0_in_rem;
    }

  port->ep0_in_ptr += xferred;
  port->ep0_in_rem -= xferred;
  port->ep0_in_sent += xferred;

  if (port->ep0_in_rem > 0u)
    {
      ep0_send_next_in_chunk(port);
      return;
    }

  if (port->ep0_in_need_zlp)
    {
      port->ep0_in_need_zlp = false;
      if (os_usb_dev_ep_tx(port, os_usb_ep_addr_in(0u), NULL, 0u).code != OS_OK)
        {
          ep0_stall(port);
        }
      return;
    }

  ep0_arm_status_out(port);
}

void usb_ep0_on_out_done(os_usb_dev_port *port, uint32_t xferred)
{
  if (port->ep0_stage == OS_USB_EP0_STATUS_OUT)
    {
      ep0_return_to_idle(port);
      return;
    }

  /* Premature Status OUT during DATA_IN aborts remaining IN cleanly */
  if (port->ep0_stage == OS_USB_EP0_DATA_IN && xferred == 0u)
    {
      port->hw->ops->ep_abort(port->hw, os_usb_ep_addr_in(0u));
      usb_dev_release_ep_dma(port, true, 0u, 0u, false);
      ep0_return_to_idle(port);
      return;
    }

  if (port->ep0_stage != OS_USB_EP0_DATA_OUT)
    {
      return;
    }

  if (xferred > port->ep0_out_expected - port->ep0_out_received)
    {
      xferred = port->ep0_out_expected - port->ep0_out_received;
    }
  port->ep0_out_received += xferred;

  if (port->ep0_out_received < port->ep0_out_expected &&
      xferred == OS_USB_EP0_MPS)
    {
      ep0_arm_next_out_chunk(port);
      return;
    }

  if (port->ep0_out_fn != NULL && port->ep0_out_fn->ops != NULL &&
      port->ep0_out_fn->ops->class_setup != NULL)
    {
      uint32_t out_len = 0u;
      os_result res = port->ep0_out_fn->ops->class_setup(
        port->ep0_out_fn,
        &port->ep0_setup,
        port->config.ep0_buf,
        port->ep0_out_received,
        &out_len);
      if (res.code == OS_OK)
        {
          ep0_send_status_in(port);
          return;
        }
    }

  ep0_stall(port);
}
