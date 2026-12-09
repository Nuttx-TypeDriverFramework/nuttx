#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#include "sdmmc_internal.h"
#include <nuttx/typed/dma.h>
#include <string.h>

static os_typed_registry g_sdmmc_registry = OS_TYPED_REGISTRY_INIT;
static os_block_reset_hook g_sdmmc_reset_hook = { NULL, os_sdmmc_reset_all };

#ifndef __NuttX__
static os_sdmmc_host_block_reg_fn g_sdmmc_host_block_reg_hook;

void os_sdmmc_host_set_block_reg_hook(os_sdmmc_host_block_reg_fn fn)
{
  __atomic_store_n(&g_sdmmc_host_block_reg_hook, fn, __ATOMIC_RELEASE);
}
#endif

/* =========================================================================
 * Atomic State, Locking, Registry & Lifecycle Helpers
 * ========================================================================= */

#define SDMMC_LD(p)        __atomic_load_n((p), __ATOMIC_ACQUIRE)
#define SDMMC_ST(p, v)     __atomic_store_n((p), (v), __ATOMIC_RELEASE)
#define SDMMC_HAS_LOCK(st) (((st) - (uint32_t)SDMMC_SLOT_RESETTING) <= \
                            ((uint32_t)SDMMC_SLOT_READY - \
                             (uint32_t)SDMMC_SLOT_RESETTING))
#define SDMMC_IS_LIVE(st)  (((st) - (uint32_t)SDMMC_SLOT_PARKED) <= \
                            ((uint32_t)SDMMC_SLOT_READY - \
                             (uint32_t)SDMMC_SLOT_PARKED))

static inline os_sdmmc_slot *sdmmc_slot_from_reg(os_typed_reg_node *node)
{
  sdmmc_sync_priv *priv = OS_CONTAINER_OF(node, sdmmc_sync_priv, reg_node);
  return (os_sdmmc_slot *)(uintptr_t)((uintptr_t)priv -
           offsetof(struct os_sdmmc_slot, sync_storage));
}

static inline uint32_t sdmmc_next_media_gen(uint32_t gen)
{
  return (gen + 1u) == 0u ? 1u : (gen + 1u);
}

static sdmmc_sync_priv *sdmmc_try_lock_live(os_sdmmc_slot *slot, bool pin,
                                            irqstate_t *out_flags)
{
  sdmmc_sync_priv *priv;
  irqstate_t flags;

  if (slot == NULL)
    {
      return NULL;
    }

  priv = sdmmc_slot_priv(slot);
  if (!SDMMC_IS_LIVE(SDMMC_LD(&priv->state)))
    {
      return NULL;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (!SDMMC_IS_LIVE(SDMMC_LD(&priv->state)) || slot->hc == NULL ||
      (pin && !os_typed_drain_try_enter_locked(&priv->notify_ref)))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return NULL;
    }

  *out_flags = flags;
  return priv;
}

static void sdmmc_flag_update(os_sdmmc_slot *slot, uint8_t mask, bool set)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  priv->flags = set ? (uint8_t)(priv->flags | mask)
                    : (uint8_t)(priv->flags & (uint8_t)~mask);
  spin_unlock_irqrestore(&priv->lock, flags);
}

static bool sdmmc_flag_test(os_sdmmc_slot *slot, uint8_t mask)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  irqstate_t flags = spin_lock_irqsave(&priv->lock);
  bool set = (priv->flags & mask) != 0u;

  spin_unlock_irqrestore(&priv->lock, flags);
  return set;
}

static inline void sdmmc_apply_ro_locked(os_sdmmc_slot *slot, bool ro)
{
  slot->info.flags = ro ? (slot->info.flags | OS_BLOCK_FLAG_READ_ONLY)
                        : (slot->info.flags & ~(uint32_t)OS_BLOCK_FLAG_READ_ONLY);
}

static void sdmmc_release_bus_hw(os_sdmmc_hc_backend *hc)
{
  if (hc == NULL || hc->ops == NULL)
    {
      return;
    }
  if (hc->ops->abort_halt != NULL)
    {
      hc->ops->abort_halt(hc);
    }
  if (hc->ops->power_off != NULL)
    {
      hc->ops->power_off(hc);
    }
  if (hc->ops->release_bus_hw != NULL)
    {
      hc->ops->release_bus_hw(hc);
    }
}

static inline bool sdmmc_finish_xfer_locked(sdmmc_sync_priv *priv,
                                            os_result status)
{
  if (priv->xfer_state != (uint8_t)SDMMC_XFER_ACTIVE)
    {
      return false;
    }
  priv->xfer_status = status;
  priv->xfer_state = (uint8_t)SDMMC_XFER_DONE;
  return true;
}

static void sdmmc_notify_block_event(os_sdmmc_slot *slot, uint32_t event)
{
  irqstate_t flags;
  sdmmc_sync_priv *priv = sdmmc_try_lock_live(slot, true, &flags);
  os_block_port *port;

  if (priv == NULL)
    {
      return;
    }
  port = slot->block_port;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (port != NULL)
    {
      os_block_backend_notify_event(port, event);
    }
  os_typed_drain_leave(&priv->notify_ref, &priv->lock);
}

static bool sdmmc_invalidate_media_locked(os_sdmmc_slot *slot,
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

static void sdmmc_cleanup_slot_resources(os_sdmmc_slot *slot,
                                         bool call_deinit_hw)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  os_sdmmc_hc_backend *hc;
  bool was_acquired;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  SDMMC_ST(&priv->state, (uint32_t)SDMMC_SLOT_RESETTING);
  hc = slot->hc;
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

  /* Single event-driven drain: RESETTING already blocks all new pins. */
  flags = spin_lock_irqsave(&priv->lock);
  os_typed_drain_wait_locked(&priv->notify_ref, &priv->lock, &flags);
  spin_unlock_irqrestore(&priv->lock, flags);

  if (call_deinit_hw && hc != NULL && hc->ops != NULL &&
      hc->ops->deinit_hw != NULL)
    {
      hc->ops->deinit_hw(hc);
    }

  (void)nxsem_destroy(&priv->xfer_done_sem);

  /* Preserve sync_storage (priv->lock & RESETTING state) for racing ISRs;
   * hold priv->lock so concurrent close/clear_abort/get_info never tear.
   */
  flags = spin_lock_irqsave(&priv->lock);
  memset(slot, 0, offsetof(struct os_sdmmc_slot, sync_storage));
  priv->cleaning = false;
  spin_unlock_irqrestore(&priv->lock, flags);
}

static bool sdmmc_node_in_reg_locked(const os_typed_reg_node *target)
{
  const os_typed_reg_node *cur;

  for (cur = g_sdmmc_registry.head; cur != NULL; cur = cur->next)
    {
      if (cur == target)
        {
          return true;
        }
    }
  return false;
}

static bool sdmmc_unlink_if_not_resetting(os_typed_reg_node *target,
                                          bool *out_resetting)
{
  irqstate_t flags = spin_lock_irqsave(&g_sdmmc_registry.lock);
  os_typed_reg_node **pp;
  bool found = false;

  if (out_resetting != NULL)
    {
      *out_resetting = g_sdmmc_registry.resetting;
    }
  if (!g_sdmmc_registry.resetting)
    {
      for (pp = &g_sdmmc_registry.head; *pp != NULL; pp = &(*pp)->next)
        {
          if (*pp == target)
            {
              sdmmc_sync_priv *priv =
                OS_CONTAINER_OF(target, sdmmc_sync_priv, reg_node);
              irqstate_t sflags = spin_lock_irqsave(&priv->lock);

              priv->cleaning = true;
              SDMMC_ST(&priv->state, (uint32_t)SDMMC_SLOT_RESETTING);
              spin_unlock_irqrestore(&priv->lock, sflags);
              *pp = target->next;
              target->next = NULL;
              target->slot = 0u;
              found = true;
              break;
            }
        }
    }
  spin_unlock_irqrestore(&g_sdmmc_registry.lock, flags);
  return found;
}

