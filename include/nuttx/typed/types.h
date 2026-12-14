#ifndef __INCLUDE_NUTTX_TYPED_TYPES_H
#define __INCLUDE_NUTTX_TYPED_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Canonical status codes */

typedef enum os_status_code
{
  OS_OK                 = 0u,
  OS_PENDING            = 1u,
  OS_BUSY               = 2u,
  OS_NO_MEMORY          = 3u,
  OS_INVALID_ARGUMENT   = 4u,
  OS_NOT_FOUND          = 5u,
  OS_TYPE_MISMATCH      = 6u,
  OS_ALREADY_EXISTS     = 7u,
  OS_PERMISSION_DENIED  = 8u,
  OS_UNSUPPORTED        = 9u,
  OS_TIMEOUT            = 10u,
  OS_CANCELLED          = 11u,
  OS_IO_ERROR           = 12u,
  OS_UNAVAILABLE        = 13u,
  OS_CONFIG_CONFLICT    = 14u,
  OS_INVALID_CONTEXT    = 15u,
  OS_PARTIAL_FAILURE    = 16u,
  OS_DEPENDENCY_FAILED  = 17u,
  OS_DMA_UNREACHABLE    = 18u,
  OS_ALIGNMENT_ERROR    = 19u,
  OS_NO_MEDIA           = 20u,
  OS_MEDIA_CHANGED      = 21u,
  OS_DISCONNECTED       = 22u
} os_status_code;

/* Error / diagnostic domains */

typedef enum os_error_domain
{
  OS_DOMAIN_CORE     = 1u,
  OS_DOMAIN_CAN      = 2u,
  OS_DOMAIN_SPI      = 3u,
  OS_DOMAIN_I2C      = 4u,
  OS_DOMAIN_UART     = 5u,
  OS_DOMAIN_GPIO     = 6u,
  OS_DOMAIN_TIMER    = 7u,
  OS_DOMAIN_PWM      = 8u,
  OS_DOMAIN_ADC      = 9u,
  OS_DOMAIN_DAC      = 10u,
  OS_DOMAIN_STORAGE  = 11u,
  OS_DOMAIN_NET      = 12u,
  OS_DOMAIN_USB      = 13u,
  OS_DOMAIN_RTC      = 14u,
  OS_DOMAIN_WDT      = 15u,
  OS_DOMAIN_CRC      = 16u,
  OS_DOMAIN_MEMORY   = 17u,
  OS_DOMAIN_PLATFORM = 18u,
  OS_DOMAIN_DISPLAY  = 19u,
  OS_DOMAIN_GFX2D    = 20u,
  OS_DOMAIN_JPEG     = 21u,
  OS_DOMAIN_INPUT    = 22u,
  OS_DOMAIN_RNG      = 23u
} os_error_domain;

typedef enum os_init_level
{
  OS_INIT_LEVEL_SOC_CORE   = 10u,
  OS_INIT_LEVEL_SOC_INFRA  = 20u,
  OS_INIT_LEVEL_BUS        = 30u,
  OS_INIT_LEVEL_EXTERNAL   = 40u,
  OS_INIT_LEVEL_FILESYSTEM = 50u,
  OS_INIT_LEVEL_SERVICE    = 60u
} os_init_level;

typedef enum os_family_kind
{
  OS_FAMILY_NONE       = 0u,
  OS_FAMILY_UART       = 1u,
  OS_FAMILY_SPI        = 2u,
  OS_FAMILY_I2C        = 3u,
  OS_FAMILY_MTD        = 4u,
  OS_FAMILY_BLOCK      = 5u,
  OS_FAMILY_USB_DEV    = 6u,
  OS_FAMILY_USB_SERIAL = 7u,
  OS_FAMILY_USB_BULK   = 8u,
  OS_FAMILY_USB_MSC    = 9u,
  OS_FAMILY_USB_NET    = 10u,
  OS_FAMILY_GPIO       = 11u,
  OS_FAMILY_PWM        = 12u,
  OS_FAMILY_ADC        = 13u,
  OS_FAMILY_ADC_STREAM = 14u,
  OS_FAMILY_CAN        = 15u,
  OS_FAMILY_ETH        = 16u,
  OS_FAMILY_DISPLAY    = 17u,
  OS_FAMILY_GFX2D      = 18u,
  OS_FAMILY_JPEG       = 19u,
  OS_FAMILY_INPUT      = 20u,
  OS_FAMILY_RTC        = 21u,
  OS_FAMILY_WDT        = 22u,
  OS_FAMILY_CRC        = 23u,
  OS_FAMILY_RNG        = 24u,
  OS_FAMILY_DAC        = 25u,
  OS_FAMILY_TIMER      = 26u
} os_family_kind;

typedef struct os_result
{
  uint16_t code;
  uint8_t domain;
  uint8_t flags;
  uint32_t detail;
} os_result;

_Static_assert(sizeof(os_result) == 8u,
               "os_result must fit in 64-bit register pair");

#define OS_RESULT_OK ((os_result){ OS_OK, 0u, 0u, 0u })

#define OS_TRY(expr) \
  do \
    { \
      os_result _os_try_res = (expr); \
      if (_os_try_res.code != OS_OK) \
        { \
          return _os_try_res; \
        } \
    } \
  while (0)

typedef struct os_deadline
{
  uint64_t monotonic_ns;
} os_deadline;

#define OS_DEADLINE_INFINITE  ((os_deadline){ UINT64_MAX })
#define OS_DEADLINE_IMMEDIATE ((os_deadline){ 0u })
#define OS_DEADLINE_MS(ms)    os_typed_deadline_after_ms((uint32_t)(ms))

/* Type-checked intrusive container recovery without GNU typeof */

#define OS_CONTAINER_OF(ptr, type, member) \
  ((type *)((uintptr_t)(1 ? (ptr) : &((type *)0)->member) - offsetof(type, member)))

/* Opaque intrusive multi-watcher node storage (framework-managed).
 * Zero-initialize before first watch; never access fields directly.
 */

typedef struct os_watcher_node
{
  uintptr_t priv_ptr;
  uint32_t  priv_state[2];
  uintptr_t priv_owner;
} os_watcher_node;

uint64_t os_typed_now_ns(void);
void os_typed_sleep_us(uint32_t us);

static inline uint64_t os_typed_freq_hz_to_period_ns(uint64_t hz)
{
  return (hz == 0u) ? 0u : (UINT64_C(1000000000) / hz);
}

static inline os_deadline os_typed_deadline_after_ms(uint32_t ms)
{
  uint64_t now_ns;
  uint64_t add_ns;
  os_deadline dl;

  if (ms == 0u)
    {
      return OS_DEADLINE_IMMEDIATE;
    }

  now_ns = os_typed_now_ns();
  add_ns = (uint64_t)ms * UINT64_C(1000000);
  dl.monotonic_ns = (now_ns < (UINT64_MAX - UINT64_C(1)) - add_ns)
                      ? (now_ns + add_ns)
                      : (UINT64_MAX - UINT64_C(1));
  return dl;
}

static inline bool os_typed_deadline_expired(os_deadline dl)
{
  if (dl.monotonic_ns == 0u)
    {
      return true;
    }

  if (dl.monotonic_ns == UINT64_MAX)
    {
      return false;
    }

  return os_typed_now_ns() >= dl.monotonic_ns;
}

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_TYPES_H */
