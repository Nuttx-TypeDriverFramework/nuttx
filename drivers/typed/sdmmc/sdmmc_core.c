#include <nuttx/config.h>

#include "sdmmc_internal.h"
#include <nuttx/typed/dma.h>
#include <string.h>

#define SDMMC_SD_R6_ERROR_MASK UINT32_C(0x0000E000)
#define SDMMC_EMMC_RCA         UINT32_C(2)

os_typed_registry g_sdmmc_registry = OS_TYPED_REGISTRY_INIT;

/* =========================================================================
 * Atomic State, Locking & Lifecycle Helpers
 * ========================================================================= */

sdmmc_sync_priv *sdmmc_try_lock_live(os_sdmmc_slot *slot, bool pin,
                                     irqstate_t *out_flags)
{
  sdmmc_sync_priv *priv;
  irqstate_t flags;

  if (slot == NULL)
    {
      return NULL;
    }

  priv = sdmmc_slot_priv(slot);
  if (!os_typed_dev_is_ready_acq(&priv->slot_state) ||
      !SDMMC_IS_LIVE(SDMMC_LD(&priv->state)))
    {
      return NULL;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (!os_typed_dev_is_ready_acq(&priv->slot_state) ||
      !SDMMC_IS_LIVE(SDMMC_LD(&priv->state)) || slot->hc == NULL ||
      (pin && !os_typed_drain_try_enter_locked(&priv->notify_ref)))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return NULL;
    }

  *out_flags = flags;
  return priv;
}

void sdmmc_flag_update(os_sdmmc_slot *slot, uint8_t mask, bool set)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  priv->flags = set ? (uint8_t)(priv->flags | mask)
                    : (uint8_t)(priv->flags & (uint8_t)~mask);
  spin_unlock_irqrestore(&priv->lock, flags);
}

bool sdmmc_flag_test(os_sdmmc_slot *slot, uint8_t mask)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  irqstate_t flags = spin_lock_irqsave(&priv->lock);
  bool set = (priv->flags & mask) != 0u;

  spin_unlock_irqrestore(&priv->lock, flags);
  return set;
}

void sdmmc_release_bus_hw(os_sdmmc_hc_backend *hc)
{
  if (hc != NULL && hc->ops != NULL && hc->ops->release_bus_hw != NULL)
    {
      hc->ops->release_bus_hw(hc);
    }
}

void sdmmc_notify_block_event(os_sdmmc_slot *slot, uint32_t event)
{
  irqstate_t flags;
  sdmmc_sync_priv *priv = sdmmc_try_lock_live(slot, true, &flags);
  os_block_port *port;

  if (priv == NULL)
    {
      return;
    }
  port = sdmmc_resolve_block_port_locked(slot);
  spin_unlock_irqrestore(&priv->lock, flags);

  if (port != NULL)
    {
      os_block_backend_notify_event(port, event);
    }
  os_typed_drain_leave(&priv->notify_ref, &priv->lock);
}

bool sdmmc_invalidate_media_locked(os_sdmmc_slot *slot,
                                   sdmmc_sync_priv *priv,
                                   bool force_bump_and_abort)
{
  bool changed = false;

  priv->flags &= (uint8_t)~(SDMMC_FLAG_CSD_WRITE_PROTECT |
                            SDMMC_FLAG_CARD_BUSY_PENDING |
                            SDMMC_FLAG_ERASE_SEQ_PENDING);

  if (force_bump_and_abort || SDMMC_LD(&slot->card_initialized) ||
      (slot->info.flags & OS_BLOCK_FLAG_MEDIA_PRESENT) != 0u)
    {
      uint32_t next_gen = sdmmc_next_media_gen(slot->info.media_generation);
      uint32_t keep = slot->info.flags & (uint32_t)OS_BLOCK_FLAG_REMOVABLE;

      SDMMC_ST(&slot->card_initialized, false);
      if (SDMMC_LD(&priv->state) == (uint32_t)SDMMC_SLOT_READY)
        {
          SDMMC_ST(&priv->state, (uint32_t)SDMMC_SLOT_PARKED);
        }
      memset(&slot->info, 0, sizeof(slot->info));
      slot->info.sector_bytes = OS_SDMMC_SECTOR_BYTES;
      slot->info.flags = keep;
      slot->info.media_generation = next_gen;
      changed = true;
    }

  if (force_bump_and_abort)
    {
      SDMMC_ST(&priv->abort_kind, (uint8_t)SDMMC_ABORT_MEDIA_CHANGED);
      SDMMC_ST(&slot->abort_requested, true);
    }

  return changed;
}

void sdmmc_cleanup_slot_resources(os_sdmmc_slot *slot, bool call_deinit_hw)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  os_sdmmc_hc_backend *hc;
  bool was_acquired;
  bool wake;
  irqstate_t rflags;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  SDMMC_ST(&priv->state, (uint32_t)SDMMC_SLOT_RESETTING);
  hc = slot->hc;
  SDMMC_ST(&priv->abort_kind, (uint8_t)SDMMC_ABORT_MEDIA_CHANGED);
  SDMMC_ST(&slot->abort_requested, true);
  wake = sdmmc_finish_xfer_locked(priv, sdmmc_res(OS_UNAVAILABLE));
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake)
    {
      (void)nxsem_post(&priv->xfer_done_sem);
    }
  if (hc != NULL && hc->ops != NULL && hc->ops->wake_waiters != NULL)
    {
      hc->ops->wake_waiters(hc);
    }

  /* Drain all active notify_ref pins before clearing slot pointers or bus HW. */
  flags = spin_lock_irqsave(&priv->lock);
  os_typed_drain_wait_locked(&priv->notify_ref, &priv->lock, &flags);
  was_acquired = (priv->flags & SDMMC_FLAG_BUS_ACQUIRED) != 0u;
  priv->flags = 0u;
  priv->xfer_state = (uint8_t)SDMMC_XFER_IDLE;
  SDMMC_ST(&priv->abort_kind, (uint8_t)SDMMC_ABORT_NONE);
  SDMMC_ST(&slot->abort_requested, false);
  SDMMC_ST(&slot->card_initialized, false);
  slot->block_port = NULL;
  slot->hc = NULL;
  slot->dev = NULL;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (was_acquired)
    {
      sdmmc_release_bus_hw(hc);
    }

  if (call_deinit_hw && hc != NULL && hc->ops != NULL &&
      hc->ops->deinit_hw != NULL)
    {
      hc->ops->deinit_hw(hc);
    }

  (void)nxsem_destroy(&priv->xfer_done_sem);

  rflags = spin_lock_irqsave(&g_sdmmc_registry.lock);
  flags = spin_lock_irqsave(&priv->lock);
  memset(slot, 0, offsetof(struct os_sdmmc_slot, sync_storage));
  priv->cleaning = false;
  __atomic_store_n(&priv->slot_state, (uint8_t)OS_TYPED_SLOT_EMPTY,
                   __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_sdmmc_registry.lock, rflags);
}

/* =========================================================================
 * Signals, R2 Bitfields & Abort / Deadline Helpers
 * ========================================================================= */

os_result sdmmc_read_slot_signals(os_sdmmc_slot *slot,
                                  bool *out_present, bool *out_wp)
{
  bool raw_present = true;
  bool raw_wp = false;
  os_result res = slot->hc->ops->get_slot_signals(slot->hc, &raw_present,
                                                  &raw_wp);

  if (res.code != OS_OK)
    {
      return sdmmc_norm_res(res);
    }
  if (out_present != NULL)
    {
      *out_present = slot->caps.has_card_detect ? raw_present : true;
    }
  if (out_wp != NULL)
    {
      *out_wp = slot->caps.has_write_protect && raw_wp;
    }
  return OS_RESULT_OK;
}

