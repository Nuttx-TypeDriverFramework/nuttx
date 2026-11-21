/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_DEVICE_H
#define __INCLUDE_NUTTX_TYPED_DEVICE_H

typedef struct os_device_info os_device_info;
typedef struct os_device_interface_info os_device_interface_info;
typedef struct os_platform_config_owner os_platform_config_owner;
typedef struct os_registry_event os_registry_event;

#include <nuttx/typed/types.h>

#define OS_DEVICE_ROLE_PRIMARY 1u
#define OS_DEVICE_ROLE_PROVIDER 0u
#define OS_DEVICE_ROLE_USB_ENDPOINT 3u
#define OS_DEVICE_ROLE_USB_INTERFACE 2u
#define OS_DEVICE_STATE_FAILED 7u
#define OS_DEVICE_STATE_INITIALIZING 2u
#define OS_DEVICE_STATE_READY 3u
#define OS_DEVICE_STATE_RECONFIGURING 8u
#define OS_DEVICE_STATE_REGISTERED 1u
#define OS_DEVICE_STATE_REMOVED 6u
#define OS_DEVICE_STATE_REMOVING 5u
#define OS_DEVICE_STATE_SUSPENDED 4u
#define OS_FAMILY_ADC 8u
#define OS_FAMILY_AUDIO 22u
#define OS_FAMILY_BLOCK 11u
#define OS_FAMILY_CAMERA 21u
#define OS_FAMILY_CAN 1u
#define OS_FAMILY_CRC 27u
#define OS_FAMILY_DAC 9u
#define OS_FAMILY_DISPLAY 20u
#define OS_FAMILY_ENTROPY 26u
#define OS_FAMILY_FMC 14u
#define OS_FAMILY_GPIO 5u
#define OS_FAMILY_I2C 3u
#define OS_FAMILY_MTD 12u
#define OS_FAMILY_NET 15u
#define OS_FAMILY_NONE 0u
#define OS_FAMILY_PWM 7u
#define OS_FAMILY_QSPI 13u
#define OS_FAMILY_RTC 24u
#define OS_FAMILY_SD_HOST 10u
#define OS_FAMILY_SENSOR 23u
#define OS_FAMILY_SPI 2u
#define OS_FAMILY_TIMER 6u
#define OS_FAMILY_UART 4u
#define OS_FAMILY_USB_DEVICE 19u
#define OS_FAMILY_USB_ENDPOINT 18u
#define OS_FAMILY_USB_HOST 16u
#define OS_FAMILY_USB_INTERFACE 17u
#define OS_FAMILY_WATCHDOG 25u
#define OS_REGISTRY_EVENT_ADDED 1u
#define OS_REGISTRY_EVENT_READY 2u
#define OS_REGISTRY_EVENT_REMOVED 4u
#define OS_REGISTRY_EVENT_STATE_CHANGED 3u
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

typedef struct os_device_info { os_abi_header abi; OS_TYPED_HEADER_ALIGNAS(8) os_device_id device_id; uint64_t generation; os_descriptor_id descriptor_id; uint16_t family_domain; uint16_t state; os_epoch configuration_epoch; uint32_t interface_count; uint32_t alias_count; } os_device_info;
typedef struct os_device_interface_info { os_abi_header abi; os_interface_id interface_id; uint16_t interface_major; uint16_t interface_minor; uint32_t flags; } os_device_interface_info;
typedef struct os_platform_config_owner os_platform_config_owner;
typedef void (*os_registry_callback)(void *context, const os_registry_event *event);
typedef struct os_registry_event { os_abi_header abi; os_device_info device; uint32_t event_kind; uint32_t reserved; } os_registry_event;

os_result os_device_close(os_unknown *object, os_deadline deadline);
os_result os_device_get_alias(os_device_id device_id, uint64_t generation, uint32_t index, char *utf8, uint32_t capacity, uint32_t *out_required);
os_result os_device_get_info(os_device_id device_id, uint64_t generation, os_device_info *out);
os_result os_device_get_interface(os_device_id device_id, uint64_t generation, uint32_t index, os_device_interface_info *out);
os_result os_device_lookup(const char *path, os_device_info *out);
os_result os_device_open(const char *path, const os_device_open_options *options, os_unknown **out);
os_result os_device_open_checked(const char *path, os_device_id expected_device, uint64_t expected_generation, const os_device_open_options *options, os_unknown **out);
os_result os_interface_ref_close(os_interface_ref *view, os_deadline deadline);
os_result os_interface_ref_get_info(os_interface_ref *view, os_device_interface_info *out);
os_result os_interface_ref_get_session_id(os_interface_ref *view, os_session_id *out);
os_result os_interface_ref_release(os_interface_ref *view);
os_result os_interface_ref_retain(os_interface_ref *view);
os_result os_platform_config_owner_acquire(os_deadline deadline, os_platform_config_owner **out);
os_result os_platform_config_owner_release(os_platform_config_owner *owner);
os_result os_registry_subscribe(uint32_t event_mask, os_registry_callback callback, void *context, os_subscription **out);
os_result os_unknown_get_info(os_unknown *object, os_device_info *out);
os_result os_unknown_get_session_id(os_unknown *object, os_session_id *out);
os_result os_unknown_query_interface(os_unknown *object, const os_interface_id *interface_id, uint16_t major, uint16_t minimum_minor, os_interface_ref **out);
os_result os_unknown_release(os_unknown *object);
os_result os_unknown_retain(os_unknown *object);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
