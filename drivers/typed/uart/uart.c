#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>

#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/backend/uart_storage.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/uart.h>
#include <string.h>

typedef struct uart_sync_priv
{
  os_typed_session session;
  os_typed_pi_lock tx_serial_lock;
  os_typed_pi_lock cfg_serial_lock;
  sem_t rx_sem;
  sem_t tx_done_sem;
  os_typed_listener_slot listener_slot;
  os_typed_reg_node reg_node;
  os_uart_listener console_uart_listener;
  os_console_rx_listener *console_rx_listener;
} uart_sync_priv;

_Static_assert(sizeof(uart_sync_priv) <=
               sizeof(((struct os_uart_port *)0)->sync_storage),
               "os_uart_port.sync_storage too small for uart_sync_priv");
_Static_assert(_Alignof(uart_sync_priv) <= _Alignof(uint64_t),
               "os_uart_port.sync_storage alignment mismatch");

static os_typed_registry g_uart_registry = OS_TYPED_REGISTRY_INIT;

static inline os_result uart_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_UART, 0u, 0u);
}

static inline uart_sync_priv *port_priv(os_uart_port *port)
{
  return (uart_sync_priv *)(uintptr_t)port->sync_storage;
}

static bool valid_line_config(const os_uart_line *line)
{
  if (line == NULL || line->baudrate == 0u)
    {
      return false;
    }

  if (line->data_bits != 7u && line->data_bits != 8u)
    {
      return false;
    }

  if (line->parity != OS_UART_PARITY_NONE &&
      line->parity != OS_UART_PARITY_EVEN &&
      line->parity != OS_UART_PARITY_ODD)
    {
      return false;
    }

  if (line->stop_half_bits != 2u &&
      line->stop_half_bits != 3u &&
      line->stop_half_bits != 4u)
    {
      return false;
    }

  return true;
}

static void append_cpu_rx_locked(os_uart_port *port,
                                 const uint8_t *src,
                                 uint32_t len,
                                 bool *out_overflow)
{
  uint8_t *ring = port->config.rx_ring;
  uint32_t cap = port->config.rx_ring_bytes;
  uint32_t pre_drop = 0u;
  uint32_t keep = len;
  uint32_t first;
  uint32_t free_space;

  if (out_overflow != NULL)
    {
      *out_overflow = false;
    }

  if (len == 0u || ring == NULL || cap == 0u)
    {
      return;
    }

  if (keep > cap)
    {
      pre_drop = keep - cap;
      src += pre_drop;
      keep = cap;
    }

  first = cap - port->rx_write_idx;
  if (keep <= first)
    {
      memcpy(ring + port->rx_write_idx, src, keep);
    }
  else
    {
      memcpy(ring + port->rx_write_idx, src, first);
      memcpy(ring, src + first, keep - first);
    }

  port->rx_write_idx = (port->rx_write_idx + keep) % cap;
  free_space = cap - port->rx_unread_bytes;

  if (pre_drop > 0u || keep > free_space)
    {
      uint32_t ring_over = keep > free_space ? (keep - free_space) : 0u;
      uint32_t total_over = pre_drop + ring_over;
      port->rx_dropped += total_over;
      port->rx_pending_dropped += total_over;
      port->rx_pending_flags |= OS_UART_RX_DROPPED;
      port->rx_unread_bytes = cap;
      port->rx_read_idx = port->rx_write_idx;
      port->rx_overrun_seq++;
      if (out_overflow != NULL)
        {
          *out_overflow = true;
        }
    }
  else
    {
      port->rx_unread_bytes += keep;
    }
}

/* Sub-microsecond integer-only circular DMA progress sync under spinlock */
static void sync_dma_rx_progress_locked(os_uart_port *port,
                                        bool *out_new_data,
                                        bool *out_overflow)
{
  uint32_t ring_bytes;
  uint32_t old_hw;
  uint32_t cur_hw;
  uint32_t delta;

  if (out_new_data != NULL)
    {
      *out_new_data = false;
    }
  if (out_overflow != NULL)
    {
      *out_overflow = false;
    }

  if (!port->rx_active || !port->rx_use_dma ||
      port->config.rx_ring == NULL || port->config.rx_ring_bytes == 0u ||
      port->hw == NULL || port->hw->ops == NULL ||
      port->hw->ops->rx_write_index == NULL)
    {
      return;
    }

  ring_bytes = port->config.rx_ring_bytes;
  old_hw = port->rx_prev_hw_idx;
  cur_hw = port->hw->ops->rx_write_index(port->hw) % ring_bytes;
  if (cur_hw == old_hw)
    {
      return;
    }

  if (cur_hw >= old_hw)
    {
      delta = cur_hw - old_hw;
    }
  else
    {
      delta = (ring_bytes - old_hw) + cur_hw;
    }

  port->rx_prev_hw_idx = cur_hw;
  port->rx_write_idx = cur_hw;
  if (out_new_data != NULL && delta > 0u)
    {
      *out_new_data = true;
    }

  if (delta > ring_bytes - port->rx_unread_bytes)
    {
      uint32_t overflow = delta - (ring_bytes - port->rx_unread_bytes);
      port->rx_dropped += overflow;
      port->rx_pending_dropped += overflow;
      port->rx_pending_flags |= OS_UART_RX_DROPPED;
      port->rx_unread_bytes = ring_bytes;
      port->rx_read_idx = cur_hw;
      port->rx_overrun_seq++;
      if (out_overflow != NULL)
        {
          *out_overflow = true;
        }
    }
  else
    {
      port->rx_unread_bytes += delta;
    }
}

static bool delimited_ready_unlocked(const uint8_t *ring,
                                     uint32_t ring_bytes,
                                     uint32_t read_idx,
                                     uint32_t unread,
                                     os_uart_delimiter delim,
                                     uint32_t max_pkt,
                                     bool discard_until_delim,
                                     uint8_t prev_delim_cr,
                                     uint8_t data_mask,
                                     bool use_dma)
{
  uint32_t i;

  if (unread == 0u || ring == NULL || ring_bytes == 0u)
    {
      return false;
    }

  if ((max_pkt > 0u && unread > max_pkt) || unread >= ring_bytes)
    {
      return true;
    }

  if (use_dma)
    {
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      os_dma_invalidate_circular_range(ring, ring_bytes, read_idx, unread);
#else
      (void)use_dma;
#endif
    }

  for (i = 0u; i < unread; i++)
    {
      uint8_t b = (uint8_t)(ring[(read_idx + i) % ring_bytes] & data_mask);
      if (delim == OS_UART_DELIMITER_CR && b == '\r')
        {
          return true;
        }
      if (delim == OS_UART_DELIMITER_LF && b == '\n')
        {
          return true;
        }
      if (delim == OS_UART_DELIMITER_CRLF)
        {
          if (i == 0u && discard_until_delim &&
              prev_delim_cr != 0u && b == '\n')
            {
              return true;
            }
          if (i + 1u < unread && b == '\r')
            {
              uint8_t b_next =
                (uint8_t)(ring[(read_idx + i + 1u) % ring_bytes] & data_mask);
              if (b_next == '\n')
                {
                  return true;
                }
            }
        }
    }

  return false;
}

static void invoke_listener_unlocked(os_uart_port *port, uint32_t raw_events)
{
  uart_sync_priv *priv = port_priv(port);
  irqstate_t flags;
  os_uart_listener *cb = NULL;
  uint32_t matched = 0u;

  if (raw_events == 0u)
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (port->listener != NULL && port->listener->on_event != NULL)
    {
      matched = raw_events & port->listener_mask;
      if (matched != 0u &&
          os_typed_session_try_enter_op_locked(&priv->session))
        {
          if (os_typed_listener_slot_enter_locked(&priv->listener_slot))
            {
              cb = port->listener;
            }
          else
            {
              uint32_t wake_s =
                os_typed_session_leave_op_locked(&priv->session);
              spin_unlock_irqrestore(&priv->session.lock, flags);
              os_typed_session_notify_quiesce(&priv->session, wake_s);
              return;
            }
        }
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (cb != NULL)
    {
      uint32_t wake_listener;
      uint32_t wake_session;

      cb->on_event(cb, matched);

      flags = spin_lock_irqsave(&priv->session.lock);
      wake_listener = os_typed_listener_slot_leave_locked(&priv->listener_slot);
      wake_session = os_typed_session_leave_op_locked(&priv->session);
      spin_unlock_irqrestore(&priv->session.lock, flags);

      os_typed_listener_slot_notify_quiesce(&priv->listener_slot,
                                            wake_listener);
      os_typed_session_notify_quiesce(&priv->session, wake_session);
    }
}

static inline os_uart_port *port_from_reg_node(os_typed_reg_node *node)
{
  uart_sync_priv *priv = OS_CONTAINER_OF(node, uart_sync_priv, reg_node);
  return (os_uart_port *)((uintptr_t)priv -
                          offsetof(struct os_uart_port, sync_storage));
}

static os_uart_port *find_port_by_slot(uint16_t slot)
{
  os_typed_reg_node *node = os_typed_reg_find(&g_uart_registry, slot);
  return (node != NULL) ? port_from_reg_node(node) : NULL;
}

static os_result acquire_session_op(os_uart handle, os_uart_port **out_port)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_uart_port *port;

  *out_port = NULL;
  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return uart_res(OS_NOT_FOUND);
    }

  port = find_port_by_slot(slot);
  if (port == NULL || !port->initialized)
    {
      return uart_res(OS_NOT_FOUND);
    }

  OS_TRY(os_typed_session_acquire_op(&port_priv(port)->session,
                                     handle.v,
                                     OS_DOMAIN_UART,
                                     true,
                                     NULL));
  *out_port = port;
  return OS_RESULT_OK;
}

static void release_session_op(os_uart_port *port)
{
  os_typed_session_release_op(&port_priv(port)->session);
}

static void wake_all_waiters(os_uart_port *port)
{
  uart_sync_priv *priv = port_priv(port);

  (void)nxsem_post(&priv->rx_sem);
  os_typed_sem_post_n(&priv->tx_done_sem, 4u);
}

static inline bool uart_needs_irq(const os_uart_port *port)
{
  return port->config.dma.tx_mode != OS_TRANSPORT_POLL ||
         (port->config.rx_mode != OS_UART_RX_DISABLED &&
          port->config.dma.rx_mode != OS_TRANSPORT_POLL);
}

void os_uart_family_reset(void)
{
  os_typed_reg_node *node = os_typed_reg_reset(&g_uart_registry);

  while (node != NULL)
    {
      os_typed_reg_node *next = node->next;
      os_uart_port *cur = port_from_reg_node(node);
      uart_sync_priv *priv = port_priv(cur);

      node->next = NULL;
      if (cur->initialized)
        {
          bool was_open;
          bool was_rx_active;
          bool was_tx_active;
          bool was_tx_dma;
          irqstate_t pflags;

          pflags = spin_lock_irqsave(&priv->session.lock);
          was_open = priv->session.open;
          was_rx_active = cur->rx_active;
          was_tx_active = cur->tx_active;
          was_tx_dma = cur->tx_use_dma;
          priv->session.open = false;
          priv->session.closing = false;
          cur->rx_active = false;
          cur->rx_starting = false;
          cur->rx_reconfiguring = false;
          cur->tx_active = false;
          cur->tx_use_dma = false;
          cur->tx_poll_abort = true;
          cur->rx_poll_abort = true;
          cur->listener = NULL;
          cur->listener_mask = 0u;
          priv->console_rx_listener = NULL;
          spin_unlock_irqrestore(&priv->session.lock, pflags);

          if (was_open)
            {
              if (cur->hw != NULL && cur->hw->ops != NULL)
                {
                  if (was_rx_active && cur->hw->ops->rx_stop != NULL)
                    {
                      (void)cur->hw->ops->rx_stop(cur->hw);
                    }
                  if (was_tx_active)
                    {
                      if (cur->hw->ops->tx_abort != NULL)
                        {
                          (void)cur->hw->ops->tx_abort(cur->hw);
                        }
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
                      if (was_tx_dma)
                        {
                          os_dma_stream_close(&cur->tx_stream);
                        }
#else
                      (void)was_tx_dma;
#endif
                    }
                  if (cur->hw->ops->shutdown != NULL)
                    {
                      (void)cur->hw->ops->shutdown(cur->hw);
                    }
                }
              if (cur->dev != NULL)
                {
                  if (uart_needs_irq(cur))
                    {
                      os_device_irq_disable(cur->dev);
                    }
                  os_device_dma_release(cur->dev);
                  os_device_clock_disable(cur->dev);
                }
            }

          os_typed_listener_slot_destroy(&priv->listener_slot);
          os_typed_pi_lock_destroy(&priv->tx_serial_lock);
          os_typed_pi_lock_destroy(&priv->cfg_serial_lock);
          (void)nxsem_destroy(&priv->rx_sem);
          (void)nxsem_destroy(&priv->tx_done_sem);
          os_typed_session_destroy(&priv->session);
          cur->rx_ring_bus_addr = 0u;
          cur->initialized = false;
          cur->registered = false;
        }

      node = next;
    }
}

