#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_RTC_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_RTC_H

#include <nuttx/typed/platform.h>
#include <nuttx/typed/rtc.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_rtc_dev;

typedef struct os_rtc_family_config_t
{
  bool sync_wall_clock; /* Compiled from Chosen.Policies PosixClock.SyncFrom */
} os_rtc_family_config_t;

typedef struct os_rtc_backend os_rtc_backend;

/* All ops run in THREAD context, NO spinlock held, serialized under dev hw_lock.
 * Backends may freely execute blocking I2C/SPI transactions honoring deadline.
 */
typedef struct os_rtc_backend_ops
{
  /* Required */
  os_result (*get_time)(os_rtc_backend *backend,
                        os_rtc_time *out,
                        os_deadline deadline);
  os_result (*set_time)(os_rtc_backend *backend,
                        const os_rtc_time *time,
                        os_deadline deadline);

  /* Optional: required iff OS_RTC_CAP_ALARM is set.
   * SMP Backend IRQ-Quiesce Contract (see platform.h): cancel_alarm() MUST
   * mask the affected hardware alarm IRQ source(s) and invoke
   * os_device_irq_synchronize_all(dev) before returning.
   */
  os_result (*set_alarm)(os_rtc_backend *backend,
                         uint8_t alarm_id,
                         const os_rtc_alarm_config *cfg,
                         os_deadline deadline,
                         bool *out_already_due);
  os_result (*cancel_alarm)(os_rtc_backend *backend,
                            uint8_t alarm_id,
                            os_deadline deadline);

  /* Optional: required iff OS_RTC_CAP_BACKUP_REG is set */
  os_result (*backup_read)(os_rtc_backend *backend,
                           uint32_t index,
                           uint32_t *out_value,
                           os_deadline deadline);
  os_result (*backup_write)(os_rtc_backend *backend,
                            uint32_t index,
                            uint32_t value,
                            os_deadline deadline);

  /* Optional: required iff OS_RTC_CAP_CALIBRATION is set */
  os_result (*set_calibration_ppb)(os_rtc_backend *backend,
                                   int32_t ppb,
                                   os_deadline deadline);
  os_result (*get_calibration_ppb)(os_rtc_backend *backend,
                                   int32_t *out_ppb,
                                   os_deadline deadline);
} os_rtc_backend_ops;

struct os_rtc_backend
{
  const os_rtc_backend_ops *ops;
  os_rtc_info               info;                   /* Populated before register */
  bool                      initial_calendar_valid; /* Preserved across VBAT/reset */
  bool                      clock_fallback_active;  /* LSE timeout -> LSI fallback */
  struct os_rtc_dev        *owner;                  /* Bound by register_device */
};

os_result os_rtc_register_device(const os_device_desc *dev,
                                 os_rtc_backend *backend);
void      os_rtc_family_reset(void);
void      os_rtc_post_boot(void);

/* ISR-safe alarm notification (backend MUST release its own spinlock first) */
void      os_rtc_backend_on_alarm(os_rtc_backend *backend, uint8_t alarm_id);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_RTC_H */
