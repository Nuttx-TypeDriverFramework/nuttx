/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_USB_DEVICE_H
#define __INCLUDE_NUTTX_TYPED_USB_DEVICE_H

typedef struct os_usb_class_desc os_usb_class_desc;
typedef struct os_usb_control_token os_usb_control_token;
typedef struct os_usb_device_caps os_usb_device_caps;
typedef struct os_usb_device_endpoint os_usb_device_endpoint;
typedef struct os_usb_device_endpoint_config os_usb_device_endpoint_config;
typedef struct os_usb_device_endpoint_desc os_usb_device_endpoint_desc;
typedef struct os_usb_device_event os_usb_device_event;
typedef struct os_usb_device_session os_usb_device_session;
typedef struct os_usb_device_transfer os_usb_device_transfer;
typedef struct os_usb_device_transfer_result os_usb_device_transfer_result;
typedef struct os_usb_setup os_usb_setup;

#include <nuttx/typed/types.h>
#include <nuttx/typed/usb-host.h>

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

typedef struct os_usb_class_desc { os_abi_header abi; const uint8_t *descriptor_bytes; uint32_t descriptor_length_bytes; uint32_t configuration_value; uint32_t first_interface; uint32_t interface_count; } os_usb_class_desc;
typedef struct os_usb_control_token os_usb_control_token;
typedef void (*os_usb_device_callback)(void *context, const os_usb_device_event *event);
typedef struct os_usb_device_caps { os_abi_header abi; uint32_t speed_mask; uint32_t capability_mask; uint32_t endpoint_type_mask; uint32_t max_transfer_bytes; uint32_t max_endpoints; } os_usb_device_caps;
typedef void (*os_usb_device_completion)(void *context, os_request_id id, const os_usb_device_transfer_result *result);
typedef struct os_usb_device_endpoint os_usb_device_endpoint;
typedef struct os_usb_device_endpoint_config { os_abi_header abi; uint64_t endpoint_marker; uint32_t bus_generation; uint32_t speed; uint32_t configuration_value; uint32_t interface_number; uint32_t alternate_number; uint32_t endpoint_address; uint32_t transfer_type; uint32_t max_packet_bytes; uint32_t transactions_per_microframe; uint32_t interval_microframes; } os_usb_device_endpoint_config;
typedef struct os_usb_device_endpoint_desc { os_abi_header abi; uint8_t address; uint8_t transfer_type; uint16_t max_packet_bytes; uint32_t interval_microframes; uint32_t configuration_value; uint32_t interface_number; uint32_t alternate_number; uint32_t transactions_per_microframe; } os_usb_device_endpoint_desc;
typedef struct os_usb_device_event { uint32_t kind; uint32_t bus_generation; os_usb_setup setup; os_usb_control_token *control; } os_usb_device_event;
typedef struct os_usb_device_session os_usb_device_session;
typedef struct os_usb_device_transfer { os_abi_header abi; uint8_t *buffer; uint32_t length_bytes; uint32_t flags; } os_usb_device_transfer;
typedef struct os_usb_device_transfer_result { os_completion_header completion; uint32_t actual_bytes; uint32_t bus_generation; } os_usb_device_transfer_result;

os_result os_usb_control_release(os_usb_control_token *control);
os_result os_usb_control_stall(os_usb_control_token *control);
os_result os_usb_control_submit_reply(os_usb_control_token *control, const os_usb_device_transfer *transfer, const os_submit_options *options, os_usb_device_completion completion, void *context, os_request **out);
os_result os_usb_device_bind_class(os_usb_device_session *device, const os_usb_class_desc *desc);
os_result os_usb_device_close(os_usb_device_session *device, os_deadline deadline);
os_result os_usb_device_disable(os_usb_device_session *device, os_deadline deadline);
os_result os_usb_device_enable(os_usb_device_session *device);
os_result os_usb_device_endpoint_close(os_usb_device_endpoint *endpoint, os_deadline deadline);
os_result os_usb_device_endpoint_release(os_usb_device_endpoint *endpoint);
os_result os_usb_device_endpoint_submit(os_usb_device_endpoint *endpoint, const os_usb_device_transfer *transfer, const os_submit_options *options, os_usb_device_completion completion, void *context, os_request **out);
os_result os_usb_device_get_caps(os_usb_device_session *device, os_usb_device_caps *out);
os_result os_usb_device_open(const char *path, uint32_t open_flags, os_usb_device_session **out);
os_result os_usb_device_open_endpoint(os_usb_device_session *device, const os_usb_device_endpoint_desc *desc, os_usb_device_endpoint **out);
os_result os_usb_device_release(os_usb_device_session *device);
os_result os_usb_device_request_get_result(os_request *request, os_usb_device_transfer_result *out);
os_result os_usb_device_subscribe(os_usb_device_session *device, os_usb_device_callback callback, void *context, os_subscription **out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
