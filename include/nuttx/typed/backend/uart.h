#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_UART_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_UART_H

#include <nuttx/typed/backend/console_transport.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/uart.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum os_uart_rx_mode
{
  OS_UART_RX_RAW       = 0u,
  OS_UART_RX_DELIMITED = 1u,
  OS_UART_RX_DISABLED  = 2u
} os_uart_rx_mode;

typedef enum os_uart_delimiter
{
  OS_UART_DELIMITER_NONE = 0u,
  OS_UART_DELIMITER_CR   = 1u,
  OS_UART_DELIMITER_LF   = 2u,
  OS_UART_DELIMITER_CRLF = 3u
} os_uart_delimiter;

typedef struct os_uart_family_config_t
{
  os_uart_line initial_line;
  uint8_t *rx_ring;
  uint32_t rx_ring_bytes;
  os_uart_rx_mode rx_mode;
  os_uart_delimiter delimiter;
  uint32_t max_packet_bytes;
  os_family_dma_caps dma;
} os_uart_family_config_t;

typedef struct os_uart_port os_uart_port;
typedef struct os_uart_backend os_uart_backend;

typedef struct os_uart_backend_ops
{
  os_result (*configure)(os_uart_backend *hw,
                         const os_uart_line *line,
                         os_uart_line *actual);

  /* TX three-tier primitives: unused transport slots may be NULL.
   * tx_poll() and rx_poll() MUST poll abort_flag via
   * os_typed_abort_requested(abort_flag) (<nuttx/typed/backend/sync.h>) for
   * SMP acquire visibility.
   */
  os_result (*tx_poll)(os_uart_backend *hw,
                       const uint8_t *buf,
                       uint32_t len,
                       os_deadline deadline,
                       const volatile bool *abort_flag,
                       uint32_t *out_sent);
  os_result (*tx_irq)(os_uart_backend *hw,
                      const uint8_t *buf,
                      uint32_t len);
  os_result (*tx_dma)(os_uart_backend *hw,
                      uintptr_t safe_dma_addr,
                      uint32_t len,
                      bool is_last_chunk);
  /* Thread-context SMP Backend IRQ-Quiesce Contract (see platform.h):
   * tx_abort(), rx_stop() (also invoked live during os_uart_configure() while
   * device IRQs remain enabled), and shutdown() MUST mask affected hardware
   * interrupt source(s) and invoke os_device_irq_synchronize_all(dev) before
   * returning.
   */
  uint32_t (*tx_abort)(os_uart_backend *hw);

  /* RX three-tier primitives: unused transport slots may be NULL */
  os_result (*rx_poll)(os_uart_backend *hw,
                       uint8_t *buf,
                       uint32_t cap,
                       os_deadline deadline,
                       const volatile bool *abort_flag,
                       os_uart_rx_info *out);
  os_result (*rx_start_irq)(os_uart_backend *hw);
  os_result (*rx_start_dma)(os_uart_backend *hw,
                            uintptr_t ring_dma_addr,
                            uint32_t ring_bytes);
  uint32_t (*rx_write_index)(os_uart_backend *hw);
  os_result (*rx_stop)(os_uart_backend *hw);

  os_result (*shutdown)(os_uart_backend *hw);
} os_uart_backend_ops;

struct os_uart_backend
{
  const os_uart_backend_ops *ops;
  os_uart_port *owner;
};

os_result os_uart_register_device(const os_device_desc *dev,
                                  os_uart_backend *hw);
uint32_t os_uart_backend_rx_free_space(const os_uart_port *port);
void os_uart_backend_rx_push(os_uart_port *port,
                             const uint8_t *data,
                             uint32_t len,
                             uint32_t flags);
void os_uart_backend_rx_event(os_uart_port *port, uint32_t flags);
void os_uart_backend_rx_drop(os_uart_port *port, uint32_t dropped_bytes);
void os_uart_backend_tx_done(os_uart_port *port);
void os_uart_backend_tx_error(os_uart_port *port, uint32_t sent_bytes);
void os_uart_family_reset(void);

extern const os_console_transport_ops g_os_uart_console_ops;

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_UART_H */
