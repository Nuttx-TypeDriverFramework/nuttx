/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_CAN_H
#define __INCLUDE_NUTTX_TYPED_CAN_H

typedef struct os_can_capabilities os_can_capabilities;
typedef struct os_can_config os_can_config;
typedef struct os_can_error_event os_can_error_event;
typedef struct os_can_event os_can_event;
typedef struct os_can_filter os_can_filter;
typedef struct os_can_filter_lease os_can_filter_lease;
typedef struct os_can_frame os_can_frame;
typedef struct os_can_open_options os_can_open_options;
typedef struct os_can_overflow_event os_can_overflow_event;
typedef struct os_can_rx_event os_can_rx_event;
typedef struct os_can_send_result os_can_send_result;
typedef struct os_can_session os_can_session;
typedef struct os_can_state os_can_state;

#include <nuttx/typed/types.h>

#define OS_CAN_ACCEPT_BOTH 2u
#define OS_CAN_ACCEPT_DATA_ONLY 0u
#define OS_CAN_ACCEPT_RTR_ONLY 1u
#define OS_CAN_CAP_AUTO_RESTART 8u
#define OS_CAN_CAP_BRS 2u
#define OS_CAN_CAP_ERROR_CAPTURE 16u
#define OS_CAN_CAP_FD 1u
#define OS_CAN_CAP_HW_TIMESTAMP 4u
#define OS_CAN_DETAIL_ACK_ERROR 1u
#define OS_CAN_DETAIL_BIT_ERROR 2u
#define OS_CAN_DETAIL_BUS_OFF 6u
#define OS_CAN_DETAIL_CONFIG_TIMING 8u
#define OS_CAN_DETAIL_CRC_ERROR 5u
#define OS_CAN_DETAIL_FORM_ERROR 4u
#define OS_CAN_DETAIL_NONE 0u
#define OS_CAN_DETAIL_STUFF_ERROR 3u
#define OS_CAN_DETAIL_TX_ABORT_UNCERTAIN 7u
#define OS_CAN_EVENT_CONTROLLER_STATE 6u
#define OS_CAN_EVENT_ERROR 7u
#define OS_CAN_EVENT_OVERFLOW 8u
#define OS_CAN_EVENT_RX 1u
#define OS_CAN_EVENT_TX_CANCELLED 4u
#define OS_CAN_EVENT_TX_FAILURE 3u
#define OS_CAN_EVENT_TX_REMOVED 5u
#define OS_CAN_EVENT_TX_SUCCESS 2u
#define OS_CAN_EXEC_DMA 2u
#define OS_CAN_EXEC_IRQ 1u
#define OS_CAN_EXEC_PIO 0u
#define OS_CAN_FILTER_MASK 0u
#define OS_CAN_FILTER_RANGE 1u
#define OS_CAN_FORMAT_EXTENDED 1u
#define OS_CAN_FORMAT_STANDARD 0u
#define OS_CAN_FRAME_BRS 8u
#define OS_CAN_FRAME_ESI 16u
#define OS_CAN_FRAME_EXTENDED 1u
#define OS_CAN_FRAME_FD 2u
#define OS_CAN_FRAME_RTR 4u
#define OS_CAN_MODE_LISTEN_ONLY 1u
#define OS_CAN_MODE_LOOPBACK 2u
#define OS_CAN_MODE_LOOPBACK_SILENT 3u
#define OS_CAN_MODE_NORMAL 0u
#define OS_CAN_OVERFLOW_HW_FIFO 2u
#define OS_CAN_OVERFLOW_RX_QUEUE 1u
#define OS_CAN_RESTART_AUTOMATIC 1u
#define OS_CAN_RESTART_MANUAL 0u
#define OS_CAN_STATE_ACTIVE 1u
#define OS_CAN_STATE_BUS_OFF 4u
#define OS_CAN_STATE_PASSIVE 3u
#define OS_CAN_STATE_REMOVED 5u
#define OS_CAN_STATE_STOPPED 0u
#define OS_CAN_STATE_WARNING 2u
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

typedef void (*os_can_callback)(void *context, const os_can_event *event);
typedef struct os_can_capabilities { os_abi_header abi; uint32_t flags, max_sessions, max_requests, max_filters; uint32_t rx_queue_max, nominal_bitrate_max, data_bitrate_max; uint32_t tx_mailboxes, timestamp_resolution_ns; } os_can_capabilities;
typedef void (*os_can_completion)(void *context, os_request_id request_id, const os_can_send_result *result);
typedef struct os_can_config { os_abi_header abi; uint32_t nominal_bitrate, data_bitrate; uint16_t nominal_sample_permille, data_sample_permille; uint32_t mode, restart_policy; } os_can_config;
typedef struct os_can_error_event { uint32_t cause, counter_valid, tx_error_count, rx_error_count; } os_can_error_event;
typedef struct os_can_overflow_event { uint64_t dropped_frames; uint32_t reason, count_valid; } os_can_overflow_event;
typedef struct os_can_frame { os_abi_header abi; uint32_t id, flags; uint8_t length, dlc; uint16_t reserved; uint8_t data[64]; } os_can_frame;
typedef struct os_can_rx_event { os_can_frame frame; uint64_t timestamp_ns; uint32_t timestamp_valid, reserved; } os_can_rx_event;
typedef struct os_can_send_result { os_completion_header completion; uint32_t transmitted_frames, timestamp_valid; uint64_t bus_complete_ns; } os_can_send_result;
typedef struct os_can_state { os_abi_header abi; uint32_t state, tx_error_count, rx_error_count, reserved; uint64_t config_epoch; uint64_t rx_dropped, tx_completed; } os_can_state;
typedef struct os_can_event { os_abi_header abi; uint32_t kind, reserved; union { os_can_rx_event rx; os_can_send_result tx; os_can_state state; os_can_error_event error; os_can_overflow_event overflow; } data; } os_can_event;
typedef struct os_can_filter { os_abi_header abi; uint32_t format, match, id, mask_or_end, accept_rtr; uint32_t reserved; } os_can_filter;
typedef struct os_can_filter_lease os_can_filter_lease;
typedef struct os_can_open_options { os_abi_header abi; uint32_t flags, rx_queue_frames; } os_can_open_options;
typedef struct os_can_session os_can_session;

os_result os_can_add_filter(os_can_session *can, const os_can_filter *filter, os_can_filter_lease **out);
os_result os_can_close(os_can_session *can, os_deadline deadline);
os_result os_can_configure(os_can_session *owner, const os_can_config *config);
os_result os_can_filter_release(os_can_filter_lease *lease);
os_result os_can_get_capabilities(os_can_session *can, os_can_capabilities *out);
os_result os_can_get_state(os_can_session *can, os_can_state *out);
os_result os_can_open(const char *path, const os_can_open_options *options, os_can_session **out);
os_result os_can_release(os_can_session *can);
os_result os_can_remove_filter(os_can_filter_lease *lease, os_deadline deadline);
os_result os_can_request_get_result(os_request *request, os_can_send_result *out);
os_result os_can_restart(os_can_session *owner);
os_result os_can_send(os_can_session *can, const os_can_frame *frame, os_deadline deadline, os_can_send_result *out);
os_result os_can_submit(os_can_session *can, const os_can_frame *frame, const os_submit_options *options, os_can_completion completion, void *context, os_request **out);
os_result os_can_subscribe(os_can_session *can, uint32_t mask, os_can_callback callback, void *context, os_subscription **out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
