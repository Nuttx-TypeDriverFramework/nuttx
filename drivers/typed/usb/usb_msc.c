#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>
#include <nuttx/typed/backend/usb_dev.h>
#include <nuttx/typed/backend/usb_msc_storage.h>
#include <nuttx/typed/block.h>
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
#  include <nuttx/typed/dma.h>
#endif
#include <nuttx/typed/platform.h>
#include <nuttx/typed/usb_msc.h>
#include <nuttx/typed/usb_spec.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static inline uint32_t usb_msc_dma_align_bytes(void)
{
  return os_typed_dma_align_bytes();
}

#ifdef __NuttX__
#  include <nuttx/kthread.h>
#elif defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <Windows.h>
#else
#  include <pthread.h>
#endif

#define OS_USB_MSC_SECTOR_BYTES        512u
#define OS_USB_MSC_DEFAULT_SVC_PRIO    120
#define OS_USB_MSC_DEFAULT_SVC_STACK   4096u
#define OS_USB_MSC_IO_TIMEOUT_MS       5000u

typedef enum msc_bot_stage
{
  MSC_BOT_IDLE = 0u,
  MSC_BOT_WAIT_CBW = 1u,
  MSC_BOT_CBW_READY = 2u,
  MSC_BOT_DATA_IN = 3u,
  MSC_BOT_DATA_OUT = 4u,
  MSC_BOT_STALL_WAIT_CLEAR = 5u,
  MSC_BOT_SEND_CSW = 6u,
  MSC_BOT_NEED_RESET = 7u
} msc_bot_stage;

typedef struct usb_msc_sync_priv
{
  os_typed_reg_node       reg_node;
  os_typed_session        session;
  os_typed_pi_lock        media_lock;
  os_typed_pi_lock        svc_lock;
  sem_t                   bot_sem;
  sem_t                   event_wait_sem;
  sem_t                   svc_stopped_sem;
  os_typed_listener_slot  listener_slot;
  os_block_listener       block_listener;
#ifdef __NuttX__
  pid_t                   svc_tid;
#elif defined(_WIN32)
  HANDLE                  svc_thread;
#else
  pthread_t               svc_thread;
  bool                    svc_thread_valid;
#endif
  bool                    media_attaching;
} usb_msc_sync_priv;

_Static_assert(sizeof(os_usb_msc) == 4u,
               "os_usb_msc handle must be 4 bytes");
_Static_assert(sizeof(usb_msc_sync_priv) <=
               sizeof(((struct os_usb_msc_port *)0)->sync_storage),
               "os_usb_msc_port.sync_storage too small");
_Static_assert(_Alignof(usb_msc_sync_priv) <= _Alignof(uint64_t),
               "os_usb_msc_port.sync_storage alignment mismatch");

static os_typed_registry g_msc_registry = OS_TYPED_REGISTRY_INIT;

static inline os_result usb_msc_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_USB, 0u, 0u);
}

static inline os_result usb_msc_norm_res(os_result res)
{
  return os_typed_norm_res(res, OS_DOMAIN_USB);
}

static inline usb_msc_sync_priv *msc_priv(struct os_usb_msc_port *port)
{
  return (usb_msc_sync_priv *)(uintptr_t)port->sync_storage;
}

static inline struct os_usb_msc_port *msc_port_from_priv(
    usb_msc_sync_priv *priv)
{
  return (struct os_usb_msc_port *)(
    (uintptr_t)priv - offsetof(struct os_usb_msc_port, sync_storage));
}

static inline bool is_msc_port_ready(const struct os_usb_msc_port *port)
{
  return port != NULL &&
         port->initialized &&
         port->registered &&
         !port->resetting &&
         port->dev != NULL &&
         port->dev->state == OS_DEVICE_STATE_READY;
}

static void msc_copy_padded_ascii(uint8_t *dst,
                                  size_t dst_len,
                                  const char *src)
{
  size_t i = 0u;

  if (src != NULL)
    {
      while (i < dst_len && src[i] != '\0')
        {
          dst[i] = (uint8_t)src[i];
          i++;
        }
    }

  while (i < dst_len)
    {
      dst[i++] = (uint8_t)' ';
    }
}

static void msc_copy_cstr(char *dst, size_t dst_cap, const char *src)
{
  size_t i = 0u;

  if (dst == NULL || dst_cap == 0u)
    {
      return;
    }

  if (src != NULL)
    {
      while (i + 1u < dst_cap && src[i] != '\0')
        {
          dst[i] = src[i];
          i++;
        }
    }
  dst[i] = '\0';
}

static inline void post_sem_n(sem_t *sem, uint32_t count)
{
  os_typed_sem_post_n(sem, count);
}

static struct os_usb_msc_port *find_msc_port_by_slot(uint16_t slot)
{
  os_typed_reg_node *node = os_typed_reg_find(&g_msc_registry, slot);
  if (node == NULL)
    {
      return NULL;
    }

  return msc_port_from_priv(
    OS_CONTAINER_OF(node, usb_msc_sync_priv, reg_node));
}

static struct os_usb_msc_port *msc_port_from_device(
    const os_device_desc *dev)
{
  os_usb_msc_instance *inst;

  if (dev == NULL || dev->family != OS_FAMILY_USB_MSC ||
      dev->runtime == NULL)
    {
      return NULL;
    }

  inst = (os_usb_msc_instance *)(uintptr_t)dev->runtime;
  if (!inst->port.initialized || !inst->port.registered ||
      inst->port.resetting)
    {
      return NULL;
    }

  return &inst->port;
}

/* =========================================================================
 * Event Notification (Sticky wait_event Bitmap + Independent Single-Slot CB)
 * ========================================================================= */

static void msc_emit_event(struct os_usb_msc_port *port, uint32_t events)
{
  usb_msc_sync_priv *priv;
  os_usb_msc_listener *cb = NULL;
  uint32_t hit = 0u;
  uint32_t wake_ev = 0u;
  uint32_t wake_session = 0u;
  uint32_t wake_listener = 0u;
  irqstate_t flags;

  if (port == NULL || !port->initialized || events == 0u)
    {
      return;
    }

  priv = msc_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (priv->session.open && !priv->session.closing && !port->resetting)
    {
      port->pending_events |= events;
      wake_ev = port->event_waiters;

      if (port->listener != NULL && port->listener->on_event != NULL)
        {
          hit = port->listener_mask & events;
          if (hit != 0u &&
              os_typed_session_try_enter_op_locked(&priv->session))
            {
              if (os_typed_listener_slot_enter_locked(&priv->listener_slot))
                {
                  cb = port->listener;
                }
              else
                {
                  wake_session =
                    os_typed_session_leave_op_locked(&priv->session);
                }
            }
        }
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_session_notify_quiesce(&priv->session, wake_session);
  post_sem_n(&priv->event_wait_sem, wake_ev);

  if (cb == NULL)
    {
      return;
    }

  cb->on_event(cb, hit);

  flags = spin_lock_irqsave(&priv->session.lock);
  wake_listener = os_typed_listener_slot_leave_locked(&priv->listener_slot);
  wake_session = os_typed_session_leave_op_locked(&priv->session);
  spin_unlock_irqrestore(&priv->session.lock, flags);
  os_typed_listener_slot_notify_quiesce(&priv->listener_slot, wake_listener);
  os_typed_session_notify_quiesce(&priv->session, wake_session);
}

static os_result msc_acquire_op(os_usb_msc handle,
                                bool allow_isr,
                                struct os_usb_msc_port **out_port,
                                uint32_t *out_abort_seq)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  struct os_usb_msc_port *port;
  usb_msc_sync_priv *priv;
  os_result res;

  *out_port = NULL;
  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return usb_msc_res(OS_NOT_FOUND);
    }

  port = find_msc_port_by_slot(slot);
  if (!is_msc_port_ready(port))
    {
      return usb_msc_res(OS_NOT_FOUND);
    }

  priv = msc_priv(port);
  res = os_typed_session_acquire_op(&priv->session, handle.v,
                                    OS_DOMAIN_USB, allow_isr, out_abort_seq);
  if (res.code != OS_OK)
    {
      return res;
    }

  *out_port = port;
  return OS_RESULT_OK;
}

static void msc_release_op(struct os_usb_msc_port *port)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  os_typed_session_release_op(&priv->session);
}

/* =========================================================================
 * Sense, BOT Transport & Control-Plane SCSI Shared Helpers
 * ========================================================================= */

typedef struct msc_cbw_info
{
  uint32_t       tag;
  uint32_t       h_len;
  bool           h_is_in;
  const uint8_t *cdb;
  uint8_t        cb_len;
  uint8_t        opcode;
} msc_cbw_info;

typedef enum msc_ctrl_scsi_result
{
  MSC_CTRL_SCSI_NOT_HANDLED = 0u,
  MSC_CTRL_SCSI_DATA_IN     = 1u,
  MSC_CTRL_SCSI_FAILED      = 2u
} msc_ctrl_scsi_result;

static bool msc_parse_cbw(uint32_t rx_len,
                          const uint8_t cbw[OS_USB_MSC_CBW_LEN],
                          msc_cbw_info *out)
{
  uint32_t sig;
  uint8_t cbw_flags;
  uint8_t lun;
  uint8_t cb_len;

  if (rx_len != OS_USB_MSC_CBW_LEN || cbw == NULL || out == NULL)
    {
      return false;
    }

  sig = os_usb_get_le32(&cbw[0]);
  cbw_flags = cbw[12];
  lun = cbw[13];
  cb_len = cbw[14];

  if (sig != OS_USB_MSC_CBW_SIG || lun != 0u ||
      cb_len == 0u || cb_len > 16u ||
      (cbw_flags & 0x7Fu) != 0u)
    {
      return false;
    }

  out->tag = os_usb_get_le32(&cbw[4]);
  out->h_len = os_usb_get_le32(&cbw[8]);
  out->h_is_in = (cbw_flags & OS_USB_MSC_CBW_FLAG_DATA_IN) != 0u;
  out->cdb = &cbw[15];
  out->cb_len = cb_len;
  out->opcode = cbw[15];
  return true;
}

static void msc_set_sense_checked(struct os_usb_msc_port *port,
                                  bool check_gen,
                                  uint32_t conn_gen,
                                  uint8_t sk,
                                  uint8_t asc,
                                  uint8_t ascq)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  irqstate_t flags = spin_lock_irqsave(&priv->session.lock);

  if (!check_gen ||
      (port->configured && !port->resetting && port->conn_gen == conn_gen))
    {
      port->sense_key = sk;
      port->sense_asc = asc;
      port->sense_ascq = ascq;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);
}

static void msc_set_sense(struct os_usb_msc_port *port,
                          uint8_t sk,
                          uint8_t asc,
                          uint8_t ascq)
{
  msc_set_sense_checked(port, false, 0u, sk, asc, ascq);
}

static void msc_arm_cbw(struct os_usb_msc_port *port)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint16_t mps = 0u;
  bool should_arm = false;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  if (port->configured && !port->resetting &&
      port->bot_stage == MSC_BOT_WAIT_CBW &&
      port->active_mps > 0u)
    {
      mps = port->active_mps;
      should_arm = true;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (!should_arm)
    {
      return;
    }

  /* Arm exact active_mps (FS=64B, HS=512B) into os_typed_dma_align_bytes()-aligned
   * cbw_csw_buf so DWC2 OUT DMA never overruns the 31B CBW payload boundary!
   */
  (void)os_usb_dev_ep_rx(port->parent,
                         os_usb_ep_addr_out(port->config.ep_bulk_out),
                         port->config.cbw_csw_buf,
                         (uint32_t)mps);
}

static void msc_enter_need_reset(struct os_usb_msc_port *port,
                                 bool check_gen,
                                 uint32_t conn_gen,
                                 bool abort_eps)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  uint8_t ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);
  os_usb_dev_port *parent = NULL;
  bool do_hw = false;
  uint32_t wake_bot = 0u;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  if (port->configured && !port->resetting &&
      (!check_gen || port->conn_gen == conn_gen))
    {
      port->error_count++;
      port->bot_stage = MSC_BOT_NEED_RESET;
      port->bot_reset_received = false;
      port->need_reset_in_halted = true;
      port->need_reset_out_halted = true;
      port->stalled_ep_addr = 0u;
      port->csw_pending = false;
      port->cbw_ready = false;
      port->cbw_rx_len = 0u;
      port->data_in_done = false;
      port->data_out_done = false;
      port->csw_in_flight = false;
      port->conn_gen++;
      wake_bot = port->bot_waiters;
      parent = port->parent;
      do_hw = (parent != NULL);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (do_hw)
    {
      if (abort_eps)
        {
          os_usb_dev_ep_abort(parent, ep_in);
          os_usb_dev_ep_abort(parent, ep_out);
        }
      (void)os_usb_dev_ep_stall(parent, ep_in, true);
      (void)os_usb_dev_ep_stall(parent, ep_out, true);
    }

  post_sem_n(&priv->bot_sem, wake_bot);
}

static void msc_tx_csw_async(struct os_usb_msc_port *port,
                             const uint8_t csw[OS_USB_MSC_CSW_LEN],
                             uint32_t conn_gen)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  os_usb_dev_port *parent;
  uint32_t wake_bot = 0u;
  bool rearm = false;
  os_result tx_res;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!port->configured || port->resetting || port->conn_gen != conn_gen ||
      port->parent == NULL)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  parent = port->parent;
  port->csw_pending = false;
  port->stalled_ep_addr = 0u;
  port->bot_stage = MSC_BOT_SEND_CSW;
  port->csw_in_flight = true;
  memcpy(port->config.cbw_csw_buf, csw, OS_USB_MSC_CSW_LEN);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  tx_res = os_usb_dev_ep_tx(parent, ep_in,
                            port->config.cbw_csw_buf,
                            OS_USB_MSC_CSW_LEN);
  if (tx_res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->configured && !port->resetting &&
          port->conn_gen == conn_gen &&
          port->bot_stage == MSC_BOT_SEND_CSW &&
          port->csw_in_flight)
        {
          port->csw_in_flight = false;
          port->bot_stage = MSC_BOT_WAIT_CBW;
          wake_bot = port->bot_waiters;
          rearm = true;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }

  post_sem_n(&priv->bot_sem, wake_bot);
  if (rearm)
    {
      msc_arm_cbw(port);
    }
}

static msc_ctrl_scsi_result msc_build_ctrl_scsi_resp(
    struct os_usb_msc_port *port,
    const msc_cbw_info *cbw,
    bool check_gen,
    uint32_t conn_gen,
    uint8_t resp[36],
    uint32_t *out_len)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  const uint8_t *cdb = cbw->cdb;
  irqstate_t flags;

  *out_len = 0u;

  switch (cbw->opcode)
    {
      case OS_USB_SCSI_INQUIRY:
        {
          uint32_t alloc_len = (uint32_t)os_usb_get_be16(&cdb[3]);

          if ((cdb[1] & 0x01u) != 0u)
            {
              msc_set_sense_checked(port, check_gen, conn_gen,
                                    OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                                    OS_USB_SCSI_ASC_INVALID_FIELD_IN_CDB, 0u);
              return MSC_CTRL_SCSI_FAILED;
            }

          memset(resp, 0, 36u);
          resp[0] = 0x00u; /* Direct-access block device */
          resp[1] = 0x80u; /* RMB = 1 (Removable media) */
          resp[2] = 0x04u; /* SPC-2 */
          resp[3] = 0x02u; /* Response data format = 2 */
          resp[4] = 31u;   /* Additional length = 36 - 5 */
          msc_copy_padded_ascii(&resp[8], 8u, port->config.vendor_str);
          msc_copy_padded_ascii(&resp[16], 16u, port->config.product_str);
          msc_copy_padded_ascii(&resp[32], 4u, port->config.revision_str);

          *out_len = alloc_len < 36u ? alloc_len : 36u;
          return MSC_CTRL_SCSI_DATA_IN;
        }

      case OS_USB_SCSI_REQUEST_SENSE:
        {
          uint32_t alloc_len = (uint32_t)cdb[4];
          uint8_t sk = OS_USB_SCSI_SENSE_NO_SENSE;
          uint8_t asc = 0u;
          uint8_t ascq = 0u;

          flags = spin_lock_irqsave(&priv->session.lock);
          if (!check_gen ||
              (port->configured && !port->resetting &&
               port->conn_gen == conn_gen))
            {
              sk = port->sense_key;
              asc = port->sense_asc;
              ascq = port->sense_ascq;
              port->sense_key = OS_USB_SCSI_SENSE_NO_SENSE;
              port->sense_asc = 0u;
              port->sense_ascq = 0u;
            }
          spin_unlock_irqrestore(&priv->session.lock, flags);

          memset(resp, 0, 18u);
          resp[0] = 0x70u; /* Current errors, Fixed Format */
          resp[2] = (uint8_t)(sk & 0x0Fu);
          resp[7] = 10u;   /* Additional sense length */
          resp[12] = asc;
          resp[13] = ascq;

          *out_len = alloc_len < 18u ? alloc_len : 18u;
          return MSC_CTRL_SCSI_DATA_IN;
        }

      case OS_USB_SCSI_READ_FORMAT_CAPACITIES:
        {
          uint32_t alloc_len = (uint32_t)os_usb_get_be16(&cdb[7]);
          bool ready;
          uint64_t sectors;
          uint32_t sec_bytes;
          uint32_t cap_blocks;

          flags = spin_lock_irqsave(&priv->session.lock);
          ready = port->media_attached && !port->host_ejected;
          sectors = port->sector_count;
          sec_bytes = port->sector_bytes != 0u
                        ? port->sector_bytes
                        : OS_USB_MSC_SECTOR_BYTES;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          cap_blocks = !ready ? 0u
                              : (sectors > UINT32_MAX ? UINT32_MAX
                                                      : (uint32_t)sectors);

          memset(resp, 0, 12u);
          resp[3] = 8u; /* Capacity List Length */
          os_usb_put_be32(&resp[4], cap_blocks);
          resp[8] = ready ? 0x02u : 0x03u; /* Formatted vs No Media */
          resp[9] = (uint8_t)((sec_bytes >> 16) & 0xFFu);
          resp[10] = (uint8_t)((sec_bytes >> 8) & 0xFFu);
          resp[11] = (uint8_t)(sec_bytes & 0xFFu);

          *out_len = alloc_len < 12u ? alloc_len : 12u;
          return MSC_CTRL_SCSI_DATA_IN;
        }

      case OS_USB_SCSI_MODE_SENSE_6:
        {
          uint32_t alloc_len = (uint32_t)cdb[4];
          bool ro;

          flags = spin_lock_irqsave(&priv->session.lock);
          ro = port->media_read_only;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          resp[0] = 3u;                 /* Mode data length */
          resp[1] = 0u;                 /* Medium type */
          resp[2] = ro ? 0x80u : 0x00u; /* Device-specific parameter (WP) */
          resp[3] = 0u;                 /* Block descriptor length */

          *out_len = alloc_len < 4u ? alloc_len : 4u;
          return MSC_CTRL_SCSI_DATA_IN;
        }

      case OS_USB_SCSI_MODE_SENSE_10:
        {
          uint32_t alloc_len = (uint32_t)os_usb_get_be16(&cdb[7]);
          bool ro;

          flags = spin_lock_irqsave(&priv->session.lock);
          ro = port->media_read_only;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          memset(resp, 0, 8u);
          os_usb_put_be16(&resp[0], 6u); /* Mode data length */
          resp[3] = ro ? 0x80u : 0x00u;  /* Device-specific parameter (WP) */

          *out_len = alloc_len < 8u ? alloc_len : 8u;
          return MSC_CTRL_SCSI_DATA_IN;
        }

      case OS_USB_SCSI_REPORT_LUNS:
        {
          uint32_t alloc_len = os_usb_get_be32(&cdb[6]);

          memset(resp, 0, 16u);
          os_usb_put_be32(&resp[0], 8u); /* Single LUN (LUN 0) list length */

          *out_len = alloc_len < 16u ? alloc_len : 16u;
          return MSC_CTRL_SCSI_DATA_IN;
        }

      default:
        return MSC_CTRL_SCSI_NOT_HANDLED;
    }
}

