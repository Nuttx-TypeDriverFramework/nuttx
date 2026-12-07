#ifndef __INCLUDE_NUTTX_TYPED_TIMER_H
#define __INCLUDE_NUTTX_TYPED_TIMER_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

#define OS_TIMER_DUTY_PPM_MAX UINT32_C(1000000)
#define OS_TIMER_FREQ_HZ(hz)  (UINT64_C(1000000000) / (uint64_t)(hz))

typedef struct os_timer
{
  uint32_t v; /* (generation << 16) | slot_index */
} os_timer;

_Static_assert(sizeof(os_timer) == 4u, "os_timer handle must be 4 bytes");
#define OS_TIMER_INVALID ((os_timer){ 0u })

typedef struct os_timer_alias
{
  const char *name;
  bool        optional;
} os_timer_alias;

typedef enum os_timer_caps
{
  OS_TIMER_CAP_NONE           = 0u,
  OS_TIMER_CAP_PERIODIC       = 1u << 0, /* Repeating periodic counter timer */
  OS_TIMER_CAP_ONESHOT        = 1u << 1, /* Hardware one-shot delay timer */
  OS_TIMER_CAP_ENCODER        = 1u << 2, /* Hardware quadrature encoder decoder */
  OS_TIMER_CAP_CAPTURE        = 1u << 3, /* Hardware input capture (edge / pulse) */
  OS_TIMER_CAP_CAPTURE_PWM_IN = 1u << 4, /* Dual-channel hardware PWM input mode */
  OS_TIMER_CAP_WIDTH_32BIT    = 1u << 5, /* Native 32-bit hardware counter */
  OS_TIMER_CAP_TRGO           = 1u << 6  /* Master trigger output */
} os_timer_caps;

#define OS_TIMER_CAP_ALL_MASK \
  ((uint32_t)OS_TIMER_CAP_PERIODIC | \
   (uint32_t)OS_TIMER_CAP_ONESHOT | \
   (uint32_t)OS_TIMER_CAP_ENCODER | \
   (uint32_t)OS_TIMER_CAP_CAPTURE | \
   (uint32_t)OS_TIMER_CAP_CAPTURE_PWM_IN | \
   (uint32_t)OS_TIMER_CAP_WIDTH_32BIT | \
   (uint32_t)OS_TIMER_CAP_TRGO)

typedef enum os_timer_mode
{
  OS_TIMER_MODE_PERIODIC = 1u, /* Counter: repeating period expire events */
  OS_TIMER_MODE_ONESHOT  = 2u, /* Counter: single-shot delay, auto-stops */
  OS_TIMER_MODE_ENCODER  = 3u, /* Quadrature encoder (64-bit wrap-extended) */
  OS_TIMER_MODE_CAPTURE  = 4u  /* Input capture (edge / pulse-width / PWM-in) */
} os_timer_mode;

typedef enum os_timer_trgo
{
  OS_TIMER_TRGO_NONE   = 0u, /* No master trigger output */
  OS_TIMER_TRGO_UPDATE = 1u, /* Trigger pulse on counter update event */
  OS_TIMER_TRGO_ENABLE = 2u  /* Trigger output follows counter enable state */
} os_timer_trgo;

typedef enum os_timer_encoder_scale
{
  OS_TIMER_ENCODER_NONE = 0u, /* Non-encoder timer */
  OS_TIMER_ENCODER_X1   = 1u, /* 1 logical count per quadrature cycle */
  OS_TIMER_ENCODER_X2   = 2u, /* 2 counts per quadrature cycle (channel A both edges) */
  OS_TIMER_ENCODER_X4   = 4u  /* 4 counts per quadrature cycle (channel A and B edges) */
} os_timer_encoder_scale;

typedef enum os_timer_dir
{
  OS_TIMER_DIR_UP   = 0u, /* Counting forward / upward */
  OS_TIMER_DIR_DOWN = 1u  /* Counting reverse / downward */
} os_timer_dir;

