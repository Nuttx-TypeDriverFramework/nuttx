#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#include <drivers/typed/sdmmc/sdmmc_internal.h>
#include <string.h>

static spinlock_t g_sdmmc_list_lock = SP_UNLOCKED;
static os_sdmmc_slot *g_sdmmc_slots_head;

static inline uint32_t sdmmc_next_media_gen(uint32_t gen)
{
  uint32_t next = gen + 1u;
  return next == 0u ? 1u : next;
}

static void sdmmc_cleanup_slot_resources(os_sdmmc_slot *slot)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  os_sdmmc_hc_backend *hc;
  bool was_acquired = false;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  hc = slot->hc;
  was_acquired = priv->bus_acquired;
  priv->bus_acquired = false;
  priv->opening = false;
  priv->xfer_active = false;
  priv->xfer_launching = false;
  priv->xfer_done_pending = false;
  priv->media_abort_pending = false;
  priv->card_busy_pending = false;
  priv->erase_seq_pending = false;
  slot->abort_requested = false;
  slot->card_initialized = false;
  slot->block_port = NULL;
  slot->hc = NULL;
  slot->dev = NULL;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (was_acquired && hc != NULL && hc->ops != NULL)
    {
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

  /* Tear down hardware IRQs / EXTI debounce workers BEFORE destroying
   * xfer_done_sem so no in-flight ISR/worker can post a destroyed semaphore.
   */
  if (hc != NULL && hc->ops != NULL && hc->ops->deinit_hw != NULL)
    {
      hc->ops->deinit_hw(hc);
    }

  (void)nxsem_destroy(&priv->xfer_done_sem);
}

static void sdmmc_detach_if_tracked(os_sdmmc_slot *slot)
{
  bool found = false;
  irqstate_t flags = spin_lock_irqsave(&g_sdmmc_list_lock);
  os_sdmmc_slot **pp = &g_sdmmc_slots_head;

  while (*pp != NULL)
    {
      if (*pp == slot)
        {
          *pp = sdmmc_slot_priv(slot)->next_slot;
          sdmmc_slot_priv(slot)->next_slot = NULL;
          found = true;
          break;
        }
      pp = &sdmmc_slot_priv(*pp)->next_slot;
    }

  spin_unlock_irqrestore(&g_sdmmc_list_lock, flags);

  if (found)
    {
      sdmmc_cleanup_slot_resources(slot);
    }
}

void os_sdmmc_reset_all(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_sdmmc_list_lock);
  os_sdmmc_slot *cur = g_sdmmc_slots_head;

  g_sdmmc_slots_head = NULL;
  spin_unlock_irqrestore(&g_sdmmc_list_lock, flags);

  while (cur != NULL)
    {
      os_sdmmc_slot *next = sdmmc_slot_priv(cur)->next_slot;
      sdmmc_slot_priv(cur)->next_slot = NULL;
      sdmmc_cleanup_slot_resources(cur);
      cur = next;
    }
}

static bool sdmmc_slot_is_tracked(const os_sdmmc_slot *slot)
{
  bool found = false;
  irqstate_t flags = spin_lock_irqsave(&g_sdmmc_list_lock);
  const os_sdmmc_slot *cur = g_sdmmc_slots_head;

  while (cur != NULL)
    {
      if (cur == slot)
        {
          found = true;
          break;
        }
      cur = ((const sdmmc_sync_priv *)(uintptr_t)cur->sync_storage)->next_slot;
    }

  spin_unlock_irqrestore(&g_sdmmc_list_lock, flags);
  return found;
}

/* [ARCH-B2-2] Single-source slot signal reader gated strictly by slot->caps:
 * - When !has_card_detect, raw card_present is ignored and present = true;
 * - When !has_write_protect, raw write_protected is ignored and wp = false.
 */
static os_result sdmmc_read_slot_signals(os_sdmmc_slot *slot,
                                         bool *out_present,
                                         bool *out_wp)
{
  bool raw_present = true;
  bool raw_wp = false;
  os_result res;

  res = slot->hc->ops->get_slot_signals(slot->hc, &raw_present, &raw_wp);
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
      uint32_t word_idx = 3u - (bit / 32u);
      uint32_t shift = bit % 32u;
      val = (val << 1u) | ((resp[word_idx] >> shift) & 1u);
      if (bit == lsb)
        {
          break;
        }
    }

  return val;
}

void sdmmc_extract_ascii_pnm(const uint32_t resp[4],
                             uint32_t msb,
                             uint32_t char_count,
                             char out_pnm[8])
{
  uint32_t i;
  uint32_t len;

  memset(out_pnm, 0, 8u);
  if (resp == NULL || char_count == 0u || char_count > 7u)
    {
      return;
    }

  for (i = 0u; i < char_count; i++)
    {
      uint32_t hi = msb - i * 8u;
      uint32_t lo = hi - 7u;
      uint8_t ch = (uint8_t)sdmmc_r2_bits(resp, hi, lo);
      out_pnm[i] = (ch >= 0x20u && ch <= 0x7Eu) ? (char)ch : ' ';
    }

  len = char_count;
  while (len > 0u && out_pnm[len - 1u] == ' ')
    {
      out_pnm[len - 1u] = '\0';
      len--;
    }
}

bool sdmmc_extract_csd_write_protect(const uint32_t csd[4])
{
  return (sdmmc_r2_bits(csd, 13u, 13u) != 0u) ||
         (sdmmc_r2_bits(csd, 12u, 12u) != 0u);
}

os_result sdmmc_parse_csd_v1_sectors(const uint32_t csd[4],
                                     uint64_t *out_sectors)
{
  uint32_t read_bl_len = sdmmc_r2_bits(csd, 83u, 80u);
  uint32_t c_size = sdmmc_r2_bits(csd, 73u, 62u);
  uint32_t c_size_mult = sdmmc_r2_bits(csd, 49u, 47u);
  uint64_t mult;
  uint64_t blocknr;
  uint64_t cap_bytes;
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

  mult = UINT64_C(1) << (c_size_mult + 2u);
  blocknr = (uint64_t)(c_size + 1u) * mult;
  cap_bytes = blocknr * (UINT64_C(1) << read_bl_len);
  sectors = cap_bytes / (uint64_t)OS_SDMMC_SECTOR_BYTES;
  if (sectors == 0u)
    {
      return sdmmc_res(OS_IO_ERROR);
    }

  *out_sectors = sectors;
  return OS_RESULT_OK;
}

/* [B2-2] Single-source abort status classifier:
 * Hotplug ISR (media_abort_pending) or card removal during an active post-open
 * operation (!opening && !card_initialized) always maps to OS_MEDIA_CHANGED;
 * only pure user os_block_abort maps to OS_CANCELLED.
 */
os_result sdmmc_abort_status(const os_sdmmc_slot *slot)
{
  sdmmc_sync_priv *priv;
  bool media_changed;
  irqstate_t flags;

  if (slot == NULL)
    {
      return sdmmc_res(OS_CANCELLED);
    }

  priv = (sdmmc_sync_priv *)(uintptr_t)slot->sync_storage;
  flags = spin_lock_irqsave(&priv->lock);
  media_changed = priv->media_abort_pending ||
                  (!priv->opening && !slot->card_initialized);
  spin_unlock_irqrestore(&priv->lock, flags);

  return sdmmc_res(media_changed ? OS_MEDIA_CHANGED : OS_CANCELLED);
}

static void sdmmc_clear_abort_flags(os_sdmmc_slot *slot)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  slot->abort_requested = false;
  priv->media_abort_pending = false;
  spin_unlock_irqrestore(&priv->lock, flags);
}

static os_result sdmmc_enter_media_op(os_sdmmc_slot *slot)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  bool media_gone = false;
  bool user_aborted = false;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  if (!slot->card_initialized || priv->media_abort_pending)
    {
      slot->abort_requested = false;
      priv->media_abort_pending = false;
      media_gone = true;
    }
  else if (slot->abort_requested)
    {
      slot->abort_requested = false;
      user_aborted = true;
    }

  spin_unlock_irqrestore(&priv->lock, flags);

  if (media_gone)
    {
      return sdmmc_res(OS_MEDIA_CHANGED);
    }
  if (user_aborted)
    {
      return sdmmc_res(OS_CANCELLED);
    }

  return OS_RESULT_OK;
}

os_result sdmmc_check_deadline(const os_sdmmc_slot *slot, os_deadline deadline)
{
  if (slot != NULL && slot->abort_requested)
    {
      return sdmmc_abort_status(slot);
    }

  if (deadline.monotonic_ns == 0u)
    {
      return sdmmc_res(OS_TIMEOUT);
    }

  if (deadline.monotonic_ns != UINT64_MAX &&
      os_typed_now_ns() >= deadline.monotonic_ns)
    {
      return sdmmc_res(OS_TIMEOUT);
    }

  return OS_RESULT_OK;
}

os_deadline sdmmc_clamp_deadline_ms(os_deadline outer, uint32_t cap_ms)
{
  uint64_t now_ns = os_typed_now_ns();
  uint64_t add_ns = (uint64_t)cap_ms * UINT64_C(1000000);
  uint64_t cap_ns = (now_ns <= UINT64_MAX - add_ns)
                      ? (now_ns + add_ns)
                      : UINT64_MAX;
  os_deadline d;

  d.monotonic_ns = (outer.monotonic_ns < cap_ns)
                     ? outer.monotonic_ns
                     : cap_ns;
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
      if (rem_us == 0u)
        {
          wait_us = 1u;
        }
      else if (rem_us < (uint64_t)wait_us)
        {
          wait_us = (uint32_t)rem_us;
        }
    }

  os_typed_sleep_us(wait_us);
}

os_result sdmmc_decode_r1_error(uint32_t r1, bool check_switch_err)
{
  uint32_t mask = check_switch_err
                    ? (SDMMC_R1_ERROR_MASK | SDMMC_R1_SWITCH_ERROR)
                    : SDMMC_R1_ERROR_MASK;
  uint32_t err = r1 & mask;

  if (err == 0u)
    {
      return OS_RESULT_OK;
    }

  if ((err & SDMMC_R1_WP_VIOLATION) != 0u)
    {
      return sdmmc_res_detail(OS_PERMISSION_DENIED, err);
    }

  if ((err & (SDMMC_R1_ADDR_OUT_OF_RANGE |
              SDMMC_R1_ADDRESS_MISALIGN |
              SDMMC_R1_BLOCK_LEN_ERR)) != 0u)
    {
      return sdmmc_res_detail(OS_INVALID_ARGUMENT, err);
    }

  return sdmmc_res_detail(OS_IO_ERROR, err);
}

os_result sdmmc_exec_cmd(os_sdmmc_slot *slot,
                         os_sdmmc_cmd *cmd,
                         os_deadline deadline)
{
  os_result res;

  OS_TRY(sdmmc_check_deadline(slot, deadline));
  memset(cmd->resp, 0, sizeof(cmd->resp));
  res = slot->hc->ops->exec_cmd(slot->hc,
                                cmd,
                                deadline,
                                &slot->abort_requested);
  if (res.code != OS_OK && slot->abort_requested)
    {
      return sdmmc_abort_status(slot);
    }

  return sdmmc_norm_res(res);
}