/* =========================================================================
 * Block Media Watcher & Safe Detach / Media-Lost Cleanup
 * ========================================================================= */

static void msc_block_on_event(os_block_listener *self, uint32_t events)
{
  usb_msc_sync_priv *priv =
    OS_CONTAINER_OF(self, usb_msc_sync_priv, block_listener);
  struct os_usb_msc_port *port;
  uint32_t wake_bot = 0u;
  irqstate_t flags;

  if ((events & OS_BLOCK_EV_MEDIA_REMOVED) == 0u)
    {
      return;
    }

  port = msc_port_from_priv(priv);
  if (port == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (port->initialized && (port->media_attached || priv->media_attaching))
    {
      port->media_removed_pending = true;
      wake_bot = port->bot_waiters;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  post_sem_n(&priv->bot_sem, wake_bot);
}

static void msc_unwatch_block_locked(struct os_usb_msc_port *port)
{
  usb_msc_sync_priv *priv = msc_priv(port);

  if (port->block_watch_dev == NULL)
    {
      return;
    }

  (void)os_block_unwatch_media_device(port->block_watch_dev,
                                      &priv->block_listener);
  port->block_watch_dev = NULL;
}

/* Caller MUST hold priv->media_lock */
static void msc_handle_media_lost_locked(struct os_usb_msc_port *port)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  os_block old_blk;
  bool had_media;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  had_media = port->media_attached;
  old_blk = port->blk;
  port->blk.v = 0u;
  port->media_attached = false;
  port->media_read_only = false;
  port->host_ejected = false;
  port->ua_pending = false;
  port->media_removed_pending = false;
  port->sector_count = 0u;
  port->sector_bytes = OS_USB_MSC_SECTOR_BYTES;
  port->sense_key = OS_USB_SCSI_SENSE_NOT_READY;
  port->sense_asc = OS_USB_SCSI_ASC_MEDIUM_NOT_PRESENT;
  port->sense_ascq = 0u;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (old_blk.v != 0u)
    {
      (void)os_block_close(old_blk, OS_DEADLINE_MS(200u));
    }
  msc_unwatch_block_locked(port);

  if (had_media)
    {
      msc_emit_event(port, OS_USB_MSC_EV_MEDIA_LOST);
    }
}

/* Caller MUST hold priv->media_lock */
static os_result msc_detach_media_locked(struct os_usb_msc_port *port,
                                         os_deadline deadline,
                                         bool emit_event)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  os_block old_blk;
  bool had_media;
  os_result close_res = OS_RESULT_OK;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  had_media = port->media_attached;
  old_blk = port->blk;
  port->blk.v = 0u;
  port->media_attached = false;
  port->media_read_only = false;
  port->host_ejected = false;
  port->ua_pending = false;
  port->media_removed_pending = false;
  port->sector_count = 0u;
  port->sector_bytes = OS_USB_MSC_SECTOR_BYTES;
  port->sense_key = OS_USB_SCSI_SENSE_NOT_READY;
  port->sense_asc = OS_USB_SCSI_ASC_MEDIUM_NOT_PRESENT;
  port->sense_ascq = 0u;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (old_blk.v != 0u)
    {
      (void)os_block_sync(old_blk, deadline);
      close_res = os_block_close(old_blk, deadline);
      if (close_res.code == OS_NOT_FOUND ||
          close_res.code == OS_NO_MEDIA ||
          close_res.code == OS_MEDIA_CHANGED)
        {
          close_res = OS_RESULT_OK;
        }
    }

  msc_unwatch_block_locked(port);

  if (had_media && emit_event)
    {
      msc_emit_event(port, OS_USB_MSC_EV_DETACHED);
    }

  return close_res;
}

/* =========================================================================
 * USB Function Callbacks (BOT + EP0 Class Requests + Clear Halt Recovery)
 * ========================================================================= */

static void msc_handle_disconnect_or_reset(struct os_usb_msc_port *port)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  bool was_configured;
  uint32_t wake_bot;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  was_configured = port->configured;
  port->configured = false;
  port->active_mps = 0u;
  port->bot_stage = MSC_BOT_IDLE;
  port->bot_reset_received = false;
  port->need_reset_in_halted = false;
  port->need_reset_out_halted = false;
  port->stalled_ep_addr = 0u;
  port->csw_pending = false;
  port->cbw_ready = false;
  port->cbw_rx_len = 0u;
  port->data_in_done = false;
  port->data_out_done = false;
  port->csw_in_flight = false;
  port->conn_gen++;
  port->reset_count++;
  wake_bot = port->bot_waiters;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  post_sem_n(&priv->bot_sem, wake_bot);

  if (was_configured)
    {
      msc_emit_event(port, OS_USB_MSC_EV_DISCONNECTED);
    }
}

static os_result msc_fn_set_config(os_usb_function *fn,
                                   bool active,
                                   os_usb_speed speed)
{
  struct os_usb_msc_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_msc_port, fn);
  usb_msc_sync_priv *priv = msc_priv(port);
  uint16_t active_mps;
  uint8_t ep_in;
  uint8_t ep_out;
  uint32_t wake_bot;
  os_result res;
  irqstate_t flags;

  if (!active)
    {
      msc_handle_disconnect_or_reset(port);
      return OS_RESULT_OK;
    }

  active_mps = (speed == OS_USB_SPEED_HIGH)
                 ? port->config.hs_mps
                 : port->config.fs_mps;
  if (active_mps == 0u ||
      (uint32_t)active_mps > port->config.cbw_csw_bytes ||
      (uint32_t)active_mps > port->config.io_buf_bytes)
    {
      return usb_msc_res(OS_INVALID_ARGUMENT);
    }

  ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);

  res = os_usb_dev_ep_open(port->parent, fn, ep_in,
                           OS_USB_EP_TYPE_BULK, active_mps);
  if (res.code != OS_OK)
    {
      return usb_msc_norm_res(res);
    }

  res = os_usb_dev_ep_open(port->parent, fn, ep_out,
                           OS_USB_EP_TYPE_BULK, active_mps);
  if (res.code != OS_OK)
    {
      os_usb_dev_ep_close(port->parent, ep_in);
      return usb_msc_norm_res(res);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  port->configured = true;
  port->active_mps = active_mps;
  port->bot_stage = MSC_BOT_WAIT_CBW;
  port->bot_reset_received = false;
  port->need_reset_in_halted = false;
  port->need_reset_out_halted = false;
  port->stalled_ep_addr = 0u;
  port->csw_pending = false;
  port->cbw_ready = false;
  port->cbw_rx_len = 0u;
  port->data_in_done = false;
  port->data_out_done = false;
  port->csw_in_flight = false;
  port->conn_gen++;
  wake_bot = port->bot_waiters;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  post_sem_n(&priv->bot_sem, wake_bot);
  msc_arm_cbw(port);
  return OS_RESULT_OK;
}

static os_result msc_fn_class_setup(os_usb_function *fn,
                                    const os_usb_setup_packet *setup,
                                    uint8_t *data,
                                    uint32_t data_len,
                                    uint32_t *out_len)
{
  struct os_usb_msc_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_msc_port, fn);
  usb_msc_sync_priv *priv = msc_priv(port);
  irqstate_t flags;

  if (setup == NULL || out_len == NULL)
    {
      return usb_msc_res(OS_INVALID_ARGUMENT);
    }

  *out_len = 0u;

  if (setup->w_index != (uint16_t)port->config.first_interface)
    {
      return usb_msc_res(OS_INVALID_ARGUMENT);
    }

  /* GET_MAX_LUN (0xFE): Single LUN -> returns 1 byte 0x00 */
  if (setup->b_request == OS_USB_MSC_REQ_GET_MAX_LUN)
    {
      if (setup->bm_request_type !=
            (OS_USB_REQ_DIR_IN | OS_USB_REQ_TYPE_CLASS |
             OS_USB_REQ_RECIP_INTERFACE) ||
          setup->w_value != 0u ||
          setup->w_length != 1u ||
          data == NULL || data_len < 1u)
        {
          return usb_msc_res(OS_INVALID_ARGUMENT);
        }

      data[0] = 0x00u;
      *out_len = 1u;
      return OS_RESULT_OK;
    }

  /* BULK_ONLY_MASS_STORAGE_RESET (0xFF):
   * Resets BOT state machine back to WAIT_CBW without clearing hardware STALL
   * bits (host subsequently issues CLEAR_FEATURE(ENDPOINT_HALT)).
   */
  if (setup->b_request == OS_USB_MSC_REQ_BOT_RESET)
    {
      bool need_arm = false;
      bool need_abort = false;
      uint32_t wake_bot = 0u;

      if (setup->bm_request_type !=
            (OS_USB_REQ_DIR_OUT | OS_USB_REQ_TYPE_CLASS |
             OS_USB_REQ_RECIP_INTERFACE) ||
          setup->w_value != 0u ||
          setup->w_length != 0u)
        {
          return usb_msc_res(OS_INVALID_ARGUMENT);
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      port->reset_count++;
      if (port->bot_stage == MSC_BOT_NEED_RESET)
        {
          port->bot_reset_received = true;
          if (!port->need_reset_in_halted && !port->need_reset_out_halted)
            {
              port->bot_stage = MSC_BOT_WAIT_CBW;
              port->bot_reset_received = false;
              need_arm = true;
            }
        }
      else if (port->configured)
        {
          uint8_t ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);
          bool out_stalled = (port->bot_stage == MSC_BOT_STALL_WAIT_CLEAR &&
                              port->stalled_ep_addr == ep_out);

          port->stalled_ep_addr = 0u;
          port->csw_pending = false;
          port->cbw_ready = false;
          port->cbw_rx_len = 0u;
          port->data_in_done = false;
          port->data_out_done = false;
          port->csw_in_flight = false;
          port->conn_gen++;
          need_abort = true;

          if (out_stalled)
            {
              port->bot_stage = MSC_BOT_NEED_RESET;
              port->bot_reset_received = true;
              port->need_reset_in_halted = false;
              port->need_reset_out_halted = true;
              need_arm = false;
            }
          else
            {
              port->bot_stage = MSC_BOT_WAIT_CBW;
              port->bot_reset_received = false;
              port->need_reset_in_halted = false;
              port->need_reset_out_halted = false;
              need_arm = true;
            }
        }
      wake_bot = port->bot_waiters;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (need_abort && port->parent != NULL)
        {
          os_usb_dev_ep_abort(port->parent,
                              os_usb_ep_addr_in(port->config.ep_bulk_in));
          os_usb_dev_ep_abort(port->parent,
                              os_usb_ep_addr_out(port->config.ep_bulk_out));
        }

      post_sem_n(&priv->bot_sem, wake_bot);

      if (need_arm)
        {
          msc_arm_cbw(port);
        }

      return OS_RESULT_OK;
    }

  return usb_msc_res(OS_UNSUPPORTED);
}

static void msc_idle_finish_csw(struct os_usb_msc_port *port,
                                uint32_t tag,
                                uint32_t residue,
                                uint8_t status,
                                uint8_t stall_ep_addr,
                                uint32_t conn_gen)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t csw[OS_USB_MSC_CSW_LEN];
  uint32_t wake_bot = 0u;
  irqstate_t flags;

  os_usb_put_le32(&csw[0], OS_USB_MSC_CSW_SIG);
  os_usb_put_le32(&csw[4], tag);
  os_usb_put_le32(&csw[8], residue);
  csw[12] = status;

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!port->configured || port->resetting || port->conn_gen != conn_gen)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  if (status != OS_USB_MSC_CSW_STATUS_PASSED)
    {
      port->error_count++;
    }

  if (stall_ep_addr != 0u)
    {
      os_usb_dev_port *parent = port->parent;

      memcpy(port->csw_pending_buf, csw, OS_USB_MSC_CSW_LEN);
      port->csw_pending = true;
      port->stalled_ep_addr = stall_ep_addr;
      port->bot_stage = MSC_BOT_STALL_WAIT_CLEAR;
      wake_bot = port->bot_waiters;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (parent != NULL)
        {
          (void)os_usb_dev_ep_stall(parent, stall_ep_addr, true);
        }
      post_sem_n(&priv->bot_sem, wake_bot);
      return;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  msc_tx_csw_async(port, csw, conn_gen);
}

static void msc_idle_complete_nodata(struct os_usb_msc_port *port,
                                     uint32_t tag,
                                     uint32_t h_len,
                                     bool h_is_in,
                                     uint8_t status,
                                     uint32_t conn_gen)
{
  uint8_t stall_ep = 0u;

  if (h_len > 0u)
    {
      stall_ep = h_is_in ? os_usb_ep_addr_in(port->config.ep_bulk_in)
                         : os_usb_ep_addr_out(port->config.ep_bulk_out);
    }

  msc_idle_finish_csw(port, tag, h_len, status, stall_ep, conn_gen);
}

static void msc_idle_send_data_in(struct os_usb_msc_port *port,
                                  uint32_t tag,
                                  uint32_t h_len,
                                  bool h_is_in,
                                  const uint8_t *data,
                                  uint32_t d_len,
                                  uint16_t active_mps,
                                  uint32_t conn_gen)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  uint8_t ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);
  uint32_t residue;
  uint8_t stall_after;
  uint8_t csw[OS_USB_MSC_CSW_LEN];
  uint32_t wake_bot = 0u;
  bool rearm = false;
  os_result tx_res;
  irqstate_t flags;

  /* Case 2 (Hn < Di) or Case 1 (Hn == Dn) */
  if (h_len == 0u)
    {
      msc_idle_finish_csw(port, tag, 0u,
                          d_len == 0u ? OS_USB_MSC_CSW_STATUS_PASSED
                                      : OS_USB_MSC_CSW_STATUS_PHASE_ERROR,
                          0u, conn_gen);
      return;
    }

  /* Case 10 (Ho != Di) */
  if (!h_is_in)
    {
      msc_idle_finish_csw(port, tag, h_len,
                          OS_USB_MSC_CSW_STATUS_PHASE_ERROR,
                          ep_out, conn_gen);
      return;
    }

  /* Case 4 (Hi > Dn) */
  if (d_len == 0u)
    {
      msc_idle_finish_csw(port, tag, h_len,
                          OS_USB_MSC_CSW_STATUS_PASSED,
                          ep_in, conn_gen);
      return;
    }

  /* Case 7 (Hi < Di): STALL Bulk IN + PHASE_ERROR (matches msc_complete_small_in) */
  if (h_len < d_len)
    {
      msc_idle_finish_csw(port, tag, h_len,
                          OS_USB_MSC_CSW_STATUS_PHASE_ERROR,
                          ep_in, conn_gen);
      return;
    }

  /* Case 6 (Hi == Di) or Case 5 (Hi > Di) */
  residue = h_len - d_len;
  stall_after = (residue > 0u && active_mps > 0u &&
                 (d_len % (uint32_t)active_mps) == 0u)
                  ? ep_in
                  : 0u;

  os_usb_put_le32(&csw[0], OS_USB_MSC_CSW_SIG);
  os_usb_put_le32(&csw[4], tag);
  os_usb_put_le32(&csw[8], residue);
  csw[12] = OS_USB_MSC_CSW_STATUS_PASSED;

  {
    os_usb_dev_port *parent;

    flags = spin_lock_irqsave(&priv->session.lock);
    if (!port->configured || port->resetting || port->conn_gen != conn_gen ||
        d_len > port->config.io_buf_bytes || port->parent == NULL)
      {
        spin_unlock_irqrestore(&priv->session.lock, flags);
        return;
      }

    parent = port->parent;
    memcpy(port->config.io_buf, data, d_len);
    memcpy(port->csw_pending_buf, csw, OS_USB_MSC_CSW_LEN);
    port->csw_pending = true;
    port->stalled_ep_addr = stall_after;
    port->bot_stage = MSC_BOT_DATA_IN;
    spin_unlock_irqrestore(&priv->session.lock, flags);

    tx_res = os_usb_dev_ep_tx(parent, ep_in,
                              port->config.io_buf, d_len);
    if (tx_res.code != OS_OK)
      {
        flags = spin_lock_irqsave(&priv->session.lock);
        if (port->configured && !port->resetting &&
            port->conn_gen == conn_gen &&
            port->bot_stage == MSC_BOT_DATA_IN &&
            port->csw_pending)
          {
            port->csw_pending = false;
            port->stalled_ep_addr = 0u;
            port->bot_stage = MSC_BOT_WAIT_CBW;
            wake_bot = port->bot_waiters;
            rearm = true;
          }
        spin_unlock_irqrestore(&priv->session.lock, flags);
      }
  }

  post_sem_n(&priv->bot_sem, wake_bot);
  if (rearm)
    {
      msc_arm_cbw(port);
    }
}

