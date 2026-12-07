#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_RTC_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_RTC_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/rtc_storage.h> may only be included by generated firmware code or the kernel RTC family runtime."
#endif

#include <nuttx/typed/backend/rtc.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_rtc_session os_rtc_session;

typedef struct os_rtc_dev
{
  const os_device_desc      *dev;
  os_rtc_backend            *hw;
  os_rtc_family_config_t     config;
  os_rtc_info                info;
  os_rtc_session            *sessions_head;
  uint32_t                   open_count;
  bool                       initialized;
  bool                       registered;
  bool                       calendar_valid;
  bool                       clock_fallback_active;
  uint32_t                   alarm_armed_mask;
  uint32_t                   alarm_fired_mask;
  uint32_t                   alarm_fire_count;
  uint32_t                   alarm_seq;
  uint32_t                   set_time_count;
  uint32_t                   error_count;
  uint32_t                   alarm_gen[OS_RTC_MAX_ALARMS];
  uint8_t                    alarm_mode[OS_RTC_MAX_ALARMS];
  bool                       alarm_fired_in_gen[OS_RTC_MAX_ALARMS];
  os_rtc_alarm_event         last_alarm_event[OS_RTC_MAX_ALARMS];
  _Alignas(uint64_t) uint64_t sync_storage[24];
} os_rtc_dev;

_Static_assert(sizeof(((struct os_rtc_dev *)0)->sync_storage) ==
                 24u * sizeof(uint64_t),
               "os_rtc_dev.sync_storage must be 192 bytes");
_Static_assert((offsetof(struct os_rtc_dev, sync_storage) %
                 _Alignof(uint64_t)) == 0u,
               "os_rtc_dev.sync_storage must be 8-byte aligned");

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_RTC_STORAGE_H */
