/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_USB_HOST_H
#define __INCLUDE_NUTTX_TYPED_USB_HOST_H

typedef struct os_usb_device_info os_usb_device_info;
typedef struct os_usb_endpoint_info os_usb_endpoint_info;
typedef struct os_usb_endpoint_session os_usb_endpoint_session;
typedef struct os_usb_host_caps os_usb_host_caps;
typedef struct os_usb_host_endpoint_config os_usb_host_endpoint_config;
typedef struct os_usb_host_session os_usb_host_session;
typedef struct os_usb_interface_session os_usb_interface_session;
typedef struct os_usb_iso_packet os_usb_iso_packet;
typedef struct os_usb_iso_packet_result os_usb_iso_packet_result;
typedef struct os_usb_iso_submit_options os_usb_iso_submit_options;
typedef struct os_usb_setup os_usb_setup;
typedef struct os_usb_topology_event os_usb_topology_event;
typedef struct os_usb_transfer os_usb_transfer;
typedef struct os_usb_transfer_result os_usb_transfer_result;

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

typedef struct os_usb_device_info { os_device_id device_id; uint64_t generation; uint16_t vendor_id; uint16_t product_id; uint8_t address; uint8_t speed; uint8_t configuration; uint8_t reserved; } os_usb_device_info;
typedef struct os_usb_endpoint_info { os_abi_header abi; uint8_t endpoint_address; uint8_t transfer_type; uint16_t max_packet_bytes; uint32_t interval_microframes; uint32_t max_transfer_bytes; } os_usb_endpoint_info;
typedef struct os_usb_endpoint_session os_usb_endpoint_session;
typedef struct os_usb_host_caps { os_abi_header abi; uint32_t speed_mask; uint32_t capability_mask; uint32_t transfer_type_mask; uint32_t max_transfer_bytes; uint32_t max_iso_packets; } os_usb_host_caps;
typedef void (*os_usb_host_completion)(void *context, os_request_id id, const os_usb_transfer_result *result);
typedef struct os_usb_host_endpoint_config { os_abi_header abi; uint64_t endpoint_marker; uint64_t device_generation; uint32_t device_address; uint32_t speed; uint32_t endpoint_address; uint32_t transfer_type; uint32_t max_packet_bytes; uint32_t transactions_per_microframe; uint32_t interval_microframes; uint32_t reserved; } os_usb_host_endpoint_config;
typedef struct os_usb_host_session os_usb_host_session;
typedef struct os_usb_interface_session os_usb_interface_session;
typedef struct os_usb_iso_packet { uint32_t offset_bytes; uint32_t requested_bytes; } os_usb_iso_packet;
typedef struct os_usb_iso_packet_result { uint32_t actual_bytes; os_result status; } os_usb_iso_packet_result;
typedef struct os_usb_iso_submit_options os_usb_iso_submit_options;
typedef struct os_usb_setup { uint8_t request_type; uint8_t request; uint16_t value; uint16_t index; uint16_t length; } os_usb_setup;
typedef void (*os_usb_topology_callback)(void *context, const os_usb_topology_event *event);
typedef struct os_usb_topology_event { uint32_t kind; uint32_t reserved; os_usb_device_info device; } os_usb_topology_event;
typedef struct os_usb_transfer { os_abi_header abi; uint8_t *buffer; uint32_t length_bytes; uint32_t flags; } os_usb_transfer;
typedef struct os_usb_transfer_result { os_completion_header completion; uint32_t actual_bytes; uint32_t packet_count; } os_usb_transfer_result;

os_result os_usb_endpoint_clear_halt(os_usb_endpoint_session *endpoint, os_deadline deadline);
os_result os_usb_endpoint_close(os_usb_endpoint_session *endpoint, os_deadline deadline);
os_result os_usb_endpoint_get_info(os_usb_endpoint_session *endpoint, os_usb_endpoint_info *out);
os_result os_usb_endpoint_release(os_usb_endpoint_session *endpoint);
os_result os_usb_endpoint_submit(os_usb_endpoint_session *endpoint, const os_usb_transfer *transfer, const os_submit_options *options, os_usb_host_completion completion, void *context, os_request **out);
os_result os_usb_endpoint_submit_iso(os_usb_endpoint_session *endpoint, const os_usb_transfer *transfer, const os_usb_iso_packet *packets, uint32_t packet_count, const os_usb_iso_submit_options *options, os_usb_host_completion completion, void *context, os_request **out);
os_result os_usb_host_close(os_usb_host_session *host, os_deadline deadline);
os_result os_usb_host_control_submit(os_usb_interface_session *interface, const os_usb_setup *setup, const os_usb_transfer *transfer, const os_submit_options *options, os_usb_host_completion completion, void *context, os_request **out);
os_result os_usb_host_get_caps(os_usb_host_session *host, os_usb_host_caps *out);
os_result os_usb_host_get_device(os_device_id device, os_usb_device_info *out);
os_result os_usb_host_get_microframe(os_usb_host_session *host, uint64_t *out_microframe);
os_result os_usb_host_open(const char *path, uint32_t open_flags, os_usb_host_session **out);
os_result os_usb_host_release(os_usb_host_session *host);
os_result os_usb_host_request_get_iso_results(os_request *request, os_usb_iso_packet_result *results, uint32_t capacity, uint32_t *out_count);
os_result os_usb_host_request_get_result(os_request *request, os_usb_transfer_result *out);
os_result os_usb_host_request_get_schedule(os_request *request, uint64_t *out_first_microframe);
os_result os_usb_host_subscribe_topology(os_usb_host_session *host, os_usb_topology_callback callback, void *context, os_subscription **out);
os_result os_usb_interface_close(os_usb_interface_session *interface, os_deadline deadline);
os_result os_usb_interface_release(os_usb_interface_session *interface);
os_result os_usb_open_endpoint(os_usb_interface_session *interface, uint32_t endpoint_address, os_usb_endpoint_session **out);
os_result os_usb_open_interface(os_device_id device, uint32_t interface_number, os_usb_interface_session **out);
os_result os_usb_set_alternate(os_usb_interface_session *interface, uint32_t alternate, os_deadline deadline);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