os_uart_port *os_uart_backend_register(const os_device_desc *dev,
                                       os_uart_backend *hw)
{
  os_uart_dev *udev;
  os_uart_port *port;
  const os_uart_family_config_t *fcfg;
  const os_uart_backend_ops *ops;
  uart_sync_priv *priv;
  bool backend_has_tx;
  bool newly_init = false;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
       dev->family != OS_FAMILY_UART || hw == NULL || hw->ops == NULL)
    {
      return NULL;
    }

  ops = hw->ops;
  if (ops->configure == NULL || ops->shutdown == NULL)
    {
      return NULL;
    }

  if (ops->tx_poll == NULL && ops->tx_irq == NULL && ops->tx_dma == NULL &&
      ops->rx_poll == NULL && ops->rx_start_irq == NULL &&
      ops->rx_start_dma == NULL)
    {
      return NULL;
    }

  fcfg = (const os_uart_family_config_t *)(uintptr_t)dev->family_config;
  if (!valid_line_config(&fcfg->initial_line))
    {
      return NULL;
    }

  if (fcfg->dma.tx_mode > OS_TRANSPORT_DMA ||
      fcfg->dma.rx_mode > OS_TRANSPORT_DMA ||
      fcfg->rx_mode > OS_UART_RX_DISABLED)
    {
      return NULL;
    }

#if defined(__NuttX__) && !defined(CONFIG_OS_DMA)
  if (fcfg->dma.tx_mode == OS_TRANSPORT_DMA ||
      (fcfg->rx_mode != OS_UART_RX_DISABLED &&
       fcfg->dma.rx_mode == OS_TRANSPORT_DMA))
    {
      return NULL;
    }
#endif

  if ((fcfg->rx_ring_bytes > 0u && fcfg->rx_ring == NULL) ||
      (fcfg->rx_ring_bytes == 0u && fcfg->rx_ring != NULL))
    {
      return NULL;
    }

  /* Enforce TX backend slot compatibility with configured transport tier */
  backend_has_tx = (ops->tx_poll != NULL ||
                    ops->tx_irq != NULL ||
                    ops->tx_dma != NULL);
  if (fcfg->dma.tx_mode == OS_TRANSPORT_DMA)
    {
      if (ops->tx_dma == NULL || ops->tx_abort == NULL)
        {
          return NULL;
        }
    }
  else if (fcfg->dma.tx_mode == OS_TRANSPORT_IRQ)
    {
      if (backend_has_tx && (ops->tx_irq == NULL || ops->tx_abort == NULL))
        {
          return NULL;
        }
    }
  else
    {
      if (backend_has_tx && ops->tx_poll == NULL)
        {
          return NULL;
        }
    }

  /* Enforce RX backend slot & ring invariants across Disabled / Poll / Irq / Dma */
  if (fcfg->rx_mode == OS_UART_RX_DISABLED)
    {
      if (fcfg->rx_ring != NULL ||
          fcfg->rx_ring_bytes != 0u ||
          fcfg->dma.rx_mode == OS_TRANSPORT_DMA)
        {
          return NULL;
        }
    }
  else
    {
      if (fcfg->dma.rx_mode == OS_TRANSPORT_POLL)
        {
          if (fcfg->rx_ring != NULL ||
              fcfg->rx_ring_bytes != 0u ||
              ops->rx_poll == NULL)
            {
              return NULL;
            }
        }
      else if (fcfg->dma.rx_mode == OS_TRANSPORT_IRQ)
        {
          if (fcfg->rx_ring == NULL ||
              fcfg->rx_ring_bytes == 0u ||
              ops->rx_start_irq == NULL ||
              ops->rx_stop == NULL)
            {
              return NULL;
            }
        }
      else
        {
          if (fcfg->rx_ring == NULL ||
              fcfg->rx_ring_bytes == 0u ||
              ops->rx_start_dma == NULL ||
              ops->rx_write_index == NULL ||
              ops->rx_stop == NULL)
            {
              return NULL;
            }
        }

      if (fcfg->rx_mode == OS_UART_RX_DELIMITED &&
          fcfg->delimiter != OS_UART_DELIMITER_CR &&
          fcfg->delimiter != OS_UART_DELIMITER_LF &&
          fcfg->delimiter != OS_UART_DELIMITER_CRLF)
        {
          return NULL;
        }
    }

  udev = (os_uart_dev *)(uintptr_t)dev->runtime;
  port = &udev->port;
  priv = port_priv(port);

  if (!port->initialized)
    {
      memset(port, 0, sizeof(*port));
      if (os_typed_session_init(&priv->session, 1u).code != OS_OK)
        {
          return NULL;
        }
      if (os_typed_pi_lock_init(&priv->tx_serial_lock).code != OS_OK)
        {
          os_typed_session_destroy(&priv->session);
          return NULL;
        }
      if (os_typed_pi_lock_init(&priv->cfg_serial_lock).code != OS_OK)
        {
          os_typed_pi_lock_destroy(&priv->tx_serial_lock);
          os_typed_session_destroy(&priv->session);
          return NULL;
        }
      if (nxsem_init(&priv->rx_sem, 0, 0) != 0)
        {
          os_typed_pi_lock_destroy(&priv->cfg_serial_lock);
          os_typed_pi_lock_destroy(&priv->tx_serial_lock);
          os_typed_session_destroy(&priv->session);
          return NULL;
        }
      if (nxsem_init(&priv->tx_done_sem, 0, 0) != 0)
        {
          (void)nxsem_destroy(&priv->rx_sem);
          os_typed_pi_lock_destroy(&priv->cfg_serial_lock);
          os_typed_pi_lock_destroy(&priv->tx_serial_lock);
          os_typed_session_destroy(&priv->session);
          return NULL;
        }
      if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
        {
          (void)nxsem_destroy(&priv->tx_done_sem);
          (void)nxsem_destroy(&priv->rx_sem);
          os_typed_pi_lock_destroy(&priv->cfg_serial_lock);
          os_typed_pi_lock_destroy(&priv->tx_serial_lock);
          os_typed_session_destroy(&priv->session);
          return NULL;
        }
      (void)nxsem_set_protocol(&priv->rx_sem, SEM_PRIO_NONE);
      (void)nxsem_set_protocol(&priv->tx_done_sem, SEM_PRIO_NONE);

      port->initialized = true;
      newly_init = true;
    }

  port->dev = dev;
  port->hw = hw;
  port->config = *fcfg;
  port->actual_line = fcfg->initial_line;

  if (!port->registered)
    {
      irqstate_t flags;

      if (os_typed_reg_add(&g_uart_registry, &priv->reg_node).code != OS_OK)
        {
          if (newly_init)
            {
              os_typed_listener_slot_destroy(&priv->listener_slot);
              (void)nxsem_destroy(&priv->tx_done_sem);
              (void)nxsem_destroy(&priv->rx_sem);
              os_typed_pi_lock_destroy(&priv->cfg_serial_lock);
              os_typed_pi_lock_destroy(&priv->tx_serial_lock);
              os_typed_session_destroy(&priv->session);
              port->initialized = false;
            }
          return NULL;
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      priv->session.slot = priv->reg_node.slot;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      port->registered = true;
    }

  return port;
}

uint32_t os_uart_backend_rx_free_space(const os_uart_port *port)
{
  uart_sync_priv *priv;
  irqstate_t flags;
  uint32_t unread;
  uint32_t cap;

  if (port == NULL || !port->initialized)
    {
      return 0u;
    }

  priv = (uart_sync_priv *)(uintptr_t)port->sync_storage;
  flags = spin_lock_irqsave(&priv->session.lock);
  if (!port->rx_active || port->config.rx_ring_bytes == 0u)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return 0u;
    }
  unread = port->rx_unread_bytes;
  cap = port->config.rx_ring_bytes;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  return unread >= cap ? 0u : (cap - unread);
}

static void dispatch_rx_notifications(os_uart_port *port,
                                      bool new_data,
                                      bool overflow,
                                      uint32_t rx_flags)
{
  uart_sync_priv *priv = port_priv(port);
  irqstate_t flags;
  uint32_t ev = 0u;
  bool wake_reader = false;
  bool need_delim_listener_check = false;
  const uint8_t *snap_ring = NULL;
  uint32_t snap_ring_bytes = 0u;
  uint32_t snap_read_idx = 0u;
  uint32_t snap_unread = 0u;
  os_uart_delimiter snap_delim = OS_UART_DELIMITER_NONE;
  uint32_t snap_max_pkt = 0u;
  bool snap_discard = false;
  uint8_t snap_prev_cr = 0u;
  uint8_t snap_mask = 0xFFu;
  bool snap_use_dma = false;

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!priv->session.open || priv->session.closing ||
      (!port->rx_active && !port->rx_starting))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  if ((rx_flags & OS_UART_RX_ERROR) != 0u)
    {
      port->error_count++;
      port->rx_pending_flags |= OS_UART_RX_ERROR;
      ev |= OS_UART_EV_ERROR;
    }
  if ((rx_flags & OS_UART_RX_DROPPED) != 0u)
    {
      port->rx_pending_flags |= OS_UART_RX_DROPPED;
      ev |= OS_UART_EV_ERROR;
    }
  if (overflow)
    {
      ev |= OS_UART_EV_ERROR;
    }
  if ((rx_flags & OS_UART_RX_IDLE_END) != 0u && port->rx_unread_bytes > 0u)
    {
      port->rx_pending_flags |= OS_UART_RX_IDLE_END;
    }

  if (port->config.rx_mode == OS_UART_RX_RAW)
    {
      if (new_data || port->rx_unread_bytes > 0u)
        {
          ev |= OS_UART_EV_RX_READY;
          if (port->reader_waiting)
            {
              port->reader_waiting = false;
              wake_reader = true;
            }
        }
      else if ((ev & OS_UART_EV_ERROR) != 0u && port->reader_waiting)
        {
          port->reader_waiting = false;
          wake_reader = true;
        }
    }
  else
    {
      /* Delimited mode: wake any waiting reader thread so it scans outside
       * spinlock; only snapshot for listener check if listener wants RX_READY.
       */
      if ((new_data || port->rx_unread_bytes > 0u || (ev & OS_UART_EV_ERROR) != 0u) &&
          port->reader_waiting)
        {
          port->reader_waiting = false;
          wake_reader = true;
        }

      if (port->rx_unread_bytes > 0u &&
          port->listener != NULL &&
          (port->listener_mask & OS_UART_EV_RX_READY) != 0u)
        {
          need_delim_listener_check = true;
          snap_ring = port->config.rx_ring;
          snap_ring_bytes = port->config.rx_ring_bytes;
          snap_read_idx = port->rx_read_idx;
          snap_unread = port->rx_unread_bytes;
          snap_delim = port->config.delimiter;
          snap_max_pkt = port->config.max_packet_bytes;
          snap_discard = port->discard_until_delim;
          snap_prev_cr = port->prev_delim_cr;
          snap_mask = port->actual_line.data_bits == 7u ? 0x7Fu : 0xFFu;
          snap_use_dma = port->rx_use_dma;
        }
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (need_delim_listener_check &&
      delimited_ready_unlocked(snap_ring, snap_ring_bytes, snap_read_idx,
                               snap_unread, snap_delim, snap_max_pkt,
                               snap_discard, snap_prev_cr, snap_mask,
                               snap_use_dma))
    {
      ev |= OS_UART_EV_RX_READY;
    }

  if (wake_reader)
    {
      (void)nxsem_post(&priv->rx_sem);
    }

  invoke_listener_unlocked(port, ev);
}

