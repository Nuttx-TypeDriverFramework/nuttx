/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_TYPES_H
#define __INCLUDE_NUTTX_TYPED_TYPES_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#define OS_TYPED_ALIGNAS(n) alignas(n)
#define OS_TYPED_STATIC_ASSERT(e, m) static_assert(e, m)
#define OS_TYPED_ALIGNOF(t) alignof(t)
#else
#define OS_TYPED_ALIGNAS(n) _Alignas(n)
#define OS_TYPED_STATIC_ASSERT(e, m) _Static_assert(e, m)
#define OS_TYPED_ALIGNOF(t) _Alignof(t)
#endif

typedef uint64_t os_device_id;
typedef uint64_t os_request_id;
typedef uint64_t os_session_id;
typedef uint32_t os_resource_id;
typedef uint32_t os_descriptor_id;
typedef uint32_t os_family_id;
typedef uint32_t os_module_id;
typedef uint32_t os_profile_id;
typedef uint64_t os_epoch;

#define OS_OK 0u
#define OS_PENDING 1u
#define OS_BUSY 2u
#define OS_NO_MEMORY 3u
#define OS_INVALID_ARGUMENT 4u
#define OS_NOT_FOUND 5u
#define OS_TYPE_MISMATCH 6u
#define OS_VERSION_MISMATCH 7u
#define OS_PERMISSION_DENIED 8u
#define OS_UNSUPPORTED 9u
#define OS_TIMEOUT 10u
#define OS_CANCELLED 11u
#define OS_REMOVED 12u
#define OS_IO_ERROR 13u
#define OS_UNAVAILABLE 14u
#define OS_CONFIG_CONFLICT 15u
#define OS_INVALID_CONTEXT 16u
#define OS_PARTIAL_FAILURE 17u
#define OS_DOMAIN_CORE 1u
#define OS_DOMAIN_CAN 2u
#define OS_DOMAIN_SPI 3u
#define OS_DOMAIN_I2C 4u
#define OS_DOMAIN_UART 5u
#define OS_DOMAIN_GPIO 6u
#define OS_DOMAIN_TIMER 7u
#define OS_DOMAIN_PWM 8u
#define OS_DOMAIN_ADC 9u
#define OS_DOMAIN_DAC 10u
#define OS_DOMAIN_STORAGE 11u
#define OS_DOMAIN_NET 12u
#define OS_DOMAIN_USB 13u
#define OS_DOMAIN_DISPLAY 14u
#define OS_DOMAIN_CAMERA 15u
#define OS_DOMAIN_AUDIO 16u
#define OS_DOMAIN_SENSOR 17u
#define OS_DOMAIN_RTC 18u
#define OS_DOMAIN_WDT 19u
#define OS_DOMAIN_ENTROPY 20u
#define OS_DOMAIN_CRC 21u
#define OS_DOMAIN_MEMORY 22u
#define OS_DOMAIN_PLATFORM 23u
#define OS_RESULT_PARTIAL 1u
#define OS_RESULT_BUFFER_RETAINED 2u
#define OS_RESULT_CONTEXT_RETAINED 4u
#define OS_BUFFER_BORROW 0u
#define OS_BUFFER_COPY_TX 1u
#define OS_PRIORITY_DEFAULT 0u
#define OS_PRIORITY_LOW 1u
#define OS_PRIORITY_NORMAL 2u
#define OS_PRIORITY_HIGH 3u
#define OS_OPEN_CONFIG_OWNER 1u
#define OS_OPEN_SHARED 2u
#define OS_RATE_GOAL_EXACT 1u
#define OS_RATE_GOAL_CEILING 2u

typedef struct
{
  uint32_t code;
  uint16_t domain;
  uint16_t flags;
  uint32_t detail;
} os_result;
OS_TYPED_STATIC_ASSERT(sizeof(os_result) == 12, "os_result size");
OS_TYPED_STATIC_ASSERT(OS_TYPED_ALIGNOF(os_result) == 4, "os_result align");
OS_TYPED_STATIC_ASSERT(offsetof(os_result, code) == 0, "os_result.code offset");
OS_TYPED_STATIC_ASSERT(offsetof(os_result, domain) == 4, "os_result.domain offset");
OS_TYPED_STATIC_ASSERT(offsetof(os_result, flags) == 6, "os_result.flags offset");
OS_TYPED_STATIC_ASSERT(offsetof(os_result, detail) == 8, "os_result.detail offset");

