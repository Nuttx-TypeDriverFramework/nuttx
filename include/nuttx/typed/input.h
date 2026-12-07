#ifndef __INCLUDE_NUTTX_TYPED_INPUT_H
#define __INCLUDE_NUTTX_TYPED_INPUT_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

/* Generation-checked 4-byte value handle: (generation << 16) | slot_index */
typedef struct os_input
{
  uint32_t v;
} os_input;

_Static_assert(sizeof(os_input) == 4u, "os_input handle must be 4 bytes");
#define OS_INPUT_INVALID ((os_input){ 0u })

typedef struct os_input_alias
{
  const char *name;
  bool        optional;
} os_input_alias;

#define OS_INPUT_MAX_TOUCH_POINTS 10u

/* Input event kind (0 reserved invalid for zero-init safety) */
typedef enum os_input_kind
{
  OS_INPUT_KIND_TOUCH    = 1u, /* Capacitive / resistive touch point */
  OS_INPUT_KIND_KEY      = 2u, /* Physical button, keypad, switch */
  OS_INPUT_KIND_RELATIVE = 3u  /* Rotary encoder, wheel, trackball delta */
} os_input_kind;

#define OS_INPUT_KIND_BIT(k) (UINT32_C(1) << (uint32_t)(k))

typedef enum os_input_action
{
  OS_INPUT_ACTION_NONE   = 0u,
  OS_INPUT_ACTION_DOWN   = 1u, /* Touch contact down / key press */
  OS_INPUT_ACTION_MOVE   = 2u, /* Touch contact move / active update */
  OS_INPUT_ACTION_UP     = 3u, /* Touch contact lift / key release */
  OS_INPUT_ACTION_CANCEL = 4u, /* Contact cancelled (reset / sleep / transform / fault) */
  OS_INPUT_ACTION_REPEAT = 5u, /* Key auto-repeat */
  OS_INPUT_ACTION_DELTA  = 6u  /* Relative axis delta (x = dx/detents, y = dy) */
} os_input_action;

typedef enum os_input_event_flags
{
  OS_INPUT_EV_FLAG_NONE      = 0u,
  OS_INPUT_EV_FLAG_FRAME_END = 1u << 0, /* Last event in an atomic hardware scan frame */
  OS_INPUT_EV_FLAG_OVERFLOW  = 1u << 1  /* >= 1 older event dropped prior to this event */
} os_input_event_flags;

typedef enum os_input_transform_flags
{
  OS_INPUT_XFORM_NONE     = 0u,
  OS_INPUT_XFORM_SWAP_XY  = 1u << 0, /* Step 1: swap raw X and Y */
  OS_INPUT_XFORM_INVERT_X = 1u << 1, /* Step 2: X' = (out_width - 1) - X */
  OS_INPUT_XFORM_INVERT_Y = 1u << 2  /* Step 3: Y' = (out_height - 1) - Y */
} os_input_transform_flags;

#define OS_INPUT_XFORM_MASK \
  (OS_INPUT_XFORM_SWAP_XY | OS_INPUT_XFORM_INVERT_X | OS_INPUT_XFORM_INVERT_Y)

typedef enum os_input_power_state
{
  OS_INPUT_POWER_OFF    = 0u, /* Session closed / driver parked (not valid for set_power) */
  OS_INPUT_POWER_ACTIVE = 1u, /* Normal scanning and event reporting */
  OS_INPUT_POWER_SLEEP  = 2u  /* Low-power monitor or hibernate (hardware-dependent) */
} os_input_power_state;