void os_uart_backend_rx_push(os_uart_port *port,
                             const uint8_t *data,
                             uint32_t len,
                             uint32_t rx_flags)
{
  uart_sync_priv *priv;
  irqstate_t flags;
  bool overflow = false;
  bool active = false;

  if (port == NULL || !port->initialized)
    {
      return;
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (priv->session.open && !priv->session.closing &&
      (port->rx_active || port->rx_starting))
    {
      active = true;
      if (data != NULL && len > 0u)
        {
          append_cpu_rx_locked(port, data, len, &overflow);
        }
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (active)
    {
      dispatch_rx_notifications(port, len > 0u, overflow, rx_flags);
    }
}

void os_uart_backend_rx_event(os_uart_port *port, uint32_t rx_flags)
{
  uart_sync_priv *priv;
  irqstate_t flags;
  bool new_data = false;
  bool overflow = false;
  bool active = false;

  if (port == NULL || !port->initialized)
    {
      return;
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (priv->session.open && !priv->session.closing)
    {
      if (port->rx_active)
        {
          active = true;
          sync_dma_rx_progress_locked(port, &new_data, &overflow);
        }
      else if (port->rx_starting)
        {
          active = true;
        }
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (active)
    {
      dispatch_rx_notifications(port, new_data, overflow, rx_flags);
    }
}

void os_uart_backend_rx_drop(os_uart_port *port, uint32_t dropped_bytes)
{
  uart_sync_priv *priv;
  irqstate_t flags;
  bool wake_reader = false;
  bool active = false;

  if (port == NULL || !port->initialized || dropped_bytes == 0u)
    {
      return;
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (priv->session.open && !priv->session.closing &&
      (port->rx_active || port->rx_starting))
    {
      active = true;
      port->rx_dropped += dropped_bytes;
      port->rx_pending_dropped += dropped_bytes;
      port->rx_pending_flags |= OS_UART_RX_DROPPED;
      if (port->reader_waiting)
        {
          port->reader_waiting = false;
          wake_reader = true;
        }
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (wake_reader)
    {
      (void)nxsem_post(&priv->rx_sem);
    }

  if (active)
    {
      invoke_listener_unlocked(port, OS_UART_EV_ERROR);
    }
}

void os_uart_backend_tx_done(os_uart_port *port)
{
  uart_sync_priv *priv;
  irqstate_t flags;
  bool wake = false;
  bool notify_listener = false;

  if (port == NULL || !port->initialized)
    {
      return;
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (priv->session.open && port->tx_active)
    {
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      if (port->tx_use_dma)
        {
          if (!port->tx_pending_step_done && !port->tx_pending_step_error)
            {
              port->tx_pending_step_done = true;
              wake = true;
            }
        }
      else
#endif
        {
          port->tx_sent_done = port->tx_total_req;
          port->tx_active = false;
          port->tx_done_flag = true;
          wake = true;
          notify_listener = true;
        }
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (wake)
    {
      (void)nxsem_post(&priv->tx_done_sem);
    }
  if (notify_listener)
    {
      invoke_listener_unlocked(port, OS_UART_EV_TX_DONE);
    }
}

void os_uart_backend_tx_error(os_uart_port *port, uint32_t sent_bytes)
{
  uart_sync_priv *priv;
  irqstate_t flags;
  bool wake = false;
  bool notify_listener = false;

  if (port == NULL || !port->initialized)
    {
      return;
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (priv->session.open && port->tx_active)
    {
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      if (port->tx_use_dma)
        {
          if (!port->tx_pending_step_done && !port->tx_pending_step_error)
            {
              port->tx_pending_step_error = true;
              port->tx_pending_err_sent = sent_bytes;
              wake = true;
            }
        }
      else
#endif
        {
          port->tx_sent_done = sent_bytes <= port->tx_total_req ?
                               sent_bytes : port->tx_total_req;
          port->error_count++;
          port->tx_err = uart_res(OS_IO_ERROR);
          port->tx_active = false;
          port->tx_done_flag = true;
          wake = true;
          notify_listener = true;
        }
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (wake)
    {
      (void)nxsem_post(&priv->tx_done_sem);
    }
  if (notify_listener)
    {
      invoke_listener_unlocked(port, OS_UART_EV_ERROR);
    }
}

static os_result start_port_rx(os_uart_port *port, bool clear_pending_errors)
{
  uart_sync_priv *priv = port_priv(port);
  const os_uart_backend_ops *ops = port->hw->ops;
  bool use_dma = (port->config.dma.rx_mode == OS_TRANSPORT_DMA);
  uintptr_t bus_addr = 0u;
  irqstate_t flags;
  os_result res;

  if (port->config.rx_mode == OS_UART_RX_DISABLED ||
      port->config.dma.rx_mode == OS_TRANSPORT_POLL ||
      port->config.rx_ring_bytes == 0u ||
      port->config.rx_ring == NULL)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      port->rx_ring_bus_addr = 0u;
      port->rx_read_idx = 0u;
      port->rx_write_idx = 0u;
      port->rx_prev_hw_idx = 0u;
      port->rx_unread_bytes = 0u;
      port->rx_overrun_seq++;
      if (clear_pending_errors)
        {
          port->rx_pending_flags = 0u;
          port->rx_pending_dropped = 0u;
        }
      port->discard_until_delim = false;
      port->prev_delim_cr = 0u;
      port->rx_active = false;
      port->rx_starting = false;
      port->rx_use_dma = false;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return OS_RESULT_OK;
    }

  if (use_dma)
    {
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      if (ops->rx_start_dma == NULL ||
          ops->rx_write_index == NULL ||
          ops->rx_stop == NULL)
        {
          return uart_res(OS_UNSUPPORTED);
        }

      res = os_dma_prepare_circular_rx(port->config.dma.rx_master_id,
                                       port->config.rx_ring,
                                       port->config.rx_ring_bytes,
                                       port->config.dma.rx_align_bytes,
                                       port->config.dma.rx_max_step_bytes,
                                       &bus_addr);
      if (res.code != OS_OK)
        {
          return res;
        }
#else
      return uart_res(OS_UNSUPPORTED);
#endif
    }
  else
    {
      if (ops->rx_start_irq == NULL || ops->rx_stop == NULL)
        {
          return uart_res(OS_UNSUPPORTED);
        }
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  port->rx_ring_bus_addr = bus_addr;
  port->rx_read_idx = 0u;
  port->rx_write_idx = 0u;
  port->rx_prev_hw_idx = 0u;
  port->rx_unread_bytes = 0u;
  port->rx_overrun_seq++;
  if (clear_pending_errors)
    {
      port->rx_pending_flags = 0u;
      port->rx_pending_dropped = 0u;
    }
  port->discard_until_delim = false;
  port->prev_delim_cr = 0u;
  port->rx_use_dma = use_dma;
  port->rx_active = false;
  port->rx_starting = true;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (use_dma)
    {
      res = ops->rx_start_dma(port->hw, bus_addr, port->config.rx_ring_bytes);
    }
  else
    {
      res = ops->rx_start_irq(port->hw);
    }

  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      port->rx_starting = false;
      port->rx_active = false;
      port->rx_ring_bus_addr = 0u;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return res;
    }

  {
    bool new_data = false;
    bool overflow = false;

    flags = spin_lock_irqsave(&priv->session.lock);
    port->rx_starting = false;
    port->rx_active = true;
    if (use_dma)
      {
        sync_dma_rx_progress_locked(port, &new_data, &overflow);
      }
    spin_unlock_irqrestore(&priv->session.lock, flags);

    if (new_data || overflow)
      {
        dispatch_rx_notifications(port, new_data, overflow, 0u);
      }
  }

  return OS_RESULT_OK;
}

os_result os_uart_open_device(const struct os_device_desc *dev, os_uart *out)
{
  os_uart_dev *udev;
  os_uart_port *port;
  uart_sync_priv *priv;
  os_uart_line actual;
  uint32_t handle_u32 = 0u;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      *out = OS_UART_INVALID;
    }

  if (dev == NULL || out == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return uart_res(OS_INVALID_CONTEXT);
    }

  if (dev->family != OS_FAMILY_UART)
    {
      return uart_res(OS_TYPE_MISMATCH);
    }

  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return uart_res(OS_UNAVAILABLE);
    }

  udev = (os_uart_dev *)(uintptr_t)dev->runtime;
  port = &udev->port;
  if (!port->initialized || !port->registered || port->hw == NULL)
    {
      return uart_res(OS_UNAVAILABLE);
    }

  priv = port_priv(port);
  OS_TRY(os_typed_session_try_open(&priv->session,
                                   &handle_u32,
                                   OS_DOMAIN_UART));

  flags = spin_lock_irqsave(&priv->session.lock);
  priv->session.closing = true;
  port->reader_busy = false;
  port->reader_waiting = false;
  port->listener = NULL;
  port->listener_mask = 0u;
  priv->console_rx_listener = NULL;
  port->rx_ring_bus_addr = 0u;
  port->rx_read_idx = 0u;
  port->rx_write_idx = 0u;
  port->rx_prev_hw_idx = 0u;
  port->rx_unread_bytes = 0u;
  port->rx_overrun_seq = 0u;
  port->rx_pending_flags = 0u;
  port->rx_pending_dropped = 0u;
  port->rx_dropped = 0u;
  port->error_count = 0u;
  port->rx_total = 0u;
  port->tx_total = 0u;
  port->rx_active = false;
  port->rx_starting = false;
  port->rx_reconfiguring = false;
  port->rx_use_dma = false;
  port->tx_active = false;
  port->tx_use_dma = false;
  port->tx_done_flag = false;
  port->tx_total_req = 0u;
  port->tx_sent_done = 0u;
  port->tx_err = OS_RESULT_OK;
  port->tx_poll_abort = false;
  port->rx_poll_abort = false;
  port->discard_until_delim = false;
  port->prev_delim_cr = 0u;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_sem_drain(&priv->rx_sem);
  os_typed_sem_drain(&priv->tx_done_sem);

  res = os_device_clock_enable(dev);
  if (res.code != OS_OK)
    {
      goto fail_state;
    }

  res = os_device_dma_reserve(dev);
  if (res.code != OS_OK)
    {
      goto fail_clock;
    }

  actual = port->config.initial_line;
  res = port->hw->ops->configure(port->hw, &port->config.initial_line, &actual);
  if (res.code != OS_OK)
    {
      goto fail_dma;
    }

  port->actual_line = actual;

  flags = spin_lock_irqsave(&priv->session.lock);
  priv->session.closing = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = start_port_rx(port, true);
  if (res.code != OS_OK)
    {
      goto fail_hw;
    }

  if (uart_needs_irq(port))
    {
      res = os_device_irq_enable(dev);
      if (res.code != OS_OK)
        {
          goto fail_rx;
        }
    }

  out->v = handle_u32;
  return OS_RESULT_OK;

fail_rx:
  flags = spin_lock_irqsave(&priv->session.lock);
  priv->session.closing = true;
  if (port->rx_active)
    {
      port->rx_active = false;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      if (port->hw->ops->rx_stop != NULL)
        {
          (void)port->hw->ops->rx_stop(port->hw);
        }
    }
  else
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }
fail_hw:
  (void)port->hw->ops->shutdown(port->hw);
fail_dma:
  os_device_dma_release(dev);
fail_clock:
  os_device_clock_disable(dev);
fail_state:
  os_typed_session_finish_close(&priv->session);
  return res;
}

os_result os_uart_open(const os_uart_alias *alias, os_uart *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_UART_INVALID;
    }

  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_UART, &dev);
  if (res.code != OS_OK)
    {
      return os_typed_res(res.code, OS_DOMAIN_UART, 0u, 0u);
    }

  return os_uart_open_device(dev, out);
}

os_result os_uart_open_path(const char *path, os_uart *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_UART_INVALID;
    }

  if (path == NULL || out == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_UART, &dev);
  if (res.code != OS_OK)
    {
      return os_typed_res(res.code, OS_DOMAIN_UART, 0u, 0u);
    }

  return os_uart_open_device(dev, out);
}

os_result os_uart_close(os_uart uart, os_deadline deadline)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_uart_port *port;
  uart_sync_priv *priv;
  bool was_rx_active;
  bool was_tx_active;
  bool was_tx_dma;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return uart_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(uart.v, &slot, &gen))
    {
      return uart_res(OS_NOT_FOUND);
    }

  port = find_port_by_slot(slot);
  if (port == NULL || !port->initialized)
    {
      return uart_res(OS_NOT_FOUND);
    }

  priv = port_priv(port);
  res = os_typed_session_begin_close(&priv->session, uart.v, OS_DOMAIN_UART);
  if (res.code != OS_OK)
    {
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  port->tx_poll_abort = true;
  port->rx_poll_abort = true;
  port->reader_waiting = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  wake_all_waiters(port);

  res = os_typed_session_wait_quiesce(&priv->session, deadline, OS_DOMAIN_UART);
  if (res.code != OS_OK)
    {
      return res;
    }

  /* Stop RX, TX, hardware, IRQ, DMA, and peripheral clock */
  flags = spin_lock_irqsave(&priv->session.lock);
  was_rx_active = port->rx_active;
  port->rx_active = false;
  port->rx_starting = false;
  port->rx_reconfiguring = false;
  was_tx_active = port->tx_active;
  was_tx_dma = port->tx_use_dma;
  port->tx_active = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (was_rx_active && port->hw->ops->rx_stop != NULL)
    {
      (void)port->hw->ops->rx_stop(port->hw);
    }

  if (was_tx_active)
    {
      if (port->hw->ops->tx_abort != NULL)
        {
          (void)port->hw->ops->tx_abort(port->hw);
        }
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      if (was_tx_dma)
        {
          os_dma_stream_close(&port->tx_stream);
        }
#else
      (void)was_tx_dma;
#endif
    }
  (void)port->hw->ops->shutdown(port->hw);

  if (uart_needs_irq(port))
    {
      os_device_irq_disable(port->dev);
    }
  os_device_dma_release(port->dev);
  os_device_clock_disable(port->dev);

  flags = spin_lock_irqsave(&priv->session.lock);
  port->rx_ring_bus_addr = 0u;
  port->listener = NULL;
  port->listener_mask = 0u;
  priv->console_rx_listener = NULL;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_session_finish_close(&priv->session);
  return OS_RESULT_OK;
}

os_result os_uart_configure(os_uart uart, const os_uart_line *line)
{
  os_uart_port *port = NULL;
  uart_sync_priv *priv;
  os_uart_line actual;
  bool was_rx_active = false;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return uart_res(OS_INVALID_CONTEXT);
    }

  if (!valid_line_config(line))
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(uart, &port));
  priv = port_priv(port);

  res = os_typed_pi_lock_acquire(&priv->cfg_serial_lock,
                                 OS_DEADLINE_INFINITE, OS_DOMAIN_UART);
  if (res.code != OS_OK)
    {
      release_session_op(port);
      return res;
    }

  res = os_typed_pi_lock_acquire(&priv->tx_serial_lock,
                                 OS_DEADLINE_INFINITE, OS_DOMAIN_UART);
  if (res.code != OS_OK)
    {
      os_typed_pi_lock_release(&priv->cfg_serial_lock);
      release_session_op(port);
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (priv->session.closing)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->tx_serial_lock);
      os_typed_pi_lock_release(&priv->cfg_serial_lock);
      release_session_op(port);
      return uart_res(OS_CANCELLED);
    }
  if (port->config.rx_mode != OS_UART_RX_DISABLED &&
      port->config.dma.rx_mode == OS_TRANSPORT_POLL &&
      port->reader_busy)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->tx_serial_lock);
      os_typed_pi_lock_release(&priv->cfg_serial_lock);
      release_session_op(port);
      return uart_res(OS_BUSY);
    }
  was_rx_active = port->rx_active;
  port->rx_active = false;
  port->rx_starting = false;
  if (port->config.rx_mode != OS_UART_RX_DISABLED)
    {
      port->rx_reconfiguring = true;
      port->rx_read_idx = 0u;
      port->rx_write_idx = 0u;
      port->rx_prev_hw_idx = 0u;
      port->rx_unread_bytes = 0u;
      port->rx_overrun_seq++;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (was_rx_active && port->hw->ops->rx_stop != NULL)
    {
      (void)port->hw->ops->rx_stop(port->hw);
    }

  actual = *line;
  res = port->hw->ops->configure(port->hw, line, &actual);
  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      port->actual_line = actual;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      res = start_port_rx(port, false);
    }
  else if (was_rx_active)
    {
      (void)start_port_rx(port, false);
    }

  {
    bool wake_reader = false;

    flags = spin_lock_irqsave(&priv->session.lock);
    port->rx_reconfiguring = false;
    if (port->reader_waiting)
      {
        port->reader_waiting = false;
        wake_reader = true;
      }
    spin_unlock_irqrestore(&priv->session.lock, flags);

    if (wake_reader)
      {
        (void)nxsem_post(&priv->rx_sem);
      }
  }

  os_typed_pi_lock_release(&priv->tx_serial_lock);
  os_typed_pi_lock_release(&priv->cfg_serial_lock);
  release_session_op(port);
  return res;
}