os_result sdmmc_send_app_cmd_prefix(os_sdmmc_slot *slot,
                                    uint32_t rca,
                                    os_deadline deadline,
                                    uint32_t *out_r1)
{
  os_sdmmc_cmd cmd55;
  os_result res;

  memset(&cmd55, 0, sizeof(cmd55));
  cmd55.cmd_index = SDMMC_CMD_APP_CMD;
  cmd55.resp_kind = OS_SDMMC_RESP_R1;
  cmd55.flags = OS_SDMMC_CMD_FLAG_NONE;
  cmd55.arg = rca << 16u;

  res = sdmmc_exec_cmd(slot, &cmd55, deadline);
  if (out_r1 != NULL)
    {
      *out_r1 = cmd55.resp[0];
    }
  if (res.code != OS_OK)
    {
      return res;
    }

  OS_TRY(sdmmc_decode_r1_error(cmd55.resp[0], false));
  if ((cmd55.resp[0] & SDMMC_R1_APP_CMD) == 0u)
    {
      return sdmmc_res_detail(OS_IO_ERROR, cmd55.resp[0]);
    }

  return OS_RESULT_OK;
}

os_result sdmmc_exec_acmd(os_sdmmc_slot *slot,
                          uint32_t rca,
                          os_sdmmc_cmd *acmd,
                          os_deadline deadline)
{
  OS_TRY(sdmmc_send_app_cmd_prefix(slot, rca, deadline, NULL));
  return sdmmc_exec_cmd(slot, acmd, deadline);
}

os_result sdmmc_cmd_go_idle(os_sdmmc_slot *slot, os_deadline deadline)
{
  os_sdmmc_cmd cmd;

  memset(&cmd, 0, sizeof(cmd));
  cmd.cmd_index = SDMMC_CMD_GO_IDLE_STATE;
  cmd.resp_kind = OS_SDMMC_RESP_NONE;
  cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
  cmd.arg = 0u;
  return sdmmc_exec_cmd(slot, &cmd, deadline);
}

os_result sdmmc_cmd_select_card(os_sdmmc_slot *slot, os_deadline deadline)
{
  os_sdmmc_cmd cmd;
  os_result res;

  memset(&cmd, 0, sizeof(cmd));
  cmd.cmd_index = SDMMC_CMD_SELECT_CARD;
  cmd.resp_kind = OS_SDMMC_RESP_R1B;
  cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
  cmd.arg = slot->rca << 16u;
  OS_TRY(sdmmc_exec_cmd(slot, &cmd, deadline));
  OS_TRY(sdmmc_decode_r1_error(cmd.resp[0], false));

  res = slot->hc->ops->wait_busy(slot->hc, deadline, &slot->abort_requested);
  if (res.code != OS_OK)
    {
      return slot->abort_requested
               ? sdmmc_abort_status(slot)
               : sdmmc_norm_res(res);
    }

  return OS_RESULT_OK;
}

os_result sdmmc_cmd_set_blocklen_512(os_sdmmc_slot *slot, os_deadline deadline)
{
  os_sdmmc_cmd cmd;

  memset(&cmd, 0, sizeof(cmd));
  cmd.cmd_index = SDMMC_CMD_SET_BLOCKLEN;
  cmd.resp_kind = OS_SDMMC_RESP_R1;
  cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
  cmd.arg = OS_SDMMC_SECTOR_BYTES;
  OS_TRY(sdmmc_exec_cmd(slot, &cmd, deadline));
  return sdmmc_decode_r1_error(cmd.resp[0], false);
}

static os_result check_cpu_window_access(const uint8_t *tx_buf,
                                         const uint8_t *rx_buf,
                                         uint32_t len)
{
  const os_memory_window *windows = NULL;
  uint32_t window_count = 0u;
  uint32_t i;

  if (len == 0u)
    {
      return OS_RESULT_OK;
    }

  if (tx_buf != NULL &&
      (uintptr_t)tx_buf > UINTPTR_MAX - ((uintptr_t)len - 1u))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_MEMORY, 0u, 0u);
    }
  if (rx_buf != NULL &&
      (uintptr_t)rx_buf > UINTPTR_MAX - ((uintptr_t)len - 1u))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_MEMORY, 0u, 0u);
    }

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
  {
    const os_memory_topology *topo = os_dma_get_memory_topology();
    if (topo != NULL && topo->windows != NULL && topo->window_count > 0u)
      {
        windows = topo->windows;
        window_count = topo->window_count;
      }
  }
#endif
  if (windows == NULL)
    {
      windows = os_platform_memory_windows(&window_count);
    }

  if (windows == NULL || window_count == 0u)
    {
      return OS_RESULT_OK;
    }

  if (tx_buf != NULL)
    {
      uintptr_t t_start = (uintptr_t)tx_buf;
      uintptr_t t_last = t_start + ((uintptr_t)len - 1u);

      for (i = 0u; i < window_count; i++)
        {
          const os_memory_window *w = &windows[i];
          uintptr_t w_last;

          if (w->size == 0u || w->cpu_base > UINTPTR_MAX - (w->size - 1u))
            {
              continue;
            }
          w_last = w->cpu_base + (w->size - 1u);
          if (t_start <= w_last && w->cpu_base <= t_last &&
              (w->access & OS_MEMORY_ACCESS_READ) == 0u)
            {
              return os_typed_res(OS_PERMISSION_DENIED,
                                  OS_DOMAIN_MEMORY, 0u, 0u);
            }
        }
    }

  if (rx_buf != NULL)
    {
      uintptr_t r_start = (uintptr_t)rx_buf;
      uintptr_t r_last = r_start + ((uintptr_t)len - 1u);

      for (i = 0u; i < window_count; i++)
        {
          const os_memory_window *w = &windows[i];
          uintptr_t w_last;

          if (w->size == 0u || w->cpu_base > UINTPTR_MAX - (w->size - 1u))
            {
              continue;
            }
          w_last = w->cpu_base + (w->size - 1u);
          if (r_start <= w_last && w->cpu_base <= r_last &&
              (w->access & OS_MEMORY_ACCESS_WRITE) == 0u)
            {
              return os_typed_res(OS_PERMISSION_DENIED,
                                  OS_DOMAIN_MEMORY, 0u, 0u);
            }
        }
    }

  return OS_RESULT_OK;
}

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
/* [B2-3] Validates that every byte / 512B sector in [buf, buf + len) resides
 * in a registered os_memory_window with required READ (TX) or WRITE (RX)
 * access before Tier-2A copies into/out of dedicated bounce_buf. Naturally
 * allows spans crossing two adjacent valid RW SRAM windows while rejecting
 * unmapped addresses (OS_DMA_UNREACHABLE) and RO FLASH (OS_PERMISSION_DENIED).
 */
static os_result sdmmc_validate_dma_caller_span(const uint8_t *buf,
                                                uint32_t len,
                                                bool is_write)
{
  const os_memory_window *windows = NULL;
  uint32_t window_count = 0u;
  uint8_t req_access = is_write
                         ? (uint8_t)OS_MEMORY_ACCESS_READ
                         : (uint8_t)OS_MEMORY_ACCESS_WRITE;
  const os_memory_topology *topo;
  uintptr_t cur;
  size_t rem;

  if (len == 0u)
    {
      return OS_RESULT_OK;
    }

  if (buf == NULL ||
      (uintptr_t)buf > UINTPTR_MAX - ((uintptr_t)len - 1u))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_MEMORY, 0u, 0u);
    }

  topo = os_dma_get_memory_topology();
  if (topo != NULL && topo->windows != NULL && topo->window_count > 0u)
    {
      windows = topo->windows;
      window_count = topo->window_count;
    }
  else
    {
      windows = os_platform_memory_windows(&window_count);
    }

  if (windows == NULL || window_count == 0u)
    {
      return OS_RESULT_OK;
    }

  cur = (uintptr_t)buf;
  rem = (size_t)len;
  while (rem > 0u)
    {
      size_t best_step = 0u;
      bool saw_denied = false;
      uint32_t i;

      for (i = 0u; i < window_count; i++)
        {
          const os_memory_window *w = &windows[i];
          size_t avail;

          if (w->size == 0u || w->cpu_base > UINTPTR_MAX - (w->size - 1u))
            {
              continue;
            }
          if (cur < w->cpu_base || (cur - w->cpu_base) >= w->size)
            {
              continue;
            }

          if ((w->access & req_access) != req_access)
            {
              saw_denied = true;
              continue;
            }

          avail = w->size - (size_t)(cur - w->cpu_base);
          if (avail > rem)
            {
              avail = rem;
            }
          if (avail > best_step)
            {
              best_step = avail;
            }
        }

      if (best_step == 0u)
        {
          return os_typed_res(saw_denied
                                ? OS_PERMISSION_DENIED
                                : OS_DMA_UNREACHABLE,
                              OS_DOMAIN_MEMORY,
                              0u,
                              0u);
        }

      cur += best_step;
      rem -= best_step;
    }

  return OS_RESULT_OK;
}
#endif

static os_result sdmmc_run_async_xfer(os_sdmmc_slot *slot,
                                      os_sdmmc_cmd *cmd,
                                      bool use_dma,
                                      const uint8_t *tx_buf,
                                      uint8_t *rx_buf,
                                      uintptr_t safe_dma_addr,
                                      bool is_rx,
                                      uint32_t byte_len,
                                      uint8_t block_size_log2,
                                      uint32_t data_timeout_ms,
                                      os_deadline deadline)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  os_result launch_res;
  os_result wait_res = OS_RESULT_OK;
  os_result done_res;
  irqstate_t flags;

  OS_TRY(sdmmc_check_deadline(slot, deadline));
  memset(cmd->resp, 0, sizeof(cmd->resp));
  os_typed_sem_drain(&priv->xfer_done_sem);

  flags = spin_lock_irqsave(&priv->lock);
  if (slot->abort_requested)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return sdmmc_abort_status(slot);
    }

  priv->xfer_active = true;
  priv->xfer_launching = true;
  priv->xfer_done_pending = false;
  priv->xfer_status = OS_RESULT_OK;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (use_dma)
    {
      launch_res = slot->hc->ops->xfer_dma(slot->hc,
                                           cmd,
                                           safe_dma_addr,
                                           is_rx,
                                           byte_len,
                                           block_size_log2,
                                           data_timeout_ms);
    }
  else
    {
      launch_res = slot->hc->ops->xfer_irq(slot->hc,
                                           cmd,
                                           tx_buf,
                                           rx_buf,
                                           byte_len,
                                           block_size_log2,
                                           data_timeout_ms);
    }

  flags = spin_lock_irqsave(&priv->lock);
  priv->xfer_launching = false;
  if (launch_res.code != OS_OK)
    {
      priv->xfer_active = false;
      priv->xfer_done_pending = false;
      spin_unlock_irqrestore(&priv->lock, flags);

      slot->hc->ops->abort_halt(slot->hc);
      os_typed_sem_drain(&priv->xfer_done_sem);
      if (slot->abort_requested)
        {
          return sdmmc_abort_status(slot);
        }
      return sdmmc_norm_res(launch_res);
    }

  if (priv->xfer_done_pending)
    {
      done_res = priv->xfer_status;
      priv->xfer_active = false;
      priv->xfer_done_pending = false;
      spin_unlock_irqrestore(&priv->lock, flags);

      if (done_res.code != OS_OK)
        {
          slot->hc->ops->abort_halt(slot->hc);
        }
      os_typed_sem_drain(&priv->xfer_done_sem);
      if (done_res.code != OS_OK && slot->abort_requested)
        {
          return sdmmc_abort_status(slot);
        }
      return sdmmc_norm_res(done_res);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  /* [B2-1] Standard predicate wait loop immune to spurious/residual sem posts */
  for (;;)
    {
      bool done_now;
      bool abort_now;

      wait_res = os_typed_sem_wait_deadline(&priv->xfer_done_sem,
                                            deadline,
                                            OS_DOMAIN_STORAGE);

      flags = spin_lock_irqsave(&priv->lock);
      done_now = priv->xfer_done_pending;
      abort_now = slot->abort_requested;
      if (!done_now && !abort_now && wait_res.code == OS_OK)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          continue;
        }

      if (done_now)
        {
          done_res = priv->xfer_status;
        }
      else if (abort_now)
        {
          done_res = (priv->media_abort_pending ||
                      (!priv->opening && !slot->card_initialized))
                       ? sdmmc_res(OS_MEDIA_CHANGED)
                       : sdmmc_res(OS_CANCELLED);
        }
      else
        {
          done_res = wait_res.code != OS_OK ? wait_res : sdmmc_res(OS_TIMEOUT);
        }

      priv->xfer_active = false;
      priv->xfer_done_pending = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      break;
    }

  if (done_res.code != OS_OK)
    {
      slot->hc->ops->abort_halt(slot->hc);
      os_typed_sem_drain(&priv->xfer_done_sem);
      if (slot->abort_requested)
        {
          return sdmmc_abort_status(slot);
        }
      return sdmmc_norm_res(done_res);
    }

  if (wait_res.code != OS_OK)
    {
      os_typed_sem_drain(&priv->xfer_done_sem);
    }

  return OS_RESULT_OK;
}

