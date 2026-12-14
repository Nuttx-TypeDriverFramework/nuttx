#include <nuttx/config.h>

#include <drivers/typed/usb/usb_ep_halt_internal.h>
#include <drivers/typed/usb/usb_msc_internal.h>

#include <string.h>

typedef enum msc_ctrl_scsi_result
{
  MSC_CTRL_SCSI_NOT_HANDLED = 0u,
  MSC_CTRL_SCSI_DATA_IN     = 1u,
  MSC_CTRL_SCSI_FAILED      = 2u
} msc_ctrl_scsi_result;

typedef struct msc_rw10_plan
{
  os_block blk;
  uint32_t start_lba;
  uint32_t blocks;
  uint32_t sec_bytes;
  uint32_t total_secs;
  uint32_t half_secs;
  bool     use_pingpong;
} msc_rw10_plan;

static void msc_copy_padded_ascii(uint8_t *dst, size_t dst_len, const char *src)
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

static uint8_t msc_opcode_min_cb_len(uint8_t opcode)
{
  switch (opcode)
    {
      case OS_USB_SCSI_INQUIRY:
      case OS_USB_SCSI_REQUEST_SENSE:
      case OS_USB_SCSI_MODE_SENSE_6:
      case OS_USB_SCSI_PREVENT_ALLOW_REMOVAL:
      case OS_USB_SCSI_START_STOP_UNIT:
      case OS_USB_SCSI_TEST_UNIT_READY:
        return 6u;

      case OS_USB_SCSI_READ_FORMAT_CAPACITIES:
      case OS_USB_SCSI_MODE_SENSE_10:
      case OS_USB_SCSI_READ_CAPACITY_10:
      case OS_USB_SCSI_READ_10:
      case OS_USB_SCSI_WRITE_10:
      case OS_USB_SCSI_VERIFY_10:
      case OS_USB_SCSI_SYNCHRONIZE_CACHE_10:
        return 10u;

      case OS_USB_SCSI_REPORT_LUNS:
        return 12u;

      default:
        return 0u;
    }
}

static bool msc_rw10_range_valid(uint32_t start_lba,
                                 uint32_t blocks,
                                 uint64_t cap_sectors)
{
  return (uint64_t)start_lba < cap_sectors &&
         (uint64_t)blocks <= (cap_sectors - (uint64_t)start_lba);
}

static void msc_set_sense_checked(struct os_usb_msc_port *port,
                                  bool check_gen,
                                  uint32_t conn_gen,
                                  uint8_t sk,
                                  uint8_t asc,
                                  uint8_t ascq)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);

  if (!check_gen || msc_is_conn_live_locked(port, conn_gen))
    {
      port->sense_key = sk;
      port->sense_asc = asc;
      port->sense_ascq = ascq;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
}

static void msc_set_sense(struct os_usb_msc_port *port,
                          uint8_t sk,
                          uint8_t asc,
                          uint8_t ascq)
{
  msc_set_sense_checked(port, false, 0u, sk, asc, ascq);
}

static os_result msc_fail_nodata(struct os_usb_msc_port *port,
                                 const msc_cbw_info *info,
                                 uint8_t sk,
                                 uint8_t asc,
                                 uint8_t ascq,
                                 const msc_xfer_ctx *ctx)
{
  msc_set_sense(port, sk, asc, ascq);
  return msc_complete_nodata(port, info, OS_USB_MSC_CSW_STATUS_FAILED, ctx);
}

static void msc_idle_fail_nodata(struct os_usb_msc_port *port,
                                 const msc_cbw_info *info,
                                 uint32_t conn_gen,
                                 uint8_t sk,
                                 uint8_t asc,
                                 uint8_t ascq)
{
  msc_set_sense_checked(port, true, conn_gen, sk, asc, ascq);
  msc_idle_complete_nodata(port, info, OS_USB_MSC_CSW_STATUS_FAILED, conn_gen);
}