uint32_t sdmmc_r2_bits(const uint32_t resp[4], uint32_t msb, uint32_t lsb)
{
  uint32_t val = 0u;
  uint32_t bit;

  if (resp == NULL || msb > 127u || lsb > msb || (msb - lsb) >= 32u)
    {
      return 0u;
    }
  for (bit = msb; ; bit--)
    {
      val = (val << 1u) | ((resp[3u - (bit / 32u)] >> (bit % 32u)) & 1u);
      if (bit == lsb)
        {
          break;
        }
    }
  return val;
}

void sdmmc_extract_ascii_pnm(const uint32_t resp[4], uint32_t msb,
                             uint32_t char_count, char out_pnm[8])
{
  uint32_t i;

  memset(out_pnm, 0, 8u);
  if (resp == NULL || char_count == 0u || char_count > 7u)
    {
      return;
    }
  for (i = 0u; i < char_count; i++)
    {
      uint32_t hi = msb - i * 8u;
      uint8_t ch = (uint8_t)sdmmc_r2_bits(resp, hi, hi - 7u);
      out_pnm[i] = (ch >= 0x20u && ch <= 0x7Eu) ? (char)ch : ' ';
    }
  while (char_count > 0u && out_pnm[char_count - 1u] == ' ')
    {
      out_pnm[--char_count] = '\0';
    }
}

void sdmmc_record_csd_write_protect(os_sdmmc_slot *slot,
                                    const uint32_t csd[4])
{
  sdmmc_flag_update(slot, SDMMC_FLAG_CSD_WRITE_PROTECT,
                    sdmmc_r2_bits(csd, 13u, 12u) != 0u);
}

os_result sdmmc_parse_csd_v1_sectors(const uint32_t csd[4],
                                     uint64_t *out_sectors)
{
  uint32_t read_bl_len = sdmmc_r2_bits(csd, 83u, 80u);
  uint64_t sectors;

  if (out_sectors == NULL)
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }
  *out_sectors = 0u;
  if (read_bl_len < 9u || read_bl_len > 11u)
    {
      return sdmmc_res(OS_IO_ERROR);
    }

  sectors = ((uint64_t)(sdmmc_r2_bits(csd, 73u, 62u) + 1u) *
             (UINT64_C(1) << (sdmmc_r2_bits(csd, 49u, 47u) + 2u)) *
             (UINT64_C(1) << read_bl_len)) / (uint64_t)OS_SDMMC_SECTOR_BYTES;
  if (sectors == 0u)
    {
      return sdmmc_res(OS_IO_ERROR);
    }
  *out_sectors = sectors;
  return OS_RESULT_OK;
}

static inline os_result sdmmc_abort_status_locked(const os_sdmmc_slot *slot,
                                                  const sdmmc_sync_priv *priv)
{
  bool media = (SDMMC_LD(&priv->abort_kind) ==
                  (uint8_t)SDMMC_ABORT_MEDIA_CHANGED) ||
               (SDMMC_LD(&priv->state) != (uint32_t)SDMMC_SLOT_OPENING &&
                !SDMMC_LD(&slot->card_initialized));

  return sdmmc_res(media ? OS_MEDIA_CHANGED : OS_CANCELLED);
}

static os_result sdmmc_abort_status(const os_sdmmc_slot *slot)
{
  sdmmc_sync_priv *priv = (sdmmc_sync_priv *)(uintptr_t)slot->sync_storage;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);
  os_result res = sdmmc_abort_status_locked(slot, priv);

  spin_unlock_irqrestore(&priv->lock, flags);
  return res;
}

os_result sdmmc_check_deadline(const os_sdmmc_slot *slot, os_deadline deadline)
{
  if (sdmmc_is_aborted(slot))
    {
      return sdmmc_abort_status(slot);
    }
  if (deadline.monotonic_ns == 0u ||
      (deadline.monotonic_ns != UINT64_MAX &&
       os_typed_now_ns() >= deadline.monotonic_ns))
    {
      return sdmmc_res(OS_TIMEOUT);
    }
  return OS_RESULT_OK;
}

os_deadline sdmmc_clamp_deadline_ms(os_deadline outer, uint32_t cap_ms)
{
  uint64_t now_ns = os_typed_now_ns();
  uint64_t add_ns = (uint64_t)cap_ms * UINT64_C(1000000);
  uint64_t cap_ns = now_ns <= UINT64_MAX - add_ns ? now_ns + add_ns
                                                  : UINT64_MAX;
  os_deadline d = { outer.monotonic_ns < cap_ns ? outer.monotonic_ns : cap_ns };

  return d;
}

void sdmmc_sleep_bounded_us(os_deadline deadline, uint32_t max_us)
{
  uint32_t wait_us = max_us;

  if (wait_us == 0u)
    {
      return;
    }
  if (deadline.monotonic_ns != UINT64_MAX)
    {
      uint64_t now_ns = os_typed_now_ns();
      uint64_t rem_us;

      if (deadline.monotonic_ns <= now_ns)
        {
          return;
        }
      rem_us = (deadline.monotonic_ns - now_ns) / UINT64_C(1000);
      wait_us = rem_us == 0u ? 1u
                : (rem_us < (uint64_t)wait_us ? (uint32_t)rem_us : wait_us);
    }
  os_typed_sleep_us(wait_us);
}

/* =========================================================================
 * Command, Bus Configuration & Shared Post-OCR Card Identification
 * ========================================================================= */

os_result sdmmc_decode_r1_error(uint32_t r1, bool check_switch_err)
{
  uint32_t mask = SDMMC_R1_ERROR_MASK |
                  (check_switch_err ? SDMMC_R1_SWITCH_ERROR : 0u);
  uint32_t err = r1 & mask;

  if (err == 0u)
    {
      return OS_RESULT_OK;
    }
  if ((err & SDMMC_R1_WP_VIOLATION) != 0u)
    {
      return sdmmc_res_detail(OS_PERMISSION_DENIED, err);
    }
  if ((err & (SDMMC_R1_ADDR_OUT_OF_RANGE | SDMMC_R1_ADDRESS_MISALIGN |
              SDMMC_R1_BLOCK_LEN_ERR)) != 0u)
    {
      return sdmmc_res_detail(OS_INVALID_ARGUMENT, err);
    }
  return sdmmc_res_detail(OS_IO_ERROR, err);
}

os_result sdmmc_wait_busy(os_sdmmc_slot *slot, os_deadline deadline)
{
  os_result res = slot->hc->ops->wait_busy(slot->hc, deadline,
                                           &slot->abort_requested);

  if (res.code != OS_OK)
    {
      return sdmmc_is_aborted(slot) ? sdmmc_abort_status(slot)
                                    : sdmmc_norm_res(res);
    }
  return OS_RESULT_OK;
}

