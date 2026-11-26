#ifndef N1_SOFT_UART_BACKEND_H
#define N1_SOFT_UART_BACKEND_H

#include <windows.h>
#include <nuttx/typed/backend/uart.h>

#define N1_SOFT_UART_RX_SLOTS   4u
#define N1_SOFT_UART_TX_CAPTURE 64u

enum n1_tx_start
{
  N1_TX_DEFERRED,
  N1_TX_REJECT,
  N1_TX_COMPLETE_INLINE
};

struct n1_soft_uart
{
  SRWLOCK lock;
  os_device_id device_id;
  os_uart_config line;
  os_uart_backend_tx_plan tx;
  os_uart_backend_rx_plan rx;
  os_uart_backend_rx_slot rx_slots[N1_SOFT_UART_RX_SLOTS];
  bool rx_extend;
  uint32_t rx_extensions;
  unsigned char tx_capture[N1_SOFT_UART_TX_CAPTURE];
  uint32_t tx_capture_length;
  uint32_t rx_slot_quiesced[N1_SOFT_UART_RX_SLOTS];
  uint32_t tx_active;
  enum n1_tx_start next_tx_start;
  HANDLE tx_stop_event;
  uint32_t tx_stop_requested;
  uint32_t rx_active;
  bool rx_can_pause;
  uint32_t rx_stop_requested;
  HANDLE shutdown_enter_event;
  HANDLE shutdown_continue_event;
  HANDLE configure_enter_event;
  HANDLE configure_continue_event;
  HANDLE start_tx_enter_event;
  HANDLE start_tx_continue_event;
  HANDLE start_rx_enter_event;
  HANDLE start_rx_continue_event;
};

extern const os_uart_backend_ops n1_soft_uart_ops;

void n1_soft_uart_init(struct n1_soft_uart *uart, os_device_id device_id);
os_result n1_soft_uart_finish_tx(struct n1_soft_uart *uart);
os_result n1_soft_uart_produce(struct n1_soft_uart *uart,
                               const unsigned char *bytes, uint32_t length,
                               uint32_t errors);
os_result n1_soft_uart_finish_rx_stop(struct n1_soft_uart *uart);

#endif /* N1_SOFT_UART_BACKEND_H */
