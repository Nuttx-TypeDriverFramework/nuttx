#include <nuttx/config.h>
#include <nuttx/compiler.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/platform/platform_internal.h>
#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/backend/uart_storage.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/uart.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Lock hierarchy (strictly monotone across all UART paths):
 *   priv->cfg_gate (os_typed_fifo_gate, thread context only)
 *     < priv->tx_gate (os_typed_fifo_gate, thread context only)
 *       < g_uart_registry.lock (spinlock_t)
 *         < priv->sync.session.lock (spinlock_t)
 *
 * Listener updates serialize exclusively via priv->listener_slot (never hold
 * cfg_gate or tx_gate, zero hardware calls).
 */

typedef enum uart_rx_state
{
  UART_RX_OFF           = 0u, /* Disabled, poll-mode idle, or stopped */
  UART_RX_RECONFIGURING = 1u, /* Stopped during os_uart_configure */
  UART_RX_STARTING      = 2u, /* Executing rx_start_{irq,dma}; early ISRs ok */
  UART_RX_ACTIVE        = 3u  /* Background circular IRQ/DMA ring active */
} uart_rx_state;

typedef enum uart_tx_state
{
  UART_TX_IDLE  = 0u, /* No asynchronous step in flight */
  UART_TX_ARMED = 1u, /* DMA or IRQ step launched, awaiting ISR */
  UART_TX_DONE  = 2u, /* ISR reported step completion */
  UART_TX_ERROR = 3u  /* ISR reported step error (tx_step_err_sent valid) */
} uart_tx_state;

typedef struct uart_sync_priv
{
  os_typed_dev_sync      sync;
  os_typed_listener_slot listener_slot;
  os_typed_fifo_gate     tx_gate;
  os_typed_fifo_gate     cfg_gate;
  os_typed_wait_queue    rx_waiters;
  os_typed_wait_queue    tx_waiters;
  uint32_t               tx_step_err_sent;
  uint32_t               rx_ring_reset_seq;
  uint32_t               delim_scan_unread;
  uint8_t                rx_state;
  uint8_t                tx_state;
  uint8_t                prev_delim_cr;
  uint8_t                delim_scan_prev_cr;
  bool                   delim_found;
  bool                   rx_use_dma;
  bool                   tx_use_dma;
  bool                   reader_busy;
  bool                   discard_until_delim;
  bool                   rx_err_ev_pending;
} uart_sync_priv;

_Static_assert(offsetof(uart_sync_priv, sync) == 0u,
               "uart_sync_priv.sync must be first member");
_Static_assert(sizeof(uart_sync_priv) <=
                 sizeof(((struct os_uart_port *)0)->sync_storage),
               "os_uart_port.sync_storage too small for uart_sync_priv");
_Static_assert(_Alignof(uart_sync_priv) <= _Alignof(uint64_t),
               "os_uart_port.sync_storage alignment mismatch");

static inline os_result uart_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_UART, 0u, 0u);
}

static inline uart_sync_priv *uart_port_priv(os_uart_port *port)
{
  return (uart_sync_priv *)(uintptr_t)port->sync_storage;
}

static inline const uart_sync_priv *uart_port_priv_const(
  const os_uart_port *port)
{
  return (const uart_sync_priv *)(uintptr_t)port->sync_storage;
}

static inline os_uart_port *uart_port_from_sync(os_typed_dev_sync *sync)
{
  uart_sync_priv *priv = OS_CONTAINER_OF(sync, uart_sync_priv, sync);
  return (os_uart_port *)(uintptr_t)(
    (uintptr_t)priv - offsetof(struct os_uart_port, sync_storage));
}

static inline bool uart_port_is_ready_acq(const os_uart_port *port)
{
  return port != NULL &&
         os_typed_dev_is_ready_acq(&uart_port_priv_const(port)->sync.slot_state);
}

static inline uint32_t uart_take_rx_err_ev_locked(uart_sync_priv *priv)
{
  if (priv->rx_err_ev_pending)
    {
      priv->rx_err_ev_pending = false;
      return OS_UART_EV_ERROR;
    }
  return 0u;
}

#define UART_GATE_CLOSE_ONLY      ((uintptr_t)0u)
#define UART_GATE_ABORTABLE       ((uintptr_t)1u)
#define UART_CPU_RING_CHUNK_BYTES 128u

typedef struct uart_rx_snapshot
{
  const uint8_t    *ring;
  uint32_t          ring_bytes;
  uint32_t          read_idx;
  uint32_t          unread;
  uint32_t          overrun_seq;
  uint32_t          reset_seq;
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
  uint32_t      wait_reset_seq;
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

static inline void uart_set_poll_abort(os_uart_port *p, bool tx, bool rx)
{
  __atomic_store_n(&p->tx_poll_abort, tx, __ATOMIC_RELEASE);
  __atomic_store_n(&p->rx_poll_abort, rx, __ATOMIC_RELEASE);
}

static inline void uart_invalidate_rx_ring(const uint8_t *ring, uint32_t bytes,
                                           uint32_t idx, uint32_t len,
                                           bool use_dma)
{
#ifdef CONFIG_OS_DMA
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

  if (!uart_port_is_ready_acq(port))
    {
      return false;
    }
  priv = uart_port_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state) ||
      !(require_active_only
          ? os_typed_session_accepts_user_io_locked(&priv->sync.session)
          : os_typed_session_tracks_hw_locked(&priv->sync.session)) ||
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
               : os_typed_session_is_teardown_locked(&priv->sync.session);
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
  return os_typed_session_is_teardown_locked(&priv->sync.session)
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

typedef struct uart_listener_ctx
{
  os_typed_cb_ctx   base;
  os_uart_listener *listener;
  uint32_t          event_mask;
} uart_listener_ctx;

static os_typed_listener_slot *uart_get_listener_slot(os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, uart_sync_priv, sync)->listener_slot;
}