/* Non-blocking empty-slot BOT responder when no application has opened
 * /dev/typed/usb_mscN yet. Prevents Windows USBSTOR from hanging 120s in
 * IRP_MN_START_DEVICE and blocking composite sibling interfaces (e.g. NCM).
 */
static void msc_idle_handle_cbw(struct os_usb_msc_port *port,
                                uint32_t rx_len,
                                const uint8_t cbw[31],
                                uint16_t active_mps,
                                uint32_t conn_gen)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  msc_cbw_info info;
  uint8_t resp[36];
  uint32_t resp_len = 0u;
  msc_ctrl_scsi_result ctrl_res;
  irqstate_t flags;

  if (!msc_parse_cbw(rx_len, cbw, &info))
    {
      msc_enter_need_reset(port, true, conn_gen, false);
      return;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!port->configured || port->resetting || port->conn_gen != conn_gen)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }
  port->cmd_count++;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  ctrl_res = msc_build_ctrl_scsi_resp(port, &info, true, conn_gen,
                                      resp, &resp_len);
  if (ctrl_res == MSC_CTRL_SCSI_DATA_IN)
    {
      msc_idle_send_data_in(port, info.tag, info.h_len, info.h_is_in,
                            resp, resp_len, active_mps, conn_gen);
      return;
    }
  if (ctrl_res == MSC_CTRL_SCSI_FAILED)
    {
      msc_idle_complete_nodata(port, info.tag, info.h_len, info.h_is_in,
                               OS_USB_MSC_CSW_STATUS_FAILED, conn_gen);
      return;
    }

  switch (info.opcode)
    {
      case OS_USB_SCSI_PREVENT_ALLOW_REMOVAL:
      case OS_USB_SCSI_START_STOP_UNIT:
        msc_idle_complete_nodata(port, info.tag, info.h_len, info.h_is_in,
                                 OS_USB_MSC_CSW_STATUS_PASSED, conn_gen);
        return;

      case OS_USB_SCSI_TEST_UNIT_READY:
      case OS_USB_SCSI_READ_CAPACITY_10:
      case OS_USB_SCSI_READ_10:
      case OS_USB_SCSI_WRITE_10:
      case OS_USB_SCSI_VERIFY_10:
      case OS_USB_SCSI_SYNCHRONIZE_CACHE_10:
        msc_set_sense_checked(port, true, conn_gen,
                              OS_USB_SCSI_SENSE_NOT_READY,
                              OS_USB_SCSI_ASC_MEDIUM_NOT_PRESENT, 0u);
        msc_idle_complete_nodata(port, info.tag, info.h_len, info.h_is_in,
                                 OS_USB_MSC_CSW_STATUS_FAILED, conn_gen);
        return;

      default:
        msc_set_sense_checked(port, true, conn_gen,
                              OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                              OS_USB_SCSI_ASC_INVALID_CMD, 0u);
        msc_idle_complete_nodata(port, info.tag, info.h_len, info.h_is_in,
                                 OS_USB_MSC_CSW_STATUS_FAILED, conn_gen);
        return;
    }
}

static void msc_fn_on_ep_in_done(os_usb_function *fn,
                                 uint8_t ep_in,
                                 uint32_t xferred)
{
  struct os_usb_msc_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_msc_port, fn);
  usb_msc_sync_priv *priv = msc_priv(port);
  bool rearm_cbw = false;
  bool idle_send_csw = false;
  uint8_t stall_ep = 0u;
  os_usb_dev_port *stall_parent = NULL;
  uint8_t csw_copy[OS_USB_MSC_CSW_LEN];
  uint32_t conn_gen = 0u;
  uint32_t wake_bot = 0u;
  irqstate_t flags;

  if (ep_in != os_usb_ep_addr_in(port->config.ep_bulk_in))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!port->configured || port->resetting)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  conn_gen = port->conn_gen;

  if (port->bot_stage == MSC_BOT_SEND_CSW)
    {
      port->csw_in_flight = false;
      port->bot_stage = MSC_BOT_WAIT_CBW;
      rearm_cbw = true;
      wake_bot = port->bot_waiters;
    }
  else if (port->bot_stage == MSC_BOT_DATA_IN)
    {
      if (port->csw_pending)
        {
          if (port->stalled_ep_addr != 0u)
            {
              stall_ep = port->stalled_ep_addr;
              stall_parent = port->parent;
              port->bot_stage = MSC_BOT_STALL_WAIT_CLEAR;
              wake_bot = port->bot_waiters;
            }
          else
            {
              memcpy(csw_copy, port->csw_pending_buf, OS_USB_MSC_CSW_LEN);
              port->csw_pending = false;
              port->bot_stage = MSC_BOT_SEND_CSW;
              port->csw_in_flight = true;
              idle_send_csw = true;
            }
        }
      else
        {
          port->data_in_done = true;
          port->data_in_xferred = xferred;
          wake_bot = port->bot_waiters;
        }
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (stall_ep != 0u && stall_parent != NULL)
    {
      (void)os_usb_dev_ep_stall(stall_parent, stall_ep, true);
    }

  post_sem_n(&priv->bot_sem, wake_bot);

  if (idle_send_csw)
    {
      msc_tx_csw_async(port, csw_copy, conn_gen);
      return;
    }

  if (rearm_cbw)
    {
      msc_arm_cbw(port);
    }
}

static void msc_fn_on_ep_out_done(os_usb_function *fn,
                                  uint8_t ep_out,
                                  uint32_t xferred)
{
  struct os_usb_msc_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_msc_port, fn);
  usb_msc_sync_priv *priv = msc_priv(port);
  bool handle_idle_cbw = false;
  uint8_t cbw_copy[OS_USB_MSC_CBW_LEN];
  uint16_t active_mps = 0u;
  uint32_t conn_gen = 0u;
  uint32_t wake_bot = 0u;
  irqstate_t flags;

  if (ep_out != os_usb_ep_addr_out(port->config.ep_bulk_out))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!port->configured || port->resetting)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  if (port->bot_stage == MSC_BOT_WAIT_CBW)
    {
      if (!priv->session.open)
        {
          if (xferred == OS_USB_MSC_CBW_LEN)
            {
              memcpy(cbw_copy, port->config.cbw_csw_buf, OS_USB_MSC_CBW_LEN);
            }
          port->bot_stage = MSC_BOT_CBW_READY;
          port->idle_cbw_running++;
          active_mps = port->active_mps;
          conn_gen = port->conn_gen;
          handle_idle_cbw = true;
        }
      else
        {
          port->cbw_rx_len = xferred;
          if (xferred == OS_USB_MSC_CBW_LEN)
            {
              memcpy(port->cbw_raw, port->config.cbw_csw_buf,
                     OS_USB_MSC_CBW_LEN);
            }
          port->cbw_ready = true;
          port->bot_stage = MSC_BOT_CBW_READY;
          wake_bot = port->bot_waiters;
        }
    }
  else if (port->bot_stage == MSC_BOT_DATA_OUT)
    {
      port->data_out_done = true;
      port->data_out_xferred = xferred;
      wake_bot = port->bot_waiters;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (handle_idle_cbw)
    {
      uint32_t wake_bot_done = 0u;

      msc_idle_handle_cbw(port, xferred, cbw_copy, active_mps, conn_gen);

      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->idle_cbw_running > 0u)
        {
          port->idle_cbw_running--;
        }
      if (port->idle_cbw_running == 0u)
        {
          wake_bot_done = port->bot_waiters;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);

      post_sem_n(&priv->bot_sem, wake_bot_done);
      return;
    }

  post_sem_n(&priv->bot_sem, wake_bot);
}

static void msc_fn_on_ep_clear_halt(os_usb_function *fn, uint8_t ep_addr)
{
  struct os_usb_msc_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_msc_port, fn);
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  uint8_t ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);
  bool send_csw = false;
  bool arm_cbw = false;
  bool restall = false;
  os_usb_dev_port *restall_parent = NULL;
  uint8_t csw_copy[OS_USB_MSC_CSW_LEN];
  uint32_t conn_gen = 0u;
  uint32_t wake_bot = 0u;
  irqstate_t flags;

  if (ep_addr != ep_in && ep_addr != ep_out)
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!port->configured || port->resetting)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  conn_gen = port->conn_gen;

  if (port->bot_stage == MSC_BOT_NEED_RESET)
    {
      if (!port->bot_reset_received)
        {
          /* BOT 1.0 §6.6.1: keep STALL until Reset Recovery BOT_RESET arrives */
          restall_parent = port->parent;
          restall = (restall_parent != NULL);
        }
      else
        {
          if (ep_addr == ep_in)
            {
              port->need_reset_in_halted = false;
            }
          else if (ep_addr == ep_out)
            {
              port->need_reset_out_halted = false;
            }

          if (!port->need_reset_in_halted && !port->need_reset_out_halted)
            {
              port->bot_stage = MSC_BOT_WAIT_CBW;
              port->bot_reset_received = false;
              arm_cbw = true;
              wake_bot = port->bot_waiters;
            }
        }
    }
  else if (port->bot_stage == MSC_BOT_STALL_WAIT_CLEAR &&
           port->csw_pending &&
           ep_addr == port->stalled_ep_addr)
    {
      memcpy(csw_copy, port->csw_pending_buf, OS_USB_MSC_CSW_LEN);
      port->csw_pending = false;
      port->stalled_ep_addr = 0u;
      port->bot_stage = MSC_BOT_SEND_CSW;
      port->csw_in_flight = true;
      send_csw = true;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (restall)
    {
      (void)os_usb_dev_ep_stall(restall_parent, ep_addr, true);
    }

  post_sem_n(&priv->bot_sem, wake_bot);

  if (send_csw)
    {
      msc_tx_csw_async(port, csw_copy, conn_gen);
      return;
    }

  if (arm_cbw)
    {
      msc_arm_cbw(port);
    }
}

static void msc_fn_on_reset(os_usb_function *fn)
{
  struct os_usb_msc_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_msc_port, fn);
  msc_handle_disconnect_or_reset(port);
}

static const os_usb_function_ops g_usb_msc_fn_ops =
{
  .bind = NULL,
  .set_config = msc_fn_set_config,
  .set_interface = NULL,
  .get_interface = NULL,
  .class_setup = msc_fn_class_setup,
  .on_ep_in_done = msc_fn_on_ep_in_done,
  .on_ep_out_done = msc_fn_on_ep_out_done,
  .on_ep_clear_halt = msc_fn_on_ep_clear_halt,
  .on_reset = msc_fn_on_reset
};

/* =========================================================================
 * BOT Blocking Data-Stage & CSW Primitives
 * ========================================================================= */

static os_result msc_start_data_in(struct os_usb_msc_port *port,
                                   const uint8_t *buf,
                                   uint32_t len,
                                   uint32_t start_abort,
                                   uint32_t start_conn_gen,
                                   bool is_service)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  os_usb_dev_port *parent;
  os_result res;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!port->configured || port->conn_gen != start_conn_gen ||
      port->parent == NULL)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return usb_msc_res(OS_DISCONNECTED);
    }
  if (port->resetting ||
      os_typed_session_is_aborted_locked(&priv->session, start_abort) ||
      (is_service && port->service_stop_req))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return usb_msc_res(OS_CANCELLED);
    }
  parent = port->parent;
  port->bot_stage = MSC_BOT_DATA_IN;
  port->data_in_done = false;
  port->data_in_xferred = 0u;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  /* BOT fixed-length data phase: NEVER send extra trailing ZLP! */
  res = os_usb_dev_ep_tx(parent, ep_in, buf, len);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->conn_gen == start_conn_gen &&
          port->bot_stage == MSC_BOT_DATA_IN)
        {
          port->bot_stage = MSC_BOT_CBW_READY;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return usb_msc_norm_res(res);
    }

  return OS_RESULT_OK;
}

static os_result msc_await_data_in(struct os_usb_msc_port *port,
                                   uint32_t start_abort,
                                   uint32_t start_conn_gen,
                                   bool is_service,
                                   os_deadline deadline)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  irqstate_t flags;

  for (;;)
    {
      os_result wres;

      flags = spin_lock_irqsave(&priv->session.lock);
      if (!port->configured || port->conn_gen != start_conn_gen)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return usb_msc_res(OS_DISCONNECTED);
        }
      if (port->resetting ||
          os_typed_session_is_aborted_locked(&priv->session, start_abort) ||
          (is_service && port->service_stop_req))
        {
          os_usb_dev_port *parent = port->parent;

          port->data_in_done = false;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          if (parent != NULL)
            {
              os_usb_dev_ep_abort(parent, ep_in);
            }
          return usb_msc_res(OS_CANCELLED);
        }
      if (port->data_in_done)
        {
          port->data_in_done = false;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return OS_RESULT_OK;
        }
      port->bot_waiters++;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      wres = os_typed_sem_wait_deadline(&priv->bot_sem, deadline,
                                        OS_DOMAIN_USB);

      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->bot_waiters > 0u)
        {
          port->bot_waiters--;
        }
      if (wres.code != OS_OK)
        {
          bool disc = !port->configured || port->conn_gen != start_conn_gen;
          bool canc = port->resetting ||
                      os_typed_session_is_aborted_locked(&priv->session,
                                                         start_abort) ||
                      (is_service && port->service_stop_req);
          bool done = !disc && !canc && port->data_in_done;
          os_usb_dev_port *parent = port->parent;
          bool do_abort = (!done && !disc && parent != NULL);
          if (done || do_abort)
            {
              port->data_in_done = false;
            }
          spin_unlock_irqrestore(&priv->session.lock, flags);
          if (do_abort)
            {
              os_usb_dev_ep_abort(parent, ep_in);
            }
          if (done)
            {
              return OS_RESULT_OK;
            }
          if (disc)
            {
              return usb_msc_res(OS_DISCONNECTED);
            }
          return canc ? usb_msc_res(OS_CANCELLED) : wres;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }
}

static os_result msc_wait_data_in(struct os_usb_msc_port *port,
                                  const uint8_t *buf,
                                  uint32_t len,
                                  uint32_t start_abort,
                                  uint32_t start_conn_gen,
                                  bool is_service,
                                  os_deadline deadline)
{
  os_result res = msc_start_data_in(port, buf, len,
                                    start_abort, start_conn_gen, is_service);
  if (res.code != OS_OK)
    {
      return res;
    }

  return msc_await_data_in(port, start_abort, start_conn_gen,
                           is_service, deadline);
}

static os_result msc_start_data_out(struct os_usb_msc_port *port,
                                    uint8_t *buf,
                                    uint32_t max_len,
                                    uint32_t start_abort,
                                    uint32_t start_conn_gen,
                                    bool is_service)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);
  os_usb_dev_port *parent;
  os_result res;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!port->configured || port->conn_gen != start_conn_gen ||
      port->parent == NULL)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return usb_msc_res(OS_DISCONNECTED);
    }
  if (port->resetting ||
      os_typed_session_is_aborted_locked(&priv->session, start_abort) ||
      (is_service && port->service_stop_req))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return usb_msc_res(OS_CANCELLED);
    }
  parent = port->parent;
  port->bot_stage = MSC_BOT_DATA_OUT;
  port->data_out_done = false;
  port->data_out_xferred = 0u;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = os_usb_dev_ep_rx(parent, ep_out, buf, max_len);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->conn_gen == start_conn_gen &&
          port->bot_stage == MSC_BOT_DATA_OUT)
        {
          port->bot_stage = MSC_BOT_CBW_READY;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return usb_msc_norm_res(res);
    }

  return OS_RESULT_OK;
}

static os_result msc_await_data_out(struct os_usb_msc_port *port,
                                    uint32_t start_abort,
                                    uint32_t start_conn_gen,
                                    bool is_service,
                                    os_deadline deadline,
                                    uint32_t *out_xferred)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);
  irqstate_t flags;

  *out_xferred = 0u;

  for (;;)
    {
      os_result wres;

      flags = spin_lock_irqsave(&priv->session.lock);
      if (!port->configured || port->conn_gen != start_conn_gen)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return usb_msc_res(OS_DISCONNECTED);
        }
      if (port->resetting ||
          os_typed_session_is_aborted_locked(&priv->session, start_abort) ||
          (is_service && port->service_stop_req))
        {
          os_usb_dev_port *parent = port->parent;

          port->data_out_done = false;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          if (parent != NULL)
            {
              os_usb_dev_ep_abort(parent, ep_out);
            }
          return usb_msc_res(OS_CANCELLED);
        }
      if (port->data_out_done)
        {
          *out_xferred = port->data_out_xferred;
          port->data_out_done = false;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return OS_RESULT_OK;
        }
      port->bot_waiters++;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      wres = os_typed_sem_wait_deadline(&priv->bot_sem, deadline,
                                        OS_DOMAIN_USB);

      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->bot_waiters > 0u)
        {
          port->bot_waiters--;
        }
      if (wres.code != OS_OK)
        {
          bool disc = !port->configured || port->conn_gen != start_conn_gen;
          bool canc = port->resetting ||
                      os_typed_session_is_aborted_locked(&priv->session,
                                                         start_abort) ||
                      (is_service && port->service_stop_req);
          bool done = !disc && !canc && port->data_out_done;
          uint32_t got = port->data_out_xferred;
          os_usb_dev_port *parent = port->parent;
          bool do_abort = (!done && !disc && parent != NULL);
          if (done || do_abort)
            {
              port->data_out_done = false;
            }
          spin_unlock_irqrestore(&priv->session.lock, flags);
          if (do_abort)
            {
              os_usb_dev_ep_abort(parent, ep_out);
            }
          if (done)
            {
              *out_xferred = got;
              return OS_RESULT_OK;
            }
          if (disc)
            {
              return usb_msc_res(OS_DISCONNECTED);
            }
          return canc ? usb_msc_res(OS_CANCELLED) : wres;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }
}

