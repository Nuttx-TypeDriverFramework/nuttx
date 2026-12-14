#include <nuttx/config.h>
#include "dma_internal.h"

#include <string.h>

/* Active DMA mappings are caller-owned opaque os_dma_mapping structs tracked
 * globally only by an O(1) active counter.
 */
uint32_t g_os_dma_active_mappings;

static bool dma_window_allows_dir(const os_memory_window *win, uint8_t dir)
{
  uint8_t req = (dir == OS_DMA_DIR_RX) ? OS_MEMORY_ACCESS_WRITE
                                       : OS_MEMORY_ACCESS_READ;
  return (win->access & req) == req;
}

static bool dma_span_line_aligned(uintptr_t addr, size_t len, uint16_t line)
{
  return os_dma_priv_is_pow2_u32(line) &&
         (addr % (uintptr_t)line) == 0u &&
         (len % (size_t)line) == 0u;
}

static os_result dma_sync_dir_span(const os_cache_ops *ops,
                                   const os_memory_window *win, uint8_t dir,
                                   uintptr_t addr, size_t len,
                                   bool align_outward)
{
  uintptr_t c_start = addr;
  size_t c_len = len;

  if (win->cache_policy == OS_CACHE_POLICY_NONE)
    {
      return OS_RESULT_OK;
    }
  if (align_outward &&
      !os_dma_priv_cache_align_range(addr, len, win->cache_line_bytes,
                                     &c_start, &c_len))
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }
  if (dir == OS_DMA_DIR_TX)
    {
      return win->cache_policy == OS_CACHE_POLICY_WRITE_BACK
               ? os_dma_priv_cache_clean(ops, c_start, c_len)
               : OS_RESULT_OK;
    }
  if (ops == NULL || ops->invalidate == NULL)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }
  ops->invalidate(c_start, c_len);
  return OS_RESULT_OK;
}

static os_result dma_alloc_bounce_buf(uint8_t master_id, uint8_t dir,
                                      uint32_t req_bytes, uint32_t hw_align,
                                      uint32_t min_alloc_align,
                                      bool round_to_line,
                                      os_memory_window *out_win,
                                      const os_cache_ops **out_cache_ops,
                                      uint8_t **out_cpu_buf,
                                      uintptr_t *out_bus_addr,
                                      uint32_t *out_span,
                                      uint64_t *out_topo_seq)
{
  uint32_t base_span;
  uint32_t alloc_align;
  uint32_t attempt;

  if (os_typed_in_bad_thread_context())
    {
      return dma_res(OS_INVALID_CONTEXT);
    }
  if (master_id == 0u)
    {
      return dma_res(OS_DMA_UNREACHABLE);
    }
  if (req_bytes > UINT32_MAX - (hw_align - 1u))
    {
      return dma_res(OS_NO_MEMORY);
    }
  base_span = (req_bytes + (hw_align - 1u)) & ~(hw_align - 1u);
  alloc_align = min_alloc_align > hw_align ? min_alloc_align : hw_align;

  for (attempt = 0u; attempt < 2u; attempt++)
    {
      uint8_t *dma_buf = NULL;
      uintptr_t bus_addr = 0u;
      size_t alloc_bytes = 0u;
      uint32_t span = base_span;
      uint64_t snap_seq = 0ULL;
      os_result res;

      res = os_dma_priv_alloc(master_id, OS_DMA_ALLOC_FAST, (size_t)span,
                              (size_t)alloc_align, false, &dma_buf, &bus_addr,
                              &alloc_bytes);
      if (res.code != OS_OK)
        {
          return res;
        }

      memset(out_win, 0, sizeof(*out_win));
      if ((bus_addr % hw_align) != 0u ||
          !os_dma_priv_lookup_live_window_snapshot(
            (uintptr_t)dma_buf, (size_t)span, out_win, out_cache_ops, NULL,
            &snap_seq))
        {
          (void)os_dma_free(dma_buf);
          return dma_res(OS_ALIGNMENT_ERROR);
        }

      if (out_win->cache_policy != OS_CACHE_POLICY_NONE)
        {
          uint32_t line = out_win->cache_line_bytes;
          uint32_t need_span = span;

          if (!os_dma_priv_is_pow2_u32(line) ||
              !os_dma_priv_cache_ops_valid_for_dir(*out_cache_ops,
                                                   out_win->cache_policy, dir))
            {
              (void)os_dma_free(dma_buf);
              return dma_res(OS_CONFIG_CONFLICT);
            }
          if ((span % line) != 0u)
            {
              if (span > UINT32_MAX - (line - 1u))
                {
                  (void)os_dma_free(dma_buf);
                  return dma_res(OS_NO_MEMORY);
                }
              need_span = (span + (line - 1u)) & ~(line - 1u);
            }
          /* Never widen span past alloc_bytes or invalidate across a shared
           * cache line if os_dma_update_window_policy() raced mid-allocation.
           */
          if (((uintptr_t)dma_buf % (uintptr_t)line) != 0u ||
              alloc_bytes < (size_t)need_span)
            {
              (void)os_dma_free(dma_buf);
              if (attempt == 0u)
                {
                  if (line > alloc_align)
                    {
                      alloc_align = line;
                    }
                  continue;
                }
              return dma_res(OS_BUSY);
            }
          if (!os_dma_priv_span_in_window(out_win, (uintptr_t)dma_buf,
                                          (size_t)need_span))
            {
              (void)os_dma_free(dma_buf);
              return dma_res(OS_NO_MEMORY);
            }
          if (round_to_line)
            {
              span = need_span;
            }
        }

      *out_cpu_buf = dma_buf;
      *out_bus_addr = bus_addr;
      *out_span = span;
      if (out_topo_seq != NULL)
        {
          *out_topo_seq = snap_seq;
        }
      return OS_RESULT_OK;
    }

  return dma_res(OS_BUSY);
}

