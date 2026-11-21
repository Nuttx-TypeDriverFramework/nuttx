/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_ETHERNET_H
#define __INCLUDE_NUTTX_TYPED_ETHERNET_H

typedef struct os_net_caps os_net_caps;
typedef struct os_net_config os_net_config;
typedef struct os_net_event os_net_event;
typedef struct os_net_link_state os_net_link_state;
typedef struct os_net_packet_lease os_net_packet_lease;
typedef struct os_net_rx_view os_net_rx_view;
typedef struct os_net_session os_net_session;
typedef struct os_net_tx_result os_net_tx_result;
typedef struct os_net_tx_view os_net_tx_view;

#include <nuttx/typed/types.h>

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

typedef void (*os_net_callback)(void *context, const os_net_event *event);
typedef struct os_net_caps { os_abi_header abi; uint32_t capability_mask; uint32_t max_frame_bytes; uint32_t tx_pool_packets; uint32_t rx_pool_packets; } os_net_caps;
typedef void (*os_net_completion)(void *context, os_request_id id, const os_net_tx_result *result);
typedef struct os_net_config { os_abi_header abi; uint8_t mac[6]; uint16_t reserved; uint32_t mtu_bytes; uint32_t negotiation; uint32_t speed_mbps; uint32_t full_duplex; } os_net_config;
typedef struct os_net_link_state { uint32_t link_up; uint32_t speed_mbps; uint32_t full_duplex; uint32_t negotiation_complete; uint64_t change_sequence; } os_net_link_state;
typedef struct os_net_event { uint32_t kind; uint32_t dropped_packets; os_net_link_state link; } os_net_event;
typedef struct os_net_packet_lease os_net_packet_lease;
typedef struct os_net_rx_view { const uint8_t *bytes; uint32_t length_bytes; uint32_t metadata_mask; uint64_t monotonic_ns; } os_net_rx_view;
typedef struct os_net_session os_net_session;
typedef struct os_net_tx_result { os_completion_header completion; uint32_t completed_packets; uint32_t uncertain_packets; } os_net_tx_result;
typedef struct os_net_tx_view { uint8_t *bytes; uint32_t capacity_bytes; uint32_t length_bytes; } os_net_tx_view;

os_result os_net_acquire_tx_packet(os_net_session *net, uint32_t capacity_bytes, os_net_packet_lease **out);
os_result os_net_close(os_net_session *net, os_deadline deadline);
os_result os_net_configure_link(os_net_session *net, const os_net_config *config);
os_result os_net_controller_open(const char *path, uint32_t open_flags, os_net_session **out);
os_result os_net_get_caps(os_net_session *net, os_net_caps *out);
os_result os_net_get_link_state(os_net_session *net, os_net_link_state *out);
os_result os_net_get_rx_view(os_net_packet_lease *packet, os_net_rx_view *out);
os_result os_net_get_tx_view(os_net_packet_lease *packet, os_net_tx_view *out);
os_result os_net_receive_packet(os_net_session *net, os_deadline deadline, os_net_packet_lease **out);
os_result os_net_release(os_net_session *net);
os_result os_net_release_packet(os_net_packet_lease *packet);
os_result os_net_request_get_result(os_request *request, os_net_tx_result *out);
os_result os_net_submit_packet(os_net_session *net, os_net_packet_lease *packet, uint32_t length_bytes, const os_submit_options *options, os_net_completion completion, void *context, os_request **out);
os_result os_net_subscribe(os_net_session *net, os_net_callback callback, void *context, os_subscription **out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