void os_sdmmc_reset_all(void)
{
  os_typed_reg_node *cur;
  os_typed_waiter *ready;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return;
    }

  flags = spin_lock_irqsave(&g_sdmmc_registry.lock);
  os_typed_wq_wait_force_locked(&g_sdmmc_registry.reset_waiters,
                                &g_sdmmc_registry.lock, &flags, 0u,
                                os_typed_reg_is_resetting_locked, 0u);
  cur = g_sdmmc_registry.head;
  g_sdmmc_registry.head = NULL;
  g_sdmmc_registry.next_slot = 0u;
  if (cur == NULL)
    {
      spin_unlock_irqrestore(&g_sdmmc_registry.lock, flags);
      return;
    }
  g_sdmmc_registry.resetting = true;
  spin_unlock_irqrestore(&g_sdmmc_registry.lock, flags);

  while (cur != NULL)
    {
      os_typed_reg_node *next = cur->next;
      cur->next = NULL;
      cur->slot = 0u;
      sdmmc_cleanup_slot_resources(sdmmc_slot_from_reg(cur), true);
      cur = next;
    }

  flags = spin_lock_irqsave(&g_sdmmc_registry.lock);
  g_sdmmc_registry.resetting = false;
  ready = os_typed_wq_harvest_all_locked(&g_sdmmc_registry.reset_waiters,
                                         OS_TYPED_WAIT_WOKEN);
  spin_unlock_irqrestore(&g_sdmmc_registry.lock, flags);
  os_typed_wq_post(ready);
}

/* =========================================================================
 * Signals, R2 Bitfields & Abort / Deadline Helpers
 * ========================================================================= */

static os_result sdmmc_read_slot_signals(os_sdmmc_slot *slot,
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

static inline bool sdmmc_is_aborted(const os_sdmmc_slot *slot)
{
  const sdmmc_sync_priv *priv;

  if (slot == NULL)
    {
      return false;
    }
  priv = (const sdmmc_sync_priv *)(uintptr_t)slot->sync_storage;
  return SDMMC_LD(&priv->abort_kind) != (uint8_t)SDMMC_ABORT_NONE ||
         SDMMC_LD(&slot->abort_requested);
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

static inline void sdmmc_clear_abort_locked(os_sdmmc_slot *slot,
                                            sdmmc_sync_priv *priv,
                                            bool keep_media_abort)
{
  if (keep_media_abort &&
      SDMMC_LD(&priv->abort_kind) == (uint8_t)SDMMC_ABORT_MEDIA_CHANGED)
    {
      return;
    }
  SDMMC_ST(&priv->abort_kind, (uint8_t)SDMMC_ABORT_NONE);
  SDMMC_ST(&slot->abort_requested, false);
}

static void sdmmc_clear_abort_flags(os_sdmmc_slot *slot, bool keep_media)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  sdmmc_clear_abort_locked(slot, priv, keep_media);
  spin_unlock_irqrestore(&priv->lock, flags);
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
 * Command, Bus Configuration & Data Primitives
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
                          uint32_t target_hz, os_sdmmc_bus_width width,
                          os_sdmmc_timing timing, bool open_drain_cmd)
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
  slot->info.bus_hz = actual_hz != 0u ? actual_hz : target_hz;
  slot->info.bus_width = (uint8_t)width;
  return OS_RESULT_OK;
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

os_result sdmmc_cmd_go_idle(os_sdmmc_slot *slot, os_deadline deadline)
{
  os_sdmmc_cmd cmd;

  sdmmc_cmd_init(&cmd, SDMMC_CMD_GO_IDLE_STATE, OS_SDMMC_RESP_NONE,
                 OS_SDMMC_CMD_FLAG_NONE, 0u);
  return sdmmc_exec_cmd(slot, &cmd, deadline);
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
      slot->hc->ops->abort_halt(slot->hc);
      return res;
    }

  memset(cmd->resp, 0, sizeof(cmd->resp));
  res = slot->hc->ops->xfer_poll(slot->hc, cmd, tx_buf, rx_buf, byte_len,
                                 blk_log2, timeout_ms, deadline,
                                 &slot->abort_requested);
  if (res.code != OS_OK)
    {
      slot->hc->ops->abort_halt(slot->hc);
      return sdmmc_is_aborted(slot) ? sdmmc_abort_status(slot)
                                    : sdmmc_norm_res(res);
    }
  return OS_RESULT_OK;
}

static os_result sdmmc_run_async_xfer(os_sdmmc_slot *slot, os_sdmmc_cmd *cmd,
                                      bool use_dma, const uint8_t *tx_buf,
                                      uint8_t *rx_buf, uintptr_t safe_dma_addr,
                                      bool is_rx, uint32_t byte_len,
                                      uint8_t blk_log2, uint32_t timeout_ms,
                                      os_deadline deadline)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  os_result wait_res = OS_RESULT_OK;
  os_result done_res;
  bool waited = false;
  irqstate_t flags;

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
                                         byte_len, blk_log2, timeout_ms)
               : slot->hc->ops->xfer_irq(slot->hc, cmd, tx_buf, rx_buf,
                                         byte_len, blk_log2, timeout_ms);
  if (done_res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      priv->xfer_state = (uint8_t)SDMMC_XFER_IDLE;
      spin_unlock_irqrestore(&priv->lock, flags);
      goto fail_halt;
    }

  /* Unified predicate wait loop (covers sync completion, ISR, spurious post). */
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
  slot->hc->ops->abort_halt(slot->hc);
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

  if (byte_len == 0u || byte_len > sizeof(slot->ctrl_scratch) ||
      (UINT32_C(1) << block_size_log2) != byte_len)
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(sdmmc_check_deadline(slot, deadline));
  memset(slot->ctrl_scratch, 0, sizeof(slot->ctrl_scratch));
  cmd->flags |= OS_SDMMC_CMD_FLAG_DATA_XFER;

  /* [EXP-09] Prefer xfer_poll for short control reads (SCR / CMD6 / EXT_CSD). */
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
                                  data_timeout_ms, deadline));
    }
  else
    {
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      uint32_t line = os_dma_cache_line_bytes();
      uint32_t map_len;
      uint16_t align = fcfg->dma.rx_align_bytes > 0u
                         ? fcfg->dma.rx_align_bytes : 4u;
      os_dma_mapping map = OS_DMA_MAPPING_NONE;
      os_dma_mapping_info info;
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
                                     deadline);
        }
      if (res.code == OS_OK)
        {
          res = os_dma_mapping_complete(&map, byte_len, true);
        }
      (void)os_dma_mapping_release(&map);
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

static inline bool sdmmc_needs_cmd13_liveness(const os_sdmmc_slot *slot)
{
  return slot->caps.removable && !slot->caps.has_card_detect_irq;
}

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