static os_result dma_commit_mapping(os_dma_mapping *out_mapping,
                                    uint8_t *caller_buf, uint8_t *dma_buf,
                                    uintptr_t bus_addr, uint32_t length,
                                    uint32_t dma_span,
                                    const os_memory_window *win, uint8_t dir,
                                    uint8_t master_id, bool bounced,
                                    uint64_t snap_seq)
{
  irqstate_t flags = spin_lock_irqsave(&g_os_dma_lock);

  if (g_os_dma_topology_updating)
    {
      return dma_unlock_res(flags, OS_BUSY);
    }
  if (!g_os_dma_has_topology)
    {
      return dma_unlock_res(flags, OS_UNAVAILABLE);
    }
  if (os_dma_priv_topo_seq_locked() != snap_seq)
    {
      return dma_unlock_res(flags, OS_BUSY);
    }
  if (g_os_dma_active_mappings == UINT32_MAX)
    {
      return dma_unlock_res(flags, OS_NO_MEMORY);
    }
  g_os_dma_active_mappings++;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  memset(out_mapping, 0, sizeof(*out_mapping));
  out_mapping->caller_buf = caller_buf;
  out_mapping->dma_buf = dma_buf;
  out_mapping->bus_addr = bus_addr;
  out_mapping->length = length;
  out_mapping->dma_span = dma_span;
  out_mapping->state_magic = OS_DMA_MAPPING_ACTIVE_MAGIC;
  out_mapping->cache_line_bytes = win->cache_line_bytes;
  out_mapping->cache_policy = win->cache_policy;
  out_mapping->direction = dir;
  out_mapping->master_id = master_id;
  out_mapping->flags =
    (bounced ? OS_DMA_MAP_FLAG_BOUNCED : 0u) |
    ((win->cache_policy == OS_CACHE_POLICY_NONE) ? OS_DMA_MAP_FLAG_COHERENT : 0u);
  return OS_RESULT_OK;
}

os_result os_dma_sync_range(uintptr_t cpu_addr, size_t len, os_dma_sync_op op)
{
  os_memory_window win;
  const os_cache_ops *cache_ops = NULL;
  bool has_topo = false;
  uintptr_t c_start = 0u;
  size_t c_len = 0u;
  uint8_t eff_policy;

  if (len == 0u || cpu_addr > UINTPTR_MAX - (len - 1u) ||
      (op != OS_DMA_SYNC_CLEAN && op != OS_DMA_SYNC_INVALIDATE &&
       op != OS_DMA_SYNC_CLEAN_INVALIDATE))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  memset(&win, 0, sizeof(win));
  if (!os_dma_priv_lookup_live_window_snapshot(cpu_addr, len, &win,
                                               &cache_ops, &has_topo, NULL))
    {
      return dma_res(has_topo ? OS_DMA_UNREACHABLE : OS_UNAVAILABLE);
    }
  if (win.cache_policy == OS_CACHE_POLICY_NONE ||
      (op == OS_DMA_SYNC_CLEAN &&
       (win.cache_policy == OS_CACHE_POLICY_WRITE_THROUGH ||
        (win.access & OS_MEMORY_ACCESS_WRITE) == 0u)))
    {
      return OS_RESULT_OK;
    }
  if (!os_dma_priv_is_pow2_u32(win.cache_line_bytes))
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }

  if (op == OS_DMA_SYNC_INVALIDATE)
    {
      if (!dma_span_line_aligned(cpu_addr, len, win.cache_line_bytes))
        {
          return dma_res(OS_ALIGNMENT_ERROR);
        }
      if (cache_ops == NULL || cache_ops->invalidate == NULL)
        {
          return dma_res(OS_CONFIG_CONFLICT);
        }
      cache_ops->invalidate(cpu_addr, len);
      return OS_RESULT_OK;
    }

  if (!os_dma_priv_cache_align_range(cpu_addr, len, win.cache_line_bytes,
                                     &c_start, &c_len))
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }
  if (op == OS_DMA_SYNC_CLEAN)
    {
      return os_dma_priv_cache_clean(cache_ops, c_start, c_len);
    }

  eff_policy = (win.cache_policy == OS_CACHE_POLICY_WRITE_BACK &&
                (win.access & OS_MEMORY_ACCESS_WRITE) != 0u)
                 ? (uint8_t)OS_CACHE_POLICY_WRITE_BACK
                 : (uint8_t)OS_CACHE_POLICY_WRITE_THROUGH;
  return os_dma_priv_cache_clean_invalidate(cache_ops, eff_policy,
                                            c_start, c_len);
}

/* =========================================================================
 * DMA Mapping (Caller-Owned Value Struct), Bounce & Streaming Primitives
 * =========================================================================
 */