os_result sdmmc_apply_bus(os_sdmmc_slot *slot, os_sdmmc_bus_config *bcfg,
                          os_block_info *staged_info, uint32_t target_hz,
                          os_sdmmc_bus_width width, os_sdmmc_timing timing,
                          bool open_drain_cmd)
{
  uint32_t actual_hz = 0u;
  os_result res;

  bcfg->target_hz = target_hz;
  bcfg->width = width;
  bcfg->timing = timing;
  bcfg->power_save = false;
  bcfg->open_drain_cmd = open_drain_cmd;
  res = slot->hc->ops->set_bus(slot->hc, bcfg, &actual_hz);
  if (res.code != OS_OK)
    {
      return sdmmc_norm_res(res);
    }
  if (staged_info != NULL)
    {
      staged_info->bus_hz = actual_hz != 0u ? actual_hz : target_hz;
      staged_info->bus_width = (uint8_t)width;
    }
  return OS_RESULT_OK;
}

os_result sdmmc_finish_card_ident(os_sdmmc_slot *slot, bool is_mmc,
                                  uint32_t ds_cap_hz,
                                  os_sdmmc_bus_config *out_bcfg,
                                  os_block_info *staged_info,
                                  sdmmc_parse_csd_fn parse_csd,
                                  os_typed_cb_ctx *ctx,
                                  os_deadline deadline)
{
  const os_block_family_config_t *fcfg = sdmmc_slot_fcfg(slot);
  os_sdmmc_cmd cmd;
  uint32_t ds_hz;

  /* CMD2: ALL_SEND_CID (R2) */
  sdmmc_cmd_init(&cmd, SDMMC_CMD_ALL_SEND_CID, OS_SDMMC_RESP_R2,
                 OS_SDMMC_CMD_FLAG_NONE, 0u);
  OS_TRY(sdmmc_exec_cmd(slot, &cmd, deadline));
  staged_info->manufacturer_id = (uint8_t)sdmmc_r2_bits(cmd.resp, 127u, 120u);
  sdmmc_extract_ascii_pnm(cmd.resp, 103u, is_mmc ? 6u : 5u,
                          staged_info->product_name);

  /* CMD3: assign RCA (eMMC) or request published RCA (SD, retry once if 0) */
  if (is_mmc)
    {
      slot->rca = SDMMC_EMMC_RCA;
      OS_TRY(sdmmc_exec_cmd_r1(slot, SDMMC_CMD_SEND_RELATIVE_ADDR,
                               OS_SDMMC_RESP_R1, slot->rca << 16u, false,
                               deadline));
      OS_TRY(sdmmc_apply_bus(slot, out_bcfg, staged_info, SDMMC_IDENT_HZ,
                             OS_SDMMC_BUS_WIDTH_1B, OS_SDMMC_TIMING_IDENT,
                             false));
    }
  else
    {
      uint32_t attempt;

      slot->rca = 0u;
      for (attempt = 0u; attempt < 2u && slot->rca == 0u; attempt++)
        {
          sdmmc_cmd_init(&cmd, SDMMC_CMD_SEND_RELATIVE_ADDR, OS_SDMMC_RESP_R6,
                         OS_SDMMC_CMD_FLAG_NONE, 0u);
          OS_TRY(sdmmc_exec_cmd(slot, &cmd, deadline));
          if ((cmd.resp[0] & SDMMC_SD_R6_ERROR_MASK) != 0u)
            {
              return sdmmc_res_detail(OS_IO_ERROR, cmd.resp[0]);
            }
          slot->rca = (cmd.resp[0] >> 16u) & 0xFFFFu;
        }
      if (slot->rca == 0u)
        {
          return sdmmc_res(OS_IO_ERROR);
        }
    }

  /* CMD9: SEND_CSD (R2) + CSD parse + CMD7 select + DS clock switch */
  sdmmc_cmd_init(&cmd, SDMMC_CMD_SEND_CSD, OS_SDMMC_RESP_R2,
                 OS_SDMMC_CMD_FLAG_NONE, slot->rca << 16u);
  OS_TRY(sdmmc_exec_cmd(slot, &cmd, deadline));
  OS_TRY(parse_csd(slot, cmd.resp, staged_info, ctx));
  OS_TRY(sdmmc_cmd_select_card(slot, deadline));

  ds_hz = fcfg->max_hz < ds_cap_hz ? fcfg->max_hz : ds_cap_hz;
  return sdmmc_apply_bus(slot, out_bcfg, staged_info, ds_hz,
                         OS_SDMMC_BUS_WIDTH_1B, OS_SDMMC_TIMING_DS, false);
}

os_result sdmmc_exec_cmd(os_sdmmc_slot *slot, os_sdmmc_cmd *cmd,
                         os_deadline deadline)
{
  os_result res;

  OS_TRY(sdmmc_check_deadline(slot, deadline));
  memset(cmd->resp, 0, sizeof(cmd->resp));
  res = slot->hc->ops->exec_cmd(slot->hc, cmd, deadline,
                                &slot->abort_requested);
  return (res.code != OS_OK && sdmmc_is_aborted(slot))
           ? sdmmc_abort_status(slot) : sdmmc_norm_res(res);
}

os_result sdmmc_exec_cmd_r1(os_sdmmc_slot *slot, uint8_t index,
                            os_sdmmc_resp_kind resp_kind, uint32_t arg,
                            bool check_switch_err, os_deadline deadline)
{
  os_sdmmc_cmd cmd;

  sdmmc_cmd_init(&cmd, index, resp_kind, OS_SDMMC_CMD_FLAG_NONE, arg);
  OS_TRY(sdmmc_exec_cmd(slot, &cmd, deadline));
  return sdmmc_decode_r1_error(cmd.resp[0], check_switch_err);
}

os_result sdmmc_send_app_cmd_prefix(os_sdmmc_slot *slot, uint32_t rca,
                                    os_deadline deadline, uint32_t *out_r1)
{
  os_sdmmc_cmd cmd55;
  os_result res;

  sdmmc_cmd_init(&cmd55, SDMMC_CMD_APP_CMD, OS_SDMMC_RESP_R1,
                 OS_SDMMC_CMD_FLAG_NONE, rca << 16u);
  res = sdmmc_exec_cmd(slot, &cmd55, deadline);
  if (out_r1 != NULL)
    {
      *out_r1 = cmd55.resp[0];
    }
  OS_TRY(res);
  OS_TRY(sdmmc_decode_r1_error(cmd55.resp[0], false));
  return (cmd55.resp[0] & SDMMC_R1_APP_CMD) != 0u
           ? OS_RESULT_OK : sdmmc_res_detail(OS_IO_ERROR, cmd55.resp[0]);
}

os_result sdmmc_exec_acmd_r1(os_sdmmc_slot *slot, uint32_t rca, uint8_t index,
                             uint32_t arg, os_deadline deadline)
{
  OS_TRY(sdmmc_send_app_cmd_prefix(slot, rca, deadline, NULL));
  return sdmmc_exec_cmd_r1(slot, index, OS_SDMMC_RESP_R1, arg, false, deadline);
}

/* Best-effort warm-reset recovery before CMD0 for boards without an SD VDD
 * power switch: if an MCU reset interrupted an active CMD18/CMD25 transfer,
 * the card remains powered in DATA/RCV state driving D3 low (~50% of bits),
 * so a bare CMD0 can latch the card permanently into SPI mode (SD Spec §7.2.1).
 * Issuing CMD12 first terminates any open stream so the card releases D0..D3
 * (pulling D3 HIGH) before CMD0 executes.
 */