os_result sdmmc_ctrl_read(os_sdmmc_slot *slot,
                          os_sdmmc_cmd *cmd,
                          uint32_t byte_len,
                          uint8_t block_size_log2,
                          uint32_t data_timeout_ms,
                          os_deadline deadline)
{
  const os_block_family_config_t *fcfg = sdmmc_slot_fcfg(slot);
  uint8_t mode = fcfg->dma.rx_mode;
  os_result res;

  if (byte_len == 0u || byte_len > sizeof(slot->ctrl_scratch) ||
      (UINT32_C(1) << block_size_log2) != byte_len)
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(sdmmc_check_deadline(slot, deadline));
  memset(slot->ctrl_scratch, 0, sizeof(slot->ctrl_scratch));
  cmd->flags |= OS_SDMMC_CMD_FLAG_DATA_XFER;

  /* [EXP-09] Control/handshake block reads (8B SCR, 64B CMD6 status, and
   * 512B eMMC CMD8 EXT_CSD) always prefer xfer_poll when supported by the HC.
   */
  if (slot->hc->ops->xfer_poll != NULL || mode == OS_TRANSPORT_POLL)
    {
      if (slot->hc->ops->xfer_poll == NULL)
        {
          return sdmmc_res(OS_UNSUPPORTED);
        }

      memset(cmd->resp, 0, sizeof(cmd->resp));
      res = slot->hc->ops->xfer_poll(slot->hc,
                                     cmd,
                                     NULL,
                                     slot->ctrl_scratch,
                                     byte_len,
                                     block_size_log2,
                                     data_timeout_ms,
                                     deadline,
                                     &slot->abort_requested);
      if (res.code != OS_OK)
        {
          slot->hc->ops->abort_halt(slot->hc);
          if (slot->abort_requested)
            {
              return sdmmc_abort_status(slot);
            }
          return sdmmc_norm_res(res);
        }
    }
  else if (mode == OS_TRANSPORT_IRQ)
    {
      res = sdmmc_run_async_xfer(slot,
                                 cmd,
                                 false,
                                 NULL,
                                 slot->ctrl_scratch,
                                 0u,
                                 true,
                                 byte_len,
                                 block_size_log2,
                                 data_timeout_ms,
                                 deadline);
      OS_TRY(res);
    }
  else
    {
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      /* [D-6] Pure-DMA fallback: map cache-line-aligned span in ctrl_scratch[512]
       * so reachable WB SRAM hits zero-copy without consuming a bounce slot,
       * while passing exact protocol byte_len (8 / 64 / 512) to hardware DLEN.
       */
      uint32_t line = os_dma_cache_line_bytes();
      uint32_t dma_map_len;
      uint16_t align = fcfg->dma.rx_align_bytes > 0u
                         ? fcfg->dma.rx_align_bytes
                         : 4u;
      os_dma_mapping map = OS_DMA_MAPPING_NONE;
      os_dma_mapping_info map_info;
      os_result comp_res;

      if (line < 4u)
        {
          line = 4u;
        }
      dma_map_len = ((byte_len + line - 1u) / line) * line;
      if (dma_map_len > sizeof(slot->ctrl_scratch))
        {
          dma_map_len = (uint32_t)sizeof(slot->ctrl_scratch);
        }

      res = os_dma_prepare_rx(fcfg->dma.rx_master_id,
                              slot->ctrl_scratch,
                              dma_map_len,
                              align,
                              true,
                              &map);
      OS_TRY(res);

      res = os_dma_mapping_get_info(&map, &map_info);
      if (res.code != OS_OK)
        {
          (void)os_dma_mapping_release(&map);
          return res;
        }

      res = sdmmc_run_async_xfer(slot,
                                 cmd,
                                 true,
                                 NULL,
                                 NULL,
                                 map_info.bus_addr,
                                 true,
                                 byte_len,
                                 block_size_log2,
                                 data_timeout_ms,
                                 deadline);
      if (res.code != OS_OK)
        {
          (void)os_dma_mapping_release(&map);
          return res;
        }

      comp_res = os_dma_mapping_complete(&map, byte_len, true);
      (void)os_dma_mapping_release(&map);
      OS_TRY(comp_res);
#else
      return sdmmc_res(OS_UNSUPPORTED);
#endif
    }

  return sdmmc_decode_r1_error(cmd->resp[0], false);
}

static inline bool sdmmc_slot_needs_cmd13_liveness(const os_sdmmc_slot *slot)
{
  return slot->caps.removable && !slot->caps.has_card_detect_irq;
}

static void sdmmc_set_card_busy_pending(os_sdmmc_slot *slot, bool pending)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  priv->card_busy_pending = pending;
  spin_unlock_irqrestore(&priv->lock, flags);
}

static bool sdmmc_is_card_busy_pending(os_sdmmc_slot *slot)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  irqstate_t flags = spin_lock_irqsave(&priv->lock);
  bool pending = priv->card_busy_pending;

  spin_unlock_irqrestore(&priv->lock, flags);
  return pending;
}

static void sdmmc_set_erase_seq_pending(os_sdmmc_slot *slot, bool pending)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  priv->erase_seq_pending = pending;
  spin_unlock_irqrestore(&priv->lock, flags);
}

static bool sdmmc_is_erase_seq_pending(os_sdmmc_slot *slot)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  irqstate_t flags = spin_lock_irqsave(&priv->lock);
  bool pending = priv->erase_seq_pending;

  spin_unlock_irqrestore(&priv->lock, flags);
  return pending;
}

/* [EXP-01] Bounded CMD13 liveness & swap check for removable slots without an
 * EXTI edge-triggered CD interrupt (both CD-less and polled-CD slots).
 * Distinguishes caller deadline expiry / abort from wire failure or cold
 * replacement card (CURRENT_STATE < TRAN), with 1x CMD13 retry for CRC noise.
 */
static inline bool sdmmc_r1_state_is_transfer_active(uint32_t state)
{
  return state >= SDMMC_R1_STATE_TRAN && state <= SDMMC_R1_STATE_PRG;
}

static os_result sdmmc_probe_card_alive_cmd13(os_sdmmc_slot *slot,
                                              uint32_t rca,
                                              os_deadline deadline,
                                              bool *out_alive)
{
  uint32_t attempt;

  *out_alive = false;
  OS_TRY(sdmmc_check_deadline(slot, deadline));

  for (attempt = 0u; attempt < 2u; attempt++)
    {
      os_deadline probe_dl;
      os_sdmmc_cmd cmd13;
      os_result lres;
      os_result dres;
      uint32_t r1;
      uint32_t state;

      if (attempt > 0u)
        {
          OS_TRY(sdmmc_check_deadline(slot, deadline));
        }

      probe_dl = sdmmc_clamp_deadline_ms(deadline, SDMMC_RECOVERY_TIMEOUT_MS);
      memset(&cmd13, 0, sizeof(cmd13));
      cmd13.cmd_index = SDMMC_CMD_SEND_STATUS;
      cmd13.resp_kind = OS_SDMMC_RESP_R1;
      cmd13.flags = OS_SDMMC_CMD_FLAG_NONE;
      cmd13.arg = rca << 16u;

      lres = slot->hc->ops->exec_cmd(slot->hc,
                                     &cmd13,
                                     probe_dl,
                                     &slot->abort_requested);
      if (lres.code != OS_OK)
        {
          dres = sdmmc_check_deadline(slot, deadline);
          if (dres.code != OS_OK)
            {
              return dres;
            }
          continue;
        }

      r1 = cmd13.resp[0];
      state = sdmmc_r1_current_state(r1);
      if (sdmmc_r1_state_is_transfer_active(state))
        {
          if (state == SDMMC_R1_STATE_TRAN &&
              (r1 & SDMMC_R1_READY_FOR_DATA) != 0u)
            {
              sdmmc_set_card_busy_pending(slot, false);
            }
          *out_alive = true;
          return OS_RESULT_OK;
        }
    }

  *out_alive = false;
  return OS_RESULT_OK;
}

static void sdmmc_mark_card_removed(os_sdmmc_slot *slot)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  os_block_port *port = NULL;
  bool notify = false;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  priv->csd_write_protect = false;
  priv->card_busy_pending = false;
  priv->erase_seq_pending = false;
  if (slot->card_initialized ||
      (slot->info.flags & OS_BLOCK_FLAG_MEDIA_PRESENT) != 0u)
    {
      uint32_t next_gen = sdmmc_next_media_gen(slot->info.media_generation);
      uint32_t keep_flags = slot->info.flags & (uint32_t)OS_BLOCK_FLAG_REMOVABLE;

      slot->card_initialized = false;
      memset(&slot->info, 0, sizeof(slot->info));
      slot->info.sector_bytes = OS_SDMMC_SECTOR_BYTES;
      slot->info.flags = keep_flags;
      slot->info.media_generation = next_gen;
      port = slot->block_port;
      notify = (port != NULL);
    }

  spin_unlock_irqrestore(&priv->lock, flags);

  if (notify)
    {
      os_block_backend_notify_event(port, OS_BLOCK_EV_MEDIA_REMOVED);
    }
}

/* [D-12] Post-write / R1b commit barrier:
 * 1) hc->ops->wait_busy
 * 2) Poll CMD13 until CURRENT_STATE == 4 (TRAN) && READY_FOR_DATA == 1:
 *    first 4 iterations spin without sleep; from the 5th iteration onward,
 *    yield via os_typed_sleep_us(200) bounded by deadline & abort_requested.
 */
