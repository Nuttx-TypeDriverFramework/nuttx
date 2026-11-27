#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include "drivers/typed/core/internal.h"

#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/backend/uart_storage.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/uart.h>
#include <string.h>

typedef struct uart_sync_priv
{
  spinlock_t lock;
  sem_t tx_serial_sem;
  sem_t rx_sem;
  sem_t tx_done_sem;
  sem_t close_quiesce_sem;
  os_uart_port *next_port;
} uart_sync_priv;

_Static_assert(sizeof(uart_sync_priv) <=
               sizeof(((struct os_uart_port *)0)->sync_storage),
               "os_uart_port.sync_storage too small for uart_sync_priv");
_Static_assert(_Alignof(uart_sync_priv) <= _Alignof(uintptr_t),
               "os_uart_port.sync_storage alignment mismatch");

static spinlock_t g_uart_list_lock = SP_UNLOCKED;
static os_uart_port *g_uart_ports_head;
static uint16_t g_next_uart_slot;

static inline os_result uart_res(uint32_t code)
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

static void sync_rx_ring_locked(os_uart_port *port, bool *out_new_data, bool *out_overflow)
{
  uint32_t ring_bytes = port->config.rx_ring_bytes;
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

  if (!port->rx_active || ring_bytes == 0u ||
      port->hw == NULL || port->hw->ops == NULL ||
      port->hw->ops->rx_write_index == NULL)
    {
      return;
    }

  cur_hw = port->hw->ops->rx_write_index(port->hw) % ring_bytes;
  if (cur_hw == port->rx_prev_hw_idx)
    {
      return;
    }

  if (cur_hw >= port->rx_prev_hw_idx)
    {
      delta = cur_hw - port->rx_prev_hw_idx;
    }
  else
    {
      delta = (ring_bytes - port->rx_prev_hw_idx) + cur_hw;
    }

  port->rx_prev_hw_idx = cur_hw;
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

static bool delimited_ready_locked(const os_uart_port *port)
{
  const uint8_t *ring = port->config.rx_ring;
  uint32_t ring_bytes = port->config.rx_ring_bytes;
  uint32_t unread = port->rx_unread_bytes;
  os_uart_delimiter delim = port->config.delimiter;
  uint32_t max_pkt = port->config.max_packet_bytes;
  uint32_t i;

  if (unread == 0u || ring == NULL || ring_bytes == 0u)
    {
      return false;
    }

  if ((max_pkt > 0u && unread > max_pkt) || unread >= ring_bytes)
    {
      return true;
    }

  for (i = 0u; i < unread; i++)
    {
      uint8_t b = ring[(port->rx_read_idx + i) % ring_bytes];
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
          if (i == 0u && port->discard_until_delim &&
              port->prev_delim_cr != 0u && b == '\n')
            {
              return true;
            }
          if (i + 1u < unread && b == '\r' &&
              ring[(port->rx_read_idx + i + 1u) % ring_bytes] == '\n')
            {
              return true;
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
  int i;

  (void)nxsem_post(&priv->rx_sem);
  for (i = 0; i < 4; i++)
    {
      (void)nxsem_post(&priv->tx_done_sem);
    }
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

os_uart_port *os_uart_backend_register(const os_device_desc *dev,
                                       os_uart_backend *hw)
{
  os_uart_dev *udev;
  os_uart_port *port;
  const os_uart_family_config_t *fcfg;
  uart_sync_priv *priv;
  irqstate_t flags;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_UART || hw == NULL || hw->ops == NULL ||
      hw->ops->configure == NULL || hw->ops->rx_start == NULL ||
      hw->ops->rx_write_index == NULL || hw->ops->rx_stop == NULL ||
      hw->ops->tx_start == NULL || hw->ops->tx_stop == NULL ||
      hw->ops->shutdown == NULL)
    {
      return NULL;
    }

  fcfg = (const os_uart_family_config_t *)(uintptr_t)dev->family_config;
  if (!valid_line_config(&fcfg->initial_line) ||
      fcfg->rx_ring == NULL || fcfg->rx_ring_bytes == 0u)
    {
      return NULL;
    }

  if (fcfg->rx_mode == OS_UART_RX_DELIMITED &&
      fcfg->delimiter != OS_UART_DELIMITER_CR &&
      fcfg->delimiter != OS_UART_DELIMITER_LF &&
      fcfg->delimiter != OS_UART_DELIMITER_CRLF)
    {
      return NULL;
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
      if (nxsem_init(&priv->rx_sem, 0, 0) != 0)
        {
          (void)nxsem_destroy(&priv->tx_serial_sem);
          return NULL;
        }
      if (nxsem_init(&priv->tx_done_sem, 0, 0) != 0)
        {
          (void)nxsem_destroy(&priv->rx_sem);
          (void)nxsem_destroy(&priv->tx_serial_sem);
          return NULL;
        }
      if (nxsem_init(&priv->close_quiesce_sem, 0, 0) != 0)
        {
          (void)nxsem_destroy(&priv->tx_done_sem);
          (void)nxsem_destroy(&priv->rx_sem);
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
  unread = port->rx_unread_bytes;
  cap = port->config.rx_ring_bytes;
  spin_unlock_irqrestore(&priv->lock, flags);

  return unread >= cap ? 0u : (cap - unread);
}

void os_uart_backend_rx_event(os_uart_port *port, uint32_t rx_flags)
{
  uart_sync_priv *priv;
  irqstate_t flags;
  bool new_data = false;
  bool overflow = false;
  bool wake_reader = false;
  uint32_t ev = 0u;

  if (port == NULL || !port->initialized)
    {
      return;
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (port->open && !port->closing)
    {
      sync_rx_ring_locked(port, &new_data, &overflow);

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

      if (port->config.rx_mode == OS_UART_RX_DELIMITED)
        {
          if (delimited_ready_locked(port))
            {
              ev |= OS_UART_EV_RX_READY;
              wake_reader = true;
            }
          else if ((ev & OS_UART_EV_ERROR) != 0u)
            {
              wake_reader = true;
            }
        }
      else
        {
          if (new_data || port->rx_unread_bytes > 0u)
            {
              ev |= OS_UART_EV_RX_READY;
              wake_reader = true;
            }
          else if ((ev & OS_UART_EV_ERROR) != 0u)
            {
              wake_reader = true;
            }
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake_reader)
    {
      (void)nxsem_post(&priv->rx_sem);
    }

  invoke_listener_unlocked(port, ev);
}

void os_uart_backend_rx_drop(os_uart_port *port, uint32_t dropped_bytes)
{
  uart_sync_priv *priv;
  irqstate_t flags;
  bool should_notify = false;

  if (port == NULL || !port->initialized || dropped_bytes == 0u)
    {
      return;
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (port->open && !port->closing)
    {
      port->rx_dropped += dropped_bytes;
      port->rx_pending_dropped += dropped_bytes;
      port->rx_pending_flags |= OS_UART_RX_DROPPED;
      should_notify = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (should_notify)
    {
      (void)nxsem_post(&priv->rx_sem);
      invoke_listener_unlocked(port, OS_UART_EV_ERROR);
    }
}

void os_uart_backend_tx_done(os_uart_port *port)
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
      port->tx_active = false;
      port->tx_done_flag = true;
      notify = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (notify)
    {
      (void)nxsem_post(&priv->tx_done_sem);
      invoke_listener_unlocked(port, OS_UART_EV_TX_DONE);
    }
}

static os_result open_port_device(const os_device_desc *dev, os_uart *out)
{
  os_uart_dev *udev;
  os_uart_port *port;
  uart_sync_priv *priv;
  os_uart_line actual;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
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
  port->abort_seq = 0u;
  port->listener = NULL;
  port->listener_mask = 0u;
  port->rx_read_idx = 0u;
  port->rx_prev_hw_idx = 0u;
  port->rx_unread_bytes = 0u;
  port->rx_pending_flags = 0u;
  port->rx_pending_dropped = 0u;
  port->rx_dropped = 0u;
  port->error_count = 0u;
  port->rx_total = 0u;
  port->tx_total = 0u;
  port->active_ops = 0u;
  port->active_callbacks = 0u;
  port->rx_active = false;
  port->tx_active = false;
  port->tx_done_flag = false;
  port->discard_until_delim = false;
  port->prev_delim_cr = 0u;
  spin_unlock_irqrestore(&priv->lock, flags);

  os_typed_sem_drain(&priv->rx_sem);
  os_typed_sem_drain(&priv->tx_done_sem);
  os_typed_sem_drain(&priv->close_quiesce_sem);
  os_typed_sem_drain(&priv->tx_serial_sem);
  (void)nxsem_post(&priv->tx_serial_sem);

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
  memset(port->config.rx_ring, 0, port->config.rx_ring_bytes);

  res = os_device_irq_enable(dev);
  if (res.code != OS_OK)
    {
      goto fail_hw;
    }

  flags = spin_lock_irqsave(&priv->lock);
  port->rx_active = true;
  spin_unlock_irqrestore(&priv->lock, flags);

  res = port->hw->ops->rx_start(port->hw, port->config.rx_ring,
                                port->config.rx_ring_bytes);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      port->rx_active = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      os_device_irq_disable(dev);
      goto fail_hw;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (port->generation == 0u)
    {
      port->generation = 1u;
    }
  out->v = os_handle_pack(port->slot_index, port->generation);
  spin_unlock_irqrestore(&priv->lock, flags);
  return OS_RESULT_OK;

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
      out->v = 0u;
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

  return open_port_device(dev, out);
}

os_result os_uart_open_path(const char *path, os_uart *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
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

  return open_port_device(dev, out);
}

os_result os_uart_close(os_uart uart, os_deadline deadline)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_uart_port *port;
  uart_sync_priv *priv;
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
  os_typed_sem_drain(&priv->close_quiesce_sem);
  need_wait = (port->active_ops > 0u || port->active_callbacks > 0u);
  spin_unlock_irqrestore(&priv->lock, flags);

  wake_all_waiters(port);

  while (need_wait)
    {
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
  port->rx_active = false;
  spin_unlock_irqrestore(&priv->lock, flags);

  (void)port->hw->ops->rx_stop(port->hw);
  if (port->tx_active)
    {
      (void)port->hw->ops->tx_stop(port->hw);
      port->tx_active = false;
    }
  (void)port->hw->ops->shutdown(port->hw);

  os_device_irq_disable(port->dev);
  os_device_dma_release(port->dev);
  os_device_clock_disable(port->dev);

  flags = spin_lock_irqsave(&priv->lock);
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

  res = os_typed_sem_wait_deadline(&priv->tx_serial_sem,
                                   OS_DEADLINE_INFINITE, OS_DOMAIN_UART);
  if (res.code != OS_OK)
    {
      release_session_op(port);
      return res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (port->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxsem_post(&priv->tx_serial_sem);
      release_session_op(port);
      return uart_res(OS_CANCELLED);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  (void)port->hw->ops->rx_stop(port->hw);
  actual = *line;
  res = port->hw->ops->configure(port->hw, line, &actual);
  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      port->actual_line = actual;
      port->rx_read_idx = 0u;
      port->rx_prev_hw_idx = 0u;
      port->rx_unread_bytes = 0u;
      spin_unlock_irqrestore(&priv->lock, flags);
      res = port->hw->ops->rx_start(port->hw, port->config.rx_ring,
                                    port->config.rx_ring_bytes);
    }
  else
    {
      (void)port->hw->ops->rx_start(port->hw, port->config.rx_ring,
                                    port->config.rx_ring_bytes);
    }

  (void)nxsem_post(&priv->tx_serial_sem);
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

  port->tx_active = true;
  port->tx_done_flag = false;
  spin_unlock_irqrestore(&priv->lock, flags);

  os_typed_sem_drain(&priv->tx_done_sem);

  res = port->hw->ops->tx_start(port->hw, buf, len);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      port->tx_active = false;
      port->tx_done_flag = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxsem_post(&priv->tx_serial_sem);
      release_session_op(port);
      return res;
    }

  for (; ; )
    {
      bool done_now;
      bool cancelled_now;

      flags = spin_lock_irqsave(&priv->lock);
      done_now = port->tx_done_flag;
      cancelled_now = (port->closing || port->abort_seq != start_abort_seq);
      spin_unlock_irqrestore(&priv->lock, flags);

      if (done_now)
        {
          actual_sent = len;
          res = OS_RESULT_OK;
          break;
        }

      if (cancelled_now)
        {
          actual_sent = port->hw->ops->tx_stop(port->hw);
          if (actual_sent > len)
            {
              actual_sent = len;
            }
          flags = spin_lock_irqsave(&priv->lock);
          port->tx_active = false;
          port->tx_done_flag = false;
          spin_unlock_irqrestore(&priv->lock, flags);
          res = uart_res(OS_CANCELLED);
          break;
        }

      res = os_typed_sem_wait_deadline(&priv->tx_done_sem, deadline, OS_DOMAIN_UART);
      if (res.code != OS_OK)
        {
          /* Check if ISR completed right as wait timed out */
          flags = spin_lock_irqsave(&priv->lock);
          done_now = port->tx_done_flag;
          cancelled_now = (port->closing || port->abort_seq != start_abort_seq);
          spin_unlock_irqrestore(&priv->lock, flags);

          if (done_now)
            {
              actual_sent = len;
              res = OS_RESULT_OK;
              break;
            }

          actual_sent = port->hw->ops->tx_stop(port->hw);
          if (actual_sent > len)
            {
              actual_sent = len;
            }
          flags = spin_lock_irqsave(&priv->lock);
          port->tx_active = false;
          port->tx_done_flag = false;
          spin_unlock_irqrestore(&priv->lock, flags);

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

static void copy_from_ring(const os_uart_port *port,
                           uint32_t offset,
                           uint8_t *dst,
                           uint32_t count)
{
  uint32_t ring_bytes = port->config.rx_ring_bytes;
  uint32_t start = (port->rx_read_idx + offset) % ring_bytes;
  uint32_t first = ring_bytes - start;

  if (count <= first)
    {
      memcpy(dst, port->config.rx_ring + start, count);
    }
  else
    {
      memcpy(dst, port->config.rx_ring + start, first);
      memcpy(dst + first, port->config.rx_ring, count - first);
    }
}

static void advance_ring_locked(os_uart_port *port, uint32_t count)
{
  uint32_t ring_bytes = port->config.rx_ring_bytes;
  if (count >= port->rx_unread_bytes)
    {
      port->rx_read_idx = port->rx_prev_hw_idx;
      port->rx_unread_bytes = 0u;
    }
  else
    {
      port->rx_read_idx = (port->rx_read_idx + count) % ring_bytes;
      port->rx_unread_bytes -= count;
    }
}

/* Returns: 1 = ready to return OS_OK, 0 = need more data, -1 = cancelled */
static int try_extract_rx_locked(os_uart_port *port,
                                 uint32_t start_abort_seq,
                                 uint8_t *buf,
                                 uint32_t cap,
                                 os_uart_rx_info *out)
{
  uint32_t ring_bytes = port->config.rx_ring_bytes;

  if (port->closing || port->abort_seq != start_abort_seq)
    {
      return -1;
    }

  sync_rx_ring_locked(port, NULL, NULL);

  if (port->config.rx_mode == OS_UART_RX_RAW)
    {
      uint32_t attempt;
      for (attempt = 0u; attempt < 4u; attempt++)
        {
          uint32_t to_copy;
          bool overtook = false;

          if (port->rx_unread_bytes == 0u)
            {
              return 0;
            }

          to_copy = port->rx_unread_bytes < cap ? port->rx_unread_bytes : cap;
          copy_from_ring(port, 0u, buf, to_copy);
          sync_rx_ring_locked(port, NULL, &overtook);
          if (overtook && attempt < 3u)
            {
              continue;
            }

          if (!overtook)
            {
              advance_ring_locked(port, to_copy);
            }

          port->rx_total += to_copy;
          out->bytes_read = to_copy;
          out->flags = port->rx_pending_flags;
          out->dropped_bytes = port->rx_pending_dropped;
          port->rx_pending_flags = 0u;
          port->rx_pending_dropped = 0u;
          return 1;
        }
    }

  /* Delimited packet mode (U8) */
  {
    os_uart_delimiter delim = port->config.delimiter;
    uint32_t effective_max = cap;
    if (port->config.max_packet_bytes > 0u &&
        port->config.max_packet_bytes < effective_max)
      {
        effective_max = port->config.max_packet_bytes;
      }

    for (; ; )
      {
        uint32_t unread = port->rx_unread_bytes;
        uint32_t pkt_len = 0u;
        bool found_delim = false;
        uint32_t i;

        if (unread == 0u)
          {
            /* If we just finished discarding a complete overlong packet and
             * nothing follows yet, report OS_UART_RX_DROPPED immediately.
             */
            if (!port->discard_until_delim &&
                (port->rx_pending_flags & OS_UART_RX_DROPPED) != 0u &&
                port->rx_pending_dropped > 0u)
              {
                out->bytes_read = 0u;
                out->flags = port->rx_pending_flags;
                out->dropped_bytes = port->rx_pending_dropped;
                port->rx_pending_flags = 0u;
                port->rx_pending_dropped = 0u;
                return 1;
              }
            return 0;
          }

        /* Handle ongoing overlong-packet discard until next delimiter */
        if (port->discard_until_delim)
          {
            if (delim == OS_UART_DELIMITER_CRLF && port->prev_delim_cr != 0u)
              {
                uint8_t b0 = port->config.rx_ring[port->rx_read_idx];
                port->prev_delim_cr = 0u;
                if (b0 == '\n')
                  {
                    advance_ring_locked(port, 1u);
                    port->rx_dropped += 1u;
                    port->rx_pending_dropped += 1u;
                    port->rx_pending_flags |= OS_UART_RX_DROPPED;
                    port->discard_until_delim = false;
                    continue;
                  }
              }

            for (i = 0u; i < unread; i++)
              {
                uint8_t b = port->config.rx_ring[(port->rx_read_idx + i) % ring_bytes];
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
                if (delim == OS_UART_DELIMITER_CRLF && i + 1u < unread &&
                    b == '\r' &&
                    port->config.rx_ring[(port->rx_read_idx + i + 1u) % ring_bytes] == '\n')
                  {
                    pkt_len = i + 2u;
                    found_delim = true;
                    break;
                  }
              }

            if (found_delim)
              {
                advance_ring_locked(port, pkt_len);
                port->rx_dropped += pkt_len;
                port->rx_pending_dropped += pkt_len;
                port->rx_pending_flags |= OS_UART_RX_DROPPED;
                port->discard_until_delim = false;
                continue;
              }
            else
              {
                uint8_t last_b = port->config.rx_ring[(port->rx_read_idx + unread - 1u) % ring_bytes];
                port->prev_delim_cr = (delim == OS_UART_DELIMITER_CRLF && last_b == '\r') ? 1u : 0u;
                advance_ring_locked(port, unread);
                port->rx_dropped += unread;
                port->rx_pending_dropped += unread;
                port->rx_pending_flags |= OS_UART_RX_DROPPED;
                return 0;
              }
          }

        /* Normal scan for next delimiter */
        for (i = 0u; i < unread; i++)
          {
            uint8_t b = port->config.rx_ring[(port->rx_read_idx + i) % ring_bytes];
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
            if (delim == OS_UART_DELIMITER_CRLF && i + 1u < unread &&
                b == '\r' &&
                port->config.rx_ring[(port->rx_read_idx + i + 1u) % ring_bytes] == '\n')
              {
                pkt_len = i + 2u;
                found_delim = true;
                break;
              }
          }

        if (found_delim)
          {
            if (pkt_len > effective_max)
              {
                advance_ring_locked(port, pkt_len);
                port->rx_dropped += pkt_len;
                port->rx_pending_dropped += pkt_len;
                port->rx_pending_flags |= OS_UART_RX_DROPPED;
                continue;
              }

            {
              bool overtook = false;
              copy_from_ring(port, 0u, buf, pkt_len);
              sync_rx_ring_locked(port, NULL, &overtook);
              if (overtook)
                {
                  continue;
                }
              advance_ring_locked(port, pkt_len);
            }
            port->rx_total += pkt_len;
            out->bytes_read = pkt_len;
            out->flags = port->rx_pending_flags | OS_UART_RX_PACKET;
            out->dropped_bytes = port->rx_pending_dropped;
            port->rx_pending_flags = 0u;
            port->rx_pending_dropped = 0u;
            return 1;
          }

        /* No delimiter yet: if unread already exceeds effective_max or fills ring,
         * enter discard_until_delim immediately so the ring never deadlocks!
         */
        if (unread > effective_max || unread >= ring_bytes)
          {
            uint8_t last_b = port->config.rx_ring[(port->rx_read_idx + unread - 1u) % ring_bytes];
            port->discard_until_delim = true;
            port->prev_delim_cr = (delim == OS_UART_DELIMITER_CRLF && last_b == '\r') ? 1u : 0u;
            advance_ring_locked(port, unread);
            port->rx_dropped += unread;
            port->rx_pending_dropped += unread;
            port->rx_pending_flags |= OS_UART_RX_DROPPED;
            return 0;
          }

        return 0;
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
  if (port->reader_busy)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(port);
      return uart_res(OS_BUSY);
    }
  if (port->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      release_session_op(port);
      return uart_res(OS_CANCELLED);
    }
  uint32_t start_abort_seq = port->abort_seq;
  port->reader_busy = true;
  spin_unlock_irqrestore(&priv->lock, flags);

  for (; ; )
    {
      int rc;

      flags = spin_lock_irqsave(&priv->lock);
      rc = try_extract_rx_locked(port, start_abort_seq, buf, cap, &local_info);
      if (rc == 0)
        {
          os_typed_sem_drain(&priv->rx_sem);
          /* Re-check once after draining rx_sem so no wakeup is lost */
          rc = try_extract_rx_locked(port, start_abort_seq, buf, cap, &local_info);
        }
      spin_unlock_irqrestore(&priv->lock, flags);

      if (rc > 0)
        {
          *out = local_info;
          res = OS_RESULT_OK;
          break;
        }
      if (rc < 0)
        {
          res = uart_res(OS_CANCELLED);
          break;
        }

      res = os_typed_sem_wait_deadline(&priv->rx_sem, deadline, OS_DOMAIN_UART);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&priv->lock);
          rc = try_extract_rx_locked(port, start_abort_seq, buf, cap, &local_info);
          spin_unlock_irqrestore(&priv->lock, flags);

          if (rc > 0)
            {
              *out = local_info;
              res = OS_RESULT_OK;
            }
          else if (rc < 0)
            {
              res = uart_res(OS_CANCELLED);
            }
          break;
        }
    }

  flags = spin_lock_irqsave(&priv->lock);
  port->reader_busy = false;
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
  spin_unlock_irqrestore(&priv->lock, flags);

  wake_all_waiters(port);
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
  sync_rx_ring_locked(port, NULL, NULL);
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
