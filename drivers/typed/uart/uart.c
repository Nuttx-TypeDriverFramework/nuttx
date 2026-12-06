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
  spinlock_t lock;
  sem_t tx_serial_sem;
  sem_t cfg_serial_sem;
  sem_t rx_sem;
  sem_t tx_done_sem;
  sem_t close_quiesce_sem;
  os_uart_port *next_port;
} uart_sync_priv;

_Static_assert(sizeof(uart_sync_priv) <=
               sizeof(((struct os_uart_port *)0)->sync_storage),
               "os_uart_port.sync_storage too small for uart_sync_priv");
_Static_assert(_Alignof(uart_sync_priv) <= _Alignof(uint64_t),
               "os_uart_port.sync_storage alignment mismatch");

static spinlock_t g_uart_list_lock = SP_UNLOCKED;
static os_uart_port *g_uart_ports_head;
static uint16_t g_next_uart_slot;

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

  flags = spin_lock_irqsave(&priv->lock);
  if (port->open && !port->closing &&
      port->listener != NULL && port->listener->on_event != NULL)
    {
      matched = raw_events & port->listener_mask;
      if (matched != 0u)
        {
          cb = port->listener;
          port->active_callbacks++;
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (cb != NULL)
    {
      cb->on_event(cb, matched);

      flags = spin_lock_irqsave(&priv->lock);
      if (port->active_callbacks > 0u)
        {
          port->active_callbacks--;
        }
      if (port->closing && port->active_ops == 0u && port->active_callbacks == 0u)
        {
          (void)nxsem_post(&priv->close_quiesce_sem);
        }
      spin_unlock_irqrestore(&priv->lock, flags);
    }
}

static os_uart_port *find_port_by_slot(uint16_t slot)
{
  irqstate_t flags = spin_lock_irqsave(&g_uart_list_lock);
  os_uart_port *cur = g_uart_ports_head;

  while (cur != NULL)
    {
      if (cur->slot_index == slot)
        {
          break;
        }
      cur = port_priv(cur)->next_port;
    }

  spin_unlock_irqrestore(&g_uart_list_lock, flags);
  return cur;
}

static os_result acquire_session_op(os_uart handle, os_uart_port **out_port)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_uart_port *port;
  uart_sync_priv *priv;
  irqstate_t flags;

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

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (!port->open || port->closing || port->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return uart_res(OS_NOT_FOUND);
    }

  port->active_ops++;
  spin_unlock_irqrestore(&priv->lock, flags);
  *out_port = port;
  return OS_RESULT_OK;
}

static void release_session_op(os_uart_port *port)
{
  uart_sync_priv *priv = port_priv(port);
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  if (port->active_ops > 0u)
    {
      port->active_ops--;
    }
  if (port->closing && port->active_ops == 0u && port->active_callbacks == 0u)
    {
      (void)nxsem_post(&priv->close_quiesce_sem);
    }

  spin_unlock_irqrestore(&priv->lock, flags);
}

static void wake_all_waiters(os_uart_port *port)
{
  uart_sync_priv *priv = port_priv(port);

  (void)nxsem_post(&priv->rx_sem);
  os_typed_sem_post_n(&priv->tx_done_sem, 4u);
}

void os_uart_family_reset(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_uart_list_lock);
  os_uart_port *cur = g_uart_ports_head;

  g_uart_ports_head = NULL;
  g_next_uart_slot = 0u;
  spin_unlock_irqrestore(&g_uart_list_lock, flags);

  while (cur != NULL)
    {
      uart_sync_priv *priv = port_priv(cur);
      os_uart_port *next = priv->next_port;

      if (cur->initialized)
        {
          (void)nxsem_destroy(&priv->tx_serial_sem);
          (void)nxsem_destroy(&priv->cfg_serial_sem);
          (void)nxsem_destroy(&priv->rx_sem);
          (void)nxsem_destroy(&priv->tx_done_sem);
          (void)nxsem_destroy(&priv->close_quiesce_sem);
          cur->initialized = false;
          cur->registered = false;
          cur->open = false;
        }

      cur = next;
    }
}

