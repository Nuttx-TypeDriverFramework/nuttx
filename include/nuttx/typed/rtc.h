#ifndef __INCLUDE_NUTTX_TYPED_RTC_H
#define __INCLUDE_NUTTX_TYPED_RTC_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_rtc
{
  uint32_t v; /* (generation << 16) | session_id */
} os_rtc;

_Static_assert(sizeof(os_rtc) == 4u, "os_rtc handle must be 4 bytes");
#define OS_RTC_INVALID    ((os_rtc){ 0u })
#define OS_RTC_MAX_ALARMS 4u

typedef struct os_rtc_alias
{
  const char *name;
  bool        optional;
} os_rtc_alias;

typedef enum os_rtc_caps
{
  OS_RTC_CAP_NONE         = 0u,
  OS_RTC_CAP_SUBSECOND    = 1u << 0, /* os_rtc_time.subsec_ns populated */
  OS_RTC_CAP_ALARM        = 1u << 1, /* Hardware alarm(s), alarm_count >= 1 */
  OS_RTC_CAP_BACKUP_REG   = 1u << 3, /* Battery-backed 32-bit registers */
  OS_RTC_CAP_CALIBRATION  = 1u << 4, /* Smooth digital frequency calibration */
  OS_RTC_CAP_EXTERNAL_I2C = 1u << 5  /* External I2C bus-attached RTC chip */
} os_rtc_caps;

typedef enum os_rtc_clock_source
{
  OS_RTC_CLK_UNKNOWN  = 0u,
  OS_RTC_CLK_LSE      = 1u, /* 32.768 kHz external crystal / oscillator */
  OS_RTC_CLK_LSI      = 2u, /* Internal low-speed RC oscillator */
  OS_RTC_CLK_HSE_DIV  = 3u, /* High-speed crystal divided down for RTC */
  OS_RTC_CLK_EXTERNAL = 4u  /* External RTC chip own crystal / TCXO */
} os_rtc_clock_source;

typedef enum os_rtc_error_detail
{
  OS_RTC_ERR_NONE            = 0u,
  OS_RTC_ERR_INVALID_TIME    = 1u, /* Malformed date/time or subsec_ns >= 1e9 */
  OS_RTC_ERR_YEAR_RANGE      = 2u, /* Valid date outside backend [min_year..max_year] */
  OS_RTC_ERR_CLOCK_NOT_READY = 3u, /* Oscillator startup or shadow/init sync timeout */
  OS_RTC_ERR_ALARM_INVALID   = 4u, /* alarm_id >= alarm_count or illegal mode/mask */
  OS_RTC_ERR_ALARM_IN_PAST   = 5u, /* ONCE_AT target <= current RTC time */
  OS_RTC_ERR_BACKUP_OOB      = 6u, /* Backup register index >= backup_reg_count */
  OS_RTC_ERR_CALIB_RANGE     = 7u, /* ppb outside [min_calib_ppb..max_calib_ppb] */
  OS_RTC_ERR_BUS_IO          = 8u, /* External bus (I2C/SPI) NACK or bus error */
  OS_RTC_ERR_UNINITIALIZED   = 9u  /* Calendar unset since cold reset (fail-closed) */
} os_rtc_error_detail;

static inline os_rtc_error_detail os_rtc_result_detail(os_result res)
{
  return res.domain == OS_DOMAIN_RTC
           ? (os_rtc_error_detail)res.detail
           : OS_RTC_ERR_NONE;
}

/* Strictly UTC Gregorian calendar timestamp (zero timezone/DST in driver).
 * weekday is ISO-8601 (1=Monday .. 7=Sunday): populated on read and unix_to_time;
 * auto-derived from (year, month, day) on set_time (callers may leave 0).
 */
typedef struct os_rtc_time
{
  uint16_t year;      /* Full Gregorian year (1970..9999; backend narrows) */
  uint8_t  month;     /* 1..12 */
  uint8_t  day;       /* 1..31 (strictly validated per month & leap year) */
  uint8_t  hour;      /* 0..23 */
  uint8_t  minute;    /* 0..59 */
  uint8_t  second;    /* 0..59 */
  uint8_t  weekday;   /* 0..7 on input (ignored on set_time); 1..7 ISO-8601 output */
  uint32_t subsec_ns; /* 0..999,999,999 (0 if !OS_RTC_CAP_SUBSECOND) */
} os_rtc_time;