static void uart_detach_listener_locked(os_typed_dev_sync *sync)
{
  os_uart_port *port = uart_port_from_sync(sync);

  port->listener = NULL;
  port->listener_mask = 0u;
}

static void uart_install_listener_locked(os_typed_dev_sync *sync,
                                         os_typed_cb_ctx *base)
{
  const uart_listener_ctx *ctx = OS_CONTAINER_OF(base, uart_listener_ctx, base);
  os_uart_port *port = uart_port_from_sync(sync);

  port->listener = ctx->listener;
  port->listener_mask = ctx->event_mask;
}

static const os_typed_listener_update_ops g_uart_listener_ops =
{
  .get_slot             = uart_get_listener_slot,
  .check_locked         = NULL,
  .detach_locked        = uart_detach_listener_locked,
  .install_locked       = uart_install_listener_locked,
  .post_change_unlocked = NULL
};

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
          OS_TYPED_LISTENER_SNAPSHOT(cb, fn, port->listener, on_event);
        }
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(ready);
  if (fn != NULL)
    {
      fn(cb, matched);
      os_typed_session_leave_listener(&priv->sync.session, &priv->listener_slot);
    }
}

static inline void uart_unlock_with_pending_err(os_uart_port *port,
                                                irqstate_t flags)
{
  uart_sync_priv *priv = uart_port_priv(port);
  uint32_t ev = uart_take_rx_err_ev_locked(priv);

  if (ev != 0u)
    {
      uart_unlock_post_and_notify(port, flags, NULL, ev);
    }
  else
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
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
#ifdef CONFIG_OS_DMA
  if (mode == OS_TRANSPORT_DMA)  return ops->tx_dma != NULL && ops->tx_abort != NULL;
#endif
  return false;
}

static uint16_t uart_validate_config(const os_uart_family_config_t *fcfg,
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
      return OS_INVALID_ARGUMENT;
    }

#ifndef CONFIG_OS_DMA
  if (fcfg->dma.tx_mode == OS_TRANSPORT_DMA ||
      (fcfg->rx_mode != OS_UART_RX_DISABLED &&
       fcfg->dma.rx_mode == OS_TRANSPORT_DMA))
    {
      return OS_UNSUPPORTED;
    }
#endif

  if ((fcfg->dma.tx_mode != OS_TRANSPORT_POLL || has_tx) &&
      !uart_tx_ops_ready(ops, fcfg->dma.tx_mode))
    {
      return OS_INVALID_ARGUMENT;
    }

  if (fcfg->rx_mode == OS_UART_RX_DISABLED)
    {
      return (fcfg->rx_ring == NULL && fcfg->dma.rx_mode != OS_TRANSPORT_DMA)
               ? OS_OK
               : OS_INVALID_ARGUMENT;
    }

  if (fcfg->dma.rx_mode == OS_TRANSPORT_POLL)
    {
      if (fcfg->rx_ring != NULL || ops->rx_poll == NULL)
        {
          return OS_INVALID_ARGUMENT;
        }
    }
  else if (fcfg->dma.rx_mode == OS_TRANSPORT_IRQ)
    {
      if (fcfg->rx_ring == NULL || ops->rx_start_irq == NULL ||
          ops->rx_stop == NULL)
        {
          return OS_INVALID_ARGUMENT;
        }
    }
  else if (fcfg->rx_ring == NULL || ops->rx_start_dma == NULL ||
           ops->rx_write_index == NULL || ops->rx_stop == NULL)
    {
      return OS_INVALID_ARGUMENT;
    }

  if (fcfg->rx_mode == OS_UART_RX_DELIMITED &&
      fcfg->delimiter != OS_UART_DELIMITER_CR &&
      fcfg->delimiter != OS_UART_DELIMITER_LF &&
      fcfg->delimiter != OS_UART_DELIMITER_CRLF)
    {
      return OS_INVALID_ARGUMENT;
    }

  return OS_OK;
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

static inline void uart_set_rx_state_locked(uart_sync_priv *priv,
                                            uart_rx_state st)
{
  priv->rx_state = (uint8_t)st;
  if (st == UART_RX_RECONFIGURING || st == UART_RX_OFF)
    {
      priv->rx_ring_reset_seq++;
    }
}

static inline void uart_reset_delim_scan_locked(uart_sync_priv *priv)
{
  priv->delim_scan_unread = 0u;
  priv->delim_found = false;
  priv->delim_scan_prev_cr =
    priv->discard_until_delim ? priv->prev_delim_cr : 0u;
}