static bool msc_check_media_ready_locked(struct os_usb_msc_port *port)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  bool attached;
  bool ejected;
  bool ua;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  attached = port->media_attached;
  ejected = port->host_ejected;
  ua = port->ua_pending;
  if (attached && !ejected && ua)
    {
      port->ua_pending = false;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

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

static void msc_handle_block_err_locked(struct os_usb_msc_port *port,
                                        uint16_t err_code,
                                        bool is_write)
{
  if (err_code == OS_NO_MEDIA || err_code == OS_MEDIA_CHANGED)
    {
      msc_handle_media_lost_locked(port);
    }
  else if (is_write && err_code == OS_PERMISSION_DENIED)
    {
      msc_set_sense(port, OS_USB_SCSI_SENSE_DATA_PROTECT,
                    OS_USB_SCSI_ASC_WRITE_PROTECTED, 0u);
    }
  else
    {
      msc_set_sense(port, OS_USB_SCSI_SENSE_MEDIUM_ERROR,
                    is_write ? OS_USB_SCSI_ASC_WRITE_ERROR
                             : OS_USB_SCSI_ASC_UNRECOVERED_READ,
                    0u);
    }
}

/* =========================================================================
 * Control-Plane SCSI Response Builder (Shared by Idle & Open-Session Paths)
 * ========================================================================= */

static msc_ctrl_scsi_result msc_build_ctrl_scsi_resp(
  struct os_usb_msc_port *port,
  const msc_cbw_info *cbw,
  bool check_gen,
  uint32_t conn_gen,
  uint8_t resp[MSC_SCSI_MAX_CTRL_RESP_LEN],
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

          memset(resp, 0, MSC_SCSI_INQUIRY_LEN);
          resp[0] = 0x00u; /* Direct-access block device */
          resp[1] = 0x80u; /* RMB = 1 (Removable media) */
          resp[2] = 0x04u; /* SPC-2 */
          resp[3] = 0x02u; /* Response data format = 2 */
          resp[4] = (uint8_t)(MSC_SCSI_INQUIRY_LEN - 5u);
          msc_copy_padded_ascii(&resp[8], 8u, port->config.vendor_str);
          msc_copy_padded_ascii(&resp[16], 16u, port->config.product_str);
          msc_copy_padded_ascii(&resp[32], 4u, port->config.revision_str);
          *out_len = alloc_len < MSC_SCSI_INQUIRY_LEN ? alloc_len
                                                      : MSC_SCSI_INQUIRY_LEN;
          return MSC_CTRL_SCSI_DATA_IN;
        }

      case OS_USB_SCSI_REQUEST_SENSE:
        {
          uint32_t alloc_len = (uint32_t)cdb[4];
          uint8_t sk = OS_USB_SCSI_SENSE_NO_SENSE;
          uint8_t asc = 0u;
          uint8_t ascq = 0u;

          flags = spin_lock_irqsave(&priv->sync.session.lock);
          if (!check_gen || msc_is_conn_live_locked(port, conn_gen))
            {
              sk = port->sense_key;
              asc = port->sense_asc;
              ascq = port->sense_ascq;
              port->sense_key = OS_USB_SCSI_SENSE_NO_SENSE;
              port->sense_asc = 0u;
              port->sense_ascq = 0u;
            }
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);

          memset(resp, 0, MSC_SCSI_SENSE_LEN);
          resp[0] = 0x70u; /* Current errors, Fixed Format */
          resp[2] = (uint8_t)(sk & 0x0Fu);
          resp[7] = 10u;   /* Additional sense length */
          resp[12] = asc;
          resp[13] = ascq;
          *out_len = alloc_len < MSC_SCSI_SENSE_LEN ? alloc_len
                                                    : MSC_SCSI_SENSE_LEN;
          return MSC_CTRL_SCSI_DATA_IN;
        }

      case OS_USB_SCSI_READ_FORMAT_CAPACITIES:
        {
          uint32_t alloc_len = (uint32_t)os_usb_get_be16(&cdb[7]);
          bool ready;
          uint64_t sectors;
          uint32_t sec_bytes;
          uint32_t cap_blocks;

          flags = spin_lock_irqsave(&priv->sync.session.lock);
          ready = port->media_attached && !port->host_ejected;
          sectors = port->sector_count;
          sec_bytes = port->sector_bytes != 0u ? port->sector_bytes
                                               : OS_USB_MSC_SECTOR_BYTES;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);

          cap_blocks = !ready ? 0u
                              : (sectors > UINT32_MAX ? UINT32_MAX
                                                      : (uint32_t)sectors);
          memset(resp, 0, MSC_SCSI_FMT_CAP_LEN);
          resp[3] = 8u; /* Capacity list length */
          os_usb_put_be32(&resp[4], cap_blocks);
          resp[8] = ready ? 0x02u : 0x03u; /* Formatted vs No Media */
          resp[9] = (uint8_t)((sec_bytes >> 16) & 0xFFu);
          resp[10] = (uint8_t)((sec_bytes >> 8) & 0xFFu);
          resp[11] = (uint8_t)(sec_bytes & 0xFFu);
          *out_len = alloc_len < MSC_SCSI_FMT_CAP_LEN ? alloc_len
                                                      : MSC_SCSI_FMT_CAP_LEN;
          return MSC_CTRL_SCSI_DATA_IN;
        }

      case OS_USB_SCSI_MODE_SENSE_6:
        {
          uint32_t alloc_len = (uint32_t)cdb[4];
          bool ro;

          flags = spin_lock_irqsave(&priv->sync.session.lock);
          ro = port->media_read_only;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);

          resp[0] = 3u;
          resp[1] = 0u;
          resp[2] = ro ? 0x80u : 0x00u; /* WP bit */
          resp[3] = 0u;
          *out_len = alloc_len < MSC_SCSI_MODE6_LEN ? alloc_len
                                                    : MSC_SCSI_MODE6_LEN;
          return MSC_CTRL_SCSI_DATA_IN;
        }

      case OS_USB_SCSI_MODE_SENSE_10:
        {
          uint32_t alloc_len = (uint32_t)os_usb_get_be16(&cdb[7]);
          bool ro;

          flags = spin_lock_irqsave(&priv->sync.session.lock);
          ro = port->media_read_only;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);

          memset(resp, 0, MSC_SCSI_MODE10_LEN);
          os_usb_put_be16(&resp[0], 6u);
          resp[3] = ro ? 0x80u : 0x00u; /* WP bit */
          *out_len = alloc_len < MSC_SCSI_MODE10_LEN ? alloc_len
                                                     : MSC_SCSI_MODE10_LEN;
          return MSC_CTRL_SCSI_DATA_IN;
        }

      case OS_USB_SCSI_REPORT_LUNS:
        {
          uint32_t alloc_len = os_usb_get_be32(&cdb[6]);

          memset(resp, 0, MSC_SCSI_REPORT_LUNS_LEN);
          os_usb_put_be32(&resp[0], 8u); /* Single LUN (LUN 0) */
          *out_len = alloc_len < MSC_SCSI_REPORT_LUNS_LEN
                       ? alloc_len
                       : MSC_SCSI_REPORT_LUNS_LEN;
          return MSC_CTRL_SCSI_DATA_IN;
        }

      default:
        return MSC_CTRL_SCSI_NOT_HANDLED;
    }
}

/* =========================================================================
 * Idle Empty-Slot CBW Responder (When No Application Holds an Open Handle)
 * ========================================================================= */

