#ifndef __DRIVERS_TYPED_USB_USB_MSC_INTERNAL_H
#define __DRIVERS_TYPED_USB_USB_MSC_INTERNAL_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#endif

#include <drivers/typed/core/thread_internal.h>
#include <drivers/typed/usb/usb_class_common.h>
#include <nuttx/compiler.h>
#include <nuttx/typed/backend/usb_msc_storage.h>
#include <nuttx/typed/block.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/usb_msc.h>

#define OS_USB_MSC_SECTOR_BYTES             512u

#ifndef CONFIG_OS_USB_MSC_DEFAULT_SVC_PRIO
#  define CONFIG_OS_USB_MSC_DEFAULT_SVC_PRIO 120
#endif
#ifndef CONFIG_OS_USB_MSC_DEFAULT_SVC_STACK
#  define CONFIG_OS_USB_MSC_DEFAULT_SVC_STACK 4096
#endif
#ifndef CONFIG_OS_USB_MSC_IO_TIMEOUT_MS
#  define CONFIG_OS_USB_MSC_IO_TIMEOUT_MS 5000
#endif
#ifndef CONFIG_OS_USB_MSC_OPEN_HANDOFF_TIMEOUT_MS
#  define CONFIG_OS_USB_MSC_OPEN_HANDOFF_TIMEOUT_MS 50
#endif
#ifndef CONFIG_OS_USB_MSC_SVC_IDLE_WAIT_MS
#  define CONFIG_OS_USB_MSC_SVC_IDLE_WAIT_MS 50
#endif
#ifndef CONFIG_OS_USB_MSC_MEDIA_CLOSE_TIMEOUT_MS
#  define CONFIG_OS_USB_MSC_MEDIA_CLOSE_TIMEOUT_MS 200
#endif
#ifndef CONFIG_OS_USB_MSC_WRITE_TAIL_GRACE_MS
#  define CONFIG_OS_USB_MSC_WRITE_TAIL_GRACE_MS 25
#endif

#define OS_USB_MSC_DEFAULT_SVC_PRIO         ((int)CONFIG_OS_USB_MSC_DEFAULT_SVC_PRIO)
#define OS_USB_MSC_DEFAULT_SVC_STACK        ((uint32_t)CONFIG_OS_USB_MSC_DEFAULT_SVC_STACK)
#define OS_USB_MSC_IO_TIMEOUT_MS            ((uint32_t)CONFIG_OS_USB_MSC_IO_TIMEOUT_MS)
#define OS_USB_MSC_OPEN_HANDOFF_TIMEOUT_MS  ((uint32_t)CONFIG_OS_USB_MSC_OPEN_HANDOFF_TIMEOUT_MS)
#define OS_USB_MSC_SVC_IDLE_WAIT_MS         ((uint32_t)CONFIG_OS_USB_MSC_SVC_IDLE_WAIT_MS)
#define OS_USB_MSC_MEDIA_CLOSE_TIMEOUT_MS   ((uint32_t)CONFIG_OS_USB_MSC_MEDIA_CLOSE_TIMEOUT_MS)
#define OS_USB_MSC_WRITE_TAIL_GRACE_MS      ((uint32_t)CONFIG_OS_USB_MSC_WRITE_TAIL_GRACE_MS)

#define MSC_SCSI_INQUIRY_LEN                36u
#define MSC_SCSI_SENSE_LEN                  18u
#define MSC_SCSI_REPORT_LUNS_LEN            16u
#define MSC_SCSI_FMT_CAP_LEN                12u
#define MSC_SCSI_MODE10_LEN                 8u
#define MSC_SCSI_READ_CAP10_LEN             8u
#define MSC_SCSI_MODE6_LEN                  4u
#define MSC_SCSI_MAX_CTRL_RESP_LEN          36u

/* SPC-4 / SBC-3 sense code for eject rejected while medium removal prevented */
#define MSC_SCSI_ASC_MEDIA_LOAD_EJECT_FAIL  0x53u
#define MSC_SCSI_ASCQ_REMOVAL_PREVENTED     0x02u

/* Strict acyclic lock hierarchy:
 *   priv->svc_lock (os_typed_pi_lock, thread context only)
 *   priv->media_lock (os_typed_pi_lock, thread context only; never nested
 *                     with svc_lock)
 *     < g_msc_registry.lock (spinlock_t)
 *       < priv->sync.session.lock (spinlock_t)
 */