static os_result msc_wait_data_out(struct os_usb_msc_port *port,
                                   uint8_t *buf,
                                   uint32_t max_len,
                                   uint32_t start_abort,
                                   uint32_t start_conn_gen,
                                   bool is_service,
                                   os_deadline deadline,
                                   uint32_t *out_xferred)
{
  os_result res;

  *out_xferred = 0u;
  res = msc_start_data_out(port, buf, max_len,
                           start_abort, start_conn_gen, is_service);
  if (res.code != OS_OK)
    {
      return res;
    }

  return msc_await_data_out(port, start_abort, start_conn_gen,
                            is_service, deadline, out_xferred);
}

static os_result msc_finish_csw(struct os_usb_msc_port *port,
                                uint32_t tag,
                                uint32_t residue,
                                uint8_t status,
                                uint8_t stall_ep_addr,
                                uint32_t start_abort,
                                uint32_t start_conn_gen,
                                bool is_service,
                                os_deadline deadline)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  os_usb_dev_port *parent;
  uint8_t csw[OS_USB_MSC_CSW_LEN];
  os_result res;
  irqstate_t flags;

  os_usb_put_le32(&csw[0], OS_USB_MSC_CSW_SIG);
  os_usb_put_le32(&csw[4], tag);
  os_usb_put_le32(&csw[8], residue);
  csw[12] = status;

  if (status != OS_USB_MSC_CSW_STATUS_PASSED)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      port->error_count++;
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }

  if (stall_ep_addr != 0u)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      if (!port->configured || port->resetting ||
          port->conn_gen != start_conn_gen)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return usb_msc_res(OS_DISCONNECTED);
        }
      parent = port->parent;
      memcpy(port->csw_pending_buf, csw, OS_USB_MSC_CSW_LEN);
      port->csw_pending = true;
      port->stalled_ep_addr = stall_ep_addr;
      port->bot_stage = MSC_BOT_STALL_WAIT_CLEAR;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      if (parent != NULL)
        {
          (void)os_usb_dev_ep_stall(parent, stall_ep_addr, true);
        }
      return OS_RESULT_OK;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!port->configured || port->resetting ||
      port->conn_gen != start_conn_gen || port->parent == NULL)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return usb_msc_res(OS_DISCONNECTED);
    }
  parent = port->parent;
  port->csw_pending = false;
  port->stalled_ep_addr = 0u;
  port->bot_stage = MSC_BOT_SEND_CSW;
  port->csw_in_flight = true;
  memcpy(port->config.cbw_csw_buf, csw, OS_USB_MSC_CSW_LEN);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = os_usb_dev_ep_tx(parent, ep_in,
                         port->config.cbw_csw_buf,
                         OS_USB_MSC_CSW_LEN);
  if (res.code != OS_OK)
    {
      bool rearm = false;
      uint32_t wake_bot = 0u;

      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->bot_stage == MSC_BOT_SEND_CSW &&
          port->conn_gen == start_conn_gen &&
          port->csw_in_flight)
        {
          port->csw_in_flight = false;
          port->bot_stage = MSC_BOT_WAIT_CBW;
          wake_bot = port->bot_waiters;
          rearm = true;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
      post_sem_n(&priv->bot_sem, wake_bot);
      if (rearm)
        {
          msc_arm_cbw(port);
        }
      return usb_msc_norm_res(res);
    }

  /* Wait for CSW IN completion (on_ep_in_done auto-rearms next CBW) */
  for (;;)
    {
      os_result wres;

      flags = spin_lock_irqsave(&priv->session.lock);
      if (!port->csw_in_flight)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return OS_RESULT_OK;
        }
      if (!port->configured || port->conn_gen != start_conn_gen)
        {
          port->csw_in_flight = false;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return usb_msc_res(OS_DISCONNECTED);
        }
      if (port->resetting ||
          os_typed_session_is_aborted_locked(&priv->session, start_abort) ||
          (is_service && port->service_stop_req))
        {
          port->csw_in_flight = false;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          os_usb_dev_ep_abort(port->parent, ep_in);
          return usb_msc_res(OS_CANCELLED);
        }
      port->bot_waiters++;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      wres = os_typed_sem_wait_deadline(&priv->bot_sem, deadline,
                                        OS_DOMAIN_USB);

      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->bot_waiters > 0u)
        {
          port->bot_waiters--;
        }
      if (wres.code != OS_OK)
        {
          bool done = !port->csw_in_flight;
          bool disc = !port->configured || port->conn_gen != start_conn_gen;
          bool canc = port->resetting ||
                      os_typed_session_is_aborted_locked(&priv->session,
                                                         start_abort) ||
                      (is_service && port->service_stop_req);
          if (!done)
            {
              port->csw_in_flight = false;
            }
          spin_unlock_irqrestore(&priv->session.lock, flags);
          if (done)
            {
              return OS_RESULT_OK;
            }
          if (disc)
            {
              return usb_msc_res(OS_DISCONNECTED);
            }
          os_usb_dev_ep_abort(port->parent, ep_in);
          return canc ? usb_msc_res(OS_CANCELLED) : wres;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }
}

/* =========================================================================
 * SCSI Transparent Command Set (13 Core Commands + BOT 13 Cases)
 * ========================================================================= */

static bool msc_check_media_ready_locked(struct os_usb_msc_port *port)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  bool attached;
  bool ejected;
  bool ua;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  attached = port->media_attached;
  ejected = port->host_ejected;
  ua = port->ua_pending;
  if (attached && !ejected && ua)
    {
      port->ua_pending = false;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (!attached || ejected)
    {
      msc_set_sense(port, OS_USB_SCSI_SENSE_NOT_READY,
                    OS_USB_SCSI_ASC_MEDIUM_NOT_PRESENT, 0u);
      return false;
    }

  if (ua)
    {
      msc_set_sense(port, OS_USB_SCSI_SENSE_UNIT_ATTENTION,
                    OS_USB_SCSI_ASC_MEDIUM_CHANGED, 0u);
      return false;
    }

  return true;
}

static os_result msc_complete_small_in(struct os_usb_msc_port *port,
                                       uint32_t tag,
                                       uint32_t h_len,
                                       bool h_is_in,
                                       const uint8_t *payload,
                                       uint32_t d_len,
                                       uint16_t active_mps,
                                       uint32_t start_abort,
                                       uint32_t start_conn_gen,
                                       bool is_service,
                                       os_deadline deadline)
{
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  uint8_t ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);

  /* Case 2 (Hn < Di) */
  if (h_len == 0u)
    {
      return msc_finish_csw(port, tag, 0u,
                            d_len > 0u ? OS_USB_MSC_CSW_STATUS_PHASE_ERROR
                                       : OS_USB_MSC_CSW_STATUS_PASSED,
                            0u, start_abort, start_conn_gen,
                            is_service, deadline);
    }

  /* Case 10 (Ho != Di) */
  if (!h_is_in)
    {
      return msc_finish_csw(port, tag, h_len,
                            OS_USB_MSC_CSW_STATUS_PHASE_ERROR,
                            ep_out, start_abort, start_conn_gen,
                            is_service, deadline);
    }

  /* Case 4 (Hi > Dn) */
  if (d_len == 0u)
    {
      return msc_finish_csw(port, tag, h_len,
                            OS_USB_MSC_CSW_STATUS_PASSED,
                            ep_in, start_abort, start_conn_gen,
                            is_service, deadline);
    }

  /* Case 7 (Hi < Di): send truncated h_len or stall with PHASE_ERROR */
  if (h_len < d_len)
    {
      return msc_finish_csw(port, tag, h_len,
                            OS_USB_MSC_CSW_STATUS_PHASE_ERROR,
                            ep_in, start_abort, start_conn_gen,
                            is_service, deadline);
    }

  /* Case 6 (Hi == Di) or Case 5 (Hi > Di) */
  memcpy(port->config.io_buf, payload, d_len);
  {
    os_result tx_res = msc_wait_data_in(port, port->config.io_buf, d_len,
                                        start_abort, start_conn_gen,
                                        is_service, deadline);
    if (tx_res.code != OS_OK)
      {
        return tx_res;
      }
  }

  {
    uint32_t residue = h_len - d_len;
    uint8_t stall_ep = 0u;

    /* BOT 1.0 §6.7.2 Case 5: if host expects more bytes AND device stopped on
     * an exact active_mps boundary, MUST STALL Bulk IN so host knows data ended.
     */
    if (residue > 0u && active_mps > 0u && (d_len % (uint32_t)active_mps) == 0u)
      {
        stall_ep = ep_in;
      }

    return msc_finish_csw(port, tag, residue,
                          OS_USB_MSC_CSW_STATUS_PASSED,
                          stall_ep, start_abort, start_conn_gen,
                          is_service, deadline);
  }
}

static os_result msc_complete_nodata(struct os_usb_msc_port *port,
                                     uint32_t tag,
                                     uint32_t h_len,
                                     bool h_is_in,
                                     uint8_t status,
                                     uint32_t start_abort,
                                     uint32_t start_conn_gen,
                                     bool is_service,
                                     os_deadline deadline)
{
  uint8_t stall_ep = 0u;

  /* Case 4 (Hi > Dn) / Case 9 (Ho > Dn): stall the expected data pipe */
  if (h_len > 0u)
    {
      stall_ep = h_is_in ? os_usb_ep_addr_in(port->config.ep_bulk_in)
                         : os_usb_ep_addr_out(port->config.ep_bulk_out);
    }

  return msc_finish_csw(port, tag, h_len, status, stall_ep,
                        start_abort, start_conn_gen, is_service, deadline);
}

static void msc_handle_block_read_err_locked(struct os_usb_msc_port *port,
                                             uint16_t err_code)
{
  if (err_code == OS_NO_MEDIA || err_code == OS_MEDIA_CHANGED)
    {
      msc_handle_media_lost_locked(port);
    }
  else
    {
      msc_set_sense(port, OS_USB_SCSI_SENSE_MEDIUM_ERROR,
                    OS_USB_SCSI_ASC_UNRECOVERED_READ, 0u);
    }
}

static void msc_handle_block_write_err_locked(struct os_usb_msc_port *port,
                                              uint16_t err_code)
{
  if (err_code == OS_NO_MEDIA || err_code == OS_MEDIA_CHANGED)
    {
      msc_handle_media_lost_locked(port);
    }
  else if (err_code == OS_PERMISSION_DENIED)
    {
      msc_set_sense(port, OS_USB_SCSI_SENSE_DATA_PROTECT,
                    OS_USB_SCSI_ASC_WRITE_PROTECTED, 0u);
    }
  else
    {
      msc_set_sense(port, OS_USB_SCSI_SENSE_MEDIUM_ERROR,
                    OS_USB_SCSI_ASC_WRITE_ERROR, 0u);
    }
}

static os_result msc_recv_write_chunk(struct os_usb_msc_port *port,
                                      uint8_t *dst_buf,
                                      uint32_t chunk_bytes,
                                      uint16_t active_mps,
                                      bool first_rx_started,
                                      uint32_t start_abort,
                                      uint32_t start_conn_gen,
                                      bool is_service,
                                      os_deadline chunk_dl,
                                      uint32_t *inout_rx_total,
                                      bool *out_short_pkt)
{
  uint32_t chunk_rx = 0u;
  bool await_first = first_rx_started;

  *out_short_pkt = false;

  while (chunk_rx < chunk_bytes)
    {
      uint32_t got = 0u;
      uint32_t rem = chunk_bytes - chunk_rx;
      os_result wres;

      if (await_first)
        {
          await_first = false;
          wres = msc_await_data_out(port, start_abort, start_conn_gen,
                                    is_service, chunk_dl, &got);
          if (wres.code != OS_OK)
            {
              return wres;
            }
          if (got > rem)
            {
              got = rem;
            }
          chunk_rx += got;
          *inout_rx_total += got;
        }
      else
        {
          uint32_t dma_align = usb_msc_dma_align_bytes();
          bool aligned_dma = ((chunk_rx % dma_align) == 0u) &&
                             (active_mps > 0u) &&
                             (rem >= (uint32_t)active_mps) &&
                             ((rem % (uint32_t)active_mps) == 0u);

          if (aligned_dma)
            {
              wres = msc_wait_data_out(port, dst_buf + chunk_rx, rem,
                                       start_abort, start_conn_gen,
                                       is_service, chunk_dl, &got);
              if (wres.code != OS_OK)
                {
                  return wres;
                }
              if (got > rem)
                {
                  got = rem;
                }
              chunk_rx += got;
              *inout_rx_total += got;
            }
          else
            {
              /* Unaligned short-packet tail: receive into cbw_csw_buf safely */
              uint32_t copy_len;
              wres = msc_wait_data_out(port, port->config.cbw_csw_buf,
                                       (uint32_t)active_mps,
                                       start_abort, start_conn_gen,
                                       is_service, chunk_dl, &got);
              if (wres.code != OS_OK)
                {
                  return wres;
                }
              copy_len = got < rem ? got : rem;
              if (copy_len > 0u)
                {
                  memcpy(dst_buf + chunk_rx,
                         port->config.cbw_csw_buf, copy_len);
                }
              chunk_rx += copy_len;
              *inout_rx_total += copy_len;
            }
        }

      if (got == 0u ||
          (chunk_rx < chunk_bytes && active_mps > 0u &&
           (got % (uint32_t)active_mps) != 0u))
        {
          *out_short_pkt = true;
          return OS_RESULT_OK;
        }
    }

  return OS_RESULT_OK;
}

