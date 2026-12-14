#ifndef __DRIVERS_TYPED_USB_USB_CLASS_COMMON_H
#define __DRIVERS_TYPED_USB_USB_CLASS_COMMON_H

#include <drivers/typed/core/internal.h>
#include <drivers/typed/platform/platform_internal.h>
#include <nuttx/typed/backend/usb_dev.h>
#include <nuttx/typed/usb_spec.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct usb_class_buf_span
{
  const uint8_t *ptr;
  uint32_t       bytes;
} usb_class_buf_span;

typedef os_result (*usb_class_init_port_fn)(os_typed_dev_sync *sync,
                                            os_usb_dev_port *parent,
                                            os_typed_cb_ctx *user_ctx);
typedef void (*usb_class_cleanup_port_fn)(os_typed_dev_sync *sync,
                                          os_typed_cb_ctx *user_ctx);
typedef bool (*usb_class_extra_busy_fn)(const os_typed_dev_sync *sync,
                                        os_typed_cb_ctx *user_ctx);
typedef os_result (*usb_class_rereg_fn)(os_typed_dev_sync *sync,
                                        os_typed_cb_ctx *user_ctx);

typedef struct usb_stream_tx_ctx
{
  os_typed_session    *session;
  os_typed_wait_queue *tx_ep_wq;
  os_usb_dev_port     *parent;
  const bool          *configured;
  const uint32_t      *conn_gen;
  const uint32_t      *extra_gen;
  bool                *tx_ep_busy;
  bool                *tx_completed;
  bool                *tx_disconnected;
  os_result           *tx_status;
  uint32_t             start_abort;
  uint32_t             start_conn_gen;
  uint32_t             start_extra_gen;
  uint32_t             start_ep_gen;
  uint8_t              ep_in;
  uint16_t             extra_gen_err_code;
} usb_stream_tx_ctx;

static inline os_result usb_class_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_USB, 0u, 0u);
}

static inline os_result usb_class_norm_res(os_result res)
{
  return os_typed_norm_res(res, OS_DOMAIN_USB);
}

static inline bool usb_class_ep_num_valid(uint8_t ep_num)
{
  return ep_num > 0u && ep_num < OS_USB_DEV_MAX_ENDPOINTS;
}

uint32_t usb_class_align_up_u32(uint32_t value, uint32_t align);
bool usb_class_buf_valid(const uint8_t *buf,
                         uint32_t bytes,
                         uint32_t min_bytes,
                         uint32_t ptr_align,
                         uint32_t size_align);

static inline uint16_t usb_class_active_mps(os_usb_speed speed,
                                            uint16_t fs_mps,
                                            uint16_t hs_mps)
{
  return (speed == OS_USB_SPEED_HIGH) ? hs_mps : fs_mps;
}

static inline uint16_t usb_class_max_mps(uint16_t fs_mps, uint16_t hs_mps)
{
  return hs_mps > fs_mps ? hs_mps : fs_mps;
}

void usb_class_close_ep_pair(os_usb_dev_port *parent,
                             uint8_t ep_in,
                             uint32_t ep_in_gen,
                             uint8_t ep_out,
                             uint32_t ep_out_gen,
                             bool abort_first);

/* Out-of-line shared helpers implemented in usb_class_common.c */

bool usb_class_parent_hs_capable(const struct os_device_desc *parent_dev);
bool usb_class_validate_bulk_mps(uint16_t fs_mps,
                                 uint16_t hs_mps,
                                 bool parent_hs,
                                 bool use_dma,
                                 uint32_t dma_align);
bool usb_class_check_no_buf_overlap(const usb_class_buf_span *spans,
                                    size_t count);

os_result usb_class_probe_register(os_typed_registry *reg,
                                   uint8_t *port_base,
                                   size_t zero_bytes,
                                   size_t sync_offset,
                                   os_usb_dev_port *parent,
                                   os_usb_function *fn,
                                   os_typed_listener_slot *listener_slot,
                                   usb_class_init_port_fn init_port,
                                   usb_class_cleanup_port_fn cleanup_port,
                                   os_typed_cb_ctx *user_ctx,
                                   usb_class_extra_busy_fn extra_busy_locked,
                                   usb_class_rereg_fn on_rereg_locked);

void usb_class_reset_pass1_drain(os_typed_dev_sync *sync,
                                 os_usb_dev_port *parent,
                                 os_usb_function *fn,
                                 os_typed_listener_slot *listener_slot);

os_result usb_class_gate_acquire(os_typed_fifo_gate *gate,
                                 os_typed_session *session,
                                 const bool *configured,
                                 uint32_t start_abort,
                                 os_deadline deadline,
                                 os_typed_fifo_gate_check_fn check_fn,
                                 uintptr_t tag);

os_result usb_stream_tx_wait(const usb_stream_tx_ctx *ctx,
                             const uint8_t *tx_ptr,
                             uint32_t tx_len,
                             os_deadline deadline);

os_result usb_stream_send_buf(const usb_stream_tx_ctx *ctx,
                              uint8_t *tx_buf,
                              uint32_t tx_buf_bytes,
                              uint16_t active_mps,
                              const uint8_t *src,
                              uint32_t len,
                              bool auto_zlp,
                              bool send_empty_zlp,
                              os_deadline deadline,
                              uint32_t *out_sent);

#endif /* __DRIVERS_TYPED_USB_USB_CLASS_COMMON_H */