static os_result prepare_internal(uint8_t dir, uint8_t master_id,
                                  const uint8_t *tx_buf, uint8_t *rx_buf,
                                  uint32_t len, uint16_t align_bytes,
                                  bool allow_bounce,
                                  os_dma_mapping *out_mapping)
{
  os_memory_window caller_win;
  os_memory_window dma_win;
  const os_cache_ops *cache_ops = NULL;
  bool has_topo = false;
  uintptr_t caller_addr;
  uintptr_t bus_addr = 0u;
  uint8_t *dma_buf = NULL;
  uint32_t dma_span = len;
  uint32_t align = align_bytes > 1u ? (uint32_t)align_bytes : 1u;
  uint64_t snap_seq = 0ULL;
  bool reachable;
  bool hw_aligned;
  bool rx_unaligned;
  bool bounced;
  os_result res;

  if (out_mapping != NULL)
    {
      *out_mapping = OS_DMA_MAPPING_NONE;
    }
  if (out_mapping == NULL || len == 0u || master_id >= OS_DMA_MAX_MASTERS ||
      !os_dma_priv_is_pow2_u32(align) ||
      (dir == OS_DMA_DIR_TX ? tx_buf == NULL : rx_buf == NULL))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  caller_addr = (dir == OS_DMA_DIR_TX) ? (uintptr_t)tx_buf : (uintptr_t)rx_buf;
  memset(&caller_win, 0, sizeof(caller_win));
  if (!os_dma_priv_lookup_live_window_snapshot(caller_addr, (size_t)len,
                                               &caller_win, &cache_ops,
                                               &has_topo, &snap_seq))
    {
      return dma_res(has_topo ? OS_DMA_UNREACHABLE : OS_UNAVAILABLE);
    }
  if (!dma_window_allows_dir(&caller_win, dir))
    {
      return dma_res(OS_PERMISSION_DENIED);
    }

  /* master_id == 0 explicitly checks master_mask bit 0 on DMA prepare paths. */
  reachable = (caller_win.master_mask & (UINT64_C(1) << master_id)) != 0ULL;
  bus_addr = caller_win.dma_base + (caller_addr - caller_win.cpu_base);
  hw_aligned = (bus_addr % align) == 0u && (len % align) == 0u;
  rx_unaligned = dir == OS_DMA_DIR_RX &&
                 caller_win.cache_policy != OS_CACHE_POLICY_NONE &&
                 !dma_span_line_aligned(caller_addr, (size_t)len,
                                        caller_win.cache_line_bytes);

  if (reachable && hw_aligned && !rx_unaligned)
    {
      dma_win = caller_win;
      dma_buf = (uint8_t *)caller_addr;
      bounced = false;
      if (dma_win.cache_policy != OS_CACHE_POLICY_NONE)
        {
          irqstate_t flags = spin_lock_irqsave(&g_os_dma_lock);
          bool cur_has_topo = g_os_dma_has_topology;
          bool updating = g_os_dma_topology_updating;
          uint64_t cur_seq = os_dma_priv_topo_seq_locked();
          spin_unlock_irqrestore(&g_os_dma_lock, flags);
          if (!cur_has_topo)
            {
              return dma_res(OS_UNAVAILABLE);
            }
          if (updating || cur_seq != snap_seq)
            {
              return dma_res(OS_BUSY);
            }
          res = dma_sync_dir_span(cache_ops, &dma_win, dir,
                                  caller_addr, (size_t)len, true);
          if (res.code != OS_OK)
            {
              return res;
            }
        }
    }
  else
    {
      uint64_t bounce_seq = 0ULL;

      if (!allow_bounce)
        {
          return dma_res(!reachable ? OS_DMA_UNREACHABLE : OS_ALIGNMENT_ERROR);
        }
      res = dma_alloc_bounce_buf(master_id, dir, len, align, align, false,
                                 &dma_win, &cache_ops, &dma_buf,
                                 &bus_addr, &dma_span, &bounce_seq);
      if (res.code != OS_OK)
        {
          return res;
        }
      if (bounce_seq != snap_seq)
        {
          os_memory_window recheck_win;
          bool recheck_topo = false;
          uint64_t recheck_seq = 0ULL;

          memset(&recheck_win, 0, sizeof(recheck_win));
          if (!os_dma_priv_lookup_live_window_snapshot(
                caller_addr, (size_t)len, &recheck_win, NULL, &recheck_topo,
                &recheck_seq))
            {
              (void)os_dma_free(dma_buf);
              return dma_res(recheck_topo ? OS_DMA_UNREACHABLE
                                          : OS_UNAVAILABLE);
            }
          if (!dma_window_allows_dir(&recheck_win, dir))
            {
              (void)os_dma_free(dma_buf);
              return dma_res(OS_PERMISSION_DENIED);
            }
          if (recheck_seq != bounce_seq)
            {
              (void)os_dma_free(dma_buf);
              return dma_res(OS_BUSY);
            }
        }
      snap_seq = bounce_seq;
      bounced = true;
      if (dir == OS_DMA_DIR_TX)
        {
          memcpy(dma_buf, tx_buf, len);
          if (dma_span > len)
            {
              memset(dma_buf + len, 0, dma_span - len);
            }
        }
      res = dma_sync_dir_span(cache_ops, &dma_win, dir,
                              (uintptr_t)dma_buf, (size_t)dma_span, true);
      if (res.code != OS_OK)
        {
          (void)os_dma_free(dma_buf);
          return res;
        }
    }

  res = dma_commit_mapping(out_mapping, (uint8_t *)caller_addr,
                           dma_buf, bus_addr, len, dma_span,
                           &dma_win, dir, master_id, bounced, snap_seq);
  if (res.code != OS_OK && bounced)
    {
      (void)os_dma_free(dma_buf);
    }
  return res;
}

