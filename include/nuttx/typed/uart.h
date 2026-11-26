#ifndef __INCLUDE_NUTTX_TYPED_UART_H
#define __INCLUDE_NUTTX_TYPED_UART_H

#include <nuttx/typed/device.h>
#include <nuttx/typed/types.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_uart_session os_uart_session;

extern const os_interface_id OS_INTERFACE_UART;

static inline os_result os_unknown_query_uart(os_unknown *unk,
                                              os_uart_session **out)
{
  return os_unknown_query_interface(unk, &OS_INTERFACE_UART, (void **)out);
}

/* UART hardware capability flags */

#define OS_UART_CAP_RS485            1u
#define OS_UART_CAP_RTS_CTS          2u
#define OS_UART_CAP_IDLE_DETECT      4u
#define OS_UART_CAP_RX_TIMESTAMP     8u
#define OS_UART_CAP_RX_STOP          16u

/* Packet delimiters */

#define OS_UART_DELIMITER_NONE       0u
#define OS_UART_DELIMITER_CR         1u
#define OS_UART_DELIMITER_LF         2u
#define OS_UART_DELIMITER_CRLF       3u

/* UART result details */

#define OS_UART_DETAIL_NONE              0u
#define OS_UART_DETAIL_PARITY            1u
#define OS_UART_DETAIL_FRAMING           2u
#define OS_UART_DETAIL_OVERRUN           3u
#define OS_UART_DETAIL_FLOW_STALLED      4u
#define OS_UART_DETAIL_LINE_FAULT        5u
#define OS_UART_DETAIL_PROGRESS_UNKNOWN  6u

/* RX drop reasons */

#define OS_UART_DROP_PACKET_TOO_LONG     1u
#define OS_UART_DROP_PACKET_POOL_FULL    2u
#define OS_UART_DROP_TRANSPORT_LOSS      3u
#define OS_UART_DROP_CLOSE_PARTIAL       4u
#define OS_UART_DROP_READY_ON_CLOSE      5u
#define OS_UART_DROP_RX_ERROR            6u

/* Line error bitmask */

#define OS_UART_ERROR_PARITY         1u
#define OS_UART_ERROR_FRAMING        2u
#define OS_UART_ERROR_NOISE          4u
#define OS_UART_ERROR_OVERRUN        8u

/* Subscription event kinds */

#define OS_UART_EVENT_RX_AVAILABLE   1u
#define OS_UART_EVENT_RX_IDLE        2u
#define OS_UART_EVENT_RX_ERROR       3u
#define OS_UART_EVENT_RX_OVERFLOW    4u
#define OS_UART_EVENT_STATE          5u
#define OS_UART_EVENT_RX_PACKET      6u
#define OS_UART_EVENT_RX_DISCARD     7u

#define OS_UART_EVENT_BIT(kind)      (UINT32_C(1) << ((uint32_t)(kind) - 1u))

/* Flow control, parity, RS-485 */

#define OS_UART_FLOW_NONE            0u
#define OS_UART_FLOW_RTS_CTS         1u

#define OS_UART_PARITY_NONE          0u
#define OS_UART_PARITY_EVEN          1u
#define OS_UART_PARITY_ODD           2u

#define OS_UART_RS485_OFF            0u
#define OS_UART_RS485_HALF_DUPLEX    1u

/* RX profile modes & lease view flags */

#define OS_UART_RX_RAW_CHUNK             0u
#define OS_UART_RX_DELIMITED_PACKET      1u

#define OS_UART_RX_IDLE_END              1u
#define OS_UART_RX_PARTIAL               2u
#define OS_UART_RX_ERROR_PRESENT         4u
#define OS_UART_RX_PACKET_COMPLETE       8u
#define OS_UART_RX_TERMINATOR_INCLUDED   16u

/* UART session state */

#define OS_UART_STATE_READY          0u
#define OS_UART_STATE_TX_BUSY        1u
#define OS_UART_STATE_RX_PAUSED      2u
#define OS_UART_STATE_CLOSING        3u
#define OS_UART_STATE_UNAVAILABLE    4u

typedef struct os_cfg_uart_capacity
{
  uint32_t rx_ring_bytes;
  uint32_t rx_chunk_slots;
  uint32_t rx_chunk_bytes;
  uint32_t packet_pool_count;
  uint32_t max_packet_bytes;
  uint32_t tx_request_quota;
  uint32_t tx_copy_bytes;
} os_cfg_uart_capacity;

typedef struct os_uart_rx_lease os_uart_rx_lease;
typedef struct os_uart_event os_uart_event;
typedef struct os_uart_progress os_uart_progress;

typedef void (*os_uart_callback)(void *context, const os_uart_event *event);
typedef void (*os_uart_completion)(void *context, os_request_id request_id,
                                   const os_uart_progress *result);