_Static_assert(sizeof(os_rtc_time) == 12u, "os_rtc_time must be 12 bytes");

typedef enum os_rtc_alarm_mode
{
  OS_RTC_ALARM_ONCE_AT = 1u, /* Fire once at absolute UTC timestamp; auto-disarms */
  OS_RTC_ALARM_MATCH   = 2u  /* Fire repeatedly whenever match_mask fields match */
} os_rtc_alarm_mode;

typedef enum os_rtc_alarm_match_mask
{
  OS_RTC_MATCH_NONE      = 0u,
  OS_RTC_MATCH_SECOND    = 1u << 0,
  OS_RTC_MATCH_MINUTE    = 1u << 1,
  OS_RTC_MATCH_HOUR      = 1u << 2,
  OS_RTC_MATCH_DAY       = 1u << 3, /* Day-of-month 1..31 (mutex with WEEKDAY) */
  OS_RTC_MATCH_WEEKDAY   = 1u << 4, /* ISO weekday 1..7 (mutex with DAY) */
  OS_RTC_MATCH_SUBSECOND = 1u << 5  /* Sub-second match (requires CAP_SUBSECOND) */
} os_rtc_alarm_match_mask;

typedef struct os_rtc_alarm_config
{
  os_rtc_alarm_mode mode;       /* ONCE_AT (1) or MATCH (2); 0 rejected */
  uint32_t          match_mask; /* Must be 0 for ONCE_AT; non-zero for MATCH */
  os_rtc_time       time;       /* Target UTC time (ONCE_AT) or match fields (MATCH) */
} os_rtc_alarm_config;

typedef enum os_rtc_event_mask
{
  OS_RTC_EV_NONE    = 0u,
  OS_RTC_EV_ALARM_0 = 1u << 0,
  OS_RTC_EV_ALARM_1 = 1u << 1,
  OS_RTC_EV_ALARM_2 = 1u << 2,
  OS_RTC_EV_ALARM_3 = 1u << 3
} os_rtc_event_mask;

#define OS_RTC_EV_ALARM(id)  (UINT32_C(1) << (uint32_t)(id))
#define OS_RTC_EV_ALL_ALARMS (OS_RTC_EV_ALARM_0 | OS_RTC_EV_ALARM_1 | \
                              OS_RTC_EV_ALARM_2 | OS_RTC_EV_ALARM_3)

typedef struct os_rtc_alarm_event
{
  uint64_t monotonic_ns; /* os_typed_now_ns() at trigger time */
  uint32_t seq;          /* Per-device monotonic alarm sequence number */
  uint8_t  alarm_id;     /* 0..alarm_count-1 */
  uint8_t  reserved[3];
} os_rtc_alarm_event;

_Static_assert(sizeof(os_rtc_alarm_event) == 16u,
               "os_rtc_alarm_event must be 16 bytes");

/* Intrusive multi-watcher callback (zero untyped pointers, zero heap, ISR/atomic context).
 * Zero-initialize before os_rtc_add_watcher(); callback MUST NOT block or call
 * os_rtc_remove_watcher()/os_rtc_close()/blocking hardware APIs.
 */
typedef struct os_rtc_watcher
{
  void (*on_alarm)(struct os_rtc_watcher *self,
                   const os_rtc_alarm_event *event);
  os_watcher_node node;     /* Framework-managed */
  uint32_t        owner_id; /* Framework-managed session ownership tag */
} os_rtc_watcher;

typedef struct os_rtc_info
{
  uint32_t            caps;             /* Bitmask of os_rtc_caps */
  os_rtc_clock_source clock_source;     /* Active hardware oscillator */
  uint32_t            clock_hz;         /* Nominal RTC clock rate in Hz */
  uint32_t            subsec_res_ns;    /* Sub-second tick step in ns (0 if none) */
  int32_t             min_calib_ppb;    /* Min smooth calibration in ppb (0 if none) */
  int32_t             max_calib_ppb;    /* Max smooth calibration in ppb (0 if none) */
  uint16_t            min_year;         /* Inclusive min year (e.g. 2000) */
  uint16_t            max_year;         /* Inclusive max year (e.g. 2099) */
  uint8_t             alarm_count;      /* Hardware alarm count (0..4) */
  uint8_t             backup_reg_count; /* 32-bit backup register count (e.g. 32) */
  bool                sync_wall_clock;  /* Bound via Chosen PosixClock.SyncFrom */
  uint8_t             reserved;
} os_rtc_info;