os_result os_dma_prepare_tx(uint8_t master_id, const uint8_t *buf, uint32_t len,
                            uint16_t align_bytes, bool allow_bounce,
                            os_dma_mapping *out_mapping)
{
  return prepare_internal(OS_DMA_DIR_TX, master_id, buf, NULL, len,
                          align_bytes, allow_bounce, out_mapping);
}

os_result os_dma_prepare_rx(uint8_t master_id, uint8_t *buf, uint32_t len,
                            uint16_t align_bytes, bool allow_bounce,
                            os_dma_mapping *out_mapping)
{
  return prepare_internal(OS_DMA_DIR_RX, master_id, NULL, buf, len,
                          align_bytes, allow_bounce, out_mapping);
}

os_result os_dma_mapping_get_info(const os_dma_mapping *mapping,
                                  os_dma_mapping_info *out)
{
  irqstate_t flags;

  if (out == NULL)
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }
  if (mapping == NULL)
    {
      return dma_res(OS_NOT_FOUND);
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (!os_dma_mapping_is_active(mapping))
    {
      return dma_unlock_res(flags, OS_NOT_FOUND);
    }
  memset(out, 0, sizeof(*out));
  out->bus_addr = mapping->bus_addr;
  out->cpu_addr = mapping->dma_buf;
  out->length = mapping->length;
  out->master_id = mapping->master_id;
  out->bounced = (mapping->flags & OS_DMA_MAP_FLAG_BOUNCED) != 0u;
  out->coherent = (mapping->flags & OS_DMA_MAP_FLAG_COHERENT) != 0u;
  return dma_unlock_res(flags, OS_OK);
}

