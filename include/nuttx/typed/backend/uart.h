#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_UART_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_UART_H

#include <nuttx/typed/dma.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/uart.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Backend transport & execution modes */

#define OS_TRANSPORT_MODE_PIO   0u
#define OS_TRANSPORT_MODE_IRQ   1u
#define OS_TRANSPORT_MODE_DMA   2u

#define OS_UART_EXEC_PIO        OS_TRANSPORT_MODE_PIO
#define OS_UART_EXEC_IRQ        OS_TRANSPORT_MODE_IRQ
#define OS_UART_EXEC_DMA        OS_TRANSPORT_MODE_DMA

typedef struct os_uart_port_config
{
  os_uart_default_options defaults;
  os_cfg_uart_capacity capacity;
  uint8_t rx_mode;
  uint8_t tx_mode;
  const os_dma_link_desc *rx_dma;
  const os_dma_link_desc *tx_dma;
} os_uart_port_config;

typedef struct os_uart_backend_rx_slot
{
  uint32_t slot;
  uint32_t capacity;
  uint8_t *pio_rx;
  os_dma_mapping_info dma;
} os_uart_backend_rx_slot;

typedef struct os_uart_backend_rx_plan
{
  uint64_t producer_marker;
  const os_uart_backend_rx_slot *slots;
  void *dma_token;
  uint32_t slot_count;
  uint32_t execution;
  uint32_t config_generation;
} os_uart_backend_rx_plan;

typedef struct os_uart_backend_rx_progress
{
  uint64_t producer_marker;
  uint32_t slot;
  uint32_t valid_bytes;
  uint32_t slot_quiesced;
  uint32_t idle_end;
  os_uart_rx_error error;
  uint64_t first_timestamp_ns;
  uint32_t timestamp_valid;
  uint32_t producer_quiesced;
} os_uart_backend_rx_progress;

typedef struct os_uart_backend_tx_plan
{
  os_request_id marker;
  const uint8_t *pio_tx;
  void *dma_token;
  os_dma_mapping_info dma;
  uint32_t length;
  uint32_t execution;
} os_uart_backend_tx_plan;

typedef struct os_uart_backend_tx_progress
{
  os_request_id marker;
  os_result status;
  uint32_t hardware_quiesced;
  uint32_t dma_consumed_bytes;
  uint32_t bytes_on_wire;
  uint32_t progress_valid;
  uint32_t uart_tc;
  uint32_t de_released;
  uint64_t line_complete_ns;
} os_uart_backend_tx_progress;

typedef struct os_uart_backend_ops
{
  os_result (*describe)(void *context, os_uart_capabilities *out);
  os_result (*configure)(void *context, const os_uart_config *desired,
                         os_uart_config *actual);
  os_result (*start_tx)(void *context, const os_uart_backend_tx_plan *plan);
  os_result (*request_stop_tx)(void *context, os_request_id marker);
  os_result (*start_rx)(void *context, const os_uart_backend_rx_plan *plan);
  os_result (*request_stop_rx)(void *context, uint64_t producer_marker);
  os_result (*shutdown)(void *context);
} os_uart_backend_ops;

os_result os_uart_backend_register(os_device_id device_id,
                                   const os_uart_backend_ops *ops,
                                   void *context);
os_result os_uart_backend_report_rx(os_device_id device_id,
                                    const os_uart_backend_rx_progress *progress);
os_result os_uart_backend_take_rx_slot(os_device_id device_id,
                                       uint64_t producer_marker,
                                       os_uart_backend_rx_slot *out);
os_result os_uart_backend_report_tx(os_device_id device_id,
                                    const os_uart_backend_tx_progress *progress);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_UART_H */