typedef enum os_input_caps
{
  OS_INPUT_CAP_NONE        = 0u,
  OS_INPUT_CAP_TOUCH       = 1u << 0, /* Reports OS_INPUT_KIND_TOUCH */
  OS_INPUT_CAP_MULTI_TOUCH = 1u << 1, /* max_contacts >= 2 */
  OS_INPUT_CAP_PRESSURE    = 1u << 2, /* Populates pressure (0..255) */
  OS_INPUT_CAP_AREA        = 1u << 3, /* Populates contact area (0..255) */
  OS_INPUT_CAP_KEY         = 1u << 4, /* Reports OS_INPUT_KIND_KEY */
  OS_INPUT_CAP_RELATIVE    = 1u << 5, /* Reports OS_INPUT_KIND_RELATIVE */
  OS_INPUT_CAP_IRQ_DRIVEN  = 1u << 6, /* Hardware interrupt driven (else polled) */
  OS_INPUT_CAP_SLEEP       = 1u << 7, /* Supports os_input_set_power(SLEEP) */
  OS_INPUT_CAP_HW_RESET    = 1u << 8  /* Supports os_input_hw_reset() */
} os_input_caps;

typedef enum os_input_event_mask
{
  OS_INPUT_EV_NONE     = 0u,
  OS_INPUT_EV_DATA     = 1u << 0, /* New event(s) committed to ring */
  OS_INPUT_EV_OVERFLOW = 1u << 1, /* Ring wrapped and dropped older frame(s) */
  OS_INPUT_EV_ERROR    = 1u << 2  /* Bus/protocol error, recovery, or fatal fault occurred */
} os_input_event_mask;

#define OS_INPUT_EV_ALL \
  (OS_INPUT_EV_DATA | OS_INPUT_EV_OVERFLOW | OS_INPUT_EV_ERROR)

typedef enum os_input_error_detail
{
  OS_INPUT_ERR_NONE         = 0u,
  OS_INPUT_ERR_BUS_IO       = 1u, /* Underlying I2C/SPI transaction failed */
  OS_INPUT_ERR_BAD_PACKET   = 2u, /* Corrupted count/ID/checksum from controller */
  OS_INPUT_ERR_ID_MISMATCH  = 3u, /* Silicon/controller ID verification failed */
  OS_INPUT_ERR_ESD_RECOVERY = 4u, /* Hardware fault triggered automatic recovery */
  OS_INPUT_ERR_GPIO_FAULT   = 5u  /* INT/RST GPIO open or config error */
} os_input_error_detail;

static inline os_input_error_detail os_input_result_detail(os_result res)
{
  return res.domain == OS_DOMAIN_INPUT
           ? (os_input_error_detail)res.detail
           : OS_INPUT_ERR_NONE;
}

/* Relative axis IDs stored in os_input_event.code when kind == OS_INPUT_KIND_RELATIVE */
typedef enum os_input_rel_axis
{
  OS_INPUT_AXIS_WHEEL = 0u,
  OS_INPUT_AXIS_XY    = 1u
} os_input_rel_axis;

/* Fixed-size, endian/ISA-neutral, zero-pointer unified input event (exact 24 B).
 * Explicit _Alignas(8) guarantees 8-byte alignment even on 32-bit x86 SysV ABI.
 * Directly blittable to C# NativeAOT [StructLayout(LayoutKind.Sequential)].
 */
typedef struct os_input_event
{
  _Alignas(8) uint64_t ts_us; /* Offset 0:  Monotonic timestamp in microseconds */
  uint32_t frame_seq;         /* Offset 8:  Monotonic scan frame sequence */
  int16_t  x;                 /* Offset 12: Logical X px (TOUCH) or dx/detents (RELATIVE) */
  int16_t  y;                 /* Offset 14: Logical Y px (TOUCH) or dy (RELATIVE) */
  uint16_t code;              /* Offset 16: Tracking slot_id (TOUCH), keycode (KEY), axis (RELATIVE) */
  uint8_t  kind;              /* Offset 18: os_input_kind */
  uint8_t  action;            /* Offset 19: os_input_action */
  uint8_t  pressure;          /* Offset 20: Contact weight/pressure 0..255 (0 if unsupported) */
  uint8_t  area;              /* Offset 21: Contact area 0..255 (0 if unsupported) */
  uint8_t  flags;             /* Offset 22: Bitmask of os_input_event_flags */
  uint8_t  reserved;          /* Offset 23: Always 0 */
} os_input_event;

