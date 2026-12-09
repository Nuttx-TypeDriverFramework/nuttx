#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include "uart_internal.h"

#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/uart.h>
#include <string.h>

#define UART_POLL_SLICE_NS UINT64_C(1000000)
#define UART_GATE_CLOSE_ONLY ((uintptr_t)0u)
#define UART_GATE_ABORTABLE  ((uintptr_t)1u)

typedef struct uart_rx_snapshot
{
  const uint8_t    *ring;
  uint32_t          ring_bytes;
  uint32_t          read_idx;
  uint32_t          unread;
  uint32_t          overrun_seq;
  uint32_t          max_pkt;
  uint32_t          pending_flags;
  uint32_t          pending_dropped;
  os_uart_rx_mode   rx_mode;
  os_uart_delimiter delim;
  uint8_t           prev_cr;
  uint8_t           data_mask;
  bool              use_dma;
  bool              discard_mode;
} uart_rx_snapshot;

typedef struct uart_rx_wait_pred
{
  os_uart_port *port;
  uint32_t      start_abort_seq;
  uint32_t      wait_unread;
  uint32_t      wait_seq;
  uint32_t      wait_flags;
  uint8_t       wait_rx_state;
} uart_rx_wait_pred;

static os_typed_registry g_uart_registry = OS_TYPED_REGISTRY_INIT;

/* =========================================================================
 * Core Lock, Atomic-Flag, Gate & Listener Helpers
 * =========================================================================
 */

static inline bool uart_needs_irq(const os_uart_port *p)
{
  return p->config.dma.tx_mode != OS_TRANSPORT_POLL ||
         (p->config.rx_mode != OS_UART_RX_DISABLED &&
          p->config.dma.rx_mode != OS_TRANSPORT_POLL);
}

static inline bool uart_rx_accepts_isr(uint8_t st)
{
  return st == (uint8_t)UART_RX_ACTIVE || st == (uint8_t)UART_RX_STARTING;
}

static inline uint32_t uart_ring_add(uint32_t idx, uint32_t step, uint32_t cap)
{
  uint32_t rem = cap - idx;
  return step >= rem ? (step - rem) : (idx + step);
}

static inline os_result uart_teardown_res_locked(const os_typed_session *s)
{
  return uart_res(os_typed_session_is_resetting_locked(s)
                    ? OS_UNAVAILABLE : OS_CANCELLED);
}

static inline void uart_set_poll_abort(os_uart_port *p, bool tx, bool rx)
{
  __atomic_store_n(&p->tx_poll_abort, tx, __ATOMIC_RELEASE);
  __atomic_store_n(&p->rx_poll_abort, rx, __ATOMIC_RELEASE);
}

static inline void uart_invalidate_rx_ring(const uint8_t *ring, uint32_t bytes,
                                           uint32_t idx, uint32_t len,
                                           bool use_dma)
{
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
  if (use_dma && len > 0u)
    {
      os_dma_invalidate_circular_range(ring, bytes, idx, len);
    }
#else
  (void)ring;
  (void)bytes;
  (void)idx;
  (void)len;
  (void)use_dma;
#endif
}

static bool uart_isr_lock_if_live(os_uart_port *port, bool require_rx_live,
                                  bool require_active_only,
                                  irqstate_t *out_flags)
{
  uart_sync_priv *priv;
  irqstate_t flags;

  if (!uart_port_is_initialized_acq(port)) return false;
  priv = uart_port_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!uart_port_is_initialized_rlx(port) ||
      !(require_active_only
          ? os_typed_session_is_active_locked(&priv->sync.session)
          : os_typed_session_is_isr_live_locked(&priv->sync.session)) ||
      (require_rx_live && !uart_rx_accepts_isr(priv->rx_state)))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return false;
    }
  *out_flags = flags;
  return true;
}

static os_result uart_acquire_op(os_uart handle, bool allow_isr,
                                 bool cancel_on_close, os_uart_port **out_port,
                                 uint32_t *out_abort_seq)
{
  os_typed_dev_sync *sync = NULL;
  *out_port = NULL;
  OS_TRY(os_typed_reg_acquire_op(&g_uart_registry, handle.v, OS_DOMAIN_UART,
                                 allow_isr, cancel_on_close, out_abort_seq,
                                 &sync));
  *out_port = uart_port_from_sync(sync);
  return OS_RESULT_OK;
}

static os_result uart_tx_gate_check_locked(os_typed_fifo_gate *gate,
                                           uintptr_t tag, uint32_t seq,
                                           bool post_grant)
{
  uart_sync_priv *priv = OS_CONTAINER_OF(gate, uart_sync_priv, tx_gate);
  bool bad = (tag == UART_GATE_ABORTABLE)
               ? os_typed_session_is_aborted_locked(&priv->sync.session, seq)
               : os_typed_session_is_closing_locked(&priv->sync.session);
  (void)post_grant;
  return bad ? uart_res(OS_CANCELLED) : OS_RESULT_OK;
}

static os_result uart_cfg_gate_check_locked(os_typed_fifo_gate *gate,
                                            uintptr_t tag, uint32_t seq,
                                            bool post_grant)
{
  uart_sync_priv *priv = OS_CONTAINER_OF(gate, uart_sync_priv, cfg_gate);
  (void)tag;
  (void)seq;
  (void)post_grant;
  return os_typed_session_is_closing_locked(&priv->sync.session)
           ? uart_res(OS_CANCELLED) : OS_RESULT_OK;
}

static os_typed_waiter *uart_wake_waiters_locked(uart_sync_priv *priv,
                                                 bool include_close_only)
{
  os_typed_waiter *ready = NULL;
  os_typed_waiter **tail = &ready;

  os_typed_wq_splice(&tail,
    os_typed_wq_harvest_all_locked(&priv->rx_waiters, OS_TYPED_WAIT_CANCELLED));
  os_typed_wq_splice(&tail,
    os_typed_wq_harvest_all_locked(&priv->tx_waiters, OS_TYPED_WAIT_CANCELLED));
  if (include_close_only)
    {
      os_typed_wq_splice(&tail,
        os_typed_fifo_gate_abort_all_locked(&priv->tx_gate,
                                            OS_TYPED_WAIT_CANCELLED));
      os_typed_wq_splice(&tail,
        os_typed_fifo_gate_abort_all_locked(&priv->cfg_gate,
                                            OS_TYPED_WAIT_CANCELLED));
    }
  else
    {
      os_typed_wq_splice(&tail,
        os_typed_fifo_gate_abort_tag_locked(&priv->tx_gate, UART_GATE_ABORTABLE,
                                            true, OS_TYPED_WAIT_CANCELLED));
    }
  return ready;
}

static os_typed_listener_slot *uart_detach_listener_locked(
  os_typed_dev_sync *sync)
{
  os_uart_port *port = uart_port_from_sync(sync);
  uart_sync_priv *priv = uart_port_priv(port);

  port->listener = NULL;
  port->listener_mask = 0u;
  priv->console_rx = NULL;
  return &priv->listener_slot;
}

