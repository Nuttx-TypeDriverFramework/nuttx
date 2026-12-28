#include <nuttx/config.h>

#include "sdmmc_internal.h"
#include <string.h>

static uint32_t g_sdmmc_init_gen_seq;
static os_block_reset_hook g_sdmmc_reset_hook = { NULL, os_sdmmc_reset_all };

/* =========================================================================
 * Slot Registry Unlink & Reset All
 * ========================================================================= */

static bool sdmmc_unlink_if_matching(os_typed_reg_node *target, uint32_t my_gen)
{
  irqstate_t flags = spin_lock_irqsave(&g_sdmmc_registry.lock);
  os_typed_reg_node **pp;
  bool found = false;

  if (!g_sdmmc_registry.resetting)
    {
      for (pp = &g_sdmmc_registry.head; *pp != NULL; pp = &(*pp)->next)
        {
          if (*pp == target)
            {
              sdmmc_sync_priv *priv =
                OS_CONTAINER_OF(target, sdmmc_sync_priv, reg_node);
              irqstate_t sflags = spin_lock_irqsave(&priv->lock);

              if (priv->init_gen == my_gen)
                {
                  priv->cleaning = true;
                  SDMMC_ST(&priv->state, (uint32_t)SDMMC_SLOT_RESETTING);
                  *pp = target->next;
                  target->next = NULL;
                  target->slot = 0u;
                  found = true;
                }
              spin_unlock_irqrestore(&priv->lock, sflags);
              break;
            }
        }
    }
  spin_unlock_irqrestore(&g_sdmmc_registry.lock, flags);
  return found;
}

static void sdmmc_abort_initing_slot(sdmmc_sync_priv *priv)
{
  os_typed_waiter *ready;
  irqstate_t rflags = spin_lock_irqsave(&g_sdmmc_registry.lock);

  __atomic_store_n(&priv->slot_state, (uint8_t)OS_TYPED_SLOT_EMPTY,
                   __ATOMIC_RELEASE);
  ready = os_typed_drain_leave_locked(&g_sdmmc_registry.initing_ref);
  spin_unlock_irqrestore(&g_sdmmc_registry.lock, rflags);
  os_typed_drain_post(ready);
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
  g_sdmmc_registry.resetting = true;
  os_typed_drain_wait_locked(&g_sdmmc_registry.initing_ref,
                             &g_sdmmc_registry.lock, &flags);
  cur = g_sdmmc_registry.head;
  g_sdmmc_registry.head = NULL;
  g_sdmmc_registry.next_slot = 0u;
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
 * os_block_backend_ops Implementation
 * ========================================================================= */

static void sdmmc_end_media_op(os_sdmmc_slot *slot, bool clear_abort,
                               bool keep_media)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  irqstate_t flags = spin_lock_irqsave(&priv->lock);
  os_typed_waiter *ready;

  if (clear_abort)
    {
      sdmmc_clear_abort_locked(slot, priv, keep_media);
    }
  ready = os_typed_drain_leave_locked(&priv->notify_ref);
  spin_unlock_irqrestore(&priv->lock, flags);
  os_typed_drain_post(ready);
}