typedef struct
{
  uint32_t kind;
  os_resource_id id;
} os_resource_key;
OS_TYPED_STATIC_ASSERT(sizeof(os_resource_key) == 8, "os_resource_key size");
OS_TYPED_STATIC_ASSERT(OS_TYPED_ALIGNOF(os_resource_key) == 4, "os_resource_key align");
OS_TYPED_STATIC_ASSERT(offsetof(os_resource_key, kind) == 0, "os_resource_key.kind offset");
OS_TYPED_STATIC_ASSERT(offsetof(os_resource_key, id) == 4, "os_resource_key.id offset");

typedef struct
{
  OS_TYPED_ALIGNAS(8) uint64_t monotonic_ns;
} os_deadline;
OS_TYPED_STATIC_ASSERT(sizeof(os_deadline) == 8, "os_deadline size");
OS_TYPED_STATIC_ASSERT(OS_TYPED_ALIGNOF(os_deadline) == 8, "os_deadline align");
OS_TYPED_STATIC_ASSERT(offsetof(os_deadline, monotonic_ns) == 0, "os_deadline.monotonic_ns offset");

typedef struct
{
  uint8_t bytes[16];
} os_interface_id;
OS_TYPED_STATIC_ASSERT(sizeof(os_interface_id) == 16, "os_interface_id size");
OS_TYPED_STATIC_ASSERT(OS_TYPED_ALIGNOF(os_interface_id) == 1, "os_interface_id align");
OS_TYPED_STATIC_ASSERT(offsetof(os_interface_id, bytes) == 0, "os_interface_id.bytes offset");

typedef struct
{
  uint32_t abi_size;
  uint16_t abi_major;
  uint16_t abi_minor;
} os_abi_header;
OS_TYPED_STATIC_ASSERT(sizeof(os_abi_header) == 8, "os_abi_header size");
OS_TYPED_STATIC_ASSERT(OS_TYPED_ALIGNOF(os_abi_header) == 4, "os_abi_header align");
OS_TYPED_STATIC_ASSERT(offsetof(os_abi_header, abi_size) == 0, "os_abi_header.abi_size offset");
OS_TYPED_STATIC_ASSERT(offsetof(os_abi_header, abi_major) == 4, "os_abi_header.abi_major offset");
OS_TYPED_STATIC_ASSERT(offsetof(os_abi_header, abi_minor) == 6, "os_abi_header.abi_minor offset");

typedef struct
{
  os_abi_header abi;
  os_deadline deadline;
  uint32_t flags;
  uint32_t reserved;
} os_device_open_options;
OS_TYPED_STATIC_ASSERT(sizeof(os_device_open_options) == 24, "os_device_open_options size");
OS_TYPED_STATIC_ASSERT(OS_TYPED_ALIGNOF(os_device_open_options) == 8, "os_device_open_options align");
OS_TYPED_STATIC_ASSERT(offsetof(os_device_open_options, abi) == 0, "os_device_open_options.abi offset");
OS_TYPED_STATIC_ASSERT(offsetof(os_device_open_options, deadline) == 8, "os_device_open_options.deadline offset");
OS_TYPED_STATIC_ASSERT(offsetof(os_device_open_options, flags) == 16, "os_device_open_options.flags offset");
OS_TYPED_STATIC_ASSERT(offsetof(os_device_open_options, reserved) == 20, "os_device_open_options.reserved offset");

typedef struct
{
  os_abi_header abi;
  os_deadline deadline;
  uint32_t buffer_policy;
  uint32_t priority;
  uint32_t flags;
  uint32_t reserved;
} os_submit_options;
OS_TYPED_STATIC_ASSERT(sizeof(os_submit_options) == 32, "os_submit_options size");
OS_TYPED_STATIC_ASSERT(OS_TYPED_ALIGNOF(os_submit_options) == 8, "os_submit_options align");
OS_TYPED_STATIC_ASSERT(offsetof(os_submit_options, abi) == 0, "os_submit_options.abi offset");
OS_TYPED_STATIC_ASSERT(offsetof(os_submit_options, deadline) == 8, "os_submit_options.deadline offset");
OS_TYPED_STATIC_ASSERT(offsetof(os_submit_options, buffer_policy) == 16, "os_submit_options.buffer_policy offset");
OS_TYPED_STATIC_ASSERT(offsetof(os_submit_options, priority) == 20, "os_submit_options.priority offset");
OS_TYPED_STATIC_ASSERT(offsetof(os_submit_options, flags) == 24, "os_submit_options.flags offset");
OS_TYPED_STATIC_ASSERT(offsetof(os_submit_options, reserved) == 28, "os_submit_options.reserved offset");