noinline_function static bool msc_handle_ctrl_scsi_idle(
  struct os_usb_msc_port *port,
  const msc_cbw_info *info,
  uint16_t active_mps,
  uint32_t conn_gen)
{
  uint8_t resp[MSC_SCSI_MAX_CTRL_RESP_LEN];
  uint32_t resp_len = 0u;
  msc_ctrl_scsi_result ctrl_res;

  ctrl_res = msc_build_ctrl_scsi_resp(port, info, true, conn_gen,
                                      resp, &resp_len);
  if (ctrl_res == MSC_CTRL_SCSI_DATA_IN)
    {
      msc_idle_send_data_in(port, info, resp, resp_len, active_mps, conn_gen);
      return true;
    }
  if (ctrl_res == MSC_CTRL_SCSI_FAILED)
    {
      msc_idle_complete_nodata(port, info, OS_USB_MSC_CSW_STATUS_FAILED,
                               conn_gen);
      return true;
    }

  return false;
}

noinline_function static bool msc_handle_ctrl_scsi_active(
  struct os_usb_msc_port *port,
  const msc_cbw_info *info,
  const msc_xfer_ctx *ctx,
  os_result *out_res)
{
  uint8_t resp[MSC_SCSI_MAX_CTRL_RESP_LEN];
  uint32_t resp_len = 0u;
  msc_ctrl_scsi_result ctrl_res;

  ctrl_res = msc_build_ctrl_scsi_resp(port, info, false, ctx->conn_gen,
                                      resp, &resp_len);
  if (ctrl_res == MSC_CTRL_SCSI_DATA_IN)
    {
      *out_res = msc_complete_small_in(port, info, resp, resp_len, ctx);
      return true;
    }
  if (ctrl_res == MSC_CTRL_SCSI_FAILED)
    {
      *out_res = msc_complete_nodata(port, info, OS_USB_MSC_CSW_STATUS_FAILED,
                                     ctx);
      return true;
    }

  return false;
}

void msc_idle_handle_cbw(struct os_usb_msc_port *port,
                         uint32_t rx_len,
                         const uint8_t cbw[OS_USB_MSC_CBW_LEN],
                         uint16_t active_mps,
                         uint32_t conn_gen)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  msc_cbw_info info;
  uint8_t min_cb_len;
  irqstate_t flags;

  if (!msc_parse_cbw(rx_len, cbw, &info))
    {
      msc_enter_need_reset(port, true, conn_gen, false);
      return;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!msc_is_conn_live_locked(port, conn_gen))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return;
    }
  port->cmd_count++;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  min_cb_len = msc_opcode_min_cb_len(info.opcode);
  if (min_cb_len != 0u && info.cb_len < min_cb_len)
    {
      msc_idle_fail_nodata(port, &info, conn_gen,
                           OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                           OS_USB_SCSI_ASC_INVALID_FIELD_IN_CDB, 0u);
      return;
    }

  if (msc_handle_ctrl_scsi_idle(port, &info, active_mps, conn_gen))
    {
      return;
    }

  switch (info.opcode)
    {
      case OS_USB_SCSI_PREVENT_ALLOW_REMOVAL:
        {
          uint8_t prevent = info.cdb[4] & 0x03u;

          if ((prevent & 0x02u) != 0u)
            {
              msc_set_sense_checked(port, true, conn_gen,
                                    OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                                    OS_USB_SCSI_ASC_INVALID_FIELD_IN_CDB, 0u);
              msc_idle_complete_nodata(port, &info,
                                       OS_USB_MSC_CSW_STATUS_FAILED, conn_gen);
              return;
            }
          if (prevent == 0x01u)
            {
              msc_set_sense_checked(port, true, conn_gen,
                                    OS_USB_SCSI_SENSE_NOT_READY,
                                    OS_USB_SCSI_ASC_MEDIUM_NOT_PRESENT, 0u);
              msc_idle_complete_nodata(port, &info,
                                       OS_USB_MSC_CSW_STATUS_FAILED, conn_gen);
              return;
            }
          msc_idle_complete_nodata(port, &info, OS_USB_MSC_CSW_STATUS_PASSED,
                                   conn_gen);
          return;
        }

      case OS_USB_SCSI_START_STOP_UNIT:
        msc_idle_complete_nodata(port, &info, OS_USB_MSC_CSW_STATUS_PASSED,
                                 conn_gen);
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
        msc_idle_complete_nodata(port, &info, OS_USB_MSC_CSW_STATUS_FAILED,
                                 conn_gen);
        return;

      default:
        msc_set_sense_checked(port, true, conn_gen,
                              OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                              OS_USB_SCSI_ASC_INVALID_CMD, 0u);
        msc_idle_complete_nodata(port, &info, OS_USB_MSC_CSW_STATUS_FAILED,
                                 conn_gen);
        return;
    }
}

/* =========================================================================
 * READ(10) / WRITE(10) Shared Validation & Ping-Pong Pipelines
 * ========================================================================= */