os_result os_uart_set_listener(os_uart uart,
                               os_uart_listener *listener,
                               uint32_t event_mask)
{
  os_uart_port *port = NULL;
  uart_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return uart_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL && listener->on_event == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  if ((event_mask & ~(uint32_t)OS_UART_EV_ALL) != 0u)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(uart, &port));
  priv = port_priv(port);

  if (!os_typed_listener_slot_begin_update(&priv->listener_slot,
                                           &priv->session.lock,
                                           &priv->session.closing,
                                           NULL,
                                           &flags))
    {
      release_session_op(port);
      return uart_res(OS_CANCELLED);
    }

  port->listener = NULL;
  port->listener_mask = 0u;

  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->session.lock,
                                      &flags);

  if (!priv->session.closing)
    {
      port->listener = listener;
      port->listener_mask = listener != NULL ? event_mask : 0u;
      res = OS_RESULT_OK;
    }
  else
    {
      res = uart_res(OS_CANCELLED);
    }

  os_typed_listener_slot_end_update(&priv->listener_slot,
                                    &priv->session.lock,
                                    flags);

  release_session_op(port);
  return res;
}

os_result os_uart_send(os_uart uart,
                       const uint8_t *buf,
                       uint32_t len,
                       os_deadline deadline,
                       uint32_t *sent)
{
  os_uart_port *port = NULL;
  uart_sync_priv *priv;
  const os_uart_backend_ops *ops;
  uint8_t tx_mode;
  bool use_dma;
  irqstate_t flags;
  uint32_t start_abort_seq;
  uint32_t actual_sent = 0u;
  os_result res;

  if (sent != NULL)
    {
      *sent = 0u;
    }

  if (up_interrupt_context())
    {
      return uart_res(OS_INVALID_CONTEXT);
    }

  if (len == 0u)
    {
      OS_TRY(acquire_session_op(uart, &port));
      release_session_op(port);
      return OS_RESULT_OK;
    }

  if (buf == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(uart, &port));
  priv = port_priv(port);
  ops = port->hw->ops;
  tx_mode = port->config.dma.tx_mode;
  use_dma = (tx_mode == OS_TRANSPORT_DMA);

  if (tx_mode == OS_TRANSPORT_POLL)
    {
      if (ops->tx_poll == NULL)
        {
          release_session_op(port);
          return uart_res(OS_UNSUPPORTED);
        }
    }
  else if (tx_mode == OS_TRANSPORT_IRQ)
    {
      if (ops->tx_irq == NULL || ops->tx_abort == NULL)
        {
          release_session_op(port);
          return uart_res(OS_UNSUPPORTED);
        }
    }
  else if (tx_mode == OS_TRANSPORT_DMA)
    {
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      if (ops->tx_dma == NULL || ops->tx_abort == NULL)
        {
          release_session_op(port);
          return uart_res(OS_UNSUPPORTED);
        }
#else
      release_session_op(port);
      return uart_res(OS_UNSUPPORTED);
#endif
    }
  else
    {
      release_session_op(port);
      return uart_res(OS_UNSUPPORTED);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  start_abort_seq = priv->session.abort_seq;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  /* U2 + U3: Serialize multiple concurrent senders in arrival order with deadline */
  res = os_typed_pi_lock_acquire(&priv->tx_serial_lock, deadline, OS_DOMAIN_UART);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      bool cancelled =
        os_typed_session_is_aborted_locked(&priv->session, start_abort_seq);
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_session_op(port);
      return cancelled ? uart_res(OS_CANCELLED) : res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->tx_serial_lock);
      release_session_op(port);
      return uart_res(OS_CANCELLED);
    }
  if (tx_mode == OS_TRANSPORT_POLL)
    {
      port->tx_poll_abort = false;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (tx_mode == OS_TRANSPORT_POLL)
    {
      uint32_t ev = 0u;

      res = ops->tx_poll(port->hw, buf, len, deadline,
                         &port->tx_poll_abort, &actual_sent);
      if (actual_sent > len)
        {
          actual_sent = len;
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      if (res.code != OS_OK &&
          os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
        {
          res = uart_res(OS_CANCELLED);
        }
      port->tx_total += actual_sent;
      if (res.code == OS_OK)
        {
          ev = OS_UART_EV_TX_DONE;
        }
      else if (res.code != OS_TIMEOUT && res.code != OS_CANCELLED)
        {
          port->error_count++;
          ev = OS_UART_EV_ERROR;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (sent != NULL)
        {
          *sent = actual_sent;
        }

      os_typed_pi_lock_release(&priv->tx_serial_lock);
      if (ev != 0u)
        {
          invoke_listener_unlocked(port, ev);
        }
      release_session_op(port);
      return res;
    }

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
  if (use_dma)
    {
      uint32_t ev = 0u;

      memset(&port->tx_stream, 0, sizeof(port->tx_stream));
      memset(&port->tx_seg, 0, sizeof(port->tx_seg));
      res = os_dma_stream_init_tx(&port->tx_stream,
                                  port->config.dma.tx_master_id,
                                  buf,
                                  len,
                                  port->config.dma.tx_align_bytes,
                                  port->config.dma.tx_max_step_bytes,
                                  true);
      if (res.code != OS_OK)
        {
          os_typed_pi_lock_release(&priv->tx_serial_lock);
          release_session_op(port);
          return res;
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      port->tx_use_dma = true;
      port->tx_total_req = len;
      port->tx_sent_done = 0u;
      port->tx_abort_seq = start_abort_seq;
      port->tx_err = OS_RESULT_OK;
      port->tx_active = false;
      port->tx_done_flag = false;
      port->tx_launching_step = false;
      port->tx_pending_step_done = false;
      port->tx_pending_step_error = false;
      port->tx_pending_err_sent = 0u;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      /* Drive every DMA prepare / launch / wait / complete / close step
       * strictly in thread context outside priv->session.lock so bounced DMA
       * heap allocations and frees never execute from ISR or spinlock context.
       */
      res = OS_RESULT_OK;
      while (actual_sent < len)
        {
          uintptr_t step_bus_addr;
          uint32_t step_len;
          bool is_last;
          bool cancelled;
          os_result step_rc;

          flags = spin_lock_irqsave(&priv->session.lock);
          cancelled =
            os_typed_session_is_aborted_locked(&priv->session, start_abort_seq);
          spin_unlock_irqrestore(&priv->session.lock, flags);
          if (cancelled)
            {
              res = uart_res(OS_CANCELLED);
              break;
            }

          memset(&port->tx_seg, 0, sizeof(port->tx_seg));
          res = os_dma_stream_next(&port->tx_stream, &port->tx_seg);
          if (res.code != OS_OK)
            {
              if (actual_sent > 0u)
                {
                  ev = OS_UART_EV_ERROR;
                }
              break;
            }
          if (port->tx_seg.length == 0u)
            {
              res = uart_res(OS_IO_ERROR);
              ev = OS_UART_EV_ERROR;
              break;
            }

          step_bus_addr = port->tx_seg.bus_addr;
          step_len = port->tx_seg.length;
          is_last = (actual_sent + step_len >= len);

          os_typed_sem_drain(&priv->tx_done_sem);
          flags = spin_lock_irqsave(&priv->session.lock);
          if (os_typed_session_is_aborted_locked(&priv->session,
                                                 start_abort_seq))
            {
              spin_unlock_irqrestore(&priv->session.lock, flags);
              res = uart_res(OS_CANCELLED);
              break;
            }
          port->tx_pending_step_done = false;
          port->tx_pending_step_error = false;
          port->tx_pending_err_sent = 0u;
          port->tx_active = true;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          res = ops->tx_dma(port->hw, step_bus_addr, step_len, is_last);
          if (res.code != OS_OK)
            {
              flags = spin_lock_irqsave(&priv->session.lock);
              port->tx_active = false;
              port->tx_pending_step_done = false;
              port->tx_pending_step_error = false;
              spin_unlock_irqrestore(&priv->session.lock, flags);
              if (actual_sent > 0u)
                {
                  ev = OS_UART_EV_ERROR;
                }
              break;
            }

          step_rc = OS_RESULT_OK;
          for (; ; )
            {
              bool step_done;
              bool step_err;
              uint32_t err_sent;

              flags = spin_lock_irqsave(&priv->session.lock);
              step_done = port->tx_pending_step_done;
              step_err = port->tx_pending_step_error;
              err_sent = port->tx_pending_err_sent;
              cancelled =
                os_typed_session_is_aborted_locked(&priv->session,
                                                   start_abort_seq);
              if (step_done || step_err || cancelled)
                {
                  port->tx_active = false;
                  port->tx_pending_step_done = false;
                  port->tx_pending_step_error = false;
                }
              spin_unlock_irqrestore(&priv->session.lock, flags);

              if (step_done)
                {
                  step_rc = OS_RESULT_OK;
                  break;
                }

              if (step_err)
                {
                  uint32_t partial = err_sent <= step_len ? err_sent : step_len;
                  actual_sent += partial;
                  flags = spin_lock_irqsave(&priv->session.lock);
                  port->error_count++;
                  spin_unlock_irqrestore(&priv->session.lock, flags);
                  step_rc = uart_res(OS_IO_ERROR);
                  ev = OS_UART_EV_ERROR;
                  break;
                }

              if (cancelled)
                {
                  uint32_t partial = ops->tx_abort(port->hw);
                  if (partial > step_len)
                    {
                      partial = step_len;
                    }
                  actual_sent += partial;
                  step_rc = uart_res(OS_CANCELLED);
                  break;
                }

              step_rc = os_typed_sem_wait_deadline(&priv->tx_done_sem,
                                                   deadline, OS_DOMAIN_UART);
              if (step_rc.code != OS_OK)
                {
                  uint32_t partial;

                  flags = spin_lock_irqsave(&priv->session.lock);
                  step_done = port->tx_pending_step_done;
                  step_err = port->tx_pending_step_error;
                  err_sent = port->tx_pending_err_sent;
                  cancelled =
                    os_typed_session_is_aborted_locked(&priv->session,
                                                       start_abort_seq);
                  port->tx_active = false;
                  port->tx_pending_step_done = false;
                  port->tx_pending_step_error = false;
                  spin_unlock_irqrestore(&priv->session.lock, flags);

                  if (step_done)
                    {
                      step_rc = OS_RESULT_OK;
                      break;
                    }
                  if (step_err)
                    {
                      partial = err_sent <= step_len ? err_sent : step_len;
                      actual_sent += partial;
                      flags = spin_lock_irqsave(&priv->session.lock);
                      port->error_count++;
                      spin_unlock_irqrestore(&priv->session.lock, flags);
                      step_rc = uart_res(OS_IO_ERROR);
                      ev = OS_UART_EV_ERROR;
                      break;
                    }

                  partial = ops->tx_abort(port->hw);
                  if (partial > step_len)
                    {
                      partial = step_len;
                    }
                  actual_sent += partial;
                  if (cancelled)
                    {
                      step_rc = uart_res(OS_CANCELLED);
                    }
                  break;
                }
            }

          if (step_rc.code != OS_OK)
            {
              res = step_rc;
              break;
            }

          res = os_dma_stream_complete_step(&port->tx_stream, step_len, true);
          if (res.code != OS_OK)
            {
              ev = OS_UART_EV_ERROR;
              break;
            }

          actual_sent += step_len;
          flags = spin_lock_irqsave(&priv->session.lock);
          port->tx_sent_done = actual_sent;
          spin_unlock_irqrestore(&priv->session.lock, flags);
        }

      os_dma_stream_close(&port->tx_stream);

      if (res.code == OS_OK)
        {
          ev = OS_UART_EV_TX_DONE;
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      port->tx_use_dma = false;
      port->tx_active = false;
      port->tx_total += actual_sent;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (sent != NULL)
        {
          *sent = actual_sent;
        }

      os_typed_pi_lock_release(&priv->tx_serial_lock);
      if (ev != 0u)
        {
          invoke_listener_unlocked(port, ev);
        }
      release_session_op(port);
      return res;
    }
#else
  (void)use_dma;
#endif

  os_typed_sem_drain(&priv->tx_done_sem);

  flags = spin_lock_irqsave(&priv->session.lock);
  port->tx_use_dma = false;
  port->tx_total_req = len;
  port->tx_sent_done = 0u;
  port->tx_abort_seq = start_abort_seq;
  port->tx_err = OS_RESULT_OK;
  port->tx_active = true;
  port->tx_done_flag = false;
  port->tx_launching_step = false;
  port->tx_pending_step_done = false;
  port->tx_pending_step_error = false;
  port->tx_pending_err_sent = 0u;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = ops->tx_irq(port->hw, buf, len);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      port->tx_active = false;
      port->tx_done_flag = false;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->tx_serial_lock);
      release_session_op(port);
      return res;
    }

  for (; ; )
    {
      bool done_now;
      bool cancelled_now;
      os_result done_err;

      flags = spin_lock_irqsave(&priv->session.lock);
      done_now = port->tx_done_flag;
      done_err = port->tx_err;
      cancelled_now =
        os_typed_session_is_aborted_locked(&priv->session, start_abort_seq);
      if (!done_now && cancelled_now)
        {
          port->tx_active = false;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (done_now)
        {
          actual_sent = port->tx_sent_done;
          res = done_err;
          break;
        }

      if (cancelled_now)
        {
          uint32_t partial = ops->tx_abort(port->hw);
          actual_sent = port->tx_sent_done + partial;
          if (actual_sent > len)
            {
              actual_sent = len;
            }
          res = uart_res(OS_CANCELLED);
          break;
        }

      res = os_typed_sem_wait_deadline(&priv->tx_done_sem, deadline, OS_DOMAIN_UART);
      if (res.code != OS_OK)
        {
          uint32_t partial;

          /* Check if ISR completed right as wait timed out */
          flags = spin_lock_irqsave(&priv->session.lock);
          done_now = port->tx_done_flag;
          done_err = port->tx_err;
          cancelled_now =
            os_typed_session_is_aborted_locked(&priv->session, start_abort_seq);
          if (!done_now)
            {
              port->tx_active = false;
            }
          spin_unlock_irqrestore(&priv->session.lock, flags);

          if (done_now)
            {
              actual_sent = port->tx_sent_done;
              res = done_err;
              break;
            }

          partial = ops->tx_abort(port->hw);
          actual_sent = port->tx_sent_done + partial;
          if (actual_sent > len)
            {
              actual_sent = len;
            }

          if (cancelled_now)
            {
              res = uart_res(OS_CANCELLED);
            }
          break;
        }
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  port->tx_total += actual_sent;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (sent != NULL)
    {
      *sent = actual_sent;
    }

  os_typed_pi_lock_release(&priv->tx_serial_lock);
  release_session_op(port);
  return res;
}

os_result os_uart_drain(os_uart uart, os_deadline deadline)
{
  os_uart_port *port = NULL;
  uart_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return uart_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_session_op(uart, &port));
  priv = port_priv(port);

  flags = spin_lock_irqsave(&priv->session.lock);
  uint32_t start_abort_seq = priv->session.abort_seq;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  /* Acquiring tx_serial_lock ensures any in-progress send has finished */
  res = os_typed_pi_lock_acquire(&priv->tx_serial_lock, deadline, OS_DOMAIN_UART);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      bool cancelled =
        os_typed_session_is_aborted_locked(&priv->session, start_abort_seq);
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_session_op(port);
      return cancelled ? uart_res(OS_CANCELLED) : res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->tx_serial_lock);
      release_session_op(port);
      return uart_res(OS_CANCELLED);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_pi_lock_release(&priv->tx_serial_lock);
  release_session_op(port);
  return OS_RESULT_OK;
}

static void copy_circular_unlocked(const uint8_t *ring,
                                   uint32_t ring_bytes,
                                   uint32_t start_idx,
                                   uint8_t *dst,
                                   uint32_t count,
                                   uint8_t data_mask)
{
  uint32_t start = start_idx % ring_bytes;
  uint32_t first = ring_bytes - start;
  uint32_t i;

  if (count <= first)
    {
      memcpy(dst, ring + start, count);
    }
  else
    {
      memcpy(dst, ring + start, first);
      memcpy(dst + first, ring, count - first);
    }

  if (data_mask != 0xFFu)
    {
      for (i = 0u; i < count; i++)
        {
          dst[i] &= data_mask;
        }
    }
}

static void advance_ring_locked(os_uart_port *port, uint32_t count)
{
  uint32_t ring_bytes = port->config.rx_ring_bytes;
  if (count >= port->rx_unread_bytes)
    {
      port->rx_read_idx = port->rx_write_idx;
      port->rx_unread_bytes = 0u;
    }
  else
    {
      port->rx_read_idx = (port->rx_read_idx + count) % ring_bytes;
      port->rx_unread_bytes -= count;
    }
}

/* Attempt non-blocking RX extraction with sub-microsecond spinlock hold.
 * Cache invalidation, delimiter scan, 7-bit masking, and memcpy execute
 * OUTSIDE spin_lock_irqsave under reader_busy serialization.
 *
 * Returns:
 *   1 = delivered data / drop report into *out (return OS_OK)
 *   0 = need more data (snapshot stored in *out_wait_unread / *out_wait_seq / *out_wait_flags)
 *  -1 = cancelled / closing (return OS_CANCELLED)
 *  -2 = TX-only / RX unsupported (return OS_UNSUPPORTED)
 */
static int try_extract_rx_pass(os_uart_port *port,
                               uint32_t start_abort_seq,
                               uint8_t *buf,
                               uint32_t cap,
                               os_uart_rx_info *out,
                               uint32_t *out_wait_unread,
                               uint32_t *out_wait_seq,
                               uint32_t *out_wait_flags,
                               bool *out_wait_active)
{
  uart_sync_priv *priv = port_priv(port);
  uint32_t attempt;

  for (attempt = 0u; attempt < 8u; attempt++)
    {
      const uint8_t *ring;
      uint32_t ring_bytes;
      uint32_t read_idx;
      uint32_t unread;
      uint32_t overrun_seq;
      uint32_t pending_flags;
      uint32_t pending_dropped;
      bool use_dma;
      bool discard_mode;
      uint8_t prev_cr;
      uint8_t data_mask;
      os_uart_rx_mode rx_mode;
      os_uart_delimiter delim;
      uint32_t max_pkt;
      irqstate_t flags;

      flags = spin_lock_irqsave(&priv->session.lock);
      if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return -1;
        }
      if ((!port->rx_active && !port->rx_reconfiguring && !port->rx_starting) ||
          port->config.rx_ring == NULL ||
          port->config.rx_ring_bytes == 0u)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return -2;
        }
      if (!port->rx_active)
        {
          *out_wait_unread = 0u;
          *out_wait_seq = port->rx_overrun_seq;
          *out_wait_flags = port->rx_pending_flags;
          *out_wait_active = false;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return 0;
        }

      sync_dma_rx_progress_locked(port, NULL, NULL);

      ring = port->config.rx_ring;
      ring_bytes = port->config.rx_ring_bytes;
      read_idx = port->rx_read_idx;
      unread = port->rx_unread_bytes;
      overrun_seq = port->rx_overrun_seq;
      pending_flags = port->rx_pending_flags;
      pending_dropped = port->rx_pending_dropped;
      use_dma = port->rx_use_dma;
      discard_mode = port->discard_until_delim;
      prev_cr = port->prev_delim_cr;
      data_mask = port->actual_line.data_bits == 7u ? 0x7Fu : 0xFFu;
      rx_mode = port->config.rx_mode;
      delim = port->config.delimiter;
      max_pkt = port->config.max_packet_bytes;

      if (unread == 0u)
        {
          if (rx_mode == OS_UART_RX_DELIMITED &&
              !discard_mode &&
              (pending_flags & OS_UART_RX_DROPPED) != 0u &&
              pending_dropped > 0u)
            {
              out->bytes_read = 0u;
              out->flags = pending_flags;
              out->dropped_bytes = pending_dropped;
              port->rx_pending_flags = 0u;
              port->rx_pending_dropped = 0u;
              spin_unlock_irqrestore(&priv->session.lock, flags);
              return 1;
            }

          *out_wait_unread = 0u;
          *out_wait_seq = overrun_seq;
          *out_wait_flags = pending_flags;
          *out_wait_active = true;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return 0;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);

      /* Outside spinlock: D-Cache invalidation, scan, mask, and memcpy */
      if (rx_mode == OS_UART_RX_RAW)
        {
          uint32_t to_copy = unread < cap ? unread : cap;

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
          if (use_dma)
            {
              os_dma_invalidate_circular_range(ring, ring_bytes,
                                               read_idx, to_copy);
            }
#else
          (void)use_dma;
#endif

          copy_circular_unlocked(ring, ring_bytes, read_idx,
                                 buf, to_copy, data_mask);

          flags = spin_lock_irqsave(&priv->session.lock);
          if (os_typed_session_is_aborted_locked(&priv->session,
                                                 start_abort_seq))
            {
              spin_unlock_irqrestore(&priv->session.lock, flags);
              return -1;
            }
          sync_dma_rx_progress_locked(port, NULL, NULL);
          if (port->rx_overrun_seq != overrun_seq)
            {
              spin_unlock_irqrestore(&priv->session.lock, flags);
              continue;
            }

          advance_ring_locked(port, to_copy);
          port->rx_total += to_copy;
          out->bytes_read = to_copy;
          out->flags = port->rx_pending_flags;
          out->dropped_bytes = port->rx_pending_dropped;
          port->rx_pending_flags = 0u;
          port->rx_pending_dropped = 0u;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return 1;
        }
      else
        {
          uint32_t effective_max = cap;
          uint32_t cur_off = 0u;
          uint32_t cur_unread = unread;
          bool cur_discard = discard_mode;
          uint8_t cur_prev_cr = prev_cr;
          uint32_t extra_dropped = 0u;
          uint32_t extra_flags = 0u;
          bool found_deliverable = false;
          uint32_t deliver_off = 0u;
          uint32_t deliver_len = 0u;

          if (max_pkt > 0u && max_pkt < effective_max)
            {
              effective_max = max_pkt;
            }

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
          if (use_dma)
            {
              os_dma_invalidate_circular_range(ring, ring_bytes,
                                               read_idx, unread);
            }
#else
          (void)use_dma;
#endif

          while (cur_unread > 0u)
            {
              uint32_t pkt_len = 0u;
              bool found_delim = false;
              uint32_t i;

              if (cur_discard)
                {
                  if (delim == OS_UART_DELIMITER_CRLF && cur_prev_cr != 0u)
                    {
                      uint8_t b0 = (uint8_t)(ring[(read_idx + cur_off) % ring_bytes] & data_mask);
                      cur_prev_cr = 0u;
                      if (b0 == '\n')
                        {
                          cur_off += 1u;
                          cur_unread -= 1u;
                          extra_dropped += 1u;
                          extra_flags |= OS_UART_RX_DROPPED;
                          cur_discard = false;
                          continue;
                        }
                    }

                  for (i = 0u; i < cur_unread; i++)
                    {
                      uint8_t b = (uint8_t)(ring[(read_idx + cur_off + i) % ring_bytes] & data_mask);
                      if (delim == OS_UART_DELIMITER_CR && b == '\r')
                        {
                          pkt_len = i + 1u;
                          found_delim = true;
                          break;
                        }
                      if (delim == OS_UART_DELIMITER_LF && b == '\n')
                        {
                          pkt_len = i + 1u;
                          found_delim = true;
                          break;
                        }
                      if (delim == OS_UART_DELIMITER_CRLF && i + 1u < cur_unread && b == '\r')
                        {
                          uint8_t b_next =
                            (uint8_t)(ring[(read_idx + cur_off + i + 1u) % ring_bytes] & data_mask);
                          if (b_next == '\n')
                            {
                              pkt_len = i + 2u;
                              found_delim = true;
                              break;
                            }
                        }
                    }

                  if (found_delim)
                    {
                      cur_off += pkt_len;
                      cur_unread -= pkt_len;
                      extra_dropped += pkt_len;
                      extra_flags |= OS_UART_RX_DROPPED;
                      cur_discard = false;
                      continue;
                    }
                  else
                    {
                      uint8_t last_b =
                        (uint8_t)(ring[(read_idx + cur_off + cur_unread - 1u) % ring_bytes] & data_mask);
                      cur_prev_cr = (delim == OS_UART_DELIMITER_CRLF && last_b == '\r') ? 1u : 0u;
                      cur_off += cur_unread;
                      extra_dropped += cur_unread;
                      extra_flags |= OS_UART_RX_DROPPED;
                      cur_unread = 0u;
                      break;
                    }
                }

              for (i = 0u; i < cur_unread; i++)
                {
                  uint8_t b = (uint8_t)(ring[(read_idx + cur_off + i) % ring_bytes] & data_mask);
                  if (delim == OS_UART_DELIMITER_CR && b == '\r')
                    {
                      pkt_len = i + 1u;
                      found_delim = true;
                      break;
                    }
                  if (delim == OS_UART_DELIMITER_LF && b == '\n')
                    {
                      pkt_len = i + 1u;
                      found_delim = true;
                      break;
                    }
                  if (delim == OS_UART_DELIMITER_CRLF && i + 1u < cur_unread && b == '\r')
                    {
                      uint8_t b_next =
                        (uint8_t)(ring[(read_idx + cur_off + i + 1u) % ring_bytes] & data_mask);
                      if (b_next == '\n')
                        {
                          pkt_len = i + 2u;
                          found_delim = true;
                          break;
                        }
                    }
                }

              if (found_delim)
                {
                  if (pkt_len > effective_max)
                    {
                      cur_off += pkt_len;
                      cur_unread -= pkt_len;
                      extra_dropped += pkt_len;
                      extra_flags |= OS_UART_RX_DROPPED;
                      continue;
                    }

                  found_deliverable = true;
                  deliver_off = cur_off;
                  deliver_len = pkt_len;
                  break;
                }

              if (cur_unread > effective_max || cur_unread >= ring_bytes)
                {
                  uint8_t last_b =
                    (uint8_t)(ring[(read_idx + cur_off + cur_unread - 1u) % ring_bytes] & data_mask);
                  cur_discard = true;
                  cur_prev_cr = (delim == OS_UART_DELIMITER_CRLF && last_b == '\r') ? 1u : 0u;
                  cur_off += cur_unread;
                  extra_dropped += cur_unread;
                  extra_flags |= OS_UART_RX_DROPPED;
                  cur_unread = 0u;
                  break;
                }

              break;
            }

          if (found_deliverable)
            {
              copy_circular_unlocked(ring, ring_bytes, read_idx + deliver_off,
                                     buf, deliver_len, data_mask);

              flags = spin_lock_irqsave(&priv->session.lock);
              if (os_typed_session_is_aborted_locked(&priv->session,
                                                     start_abort_seq))
                {
                  spin_unlock_irqrestore(&priv->session.lock, flags);
                  return -1;
                }
              sync_dma_rx_progress_locked(port, NULL, NULL);
              if (port->rx_overrun_seq != overrun_seq)
                {
                  spin_unlock_irqrestore(&priv->session.lock, flags);
                  continue;
                }

              advance_ring_locked(port, deliver_off + deliver_len);
              port->discard_until_delim = false;
              port->prev_delim_cr = 0u;
              port->rx_dropped += extra_dropped;
              port->rx_total += deliver_len;
              out->bytes_read = deliver_len;
              out->flags = port->rx_pending_flags | extra_flags | OS_UART_RX_PACKET;
              out->dropped_bytes = port->rx_pending_dropped + extra_dropped;
              port->rx_pending_flags = 0u;
              port->rx_pending_dropped = 0u;
              spin_unlock_irqrestore(&priv->session.lock, flags);
              return 1;
            }

          /* No complete deliverable packet yet: commit any discarded prefix */
          flags = spin_lock_irqsave(&priv->session.lock);
          if (os_typed_session_is_aborted_locked(&priv->session,
                                                 start_abort_seq))
            {
              spin_unlock_irqrestore(&priv->session.lock, flags);
              return -1;
            }
          sync_dma_rx_progress_locked(port, NULL, NULL);
          if (port->rx_overrun_seq != overrun_seq)
            {
              spin_unlock_irqrestore(&priv->session.lock, flags);
              continue;
            }

          if (cur_off > 0u)
            {
              advance_ring_locked(port, cur_off);
              port->discard_until_delim = cur_discard;
              port->prev_delim_cr = cur_prev_cr;
              port->rx_dropped += extra_dropped;
              port->rx_pending_dropped += extra_dropped;
              port->rx_pending_flags |= extra_flags;

              /* If new bytes arrived while we were discarding, re-evaluate immediately */
              if (port->rx_unread_bytes > cur_unread)
                {
                  spin_unlock_irqrestore(&priv->session.lock, flags);
                  continue;
                }

              /* If a complete overlong packet was discarded and ring is now empty, report drop */
              if (port->rx_unread_bytes == 0u &&
                  !port->discard_until_delim &&
                  (port->rx_pending_flags & OS_UART_RX_DROPPED) != 0u &&
                  port->rx_pending_dropped > 0u)
                {
                  out->bytes_read = 0u;
                  out->flags = port->rx_pending_flags;
                  out->dropped_bytes = port->rx_pending_dropped;
                  port->rx_pending_flags = 0u;
                  port->rx_pending_dropped = 0u;
                  spin_unlock_irqrestore(&priv->session.lock, flags);
                  return 1;
                }
            }

          *out_wait_unread = port->rx_unread_bytes;
          *out_wait_seq = port->rx_overrun_seq;
          *out_wait_flags = port->rx_pending_flags;
          *out_wait_active = port->rx_active;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return 0;
        }
    }

  *out_wait_unread = 0u;
  *out_wait_seq = 0u;
  *out_wait_flags = 0u;
  *out_wait_active = false;
  return 0;
}

static os_result poll_uart_read_session(os_uart_port *port,
                                        uint32_t start_abort_seq,
                                        uint8_t *buf,
                                        uint32_t cap,
                                        os_deadline deadline,
                                        os_uart_rx_info *out)
{
  uart_sync_priv *priv = port_priv(port);
  os_uart_rx_mode rx_mode = OS_UART_RX_RAW;
  os_uart_delimiter delim = OS_UART_DELIMITER_NONE;
  uint32_t max_pkt = 0u;
  uint8_t data_mask = 0xFFu;
  bool cur_discard = false;
  uint8_t cur_prev_cr = 0u;
  uint32_t pending_flags = 0u;
  uint32_t pending_dropped = 0u;
  irqstate_t flags;
  os_result res;

  for (; ; )
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return uart_res(OS_CANCELLED);
        }
      if (!port->rx_reconfiguring)
        {
          port->rx_poll_abort = false;
          rx_mode = port->config.rx_mode;
          delim = port->config.delimiter;
          max_pkt = port->config.max_packet_bytes;
          data_mask = port->actual_line.data_bits == 7u ? 0x7Fu : 0xFFu;
          cur_discard = port->discard_until_delim;
          cur_prev_cr = port->prev_delim_cr;
          pending_flags = port->rx_pending_flags;
          pending_dropped = port->rx_pending_dropped;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          break;
        }
      if (deadline.monotonic_ns == 0u)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return uart_res(OS_TIMEOUT);
        }
      port->reader_waiting = true;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      res = os_typed_sem_wait_deadline(&priv->rx_sem, deadline, OS_DOMAIN_UART);
      flags = spin_lock_irqsave(&priv->session.lock);
      port->reader_waiting = false;
      bool cancelled =
        os_typed_session_is_aborted_locked(&priv->session, start_abort_seq);
      spin_unlock_irqrestore(&priv->session.lock, flags);
      if (res.code != OS_OK)
        {
          return cancelled ? uart_res(OS_CANCELLED) : res;
        }
    }

  if (rx_mode == OS_UART_RX_RAW)
    {
      os_uart_rx_info poll_info;
      uint32_t ev = 0u;
      uint32_t i;

      memset(&poll_info, 0, sizeof(poll_info));
      res = port->hw->ops->rx_poll(port->hw, buf, cap, deadline,
                                   &port->rx_poll_abort, &poll_info);
      if (poll_info.bytes_read > cap)
        {
          poll_info.bytes_read = cap;
        }
      if (res.code == OS_OK && poll_info.bytes_read > 0u && data_mask != 0xFFu)
        {
          for (i = 0u; i < poll_info.bytes_read; i++)
            {
              buf[i] &= data_mask;
            }
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      if ((poll_info.flags & OS_UART_RX_ERROR) != 0u)
        {
          port->error_count++;
          ev |= OS_UART_EV_ERROR;
        }
      if (poll_info.dropped_bytes > 0u)
        {
          port->rx_dropped += poll_info.dropped_bytes;
          ev |= OS_UART_EV_ERROR;
        }

      if (res.code == OS_OK && poll_info.bytes_read > 0u)
        {
          port->rx_total += poll_info.bytes_read;
          out->bytes_read = poll_info.bytes_read;
          out->flags = port->rx_pending_flags | poll_info.flags;
          out->dropped_bytes = port->rx_pending_dropped + poll_info.dropped_bytes;
          port->rx_pending_flags = 0u;
          port->rx_pending_dropped = 0u;
          ev |= OS_UART_EV_RX_READY;
        }
      else
        {
          uint32_t aborted_bytes = poll_info.bytes_read;

          if (os_typed_session_is_aborted_locked(&priv->session,
                                                 start_abort_seq))
            {
              res = uart_res(OS_CANCELLED);
            }
          else if (res.code == OS_OK)
            {
              res = uart_res(OS_TIMEOUT);
            }

          if (aborted_bytes > 0u)
            {
              port->rx_dropped += aborted_bytes;
              ev |= OS_UART_EV_ERROR;
            }
          if ((poll_info.flags & OS_UART_RX_ERROR) != 0u)
            {
              port->rx_pending_flags |= OS_UART_RX_ERROR;
            }
          if (poll_info.dropped_bytes > 0u || aborted_bytes > 0u ||
              (poll_info.flags & OS_UART_RX_DROPPED) != 0u)
            {
              port->rx_pending_flags |= OS_UART_RX_DROPPED;
              port->rx_pending_dropped += poll_info.dropped_bytes + aborted_bytes;
            }
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (ev != 0u)
        {
          invoke_listener_unlocked(port, ev);
        }
      return res;
    }

  /* Delimited polling RX: 1-byte polling state machine over ops->rx_poll */
  {
    uint32_t effective_max = (max_pkt > 0u && max_pkt < cap) ? max_pkt : cap;
    uint32_t pkt_len = 0u;
    uint32_t cur_discard_bytes = 0u;
    uint32_t extra_dropped = 0u;
    uint32_t hw_dropped = 0u;
    uint32_t extra_flags = 0u;
    uint32_t saw_rx_err = 0u;

    for (; ; )
      {
        bool can_report_drop_now =
          (pkt_len == 0u && !cur_discard &&
           (extra_dropped > 0u ||
            (pending_dropped > 0u &&
             (pending_flags & OS_UART_RX_DROPPED) != 0u)));
        os_deadline step_deadline =
          can_report_drop_now ? OS_DEADLINE_IMMEDIATE : deadline;
        os_uart_rx_info byte_info;
        uint8_t raw_b = 0u;
        uint8_t b;

        memset(&byte_info, 0, sizeof(byte_info));
        res = port->hw->ops->rx_poll(port->hw, &raw_b, 1u, step_deadline,
                                     &port->rx_poll_abort, &byte_info);
        if ((byte_info.flags & OS_UART_RX_ERROR) != 0u)
          {
            saw_rx_err++;
            extra_flags |= OS_UART_RX_ERROR;
          }
        if (byte_info.dropped_bytes > 0u)
          {
            hw_dropped += byte_info.dropped_bytes;
            extra_flags |= OS_UART_RX_DROPPED;
          }

        if (res.code != OS_OK || byte_info.bytes_read == 0u)
          {
            uint32_t ev = 0u;

            if (can_report_drop_now && res.code == OS_TIMEOUT)
              {
                flags = spin_lock_irqsave(&priv->session.lock);
                port->discard_until_delim = false;
                port->prev_delim_cr = 0u;
                port->error_count += saw_rx_err;
                port->rx_dropped += extra_dropped + hw_dropped;
                out->bytes_read = 0u;
                out->flags = port->rx_pending_flags | extra_flags | OS_UART_RX_DROPPED;
                out->dropped_bytes =
                  port->rx_pending_dropped + extra_dropped + hw_dropped;
                port->rx_pending_flags = 0u;
                port->rx_pending_dropped = 0u;
                if (saw_rx_err > 0u || out->dropped_bytes > 0u)
                  {
                    ev |= OS_UART_EV_ERROR;
                  }
                spin_unlock_irqrestore(&priv->session.lock, flags);

                if (ev != 0u)
                  {
                    invoke_listener_unlocked(port, ev);
                  }
                return OS_RESULT_OK;
              }

            flags = spin_lock_irqsave(&priv->session.lock);
            if (os_typed_session_is_aborted_locked(&priv->session,
                                                   start_abort_seq))
              {
                res = uart_res(OS_CANCELLED);
              }
            else if (res.code == OS_OK)
              {
                res = uart_res(OS_TIMEOUT);
              }

            port->discard_until_delim = cur_discard;
            port->prev_delim_cr = cur_prev_cr;
            port->error_count += saw_rx_err;

            {
              uint32_t newly_dropped =
                extra_dropped + hw_dropped + cur_discard_bytes + pkt_len;
              if (newly_dropped > 0u)
                {
                  port->rx_dropped += newly_dropped;
                  port->rx_pending_dropped += newly_dropped;
                  port->rx_pending_flags |= OS_UART_RX_DROPPED;
                  ev |= OS_UART_EV_ERROR;
                }
            }
            if (saw_rx_err > 0u)
              {
                port->rx_pending_flags |= OS_UART_RX_ERROR;
                ev |= OS_UART_EV_ERROR;
              }
            spin_unlock_irqrestore(&priv->session.lock, flags);

            if (ev != 0u)
              {
                invoke_listener_unlocked(port, ev);
              }
            return res;
          }

        b = (uint8_t)(raw_b & data_mask);

        if (cur_discard)
          {
            bool delim_done = false;
            cur_discard_bytes++;

            if (delim == OS_UART_DELIMITER_CR && b == '\r')
              {
                delim_done = true;
              }
            else if (delim == OS_UART_DELIMITER_LF && b == '\n')
              {
                delim_done = true;
              }
            else if (delim == OS_UART_DELIMITER_CRLF)
              {
                if (cur_prev_cr != 0u && b == '\n')
                  {
                    delim_done = true;
                    cur_prev_cr = 0u;
                  }
                else
                  {
                    cur_prev_cr = (b == '\r') ? 1u : 0u;
                  }
              }

            if (delim_done)
              {
                extra_dropped += cur_discard_bytes;
                cur_discard_bytes = 0u;
                extra_flags |= OS_UART_RX_DROPPED;
                cur_discard = false;
                cur_prev_cr = 0u;
              }
            continue;
          }

        if (pkt_len < effective_max)
          {
            bool deliver = false;
            buf[pkt_len] = b;
            pkt_len++;

            if (delim == OS_UART_DELIMITER_CR && b == '\r')
              {
                deliver = true;
              }
            else if (delim == OS_UART_DELIMITER_LF && b == '\n')
              {
                deliver = true;
              }
            else if (delim == OS_UART_DELIMITER_CRLF &&
                     pkt_len >= 2u &&
                     buf[pkt_len - 2u] == '\r' &&
                     b == '\n')
              {
                deliver = true;
              }

            if (deliver)
              {
                uint32_t ev = OS_UART_EV_RX_READY;

                flags = spin_lock_irqsave(&priv->session.lock);
                port->discard_until_delim = false;
                port->prev_delim_cr = 0u;
                port->error_count += saw_rx_err;
                port->rx_dropped += extra_dropped + hw_dropped;
                port->rx_total += pkt_len;
                out->bytes_read = pkt_len;
                out->flags =
                  port->rx_pending_flags | extra_flags | OS_UART_RX_PACKET;
                out->dropped_bytes =
                  port->rx_pending_dropped + extra_dropped + hw_dropped;
                port->rx_pending_flags = 0u;
                port->rx_pending_dropped = 0u;
                if (saw_rx_err > 0u || out->dropped_bytes > 0u)
                  {
                    ev |= OS_UART_EV_ERROR;
                  }
                spin_unlock_irqrestore(&priv->session.lock, flags);

                invoke_listener_unlocked(port, ev);
                return OS_RESULT_OK;
              }
          }
        else
          {
            uint8_t prev_b = pkt_len > 0u ? buf[pkt_len - 1u] : 0u;
            uint32_t over_total = pkt_len + 1u;
            bool delim_done =
              (delim == OS_UART_DELIMITER_CR && b == '\r') ||
              (delim == OS_UART_DELIMITER_LF && b == '\n') ||
              (delim == OS_UART_DELIMITER_CRLF && prev_b == '\r' && b == '\n');

            pkt_len = 0u;
            if (delim_done)
              {
                extra_dropped += over_total;
                extra_flags |= OS_UART_RX_DROPPED;
                cur_discard = false;
                cur_prev_cr = 0u;
              }
            else
              {
                cur_discard = true;
                cur_discard_bytes = over_total;
                cur_prev_cr = (delim == OS_UART_DELIMITER_CRLF && b == '\r') ?
                              1u : 0u;
              }
          }
      }
  }
}

os_result os_uart_read(os_uart uart,
                       uint8_t *buf,
                       uint32_t cap,
                       os_deadline deadline,
                       os_uart_rx_info *out)
{
  os_uart_port *port = NULL;
  uart_sync_priv *priv;
  os_uart_rx_info local_info;
  uint32_t start_abort_seq;
  bool use_poll_rx;
  irqstate_t flags;
  os_result res = OS_RESULT_OK;

  memset(&local_info, 0, sizeof(local_info));
  if (out != NULL)
    {
      *out = local_info;
    }

  if (up_interrupt_context())
    {
      return uart_res(OS_INVALID_CONTEXT);
    }

  if (buf == NULL || cap == 0u || out == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(uart, &port));
  priv = port_priv(port);

  /* U2: Concurrent second reader must immediately receive OS_BUSY */
  flags = spin_lock_irqsave(&priv->session.lock);
  if (priv->session.closing)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_session_op(port);
      return uart_res(OS_CANCELLED);
    }
  if (port->config.rx_mode == OS_UART_RX_DISABLED)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_session_op(port);
      return uart_res(OS_UNSUPPORTED);
    }
  use_poll_rx = (port->config.dma.rx_mode == OS_TRANSPORT_POLL);
  if (use_poll_rx)
    {
      if (port->hw == NULL || port->hw->ops == NULL ||
          port->hw->ops->rx_poll == NULL)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          release_session_op(port);
          return uart_res(OS_UNSUPPORTED);
        }
    }
  else if ((!port->rx_active && !port->rx_reconfiguring && !port->rx_starting) ||
           port->config.rx_ring == NULL ||
           port->config.rx_ring_bytes == 0u)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_session_op(port);
      return uart_res(OS_UNSUPPORTED);
    }
  if (port->reader_busy)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_session_op(port);
      return uart_res(OS_BUSY);
    }
  start_abort_seq = priv->session.abort_seq;
  port->reader_busy = true;
  if (use_poll_rx)
    {
      port->rx_poll_abort = false;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (use_poll_rx)
    {
      res = poll_uart_read_session(port, start_abort_seq, buf, cap,
                                   deadline, &local_info);
      if (res.code == OS_OK)
        {
          *out = local_info;
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      port->reader_busy = false;
      port->reader_waiting = false;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      release_session_op(port);
      return res;
    }

  for (; ; )
    {
      uint32_t wait_unread = 0u;
      uint32_t wait_seq = 0u;
      uint32_t wait_flags = 0u;
      bool wait_active = false;
      int rc = try_extract_rx_pass(port, start_abort_seq, buf, cap, &local_info,
                                   &wait_unread, &wait_seq, &wait_flags,
                                   &wait_active);
      if (rc > 0)
        {
          *out = local_info;
          res = OS_RESULT_OK;
          break;
        }
      if (rc == -1)
        {
          res = uart_res(OS_CANCELLED);
          break;
        }
      if (rc == -2)
        {
          res = uart_res(OS_UNSUPPORTED);
          break;
        }

      if (deadline.monotonic_ns == 0u)
        {
          res = uart_res(OS_TIMEOUT);
          break;
        }

      /* Drain stale semaphore tokens UNLOCKED, then arm reader_waiting under
       * spinlock only if zero new RX activity arrived in the meantime.
       */
      os_typed_sem_drain(&priv->rx_sem);

      flags = spin_lock_irqsave(&priv->session.lock);
      if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          res = uart_res(OS_CANCELLED);
          break;
        }
      if (!port->rx_active && !port->rx_reconfiguring && !port->rx_starting)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          res = uart_res(OS_UNSUPPORTED);
          break;
        }
      sync_dma_rx_progress_locked(port, NULL, NULL);
      if (port->rx_active != wait_active ||
          port->rx_unread_bytes != wait_unread ||
          port->rx_overrun_seq != wait_seq ||
          port->rx_pending_flags != wait_flags)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          continue;
        }
      port->reader_waiting = true;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      res = os_typed_sem_wait_deadline(&priv->rx_sem, deadline, OS_DOMAIN_UART);

      flags = spin_lock_irqsave(&priv->session.lock);
      port->reader_waiting = false;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (res.code != OS_OK)
        {
          rc = try_extract_rx_pass(port, start_abort_seq, buf, cap, &local_info,
                                   &wait_unread, &wait_seq, &wait_flags,
                                   &wait_active);
          if (rc > 0)
            {
              *out = local_info;
              res = OS_RESULT_OK;
            }
          else if (rc == -1)
            {
              res = uart_res(OS_CANCELLED);
            }
          else if (rc == -2)
            {
              res = uart_res(OS_UNSUPPORTED);
            }
          break;
        }
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  port->reader_busy = false;
  port->reader_waiting = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  release_session_op(port);
  return res;
}