static void sdmmc_mark_card_removed(os_sdmmc_slot *slot)
{
  irqstate_t flags;
  sdmmc_sync_priv *priv = sdmmc_try_lock_live(slot, false, &flags);
  os_block_port *port = NULL;

  if (priv == NULL)
    {
      return;
    }
  if (sdmmc_invalidate_media_locked(slot, priv, false) &&
      slot->block_port != NULL &&
      os_typed_drain_try_enter_locked(&priv->notify_ref))
    {
      port = slot->block_port;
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

static os_result sdmmc_probe_card_alive_cmd13(os_sdmmc_slot *slot, uint32_t rca,
                                              os_deadline deadline,
                                              bool *out_alive)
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
  const volatile bool no_abort = false;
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
  if (slot->hc->ops->exec_cmd(slot->hc, &cmd, rec_dl, &no_abort).code == OS_OK)
    {
      sdmmc_flag_update(slot, SDMMC_FLAG_ERASE_SEQ_PENDING, false);
    }
  (void)slot->hc->ops->wait_busy(slot->hc, rec_dl, &no_abort);

  for (attempt = 0u; attempt < max_tries; attempt++)
    {
      rec_dl = OS_DEADLINE_MS(SDMMC_RECOVERY_TIMEOUT_MS);
      sdmmc_cmd_init(&cmd, SDMMC_CMD_SEND_STATUS, OS_SDMMC_RESP_R1,
                     OS_SDMMC_CMD_FLAG_NONE, slot->rca << 16u);
      if (slot->hc->ops->exec_cmd(slot->hc, &cmd, rec_dl,
                                  &no_abort).code == OS_OK &&
          sdmmc_note_cmd13_r1(slot, cmd.resp[0], NULL))
        {
          alive = true;
          break;
        }
    }

  if (sdmmc_needs_cmd13_liveness(slot) && !alive)
    {
      sdmmc_mark_card_removed(slot);
      return sdmmc_res(OS_MEDIA_CHANGED);
    }
  return sdmmc_finish_error_recovery(slot, orig_err);
}

/* [R2-01] Non-CMD12 recovery for erase/TRIM (CMD12 is illegal in TRAN/PRG). */
static os_result sdmmc_recover_after_trim_error(os_sdmmc_slot *slot,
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

typedef struct sdmmc_media_snap
{
  uint64_t sector_count;
  uint32_t info_flags;
  uint8_t  media_kind;
  bool     high_capacity_lba;
  bool     emmc_supports_trim;
  bool     csd_write_protect;
} sdmmc_media_snap;

static os_result sdmmc_begin_media_op(os_sdmmc_slot *slot, bool *out_wp,
                                      sdmmc_media_snap *out_snap)
{
  irqstate_t flags;
  sdmmc_sync_priv *priv = sdmmc_try_lock_live(slot, false, &flags);
  bool present = false;
  os_result res = OS_RESULT_OK;

  if (priv == NULL)
    {
      return sdmmc_res(OS_UNAVAILABLE);
    }
  if (!SDMMC_LD(&slot->card_initialized) ||
      SDMMC_LD(&priv->abort_kind) == (uint8_t)SDMMC_ABORT_MEDIA_CHANGED)
    {
      sdmmc_clear_abort_locked(slot, priv, false);
      res = sdmmc_res(OS_MEDIA_CHANGED);
    }
  else if (sdmmc_is_aborted(slot))
    {
      sdmmc_clear_abort_locked(slot, priv, false);
      res = sdmmc_res(OS_CANCELLED);
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  OS_TRY(res);

  res = sdmmc_read_slot_signals(slot, &present, out_wp);
  if (res.code != OS_OK || !present)
    {
      if (res.code == OS_OK)
        {
          sdmmc_mark_card_removed(slot);
          res = sdmmc_res(OS_MEDIA_CHANGED);
        }
      sdmmc_clear_abort_flags(slot, false);
      return res;
    }

  if (out_snap != NULL)
    {
      flags = spin_lock_irqsave(&priv->lock);
      if (!SDMMC_LD(&slot->card_initialized) ||
          SDMMC_LD(&priv->abort_kind) == (uint8_t)SDMMC_ABORT_MEDIA_CHANGED)
        {
          /* [W4-SD-P3-3] Always clear abort flags on snapshot failure. */
          sdmmc_clear_abort_locked(slot, priv, false);
          spin_unlock_irqrestore(&priv->lock, flags);
          return sdmmc_res(OS_MEDIA_CHANGED);
        }
      out_snap->sector_count = slot->info.sector_count;
      out_snap->info_flags = slot->info.flags;
      out_snap->media_kind = slot->info.media_kind;
      out_snap->high_capacity_lba = slot->high_capacity_lba;
      out_snap->emmc_supports_trim = slot->emmc_supports_trim;
      out_snap->csd_write_protect =
        (priv->flags & SDMMC_FLAG_CSD_WRITE_PROTECT) != 0u;
      spin_unlock_irqrestore(&priv->lock, flags);
    }
  return OS_RESULT_OK;
}

static os_result sdmmc_await_card_ready(os_sdmmc_slot *slot,
                                        os_deadline deadline,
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

static inline uint32_t sdmmc_wire_addr(bool hc_lba, uint64_t lba)
{
  return hc_lba ? (uint32_t)lba
                : (uint32_t)(lba * (uint64_t)OS_SDMMC_SECTOR_BYTES);
}

static os_result sdmmc_validate_wire_span(const sdmmc_media_snap *snap,
                                          uint64_t start_lba,
                                          uint64_t sector_count)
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
                                              bool *out_need_cmd12)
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
          slot->hc->ops->abort_halt(slot->hc);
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
                                 byte_len, 9u, timeout_ms, deadline)
          : sdmmc_exec_poll_xfer(slot, &dcmd, tx_buf, rx_buf, byte_len, 9u,
                                 timeout_ms, deadline);

  /* Single lock clear on success or once card emitted R1 ([R3-01]). */
  if (res.code == OS_OK || dcmd.resp[0] != 0u)
    {
      sdmmc_flag_update(slot, SDMMC_FLAG_ERASE_SEQ_PENDING, false);
    }
  OS_TRY(res);

  res = sdmmc_decode_r1_error(dcmd.resp[0] & ~SDMMC_R1_ERASE_RESET, false);
  if (res.code != OS_OK)
    {
      slot->hc->ops->abort_halt(slot->hc);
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
          slot->hc->ops->abort_halt(slot->hc);
          return sdmmc_recover_after_xfer_error(slot, res);
        }

      /* [B2-4]/[EXP-12] Open-ended CMD18/25 hitting EOF raises expected OOR. */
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

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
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
  os_result res = os_dma_mapping_get_info(map, &info);

  if (res.code != OS_OK)
    {
      (void)os_dma_mapping_release(map);
      return res;
    }

  res = sdmmc_exec_sector_data_phase(slot, cur_lba, sectors, is_write,
                                     NULL, NULL, info.bus_addr, true,
                                     deadline, &need_cmd12);
  if (res.code != OS_OK)
    {
      (void)os_dma_mapping_release(map);
      return sdmmc_recover_after_xfer_error(slot, res);
    }

  res = os_dma_mapping_complete(map, step_bytes, true);
  (void)os_dma_mapping_release(map);
  OS_TRY(res);

  if (rx_dst != NULL)
    {
      memcpy(rx_dst, rx_src, step_bytes);
    }
  return sdmmc_finish_sector_tail(slot, is_write, need_cmd12,
                                  (cur_lba + sectors) == card_sectors,
                                  deadline);
}

/* Sector-atomic Two-Tier ADR-005 DMA engine (Tier-1 / Tier-2A / Tier-2B). */
static os_result sdmmc_xfer_sectors_dma(os_sdmmc_slot *slot, uint64_t start_lba,
                                        const uint8_t *tx_buf, uint8_t *rx_buf,
                                        uint32_t sector_count,
                                        uint64_t card_sectors, bool is_write,
                                        os_deadline deadline)
{
  const os_block_family_config_t *fcfg = sdmmc_slot_fcfg(slot);
  uint32_t max_batch = sdmmc_max_batch_sectors(slot, is_write);
  uint8_t mid = is_write ? fcfg->dma.tx_master_id : fcfg->dma.rx_master_id;
  uint16_t align = is_write ? fcfg->dma.tx_align_bytes
                            : fcfg->dma.rx_align_bytes;
  uint64_t cur_lba = start_lba;
  uint32_t rem = sector_count;
  size_t off = 0u;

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

      /* Tier-1: zero-copy direct mapping */
      prep = sdmmc_prepare_dma_dir(mid, is_write, cur_tx, cur_rx, bytes,
                                   align, false, &map);
      if (prep.code != OS_OK)
        {
          if (prep.code != OS_DMA_UNREACHABLE &&
              prep.code != OS_ALIGNMENT_ERROR)
            {
              return prep;
            }

          if (fcfg->bounce_buf != NULL &&
              fcfg->bounce_bytes >= OS_SDMMC_SECTOR_BYTES)
            {
              /* Tier-2A: dedicated multi-sector aligned bounce_buf */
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
              /* Tier-2B: chip-shared aligned bounce block (1-sec seam retry) */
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

static os_result sdmmc_xfer_sectors_cpu(os_sdmmc_slot *slot, uint64_t start_lba,
                                        const uint8_t *tx_buf, uint8_t *rx_buf,
                                        uint32_t sector_count,
                                        uint64_t card_sectors, bool is_write,
                                        os_deadline deadline)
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
      OS_TRY(os_dma_check_cpu_access(
          is_write ? (uintptr_t)(tx_buf + off) : (uintptr_t)(rx_buf + off),
          (size_t)bytes,
          is_write ? OS_MEMORY_ACCESS_READ : OS_MEMORY_ACCESS_WRITE));

      res = sdmmc_exec_sector_data_phase(slot, cur_lba, batch, is_write,
                                         is_write ? (tx_buf + off) : NULL,
                                         !is_write ? (rx_buf + off) : NULL,
                                         0u, false, deadline, &need_cmd12);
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

/* =========================================================================
 * os_block_backend_ops Implementation
 * ========================================================================= */

static void sdmmc_reset_card_fields(os_sdmmc_slot *slot, uint32_t keep_gen)
{
  sdmmc_flag_update(slot,
                    (uint8_t)(SDMMC_FLAG_CSD_WRITE_PROTECT |
                              SDMMC_FLAG_CARD_BUSY_PENDING |
                              SDMMC_FLAG_ERASE_SEQ_PENDING),
                    false);
  slot->rca = 0u;
  SDMMC_ST(&slot->card_initialized, false);
  slot->high_capacity_lba = false;
  slot->supports_cmd23 = false;
  slot->emmc_supports_trim = false;
  memset(&slot->info, 0, sizeof(slot->info));
  slot->info.sector_bytes = OS_SDMMC_SECTOR_BYTES;
  slot->info.media_generation = keep_gen;
  if (slot->caps.removable)
    {
      slot->info.flags |= OS_BLOCK_FLAG_REMOVABLE;
    }
}

static os_result sdmmc_require_present(os_sdmmc_slot *slot, bool *out_wp,
                                       bool mark_removed)
{
  bool present = false;

  OS_TRY(sdmmc_read_slot_signals(slot, &present, out_wp));
  if (!present)
    {
      if (mark_removed)
        {
          sdmmc_mark_card_removed(slot);
        }
      return sdmmc_res(OS_NO_MEDIA);
    }
  return OS_RESULT_OK;
}

static os_result sdmmc_enumerate_card(os_sdmmc_slot *slot, uint32_t prev_gen,
                                      os_deadline deadline)
{
  os_sdmmc_bus_config bcfg;
  bool sd_no_resp = false;
  bool mmc_no_resp = false;
  os_result res;

  sdmmc_reset_card_fields(slot, prev_gen);
  OS_TRY(sdmmc_apply_bus(slot, &bcfg, SDMMC_IDENT_HZ, OS_SDMMC_BUS_WIDTH_1B,
                         OS_SDMMC_TIMING_IDENT, false));
  OS_TRY(sdmmc_norm_res(slot->hc->ops->power_up_clocks(slot->hc)));

  if (slot->caps.media_policy == OS_SDMMC_MEDIA_SD_ONLY)
    {
      return sdmmc_init_sd(slot, deadline, &sd_no_resp);
    }
  if (slot->caps.media_policy == OS_SDMMC_MEDIA_EMMC_ONLY)
    {
      return sdmmc_init_mmc(slot, deadline, &mmc_no_resp);
    }

  res = sdmmc_init_sd(slot, deadline, &sd_no_resp);
  if (res.code != OS_OK && res.code != OS_CANCELLED &&
      res.code != OS_MEDIA_CHANGED &&
      (sd_no_resp || res.code == OS_NO_MEDIA || res.code == OS_TIMEOUT) &&
      sdmmc_check_deadline(slot, deadline).code == OS_OK)
    {
      sdmmc_reset_card_fields(slot, prev_gen);
      res = sdmmc_init_mmc(slot, deadline, &mmc_no_resp);
    }
  return res;
}

static os_result sdmmc_block_open(os_block_backend *hw, os_deadline deadline,
                                  uint32_t *out_media_gen)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  sdmmc_sync_priv *priv;
  os_sdmmc_hc_backend *hc;
  bool wp = false;
  bool need_enum;
  bool was_acquired;
  uint32_t prev_gen;
  irqstate_t flags;
  os_result res;

  if (out_media_gen == NULL)
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }
  *out_media_gen = 0u;

  priv = sdmmc_try_lock_live(slot, false, &flags);
  if (priv == NULL)
    {
      return sdmmc_res(OS_UNAVAILABLE);
    }
  hc = slot->hc;
  sdmmc_clear_abort_locked(slot, priv, false);
  priv->flags &= (uint8_t)~(SDMMC_FLAG_CARD_BUSY_PENDING |
                            SDMMC_FLAG_ERASE_SEQ_PENDING);
  priv->xfer_state = (uint8_t)SDMMC_XFER_IDLE;
  SDMMC_ST(&priv->state, (uint32_t)SDMMC_SLOT_OPENING);
  prev_gen = slot->info.media_generation;
  need_enum = !SDMMC_LD(&slot->card_initialized);
  spin_unlock_irqrestore(&priv->lock, flags);

  os_typed_sem_drain(&priv->xfer_done_sem);

  res = hc->ops->acquire_bus_hw(hc);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      if (SDMMC_IS_LIVE(SDMMC_LD(&priv->state)))
        {
          SDMMC_ST(&priv->state, (uint32_t)SDMMC_SLOT_PARKED);
        }
      spin_unlock_irqrestore(&priv->lock, flags);
      return sdmmc_norm_res(res);
    }

  sdmmc_flag_update(slot, SDMMC_FLAG_BUS_ACQUIRED, true);
  res = sdmmc_require_present(slot, &wp, true);
  if (res.code != OS_OK)
    {
      goto fail_rollback;
    }

  if (need_enum)
    {
      res = sdmmc_enumerate_card(slot, prev_gen, deadline);
      if (res.code == OS_OK)
        {
          res = sdmmc_require_present(slot, &wp, false);
        }
      if (res.code != OS_OK)
        {
          goto fail_rollback;
        }
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (!SDMMC_IS_LIVE(SDMMC_LD(&priv->state)))
    {
      res = sdmmc_res(OS_UNAVAILABLE);
      spin_unlock_irqrestore(&priv->lock, flags);
      goto fail_rollback;
    }
  if (sdmmc_is_aborted(slot) ||
      (!need_enum && !SDMMC_LD(&slot->card_initialized)))
    {
      bool media = (SDMMC_LD(&priv->abort_kind) ==
                      (uint8_t)SDMMC_ABORT_MEDIA_CHANGED) ||
                   (!need_enum && !SDMMC_LD(&slot->card_initialized));
      res = sdmmc_res(media ? OS_MEDIA_CHANGED : OS_CANCELLED);
      spin_unlock_irqrestore(&priv->lock, flags);
      goto fail_rollback;
    }
  if (need_enum)
    {
      slot->info.media_generation =
        sdmmc_next_media_gen(slot->info.media_generation);
      slot->info.flags |= OS_BLOCK_FLAG_MEDIA_PRESENT;
      SDMMC_ST(&slot->card_initialized, true);
    }
  sdmmc_apply_ro_locked(
      slot, wp || (priv->flags & SDMMC_FLAG_CSD_WRITE_PROTECT) != 0u);
  SDMMC_ST(&priv->state, (uint32_t)SDMMC_SLOT_READY);
  *out_media_gen = slot->info.media_generation;
  spin_unlock_irqrestore(&priv->lock, flags);
  return OS_RESULT_OK;

fail_rollback:
  if (res.code == OS_MEDIA_CHANGED && SDMMC_IS_LIVE(SDMMC_LD(&priv->state)))
    {
      bool cur_present = true;

      if (sdmmc_read_slot_signals(slot, &cur_present, NULL).code == OS_OK &&
          !cur_present)
        {
          res = sdmmc_res(OS_NO_MEDIA);
        }
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (SDMMC_IS_LIVE(SDMMC_LD(&priv->state)))
    {
      was_acquired = (priv->flags & SDMMC_FLAG_BUS_ACQUIRED) != 0u;
      SDMMC_ST(&slot->card_initialized, false);
      slot->info.flags &= ~(uint32_t)OS_BLOCK_FLAG_MEDIA_PRESENT;
      priv->flags &= (uint8_t)~(SDMMC_FLAG_BUS_ACQUIRED |
                                SDMMC_FLAG_CARD_BUSY_PENDING |
                                SDMMC_FLAG_ERASE_SEQ_PENDING);
      sdmmc_clear_abort_locked(slot, priv, false);
      SDMMC_ST(&priv->state, (uint32_t)SDMMC_SLOT_PARKED);
    }
  else
    {
      was_acquired = false;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (was_acquired)
    {
      sdmmc_release_bus_hw(hc);
    }
  return res;
}

static void sdmmc_block_close(os_block_backend *hw)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  os_sdmmc_hc_backend *hc;
  bool was_acquired;
  irqstate_t flags;

  if (!SDMMC_HAS_LOCK(SDMMC_LD(&priv->state)))
    {
      return;
    }
  flags = spin_lock_irqsave(&priv->lock);
  if (!SDMMC_IS_LIVE(SDMMC_LD(&priv->state)))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return;
    }
  hc = slot->hc;
  was_acquired = (priv->flags & SDMMC_FLAG_BUS_ACQUIRED) != 0u;
  priv->flags &= (uint8_t)~(SDMMC_FLAG_BUS_ACQUIRED |
                            SDMMC_FLAG_CARD_BUSY_PENDING |
                            SDMMC_FLAG_ERASE_SEQ_PENDING);
  priv->xfer_state = (uint8_t)SDMMC_XFER_IDLE;
  sdmmc_clear_abort_locked(slot, priv, false);
  SDMMC_ST(&slot->card_initialized, false);
  slot->info.flags &= ~(uint32_t)OS_BLOCK_FLAG_MEDIA_PRESENT;
  SDMMC_ST(&priv->state, (uint32_t)SDMMC_SLOT_PARKED);
  spin_unlock_irqrestore(&priv->lock, flags);

  if (was_acquired)
    {
      sdmmc_release_bus_hw(hc);
    }
}

static void sdmmc_block_abort(os_block_backend *hw)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  irqstate_t flags;
  sdmmc_sync_priv *priv = sdmmc_try_lock_live(slot, true, &flags);
  os_sdmmc_hc_backend *hc;
  bool wake;

  if (priv == NULL)
    {
      return;
    }
  hc = slot->hc;
  if (SDMMC_LD(&priv->abort_kind) == (uint8_t)SDMMC_ABORT_NONE)
    {
      SDMMC_ST(&priv->abort_kind, (uint8_t)SDMMC_ABORT_USER);
    }
  SDMMC_ST(&slot->abort_requested, true);
  wake = sdmmc_finish_xfer_locked(priv, sdmmc_res(OS_CANCELLED));
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake)
    {
      (void)nxsem_post(&priv->xfer_done_sem);
    }
  if (hc->ops != NULL && hc->ops->wake_waiters != NULL)
    {
      hc->ops->wake_waiters(hc);
    }
  os_typed_drain_leave(&priv->notify_ref, &priv->lock);
}