os_result sdmmc_wait_card_tran(os_sdmmc_slot *slot,
                               os_deadline deadline,
                               bool check_switch_err)
{
  uint32_t fast_retries = 0u;
  uint32_t liveness_retries = 0u;
  os_result res;

  OS_TRY(sdmmc_check_deadline(slot, deadline));
  res = slot->hc->ops->wait_busy(slot->hc, deadline, &slot->abort_requested);
  if (res.code != OS_OK)
    {
      if (slot->abort_requested)
        {
          return sdmmc_abort_status(slot);
        }
      return sdmmc_norm_res(res);
    }

  for (;;)
    {
      os_sdmmc_cmd cmd13;
      uint32_t r1;
      uint32_t state;

      OS_TRY(sdmmc_check_deadline(slot, deadline));

      memset(&cmd13, 0, sizeof(cmd13));
      cmd13.cmd_index = SDMMC_CMD_SEND_STATUS;
      cmd13.resp_kind = OS_SDMMC_RESP_R1;
      cmd13.flags = OS_SDMMC_CMD_FLAG_NONE;
      cmd13.arg = slot->rca << 16u;

      res = sdmmc_exec_cmd(slot, &cmd13, deadline);
      if (res.code != OS_OK)
        {
          bool present = true;
          bool wp = false;
          os_result dres;

          if (sdmmc_read_slot_signals(slot, &present, &wp).code == OS_OK &&
              !present)
            {
              sdmmc_mark_card_removed(slot);
              return sdmmc_res(OS_MEDIA_CHANGED);
            }

          dres = sdmmc_check_deadline(slot, deadline);
          if (dres.code != OS_OK)
            {
              return dres;
            }

          if (sdmmc_slot_needs_cmd13_liveness(slot))
            {
              if (liveness_retries == 0u)
                {
                  liveness_retries++;
                  continue;
                }
              sdmmc_mark_card_removed(slot);
              return sdmmc_res(OS_MEDIA_CHANGED);
            }
          return res;
        }

      r1 = cmd13.resp[0];
      state = sdmmc_r1_current_state(r1);
      if (!sdmmc_r1_state_is_transfer_active(state))
        {
          if (sdmmc_slot_needs_cmd13_liveness(slot))
            {
              if (liveness_retries == 0u)
                {
                  liveness_retries++;
                  continue;
                }
              sdmmc_mark_card_removed(slot);
              return sdmmc_res(OS_MEDIA_CHANGED);
            }
          return sdmmc_res_detail(OS_IO_ERROR, r1);
        }

      liveness_retries = 0u;
      if (state == SDMMC_R1_STATE_TRAN &&
          (r1 & SDMMC_R1_READY_FOR_DATA) != 0u)
        {
          sdmmc_set_card_busy_pending(slot, false);
          OS_TRY(sdmmc_decode_r1_error(r1, check_switch_err));
          return OS_RESULT_OK;
        }

      OS_TRY(sdmmc_decode_r1_error(r1, check_switch_err));

      OS_TRY(sdmmc_check_deadline(slot, deadline));

      if (fast_retries < 4u)
        {
          fast_retries++;
          continue;
        }

      sdmmc_sleep_bounded_us(deadline, 200u);
    }
}

/* §3.2(4) Error recovery AFTER abort_halt(hc) and os_dma_mapping_release():
 * Check slot signals for physical card pull -> if still present, send
 * CMD12(ABORT_XFER) + bounded wait_busy(50 ms) + CMD13 status check.
 */
static os_result sdmmc_recover_after_xfer_error(os_sdmmc_slot *slot,
                                                os_result orig_err)
{
  bool present = true;
  bool wp = false;
  const volatile bool no_abort = false;
  os_deadline rec_dl;
  os_sdmmc_cmd cmd;
  os_result sig_res;
  os_result c13_res = OS_RESULT_OK;
  uint32_t attempt;

  sig_res = sdmmc_read_slot_signals(slot, &present, &wp);
  if (sig_res.code == OS_OK && !present)
    {
      sdmmc_mark_card_removed(slot);
      return sdmmc_res(OS_MEDIA_CHANGED);
    }

  sdmmc_set_card_busy_pending(slot, true);
  rec_dl = OS_DEADLINE_MS(SDMMC_RECOVERY_TIMEOUT_MS);

  memset(&cmd, 0, sizeof(cmd));
  cmd.cmd_index = SDMMC_CMD_STOP_TRANSMISSION;
  cmd.resp_kind = OS_SDMMC_RESP_R1B;
  cmd.flags = OS_SDMMC_CMD_FLAG_ABORT_XFER;
  cmd.arg = 0u;
  if (slot->hc->ops->exec_cmd(slot->hc, &cmd, rec_dl, &no_abort).code == OS_OK)
    {
      sdmmc_set_erase_seq_pending(slot, false);
    }
  (void)slot->hc->ops->wait_busy(slot->hc, rec_dl, &no_abort);

  for (attempt = 0u; attempt < 2u; attempt++)
    {
      uint32_t state;

      rec_dl = OS_DEADLINE_MS(SDMMC_RECOVERY_TIMEOUT_MS);
      memset(&cmd, 0, sizeof(cmd));
      cmd.cmd_index = SDMMC_CMD_SEND_STATUS;
      cmd.resp_kind = OS_SDMMC_RESP_R1;
      cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
      cmd.arg = slot->rca << 16u;
      c13_res = slot->hc->ops->exec_cmd(slot->hc, &cmd, rec_dl, &no_abort);
      state = sdmmc_r1_current_state(cmd.resp[0]);
      if (c13_res.code == OS_OK && sdmmc_r1_state_is_transfer_active(state))
        {
          if (state == SDMMC_R1_STATE_TRAN &&
              (cmd.resp[0] & SDMMC_R1_READY_FOR_DATA) != 0u)
            {
              sdmmc_set_card_busy_pending(slot, false);
            }
          break;
        }
      if (!sdmmc_slot_needs_cmd13_liveness(slot))
        {
          break;
        }
    }

  if (sdmmc_slot_needs_cmd13_liveness(slot) &&
      (c13_res.code != OS_OK ||
       !sdmmc_r1_state_is_transfer_active(sdmmc_r1_current_state(cmd.resp[0]))))
    {
      sdmmc_mark_card_removed(slot);
      return sdmmc_res(OS_MEDIA_CHANGED);
    }

  if (orig_err.code == OS_MEDIA_CHANGED)
    {
      return sdmmc_res(OS_MEDIA_CHANGED);
    }

  if (slot->abort_requested)
    {
      return sdmmc_abort_status(slot);
    }

  if (orig_err.code == OS_IO_ERROR && slot->block_port != NULL)
    {
      os_block_backend_notify_event(slot->block_port, OS_BLOCK_EV_IO_ERROR);
    }

  return sdmmc_norm_res(orig_err);
}

/* [R2-01] Dedicated non-CMD12 error recovery for erase/TRIM commands
 * (CMD32/35, CMD33/36, CMD38), since CMD12 is illegal in TRAN/PRG state per
 * SD Physical Spec Table 4-29.
 */
static os_result sdmmc_recover_after_trim_error(os_sdmmc_slot *slot,
                                                os_deadline deadline,
                                                os_result orig_err)
{
  bool present = true;
  bool wp = false;

  if (sdmmc_read_slot_signals(slot, &present, &wp).code == OS_OK && !present)
    {
      sdmmc_mark_card_removed(slot);
      return sdmmc_res(OS_MEDIA_CHANGED);
    }

  if (sdmmc_slot_needs_cmd13_liveness(slot) &&
      sdmmc_check_deadline(slot, deadline).code == OS_OK)
    {
      bool alive = true;
      os_result pres;

      pres = sdmmc_probe_card_alive_cmd13(slot, slot->rca, deadline, &alive);
      if (pres.code == OS_OK && !alive)
        {
          sdmmc_mark_card_removed(slot);
          return sdmmc_res(OS_MEDIA_CHANGED);
        }
      if (pres.code == OS_MEDIA_CHANGED)
        {
          return sdmmc_res(OS_MEDIA_CHANGED);
        }
    }

  if (orig_err.code == OS_MEDIA_CHANGED)
    {
      return sdmmc_res(OS_MEDIA_CHANGED);
    }

  if (slot->abort_requested)
    {
      return sdmmc_abort_status(slot);
    }

  if (orig_err.code == OS_IO_ERROR && slot->block_port != NULL)
    {
      os_block_backend_notify_event(slot->block_port, OS_BLOCK_EV_IO_ERROR);
    }

  return sdmmc_norm_res(orig_err);
}

static uint32_t sdmmc_compute_max_batch_sectors(const os_sdmmc_slot *slot,
                                                bool is_write)
{
  const os_block_family_config_t *fcfg = sdmmc_slot_fcfg(slot);
  uint32_t max_sectors = slot->caps.max_data_bytes / OS_SDMMC_SECTOR_BYTES;
  uint32_t dma_max_bytes = is_write
                             ? fcfg->dma.tx_max_step_bytes
                             : fcfg->dma.rx_max_step_bytes;

  if (fcfg->dma.tx_mode == OS_TRANSPORT_DMA &&
      dma_max_bytes >= OS_SDMMC_SECTOR_BYTES)
    {
      uint32_t dma_sectors = dma_max_bytes / OS_SDMMC_SECTOR_BYTES;
      if (dma_sectors < max_sectors)
        {
          max_sectors = dma_sectors;
        }
    }

  if (max_sectors > SDMMC_MAX_BATCH_SECTORS)
    {
      max_sectors = SDMMC_MAX_BATCH_SECTORS;
    }

  return max_sectors > 0u ? max_sectors : 1u;
}

static uint32_t sdmmc_sector_wire_addr(const os_sdmmc_slot *slot, uint64_t lba)
{
  return slot->high_capacity_lba
           ? (uint32_t)lba
           : (uint32_t)(lba * (uint64_t)OS_SDMMC_SECTOR_BYTES);
}

static os_result sdmmc_validate_wire_span(const os_sdmmc_slot *slot,
                                          uint64_t start_lba,
                                          uint64_t sector_count)
{
  uint64_t last_lba;

  if (sector_count == 0u || start_lba >= slot->info.sector_count ||
      sector_count > (slot->info.sector_count - start_lba))
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }

  last_lba = start_lba + sector_count - 1ULL;
  if (slot->high_capacity_lba)
    {
      if (last_lba > (uint64_t)UINT32_MAX)
        {
          return sdmmc_res(OS_INVALID_ARGUMENT);
        }
    }
  else
    {
      if (last_lba > (uint64_t)(UINT32_MAX / OS_SDMMC_SECTOR_BYTES))
        {
          return sdmmc_res(OS_INVALID_ARGUMENT);
        }
    }

  return OS_RESULT_OK;
}

static uint32_t sdmmc_calc_data_timeout_ms(uint32_t nblocks, bool is_write)
{
  uint32_t base_ms = is_write
                       ? SDMMC_WRITE_DATA_TIMEOUT_MS
                       : SDMMC_READ_DATA_TIMEOUT_MS;
  uint32_t extra_ms = nblocks / 4u;

  if (extra_ms > 15000u)
    {
      extra_ms = 15000u;
    }

  return base_ms + extra_ms;
}

/* Executes [CMD23(nblocks)] + CMD17/18/24/25 data phase.
 * Guarantees hc->ops->abort_halt(hc) is called on any data phase failure
 * BEFORE returning so the caller can safely release os_dma_mapping next.
 */
