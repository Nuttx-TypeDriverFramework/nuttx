#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_INPUT_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_INPUT_H

#include <nuttx/typed/input.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_input_dev os_input_dev;
typedef struct os_input_backend os_input_backend;

/* Three-state error severity reported by backends to the family core */
typedef enum os_input_error_event
{
  OS_INPUT_ERR_EV_TRANSIENT = 0u, /* Single bus/packet error: error_count++ */
  OS_INPUT_ERR_EV_RECOVERED = 1u, /* Recovery succeeded: recovery_count++, faulted = false */
  OS_INPUT_ERR_EV_FATAL     = 2u  /* Exhausted retries: error_count++, faulted = true */
} os_input_error_event;

/* Decoded from DTB family-config (strictly ISA-neutral) */
typedef struct os_input_family_config_t
{
  uint8_t *event_ring;       /* CRefStorage slice from g_os_input_event_pool (8-byte aligned) */
  uint32_t event_ring_bytes; /* Exact slice byte length = capacity * sizeof(os_input_event) */
  uint16_t raw_width;        /* Physical sensor X extent (0 for non-touch) */
  uint16_t raw_height;       /* Physical sensor Y extent (0 for non-touch) */
  uint8_t  max_contacts;     /* 0..OS_INPUT_MAX_TOUCH_POINTS */
  uint8_t  transform_flags;  /* Initial os_input_transform_flags */
} os_input_family_config_t;

/* Raw untransformed touch contact submitted by touch controller backend (8 B) */
typedef struct os_input_raw_touch_point
{
  uint16_t raw_x;
  uint16_t raw_y;
  uint8_t  slot_id;  /* Stable hardware tracking ID (0..15) */
  uint8_t  pressure; /* 0..255 */
  uint8_t  area;     /* 0..255 */
  uint8_t  reserved;
} os_input_raw_touch_point;

_Static_assert(sizeof(os_input_raw_touch_point) == 8u,
               "os_input_raw_touch_point must be exact 8 bytes");

/* Atomic raw scan frame submitted by touch controller backend (exact 96 B) */
typedef struct os_input_raw_touch_frame
{
  _Alignas(8) uint64_t     ts_us;  /* 0 = input core stamps os_typed_now_ns() / 1000 */
  uint8_t                  count;  /* 0..max_contacts currently active contacts */
  uint8_t                  reserved[7];
  os_input_raw_touch_point points[OS_INPUT_MAX_TOUCH_POINTS];
} os_input_raw_touch_frame;

_Static_assert(sizeof(os_input_raw_touch_frame) == 96u,
               "os_input_raw_touch_frame must be exact 96 bytes");
_Static_assert(_Alignof(os_input_raw_touch_frame) == 8u,
               "os_input_raw_touch_frame must be 8-byte aligned");

/* Orthogonal thread-context-only lifecycle & power ops */
typedef struct os_input_backend_ops
{
  /* Required: called on session open (0->1) under ctrl_lock.
   * Acquire parent bus/GPIO sessions, arm IRQ or polling.
   */
  os_result (*start)(os_input_backend *hw);

  /* Required: called on session close (1->0) or os_input_family_reset() under ctrl_lock.
   * Detach IRQ listeners, abort in-flight bus I/O, drain deferred work, close bus/GPIO.
   * SMP Backend IRQ-Quiesce Contract (see platform.h): stop() MUST mask
   * affected hardware IRQ source(s) and invoke
   * os_device_irq_synchronize_all(dev) before returning.
   */
  os_result (*stop)(os_input_backend *hw);

  /* Optional (NULL unless OS_INPUT_CAP_SLEEP is advertised): ACTIVE <-> SLEEP */
  os_result (*set_power)(os_input_backend *hw, os_input_power_state state);

  /* Optional (NULL unless OS_INPUT_CAP_HW_RESET is advertised): explicit hardware reset.
   * On OS_OK return, hardware is active and re-armed; core sets power_state = ACTIVE
   * and clears faulted = false.
   */
  os_result (*hw_reset)(os_input_backend *hw);
} os_input_backend_ops;

struct os_input_backend
{
  const os_input_backend_ops *ops;
  os_input_info               info;  /* Read-only / immutable post-registration;
                                      * backend supplies caps/kinds/vendor/product/fw_ver,
                                      * effective normalized metadata is via os_input_get_info(). */
  os_input_dev               *owner; /* Bound by os_input_register_device() */
};

/* Registration & platform reset */
os_result os_input_register_device(const os_device_desc *dev,
                                   os_input_backend *backend);
void      os_input_family_reset(void);

/* Non-blocking ISR-safe & thread-safe event submission hooks */
void      os_input_backend_submit_touch_frame(os_input_dev *dev,
                                              const os_input_raw_touch_frame *frame);
void      os_input_backend_cancel_all_touches(os_input_dev *dev,
                                              uint64_t ts_us);
void      os_input_backend_submit_event(os_input_dev *dev,
                                        const os_input_event *event);
void      os_input_backend_report_error(os_input_dev *dev,
                                        os_input_error_event event);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_INPUT_H */