os_result sdmmc_warm_reset_quiesce(os_sdmmc_slot *slot, os_deadline deadline)
{
  os_sdmmc_cmd cmd12;
  os_deadline stop_dl;
  os_deadline busy_dl;
  os_result res;

  OS_TRY(sdmmc_check_deadline(slot, deadline));

  stop_dl = sdmmc_clamp_deadline_ms(deadline, SDMMC_WARM_STOP_TIMEOUT_MS);
  sdmmc_cmd_init(&cmd12, SDMMC_CMD_STOP_TRANSMISSION, OS_SDMMC_RESP_R1B,
                 OS_SDMMC_CMD_FLAG_NONE, 0u);
  res = sdmmc_exec_cmd(slot, &cmd12, stop_dl);
  if (res.code == OS_CANCELLED || res.code == OS_MEDIA_CHANGED)
    {
      return res;
    }

  OS_TRY(sdmmc_check_deadline(slot, deadline));
  busy_dl = sdmmc_clamp_deadline_ms(deadline, SDMMC_RECOVERY_TIMEOUT_MS);
  res = sdmmc_wait_busy(slot, busy_dl);
  if (res.code == OS_CANCELLED || res.code == OS_MEDIA_CHANGED)
    {
      return res;
    }

  OS_TRY(sdmmc_check_deadline(slot, deadline));
  sdmmc_sleep_bounded_us(deadline, SDMMC_CMD_SETTLE_US);
  return OS_RESULT_OK;
}

os_result sdmmc_cmd_go_idle(os_sdmmc_slot *slot, os_deadline deadline)
{
  os_sdmmc_cmd cmd;

  sdmmc_cmd_init(&cmd, SDMMC_CMD_GO_IDLE_STATE, OS_SDMMC_RESP_NONE,
                 OS_SDMMC_CMD_FLAG_NONE, 0u);
  OS_TRY(sdmmc_exec_cmd(slot, &cmd, deadline));
  /* SD Spec §4.7.2 N_CC >= 8 clocks (20 us @ 400 kHz); allow 1 ms (400 clocks)
   * so warm cards exiting 4-bit/HS mode settle cleanly into IDLE before CMD8.
   */
  OS_TRY(sdmmc_check_deadline(slot, deadline));
  sdmmc_sleep_bounded_us(deadline, SDMMC_CMD_SETTLE_US);
  return OS_RESULT_OK;
}

os_result sdmmc_cmd_select_card(os_sdmmc_slot *slot, os_deadline deadline)
{
  OS_TRY(sdmmc_exec_cmd_r1(slot, SDMMC_CMD_SELECT_CARD, OS_SDMMC_RESP_R1B,
                           slot->rca << 16u, false, deadline));
  return sdmmc_wait_busy(slot, deadline);
}

static os_result sdmmc_exec_poll_xfer(os_sdmmc_slot *slot, os_sdmmc_cmd *cmd,
                                      const uint8_t *tx_buf, uint8_t *rx_buf,
                                      uint32_t byte_len, uint8_t blk_log2,
                                      uint32_t timeout_ms,
                                      os_deadline deadline)
{
  os_result res = sdmmc_check_deadline(slot, deadline);

  if (res.code != OS_OK)
    {
      (void)slot->hc->ops->abort_halt(slot->hc);
      return res;
    }

  memset(cmd->resp, 0, sizeof(cmd->resp));
  res = slot->hc->ops->xfer_poll(slot->hc, cmd, tx_buf, rx_buf, byte_len,
                                 blk_log2, timeout_ms, deadline,
                                 &slot->abort_requested);
  if (res.code != OS_OK)
    {
      (void)slot->hc->ops->abort_halt(slot->hc);
      return sdmmc_is_aborted(slot) ? sdmmc_abort_status(slot)
                                    : sdmmc_norm_res(res);
    }
  return OS_RESULT_OK;
}

static void sdmmc_abort_halt_track(os_sdmmc_slot *slot, bool track_dma,
                                   bool *out_quiesced)
{
  bool halted = slot->hc->ops->abort_halt(slot->hc);

  if (!halted && track_dma)
    {
      sdmmc_flag_update(slot, SDMMC_FLAG_DMA_UNQUIESCED, true);
    }
  if (out_quiesced != NULL)
    {
      *out_quiesced = halted;
    }
}

static os_result sdmmc_run_async_xfer(os_sdmmc_slot *slot, os_sdmmc_cmd *cmd,
                                      bool use_dma, const uint8_t *tx_buf,
                                      uint8_t *rx_buf, uintptr_t safe_dma_addr,
                                      bool is_rx, uint32_t byte_len,
                                      uint8_t blk_log2, uint32_t timeout_ms,
                                      os_deadline deadline, bool *out_quiesced)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  os_result wait_res = OS_RESULT_OK;
  os_result done_res;
  bool waited = false;
  irqstate_t flags;

  if (out_quiesced != NULL)
    {
      *out_quiesced = true;
    }
  OS_TRY(sdmmc_check_deadline(slot, deadline));
  memset(cmd->resp, 0, sizeof(cmd->resp));
  os_typed_sem_drain(&priv->xfer_done_sem);

  flags = spin_lock_irqsave(&priv->lock);
  if (sdmmc_is_aborted(slot))
    {
      done_res = sdmmc_abort_status_locked(slot, priv);
      spin_unlock_irqrestore(&priv->lock, flags);
      return done_res;
    }
  priv->xfer_state = (uint8_t)SDMMC_XFER_ACTIVE;
  priv->xfer_status = OS_RESULT_OK;
  spin_unlock_irqrestore(&priv->lock, flags);

  done_res = use_dma
               ? slot->hc->ops->xfer_dma(slot->hc, cmd, safe_dma_addr, is_rx,
                                         byte_len, blk_log2, timeout_ms,
                                         deadline)
               : slot->hc->ops->xfer_irq(slot->hc, cmd, tx_buf, rx_buf,
                                         byte_len, blk_log2, timeout_ms,
                                         deadline);
  if (done_res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      priv->xfer_state = (uint8_t)SDMMC_XFER_IDLE;
      spin_unlock_irqrestore(&priv->lock, flags);
      goto fail_halt;
    }

  for (;;)
    {
      bool finished = true;

      flags = spin_lock_irqsave(&priv->lock);
      if (priv->xfer_state == (uint8_t)SDMMC_XFER_DONE)
        {
          done_res = priv->xfer_status;
        }
      else if (sdmmc_is_aborted(slot))
        {
          done_res = sdmmc_abort_status_locked(slot, priv);
        }
      else if (wait_res.code != OS_OK)
        {
          done_res = wait_res;
        }
      else
        {
          finished = false;
        }
      if (finished)
        {
          priv->xfer_state = (uint8_t)SDMMC_XFER_IDLE;
          spin_unlock_irqrestore(&priv->lock, flags);
          break;
        }
      spin_unlock_irqrestore(&priv->lock, flags);

      waited = true;
      wait_res = os_typed_sem_wait_deadline(&priv->xfer_done_sem, deadline,
                                            OS_DOMAIN_STORAGE);
    }

  if (done_res.code == OS_OK)
    {
      if (!waited || wait_res.code != OS_OK)
        {
          os_typed_sem_drain(&priv->xfer_done_sem);
        }
      return OS_RESULT_OK;
    }

fail_halt:
  sdmmc_abort_halt_track(slot, use_dma, out_quiesced);
  os_typed_sem_drain(&priv->xfer_done_sem);
  return sdmmc_is_aborted(slot) ? sdmmc_abort_status(slot)
                                : sdmmc_norm_res(done_res);
}