static os_result msc_exec_read10_locked(struct os_usb_msc_port *port,
                                        uint32_t tag,
                                        uint32_t h_len,
                                        bool h_is_in,
                                        const uint8_t *cdb,
                                        uint16_t active_mps,
                                        uint32_t start_abort,
                                        uint32_t start_conn_gen,
                                        bool is_service,
                                        os_deadline deadline)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  uint8_t ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);
  uint32_t start_lba = os_usb_get_be32(&cdb[2]);
  uint32_t blocks = (uint32_t)os_usb_get_be16(&cdb[7]);
  uint64_t cap_sectors;
  uint32_t sec_bytes;
  uint64_t dev_bytes64;
  uint32_t dev_len;
  uint32_t total_secs;
  uint32_t half_secs;
  bool use_pingpong;
  uint32_t done_secs = 0u;
  uint32_t sent_bytes = 0u;
  os_block blk;
  irqstate_t flags;

  if (!msc_check_media_ready_locked(port))
    {
      return msc_complete_nodata(port, tag, h_len, h_is_in,
                                 OS_USB_MSC_CSW_STATUS_FAILED,
                                 start_abort, start_conn_gen,
                                 is_service, deadline);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  cap_sectors = port->sector_count;
  sec_bytes = port->sector_bytes;
  blk = port->blk;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (blocks == 0u)
    {
      return msc_complete_nodata(port, tag, h_len, h_is_in,
                                 OS_USB_MSC_CSW_STATUS_PASSED,
                                 start_abort, start_conn_gen,
                                 is_service, deadline);
    }

  if ((uint64_t)start_lba >= cap_sectors ||
      (uint64_t)blocks > (cap_sectors - (uint64_t)start_lba))
    {
      msc_set_sense(port, OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                    OS_USB_SCSI_ASC_LBA_OUT_OF_RANGE, 0u);
      return msc_complete_nodata(port, tag, h_len, h_is_in,
                                 OS_USB_MSC_CSW_STATUS_FAILED,
                                 start_abort, start_conn_gen,
                                 is_service, deadline);
    }

  dev_bytes64 = (uint64_t)blocks * (uint64_t)sec_bytes;
  if (dev_bytes64 > UINT32_MAX)
    {
      msc_set_sense(port, OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                    OS_USB_SCSI_ASC_LBA_OUT_OF_RANGE, 0u);
      return msc_complete_nodata(port, tag, h_len, h_is_in,
                                 OS_USB_MSC_CSW_STATUS_FAILED,
                                 start_abort, start_conn_gen,
                                 is_service, deadline);
    }
  dev_len = (uint32_t)dev_bytes64;

  /* Case 2 (Hn < Di) */
  if (h_len == 0u)
    {
      return msc_finish_csw(port, tag, 0u, OS_USB_MSC_CSW_STATUS_PHASE_ERROR,
                            0u, start_abort, start_conn_gen,
                            is_service, deadline);
    }
  /* Case 10 (Ho != Di) */
  if (!h_is_in)
    {
      return msc_finish_csw(port, tag, h_len,
                            OS_USB_MSC_CSW_STATUS_PHASE_ERROR,
                            ep_out, start_abort, start_conn_gen,
                            is_service, deadline);
    }
  /* Case 7 (Hi < Di) */
  if (h_len < dev_len)
    {
      return msc_finish_csw(port, tag, h_len,
                            OS_USB_MSC_CSW_STATUS_PHASE_ERROR,
                            ep_in, start_abort, start_conn_gen,
                            is_service, deadline);
    }

  total_secs = port->config.io_buf_bytes / sec_bytes;
  if (total_secs == 0u)
    {
      msc_set_sense(port, OS_USB_SCSI_SENSE_HARDWARE_ERROR, 0u, 0u);
      return msc_finish_csw(port, tag, h_len, OS_USB_MSC_CSW_STATUS_FAILED,
                            ep_in, start_abort, start_conn_gen,
                            is_service, deadline);
    }

  half_secs = total_secs / 2u;
  use_pingpong = (total_secs >= 2u) &&
                 (blocks > half_secs) &&
                 (active_mps > 0u) &&
                 (sec_bytes >= (uint32_t)active_mps) &&
                 ((sec_bytes % usb_msc_dma_align_bytes()) == 0u);

  if (!use_pingpong)
    {
      while (done_secs < blocks)
        {
          uint32_t rem_secs = blocks - done_secs;
          uint32_t chunk_secs = rem_secs > total_secs
                                  ? total_secs
                                  : rem_secs;
          uint32_t chunk_bytes = chunk_secs * sec_bytes;
          os_deadline chunk_dl = is_service
                                   ? OS_DEADLINE_MS(OS_USB_MSC_IO_TIMEOUT_MS)
                                   : deadline;
          os_result rres;

          rres = os_block_read(blk,
                               (uint64_t)start_lba + (uint64_t)done_secs,
                               port->config.io_buf,
                               chunk_secs,
                               OS_DEADLINE_MS(OS_USB_MSC_IO_TIMEOUT_MS));
          if (rres.code != OS_OK)
            {
              msc_handle_block_read_err_locked(port, rres.code);
              return msc_finish_csw(port, tag, h_len - sent_bytes,
                                    OS_USB_MSC_CSW_STATUS_FAILED,
                                    ep_in, start_abort, start_conn_gen,
                                    is_service, chunk_dl);
            }

          rres = msc_wait_data_in(port, port->config.io_buf, chunk_bytes,
                                  start_abort, start_conn_gen,
                                  is_service, chunk_dl);
          if (rres.code != OS_OK)
            {
              return rres;
            }

          done_secs += chunk_secs;
          sent_bytes += chunk_bytes;
        }
    }
  else
    {
      uint8_t *bufs[2] = {
        port->config.io_buf,
        port->config.io_buf + (half_secs * sec_bytes)
      };
      uint32_t cur = 0u;
      uint32_t cur_secs = (blocks > half_secs) ? half_secs : blocks;
      os_deadline chunk_dl = is_service
                               ? OS_DEADLINE_MS(OS_USB_MSC_IO_TIMEOUT_MS)
                               : deadline;
      os_result rres;

      /* Prime pipeline: read chunk 0 into bufs[0] */
      rres = os_block_read(blk,
                           (uint64_t)start_lba,
                           bufs[0],
                           cur_secs,
                           OS_DEADLINE_MS(OS_USB_MSC_IO_TIMEOUT_MS));
      if (rres.code != OS_OK)
        {
          msc_handle_block_read_err_locked(port, rres.code);
          return msc_finish_csw(port, tag, h_len - sent_bytes,
                                OS_USB_MSC_CSW_STATUS_FAILED,
                                ep_in, start_abort, start_conn_gen,
                                is_service, chunk_dl);
        }

      while (done_secs < blocks)
        {
          uint32_t cur_bytes = cur_secs * sec_bytes;
          uint32_t next_done = done_secs + cur_secs;
          uint32_t next_secs = 0u;
          os_result next_rres = OS_RESULT_OK;
          os_result tx_res;

          /* 1) Launch Bulk IN TX of bufs[cur] */
          tx_res = msc_start_data_in(port, bufs[cur], cur_bytes,
                                     start_abort, start_conn_gen, is_service);
          if (tx_res.code != OS_OK)
            {
              return tx_res;
            }

          /* 2) Overlap next block read into bufs[cur ^ 1] while TX is in flight */
          if (next_done < blocks)
            {
              uint32_t rem_next = blocks - next_done;
              next_secs = (rem_next > half_secs) ? half_secs : rem_next;
              next_rres = os_block_read(blk,
                                        (uint64_t)start_lba + (uint64_t)next_done,
                                        bufs[cur ^ 1u],
                                        next_secs,
                                        OS_DEADLINE_MS(OS_USB_MSC_IO_TIMEOUT_MS));
            }

          /* 3) Always complete legitimate in-flight Bulk IN packet first */
          chunk_dl = is_service
                       ? OS_DEADLINE_MS(OS_USB_MSC_IO_TIMEOUT_MS)
                       : deadline;
          tx_res = msc_await_data_in(port, start_abort, start_conn_gen,
                                     is_service, chunk_dl);
          if (tx_res.code != OS_OK)
            {
              if (next_secs > 0u &&
                  (next_rres.code == OS_NO_MEDIA ||
                   next_rres.code == OS_MEDIA_CHANGED))
                {
                  msc_handle_media_lost_locked(port);
                }
              return tx_res;
            }

          done_secs = next_done;
          sent_bytes += cur_bytes;

          /* 4) Report prefetched block read error after current TX completes */
          if (next_secs > 0u && next_rres.code != OS_OK)
            {
              msc_handle_block_read_err_locked(port, next_rres.code);
              return msc_finish_csw(port, tag, h_len - sent_bytes,
                                    OS_USB_MSC_CSW_STATUS_FAILED,
                                    ep_in, start_abort, start_conn_gen,
                                    is_service, chunk_dl);
            }

          cur ^= 1u;
          cur_secs = next_secs;
        }
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  port->read_sectors += (uint64_t)blocks;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  /* Case 5 (Hi > Di) vs Case 6 (Hi == Di) */
  {
    uint32_t residue = h_len - sent_bytes;
    uint8_t stall_ep = 0u;
    os_deadline csw_dl = is_service
                           ? OS_DEADLINE_MS(OS_USB_MSC_IO_TIMEOUT_MS)
                           : deadline;

    if (residue > 0u && active_mps > 0u &&
        (sent_bytes % (uint32_t)active_mps) == 0u)
      {
        stall_ep = ep_in;
      }

    return msc_finish_csw(port, tag, residue,
                          OS_USB_MSC_CSW_STATUS_PASSED,
                          stall_ep, start_abort, start_conn_gen,
                          is_service, csw_dl);
  }
}

static os_result msc_exec_write10_locked(struct os_usb_msc_port *port,
                                         uint32_t tag,
                                         uint32_t h_len,
                                         bool h_is_in,
                                         const uint8_t *cdb,
                                         uint16_t active_mps,
                                         uint32_t start_abort,
                                         uint32_t start_conn_gen,
                                         bool is_service,
                                         os_deadline deadline)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  uint8_t ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);
  uint32_t start_lba = os_usb_get_be32(&cdb[2]);
  uint32_t blocks = (uint32_t)os_usb_get_be16(&cdb[7]);
  uint64_t cap_sectors;
  uint32_t sec_bytes;
  bool read_only;
  uint64_t dev_bytes64;
  uint32_t dev_len;
  uint32_t total_secs;
  uint32_t half_secs;
  bool use_pingpong;
  uint32_t done_secs = 0u;
  uint32_t rx_total = 0u;
  os_block blk;
  irqstate_t flags;

  if (!msc_check_media_ready_locked(port))
    {
      return msc_complete_nodata(port, tag, h_len, h_is_in,
                                 OS_USB_MSC_CSW_STATUS_FAILED,
                                 start_abort, start_conn_gen,
                                 is_service, deadline);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  cap_sectors = port->sector_count;
  sec_bytes = port->sector_bytes;
  read_only = port->media_read_only;
  blk = port->blk;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (read_only)
    {
      msc_set_sense(port, OS_USB_SCSI_SENSE_DATA_PROTECT,
                    OS_USB_SCSI_ASC_WRITE_PROTECTED, 0u);
      return msc_complete_nodata(port, tag, h_len, h_is_in,
                                 OS_USB_MSC_CSW_STATUS_FAILED,
                                 start_abort, start_conn_gen,
                                 is_service, deadline);
    }

  if (blocks == 0u)
    {
      return msc_complete_nodata(port, tag, h_len, h_is_in,
                                 OS_USB_MSC_CSW_STATUS_PASSED,
                                 start_abort, start_conn_gen,
                                 is_service, deadline);
    }

  if ((uint64_t)start_lba >= cap_sectors ||
      (uint64_t)blocks > (cap_sectors - (uint64_t)start_lba))
    {
      msc_set_sense(port, OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                    OS_USB_SCSI_ASC_LBA_OUT_OF_RANGE, 0u);
      return msc_complete_nodata(port, tag, h_len, h_is_in,
                                 OS_USB_MSC_CSW_STATUS_FAILED,
                                 start_abort, start_conn_gen,
                                 is_service, deadline);
    }

  dev_bytes64 = (uint64_t)blocks * (uint64_t)sec_bytes;
  if (dev_bytes64 > UINT32_MAX)
    {
      msc_set_sense(port, OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                    OS_USB_SCSI_ASC_LBA_OUT_OF_RANGE, 0u);
      return msc_complete_nodata(port, tag, h_len, h_is_in,
                                 OS_USB_MSC_CSW_STATUS_FAILED,
                                 start_abort, start_conn_gen,
                                 is_service, deadline);
    }
  dev_len = (uint32_t)dev_bytes64;

  /* Case 3 (Hn < Do) */
  if (h_len == 0u)
    {
      return msc_finish_csw(port, tag, 0u, OS_USB_MSC_CSW_STATUS_PHASE_ERROR,
                            0u, start_abort, start_conn_gen,
                            is_service, deadline);
    }
  /* Case 8 (Hi != Do) */
  if (h_is_in)
    {
      return msc_finish_csw(port, tag, h_len,
                            OS_USB_MSC_CSW_STATUS_PHASE_ERROR,
                            ep_in, start_abort, start_conn_gen,
                            is_service, deadline);
    }
  /* Case 13 (Ho < Do) */
  if (h_len < dev_len)
    {
      return msc_finish_csw(port, tag, h_len,
                            OS_USB_MSC_CSW_STATUS_PHASE_ERROR,
                            ep_out, start_abort, start_conn_gen,
                            is_service, deadline);
    }

  total_secs = port->config.io_buf_bytes / sec_bytes;
  if (total_secs == 0u)
    {
      msc_set_sense(port, OS_USB_SCSI_SENSE_HARDWARE_ERROR, 0u, 0u);
      return msc_finish_csw(port, tag, h_len, OS_USB_MSC_CSW_STATUS_FAILED,
                            ep_out, start_abort, start_conn_gen,
                            is_service, deadline);
    }

  half_secs = total_secs / 2u;
  use_pingpong = (total_secs >= 2u) &&
                 (blocks > half_secs) &&
                 (active_mps > 0u) &&
                 (sec_bytes >= (uint32_t)active_mps) &&
                 ((sec_bytes % usb_msc_dma_align_bytes()) == 0u);

  if (!use_pingpong)
    {
      while (done_secs < blocks)
        {
          uint32_t rem_secs = blocks - done_secs;
          uint32_t chunk_secs = rem_secs > total_secs
                                  ? total_secs
                                  : rem_secs;
          uint32_t chunk_bytes = chunk_secs * sec_bytes;
          os_deadline chunk_dl = is_service
                                   ? OS_DEADLINE_MS(OS_USB_MSC_IO_TIMEOUT_MS)
                                   : deadline;
          bool short_pkt = false;
          os_result wres;

          wres = msc_recv_write_chunk(port, port->config.io_buf, chunk_bytes,
                                      active_mps, false,
                                      start_abort, start_conn_gen,
                                      is_service, chunk_dl,
                                      &rx_total, &short_pkt);
          if (wres.code != OS_OK)
            {
              return wres;
            }
          if (short_pkt)
            {
              /* Premature short packet before filling sector chunk */
              msc_set_sense(port, OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                            OS_USB_SCSI_ASC_INVALID_FIELD_IN_CDB, 0u);
              return msc_finish_csw(port, tag, h_len - rx_total,
                                    OS_USB_MSC_CSW_STATUS_PHASE_ERROR,
                                    ep_out, start_abort, start_conn_gen,
                                    is_service, chunk_dl);
            }

          wres = os_block_write(blk,
                                (uint64_t)start_lba + (uint64_t)done_secs,
                                port->config.io_buf,
                                chunk_secs,
                                OS_DEADLINE_MS(OS_USB_MSC_IO_TIMEOUT_MS));
          if (wres.code != OS_OK)
            {
              msc_handle_block_write_err_locked(port, wres.code);
              return msc_finish_csw(port, tag, h_len - rx_total,
                                    OS_USB_MSC_CSW_STATUS_FAILED,
                                    h_len > rx_total ? ep_out : 0u,
                                    start_abort, start_conn_gen,
                                    is_service, chunk_dl);
            }

          done_secs += chunk_secs;
        }
    }
  else
    {
      uint8_t *bufs[2] = {
        port->config.io_buf,
        port->config.io_buf + (half_secs * sec_bytes)
      };
      uint32_t cur = 0u;
      uint32_t cur_secs = (blocks > half_secs) ? half_secs : blocks;
      os_deadline chunk_dl = is_service
                               ? OS_DEADLINE_MS(OS_USB_MSC_IO_TIMEOUT_MS)
                               : deadline;
      bool short_pkt = false;
      os_result wres;

      /* Prime pipeline: receive chunk 0 into bufs[0] */
      wres = msc_recv_write_chunk(port, bufs[0], cur_secs * sec_bytes,
                                  active_mps, false,
                                  start_abort, start_conn_gen,
                                  is_service, chunk_dl,
                                  &rx_total, &short_pkt);
      if (wres.code != OS_OK)
        {
          return wres;
        }
      if (short_pkt)
        {
          msc_set_sense(port, OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                        OS_USB_SCSI_ASC_INVALID_FIELD_IN_CDB, 0u);
          return msc_finish_csw(port, tag, h_len - rx_total,
                                OS_USB_MSC_CSW_STATUS_PHASE_ERROR,
                                ep_out, start_abort, start_conn_gen,
                                is_service, chunk_dl);
        }

      while (done_secs < blocks)
        {
          uint32_t next_done = done_secs + cur_secs;
          uint32_t next_secs = 0u;
          uint32_t next_bytes = 0u;
          bool next_rx_started = false;

          /* 1) Pre-arm Bulk OUT RX for next chunk into bufs[cur ^ 1] */
          if (next_done < blocks)
            {
              uint32_t rem_next = blocks - next_done;
              next_secs = (rem_next > half_secs) ? half_secs : rem_next;
              next_bytes = next_secs * sec_bytes;
              if ((next_bytes % usb_msc_dma_align_bytes()) == 0u &&
                  next_bytes >= (uint32_t)active_mps &&
                  (next_bytes % (uint32_t)active_mps) == 0u)
                {
                  os_result rx_res = msc_start_data_out(port, bufs[cur ^ 1u],
                                                        next_bytes, start_abort,
                                                        start_conn_gen,
                                                        is_service);
                  if (rx_res.code != OS_OK)
                    {
                      return rx_res;
                    }
                  next_rx_started = true;
                }
            }

          /* 2) Write bufs[cur] to block device in parallel with next RX */
          wres = os_block_write(blk,
                                (uint64_t)start_lba + (uint64_t)done_secs,
                                bufs[cur],
                                cur_secs,
                                OS_DEADLINE_MS(OS_USB_MSC_IO_TIMEOUT_MS));
          if (wres.code != OS_OK)
            {
              uint32_t usb_rx_total = rx_total;
              bool tail_handled = false;

              if (next_rx_started)
                {
                  bool need_tail_await = false;

                  if ((uint64_t)rx_total + (uint64_t)next_bytes >=
                      (uint64_t)h_len)
                    {
                      flags = spin_lock_irqsave(&priv->session.lock);
                      if (port->configured && !port->resetting &&
                          port->conn_gen == start_conn_gen)
                        {
                          if (port->data_out_done)
                            {
                              uint32_t got_next = port->data_out_xferred;
                              if (got_next > next_bytes)
                                {
                                  got_next = next_bytes;
                                }
                              usb_rx_total += got_next;
                              port->data_out_done = false;
                              port->data_out_xferred = 0u;
                              tail_handled = true;
                            }
                          else
                            {
                              need_tail_await = true;
                            }
                        }
                      else
                        {
                          tail_handled = true;
                        }
                      spin_unlock_irqrestore(&priv->session.lock, flags);
                    }

                  if (need_tail_await)
                    {
                      uint32_t tail_got = 0u;
                      os_result tail_res = msc_await_data_out(
                                             port, start_abort, start_conn_gen,
                                             is_service, OS_DEADLINE_MS(25u),
                                             &tail_got);
                      if (tail_res.code == OS_OK)
                        {
                          if (tail_got > next_bytes)
                            {
                              tail_got = next_bytes;
                            }
                          usb_rx_total += tail_got;
                          tail_handled = true;
                        }
                      else if (tail_res.code == OS_DISCONNECTED ||
                               tail_res.code == OS_CANCELLED)
                        {
                          if (wres.code == OS_NO_MEDIA ||
                              wres.code == OS_MEDIA_CHANGED)
                            {
                              msc_handle_media_lost_locked(port);
                            }
                          return tail_res;
                        }
                    }

                  if (!tail_handled)
                    {
                      os_usb_dev_port *abort_parent = NULL;

                      flags = spin_lock_irqsave(&priv->session.lock);
                      if (port->configured && !port->resetting &&
                          port->conn_gen == start_conn_gen)
                        {
                          if (port->data_out_done)
                            {
                              uint32_t got_next = port->data_out_xferred;
                              if (got_next > next_bytes)
                                {
                                  got_next = next_bytes;
                                }
                              usb_rx_total += got_next;
                            }
                          abort_parent = port->parent;
                          port->data_out_done = false;
                          port->data_out_xferred = 0u;
                        }
                      spin_unlock_irqrestore(&priv->session.lock, flags);
                      if (abort_parent != NULL)
                        {
                          os_usb_dev_ep_abort(abort_parent, ep_out);
                        }
                    }
                }

              msc_handle_block_write_err_locked(port, wres.code);
              chunk_dl = is_service
                           ? OS_DEADLINE_MS(OS_USB_MSC_IO_TIMEOUT_MS)
                           : deadline;
              return msc_finish_csw(port, tag,
                                    h_len > usb_rx_total
                                      ? (h_len - usb_rx_total)
                                      : 0u,
                                    OS_USB_MSC_CSW_STATUS_FAILED,
                                    h_len > usb_rx_total ? ep_out : 0u,
                                    start_abort, start_conn_gen,
                                    is_service, chunk_dl);
            }

          done_secs = next_done;

          /* 3) Collect the prefetched (or remaining) next chunk */
          if (done_secs < blocks)
            {
              chunk_dl = is_service
                           ? OS_DEADLINE_MS(OS_USB_MSC_IO_TIMEOUT_MS)
                           : deadline;
              short_pkt = false;
              wres = msc_recv_write_chunk(port, bufs[cur ^ 1u], next_bytes,
                                          active_mps, next_rx_started,
                                          start_abort, start_conn_gen,
                                          is_service, chunk_dl,
                                          &rx_total, &short_pkt);
              if (wres.code != OS_OK)
                {
                  return wres;
                }
              if (short_pkt)
                {
                  msc_set_sense(port, OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                                OS_USB_SCSI_ASC_INVALID_FIELD_IN_CDB, 0u);
                  return msc_finish_csw(port, tag, h_len - rx_total,
                                        OS_USB_MSC_CSW_STATUS_PHASE_ERROR,
                                        ep_out, start_abort, start_conn_gen,
                                        is_service, chunk_dl);
                }

              cur ^= 1u;
              cur_secs = next_secs;
            }
        }
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  port->write_sectors += (uint64_t)blocks;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  /* Case 11 (Ho > Do) vs Case 12 (Ho == Do) */
  {
    uint32_t residue = h_len - rx_total;
    uint8_t stall_ep = residue > 0u ? ep_out : 0u;
    os_deadline csw_dl = is_service
                           ? OS_DEADLINE_MS(OS_USB_MSC_IO_TIMEOUT_MS)
                           : deadline;
    return msc_finish_csw(port, tag, residue,
                          OS_USB_MSC_CSW_STATUS_PASSED,
                          stall_ep, start_abort, start_conn_gen,
                          is_service, csw_dl);
  }
}

static os_result msc_process_cbw_locked(struct os_usb_msc_port *port,
                                        uint32_t rx_len,
                                        const uint8_t cbw[31],
                                        uint16_t active_mps,
                                        uint32_t start_abort,
                                        uint32_t start_conn_gen,
                                        bool is_service,
                                        os_deadline deadline)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  msc_cbw_info info;
  uint8_t resp[36];
  uint32_t resp_len = 0u;
  msc_ctrl_scsi_result ctrl_res;
  irqstate_t flags;

  /* BOT 1.0 §6.6.1 Invalid CBW check: stall BOTH IN & OUT until Reset Recovery */
  if (!msc_parse_cbw(rx_len, cbw, &info))
    {
      msc_enter_need_reset(port, true, start_conn_gen, false);
      return OS_RESULT_OK;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  port->cmd_count++;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  ctrl_res = msc_build_ctrl_scsi_resp(port, &info, false, start_conn_gen,
                                      resp, &resp_len);
  if (ctrl_res == MSC_CTRL_SCSI_DATA_IN)
    {
      return msc_complete_small_in(port, info.tag, info.h_len, info.h_is_in,
                                   resp, resp_len, active_mps,
                                   start_abort, start_conn_gen,
                                   is_service, deadline);
    }
  if (ctrl_res == MSC_CTRL_SCSI_FAILED)
    {
      return msc_complete_nodata(port, info.tag, info.h_len, info.h_is_in,
                                 OS_USB_MSC_CSW_STATUS_FAILED,
                                 start_abort, start_conn_gen,
                                 is_service, deadline);
    }

  switch (info.opcode)
    {
      case OS_USB_SCSI_TEST_UNIT_READY:
        {
          bool ok = msc_check_media_ready_locked(port);
          return msc_complete_nodata(port, info.tag, info.h_len, info.h_is_in,
                                     ok ? OS_USB_MSC_CSW_STATUS_PASSED
                                        : OS_USB_MSC_CSW_STATUS_FAILED,
                                     start_abort, start_conn_gen,
                                     is_service, deadline);
        }

      case OS_USB_SCSI_READ_CAPACITY_10:
        {
          uint64_t sectors;
          uint32_t sec_bytes;
          uint32_t last_lba;

          if (!msc_check_media_ready_locked(port))
            {
              return msc_complete_nodata(port, info.tag, info.h_len, info.h_is_in,
                                         OS_USB_MSC_CSW_STATUS_FAILED,
                                         start_abort, start_conn_gen,
                                         is_service, deadline);
            }

          flags = spin_lock_irqsave(&priv->session.lock);
          sectors = port->sector_count;
          sec_bytes = port->sector_bytes;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          if (sectors == 0u)
            {
              last_lba = 0u;
            }
          else if (sectors - 1u > UINT32_MAX)
            {
              last_lba = UINT32_MAX;
            }
          else
            {
              last_lba = (uint32_t)(sectors - 1u);
            }

          os_usb_put_be32(&resp[0], last_lba);
          os_usb_put_be32(&resp[4], sec_bytes);
          return msc_complete_small_in(port, info.tag, info.h_len, info.h_is_in,
                                       resp, 8u, active_mps,
                                       start_abort, start_conn_gen,
                                       is_service, deadline);
        }

      case OS_USB_SCSI_PREVENT_ALLOW_REMOVAL:
        {
          flags = spin_lock_irqsave(&priv->session.lock);
          port->prevent_removal = (info.cdb[4] & 0x01u) != 0u;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return msc_complete_nodata(port, info.tag, info.h_len, info.h_is_in,
                                     OS_USB_MSC_CSW_STATUS_PASSED,
                                     start_abort, start_conn_gen,
                                     is_service, deadline);
        }

      case OS_USB_SCSI_START_STOP_UNIT:
        {
          bool loej = (info.cdb[4] & 0x02u) != 0u;
          bool start = (info.cdb[4] & 0x01u) != 0u;
          bool fire_ejected = false;

          if (loej && !start)
            {
              os_block blk;
              bool attached;

              flags = spin_lock_irqsave(&priv->session.lock);
              attached = port->media_attached;
              blk = port->blk;
              spin_unlock_irqrestore(&priv->session.lock, flags);

              if (attached && blk.v != 0u)
                {
                  (void)os_block_sync(blk,
                                      OS_DEADLINE_MS(OS_USB_MSC_IO_TIMEOUT_MS));
                }

              flags = spin_lock_irqsave(&priv->session.lock);
              if (port->media_attached && !port->host_ejected)
                {
                  port->host_ejected = true;
                  fire_ejected = true;
                }
              spin_unlock_irqrestore(&priv->session.lock, flags);

              if (fire_ejected)
                {
                  msc_emit_event(port, OS_USB_MSC_EV_EJECTED);
                }
            }

          return msc_complete_nodata(port, info.tag, info.h_len, info.h_is_in,
                                     OS_USB_MSC_CSW_STATUS_PASSED,
                                     start_abort, start_conn_gen,
                                     is_service, deadline);
        }

      case OS_USB_SCSI_SYNCHRONIZE_CACHE_10:
        {
          os_block blk;
          os_result sres;

          if (!msc_check_media_ready_locked(port))
            {
              return msc_complete_nodata(port, info.tag, info.h_len, info.h_is_in,
                                         OS_USB_MSC_CSW_STATUS_FAILED,
                                         start_abort, start_conn_gen,
                                         is_service, deadline);
            }

          flags = spin_lock_irqsave(&priv->session.lock);
          blk = port->blk;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          sres = os_block_sync(blk, OS_DEADLINE_MS(OS_USB_MSC_IO_TIMEOUT_MS));
          if (sres.code == OS_NO_MEDIA || sres.code == OS_MEDIA_CHANGED)
            {
              msc_handle_media_lost_locked(port);
              return msc_complete_nodata(port, info.tag, info.h_len, info.h_is_in,
                                         OS_USB_MSC_CSW_STATUS_FAILED,
                                         start_abort, start_conn_gen,
                                         is_service, deadline);
            }
          if (sres.code != OS_OK)
            {
              msc_set_sense(port, OS_USB_SCSI_SENSE_MEDIUM_ERROR,
                            OS_USB_SCSI_ASC_WRITE_ERROR, 0u);
              return msc_complete_nodata(port, info.tag, info.h_len, info.h_is_in,
                                         OS_USB_MSC_CSW_STATUS_FAILED,
                                         start_abort, start_conn_gen,
                                         is_service, deadline);
            }

          return msc_complete_nodata(port, info.tag, info.h_len, info.h_is_in,
                                     OS_USB_MSC_CSW_STATUS_PASSED,
                                     start_abort, start_conn_gen,
                                     is_service, deadline);
        }

      case OS_USB_SCSI_VERIFY_10:
        {
          uint32_t start_lba = os_usb_get_be32(&info.cdb[2]);
          uint32_t blocks = (uint32_t)os_usb_get_be16(&info.cdb[7]);
          uint64_t cap_sectors;

          if (!msc_check_media_ready_locked(port))
            {
              return msc_complete_nodata(port, info.tag, info.h_len, info.h_is_in,
                                         OS_USB_MSC_CSW_STATUS_FAILED,
                                         start_abort, start_conn_gen,
                                         is_service, deadline);
            }

          flags = spin_lock_irqsave(&priv->session.lock);
          cap_sectors = port->sector_count;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          if (blocks > 0u &&
              ((uint64_t)start_lba >= cap_sectors ||
               (uint64_t)blocks > (cap_sectors - (uint64_t)start_lba)))
            {
              msc_set_sense(port, OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                            OS_USB_SCSI_ASC_LBA_OUT_OF_RANGE, 0u);
              return msc_complete_nodata(port, info.tag, info.h_len, info.h_is_in,
                                         OS_USB_MSC_CSW_STATUS_FAILED,
                                         start_abort, start_conn_gen,
                                         is_service, deadline);
            }

          return msc_complete_nodata(port, info.tag, info.h_len, info.h_is_in,
                                     OS_USB_MSC_CSW_STATUS_PASSED,
                                     start_abort, start_conn_gen,
                                     is_service, deadline);
        }

      case OS_USB_SCSI_READ_10:
        return msc_exec_read10_locked(port, info.tag, info.h_len, info.h_is_in,
                                      info.cdb, active_mps, start_abort,
                                      start_conn_gen, is_service, deadline);

      case OS_USB_SCSI_WRITE_10:
        return msc_exec_write10_locked(port, info.tag, info.h_len, info.h_is_in,
                                       info.cdb, active_mps, start_abort,
                                       start_conn_gen, is_service, deadline);

      default:
        msc_set_sense(port, OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                      OS_USB_SCSI_ASC_INVALID_CMD, 0u);
        return msc_complete_nodata(port, info.tag, info.h_len, info.h_is_in,
                                   OS_USB_MSC_CSW_STATUS_FAILED,
                                   start_abort, start_conn_gen,
                                   is_service, deadline);
    }
}

/* =========================================================================
 * Core Poll Step (Zero-Thread Primitive & Managed Service Core)
 * ========================================================================= */

static os_result msc_poll_step_port(struct os_usb_msc_port *port,
                                    uint32_t start_abort,
                                    os_deadline deadline,
                                    bool is_service)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  irqstate_t flags;
  os_result res;

  for (;;)
    {
      bool media_lost = false;
      bool have_cbw = false;
      uint32_t cbw_len = 0u;
      uint8_t cbw_copy[OS_USB_MSC_CBW_LEN];
      uint16_t active_mps = 0u;
      uint32_t conn_gen = 0u;
      os_result wres;

      flags = spin_lock_irqsave(&priv->session.lock);
      if (priv->session.closing || port->resetting ||
          (!is_service && priv->session.abort_seq != start_abort) ||
          (is_service && port->service_stop_req))
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return usb_msc_res(OS_CANCELLED);
        }

      if (port->media_attached && port->media_removed_pending)
        {
          media_lost = true;
        }
      else if (port->configured && port->cbw_ready)
        {
          have_cbw = true;
          cbw_len = port->cbw_rx_len;
          if (cbw_len == OS_USB_MSC_CBW_LEN)
            {
              memcpy(cbw_copy, port->cbw_raw, OS_USB_MSC_CBW_LEN);
            }
          port->cbw_ready = false;
          port->cbw_rx_len = 0u;
          active_mps = port->active_mps;
          conn_gen = port->conn_gen;
        }
      else if (!port->configured)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return usb_msc_res(OS_DISCONNECTED);
        }
      else
        {
          port->bot_waiters++;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (media_lost)
        {
          if (os_typed_pi_lock_acquire(&priv->media_lock,
                                       OS_DEADLINE_INFINITE,
                                       OS_DOMAIN_USB).code == OS_OK)
            {
              bool still_lost;

              flags = spin_lock_irqsave(&priv->session.lock);
              still_lost = port->media_attached && port->media_removed_pending;
              spin_unlock_irqrestore(&priv->session.lock, flags);

              if (still_lost)
                {
                  msc_handle_media_lost_locked(port);
                }
              os_typed_pi_lock_release(&priv->media_lock);
            }
          return OS_RESULT_OK;
        }

      if (have_cbw)
        {
          os_deadline cbw_deadline = is_service
                                       ? OS_DEADLINE_MS(OS_USB_MSC_IO_TIMEOUT_MS)
                                       : deadline;
          res = os_typed_pi_lock_acquire(&priv->media_lock,
                                         OS_DEADLINE_INFINITE,
                                         OS_DOMAIN_USB);
          if (res.code != OS_OK)
            {
              return usb_msc_norm_res(res);
            }
          res = msc_process_cbw_locked(port, cbw_len, cbw_copy, active_mps,
                                       start_abort, conn_gen, is_service,
                                       cbw_deadline);
          os_typed_pi_lock_release(&priv->media_lock);
          return res;
        }

      wres = os_typed_sem_wait_deadline(&priv->bot_sem, deadline,
                                        OS_DOMAIN_USB);

      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->bot_waiters > 0u)
        {
          port->bot_waiters--;
        }
      if (wres.code != OS_OK)
        {
          bool canc = priv->session.closing || port->resetting ||
                      (!is_service && priv->session.abort_seq != start_abort) ||
                      (is_service && port->service_stop_req);
          bool pending_work =
              (port->media_attached && port->media_removed_pending) ||
              (port->configured && port->cbw_ready);
          bool disc = !port->configured;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          if (pending_work)
            {
              continue;
            }
          if (canc)
            {
              return usb_msc_res(OS_CANCELLED);
            }
          if (disc)
            {
              return usb_msc_res(OS_DISCONNECTED);
            }
          return wres;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }
}