static void sdmmc_block_clear_abort(os_block_backend *hw)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  irqstate_t flags;

  if (!SDMMC_HAS_LOCK(SDMMC_LD(&priv->state)))
    {
      return;
    }
  /* [EXP-04] Clear residual user abort while preserving async media removal. */
  flags = spin_lock_irqsave(&priv->lock);
  if (!SDMMC_IS_LIVE(SDMMC_LD(&priv->state)))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return;
    }
  sdmmc_clear_abort_locked(slot, priv, true);
  spin_unlock_irqrestore(&priv->lock, flags);
}

static os_result sdmmc_block_probe_media(os_block_backend *hw,
                                         bool allow_bus_xfer,
                                         os_deadline deadline,
                                         bool *out_present,
                                         bool *out_read_only,
                                         uint32_t *out_media_gen)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  irqstate_t flags;
  sdmmc_sync_priv *priv = sdmmc_try_lock_live(slot, false, &flags);
  bool present = false;
  bool wp = false;
  bool bus_on;
  bool was_init;
  bool is_init;
  bool ro;
  uint32_t rca_snap;
  uint32_t gen;

  if (priv == NULL)
    {
      return sdmmc_res(OS_UNAVAILABLE);
    }
  bus_on = (priv->flags & SDMMC_FLAG_BUS_ACQUIRED) != 0u;
  was_init = SDMMC_LD(&slot->card_initialized);
  rca_snap = slot->rca;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (bus_on)
    {
      OS_TRY(sdmmc_read_slot_signals(slot, &present, &wp));

      /* [EXP-01] Verify liveness via CMD13; abort cleanup stays solely in
       * block.c clear_abort() ([W4-SD-P3-2]).
       */
      if (present && was_init && allow_bus_xfer &&
          sdmmc_needs_cmd13_liveness(slot))
        {
          bool alive = false;

          OS_TRY(sdmmc_probe_card_alive_cmd13(slot, rca_snap, deadline,
                                              &alive));
          present = alive;
        }
      if (!present)
        {
          sdmmc_mark_card_removed(slot);
        }
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (!SDMMC_IS_LIVE(SDMMC_LD(&priv->state)))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return sdmmc_res(OS_UNAVAILABLE);
    }
  is_init = bus_on && present && SDMMC_LD(&slot->card_initialized);
  ro = is_init && (wp || (priv->flags & SDMMC_FLAG_CSD_WRITE_PROTECT) != 0u);
  if (is_init)
    {
      sdmmc_apply_ro_locked(slot, ro);
    }
  gen = slot->info.media_generation;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (out_present != NULL)
    {
      *out_present = is_init;
    }
  if (out_read_only != NULL)
    {
      *out_read_only = ro;
    }
  if (out_media_gen != NULL)
    {
      *out_media_gen = gen;
    }
  return is_init ? OS_RESULT_OK : sdmmc_res(OS_NO_MEDIA);
}