_Static_assert(sizeof(os_input_event) == 24u,
               "os_input_event must be exact 24 bytes across all ISAs");
_Static_assert(_Alignof(os_input_event) == 8u,
               "os_input_event must be 8-byte aligned");

/* Compact active touch contact inside os_input_touch_snapshot (exact 8 B) */
typedef struct os_input_touch_point
{
  int16_t x;        /* Offset 0: Transformed logical X */
  int16_t y;        /* Offset 2: Transformed logical Y */
  uint8_t slot_id;  /* Offset 4: Stable hardware tracking ID (0..15) */
  uint8_t pressure; /* Offset 5: 0..255 */
  uint8_t area;     /* Offset 6: 0..255 */
  uint8_t active;   /* Offset 7: 1 = touching, 0 = empty slot */
} os_input_touch_point;

_Static_assert(sizeof(os_input_touch_point) == 8u,
               "os_input_touch_point must be exact 8 bytes");

/* Atomic latest multi-touch frame snapshot (exact 96 B, < 128 B stack ceiling).
 * points[0..count-1] is densely packed and sorted by ascending slot_id;
 * points[count..OS_INPUT_MAX_TOUCH_POINTS-1] is guaranteed zero-filled.
 */
typedef struct os_input_touch_snapshot
{
  _Alignas(8) uint64_t ts_us;
  uint32_t             frame_seq;
  uint8_t              count;       /* Active contacts: 0..OS_INPUT_MAX_TOUCH_POINTS */
  uint8_t              reserved[3];
  os_input_touch_point points[OS_INPUT_MAX_TOUCH_POINTS];
} os_input_touch_snapshot;

_Static_assert(sizeof(os_input_touch_snapshot) == 96u,
               "os_input_touch_snapshot must be exact 96 bytes");
_Static_assert(_Alignof(os_input_touch_snapshot) == 8u,
               "os_input_touch_snapshot must be 8-byte aligned");

/* Runtime coordinate transform descriptor (exact 4 B; reserved MUST be 0) */
typedef struct os_input_transform
{
  bool    swap_xy;
  bool    invert_x;
  bool    invert_y;
  uint8_t reserved;
} os_input_transform;

_Static_assert(sizeof(os_input_transform) == 4u,
               "os_input_transform must be exact 4 bytes");

/* Immutable hardware capability and controller identity snapshot (exact 28 B) */
typedef struct os_input_info
{
  uint32_t caps;                    /* Offset 0:  Bitmask of os_input_caps */
  uint32_t kinds;                   /* Offset 4:  Bitmask of OS_INPUT_KIND_BIT(...) */
  uint32_t event_queue_capacity;    /* Offset 8:  Static ring capacity in events */
  uint32_t firmware_version;        /* Offset 12: Controller firmware revision (driver-defined; 0 if N/A) */
  uint16_t raw_width;               /* Offset 16: Physical sensor X extent (0 for non-touch) */
  uint16_t raw_height;              /* Offset 18: Physical sensor Y extent (0 for non-touch) */
  uint16_t vendor_id;               /* Offset 20: Hardware vendor/module ID (0 if N/A) */
  uint16_t product_id;              /* Offset 22: Hardware silicon/product ID (0 if N/A) */
  uint8_t  max_contacts;            /* Offset 24: 0..OS_INPUT_MAX_TOUCH_POINTS */
  uint8_t  default_transform_flags; /* Offset 25: Initial DTB os_input_transform_flags */
  uint16_t reserved;                /* Offset 26: Always 0 */
} os_input_info;

_Static_assert(sizeof(os_input_info) == 28u,
               "os_input_info must be exact 28 bytes across all ISAs");