/* =========================================================================
 * Managed Service Thread Body (Explicitly Started/Stopped by Application)
 * ========================================================================= */

static void msc_service_loop(struct os_usb_msc_port *port)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  irqstate_t flags;

  for (;;)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->service_stop_req || priv->session.closing || port->resetting)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          break;
        }

      if (!port->configured &&
          !(port->media_attached && port->media_removed_pending))
        {
          port->bot_waiters++;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          (void)os_typed_sem_wait_deadline(&priv->bot_sem,
                                           OS_DEADLINE_MS(50u),
                                           OS_DOMAIN_USB);

          flags = spin_lock_irqsave(&priv->session.lock);
          if (port->bot_waiters > 0u)
            {
              port->bot_waiters--;
            }
          spin_unlock_irqrestore(&priv->session.lock, flags);
          continue;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);

      (void)msc_poll_step_port(port, 0u, OS_DEADLINE_MS(50u), true);
    }

  (void)nxsem_post(&priv->svc_stopped_sem);
}

#ifdef __NuttX__
static int msc_service_kthread(int argc, FAR char *argv[])
{
  if (argc >= 2 && argv[1] != NULL)
    {
      struct os_usb_msc_port *port =
        (struct os_usb_msc_port *)(uintptr_t)strtoull(argv[1], NULL, 16);
      if (port != NULL)
        {
          msc_service_loop(port);
        }
    }
  return 0;
}
#elif defined(_WIN32)
static DWORD WINAPI msc_service_win32_thread(LPVOID arg)
{
  struct os_usb_msc_port *port = (struct os_usb_msc_port *)arg;
  if (port != NULL)
    {
      msc_service_loop(port);
    }
  return 0u;
}
#else
static void *msc_service_pthread(void *arg)
{
  struct os_usb_msc_port *port = (struct os_usb_msc_port *)arg;
  if (port != NULL)
    {
      msc_service_loop(port);
    }
  return NULL;
}
#endif