static bool msc_prepare_rw10_locked(struct os_usb_msc_port *port,
                                    const msc_cbw_info *info,
                                    bool is_write,
                                    const msc_xfer_ctx *ctx,
                                    msc_rw10_plan *plan,
                                    os_result *early_res)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t data_ep = is_write ? os_usb_ep_addr_out(port->config.ep_bulk_out)
                             : os_usb_ep_addr_in(port->config.ep_bulk_in);
  uint8_t wrong_ep = is_write ? os_usb_ep_addr_in(port->config.ep_bulk_in)
                              : os_usb_ep_addr_out(port->config.ep_bulk_out);
  uint64_t cap_sectors;
  uint64_t dev_bytes64;
  bool read_only;
  irqstate_t flags;

  if (!msc_check_media_ready_locked(port))
    {
      *early_res = msc_complete_nodata(port, info,
                                       OS_USB_MSC_CSW_STATUS_FAILED, ctx);
      return false;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  cap_sectors = port->sector_count;
  plan->sec_bytes = port->sector_bytes;
  plan->blk = port->blk;
  read_only = port->media_read_only;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (is_write && read_only)
    {
      msc_set_sense(port, OS_USB_SCSI_SENSE_DATA_PROTECT,
                    OS_USB_SCSI_ASC_WRITE_PROTECTED, 0u);
      *early_res = msc_complete_nodata(port, info,
                                       OS_USB_MSC_CSW_STATUS_FAILED, ctx);
      return false;
    }

  plan->start_lba = os_usb_get_be32(&info->cdb[2]);
  plan->blocks = (uint32_t)os_usb_get_be16(&info->cdb[7]);
  if (!msc_rw10_range_valid(plan->start_lba, plan->blocks, cap_sectors))
    {
      *early_res = msc_fail_nodata(port, info,
                                   OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                                   OS_USB_SCSI_ASC_LBA_OUT_OF_RANGE, 0u, ctx);
      return false;
    }

  if (plan->blocks == 0u)
    {
      *early_res = msc_complete_nodata(port, info,
                                       OS_USB_MSC_CSW_STATUS_PASSED, ctx);
      return false;
    }

  dev_bytes64 = (uint64_t)plan->blocks * (uint64_t)plan->sec_bytes;
  if (dev_bytes64 > UINT32_MAX)
    {
      *early_res = msc_fail_nodata(port, info,
                                   OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                                   OS_USB_SCSI_ASC_LBA_OUT_OF_RANGE, 0u, ctx);
      return false;
    }

  /* Case 2 (Hn < Di) / Case 3 (Hn < Do) */
  if (info->h_len == 0u)
    {
      *early_res = msc_finish_csw(port, info->tag, 0u,
                                  OS_USB_MSC_CSW_STATUS_PHASE_ERROR,
                                  0u, ctx, ctx->deadline);
      return false;
    }

  /* Case 10 (Ho != Di) / Case 8 (Hi != Do) */
  if (info->h_is_in == is_write)
    {
      *early_res = msc_finish_csw(port, info->tag, info->h_len,
                                  OS_USB_MSC_CSW_STATUS_PHASE_ERROR,
                                  wrong_ep, ctx, ctx->deadline);
      return false;
    }

  /* Case 7 (Hi < Di) / Case 13 (Ho < Do) */
  if (info->h_len < (uint32_t)dev_bytes64)
    {
      *early_res = msc_finish_csw(port, info->tag, info->h_len,
                                  OS_USB_MSC_CSW_STATUS_PHASE_ERROR,
                                  data_ep, ctx, ctx->deadline);
      return false;
    }

  plan->total_secs = port->config.io_buf_bytes / plan->sec_bytes;
  if (plan->total_secs == 0u)
    {
      msc_set_sense(port, OS_USB_SCSI_SENSE_HARDWARE_ERROR, 0u, 0u);
      *early_res = msc_finish_csw(port, info->tag, info->h_len,
                                  OS_USB_MSC_CSW_STATUS_FAILED,
                                  data_ep, ctx, ctx->deadline);
      return false;
    }

  plan->half_secs = plan->total_secs / 2u;
  plan->use_pingpong = (plan->total_secs >= 2u) &&
                       (plan->blocks > plan->half_secs) &&
                       (ctx->active_mps > 0u) &&
                       (plan->sec_bytes >= (uint32_t)ctx->active_mps) &&
                       ((plan->sec_bytes % os_typed_dma_align_bytes()) == 0u);
  return true;
}

static os_result msc_read10_single_locked(struct os_usb_msc_port *port,
                                          const msc_cbw_info *info,
                                          const msc_rw10_plan *plan,
                                          const msc_xfer_ctx *ctx,
                                          uint32_t *out_sent,
                                          bool *out_done_csw)
{
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  uint32_t done_secs = 0u;
  uint32_t sent_bytes = 0u;

  *out_done_csw = false;

  while (done_secs < plan->blocks)
    {
      uint32_t rem = plan->blocks - done_secs;
      uint32_t chunk_secs = rem > plan->total_secs ? plan->total_secs : rem;
      uint32_t chunk_bytes = chunk_secs * plan->sec_bytes;
      os_deadline chunk_dl = msc_io_deadline(ctx);
      os_result rres;

      rres = os_block_read(plan->blk,
                           (uint64_t)plan->start_lba + (uint64_t)done_secs,
                           port->config.io_buf, chunk_secs,
                           chunk_dl);
      if (rres.code != OS_OK)
        {
          msc_handle_block_err_locked(port, rres.code, false);
          *out_done_csw = true;
          return msc_finish_csw(port, info->tag, info->h_len - sent_bytes,
                                OS_USB_MSC_CSW_STATUS_FAILED,
                                ep_in, ctx, chunk_dl);
        }

      rres = msc_wait_data_in(port, port->config.io_buf, chunk_bytes,
                              ctx, chunk_dl);
      if (rres.code != OS_OK)
        {
          return rres;
        }

      done_secs += chunk_secs;
      sent_bytes += chunk_bytes;
    }

  *out_sent = sent_bytes;
  return OS_RESULT_OK;
}