static os_result sdmmc_exec_sector_data_phase(os_sdmmc_slot *slot,
                                              uint64_t cur_lba,
                                              uint32_t nblocks,
                                              bool is_write,
                                              const uint8_t *tx_buf,
                                              uint8_t *rx_buf,
                                              uintptr_t dma_bus_addr,
                                              bool use_dma,
                                              os_deadline deadline,
                                              bool *out_need_cmd12)
{
  const os_block_family_config_t *fcfg = sdmmc_slot_fcfg(slot);
  uint32_t byte_len = nblocks * OS_SDMMC_SECTOR_BYTES;
  uint32_t timeout_ms = sdmmc_calc_data_timeout_ms(nblocks, is_write);
  bool use_cmd23 = (nblocks > 1u) && slot->supports_cmd23;
  os_sdmmc_cmd dcmd;
  os_result res;
  os_result r1_res;

  *out_need_cmd12 = (nblocks > 1u) && !use_cmd23;

  if (use_cmd23)
    {
      os_sdmmc_cmd cmd23;

      memset(&cmd23, 0, sizeof(cmd23));
      cmd23.cmd_index = SDMMC_CMD_SET_BLOCK_COUNT;
      cmd23.resp_kind = OS_SDMMC_RESP_R1;
      cmd23.flags = OS_SDMMC_CMD_FLAG_NONE;
      cmd23.arg = nblocks;

      res = sdmmc_exec_cmd(slot, &cmd23, deadline);
      if (res.code != OS_OK)
        {
          slot->hc->ops->abort_halt(slot->hc);
          return res;
        }

      sdmmc_set_erase_seq_pending(slot, false);
      r1_res = sdmmc_decode_r1_error(cmd23.resp[0] & ~SDMMC_R1_ERASE_RESET,
                                     false);
      if (r1_res.code != OS_OK)
        {
          slot->hc->ops->abort_halt(slot->hc);
          return r1_res;
        }
    }

  memset(&dcmd, 0, sizeof(dcmd));
  if (is_write)
    {
      sdmmc_set_card_busy_pending(slot, true);
      dcmd.cmd_index = (nblocks == 1u)
                         ? SDMMC_CMD_WRITE_SINGLE_BLOCK
                         : SDMMC_CMD_WRITE_MULTIPLE_BLOCK;
    }
  else
    {
      dcmd.cmd_index = (nblocks == 1u)
                         ? SDMMC_CMD_READ_SINGLE_BLOCK
                         : SDMMC_CMD_READ_MULTIPLE_BLOCK;
    }
  dcmd.resp_kind = OS_SDMMC_RESP_R1;
  dcmd.flags = OS_SDMMC_CMD_FLAG_DATA_XFER;
  dcmd.arg = sdmmc_sector_wire_addr(slot, cur_lba);

  if (use_dma)
    {
      res = sdmmc_run_async_xfer(slot,
                                 &dcmd,
                                 true,
                                 NULL,
                                 NULL,
                                 dma_bus_addr,
                                 !is_write,
                                 byte_len,
                                 9u,
                                 timeout_ms,
                                 deadline);
    }
  else if (fcfg->dma.tx_mode == OS_TRANSPORT_IRQ)
    {
      res = sdmmc_run_async_xfer(slot,
                                 &dcmd,
                                 false,
                                 tx_buf,
                                 rx_buf,
                                 0u,
                                 !is_write,
                                 byte_len,
                                 9u,
                                 timeout_ms,
                                 deadline);
    }
  else
    {
      res = sdmmc_check_deadline(slot, deadline);
      if (res.code != OS_OK)
        {
          slot->hc->ops->abort_halt(slot->hc);
          return res;
        }

      res = slot->hc->ops->xfer_poll(slot->hc,
                                     &dcmd,
                                     tx_buf,
                                     rx_buf,
                                     byte_len,
                                     9u,
                                     timeout_ms,
                                     deadline,
                                     &slot->abort_requested);
      if (res.code != OS_OK)
        {
          slot->hc->ops->abort_halt(slot->hc);
          res = slot->abort_requested
                  ? sdmmc_abort_status(slot)
                  : sdmmc_norm_res(res);
        }
    }

  if (dcmd.resp[0] != 0u)
    {
      sdmmc_set_erase_seq_pending(slot, false);
    }

  if (res.code != OS_OK)
    {
      return res;
    }

  sdmmc_set_erase_seq_pending(slot, false);
  r1_res = sdmmc_decode_r1_error(dcmd.resp[0] & ~SDMMC_R1_ERASE_RESET, false);
  if (r1_res.code != OS_OK)
    {
      slot->hc->ops->abort_halt(slot->hc);
      return r1_res;
    }

  return OS_RESULT_OK;
}

static os_result sdmmc_finish_sector_tail(os_sdmmc_slot *slot,
                                          bool is_write,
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

      memset(&cmd12, 0, sizeof(cmd12));
      cmd12.cmd_index = SDMMC_CMD_STOP_TRANSMISSION;
      cmd12.resp_kind = OS_SDMMC_RESP_R1B;
      cmd12.flags = OS_SDMMC_CMD_FLAG_ABORT_XFER;
      cmd12.arg = 0u;

      res = sdmmc_exec_cmd(slot, &cmd12, deadline);
      if (res.code != OS_OK)
        {
          slot->hc->ops->abort_halt(slot->hc);
          return sdmmc_recover_after_xfer_error(slot, res);
        }

      r1 = cmd12.resp[0];
      if (reached_card_end)
        {
          /* [B2-4] & [EXP-12] SD Spec §4.3.3 & §4.10.1: open-ended CMD18/CMD25
           * transferring up to the last sector of the card advances the card's
           * internal address counter to (last_lba + 1), raising expected
           * ADDR_OUT_OF_RANGE in CMD12's R1b response. Mask it out.
           */
          r1 &= ~SDMMC_R1_ADDR_OUT_OF_RANGE;
        }
      cmd12_r1_res = sdmmc_decode_r1_error(r1, false);

      if (!is_write)
        {
          busy_res = slot->hc->ops->wait_busy(slot->hc,
                                              deadline,
                                              &slot->abort_requested);
          if (busy_res.code != OS_OK)
            {
              if (slot->abort_requested)
                {
                  return sdmmc_abort_status(slot);
                }
              return cmd12_r1_res.code != OS_OK
                       ? cmd12_r1_res
                       : sdmmc_norm_res(busy_res);
            }
          return cmd12_r1_res;
        }
    }

  if (is_write)
    {
      busy_res = sdmmc_wait_card_tran(slot, deadline, false);
      if (cmd12_r1_res.code != OS_OK)
        {
          if (busy_res.code == OS_CANCELLED ||
              busy_res.code == OS_MEDIA_CHANGED)
            {
              return busy_res;
            }
          return cmd12_r1_res;
        }
      return busy_res;
    }

  return cmd12_r1_res;
}

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
/* §3.3 Sector-atomic Two-Tier ADR-005 DMA / Cache / Bounce engine:
 * NEVER calls os_dma_stream_init_rx / os_dma_stream_init_tx!
 * Every single hardware transfer strictly satisfies (byte_len % 512 == 0).
 */
static os_result sdmmc_xfer_sectors_dma(os_sdmmc_slot *slot,
                                        uint64_t start_lba,
                                        const uint8_t *tx_buf,
                                        uint8_t *rx_buf,
                                        uint32_t sector_count,
                                        bool is_write,
                                        os_deadline deadline)
{
  const os_block_family_config_t *fcfg = sdmmc_slot_fcfg(slot);
  uint32_t max_batch = sdmmc_compute_max_batch_sectors(slot, is_write);
  uint8_t master_id = is_write ? fcfg->dma.tx_master_id : fcfg->dma.rx_master_id;
  uint16_t align = is_write ? fcfg->dma.tx_align_bytes : fcfg->dma.rx_align_bytes;
  uint64_t cur_lba = start_lba;
  uint32_t rem = sector_count;
  size_t byte_off = 0u;

  if (align == 0u)
    {
      align = 4u;
    }

  while (rem > 0u)
    {
      uint32_t batch = rem < max_batch ? rem : max_batch;
      uint32_t batch_bytes = batch * OS_SDMMC_SECTOR_BYTES;
      os_dma_mapping map = OS_DMA_MAPPING_NONE;
      os_dma_mapping_info map_info;
      bool need_cmd12 = false;
      os_result prep_res;
      os_result chunk_res;
      os_result comp_res;

      OS_TRY(sdmmc_check_deadline(slot, deadline));

      /* Tier-1: Zero-copy fastpath probe (allow_bounce = false) */
      if (is_write)
        {
          prep_res = os_dma_prepare_tx(master_id,
                                       tx_buf + byte_off,
                                       batch_bytes,
                                       align,
                                       false,
                                       &map);
        }
      else
        {
          prep_res = os_dma_prepare_rx(master_id,
                                       rx_buf + byte_off,
                                       batch_bytes,
                                       align,
                                       false,
                                       &map);
        }

      if (prep_res.code == OS_OK)
        {
          chunk_res = os_dma_mapping_get_info(&map, &map_info);
          if (chunk_res.code != OS_OK)
            {
              (void)os_dma_mapping_release(&map);
              return chunk_res;
            }

          chunk_res = sdmmc_exec_sector_data_phase(slot,
                                                   cur_lba,
                                                   batch,
                                                   is_write,
                                                   NULL,
                                                   NULL,
                                                   map_info.bus_addr,
                                                   true,
                                                   deadline,
                                                   &need_cmd12);
          if (chunk_res.code != OS_OK)
            {
              (void)os_dma_mapping_release(&map);
              return sdmmc_recover_after_xfer_error(slot, chunk_res);
            }

          comp_res = os_dma_mapping_complete(&map, batch_bytes, true);
          (void)os_dma_mapping_release(&map);
          OS_TRY(comp_res);

          OS_TRY(sdmmc_finish_sector_tail(
              slot,
              is_write,
              need_cmd12,
              (cur_lba + batch) == slot->info.sector_count,
              deadline));

          cur_lba += batch;
          byte_off += batch_bytes;
          rem -= batch;
          continue;
        }

      if (prep_res.code != OS_DMA_UNREACHABLE &&
          prep_res.code != OS_ALIGNMENT_ERROR)
        {
          return prep_res;
        }

      /* Tier-2A: Dedicated multi-sector aligned bounce_buf configured */
      if (fcfg->bounce_buf != NULL &&
          fcfg->bounce_bytes >= OS_SDMMC_SECTOR_BYTES)
        {
          uint32_t bounce_sectors = fcfg->bounce_bytes / OS_SDMMC_SECTOR_BYTES;
          uint32_t step_sectors = batch < bounce_sectors ? batch : bounce_sectors;
          uint32_t step_bytes = step_sectors * OS_SDMMC_SECTOR_BYTES;

          /* [B2-3] Validate caller memory window membership & RW permissions
           * BEFORE touching caller buffer or staging bounce_buf!
           */
          OS_TRY(sdmmc_validate_dma_caller_span(
              is_write ? (tx_buf + byte_off) : (rx_buf + byte_off),
              step_bytes,
              is_write));

          if (is_write)
            {
              memcpy(fcfg->bounce_buf, tx_buf + byte_off, step_bytes);
              prep_res = os_dma_prepare_tx(master_id,
                                           fcfg->bounce_buf,
                                           step_bytes,
                                           align,
                                           false,
                                           &map);
            }
          else
            {
              prep_res = os_dma_prepare_rx(master_id,
                                           fcfg->bounce_buf,
                                           step_bytes,
                                           align,
                                           false,
                                           &map);
            }
          OS_TRY(prep_res);

          chunk_res = os_dma_mapping_get_info(&map, &map_info);
          if (chunk_res.code != OS_OK)
            {
              (void)os_dma_mapping_release(&map);
              return chunk_res;
            }

          chunk_res = sdmmc_exec_sector_data_phase(slot,
                                                   cur_lba,
                                                   step_sectors,
                                                   is_write,
                                                   NULL,
                                                   NULL,
                                                   map_info.bus_addr,
                                                   true,
                                                   deadline,
                                                   &need_cmd12);
          if (chunk_res.code != OS_OK)
            {
              (void)os_dma_mapping_release(&map);
              return sdmmc_recover_after_xfer_error(slot, chunk_res);
            }

          comp_res = os_dma_mapping_complete(&map, step_bytes, true);
          (void)os_dma_mapping_release(&map);
          OS_TRY(comp_res);

          if (!is_write)
            {
              memcpy(rx_buf + byte_off, fcfg->bounce_buf, step_bytes);
            }

          OS_TRY(sdmmc_finish_sector_tail(
              slot,
              is_write,
              need_cmd12,
              (cur_lba + step_sectors) == slot->info.sector_count,
              deadline));

          cur_lba += step_sectors;
          byte_off += step_bytes;
          rem -= step_sectors;
          continue;
        }

      /* Tier-2B: Borrow chip-shared aligned bounce block in whole-sector steps */
      {
        uint32_t max_blk = os_dma_max_bounce_block(master_id);
        uint32_t step_sectors = max_blk / OS_SDMMC_SECTOR_BYTES;
        uint32_t step_bytes;

        if (step_sectors == 0u)
          {
            step_sectors = 1u;
          }
        if (step_sectors > batch)
          {
            step_sectors = batch;
          }
        step_bytes = step_sectors * OS_SDMMC_SECTOR_BYTES;

        if (is_write)
          {
            prep_res = os_dma_prepare_tx(master_id,
                                         tx_buf + byte_off,
                                         step_bytes,
                                         align,
                                         true,
                                         &map);
          }
        else
          {
            prep_res = os_dma_prepare_rx(master_id,
                                         rx_buf + byte_off,
                                         step_bytes,
                                         align,
                                         true,
                                         &map);
          }

        /* [B2-3] If a multi-sector step straddles two adjacent valid RW SRAM
         * windows, fall back to single-sector steps so each 512B sector maps
         * cleanly within its own memory window.
         */
        if (prep_res.code == OS_DMA_UNREACHABLE && step_sectors > 1u)
          {
            step_sectors = 1u;
            step_bytes = OS_SDMMC_SECTOR_BYTES;
            if (is_write)
              {
                prep_res = os_dma_prepare_tx(master_id,
                                             tx_buf + byte_off,
                                             step_bytes,
                                             align,
                                             true,
                                             &map);
              }
            else
              {
                prep_res = os_dma_prepare_rx(master_id,
                                             rx_buf + byte_off,
                                             step_bytes,
                                             align,
                                             true,
                                             &map);
              }
          }
        OS_TRY(prep_res);

        chunk_res = os_dma_mapping_get_info(&map, &map_info);
        if (chunk_res.code != OS_OK)
          {
            (void)os_dma_mapping_release(&map);
            return chunk_res;
          }

        chunk_res = sdmmc_exec_sector_data_phase(slot,
                                                 cur_lba,
                                                 step_sectors,
                                                 is_write,
                                                 NULL,
                                                 NULL,
                                                 map_info.bus_addr,
                                                 true,
                                                 deadline,
                                                 &need_cmd12);
        if (chunk_res.code != OS_OK)
          {
            (void)os_dma_mapping_release(&map);
            return sdmmc_recover_after_xfer_error(slot, chunk_res);
          }

        comp_res = os_dma_mapping_complete(&map, step_bytes, true);
        (void)os_dma_mapping_release(&map);
        OS_TRY(comp_res);

        OS_TRY(sdmmc_finish_sector_tail(
            slot,
            is_write,
            need_cmd12,
            (cur_lba + step_sectors) == slot->info.sector_count,
            deadline));

        cur_lba += step_sectors;
        byte_off += step_bytes;
        rem -= step_sectors;
      }
    }

  return OS_RESULT_OK;
}
#endif