os_result os_dma_mapping_complete(os_dma_mapping *mapping,
                                  uint32_t valid_bytes, bool hardware_quiesced)
{
  irqstate_t flags;
  const os_cache_ops *cache_ops;
  uint8_t policy;
  uint16_t line;
  uint8_t *rx_caller;
  uint8_t *dma_buf;
  size_t inv_len;
  uintptr_t c_start = 0u;
  size_t c_len = 0u;
  uint8_t dir;
  bool bounced;
  bool need_inv;

  if (!hardware_quiesced)
    {
      return dma_res(OS_BUSY);
    }
  if (mapping == NULL)
    {
      return dma_res(OS_NOT_FOUND);
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (!os_dma_mapping_is_active(mapping))
    {
      return dma_unlock_res(flags, OS_NOT_FOUND);
    }
  if (valid_bytes > mapping->length)
    {
      return dma_unlock_res(flags, OS_INVALID_ARGUMENT);
    }
  if ((mapping->flags & OS_DMA_MAP_FLAG_COMPLETED) != 0u)
    {
      return dma_unlock_res(flags, OS_OK);
    }

  cache_ops = g_os_dma_has_topology ? g_os_dma_cache_ops : NULL;
  policy = mapping->cache_policy;
  line = mapping->cache_line_bytes;
  rx_caller = mapping->caller_buf;
  dma_buf = mapping->dma_buf;
  dir = mapping->direction;
  bounced = (mapping->flags & OS_DMA_MAP_FLAG_BOUNCED) != 0u;
  inv_len = bounced ? (size_t)mapping->dma_span : (size_t)mapping->length;
  need_inv = (dir == OS_DMA_DIR_RX && valid_bytes > 0u &&
              (!bounced || rx_caller != NULL) &&
              policy != OS_CACHE_POLICY_NONE);
  if (need_inv &&
      (!g_os_dma_has_topology || cache_ops == NULL ||
       cache_ops->invalidate == NULL ||
       !os_dma_priv_cache_align_range((uintptr_t)dma_buf, inv_len,
                                      line, &c_start, &c_len)))
    {
      return dma_unlock_res(flags, g_os_dma_has_topology
                                     ? OS_CONFIG_CONFLICT
                                     : OS_UNAVAILABLE);
    }
  mapping->flags |= OS_DMA_MAP_FLAG_COMPLETED;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  if (dir == OS_DMA_DIR_RX && valid_bytes > 0u &&
      (!bounced || rx_caller != NULL))
    {
      if (need_inv)
        {
          cache_ops->invalidate(c_start, c_len);
        }
      if (bounced)
        {
          memcpy(rx_caller, dma_buf, valid_bytes);
        }
    }
  return OS_RESULT_OK;
}

os_result os_dma_mapping_release(os_dma_mapping *mapping)
{
  bool bad_ctx;
  irqstate_t flags;
  uint8_t *heap_free_ptr = NULL;

  if (mapping == NULL)
    {
      return dma_res(OS_NOT_FOUND);
    }

  /* Sample IRQ/ISR state before spin_lock_irqsave() disables interrupts. */
  bad_ctx = os_typed_in_bad_thread_context();
  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (!os_dma_mapping_is_active(mapping))
    {
      return dma_unlock_res(flags, OS_NOT_FOUND);
    }
  if ((mapping->flags & OS_DMA_MAP_FLAG_BOUNCED) != 0u)
    {
      if (bad_ctx)
        {
          return dma_unlock_res(flags, OS_INVALID_CONTEXT);
        }
      heap_free_ptr = mapping->dma_buf;
    }

  memset(mapping, 0, sizeof(*mapping));
  if (g_os_dma_active_mappings > 0u)
    {
      g_os_dma_active_mappings--;
    }
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  if (heap_free_ptr != NULL)
    {
      (void)os_dma_free(heap_free_ptr);
    }
  return OS_RESULT_OK;
}

static os_result stream_require_bounce(uint8_t master_id, bool allow_bounce,
                                       uint16_t deny_code)
{
  if (!allow_bounce)
    {
      return dma_res(deny_code);
    }
  return os_dma_max_bounce_block(master_id) == 0u ? dma_res(OS_DMA_UNREACHABLE)
                                                  : OS_RESULT_OK;
}

static os_result stream_init_common(os_dma_stream *stream, uint8_t dir,
                                    uint8_t master_id, const uint8_t *tx_buf,
                                    uint8_t *rx_buf, uint32_t len,
                                    uint16_t align_bytes,
                                    uint32_t max_step_bytes, bool allow_bounce)
{
  os_memory_window win;
  bool has_topo = false;
  uintptr_t addr;
  uint32_t align = align_bytes > 1u ? (uint32_t)align_bytes : 1u;
  uint32_t max_step = max_step_bytes > 0u ? max_step_bytes : UINT32_MAX;
  uint32_t mid_start = 0u;
  uint32_t mid_end = 0u;
  bool reachable;
  bool hw_aligned;
  os_result res;

  if (stream == NULL || len == 0u || master_id >= OS_DMA_MAX_MASTERS ||
      !os_dma_priv_is_pow2_u32(align) ||
      (dir == OS_DMA_DIR_TX ? tx_buf == NULL : rx_buf == NULL))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  memset(stream, 0, sizeof(*stream));
  addr = (dir == OS_DMA_DIR_TX) ? (uintptr_t)tx_buf : (uintptr_t)rx_buf;
  memset(&win, 0, sizeof(win));
  if (!os_dma_priv_lookup_live_window_snapshot(addr, (size_t)len,
                                               &win, NULL, &has_topo, NULL))
    {
      return dma_res(has_topo ? OS_DMA_UNREACHABLE : OS_UNAVAILABLE);
    }
  if (!dma_window_allows_dir(&win, dir))
    {
      return dma_res(OS_PERMISSION_DENIED);
    }

  reachable = (win.master_mask & (UINT64_C(1) << master_id)) != 0ULL;
  hw_aligned = ((win.dma_base + (addr - win.cpu_base)) % align) == 0u &&
               (len % align) == 0u;

  if (!reachable)
    {
      res = stream_require_bounce(master_id, allow_bounce, OS_DMA_UNREACHABLE);
      if (res.code != OS_OK)
        {
          return res;
        }
    }
  else if (dir == OS_DMA_DIR_TX || win.cache_policy == OS_CACHE_POLICY_NONE)
    {
      if (hw_aligned)
        {
          mid_end = len;
        }
      else if ((res = stream_require_bounce(master_id, allow_bounce,
                                            OS_ALIGNMENT_ERROR)).code != OS_OK)
        {
          return res;
        }
    }
  else
    {
      uint16_t line = win.cache_line_bytes;
      uintptr_t mask = (uintptr_t)line - 1u;

      if (!os_dma_priv_is_pow2_u32(line) ||
          addr > UINTPTR_MAX - (size_t)len || addr > UINTPTR_MAX - mask)
        {
          return dma_res(OS_CONFIG_CONFLICT);
        }
      if (hw_aligned && max_step >= (uint32_t)line &&
          dma_span_line_aligned(addr, (size_t)len, line))
        {
          mid_end = len;
        }
      else
        {
          uintptr_t end = addr + (uintptr_t)len;
          uintptr_t a_start = (addr + mask) & ~mask;
          uintptr_t a_end = end & ~mask;

          res = stream_require_bounce(master_id, allow_bounce,
                                      OS_ALIGNMENT_ERROR);
          if (res.code != OS_OK)
            {
              return res;
            }
          if (max_step >= (uint32_t)line &&
              a_end > a_start && (a_end - a_start) >= (uintptr_t)line &&
              ((uint32_t)line % align) == 0u &&
              ((a_start - addr) % align) == 0u &&
              ((end - a_end) % align) == 0u &&
              ((win.dma_base + (a_start - win.cpu_base)) % align) == 0u)
            {
              mid_start = (uint32_t)(a_start - addr);
              mid_end = (uint32_t)(a_end - addr);
            }
        }
    }

  if (dir == OS_DMA_DIR_TX)
    {
      stream->buf.tx = tx_buf;
    }
  else
    {
      stream->buf.rx = rx_buf;
    }
  stream->total_len = len;
  stream->mid_start = mid_start;
  stream->mid_end = mid_end;
  stream->max_step_bytes = max_step;
  stream->align_bytes = align_bytes > 1u ? align_bytes : 1u;
  stream->master_id = master_id;
  stream->dir = dir;
  stream->allow_bounce = allow_bounce;
  return OS_RESULT_OK;
}

os_result os_dma_stream_init_tx(os_dma_stream *stream, uint8_t master_id,
                                const uint8_t *buf, uint32_t len,
                                uint16_t align_bytes, uint32_t max_step_bytes,
                                bool allow_bounce)
{
  return stream_init_common(stream, OS_DMA_DIR_TX, master_id, buf, NULL,
                            len, align_bytes, max_step_bytes, allow_bounce);
}

os_result os_dma_stream_init_rx(os_dma_stream *stream, uint8_t master_id,
                                uint8_t *buf, uint32_t len,
                                uint16_t align_bytes, uint32_t max_step_bytes,
                                bool allow_bounce)
{
  return stream_init_common(stream, OS_DMA_DIR_RX, master_id, NULL, buf,
                            len, align_bytes, max_step_bytes, allow_bounce);
}

os_result os_dma_stream_next(os_dma_stream *stream,
                             os_dma_mapping_info *out_seg)
{
  uint32_t step_len;
  uint32_t align;
  bool in_mid;
  bool has_topo;
  irqstate_t flags;
  os_result res;

  if (stream == NULL || out_seg == NULL)
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }
  if (os_dma_mapping_is_active(&stream->active_mapping))
    {
      return dma_res(OS_BUSY);
    }
  if (stream->offset >= stream->total_len)
    {
      memset(out_seg, 0, sizeof(*out_seg));
      return OS_RESULT_OK;
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  has_topo = g_os_dma_has_topology;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);
  if (!has_topo)
    {
      return dma_res(OS_UNAVAILABLE);
    }

  align = stream->align_bytes > 1u ? stream->align_bytes : 1u;
  in_mid = stream->offset >= stream->mid_start &&
           stream->offset < stream->mid_end;

  if (in_mid)
    {
      step_len = stream->mid_end - stream->offset;
      if (step_len > stream->max_step_bytes)
        {
          os_memory_window w;
          uintptr_t cur = (stream->dir == OS_DMA_DIR_TX)
                            ? (uintptr_t)(stream->buf.tx + stream->offset)
                            : (uintptr_t)(stream->buf.rx + stream->offset);
          uint32_t gran = align;
          if (stream->dir == OS_DMA_DIR_RX &&
              os_dma_priv_lookup_live_window_snapshot(cur, step_len,
                                                      &w, NULL, NULL, NULL) &&
              w.cache_policy != OS_CACHE_POLICY_NONE &&
              w.cache_line_bytes > gran)
            {
              gran = w.cache_line_bytes;
            }
          step_len = (stream->max_step_bytes / gran) * gran;
          if (step_len == 0u)
            {
              return dma_res(OS_INVALID_ARGUMENT);
            }
        }
    }
  else
    {
      uint32_t region_end = (stream->mid_end > stream->mid_start &&
                             stream->offset < stream->mid_start)
                              ? stream->mid_start
                              : stream->total_len;
      uint32_t max_blk;
      uint32_t cap;
      uint32_t rem;

      if (os_typed_in_bad_thread_context())
        {
          return dma_res(OS_INVALID_CONTEXT);
        }
      max_blk = os_dma_max_bounce_block(stream->master_id);
      if (max_blk == 0u)
        {
          return dma_res(OS_DMA_UNREACHABLE);
        }
      cap = max_blk < stream->max_step_bytes ? max_blk : stream->max_step_bytes;
      rem = region_end - stream->offset;
      if (rem <= cap)
        {
          step_len = rem;
          if ((step_len & (align - 1u)) != 0u &&
              (step_len > UINT32_MAX - (align - 1u) ||
               ((step_len + (align - 1u)) & ~(align - 1u)) > max_blk))
            {
              step_len = (max_blk / align) * align;
              if (step_len == 0u)
                {
                  return dma_res(OS_NO_MEMORY);
                }
            }
        }
      else
        {
          step_len = (cap / align) * align;
          if (step_len == 0u)
            {
              step_len = cap;
            }
        }
    }

  res = prepare_internal(
    stream->dir, stream->master_id,
    stream->dir == OS_DMA_DIR_TX ? (stream->buf.tx + stream->offset) : NULL,
    stream->dir == OS_DMA_DIR_RX ? (stream->buf.rx + stream->offset) : NULL,
    step_len, stream->align_bytes, in_mid ? false : stream->allow_bounce,
    &stream->active_mapping);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_dma_mapping_get_info(&stream->active_mapping, out_seg);
  if (res.code != OS_OK)
    {
      (void)os_dma_mapping_release(&stream->active_mapping);
    }
  return res;
}