noinline_function static os_result msc_read10_pingpong_locked(
  struct os_usb_msc_port *port,
                                            const msc_cbw_info *info,
                                            const msc_rw10_plan *plan,
                                            const msc_xfer_ctx *ctx,
                                            uint32_t *out_sent,
                                            bool *out_done_csw)
{
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  uint8_t *bufs[2];
  uint32_t cur = 0u;
  uint32_t done_secs = 0u;
  uint32_t sent_bytes = 0u;
  uint32_t cur_secs = plan->blocks > plan->half_secs ? plan->half_secs
                                                     : plan->blocks;
  os_deadline chunk_dl = msc_io_deadline(ctx);
  os_result rres;

  bufs[0] = port->config.io_buf;
  bufs[1] = port->config.io_buf + (plan->half_secs * plan->sec_bytes);
  *out_done_csw = false;

  /* Prime pipeline with chunk 0 */
  rres = os_block_read(plan->blk, (uint64_t)plan->start_lba, bufs[0], cur_secs,
                       chunk_dl);
  if (rres.code != OS_OK)
    {
      msc_handle_block_err_locked(port, rres.code, false);
      *out_done_csw = true;
      return msc_finish_csw(port, info->tag, info->h_len,
                            OS_USB_MSC_CSW_STATUS_FAILED,
                            ep_in, ctx, chunk_dl);
    }

  while (done_secs < plan->blocks)
    {
      uint32_t cur_bytes = cur_secs * plan->sec_bytes;
      uint32_t next_done = done_secs + cur_secs;
      uint32_t next_secs = 0u;
      os_result next_rres = OS_RESULT_OK;
      os_result tx_res;

      /* 1) Launch Bulk IN TX of bufs[cur] */
      tx_res = msc_start_data_in(port, bufs[cur], cur_bytes, ctx);
      if (tx_res.code != OS_OK)
        {
          return tx_res;
        }

      /* 2) Overlap next block read into bufs[cur ^ 1] while TX is in flight */
      if (next_done < plan->blocks)
        {
          uint32_t rem = plan->blocks - next_done;
          next_secs = rem > plan->half_secs ? plan->half_secs : rem;
          next_rres = os_block_read(
            plan->blk, (uint64_t)plan->start_lba + (uint64_t)next_done,
            bufs[cur ^ 1u], next_secs,
            msc_io_deadline(ctx));
        }

      /* 3) Complete in-flight Bulk IN transfer first */
      chunk_dl = msc_io_deadline(ctx);
      tx_res = msc_await_data_in(port, ctx, chunk_dl);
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

      /* 4) Surface prefetched read error only after valid chunk TX finishes */
      if (next_secs > 0u && next_rres.code != OS_OK)
        {
          msc_handle_block_err_locked(port, next_rres.code, false);
          *out_done_csw = true;
          return msc_finish_csw(port, info->tag, info->h_len - sent_bytes,
                                OS_USB_MSC_CSW_STATUS_FAILED,
                                ep_in, ctx, chunk_dl);
        }

      cur ^= 1u;
      cur_secs = next_secs;
    }

  *out_sent = sent_bytes;
  return OS_RESULT_OK;
}

noinline_function static os_result msc_exec_read10_locked(
  struct os_usb_msc_port *port,
                                        const msc_cbw_info *info,
                                        const msc_xfer_ctx *ctx)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  msc_rw10_plan plan;
  os_result res = OS_RESULT_OK;
  uint32_t sent_bytes = 0u;
  uint32_t residue;
  uint8_t stall_ep = 0u;
  bool done_csw = false;
  irqstate_t flags;

  if (!msc_prepare_rw10_locked(port, info, false, ctx, &plan, &res))
    {
      return res;
    }

  res = plan.use_pingpong
          ? msc_read10_pingpong_locked(port, info, &plan, ctx,
                                       &sent_bytes, &done_csw)
          : msc_read10_single_locked(port, info, &plan, ctx,
                                     &sent_bytes, &done_csw);
  if (done_csw || res.code != OS_OK)
    {
      return res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->read_sectors += (uint64_t)plan.blocks;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  residue = info->h_len - sent_bytes;
  if (residue > 0u && ctx->active_mps > 0u &&
      (sent_bytes % (uint32_t)ctx->active_mps) == 0u)
    {
      stall_ep = ep_in;
    }

  return msc_finish_csw(port, info->tag, residue,
                        OS_USB_MSC_CSW_STATUS_PASSED,
                        stall_ep, ctx, msc_io_deadline(ctx));
}

static os_result msc_write10_short_pkt_csw(struct os_usb_msc_port *port,
                                           const msc_cbw_info *info,
                                           uint32_t rx_total,
                                           const msc_xfer_ctx *ctx,
                                           os_deadline chunk_dl)
{
  msc_set_sense(port, OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                OS_USB_SCSI_ASC_INVALID_FIELD_IN_CDB, 0u);
  return msc_finish_csw(port, info->tag, info->h_len - rx_total,
                        OS_USB_MSC_CSW_STATUS_PHASE_ERROR,
                        os_usb_ep_addr_out(port->config.ep_bulk_out),
                        ctx, chunk_dl);
}

static uint32_t msc_consume_data_out_locked(struct os_usb_msc_port *port,
                                            uint32_t max_bytes)
{
  uint32_t got = port->data_out_xferred;

  port->data_out_done = false;
  port->data_out_xferred = 0u;
  return got > max_bytes ? max_bytes : got;
}