/* [W4-SD-P3-1] Snapshot slot->hc under priv->lock + notify_ref drain pin. */
static os_result sdmmc_block_query_presence(os_block_backend *hw,
                                            bool *out_present)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  irqstate_t flags;
  sdmmc_sync_priv *priv;
  os_sdmmc_hc_backend *hc;
  bool has_cd;
  bool raw_present = true;
  bool raw_wp = false;
  os_result res;

  if (out_present == NULL)
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }
  *out_present = false;

  priv = sdmmc_try_lock_live(slot, true, &flags);
  if (priv == NULL)
    {
      return sdmmc_res(OS_UNAVAILABLE);
    }
  hc = slot->hc;
  has_cd = slot->caps.has_card_detect;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (hc->ops == NULL || hc->ops->get_slot_signals == NULL)
    {
      os_typed_drain_leave(&priv->notify_ref, &priv->lock);
      return sdmmc_res(OS_UNAVAILABLE);
    }

  res = hc->ops->get_slot_signals(hc, &raw_present, &raw_wp);
  os_typed_drain_leave(&priv->notify_ref, &priv->lock);
  OS_TRY(sdmmc_norm_res(res));

  *out_present = has_cd ? raw_present : true;
  return OS_RESULT_OK;
}

static os_result sdmmc_block_get_info(os_block_backend *hw, os_block_info *out)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  irqstate_t flags;

  if (out == NULL)
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }
  memset(out, 0, sizeof(*out));
  if (!SDMMC_HAS_LOCK(SDMMC_LD(&priv->state)))
    {
      return sdmmc_res(OS_UNAVAILABLE);
    }
  flags = spin_lock_irqsave(&priv->lock);
  if (!SDMMC_IS_LIVE(SDMMC_LD(&priv->state)))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return sdmmc_res(OS_UNAVAILABLE);
    }
  *out = slot->info;
  spin_unlock_irqrestore(&priv->lock, flags);
  return OS_RESULT_OK;
}