static void uart_unlock_post_and_notify(os_uart_port *port, irqstate_t flags,
                                        os_typed_waiter *ready,
                                        uint32_t raw_events)
{
  uart_sync_priv *priv = uart_port_priv(port);
  os_uart_listener *cb = NULL;
  void (*fn)(os_uart_listener *self, uint32_t events) = NULL;
  uint32_t matched = 0u;

  if (raw_events != 0u && port->listener != NULL &&
      port->listener->on_event != NULL)
    {
      matched = raw_events & port->listener_mask;
      if (matched != 0u &&
          os_typed_session_try_enter_listener_locked(&priv->sync.session,
                                                     &priv->listener_slot))
        {
          cb = port->listener;
          fn = cb->on_event;
        }
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(ready);
  if (cb != NULL)
    {
      fn(cb, matched);
      os_typed_session_leave_listener(&priv->sync.session, &priv->listener_slot);
    }
}

/* =========================================================================
 * Configuration Validation
 * =========================================================================
 */

static bool uart_valid_line(const os_uart_line *l)
{
  return l != NULL && l->baudrate != 0u &&
         (l->data_bits == 7u || l->data_bits == 8u) &&
         (l->parity == OS_UART_PARITY_NONE ||
          l->parity == OS_UART_PARITY_EVEN ||
          l->parity == OS_UART_PARITY_ODD) &&
         (l->stop_half_bits == 2u || l->stop_half_bits == 3u ||
          l->stop_half_bits == 4u);
}

static bool uart_tx_ops_ready(const os_uart_backend_ops *ops,
                              os_transport_mode mode)
{
  if (mode == OS_TRANSPORT_POLL) return ops->tx_poll != NULL;
  if (mode == OS_TRANSPORT_IRQ)  return ops->tx_irq != NULL && ops->tx_abort != NULL;
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
  if (mode == OS_TRANSPORT_DMA)  return ops->tx_dma != NULL && ops->tx_abort != NULL;
#endif
  return false;
}

static bool uart_config_valid(const os_uart_family_config_t *fcfg,
                              const os_uart_backend_ops *ops)
{
  bool has_tx = (ops->tx_poll != NULL || ops->tx_irq != NULL ||
                 ops->tx_dma != NULL);

  if (!uart_valid_line(&fcfg->initial_line) ||
      fcfg->dma.tx_mode > OS_TRANSPORT_DMA ||
      fcfg->dma.rx_mode > OS_TRANSPORT_DMA ||
      fcfg->rx_mode > OS_UART_RX_DISABLED ||
      (fcfg->rx_ring_bytes > 0u) != (fcfg->rx_ring != NULL))
    {
      return false;
    }

#if defined(__NuttX__) && !defined(CONFIG_OS_DMA)
  if (fcfg->dma.tx_mode == OS_TRANSPORT_DMA ||
      (fcfg->rx_mode != OS_UART_RX_DISABLED &&
       fcfg->dma.rx_mode == OS_TRANSPORT_DMA))
    {
      return false;
    }
#endif

  if ((fcfg->dma.tx_mode == OS_TRANSPORT_DMA || has_tx) &&
      !uart_tx_ops_ready(ops, fcfg->dma.tx_mode))
    {
      return false;
    }

  if (fcfg->rx_mode == OS_UART_RX_DISABLED)
    {
      return fcfg->rx_ring == NULL && fcfg->dma.rx_mode != OS_TRANSPORT_DMA;
    }

  if (fcfg->dma.rx_mode == OS_TRANSPORT_POLL)
    {
      if (fcfg->rx_ring != NULL || ops->rx_poll == NULL) return false;
    }
  else if (fcfg->dma.rx_mode == OS_TRANSPORT_IRQ)
    {
      if (fcfg->rx_ring == NULL || ops->rx_start_irq == NULL ||
          ops->rx_stop == NULL) return false;
    }
  else if (fcfg->rx_ring == NULL || ops->rx_start_dma == NULL ||
           ops->rx_write_index == NULL || ops->rx_stop == NULL)
    {
      return false;
    }

  return fcfg->rx_mode != OS_UART_RX_DELIMITED ||
         fcfg->delimiter == OS_UART_DELIMITER_CR ||
         fcfg->delimiter == OS_UART_DELIMITER_LF ||
         fcfg->delimiter == OS_UART_DELIMITER_CRLF;
}

/* =========================================================================
 * Circular RX Ring & Unified Delimiter Engine
 * =========================================================================
 */

static void uart_record_rx_drop_locked(os_uart_port *port, uint32_t dropped)
{
  if (dropped == 0u) return;
  port->rx_dropped = os_typed_sat_add_u32(port->rx_dropped, dropped);
  port->rx_pending_dropped =
    os_typed_sat_add_u32(port->rx_pending_dropped, dropped);
  port->rx_pending_flags |= OS_UART_RX_DROPPED;
}

static void uart_deliver_rx_locked(os_uart_port *port, os_uart_rx_info *out,
                                   uint32_t bytes_read, uint32_t extra_flags,
                                   uint32_t extra_dropped, uint32_t err_inc)
{
  port->error_count = os_typed_sat_add_u32(port->error_count, err_inc);
  port->rx_dropped = os_typed_sat_add_u32(port->rx_dropped, extra_dropped);
  port->rx_total += bytes_read;
  out->bytes_read = bytes_read;
  out->flags = port->rx_pending_flags | extra_flags;
  out->dropped_bytes =
    os_typed_sat_add_u32(port->rx_pending_dropped, extra_dropped);
  port->rx_pending_flags = 0u;
  port->rx_pending_dropped = 0u;
}

static void uart_reset_rx_ring_locked(os_uart_port *port, bool clear_pending)
{
  uart_sync_priv *priv = uart_port_priv(port);

  port->rx_read_idx = 0u;
  port->rx_write_idx = 0u;
  port->rx_prev_hw_idx = 0u;
  port->rx_unread_bytes = 0u;
  port->rx_overrun_seq++;
  if (clear_pending)
    {
      port->rx_pending_flags = 0u;
      port->rx_pending_dropped = 0u;
    }
  priv->discard_until_delim = false;
  priv->prev_delim_cr = 0u;
}

static void uart_reset_session_state_locked(os_uart_port *port)
{
  uart_sync_priv *priv = uart_port_priv(port);

  port->listener = NULL;
  port->listener_mask = 0u;
  port->rx_ring_bus_addr = 0u;
  port->rx_dropped = 0u;
  port->error_count = 0u;
  port->rx_total = 0u;
  port->tx_total = 0u;
  uart_reset_rx_ring_locked(port, true);
  port->rx_overrun_seq = 0u;

  priv->console_rx = NULL;
  priv->tx_step_err_sent = 0u;
  priv->rx_state = (uint8_t)UART_RX_OFF;
  priv->tx_state = (uint8_t)UART_TX_IDLE;
  priv->rx_use_dma = false;
  priv->tx_use_dma = false;
  priv->reader_busy = false;
  os_typed_fifo_gate_init(&priv->tx_gate);
  os_typed_fifo_gate_init(&priv->cfg_gate);
  os_typed_wq_init(&priv->rx_waiters);
  os_typed_wq_init(&priv->tx_waiters);
  uart_set_poll_abort(port, false, false);
}

static void uart_ring_commit_write_locked(os_uart_port *port, uint32_t pre_drop,
                                          uint32_t written, bool *out_overflow)
{
  uint32_t cap = port->config.rx_ring_bytes;
  uint32_t free_space = cap - port->rx_unread_bytes;

  if (pre_drop > 0u || written > free_space)
    {
      uint32_t over = written > free_space ? (written - free_space) : 0u;
      uart_record_rx_drop_locked(port, os_typed_sat_add_u32(pre_drop, over));
      port->rx_unread_bytes = cap;
      port->rx_read_idx = port->rx_write_idx;
      port->rx_overrun_seq++;
      if (out_overflow != NULL) *out_overflow = true;
    }
  else
    {
      port->rx_unread_bytes += written;
    }
}

static void uart_append_cpu_rx_locked(os_uart_port *port, const uint8_t *src,
                                      uint32_t len, bool *out_overflow)
{
  uint8_t *ring = port->config.rx_ring;
  uint32_t cap = port->config.rx_ring_bytes;
  uint32_t pre_drop = 0u;
  uint32_t keep = len;
  uint32_t first;

  if (out_overflow != NULL) *out_overflow = false;
  if (len == 0u || ring == NULL || cap == 0u) return;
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
  port->rx_write_idx = uart_ring_add(port->rx_write_idx, keep, cap);
  uart_ring_commit_write_locked(port, pre_drop, keep, out_overflow);
}

/* Sub-microsecond integer-only circular DMA progress sync under spinlock. */
static void uart_sync_dma_rx_locked(os_uart_port *port, bool *out_new_data,
                                    bool *out_overflow)
{
  uart_sync_priv *priv = uart_port_priv(port);
  uint32_t cap = port->config.rx_ring_bytes;
  uint32_t old_hw;
  uint32_t cur_hw;
  uint32_t delta;

  if (out_new_data != NULL) *out_new_data = false;
  if (out_overflow != NULL) *out_overflow = false;
  if (priv->rx_state != (uint8_t)UART_RX_ACTIVE || !priv->rx_use_dma ||
      port->config.rx_ring == NULL || cap == 0u || port->hw == NULL ||
      port->hw->ops == NULL || port->hw->ops->rx_write_index == NULL)
    {
      return;
    }

  old_hw = port->rx_prev_hw_idx;
  cur_hw = port->hw->ops->rx_write_index(port->hw) % cap;
  if (cur_hw == old_hw) return;

  delta = cur_hw >= old_hw ? (cur_hw - old_hw) : ((cap - old_hw) + cur_hw);
  port->rx_prev_hw_idx = cur_hw;
  port->rx_write_idx = cur_hw;
  if (out_new_data != NULL) *out_new_data = true;
  uart_ring_commit_write_locked(port, 0u, delta, out_overflow);
}

static void uart_advance_ring_locked(os_uart_port *port, uint32_t count)
{
  if (count >= port->rx_unread_bytes)
    {
      port->rx_read_idx = port->rx_write_idx;
      port->rx_unread_bytes = 0u;
    }
  else
    {
      port->rx_read_idx =
        uart_ring_add(port->rx_read_idx, count, port->config.rx_ring_bytes);
      port->rx_unread_bytes -= count;
    }
}

static void uart_copy_circular_unlocked(const uint8_t *ring, uint32_t cap,
                                        uint32_t start_idx, uint8_t *dst,
                                        uint32_t count, uint8_t data_mask)
{
  uint32_t start = start_idx % cap;
  uint32_t first = cap - start;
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
      for (i = 0u; i < count; i++) dst[i] &= data_mask;
    }
}

static inline bool uart_delim_feed_byte(os_uart_delimiter delim, uint8_t b,
                                        uint8_t *prev_cr)
{
  if (delim == OS_UART_DELIMITER_CR) return b == (uint8_t)'\r';
  if (delim == OS_UART_DELIMITER_LF) return b == (uint8_t)'\n';
  if (delim == OS_UART_DELIMITER_CRLF)
    {
      if (*prev_cr != 0u && b == (uint8_t)'\n')
        {
          *prev_cr = 0u;
          return true;
        }
      *prev_cr = (b == (uint8_t)'\r') ? 1u : 0u;
    }
  return false;
}

static bool uart_find_delimiter_ring(const uint8_t *ring, uint32_t cap,
                                     uint32_t start_idx, uint32_t len,
                                     os_uart_delimiter delim, uint8_t mask,
                                     uint8_t *io_prev_cr, uint32_t *out_len)
{
  uint32_t idx = start_idx % cap;
  uint8_t prev_cr = io_prev_cr != NULL ? *io_prev_cr : 0u;
  uint32_t i;

  for (i = 0u; i < len; i++)
    {
      if (uart_delim_feed_byte(delim, (uint8_t)(ring[idx] & mask), &prev_cr))
        {
          if (io_prev_cr != NULL) *io_prev_cr = 0u;
          if (out_len != NULL) *out_len = i + 1u;
          return true;
        }
      if (++idx == cap) idx = 0u;
    }
  if (io_prev_cr != NULL) *io_prev_cr = prev_cr;
  return false;
}

static void uart_capture_rx_snapshot_locked(const os_uart_port *port,
                                            const uart_sync_priv *priv,
                                            uart_rx_snapshot *snap)
{
  snap->ring = port->config.rx_ring;
  snap->ring_bytes = port->config.rx_ring_bytes;
  snap->read_idx = port->rx_read_idx;
  snap->unread = port->rx_unread_bytes;
  snap->overrun_seq = port->rx_overrun_seq;
  snap->max_pkt = port->config.max_packet_bytes;
  snap->pending_flags = port->rx_pending_flags;
  snap->pending_dropped = port->rx_pending_dropped;
  snap->rx_mode = port->config.rx_mode;
  snap->delim = port->config.delimiter;
  snap->prev_cr = priv->prev_delim_cr;
  snap->data_mask = port->actual_line.data_bits == 7u ? 0x7Fu : 0xFFu;
  snap->use_dma = priv->rx_use_dma;
  snap->discard_mode = priv->discard_until_delim;
}

static bool uart_delimited_ready_unlocked(const uart_rx_snapshot *snap)
{
  uint8_t prev_cr;

  if (snap->unread == 0u || snap->ring == NULL || snap->ring_bytes == 0u)
    {
      return false;
    }
  if ((snap->max_pkt > 0u && snap->unread > snap->max_pkt) ||
      snap->unread >= snap->ring_bytes)
    {
      return true;
    }
  uart_invalidate_rx_ring(snap->ring, snap->ring_bytes,
                          snap->read_idx, snap->unread, snap->use_dma);
  prev_cr = snap->discard_mode ? snap->prev_cr : 0u;
  return uart_find_delimiter_ring(snap->ring, snap->ring_bytes, snap->read_idx,
                                  snap->unread, snap->delim, snap->data_mask,
                                  &prev_cr, NULL);
}

/* =========================================================================
 * Single-Critical-Section RX/TX Notification Dispatch
 * =========================================================================
 */