typedef enum msc_bot_stage
{
  MSC_BOT_IDLE             = 0u,
  MSC_BOT_WAIT_CBW         = 1u,
  MSC_BOT_CBW_READY        = 2u,
  MSC_BOT_DATA_IN          = 3u,
  MSC_BOT_DATA_OUT         = 4u,
  MSC_BOT_STALL_WAIT_CLEAR = 5u,
  MSC_BOT_SEND_CSW         = 6u,
  MSC_BOT_NEED_RESET       = 7u
} msc_bot_stage;

typedef struct usb_msc_sync_priv
{
  os_typed_dev_sync      sync;             /* MUST remain first member */
  os_typed_pi_lock       media_lock;
  os_typed_pi_lock       svc_lock;
  sem_t                  svc_stopped_sem;
  os_typed_wait_queue    bot_waiters_q;
  os_typed_wait_queue    event_waiters_q;
  os_typed_listener_slot listener_slot;
  os_block_listener      block_listener;
  os_typed_thread        svc_thread;
  os_typed_thread_task   svc_task;
  uint32_t               pending_detach_ev;
  bool                   media_attaching;
  bool                   svc_exiting;
  bool                   accepting_cbw;
  bool                   ep_out_armed;
} usb_msc_sync_priv;

_Static_assert(sizeof(os_usb_msc) == 4u,
               "os_usb_msc handle must be 4 bytes");
_Static_assert(offsetof(usb_msc_sync_priv, sync) == 0u,
               "usb_msc_sync_priv.sync must be at offset 0");
_Static_assert(sizeof(usb_msc_sync_priv) <=
                 sizeof(((struct os_usb_msc_port *)0)->sync_storage),
               "os_usb_msc_port.sync_storage too small for usb_msc_sync_priv");
_Static_assert(_Alignof(usb_msc_sync_priv) <= _Alignof(uint64_t),
               "os_usb_msc_port.sync_storage alignment mismatch");
_Static_assert(sizeof(((struct os_usb_msc_port *)0)->cbw_raw) ==
                 OS_USB_MSC_CBW_LEN,
               "os_usb_msc_port.cbw_raw must match OS_USB_MSC_CBW_LEN");
_Static_assert(sizeof(((struct os_usb_msc_port *)0)->csw_pending_buf) ==
                 OS_USB_MSC_CSW_LEN,
               "os_usb_msc_port.csw_pending_buf must match OS_USB_MSC_CSW_LEN");

typedef struct msc_cbw_info
{
  uint32_t       tag;
  uint32_t       h_len;
  bool           h_is_in;
  const uint8_t *cdb;
  uint8_t        cb_len;
  uint8_t        opcode;
} msc_cbw_info;

typedef struct msc_xfer_ctx
{
  uint32_t    start_abort;
  uint32_t    conn_gen;
  uint32_t    ep_in_gen;
  uint32_t    ep_out_gen;
  os_deadline deadline;
  uint16_t    active_mps;
  bool        is_service;
} msc_xfer_ctx;

static inline usb_msc_sync_priv *msc_priv(struct os_usb_msc_port *port)
{
  return (usb_msc_sync_priv *)(uintptr_t)port->sync_storage;
}

static inline const usb_msc_sync_priv *msc_priv_const(
  const struct os_usb_msc_port *port)
{
  return (const usb_msc_sync_priv *)(uintptr_t)port->sync_storage;
}

static inline struct os_usb_msc_port *msc_port_from_priv(
  usb_msc_sync_priv *priv)
{
  return (struct os_usb_msc_port *)(uintptr_t)(
    (uintptr_t)priv - offsetof(struct os_usb_msc_port, sync_storage));
}

static inline struct os_usb_msc_port *msc_port_from_sync(
  os_typed_dev_sync *sync)
{
  return msc_port_from_priv(OS_CONTAINER_OF(sync, usb_msc_sync_priv, sync));
}

static inline os_deadline msc_clamp_deadline_ms(os_deadline outer,
                                                uint32_t cap_ms)
{
  return os_typed_poll_slice_deadline(outer, (uint64_t)cap_ms * UINT64_C(1000000));
}