typedef enum os_timer_capture_mode
{
  OS_TIMER_CAPTURE_NONE        = 0u, /* Non-capture timer */
  OS_TIMER_CAPTURE_EDGE        = 1u, /* Single-channel edge timestamp capture */
  OS_TIMER_CAPTURE_PULSE_WIDTH = 2u, /* Single-channel pulse-width measurement */
  OS_TIMER_CAPTURE_PWM_INPUT   = 3u  /* Dual-channel hardware PWM input (period + duty) */
} os_timer_capture_mode;

typedef enum os_timer_capture_edge
{
  OS_TIMER_EDGE_NONE    = 0u, /* Non-capture timer */
  OS_TIMER_EDGE_RISING  = 1u, /* Rising edge active */
  OS_TIMER_EDGE_FALLING = 2u, /* Falling edge active */
  OS_TIMER_EDGE_BOTH    = 3u  /* Both edges (valid only for CAPTURE_EDGE) */
} os_timer_capture_edge;

typedef enum os_timer_event_mask
{
  OS_TIMER_EV_NONE        = 0u,
  OS_TIMER_EV_EXPIRE      = 1u << 0, /* Counter periodic/one-shot period elapsed */
  OS_TIMER_EV_CAPTURE     = 1u << 1, /* New input capture measurement latched */
  OS_TIMER_EV_OVERFLOW    = 1u << 2, /* Encoder wrap or capture counter overflow */
  OS_TIMER_EV_OVERCAPTURE = 1u << 3  /* Hardware input overcapture condition */
} os_timer_event_mask;

#define OS_TIMER_EV_ALL \
  ((uint32_t)OS_TIMER_EV_EXPIRE | \
   (uint32_t)OS_TIMER_EV_CAPTURE | \
   (uint32_t)OS_TIMER_EV_OVERFLOW | \
   (uint32_t)OS_TIMER_EV_OVERCAPTURE)

typedef enum os_timer_error_detail
{
  OS_TIMER_ERR_NONE          = 0u,
  OS_TIMER_ERR_MODE_MISMATCH = 1u, /* API or event bit incompatible with static timer mode */
  OS_TIMER_ERR_PERIOD_RANGE  = 2u, /* Requested period/delay out of hardware timer range */
  OS_TIMER_ERR_IMMUTABLE     = 3u, /* Period change rejected because period_mutable is false */
  OS_TIMER_ERR_NO_CAPTURE    = 4u, /* capture_read called before any valid sample */
  OS_TIMER_ERR_HW_FAULT      = 5u  /* Clock unavailable or hardware init/config failure */
} os_timer_error_detail;

_Static_assert(sizeof(os_timer_caps) == 4u, "os_timer_caps must be 4 bytes");
_Static_assert(sizeof(os_timer_mode) == 4u, "os_timer_mode must be 4 bytes");
_Static_assert(sizeof(os_timer_trgo) == 4u, "os_timer_trgo must be 4 bytes");
_Static_assert(sizeof(os_timer_encoder_scale) == 4u,
               "os_timer_encoder_scale must be 4 bytes");
_Static_assert(sizeof(os_timer_dir) == 4u, "os_timer_dir must be 4 bytes");
_Static_assert(sizeof(os_timer_capture_mode) == 4u,
               "os_timer_capture_mode must be 4 bytes");
_Static_assert(sizeof(os_timer_capture_edge) == 4u,
               "os_timer_capture_edge must be 4 bytes");
_Static_assert(sizeof(os_timer_event_mask) == 4u,
               "os_timer_event_mask must be 4 bytes");
_Static_assert(sizeof(os_timer_error_detail) == 4u,
               "os_timer_error_detail must be 4 bytes");

static inline os_timer_error_detail os_timer_result_detail(os_result res)
{
  return res.domain == OS_DOMAIN_TIMER
           ? (os_timer_error_detail)res.detail
           : OS_TIMER_ERR_NONE;
}