typedef struct os_uart_capabilities
{
  uint32_t flags;
  uint32_t baudrate_min;
  uint32_t baudrate_max;
  uint32_t data_bits_mask;
  uint32_t rx_ring_max_bytes;
  uint32_t rx_chunk_max_bytes;
  uint32_t max_tx_bytes;
  uint32_t max_requests;
  uint32_t max_packet_bytes;
  uint32_t packet_pool_max_count;
} os_uart_capabilities;

typedef struct os_uart_config
{
  uint32_t baudrate;
  uint32_t data_bits;
  uint32_t parity;
  uint32_t stop_half_bits;
  uint32_t flow_control;
  uint32_t rs485_mode;
  uint32_t de_assert_ns;
  uint32_t de_release_ns;
  uint32_t rx_idle_us;
} os_uart_config;

typedef struct os_uart_rx_profile
{
  uint32_t mode;
  uint32_t delimiter;
  uint32_t max_packet_bytes;
  uint32_t packet_pool_count;
} os_uart_rx_profile;

typedef struct os_uart_open_options
{
  uint32_t flags;
  uint32_t rx_ring_bytes;
  uint32_t rx_chunk_bytes;
  os_uart_rx_profile rx_profile;
} os_uart_open_options;

typedef struct os_uart_default_options
{
  os_uart_open_options open;
  os_uart_config initial_line;
} os_uart_default_options;

typedef struct os_uart_packet_metadata
{
  uint64_t packet_id;
  uint32_t config_generation;
  uint32_t length;
  os_device_id source_device_id;
  uint32_t flags;
  uint32_t timestamp_valid;
  uint64_t first_timestamp_ns;
  uint32_t delivery_mode;
  uint32_t terminator_kind;
} os_uart_packet_metadata;

typedef struct os_uart_rx_drop
{
  uint64_t discarded_bytes;
  uint64_t discarded_packets;
  uint32_t bytes_count_valid;
  uint32_t packets_count_valid;
  uint32_t reason;
} os_uart_rx_drop;

typedef struct os_uart_rx_error
{
  uint32_t errors;
  uint32_t affected_bytes;
  uint32_t count_valid;
} os_uart_rx_error;

typedef struct os_uart_state
{
  uint32_t state;
  uint32_t actual_baudrate;
  uint32_t outstanding_rx_leases;
  uint32_t config_generation;
  uint64_t rx_lost_bytes;
  uint64_t rx_available_bytes;
} os_uart_state;

struct os_uart_event
{
  uint32_t kind;
  union
    {
      os_uart_state state;
      os_uart_rx_error error;
      os_uart_rx_drop drop;
      os_uart_packet_metadata packet;
    } data;
};

struct os_uart_progress
{
  os_completion_header completion;
  uint32_t bytes_on_wire;
  uint32_t progress_valid;
  uint32_t line_complete;
  uint64_t line_complete_ns;
};

typedef struct os_uart_rx_view
{
  const uint8_t *bytes;
  uint32_t length;
  uint32_t flags;
  uint64_t packet_id;
  os_device_id source_device_id;
  uint32_t delivery_mode;
  uint32_t terminator_kind;
  uint64_t first_timestamp_ns;
  uint32_t timestamp_valid;
  uint32_t config_generation;
} os_uart_rx_view;

/* UART Local-COM session & data-plane APIs */

os_result os_uart_open(const char *path, const os_uart_open_options *options,
                       os_uart_session **out);
os_result os_uart_close(os_uart_session *uart, os_deadline deadline);
os_result os_uart_retain(os_uart_session *uart);
os_result os_uart_release(os_uart_session *uart);
os_result os_uart_get_session_id(os_uart_session *uart, os_session_id *out);

os_result os_uart_configure(os_uart_session *owner,
                            const os_uart_config *config);
os_result os_uart_drain(os_uart_session *uart, os_deadline deadline);

os_result os_uart_get_capabilities(os_uart_session *uart,
                                   os_uart_capabilities *out);
os_result os_uart_get_rx_profile(os_uart_session *uart,
                                 os_uart_rx_profile *out);
os_result os_uart_get_state(os_uart_session *uart, os_uart_state *out);

os_result os_uart_send(os_uart_session *uart, const uint8_t *bytes,
                       uint32_t length, os_deadline deadline,
                       os_uart_progress *out);
os_result os_uart_submit(os_uart_session *uart, const uint8_t *bytes,
                         uint32_t length, const os_submit_options *options,
                         os_uart_completion completion, void *context,
                         os_request **out);
os_result os_uart_request_get_result(os_request *request,
                                     os_uart_progress *out);

os_result os_uart_subscribe(os_uart_session *uart, uint32_t mask,
                            os_uart_callback callback, void *context,
                            os_subscription **out);
os_result os_uart_receive(os_uart_session *uart, os_deadline deadline,
                          os_uart_rx_lease **out);
os_result os_uart_try_receive(os_uart_session *uart, os_uart_rx_lease **out);
os_result os_uart_rx_get_view(os_uart_rx_lease *lease, os_uart_rx_view *out);
os_result os_uart_release_rx(os_uart_rx_lease *lease);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_UART_H */