static os_result msc_write10_drain_tail_locked(struct os_usb_msc_port *port,
                                               const msc_cbw_info *info,
                                               uint32_t rx_total,
                                               uint32_t next_bytes,
                                               uint16_t write_err_code,
                                               const msc_xfer_ctx *ctx,
                                               uint32_t *out_usb_rx_total)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);
  uint32_t usb_rx_total = rx_total;
  bool tail_handled = false;
  bool already_aborted = false;
  bool need_tail_await = false;
  irqstate_t flags;

  if ((uint64_t)rx_total + (uint64_t)next_bytes >= (uint64_t)info->h_len)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (msc_is_conn_live_locked(port, ctx->conn_gen) &&
          !os_typed_session_is_resetting_locked(&priv->sync.session))
        {
          if (port->data_out_done)
            {
              usb_rx_total += msc_consume_data_out_locked(port, next_bytes);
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
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }

  if (need_tail_await)
    {
      uint32_t tail_got = 0u;
      os_result tail_res = msc_await_data_out(
        port, ctx,
        msc_clamp_deadline_ms(msc_io_deadline(ctx),
                              OS_USB_MSC_WRITE_TAIL_GRACE_MS),
        &tail_got);

      if (tail_res.code == OS_OK)
        {
          usb_rx_total += tail_got > next_bytes ? next_bytes : tail_got;
          tail_handled = true;
        }
      else if (tail_res.code == OS_DISCONNECTED ||
               tail_res.code == OS_CANCELLED)
        {
          if (write_err_code == OS_NO_MEDIA ||
              write_err_code == OS_MEDIA_CHANGED)
            {
              msc_handle_media_lost_locked(port);
            }
          return tail_res;
        }
      else
        {
          /* msc_await_data_xfer() already aborted the endpoint on error. */
          already_aborted = true;
        }
    }

  if (!tail_handled && !already_aborted)
    {
      os_usb_dev_port *abort_parent = NULL;
      uint32_t halt_seq = 0u;

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (msc_is_conn_live_locked(port, ctx->conn_gen) &&
          !os_typed_session_is_resetting_locked(&priv->sync.session))
        {
          if (port->data_out_done)
            {
              usb_rx_total += msc_consume_data_out_locked(port, next_bytes);
            }
          else
            {
              abort_parent = port->parent;
              if (abort_parent != NULL)
                {
                  halt_seq = usb_dev_ep_halt_seq_acq(abort_parent, ep_out);
                }
            }
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      if (abort_parent != NULL)
        {
          (void)usb_dev_ep_abort_if_seq(abort_parent, ep_out, ctx->ep_out_gen,
                                        halt_seq);
          flags = spin_lock_irqsave(&priv->sync.session.lock);
          if (msc_is_conn_live_locked(port, ctx->conn_gen))
            {
              port->data_out_done = false;
              port->data_out_xferred = 0u;
            }
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
        }
    }

  *out_usb_rx_total = usb_rx_total;
  return OS_RESULT_OK;
}

static os_result msc_write10_single_locked(struct os_usb_msc_port *port,
                                           const msc_cbw_info *info,
                                           const msc_rw10_plan *plan,
                                           const msc_xfer_ctx *ctx,
                                           uint32_t *out_rx_total,
                                           bool *out_done_csw)
{
  uint8_t ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);
  uint32_t done_secs = 0u;
  uint32_t rx_total = 0u;

  *out_done_csw = false;

  while (done_secs < plan->blocks)
    {
      uint32_t rem = plan->blocks - done_secs;
      uint32_t chunk_secs = rem > plan->total_secs ? plan->total_secs : rem;
      uint32_t chunk_bytes = chunk_secs * plan->sec_bytes;
      os_deadline chunk_dl = msc_io_deadline(ctx);
      bool short_pkt = false;
      os_result wres;

      wres = msc_recv_write_chunk(port, port->config.io_buf, chunk_bytes,
                                  false, ctx, chunk_dl, &rx_total, &short_pkt);
      if (wres.code != OS_OK)
        {
          return wres;
        }
      if (short_pkt)
        {
          *out_done_csw = true;
          return msc_write10_short_pkt_csw(port, info, rx_total, ctx, chunk_dl);
        }

      wres = os_block_write(plan->blk,
                            (uint64_t)plan->start_lba + (uint64_t)done_secs,
                            port->config.io_buf, chunk_secs,
                            chunk_dl);
      if (wres.code != OS_OK)
        {
          uint32_t committed_bytes = done_secs * plan->sec_bytes;
          uint32_t residue = info->h_len > committed_bytes
                               ? (info->h_len - committed_bytes)
                               : 0u;

          msc_handle_block_err_locked(port, wres.code, true);
          *out_done_csw = true;
          return msc_finish_csw(port, info->tag, residue,
                                OS_USB_MSC_CSW_STATUS_FAILED,
                                info->h_len > rx_total ? ep_out : 0u,
                                ctx, chunk_dl);
        }

      done_secs += chunk_secs;
    }

  *out_rx_total = rx_total;
  return OS_RESULT_OK;
}

noinline_function static os_result msc_write10_pingpong_locked(
  struct os_usb_msc_port *port,
                                             const msc_cbw_info *info,
                                             const msc_rw10_plan *plan,
                                             const msc_xfer_ctx *ctx,
                                             uint32_t *out_rx_total,
                                             bool *out_done_csw)
{
  uint8_t ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);
  uint32_t dma_align = os_typed_dma_align_bytes();
  uint32_t mps = (uint32_t)ctx->active_mps;
  uint8_t *bufs[2];
  uint32_t cur = 0u;
  uint32_t done_secs = 0u;
  uint32_t rx_total = 0u;
  uint32_t cur_secs = plan->blocks > plan->half_secs ? plan->half_secs
                                                     : plan->blocks;
  os_deadline chunk_dl = msc_io_deadline(ctx);
  bool short_pkt = false;
  os_result wres;

  bufs[0] = port->config.io_buf;
  bufs[1] = port->config.io_buf + (plan->half_secs * plan->sec_bytes);
  *out_done_csw = false;

  /* Prime pipeline: receive chunk 0 into bufs[0] */
  wres = msc_recv_write_chunk(port, bufs[0], cur_secs * plan->sec_bytes,
                              false, ctx, chunk_dl, &rx_total, &short_pkt);
  if (wres.code != OS_OK)
    {
      return wres;
    }
  if (short_pkt)
    {
      *out_done_csw = true;
      return msc_write10_short_pkt_csw(port, info, rx_total, ctx, chunk_dl);
    }

  while (done_secs < plan->blocks)
    {
      uint32_t next_done = done_secs + cur_secs;
      uint32_t next_secs = 0u;
      uint32_t next_bytes = 0u;
      bool next_rx_started = false;

      /* 1) Pre-arm Bulk OUT RX for next chunk into opposite half-buffer */
      if (next_done < plan->blocks)
        {
          uint32_t rem = plan->blocks - next_done;
          next_secs = rem > plan->half_secs ? plan->half_secs : rem;
          next_bytes = next_secs * plan->sec_bytes;
          if ((next_bytes % dma_align) == 0u &&
              next_bytes >= mps && (next_bytes % mps) == 0u)
            {
              wres = msc_start_data_out(port, bufs[cur ^ 1u], next_bytes, ctx);
              if (wres.code != OS_OK)
                {
                  return wres;
                }
              next_rx_started = true;
            }
        }

      /* 2) Write bufs[cur] to block device concurrently with next RX */
      wres = os_block_write(plan->blk,
                            (uint64_t)plan->start_lba + (uint64_t)done_secs,
                            bufs[cur], cur_secs,
                            msc_io_deadline(ctx));
      if (wres.code != OS_OK)
        {
          uint32_t usb_rx_total = rx_total;
          uint32_t committed_bytes = done_secs * plan->sec_bytes;
          uint32_t residue = info->h_len > committed_bytes
                               ? (info->h_len - committed_bytes)
                               : 0u;

          if (next_rx_started)
            {
              os_result dres = msc_write10_drain_tail_locked(
                port, info, rx_total, next_bytes, wres.code, ctx,
                &usb_rx_total);
              if (dres.code != OS_OK)
                {
                  return dres;
                }
            }

          msc_handle_block_err_locked(port, wres.code, true);
          *out_done_csw = true;
          return msc_finish_csw(port, info->tag, residue,
                                OS_USB_MSC_CSW_STATUS_FAILED,
                                info->h_len > usb_rx_total ? ep_out : 0u,
                                ctx, msc_io_deadline(ctx));
        }

      done_secs = next_done;

      /* 3) Collect the prefetched (or remaining) next chunk */
      if (done_secs < plan->blocks)
        {
          chunk_dl = msc_io_deadline(ctx);
          wres = msc_recv_write_chunk(port, bufs[cur ^ 1u], next_bytes,
                                      next_rx_started, ctx, chunk_dl,
                                      &rx_total, &short_pkt);
          if (wres.code != OS_OK)
            {
              return wres;
            }
          if (short_pkt)
            {
              *out_done_csw = true;
              return msc_write10_short_pkt_csw(port, info, rx_total,
                                               ctx, chunk_dl);
            }
          cur ^= 1u;
          cur_secs = next_secs;
        }
    }

  *out_rx_total = rx_total;
  return OS_RESULT_OK;
}