static os_result sdmmc_xfer_sectors_cpu(os_sdmmc_slot *slot,
                                        uint64_t start_lba,
                                        const uint8_t *tx_buf,
                                        uint8_t *rx_buf,
                                        uint32_t sector_count,
                                        bool is_write,
                                        os_deadline deadline)
{
  uint32_t max_batch = sdmmc_compute_max_batch_sectors(slot, is_write);
  uint64_t cur_lba = start_lba;
  uint32_t rem = sector_count;
  size_t byte_off = 0u;

  while (rem > 0u)
    {
      uint32_t batch = rem < max_batch ? rem : max_batch;
      uint32_t batch_bytes = batch * OS_SDMMC_SECTOR_BYTES;
      bool need_cmd12 = false;
      os_result chunk_res;

      OS_TRY(sdmmc_check_deadline(slot, deadline));
      OS_TRY(check_cpu_window_access(is_write ? (tx_buf + byte_off) : NULL,
                                     !is_write ? (rx_buf + byte_off) : NULL,
                                     batch_bytes));

      chunk_res = sdmmc_exec_sector_data_phase(
          slot,
          cur_lba,
          batch,
          is_write,
          is_write ? (tx_buf + byte_off) : NULL,
          !is_write ? (rx_buf + byte_off) : NULL,
          0u,
          false,
          deadline,
          &need_cmd12);
      if (chunk_res.code != OS_OK)
        {
          return sdmmc_recover_after_xfer_error(slot, chunk_res);
        }

      OS_TRY(sdmmc_finish_sector_tail(
          slot,
          is_write,
          need_cmd12,
          (cur_lba + batch) == slot->info.sector_count,
          deadline));

      cur_lba += batch;
      byte_off += batch_bytes;
      rem -= batch;
    }

  return OS_RESULT_OK;
}

static void sdmmc_reset_card_fields(os_sdmmc_slot *slot, uint32_t keep_gen)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);

  priv->csd_write_protect = false;
  priv->card_busy_pending = false;
  priv->erase_seq_pending = false;
  slot->rca = 0u;
  slot->card_initialized = false;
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

static os_result sdmmc_power_up_ident_bus(os_sdmmc_slot *slot)
{
  os_sdmmc_bus_config bcfg;
  uint32_t actual_hz = 0u;
  os_result res;

  memset(&bcfg, 0, sizeof(bcfg));
  bcfg.target_hz = SDMMC_IDENT_HZ;
  bcfg.width = OS_SDMMC_BUS_WIDTH_1B;
  bcfg.timing = OS_SDMMC_TIMING_IDENT;
  bcfg.power_save = false;
  bcfg.open_drain_cmd = false;

  res = slot->hc->ops->set_bus(slot->hc, &bcfg, &actual_hz);
  if (res.code != OS_OK)
    {
      return sdmmc_norm_res(res);
    }

  slot->info.bus_hz = actual_hz != 0u ? actual_hz : SDMMC_IDENT_HZ;
  slot->info.bus_width = 1u;

  res = slot->hc->ops->power_up_clocks(slot->hc);
  return sdmmc_norm_res(res);
}

static os_result sdmmc_block_open(os_block_backend *hw,
                                  os_deadline deadline,
                                  uint32_t *out_media_gen)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  bool present = false;
  bool wp = false;
  bool need_enum = false;
  uint32_t prev_gen = 0u;
  uint32_t out_gen = 0u;
  irqstate_t flags;
  os_result res;

  if (out_media_gen == NULL)
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }
  *out_media_gen = 0u;

  os_typed_sem_drain(&priv->xfer_done_sem);

  flags = spin_lock_irqsave(&priv->lock);
  slot->abort_requested = false;
  priv->media_abort_pending = false;
  priv->card_busy_pending = false;
  priv->erase_seq_pending = false;
  priv->opening = true;
  priv->xfer_active = false;
  priv->xfer_launching = false;
  priv->xfer_done_pending = false;
  prev_gen = slot->info.media_generation;
  need_enum = !slot->card_initialized;
  spin_unlock_irqrestore(&priv->lock, flags);

  res = slot->hc->ops->acquire_bus_hw(slot->hc);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      priv->opening = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      return sdmmc_norm_res(res);
    }

  flags = spin_lock_irqsave(&priv->lock);
  priv->bus_acquired = true;
  spin_unlock_irqrestore(&priv->lock, flags);

  res = sdmmc_read_slot_signals(slot, &present, &wp);
  if (res.code != OS_OK)
    {
      goto fail_rollback;
    }

  if (!present)
    {
      sdmmc_mark_card_removed(slot);
      res = sdmmc_res(OS_NO_MEDIA);
      goto fail_rollback;
    }

  if (need_enum)
    {
      bool sd_no_resp = false;
      bool mmc_no_resp = false;

      sdmmc_reset_card_fields(slot, prev_gen);
      res = sdmmc_power_up_ident_bus(slot);
      if (res.code != OS_OK)
        {
          goto fail_rollback;
        }

      if (slot->caps.media_policy == OS_SDMMC_MEDIA_SD_ONLY)
        {
          res = sdmmc_init_sd(slot, deadline, &sd_no_resp);
        }
      else if (slot->caps.media_policy == OS_SDMMC_MEDIA_EMMC_ONLY)
        {
          res = sdmmc_init_mmc(slot, deadline, &mmc_no_resp);
        }
      else
        {
          res = sdmmc_init_sd(slot, deadline, &sd_no_resp);
          if (res.code != OS_OK &&
              res.code != OS_CANCELLED &&
              res.code != OS_MEDIA_CHANGED &&
              (sd_no_resp || res.code == OS_NO_MEDIA || res.code == OS_TIMEOUT))
            {
              if (sdmmc_check_deadline(slot, deadline).code == OS_OK)
                {
                  sdmmc_reset_card_fields(slot, prev_gen);
                  res = sdmmc_init_mmc(slot, deadline, &mmc_no_resp);
                }
            }
        }

      if (res.code != OS_OK)
        {
          goto fail_rollback;
        }

      res = sdmmc_read_slot_signals(slot, &present, &wp);
      if (res.code != OS_OK)
        {
          goto fail_rollback;
        }
      if (!present)
        {
          res = sdmmc_res(OS_NO_MEDIA);
          goto fail_rollback;
        }

      flags = spin_lock_irqsave(&priv->lock);
      if (slot->abort_requested || priv->media_abort_pending)
        {
          bool media_chg = priv->media_abort_pending;
          spin_unlock_irqrestore(&priv->lock, flags);
          res = sdmmc_res(media_chg ? OS_MEDIA_CHANGED : OS_CANCELLED);
          goto fail_rollback;
        }
      slot->info.media_generation =
        sdmmc_next_media_gen(slot->info.media_generation);
      slot->info.flags |= OS_BLOCK_FLAG_MEDIA_PRESENT;
      if (wp || priv->csd_write_protect)
        {
          slot->info.flags |= OS_BLOCK_FLAG_READ_ONLY;
        }
      else
        {
          slot->info.flags &= ~(uint32_t)OS_BLOCK_FLAG_READ_ONLY;
        }
      slot->card_initialized = true;
      priv->opening = false;
      out_gen = slot->info.media_generation;
      spin_unlock_irqrestore(&priv->lock, flags);
    }
  else
    {
      flags = spin_lock_irqsave(&priv->lock);
      if (slot->abort_requested || priv->media_abort_pending ||
          !slot->card_initialized)
        {
          bool media_chg = priv->media_abort_pending || !slot->card_initialized;
          spin_unlock_irqrestore(&priv->lock, flags);
          res = sdmmc_res(media_chg ? OS_MEDIA_CHANGED : OS_CANCELLED);
          goto fail_rollback;
        }
      if (wp || priv->csd_write_protect)
        {
          slot->info.flags |= OS_BLOCK_FLAG_READ_ONLY;
        }
      else
        {
          slot->info.flags &= ~(uint32_t)OS_BLOCK_FLAG_READ_ONLY;
        }
      priv->opening = false;
      out_gen = slot->info.media_generation;
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  *out_media_gen = out_gen;
  return OS_RESULT_OK;

fail_rollback:
  if (res.code == OS_MEDIA_CHANGED)
    {
      bool cur_present = true;
      bool cur_wp = false;

      if (sdmmc_read_slot_signals(slot, &cur_present, &cur_wp).code == OS_OK &&
          !cur_present)
        {
          res = sdmmc_res(OS_NO_MEDIA);
        }
    }

  flags = spin_lock_irqsave(&priv->lock);
  slot->card_initialized = false;
  slot->info.flags &= ~(uint32_t)OS_BLOCK_FLAG_MEDIA_PRESENT;
  priv->bus_acquired = false;
  priv->opening = false;
  priv->card_busy_pending = false;
  priv->erase_seq_pending = false;
  slot->abort_requested = false;
  priv->media_abort_pending = false;
  spin_unlock_irqrestore(&priv->lock, flags);

  slot->hc->ops->abort_halt(slot->hc);
  slot->hc->ops->power_off(slot->hc);
  slot->hc->ops->release_bus_hw(slot->hc);
  return res;
}