static os_result sdmmc_block_rw(os_block_backend *hw, uint64_t start_lba,
                                const uint8_t *tx_buf, uint8_t *rx_buf,
                                uint32_t sector_count, bool is_write,
                                os_deadline deadline)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  const os_block_family_config_t *fcfg;
  const uint8_t *buf = is_write ? tx_buf : rx_buf;
  uint64_t total_bytes = (uint64_t)sector_count *
                         (uint64_t)OS_SDMMC_SECTOR_BYTES;
  sdmmc_media_snap snap;
  uint8_t mode;
  bool wp = false;
  os_result res;

  if (buf == NULL || sector_count == 0u ||
      total_bytes > (uint64_t)SIZE_MAX ||
      total_bytes > (uint64_t)UINTPTR_MAX ||
      (uintptr_t)buf > UINTPTR_MAX - ((uintptr_t)total_bytes - 1u))
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(sdmmc_begin_media_op(slot, &wp, &snap));
  if (is_write && (wp || snap.csd_write_protect))
    {
      sdmmc_clear_abort_flags(slot, true);
      return sdmmc_res(OS_PERMISSION_DENIED);
    }

  res = sdmmc_validate_wire_span(&snap, start_lba, (uint64_t)sector_count);
  if (res.code != OS_OK)
    {
      sdmmc_clear_abort_flags(slot, true);
      return res;
    }

  res = sdmmc_await_card_ready(slot, deadline, false);
  if (res.code == OS_OK)
    {
      fcfg = sdmmc_slot_fcfg(slot);
      mode = is_write ? fcfg->dma.tx_mode : fcfg->dma.rx_mode;
      if (mode == OS_TRANSPORT_DMA)
        {
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
          res = sdmmc_xfer_sectors_dma(slot, start_lba, tx_buf, rx_buf,
                                       sector_count, snap.sector_count,
                                       is_write, deadline);
#else
          res = sdmmc_res(OS_UNSUPPORTED);
#endif
        }
      else
        {
          res = sdmmc_xfer_sectors_cpu(slot, start_lba, tx_buf, rx_buf,
                                       sector_count, snap.sector_count,
                                       is_write, deadline);
        }
    }

  sdmmc_clear_abort_flags(slot, false);
  return res;
}

static os_result sdmmc_block_read(os_block_backend *hw, uint64_t start_lba,
                                  uint8_t *buf, uint32_t sector_count,
                                  os_deadline deadline)
{
  return sdmmc_block_rw(hw, start_lba, NULL, buf, sector_count, false,
                        deadline);
}

static os_result sdmmc_block_write(os_block_backend *hw, uint64_t start_lba,
                                   const uint8_t *buf, uint32_t sector_count,
                                   os_deadline deadline)
{
  return sdmmc_block_rw(hw, start_lba, buf, NULL, sector_count, true, deadline);
}

static os_result sdmmc_block_sync(os_block_backend *hw, os_deadline deadline)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  os_result res;

  OS_TRY(sdmmc_begin_media_op(slot, NULL, NULL));
  res = sdmmc_wait_card_tran(slot, deadline, false);
  sdmmc_clear_abort_flags(slot, false);
  return res;
}

static os_result sdmmc_block_trim(os_block_backend *hw, uint64_t start_lba,
                                  uint64_t sector_count, os_deadline deadline)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  sdmmc_media_snap snap;
  os_sdmmc_cmd cmd;
  bool wp = false;
  bool is_emmc;
  bool prev_erase_open;
  uint8_t start_cmd;
  uint32_t first_wire;
  uint32_t last_wire;
  os_result res;

  if (sector_count == 0u)
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(sdmmc_begin_media_op(slot, &wp, &snap));
  is_emmc = (snap.media_kind == OS_BLOCK_MEDIA_EMMC);
  if (wp || snap.csd_write_protect)
    {
      res = sdmmc_res(OS_PERMISSION_DENIED);
    }
  else if ((snap.info_flags & OS_BLOCK_FLAG_SUPPORTS_TRIM) == 0u ||
           (is_emmc && !snap.emmc_supports_trim))
    {
      res = sdmmc_res(OS_UNSUPPORTED);
    }
  else
    {
      res = sdmmc_validate_wire_span(&snap, start_lba, sector_count);
    }
  if (res.code != OS_OK)
    {
      sdmmc_clear_abort_flags(slot, true);
      return res;
    }

  res = sdmmc_await_card_ready(slot, deadline, true);
  if (res.code != OS_OK)
    {
      goto out_clear;
    }

  first_wire = sdmmc_wire_addr(snap.high_capacity_lba, start_lba);
  last_wire = sdmmc_wire_addr(snap.high_capacity_lba,
                              start_lba + sector_count - 1ULL);

  /* CMD32/CMD35: retry once if an aborted prior trim left an open sequence. */
  prev_erase_open = sdmmc_flag_test(slot, SDMMC_FLAG_ERASE_SEQ_PENDING);
  start_cmd = is_emmc ? SDMMC_CMD_ERASE_GROUP_START
                      : SDMMC_CMD_ERASE_WR_BLK_START;
  sdmmc_cmd_init(&cmd, start_cmd, OS_SDMMC_RESP_R1,
                 OS_SDMMC_CMD_FLAG_NONE, first_wire);
  res = sdmmc_exec_cmd(slot, &cmd, deadline);
  if (res.code == OS_OK)
    {
      uint32_t r1_err = cmd.resp[0] & SDMMC_R1_ERROR_MASK;

      sdmmc_flag_update(slot, SDMMC_FLAG_ERASE_SEQ_PENDING, false);
      if (prev_erase_open && r1_err != 0u &&
          (r1_err & ~(SDMMC_R1_ERASE_SEQ_ERROR | SDMMC_R1_ERASE_RESET)) == 0u)
        {
          sdmmc_cmd_init(&cmd, start_cmd, OS_SDMMC_RESP_R1,
                         OS_SDMMC_CMD_FLAG_NONE, first_wire);
          res = sdmmc_exec_cmd(slot, &cmd, deadline);
        }
    }
  if (res.code == OS_OK)
    {
      res = sdmmc_decode_r1_error(cmd.resp[0], false);
    }
  if (res.code != OS_OK)
    {
      goto fail_recover;
    }
  sdmmc_flag_update(slot, SDMMC_FLAG_ERASE_SEQ_PENDING, true);

  /* CMD33/CMD36: end erase range */
  sdmmc_cmd_init(&cmd,
                 is_emmc ? SDMMC_CMD_ERASE_GROUP_END
                         : SDMMC_CMD_ERASE_WR_BLK_END,
                 OS_SDMMC_RESP_R1, OS_SDMMC_CMD_FLAG_NONE, last_wire);
  res = sdmmc_exec_cmd(slot, &cmd, deadline);
  if (res.code == OS_OK)
    {
      if ((cmd.resp[0] &
           (SDMMC_R1_ERASE_RESET | SDMMC_R1_ERASE_SEQ_ERROR)) != 0u)
        {
          sdmmc_flag_update(slot, SDMMC_FLAG_ERASE_SEQ_PENDING, false);
        }
      res = sdmmc_decode_r1_error(cmd.resp[0], false);
    }
  if (res.code != OS_OK)
    {
      goto fail_recover;
    }

  /* [B2-5]/[EXP-03] CMD38: execute erase/TRIM with busy-pending armed. */
  sdmmc_flag_update(slot, SDMMC_FLAG_CARD_BUSY_PENDING, true);
  sdmmc_cmd_init(&cmd, SDMMC_CMD_ERASE, OS_SDMMC_RESP_R1B,
                 OS_SDMMC_CMD_FLAG_NONE, is_emmc ? 1u : 0u);
  res = sdmmc_exec_cmd(slot, &cmd, deadline);
  if (res.code == OS_OK)
    {
      sdmmc_flag_update(slot, SDMMC_FLAG_ERASE_SEQ_PENDING, false);
      res = sdmmc_decode_r1_error(cmd.resp[0], false);
    }
  if (res.code != OS_OK)
    {
      goto fail_recover;
    }

  res = sdmmc_wait_card_tran(slot, deadline, false);
  if (res.code == OS_IO_ERROR)
    {
      sdmmc_notify_block_event(slot, OS_BLOCK_EV_IO_ERROR);
    }
  goto out_clear;

