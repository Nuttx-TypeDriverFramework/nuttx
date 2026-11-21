/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_UART_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_UART_H

typedef struct os_dma_mapping_info os_dma_mapping_info;
typedef struct os_uart_backend_ops os_uart_backend_ops;
typedef struct os_uart_backend_rx_plan os_uart_backend_rx_plan;
typedef struct os_uart_backend_rx_progress os_uart_backend_rx_progress;
typedef struct os_uart_backend_rx_slot os_uart_backend_rx_slot;
typedef struct os_uart_backend_tx_plan os_uart_backend_tx_plan;
typedef struct os_uart_backend_tx_progress os_uart_backend_tx_progress;
typedef struct os_uart_capabilities os_uart_capabilities;
typedef struct os_uart_config os_uart_config;
typedef struct os_uart_rx_error os_uart_rx_error;

#include <nuttx/typed/memory.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/uart.h>

#ifdef __cplusplus
extern "C" {
#define OS_TYPED_HEADER_ASSERT(e, m) static_assert(e, m)
#define OS_TYPED_HEADER_ALIGNOF(t) alignof(t)
#define OS_TYPED_HEADER_ALIGNAS(n) alignas(n)
#else
#define OS_TYPED_HEADER_ASSERT(e, m) _Static_assert(e, m)
#define OS_TYPED_HEADER_ALIGNOF(t) _Alignof(t)
#define OS_TYPED_HEADER_ALIGNAS(n) _Alignas(n)
#endif

typedef struct os_uart_backend_ops { os_abi_header abi; os_result (*describe)(void *context, os_uart_capabilities *out); os_result (*configure)(void *context, const os_uart_config *desired, os_uart_config *actual); os_result (*start_tx)(void *context, const os_uart_backend_tx_plan *plan); os_result (*request_stop_tx)(void *context, os_request_id marker); os_result (*query_tx)(void *context, os_request_id marker, os_uart_backend_tx_progress *out); os_result (*start_rx)(void *context, const os_uart_backend_rx_plan *plan); os_result (*request_stop_rx)(void *context, uint64_t producer_marker); os_result (*query_rx)(void *context, uint64_t producer_marker, os_uart_backend_rx_progress *out); os_result (*set_break)(void *context, uint64_t duration_ns, os_deadline deadline); os_result (*shutdown)(void *context); } os_uart_backend_ops;
typedef struct os_uart_backend_rx_plan { os_abi_header abi; uint64_t producer_marker; os_epoch report_epoch, config_epoch; const os_uart_backend_rx_slot *slots; uint32_t slot_count, execution; os_resource_id dma_channel; uint32_t reserved; } os_uart_backend_rx_plan;
typedef struct os_uart_backend_rx_progress { os_abi_header abi; uint64_t producer_marker; uint32_t slot, valid_bytes, slot_quiesced, idle_end; os_uart_rx_error error; uint64_t first_timestamp_ns; uint32_t timestamp_valid, producer_quiesced; } os_uart_backend_rx_progress;
typedef struct os_uart_backend_rx_slot { uint32_t slot, capacity; uint8_t *pio_rx; os_dma_mapping_info dma; } os_uart_backend_rx_slot;
typedef struct os_uart_backend_tx_plan { os_abi_header abi; os_request_id marker; os_epoch report_epoch; const uint8_t *pio_tx; os_dma_mapping_info dma; os_resource_id dma_channel; uint32_t length, execution, reserved; } os_uart_backend_tx_plan;
typedef struct os_uart_backend_tx_progress { os_abi_header abi; os_request_id marker; os_result status; uint32_t hardware_quiesced, dma_consumed_bytes; uint32_t bytes_on_wire, progress_valid; uint32_t uart_tc, de_released; uint64_t line_complete_ns; } os_uart_backend_tx_progress;

os_result os_uart_backend_register(os_descriptor_id descriptor, const os_uart_backend_ops *ops, void *context);
os_result os_uart_backend_report_rx(os_descriptor_id descriptor, const os_uart_backend_rx_progress *progress);
os_result os_uart_backend_report_tx(os_descriptor_id descriptor, const os_uart_backend_tx_progress *progress);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
