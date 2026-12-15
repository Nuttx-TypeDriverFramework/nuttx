#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_CAN_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_CAN_H

#include <nuttx/typed/can.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_can_family_config_t
{
  os_can_frame *rx_ring_buf;
  uint32_t      nominal_bps;
  uint32_t      data_bps;
  uint16_t      std_filter_capacity;
  uint16_t      ext_filter_capacity;
  uint16_t      sw_rx_ring_frames;
  uint8_t       max_payload_bytes;
  os_can_mode   initial_mode;
  bool          fd_enabled;
  bool          brs_enabled;
} os_can_family_config_t;

typedef struct os_can_dev os_can_dev;
typedef struct os_can_backend os_can_backend;

typedef struct os_can_hw_state
{
  os_can_bus_state bus_state;
  os_can_mode      mode;
  uint8_t          tec;
  uint8_t          rec;
  os_can_lec       last_error_code;
  os_can_lec       data_last_error;
  uint8_t          tdc_value;
} os_can_hw_state;

/* tx_abort_all() and get_hw_state() execute with allow_isr = true.
 * get_hw_state() may run concurrently with set_mode(), set_filters(), and
 * recover_bus_off(). set_filters() and set_mode() may cancel queued hardware
 * TX frames on either success or error; backends clearing non-zero in-flight
 * TX masks should account for the aborted count.
 * SMP Contracts (see platform.h & <nuttx/typed/backend/sync.h>):
 * - close() and shutdown() (thread context only) MUST mask affected hardware
 *   IRQ source(s) and invoke os_device_irq_synchronize_all(dev) before return.
 * - tx_abort_all() (allow_isr = true) is strictly non-blocking and MUST NOT
 *   invoke os_device_irq_synchronize_all(dev).
 * - recover_bus_off() MUST poll abort_flag via
 *   os_typed_abort_requested(abort_flag) for SMP acquire visibility.
 */
typedef struct os_can_backend_ops
{
  os_result (*open)(os_can_backend *hw);
  os_result (*start)(os_can_backend *hw);
  os_result (*close)(os_can_backend *hw, os_deadline deadline);
  os_result (*tx_try_enqueue)(os_can_backend *hw,
                              const os_can_frame *frame);
  bool      (*tx_is_idle)(os_can_backend *hw);
  os_result (*tx_abort_all)(os_can_backend *hw, uint32_t *out_aborted);
  os_result (*poll_rx)(os_can_backend *hw);
  os_result (*set_filters)(os_can_backend *hw,
                           const os_can_filter *filters,
                           uint32_t count,
                           const os_can_global_filter *global_policy);
  os_result (*set_mode)(os_can_backend *hw, os_can_mode mode);
  os_result (*recover_bus_off)(os_can_backend *hw,
                               os_deadline deadline,
                               const volatile bool *abort_flag);
  os_result (*get_hw_state)(os_can_backend *hw, os_can_hw_state *out);
  os_result (*shutdown)(os_can_backend *hw);
} os_can_backend_ops;

struct os_can_backend
{
  const os_can_backend_ops *ops;
  os_can_dev               *owner; /* Bound by os_can_register_device() */
};

os_result os_can_register_device(const os_device_desc *dev,
                                 os_can_backend *hw);
void os_can_family_reset(void);

/* ISR-safe backend notifications (invoked from hardware ISR or poll_rx) */
void os_can_backend_notify_rx(os_can_dev *dev, const os_can_frame *frame);
void os_can_backend_notify_tx_space(os_can_dev *dev, uint32_t completed_count);
void os_can_backend_notify_event(os_can_dev *dev, uint32_t events);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_CAN_H */