os_result sdmmc_ctrl_read(os_sdmmc_slot *slot, os_sdmmc_cmd *cmd,
                          uint32_t byte_len, uint8_t block_size_log2,
                          uint32_t data_timeout_ms, os_deadline deadline)
{
  const os_block_family_config_t *fcfg = sdmmc_slot_fcfg(slot);
  uint8_t mode = fcfg->dma.rx_mode;

  if (block_size_log2 > 9u || byte_len == 0u ||
      byte_len > sizeof(slot->ctrl_scratch) ||
      (UINT32_C(1) << block_size_log2) != byte_len)
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(sdmmc_check_deadline(slot, deadline));
  if (sdmmc_flag_test(slot, SDMMC_FLAG_DMA_UNQUIESCED))
    {
      return sdmmc_res(OS_IO_ERROR);
    }
  memset(slot->ctrl_scratch, 0, sizeof(slot->ctrl_scratch));
  cmd->flags |= OS_SDMMC_CMD_FLAG_DATA_XFER;

  if (slot->hc->ops->xfer_poll != NULL || mode == OS_TRANSPORT_POLL)
    {
      if (slot->hc->ops->xfer_poll == NULL)
        {
          return sdmmc_res(OS_UNSUPPORTED);
        }
      OS_TRY(sdmmc_exec_poll_xfer(slot, cmd, NULL, slot->ctrl_scratch, byte_len,
                                  block_size_log2, data_timeout_ms, deadline));
    }
  else if (mode == OS_TRANSPORT_IRQ)
    {
      OS_TRY(sdmmc_run_async_xfer(slot, cmd, false, NULL, slot->ctrl_scratch,
                                  0u, true, byte_len, block_size_log2,
                                  data_timeout_ms, deadline, NULL));
    }
  else
    {
#ifdef CONFIG_OS_DMA
      uint32_t line = os_dma_cache_line_bytes();
      uint32_t map_len;
      uint16_t align = fcfg->dma.rx_align_bytes > 0u
                         ? fcfg->dma.rx_align_bytes : 4u;
      os_dma_mapping map = OS_DMA_MAPPING_NONE;
      os_dma_mapping_info info;
      bool dma_quiesced = true;
      os_result res;

      line = line < 4u ? 4u : line;
      map_len = ((byte_len + line - 1u) / line) * line;
      if (map_len > sizeof(slot->ctrl_scratch))
        {
          map_len = (uint32_t)sizeof(slot->ctrl_scratch);
        }

      OS_TRY(os_dma_prepare_rx(fcfg->dma.rx_master_id, slot->ctrl_scratch,
                               map_len, align, true, &map));
      res = os_dma_mapping_get_info(&map, &info);
      if (res.code == OS_OK)
        {
          res = sdmmc_run_async_xfer(slot, cmd, true, NULL, NULL,
                                     info.bus_addr, true, byte_len,
                                     block_size_log2, data_timeout_ms,
                                     deadline, &dma_quiesced);
        }
      if (res.code == OS_OK)
        {
          res = os_dma_mapping_complete(&map, byte_len, true);
        }
      if (dma_quiesced)
        {
          (void)os_dma_mapping_release(&map);
        }
      OS_TRY(res);
#else
      return sdmmc_res(OS_UNSUPPORTED);
#endif
    }

  return sdmmc_decode_r1_error(cmd->resp[0], false);
}

/* =========================================================================
 * Liveness, Card Removal, TRAN Barrier & Error Recovery
 * ========================================================================= */

static bool sdmmc_note_cmd13_r1(os_sdmmc_slot *slot, uint32_t r1,
                                bool *out_tran_ready)
{
  uint32_t state = sdmmc_r1_current_state(r1);
  bool tran_ready = (state == SDMMC_R1_STATE_TRAN) &&
                    ((r1 & SDMMC_R1_READY_FOR_DATA) != 0u);

  if (out_tran_ready != NULL)
    {
      *out_tran_ready = tran_ready;
    }
  if (tran_ready)
    {
      sdmmc_flag_update(slot, SDMMC_FLAG_CARD_BUSY_PENDING, false);
    }
  return state >= SDMMC_R1_STATE_TRAN && state <= SDMMC_R1_STATE_PRG;
}