static void uart_reset_rx_ring_locked(os_uart_port *port, bool clear_pending)
{
  uart_sync_priv *priv = uart_port_priv(port);

  port->rx_read_idx = 0u;
  port->rx_write_idx = 0u;
  port->rx_prev_hw_idx = 0u;
  port->rx_unread_bytes = 0u;
  port->rx_overrun_seq++;
  priv->rx_ring_reset_seq++;
  if (clear_pending)
    {
      port->rx_pending_flags = 0u;
      port->rx_pending_dropped = 0u;
    }
  priv->discard_until_delim = false;
  priv->prev_delim_cr = 0u;
  uart_reset_delim_scan_locked(priv);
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

  priv->tx_step_err_sent = 0u;
  uart_set_rx_state_locked(priv, UART_RX_OFF);
  priv->tx_state = (uint8_t)UART_TX_IDLE;
  priv->rx_use_dma = false;
  priv->tx_use_dma = false;
  priv->reader_busy = false;
  priv->rx_err_ev_pending = false;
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
      uart_sync_priv *priv = uart_port_priv(port);
      uint32_t over = written > free_space ? (written - free_space) : 0u;
      uart_record_rx_drop_locked(port, os_typed_sat_add_u32(pre_drop, over));
      port->rx_unread_bytes = cap;
      port->rx_read_idx = port->rx_write_idx;
      port->rx_overrun_seq++;
      priv->prev_delim_cr = 0u;
      uart_reset_delim_scan_locked(priv);
      priv->rx_err_ev_pending = true;
      if (out_overflow != NULL)
        {
          *out_overflow = true;
        }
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
  snap->reset_seq = priv->rx_ring_reset_seq;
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

static bool uart_delimited_ready_cpu_locked(const os_uart_port *port,
                                            uart_sync_priv *priv)
{
  uint32_t unread = port->rx_unread_bytes;
  uint32_t cap = port->config.rx_ring_bytes;
  uint32_t max_pkt = port->config.max_packet_bytes;

  if (unread == 0u || port->config.rx_ring == NULL || cap == 0u)
    {
      return false;
    }
  if ((max_pkt > 0u && unread > max_pkt) ||
      unread >= cap ||
      priv->delim_found)
    {
      return true;
    }
  if (priv->delim_scan_unread < unread)
    {
      uint32_t start = uart_ring_add(port->rx_read_idx,
                                     priv->delim_scan_unread, cap);
      uint32_t delta = unread - priv->delim_scan_unread;
      uint8_t mask = (port->actual_line.data_bits == 7u) ? 0x7Fu : 0xFFu;
      uint8_t scan_cr = priv->delim_scan_prev_cr;
      bool found = uart_find_delimiter_ring(port->config.rx_ring, cap,
                                            start, delta,
                                            port->config.delimiter,
                                            mask, &scan_cr, NULL);
      priv->delim_scan_unread = unread;
      priv->delim_scan_prev_cr = scan_cr;
      if (found)
        {
          priv->delim_found = true;
          return true;
        }
    }
  return false;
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

  if (!os_typed_session_tracks_hw_locked(&priv->sync.session) ||
      !uart_rx_accepts_isr(priv->rx_state))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }
  ev |= uart_take_rx_err_ev_locked(priv);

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

  /* Delimited CPU-ring mode: advance incremental O(pushed len) scan under
   * session.lock without ever dropping the spinlock mid-ISR.
   */
  if (!priv->rx_use_dma)
    {
      if (uart_delimited_ready_cpu_locked(port, priv))
        {
          ev |= OS_UART_EV_RX_READY;
        }
      uart_unlock_post_and_notify(port, flags, ready, ev);
      return;
    }

  /* Delimited DMA mode + RX_READY listener: pin active_ops + generation across
   * the unlocked cache-invalidate and delimiter scan so close()/reset() cannot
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
      if (!os_typed_session_accepts_user_io_locked(&priv->sync.session) ||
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

static os_result uart_stop_and_shutdown_hw(os_uart_port *port, bool for_reset)
{
  uart_sync_priv *priv = uart_port_priv(port);
  os_uart_backend *hw;
  const os_device_desc *dev;
  bool run_hw;
  bool was_rx;
  bool was_tx;
  bool was_tx_dma;
  bool rx_stopped = false;
  os_result sres = OS_RESULT_OK;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  run_hw = !for_reset ||
           os_typed_session_state_locked(&priv->sync.session) !=
             OS_TYPED_SESS_CLOSED ||
           os_typed_sync_is_quarantined(&priv->sync);
  was_rx = uart_rx_accepts_isr(priv->rx_state);
  was_tx = (priv->tx_state != (uint8_t)UART_TX_IDLE);
  was_tx_dma = priv->tx_use_dma;
  if (for_reset)
    {
      port->listener = NULL;
      port->listener_mask = 0u;
    }
  hw = port->hw;
  dev = port->dev;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (!run_hw)
    {
      return OS_RESULT_OK;
    }

  if (dev != NULL && uart_needs_irq(port))
    {
      os_device_irq_disable(dev);
      (void)os_device_irq_synchronize_all(dev);
    }

  if (hw != NULL && hw->ops != NULL)
    {
      if (was_rx && hw->ops->rx_stop != NULL)
        {
          os_result rx_res = os_typed_norm_res(hw->ops->rx_stop(hw),
                                               OS_DOMAIN_UART);
          if (rx_res.code != OS_OK)
            {
              if (for_reset)
                {
                  os_typed_sync_set_quarantined(&priv->sync, true);
                }
              return rx_res;
            }
          rx_stopped = true;
        }
      if (was_tx && hw->ops->tx_abort != NULL)
        {
          (void)hw->ops->tx_abort(hw);
        }
      if (hw->ops->shutdown != NULL)
        {
          sres = os_typed_norm_res(hw->ops->shutdown(hw), OS_DOMAIN_UART);
        }
    }

  if (sres.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (was_rx && rx_stopped)
        {
          uart_set_rx_state_locked(priv, UART_RX_OFF);
          priv->rx_use_dma = false;
        }
      if (for_reset)
        {
          os_typed_sync_set_quarantined(&priv->sync, true);
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return sres;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  uart_set_rx_state_locked(priv, UART_RX_OFF);
  priv->tx_state = (uint8_t)UART_TX_IDLE;
  priv->rx_use_dma = false;
  priv->tx_use_dma = false;
  os_typed_sync_set_quarantined(&priv->sync, false);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

#ifdef CONFIG_OS_DMA
  if (was_tx && was_tx_dma)
    {
      os_dma_stream_close(&port->tx_stream);
    }
#else
  (void)was_tx_dma;
#endif

  if (dev != NULL)
    {
      os_device_dma_release(dev);
      os_device_clock_disable(dev);
    }

  return OS_RESULT_OK;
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
      uart_set_rx_state_locked(priv, UART_RX_OFF);
      priv->rx_use_dma = false;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return OS_RESULT_OK;
    }

  if (use_dma)
    {
#ifdef CONFIG_OS_DMA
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
  uart_set_rx_state_locked(priv, UART_RX_STARTING);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = os_typed_norm_res(
    use_dma ? ops->rx_start_dma(port->hw, bus_addr, port->config.rx_ring_bytes)
            : ops->rx_start_irq(port->hw), OS_DOMAIN_UART);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (res.code != OS_OK)
    {
      uart_set_rx_state_locked(priv, UART_RX_OFF);
      priv->rx_use_dma = false;
      port->rx_ring_bus_addr = 0u;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return res;
    }

  uart_set_rx_state_locked(priv, UART_RX_ACTIVE);
  if (use_dma)
    {
      uart_sync_dma_rx_locked(port, &new_data, &overflow);
    }
  if (new_data || overflow || priv->rx_err_ev_pending)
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
  uart_detach_listener_locked(sync);
  return uart_wake_waiters_locked(uart_port_priv(port), true);
}

static void uart_reset_pass1_drain(os_typed_dev_sync *sync)
{
  os_uart_port *port = uart_port_from_sync(sync);
  uart_sync_priv *priv = uart_port_priv(port);

  if (!os_typed_dev_is_ready_acq(&sync->slot_state))
    {
      return;
    }
  os_typed_reg_reset_pass1_drain(sync, &priv->listener_slot);
}

static void uart_reset_pass2(os_typed_dev_sync *sync)
{
  os_uart_port *port = uart_port_from_sync(sync);
  uart_sync_priv *priv = uart_port_priv(port);
  os_uart_backend *hw;

  if (!os_typed_dev_is_ready_acq(&sync->slot_state))
    {
      return;
    }
  os_typed_session_wait_quiesce_force(&priv->sync.session);
  hw = port->hw;
  (void)uart_stop_and_shutdown_hw(port, true);
  if (hw != NULL && !os_typed_sync_is_quarantined(sync))
    {
      __atomic_store_n(&hw->owner, NULL, __ATOMIC_RELEASE);
    }

  os_typed_reg_reset_pass2_destroy_listener(sync, &priv->listener_slot);
  uart_reset_session_state_locked(port);

  /* Preserve sync_storage (including hw_quarantined and spinlock). */
  memset(port, 0, offsetof(struct os_uart_port, sync_storage));
  os_typed_session_destroy(&priv->sync.session);
}