os_result os_uart_abort(os_uart uart)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_uart_port *port;
  uart_sync_priv *priv;
  irqstate_t flags;
  os_result res;

  if (!os_handle_unpack(uart.v, &slot, &gen))
    {
      return uart_res(OS_NOT_FOUND);
    }

  port = find_port_by_slot(slot);
  if (port == NULL || !port->initialized)
    {
      return uart_res(OS_NOT_FOUND);
    }

  priv = port_priv(port);
  res = os_typed_session_abort(&priv->session, uart.v, OS_DOMAIN_UART);
  if (res.code != OS_OK)
    {
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  port->tx_poll_abort = true;
  port->rx_poll_abort = true;
  port->reader_waiting = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  wake_all_waiters(port);
  return OS_RESULT_OK;
}

os_result os_uart_get_info(os_uart uart, os_uart_info *out)
{
  os_uart_port *port = NULL;
  uart_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(uart, &port));
  priv = port_priv(port);

  flags = spin_lock_irqsave(&priv->session.lock);
  out->initial_line = port->config.initial_line;
  out->rx_ring_bytes = port->config.rx_ring_bytes;
  out->max_packet_bytes = port->config.max_packet_bytes;
  out->rx_enabled = (port->config.rx_mode != OS_UART_RX_DISABLED);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  release_session_op(port);
  return OS_RESULT_OK;
}