noinline_function static os_result msc_exec_write10_locked(
  struct os_usb_msc_port *port,
                                         const msc_cbw_info *info,
                                         const msc_xfer_ctx *ctx)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);
  msc_rw10_plan plan;
  os_result res = OS_RESULT_OK;
  uint32_t rx_total = 0u;
  uint32_t residue;
  bool done_csw = false;
  irqstate_t flags;

  if (!msc_prepare_rw10_locked(port, info, true, ctx, &plan, &res))
    {
      return res;
    }

  res = plan.use_pingpong
          ? msc_write10_pingpong_locked(port, info, &plan, ctx,
                                        &rx_total, &done_csw)
          : msc_write10_single_locked(port, info, &plan, ctx,
                                      &rx_total, &done_csw);
  if (done_csw || res.code != OS_OK)
    {
      return res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->write_sectors += (uint64_t)plan.blocks;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  residue = info->h_len - rx_total;
  return msc_finish_csw(port, info->tag, residue,
                        OS_USB_MSC_CSW_STATUS_PASSED,
                        residue > 0u ? ep_out : 0u,
                        ctx, msc_io_deadline(ctx));
}

/* =========================================================================
 * Active-Session SCSI Command Dispatcher (Caller Holds priv->media_lock)
 * ========================================================================= */

noinline_function static os_result msc_exec_read_capacity10_locked(
  struct os_usb_msc_port *port,
                                                 const msc_cbw_info *info,
                                                 const msc_xfer_ctx *ctx)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t resp[MSC_SCSI_READ_CAP10_LEN];
  uint64_t sectors;
  uint32_t sec_bytes;
  uint32_t last_lba;
  irqstate_t flags;

  if (!msc_check_media_ready_locked(port))
    {
      return msc_complete_nodata(port, info, OS_USB_MSC_CSW_STATUS_FAILED, ctx);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  sectors = port->sector_count;
  sec_bytes = port->sector_bytes;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  last_lba = sectors == 0u
               ? 0u
               : ((sectors - 1u) > UINT32_MAX ? UINT32_MAX
                                              : (uint32_t)(sectors - 1u));
  os_usb_put_be32(&resp[0], last_lba);
  os_usb_put_be32(&resp[4], sec_bytes);
  return msc_complete_small_in(port, info, resp, sizeof(resp), ctx);
}

noinline_function static os_result msc_exec_prevent_removal_locked(
  struct os_usb_msc_port *port,
                                                 const msc_cbw_info *info,
                                                 const msc_xfer_ctx *ctx)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t prevent = info->cdb[4] & 0x03u;
  irqstate_t flags;

  /* Persistent prevent bits (bit 1) are unsupported per SPC-4 §6.13 */
  if ((prevent & 0x02u) != 0u)
    {
      msc_set_sense(port, OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                    OS_USB_SCSI_ASC_INVALID_FIELD_IN_CDB, 0u);
      return msc_complete_nodata(port, info, OS_USB_MSC_CSW_STATUS_FAILED, ctx);
    }

  if (prevent == 0x01u && !msc_check_media_ready_locked(port))
    {
      return msc_complete_nodata(port, info, OS_USB_MSC_CSW_STATUS_FAILED, ctx);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->prevent_removal = (prevent == 0x01u);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  return msc_complete_nodata(port, info, OS_USB_MSC_CSW_STATUS_PASSED, ctx);
}