void os_uart_family_reset(void)
{
  os_typed_reg_reset_two_pass(&g_uart_registry, uart_reset_pass1_locked,
                              uart_reset_pass1_drain, uart_reset_pass2, NULL);
}

/* =========================================================================
 * Backend Registration & ISR Upcalls
 * =========================================================================
 */

typedef struct uart_reg_ctx
{
  os_typed_cb_ctx                base;
  const os_device_desc          *dev;
  os_uart_backend               *hw;
  const os_uart_family_config_t *fcfg;
} uart_reg_ctx;

static os_result uart_reg_init_inplace(os_typed_dev_sync *s,
                                       os_typed_cb_ctx *ctx)
{
  uart_sync_priv *priv = OS_CONTAINER_OF(s, uart_sync_priv, sync);

  (void)ctx;
  return os_typed_listener_slot_init(&priv->listener_slot);
}

static void uart_reg_destroy_inplace(os_typed_dev_sync *s,
                                     os_typed_cb_ctx *ctx)
{
  uart_sync_priv *priv = OS_CONTAINER_OF(s, uart_sync_priv, sync);

  (void)ctx;
  os_typed_listener_slot_destroy(&priv->listener_slot);
}

static bool uart_reg_is_busy_locked(const os_typed_dev_sync *s,
                                    const os_typed_cb_ctx *ctx)
{
  const uart_sync_priv *priv = OS_CONTAINER_OF(s, uart_sync_priv, sync);

  (void)ctx;
  return os_typed_listener_slot_is_busy_locked(&priv->listener_slot);
}

