/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_UART_H
#define __INCLUDE_NUTTX_TYPED_UART_H

typedef struct os_uart_capabilities os_uart_capabilities;
typedef struct os_uart_config os_uart_config;
typedef struct os_uart_default_options os_uart_default_options;
typedef struct os_uart_event os_uart_event;
typedef struct os_uart_open_options os_uart_open_options;
typedef struct os_uart_packet_metadata os_uart_packet_metadata;
typedef struct os_uart_progress os_uart_progress;
typedef struct os_uart_rx_drop os_uart_rx_drop;
typedef struct os_uart_rx_error os_uart_rx_error;
typedef struct os_uart_rx_lease os_uart_rx_lease;
typedef struct os_uart_rx_profile os_uart_rx_profile;
typedef struct os_uart_rx_view os_uart_rx_view;
typedef struct os_uart_session os_uart_session;
typedef struct os_uart_state os_uart_state;

#include <nuttx/typed/types.h>

#define OS_UART_CAP_BREAK 16u
#define OS_UART_CAP_IDLE_DETECT 4u
#define OS_UART_CAP_RS485 1u
#define OS_UART_CAP_RTS_CTS 2u
#define OS_UART_CAP_RX_STOP 32u
#define OS_UART_CAP_RX_TIMESTAMP 8u
#define OS_UART_DELIMITER_CR 1u
#define OS_UART_DELIMITER_CRLF 3u
#define OS_UART_DELIMITER_LF 2u
#define OS_UART_DELIMITER_NONE 0u
#define OS_UART_DETAIL_FLOW_STALLED 4u
#define OS_UART_DETAIL_FRAMING 2u
#define OS_UART_DETAIL_LINE_FAULT 5u
#define OS_UART_DETAIL_NONE 0u
#define OS_UART_DETAIL_OVERRUN 3u
#define OS_UART_DETAIL_PARITY 1u
#define OS_UART_DETAIL_PROGRESS_UNKNOWN 6u
#define OS_UART_DROP_CLOSE_PARTIAL 4u
#define OS_UART_DROP_PACKET_POOL_FULL 2u
#define OS_UART_DROP_PACKET_TOO_LONG 1u
#define OS_UART_DROP_READY_ON_CLOSE 5u
#define OS_UART_DROP_RX_ERROR 6u
#define OS_UART_DROP_TRANSPORT_LOSS 3u
#define OS_UART_ERROR_FRAMING 2u
#define OS_UART_ERROR_NOISE 4u
#define OS_UART_ERROR_OVERRUN 8u
#define OS_UART_ERROR_PARITY 1u
#define OS_UART_EVENT_REMOVED 6u
#define OS_UART_EVENT_RX_AVAILABLE 1u
#define OS_UART_EVENT_RX_DISCARD 8u
#define OS_UART_EVENT_RX_ERROR 3u
#define OS_UART_EVENT_RX_IDLE 2u
#define OS_UART_EVENT_RX_OVERFLOW 4u
#define OS_UART_EVENT_RX_PACKET 7u
#define OS_UART_EVENT_STATE 5u
#define OS_UART_EXEC_DMA 2u
#define OS_UART_EXEC_IRQ 1u
#define OS_UART_EXEC_PIO 0u
#define OS_UART_FLOW_NONE 0u
#define OS_UART_FLOW_RTS_CTS 1u
#define OS_UART_PARITY_EVEN 1u
#define OS_UART_PARITY_NONE 0u
#define OS_UART_PARITY_ODD 2u
#define OS_UART_RS485_HALF_DUPLEX 1u
#define OS_UART_RS485_OFF 0u
#define OS_UART_RX_DELIMITED_PACKET 1u
#define OS_UART_RX_ERROR_PRESENT 4u
#define OS_UART_RX_IDLE_END 1u
#define OS_UART_RX_PACKET_COMPLETE 8u
#define OS_UART_RX_PARTIAL 2u
#define OS_UART_RX_RAW_CHUNK 0u
#define OS_UART_RX_TERMINATOR_INCLUDED 16u
#define OS_UART_STATE_CLOSING 3u
#define OS_UART_STATE_READY 0u
#define OS_UART_STATE_REMOVED 4u
#define OS_UART_STATE_RX_PAUSED 2u
#define OS_UART_STATE_TX_BUSY 1u
#define OS_UART_STATE_UNAVAILABLE 5u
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

