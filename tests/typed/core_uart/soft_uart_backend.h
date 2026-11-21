#ifndef N1_SOFT_UART_BACKEND_H
#define N1_SOFT_UART_BACKEND_H

#include <windows.h>
#include <nuttx/typed/backend/uart.h>

#define N1_SOFT_UART_RX_SLOTS 4u
#define N1_SOFT_UART_TX_CAPTURE 64u

struct n1_soft_uart
{
  SRWLOCK lock;
  os_descriptor_id descriptor;
  os_uart_config line;
  os_uart_backend_tx_plan tx;
  os_uart_backend_rx_plan rx;
  unsigned char tx_capture[N1_SOFT_UART_TX_CAPTURE];
  uint32_t tx_capture_length;
  uint32_t rx_slot_quiesced[N1_SOFT_UART_RX_SLOTS];
  uint32_t tx_active;
  uint32_t tx_stop_requested;
  uint32_t rx_active;
  uint32_t rx_stop_requested;
};

extern const os_uart_backend_ops n1_soft_uart_ops;
void n1_soft_uart_init(struct n1_soft_uart *uart, os_descriptor_id descriptor);
os_result n1_soft_uart_finish_tx(struct n1_soft_uart *uart);
os_result n1_soft_uart_produce(struct n1_soft_uart *uart,
                                const unsigned char *bytes, uint32_t length);
os_result n1_soft_uart_finish_rx_stop(struct n1_soft_uart *uart);

#endif