os_result os_dma_stream_complete_step(os_dma_stream *stream,
                                      uint32_t valid_bytes,
                                      bool hardware_quiesced)
{
  uint32_t mapping_len;
  uint16_t mapping_line;
  os_result res;

  if (stream == NULL || stream->active_mapping.state_magic == 0u)
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }
  mapping_len = stream->active_mapping.length;
  mapping_line = (stream->dir == OS_DMA_DIR_RX &&
                  stream->active_mapping.cache_policy != OS_CACHE_POLICY_NONE)
                   ? stream->active_mapping.cache_line_bytes
                   : 0u;
  res = os_dma_mapping_complete(&stream->active_mapping,
                                valid_bytes, hardware_quiesced);
  if (res.code != OS_OK)
    {
      return res;
    }
  res = os_dma_mapping_release(&stream->active_mapping);
  if (res.code != OS_OK)
    {
      return res;
    }
  stream->offset += valid_bytes;
  if (stream->allow_bounce && valid_bytes < mapping_len &&
      stream->mid_end > stream->mid_start &&
      stream->offset > stream->mid_start &&
      stream->offset < stream->mid_end)
    {
      uintptr_t base = (stream->dir == OS_DMA_DIR_TX)
                         ? (uintptr_t)stream->buf.tx
                         : (uintptr_t)stream->buf.rx;
      uintptr_t cur_addr = base + (uintptr_t)stream->offset;

      if ((stream->align_bytes > 1u &&
           ((stream->offset - stream->mid_start) % stream->align_bytes) != 0u) ||
          (mapping_line > 1u && (cur_addr % (uintptr_t)mapping_line) != 0u))
        {
          stream->mid_start = 0u;
          stream->mid_end = 0u;
        }
    }
  return OS_RESULT_OK;
}

