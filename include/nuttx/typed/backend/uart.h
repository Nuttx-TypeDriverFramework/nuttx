#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_UART_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_UART_H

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
  OS_UART_RX_DELIMITED = 1u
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
  bool use_dma;
} os_uart_family_config_t;

typedef struct os_uart_port os_uart_port;
typedef struct os_uart_backend os_uart_backend;

typedef struct os_uart_backend_ops
{
  os_result (*configure)(os_uart_backend *hw,
                         const os_uart_line *line,
                         os_uart_line *actual);
  os_result (*rx_start)(os_uart_backend *hw, uint8_t *ring, uint32_t ring_bytes);
  uint32_t (*rx_write_index)(os_uart_backend *hw);
  os_result (*rx_stop)(os_uart_backend *hw);
  os_result (*tx_start)(os_uart_backend *hw, const uint8_t *buf, uint32_t len);
  uint32_t (*tx_stop)(os_uart_backend *hw);
  os_result (*shutdown)(os_uart_backend *hw);
} os_uart_backend_ops;

struct os_uart_backend
{
  const os_uart_backend_ops *ops;
};

os_uart_port *os_uart_backend_register(const os_device_desc *dev,
                                       os_uart_backend *hw);
uint32_t os_uart_backend_rx_free_space(const os_uart_port *port);
void os_uart_backend_rx_event(os_uart_port *port, uint32_t flags);
void os_uart_backend_rx_drop(os_uart_port *port, uint32_t dropped_bytes);
void os_uart_backend_tx_done(os_uart_port *port);
void os_uart_family_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_UART_H */