static void uart_finish_rx_notify_unlock(os_uart_port *port, irqstate_t flags,
                                         bool new_data, bool overflow,
                                         uint32_t rx_flags)
{
  uart_sync_priv *priv = uart_port_priv(port);
  os_typed_waiter *ready = NULL;
  uint32_t ev = overflow ? (uint32_t)OS_UART_EV_ERROR : 0u;

  if (!os_typed_session_is_isr_live_locked(&priv->sync.session) ||
      !uart_rx_accepts_isr(priv->rx_state))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }

  if ((rx_flags & OS_UART_RX_ERROR) != 0u)
    {
      port->error_count = os_typed_sat_add_u32(port->error_count, 1u);
      port->rx_pending_flags |= OS_UART_RX_ERROR;
      ev |= OS_UART_EV_ERROR;
    }
  if ((rx_flags & OS_UART_RX_DROPPED) != 0u)
    {
      port->rx_pending_flags |= OS_UART_RX_DROPPED;
      ev |= OS_UART_EV_ERROR;
    }
  if ((rx_flags & OS_UART_RX_IDLE_END) != 0u && port->rx_unread_bytes > 0u)
    {
      port->rx_pending_flags |= OS_UART_RX_IDLE_END;
    }

  if (new_data || port->rx_unread_bytes > 0u || (ev & OS_UART_EV_ERROR) != 0u)
    {
      ready = os_typed_wq_harvest_all_locked(&priv->rx_waiters,
                                             OS_TYPED_WAIT_WOKEN);
    }

  if (port->config.rx_mode == OS_UART_RX_RAW)
    {
      if (new_data || port->rx_unread_bytes > 0u) ev |= OS_UART_EV_RX_READY;
      uart_unlock_post_and_notify(port, flags, ready, ev);
      return;
    }

  /* Delimited mode + RX_READY listener: pin active_ops + generation across the
   * unlocked cache-invalidate and delimiter scan so close()/reset() cannot
   * tear down or reopen a new session mid-delivery.
   */
  if (port->rx_unread_bytes > 0u && port->listener != NULL &&
      (port->listener_mask & OS_UART_EV_RX_READY) != 0u &&
      os_typed_session_try_enter_op_locked(&priv->sync.session))
    {
      uart_rx_snapshot snap;
      uint16_t snap_gen = priv->sync.session.generation;
      os_typed_waiter *op_wake;

      uart_capture_rx_snapshot_locked(port, priv, &snap);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      os_typed_wq_post(ready);
      if (uart_delimited_ready_unlocked(&snap)) ev |= OS_UART_EV_RX_READY;

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (!os_typed_session_is_active_locked(&priv->sync.session) ||
          priv->sync.session.generation != snap_gen)
        {
          ev = 0u;
        }
      op_wake = os_typed_session_leave_op_locked(&priv->sync.session);
      uart_unlock_post_and_notify(port, flags, op_wake, ev);
      return;
    }

  uart_unlock_post_and_notify(port, flags, ready, ev);
}

static void uart_complete_tx_step(os_uart_port *port, bool is_error,
                                  uint32_t err_sent)
{
  uart_sync_priv *priv;
  os_typed_waiter *ready = NULL;
  irqstate_t flags;

  if (!uart_isr_lock_if_live(port, false, true, &flags)) return;
  priv = uart_port_priv(port);
  if (priv->tx_state == (uint8_t)UART_TX_ARMED)
    {
      priv->tx_state = (uint8_t)(is_error ? UART_TX_ERROR : UART_TX_DONE);
      priv->tx_step_err_sent = is_error ? err_sent : 0u;
      ready = os_typed_wq_harvest_all_locked(&priv->tx_waiters,
                                             OS_TYPED_WAIT_WOKEN);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  os_typed_wq_post(ready);
}

/* =========================================================================
 * Hardware Start / Stop & Two-Pass Family Reset
 * =========================================================================
 */

static void uart_stop_and_shutdown_hw(os_uart_port *port, bool only_if_open)
{
  uart_sync_priv *priv = uart_port_priv(port);
  os_uart_backend *hw;
  const os_device_desc *dev;
  bool run_hw;
  bool was_rx;
  bool was_tx;
  bool was_tx_dma;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  run_hw = !only_if_open ||
           os_typed_session_has_handle_locked(&priv->sync.session);
  was_rx = uart_rx_accepts_isr(priv->rx_state);
  was_tx = (priv->tx_state != (uint8_t)UART_TX_IDLE);
  was_tx_dma = priv->tx_use_dma;
  priv->rx_state = (uint8_t)UART_RX_OFF;
  priv->tx_state = (uint8_t)UART_TX_IDLE;
  priv->rx_use_dma = false;
  priv->tx_use_dma = false;
  if (only_if_open)
    {
      port->listener = NULL;
      port->listener_mask = 0u;
      priv->console_rx = NULL;
    }
  hw = port->hw;
  dev = port->dev;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (!run_hw) return;

  if (hw != NULL && hw->ops != NULL)
    {
      if (was_rx && hw->ops->rx_stop != NULL) (void)hw->ops->rx_stop(hw);
      if (was_tx)
        {
          if (hw->ops->tx_abort != NULL) (void)hw->ops->tx_abort(hw);
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
          if (was_tx_dma) os_dma_stream_close(&port->tx_stream);
#else
          (void)was_tx_dma;
#endif
        }
      if (hw->ops->shutdown != NULL) (void)hw->ops->shutdown(hw);
    }

  if (dev != NULL)
    {
      if (uart_needs_irq(port)) os_device_irq_disable(dev);
      os_device_dma_release(dev);
      os_device_clock_disable(dev);
    }
}

static os_result uart_start_port_rx(os_uart_port *port, bool clear_pending)
{
  uart_sync_priv *priv = uart_port_priv(port);
  const os_uart_backend_ops *ops = port->hw->ops;
  bool use_dma = (port->config.dma.rx_mode == OS_TRANSPORT_DMA);
  uintptr_t bus_addr = 0u;
  bool new_data = false;
  bool overflow = false;
  irqstate_t flags;
  os_result res;

  if (port->config.rx_mode == OS_UART_RX_DISABLED ||
      port->config.dma.rx_mode == OS_TRANSPORT_POLL ||
      port->config.rx_ring == NULL || port->config.rx_ring_bytes == 0u)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      port->rx_ring_bus_addr = 0u;
      uart_reset_rx_ring_locked(port, clear_pending);
      priv->rx_state = (uint8_t)UART_RX_OFF;
      priv->rx_use_dma = false;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return OS_RESULT_OK;
    }

  if (use_dma)
    {
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      if (ops->rx_start_dma == NULL || ops->rx_write_index == NULL ||
          ops->rx_stop == NULL) return uart_res(OS_UNSUPPORTED);
      res = os_typed_norm_res(
        os_dma_prepare_circular_rx(port->config.dma.rx_master_id,
                                   port->config.rx_ring,
                                   port->config.rx_ring_bytes,
                                   port->config.dma.rx_align_bytes,
                                   port->config.dma.rx_max_step_bytes,
                                   &bus_addr), OS_DOMAIN_UART);
      if (res.code != OS_OK) return res;
#else
      return uart_res(OS_UNSUPPORTED);
#endif
    }
  else if (ops->rx_start_irq == NULL || ops->rx_stop == NULL)
    {
      return uart_res(OS_UNSUPPORTED);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->rx_ring_bus_addr = bus_addr;
  uart_reset_rx_ring_locked(port, clear_pending);
  priv->rx_use_dma = use_dma;
  priv->rx_state = (uint8_t)UART_RX_STARTING;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = os_typed_norm_res(
    use_dma ? ops->rx_start_dma(port->hw, bus_addr, port->config.rx_ring_bytes)
            : ops->rx_start_irq(port->hw), OS_DOMAIN_UART);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (res.code != OS_OK)
    {
      priv->rx_state = (uint8_t)UART_RX_OFF;
      priv->rx_use_dma = false;
      port->rx_ring_bus_addr = 0u;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return res;
    }

  priv->rx_state = (uint8_t)UART_RX_ACTIVE;
  if (use_dma) uart_sync_dma_rx_locked(port, &new_data, &overflow);
  if (new_data || overflow)
    {
      uart_finish_rx_notify_unlock(port, flags, new_data, overflow, 0u);
    }
  else
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }
  return OS_RESULT_OK;
}

static os_typed_waiter *uart_reset_pass1_locked(os_typed_dev_sync *sync)
{
  os_uart_port *port = uart_port_from_sync(sync);
  uart_set_poll_abort(port, true, true);
  (void)uart_detach_listener_locked(sync);
  return uart_wake_waiters_locked(uart_port_priv(port), true);
}

static void uart_reset_pass1_drain(os_typed_dev_sync *sync)
{
  os_uart_port *port = uart_port_from_sync(sync);
  uart_sync_priv *priv = uart_port_priv(port);
  irqstate_t flags;

  if (!uart_port_is_initialized_acq(port)) return;
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->sync.session.lock, &flags);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
}

static void uart_reset_pass2(os_typed_dev_sync *sync)
{
  os_uart_port *port = uart_port_from_sync(sync);
  uart_sync_priv *priv = uart_port_priv(port);
  irqstate_t flags;

  if (!uart_port_is_initialized_acq(port)) return;
  os_typed_session_wait_quiesce_force(&priv->sync.session);
  uart_stop_and_shutdown_hw(port, true);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  os_typed_listener_slot_wait_destroy_ready_locked(&priv->listener_slot,
                                                   &priv->sync.session.lock,
                                                   &flags);
  uart_port_set_initialized_rel(port, false);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_listener_slot_destroy(&priv->listener_slot);
  os_typed_session_destroy(&priv->sync.session);
  uart_reset_session_state_locked(port);
  priv->console_listener.on_event = NULL;

  /* Preserve atomic port->initialized and sync_storage so concurrent stray
   * ISRs racing on session.lock never observe a zeroed spinlock / SRWLOCK.
   */
  memset(port, 0, offsetof(struct os_uart_port, initialized));
}

void os_uart_family_reset(void)
{
  if (!os_typed_in_bad_thread_context())
    {
      os_typed_reg_reset_two_pass(&g_uart_registry, uart_reset_pass1_locked,
                                  uart_reset_pass1_drain, uart_reset_pass2);
    }
}

/* =========================================================================
 * Backend Registration & ISR Upcalls
 * =========================================================================
 */

static bool uart_node_in_reg_locked(const os_typed_reg_node *target)
{
  const os_typed_reg_node *cur;

  for (cur = g_uart_registry.head; cur != NULL; cur = cur->next)
    {
      if (cur == target)
        {
          return true;
        }
    }
  return false;
}