fail_recover:
  res = sdmmc_recover_after_trim_error(slot, deadline, res);
out_clear:
  sdmmc_clear_abort_flags(slot, false);
  return res;
}

static const os_block_backend_ops k_sdmmc_block_ops =
{
  .open           = sdmmc_block_open,
  .close          = sdmmc_block_close,
  .abort          = sdmmc_block_abort,
  .clear_abort    = sdmmc_block_clear_abort,
  .probe_media    = sdmmc_block_probe_media,
  .query_presence = sdmmc_block_query_presence,
  .get_info       = sdmmc_block_get_info,
  .read           = sdmmc_block_read,
  .write          = sdmmc_block_write,
  .sync           = sdmmc_block_sync,
  .trim           = sdmmc_block_trim
};

/* =========================================================================
 * Slot Initialization & ISR Notification Entry Points
 * ========================================================================= */

static os_result sdmmc_validate_slot_init(const os_sdmmc_slot *slot,
                                          const os_device_desc *dev,
                                          const os_sdmmc_hc_backend *hc,
                                          const os_sdmmc_slot_caps *caps)
{
  const os_block_family_config_t *fcfg;
  const os_sdmmc_hc_backend_ops *ops;

  if (os_typed_in_bad_thread_context())
    {
      return sdmmc_res(OS_INVALID_CONTEXT);
    }
  if (slot == NULL || dev == NULL || hc == NULL || hc->ops == NULL ||
      caps == NULL)
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }
  if (dev->family != OS_FAMILY_BLOCK)
    {
      return sdmmc_res(OS_TYPE_MISMATCH);
    }
  if (dev->family_config == NULL || dev->runtime == NULL)
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }
  /* Rule 5: CMD11 1.8V signaling is not wired in os_sdmmc_hc_backend_ops. */
  if (caps->supports_1v8_signaling)
    {
      return sdmmc_res(OS_UNSUPPORTED);
    }
  if ((caps->max_bus_width != OS_SDMMC_BUS_WIDTH_1B &&
       caps->max_bus_width != OS_SDMMC_BUS_WIDTH_4B &&
       caps->max_bus_width != OS_SDMMC_BUS_WIDTH_8B) ||
      caps->media_policy > OS_SDMMC_MEDIA_EMMC_ONLY ||
      caps->max_data_bytes == 0u ||
      (caps->max_data_bytes % OS_SDMMC_SECTOR_BYTES) != 0u)
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }
  if ((caps->media_policy == OS_SDMMC_MEDIA_SD_ONLY &&
       caps->max_bus_width == OS_SDMMC_BUS_WIDTH_8B) ||
      (caps->has_card_detect_irq && !caps->has_card_detect))
    {
      return sdmmc_res(OS_CONFIG_CONFLICT);
    }

  ops = hc->ops;
  if (ops->acquire_bus_hw == NULL || ops->release_bus_hw == NULL ||
      ops->set_bus == NULL || ops->power_up_clocks == NULL ||
      ops->power_off == NULL || ops->get_slot_signals == NULL ||
      ops->exec_cmd == NULL || ops->wait_busy == NULL ||
      ops->abort_halt == NULL)
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }

  /* Common fcfg bounds (max_hz, rx_mode == tx_mode, bounce_buf/bytes) are
   * enforced by os_block_backend_register(); verify SDMMC transport ops here.
   */
  fcfg = (const os_block_family_config_t *)(uintptr_t)dev->family_config;
  switch (fcfg->dma.tx_mode)
    {
      case OS_TRANSPORT_POLL:
        return ops->xfer_poll != NULL ? OS_RESULT_OK
                                      : sdmmc_res(OS_INVALID_ARGUMENT);
      case OS_TRANSPORT_IRQ:
        return ops->xfer_irq != NULL ? OS_RESULT_OK
                                     : sdmmc_res(OS_INVALID_ARGUMENT);
      case OS_TRANSPORT_DMA:
#if defined(__NuttX__) && !defined(CONFIG_OS_DMA)
        return sdmmc_res(OS_UNSUPPORTED);
#else
        return (ops->xfer_dma != NULL &&
                (fcfg->dma.tx_max_step_bytes == 0u ||
                 fcfg->dma.tx_max_step_bytes >= OS_SDMMC_SECTOR_BYTES) &&
                (fcfg->dma.rx_max_step_bytes == 0u ||
                 fcfg->dma.rx_max_step_bytes >= OS_SDMMC_SECTOR_BYTES))
                 ? OS_RESULT_OK : sdmmc_res(OS_INVALID_ARGUMENT);
#endif
      default:
        return sdmmc_res(OS_INVALID_ARGUMENT);
    }
}

