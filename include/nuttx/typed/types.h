#ifndef __INCLUDE_NUTTX_TYPED_TYPES_H
#define __INCLUDE_NUTTX_TYPED_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint64_t os_device_id;
typedef uint64_t os_request_id;
typedef uint64_t os_session_id;
typedef uint32_t os_family_id;

/* Canonical status codes */

#define OS_OK                   0u
#define OS_PENDING              1u
#define OS_BUSY                 2u
#define OS_NO_MEMORY            3u
#define OS_INVALID_ARGUMENT     4u
#define OS_NOT_FOUND            5u
#define OS_TYPE_MISMATCH        6u
#define OS_ALREADY_EXISTS       7u
#define OS_PERMISSION_DENIED    8u
#define OS_UNSUPPORTED          9u
#define OS_TIMEOUT              10u
#define OS_CANCELLED            11u
#define OS_IO_ERROR             12u
#define OS_UNAVAILABLE          13u
#define OS_CONFIG_CONFLICT      14u
#define OS_INVALID_CONTEXT      15u
#define OS_PARTIAL_FAILURE      16u
#define OS_DEPENDENCY_FAILED    17u

/* Error / diagnostic domains */

#define OS_DOMAIN_CORE          1u
#define OS_DOMAIN_CAN           2u
#define OS_DOMAIN_SPI           3u
#define OS_DOMAIN_I2C           4u
#define OS_DOMAIN_UART          5u
#define OS_DOMAIN_GPIO          6u
#define OS_DOMAIN_TIMER         7u
#define OS_DOMAIN_PWM           8u
#define OS_DOMAIN_ADC           9u
#define OS_DOMAIN_DAC           10u
#define OS_DOMAIN_STORAGE       11u
#define OS_DOMAIN_NET           12u
#define OS_DOMAIN_USB           13u
#define OS_DOMAIN_RTC           14u
#define OS_DOMAIN_WDT           15u
#define OS_DOMAIN_CRC           16u
#define OS_DOMAIN_MEMORY        17u
#define OS_DOMAIN_PLATFORM      18u

/* Completion & submission flags */

#define OS_RESULT_PARTIAL           1u
#define OS_RESULT_BUFFER_RETAINED   2u
#define OS_RESULT_CONTEXT_RETAINED  4u

#define OS_BUFFER_BORROW            0u
#define OS_BUFFER_COPY_TX           1u

/* Session open flags */

#define OS_OPEN_CONFIG_OWNER        1u

typedef struct os_result
{
  uint32_t code;
  uint16_t domain;
  uint16_t flags;
  uint32_t detail;
} os_result;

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
#define OS_DEADLINE_MS(ms) \
  ((os_deadline){ os_typed_now_ns() + (uint64_t)(ms) * UINT64_C(1000000) })

typedef struct os_interface_id
{
  uint8_t bytes[16];
} os_interface_id;

typedef struct os_device_open_options
{
  os_deadline deadline;
  uint32_t flags;
} os_device_open_options;

typedef struct os_submit_options
{
  os_deadline deadline;
  uint32_t buffer_policy;
  uint32_t flags;
} os_submit_options;

typedef struct os_completion_header
{
  os_request_id request_id;
  os_result result;
} os_completion_header;

typedef struct os_request_result
{
  os_completion_header completion;
  uint32_t family_operation;
} os_request_result;

typedef struct os_request os_request;
typedef struct os_subscription os_subscription;
typedef struct os_unknown os_unknown;

/* Monotonic nanosecond clock helper */

uint64_t os_typed_now_ns(void);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_TYPES_H */