os_uart_port *os_uart_backend_register(const os_device_desc *dev,
                                       os_uart_backend *hw)
{
  const os_uart_family_config_t *fcfg;
  const os_uart_backend_ops *ops;
  os_uart_port *port;
  uart_sync_priv *priv;
  uint16_t slot;
  irqstate_t rflags;
  irqstate_t sflags;

  if (os_typed_in_bad_thread_context() ||
      dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_UART || hw == NULL || hw->ops == NULL)
    {
      return NULL;
    }

  ops = hw->ops;
  if (ops->configure == NULL || ops->shutdown == NULL ||
      (ops->tx_poll == NULL && ops->tx_irq == NULL && ops->tx_dma == NULL &&
       ops->rx_poll == NULL && ops->rx_start_irq == NULL &&
       ops->rx_start_dma == NULL))
    {
      return NULL;
    }

  fcfg = (const os_uart_family_config_t *)(uintptr_t)dev->family_config;
  if (!uart_config_valid(fcfg, ops)) return NULL;

  port = &((os_uart_dev *)(uintptr_t)dev->runtime)->port;
  priv = uart_port_priv(port);

  /* Single g_uart_registry.lock critical section (strict reg -> session order)
   * covers both idle re-registration and first-time / post-reset registration.
   */
  rflags = spin_lock_irqsave(&g_uart_registry.lock);
  if (g_uart_registry.resetting)
    {
      spin_unlock_irqrestore(&g_uart_registry.lock, rflags);
      return NULL;
    }

  if (uart_port_is_initialized_acq(port))
    {
      if (priv->sync.reg_node.slot == 0u ||
          os_typed_reg_find_locked(&g_uart_registry, priv->sync.reg_node.slot) !=
            &priv->sync.reg_node)
        {
          spin_unlock_irqrestore(&g_uart_registry.lock, rflags);
          return NULL;
        }

      sflags = spin_lock_irqsave(&priv->sync.session.lock);
      if (priv->sync.session.slot == 0u ||
          os_typed_session_is_busy_for_reregister_locked(&priv->sync.session) ||
          os_typed_listener_slot_is_busy_locked(&priv->listener_slot))
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
          spin_unlock_irqrestore(&g_uart_registry.lock, rflags);
          return NULL;
        }
      port->dev = dev;
      port->hw = hw;
      port->config = *fcfg;
      port->actual_line = fcfg->initial_line;
      uart_reset_session_state_locked(port);
      spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
      spin_unlock_irqrestore(&g_uart_registry.lock, rflags);
      return port;
    }

  if (g_uart_registry.next_slot == UINT16_MAX ||
      uart_node_in_reg_locked(&priv->sync.reg_node))
    {
      spin_unlock_irqrestore(&g_uart_registry.lock, rflags);
      return NULL;
    }

  slot = (uint16_t)(g_uart_registry.next_slot + 1u);
  if (priv->lock_inited != UART_SYNC_LOCK_MAGIC)
    {
      (void)os_typed_session_init(&priv->sync.session, slot);
      priv->lock_inited = UART_SYNC_LOCK_MAGIC;
      sflags = spin_lock_irqsave(&priv->sync.session.lock);
    }
  else
    {
      sflags = spin_lock_irqsave(&priv->sync.session.lock);
      if (os_typed_session_is_busy_for_reregister_locked(&priv->sync.session) ||
          os_typed_listener_slot_is_busy_locked(&priv->listener_slot))
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
          spin_unlock_irqrestore(&g_uart_registry.lock, rflags);
          return NULL;
        }
      os_typed_session_reinit_locked(&priv->sync.session, slot);
    }

  memset(port, 0, offsetof(struct os_uart_port, initialized));
  (void)os_typed_listener_slot_init(&priv->listener_slot);
  priv->console_listener.on_event = NULL;
  port->dev = dev;
  port->hw = hw;
  port->config = *fcfg;
  port->actual_line = fcfg->initial_line;
  uart_reset_session_state_locked(port);

  g_uart_registry.next_slot = slot;
  priv->sync.reg_node.slot = slot;
  priv->sync.reg_node.next = g_uart_registry.head;
  g_uart_registry.head = &priv->sync.reg_node;

  uart_port_set_initialized_rel(port, true);
  spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
  spin_unlock_irqrestore(&g_uart_registry.lock, rflags);
  return port;
}

uint32_t os_uart_backend_rx_free_space(const os_uart_port *port)
{
  os_uart_port *mport = (os_uart_port *)(uintptr_t)port;
  uart_sync_priv *priv;
  uint32_t free_n = 0u;
  irqstate_t flags;

  if (!uart_isr_lock_if_live(mport, true, false, &flags)) return 0u;
  priv = uart_port_priv(mport);
  if (priv->rx_state == (uint8_t)UART_RX_ACTIVE &&
      mport->rx_unread_bytes < mport->config.rx_ring_bytes)
    {
      free_n = mport->config.rx_ring_bytes - mport->rx_unread_bytes;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return free_n;
}

void os_uart_backend_rx_push(os_uart_port *port, const uint8_t *data,
                             uint32_t len, uint32_t rx_flags)
{
  bool overflow = false;
  bool pushed = false;
  irqstate_t flags;

  if (!uart_isr_lock_if_live(port, true, false, &flags)) return;
  if (data != NULL && len > 0u)
    {
      uart_append_cpu_rx_locked(port, data, len, &overflow);
      pushed = true;
    }
  uart_finish_rx_notify_unlock(port, flags, pushed, overflow, rx_flags);
}

void os_uart_backend_rx_event(os_uart_port *port, uint32_t rx_flags)
{
  bool new_data = false;
  bool overflow = false;
  irqstate_t flags;

  if (!uart_isr_lock_if_live(port, true, false, &flags)) return;
  if (uart_port_priv(port)->rx_state == (uint8_t)UART_RX_ACTIVE)
    {
      uart_sync_dma_rx_locked(port, &new_data, &overflow);
    }
  uart_finish_rx_notify_unlock(port, flags, new_data, overflow, rx_flags);
}

void os_uart_backend_rx_drop(os_uart_port *port, uint32_t dropped_bytes)
{
  os_typed_waiter *ready;
  irqstate_t flags;

  if (dropped_bytes == 0u || !uart_isr_lock_if_live(port, true, false, &flags))
    {
      return;
    }
  uart_record_rx_drop_locked(port, dropped_bytes);
  ready = os_typed_wq_harvest_all_locked(&uart_port_priv(port)->rx_waiters,
                                         OS_TYPED_WAIT_WOKEN);
  uart_unlock_post_and_notify(port, flags, ready, OS_UART_EV_ERROR);
}

void os_uart_backend_tx_done(os_uart_port *port)
{
  uart_complete_tx_step(port, false, 0u);
}

void os_uart_backend_tx_error(os_uart_port *port, uint32_t sent_bytes)
{
  uart_complete_tx_step(port, true, sent_bytes);
}

/* =========================================================================
 * Exclusive Session Lifecycle & Control API
 * =========================================================================
 */

os_result os_uart_open_device(const struct os_device_desc *dev, os_uart *out)
{
  os_uart_port *port;
  uart_sync_priv *priv;
  os_uart_line actual;
  uint32_t handle_u32 = 0u;
  irqstate_t flags;
  os_result res;

  if (out != NULL) *out = OS_UART_INVALID;
  if (os_typed_in_bad_thread_context()) return uart_res(OS_INVALID_CONTEXT);
  if (dev == NULL || out == NULL) return uart_res(OS_INVALID_ARGUMENT);
  if (dev->family != OS_FAMILY_UART) return uart_res(OS_TYPE_MISMATCH);
  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return uart_res(OS_UNAVAILABLE);
    }

  port = &((os_uart_dev *)(uintptr_t)dev->runtime)->port;
  priv = uart_port_priv(port);
  if (!uart_port_is_initialized_acq(port))
    {
      return uart_res(OS_UNAVAILABLE);
    }

  res = os_typed_reg_begin_open(&g_uart_registry, &priv->sync, OS_DOMAIN_UART,
                                &handle_u32);
  if (res.code != OS_OK)
    {
      return res.code == OS_NOT_FOUND ? uart_res(OS_UNAVAILABLE) : res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!uart_port_is_initialized_rlx(port) ||
      port->hw == NULL || port->hw->ops == NULL)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_session_abort_open(&priv->sync.session);
      return uart_res(OS_UNAVAILABLE);
    }
  uart_reset_session_state_locked(port);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = os_typed_norm_res(os_device_clock_enable(dev), OS_DOMAIN_UART);
  if (res.code != OS_OK) goto fail_state;
  res = os_typed_norm_res(os_device_dma_reserve(dev), OS_DOMAIN_UART);
  if (res.code != OS_OK) goto fail_clock;

  actual = port->config.initial_line;
  res = os_typed_norm_res(
    port->hw->ops->configure(port->hw, &port->config.initial_line, &actual),
    OS_DOMAIN_UART);
  if (res.code != OS_OK) goto fail_dma;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->actual_line = actual;
  if (os_typed_session_is_resetting_locked(&priv->sync.session))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = uart_res(OS_UNAVAILABLE);
      goto fail_hw;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = uart_start_port_rx(port, true);
  if (res.code != OS_OK) goto fail_hw;

  if (uart_needs_irq(port))
    {
      res = os_typed_norm_res(os_device_irq_enable(dev), OS_DOMAIN_UART);
      if (res.code != OS_OK) goto fail_rx;
    }

  if (!os_typed_session_commit_open(&priv->sync.session))
    {
      res = uart_res(OS_UNAVAILABLE);
      if (uart_needs_irq(port)) os_device_irq_disable(dev);
      goto fail_rx;
    }

  out->v = handle_u32;
  return OS_RESULT_OK;

fail_rx:
  {
    bool was_rx;
    flags = spin_lock_irqsave(&priv->sync.session.lock);
    was_rx = uart_rx_accepts_isr(priv->rx_state);
    priv->rx_state = (uint8_t)UART_RX_OFF;
    priv->rx_use_dma = false;
    uart_reset_rx_ring_locked(port, true);
    port->rx_ring_bus_addr = 0u;
    spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    if (was_rx && port->hw->ops->rx_stop != NULL)
      {
        (void)port->hw->ops->rx_stop(port->hw);
      }
  }
fail_hw:
  (void)port->hw->ops->shutdown(port->hw);
fail_dma:
  os_device_dma_release(dev);
fail_clock:
  os_device_clock_disable(dev);
fail_state:
  os_typed_session_abort_open(&priv->sync.session);
  return res;
}

os_result os_uart_open(const os_uart_alias *alias, os_uart *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL) *out = OS_UART_INVALID;
  if (os_typed_in_bad_thread_context()) return uart_res(OS_INVALID_CONTEXT);
  if (alias == NULL || out == NULL) return uart_res(OS_INVALID_ARGUMENT);
  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_UART, OS_DOMAIN_UART, &dev));
  return os_uart_open_device(dev, out);
}

os_result os_uart_open_path(const char *path, os_uart *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL) *out = OS_UART_INVALID;
  if (os_typed_in_bad_thread_context()) return uart_res(OS_INVALID_CONTEXT);
  if (out == NULL) return uart_res(OS_INVALID_ARGUMENT);
  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_UART, OS_DOMAIN_UART,
                                       &dev));
  return os_uart_open_device(dev, out);
}

os_result os_uart_close(os_uart uart, os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  os_uart_port *port;
  uart_sync_priv *priv;
  os_typed_waiter *ready;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context()) return uart_res(OS_INVALID_CONTEXT);
  OS_TRY(os_typed_reg_begin_close(&g_uart_registry, uart.v, OS_DOMAIN_UART,
                                  NULL, &sync));
  port = uart_port_from_sync(sync);
  priv = uart_port_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  uart_set_poll_abort(port, true, true);
  ready = uart_wake_waiters_locked(priv, true);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  os_typed_wq_post(ready);

  res = os_typed_session_wait_quiesce(&priv->sync.session, deadline,
                                      OS_DOMAIN_UART);
  if (res.code != OS_OK) return res;

  uart_stop_and_shutdown_hw(port, false);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->rx_ring_bus_addr = 0u;
  (void)uart_detach_listener_locked(&priv->sync);
  uart_reset_rx_ring_locked(port, true);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_session_finish_close(&priv->sync.session);
  return OS_RESULT_OK;
}