static void sdmmc_block_close(os_block_backend *hw)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  bool was_acquired = false;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  slot->abort_requested = false;
  priv->media_abort_pending = false;
  priv->card_busy_pending = false;
  priv->erase_seq_pending = false;
  priv->opening = false;
  slot->card_initialized = false;
  slot->info.flags &= ~(uint32_t)OS_BLOCK_FLAG_MEDIA_PRESENT;
  priv->xfer_active = false;
  priv->xfer_launching = false;
  priv->xfer_done_pending = false;
  was_acquired = priv->bus_acquired;
  priv->bus_acquired = false;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (was_acquired)
    {
      slot->hc->ops->abort_halt(slot->hc);
      slot->hc->ops->power_off(slot->hc);
      slot->hc->ops->release_bus_hw(slot->hc);
    }
}

static void sdmmc_block_abort(os_block_backend *hw)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  os_sdmmc_hc_backend *hc;
  bool wake = false;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  hc = slot->hc;
  slot->abort_requested = true;
  if (priv->xfer_active)
    {
      priv->xfer_status = sdmmc_res(OS_CANCELLED);
      priv->xfer_done_pending = true;
      priv->xfer_active = false;
      wake = !priv->xfer_launching;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake)
    {
      (void)nxsem_post(&priv->xfer_done_sem);
    }

  if (hc != NULL && hc->ops != NULL && hc->ops->wake_waiters != NULL)
    {
      hc->ops->wake_waiters(hc);
    }
}

static void sdmmc_block_clear_abort(os_block_backend *hw)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  /* [EXP-04] Clear residual user abort while preserving async media removal */
  slot->abort_requested = false;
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
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  bool present = false;
  bool wp = false;
  bool bus_on = false;
  bool was_init = false;
  bool is_init = false;
  bool ro = false;
  uint32_t rca_snap = 0u;
  uint32_t gen = 0u;
  irqstate_t flags;
  os_result res;

  flags = spin_lock_irqsave(&priv->lock);
  bus_on = priv->bus_acquired;
  was_init = slot->card_initialized;
  rca_snap = slot->rca;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (bus_on)
    {
      res = sdmmc_read_slot_signals(slot, &present, &wp);
      if (res.code != OS_OK)
        {
          return res;
        }

      /* [ARCH-B2-2] & [EXP-01] For removable slots without an EXTI edge-IRQ
       * (both CD-less and polled-CD slots), verify live card identity/state
       * via CMD13 when bus traffic is allowed by the caller.
       */
      if (present &&
          was_init &&
          allow_bus_xfer &&
          sdmmc_slot_needs_cmd13_liveness(slot))
        {
          bool alive = false;

          res = sdmmc_probe_card_alive_cmd13(slot, rca_snap, deadline, &alive);
          sdmmc_block_clear_abort(&slot->block_hw);
          if (res.code != OS_OK)
            {
              return res;
            }
          if (!alive)
            {
              present = false;
            }
        }
    }

  if (bus_on && !present)
    {
      sdmmc_mark_card_removed(slot);
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (!bus_on)
    {
      present = false;
    }

  is_init = present && slot->card_initialized;
  ro = is_init && (wp || priv->csd_write_protect);
  if (is_init)
    {
      if (ro)
        {
          slot->info.flags |= OS_BLOCK_FLAG_READ_ONLY;
        }
      else
        {
          slot->info.flags &= ~(uint32_t)OS_BLOCK_FLAG_READ_ONLY;
        }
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

static os_result sdmmc_block_query_presence(os_block_backend *hw,
                                            bool *out_present)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);

  if (out_present == NULL)
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }

  *out_present = false;
  if (slot->hc == NULL || slot->hc->ops == NULL ||
      slot->hc->ops->get_slot_signals == NULL)
    {
      return sdmmc_res(OS_UNAVAILABLE);
    }

  return sdmmc_read_slot_signals(slot, out_present, NULL);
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

  flags = spin_lock_irqsave(&priv->lock);
  *out = slot->info;
  spin_unlock_irqrestore(&priv->lock, flags);

  return OS_RESULT_OK;
}

static os_result sdmmc_block_read(os_block_backend *hw,
                                  uint64_t start_lba,
                                  uint8_t *buf,
                                  uint32_t sector_count,
                                  os_deadline deadline)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  const os_block_family_config_t *fcfg = sdmmc_slot_fcfg(slot);
  uint64_t total_bytes;
  bool present = false;
  bool wp = false;
  os_result sig_res;
  os_result res;

  if (buf == NULL || sector_count == 0u)
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }

  total_bytes = (uint64_t)sector_count * (uint64_t)OS_SDMMC_SECTOR_BYTES;
  if (total_bytes > (uint64_t)SIZE_MAX ||
      total_bytes > (uint64_t)UINTPTR_MAX ||
      (uintptr_t)buf > UINTPTR_MAX - ((uintptr_t)total_bytes - 1u))
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(sdmmc_enter_media_op(slot));

  sig_res = sdmmc_read_slot_signals(slot, &present, &wp);
  if (sig_res.code != OS_OK)
    {
      sdmmc_clear_abort_flags(slot);
      return sig_res;
    }
  if (!present)
    {
      sdmmc_mark_card_removed(slot);
      sdmmc_clear_abort_flags(slot);
      return sdmmc_res(OS_MEDIA_CHANGED);
    }

  res = sdmmc_validate_wire_span(slot, start_lba, (uint64_t)sector_count);
  if (res.code != OS_OK)
    {
      sdmmc_clear_abort_flags(slot);
      return res;
    }

  if (sdmmc_is_card_busy_pending(slot))
    {
      res = sdmmc_wait_card_tran(slot, deadline, false);
      if (res.code != OS_OK)
        {
          sdmmc_clear_abort_flags(slot);
          return res;
        }
    }

  if (fcfg->dma.rx_mode == OS_TRANSPORT_DMA)
    {
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      res = sdmmc_xfer_sectors_dma(slot,
                                   start_lba,
                                   NULL,
                                   buf,
                                   sector_count,
                                   false,
                                   deadline);
#else
      res = sdmmc_res(OS_UNSUPPORTED);
#endif
    }
  else
    {
      res = sdmmc_xfer_sectors_cpu(slot,
                                   start_lba,
                                   NULL,
                                   buf,
                                   sector_count,
                                   false,
                                   deadline);
    }

  sdmmc_clear_abort_flags(slot);
  return res;
}

static os_result sdmmc_block_write(os_block_backend *hw,
                                   uint64_t start_lba,
                                   const uint8_t *buf,
                                   uint32_t sector_count,
                                   os_deadline deadline)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  const os_block_family_config_t *fcfg = sdmmc_slot_fcfg(slot);
  uint64_t total_bytes;
  bool present = false;
  bool wp = false;
  os_result sig_res;
  os_result res;

  if (buf == NULL || sector_count == 0u)
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }

  total_bytes = (uint64_t)sector_count * (uint64_t)OS_SDMMC_SECTOR_BYTES;
  if (total_bytes > (uint64_t)SIZE_MAX ||
      total_bytes > (uint64_t)UINTPTR_MAX ||
      (uintptr_t)buf > UINTPTR_MAX - ((uintptr_t)total_bytes - 1u))
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(sdmmc_enter_media_op(slot));

  sig_res = sdmmc_read_slot_signals(slot, &present, &wp);
  if (sig_res.code != OS_OK)
    {
      sdmmc_clear_abort_flags(slot);
      return sig_res;
    }
  if (!present)
    {
      sdmmc_mark_card_removed(slot);
      sdmmc_clear_abort_flags(slot);
      return sdmmc_res(OS_MEDIA_CHANGED);
    }
  if (wp || priv->csd_write_protect)
    {
      sdmmc_clear_abort_flags(slot);
      return sdmmc_res(OS_PERMISSION_DENIED);
    }

  res = sdmmc_validate_wire_span(slot, start_lba, (uint64_t)sector_count);
  if (res.code != OS_OK)
    {
      sdmmc_clear_abort_flags(slot);
      return res;
    }

  if (sdmmc_is_card_busy_pending(slot))
    {
      res = sdmmc_wait_card_tran(slot, deadline, false);
      if (res.code != OS_OK)
        {
          sdmmc_clear_abort_flags(slot);
          return res;
        }
    }

  if (fcfg->dma.tx_mode == OS_TRANSPORT_DMA)
    {
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      res = sdmmc_xfer_sectors_dma(slot,
                                   start_lba,
                                   buf,
                                   NULL,
                                   sector_count,
                                   true,
                                   deadline);
#else
      res = sdmmc_res(OS_UNSUPPORTED);
#endif
    }
  else
    {
      res = sdmmc_xfer_sectors_cpu(slot,
                                   start_lba,
                                   buf,
                                   NULL,
                                   sector_count,
                                   true,
                                   deadline);
    }

  sdmmc_clear_abort_flags(slot);
  return res;
}

static os_result sdmmc_block_sync(os_block_backend *hw, os_deadline deadline)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  bool present = false;
  bool wp = false;
  os_result sig_res;
  os_result res;

  OS_TRY(sdmmc_enter_media_op(slot));

  sig_res = sdmmc_read_slot_signals(slot, &present, &wp);
  if (sig_res.code != OS_OK)
    {
      sdmmc_clear_abort_flags(slot);
      return sig_res;
    }
  if (!present)
    {
      sdmmc_mark_card_removed(slot);
      sdmmc_clear_abort_flags(slot);
      return sdmmc_res(OS_MEDIA_CHANGED);
    }

  res = sdmmc_wait_card_tran(slot, deadline, false);
  sdmmc_clear_abort_flags(slot);
  return res;
}