typedef void (*os_uart_callback)(void *context, const os_uart_event *event);
typedef struct os_uart_capabilities { os_abi_header abi; uint32_t flags, baudrate_min, baudrate_max, data_bits_mask; uint32_t rx_ring_max_bytes, rx_chunk_max_bytes, max_tx_bytes, max_requests; uint32_t max_packet_bytes, packet_pool_max_count; } os_uart_capabilities;
typedef void (*os_uart_completion)(void *context, os_request_id request_id, const os_uart_progress *result);
typedef struct os_uart_config { os_abi_header abi; uint32_t baudrate; uint32_t data_bits; uint32_t parity; uint32_t stop_half_bits; uint32_t flow_control; uint32_t rs485_mode; uint32_t de_assert_ns; uint32_t de_release_ns; uint32_t rx_idle_us; uint32_t reserved; } os_uart_config;
typedef struct os_uart_rx_profile { os_abi_header abi; uint32_t mode; uint32_t delimiter; uint32_t max_packet_bytes; uint32_t packet_pool_count; } os_uart_rx_profile;
typedef struct os_uart_open_options { os_abi_header abi; uint32_t flags; uint32_t rx_ring_bytes; uint32_t rx_chunk_bytes; uint32_t reserved; os_uart_rx_profile rx_profile; } os_uart_open_options;
typedef struct os_uart_default_options { OS_TYPED_HEADER_ALIGNAS(4) os_abi_header abi; os_uart_open_options open; os_uart_config initial_line; } os_uart_default_options;
OS_TYPED_HEADER_ASSERT(sizeof(os_uart_default_options) == 104, "os_uart_default_options size");
OS_TYPED_HEADER_ASSERT(OS_TYPED_HEADER_ALIGNOF(os_uart_default_options) == 4, "os_uart_default_options alignment");
OS_TYPED_HEADER_ASSERT(offsetof(os_uart_default_options, abi) == 0, "os_uart_default_options.abi offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_uart_default_options, open) == 8, "os_uart_default_options.open offset");
OS_TYPED_HEADER_ASSERT(offsetof(os_uart_default_options, initial_line) == 56, "os_uart_default_options.initial_line offset");
typedef struct os_uart_packet_metadata { uint64_t packet_id, config_epoch; os_device_id source_device_id; uint32_t length, flags; uint64_t first_timestamp_ns; uint32_t timestamp_valid, delivery_mode; uint32_t terminator_kind, reserved; } os_uart_packet_metadata;
typedef struct os_uart_rx_drop { uint64_t discarded_bytes, discarded_packets; uint32_t bytes_count_valid, packets_count_valid, reason, reserved; } os_uart_rx_drop;
typedef struct os_uart_rx_error { uint32_t errors, affected_bytes, count_valid, reserved; } os_uart_rx_error;
typedef struct os_uart_state { os_abi_header abi; uint32_t state, actual_baudrate, outstanding_rx_leases, reserved; uint64_t config_epoch; uint64_t rx_lost_bytes, rx_available_bytes; } os_uart_state;
typedef struct os_uart_event { os_abi_header abi; uint32_t kind, reserved; union { os_uart_state state; os_uart_rx_error error; os_uart_rx_drop drop; os_uart_packet_metadata packet; } data; } os_uart_event;
typedef struct os_uart_progress { os_completion_header completion; uint32_t bytes_on_wire, progress_valid, line_complete, reserved; uint64_t line_complete_ns; } os_uart_progress;
typedef struct os_uart_rx_lease os_uart_rx_lease;
typedef struct os_uart_rx_view { os_abi_header abi; const uint8_t *bytes; uint32_t length, flags; uint64_t packet_id; os_device_id source_device_id; uint32_t delivery_mode, terminator_kind; uint64_t first_timestamp_ns; uint32_t timestamp_valid, reserved; uint64_t config_epoch; } os_uart_rx_view;
typedef struct os_uart_session os_uart_session;

os_result os_uart_acquire_packet(os_uart_session *uart, uint64_t packet_id, os_uart_rx_lease **out);
os_result os_uart_close(os_uart_session *uart, os_deadline deadline);
os_result os_uart_configure(os_uart_session *owner, const os_uart_config *config);
os_result os_uart_drain(os_uart_session *uart, os_deadline deadline);
os_result os_uart_get_capabilities(os_uart_session *uart, os_uart_capabilities *out);
os_result os_uart_get_rx_profile(os_uart_session *uart, os_uart_rx_profile *out);
os_result os_uart_get_state(os_uart_session *uart, os_uart_state *out);
os_result os_uart_open(const char *path, const os_uart_open_options *options, os_uart_session **out);
os_result os_uart_receive(os_uart_session *uart, os_deadline deadline, os_uart_rx_lease **out);
os_result os_uart_release(os_uart_session *uart);
os_result os_uart_release_rx(os_uart_rx_lease *lease);
os_result os_uart_request_get_result(os_request *request, os_uart_progress *out);
os_result os_uart_rx_get_view(os_uart_rx_lease *lease, os_uart_rx_view *out);
os_result os_uart_send(os_uart_session *uart, const uint8_t *bytes, uint32_t length, os_deadline deadline, os_uart_progress *out);
os_result os_uart_set_break(os_uart_session *owner, uint64_t duration_ns, os_deadline deadline);
os_result os_uart_submit(os_uart_session *uart, const uint8_t *bytes, uint32_t length, const os_submit_options *options, os_uart_completion completion, void *context, os_request **out);
os_result os_uart_subscribe(os_uart_session *uart, uint32_t mask, os_uart_callback callback, void *context, os_subscription **out);
os_result os_uart_try_receive(os_uart_session *uart, os_uart_rx_lease **out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