void os_dma_stream_close(os_dma_stream *stream)
{
  if (stream != NULL && os_dma_mapping_is_active(&stream->active_mapping))
    {
      (void)os_dma_mapping_release(&stream->active_mapping);
    }
}

os_result os_dma_prepare_circular_rx(uint8_t master_id, uint8_t *ring_cpu,
                                     uint32_t ring_bytes, uint16_t align_bytes,
                                     uint32_t max_step_bytes,
                                     uintptr_t *out_bus_addr)
{
  os_memory_window ring_win;
  const os_cache_ops *cache_ops = NULL;
  uint64_t snap_seq = 0ULL;
  bool has_topo = false;
  uint32_t align = align_bytes > 1u ? (uint32_t)align_bytes : 1u;
  uint32_t max_step = max_step_bytes > 0u ? max_step_bytes : UINT32_MAX;
  uintptr_t bus_addr;
  irqstate_t flags;
  os_result res;

  if (out_bus_addr != NULL)
    {
      *out_bus_addr = 0u;
    }
  if (ring_cpu == NULL || ring_bytes < 4u || master_id >= OS_DMA_MAX_MASTERS ||
      !os_dma_priv_is_pow2_u32(align) || out_bus_addr == NULL)
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  memset(&ring_win, 0, sizeof(ring_win));
  if (!os_dma_priv_lookup_live_window_snapshot((uintptr_t)ring_cpu,
                                               (size_t)ring_bytes,
                                               &ring_win, &cache_ops,
                                               &has_topo, &snap_seq))
    {
      return dma_res(has_topo ? OS_DMA_UNREACHABLE : OS_UNAVAILABLE);
    }
  if ((ring_win.access & OS_MEMORY_ACCESS_WRITE) == 0u)
    {
      return dma_res(OS_PERMISSION_DENIED);
    }
  if ((ring_win.master_mask & (UINT64_C(1) << master_id)) == 0ULL)
    {
      return dma_res(OS_DMA_UNREACHABLE);
    }

  bus_addr = ring_win.dma_base + ((uintptr_t)ring_cpu - ring_win.cpu_base);
  if ((bus_addr % align) != 0u || (ring_bytes % align) != 0u ||
      ring_bytes > max_step ||
      (ring_win.cache_policy != OS_CACHE_POLICY_NONE &&
       !dma_span_line_aligned((uintptr_t)ring_cpu, (size_t)ring_bytes,
                              ring_win.cache_line_bytes)))
    {
      return dma_res(OS_ALIGNMENT_ERROR);
    }

  if (!os_dma_priv_validate_cache_ops_for_policy(cache_ops,
                                                 ring_win.cache_policy))
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }

  res = os_dma_priv_cache_clean_invalidate_span(cache_ops, &ring_win,
                                                (uintptr_t)ring_cpu,
                                                (size_t)ring_bytes);
  if (res.code == OS_OK)
    {
      bool seq_ok;

      flags = spin_lock_irqsave(&g_os_dma_lock);
      seq_ok = g_os_dma_has_topology && !g_os_dma_topology_updating &&
               os_dma_priv_topo_seq_locked() == snap_seq;
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      if (!seq_ok)
        {
          return dma_res(OS_BUSY);
        }
      *out_bus_addr = bus_addr;
    }
  return res;
}