os_result os_uart_configure(os_uart uart, const os_uart_line *line)
{
  os_uart_port *port = NULL;
  uart_sync_priv *priv;
  os_typed_waiter *ready;
  os_uart_line actual;
  bool was_rx;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context()) return uart_res(OS_INVALID_CONTEXT);
  if (!uart_valid_line(line)) return uart_res(OS_INVALID_ARGUMENT);
  OS_TRY(uart_acquire_op(uart, false, false, &port, NULL));
  priv = uart_port_priv(port);

  res = os_typed_fifo_gate_acquire(&priv->cfg_gate, &priv->sync.session.lock,
                                   UART_GATE_CLOSE_ONLY, 0u,
                                   OS_DEADLINE_INFINITE, OS_DOMAIN_UART,
                                   uart_cfg_gate_check_locked);
  if (res.code != OS_OK) goto out_op;

  res = os_typed_fifo_gate_acquire(&priv->tx_gate, &priv->sync.session.lock,
                                   UART_GATE_CLOSE_ONLY, 0u,
                                   OS_DEADLINE_INFINITE, OS_DOMAIN_UART,
                                   uart_tx_gate_check_locked);
  if (res.code != OS_OK) goto out_cfg;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (os_typed_session_is_closing_locked(&priv->sync.session))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = uart_res(OS_CANCELLED);
      goto out_tx;
    }
  if (port->config.rx_mode != OS_UART_RX_DISABLED &&
      port->config.dma.rx_mode == OS_TRANSPORT_POLL && priv->reader_busy)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = uart_res(OS_BUSY);
      goto out_tx;
    }

  was_rx = (priv->rx_state == (uint8_t)UART_RX_ACTIVE);
  if (port->config.rx_mode != OS_UART_RX_DISABLED)
    {
      priv->rx_state = (uint8_t)UART_RX_RECONFIGURING;
      uart_reset_rx_ring_locked(port, false);
    }
  else
    {
      priv->rx_state = (uint8_t)UART_RX_OFF;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (was_rx && port->hw->ops->rx_stop != NULL)
    {
      (void)port->hw->ops->rx_stop(port->hw);
    }

  actual = *line;
  res = os_typed_norm_res(port->hw->ops->configure(port->hw, line, &actual),
                          OS_DOMAIN_UART);
  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      port->actual_line = actual;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = uart_start_port_rx(port, false);
    }
  else if (was_rx)
    {
      (void)uart_start_port_rx(port, false);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (priv->rx_state == (uint8_t)UART_RX_RECONFIGURING)
    {
      priv->rx_state = (uint8_t)UART_RX_OFF;
    }
  ready = os_typed_wq_harvest_all_locked(&priv->rx_waiters, OS_TYPED_WAIT_WOKEN);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  os_typed_wq_post(ready);

out_tx:
  os_typed_fifo_gate_release(&priv->tx_gate, &priv->sync.session.lock);
out_cfg:
  os_typed_fifo_gate_release(&priv->cfg_gate, &priv->sync.session.lock);
out_op:
  os_typed_session_release_op(&priv->sync.session);
  return res;
}

static os_result uart_set_listener_common(os_uart uart,
                                          os_uart_listener *listener,
                                          uint32_t event_mask,
                                          bool is_console,
                                          os_console_rx_listener *console_rx)
{
  os_uart_port *port = NULL;
  uart_sync_priv *priv;
  bool install;
  irqstate_t flags = 0u;
  os_result res;

  if (os_typed_in_bad_thread_context()) return uart_res(OS_INVALID_CONTEXT);
  if ((event_mask & ~(uint32_t)OS_UART_EV_ALL) != 0u ||
      (listener != NULL && listener->on_event == NULL))
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  install = (listener != NULL && event_mask != 0u);
  res = uart_acquire_op(uart, false, true, &port, NULL);
  if (res.code != OS_OK)
    {
      /* NULL or mask == 0 MUST always drain in-flight callbacks on teardown. */
      return !install
               ? os_typed_reg_drain_listener_on_teardown(
                   &g_uart_registry, uart.v, OS_DOMAIN_UART,
                   uart_detach_listener_locked)
               : res;
    }

  priv = uart_port_priv(port);
  if (is_console && install)
    {
      bool ok;
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      ok = port->config.rx_mode != OS_UART_RX_DISABLED &&
           port->config.dma.rx_mode != OS_TRANSPORT_POLL;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      if (!ok)
        {
          os_typed_session_release_op(&priv->sync.session);
          return uart_res(OS_UNSUPPORTED);
        }
    }

  res = os_typed_listener_slot_begin_update(&priv->listener_slot,
                                            &priv->sync.session,
                                            OS_DOMAIN_UART, &flags);
  if (res.code != OS_OK)
    {
      if (!install && (res.code == OS_CANCELLED || res.code == OS_UNAVAILABLE))
        {
          flags = spin_lock_irqsave(&priv->sync.session.lock);
          (void)uart_detach_listener_locked(&priv->sync);
          res = uart_teardown_res_locked(&priv->sync.session);
          os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                              &priv->sync.session.lock, &flags);
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
        }
      os_typed_session_release_op(&priv->sync.session);
      return res;
    }

  /* Single serialized Detach -> Drain -> Optional Install critical section. */
  (void)uart_detach_listener_locked(&priv->sync);
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->sync.session.lock, &flags);

  if (os_typed_session_is_closing_locked(&priv->sync.session))
    {
      res = uart_teardown_res_locked(&priv->sync.session);
    }
  else
    {
      if (install)
        {
          if (is_console)
            {
              priv->console_listener.on_event = listener->on_event;
              priv->console_rx = console_rx;
              port->listener = &priv->console_listener;
            }
          else
            {
              port->listener = listener;
            }
          port->listener_mask = event_mask;
        }
      res = OS_RESULT_OK;
    }

  os_typed_listener_slot_end_update(&priv->listener_slot,
                                    &priv->sync.session.lock, flags);
  os_typed_session_release_op(&priv->sync.session);
  return res;
}

os_result os_uart_set_listener(os_uart uart, os_uart_listener *listener,
                               uint32_t event_mask)
{
  return uart_set_listener_common(uart, listener, event_mask, false, NULL);
}

os_result os_uart_abort(os_uart uart)
{
  os_uart_port *port = NULL;
  uart_sync_priv *priv;
  os_result res;

  OS_TRY(uart_acquire_op(uart, true, false, &port, NULL));
  priv = uart_port_priv(port);
  res = os_typed_session_abort(&priv->sync.session, uart.v, OS_DOMAIN_UART);
  if (res.code == OS_OK)
    {
      irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);
      os_typed_waiter *ready;
      uart_set_poll_abort(port, true, true);
      ready = uart_wake_waiters_locked(priv, false);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_wq_post(ready);
    }
  os_typed_session_release_op(&priv->sync.session);
  return res;
}

os_result os_uart_get_info(os_uart uart, os_uart_info *out)
{
  os_uart_port *port = NULL;
  uart_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL) return uart_res(OS_INVALID_ARGUMENT);
  memset(out, 0, sizeof(*out));
  OS_TRY(uart_acquire_op(uart, true, false, &port, NULL));
  priv = uart_port_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  out->initial_line = port->config.initial_line;
  out->rx_ring_bytes = port->config.rx_ring_bytes;
  out->max_packet_bytes = port->config.max_packet_bytes;
  out->rx_enabled = (port->config.rx_mode != OS_UART_RX_DISABLED);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_session_release_op(&priv->sync.session);
  return OS_RESULT_OK;
}

os_result os_uart_get_state(os_uart uart, os_uart_state *out)
{
  os_uart_port *port = NULL;
  uart_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL) return uart_res(OS_INVALID_ARGUMENT);
  memset(out, 0, sizeof(*out));
  OS_TRY(uart_acquire_op(uart, true, false, &port, NULL));
  priv = uart_port_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  uart_sync_dma_rx_locked(port, NULL, NULL);
  out->actual_line = port->actual_line;
  out->rx_bytes = port->rx_total;
  out->tx_bytes = port->tx_total;
  out->error_count = port->error_count;
  out->dropped_bytes = port->rx_dropped;
  out->rx_unread_bytes = port->rx_unread_bytes;
  out->open = os_typed_session_is_active_locked(&priv->sync.session);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_session_release_op(&priv->sync.session);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Unified Three-Tier TX Engine (Poll / DMA / IRQ)
 * =========================================================================
 */

static bool uart_tx_step_busy_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  uart_sync_priv *priv = OS_CONTAINER_OF(q, uart_sync_priv, tx_waiters);
  return priv->tx_state == (uint8_t)UART_TX_ARMED &&
         !os_typed_session_is_aborted_locked(&priv->sync.session, (uint32_t)arg);
}

static os_result uart_wait_tx_step(os_uart_port *port, uint32_t seq,
                                   uint32_t step_len, os_deadline deadline,
                                   uint32_t *out_sent)
{
  uart_sync_priv *priv = uart_port_priv(port);
  uint8_t state;
  uint32_t err_sent;
  bool cancelled;
  os_result wres;
  irqstate_t flags;

  *out_sent = 0u;
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  wres = os_typed_wq_wait_deadline_locked(&priv->tx_waiters,
                                          &priv->sync.session.lock, &flags, 0u,
                                          uart_tx_step_busy_locked,
                                          (uintptr_t)seq, deadline,
                                          OS_DOMAIN_UART);
  state = priv->tx_state;
  err_sent = priv->tx_step_err_sent;
  cancelled = os_typed_session_is_aborted_locked(&priv->sync.session, seq);
  priv->tx_state = (uint8_t)UART_TX_IDLE;
  if (state == (uint8_t)UART_TX_ERROR)
    {
      port->error_count = os_typed_sat_add_u32(port->error_count, 1u);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (state == (uint8_t)UART_TX_DONE)
    {
      *out_sent = step_len;
      return OS_RESULT_OK;
    }
  if (state == (uint8_t)UART_TX_ERROR)
    {
      *out_sent = err_sent <= step_len ? err_sent : step_len;
      return uart_res(OS_IO_ERROR);
    }

  {
    uint32_t partial = port->hw->ops->tx_abort(port->hw);
    *out_sent = partial <= step_len ? partial : step_len;
  }
  return cancelled ? uart_res(OS_CANCELLED)
                   : (wres.code != OS_OK ? wres : uart_res(OS_TIMEOUT));
}

static os_result uart_arm_tx_step(os_uart_port *port, uint32_t seq, bool dma)
{
  uart_sync_priv *priv = uart_port_priv(port);
  irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);

  if (os_typed_session_is_aborted_locked(&priv->sync.session, seq))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return uart_res(OS_CANCELLED);
    }
  priv->tx_use_dma = dma;
  priv->tx_step_err_sent = 0u;
  priv->tx_state = (uint8_t)UART_TX_ARMED;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return OS_RESULT_OK;
}

static void uart_disarm_tx_step(os_uart_port *port)
{
  uart_sync_priv *priv = uart_port_priv(port);
  irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);
  priv->tx_state = (uint8_t)UART_TX_IDLE;
  priv->tx_use_dma = false;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
}