os_result os_sdmmc_slot_init(os_sdmmc_slot *slot, const os_device_desc *dev,
                             os_sdmmc_hc_backend *hc,
                             const os_sdmmc_slot_caps *caps)
{
  os_sdmmc_slot_caps caps_copy;
  sdmmc_sync_priv *priv;
  os_block_port *port;
  sem_t pre_sem;
  uint16_t reg_slot;
  uint32_t pending_ev = 0u;
  bool resetting = false;
  irqstate_t rflags;
  irqstate_t sflags;

  OS_TRY(sdmmc_validate_slot_init(slot, dev, hc, caps));
  caps_copy = *caps;
  priv = sdmmc_slot_priv(slot);

  if (nxsem_init(&pre_sem, 0, 0) != 0)
    {
      return sdmmc_res(OS_NO_MEMORY);
    }
  (void)nxsem_set_protocol(&pre_sem, SEM_PRIO_NONE);

  /* [W4-SD-P1-1] Serialize first-time/post-reset init, duplicate rejection
   * (OS_BUSY without tearing down an active slot), and registry publish under
   * g_sdmmc_registry.lock -> priv->lock BEFORE os_block_backend_register().
   */
  rflags = spin_lock_irqsave(&g_sdmmc_registry.lock);
  if (g_sdmmc_registry.resetting ||
      sdmmc_node_in_reg_locked(&priv->reg_node) ||
      SDMMC_IS_LIVE(SDMMC_LD(&priv->state)))
    {
      spin_unlock_irqrestore(&g_sdmmc_registry.lock, rflags);
      (void)nxsem_destroy(&pre_sem);
      return sdmmc_res(OS_BUSY);
    }
  if (g_sdmmc_registry.next_slot == UINT16_MAX)
    {
      spin_unlock_irqrestore(&g_sdmmc_registry.lock, rflags);
      (void)nxsem_destroy(&pre_sem);
      return sdmmc_res(OS_NO_MEMORY);
    }

  if (!SDMMC_HAS_LOCK(SDMMC_LD(&priv->state)))
    {
      spin_lock_init(&priv->lock);
      priv->reg_node.next = NULL;
      priv->reg_node.slot = 0u;
      os_typed_drain_init(&priv->notify_ref);
      priv->flags = 0u;
      priv->cleaning = false;
      SDMMC_ST(&priv->state, (uint32_t)SDMMC_SLOT_RESETTING);
    }

  sflags = spin_lock_irqsave(&priv->lock);
  if (priv->cleaning || SDMMC_IS_LIVE(SDMMC_LD(&priv->state)) ||
      !os_typed_drain_is_idle_locked(&priv->notify_ref))
    {
      spin_unlock_irqrestore(&priv->lock, sflags);
      spin_unlock_irqrestore(&g_sdmmc_registry.lock, rflags);
      (void)nxsem_destroy(&pre_sem);
      return sdmmc_res(OS_BUSY);
    }

  memset(slot, 0, offsetof(struct os_sdmmc_slot, sync_storage));
  priv->xfer_done_sem = pre_sem;
  slot->block_hw.ops = &k_sdmmc_block_ops;
  slot->dev = dev;
  slot->hc = hc;
  slot->caps = caps_copy;
  slot->info.sector_bytes = OS_SDMMC_SECTOR_BYTES;
  slot->info.flags = caps_copy.removable ? OS_BLOCK_FLAG_REMOVABLE : 0u;
  priv->xfer_state = (uint8_t)SDMMC_XFER_IDLE;
  priv->xfer_status = OS_RESULT_OK;
  SDMMC_ST(&priv->abort_kind, (uint8_t)SDMMC_ABORT_NONE);
  priv->flags = 0u;
  priv->cleaning = false;
  os_typed_drain_init(&priv->notify_ref);

  reg_slot = (uint16_t)(g_sdmmc_registry.next_slot + 1u);
  g_sdmmc_registry.next_slot = reg_slot;
  priv->reg_node.slot = reg_slot;
  priv->reg_node.next = g_sdmmc_registry.head;
  g_sdmmc_registry.head = &priv->reg_node;

  SDMMC_ST(&priv->state, (uint32_t)SDMMC_SLOT_PARKED);
  spin_unlock_irqrestore(&priv->lock, sflags);
  spin_unlock_irqrestore(&g_sdmmc_registry.lock, rflags);

  os_block_register_reset_hook(&g_sdmmc_reset_hook);

#ifndef __NuttX__
  {
    os_sdmmc_host_block_reg_fn hook = SDMMC_LD(&g_sdmmc_host_block_reg_hook);
    port = hook != NULL ? hook(dev, &slot->block_hw, slot)
                        : os_block_backend_register(dev, &slot->block_hw);
  }
#else
  port = os_block_backend_register(dev, &slot->block_hw);
#endif

  if (port == NULL)
    {
      if (sdmmc_unlink_if_not_resetting(&priv->reg_node, &resetting))
        {
          /* Caller owns hc->ops->deinit_hw(hc) on slot_init failure. */
          sdmmc_cleanup_slot_resources(slot, false);
          return sdmmc_res(OS_INVALID_ARGUMENT);
        }
      return sdmmc_res(OS_UNAVAILABLE);
    }

  sflags = spin_lock_irqsave(&priv->lock);
  if (!SDMMC_IS_LIVE(SDMMC_LD(&priv->state)))
    {
      spin_unlock_irqrestore(&priv->lock, sflags);
      return sdmmc_res(OS_UNAVAILABLE);
    }
  slot->block_port = port;
  pending_ev = ((priv->flags & SDMMC_FLAG_PENDING_CD_REM) != 0u
                  ? OS_BLOCK_EV_MEDIA_REMOVED : 0u) |
               ((priv->flags & SDMMC_FLAG_PENDING_CD_INS) != 0u
                  ? OS_BLOCK_EV_MEDIA_INSERTED : 0u);
  priv->flags &= (uint8_t)~(SDMMC_FLAG_PENDING_CD_REM |
                            SDMMC_FLAG_PENDING_CD_INS);
  if (pending_ev != 0u && !os_typed_drain_try_enter_locked(&priv->notify_ref))
    {
      pending_ev = 0u;
    }
  spin_unlock_irqrestore(&priv->lock, sflags);

  if (pending_ev != 0u)
    {
      os_block_backend_notify_event(port, pending_ev);
      os_typed_drain_leave(&priv->notify_ref, &priv->lock);
    }
  return OS_RESULT_OK;
}

/* [W4-SD-P2-1] O(1) atomic-state + priv->lock gate; zero global list scan. */
void os_sdmmc_hc_notify_xfer_done(os_sdmmc_slot *slot, os_result status)
{
  irqstate_t flags;
  sdmmc_sync_priv *priv = sdmmc_try_lock_live(slot, true, &flags);
  bool wake;

  if (priv == NULL)
    {
      return;
    }
  wake = sdmmc_finish_xfer_locked(priv, status);
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake)
    {
      (void)nxsem_post(&priv->xfer_done_sem);
    }
  os_typed_drain_leave(&priv->notify_ref, &priv->lock);
}

void os_sdmmc_hc_notify_card_detect(os_sdmmc_slot *slot, bool inserted)
{
  irqstate_t flags;
  sdmmc_sync_priv *priv = sdmmc_try_lock_live(slot, false, &flags);
  os_sdmmc_hc_backend *hc;
  os_block_port *port;
  bool wake_xfer;

  if (priv == NULL)
    {
      return;
    }
  if (!slot->caps.has_card_detect || !slot->caps.has_card_detect_irq ||
      !os_typed_drain_try_enter_locked(&priv->notify_ref))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return;
    }

  hc = slot->hc;
  port = slot->block_port;
  (void)sdmmc_invalidate_media_locked(slot, priv, true);
  if (port == NULL)
    {
      priv->flags |= inserted ? SDMMC_FLAG_PENDING_CD_INS
                              : SDMMC_FLAG_PENDING_CD_REM;
    }
  wake_xfer = sdmmc_finish_xfer_locked(priv, sdmmc_res(OS_MEDIA_CHANGED));
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake_xfer)
    {
      (void)nxsem_post(&priv->xfer_done_sem);
    }
  if (hc->ops != NULL && hc->ops->wake_waiters != NULL)
    {
      hc->ops->wake_waiters(hc);
    }
  if (port != NULL)
    {
      os_block_backend_notify_event(
          port, inserted ? OS_BLOCK_EV_MEDIA_INSERTED
                         : OS_BLOCK_EV_MEDIA_REMOVED);
    }
  os_typed_drain_leave(&priv->notify_ref, &priv->lock);
}