typedef struct os_rtc_state
{
  uint32_t alarm_armed_mask;      /* Bit i set while alarm i is armed */
  uint32_t alarm_fired_mask;      /* Bit i set while unconsumed alarm i event latched */
  uint32_t alarm_fire_count;      /* Cumulative alarm triggers (saturating u32) */
  uint32_t alarm_seq;             /* Latest monotonic alarm sequence */
  uint32_t set_time_count;        /* Cumulative os_rtc_set_time() calls (saturating) */
  uint32_t error_count;           /* Cumulative backend errors (saturating) */
  bool     calendar_valid;        /* True once set and preserved across reset/VBAT */
  bool     clock_fallback_active; /* True if primary LSE timed out -> LSI fallback */
  uint8_t  open_sessions;         /* Active open sessions (clamped at 255) */
  uint8_t  reserved;
} os_rtc_state;

/* Lifecycle (shared multi-session; unlimited open sessions via bounded metadata alloc) */
os_result os_rtc_open(const os_rtc_alias *alias, os_rtc *out);
os_result os_rtc_open_path(const char *path, os_rtc *out);
os_result os_rtc_open_device(const struct os_device_desc *dev, os_rtc *out);
os_result os_rtc_close(os_rtc rtc, os_deadline deadline);
/* Cancels blocked os_rtc_wait_alarm() calls and threads queued waiting for the
 * device hardware lock (get/set_time, set/cancel_alarm, backup_read/write,
 * get/set_calibration_ppb) on this session; does not preempt an already-running
 * backend transaction. ISR-safe.
 */
os_result os_rtc_abort(os_rtc rtc);

/* Metadata & status snapshots */
os_result os_rtc_get_info(os_rtc rtc, os_rtc_info *out);
os_result os_rtc_get_state(os_rtc rtc, os_rtc_state *out);

/* Calendar time (UTC; set_time programs whole seconds and resets subsec to 0) */
os_result os_rtc_get_time(os_rtc rtc, os_rtc_time *out, os_deadline deadline);
os_result os_rtc_set_time(os_rtc rtc, const os_rtc_time *time, os_deadline deadline);

/* Hardware alarms (wait_alarm is lost-wakeup-free; out_event may be NULL) */
os_result os_rtc_set_alarm(os_rtc rtc,
                           uint8_t alarm_id,
                           const os_rtc_alarm_config *cfg,
                           os_deadline deadline);
os_result os_rtc_cancel_alarm(os_rtc rtc, uint8_t alarm_id, os_deadline deadline);
os_result os_rtc_wait_alarm(os_rtc rtc,
                            uint32_t alarm_mask,
                            os_rtc_alarm_event *out_event,
                            os_deadline deadline);
os_result os_rtc_add_watcher(os_rtc rtc,
                             os_rtc_watcher *watcher,
                             uint32_t alarm_mask);
os_result os_rtc_remove_watcher(os_rtc rtc, os_rtc_watcher *watcher);

/* Battery-backed 32-bit registers (requires OS_RTC_CAP_BACKUP_REG) */
os_result os_rtc_backup_read(os_rtc rtc,
                             uint32_t index,
                             uint32_t *out_value,
                             os_deadline deadline);
os_result os_rtc_backup_write(os_rtc rtc,
                              uint32_t index,
                              uint32_t value,
                              os_deadline deadline);

/* Smooth frequency calibration in ppb (requires OS_RTC_CAP_CALIBRATION) */
os_result os_rtc_set_calibration_ppb(os_rtc rtc, int32_t ppb, os_deadline deadline);
os_result os_rtc_get_calibration_ppb(os_rtc rtc, int32_t *out_ppb, os_deadline deadline);

/* Pure-C lossless UTC calendar <-> 64-bit Unix epoch helpers (Y2038-proof, 1970..9999) */
bool      os_rtc_is_leap_year(uint16_t year);
uint8_t   os_rtc_days_in_month(uint16_t year, uint8_t month);
uint8_t   os_rtc_weekday(uint16_t year, uint8_t month, uint8_t day);
bool      os_rtc_time_is_valid(const os_rtc_time *t);
os_result os_rtc_time_to_unix(const os_rtc_time *t,
                              int64_t *out_unix_sec,
                              uint32_t *out_nsec);
os_result os_rtc_unix_to_time(int64_t unix_sec,
                              uint32_t nsec,
                              os_rtc_time *out);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_RTC_H */