static os_result uart_reg_apply_locked(os_typed_dev_sync *s,
                                       os_typed_cb_ctx *base,
                                       bool is_rereg)
{
  const uart_reg_ctx *ctx = OS_CONTAINER_OF(base, uart_reg_ctx, base);
  os_uart_port *port = uart_port_from_sync(s);
  os_uart_port *cur_owner;

  cur_owner = __atomic_load_n(&ctx->hw->owner, __ATOMIC_ACQUIRE);
  if (cur_owner != NULL && cur_owner != port)
    {
      return uart_res(OS_BUSY);
    }

  if (is_rereg)
    {
      if (port->hw != NULL && port->hw != ctx->hw)
        {
          __atomic_store_n(&port->hw->owner, NULL, __ATOMIC_RELEASE);
        }
    }
  else
    {
      memset(port, 0, offsetof(struct os_uart_port, sync_storage));
    }

  port->dev = ctx->dev;
  port->hw = ctx->hw;
  port->config = *ctx->fcfg;
  port->actual_line = ctx->fcfg->initial_line;
  uart_reset_session_state_locked(port);
  __atomic_store_n(&ctx->hw->owner, port, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static const os_typed_reg_ops g_uart_reg_ops =
{
  .init_inplace    = uart_reg_init_inplace,
  .destroy_inplace = uart_reg_destroy_inplace,
  .is_busy_locked  = uart_reg_is_busy_locked,
  .apply_locked    = uart_reg_apply_locked
};

os_result os_uart_register_device(const os_device_desc *dev,
                                  os_uart_backend *hw)
{
  const os_uart_family_config_t *fcfg;
  const os_uart_backend_ops *ops;
  os_uart_port *port;
  uart_sync_priv *priv;
  uart_reg_ctx ctx;
  uint16_t cfg_code;

  if (os_typed_in_bad_thread_context())
    {
      return uart_res(OS_INVALID_CONTEXT);
    }
  if (dev == NULL || hw == NULL || hw->ops == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(os_typed_validate_reg_dev(dev, OS_FAMILY_UART, OS_DOMAIN_UART));

  ops = hw->ops;
  if (ops->configure == NULL || ops->shutdown == NULL ||
      (ops->tx_poll == NULL && ops->tx_irq == NULL && ops->tx_dma == NULL &&
       ops->rx_poll == NULL && ops->rx_start_irq == NULL &&
       ops->rx_start_dma == NULL))
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_uart_family_config_t *)(uintptr_t)dev->family_config;
  cfg_code = uart_validate_config(fcfg, ops);
  if (cfg_code != OS_OK)
    {
      return uart_res(cfg_code);
    }

  port = &((os_uart_dev *)(uintptr_t)dev->runtime)->port;
  priv = uart_port_priv(port);

  ctx.base._tag = 0u;
  ctx.dev = dev;
  ctx.hw = hw;
  ctx.fcfg = fcfg;
  return os_typed_reg_register_or_update(&g_uart_registry, &priv->sync,
                                         OS_DOMAIN_UART, &g_uart_reg_ops,
                                         &ctx.base);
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
  bool irq_enabled = false;
  bool rx_stopped = true;
  irqstate_t flags;
  os_result res;
  os_result sres;

  OS_TRY(os_typed_open_device_checked(dev, OS_FAMILY_UART, OS_DOMAIN_UART,
                                      out != NULL ? &out->v : NULL));

  port = &((os_uart_dev *)(uintptr_t)dev->runtime)->port;
  priv = uart_port_priv(port);
  if (!uart_port_is_ready_acq(port))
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
  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state) ||
      port->hw == NULL || port->hw->ops == NULL)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_session_abort_open(&priv->sync.session);
      return uart_res(OS_UNAVAILABLE);
    }
  uart_reset_session_state_locked(port);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = os_typed_norm_res(os_device_clock_enable(dev), OS_DOMAIN_UART);
  if (res.code != OS_OK)
    {
      goto fail_state;
    }
  res = os_typed_norm_res(os_device_dma_reserve(dev), OS_DOMAIN_UART);
  if (res.code != OS_OK)
    {
      goto fail_clock;
    }

  actual = port->config.initial_line;
  res = os_typed_norm_res(
    port->hw->ops->configure(port->hw, &port->config.initial_line, &actual),
    OS_DOMAIN_UART);
  if (res.code != OS_OK)
    {
      goto fail_dma;
    }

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
  if (res.code != OS_OK)
    {
      goto fail_hw;
    }

  if (uart_needs_irq(port))
    {
      res = os_typed_norm_res(os_device_irq_enable(dev), OS_DOMAIN_UART);
      if (res.code != OS_OK)
        {
          goto fail_rx;
        }
      irq_enabled = true;
    }

  if (!os_typed_session_commit_open(&priv->sync.session))
    {
      res = uart_res(OS_UNAVAILABLE);
      goto fail_rx;
    }

  out->v = handle_u32;
  return OS_RESULT_OK;

fail_rx:
  if (irq_enabled)
    {
      os_device_irq_disable(dev);
      (void)os_device_irq_synchronize_all(dev);
    }
  {
    bool was_rx;
    flags = spin_lock_irqsave(&priv->sync.session.lock);
    was_rx = uart_rx_accepts_isr(priv->rx_state);
    spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    if (was_rx && port->hw->ops->rx_stop != NULL)
      {
        rx_stopped = (os_typed_norm_res(port->hw->ops->rx_stop(port->hw),
                                        OS_DOMAIN_UART).code == OS_OK);
      }
    if (rx_stopped)
      {
        flags = spin_lock_irqsave(&priv->sync.session.lock);
        uart_set_rx_state_locked(priv, UART_RX_OFF);
        priv->rx_use_dma = false;
        uart_reset_rx_ring_locked(port, true);
        port->rx_ring_bus_addr = 0u;
        spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      }
  }
fail_hw:
  sres = (rx_stopped && port->hw->ops->shutdown != NULL)
           ? os_typed_norm_res(port->hw->ops->shutdown(port->hw),
                               OS_DOMAIN_UART)
           : OS_RESULT_OK;
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (rx_stopped && sres.code == OS_OK)
    {
      uart_set_rx_state_locked(priv, UART_RX_OFF);
      priv->rx_use_dma = false;
      uart_reset_rx_ring_locked(port, true);
      port->rx_ring_bus_addr = 0u;
    }
  os_typed_sync_set_quarantined(&priv->sync,
                                !rx_stopped || sres.code != OS_OK);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  if (!rx_stopped || sres.code != OS_OK)
    {
      goto fail_state;
    }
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
  if (res.code != OS_OK)
    {
      return res;
    }

  res = uart_stop_and_shutdown_hw(port, false);
  if (res.code != OS_OK)
    {
      bool need_restart_rx;
      bool is_resetting;
      os_typed_waiter *wake;

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      is_resetting = os_typed_session_is_resetting_locked(&priv->sync.session);
      need_restart_rx =
        (priv->rx_state == (uint8_t)UART_RX_OFF) &&
        (port->config.rx_mode != OS_UART_RX_DISABLED) &&
        (port->config.dma.rx_mode != OS_TRANSPORT_POLL) &&
        !is_resetting;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      if (need_restart_rx)
        {
          (void)uart_start_port_rx(port, false);
        }

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      is_resetting = os_typed_session_is_resetting_locked(&priv->sync.session);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      if (port->dev != NULL && uart_needs_irq(port) && !is_resetting)
        {
          if (os_typed_norm_res(os_device_irq_enable(port->dev),
                                OS_DOMAIN_UART).code != OS_OK)
            {
              os_typed_sync_set_quarantined(&priv->sync, true);
            }
        }

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      wake = os_typed_session_cancel_close_locked(&priv->sync.session);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_wq_post(wake);
      return res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->rx_ring_bus_addr = 0u;
  uart_detach_listener_locked(&priv->sync);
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
  if (os_typed_session_is_teardown_locked(&priv->sync.session))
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
      uart_set_rx_state_locked(priv, UART_RX_RECONFIGURING);
    }
  else
    {
      uart_set_rx_state_locked(priv, UART_RX_OFF);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (was_rx && port->hw->ops->rx_stop != NULL)
    {
      res = os_typed_norm_res(port->hw->ops->rx_stop(port->hw),
                              OS_DOMAIN_UART);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&priv->sync.session.lock);
          uart_set_rx_state_locked(priv, UART_RX_ACTIVE);
          ready = os_typed_wq_harvest_all_locked(&priv->rx_waiters,
                                                 OS_TYPED_WAIT_WOKEN);
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          os_typed_wq_post(ready);
          goto out_tx;
        }
    }

  if (port->config.rx_mode != OS_UART_RX_DISABLED)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      uart_reset_rx_ring_locked(port, false);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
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
      uart_set_rx_state_locked(priv, UART_RX_OFF);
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

