/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_USB_DEVICE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_USB_DEVICE_H

typedef struct os_dma_mapping_info os_dma_mapping_info;
typedef struct os_usb_device_backend_notice os_usb_device_backend_notice;
typedef struct os_usb_device_backend_ops os_usb_device_backend_ops;
typedef struct os_usb_device_backend_plan os_usb_device_backend_plan;
typedef struct os_usb_device_caps os_usb_device_caps;
typedef struct os_usb_device_endpoint_config os_usb_device_endpoint_config;
typedef struct os_usb_setup os_usb_setup;

#include <nuttx/typed/memory.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/usb-device.h>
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

typedef struct os_usb_device_backend_notice { os_request_id marker; os_result status; uint64_t completed_units; uint64_t uncertain_units; uint32_t notice_kind; uint32_t unit_kind; } os_usb_device_backend_notice;
typedef struct os_usb_device_backend_ops { os_abi_header abi; os_result (*describe)(void *context, os_usb_device_caps *out); os_result (*initialize)(void *context, os_descriptor_id descriptor); os_result (*start)(void *context, const os_usb_device_backend_plan *plan); os_result (*request_stop)(void *context, os_request_id marker); os_result (*configure_endpoint)(void *context, const os_usb_device_endpoint_config *config); os_result (*activate_endpoint)(void *context, uint64_t endpoint_marker); os_result (*deactivate_endpoint)(void *context, uint64_t endpoint_marker, os_deadline deadline); os_result (*set_connected)(void *context, uint32_t connected); os_result (*apply_address)(void *context, uint32_t address); os_result (*set_halt)(void *context, uint32_t endpoint_address, uint32_t halted); os_result (*shutdown)(void *context); } os_usb_device_backend_ops;
typedef struct os_usb_device_backend_plan { os_abi_header abi; os_request_id marker; os_epoch report_epoch; uint32_t route; uint32_t direction; uint8_t *cpu_bytes; uint32_t length_bytes; os_dma_mapping_info dma; os_usb_device_endpoint_config endpoint; uint32_t endpoint_address; uint32_t transfer_type; uint32_t bus_generation; uint32_t flags; } os_usb_device_backend_plan;

os_result os_usb_device_backend_apply_address(os_descriptor_id device, uint32_t address);
os_result os_usb_device_backend_register(os_descriptor_id descriptor, const os_usb_device_backend_ops *ops, void *context);
os_result os_usb_device_backend_report(os_descriptor_id descriptor, const os_usb_device_backend_notice *notice);
os_result os_usb_device_backend_report_bus(os_descriptor_id device, uint32_t event_kind, uint32_t bus_generation);
os_result os_usb_device_backend_report_setup(os_descriptor_id device, const os_usb_setup *setup, uint32_t bus_generation);
os_result os_usb_device_backend_set_halt(os_descriptor_id device, uint32_t endpoint_address, uint32_t halted);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