/* Dynamic runtime counters and status snapshot (exact 40 B) */
typedef struct os_input_state
{
  _Alignas(8) uint64_t event_count; /* Offset 0:  Cumulative events committed to ring */
  uint64_t frame_count;             /* Offset 8:  Cumulative non-empty frames committed */
  uint32_t overflow_count;          /* Offset 16: Cumulative dropped events on ring wrap */
  uint32_t error_count;             /* Offset 20: Cumulative bus/packet/fatal errors */
  uint32_t recovery_count;          /* Offset 24: Cumulative successful recoveries */
  uint32_t queued_events;           /* Offset 28: Current unread events in ring */
  uint16_t logical_width;           /* Offset 32: Effective X extent under active transform */
  uint16_t logical_height;          /* Offset 34: Effective Y extent under active transform */
  uint8_t  active_contacts;         /* Offset 36: Currently touching contacts */
  uint8_t  transform_flags;         /* Offset 37: Active os_input_transform_flags */
  uint8_t  power_state;             /* Offset 38: Active os_input_power_state */
  bool     faulted;                 /* Offset 39: True when fatal hardware fault latched */
} os_input_state;

_Static_assert(sizeof(os_input_state) == 40u,
               "os_input_state must be exact 40 bytes across all ISAs");
_Static_assert(_Alignof(os_input_state) == 8u,
               "os_input_state must be 8-byte aligned");

/* Intrusive zero-blocking low-level event listener (ISR-safe, strongly typed) */
typedef struct os_input_listener
{
  void (*on_event)(struct os_input_listener *self, uint32_t events);
} os_input_listener;

/* Exclusive single-session lifecycle (open/close thread-only; abort ISR-safe) */
os_result os_input_open(const os_input_alias *alias, os_input *out);
os_result os_input_open_path(const char *path, os_input *out);
os_result os_input_open_device(const struct os_device_desc *dev,
                               os_input *out);
os_result os_input_close(os_input input, os_deadline deadline);
os_result os_input_abort(os_input input);

/* Dual consumption API:
 * - os_input_read() (thread-only, single concurrent reader; concurrent second
 *   caller returns OS_BUSY):
 *   * events == NULL || out_count == NULL || capacity == 0 => *out_count = 0
 *     (when non-NULL) and returns OS_INVALID_ARGUMENT.
 *   * OS_DEADLINE_IMMEDIATE on empty ring => *out_count = 0 and returns
 *     OS_TIMEOUT (matching UART/CAN: OS_OK guarantees *out_count >= 1).
 * - os_input_get_touch_state() (ISR-safe): O(1) non-blocking atomic snapshot
 *   (returns OS_UNSUPPORTED if OS_INPUT_CAP_TOUCH is not set).
 * - os_input_flush() (ISR-safe & thread-safe): discards unread queued events
 *   and clears overflow_latched while preserving touch_snap coherence.
 */
os_result os_input_read(os_input input,
                        os_input_event *events,
                        uint32_t capacity,
                        uint32_t *out_count,
                        os_deadline deadline);
os_result os_input_get_touch_state(os_input input,
                                   os_input_touch_snapshot *out);
os_result os_input_flush(os_input input);

/* Capability & telemetry snapshots (ISR-safe) */
os_result os_input_get_info(os_input input, os_input_info *out);
os_result os_input_get_state(os_input input, os_input_state *out);

/* Runtime coordinate transform (get ISR-safe; set thread-only; reserved must be 0),
 * power state (thread-only; ACTIVE/SLEEP only, OFF returns OS_INVALID_ARGUMENT,
 * same state returns idempotent OS_OK), and explicit reset (thread-only; gated
 * on OS_INPUT_CAP_HW_RESET).
 */
os_result os_input_get_transform(os_input input, os_input_transform *out);
os_result os_input_set_transform(os_input input,
                                 const os_input_transform *transform);
os_result os_input_set_power(os_input input, os_input_power_state state);
os_result os_input_hw_reset(os_input input);

/* Intrusive low-level listener (pass NULL to detach + drain; thread-only) */
os_result os_input_set_listener(os_input input,
                                os_input_listener *listener,
                                uint32_t event_mask);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_INPUT_H */