os_result os_uart_set_listener(os_uart uart, os_uart_listener *listener,
                               uint32_t event_mask)
{
  uart_listener_ctx ctx;

  if (os_typed_in_bad_thread_context())
    {
      return uart_res(OS_INVALID_CONTEXT);
    }
  if (listener != NULL && listener->on_event == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  ctx.base._tag = 0u;
  ctx.listener = listener;
  ctx.event_mask = event_mask;
  return os_typed_reg_set_listener(&g_uart_registry, uart.v, OS_DOMAIN_UART,
                                   event_mask, (uint32_t)OS_UART_EV_ALL,
                                   listener != NULL, &g_uart_listener_ops,
                                   &ctx.base);
}

static os_typed_waiter *uart_abort_hook_locked(os_typed_session *sess,
                                               os_typed_cb_ctx *ctx)
{
  os_typed_dev_sync *sync = OS_CONTAINER_OF(sess, os_typed_dev_sync, session);
  os_uart_port *port = uart_port_from_sync(sync);
  uart_sync_priv *priv = uart_port_priv(port);

  (void)ctx;
  uart_set_poll_abort(port, true, true);
  return uart_wake_waiters_locked(priv, false);
}

os_result os_uart_abort(os_uart uart)
{
  os_uart_port *port = NULL;
  uart_sync_priv *priv;
  os_result res;

  OS_TRY(uart_acquire_op(uart, true, false, &port, NULL));
  priv = uart_port_priv(port);
  res = os_typed_session_abort(&priv->sync.session, uart.v, OS_DOMAIN_UART,
                               uart_abort_hook_locked, NULL);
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
  uart_unlock_with_pending_err(port, flags);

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

static void uart_record_tx_error_locked(os_uart_port *port, uint32_t *out_ev)
{
  port->error_count = os_typed_sat_add_u32(port->error_count, 1u);
  *out_ev = OS_UART_EV_ERROR;
}

static void uart_record_tx_error(os_uart_port *port, uint32_t *out_ev)
{
  uart_sync_priv *priv = uart_port_priv(port);
  irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);

  uart_record_tx_error_locked(port, out_ev);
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
      uart_record_tx_error_locked(port, out_ev);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return res;
}

#ifdef CONFIG_OS_DMA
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
                          port->config.dma.tx_max_step_bytes,
                          port->config.dma.allow_bounce),
    OS_DOMAIN_UART);
  if (res.code != OS_OK)
    {
      return res;
    }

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
          uart_record_tx_error(port, out_ev);
          break;
        }
      step_len = port->tx_seg.length;
      if (step_len == 0u)
        {
          res = uart_res(OS_IO_ERROR);
          uart_record_tx_error(port, out_ev);
          break;
        }

      res = uart_arm_tx_step(port, seq, true);
      if (res.code != OS_OK)
        {
          break;
        }

      res = os_typed_norm_res(
        port->hw->ops->tx_dma(port->hw, port->tx_seg.bus_addr, step_len,
                              total + step_len >= len), OS_DOMAIN_UART);
      if (res.code != OS_OK)
        {
          uart_disarm_tx_step(port);
          uart_record_tx_error(port, out_ev);
          break;
        }

      res = uart_wait_tx_step(port, seq, step_len, deadline, &step_sent);
      total += step_sent;
      if (res.code != OS_OK)
        {
          if (res.code == OS_IO_ERROR)
            {
              *out_ev = OS_UART_EV_ERROR;
            }
          break;
        }

      res = os_typed_norm_res(
        os_dma_stream_complete_step(&port->tx_stream, step_len, true),
        OS_DOMAIN_UART);
      if (res.code != OS_OK)
        {
          uart_record_tx_error(port, out_ev);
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
      uart_record_tx_error(port, out_ev);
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
#ifdef CONFIG_OS_DMA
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
  pred->wait_reset_seq = priv->rx_ring_reset_seq;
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

/* Re-acquires session.lock and verifies neither abort, rx_state change, ring
 * overrun, nor ring reset ran.
 * Returns 0 with lock held on match, or -1 (cancelled) / 2 (retry) unlocked.
 */
static int uart_rx_relock_check_seq(os_uart_port *port, uint32_t seq,
                                    uint32_t overrun_seq, uint32_t reset_seq,
                                    irqstate_t *out_flags)
{
  uart_sync_priv *priv = uart_port_priv(port);
  irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);

  if (os_typed_session_is_aborted_locked(&priv->sync.session, seq))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return -1;
    }
  if (priv->rx_state != (uint8_t)UART_RX_ACTIVE)
    {
      uart_unlock_with_pending_err(port, flags);
      return 2;
    }
  uart_sync_dma_rx_locked(port, NULL, NULL);
  if (port->rx_overrun_seq != overrun_seq ||
      priv->rx_ring_reset_seq != reset_seq)
    {
      uart_unlock_with_pending_err(port, flags);
      return 2;
    }
  *out_flags = flags;
  return 0;
}