static inline bool uart_needs_irq(const os_uart_port *port)
{
  return port->config.dma.tx_mode != OS_TRANSPORT_POLL ||
         (port->config.rx_mode != OS_UART_RX_DISABLED &&
          port->config.dma.rx_mode != OS_TRANSPORT_POLL);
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
  irqstate_t flags;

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
      spin_lock_init(&priv->lock);
      if (nxsem_init(&priv->tx_serial_sem, 0, 1) != 0)
        {
          return NULL;
        }
      if (nxsem_init(&priv->cfg_serial_sem, 0, 1) != 0)
        {
          (void)nxsem_destroy(&priv->tx_serial_sem);
          return NULL;
        }
      if (nxsem_init(&priv->rx_sem, 0, 0) != 0)
        {
          (void)nxsem_destroy(&priv->cfg_serial_sem);
          (void)nxsem_destroy(&priv->tx_serial_sem);
          return NULL;
        }
      if (nxsem_init(&priv->tx_done_sem, 0, 0) != 0)
        {
          (void)nxsem_destroy(&priv->rx_sem);
          (void)nxsem_destroy(&priv->cfg_serial_sem);
          (void)nxsem_destroy(&priv->tx_serial_sem);
          return NULL;
        }
      if (nxsem_init(&priv->close_quiesce_sem, 0, 0) != 0)
        {
          (void)nxsem_destroy(&priv->tx_done_sem);
          (void)nxsem_destroy(&priv->rx_sem);
          (void)nxsem_destroy(&priv->cfg_serial_sem);
          (void)nxsem_destroy(&priv->tx_serial_sem);
          return NULL;
        }

      port->generation = 1u;
      port->initialized = true;
    }

  port->dev = dev;
  port->hw = hw;
  port->config = *fcfg;
  port->actual_line = fcfg->initial_line;

  flags = spin_lock_irqsave(&g_uart_list_lock);
  if (!port->registered)
    {
      os_uart_port *it = g_uart_ports_head;
      bool already_linked = false;
      while (it != NULL)
        {
          if (it == port)
            {
              already_linked = true;
              break;
            }
          it = port_priv(it)->next_port;
        }
      if (!already_linked)
        {
          port->slot_index = g_next_uart_slot++;
          priv->next_port = g_uart_ports_head;
          g_uart_ports_head = port;
        }
      port->registered = true;
    }
  spin_unlock_irqrestore(&g_uart_list_lock, flags);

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
  flags = spin_lock_irqsave(&priv->lock);
  if (!port->rx_active || port->config.rx_ring_bytes == 0u)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return 0u;
    }
  unread = port->rx_unread_bytes;
  cap = port->config.rx_ring_bytes;
  spin_unlock_irqrestore(&priv->lock, flags);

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

  flags = spin_lock_irqsave(&priv->lock);
  if (!port->open || port->closing || (!port->rx_active && !port->rx_starting))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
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
  spin_unlock_irqrestore(&priv->lock, flags);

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
  flags = spin_lock_irqsave(&priv->lock);
  if (port->open && !port->closing && (port->rx_active || port->rx_starting))
    {
      active = true;
      if (data != NULL && len > 0u)
        {
          append_cpu_rx_locked(port, data, len, &overflow);
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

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
  flags = spin_lock_irqsave(&priv->lock);
  if (port->open && !port->closing)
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
  spin_unlock_irqrestore(&priv->lock, flags);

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
  flags = spin_lock_irqsave(&priv->lock);
  if (port->open && !port->closing && (port->rx_active || port->rx_starting))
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
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake_reader)
    {
      (void)nxsem_post(&priv->rx_sem);
    }

  if (active)
    {
      invoke_listener_unlocked(port, OS_UART_EV_ERROR);
    }
}

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
static void advance_dma_tx_steps(os_uart_port *port)
{
  uart_sync_priv *priv = port_priv(port);
  irqstate_t flags;
  bool notify = false;
  os_result err_snapshot = OS_RESULT_OK;

  flags = spin_lock_irqsave(&priv->lock);
  for (; ; )
    {
      if (!port->open || !port->tx_active)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          return;
        }

      (void)os_dma_stream_complete_step(&port->tx_stream,
                                        port->tx_seg.length, true);
      port->tx_sent_done += port->tx_seg.length;

      if (port->tx_sent_done < port->tx_total_req &&
          !port->closing &&
          port->abort_seq == port->tx_abort_seq)
        {
          os_result step_res;
          memset(&port->tx_seg, 0, sizeof(port->tx_seg));
          step_res = os_dma_stream_next(&port->tx_stream, &port->tx_seg);
          if (step_res.code == OS_OK && port->tx_seg.length > 0u)
            {
              uintptr_t bus_addr = port->tx_seg.bus_addr;
              uint32_t step_len = port->tx_seg.length;
              bool is_last =
                (port->tx_sent_done + step_len >= port->tx_total_req);

              port->tx_launching_step = true;
              port->tx_pending_step_done = false;
              port->tx_pending_step_error = false;
              port->tx_pending_err_sent = 0u;
              spin_unlock_irqrestore(&priv->lock, flags);

              step_res = port->hw->ops->tx_dma(port->hw, bus_addr,
                                               step_len, is_last);

              flags = spin_lock_irqsave(&priv->lock);
              port->tx_launching_step = false;
              if (!port->open || !port->tx_active)
                {
                  spin_unlock_irqrestore(&priv->lock, flags);
                  return;
                }

              if (step_res.code == OS_OK)
                {
                  if (port->tx_pending_step_error)
                    {
                      uint32_t partial = port->tx_pending_err_sent;
                      if (partial > step_len)
                        {
                          partial = step_len;
                        }
                      port->tx_pending_step_error = false;
                      port->tx_sent_done += partial;
                      port->error_count++;
                      port->tx_err = uart_res(OS_IO_ERROR);
                      err_snapshot = port->tx_err;
                      os_dma_stream_close(&port->tx_stream);
                      port->tx_active = false;
                      port->tx_done_flag = true;
                      notify = true;
                      break;
                    }
                  if (port->tx_pending_step_done)
                    {
                      port->tx_pending_step_done = false;
                      continue;
                    }
                  spin_unlock_irqrestore(&priv->lock, flags);
                  return;
                }
            }

          port->tx_err = step_res.code != OS_OK ?
                         step_res : uart_res(OS_IO_ERROR);
          err_snapshot = port->tx_err;
          os_dma_stream_close(&port->tx_stream);
          port->tx_active = false;
          port->tx_done_flag = true;
          notify = true;
          break;
        }
      else
        {
          err_snapshot = port->tx_err;
          os_dma_stream_close(&port->tx_stream);
          port->tx_active = false;
          port->tx_done_flag = true;
          notify = true;
          break;
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (notify)
    {
      (void)nxsem_post(&priv->tx_done_sem);
      if (err_snapshot.code == OS_OK)
        {
          invoke_listener_unlocked(port, OS_UART_EV_TX_DONE);
        }
      else
        {
          invoke_listener_unlocked(port, OS_UART_EV_ERROR);
        }
    }
}
#endif

void os_uart_backend_tx_done(os_uart_port *port)
{
  uart_sync_priv *priv;
  irqstate_t flags;
  bool notify_cpu = false;

  if (port == NULL || !port->initialized)
    {
      return;
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (port->open && port->tx_active)
    {
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      if (port->tx_use_dma)
        {
          if (port->tx_launching_step)
            {
              port->tx_pending_step_done = true;
              spin_unlock_irqrestore(&priv->lock, flags);
              return;
            }
          spin_unlock_irqrestore(&priv->lock, flags);
          advance_dma_tx_steps(port);
          return;
        }
#endif
      port->tx_sent_done = port->tx_total_req;
      port->tx_active = false;
      port->tx_done_flag = true;
      notify_cpu = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (notify_cpu)
    {
      (void)nxsem_post(&priv->tx_done_sem);
      invoke_listener_unlocked(port, OS_UART_EV_TX_DONE);
    }
}

void os_uart_backend_tx_error(os_uart_port *port, uint32_t sent_bytes)
{
  uart_sync_priv *priv;
  irqstate_t flags;
  bool notify = false;

  if (port == NULL || !port->initialized)
    {
      return;
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (port->open && port->tx_active)
    {
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      if (port->tx_use_dma && port->tx_launching_step)
        {
          port->tx_pending_step_error = true;
          port->tx_pending_err_sent = sent_bytes;
          spin_unlock_irqrestore(&priv->lock, flags);
          return;
        }

      if (port->tx_use_dma)
        {
          uint32_t partial = sent_bytes;
          if (partial > port->tx_seg.length)
            {
              partial = port->tx_seg.length;
            }
          port->tx_sent_done += partial;
          os_dma_stream_close(&port->tx_stream);
        }
      else
#endif
        {
          port->tx_sent_done = sent_bytes <= port->tx_total_req ?
                               sent_bytes : port->tx_total_req;
        }

      port->error_count++;
      port->tx_err = uart_res(OS_IO_ERROR);
      port->tx_active = false;
      port->tx_done_flag = true;
      notify = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (notify)
    {
      (void)nxsem_post(&priv->tx_done_sem);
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
      flags = spin_lock_irqsave(&priv->lock);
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
      spin_unlock_irqrestore(&priv->lock, flags);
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

  flags = spin_lock_irqsave(&priv->lock);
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
  spin_unlock_irqrestore(&priv->lock, flags);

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
      flags = spin_lock_irqsave(&priv->lock);
      port->rx_starting = false;
      port->rx_active = false;
      port->rx_ring_bus_addr = 0u;
      spin_unlock_irqrestore(&priv->lock, flags);
      return res;
    }

  {
    bool new_data = false;
    bool overflow = false;

    flags = spin_lock_irqsave(&priv->lock);
    port->rx_starting = false;
    port->rx_active = true;
    if (use_dma)
      {
        sync_dma_rx_progress_locked(port, &new_data, &overflow);
      }
    spin_unlock_irqrestore(&priv->lock, flags);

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
  flags = spin_lock_irqsave(&priv->lock);
  if (port->open || port->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return uart_res(OS_BUSY);
    }

  port->open = true;
  port->closing = false;
  port->reader_busy = false;
  port->reader_waiting = false;
  port->abort_seq = 0u;
  port->listener = NULL;
  port->listener_mask = 0u;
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
  port->active_ops = 0u;
  port->active_callbacks = 0u;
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
  spin_unlock_irqrestore(&priv->lock, flags);

  os_typed_sem_drain(&priv->rx_sem);
  os_typed_sem_drain(&priv->tx_done_sem);
  os_typed_sem_drain(&priv->close_quiesce_sem);
  os_typed_sem_drain(&priv->tx_serial_sem);
  (void)nxsem_post(&priv->tx_serial_sem);
  os_typed_sem_drain(&priv->cfg_serial_sem);
  (void)nxsem_post(&priv->cfg_serial_sem);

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

  flags = spin_lock_irqsave(&priv->lock);
  if (port->generation == 0u)
    {
      port->generation = 1u;
    }
  out->v = os_handle_pack(port->slot_index, port->generation);
  spin_unlock_irqrestore(&priv->lock, flags);
  return OS_RESULT_OK;

fail_rx:
  flags = spin_lock_irqsave(&priv->lock);
  if (port->rx_active)
    {
      port->rx_active = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      if (port->hw->ops->rx_stop != NULL)
        {
          (void)port->hw->ops->rx_stop(port->hw);
        }
    }
  else
    {
      spin_unlock_irqrestore(&priv->lock, flags);
    }
fail_hw:
  (void)port->hw->ops->shutdown(port->hw);
fail_dma:
  os_device_dma_release(dev);
fail_clock:
  os_device_clock_disable(dev);
fail_state:
  flags = spin_lock_irqsave(&priv->lock);
  port->open = false;
  spin_unlock_irqrestore(&priv->lock, flags);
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
  bool need_wait;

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
  flags = spin_lock_irqsave(&priv->lock);
  if (!port->open || port->closing || port->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return uart_res(OS_NOT_FOUND);
    }

  port->closing = true;
  port->abort_seq++;
  port->tx_poll_abort = true;
  port->rx_poll_abort = true;
  need_wait = (port->active_ops > 0u || port->active_callbacks > 0u);
  spin_unlock_irqrestore(&priv->lock, flags);

  os_typed_sem_drain(&priv->close_quiesce_sem);
  wake_all_waiters(port);

  while (need_wait)
    {
      flags = spin_lock_irqsave(&priv->lock);
      need_wait = (port->active_ops > 0u || port->active_callbacks > 0u);
      spin_unlock_irqrestore(&priv->lock, flags);
      if (!need_wait)
        {
          break;
        }

      os_result wres = os_typed_sem_wait_deadline(&priv->close_quiesce_sem,
                                                  deadline, OS_DOMAIN_UART);
      flags = spin_lock_irqsave(&priv->lock);
      need_wait = (port->active_ops > 0u || port->active_callbacks > 0u);
      if (need_wait && wres.code != OS_OK)
        {
          port->closing = false;
          spin_unlock_irqrestore(&priv->lock, flags);
          return wres;
        }
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  /* Stop RX, TX, hardware, IRQ, DMA, and peripheral clock */
  flags = spin_lock_irqsave(&priv->lock);
  was_rx_active = port->rx_active;
  port->rx_active = false;
  port->rx_starting = false;
  port->rx_reconfiguring = false;
  was_tx_active = port->tx_active;
  was_tx_dma = port->tx_use_dma;
  port->tx_active = false;
  spin_unlock_irqrestore(&priv->lock, flags);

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

  flags = spin_lock_irqsave(&priv->lock);
  port->rx_ring_bus_addr = 0u;
  port->listener = NULL;
  port->listener_mask = 0u;
  port->open = false;
  port->closing = false;
  port->generation = os_handle_next_gen(port->generation);
  spin_unlock_irqrestore(&priv->lock, flags);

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

  res = os_typed_sem_wait_deadline(&priv->cfg_serial_sem,
                                   OS_DEADLINE_INFINITE, OS_DOMAIN_UART);
  if (res.code != OS_OK)
    {
      release_session_op(port);
      return res;
    }

  res = os_typed_sem_wait_deadline(&priv->tx_serial_sem,
                                   OS_DEADLINE_INFINITE, OS_DOMAIN_UART);
  if (res.code != OS_OK)
    {
      (void)nxsem_post(&priv->cfg_serial_sem);
      release_session_op(port);
      return res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (port->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxsem_post(&priv->tx_serial_sem);
      (void)nxsem_post(&priv->cfg_serial_sem);
      release_session_op(port);
      return uart_res(OS_CANCELLED);
    }
  if (port->config.rx_mode != OS_UART_RX_DISABLED &&
      port->config.dma.rx_mode == OS_TRANSPORT_POLL &&
      port->reader_busy)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxsem_post(&priv->tx_serial_sem);
      (void)nxsem_post(&priv->cfg_serial_sem);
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
  spin_unlock_irqrestore(&priv->lock, flags);

  if (was_rx_active && port->hw->ops->rx_stop != NULL)
    {
      (void)port->hw->ops->rx_stop(port->hw);
    }

  actual = *line;
  res = port->hw->ops->configure(port->hw, line, &actual);
  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      port->actual_line = actual;
      spin_unlock_irqrestore(&priv->lock, flags);

      res = start_port_rx(port, false);
    }
  else if (was_rx_active)
    {
      (void)start_port_rx(port, false);
    }

  {
    bool wake_reader = false;

    flags = spin_lock_irqsave(&priv->lock);
    port->rx_reconfiguring = false;
    if (port->reader_waiting)
      {
        port->reader_waiting = false;
        wake_reader = true;
      }
    spin_unlock_irqrestore(&priv->lock, flags);

    if (wake_reader)
      {
        (void)nxsem_post(&priv->rx_sem);
      }
  }

  (void)nxsem_post(&priv->tx_serial_sem);
  (void)nxsem_post(&priv->cfg_serial_sem);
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

  if (listener != NULL && listener->on_event == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  if ((event_mask & ~(OS_UART_EV_RX_READY | OS_UART_EV_TX_DONE | OS_UART_EV_ERROR)) != 0u)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(uart, &port));
  priv = port_priv(port);

  flags = spin_lock_irqsave(&priv->lock);
  port->listener = listener;
  port->listener_mask = listener != NULL ? event_mask : 0u;
  spin_unlock_irqrestore(&priv->lock, flags);

  release_session_op(port);
  return OS_RESULT_OK;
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

  flags = spin_lock_irqsave(&priv->lock);
  start_abort_seq = port->abort_seq;
  spin_unlock_irqrestore(&priv->lock, flags);

  /* U2 + U3: Serialize multiple concurrent senders in arrival order with deadline */
  res = os_typed_sem_wait_deadline(&priv->tx_serial_sem, deadline, OS_DOMAIN_UART);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      bool cancelled = (port->closing || port->abort_seq != start_abort_seq);
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(port);
      return cancelled ? uart_res(OS_CANCELLED) : res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (port->closing || port->abort_seq != start_abort_seq)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxsem_post(&priv->tx_serial_sem);
      release_session_op(port);
      return uart_res(OS_CANCELLED);
    }
  if (tx_mode == OS_TRANSPORT_POLL)
    {
      port->tx_poll_abort = false;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (tx_mode == OS_TRANSPORT_POLL)
    {
      uint32_t ev = 0u;

      res = ops->tx_poll(port->hw, buf, len, deadline,
                         &port->tx_poll_abort, &actual_sent);
      if (actual_sent > len)
        {
          actual_sent = len;
        }

      flags = spin_lock_irqsave(&priv->lock);
      if (res.code != OS_OK &&
          (port->closing || port->abort_seq != start_abort_seq))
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
      spin_unlock_irqrestore(&priv->lock, flags);

      if (sent != NULL)
        {
          *sent = actual_sent;
        }

      (void)nxsem_post(&priv->tx_serial_sem);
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
          (void)nxsem_post(&priv->tx_serial_sem);
          release_session_op(port);
          return res;
        }

      res = os_dma_stream_next(&port->tx_stream, &port->tx_seg);
      if (res.code != OS_OK)
        {
          os_dma_stream_close(&port->tx_stream);
          (void)nxsem_post(&priv->tx_serial_sem);
          release_session_op(port);
          return res;
        }
    }
#endif

  os_typed_sem_drain(&priv->tx_done_sem);

  flags = spin_lock_irqsave(&priv->lock);
  port->tx_use_dma = use_dma;
  port->tx_total_req = len;
  port->tx_sent_done = 0u;
  port->tx_abort_seq = start_abort_seq;
  port->tx_err = OS_RESULT_OK;
  port->tx_active = true;
  port->tx_done_flag = false;
  port->tx_launching_step = use_dma;
  port->tx_pending_step_done = false;
  port->tx_pending_step_error = false;
  port->tx_pending_err_sent = 0u;
  spin_unlock_irqrestore(&priv->lock, flags);

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
  if (use_dma)
    {
      bool is_last = (port->tx_seg.length >= len);
      bool pending_done = false;
      bool pending_err = false;

      res = ops->tx_dma(port->hw, port->tx_seg.bus_addr,
                        port->tx_seg.length, is_last);

      flags = spin_lock_irqsave(&priv->lock);
      port->tx_launching_step = false;
      if (res.code == OS_OK)
        {
          if (port->tx_pending_step_error)
            {
              uint32_t partial = port->tx_pending_err_sent;
              if (partial > port->tx_seg.length)
                {
                  partial = port->tx_seg.length;
                }
              port->tx_pending_step_error = false;
              port->tx_sent_done += partial;
              port->error_count++;
              port->tx_err = uart_res(OS_IO_ERROR);
              os_dma_stream_close(&port->tx_stream);
              port->tx_active = false;
              port->tx_done_flag = true;
              pending_err = true;
            }
          else if (port->tx_pending_step_done)
            {
              port->tx_pending_step_done = false;
              pending_done = true;
            }
        }
      spin_unlock_irqrestore(&priv->lock, flags);

      if (pending_err)
        {
          (void)nxsem_post(&priv->tx_done_sem);
          invoke_listener_unlocked(port, OS_UART_EV_ERROR);
        }
      else if (pending_done)
        {
          advance_dma_tx_steps(port);
        }
    }
  else
#endif
    {
      res = ops->tx_irq(port->hw, buf, len);
    }

  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      port->tx_active = false;
      port->tx_done_flag = false;
      port->tx_launching_step = false;
      port->tx_pending_step_done = false;
      spin_unlock_irqrestore(&priv->lock, flags);
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      if (use_dma)
        {
          os_dma_stream_close(&port->tx_stream);
        }
#endif
      (void)nxsem_post(&priv->tx_serial_sem);
      release_session_op(port);
      return res;
    }

  for (; ; )
    {
      bool done_now;
      bool cancelled_now;
      os_result done_err;

      flags = spin_lock_irqsave(&priv->lock);
      done_now = port->tx_done_flag;
      done_err = port->tx_err;
      cancelled_now = (port->closing || port->abort_seq != start_abort_seq);
      if (!done_now && cancelled_now)
        {
          port->tx_active = false;
        }
      spin_unlock_irqrestore(&priv->lock, flags);

      if (done_now)
        {
          actual_sent = port->tx_sent_done;
          res = done_err;
          break;
        }

      if (cancelled_now)
        {
          uint32_t partial = ops->tx_abort(port->hw);
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
          if (use_dma)
            {
              os_dma_stream_close(&port->tx_stream);
            }
#endif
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
          flags = spin_lock_irqsave(&priv->lock);
          done_now = port->tx_done_flag;
          done_err = port->tx_err;
          cancelled_now = (port->closing || port->abort_seq != start_abort_seq);
          if (!done_now)
            {
              port->tx_active = false;
            }
          spin_unlock_irqrestore(&priv->lock, flags);

          if (done_now)
            {
              actual_sent = port->tx_sent_done;
              res = done_err;
              break;
            }

          partial = ops->tx_abort(port->hw);
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
          if (use_dma)
            {
              os_dma_stream_close(&port->tx_stream);
            }
#endif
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

  flags = spin_lock_irqsave(&priv->lock);
  port->tx_total += actual_sent;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (sent != NULL)
    {
      *sent = actual_sent;
    }

  (void)nxsem_post(&priv->tx_serial_sem);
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

  flags = spin_lock_irqsave(&priv->lock);
  uint32_t start_abort_seq = port->abort_seq;
  spin_unlock_irqrestore(&priv->lock, flags);

  /* Acquiring tx_serial_sem ensures any in-progress send has finished */
  res = os_typed_sem_wait_deadline(&priv->tx_serial_sem, deadline, OS_DOMAIN_UART);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      bool cancelled = (port->closing || port->abort_seq != start_abort_seq);
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(port);
      return cancelled ? uart_res(OS_CANCELLED) : res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (port->closing || port->abort_seq != start_abort_seq)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxsem_post(&priv->tx_serial_sem);
      release_session_op(port);
      return uart_res(OS_CANCELLED);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  (void)nxsem_post(&priv->tx_serial_sem);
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

      flags = spin_lock_irqsave(&priv->lock);
      if (port->closing || port->abort_seq != start_abort_seq)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          return -1;
        }
      if ((!port->rx_active && !port->rx_reconfiguring && !port->rx_starting) ||
          port->config.rx_ring == NULL ||
          port->config.rx_ring_bytes == 0u)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          return -2;
        }
      if (!port->rx_active)
        {
          *out_wait_unread = 0u;
          *out_wait_seq = port->rx_overrun_seq;
          *out_wait_flags = port->rx_pending_flags;
          *out_wait_active = false;
          spin_unlock_irqrestore(&priv->lock, flags);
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
              spin_unlock_irqrestore(&priv->lock, flags);
              return 1;
            }

          *out_wait_unread = 0u;
          *out_wait_seq = overrun_seq;
          *out_wait_flags = pending_flags;
          *out_wait_active = true;
          spin_unlock_irqrestore(&priv->lock, flags);
          return 0;
        }
      spin_unlock_irqrestore(&priv->lock, flags);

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

          flags = spin_lock_irqsave(&priv->lock);
          if (port->closing || port->abort_seq != start_abort_seq)
            {
              spin_unlock_irqrestore(&priv->lock, flags);
              return -1;
            }
          sync_dma_rx_progress_locked(port, NULL, NULL);
          if (port->rx_overrun_seq != overrun_seq)
            {
              spin_unlock_irqrestore(&priv->lock, flags);
              continue;
            }

          advance_ring_locked(port, to_copy);
          port->rx_total += to_copy;
          out->bytes_read = to_copy;
          out->flags = port->rx_pending_flags;
          out->dropped_bytes = port->rx_pending_dropped;
          port->rx_pending_flags = 0u;
          port->rx_pending_dropped = 0u;
          spin_unlock_irqrestore(&priv->lock, flags);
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

              flags = spin_lock_irqsave(&priv->lock);
              if (port->closing || port->abort_seq != start_abort_seq)
                {
                  spin_unlock_irqrestore(&priv->lock, flags);
                  return -1;
                }
              sync_dma_rx_progress_locked(port, NULL, NULL);
              if (port->rx_overrun_seq != overrun_seq)
                {
                  spin_unlock_irqrestore(&priv->lock, flags);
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
              spin_unlock_irqrestore(&priv->lock, flags);
              return 1;
            }

          /* No complete deliverable packet yet: commit any discarded prefix */
          flags = spin_lock_irqsave(&priv->lock);
          if (port->closing || port->abort_seq != start_abort_seq)
            {
              spin_unlock_irqrestore(&priv->lock, flags);
              return -1;
            }
          sync_dma_rx_progress_locked(port, NULL, NULL);
          if (port->rx_overrun_seq != overrun_seq)
            {
              spin_unlock_irqrestore(&priv->lock, flags);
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
                  spin_unlock_irqrestore(&priv->lock, flags);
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
                  spin_unlock_irqrestore(&priv->lock, flags);
                  return 1;
                }
            }

          *out_wait_unread = port->rx_unread_bytes;
          *out_wait_seq = port->rx_overrun_seq;
          *out_wait_flags = port->rx_pending_flags;
          *out_wait_active = port->rx_active;
          spin_unlock_irqrestore(&priv->lock, flags);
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
      flags = spin_lock_irqsave(&priv->lock);
      if (port->closing || port->abort_seq != start_abort_seq)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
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
          spin_unlock_irqrestore(&priv->lock, flags);
          break;
        }
      if (deadline.monotonic_ns == 0u)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          return uart_res(OS_TIMEOUT);
        }
      port->reader_waiting = true;
      spin_unlock_irqrestore(&priv->lock, flags);

      res = os_typed_sem_wait_deadline(&priv->rx_sem, deadline, OS_DOMAIN_UART);
      flags = spin_lock_irqsave(&priv->lock);
      port->reader_waiting = false;
      bool cancelled = (port->closing || port->abort_seq != start_abort_seq);
      spin_unlock_irqrestore(&priv->lock, flags);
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

      flags = spin_lock_irqsave(&priv->lock);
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

          if (port->closing || port->abort_seq != start_abort_seq)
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
      spin_unlock_irqrestore(&priv->lock, flags);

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
                flags = spin_lock_irqsave(&priv->lock);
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
                spin_unlock_irqrestore(&priv->lock, flags);

                if (ev != 0u)
                  {
                    invoke_listener_unlocked(port, ev);
                  }
                return OS_RESULT_OK;
              }

            flags = spin_lock_irqsave(&priv->lock);
            if (port->closing || port->abort_seq != start_abort_seq)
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
            spin_unlock_irqrestore(&priv->lock, flags);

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

                flags = spin_lock_irqsave(&priv->lock);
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
                spin_unlock_irqrestore(&priv->lock, flags);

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
  flags = spin_lock_irqsave(&priv->lock);
  if (port->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(port);
      return uart_res(OS_CANCELLED);
    }
  if (port->config.rx_mode == OS_UART_RX_DISABLED)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(port);
      return uart_res(OS_UNSUPPORTED);
    }
  use_poll_rx = (port->config.dma.rx_mode == OS_TRANSPORT_POLL);
  if (use_poll_rx)
    {
      if (port->hw == NULL || port->hw->ops == NULL ||
          port->hw->ops->rx_poll == NULL)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          release_session_op(port);
          return uart_res(OS_UNSUPPORTED);
        }
    }
  else if ((!port->rx_active && !port->rx_reconfiguring && !port->rx_starting) ||
           port->config.rx_ring == NULL ||
           port->config.rx_ring_bytes == 0u)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(port);
      return uart_res(OS_UNSUPPORTED);
    }
  if (port->reader_busy)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(port);
      return uart_res(OS_BUSY);
    }
  start_abort_seq = port->abort_seq;
  port->reader_busy = true;
  if (use_poll_rx)
    {
      port->rx_poll_abort = false;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (use_poll_rx)
    {
      res = poll_uart_read_session(port, start_abort_seq, buf, cap,
                                   deadline, &local_info);
      if (res.code == OS_OK)
        {
          *out = local_info;
        }

      flags = spin_lock_irqsave(&priv->lock);
      port->reader_busy = false;
      port->reader_waiting = false;
      spin_unlock_irqrestore(&priv->lock, flags);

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

      flags = spin_lock_irqsave(&priv->lock);
      if (port->closing || port->abort_seq != start_abort_seq)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          res = uart_res(OS_CANCELLED);
          break;
        }
      if (!port->rx_active && !port->rx_reconfiguring && !port->rx_starting)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          res = uart_res(OS_UNSUPPORTED);
          break;
        }
      sync_dma_rx_progress_locked(port, NULL, NULL);
      if (port->rx_active != wait_active ||
          port->rx_unread_bytes != wait_unread ||
          port->rx_overrun_seq != wait_seq ||
          port->rx_pending_flags != wait_flags)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          continue;
        }
      port->reader_waiting = true;
      spin_unlock_irqrestore(&priv->lock, flags);

      res = os_typed_sem_wait_deadline(&priv->rx_sem, deadline, OS_DOMAIN_UART);

      flags = spin_lock_irqsave(&priv->lock);
      port->reader_waiting = false;
      spin_unlock_irqrestore(&priv->lock, flags);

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

  flags = spin_lock_irqsave(&priv->lock);
  port->reader_busy = false;
  port->reader_waiting = false;
  spin_unlock_irqrestore(&priv->lock, flags);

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
  flags = spin_lock_irqsave(&priv->lock);
  if (!port->open || port->closing || port->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return uart_res(OS_NOT_FOUND);
    }

  port->abort_seq++;
  port->tx_poll_abort = true;
  port->rx_poll_abort = true;
  port->reader_waiting = false;
  spin_unlock_irqrestore(&priv->lock, flags);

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

  flags = spin_lock_irqsave(&priv->lock);
  out->initial_line = port->config.initial_line;
  out->rx_ring_bytes = port->config.rx_ring_bytes;
  out->max_packet_bytes = port->config.max_packet_bytes;
  out->rx_enabled = (port->config.rx_mode != OS_UART_RX_DISABLED);
  out->rx_delimited = (port->config.rx_mode == OS_UART_RX_DELIMITED);
  out->rx_poll_mode = (out->rx_enabled &&
                       port->config.dma.rx_mode == OS_TRANSPORT_POLL);
  spin_unlock_irqrestore(&priv->lock, flags);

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

  flags = spin_lock_irqsave(&priv->lock);
  sync_dma_rx_progress_locked(port, NULL, NULL);
  out->actual_line = port->actual_line;
  out->rx_bytes = port->rx_total;
  out->tx_bytes = port->tx_total;
  out->error_count = port->error_count;
  out->dropped_bytes = port->rx_dropped;
  out->open = port->open && !port->closing;
  spin_unlock_irqrestore(&priv->lock, flags);

  release_session_op(port);
  return OS_RESULT_OK;
}