typedef struct
{
  os_abi_header abi;
  OS_TYPED_ALIGNAS(8) os_request_id request_id;
  os_result result;
  uint32_t reserved;
} os_completion_header;
OS_TYPED_STATIC_ASSERT(sizeof(os_completion_header) == 32, "os_completion_header size");
OS_TYPED_STATIC_ASSERT(OS_TYPED_ALIGNOF(os_completion_header) == 8, "os_completion_header align");
OS_TYPED_STATIC_ASSERT(offsetof(os_completion_header, abi) == 0, "os_completion_header.abi offset");
OS_TYPED_STATIC_ASSERT(offsetof(os_completion_header, request_id) == 8, "os_completion_header.request_id offset");
OS_TYPED_STATIC_ASSERT(offsetof(os_completion_header, result) == 16, "os_completion_header.result offset");
OS_TYPED_STATIC_ASSERT(offsetof(os_completion_header, reserved) == 28, "os_completion_header.reserved offset");

typedef struct
{
  os_completion_header completion;
  uint32_t family_operation;
  uint32_t reserved;
} os_request_result;
OS_TYPED_STATIC_ASSERT(sizeof(os_request_result) == 40, "os_request_result size");
OS_TYPED_STATIC_ASSERT(OS_TYPED_ALIGNOF(os_request_result) == 8, "os_request_result align");
OS_TYPED_STATIC_ASSERT(offsetof(os_request_result, completion) == 0, "os_request_result.completion offset");
OS_TYPED_STATIC_ASSERT(offsetof(os_request_result, family_operation) == 32, "os_request_result.family_operation offset");
OS_TYPED_STATIC_ASSERT(offsetof(os_request_result, reserved) == 36, "os_request_result.reserved offset");

typedef struct os_request os_request;
typedef struct os_subscription os_subscription;
typedef struct os_unknown os_unknown;
typedef struct os_interface_ref os_interface_ref;

static const os_interface_id OS_INTERFACE_CAN = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x01 } };
static const os_interface_id OS_INTERFACE_SPI = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x02 } };
static const os_interface_id OS_INTERFACE_I2C = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x03 } };
static const os_interface_id OS_INTERFACE_UART = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x04 } };
static const os_interface_id OS_INTERFACE_GPIO = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x05 } };
static const os_interface_id OS_INTERFACE_TIMER = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x06 } };
static const os_interface_id OS_INTERFACE_PWM = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x07 } };
static const os_interface_id OS_INTERFACE_ADC = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x08 } };
static const os_interface_id OS_INTERFACE_DAC = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x09 } };
static const os_interface_id OS_INTERFACE_SD_HOST = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x0a } };
static const os_interface_id OS_INTERFACE_BLOCK = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x0b } };
static const os_interface_id OS_INTERFACE_MTD = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x0c } };
static const os_interface_id OS_INTERFACE_QSPI = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x0d } };
static const os_interface_id OS_INTERFACE_FMC = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x0e } };
static const os_interface_id OS_INTERFACE_NET = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x0f } };
static const os_interface_id OS_INTERFACE_USB_HOST = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x10 } };
static const os_interface_id OS_INTERFACE_USB_INTERFACE = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x11 } };
static const os_interface_id OS_INTERFACE_USB_ENDPOINT = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x12 } };
static const os_interface_id OS_INTERFACE_USB_DEVICE = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x13 } };
static const os_interface_id OS_INTERFACE_DISPLAY = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x14 } };
static const os_interface_id OS_INTERFACE_CAMERA = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x15 } };
static const os_interface_id OS_INTERFACE_AUDIO = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x16 } };
static const os_interface_id OS_INTERFACE_SENSOR = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x17 } };
static const os_interface_id OS_INTERFACE_RTC = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x18 } };
static const os_interface_id OS_INTERFACE_WATCHDOG = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x19 } };
static const os_interface_id OS_INTERFACE_ENTROPY = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x1a } };
static const os_interface_id OS_INTERFACE_CRC = { { 0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79, 0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x1b } };

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_ALIGNAS
#undef OS_TYPED_STATIC_ASSERT
#undef OS_TYPED_ALIGNOF

#endif