typedef struct uart_rx_cursor
{
  os_uart_port           *port;
  const uart_rx_snapshot *snap;
  uint32_t                seq;
  uint32_t                locked_bytes;
  irqstate_t              flags;
} uart_rx_cursor;

static int uart_cpu_ring_yield_if_needed(uart_rx_cursor *cur)
{
  if (cur->locked_bytes < UART_CPU_RING_CHUNK_BYTES)
    {
      return 0;
    }

  cur->locked_bytes = 0u;
  uart_unlock_with_pending_err(cur->port, cur->flags);
  return uart_rx_relock_check_seq(cur->port, cur->seq,
                                  cur->snap->overrun_seq,
                                  cur->snap->reset_seq, &cur->flags);
}

static int uart_rx_chunk_next(uart_rx_cursor *cur,
                              uint32_t rel_off,
                              uint32_t done,
                              uint32_t total,
                              uint32_t *out_start,
                              uint32_t *out_chunk)
{
  const uart_rx_snapshot *snap = cur->snap;
  uint32_t chunk = total - done;

  if (!snap->use_dma)
    {
      uint32_t avail;
      int rc = uart_cpu_ring_yield_if_needed(cur);
      if (rc != 0)
        {
          return rc;
        }
      avail = UART_CPU_RING_CHUNK_BYTES - cur->locked_bytes;
      if (chunk > avail)
        {
          chunk = avail;
        }
    }

  *out_start = uart_ring_add(snap->read_idx, rel_off + done, snap->ring_bytes);
  *out_chunk = chunk;
  return 0;
}

static int uart_rx_copy_ring(uart_rx_cursor *cur,
                             uint32_t rel_off,
                             uint8_t *dst,
                             uint32_t count)
{
  const uart_rx_snapshot *snap = cur->snap;
  uint32_t done = 0u;

  while (done < count)
    {
      uint32_t cstart;
      uint32_t chunk;
      int rc = uart_rx_chunk_next(cur, rel_off, done, count, &cstart, &chunk);
      if (rc != 0)
        {
          return rc;
        }
      uart_copy_circular_unlocked(snap->ring, snap->ring_bytes, cstart,
                                  dst + done, chunk, snap->data_mask);
      done += chunk;
      cur->locked_bytes += chunk;
    }

  return 0;
}

static int uart_rx_find_delim(uart_rx_cursor *cur,
                              uint32_t rel_off,
                              uint32_t len,
                              uint8_t *io_prev_cr,
                              bool *out_found,
                              uint32_t *out_len)
{
  const uart_rx_snapshot *snap = cur->snap;
  uint32_t scanned = 0u;
  uint8_t scan_cr = *io_prev_cr;

  *out_found = false;
  *out_len = 0u;

  while (scanned < len)
    {
      uint32_t start;
      uint32_t chunk;
      uint32_t local_len = 0u;
      int rc = uart_rx_chunk_next(cur, rel_off, scanned, len, &start, &chunk);
      if (rc != 0)
        {
          return rc;
        }
      if (uart_find_delimiter_ring(snap->ring, snap->ring_bytes, start,
                                   chunk, snap->delim, snap->data_mask,
                                   &scan_cr, &local_len))
        {
          cur->locked_bytes += local_len;
          *io_prev_cr = 0u;
          *out_len = scanned + local_len;
          *out_found = true;
          return 0;
        }
      scanned += chunk;
      cur->locked_bytes += chunk;
    }

  *io_prev_cr = scan_cr;
  return 0;
}

