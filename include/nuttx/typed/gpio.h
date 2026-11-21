/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __INCLUDE_NUTTX_TYPED_GPIO_H
#define __INCLUDE_NUTTX_TYPED_GPIO_H

typedef struct os_gpio_capabilities os_gpio_capabilities;
typedef struct os_gpio_config os_gpio_config;
typedef struct os_gpio_edge_options os_gpio_edge_options;
typedef struct os_gpio_event os_gpio_event;
typedef struct os_gpio_session os_gpio_session;

#include <nuttx/typed/types.h>

#define OS_GPIO_DETAIL_DEBOUNCE_UNSUPPORTED 2u
#define OS_GPIO_DETAIL_EDGE_LOST 4u
#define OS_GPIO_DETAIL_MUX_CONFLICT 3u
#define OS_GPIO_DETAIL_PAD_READ_UNSUPPORTED 1u
#define OS_GPIO_DIRECTION_INPUT 0u
#define OS_GPIO_DIRECTION_MASK_INPUT 1u
#define OS_GPIO_DIRECTION_MASK_OUTPUT 2u
#define OS_GPIO_DIRECTION_OUTPUT 1u
#define OS_GPIO_DRIVE_MASK_OPEN_DRAIN 2u
#define OS_GPIO_DRIVE_MASK_PUSH_PULL 1u
#define OS_GPIO_DRIVE_OPEN_DRAIN 1u
#define OS_GPIO_DRIVE_PUSH_PULL 0u
#define OS_GPIO_EDGE_MASK_FALLING 2u
#define OS_GPIO_EDGE_MASK_RISING 1u
#define OS_GPIO_EVENT_FALLING 2u
#define OS_GPIO_EVENT_OVERFLOW 3u
#define OS_GPIO_EVENT_RISING 1u
#define OS_GPIO_PULL_DOWN 2u
#define OS_GPIO_PULL_MASK_DOWN 4u
#define OS_GPIO_PULL_MASK_NONE 1u
#define OS_GPIO_PULL_MASK_UP 2u
#define OS_GPIO_PULL_NONE 0u
#define OS_GPIO_PULL_UP 1u
#define OS_GPIO_SLEW_DEFAULT 0u
#define OS_GPIO_SLEW_FAST 2u
#define OS_GPIO_SLEW_SLOW 1u
#define OS_GPIO_TIMESTAMP_HW 2u
#define OS_GPIO_TIMESTAMP_IRQ_CAPTURE 1u
#define OS_GPIO_TIMESTAMP_NONE 0u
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

typedef void (*os_gpio_callback)(void *, const os_gpio_event *);
typedef struct os_gpio_capabilities { os_abi_header abi; uint32_t direction_mask;  uint32_t drive_mask;  uint32_t pull_mask;  uint32_t edge_mask;  uint64_t minimum_debounce_ns; uint32_t timestamp_kind;  uint32_t atomic_initial_value;  } os_gpio_capabilities;
typedef struct os_gpio_config { os_abi_header abi; uint32_t direction;  uint32_t drive;  uint32_t pull;  uint32_t active_low;  uint32_t initial_value;  uint32_t slew;  } os_gpio_config;
typedef struct os_gpio_edge_options { os_abi_header abi; uint32_t edges;  uint32_t reserved; uint64_t debounce_ns; } os_gpio_edge_options;
typedef struct os_gpio_event { os_abi_header abi; uint64_t sequence; uint64_t monotonic_ns; uint32_t value;  uint32_t edge;  uint32_t timestamp_kind; uint32_t lost_count; } os_gpio_event;
typedef struct os_gpio_session os_gpio_session;

os_result os_gpio_close(os_gpio_session *, os_deadline);
os_result os_gpio_configure(os_gpio_session *, const os_gpio_config *);
os_result os_gpio_get(os_gpio_session *, uint32_t *out_value);
os_result os_gpio_get_capabilities(os_gpio_session *, os_gpio_capabilities *out);
os_result os_gpio_open_line(const char *path, const os_device_open_options *options, os_gpio_session **out);
os_result os_gpio_release(os_gpio_session *);
os_result os_gpio_set(os_gpio_session *, uint32_t value);
os_result os_gpio_subscribe_edge(os_gpio_session *, const os_gpio_edge_options *, os_gpio_callback, void *context, os_subscription **out);

#ifdef __cplusplus
}
#endif
#undef OS_TYPED_HEADER_ASSERT
#undef OS_TYPED_HEADER_ALIGNOF
#undef OS_TYPED_HEADER_ALIGNAS

#endif