void os_dma_invalidate_circular_range(const uint8_t *ring_cpu,
                                      uint32_t ring_bytes,
                                      uint32_t offset, uint32_t count)
{
  os_memory_window win;
  const os_cache_ops *cache_ops = NULL;
  uint32_t first;
  uintptr_t c_start = 0u;
  size_t c_len = 0u;

  if (ring_cpu == NULL || ring_bytes == 0u || count == 0u ||
      !os_dma_priv_lookup_live_window_snapshot((uintptr_t)ring_cpu,
                                               (size_t)ring_bytes,
                                               &win, &cache_ops, NULL, NULL) ||
      win.cache_policy == OS_CACHE_POLICY_NONE ||
      cache_ops == NULL || cache_ops->invalidate == NULL ||
      !dma_span_line_aligned((uintptr_t)ring_cpu, (size_t)ring_bytes,
                             win.cache_line_bytes))
    {
      return;
    }

  if (count >= ring_bytes)
    {
      offset = 0u;
      count = ring_bytes;
    }
  else
    {
      offset %= ring_bytes;
    }

  first = (count < (ring_bytes - offset)) ? count : (ring_bytes - offset);
  if (os_dma_priv_cache_align_range((uintptr_t)(ring_cpu + offset),
                                    (size_t)first, win.cache_line_bytes,
                                    &c_start, &c_len))
    {
      cache_ops->invalidate(c_start, c_len);
    }
  if (count > first &&
      os_dma_priv_cache_align_range((uintptr_t)ring_cpu,
                                    (size_t)(count - first),
                                    win.cache_line_bytes, &c_start, &c_len))
    {
      cache_ops->invalidate(c_start, c_len);
    }
}

os_result os_dma_prepare_fixed_byte(uint8_t master_id, os_dma_dir dir,
                                    uint8_t *local_line, uint32_t local_bytes,
                                    uint8_t fill_byte, uint16_t align_bytes,
                                    uintptr_t *out_bus_addr,
                                    os_dma_mapping *out_fallback_mapping)
{
  os_memory_window win;
  const os_cache_ops *cache_ops = NULL;
  uint8_t *b_cpu = NULL;
  uintptr_t b_bus = 0u;
  uint32_t b_bytes = 0u;
  uint64_t snap_seq = 0ULL;
  uint32_t align = align_bytes > 1u ? (uint32_t)align_bytes : 1u;
  uint8_t dir_u8;
  irqstate_t flags;
  bool has_topo;
  os_result res;

  if (out_bus_addr != NULL)
    {
      *out_bus_addr = 0u;
    }
  if (out_fallback_mapping != NULL)
    {
      *out_fallback_mapping = OS_DMA_MAPPING_NONE;
    }
  if (master_id >= OS_DMA_MAX_MASTERS || !os_dma_priv_is_pow2_u32(align) ||
      out_bus_addr == NULL || out_fallback_mapping == NULL ||
      (dir != OS_DMA_DIR_TX && dir != OS_DMA_DIR_RX))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }
  dir_u8 = (uint8_t)dir;

  flags = spin_lock_irqsave(&g_os_dma_lock);
  has_topo = g_os_dma_has_topology;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);
  if (!has_topo)
    {
      return dma_res(OS_UNAVAILABLE);
    }

  if (local_line != NULL && local_bytes >= align &&
      os_dma_priv_lookup_live_window_snapshot((uintptr_t)local_line,
                                              (size_t)local_bytes,
                                              &win, &cache_ops, NULL,
                                              &snap_seq) &&
      (win.access & OS_MEMORY_ACCESS_RW) == OS_MEMORY_ACCESS_RW &&
      (win.master_mask & (UINT64_C(1) << master_id)) != 0ULL)
    {
      uintptr_t bus = win.dma_base + ((uintptr_t)local_line - win.cpu_base);
      if ((bus % align) == 0u &&
          (win.cache_policy == OS_CACHE_POLICY_NONE ||
           dma_span_line_aligned((uintptr_t)local_line, (size_t)local_bytes,
                                 win.cache_line_bytes)))
        {
          if (dir == OS_DMA_DIR_TX)
            {
              memset(local_line, fill_byte, align);
            }
          res = dma_sync_dir_span(cache_ops, &win, dir_u8,
                                  (uintptr_t)local_line, (size_t)local_bytes,
                                  false);
          if (res.code == OS_OK)
            {
              bool seq_ok;

              flags = spin_lock_irqsave(&g_os_dma_lock);
              seq_ok = g_os_dma_has_topology && !g_os_dma_topology_updating &&
                       os_dma_priv_topo_seq_locked() == snap_seq;
              spin_unlock_irqrestore(&g_os_dma_lock, flags);
              if (!seq_ok)
                {
                  return dma_res(OS_BUSY);
                }
              *out_bus_addr = bus;
            }
          return res;
        }
    }

  {
    uint32_t line = os_dma_cache_line_bytes();
    uint32_t bounce_align = line > align ? line : align;

    res = dma_alloc_bounce_buf(master_id, dir_u8, align, align, bounce_align,
                               true, &win, &cache_ops, &b_cpu, &b_bus,
                               &b_bytes, &snap_seq);
  }
  if (res.code != OS_OK)
    {
      return res;
    }
  if (dir == OS_DMA_DIR_TX)
    {
      memset(b_cpu, fill_byte, b_bytes);
    }
  res = dma_sync_dir_span(cache_ops, &win, dir_u8, (uintptr_t)b_cpu,
                          (size_t)b_bytes, false);
  if (res.code == OS_OK)
    {
      res = dma_commit_mapping(out_fallback_mapping, NULL, b_cpu, b_bus,
                               b_bytes, b_bytes, &win, dir_u8, master_id, true,
                               snap_seq);
    }
  if (res.code != OS_OK)
    {
      (void)os_dma_free(b_cpu);
      return res;
    }

  *out_bus_addr = b_bus;
  return OS_RESULT_OK;
}
