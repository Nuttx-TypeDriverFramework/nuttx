/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_USB_HOST_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_USB_HOST_H

typedef struct os_dma_mapping_info os_dma_mapping_info;
typedef struct os_usb_host_backend_notice os_usb_host_backend_notice;
typedef struct os_usb_host_backend_ops os_usb_host_backend_ops;
typedef struct os_usb_host_backend_plan os_usb_host_backend_plan;
typedef struct os_usb_host_caps os_usb_host_caps;
typedef struct os_usb_host_endpoint_config os_usb_host_endpoint_config;
typedef struct os_usb_host_timebase_sample os_usb_host_timebase_sample;
typedef struct os_usb_iso_packet os_usb_iso_packet;
typedef struct os_usb_iso_packet_result os_usb_iso_packet_result;
typedef struct os_usb_setup os_usb_setup;

#include <nuttx/typed/memory.h>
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

typedef struct os_usb_host_backend_notice { os_request_id marker; os_result status; uint64_t completed_units; uint64_t uncertain_units; uint32_t notice_kind; uint32_t unit_kind; } os_usb_host_backend_notice;
typedef struct os_usb_host_backend_ops { os_abi_header abi; os_result (*describe)(void *context, os_usb_host_caps *out); os_result (*initialize)(void *context, os_descriptor_id descriptor); os_result (*start)(void *context, const os_usb_host_backend_plan *plan); os_result (*request_stop)(void *context, os_request_id marker); os_result (*configure_endpoint)(void *context, const os_usb_host_endpoint_config *config); os_result (*activate_endpoint)(void *context, uint64_t endpoint_marker); os_result (*deactivate_endpoint)(void *context, uint64_t endpoint_marker, os_deadline deadline); os_result (*set_port_power)(void *context, uint32_t port, uint32_t enabled); os_result (*reset_port)(void *context, uint32_t port); os_result (*clear_halt)(void *context, uint32_t device_address, uint32_t endpoint_address); os_result (*shutdown)(void *context); } os_usb_host_backend_ops;
typedef struct os_usb_host_backend_plan { os_abi_header abi; os_request_id marker; os_epoch report_epoch; uint32_t route; uint32_t direction; uint8_t *cpu_bytes; uint32_t length_bytes; os_dma_mapping_info dma; os_usb_host_endpoint_config endpoint; uint64_t first_microframe; uint64_t timebase_generation; uint32_t first_raw_counter; uint32_t reserved_timebase; uint32_t transfer_flags; uint32_t schedule_mode; os_usb_setup setup; uint32_t device_address; uint32_t endpoint_address; uint32_t transfer_type; uint32_t packet_count; const os_usb_iso_packet *packets; } os_usb_host_backend_plan;
typedef struct os_usb_host_timebase_sample { os_abi_header abi; uint64_t generation; uint32_t raw_counter; uint32_t counter_bits; uint32_t microframes_per_tick; uint32_t minimum_lead_microframes; uint32_t valid; uint32_t reserved; } os_usb_host_timebase_sample;

os_result os_usb_host_backend_register(os_descriptor_id descriptor, const os_usb_host_backend_ops *ops, void *context);
os_result os_usb_host_backend_report(os_descriptor_id descriptor, const os_usb_host_backend_notice *notice);
os_result os_usb_host_backend_report_iso(os_descriptor_id host, os_request_id marker, uint32_t packet_index, const os_usb_iso_packet_result *result);
os_result os_usb_host_backend_report_port(os_descriptor_id host, uint32_t port_number, uint32_t connected, uint32_t speed);
os_result os_usb_host_backend_report_timebase(os_descriptor_id host, const os_usb_host_timebase_sample *sample);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