typedef struct os_timer_event
{
  _Alignas(8) uint64_t monotonic_ns; /* os_typed_now_ns() at ISR dispatch */
  uint64_t             value;        /* Counter: expire_count; Encoder: raw_cnt; Capture: period_ns or timestamp_ns */
  uint32_t             events;       /* Bitmask of os_timer_event_mask */
  uint32_t             seq;          /* Per-device monotonic event sequence */
} os_timer_event;

_Static_assert(sizeof(os_timer_event) == 24u, "os_timer_event must be 24 bytes");
_Static_assert(_Alignof(os_timer_event) == 8u,
               "os_timer_event must be 8-byte aligned");

/* Intrusive zero-blocking ISR callback listener (zero void*, zero heap).
 * Recover caller context via OS_CONTAINER_OF(self, my_ctx, listener).
 * Callback runs in ISR/atomic context: MUST NOT block or call open/close/
 * set_listener/wait/start/stop/set_period_ns/encoder_reset.
 */
typedef struct os_timer_listener
{
  void (*on_event)(struct os_timer_listener *self,
                   const os_timer_event *event);
} os_timer_listener;

typedef struct os_timer_encoder_sample
{
  _Alignas(8) int64_t position;      /* 64-bit wrap-extended signed logical position */
  uint32_t            raw_counter;   /* Instantaneous hardware counter value */
  os_timer_dir        direction;     /* Instantaneous counting direction */
  int32_t             wraps;         /* Net signed wrap count (clamped to INT32 range) */
  uint32_t            overflow_irqs; /* Cumulative wrap overflow interrupts processed */
} os_timer_encoder_sample;

_Static_assert(sizeof(os_timer_encoder_sample) == 24u,
               "os_timer_encoder_sample must be 24 bytes");
_Static_assert(_Alignof(os_timer_encoder_sample) == 8u,
               "os_timer_encoder_sample must be 8-byte aligned");

typedef struct os_timer_capture_sample
{
  _Alignas(8) uint64_t timestamp_ticks;   /* 64-bit monotonic capture timestamp in ticks */
  uint64_t             timestamp_ns;      /* Monotonic capture timestamp in nanoseconds */
  uint64_t             period_ticks;      /* Measured signal period in ticks (0 if unavailable) */
  uint64_t             period_ns;         /* Measured signal period in ns (0 if unavailable) */
  uint64_t             pulse_ticks;       /* Active pulse width in ticks (PULSE_WIDTH/PWM_INPUT) */
  uint64_t             pulse_ns;          /* Active pulse width in ns (PULSE_WIDTH/PWM_INPUT) */
  uint32_t             duty_ppm;          /* Duty cycle in [0..1000000] ppm (0 if period == 0) */
  uint32_t             seq;               /* Monotonic capture sequence (0 = no sample yet) */
  uint32_t             overflow_count;    /* Cumulative counter overflows since start */
  uint32_t             overcapture_count; /* Cumulative hardware overcapture events */
} os_timer_capture_sample;

_Static_assert(sizeof(os_timer_capture_sample) == 64u,
               "os_timer_capture_sample must be 64 bytes");
_Static_assert(_Alignof(os_timer_capture_sample) == 8u,
               "os_timer_capture_sample must be 8-byte aligned");

/* Static device capability and DTB configuration snapshot */
typedef struct os_timer_info
{
  uint32_t               caps;            /* Bitmask of os_timer_caps */
  os_timer_mode          default_mode;    /* Static DTB mode */
  uint32_t               timer_clk_hz;    /* Hardware timer kernel clock (Hz) */
  uint32_t               tick_hz;         /* Effective tick rate (Capture/Counter) */
  uint32_t               counter_bits;    /* 16 or 32 */
  os_timer_trgo          trgo;            /* Configured master trigger output */
  os_timer_encoder_scale encoder_scale;   /* X1 / X2 / X4 (NONE if non-encoder) */
  os_timer_capture_mode  capture_mode;    /* EDGE / PULSE_WIDTH / PWM_INPUT */
  os_timer_capture_edge  capture_edge;    /* RISING / FALLING / BOTH */
  uint8_t                capture_channel; /* 1..4 (0 if non-capture) */
  uint8_t                input_filter;    /* 0..15 hardware digital filter */
  uint8_t                input_prescaler; /* 1/2/4/8 (0 if non-capture) */
  bool                   period_mutable;  /* True if period reconfiguration is permitted */
} os_timer_info;