static os_result uart_send_poll(os_uart_port *port, const uint8_t *buf,
                                uint32_t len, os_deadline deadline,
                                uint32_t seq, uint32_t *out_sent,
                                uint32_t *out_ev)
{
  uart_sync_priv *priv = uart_port_priv(port);
  uint32_t sent_n = 0u;
  irqstate_t flags;
  os_result res;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (os_typed_session_is_aborted_locked(&priv->sync.session, seq))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return uart_res(OS_CANCELLED);
    }
  __atomic_store_n(&port->tx_poll_abort, false, __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = os_typed_norm_res(
    port->hw->ops->tx_poll(port->hw, buf, len, deadline,
                           &port->tx_poll_abort, &sent_n), OS_DOMAIN_UART);
  *out_sent = sent_n <= len ? sent_n : len;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (res.code != OS_OK &&
      os_typed_session_is_aborted_locked(&priv->sync.session, seq))
    {
      res = uart_res(OS_CANCELLED);
    }
  if (res.code == OS_OK)
    {
      *out_ev = OS_UART_EV_TX_DONE;
    }
  else if (res.code != OS_TIMEOUT && res.code != OS_CANCELLED)
    {
      port->error_count = os_typed_sat_add_u32(port->error_count, 1u);
      *out_ev = OS_UART_EV_ERROR;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return res;
}

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
static os_result uart_send_dma(os_uart_port *port, const uint8_t *buf,
                               uint32_t len, os_deadline deadline,
                               uint32_t seq, uint32_t *out_sent,
                               uint32_t *out_ev)
{
  uart_sync_priv *priv = uart_port_priv(port);
  uint32_t total = 0u;
  os_result res;

  memset(&port->tx_stream, 0, sizeof(port->tx_stream));
  memset(&port->tx_seg, 0, sizeof(port->tx_seg));
  res = os_typed_norm_res(
    os_dma_stream_init_tx(&port->tx_stream, port->config.dma.tx_master_id,
                          buf, len, port->config.dma.tx_align_bytes,
                          port->config.dma.tx_max_step_bytes, true),
    OS_DOMAIN_UART);
  if (res.code != OS_OK) return res;

  while (total < len)
    {
      uint32_t step_len;
      uint32_t step_sent = 0u;
      bool cancelled;
      irqstate_t flags;

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      cancelled = os_typed_session_is_aborted_locked(&priv->sync.session, seq);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      if (cancelled)
        {
          res = uart_res(OS_CANCELLED);
          break;
        }

      memset(&port->tx_seg, 0, sizeof(port->tx_seg));
      res = os_typed_norm_res(
        os_dma_stream_next(&port->tx_stream, &port->tx_seg), OS_DOMAIN_UART);
      if (res.code != OS_OK)
        {
          if (total > 0u) *out_ev = OS_UART_EV_ERROR;
          break;
        }
      step_len = port->tx_seg.length;
      if (step_len == 0u)
        {
          res = uart_res(OS_IO_ERROR);
          *out_ev = OS_UART_EV_ERROR;
          break;
        }

      res = uart_arm_tx_step(port, seq, true);
      if (res.code != OS_OK) break;

      res = os_typed_norm_res(
        port->hw->ops->tx_dma(port->hw, port->tx_seg.bus_addr, step_len,
                              total + step_len >= len), OS_DOMAIN_UART);
      if (res.code != OS_OK)
        {
          uart_disarm_tx_step(port);
          if (total > 0u) *out_ev = OS_UART_EV_ERROR;
          break;
        }

      res = uart_wait_tx_step(port, seq, step_len, deadline, &step_sent);
      total += step_sent;
      if (res.code != OS_OK)
        {
          if (res.code == OS_IO_ERROR) *out_ev = OS_UART_EV_ERROR;
          break;
        }

      res = os_typed_norm_res(
        os_dma_stream_complete_step(&port->tx_stream, step_len, true),
        OS_DOMAIN_UART);
      if (res.code != OS_OK)
        {
          *out_ev = OS_UART_EV_ERROR;
          break;
        }
    }

  os_dma_stream_close(&port->tx_stream);
  uart_disarm_tx_step(port);
  if (res.code == OS_OK) *out_ev = OS_UART_EV_TX_DONE;
  *out_sent = total;
  return res;
}
#endif

static os_result uart_send_irq(os_uart_port *port, const uint8_t *buf,
                               uint32_t len, os_deadline deadline,
                               uint32_t seq, uint32_t *out_sent,
                               uint32_t *out_ev)
{
  os_result res = uart_arm_tx_step(port, seq, false);
  if (res.code != OS_OK) return res;

  res = os_typed_norm_res(port->hw->ops->tx_irq(port->hw, buf, len),
                          OS_DOMAIN_UART);
  if (res.code != OS_OK)
    {
      uart_disarm_tx_step(port);
      return res;
    }

  res = uart_wait_tx_step(port, seq, len, deadline, out_sent);
  if (res.code == OS_OK)           *out_ev = OS_UART_EV_TX_DONE;
  else if (res.code == OS_IO_ERROR) *out_ev = OS_UART_EV_ERROR;
  return res;
}

os_result os_uart_send(os_uart uart, const uint8_t *buf, uint32_t len,
                       os_deadline deadline, uint32_t *sent)
{
  os_uart_port *port = NULL;
  uart_sync_priv *priv;
  os_transport_mode tx_mode;
  uint32_t seq = 0u;
  uint32_t actual_sent = 0u;
  uint32_t ev = 0u;
  os_result res;

  if (sent != NULL) *sent = 0u;
  if (os_typed_in_bad_thread_context()) return uart_res(OS_INVALID_CONTEXT);
  if (len == 0u)
    {
      OS_TRY(uart_acquire_op(uart, false, false, &port, NULL));
      os_typed_session_release_op(&uart_port_priv(port)->sync.session);
      return OS_RESULT_OK;
    }
  if (buf == NULL) return uart_res(OS_INVALID_ARGUMENT);

  OS_TRY(uart_acquire_op(uart, false, false, &port, &seq));
  priv = uart_port_priv(port);
  tx_mode = port->config.dma.tx_mode;

  if (!uart_tx_ops_ready(port->hw->ops, tx_mode))
    {
      res = uart_res(OS_UNSUPPORTED);
      goto out_release;
    }
  if (tx_mode != OS_TRANSPORT_DMA)
    {
      res = os_dma_check_cpu_access((uintptr_t)buf, (size_t)len,
                                    OS_MEMORY_ACCESS_READ);
      if (res.code != OS_OK) goto out_release;
    }

  res = os_typed_fifo_gate_acquire(&priv->tx_gate, &priv->sync.session.lock,
                                   UART_GATE_ABORTABLE, seq, deadline,
                                   OS_DOMAIN_UART, uart_tx_gate_check_locked);
  if (res.code != OS_OK) goto out_release;

  if (tx_mode == OS_TRANSPORT_POLL)
    {
      res = uart_send_poll(port, buf, len, deadline, seq, &actual_sent, &ev);
    }
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
  else if (tx_mode == OS_TRANSPORT_DMA)
    {
      res = uart_send_dma(port, buf, len, deadline, seq, &actual_sent, &ev);
    }
#endif
  else
    {
      res = uart_send_irq(port, buf, len, deadline, seq, &actual_sent, &ev);
    }

  if (actual_sent > 0u)
    {
      irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);
      port->tx_total += actual_sent;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }
  if (sent != NULL) *sent = actual_sent;

  os_typed_fifo_gate_release(&priv->tx_gate, &priv->sync.session.lock);
  if (ev != 0u)
    {
      irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);
      uart_unlock_post_and_notify(port, flags, NULL, ev);
    }

out_release:
  os_typed_session_release_op(&priv->sync.session);
  return res;
}

os_result os_uart_drain(os_uart uart, os_deadline deadline)
{
  os_uart_port *port = NULL;
  uart_sync_priv *priv;
  uint32_t seq = 0u;
  os_result res;

  if (os_typed_in_bad_thread_context()) return uart_res(OS_INVALID_CONTEXT);
  OS_TRY(uart_acquire_op(uart, false, false, &port, &seq));
  priv = uart_port_priv(port);

  res = os_typed_fifo_gate_acquire(&priv->tx_gate, &priv->sync.session.lock,
                                   UART_GATE_ABORTABLE, seq, deadline,
                                   OS_DOMAIN_UART, uart_tx_gate_check_locked);
  if (res.code == OS_OK)
    {
      os_typed_fifo_gate_release(&priv->tx_gate, &priv->sync.session.lock);
    }
  os_typed_session_release_op(&priv->sync.session);
  return res;
}

/* =========================================================================
 * Circular-Ring RX Extraction (Unlocked Cache Sync, Scan & Copy)
 * =========================================================================
 */

static inline void uart_save_wait_pred_locked(const os_uart_port *port,
                                              const uart_sync_priv *priv,
                                              uart_rx_wait_pred *pred)
{
  pred->wait_unread =
    priv->rx_state == (uint8_t)UART_RX_ACTIVE ? port->rx_unread_bytes : 0u;
  pred->wait_seq = port->rx_overrun_seq;
  pred->wait_flags = port->rx_pending_flags;
  pred->wait_rx_state = priv->rx_state;
}

static bool uart_try_report_empty_drop_locked(os_uart_port *port,
                                              const uart_sync_priv *priv,
                                              os_uart_rx_info *out)
{
  if (!priv->discard_until_delim &&
      (port->rx_pending_flags & OS_UART_RX_DROPPED) != 0u &&
      port->rx_pending_dropped > 0u)
    {
      uart_deliver_rx_locked(port, out, 0u, 0u, 0u, 0u);
      return true;
    }
  return false;
}

/* Re-acquires session.lock and verifies neither abort nor ring overrun ran.
 * Returns 0 with lock held on match, or -1 (cancelled) / 2 (retry) unlocked.
 */
static int uart_rx_relock_check_seq(os_uart_port *port, uint32_t seq,
                                    uint32_t overrun_seq, irqstate_t *out_flags)
{
  uart_sync_priv *priv = uart_port_priv(port);
  irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);

  if (os_typed_session_is_aborted_locked(&priv->sync.session, seq))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return -1;
    }
  uart_sync_dma_rx_locked(port, NULL, NULL);
  if (port->rx_overrun_seq != overrun_seq)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return 2;
    }
  *out_flags = flags;
  return 0;
}