static inline os_deadline msc_io_deadline(const msc_xfer_ctx *ctx)
{
  os_deadline cap = os_typed_deadline_after_ms(OS_USB_MSC_IO_TIMEOUT_MS);

  if (ctx->is_service)
    {
      return cap;
    }
  return ctx->deadline.monotonic_ns < cap.monotonic_ns ? ctx->deadline : cap;
}

static inline bool msc_is_conn_live_locked(const struct os_usb_msc_port *port,
                                           uint32_t conn_gen)
{
  return port->configured && port->conn_gen == conn_gen;
}

static inline bool msc_is_xfer_cancelled_locked(
  const struct os_usb_msc_port *port,
  const msc_xfer_ctx *ctx)
{
  const usb_msc_sync_priv *priv = msc_priv_const(port);
  if (ctx->is_service)
    {
      return port->service_stop_req ||
             os_typed_session_is_resetting_locked(&priv->sync.session);
    }
  return os_typed_session_is_teardown_locked(&priv->sync.session) ||
         priv->sync.session.abort_seq != ctx->start_abort;
}

static inline bool msc_is_ready_to_open_locked(
  const struct os_usb_msc_port *port)
{
  return (port->idle_cbw_running == 0u) &&
         (!port->configured ||
          port->cbw_ready ||
          (port->bot_stage != (uint8_t)MSC_BOT_CBW_READY &&
           port->bot_stage != (uint8_t)MSC_BOT_DATA_IN &&
           port->bot_stage != (uint8_t)MSC_BOT_SEND_CSW));
}

static inline void msc_encode_csw(uint8_t csw[OS_USB_MSC_CSW_LEN],
                                  uint32_t tag,
                                  uint32_t residue,
                                  uint8_t status)
{
  os_usb_put_le32(&csw[0], OS_USB_MSC_CSW_SIG);
  os_usb_put_le32(&csw[4], tag);
  os_usb_put_le32(&csw[8], residue);
  csw[12] = status;
}

static inline os_typed_waiter *msc_wake_bot_locked(
  usb_msc_sync_priv *priv,
  os_typed_wait_outcome outcome)
{
  return os_typed_wq_harvest_all_locked(&priv->bot_waiters_q, outcome);
}

static inline os_typed_waiter *msc_wake_event_locked(
  usb_msc_sync_priv *priv,
  os_typed_wait_outcome outcome)
{
  return os_typed_wq_harvest_all_locked(&priv->event_waiters_q, outcome);
}

/* =========================================================================
 * Cross-TU Internal Seams (usb_msc.c / usb_msc_bot.c / usb_msc_scsi.c)
 * ========================================================================= */

/* usb_msc.c */
void msc_emit_event(struct os_usb_msc_port *port, uint32_t events);
void msc_abort_block_unlocked(struct os_usb_msc_port *port);
os_result msc_release_media_locked(struct os_usb_msc_port *port,
                                   os_deadline deadline,
                                   bool sync_first,
                                   uint32_t event_bit);

static inline void msc_handle_media_lost_locked(struct os_usb_msc_port *port)
{
  (void)msc_release_media_locked(
    port, os_typed_deadline_after_ms(OS_USB_MSC_MEDIA_CLOSE_TIMEOUT_MS),
    false, OS_USB_MSC_EV_MEDIA_LOST);
}

static inline os_result msc_detach_media_locked(struct os_usb_msc_port *port,
                                                os_deadline deadline,
                                                bool emit_event)
{
  return msc_release_media_locked(port, deadline, true,
                                  emit_event ? OS_USB_MSC_EV_DETACHED : 0u);
}

/* usb_msc_bot.c */
extern const os_usb_function_ops g_usb_msc_fn_ops;

bool msc_parse_cbw(uint32_t rx_len,
                   const uint8_t cbw[OS_USB_MSC_CBW_LEN],
                   msc_cbw_info *out);
void msc_enter_need_reset(struct os_usb_msc_port *port,
                          bool check_gen,
                          uint32_t conn_gen,
                          bool abort_eps);
void msc_idle_complete_nodata(struct os_usb_msc_port *port,
                              const msc_cbw_info *info,
                              uint8_t status,
                              uint32_t conn_gen);
void msc_idle_send_data_in(struct os_usb_msc_port *port,
                           const msc_cbw_info *info,
                           const uint8_t *data,
                           uint32_t d_len,
                           uint16_t active_mps,
                           uint32_t conn_gen);
