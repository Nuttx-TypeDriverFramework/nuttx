#ifndef __INCLUDE_NUTTX_TYPED_UART_H
#define __INCLUDE_NUTTX_TYPED_UART_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_uart
{
  uint32_t v;
} os_uart;

_Static_assert(sizeof(os_uart) == 4u, "os_uart must be 4 bytes");
#define OS_UART_INVALID ((os_uart){ 0u })

typedef struct os_uart_alias
{
  const char *name;
  bool optional;
} os_uart_alias;

typedef enum os_uart_parity
{
  OS_UART_PARITY_NONE = 0u,
  OS_UART_PARITY_EVEN = 1u,
  OS_UART_PARITY_ODD  = 2u
} os_uart_parity;

typedef struct os_uart_line
{
  uint32_t baudrate;
  uint8_t data_bits;
  os_uart_parity parity;
  uint8_t stop_half_bits;
} os_uart_line;

typedef enum os_uart_rx_flags
{
  OS_UART_RX_ERROR    = 1u << 0,
  OS_UART_RX_DROPPED  = 1u << 1,
  OS_UART_RX_IDLE_END = 1u << 2,
  OS_UART_RX_PACKET   = 1u << 3
} os_uart_rx_flags;

typedef struct os_uart_rx_info
{
  uint32_t bytes_read;
  uint32_t flags;
  uint32_t dropped_bytes;
} os_uart_rx_info;

typedef enum os_uart_event_mask
{
  OS_UART_EV_RX_READY = 1u << 0,
  OS_UART_EV_TX_DONE  = 1u << 1,
  OS_UART_EV_ERROR    = 1u << 2
} os_uart_event_mask;

#define OS_UART_EV_ALL \
  (OS_UART_EV_RX_READY | OS_UART_EV_TX_DONE | OS_UART_EV_ERROR)

typedef struct os_uart_listener
{
  void (*on_event)(struct os_uart_listener *self, uint32_t events);
} os_uart_listener;

typedef struct os_uart_info
{
  os_uart_line initial_line;
  uint32_t     rx_ring_bytes;
  uint32_t     max_packet_bytes;
  bool         rx_enabled;
} os_uart_info;

typedef struct os_uart_state
{
  os_uart_line actual_line;
  uint64_t rx_bytes;
  uint64_t tx_bytes;
  uint32_t error_count;
  uint32_t dropped_bytes;
  uint32_t rx_unread_bytes;
  bool open;
} os_uart_state;

_Static_assert(sizeof(os_uart_state) == 48u,
               "os_uart_state must remain 48 bytes");

os_result os_uart_open(const os_uart_alias *alias, os_uart *out);
os_result os_uart_open_path(const char *path, os_uart *out);
os_result os_uart_open_device(const struct os_device_desc *dev, os_uart *out);
os_result os_uart_close(os_uart uart, os_deadline deadline);
os_result os_uart_configure(os_uart uart, const os_uart_line *line);
os_result os_uart_set_listener(os_uart uart,
                               os_uart_listener *listener,
                               uint32_t event_mask);
os_result os_uart_send(os_uart uart,
                       const uint8_t *buf,
                       uint32_t len,
                       os_deadline deadline,
                       uint32_t *sent);
os_result os_uart_drain(os_uart uart, os_deadline deadline);
os_result os_uart_read(os_uart uart,
                       uint8_t *buf,
                       uint32_t cap,
                       os_deadline deadline,
                       os_uart_rx_info *out);
os_result os_uart_abort(os_uart uart);
os_result os_uart_get_info(os_uart uart, os_uart_info *out);
os_result os_uart_get_state(os_uart uart, os_uart_state *out);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_UART_H */