void sdmmc_mark_card_removed(os_sdmmc_slot *slot)
{
  irqstate_t flags;
  sdmmc_sync_priv *priv = sdmmc_try_lock_live(slot, false, &flags);
  os_block_port *port = NULL;

  if (priv == NULL)
    {
      return;
    }
  if (sdmmc_invalidate_media_locked(slot, priv, false))
    {
      os_block_port *resolved = sdmmc_resolve_block_port_locked(slot);
      if (resolved != NULL &&
          os_typed_drain_try_enter_locked(&priv->notify_ref))
        {
          port = resolved;
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (port != NULL)
    {
      os_block_backend_notify_event(port, OS_BLOCK_EV_MEDIA_REMOVED);
      os_typed_drain_leave(&priv->notify_ref, &priv->lock);
    }
}

static bool sdmmc_check_physical_removal(os_sdmmc_slot *slot)
{
  bool present = true;

  if (sdmmc_read_slot_signals(slot, &present, NULL).code == OS_OK && !present)
    {
      sdmmc_mark_card_removed(slot);
      return true;
    }
  return false;
}

os_result sdmmc_probe_card_alive_cmd13(os_sdmmc_slot *slot, uint32_t rca,
                                       os_deadline deadline, bool *out_alive)
{
  uint32_t attempt;

  *out_alive = false;
  for (attempt = 0u; attempt < 2u; attempt++)
    {
      os_sdmmc_cmd cmd13;
      os_deadline probe_dl;

      OS_TRY(sdmmc_check_deadline(slot, deadline));
      probe_dl = sdmmc_clamp_deadline_ms(deadline, SDMMC_RECOVERY_TIMEOUT_MS);
      sdmmc_cmd_init(&cmd13, SDMMC_CMD_SEND_STATUS, OS_SDMMC_RESP_R1,
                     OS_SDMMC_CMD_FLAG_NONE, rca << 16u);
      if (slot->hc->ops->exec_cmd(slot->hc, &cmd13, probe_dl,
                                  &slot->abort_requested).code != OS_OK)
        {
          OS_TRY(sdmmc_check_deadline(slot, deadline));
          continue;
        }
      if (sdmmc_note_cmd13_r1(slot, cmd13.resp[0], NULL))
        {
          *out_alive = true;
          return OS_RESULT_OK;
        }
    }
  return OS_RESULT_OK;
}

os_result sdmmc_wait_card_tran(os_sdmmc_slot *slot, os_deadline deadline,
                               bool check_switch_err)
{
  uint32_t fast_retries = 0u;
  uint32_t liveness_retries = 0u;

  OS_TRY(sdmmc_check_deadline(slot, deadline));
  OS_TRY(sdmmc_wait_busy(slot, deadline));

  for (;;)
    {
      os_sdmmc_cmd cmd13;
      os_result res;
      bool tran_ready = false;

      OS_TRY(sdmmc_check_deadline(slot, deadline));
      sdmmc_cmd_init(&cmd13, SDMMC_CMD_SEND_STATUS, OS_SDMMC_RESP_R1,
                     OS_SDMMC_CMD_FLAG_NONE, slot->rca << 16u);
      res = sdmmc_exec_cmd(slot, &cmd13, deadline);
      if (res.code != OS_OK)
        {
          if (sdmmc_check_physical_removal(slot))
            {
              return sdmmc_res(OS_MEDIA_CHANGED);
            }
          OS_TRY(sdmmc_check_deadline(slot, deadline));
          goto liveness_fail;
        }

      if (!sdmmc_note_cmd13_r1(slot, cmd13.resp[0], &tran_ready))
        {
          res = sdmmc_res_detail(OS_IO_ERROR, cmd13.resp[0]);
          goto liveness_fail;
        }

      liveness_retries = 0u;
      if (tran_ready)
        {
          return sdmmc_decode_r1_error(cmd13.resp[0], check_switch_err);
        }

      OS_TRY(sdmmc_decode_r1_error(cmd13.resp[0], check_switch_err));
      OS_TRY(sdmmc_check_deadline(slot, deadline));
      if (fast_retries < 4u)
        {
          fast_retries++;
        }
      else
        {
          sdmmc_sleep_bounded_us(deadline, 200u);
        }
      continue;

    liveness_fail:
      if (sdmmc_needs_cmd13_liveness(slot))
        {
          if (liveness_retries++ == 0u)
            {
              continue;
            }
          sdmmc_mark_card_removed(slot);
          return sdmmc_res(OS_MEDIA_CHANGED);
        }
      return res;
    }
}

static os_result sdmmc_finish_error_recovery(os_sdmmc_slot *slot,
                                             os_result orig_err)
{
  if (orig_err.code == OS_MEDIA_CHANGED)
    {
      return sdmmc_res(OS_MEDIA_CHANGED);
    }
  if (sdmmc_is_aborted(slot))
    {
      return sdmmc_abort_status(slot);
    }
  if (orig_err.code == OS_IO_ERROR)
    {
      sdmmc_notify_block_event(slot, OS_BLOCK_EV_IO_ERROR);
    }
  return sdmmc_norm_res(orig_err);
}

static os_result sdmmc_recover_after_xfer_error(os_sdmmc_slot *slot,
                                                os_result orig_err)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  const volatile bool *cmd12_abort =
    (SDMMC_LD(&priv->abort_kind) == (uint8_t)SDMMC_ABORT_USER)
      ? NULL
      : &slot->abort_requested;
  os_deadline rec_dl;
  os_sdmmc_cmd cmd;
  bool alive = false;
  uint32_t max_tries = sdmmc_needs_cmd13_liveness(slot) ? 2u : 1u;
  uint32_t attempt;

  if (sdmmc_check_physical_removal(slot))
    {
      return sdmmc_res(OS_MEDIA_CHANGED);
    }

  sdmmc_flag_update(slot, SDMMC_FLAG_CARD_BUSY_PENDING, true);
  rec_dl = OS_DEADLINE_MS(SDMMC_RECOVERY_TIMEOUT_MS);
  sdmmc_cmd_init(&cmd, SDMMC_CMD_STOP_TRANSMISSION, OS_SDMMC_RESP_R1B,
                 OS_SDMMC_CMD_FLAG_ABORT_XFER, 0u);
  if (slot->hc->ops->exec_cmd(slot->hc, &cmd, rec_dl,
                              cmd12_abort).code == OS_OK)
    {
      sdmmc_flag_update(slot, SDMMC_FLAG_ERASE_SEQ_PENDING, false);
    }
  (void)slot->hc->ops->wait_busy(slot->hc, rec_dl, &slot->abort_requested);

  for (attempt = 0u; attempt < max_tries; attempt++)
    {
      if (sdmmc_is_aborted(slot))
        {
          break;
        }
      rec_dl = OS_DEADLINE_MS(SDMMC_RECOVERY_TIMEOUT_MS);
      sdmmc_cmd_init(&cmd, SDMMC_CMD_SEND_STATUS, OS_SDMMC_RESP_R1,
                     OS_SDMMC_CMD_FLAG_NONE, slot->rca << 16u);
      if (slot->hc->ops->exec_cmd(slot->hc, &cmd, rec_dl,
                                  &slot->abort_requested).code == OS_OK &&
          sdmmc_note_cmd13_r1(slot, cmd.resp[0], NULL))
        {
          alive = true;
          break;
        }
    }

  if (sdmmc_needs_cmd13_liveness(slot) && !alive && !sdmmc_is_aborted(slot))
    {
      sdmmc_mark_card_removed(slot);
      return sdmmc_res(OS_MEDIA_CHANGED);
    }
  return sdmmc_finish_error_recovery(slot, orig_err);
}

os_result sdmmc_recover_after_trim_error(os_sdmmc_slot *slot,
                                         os_deadline deadline,
                                         os_result orig_err)
{
  if (sdmmc_check_physical_removal(slot))
    {
      return sdmmc_res(OS_MEDIA_CHANGED);
    }
  if (sdmmc_needs_cmd13_liveness(slot) &&
      sdmmc_check_deadline(slot, deadline).code == OS_OK)
    {
      bool alive = true;
      os_result pres = sdmmc_probe_card_alive_cmd13(slot, slot->rca,
                                                    deadline, &alive);
      if ((pres.code == OS_OK && !alive) || pres.code == OS_MEDIA_CHANGED)
        {
          if (pres.code == OS_OK)
            {
              sdmmc_mark_card_removed(slot);
            }
          return sdmmc_res(OS_MEDIA_CHANGED);
        }
    }
  return sdmmc_finish_error_recovery(slot, orig_err);
}

/* =========================================================================
 * Sector Geometry, Data Phase & Two-Tier Sector-Atomic DMA Engine
 * ========================================================================= */

os_result sdmmc_await_card_ready(os_sdmmc_slot *slot, os_deadline deadline,
                                 bool probe_if_idle)
{
  if (sdmmc_flag_test(slot, SDMMC_FLAG_CARD_BUSY_PENDING))
    {
      return sdmmc_wait_card_tran(slot, deadline, false);
    }
  if (probe_if_idle && sdmmc_needs_cmd13_liveness(slot))
    {
      bool alive = false;

      OS_TRY(sdmmc_probe_card_alive_cmd13(slot, slot->rca, deadline, &alive));
      if (!alive)
        {
          sdmmc_mark_card_removed(slot);
          return sdmmc_res(OS_MEDIA_CHANGED);
        }
    }
  return OS_RESULT_OK;
}

os_result sdmmc_validate_wire_span(const sdmmc_media_snap *snap,
                                   uint64_t start_lba, uint64_t sector_count)
{
  uint64_t max_last = snap->high_capacity_lba
                        ? (uint64_t)UINT32_MAX
                        : (uint64_t)(UINT32_MAX / OS_SDMMC_SECTOR_BYTES);

  return (sector_count == 0u || start_lba >= snap->sector_count ||
          sector_count > (snap->sector_count - start_lba) ||
          (start_lba + sector_count - 1ULL) > max_last)
           ? sdmmc_res(OS_INVALID_ARGUMENT) : OS_RESULT_OK;
}

static uint32_t sdmmc_max_batch_sectors(const os_sdmmc_slot *slot,
                                        bool is_write)
{
  const os_block_family_config_t *fcfg = sdmmc_slot_fcfg(slot);
  uint32_t max_sec = slot->caps.max_data_bytes / OS_SDMMC_SECTOR_BYTES;
  uint32_t dma_bytes = is_write ? fcfg->dma.tx_max_step_bytes
                                : fcfg->dma.rx_max_step_bytes;

  if (fcfg->dma.tx_mode == OS_TRANSPORT_DMA &&
      dma_bytes >= OS_SDMMC_SECTOR_BYTES)
    {
      uint32_t dma_sec = dma_bytes / OS_SDMMC_SECTOR_BYTES;
      max_sec = dma_sec < max_sec ? dma_sec : max_sec;
    }
  if (max_sec > SDMMC_MAX_BATCH_SECTORS)
    {
      max_sec = SDMMC_MAX_BATCH_SECTORS;
    }
  return max_sec > 0u ? max_sec : 1u;
}

static os_result sdmmc_exec_sector_data_phase(os_sdmmc_slot *slot,
                                              uint64_t cur_lba,
                                              uint32_t nblocks, bool is_write,
                                              const uint8_t *tx_buf,
                                              uint8_t *rx_buf,
                                              uintptr_t dma_addr, bool use_dma,
                                              os_deadline deadline,
                                              bool *out_need_cmd12,
                                              bool *out_quiesced)
{
  const os_block_family_config_t *fcfg = sdmmc_slot_fcfg(slot);
  uint32_t byte_len = nblocks * OS_SDMMC_SECTOR_BYTES;
  uint32_t extra_ms = (nblocks / 4u) > 15000u ? 15000u : (nblocks / 4u);
  uint32_t timeout_ms = (is_write ? SDMMC_WRITE_DATA_TIMEOUT_MS
                                  : SDMMC_READ_DATA_TIMEOUT_MS) + extra_ms;
  bool use_cmd23 = (nblocks > 1u) && slot->supports_cmd23;
  uint8_t cmd_idx;
  os_sdmmc_cmd dcmd;
  os_result res;

  *out_need_cmd12 = (nblocks > 1u) && !use_cmd23;
  if (out_quiesced != NULL)
    {
      *out_quiesced = true;
    }

  if (use_cmd23)
    {
      os_sdmmc_cmd cmd23;

      sdmmc_cmd_init(&cmd23, SDMMC_CMD_SET_BLOCK_COUNT, OS_SDMMC_RESP_R1,
                     OS_SDMMC_CMD_FLAG_NONE, nblocks);
      res = sdmmc_exec_cmd(slot, &cmd23, deadline);
      if (res.code == OS_OK)
        {
          sdmmc_flag_update(slot, SDMMC_FLAG_ERASE_SEQ_PENDING, false);
          res = sdmmc_decode_r1_error(cmd23.resp[0] & ~SDMMC_R1_ERASE_RESET,
                                      false);
        }
      if (res.code != OS_OK)
        {
          (void)slot->hc->ops->abort_halt(slot->hc);
          return res;
        }
    }

  if (is_write)
    {
      sdmmc_flag_update(slot, SDMMC_FLAG_CARD_BUSY_PENDING, true);
      cmd_idx = nblocks == 1u ? SDMMC_CMD_WRITE_SINGLE_BLOCK
                              : SDMMC_CMD_WRITE_MULTIPLE_BLOCK;
    }
  else
    {
      cmd_idx = nblocks == 1u ? SDMMC_CMD_READ_SINGLE_BLOCK
                              : SDMMC_CMD_READ_MULTIPLE_BLOCK;
    }

  sdmmc_cmd_init(&dcmd, cmd_idx, OS_SDMMC_RESP_R1, OS_SDMMC_CMD_FLAG_DATA_XFER,
                 sdmmc_wire_addr(slot->high_capacity_lba, cur_lba));

  res = (use_dma || fcfg->dma.tx_mode == OS_TRANSPORT_IRQ)
          ? sdmmc_run_async_xfer(slot, &dcmd, use_dma,
                                 use_dma ? NULL : tx_buf,
                                 use_dma ? NULL : rx_buf,
                                 use_dma ? dma_addr : 0u, !is_write,
                                 byte_len, 9u, timeout_ms, deadline,
                                 out_quiesced)
          : sdmmc_exec_poll_xfer(slot, &dcmd, tx_buf, rx_buf, byte_len, 9u,
                                 timeout_ms, deadline);

  if (res.code == OS_OK || dcmd.resp[0] != 0u)
    {
      sdmmc_flag_update(slot, SDMMC_FLAG_ERASE_SEQ_PENDING, false);
    }
  OS_TRY(res);

  res = sdmmc_decode_r1_error(dcmd.resp[0] & ~SDMMC_R1_ERASE_RESET, false);
  if (res.code != OS_OK)
    {
      sdmmc_abort_halt_track(slot, use_dma, out_quiesced);
    }
  return res;
}

static os_result sdmmc_finish_sector_tail(os_sdmmc_slot *slot, bool is_write,
                                          bool need_cmd12,
                                          bool reached_card_end,
                                          os_deadline deadline)
{
  os_result cmd12_r1_res = OS_RESULT_OK;
  os_result busy_res;

  if (need_cmd12)
    {
      os_sdmmc_cmd cmd12;
      uint32_t r1;
      os_result res;

      sdmmc_cmd_init(&cmd12, SDMMC_CMD_STOP_TRANSMISSION, OS_SDMMC_RESP_R1B,
                     OS_SDMMC_CMD_FLAG_ABORT_XFER, 0u);
      res = sdmmc_exec_cmd(slot, &cmd12, deadline);
      if (res.code != OS_OK)
        {
          (void)slot->hc->ops->abort_halt(slot->hc);
          return sdmmc_recover_after_xfer_error(slot, res);
        }

      r1 = reached_card_end ? (cmd12.resp[0] & ~SDMMC_R1_ADDR_OUT_OF_RANGE)
                            : cmd12.resp[0];
      cmd12_r1_res = sdmmc_decode_r1_error(r1, false);

      if (!is_write)
        {
          busy_res = sdmmc_wait_busy(slot, deadline);
          if (busy_res.code != OS_OK)
            {
              return sdmmc_is_aborted(slot)
                       ? sdmmc_abort_status(slot)
                       : (cmd12_r1_res.code != OS_OK ? cmd12_r1_res : busy_res);
            }
          return cmd12_r1_res;
        }
    }

  if (is_write)
    {
      busy_res = sdmmc_wait_card_tran(slot, deadline, false);
      if (cmd12_r1_res.code != OS_OK &&
          busy_res.code != OS_CANCELLED &&
          busy_res.code != OS_MEDIA_CHANGED)
        {
          return cmd12_r1_res;
        }
      return busy_res;
    }

  return cmd12_r1_res;
}

#ifdef CONFIG_OS_DMA
static os_result sdmmc_prepare_dma_dir(uint8_t master_id, bool is_write,
                                       const uint8_t *tx_buf, uint8_t *rx_buf,
                                       uint32_t byte_len, uint16_t align,
                                       bool allow_bounce, os_dma_mapping *map)
{
  return is_write
           ? os_dma_prepare_tx(master_id, tx_buf, byte_len, align,
                               allow_bounce, map)
           : os_dma_prepare_rx(master_id, rx_buf, byte_len, align,
                               allow_bounce, map);
}

static os_result sdmmc_run_mapped_dma_batch(os_sdmmc_slot *slot,
                                            os_dma_mapping *map,
                                            uint64_t cur_lba, uint32_t sectors,
                                            uint64_t card_sectors,
                                            bool is_write, uint8_t *rx_dst,
                                            const uint8_t *rx_src,
                                            os_deadline deadline)
{
  uint32_t step_bytes = sectors * OS_SDMMC_SECTOR_BYTES;
  os_dma_mapping_info info;
  bool need_cmd12 = false;
  bool dma_quiesced = true;
  os_result res = os_dma_mapping_get_info(map, &info);

  if (res.code != OS_OK)
    {
      (void)os_dma_mapping_release(map);
      return res;
    }

  res = sdmmc_exec_sector_data_phase(slot, cur_lba, sectors, is_write,
                                     NULL, NULL, info.bus_addr, true,
                                     deadline, &need_cmd12, &dma_quiesced);
  if (res.code != OS_OK)
    {
      if (!dma_quiesced)
        {
          /* Fail closed: DMA_UNQUIESCED already latched; withhold DMA release. */
          return sdmmc_finish_error_recovery(slot, res);
        }
      (void)os_dma_mapping_release(map);
      return sdmmc_recover_after_xfer_error(slot, res);
    }

  res = os_dma_mapping_complete(map, step_bytes, true);
  (void)os_dma_mapping_release(map);
  if (res.code != OS_OK)
    {
      return sdmmc_recover_after_xfer_error(slot, res);
    }

  if (rx_dst != NULL)
    {
      memcpy(rx_dst, rx_src, step_bytes);
    }
  return sdmmc_finish_sector_tail(slot, is_write, need_cmd12,
                                  (cur_lba + sectors) == card_sectors,
                                  deadline);
}

os_result sdmmc_xfer_sectors_dma(os_sdmmc_slot *slot, uint64_t start_lba,
                                 const uint8_t *tx_buf, uint8_t *rx_buf,
                                 uint32_t sector_count, uint64_t card_sectors,
                                 bool is_write, os_deadline deadline)
{
  const os_block_family_config_t *fcfg = sdmmc_slot_fcfg(slot);
  uint32_t max_batch = sdmmc_max_batch_sectors(slot, is_write);
  uint8_t mid = is_write ? fcfg->dma.tx_master_id : fcfg->dma.rx_master_id;
  uint16_t align = is_write ? fcfg->dma.tx_align_bytes
                            : fcfg->dma.rx_align_bytes;
  uint64_t cur_lba = start_lba;
  uint32_t rem = sector_count;
  size_t off = 0u;

  if (sdmmc_flag_test(slot, SDMMC_FLAG_DMA_UNQUIESCED))
    {
      return sdmmc_res(OS_IO_ERROR);
    }

  align = align == 0u ? 4u : align;
  while (rem > 0u)
    {
      uint32_t batch = rem < max_batch ? rem : max_batch;
      uint32_t step = batch;
      uint32_t bytes = step * OS_SDMMC_SECTOR_BYTES;
      const uint8_t *cur_tx = is_write ? (tx_buf + off) : NULL;
      uint8_t *cur_rx = !is_write ? (rx_buf + off) : NULL;
      uint8_t *rx_dst = NULL;
      os_dma_mapping map = OS_DMA_MAPPING_NONE;
      os_result prep;

      OS_TRY(sdmmc_check_deadline(slot, deadline));

      prep = sdmmc_prepare_dma_dir(mid, is_write, cur_tx, cur_rx, bytes,
                                   align, false, &map);
      if (prep.code != OS_OK)
        {
          if ((prep.code != OS_DMA_UNREACHABLE &&
               prep.code != OS_ALIGNMENT_ERROR) ||
              !fcfg->dma.allow_bounce)
            {
              return prep;
            }

          if (fcfg->bounce_buf != NULL &&
              fcfg->bounce_bytes >= OS_SDMMC_SECTOR_BYTES)
            {
              uint32_t bsec = fcfg->bounce_bytes / OS_SDMMC_SECTOR_BYTES;
              const uint8_t *span = is_write ? cur_tx : cur_rx;

              step = batch < bsec ? batch : bsec;
              bytes = step * OS_SDMMC_SECTOR_BYTES;
              if (span == NULL ||
                  (uintptr_t)span > UINTPTR_MAX - ((uintptr_t)bytes - 1u))
                {
                  return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_MEMORY,
                                      0u, 0u);
                }
              OS_TRY(os_dma_validate_cpu_span_access(
                  (uintptr_t)span, (size_t)bytes,
                  is_write ? (uint8_t)OS_MEMORY_ACCESS_READ
                           : (uint8_t)OS_MEMORY_ACCESS_WRITE));
              if (is_write)
                {
                  memcpy(fcfg->bounce_buf, cur_tx, bytes);
                }
              else
                {
                  rx_dst = cur_rx;
                }
              OS_TRY(sdmmc_prepare_dma_dir(mid, is_write, fcfg->bounce_buf,
                                           fcfg->bounce_buf, bytes, align,
                                           false, &map));
            }
          else
            {
              uint32_t ssec =
                os_dma_max_bounce_block(mid) / OS_SDMMC_SECTOR_BYTES;

              step = ssec == 0u ? 1u : (ssec < batch ? ssec : batch);
              bytes = step * OS_SDMMC_SECTOR_BYTES;
              prep = sdmmc_prepare_dma_dir(mid, is_write, cur_tx, cur_rx,
                                           bytes, align, true, &map);
              if (prep.code == OS_DMA_UNREACHABLE && step > 1u)
                {
                  step = 1u;
                  bytes = OS_SDMMC_SECTOR_BYTES;
                  prep = sdmmc_prepare_dma_dir(mid, is_write, cur_tx, cur_rx,
                                               bytes, align, true, &map);
                }
              OS_TRY(prep);
            }
        }

      OS_TRY(sdmmc_run_mapped_dma_batch(slot, &map, cur_lba, step,
                                        card_sectors, is_write, rx_dst,
                                        fcfg->bounce_buf, deadline));
      cur_lba += step;
      off += bytes;
      rem -= step;
    }

  return OS_RESULT_OK;
}
#endif