static os_result sdmmc_block_trim(os_block_backend *hw,
                                  uint64_t start_lba,
                                  uint64_t sector_count,
                                  os_deadline deadline)
{
  os_sdmmc_slot *slot = OS_CONTAINER_OF(hw, os_sdmmc_slot, block_hw);
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  bool present = false;
  bool wp = false;
  bool is_emmc;
  uint32_t first_wire;
  uint32_t last_wire;
  os_sdmmc_cmd cmd;
  os_result sig_res;
  os_result res;

  if (sector_count == 0u)
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(sdmmc_enter_media_op(slot));

  sig_res = sdmmc_read_slot_signals(slot, &present, &wp);
  if (sig_res.code != OS_OK)
    {
      sdmmc_clear_abort_flags(slot);
      return sig_res;
    }
  if (!present)
    {
      sdmmc_mark_card_removed(slot);
      sdmmc_clear_abort_flags(slot);
      return sdmmc_res(OS_MEDIA_CHANGED);
    }
  if (wp || priv->csd_write_protect)
    {
      sdmmc_clear_abort_flags(slot);
      return sdmmc_res(OS_PERMISSION_DENIED);
    }

  is_emmc = (slot->info.media_kind == OS_BLOCK_MEDIA_EMMC);
  if ((slot->info.flags & OS_BLOCK_FLAG_SUPPORTS_TRIM) == 0u ||
      (is_emmc && !slot->emmc_supports_trim))
    {
      sdmmc_clear_abort_flags(slot);
      return sdmmc_res(OS_UNSUPPORTED);
    }

  res = sdmmc_validate_wire_span(slot, start_lba, sector_count);
  if (res.code != OS_OK)
    {
      sdmmc_clear_abort_flags(slot);
      return res;
    }

  if (sdmmc_is_card_busy_pending(slot))
    {
      res = sdmmc_wait_card_tran(slot, deadline, false);
      if (res.code != OS_OK)
        {
          sdmmc_clear_abort_flags(slot);
          return res;
        }
    }
  else if (sdmmc_slot_needs_cmd13_liveness(slot))
    {
      bool alive = false;

      res = sdmmc_probe_card_alive_cmd13(slot, slot->rca, deadline, &alive);
      if (res.code != OS_OK)
        {
          sdmmc_clear_abort_flags(slot);
          return res;
        }
      if (!alive)
        {
          sdmmc_mark_card_removed(slot);
          sdmmc_clear_abort_flags(slot);
          return sdmmc_res(OS_MEDIA_CHANGED);
        }
    }

  first_wire = sdmmc_sector_wire_addr(slot, start_lba);
  last_wire = sdmmc_sector_wire_addr(slot, start_lba + sector_count - 1ULL);

  /* Start erase block / group command (SD CMD32 / eMMC CMD35):
   * Per SD Spec §4.3.5.1 & JEDEC JESD84-B51 §6.6.9, if an earlier trim was
   * aborted/timed out after CMD32/35 before CMD38, sending CMD32/35 again
   * raises ERASE_SEQ_ERROR (0x10000000) and resets the open sequence; retry
   * CMD32/35 once in that exact case so back-to-back trims succeed cleanly.
   * Defer clearing erase_seq_pending until CMD32/35 actually executes on the
   * wire (res.code == OS_OK) so a pre-wire timeout/abort keeps it armed.
   */
  {
    bool prev_erase_open = sdmmc_is_erase_seq_pending(slot);

    memset(&cmd, 0, sizeof(cmd));
    cmd.cmd_index = is_emmc
                      ? SDMMC_CMD_ERASE_GROUP_START
                      : SDMMC_CMD_ERASE_WR_BLK_START;
    cmd.resp_kind = OS_SDMMC_RESP_R1;
    cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
    cmd.arg = first_wire;
    res = sdmmc_exec_cmd(slot, &cmd, deadline);
    if (res.code == OS_OK)
      {
        sdmmc_set_erase_seq_pending(slot, false);
        if (prev_erase_open)
          {
            uint32_t r1_err = cmd.resp[0] & SDMMC_R1_ERROR_MASK;

            if (r1_err != 0u &&
                (r1_err & ~(SDMMC_R1_ERASE_SEQ_ERROR | SDMMC_R1_ERASE_RESET)) == 0u)
              {
                memset(&cmd, 0, sizeof(cmd));
                cmd.cmd_index = is_emmc
                                  ? SDMMC_CMD_ERASE_GROUP_START
                                  : SDMMC_CMD_ERASE_WR_BLK_START;
                cmd.resp_kind = OS_SDMMC_RESP_R1;
                cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
                cmd.arg = first_wire;
                res = sdmmc_exec_cmd(slot, &cmd, deadline);
              }
          }
      }
    if (res.code == OS_OK)
      {
        res = sdmmc_decode_r1_error(cmd.resp[0], false);
      }
    if (res.code != OS_OK)
      {
        res = sdmmc_recover_after_trim_error(slot, deadline, res);
        sdmmc_clear_abort_flags(slot);
        return res;
      }
    sdmmc_set_erase_seq_pending(slot, true);
  }

  /* End erase block / group command (SD CMD33 / eMMC CMD36) */
  memset(&cmd, 0, sizeof(cmd));
  cmd.cmd_index = is_emmc
                    ? SDMMC_CMD_ERASE_GROUP_END
                    : SDMMC_CMD_ERASE_WR_BLK_END;
  cmd.resp_kind = OS_SDMMC_RESP_R1;
  cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
  cmd.arg = last_wire;
  res = sdmmc_exec_cmd(slot, &cmd, deadline);
  if (res.code == OS_OK)
    {
      if ((cmd.resp[0] &
           (SDMMC_R1_ERASE_RESET | SDMMC_R1_ERASE_SEQ_ERROR)) != 0u)
        {
          sdmmc_set_erase_seq_pending(slot, false);
        }
      res = sdmmc_decode_r1_error(cmd.resp[0], false);
    }
  if (res.code != OS_OK)
    {
      res = sdmmc_recover_after_trim_error(slot, deadline, res);
      sdmmc_clear_abort_flags(slot);
      return res;
    }

  /* [B2-5] & [EXP-03] Execute erase / TRIM passing caller deadline directly;
   * mark card_busy_pending prior to CMD38 so an aborted/timed-out TRIM still
   * awaits TRAN before subsequent data/erase commands.
   */
  sdmmc_set_card_busy_pending(slot, true);
  memset(&cmd, 0, sizeof(cmd));
  cmd.cmd_index = SDMMC_CMD_ERASE;
  cmd.resp_kind = OS_SDMMC_RESP_R1B;
  cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
  cmd.arg = is_emmc ? 1u : 0u;
  res = sdmmc_exec_cmd(slot, &cmd, deadline);
  if (res.code == OS_OK)
    {
      sdmmc_set_erase_seq_pending(slot, false);
      res = sdmmc_decode_r1_error(cmd.resp[0], false);
    }
  if (res.code == OS_OK)
    {
      res = sdmmc_wait_card_tran(slot, deadline, false);
      if (res.code == OS_IO_ERROR && slot->block_port != NULL)
        {
          os_block_backend_notify_event(slot->block_port, OS_BLOCK_EV_IO_ERROR);
        }
    }
  else
    {
      res = sdmmc_recover_after_trim_error(slot, deadline, res);
    }

  sdmmc_clear_abort_flags(slot);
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

static bool sdmmc_valid_bus_width(os_sdmmc_bus_width width)
{
  return width == OS_SDMMC_BUS_WIDTH_1B ||
         width == OS_SDMMC_BUS_WIDTH_4B ||
         width == OS_SDMMC_BUS_WIDTH_8B;
}

os_result os_sdmmc_slot_init(os_sdmmc_slot *slot,
                             const os_device_desc *dev,
                             os_sdmmc_hc_backend *hc,
                             const os_sdmmc_slot_caps *caps)
{
  const os_block_family_config_t *fcfg;
  const os_sdmmc_hc_backend_ops *ops;
  os_sdmmc_slot_caps caps_copy;
  sdmmc_sync_priv *priv;
  irqstate_t flags;

  if (up_interrupt_context())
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

  if (!sdmmc_valid_bus_width(caps->max_bus_width) ||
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
  if (ops->acquire_bus_hw == NULL ||
      ops->release_bus_hw == NULL ||
      ops->set_bus == NULL ||
      ops->power_up_clocks == NULL ||
      ops->power_off == NULL ||
      ops->get_slot_signals == NULL ||
      ops->exec_cmd == NULL ||
      ops->wait_busy == NULL ||
      ops->abort_halt == NULL)
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_block_family_config_t *)(uintptr_t)dev->family_config;
  if (fcfg->max_hz == 0u ||
      fcfg->dma.tx_mode > OS_TRANSPORT_DMA ||
      fcfg->dma.rx_mode != fcfg->dma.tx_mode ||
      (fcfg->bounce_bytes % OS_SDMMC_SECTOR_BYTES) != 0u ||
      (fcfg->bounce_bytes > 0u && fcfg->bounce_buf == NULL) ||
      (fcfg->bounce_bytes == 0u && fcfg->bounce_buf != NULL))
    {
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }

  if (fcfg->dma.tx_mode == OS_TRANSPORT_POLL)
    {
      if (ops->xfer_poll == NULL)
        {
          return sdmmc_res(OS_INVALID_ARGUMENT);
        }
    }
  else if (fcfg->dma.tx_mode == OS_TRANSPORT_IRQ)
    {
      if (ops->xfer_irq == NULL)
        {
          return sdmmc_res(OS_INVALID_ARGUMENT);
        }
    }
  else
    {
#if defined(__NuttX__) && !defined(CONFIG_OS_DMA)
      return sdmmc_res(OS_UNSUPPORTED);
#else
      if (ops->xfer_dma == NULL ||
          (fcfg->dma.tx_max_step_bytes > 0u &&
           fcfg->dma.tx_max_step_bytes < OS_SDMMC_SECTOR_BYTES) ||
          (fcfg->dma.rx_max_step_bytes > 0u &&
           fcfg->dma.rx_max_step_bytes < OS_SDMMC_SECTOR_BYTES))
        {
          return sdmmc_res(OS_INVALID_ARGUMENT);
        }
#endif
    }

  caps_copy = *caps;

  /* Prevent semaphore handle leak if slot is re-initialized across re-boots */
  sdmmc_detach_if_tracked(slot);

  memset(slot, 0, sizeof(*slot));
  priv = sdmmc_slot_priv(slot);
  spin_lock_init(&priv->lock);
  if (nxsem_init(&priv->xfer_done_sem, 0, 0) != 0)
    {
      return sdmmc_res(OS_NO_MEMORY);
    }

  slot->block_hw.ops = &k_sdmmc_block_ops;
  slot->dev = dev;
  slot->hc = hc;
  slot->caps = caps_copy;
  slot->info.sector_bytes = OS_SDMMC_SECTOR_BYTES;
  if (caps_copy.removable)
    {
      slot->info.flags |= OS_BLOCK_FLAG_REMOVABLE;
    }

  slot->block_port = os_block_backend_register(dev, &slot->block_hw);
  if (slot->block_port == NULL)
    {
      (void)nxsem_destroy(&priv->xfer_done_sem);
      memset(slot, 0, sizeof(*slot));
      return sdmmc_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_sdmmc_list_lock);
  priv->next_slot = g_sdmmc_slots_head;
  g_sdmmc_slots_head = slot;
  spin_unlock_irqrestore(&g_sdmmc_list_lock, flags);

  return OS_RESULT_OK;
}

void os_sdmmc_hc_notify_xfer_done(os_sdmmc_slot *slot, os_result status)
{
  sdmmc_sync_priv *priv;
  bool wake = false;
  irqstate_t flags;

  if (slot == NULL || !sdmmc_slot_is_tracked(slot))
    {
      return;
    }

  priv = sdmmc_slot_priv(slot);
  flags = spin_lock_irqsave(&priv->lock);
  if (priv->xfer_active)
    {
      priv->xfer_status = status;
      priv->xfer_done_pending = true;
      priv->xfer_active = false;
      wake = !priv->xfer_launching;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake)
    {
      (void)nxsem_post(&priv->xfer_done_sem);
    }
}

void os_sdmmc_hc_notify_card_detect(os_sdmmc_slot *slot, bool inserted)
{
  sdmmc_sync_priv *priv;
  os_sdmmc_hc_backend *hc;
  os_block_port *port;
  bool wake_xfer = false;
  uint32_t next_gen;
  uint32_t keep_flags;
  uint32_t event;
  irqstate_t flags;

  if (slot == NULL || !sdmmc_slot_is_tracked(slot))
    {
      return;
    }

  priv = sdmmc_slot_priv(slot);
  flags = spin_lock_irqsave(&priv->lock);
  if (!slot->caps.has_card_detect || !slot->caps.has_card_detect_irq)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return;
    }

  hc = slot->hc;
  port = slot->block_port;
  next_gen = sdmmc_next_media_gen(slot->info.media_generation);
  keep_flags = slot->info.flags & (uint32_t)OS_BLOCK_FLAG_REMOVABLE;

  priv->csd_write_protect = false;
  priv->card_busy_pending = false;
  priv->erase_seq_pending = false;
  slot->card_initialized = false;
  memset(&slot->info, 0, sizeof(slot->info));
  slot->info.sector_bytes = OS_SDMMC_SECTOR_BYTES;
  slot->info.flags = keep_flags;
  slot->info.media_generation = next_gen;
  slot->abort_requested = true;
  priv->media_abort_pending = true;

  if (priv->xfer_active)
    {
      priv->xfer_status = sdmmc_res(OS_MEDIA_CHANGED);
      priv->xfer_done_pending = true;
      priv->xfer_active = false;
      wake_xfer = !priv->xfer_launching;
    }

  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake_xfer)
    {
      (void)nxsem_post(&priv->xfer_done_sem);
    }

  if (hc != NULL && hc->ops != NULL && hc->ops->wake_waiters != NULL)
    {
      hc->ops->wake_waiters(hc);
    }

  event = inserted ? OS_BLOCK_EV_MEDIA_INSERTED : OS_BLOCK_EV_MEDIA_REMOVED;
  if (port != NULL)
    {
      os_block_backend_notify_event(port, event);
    }
}
