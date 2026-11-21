/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_DIAGNOSTICS_H
#define __INCLUDE_NUTTX_TYPED_DIAGNOSTICS_H

typedef struct os_contract_info os_contract_info;
typedef struct os_device_diagnostics os_device_diagnostics;

#include <nuttx/typed/types.h>

#define OS_MODULE_ADC 17u
#define OS_MODULE_AUDIO 27u
#define OS_MODULE_BLOCK 20u
#define OS_MODULE_BSP_PORTING 3u
#define OS_MODULE_CAMERA 26u
#define OS_MODULE_CAN 10u
#define OS_MODULE_CONSOLE_SHELL 35u
#define OS_MODULE_CRC 32u
#define OS_MODULE_C_API 1u
#define OS_MODULE_DAC 18u
#define OS_MODULE_DEVICE_NAMESPACE 2u
#define OS_MODULE_DISPLAY 25u
#define OS_MODULE_ENTROPY 31u
#define OS_MODULE_ETHERNET 22u
#define OS_MODULE_FMC_MEMORY 33u
#define OS_MODULE_GPIO 14u
#define OS_MODULE_HOST_CONFIG_COMPILER 36u
#define OS_MODULE_I2C 12u
#define OS_MODULE_MEMORY_MASTER_DMA 8u
#define OS_MODULE_MTD 21u
#define OS_MODULE_PLATFORM_DESCRIPTION 9u
#define OS_MODULE_PLATFORM_PROVIDERS 7u
#define OS_MODULE_PWM 16u
#define OS_MODULE_QSPI_OSPI 34u
#define OS_MODULE_REQUEST_LIFECYCLE 5u
#define OS_MODULE_RESOURCE_STARTUP_PM 6u
#define OS_MODULE_RTC 29u
#define OS_MODULE_RUNTIME_SERVICES 4u
#define OS_MODULE_SDMMC 19u
#define OS_MODULE_SENSORS 28u
#define OS_MODULE_SPI 11u
#define OS_MODULE_TIMER 15u
#define OS_MODULE_UART 13u
#define OS_MODULE_USB_DEVICE 24u
#define OS_MODULE_USB_HOST 23u
#define OS_MODULE_WATCHDOG 30u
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

typedef struct os_contract_info { os_abi_header abi; uint16_t contract_major; uint16_t contract_minor; os_module_id module_id; uint64_t capabilities; } os_contract_info;
typedef struct os_device_diagnostics { os_abi_header abi; os_device_id device; os_epoch epoch; uint64_t accepted_requests; uint64_t completed_requests; uint64_t rx_overflow; uint64_t callback_pending; uint32_t request_slots_used; uint32_t request_slots_high_water; } os_device_diagnostics;

os_result os_contract_get_info(os_module_id module_id, os_contract_info *out);
os_result os_device_get_diagnostics(os_device_id device, os_device_diagnostics *out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