static os_result sdmmc_begin_media_op(os_sdmmc_slot *slot, bool *out_wp,
                                      sdmmc_media_snap *out_snap)
{
  irqstate_t flags;
  sdmmc_sync_priv *priv = sdmmc_try_lock_live(slot, true, &flags);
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
  else if ((priv->flags & SDMMC_FLAG_DMA_UNQUIESCED) != 0u)
    {
      res = sdmmc_res(OS_IO_ERROR);
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  if (res.code != OS_OK)
    {
      sdmmc_end_media_op(slot, false, false);
      return res;
    }

  res = sdmmc_read_slot_signals(slot, &present, out_wp);
  if (res.code != OS_OK || !present)
    {
      if (res.code == OS_OK)
        {
          sdmmc_mark_card_removed(slot);
          res = sdmmc_res(OS_MEDIA_CHANGED);
        }
      sdmmc_end_media_op(slot, true, false);
      return res;
    }

  if (out_snap != NULL)
    {
      flags = spin_lock_irqsave(&priv->lock);
      if (!SDMMC_IS_LIVE(SDMMC_LD(&priv->state)))
        {
          sdmmc_clear_abort_locked(slot, priv, false);
          spin_unlock_irqrestore(&priv->lock, flags);
          sdmmc_end_media_op(slot, false, false);
          return sdmmc_res(OS_UNAVAILABLE);
        }
      if (!SDMMC_LD(&slot->card_initialized) ||
          SDMMC_LD(&priv->abort_kind) == (uint8_t)SDMMC_ABORT_MEDIA_CHANGED)
        {
          sdmmc_clear_abort_locked(slot, priv, false);
          spin_unlock_irqrestore(&priv->lock, flags);
          sdmmc_end_media_op(slot, false, false);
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

static void sdmmc_reset_card_fields(os_sdmmc_slot *slot)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  irqstate_t flags;
  uint32_t live_gen;

  flags = spin_lock_irqsave(&priv->lock);
  priv->flags &= (uint8_t)~(SDMMC_FLAG_CSD_WRITE_PROTECT |
                            SDMMC_FLAG_CARD_BUSY_PENDING |
                            SDMMC_FLAG_ERASE_SEQ_PENDING);
  live_gen = slot->info.media_generation;
  slot->rca = 0u;
  SDMMC_ST(&slot->card_initialized, false);
  slot->high_capacity_lba = false;
  slot->supports_cmd23 = false;
  slot->emmc_supports_trim = false;
  memset(&slot->info, 0, sizeof(slot->info));
  slot->info.sector_bytes = OS_SDMMC_SECTOR_BYTES;
  slot->info.media_generation = live_gen;
  if (slot->caps.removable)
    {
      slot->info.flags |= OS_BLOCK_FLAG_REMOVABLE;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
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

static void sdmmc_init_staged_info(const os_sdmmc_slot *slot,
                                   os_block_info *staged_info)
{
  memset(staged_info, 0, sizeof(*staged_info));
  staged_info->sector_bytes = OS_SDMMC_SECTOR_BYTES;
  if (slot->caps.removable)
    {
      staged_info->flags |= OS_BLOCK_FLAG_REMOVABLE;
    }
}

static os_result sdmmc_enumerate_card(os_sdmmc_slot *slot,
                                      os_deadline deadline,
                                      os_block_info *staged_info)
{
  os_sdmmc_bus_config bcfg;
  bool sd_no_resp = false;
  bool mmc_no_resp = false;
  os_result res;

  sdmmc_reset_card_fields(slot);
  sdmmc_init_staged_info(slot, staged_info);
  OS_TRY(sdmmc_apply_bus(slot, &bcfg, staged_info, SDMMC_IDENT_HZ,
                         OS_SDMMC_BUS_WIDTH_1B, OS_SDMMC_TIMING_IDENT, false));
  OS_TRY(sdmmc_norm_res(slot->hc->ops->power_up_clocks(slot->hc)));
  OS_TRY(sdmmc_warm_reset_quiesce(slot, deadline));

  if (slot->caps.media_policy == OS_SDMMC_MEDIA_SD_ONLY)
    {
      return sdmmc_init_sd(slot, deadline, staged_info, &sd_no_resp);
    }
  if (slot->caps.media_policy == OS_SDMMC_MEDIA_EMMC_ONLY)
    {
      return sdmmc_init_mmc(slot, deadline, staged_info, &mmc_no_resp);
    }

  res = sdmmc_init_sd(slot, deadline, staged_info, &sd_no_resp);
  if (res.code != OS_OK && res.code != OS_CANCELLED &&
      res.code != OS_MEDIA_CHANGED &&
      !sdmmc_flag_test(slot, SDMMC_FLAG_DMA_UNQUIESCED) &&
      (sd_no_resp || res.code == OS_NO_MEDIA || res.code == OS_TIMEOUT) &&
      sdmmc_check_deadline(slot, deadline).code == OS_OK)
    {
      slot->hc->ops->power_off(slot->hc);
      sdmmc_reset_card_fields(slot);
      sdmmc_init_staged_info(slot, staged_info);
      OS_TRY(sdmmc_apply_bus(slot, &bcfg, staged_info, SDMMC_IDENT_HZ,
                             OS_SDMMC_BUS_WIDTH_1B, OS_SDMMC_TIMING_IDENT,
                             false));
      OS_TRY(sdmmc_norm_res(slot->hc->ops->power_up_clocks(slot->hc)));
      res = sdmmc_init_mmc(slot, deadline, staged_info, &mmc_no_resp);
    }
  return res;
}

static os_result sdmmc_block_open(os_block_backend *hw, os_deadline deadline,
                                  uint32_t *out_media_gen)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  sdmmc_sync_priv *priv;
  os_sdmmc_hc_backend *hc;
  os_block_info staged_info;
  bool wp = false;
  bool need_enum;
  bool was_acquired;
  irqstate_t flags;
  os_result res;

  if (out_media_gen == NULL)
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }
  *out_media_gen = 0u;

  priv = sdmmc_try_lock_live(slot, true, &flags);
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
      os_typed_drain_leave(&priv->notify_ref, &priv->lock);
      return sdmmc_norm_res(res);
    }

  sdmmc_flag_update(slot, SDMMC_FLAG_DMA_UNQUIESCED, false);
  sdmmc_flag_update(slot, SDMMC_FLAG_BUS_ACQUIRED, true);
  res = sdmmc_require_present(slot, &wp, true);
  if (res.code != OS_OK)
    {
      goto fail_rollback;
    }

  if (need_enum)
    {
      res = sdmmc_enumerate_card(slot, deadline, &staged_info);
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
  if ((priv->flags & SDMMC_FLAG_DMA_UNQUIESCED) != 0u)
    {
      res = sdmmc_res(OS_IO_ERROR);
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
      uint32_t next_gen = sdmmc_next_media_gen(slot->info.media_generation);
      uint32_t keep_removable =
        slot->info.flags & (uint32_t)OS_BLOCK_FLAG_REMOVABLE;

      slot->info = staged_info;
      slot->info.media_generation = next_gen;
      slot->info.flags |= keep_removable | OS_BLOCK_FLAG_MEDIA_PRESENT;
      SDMMC_ST(&slot->card_initialized, true);
    }
  sdmmc_apply_ro_locked(
      slot, wp || (priv->flags & SDMMC_FLAG_CSD_WRITE_PROTECT) != 0u);
  SDMMC_ST(&priv->state, (uint32_t)SDMMC_SLOT_READY);
  *out_media_gen = slot->info.media_generation;
  spin_unlock_irqrestore(&priv->lock, flags);
  os_typed_drain_leave(&priv->notify_ref, &priv->lock);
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
                                SDMMC_FLAG_CSD_WRITE_PROTECT |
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
  os_typed_drain_leave(&priv->notify_ref, &priv->lock);
  return res;
}

static void sdmmc_block_close(os_block_backend *hw)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  sdmmc_sync_priv *priv;
  os_sdmmc_hc_backend *hc;
  bool was_acquired;
  irqstate_t flags;

  priv = sdmmc_try_lock_live(slot, true, &flags);
  if (priv == NULL)
    {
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
  os_typed_drain_leave(&priv->notify_ref, &priv->lock);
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

  if (!__atomic_load_n(&priv->lock_ready, __ATOMIC_ACQUIRE))
    {
      return;
    }
  flags = spin_lock_irqsave(&priv->lock);
  if (!os_typed_dev_is_ready_acq(&priv->slot_state) ||
      !SDMMC_IS_LIVE(SDMMC_LD(&priv->state)))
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
  sdmmc_sync_priv *priv = sdmmc_try_lock_live(slot, true, &flags);
  os_result res;
  bool present = false;
  bool wp = false;
  bool bus_on;
  bool dma_unquiesced;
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
  dma_unquiesced = (priv->flags & SDMMC_FLAG_DMA_UNQUIESCED) != 0u;
  was_init = SDMMC_LD(&slot->card_initialized);
  rca_snap = slot->rca;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (bus_on)
    {
      if (allow_bus_xfer && dma_unquiesced)
        {
          os_typed_drain_leave(&priv->notify_ref, &priv->lock);
          return sdmmc_res(OS_IO_ERROR);
        }

      res = sdmmc_read_slot_signals(slot, &present, &wp);
      if (res.code != OS_OK)
        {
          os_typed_drain_leave(&priv->notify_ref, &priv->lock);
          return res;
        }

      if (present && was_init && allow_bus_xfer &&
          sdmmc_needs_cmd13_liveness(slot))
        {
          bool alive = false;

          res = sdmmc_probe_card_alive_cmd13(slot, rca_snap, deadline, &alive);
          if (res.code != OS_OK)
            {
              os_typed_drain_leave(&priv->notify_ref, &priv->lock);
              return res;
            }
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
      os_typed_drain_leave(&priv->notify_ref, &priv->lock);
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
  os_typed_drain_leave(&priv->notify_ref, &priv->lock);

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
  sdmmc_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL)
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }
  memset(out, 0, sizeof(*out));
  priv = sdmmc_try_lock_live(slot, false, &flags);
  if (priv == NULL)
    {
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
  bool keep_media = false;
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
      res = sdmmc_res(OS_PERMISSION_DENIED);
      keep_media = true;
      goto out_unpin;
    }

  res = sdmmc_validate_wire_span(&snap, start_lba, (uint64_t)sector_count);
  if (res.code != OS_OK)
    {
      keep_media = true;
      goto out_unpin;
    }

  res = sdmmc_await_card_ready(slot, deadline, false);
  if (res.code == OS_OK)
    {
      fcfg = sdmmc_slot_fcfg(slot);
      mode = is_write ? fcfg->dma.tx_mode : fcfg->dma.rx_mode;
      if (mode == OS_TRANSPORT_DMA)
        {
#ifdef CONFIG_OS_DMA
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

out_unpin:
  if (res.code == OS_MEDIA_CHANGED)
    {
      SDMMC_ST(&slot->card_initialized, false);
    }
  sdmmc_end_media_op(slot, true, keep_media);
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
  if (res.code == OS_MEDIA_CHANGED)
    {
      SDMMC_ST(&slot->card_initialized, false);
    }
  sdmmc_end_media_op(slot, true, false);
  return res;
}

static os_result sdmmc_block_trim(os_block_backend *hw, uint64_t start_lba,
                                  uint64_t sector_count, os_deadline deadline)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  sdmmc_media_snap snap;
  os_sdmmc_cmd cmd;
  bool wp = false;
  bool keep_media = false;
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
      keep_media = true;
      goto out_unpin;
    }

  res = sdmmc_await_card_ready(slot, deadline, true);
  if (res.code != OS_OK)
    {
      goto out_unpin;
    }

  first_wire = sdmmc_wire_addr(snap.high_capacity_lba, start_lba);
  last_wire = sdmmc_wire_addr(snap.high_capacity_lba,
                              start_lba + sector_count - 1ULL);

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
  goto out_unpin;

fail_recover:
  res = sdmmc_recover_after_trim_error(slot, deadline, res);
out_unpin:
  if (res.code == OS_MEDIA_CHANGED)
    {
      SDMMC_ST(&slot->card_initialized, false);
    }
  sdmmc_end_media_op(slot, true, keep_media);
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
  OS_TRY(os_typed_validate_reg_dev(dev, OS_FAMILY_BLOCK, OS_DOMAIN_STORAGE));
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
#ifndef CONFIG_OS_DMA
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
  os_typed_waiter *ready;
  os_result reg_res;
  uint16_t err_code = OS_OK;
  uint16_t reg_slot;
  uint32_t my_gen;
  irqstate_t rflags;
  irqstate_t sflags;

  OS_TRY(sdmmc_validate_slot_init(slot, dev, hc, caps));
  caps_copy = *caps;
  priv = sdmmc_slot_priv(slot);

  rflags = spin_lock_irqsave(&g_sdmmc_registry.lock);
  if (g_sdmmc_registry.resetting)
    {
      spin_unlock_irqrestore(&g_sdmmc_registry.lock, rflags);
      return sdmmc_res(OS_UNAVAILABLE);
    }
  if (__atomic_load_n(&priv->slot_state, __ATOMIC_RELAXED) !=
      (uint8_t)OS_TYPED_SLOT_EMPTY)
    {
      spin_unlock_irqrestore(&g_sdmmc_registry.lock, rflags);
      return sdmmc_res(OS_BUSY);
    }
  if (g_sdmmc_registry.next_slot == UINT16_MAX)
    {
      spin_unlock_irqrestore(&g_sdmmc_registry.lock, rflags);
      return sdmmc_res(OS_NO_MEMORY);
    }

  if (!__atomic_load_n(&priv->lock_ready, __ATOMIC_RELAXED))
    {
      spin_lock_init(&priv->lock);
      priv->reg_node.next = NULL;
      priv->reg_node.slot = 0u;
      os_typed_drain_init(&priv->notify_ref);
      priv->flags = 0u;
      priv->cleaning = false;
      SDMMC_ST(&priv->state, (uint32_t)SDMMC_SLOT_RESETTING);
      __atomic_store_n(&priv->lock_ready, true, __ATOMIC_RELEASE);
    }
  else
    {
      sflags = spin_lock_irqsave(&priv->lock);
      if (priv->cleaning || SDMMC_IS_LIVE(SDMMC_LD(&priv->state)) ||
          !os_typed_drain_is_idle_locked(&priv->notify_ref))
        {
          spin_unlock_irqrestore(&priv->lock, sflags);
          spin_unlock_irqrestore(&g_sdmmc_registry.lock, rflags);
          return sdmmc_res(OS_BUSY);
        }
      spin_unlock_irqrestore(&priv->lock, sflags);
    }

  if (!os_typed_drain_try_enter_locked(&g_sdmmc_registry.initing_ref))
    {
      spin_unlock_irqrestore(&g_sdmmc_registry.lock, rflags);
      return sdmmc_res(OS_BUSY);
    }
  __atomic_store_n(&priv->slot_state, (uint8_t)OS_TYPED_SLOT_INITING,
                   __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&g_sdmmc_registry.lock, rflags);

  if (nxsem_init(&priv->xfer_done_sem, 0, 0) != 0)
    {
      sdmmc_abort_initing_slot(priv);
      return sdmmc_res(OS_NO_MEMORY);
    }
  (void)nxsem_set_protocol(&priv->xfer_done_sem, SEM_PRIO_NONE);
  my_gen = os_typed_seq_bump_nonzero_u32_atomic(&g_sdmmc_init_gen_seq);

  rflags = spin_lock_irqsave(&g_sdmmc_registry.lock);
  if (g_sdmmc_registry.resetting)
    {
      err_code = OS_UNAVAILABLE;
    }
  else if (g_sdmmc_registry.next_slot == UINT16_MAX)
    {
      err_code = OS_NO_MEMORY;
    }
  if (err_code != OS_OK)
    {
      spin_unlock_irqrestore(&g_sdmmc_registry.lock, rflags);
      (void)nxsem_destroy(&priv->xfer_done_sem);
      sdmmc_abort_initing_slot(priv);
      return sdmmc_res(err_code);
    }

  sflags = spin_lock_irqsave(&priv->lock);
  memset(slot, 0, offsetof(struct os_sdmmc_slot, sync_storage));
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
  if (!os_typed_drain_try_enter_locked(&priv->notify_ref))
    {
      memset(slot, 0, offsetof(struct os_sdmmc_slot, sync_storage));
      spin_unlock_irqrestore(&priv->lock, sflags);
      spin_unlock_irqrestore(&g_sdmmc_registry.lock, rflags);
      (void)nxsem_destroy(&priv->xfer_done_sem);
      sdmmc_abort_initing_slot(priv);
      return sdmmc_res(OS_UNAVAILABLE);
    }

  priv->init_gen = my_gen;
  reg_slot = (uint16_t)(g_sdmmc_registry.next_slot + 1u);
  g_sdmmc_registry.next_slot = reg_slot;
  priv->reg_node.slot = reg_slot;
  priv->reg_node.next = g_sdmmc_registry.head;
  g_sdmmc_registry.head = &priv->reg_node;
  SDMMC_ST(&priv->state, (uint32_t)SDMMC_SLOT_PARKED);
  __atomic_store_n(&priv->slot_state, (uint8_t)OS_TYPED_SLOT_READY,
                   __ATOMIC_RELEASE);
  ready = os_typed_drain_leave_locked(&g_sdmmc_registry.initing_ref);
  spin_unlock_irqrestore(&priv->lock, sflags);
  spin_unlock_irqrestore(&g_sdmmc_registry.lock, rflags);
  os_typed_drain_post(ready);

  os_block_register_reset_hook(&g_sdmmc_reset_hook);

  reg_res = os_block_register_device(dev, &slot->block_hw);

  if (reg_res.code != OS_OK)
    {
      bool unlinked = sdmmc_unlink_if_matching(&priv->reg_node, my_gen);
      os_typed_drain_leave(&priv->notify_ref, &priv->lock);
      if (unlinked)
        {
          sdmmc_cleanup_slot_resources(slot, false);
          return sdmmc_norm_res(reg_res);
        }
      return sdmmc_res(OS_UNAVAILABLE);
    }

  sflags = spin_lock_irqsave(&priv->lock);
  if (priv->init_gen != my_gen || !SDMMC_IS_LIVE(SDMMC_LD(&priv->state)))
    {
      spin_unlock_irqrestore(&priv->lock, sflags);
      os_typed_drain_leave(&priv->notify_ref, &priv->lock);
      return sdmmc_res(OS_UNAVAILABLE);
    }
  port = __atomic_load_n(&slot->block_hw.owner, __ATOMIC_ACQUIRE);
  if (port == NULL)
    {
      bool unlinked;
      spin_unlock_irqrestore(&priv->lock, sflags);
      unlinked = sdmmc_unlink_if_matching(&priv->reg_node, my_gen);
      os_typed_drain_leave(&priv->notify_ref, &priv->lock);
      if (unlinked)
        {
          sdmmc_cleanup_slot_resources(slot, false);
        }
      return sdmmc_res(OS_UNAVAILABLE);
    }

  slot->block_port = port;
  spin_unlock_irqrestore(&priv->lock, sflags);

  os_typed_drain_leave(&priv->notify_ref, &priv->lock);
  return OS_RESULT_OK;
}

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
  port = sdmmc_resolve_block_port_locked(slot);
  (void)sdmmc_invalidate_media_locked(slot, priv, true);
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