os_result msc_start_data_xfer(struct os_usb_msc_port *port,
                              bool is_in,
                              const uint8_t *tx_buf,
                              uint8_t *rx_buf,
                              uint32_t len,
                              const msc_xfer_ctx *ctx);
os_result msc_await_data_xfer(struct os_usb_msc_port *port,
                              bool is_in,
                              const msc_xfer_ctx *ctx,
                              os_deadline deadline,
                              uint32_t *out_xferred);
os_result msc_wait_data_xfer(struct os_usb_msc_port *port,
                             bool is_in,
                             const uint8_t *tx_buf,
                             uint8_t *rx_buf,
                             uint32_t len,
                             const msc_xfer_ctx *ctx,
                             os_deadline deadline,
                             uint32_t *out_xferred);
os_result msc_finish_csw(struct os_usb_msc_port *port,
                         uint32_t tag,
                         uint32_t residue,
                         uint8_t status,
                         uint8_t stall_ep_addr,
                         const msc_xfer_ctx *ctx,
                         os_deadline deadline);
os_result msc_complete_small_in(struct os_usb_msc_port *port,
                                const msc_cbw_info *info,
                                const uint8_t *payload,
                                uint32_t d_len,
                                const msc_xfer_ctx *ctx);
os_result msc_complete_nodata(struct os_usb_msc_port *port,
                              const msc_cbw_info *info,
                              uint8_t status,
                              const msc_xfer_ctx *ctx);
os_result msc_recv_write_chunk(struct os_usb_msc_port *port,
                               uint8_t *dst_buf,
                               uint32_t chunk_bytes,
                               bool first_rx_started,
                               const msc_xfer_ctx *ctx,
                               os_deadline chunk_dl,
                               uint32_t *inout_rx_total,
                               bool *out_short_pkt);

static inline os_result msc_start_data_in(struct os_usb_msc_port *port,
                                          const uint8_t *buf,
                                          uint32_t len,
                                          const msc_xfer_ctx *ctx)
{
  return msc_start_data_xfer(port, true, buf, NULL, len, ctx);
}

static inline os_result msc_start_data_out(struct os_usb_msc_port *port,
                                           uint8_t *buf,
                                           uint32_t max_len,
                                           const msc_xfer_ctx *ctx)
{
  return msc_start_data_xfer(port, false, NULL, buf, max_len, ctx);
}

static inline os_result msc_await_data_in(struct os_usb_msc_port *port,
                                          const msc_xfer_ctx *ctx,
                                          os_deadline deadline)
{
  return msc_await_data_xfer(port, true, ctx, deadline, NULL);
}

static inline os_result msc_await_data_out(struct os_usb_msc_port *port,
                                           const msc_xfer_ctx *ctx,
                                           os_deadline deadline,
                                           uint32_t *out_xferred)
{
  return msc_await_data_xfer(port, false, ctx, deadline, out_xferred);
}

static inline os_result msc_wait_data_in(struct os_usb_msc_port *port,
                                         const uint8_t *buf,
                                         uint32_t len,
                                         const msc_xfer_ctx *ctx,
                                         os_deadline deadline)
{
  return msc_wait_data_xfer(port, true, buf, NULL, len, ctx, deadline, NULL);
}

static inline os_result msc_wait_data_out(struct os_usb_msc_port *port,
                                          uint8_t *buf,
                                          uint32_t max_len,
                                          const msc_xfer_ctx *ctx,
                                          os_deadline deadline,
                                          uint32_t *out_xferred)
{
  return msc_wait_data_xfer(port, false, NULL, buf, max_len, ctx, deadline,
                            out_xferred);
}

/* usb_msc_scsi.c */
void msc_idle_handle_cbw(struct os_usb_msc_port *port,
                         uint32_t rx_len,
                         const uint8_t cbw[OS_USB_MSC_CBW_LEN],
                         uint16_t active_mps,
                         uint32_t conn_gen);
os_result msc_process_cbw_locked(struct os_usb_msc_port *port,
                                 uint32_t rx_len,
                                 const uint8_t cbw[OS_USB_MSC_CBW_LEN],
                                 const msc_xfer_ctx *ctx);

#endif /* __DRIVERS_TYPED_USB_USB_MSC_INTERNAL_H */