static noinline_function int uart_extract_rx_delimited(
  uart_rx_cursor *cur, uint8_t *buf, uint32_t cap,
  os_uart_rx_info *out, uart_rx_wait_pred *pred)
{
  os_uart_port *port = cur->port;
  const uart_rx_snapshot *snap = cur->snap;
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
  bool post_delim_found = false;
  uint32_t post_delim_unread = 0u;
  uint8_t post_delim_cr = 0u;
  uint32_t adv;
  int rc;

  if (snap->use_dma)
    {
      uart_invalidate_rx_ring(snap->ring, snap->ring_bytes,
                              snap->read_idx, snap->unread, true);
    }

  while (rem > 0u)
    {
      uint32_t pkt_len = 0u;
      uint8_t scan_cr = discard ? prev_cr : 0u;
      bool found = false;
      uint32_t drop_n = 0u;

      rc = uart_rx_find_delim(cur, off, rem, &scan_cr, &found, &pkt_len);
      if (rc != 0)
        {
          return rc;
        }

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
      rc = uart_rx_copy_ring(cur, off, buf, deliv_len);
      if (rc != 0)
        {
          return rc;
        }
    }

  adv = deliv_len > 0u ? (off + deliv_len) : off;
  if (!snap->use_dma)
    {
      if (adv > 0u)
        {
          uint32_t rem_after = snap->unread - adv;
          post_delim_cr = (deliv_len == 0u && discard) ? prev_cr : 0u;
          if (rem_after > 0u)
            {
              uint32_t found_len = 0u;
              rc = uart_rx_find_delim(cur, adv, rem_after, &post_delim_cr,
                                      &post_delim_found, &found_len);
              if (rc != 0)
                {
                  return rc;
                }
              post_delim_unread = post_delim_found ? found_len : rem_after;
            }
        }
    }
  else
    {
      rc = uart_rx_relock_check_seq(port, cur->seq, snap->overrun_seq,
                                    snap->reset_seq, &cur->flags);
      if (rc != 0) return rc;
    }

  if (adv > 0u)
    {
      uart_advance_ring_locked(port, adv);
      if (!snap->use_dma)
        {
          priv->delim_found = post_delim_found;
          priv->delim_scan_unread = post_delim_unread;
          priv->delim_scan_prev_cr = post_delim_cr;
        }
    }

  if (deliv_len > 0u)
    {
      priv->discard_until_delim = false;
      priv->prev_delim_cr = 0u;
      uart_deliver_rx_locked(port, out, deliv_len,
                             xflags | OS_UART_RX_PACKET, xdrop, 0u);
      uart_unlock_with_pending_err(port, cur->flags);
      return 1;
    }

  if (off > 0u)
    {
      priv->discard_until_delim = discard;
      priv->prev_delim_cr = prev_cr;
      uart_record_rx_drop_locked(port, xdrop);
      port->rx_pending_flags |= xflags;
      if (port->rx_unread_bytes > rem)
        {
          uart_unlock_with_pending_err(port, cur->flags);
          return 2;
        }
      if (port->rx_unread_bytes == 0u &&
          uart_try_report_empty_drop_locked(port, priv, out))
        {
          uart_unlock_with_pending_err(port, cur->flags);
          return 1;
        }
    }
  else if (port->rx_unread_bytes > rem)
    {
      uart_unlock_with_pending_err(port, cur->flags);
      return 2;
    }

  uart_save_wait_pred_locked(port, priv, pred);
  uart_unlock_with_pending_err(port, cur->flags);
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
      uart_rx_cursor cur;
      int rc;

      cur.port = port;
      cur.snap = &snap;
      cur.seq = seq;
      cur.locked_bytes = 0u;
      cur.flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (os_typed_session_is_aborted_locked(&priv->sync.session, seq))
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, cur.flags);
          return -1;
        }
      if (priv->rx_state == (uint8_t)UART_RX_OFF ||
          port->config.rx_ring == NULL || port->config.rx_ring_bytes == 0u)
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, cur.flags);
          return -2;
        }
      if (priv->rx_state != (uint8_t)UART_RX_ACTIVE)
        {
          uart_save_wait_pred_locked(port, priv, pred);
          spin_unlock_irqrestore(&priv->sync.session.lock, cur.flags);
          return 0;
        }

      uart_sync_dma_rx_locked(port, NULL, NULL);
      if (port->rx_unread_bytes == 0u)
        {
          bool got_drop = port->config.rx_mode == OS_UART_RX_DELIMITED &&
                          uart_try_report_empty_drop_locked(port, priv, out);
          if (!got_drop)
            {
              uart_save_wait_pred_locked(port, priv, pred);
            }
          uart_unlock_with_pending_err(port, cur.flags);
          return got_drop ? 1 : 0;
        }
      uart_capture_rx_snapshot_locked(port, priv, &snap);

      if (snap.use_dma)
        {
          uart_unlock_with_pending_err(port, cur.flags);
        }

      if (snap.rx_mode == OS_UART_RX_RAW)
        {
          uint32_t n = snap.unread < cap ? snap.unread : cap;
          if (snap.use_dma)
            {
              uart_invalidate_rx_ring(snap.ring, snap.ring_bytes,
                                      snap.read_idx, n, true);
            }
          rc = uart_rx_copy_ring(&cur, 0u, buf, n);
          if (rc == 0 && snap.use_dma)
            {
              rc = uart_rx_relock_check_seq(port, seq, snap.overrun_seq,
                                            snap.reset_seq, &cur.flags);
            }
          if (rc == 0)
            {
              uart_advance_ring_locked(port, n);
              uart_deliver_rx_locked(port, out, n, 0u, 0u, 0u);
              uart_unlock_with_pending_err(port, cur.flags);
              return 1;
            }
        }
      else
        {
          rc = uart_extract_rx_delimited(&cur, buf, cap, out, pred);
        }
      if (rc != 2) return rc;
    }

  pred->wait_unread = 0u;
  pred->wait_seq = 0u;
  pred->wait_reset_seq = 0u;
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
         priv->rx_ring_reset_seq == p->wait_reset_seq &&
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
          uint32_t ev;
out_fail:
          ev = 0u;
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
          {
            bool enter_discard = discard || pkt_len > 0u;
            priv->discard_until_delim = enter_discard;
            priv->prev_delim_cr = enter_discard ? prev_cr : 0u;
          }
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
        }
      else
        {
          if (pkt_len == 0u) prev_cr = 0u;
          if (pkt_len < eff_max)
            {
              buf[pkt_len++] = b;
              if (uart_delim_feed_byte(snap->delim, b, &prev_cr))
                {
                  uint32_t ev = 0u;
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

      if (deadline.monotonic_ns != 0u && os_typed_deadline_expired(deadline))
        {
          can_report_drop =
            pkt_len == 0u && !discard &&
            (xdrop > 0u ||
             (snap->pending_dropped > 0u &&
              (snap->pending_flags & OS_UART_RX_DROPPED) != 0u));
          res = uart_res(OS_TIMEOUT);
          goto out_fail;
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

  OS_TRY(uart_acquire_op(uart, false, false, &port, NULL));
  priv = uart_port_priv(port);

  res = os_dma_check_cpu_access((uintptr_t)buf, (size_t)cap,
                                OS_MEMORY_ACCESS_WRITE);
  if (res.code != OS_OK)
    {
      goto out_op;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  use_poll_rx = (port->config.dma.rx_mode == OS_TRANSPORT_POLL);
  if (os_typed_session_is_teardown_locked(&priv->sync.session))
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
      if (os_typed_deadline_expired(deadline))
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
      uart_unlock_with_pending_err(port, flags);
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