noinline_function static os_result msc_exec_start_stop_unit_locked(
  struct os_usb_msc_port *port,
                                                 const msc_cbw_info *info,
                                                 const msc_xfer_ctx *ctx)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  bool loej = (info->cdb[4] & 0x02u) != 0u;
  bool start = (info->cdb[4] & 0x01u) != 0u;

  if (loej && !start)
    {
      os_block blk;
      bool attached;
      bool ejected;
      bool prevented;
      bool fire_ejected = false;
      irqstate_t flags;

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      attached = port->media_attached;
      ejected = port->host_ejected;
      prevented = port->prevent_removal;
      blk = port->blk;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      /* SBC-3 §5.22: reject host eject while medium removal is prevented */
      if (attached && !ejected && prevented)
        {
          msc_set_sense(port, OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                        MSC_SCSI_ASC_MEDIA_LOAD_EJECT_FAIL,
                        MSC_SCSI_ASCQ_REMOVAL_PREVENTED);
          return msc_complete_nodata(port, info,
                                     OS_USB_MSC_CSW_STATUS_FAILED, ctx);
        }

      if (attached && blk.v != 0u)
        {
          (void)os_block_sync(blk, msc_io_deadline(ctx));
        }

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (port->media_attached && !port->host_ejected)
        {
          port->host_ejected = true;
          port->prevent_removal = false;
          fire_ejected = true;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      if (fire_ejected)
        {
          msc_emit_event(port, OS_USB_MSC_EV_EJECTED);
        }
    }

  return msc_complete_nodata(port, info, OS_USB_MSC_CSW_STATUS_PASSED, ctx);
}

noinline_function static os_result msc_exec_sync_cache10_locked(
  struct os_usb_msc_port *port,
                                              const msc_cbw_info *info,
                                              const msc_xfer_ctx *ctx)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  os_block blk;
  os_result sres;
  irqstate_t flags;

  if (!msc_check_media_ready_locked(port))
    {
      return msc_complete_nodata(port, info, OS_USB_MSC_CSW_STATUS_FAILED, ctx);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  blk = port->blk;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  sres = os_block_sync(blk, msc_io_deadline(ctx));
  if (sres.code != OS_OK)
    {
      msc_handle_block_err_locked(port, sres.code, true);
      return msc_complete_nodata(port, info, OS_USB_MSC_CSW_STATUS_FAILED, ctx);
    }

  return msc_complete_nodata(port, info, OS_USB_MSC_CSW_STATUS_PASSED, ctx);
}

noinline_function static os_result msc_exec_verify10_locked(
  struct os_usb_msc_port *port,
  const msc_cbw_info *info,
  const msc_xfer_ctx *ctx)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint32_t start_lba = os_usb_get_be32(&info->cdb[2]);
  uint32_t blocks = (uint32_t)os_usb_get_be16(&info->cdb[7]);
  uint64_t cap_sectors;
  irqstate_t flags;

  if ((info->cdb[1] & 0x06u) != 0u)
    {
      return msc_fail_nodata(port, info, OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                             OS_USB_SCSI_ASC_INVALID_FIELD_IN_CDB, 0u, ctx);
    }

  if (!msc_check_media_ready_locked(port))
    {
      return msc_complete_nodata(port, info, OS_USB_MSC_CSW_STATUS_FAILED, ctx);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  cap_sectors = port->sector_count;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (!msc_rw10_range_valid(start_lba, blocks, cap_sectors))
    {
      return msc_fail_nodata(port, info, OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                             OS_USB_SCSI_ASC_LBA_OUT_OF_RANGE, 0u, ctx);
    }

  return msc_complete_nodata(port, info, OS_USB_MSC_CSW_STATUS_PASSED, ctx);
}

os_result msc_process_cbw_locked(struct os_usb_msc_port *port,
                                 uint32_t rx_len,
                                 const uint8_t cbw[OS_USB_MSC_CBW_LEN],
                                 const msc_xfer_ctx *ctx)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  msc_cbw_info info;
  os_result ctrl_out = OS_RESULT_OK;
  uint8_t min_cb_len;
  irqstate_t flags;

  /* BOT 1.0 §6.6.1 invalid CBW: stall BOTH Bulk IN & OUT until Reset Recovery */
  if (!msc_parse_cbw(rx_len, cbw, &info))
    {
      msc_enter_need_reset(port, true, ctx->conn_gen, false);
      return OS_RESULT_OK;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->cmd_count++;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  min_cb_len = msc_opcode_min_cb_len(info.opcode);
  if (min_cb_len != 0u && info.cb_len < min_cb_len)
    {
      return msc_fail_nodata(port, &info, OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                             OS_USB_SCSI_ASC_INVALID_FIELD_IN_CDB, 0u, ctx);
    }

  if (msc_handle_ctrl_scsi_active(port, &info, ctx, &ctrl_out))
    {
      return ctrl_out;
    }

  switch (info.opcode)
    {
      case OS_USB_SCSI_TEST_UNIT_READY:
        return msc_complete_nodata(port, &info,
                                   msc_check_media_ready_locked(port)
                                     ? OS_USB_MSC_CSW_STATUS_PASSED
                                     : OS_USB_MSC_CSW_STATUS_FAILED,
                                   ctx);

      case OS_USB_SCSI_READ_CAPACITY_10:
        return msc_exec_read_capacity10_locked(port, &info, ctx);

      case OS_USB_SCSI_PREVENT_ALLOW_REMOVAL:
        return msc_exec_prevent_removal_locked(port, &info, ctx);

      case OS_USB_SCSI_START_STOP_UNIT:
        return msc_exec_start_stop_unit_locked(port, &info, ctx);

      case OS_USB_SCSI_SYNCHRONIZE_CACHE_10:
        return msc_exec_sync_cache10_locked(port, &info, ctx);

      case OS_USB_SCSI_VERIFY_10:
        return msc_exec_verify10_locked(port, &info, ctx);

      case OS_USB_SCSI_READ_10:
        return msc_exec_read10_locked(port, &info, ctx);

      case OS_USB_SCSI_WRITE_10:
        return msc_exec_write10_locked(port, &info, ctx);

      default:
        msc_set_sense(port, OS_USB_SCSI_SENSE_ILLEGAL_REQUEST,
                      OS_USB_SCSI_ASC_INVALID_CMD, 0u);
        return msc_complete_nodata(port, &info, OS_USB_MSC_CSW_STATUS_FAILED,
                                   ctx);
    }
}