static os_result msc_service_stop_port(struct os_usb_msc_port *port,
                                       os_deadline deadline)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint32_t wake_bot = 0u;
  bool was_running = false;
  os_result wres = OS_RESULT_OK;
  irqstate_t flags;

  wres = os_typed_pi_lock_acquire(&priv->svc_lock, deadline, OS_DOMAIN_USB);
  if (wres.code != OS_OK)
    {
      return wres.code == OS_BUSY ? usb_msc_res(OS_TIMEOUT)
                                  : usb_msc_norm_res(wres);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  was_running = port->service_running;
  if (was_running)
    {
      port->service_stop_req = true;
      wake_bot = port->bot_waiters;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (!was_running)
    {
      os_typed_pi_lock_release(&priv->svc_lock);
      return OS_RESULT_OK;
    }

  post_sem_n(&priv->bot_sem, wake_bot);
  wres = os_typed_sem_wait_deadline(&priv->svc_stopped_sem, deadline,
                                    OS_DOMAIN_USB);
  if (wres.code == OS_OK)
    {
#ifdef __NuttX__
      priv->svc_tid = -1;
#elif defined(_WIN32)
      if (priv->svc_thread != NULL)
        {
          (void)WaitForSingleObject(priv->svc_thread, 2000u);
          CloseHandle(priv->svc_thread);
          priv->svc_thread = NULL;
        }
#else
      if (priv->svc_thread_valid)
        {
          (void)pthread_join(priv->svc_thread, NULL);
          priv->svc_thread_valid = false;
        }
#endif
      flags = spin_lock_irqsave(&priv->session.lock);
      port->service_running = false;
      port->service_stop_req = false;
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }

  os_typed_pi_lock_release(&priv->svc_lock);
  return wres;
}

/* =========================================================================
 * Driver Probe & Family Reset
 * ========================================================================= */

static bool validate_msc_config(const os_usb_msc_family_config_t *cfg)
{
  uint32_t max_mps;
  uint32_t min_cbw_align;

  if (cfg == NULL)
    {
      return false;
    }

  if (cfg->ep_bulk_in == 0u || cfg->ep_bulk_in >= OS_USB_DEV_MAX_ENDPOINTS ||
      cfg->ep_bulk_out == 0u || cfg->ep_bulk_out >= OS_USB_DEV_MAX_ENDPOINTS)
    {
      return false;
    }

  if (cfg->fs_mps == 0u || cfg->fs_mps > OS_USB_FS_BULK_MPS ||
      cfg->hs_mps == 0u || cfg->hs_mps > OS_USB_HS_BULK_MPS)
    {
      return false;
    }

  {
    uint32_t dma_align = usb_msc_dma_align_bytes();

    max_mps = cfg->hs_mps > cfg->fs_mps ? cfg->hs_mps : cfg->fs_mps;
    min_cbw_align = max_mps > dma_align ? max_mps : dma_align;

    if (cfg->io_buf == NULL ||
        ((uintptr_t)cfg->io_buf % dma_align) != 0u ||
        cfg->io_buf_bytes < OS_USB_MSC_SECTOR_BYTES ||
        (cfg->io_buf_bytes % OS_USB_MSC_SECTOR_BYTES) != 0u ||
        cfg->io_buf_bytes < max_mps)
      {
        return false;
      }

    if (cfg->cbw_csw_buf == NULL ||
        ((uintptr_t)cfg->cbw_csw_buf % dma_align) != 0u ||
        cfg->cbw_csw_bytes < max_mps ||
        cfg->cbw_csw_bytes < OS_USB_FS_BULK_MPS ||
        (cfg->cbw_csw_bytes % min_cbw_align) != 0u)
      {
        return false;
      }
  }

  return true;
}

static os_result usb_msc_probe(const os_device_desc *dev)
{
  const os_usb_msc_family_config_t *cfg;
  os_usb_dev_port *parent;
  os_usb_msc_instance *inst;
  struct os_usb_msc_port *port;
  usb_msc_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  if (dev == NULL || dev->family != OS_FAMILY_USB_MSC ||
      dev->parent == NULL || dev->family_config == NULL ||
      dev->runtime == NULL)
    {
      return usb_msc_res(OS_INVALID_ARGUMENT);
    }

  parent = os_usb_dev_port_from_device(dev->parent);
  if (parent == NULL)
    {
      return usb_msc_res(OS_DEPENDENCY_FAILED);
    }

  cfg = (const os_usb_msc_family_config_t *)(uintptr_t)dev->family_config;
  if (!validate_msc_config(cfg))
    {
      return usb_msc_res(OS_INVALID_ARGUMENT);
    }

  inst = (os_usb_msc_instance *)(uintptr_t)dev->runtime;
  port = &inst->port;
  memset(port, 0, sizeof(*port));

  port->dev = dev;
  port->parent = parent;
  port->config = *cfg;
  port->sector_bytes = OS_USB_MSC_SECTOR_BYTES;
  port->sense_key = OS_USB_SCSI_SENSE_NOT_READY;
  port->sense_asc = OS_USB_SCSI_ASC_MEDIUM_NOT_PRESENT;
  port->sense_ascq = 0u;

  port->fn.ops = &g_usb_msc_fn_ops;
  port->fn.parent = parent;
  port->fn.first_interface = cfg->first_interface;
  port->fn.interface_count = 1u;

  priv = msc_priv(port);
  if (os_typed_pi_lock_init(&priv->media_lock).code != OS_OK)
    {
      return usb_msc_res(OS_NO_MEMORY);
    }
  if (os_typed_pi_lock_init(&priv->svc_lock).code != OS_OK)
    {
      os_typed_pi_lock_destroy(&priv->media_lock);
      return usb_msc_res(OS_NO_MEMORY);
    }
  if (nxsem_init(&priv->bot_sem, 0, 0) != 0)
    {
      os_typed_pi_lock_destroy(&priv->svc_lock);
      os_typed_pi_lock_destroy(&priv->media_lock);
      return usb_msc_res(OS_NO_MEMORY);
    }
  if (nxsem_init(&priv->event_wait_sem, 0, 0) != 0)
    {
      (void)nxsem_destroy(&priv->bot_sem);
      os_typed_pi_lock_destroy(&priv->svc_lock);
      os_typed_pi_lock_destroy(&priv->media_lock);
      return usb_msc_res(OS_NO_MEMORY);
    }
  if (nxsem_init(&priv->svc_stopped_sem, 0, 0) != 0)
    {
      (void)nxsem_destroy(&priv->event_wait_sem);
      (void)nxsem_destroy(&priv->bot_sem);
      os_typed_pi_lock_destroy(&priv->svc_lock);
      os_typed_pi_lock_destroy(&priv->media_lock);
      return usb_msc_res(OS_NO_MEMORY);
    }
  if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
    {
      (void)nxsem_destroy(&priv->svc_stopped_sem);
      (void)nxsem_destroy(&priv->event_wait_sem);
      (void)nxsem_destroy(&priv->bot_sem);
      os_typed_pi_lock_destroy(&priv->svc_lock);
      os_typed_pi_lock_destroy(&priv->media_lock);
      return usb_msc_res(OS_NO_MEMORY);
    }
  (void)nxsem_set_protocol(&priv->bot_sem, SEM_PRIO_NONE);
  (void)nxsem_set_protocol(&priv->event_wait_sem, SEM_PRIO_NONE);
  (void)nxsem_set_protocol(&priv->svc_stopped_sem, SEM_PRIO_NONE);
#ifdef __NuttX__
  priv->svc_tid = -1;
#endif

  res = os_typed_session_init(&priv->session, 1u);
  if (res.code != OS_OK)
    {
      os_typed_listener_slot_destroy(&priv->listener_slot);
      (void)nxsem_destroy(&priv->svc_stopped_sem);
      (void)nxsem_destroy(&priv->event_wait_sem);
      (void)nxsem_destroy(&priv->bot_sem);
      os_typed_pi_lock_destroy(&priv->svc_lock);
      os_typed_pi_lock_destroy(&priv->media_lock);
      return usb_msc_norm_res(res);
    }

  port->initialized = true;

  /* Strictly zero background threads in probe() (DEC-2); default empty slot! */
  res = os_usb_dev_register_function(parent, &port->fn);
  if (res.code != OS_OK)
    {
      port->initialized = false;
      os_typed_session_destroy(&priv->session);
      os_typed_listener_slot_destroy(&priv->listener_slot);
      (void)nxsem_destroy(&priv->svc_stopped_sem);
      (void)nxsem_destroy(&priv->event_wait_sem);
      (void)nxsem_destroy(&priv->bot_sem);
      os_typed_pi_lock_destroy(&priv->svc_lock);
      os_typed_pi_lock_destroy(&priv->media_lock);
      return usb_msc_norm_res(res);
    }

  res = os_typed_reg_add(&g_msc_registry, &priv->reg_node);
  if (res.code != OS_OK)
    {
      (void)os_usb_dev_unregister_function(parent, &port->fn);
      port->initialized = false;
      os_typed_session_destroy(&priv->session);
      os_typed_listener_slot_destroy(&priv->listener_slot);
      (void)nxsem_destroy(&priv->svc_stopped_sem);
      (void)nxsem_destroy(&priv->event_wait_sem);
      (void)nxsem_destroy(&priv->bot_sem);
      os_typed_pi_lock_destroy(&priv->svc_lock);
      os_typed_pi_lock_destroy(&priv->media_lock);
      return usb_msc_norm_res(res);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  priv->session.slot = priv->reg_node.slot;
  port->registered = true;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  return OS_RESULT_OK;
}

OS_DRIVER_NO_CONFIG(os_usb_msc_driver, usb_msc_probe);

void os_usb_msc_family_reset(void)
{
  os_typed_reg_node *node;
  irqstate_t flags;

  node = os_typed_reg_reset(&g_msc_registry);
  while (node != NULL)
    {
      os_typed_reg_node *next = node->next;
      usb_msc_sync_priv *priv =
        OS_CONTAINER_OF(node, usb_msc_sync_priv, reg_node);
      struct os_usb_msc_port *cur = msc_port_from_priv(priv);
      uint32_t wake_bot;
      uint32_t wake_ev;

      node->next = NULL;
      node->slot = 0u;

      if (!cur->initialized)
        {
          node = next;
          continue;
        }

      /* 1) Stop managed service thread first */
      (void)msc_service_stop_port(cur, OS_DEADLINE_INFINITE);

      /* 2) Mark resetting/closing and wake all blocked poll_step & wait_event */
      flags = spin_lock_irqsave(&priv->session.lock);
      cur->resetting = true;
      priv->session.closing = true;
      cur->registered = false;
      cur->configured = false;
      priv->session.abort_seq++;
      wake_bot = cur->bot_waiters;
      wake_ev = cur->event_waiters;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (cur->parent != NULL)
        {
          os_usb_dev_ep_abort(cur->parent,
                              os_usb_ep_addr_in(cur->config.ep_bulk_in));
          os_usb_dev_ep_abort(cur->parent,
                              os_usb_ep_addr_out(cur->config.ep_bulk_out));
          os_usb_dev_ep_close(cur->parent,
                              os_usb_ep_addr_in(cur->config.ep_bulk_in));
          os_usb_dev_ep_close(cur->parent,
                              os_usb_ep_addr_out(cur->config.ep_bulk_out));
        }

      post_sem_n(&priv->bot_sem, wake_bot);
      post_sem_n(&priv->event_wait_sem, wake_ev);

      /* Pattern A: wait_quiesce drains both active task ops and callbacks */
      (void)os_typed_session_wait_quiesce(&priv->session,
                                          OS_DEADLINE_INFINITE,
                                          OS_DOMAIN_USB);

      /* Also wait for any empty-slot idle CBW responder to finish */
      flags = spin_lock_irqsave(&priv->session.lock);
      while (cur->idle_cbw_running > 0u)
        {
          cur->bot_waiters++;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          (void)nxsem_wait_uninterruptible(&priv->bot_sem);
          flags = spin_lock_irqsave(&priv->session.lock);
          if (cur->bot_waiters > 0u)
            {
              cur->bot_waiters--;
            }
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);

      /* 3) Detach and release exclusive os_block BEFORE block_family_reset */
      if (os_typed_pi_lock_acquire(&priv->media_lock,
                                   OS_DEADLINE_INFINITE,
                                   OS_DOMAIN_USB).code == OS_OK)
        {
          (void)msc_detach_media_locked(cur, OS_DEADLINE_MS(200u), false);
          os_typed_pi_lock_release(&priv->media_lock);
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      cur->listener = NULL;
      cur->listener_mask = 0u;
      cur->pending_events = 0u;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_session_finish_close(&priv->session);

      if (cur->parent != NULL)
        {
          (void)os_usb_dev_unregister_function(cur->parent, &cur->fn);
          cur->parent = NULL;
        }

      cur->initialized = false;
      os_typed_listener_slot_destroy(&priv->listener_slot);
      os_typed_session_destroy(&priv->session);
      (void)nxsem_destroy(&priv->svc_stopped_sem);
      (void)nxsem_destroy(&priv->event_wait_sem);
      (void)nxsem_destroy(&priv->bot_sem);
      os_typed_pi_lock_destroy(&priv->svc_lock);
      os_typed_pi_lock_destroy(&priv->media_lock);

      node = next;
    }
}

/* =========================================================================
 * Public Session API
 * ========================================================================= */

static bool msc_is_ready_to_open_locked(const struct os_usb_msc_port *port)
{
  return (port->idle_cbw_running == 0u) &&
         (!port->configured ||
          (port->bot_stage != MSC_BOT_CBW_READY &&
           port->bot_stage != MSC_BOT_DATA_IN &&
           port->bot_stage != MSC_BOT_SEND_CSW));
}

static os_result msc_open_port(struct os_usb_msc_port *port, os_usb_msc *out)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  os_deadline handoff_dl = OS_DEADLINE_MS(50u);
  irqstate_t flags;

  for (;;)
    {
      bool ready_to_open;
      uint32_t handle_u32 = 0u;
      os_result res;
      os_result wres;

      flags = spin_lock_irqsave(&priv->session.lock);
      if (!port->registered || port->resetting)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return usb_msc_res(OS_UNAVAILABLE);
        }
      if (priv->session.open || priv->session.closing)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return usb_msc_res(OS_BUSY);
        }

      /* Let any sub-ms in-flight idle empty-slot BOT reply finish cleanly
       * before switching CBW ownership to the application.
       */
      ready_to_open = msc_is_ready_to_open_locked(port);
      if (!ready_to_open)
        {
          port->bot_waiters++;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (ready_to_open)
        {
          res = os_typed_session_try_open(&priv->session, &handle_u32,
                                          OS_DOMAIN_USB);
          if (res.code != OS_OK)
            {
              return res;
            }

          flags = spin_lock_irqsave(&priv->session.lock);
          if (!port->registered || port->resetting)
            {
              spin_unlock_irqrestore(&priv->session.lock, flags);
              os_typed_session_finish_close(&priv->session);
              return usb_msc_res(OS_UNAVAILABLE);
            }
          if (msc_is_ready_to_open_locked(port))
            {
              port->listener = NULL;
              port->listener_mask = 0u;
              port->pending_events = 0u;
              spin_unlock_irqrestore(&priv->session.lock, flags);
              out->v = handle_u32;
              return OS_RESULT_OK;
            }
          spin_unlock_irqrestore(&priv->session.lock, flags);
          os_typed_session_finish_close(&priv->session);
          continue;
        }

      wres = os_typed_sem_wait_deadline(&priv->bot_sem, handoff_dl,
                                        OS_DOMAIN_USB);

      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->bot_waiters > 0u)
        {
          port->bot_waiters--;
        }
      if (wres.code != OS_OK)
        {
          bool ok_to_retry = port->registered && !port->resetting &&
                             !priv->session.open && !priv->session.closing &&
                             msc_is_ready_to_open_locked(port);
          bool unavailable = !port->registered || port->resetting;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          if (unavailable)
            {
              return usb_msc_res(OS_UNAVAILABLE);
            }
          if (!ok_to_retry)
            {
              return usb_msc_res(OS_BUSY);
            }
          continue;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }
}

os_result os_usb_msc_open_device(const struct os_device_desc *dev,
                                 os_usb_msc *out)
{
  struct os_usb_msc_port *port;

  if (out != NULL)
    {
      *out = OS_USB_MSC_INVALID;
    }
  if (up_interrupt_context())
    {
      return usb_msc_res(OS_INVALID_CONTEXT);
    }
  if (dev == NULL || out == NULL)
    {
      return usb_msc_res(OS_INVALID_ARGUMENT);
    }
  if (dev->family != OS_FAMILY_USB_MSC)
    {
      return usb_msc_res(OS_TYPE_MISMATCH);
    }
  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return usb_msc_res(OS_UNAVAILABLE);
    }

  port = msc_port_from_device(dev);
  if (!is_msc_port_ready(port))
    {
      return usb_msc_res(OS_UNAVAILABLE);
    }

  return msc_open_port(port, out);
}

os_result os_usb_msc_open(const os_usb_msc_alias *alias, os_usb_msc *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_USB_MSC_INVALID;
    }
  if (up_interrupt_context())
    {
      return usb_msc_res(OS_INVALID_CONTEXT);
    }
  if (alias == NULL || alias->name == NULL || alias->name[0] == '\0' ||
      out == NULL)
    {
      return usb_msc_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_USB_MSC, &dev);
  if (res.code != OS_OK)
    {
      return usb_msc_norm_res(res);
    }

  return os_usb_msc_open_device(dev, out);
}

os_result os_usb_msc_open_path(const char *path, os_usb_msc *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_USB_MSC_INVALID;
    }
  if (up_interrupt_context())
    {
      return usb_msc_res(OS_INVALID_CONTEXT);
    }
  if (path == NULL || out == NULL)
    {
      return usb_msc_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_USB_MSC, &dev);
  if (res.code != OS_OK)
    {
      return usb_msc_norm_res(res);
    }

  return os_usb_msc_open_device(dev, out);
}