static int uart_extract_rx_delimited(os_uart_port *port, uint32_t seq,
                                     const uart_rx_snapshot *snap,
                                     uint8_t *buf, uint32_t cap,
                                     os_uart_rx_info *out,
                                     uart_rx_wait_pred *pred)
{
  uart_sync_priv *priv = uart_port_priv(port);
  uint32_t eff_max =
    (snap->max_pkt > 0u && snap->max_pkt < cap) ? snap->max_pkt : cap;
  uint32_t off = 0u;
  uint32_t rem = snap->unread;
  bool discard = snap->discard_mode;
  uint8_t prev_cr = snap->prev_cr;
  uint32_t xdrop = 0u;
  uint32_t xflags = 0u;
  uint32_t deliv_len = 0u;
  irqstate_t flags;
  int rc;

  uart_invalidate_rx_ring(snap->ring, snap->ring_bytes,
                          snap->read_idx, snap->unread, snap->use_dma);

  while (rem > 0u)
    {
      uint32_t start = uart_ring_add(snap->read_idx, off, snap->ring_bytes);
      uint32_t pkt_len = 0u;
      uint8_t scan_cr = discard ? prev_cr : 0u;
      bool found = uart_find_delimiter_ring(snap->ring, snap->ring_bytes,
                                            start, rem, snap->delim,
                                            snap->data_mask, &scan_cr,
                                            &pkt_len);
      uint32_t drop_n = 0u;

      if (found && !discard && pkt_len <= eff_max)
        {
          deliv_len = pkt_len;
          break;
        }
      if (found)
        {
          drop_n = pkt_len;
          discard = false;
          prev_cr = 0u;
        }
      else if (discard || rem > eff_max || rem >= snap->ring_bytes)
        {
          drop_n = rem;
          discard = true;
          prev_cr = scan_cr;
        }
      else
        {
          break;
        }

      off += drop_n;
      rem -= drop_n;
      xdrop = os_typed_sat_add_u32(xdrop, drop_n);
      xflags |= OS_UART_RX_DROPPED;
    }

  if (deliv_len > 0u)
    {
      uint32_t cstart = uart_ring_add(snap->read_idx, off, snap->ring_bytes);
      uart_copy_circular_unlocked(snap->ring, snap->ring_bytes, cstart,
                                  buf, deliv_len, snap->data_mask);
    }

  rc = uart_rx_relock_check_seq(port, seq, snap->overrun_seq, &flags);
  if (rc != 0) return rc;

  if (deliv_len > 0u)
    {
      uart_advance_ring_locked(port, off + deliv_len);
      priv->discard_until_delim = false;
      priv->prev_delim_cr = 0u;
      uart_deliver_rx_locked(port, out, deliv_len,
                             xflags | OS_UART_RX_PACKET, xdrop, 0u);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return 1;
    }

  if (off > 0u)
    {
      uart_advance_ring_locked(port, off);
      priv->discard_until_delim = discard;
      priv->prev_delim_cr = prev_cr;
      uart_record_rx_drop_locked(port, xdrop);
      port->rx_pending_flags |= xflags;
      if (port->rx_unread_bytes > rem)
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          return 2;
        }
      if (port->rx_unread_bytes == 0u &&
          uart_try_report_empty_drop_locked(port, priv, out))
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          return 1;
        }
    }

  uart_save_wait_pred_locked(port, priv, pred);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return 0;
}

/* Returns: 1 = delivered, 0 = need more, -1 = cancelled, -2 = unsupported. */
static int uart_try_extract_rx_pass(os_uart_port *port, uint32_t seq,
                                    uint8_t *buf, uint32_t cap,
                                    os_uart_rx_info *out,
                                    uart_rx_wait_pred *pred)
{
  uart_sync_priv *priv = uart_port_priv(port);
  uint32_t attempt;

  for (attempt = 0u; attempt < 8u; attempt++)
    {
      uart_rx_snapshot snap;
      irqstate_t flags;
      int rc;

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (os_typed_session_is_aborted_locked(&priv->sync.session, seq))
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          return -1;
        }
      if (priv->rx_state == (uint8_t)UART_RX_OFF ||
          port->config.rx_ring == NULL || port->config.rx_ring_bytes == 0u)
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          return -2;
        }
      if (priv->rx_state != (uint8_t)UART_RX_ACTIVE)
        {
          uart_save_wait_pred_locked(port, priv, pred);
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          return 0;
        }

      uart_sync_dma_rx_locked(port, NULL, NULL);
      if (port->rx_unread_bytes == 0u)
        {
          bool got_drop = port->config.rx_mode == OS_UART_RX_DELIMITED &&
                          uart_try_report_empty_drop_locked(port, priv, out);
          if (!got_drop) uart_save_wait_pred_locked(port, priv, pred);
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          return got_drop ? 1 : 0;
        }
      uart_capture_rx_snapshot_locked(port, priv, &snap);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      if (snap.rx_mode == OS_UART_RX_RAW)
        {
          uint32_t n = snap.unread < cap ? snap.unread : cap;
          uart_invalidate_rx_ring(snap.ring, snap.ring_bytes,
                                  snap.read_idx, n, snap.use_dma);
          uart_copy_circular_unlocked(snap.ring, snap.ring_bytes,
                                      snap.read_idx, buf, n, snap.data_mask);
          rc = uart_rx_relock_check_seq(port, seq, snap.overrun_seq, &flags);
          if (rc == 0)
            {
              uart_advance_ring_locked(port, n);
              uart_deliver_rx_locked(port, out, n, 0u, 0u, 0u);
              spin_unlock_irqrestore(&priv->sync.session.lock, flags);
              return 1;
            }
        }
      else
        {
          rc = uart_extract_rx_delimited(port, seq, &snap, buf, cap, out, pred);
        }
      if (rc != 2) return rc;
    }

  pred->wait_unread = 0u;
  pred->wait_seq = 0u;
  pred->wait_flags = 0u;
  pred->wait_rx_state = (uint8_t)UART_RX_OFF;
  return 0;
}

static bool uart_rx_ring_wait_busy_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  const uart_rx_wait_pred *p = (const uart_rx_wait_pred *)(uintptr_t)arg;
  uart_sync_priv *priv = OS_CONTAINER_OF(q, uart_sync_priv, rx_waiters);

  if (os_typed_session_is_aborted_locked(&priv->sync.session,
                                         p->start_abort_seq) ||
      priv->rx_state == (uint8_t)UART_RX_OFF)
    {
      return false;
    }
  uart_sync_dma_rx_locked(p->port, NULL, NULL);
  return priv->rx_state == p->wait_rx_state &&
         p->port->rx_unread_bytes == p->wait_unread &&
         p->port->rx_overrun_seq == p->wait_seq &&
         p->port->rx_pending_flags == p->wait_flags;
}

/* =========================================================================
 * Poll-Mode RX Engine (Raw & Delimited)
 * =========================================================================
 */

static bool uart_rx_reconfig_busy_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  uart_sync_priv *priv = OS_CONTAINER_OF(q, uart_sync_priv, rx_waiters);
  return priv->rx_state == (uint8_t)UART_RX_RECONFIGURING &&
         !os_typed_session_is_aborted_locked(&priv->sync.session, (uint32_t)arg);
}

static os_result uart_poll_fail_res_locked(const os_typed_session *s,
                                           uint32_t seq, os_result res)
{
  if (os_typed_session_is_aborted_locked(s, seq)) return uart_res(OS_CANCELLED);
  return res.code == OS_OK ? uart_res(OS_TIMEOUT) : res;
}

static os_result uart_poll_read_raw(os_uart_port *port, uint32_t seq,
                                    uint8_t data_mask, uint8_t *buf,
                                    uint32_t cap, os_deadline deadline,
                                    os_uart_rx_info *out)
{
  uart_sync_priv *priv = uart_port_priv(port);
  os_uart_rx_info pi;
  uint32_t err_inc;
  uint32_t ev = 0u;
  uint32_t i;
  irqstate_t flags;
  os_result res;

  memset(&pi, 0, sizeof(pi));
  res = os_typed_norm_res(
    port->hw->ops->rx_poll(port->hw, buf, cap, deadline,
                           &port->rx_poll_abort, &pi), OS_DOMAIN_UART);
  if (pi.bytes_read > cap) pi.bytes_read = cap;
  if (res.code == OS_OK && pi.bytes_read > 0u && data_mask != 0xFFu)
    {
      for (i = 0u; i < pi.bytes_read; i++) buf[i] &= data_mask;
    }

  err_inc = (pi.flags & OS_UART_RX_ERROR) != 0u ? 1u : 0u;
  if (err_inc > 0u || pi.dropped_bytes > 0u) ev |= OS_UART_EV_ERROR;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (res.code == OS_OK && pi.bytes_read > 0u)
    {
      uart_deliver_rx_locked(port, out, pi.bytes_read, pi.flags,
                             pi.dropped_bytes, err_inc);
      ev |= OS_UART_EV_RX_READY;
    }
  else
    {
      uint32_t total_drop = os_typed_sat_add_u32(pi.dropped_bytes, pi.bytes_read);
      res = uart_poll_fail_res_locked(&priv->sync.session, seq, res);
      port->error_count = os_typed_sat_add_u32(port->error_count, err_inc);
      if (err_inc > 0u) port->rx_pending_flags |= OS_UART_RX_ERROR;
      if (pi.bytes_read > 0u) ev |= OS_UART_EV_ERROR;
      if (total_drop > 0u || (pi.flags & OS_UART_RX_DROPPED) != 0u)
        {
          uart_record_rx_drop_locked(port, total_drop);
          port->rx_pending_flags |= OS_UART_RX_DROPPED;
        }
    }
  uart_unlock_post_and_notify(port, flags, NULL, ev);
  return res;
}

