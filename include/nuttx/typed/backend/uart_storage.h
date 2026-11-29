#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_UART_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_UART_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/uart_storage.h> may only be included by generated firmware code or the kernel UART family runtime."
#endif

#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_uart_port
{
  const os_device_desc *dev;
  os_uart_backend *hw;
  os_uart_family_config_t config;
  os_uart_line actual_line;
  os_uart_listener *listener;
  uint32_t listener_mask;
  uint16_t slot_index;
  uint16_t generation;

  /* Single kernel-managed circular RX ring & family-managed DMA state */
  uintptr_t rx_ring_bus_addr;
  uint32_t rx_read_idx;
  uint32_t rx_write_idx;
  uint32_t rx_prev_hw_idx;
  uint32_t rx_unread_bytes;
  uint32_t rx_overrun_seq;
  uint32_t rx_pending_flags;
  uint32_t rx_pending_dropped;
  uint32_t rx_dropped;

  /* Family-managed TX DMA stream state */
  os_dma_stream tx_stream;
  os_dma_mapping_info tx_seg;
  uint32_t tx_total_req;
  uint32_t tx_sent_done;
  uint32_t tx_pending_err_sent;
  uint32_t tx_abort_seq;
  os_result tx_err;

  uint32_t error_count;
  uint64_t rx_total;
  uint64_t tx_total;
  uint32_t active_ops;
  uint32_t active_callbacks;
  uint32_t abort_seq;
  bool initialized;
  bool registered;
  bool open;
  bool closing;
  bool reader_busy;
  bool reader_waiting;
  bool rx_active;
  bool rx_starting;
  bool rx_reconfiguring;
  bool rx_use_dma;
  bool tx_active;
  bool tx_use_dma;
  bool tx_done_flag;
  bool tx_launching_step;
  bool tx_pending_step_done;
  bool tx_pending_step_error;
  volatile bool tx_poll_abort;
  volatile bool rx_poll_abort;
  bool discard_until_delim;
  uint8_t prev_delim_cr;
  _Alignas(uintptr_t) uintptr_t sync_storage[64];
};

typedef struct os_uart_dev
{
  struct os_uart_port port;
} os_uart_dev;

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_UART_STORAGE_H */