os_result os_usb_msc_close(os_usb_msc msc, os_deadline deadline)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  struct os_usb_msc_port *port;
  usb_msc_sync_priv *priv;
  uint32_t wake_bot;
  uint32_t wake_ev;
  os_result svc_res;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return usb_msc_res(OS_INVALID_CONTEXT);
    }
  if (!os_handle_unpack(msc.v, &slot, &gen))
    {
      return usb_msc_res(OS_NOT_FOUND);
    }

  port = find_msc_port_by_slot(slot);
  if (!is_msc_port_ready(port))
    {
      return usb_msc_res(OS_NOT_FOUND);
    }

  priv = msc_priv(port);

  svc_res = os_typed_session_begin_close(&priv->session, msc.v, OS_DOMAIN_USB);
  if (svc_res.code != OS_OK)
    {
      return svc_res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  wake_bot = port->bot_waiters;
  wake_ev = port->event_waiters;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  /* Wake blocked poll_step & wait_event -> OS_CANCELLED */
  post_sem_n(&priv->bot_sem, wake_bot);
  post_sem_n(&priv->event_wait_sem, wake_ev);

  /* Stop managed service if running */
  svc_res = msc_service_stop_port(port, deadline);
  if (svc_res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      if (!port->resetting)
        {
          os_typed_session_cancel_close_locked(&priv->session);
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return svc_res;
    }

  /* Pattern A: one quiesce drains both active task ops and listener callbacks */
  svc_res = os_typed_session_wait_quiesce(&priv->session, deadline,
                                          OS_DOMAIN_USB);
  if (svc_res.code != OS_OK)
    {
      return svc_res;
    }

  /* Flush & release any attached os_block media */
  if (os_typed_pi_lock_acquire(&priv->media_lock,
                               OS_DEADLINE_INFINITE,
                               OS_DOMAIN_USB).code == OS_OK)
    {
      (void)msc_detach_media_locked(port, deadline, false);
      os_typed_pi_lock_release(&priv->media_lock);
    }

  {
    bool flush_idle_cbw = false;
    bool need_reset_recovery = false;
    uint32_t cbw_len = 0u;
    uint8_t cbw_copy[OS_USB_MSC_CBW_LEN];
    uint16_t active_mps = 0u;
    uint32_t conn_gen = 0u;
    uint32_t wake_bot_done = 0u;

    flags = spin_lock_irqsave(&priv->session.lock);
    if (port->configured && !port->resetting)
      {
        conn_gen = port->conn_gen;
        if (port->cbw_ready)
          {
            cbw_len = port->cbw_rx_len;
            if (cbw_len == OS_USB_MSC_CBW_LEN)
              {
                memcpy(cbw_copy, port->cbw_raw, OS_USB_MSC_CBW_LEN);
              }
            port->cbw_ready = false;
            port->cbw_rx_len = 0u;
            active_mps = port->active_mps;
            port->idle_cbw_running++;
            flush_idle_cbw = true;
          }
        else if (port->bot_stage == MSC_BOT_CBW_READY ||
                 port->bot_stage == MSC_BOT_DATA_IN ||
                 port->bot_stage == MSC_BOT_DATA_OUT ||
                 port->bot_stage == MSC_BOT_SEND_CSW)
          {
            need_reset_recovery = true;
          }
      }
    spin_unlock_irqrestore(&priv->session.lock, flags);

    if (flush_idle_cbw)
      {
        msc_idle_handle_cbw(port, cbw_len, cbw_copy, active_mps, conn_gen);

        flags = spin_lock_irqsave(&priv->session.lock);
        if (port->idle_cbw_running > 0u)
          {
            port->idle_cbw_running--;
          }
        spin_unlock_irqrestore(&priv->session.lock, flags);
      }
    else if (need_reset_recovery)
      {
        msc_enter_need_reset(port, true, conn_gen, true);
      }

    flags = spin_lock_irqsave(&priv->session.lock);
    port->listener = NULL;
    port->listener_mask = 0u;
    port->pending_events = 0u;
    spin_unlock_irqrestore(&priv->session.lock, flags);

    os_typed_session_finish_close(&priv->session);

    flags = spin_lock_irqsave(&priv->session.lock);
    if (port->idle_cbw_running == 0u)
      {
        wake_bot_done = port->bot_waiters;
      }
    spin_unlock_irqrestore(&priv->session.lock, flags);

    post_sem_n(&priv->bot_sem, wake_bot_done);
  }

  return OS_RESULT_OK;
}

static os_result msc_attach_media_common(os_usb_msc msc,
                                         const os_block_alias *block_alias,
                                         const char *block_path,
                                         bool read_only)
{
  struct os_usb_msc_port *port = NULL;
  usb_msc_sync_priv *priv;
  const os_device_desc *block_dev = NULL;
  os_block blk = OS_BLOCK_INVALID;
  os_block_info binfo;
  bool is_alias = (block_alias != NULL);
  bool effective_ro;
  os_result res;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return usb_msc_res(OS_INVALID_CONTEXT);
    }

  if (is_alias)
    {
      if (block_alias->name == NULL || block_alias->name[0] == '\0')
        {
          return usb_msc_res(OS_INVALID_ARGUMENT);
        }
    }
  else
    {
      if (block_path == NULL || block_path[0] == '\0')
        {
          return usb_msc_res(OS_INVALID_ARGUMENT);
        }
    }

  res = msc_acquire_op(msc, false, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = msc_priv(port);
  res = os_typed_pi_lock_acquire(&priv->media_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      msc_release_op(port);
      return usb_msc_norm_res(res);
    }

  if (port->media_removed_pending)
    {
      msc_handle_media_lost_locked(port);
    }

  if (port->media_attached)
    {
      os_typed_pi_lock_release(&priv->media_lock);
      msc_release_op(port);
      return usb_msc_res(OS_BUSY);
    }

  /* Resolve the block device descriptor once; watch and open use it directly */
  if (is_alias)
    {
      res = os_platform_resolve_alias(block_alias->name,
                                      block_alias->optional,
                                      OS_FAMILY_BLOCK,
                                      &block_dev);
    }
  else
    {
      res = os_platform_resolve_path(block_path, OS_FAMILY_BLOCK, &block_dev);
    }
  if (res.code != OS_OK)
    {
      os_typed_pi_lock_release(&priv->media_lock);
      msc_release_op(port);
      return os_typed_res(res.code, OS_DOMAIN_STORAGE, 0u, 0u);
    }

  /* Watch physical removal BEFORE opening block device to close hot-pull race */
  flags = spin_lock_irqsave(&priv->session.lock);
  port->media_removed_pending = false;
  priv->media_attaching = true;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  memset(&priv->block_listener, 0, sizeof(priv->block_listener));
  priv->block_listener.on_event = msc_block_on_event;
  res = os_block_watch_media_device(block_dev,
                                    &priv->block_listener,
                                    OS_BLOCK_EV_MEDIA_REMOVED);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      priv->media_attaching = false;
      port->media_removed_pending = false;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->media_lock);
      msc_release_op(port);
      return res;
    }

  port->block_watch_dev = block_dev;

  res = os_block_open_device(block_dev, &blk);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      priv->media_attaching = false;
      port->media_removed_pending = false;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      msc_unwatch_block_locked(port);
      os_typed_pi_lock_release(&priv->media_lock);
      msc_release_op(port);
      return res;
    }

  memset(&binfo, 0, sizeof(binfo));
  res = os_block_get_info(blk, &binfo);
  if (res.code != OS_OK ||
      binfo.sector_bytes != OS_USB_MSC_SECTOR_BYTES ||
      binfo.sector_count == 0u ||
      port->config.io_buf_bytes < binfo.sector_bytes)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      priv->media_attaching = false;
      port->media_removed_pending = false;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      (void)os_block_close(blk, OS_DEADLINE_MS(200u));
      msc_unwatch_block_locked(port);
      os_typed_pi_lock_release(&priv->media_lock);
      msc_release_op(port);
      return res.code != OS_OK ? res : usb_msc_res(OS_UNSUPPORTED);
    }

  effective_ro = read_only || ((binfo.flags & OS_BLOCK_FLAG_READ_ONLY) != 0u);

  flags = spin_lock_irqsave(&priv->session.lock);
  if (port->media_removed_pending)
    {
      priv->media_attaching = false;
      port->media_removed_pending = false;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      (void)os_block_close(blk, OS_DEADLINE_MS(200u));
      msc_unwatch_block_locked(port);
      os_typed_pi_lock_release(&priv->media_lock);
      msc_release_op(port);
      return usb_msc_res(OS_NO_MEDIA);
    }
  priv->media_attaching = false;
  port->blk = blk;
  port->media_attached = true;
  port->media_read_only = effective_ro;
  port->host_ejected = false;
  port->media_removed_pending = false;
  port->ua_pending = true; /* Trigger Unit Attention 06/28/00 on next TUR/IO */
  port->sector_count = binfo.sector_count;
  port->sector_bytes = binfo.sector_bytes;
  port->sense_key = OS_USB_SCSI_SENSE_NO_SENSE;
  port->sense_asc = 0u;
  port->sense_ascq = 0u;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_pi_lock_release(&priv->media_lock);

  msc_emit_event(port, OS_USB_MSC_EV_ATTACHED);
  msc_release_op(port);
  return OS_RESULT_OK;
}

os_result os_usb_msc_attach_media(os_usb_msc msc,
                                  const os_block_alias *block_alias,
                                  bool read_only)
{
  return msc_attach_media_common(msc, block_alias, NULL, read_only);
}

os_result os_usb_msc_attach_media_path(os_usb_msc msc,
                                       const char *block_path,
                                       bool read_only)
{
  return msc_attach_media_common(msc, NULL, block_path, read_only);
}

os_result os_usb_msc_detach_media(os_usb_msc msc, os_deadline deadline)
{
  struct os_usb_msc_port *port = NULL;
  usb_msc_sync_priv *priv;
  os_result res;

  if (up_interrupt_context())
    {
      return usb_msc_res(OS_INVALID_CONTEXT);
    }

  res = msc_acquire_op(msc, false, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = msc_priv(port);
  res = os_typed_pi_lock_acquire(&priv->media_lock, deadline, OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      msc_release_op(port);
      return res.code == OS_BUSY ? usb_msc_res(OS_TIMEOUT)
                                 : usb_msc_norm_res(res);
    }

  res = msc_detach_media_locked(port, deadline, true);

  os_typed_pi_lock_release(&priv->media_lock);
  msc_release_op(port);
  return res;
}

os_result os_usb_msc_poll_step(os_usb_msc msc, os_deadline deadline)
{
  struct os_usb_msc_port *port = NULL;
  usb_msc_sync_priv *priv;
  uint32_t start_abort = 0u;
  os_result res;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return usb_msc_res(OS_INVALID_CONTEXT);
    }

  res = msc_acquire_op(msc, false, &port, &start_abort);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = msc_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (port->service_running || port->poll_in_progress)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      msc_release_op(port);
      return usb_msc_res(OS_BUSY);
    }
  port->poll_in_progress = true;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = msc_poll_step_port(port, start_abort, deadline, false);

  flags = spin_lock_irqsave(&priv->session.lock);
  port->poll_in_progress = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  msc_release_op(port);
  return res;
}

os_result os_usb_msc_abort(os_usb_msc msc)
{
  struct os_usb_msc_port *port = NULL;
  usb_msc_sync_priv *priv;
  uint32_t wake_bot;
  uint32_t wake_ev;
  os_result res;
  irqstate_t flags;

  res = msc_acquire_op(msc, true, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = msc_priv(port);
  res = os_typed_session_abort(&priv->session, msc.v, OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      msc_release_op(port);
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  wake_bot = port->bot_waiters;
  wake_ev = port->event_waiters;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  /* Wake BOTH blocked poll_step() AND os_usb_msc_wait_event() -> OS_CANCELLED */
  post_sem_n(&priv->bot_sem, wake_bot);
  post_sem_n(&priv->event_wait_sem, wake_ev);

  msc_release_op(port);
  return OS_RESULT_OK;
}

os_result os_usb_msc_service_start(os_usb_msc msc,
                                   const os_usb_msc_service_config *cfg)
{
  struct os_usb_msc_port *port = NULL;
  usb_msc_sync_priv *priv;
  int prio = OS_USB_MSC_DEFAULT_SVC_PRIO;
  uint32_t stack_bytes = OS_USB_MSC_DEFAULT_SVC_STACK;
  os_result res;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return usb_msc_res(OS_INVALID_CONTEXT);
    }

  if (cfg != NULL)
    {
      if (cfg->priority > 0)
        {
          prio = cfg->priority;
        }
      if (cfg->stack_bytes > 0u)
        {
          stack_bytes = cfg->stack_bytes;
        }
    }
  (void)prio;
  (void)stack_bytes;

  res = msc_acquire_op(msc, false, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = msc_priv(port);
  res = os_typed_pi_lock_acquire(&priv->svc_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      msc_release_op(port);
      return usb_msc_norm_res(res);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (port->service_running || port->poll_in_progress)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      os_typed_pi_lock_release(&priv->svc_lock);
      msc_release_op(port);
      return usb_msc_res(OS_BUSY);
    }
  port->service_running = true;
  port->service_stop_req = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_sem_drain(&priv->svc_stopped_sem);

#ifdef __NuttX__
  {
    char ptr_str[24];
    FAR char *argv[2];
    pid_t tid;

    snprintf(ptr_str, sizeof(ptr_str), "%lx",
             (unsigned long)(uintptr_t)port);
    argv[0] = ptr_str;
    argv[1] = NULL;

    tid = kthread_create("usb_msc", prio, (int)stack_bytes,
                         msc_service_kthread, argv);
    if (tid < 0)
      {
        flags = spin_lock_irqsave(&priv->session.lock);
        port->service_running = false;
        spin_unlock_irqrestore(&priv->session.lock, flags);
        os_typed_pi_lock_release(&priv->svc_lock);
        msc_release_op(port);
        return usb_msc_res(OS_NO_MEMORY);
      }
    priv->svc_tid = tid;
  }
#elif defined(_WIN32)
  {
    HANDLE th = CreateThread(NULL, 0, msc_service_win32_thread,
                             (LPVOID)port, 0, NULL);
    if (th == NULL)
      {
        flags = spin_lock_irqsave(&priv->session.lock);
        port->service_running = false;
        spin_unlock_irqrestore(&priv->session.lock, flags);
        os_typed_pi_lock_release(&priv->svc_lock);
        msc_release_op(port);
        return usb_msc_res(OS_NO_MEMORY);
      }
    priv->svc_thread = th;
  }
#else
  {
    if (pthread_create(&priv->svc_thread, NULL, msc_service_pthread,
                       (void *)port) != 0)
      {
        flags = spin_lock_irqsave(&priv->session.lock);
        port->service_running = false;
        spin_unlock_irqrestore(&priv->session.lock, flags);
        os_typed_pi_lock_release(&priv->svc_lock);
        msc_release_op(port);
        return usb_msc_res(OS_NO_MEMORY);
      }
    priv->svc_thread_valid = true;
  }
#endif

  os_typed_pi_lock_release(&priv->svc_lock);
  msc_release_op(port);
  return OS_RESULT_OK;
}

os_result os_usb_msc_service_stop(os_usb_msc msc, os_deadline deadline)
{
  struct os_usb_msc_port *port = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return usb_msc_res(OS_INVALID_CONTEXT);
    }

  res = msc_acquire_op(msc, false, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = msc_service_stop_port(port, deadline);
  msc_release_op(port);
  return res;
}

os_result os_usb_msc_get_info(os_usb_msc msc, os_usb_msc_info *out)
{
  struct os_usb_msc_port *port = NULL;
  usb_msc_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  if (out == NULL)
    {
      return usb_msc_res(OS_INVALID_ARGUMENT);
    }

  res = msc_acquire_op(msc, true, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = msc_priv(port);
  memset(out, 0, sizeof(*out));
  flags = spin_lock_irqsave(&priv->session.lock);
  out->io_buf_bytes = port->config.io_buf_bytes;
  out->bot_buf_bytes = port->config.cbw_csw_bytes;
  out->max_packet_size = port->config.hs_mps > port->config.fs_mps
                           ? port->config.hs_mps
                           : port->config.fs_mps;
  out->interface_number = port->config.first_interface;
  out->in_ep = os_usb_ep_addr_in(port->config.ep_bulk_in);
  out->out_ep = os_usb_ep_addr_out(port->config.ep_bulk_out);
  out->lun_count = 1u;
  msc_copy_cstr(out->vendor, sizeof(out->vendor), port->config.vendor_str);
  msc_copy_cstr(out->product, sizeof(out->product), port->config.product_str);
  msc_copy_cstr(out->revision, sizeof(out->revision),
                port->config.revision_str);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  msc_release_op(port);
  return OS_RESULT_OK;
}

os_result os_usb_msc_get_state(os_usb_msc msc, os_usb_msc_state *out)
{
  struct os_usb_msc_port *port = NULL;
  usb_msc_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  if (out == NULL)
    {
      return usb_msc_res(OS_INVALID_ARGUMENT);
    }

  res = msc_acquire_op(msc, true, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = msc_priv(port);
  flags = spin_lock_irqsave(&priv->session.lock);
  out->configured      = port->configured;
  out->media_attached  = port->media_attached;
  out->read_only       = port->media_read_only;
  out->host_ejected    = port->host_ejected;
  out->service_running = port->service_running;
  out->active_mps      = port->active_mps;
  out->sector_count    = port->sector_count;
  out->sector_bytes    = port->sector_bytes;
  out->read_sectors    = port->read_sectors;
  out->write_sectors   = port->write_sectors;
  out->cmd_count       = port->cmd_count;
  out->error_count     = port->error_count;
  out->reset_count     = port->reset_count;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  msc_release_op(port);
  return OS_RESULT_OK;
}

os_result os_usb_msc_set_listener(os_usb_msc msc,
                                  os_usb_msc_listener *listener,
                                  uint32_t event_mask)
{
  struct os_usb_msc_port *port = NULL;
  usb_msc_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return usb_msc_res(OS_INVALID_CONTEXT);
    }
  if ((event_mask & ~(uint32_t)OS_USB_MSC_EV_ALL) != 0u)
    {
      return usb_msc_res(OS_INVALID_ARGUMENT);
    }
  if (listener != NULL && listener->on_event == NULL)
    {
      return usb_msc_res(OS_INVALID_ARGUMENT);
    }

  res = msc_acquire_op(msc, false, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = msc_priv(port);
  if (!os_typed_listener_slot_begin_update(&priv->listener_slot,
                                           &priv->session.lock,
                                           &priv->session.closing,
                                           &port->resetting,
                                           &flags))
    {
      msc_release_op(port);
      return usb_msc_res(OS_CANCELLED);
    }

  port->listener = NULL;
  port->listener_mask = 0u;

  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->session.lock,
                                      &flags);

  if (!priv->session.closing && !port->resetting)
    {
      port->listener = listener;
      port->listener_mask = listener != NULL ? event_mask : 0u;
      res = OS_RESULT_OK;
    }
  else
    {
      res = usb_msc_res(OS_CANCELLED);
    }

  os_typed_listener_slot_end_update(&priv->listener_slot,
                                    &priv->session.lock,
                                    flags);

  msc_release_op(port);
  return res;
}

os_result os_usb_msc_wait_event(os_usb_msc msc,
                                uint32_t event_mask,
                                os_deadline deadline,
                                uint32_t *out_events)
{
  struct os_usb_msc_port *port = NULL;
  usb_msc_sync_priv *priv;
  uint32_t start_abort = 0u;
  os_result res;
  irqstate_t flags;

  if (out_events != NULL)
    {
      *out_events = 0u;
    }
  if (up_interrupt_context())
    {
      return usb_msc_res(OS_INVALID_CONTEXT);
    }
  if (event_mask == 0u ||
      (event_mask & ~(uint32_t)OS_USB_MSC_EV_ALL) != 0u ||
      out_events == NULL)
    {
      return usb_msc_res(OS_INVALID_ARGUMENT);
    }

  res = msc_acquire_op(msc, false, &port, &start_abort);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = msc_priv(port);

  for (;;)
    {
      uint32_t hit;
      os_result wres;

      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->resetting ||
          os_typed_session_is_aborted_locked(&priv->session, start_abort))
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          msc_release_op(port);
          return usb_msc_res(OS_CANCELLED);
        }

      hit = port->pending_events & event_mask;
      if (hit != 0u)
        {
          port->pending_events &= ~hit;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          *out_events = hit;
          msc_release_op(port);
          return OS_RESULT_OK;
        }

      port->event_waiters++;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      wres = os_typed_sem_wait_deadline(&priv->event_wait_sem, deadline,
                                        OS_DOMAIN_USB);

      flags = spin_lock_irqsave(&priv->session.lock);
      if (port->event_waiters > 0u)
        {
          port->event_waiters--;
        }
      if (wres.code != OS_OK)
        {
          bool canc = port->resetting ||
                      os_typed_session_is_aborted_locked(&priv->session,
                                                         start_abort);
          hit = port->pending_events & event_mask;
          if (!canc && hit != 0u)
            {
              port->pending_events &= ~hit;
              spin_unlock_irqrestore(&priv->session.lock, flags);
              *out_events = hit;
              msc_release_op(port);
              return OS_RESULT_OK;
            }
          spin_unlock_irqrestore(&priv->session.lock, flags);
          msc_release_op(port);
          return canc ? usb_msc_res(OS_CANCELLED) : wres;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }
}
