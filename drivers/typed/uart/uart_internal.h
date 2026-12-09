#ifndef __DRIVERS_TYPED_UART_INTERNAL_H
#define __DRIVERS_TYPED_UART_INTERNAL_H

#include <drivers/typed/core/internal.h>
#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/backend/uart_storage.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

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

#define UART_SYNC_LOCK_MAGIC UINT32_C(0x55415254)

typedef struct uart_sync_priv
{
  os_typed_dev_sync       sync;
  os_typed_listener_slot  listener_slot;
  os_typed_fifo_gate      tx_gate;
  os_typed_fifo_gate      cfg_gate;
  os_typed_wait_queue     rx_waiters;
  os_typed_wait_queue     tx_waiters;
  os_uart_listener        console_listener;
  os_console_rx_listener *console_rx;
  uint32_t                tx_step_err_sent;
  uint32_t                lock_inited; /* UART_SYNC_LOCK_MAGIC once initialized */
  uint8_t                 rx_state;
  uint8_t                 tx_state;
  uint8_t                 prev_delim_cr;
  bool                    rx_use_dma;
  bool                    tx_use_dma;
  bool                    reader_busy;
  bool                    discard_until_delim;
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

static inline bool uart_port_is_initialized_acq(const os_uart_port *port)
{
  return port != NULL && __atomic_load_n(&port->initialized, __ATOMIC_ACQUIRE);
}

static inline bool uart_port_is_initialized_rlx(const os_uart_port *port)
{
  return __atomic_load_n(&port->initialized, __ATOMIC_RELAXED);
}

static inline void uart_port_set_initialized_rel(os_uart_port *port, bool value)
{
  __atomic_store_n(&port->initialized, value, __ATOMIC_RELEASE);
}

/* Narrow internal seam consumed exclusively by uart_console.c
 * (unidirectional dependency: uart.c never references uart_console.c).
 */
os_result os_uart_internal_query_rx_mode(os_uart uart,
                                         os_uart_rx_mode *out_mode,
                                         os_transport_mode *out_transport,
                                         uint32_t *out_abort_seq);
os_result os_uart_internal_poll_sleep(os_uart uart,
                                      uint32_t start_abort_seq,
                                      os_deadline deadline);
os_result os_uart_internal_set_console_rx_listener(
  os_uart uart,
  os_console_rx_listener *listener,
  void (*on_uart_event)(os_uart_listener *self, uint32_t events));

#endif /* __DRIVERS_TYPED_UART_INTERNAL_H */