_Static_assert(sizeof(os_timer_info) == 40u, "os_timer_info must be 40 bytes");
_Static_assert(_Alignof(os_timer_info) == 4u,
               "os_timer_info must be 4-byte aligned");

/* Dynamic runtime state snapshot */
typedef struct os_timer_state
{
  _Alignas(8) uint64_t desired_period_ns; /* Requested Counter period/delay (ns), else 0 */
  uint64_t             actual_period_ns;  /* Achieved Counter period/delay (ns), else 0 */
  uint64_t             event_count;       /* Cumulative primary events (expire/capture/wrap) */
  uint32_t             overflow_count;    /* Cumulative counter overflows (saturating) */
  uint32_t             overcapture_count; /* Cumulative overcaptures (saturating) */
  uint32_t             error_count;       /* Cumulative backend errors (saturating) */
  uint32_t             event_seq;         /* Latest monotonic event sequence */
  os_timer_mode        active_mode;       /* Current active mode */
  uint32_t             cancel_count;      /* Cumulative OS_CANCELLED waits */
  uint32_t             timeout_count;     /* Cumulative OS_TIMEOUT waits */
  bool                 running;           /* True while hardware counter is running */
  bool                 listener_bound;    /* True while os_timer_listener is installed */
  uint8_t              reserved[2];       /* Explicit zero-initialized ABI padding */
} os_timer_state;

_Static_assert(sizeof(os_timer_state) == 56u, "os_timer_state must be 56 bytes");
_Static_assert(_Alignof(os_timer_state) == 8u,
               "os_timer_state must be 8-byte aligned");

/* ===== Lifecycle (exclusive single session; close drains waiters & listener) ===== */
os_result os_timer_open(const os_timer_alias *alias, os_timer *out);
os_result os_timer_open_path(const char *path, os_timer *out);
os_result os_timer_open_device(const struct os_device_desc *dev, os_timer *out);
os_result os_timer_close(os_timer timer, os_deadline deadline);
os_result os_timer_abort(os_timer timer);

/* ===== Static Info, Dynamic State & Intrusive ISR Listener ===== */
os_result os_timer_get_info(os_timer timer, os_timer_info *out);
os_result os_timer_get_state(os_timer timer, os_timer_state *out);
os_result os_timer_set_listener(os_timer timer,
                                os_timer_listener *listener,
                                uint32_t event_mask);

/* ===== Common Start / Stop & Live Counter Query ===== */
os_result os_timer_start(os_timer timer);
os_result os_timer_stop(os_timer timer);
os_result os_timer_get_counter(os_timer timer,
                               uint64_t *out_ticks,
                               uint64_t *out_ns);

/* ===== Mode 1: Counter (Periodic / One-Shot) ===== */
os_result os_timer_start_periodic(os_timer timer, uint64_t period_ns);
os_result os_timer_start_oneshot(os_timer timer, uint64_t delay_ns);
os_result os_timer_set_period_ns(os_timer timer, uint64_t period_ns);
os_result os_timer_wait(os_timer timer,
                        os_timer_event *out_event,
                        os_deadline deadline);

/* ===== Mode 2: Quadrature Encoder ===== */
os_result os_timer_encoder_read(os_timer timer, os_timer_encoder_sample *out);
os_result os_timer_encoder_reset(os_timer timer, int64_t initial_position);

/* ===== Mode 3: Input Capture (Edge / Pulse Width / PWM Input) ===== */
os_result os_timer_capture_read(os_timer timer, os_timer_capture_sample *out);
os_result os_timer_capture_wait(os_timer timer,
                                os_timer_capture_sample *out,
                                os_deadline deadline);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_TIMER_H */
