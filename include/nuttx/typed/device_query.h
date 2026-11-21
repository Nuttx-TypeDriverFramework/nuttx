/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_DEVICE_QUERY_H
#define __INCLUDE_NUTTX_TYPED_DEVICE_QUERY_H

typedef struct os_adc_session os_adc_session;
typedef struct os_audio_session os_audio_session;
typedef struct os_block_session os_block_session;
typedef struct os_camera_session os_camera_session;
typedef struct os_can_session os_can_session;
typedef struct os_crc_session os_crc_session;
typedef struct os_dac_session os_dac_session;
typedef struct os_display_session os_display_session;
typedef struct os_entropy_session os_entropy_session;
typedef struct os_fmc_session os_fmc_session;
typedef struct os_gpio_session os_gpio_session;
typedef struct os_i2c_session os_i2c_session;
typedef struct os_mtd_session os_mtd_session;
typedef struct os_net_session os_net_session;
typedef struct os_pwm_session os_pwm_session;
typedef struct os_qspi_session os_qspi_session;
typedef struct os_rtc_session os_rtc_session;
typedef struct os_sd_host_session os_sd_host_session;
typedef struct os_sensor_session os_sensor_session;
typedef struct os_spi_session os_spi_session;
typedef struct os_timer_session os_timer_session;
typedef struct os_uart_session os_uart_session;
typedef struct os_usb_device_session os_usb_device_session;
typedef struct os_usb_endpoint_session os_usb_endpoint_session;
typedef struct os_usb_host_session os_usb_host_session;
typedef struct os_usb_interface_session os_usb_interface_session;
typedef struct os_watchdog_session os_watchdog_session;

#include <nuttx/typed/adc.h>
#include <nuttx/typed/audio.h>
#include <nuttx/typed/block.h>
#include <nuttx/typed/camera.h>
#include <nuttx/typed/can.h>
#include <nuttx/typed/crc.h>
#include <nuttx/typed/dac.h>
#include <nuttx/typed/display.h>
#include <nuttx/typed/entropy.h>
#include <nuttx/typed/ethernet.h>
#include <nuttx/typed/fmc.h>
#include <nuttx/typed/gpio.h>
#include <nuttx/typed/i2c.h>
#include <nuttx/typed/mtd.h>
#include <nuttx/typed/pwm.h>
#include <nuttx/typed/qspi.h>
#include <nuttx/typed/rtc.h>
#include <nuttx/typed/sdmmc.h>
#include <nuttx/typed/sensor.h>
#include <nuttx/typed/spi.h>
#include <nuttx/typed/timer.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/uart.h>
#include <nuttx/typed/usb-device.h>
#include <nuttx/typed/usb-host.h>
#include <nuttx/typed/watchdog.h>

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


os_result os_unknown_query_adc(os_unknown *object, os_adc_session **out);
os_result os_unknown_query_audio(os_unknown *object, os_audio_session **out);
os_result os_unknown_query_block(os_unknown *object, os_block_session **out);
os_result os_unknown_query_camera(os_unknown *object, os_camera_session **out);
os_result os_unknown_query_can(os_unknown *object, os_can_session **out);
os_result os_unknown_query_crc(os_unknown *object, os_crc_session **out);
os_result os_unknown_query_dac(os_unknown *object, os_dac_session **out);
os_result os_unknown_query_display(os_unknown *object, os_display_session **out);
os_result os_unknown_query_entropy(os_unknown *object, os_entropy_session **out);
os_result os_unknown_query_fmc(os_unknown *object, os_fmc_session **out);
os_result os_unknown_query_gpio(os_unknown *object, os_gpio_session **out);
os_result os_unknown_query_i2c(os_unknown *object, os_i2c_session **out);
os_result os_unknown_query_mtd(os_unknown *object, os_mtd_session **out);
os_result os_unknown_query_net(os_unknown *object, os_net_session **out);
os_result os_unknown_query_pwm(os_unknown *object, os_pwm_session **out);
os_result os_unknown_query_qspi(os_unknown *object, os_qspi_session **out);
os_result os_unknown_query_rtc(os_unknown *object, os_rtc_session **out);
os_result os_unknown_query_sd_host(os_unknown *object, os_sd_host_session **out);
os_result os_unknown_query_sensor(os_unknown *object, os_sensor_session **out);
os_result os_unknown_query_spi(os_unknown *object, os_spi_session **out);
os_result os_unknown_query_timer(os_unknown *object, os_timer_session **out);
os_result os_unknown_query_uart(os_unknown *object, os_uart_session **out);
os_result os_unknown_query_usb_device(os_unknown *object, os_usb_device_session **out);
os_result os_unknown_query_usb_endpoint(os_unknown *object, os_usb_endpoint_session **out);
os_result os_unknown_query_usb_host(os_unknown *object, os_usb_host_session **out);
os_result os_unknown_query_usb_interface(os_unknown *object, os_usb_interface_session **out);
os_result os_unknown_query_watchdog(os_unknown *object, os_watchdog_session **out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