static os_result uart_poll_read_delimited(os_uart_port *port, uint32_t seq,
                                          const uart_rx_snapshot *snap,
                                          uint8_t *buf, uint32_t cap,
                                          os_deadline deadline,
                                          os_uart_rx_info *out)
{
  uart_sync_priv *priv = uart_port_priv(port);
  uint32_t eff_max =
    (snap->max_pkt > 0u && snap->max_pkt < cap) ? snap->max_pkt : cap;
  bool discard = snap->discard_mode;
  uint8_t prev_cr = snap->prev_cr;
  uint32_t pkt_len = 0u;
  uint32_t disc_bytes = 0u;
  uint32_t xdrop = 0u;
  uint32_t xflags = 0u;
  uint32_t saw_err = 0u;
  irqstate_t flags;

  for (; ; )
    {
      bool can_report_drop =
        pkt_len == 0u && !discard &&
        (xdrop > 0u ||
         (snap->pending_dropped > 0u &&
          (snap->pending_flags & OS_UART_RX_DROPPED) != 0u));
      os_uart_rx_info bi;
      uint8_t raw_b = 0u;
      uint8_t b;
      os_result res;

      memset(&bi, 0, sizeof(bi));
      res = os_typed_norm_res(
        port->hw->ops->rx_poll(port->hw, &raw_b, 1u,
                               can_report_drop ? OS_DEADLINE_IMMEDIATE : deadline,
                               &port->rx_poll_abort, &bi), OS_DOMAIN_UART);
      if ((bi.flags & OS_UART_RX_ERROR) != 0u)
        {
          saw_err = os_typed_sat_add_u32(saw_err, 1u);
          xflags |= OS_UART_RX_ERROR;
        }
      if (bi.dropped_bytes > 0u)
        {
          xdrop = os_typed_sat_add_u32(xdrop, bi.dropped_bytes);
          xflags |= OS_UART_RX_DROPPED;
        }

      if (res.code != OS_OK || bi.bytes_read == 0u)
        {
          uint32_t ev = 0u;
          flags = spin_lock_irqsave(&priv->sync.session.lock);
          if (can_report_drop && res.code == OS_TIMEOUT)
            {
              priv->discard_until_delim = false;
              priv->prev_delim_cr = 0u;
              uart_deliver_rx_locked(port, out, 0u,
                                     xflags | OS_UART_RX_DROPPED, xdrop,
                                     saw_err);
              if (saw_err > 0u || out->dropped_bytes > 0u) ev = OS_UART_EV_ERROR;
              uart_unlock_post_and_notify(port, flags, NULL, ev);
              return OS_RESULT_OK;
            }

          res = uart_poll_fail_res_locked(&priv->sync.session, seq, res);
          priv->discard_until_delim = discard;
          priv->prev_delim_cr = discard ? prev_cr : 0u;
          port->error_count = os_typed_sat_add_u32(port->error_count, saw_err);
          xdrop = os_typed_sat_add_u32(
            xdrop, os_typed_sat_add_u32(disc_bytes, pkt_len));
          if (xdrop > 0u)
            {
              uart_record_rx_drop_locked(port, xdrop);
              ev |= OS_UART_EV_ERROR;
            }
          if (saw_err > 0u)
            {
              port->rx_pending_flags |= OS_UART_RX_ERROR;
              ev |= OS_UART_EV_ERROR;
            }
          uart_unlock_post_and_notify(port, flags, NULL, ev);
          return res;
        }

      b = (uint8_t)(raw_b & snap->data_mask);
      if (discard)
        {
          disc_bytes = os_typed_sat_add_u32(disc_bytes, 1u);
          if (uart_delim_feed_byte(snap->delim, b, &prev_cr))
            {
              xdrop = os_typed_sat_add_u32(xdrop, disc_bytes);
              disc_bytes = 0u;
              xflags |= OS_UART_RX_DROPPED;
              discard = false;
              prev_cr = 0u;
            }
          continue;
        }

      if (pkt_len == 0u) prev_cr = 0u;
      if (pkt_len < eff_max)
        {
          buf[pkt_len++] = b;
          if (uart_delim_feed_byte(snap->delim, b, &prev_cr))
            {
              uint32_t ev = OS_UART_EV_RX_READY;
              flags = spin_lock_irqsave(&priv->sync.session.lock);
              priv->discard_until_delim = false;
              priv->prev_delim_cr = 0u;
              uart_deliver_rx_locked(port, out, pkt_len,
                                     xflags | OS_UART_RX_PACKET, xdrop, saw_err);
              if (saw_err > 0u || out->dropped_bytes > 0u) ev |= OS_UART_EV_ERROR;
              uart_unlock_post_and_notify(port, flags, NULL, ev);
              return OS_RESULT_OK;
            }
        }
      else
        {
          uint32_t over = pkt_len + 1u;
          pkt_len = 0u;
          if (uart_delim_feed_byte(snap->delim, b, &prev_cr))
            {
              xdrop = os_typed_sat_add_u32(xdrop, over);
              xflags |= OS_UART_RX_DROPPED;
              discard = false;
              prev_cr = 0u;
            }
          else
            {
              discard = true;
              disc_bytes = over;
            }
        }
    }
}

static os_result uart_poll_read_session(os_uart_port *port, uint32_t seq,
                                        uint8_t *buf, uint32_t cap,
                                        os_deadline deadline,
                                        os_uart_rx_info *out)
{
  uart_sync_priv *priv = uart_port_priv(port);
  uart_rx_snapshot snap;
  irqstate_t flags;
  os_result res;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  res = os_typed_wq_wait_deadline_locked(&priv->rx_waiters,
                                         &priv->sync.session.lock, &flags, 0u,
                                         uart_rx_reconfig_busy_locked,
                                         (uintptr_t)seq, deadline,
                                         OS_DOMAIN_UART);
  if (os_typed_session_is_aborted_locked(&priv->sync.session, seq))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return uart_res(OS_CANCELLED);
    }
  if (res.code != OS_OK)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return res;
    }

  __atomic_store_n(&port->rx_poll_abort, false, __ATOMIC_RELEASE);
  uart_capture_rx_snapshot_locked(port, priv, &snap);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  return snap.rx_mode == OS_UART_RX_RAW
           ? uart_poll_read_raw(port, seq, snap.data_mask, buf, cap, deadline,
                                out)
           : uart_poll_read_delimited(port, seq, &snap, buf, cap, deadline, out);
}

os_result os_uart_read(os_uart uart, uint8_t *buf, uint32_t cap,
                       os_deadline deadline, os_uart_rx_info *out)
{
  os_uart_port *port = NULL;
  uart_sync_priv *priv;
  os_uart_rx_info local_info;
  uart_rx_wait_pred pred;
  uint32_t seq = 0u;
  bool use_poll_rx;
  irqstate_t flags;
  os_result res = OS_RESULT_OK;

  memset(&local_info, 0, sizeof(local_info));
  if (out != NULL) *out = local_info;
  if (os_typed_in_bad_thread_context()) return uart_res(OS_INVALID_CONTEXT);
  if (buf == NULL || cap == 0u || out == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(uart_acquire_op(uart, false, false, &port, &seq));
  priv = uart_port_priv(port);

  res = os_dma_check_cpu_access((uintptr_t)buf, (size_t)cap,
                                OS_MEMORY_ACCESS_WRITE);
  if (res.code != OS_OK) goto out_op;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  use_poll_rx = (port->config.dma.rx_mode == OS_TRANSPORT_POLL);
  if (os_typed_session_is_closing_locked(&priv->sync.session))
    {
      res = uart_res(OS_CANCELLED);
      goto out_unlock;
    }
  if (port->config.rx_mode == OS_UART_RX_DISABLED ||
      (use_poll_rx ? (port->hw == NULL || port->hw->ops == NULL ||
                      port->hw->ops->rx_poll == NULL)
                   : (priv->rx_state == (uint8_t)UART_RX_OFF ||
                      port->config.rx_ring == NULL ||
                      port->config.rx_ring_bytes == 0u)))
    {
      res = uart_res(OS_UNSUPPORTED);
      goto out_unlock;
    }
  if (priv->reader_busy)
    {
      res = uart_res(OS_BUSY);
      goto out_unlock;
    }

  seq = priv->sync.session.abort_seq;
  priv->reader_busy = true;
  if (use_poll_rx)
    {
      __atomic_store_n(&port->rx_poll_abort, false, __ATOMIC_RELEASE);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (use_poll_rx)
    {
      res = uart_poll_read_session(port, seq, buf, cap, deadline, &local_info);
      if (res.code == OS_OK) *out = local_info;
      goto out_reader;
    }

  pred.port = port;
  pred.start_abort_seq = seq;
  for (; ; )
    {
      int rc = uart_try_extract_rx_pass(port, seq, buf, cap, &local_info, &pred);
      if (rc != 0)
        {
          if (rc > 0)
            {
              *out = local_info;
              res = OS_RESULT_OK;
            }
          else
            {
              res = uart_res(rc == -1 ? OS_CANCELLED : OS_UNSUPPORTED);
            }
          break;
        }
      if (deadline.monotonic_ns == 0u)
        {
          res = uart_res(OS_TIMEOUT);
          break;
        }

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      res = os_typed_wq_wait_deadline_locked(&priv->rx_waiters,
                                             &priv->sync.session.lock, &flags,
                                             0u, uart_rx_ring_wait_busy_locked,
                                             (uintptr_t)&pred, deadline,
                                             OS_DOMAIN_UART);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      if (res.code != OS_OK)
        {
          rc = uart_try_extract_rx_pass(port, seq, buf, cap, &local_info, &pred);
          if (rc > 0)
            {
              *out = local_info;
              res = OS_RESULT_OK;
            }
          else if (rc < 0)
            {
              res = uart_res(rc == -1 ? OS_CANCELLED : OS_UNSUPPORTED);
            }
          break;
        }
    }

out_reader:
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  priv->reader_busy = false;
out_unlock:
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
out_op:
  os_typed_session_release_op(&priv->sync.session);
  return res;
}

/* =========================================================================
 * Internal Seam for uart_console.c
 * =========================================================================
 */

static bool uart_poll_sleep_busy_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  uart_sync_priv *priv = OS_CONTAINER_OF(q, uart_sync_priv, rx_waiters);
  return !os_typed_session_is_aborted_locked(&priv->sync.session, (uint32_t)arg);
}

os_result os_uart_internal_query_rx_mode(os_uart uart, os_uart_rx_mode *mode,
                                         os_transport_mode *transport,
                                         uint32_t *out_abort_seq)
{
  os_uart_port *port = NULL;
  uart_sync_priv *priv;
  irqstate_t flags;

  OS_TRY(uart_acquire_op(uart, false, false, &port, out_abort_seq));
  priv = uart_port_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  *mode = port->config.rx_mode;
  *transport = port->config.dma.rx_mode;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  os_typed_session_release_op(&priv->sync.session);
  return OS_RESULT_OK;
}

os_result os_uart_internal_poll_sleep(os_uart uart, uint32_t start_abort_seq,
                                      os_deadline deadline)
{
  os_uart_port *port = NULL;
  uart_sync_priv *priv;
  os_deadline slice;
  uint64_t now;
  uint64_t target;
  bool aborted;
  irqstate_t flags;
  os_result res;

  OS_TRY(uart_acquire_op(uart, false, true, &port, NULL));
  priv = uart_port_priv(port);
  now = os_typed_now_ns();
  target = now <= UINT64_MAX - UART_POLL_SLICE_NS
             ? (now + UART_POLL_SLICE_NS) : UINT64_MAX;
  slice.monotonic_ns =
    (deadline.monotonic_ns == UINT64_MAX || target < deadline.monotonic_ns)
      ? target : deadline.monotonic_ns;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  res = os_typed_wq_wait_deadline_locked(&priv->rx_waiters,
                                         &priv->sync.session.lock, &flags, 0u,
                                         uart_poll_sleep_busy_locked,
                                         (uintptr_t)start_abort_seq, slice,
                                         OS_DOMAIN_UART);
  aborted = os_typed_session_is_aborted_locked(&priv->sync.session,
                                               start_abort_seq);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (aborted)
    {
      res = uart_res(OS_CANCELLED);
    }
  else if (res.code == OS_NO_MEMORY)
    {
      os_typed_force_wait_backoff();
      res = uart_res(OS_TIMEOUT);
    }
  os_typed_session_release_op(&priv->sync.session);
  return res;
}

os_result os_uart_internal_set_console_rx_listener(
  os_uart uart, os_console_rx_listener *listener,
  void (*on_uart_event)(os_uart_listener *self, uint32_t events))
{
  os_uart_listener tmp;

  if (os_typed_in_bad_thread_context()) return uart_res(OS_INVALID_CONTEXT);
  if (listener != NULL &&
      (listener->on_rx_ready == NULL || on_uart_event == NULL))
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }
  tmp.on_event = on_uart_event;
  return uart_set_listener_common(
    uart, listener != NULL ? &tmp : NULL,
    listener != NULL ? (uint32_t)(OS_UART_EV_RX_READY | OS_UART_EV_ERROR) : 0u,
    true, listener);
}