os_result sdmmc_xfer_sectors_cpu(os_sdmmc_slot *slot, uint64_t start_lba,
                                 const uint8_t *tx_buf, uint8_t *rx_buf,
                                 uint32_t sector_count, uint64_t card_sectors,
                                 bool is_write, os_deadline deadline)
{
  uint32_t max_batch = sdmmc_max_batch_sectors(slot, is_write);
  uint64_t cur_lba = start_lba;
  uint32_t rem = sector_count;
  size_t off = 0u;

  while (rem > 0u)
    {
      uint32_t batch = rem < max_batch ? rem : max_batch;
      uint32_t bytes = batch * OS_SDMMC_SECTOR_BYTES;
      bool need_cmd12 = false;
      os_result res;

      OS_TRY(sdmmc_check_deadline(slot, deadline));
      OS_TRY(os_dma_validate_cpu_span_access(
          is_write ? (uintptr_t)(tx_buf + off) : (uintptr_t)(rx_buf + off),
          (size_t)bytes,
          is_write ? (uint8_t)OS_MEMORY_ACCESS_READ
                   : (uint8_t)OS_MEMORY_ACCESS_WRITE));

      res = sdmmc_exec_sector_data_phase(slot, cur_lba, batch, is_write,
                                         is_write ? (tx_buf + off) : NULL,
                                         !is_write ? (rx_buf + off) : NULL,
                                         0u, false, deadline, &need_cmd12,
                                         NULL);
      if (res.code != OS_OK)
        {
          return sdmmc_recover_after_xfer_error(slot, res);
        }

      OS_TRY(sdmmc_finish_sector_tail(slot, is_write, need_cmd12,
                                      (cur_lba + batch) == card_sectors,
                                      deadline));
      cur_lba += batch;
      off += bytes;
      rem -= batch;
    }

  return OS_RESULT_OK;
}