os_result os_uart_get_state(os_uart uart, os_uart_state *out)
{
  os_uart_port *port = NULL;
  uart_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(uart, &port));
  priv = port_priv(port);

  flags = spin_lock_irqsave(&priv->session.lock);
  sync_dma_rx_progress_locked(port, NULL, NULL);
  out->actual_line = port->actual_line;
  out->rx_bytes = port->rx_total;
  out->tx_bytes = port->tx_total;
  out->error_count = port->error_count;
  out->dropped_bytes = port->rx_dropped;
  out->open = priv->session.open && !priv->session.closing;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  release_session_op(port);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Console Transport Adapter (g_os_uart_console_ops)
 * ========================================================================= */

static void uart_console_on_uart_event(os_uart_listener *self, uint32_t events)
{
  uart_sync_priv *priv =
    OS_CONTAINER_OF(self, uart_sync_priv, console_uart_listener);
  os_console_rx_listener *cb = NULL;
  irqstate_t flags;

  if ((events & (OS_UART_EV_RX_READY | OS_UART_EV_ERROR)) == 0u)
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  cb = priv->console_rx_listener;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (cb != NULL && cb->on_rx_ready != NULL)
    {
      cb->on_rx_ready(cb);
    }
}

static os_result uart_console_open_device(const os_device_desc *dev,
                                          uint32_t *out_handle,
                                          os_console_transport_caps *out_caps)
{
  os_uart uart = OS_UART_INVALID;
  os_uart_info uinfo;
  os_uart_state st;
  os_result res;

  if (out_handle != NULL)
    {
      *out_handle = 0u;
    }
  if (out_caps != NULL)
    {
      memset(out_caps, 0, sizeof(*out_caps));
    }

  if (dev == NULL || out_handle == NULL || out_caps == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  res = os_uart_open_device(dev, &uart);
  if (res.code != OS_OK)
    {
      return res;
    }

  memset(&uinfo, 0, sizeof(uinfo));
  res = os_uart_get_info(uart, &uinfo);
  if (res.code != OS_OK)
    {
      (void)os_uart_close(uart, os_typed_deadline_after_ms(200u));
      return res;
    }

  memset(&st, 0, sizeof(st));
  if (os_uart_get_state(uart, &st).code == OS_OK &&
      st.actual_line.baudrate != 0u)
    {
      out_caps->baudrate = st.actual_line.baudrate;
    }
  else
    {
      out_caps->baudrate = uinfo.initial_line.baudrate;
    }

  out_caps->rx_enabled = uinfo.rx_enabled;
  *out_handle = uart.v;
  return OS_RESULT_OK;
}

static os_result uart_console_close(uint32_t handle, os_deadline deadline)
{
  return os_uart_close((os_uart){ handle }, deadline);
}

static os_result uart_console_write(uint32_t handle,
                                    const uint8_t *buf,
                                    uint32_t len,
                                    os_deadline deadline,
                                    uint32_t *out_sent)
{
  return os_uart_send((os_uart){ handle }, buf, len, deadline, out_sent);
}

static os_result uart_console_read(uint32_t handle,
                                   uint8_t *buf,
                                   uint32_t len,
                                   os_deadline deadline,
                                   uint32_t *out_read)
{
  os_uart uart = { handle };
  os_uart_port *port = NULL;
  uart_sync_priv *priv;
  os_uart_rx_info info;
  os_uart_rx_mode rx_mode;
  os_transport_mode rx_transport;
  uint32_t start_abort_seq;
  irqstate_t flags;
  os_result res;

  if (out_read != NULL)
    {
      *out_read = 0u;
    }
  if (buf == NULL || len == 0u || out_read == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_session_op(uart, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  rx_mode = port->config.rx_mode;
  rx_transport = port->config.dma.rx_mode;
  start_abort_seq = priv->session.abort_seq;
  spin_unlock_irqrestore(&priv->session.lock, flags);
  release_session_op(port);

  if (rx_mode != OS_UART_RX_DISABLED && rx_transport == OS_TRANSPORT_POLL)
    {
      if (rx_mode == OS_UART_RX_DELIMITED)
        {
          /* Immediate probe in delimited polling mode would consume and
           * discard an incomplete line before its delimiter arrives.
           */
          if (deadline.monotonic_ns == 0u)
            {
              return uart_res(OS_TIMEOUT);
            }
        }
      else if (deadline.monotonic_ns != 0u)
        {
          /* Cooperative poll loop avoids 100% CPU busy-wait inside backend
           * rx_poll while honoring deadline, abort, and close.
           */
          for (; ; )
            {
              bool cancelled;

              memset(&info, 0, sizeof(info));
              res = os_uart_read(uart, buf, len, OS_DEADLINE_IMMEDIATE, &info);
              if (res.code == OS_OK)
                {
                  *out_read = info.bytes_read;
                  return OS_RESULT_OK;
                }
              if (res.code != OS_TIMEOUT)
                {
                  return res;
                }
              if (os_typed_deadline_expired(deadline))
                {
                  return uart_res(OS_TIMEOUT);
                }

              os_typed_sleep_us(1000u);

              res = acquire_session_op(uart, &port);
              if (res.code != OS_OK)
                {
                  return res;
                }
              priv = port_priv(port);
              flags = spin_lock_irqsave(&priv->session.lock);
              cancelled = os_typed_session_is_aborted_locked(&priv->session,
                                                             start_abort_seq);
              spin_unlock_irqrestore(&priv->session.lock, flags);
              release_session_op(port);
              if (cancelled)
                {
                  return uart_res(OS_CANCELLED);
                }
            }
        }
    }

  memset(&info, 0, sizeof(info));
  res = os_uart_read(uart, buf, len, deadline, &info);
  if (res.code == OS_OK)
    {
      *out_read = info.bytes_read;
    }

  return res;
}

static os_result uart_console_drain(uint32_t handle, os_deadline deadline)
{
  return os_uart_drain((os_uart){ handle }, deadline);
}

static os_result uart_console_set_rx_listener(
    uint32_t handle,
    os_console_rx_listener *listener)
{
  os_uart uart = { handle };
  os_uart_port *port = NULL;
  uart_sync_priv *priv;
  bool can_notify_rx;
  irqstate_t flags;
  os_result res;

  if (listener != NULL && listener->on_rx_ready == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  res = acquire_session_op(uart, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  can_notify_rx = (port->config.rx_mode != OS_UART_RX_DISABLED &&
                   port->config.dma.rx_mode != OS_TRANSPORT_POLL);
  spin_unlock_irqrestore(&priv->session.lock, flags);
  release_session_op(port);

  if (listener != NULL && !can_notify_rx)
    {
      return uart_res(OS_UNSUPPORTED);
    }

  res = os_uart_set_listener(uart, NULL, 0u);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = acquire_session_op(uart, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  priv->console_uart_listener.on_event = uart_console_on_uart_event;
  priv->console_rx_listener = listener;
  spin_unlock_irqrestore(&priv->session.lock, flags);
  release_session_op(port);

  if (listener == NULL)
    {
      return OS_RESULT_OK;
    }

  return os_uart_set_listener(uart, &priv->console_uart_listener,
                              OS_UART_EV_RX_READY | OS_UART_EV_ERROR);
}

const os_console_transport_ops g_os_uart_console_ops =
{
  .open_device     = uart_console_open_device,
  .close           = uart_console_close,
  .write           = uart_console_write,
  .read            = uart_console_read,
  .drain           = uart_console_drain,
  .set_rx_listener = uart_console_set_rx_listener
};
