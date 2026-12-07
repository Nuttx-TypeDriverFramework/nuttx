#include <drivers/typed/platform/dma_internal.h>

#include <string.h>

/* Active DMA mappings are caller-owned opaque os_dma_mapping structs tracked
 * globally only by an O(1) active counter.
 */
uint32_t g_os_dma_active_mappings;

os_result os_dma_sync_range(uintptr_t cpu_addr,
                            size_t len,
                            os_dma_sync_op op)
{
  os_memory_window win;
  const os_cache_ops *cache_ops = NULL;
  bool has_topo = false;
  uintptr_t c_start = 0u;
  size_t c_len = 0u;

  if (len == 0u || cpu_addr > UINTPTR_MAX - (len - 1u) ||
      (op != OS_DMA_SYNC_CLEAN &&
       op != OS_DMA_SYNC_INVALIDATE &&
       op != OS_DMA_SYNC_CLEAN_INVALIDATE))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  memset(&win, 0, sizeof(win));
  if (!os_dma_priv_lookup_live_window_snapshot(cpu_addr, len, &win, &cache_ops, &has_topo))
    {
      return dma_res(has_topo ? OS_DMA_UNREACHABLE : OS_UNAVAILABLE);
    }

  if (win.cache_policy == OS_CACHE_POLICY_NONE)
    {
      return OS_RESULT_OK;
    }

  if (op == OS_DMA_SYNC_CLEAN &&
      (win.cache_policy == OS_CACHE_POLICY_WRITE_THROUGH ||
       (win.access & OS_MEMORY_ACCESS_WRITE) == 0u))
    {
      return OS_RESULT_OK;
    }

  if (win.cache_line_bytes == 0u ||
      (win.cache_line_bytes & (win.cache_line_bytes - 1u)) != 0u)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }

  if (op == OS_DMA_SYNC_INVALIDATE)
    {
      /* Raw INVALIDATE must never round outward across unaligned boundaries
       * (could discard unrelated dirty neighbor data sharing the cache line).
       */
      if ((cpu_addr % (uintptr_t)win.cache_line_bytes) != 0u ||
          (len % (size_t)win.cache_line_bytes) != 0u)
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

  if (cache_ops == NULL)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }

  if (op == OS_DMA_SYNC_CLEAN)
    {
      if (cache_ops->clean != NULL)
        {
          cache_ops->clean(c_start, c_len);
          return OS_RESULT_OK;
        }
      if (cache_ops->clean_invalidate != NULL)
        {
          cache_ops->clean_invalidate(c_start, c_len);
          return OS_RESULT_OK;
        }
      return dma_res(OS_CONFIG_CONFLICT);
    }

  /* OS_DMA_SYNC_CLEAN_INVALIDATE */
  if (win.cache_policy == OS_CACHE_POLICY_WRITE_BACK &&
      (win.access & OS_MEMORY_ACCESS_WRITE) != 0u)
    {
      if (cache_ops->clean_invalidate != NULL)
        {
          cache_ops->clean_invalidate(c_start, c_len);
          return OS_RESULT_OK;
        }
      if (cache_ops->clean != NULL && cache_ops->invalidate != NULL)
        {
          cache_ops->clean(c_start, c_len);
          cache_ops->invalidate(c_start, c_len);
          return OS_RESULT_OK;
        }
      return dma_res(OS_CONFIG_CONFLICT);
    }

  if (cache_ops->invalidate == NULL)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }

  cache_ops->invalidate(c_start, c_len);
  return OS_RESULT_OK;
}

/* =========================================================================
 * DMA Mapping (Caller-Owned Value Struct), Bounce & Streaming Primitives
 * =========================================================================
 */

static os_result prepare_internal(uint8_t dir,
                                  uint8_t master_id,
                                  const uint8_t *tx_buf,
                                  uint8_t *rx_buf,
                                  uint32_t len,
                                  uint16_t align_bytes,
                                  bool allow_bounce,
                                  os_dma_mapping *out_mapping)
{
  os_memory_window caller_win_copy;
  os_memory_window dma_win_copy;
  const os_cache_ops *cache_ops = NULL;
  bool has_topo = false;
  uintptr_t caller_addr;
  uintptr_t bus_addr = 0u;
  uint8_t *dma_buf = NULL;
  uint32_t dma_span = len;
  uint32_t align = align_bytes > 1u ? (uint32_t)align_bytes : 1u;
  uint64_t master_bit;
  bool reachable;
  bool hw_aligned;
  bool rx_cache_unaligned = false;
  bool bounced = false;
  irqstate_t flags;

  if (out_mapping != NULL)
    {
      *out_mapping = OS_DMA_MAPPING_NONE;
    }

  if (out_mapping == NULL || len == 0u || master_id >= 64u ||
      (align & (align - 1u)) != 0u ||
      (dir == OS_DMA_DIR_TX && tx_buf == NULL) ||
      (dir == OS_DMA_DIR_RX && rx_buf == NULL))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  caller_addr = dir == OS_DMA_DIR_TX ? (uintptr_t)tx_buf : (uintptr_t)rx_buf;
  if (!os_dma_priv_lookup_live_window_snapshot(caller_addr, (size_t)len,
                                   &caller_win_copy,
                                   &cache_ops, &has_topo))
    {
      return dma_res(has_topo ? OS_DMA_UNREACHABLE : OS_UNAVAILABLE);
    }

  /* 1. Access permission check (always enforced, even with bounce) */
  if (dir == OS_DMA_DIR_RX &&
      (caller_win_copy.access & OS_MEMORY_ACCESS_WRITE) == 0u)
    {
      return dma_res(OS_PERMISSION_DENIED);
    }
  if (dir == OS_DMA_DIR_TX &&
      (caller_win_copy.access & OS_MEMORY_ACCESS_READ) == 0u)
    {
      return dma_res(OS_PERMISSION_DENIED);
    }

  /* 2. Master reachability & alignment checks */
  master_bit = UINT64_C(1) << master_id;
  reachable = (caller_win_copy.master_mask & master_bit) != 0ULL;
  bus_addr = caller_win_copy.dma_base + (caller_addr - caller_win_copy.cpu_base);
  hw_aligned = (bus_addr % align) == 0u && (len % align) == 0u;

  if (dir == OS_DMA_DIR_RX &&
      caller_win_copy.cache_policy != OS_CACHE_POLICY_NONE)
    {
      uint16_t line = caller_win_copy.cache_line_bytes;
      if (line == 0u || (caller_addr % line) != 0u || (len % line) != 0u)
        {
          rx_cache_unaligned = true;
        }
    }

  if (reachable && hw_aligned && !rx_cache_unaligned)
    {
      /* Zero-copy path (0 heap allocation, ISR-safe) */
      dma_win_copy = caller_win_copy;
      dma_buf = (uint8_t *)caller_addr;
      dma_span = len;
      bounced = false;

      if (dma_win_copy.cache_policy != OS_CACHE_POLICY_NONE)
        {
          uintptr_t c_start = 0u;
          size_t c_len = 0u;
          if (!os_dma_priv_cache_align_range(caller_addr, (size_t)len,
                                 dma_win_copy.cache_line_bytes,
                                 &c_start, &c_len))
            {
              return dma_res(OS_CONFIG_CONFLICT);
            }

          if (dir == OS_DMA_DIR_TX &&
              dma_win_copy.cache_policy == OS_CACHE_POLICY_WRITE_BACK)
            {
              if (cache_ops == NULL ||
                  (cache_ops->clean == NULL &&
                   cache_ops->clean_invalidate == NULL))
                {
                  return dma_res(OS_CONFIG_CONFLICT);
                }
              if (cache_ops->clean != NULL)
                {
                  cache_ops->clean(c_start, c_len);
                }
              else
                {
                  cache_ops->clean_invalidate(c_start, c_len);
                }
            }
          else if (dir == OS_DMA_DIR_RX)
            {
              if (cache_ops == NULL || cache_ops->invalidate == NULL)
                {
                  return dma_res(OS_CONFIG_CONFLICT);
                }
              cache_ops->invalidate(caller_addr, (size_t)len);
            }
        }
    }
  else
    {
      uint32_t rounded_len;
      os_result alloc_res;

      if (!allow_bounce)
        {
          return dma_res(!reachable ? OS_DMA_UNREACHABLE : OS_ALIGNMENT_ERROR);
        }

      if (up_interrupt_context())
        {
          return dma_res(OS_INVALID_CONTEXT);
        }

      if (master_id == 0u)
        {
          return dma_res(OS_DMA_UNREACHABLE);
        }

      if (len > UINT32_MAX - (align - 1u))
        {
          return dma_res(OS_NO_MEMORY);
        }
      rounded_len = (len + (align - 1u)) & ~(align - 1u);

      /* Sole bounce path: borrow cache-line-isolated memory from heaps[] */
      alloc_res = os_dma_alloc(master_id,
                               OS_DMA_ALLOC_FAST,
                               (size_t)rounded_len,
                               (size_t)align,
                               &dma_buf,
                               &bus_addr);
      if (alloc_res.code != OS_OK)
        {
          return alloc_res;
        }

      if ((bus_addr % align) != 0u ||
          !os_dma_priv_lookup_live_window_snapshot((uintptr_t)dma_buf,
                                       (size_t)rounded_len,
                                       &dma_win_copy,
                                       &cache_ops,
                                       NULL))
        {
          (void)os_dma_free(dma_buf);
          return dma_res(OS_ALIGNMENT_ERROR);
        }

      if (dma_win_copy.cache_policy != OS_CACHE_POLICY_NONE)
        {
          bool ops_ok = (cache_ops != NULL);
          if (dir == OS_DMA_DIR_RX)
            {
              ops_ok = ops_ok && (cache_ops->invalidate != NULL);
            }
          else if (dma_win_copy.cache_policy == OS_CACHE_POLICY_WRITE_BACK)
            {
              ops_ok = ops_ok &&
                       (cache_ops->clean != NULL ||
                        cache_ops->clean_invalidate != NULL);
            }
          if (!ops_ok)
            {
              (void)os_dma_free(dma_buf);
              return dma_res(OS_CONFIG_CONFLICT);
            }
        }

      dma_span = rounded_len;
      bounced = true;
      if (dir == OS_DMA_DIR_TX)
        {
          memcpy(dma_buf, tx_buf, len);
          if (rounded_len > len)
            {
              memset(dma_buf + len, 0, rounded_len - len);
            }

          if (dma_win_copy.cache_policy == OS_CACHE_POLICY_WRITE_BACK)
            {
              uintptr_t c_start = 0u;
              size_t c_len = 0u;
              if (os_dma_priv_cache_align_range((uintptr_t)dma_buf, (size_t)rounded_len,
                                    dma_win_copy.cache_line_bytes,
                                    &c_start, &c_len))
                {
                  if (cache_ops->clean != NULL)
                    {
                      cache_ops->clean(c_start, c_len);
                    }
                  else if (cache_ops->clean_invalidate != NULL)
                    {
                      cache_ops->clean_invalidate(c_start, c_len);
                    }
                }
            }
        }
      else if (dir == OS_DMA_DIR_RX &&
               dma_win_copy.cache_policy != OS_CACHE_POLICY_NONE)
        {
          uintptr_t c_start = 0u;
          size_t c_len = 0u;
          if (os_dma_priv_cache_align_range((uintptr_t)dma_buf, (size_t)rounded_len,
                                dma_win_copy.cache_line_bytes,
                                &c_start, &c_len))
            {
              cache_ops->invalidate(c_start, c_len);
            }
        }
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (!g_os_dma_has_topology || g_os_dma_active_mappings == UINT32_MAX)
    {
      bool had_topo = g_os_dma_has_topology;
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      if (bounced && dma_buf != NULL)
        {
          (void)os_dma_free(dma_buf);
        }
      return dma_res(had_topo ? OS_NO_MEMORY : OS_UNAVAILABLE);
    }
  g_os_dma_active_mappings++;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  memset(out_mapping, 0, sizeof(*out_mapping));
  out_mapping->caller_buf = (dir == OS_DMA_DIR_RX)
                              ? rx_buf
                              : (uint8_t *)(uintptr_t)tx_buf;
  out_mapping->dma_buf = dma_buf;
  out_mapping->bus_addr = bus_addr;
  out_mapping->length = len;
  out_mapping->dma_span = dma_span;
  out_mapping->state_magic = OS_DMA_MAPPING_ACTIVE_MAGIC;
  out_mapping->cache_line_bytes = dma_win_copy.cache_line_bytes;
  out_mapping->cache_policy = dma_win_copy.cache_policy;
  out_mapping->direction = dir;
  out_mapping->master_id = master_id;
  out_mapping->flags =
    (bounced ? OS_DMA_MAP_FLAG_BOUNCED : 0u) |
    ((dma_win_copy.cache_policy == OS_CACHE_POLICY_NONE)
       ? OS_DMA_MAP_FLAG_COHERENT
       : 0u);
  return OS_RESULT_OK;
}

os_result os_dma_prepare_tx(uint8_t master_id,
                            const uint8_t *buf,
                            uint32_t len,
                            uint16_t align_bytes,
                            bool allow_bounce,
                            os_dma_mapping *out_mapping)
{
  return prepare_internal(OS_DMA_DIR_TX, master_id, buf, NULL, len,
                          align_bytes, allow_bounce, out_mapping);
}

os_result os_dma_prepare_rx(uint8_t master_id,
                            uint8_t *buf,
                            uint32_t len,
                            uint16_t align_bytes,
                            bool allow_bounce,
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
  if (mapping->state_magic != OS_DMA_MAPPING_ACTIVE_MAGIC)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_NOT_FOUND);
    }

  memset(out, 0, sizeof(*out));
  out->bus_addr = mapping->bus_addr;
  out->cpu_addr = mapping->dma_buf;
  out->length = mapping->length;
  out->master_id = mapping->master_id;
  out->bounced = (mapping->flags & OS_DMA_MAP_FLAG_BOUNCED) != 0u;
  out->coherent = (mapping->flags & OS_DMA_MAP_FLAG_COHERENT) != 0u;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);
  return OS_RESULT_OK;
}

os_result os_dma_mapping_complete(os_dma_mapping *mapping,
                                  uint32_t valid_bytes,
                                  bool hardware_quiesced)
{
  irqstate_t flags;
  const os_cache_ops *cache_ops = NULL;
  uint8_t dma_cache_policy;
  uint16_t dma_cache_line;
  uint8_t *rx_caller;
  uint8_t *dma_buf;
  uint32_t full_len;
  uint32_t dma_span;
  uint8_t dir;
  bool bounced;

  if (!hardware_quiesced)
    {
      return dma_res(OS_BUSY);
    }

  if (mapping == NULL)
    {
      return dma_res(OS_NOT_FOUND);
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (mapping->state_magic != OS_DMA_MAPPING_ACTIVE_MAGIC)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_NOT_FOUND);
    }
  if (valid_bytes > mapping->length)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_INVALID_ARGUMENT);
    }

  if ((mapping->flags & OS_DMA_MAP_FLAG_COMPLETED) != 0u)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return OS_RESULT_OK;
    }

  mapping->flags |= OS_DMA_MAP_FLAG_COMPLETED;
  cache_ops = g_os_dma_has_topology ? g_os_dma_cache_ops : NULL;
  dma_cache_policy = mapping->cache_policy;
  dma_cache_line = mapping->cache_line_bytes;
  rx_caller = mapping->caller_buf;
  dma_buf = mapping->dma_buf;
  full_len = mapping->length;
  dma_span = mapping->dma_span;
  dir = mapping->direction;
  bounced = (mapping->flags & OS_DMA_MAP_FLAG_BOUNCED) != 0u;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  if (dir == OS_DMA_DIR_RX && valid_bytes > 0u)
    {
      if (!bounced &&
          dma_cache_policy != OS_CACHE_POLICY_NONE &&
          cache_ops != NULL && cache_ops->invalidate != NULL)
        {
          uintptr_t c_start = 0u;
          size_t c_len = 0u;
          if (os_dma_priv_cache_align_range((uintptr_t)dma_buf, (size_t)full_len,
                                dma_cache_line, &c_start, &c_len))
            {
              cache_ops->invalidate(c_start, c_len);
            }
        }
      else if (bounced && rx_caller != NULL)
        {
          if (dma_cache_policy != OS_CACHE_POLICY_NONE &&
              cache_ops != NULL && cache_ops->invalidate != NULL)
            {
              uintptr_t c_start = 0u;
              size_t c_len = 0u;
              if (os_dma_priv_cache_align_range((uintptr_t)dma_buf, (size_t)dma_span,
                                    dma_cache_line, &c_start, &c_len))
                {
                  cache_ops->invalidate(c_start, c_len);
                }
            }
          memcpy(rx_caller, dma_buf, valid_bytes);
        }
    }

  return OS_RESULT_OK;
}

os_result os_dma_mapping_release(os_dma_mapping *mapping)
{
  irqstate_t flags;
  uint8_t *heap_free_ptr = NULL;

  if (mapping == NULL)
    {
      return dma_res(OS_NOT_FOUND);
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (mapping->state_magic != OS_DMA_MAPPING_ACTIVE_MAGIC)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_NOT_FOUND);
    }

  /* Bounced mappings require os_dma_free() (thread context only); non-bounced
   * zero-copy mappings remain safe to release from ISR context.
   */
  if ((mapping->flags & OS_DMA_MAP_FLAG_BOUNCED) != 0u)
    {
      if (up_interrupt_context())
        {
          spin_unlock_irqrestore(&g_os_dma_lock, flags);
          return dma_res(OS_INVALID_CONTEXT);
        }
      heap_free_ptr = mapping->dma_buf;
    }

  memset(mapping, 0, sizeof(*mapping));
  if (g_os_dma_active_mappings > 0u)
    {
      g_os_dma_active_mappings--;
    }
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  /* Return dynamic heap bounce block OUTSIDE g_os_dma_lock */
  if (heap_free_ptr != NULL)
    {
      (void)os_dma_free(heap_free_ptr);
    }

  return OS_RESULT_OK;
}

static os_result stream_init_common(os_dma_stream *stream,
                                    uint8_t dir,
                                    uint8_t master_id,
                                    const uint8_t *tx_buf,
                                    uint8_t *rx_buf,
                                    uint32_t len,
                                    uint16_t align_bytes,
                                    uint32_t max_step_bytes,
                                    bool allow_bounce)
{
  os_memory_window win;
  bool has_topo = false;
  uintptr_t addr;
  uintptr_t bus_addr;
  uint32_t align = align_bytes > 1u ? (uint32_t)align_bytes : 1u;
  uint64_t master_bit;
  bool reachable;
  bool hw_aligned;

  if (stream == NULL || len == 0u || master_id >= 64u ||
      (align & (align - 1u)) != 0u ||
      (dir == OS_DMA_DIR_TX && tx_buf == NULL) ||
      (dir == OS_DMA_DIR_RX && rx_buf == NULL))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  memset(stream, 0, sizeof(*stream));

  addr = dir == OS_DMA_DIR_TX ? (uintptr_t)tx_buf : (uintptr_t)rx_buf;
  if (!os_dma_priv_lookup_live_window_snapshot(addr, (size_t)len,
                                   &win, NULL, &has_topo))
    {
      return dma_res(has_topo ? OS_DMA_UNREACHABLE : OS_UNAVAILABLE);
    }

  if (dir == OS_DMA_DIR_RX && (win.access & OS_MEMORY_ACCESS_WRITE) == 0u)
    {
      return dma_res(OS_PERMISSION_DENIED);
    }
  if (dir == OS_DMA_DIR_TX && (win.access & OS_MEMORY_ACCESS_READ) == 0u)
    {
      return dma_res(OS_PERMISSION_DENIED);
    }

  master_bit = UINT64_C(1) << master_id;
  reachable = (win.master_mask & master_bit) != 0ULL;
  bus_addr = win.dma_base + (addr - win.cpu_base);
  hw_aligned = (bus_addr % align) == 0u && (len % align) == 0u;

  stream->tx_buf = tx_buf;
  stream->rx_buf = rx_buf;
  stream->total_len = len;
  stream->offset = 0u;
  stream->max_step_bytes = max_step_bytes > 0u ? max_step_bytes : UINT32_MAX;
  stream->align_bytes = align_bytes > 1u ? align_bytes : 1u;
  stream->master_id = master_id;
  stream->dir = dir;
  stream->allow_bounce = allow_bounce;

  if (!reachable)
    {
      if (!allow_bounce)
        {
          return dma_res(OS_DMA_UNREACHABLE);
        }
      if (os_dma_max_bounce_block(master_id) == 0u)
        {
          return dma_res(OS_DMA_UNREACHABLE);
        }
      stream->mid_start = 0u;
      stream->mid_end = 0u;
      return OS_RESULT_OK;
    }

  if (dir == OS_DMA_DIR_TX)
    {
      if (!hw_aligned)
        {
          if (!allow_bounce)
            {
              return dma_res(OS_ALIGNMENT_ERROR);
            }
          if (os_dma_max_bounce_block(master_id) == 0u)
            {
              return dma_res(OS_DMA_UNREACHABLE);
            }
          stream->mid_start = 0u;
          stream->mid_end = 0u;
        }
      else
        {
          stream->mid_start = 0u;
          stream->mid_end = len;
        }
      return OS_RESULT_OK;
    }

  /* RX on reachable writable window */
  if (win.cache_policy == OS_CACHE_POLICY_NONE)
    {
      if (!hw_aligned)
        {
          if (!allow_bounce)
            {
              return dma_res(OS_ALIGNMENT_ERROR);
            }
          if (os_dma_max_bounce_block(master_id) == 0u)
            {
              return dma_res(OS_DMA_UNREACHABLE);
            }
          stream->mid_start = 0u;
          stream->mid_end = 0u;
        }
      else
        {
          stream->mid_start = 0u;
          stream->mid_end = len;
        }
      return OS_RESULT_OK;
    }

  /* RX on WB / WT cached window: check cache-line boundaries */
  {
    uint32_t line = win.cache_line_bytes;
    uintptr_t end = addr + (uintptr_t)len;
    bool line_aligned = (addr % line) == 0u && (len % line) == 0u;

    if (line_aligned && hw_aligned)
      {
        stream->mid_start = 0u;
        stream->mid_end = len;
        return OS_RESULT_OK;
      }

    if (!allow_bounce)
      {
        return dma_res(OS_ALIGNMENT_ERROR);
      }
    if (os_dma_max_bounce_block(master_id) == 0u)
      {
        return dma_res(OS_DMA_UNREACHABLE);
      }

    /* §6.9(3): Split into [0..mid_start) head bounce, [mid_start..mid_end)
     * full cache-line-aligned double-invalidate zero-copy, [mid_end..len) tail bounce!
     */
    {
      uintptr_t aligned_start =
        (addr + ((uintptr_t)line - 1u)) & ~((uintptr_t)line - 1u);
      uintptr_t aligned_end = end & ~((uintptr_t)line - 1u);

      if (aligned_end > aligned_start &&
          (aligned_end - aligned_start) >= (uintptr_t)line &&
          (line % align) == 0u &&
          ((aligned_start - addr) % align) == 0u &&
          ((end - aligned_end) % align) == 0u)
        {
          uintptr_t mid_bus = win.dma_base + (aligned_start - win.cpu_base);
          if ((mid_bus % align) == 0u)
            {
              stream->mid_start = (uint32_t)(aligned_start - addr);
              stream->mid_end = (uint32_t)(aligned_end - addr);
              return OS_RESULT_OK;
            }
        }

      stream->mid_start = 0u;
      stream->mid_end = 0u;
      return OS_RESULT_OK;
    }
  }
}

os_result os_dma_stream_init_tx(os_dma_stream *stream,
                                uint8_t master_id,
                                const uint8_t *buf,
                                uint32_t len,
                                uint16_t align_bytes,
                                uint32_t max_step_bytes,
                                bool allow_bounce)
{
  return stream_init_common(stream, OS_DMA_DIR_TX, master_id, buf, NULL,
                            len, align_bytes, max_step_bytes, allow_bounce);
}

os_result os_dma_stream_init_rx(os_dma_stream *stream,
                                uint8_t master_id,
                                uint8_t *buf,
                                uint32_t len,
                                uint16_t align_bytes,
                                uint32_t max_step_bytes,
                                bool allow_bounce)
{
  return stream_init_common(stream, OS_DMA_DIR_RX, master_id, NULL, buf,
                            len, align_bytes, max_step_bytes, allow_bounce);
}

os_result os_dma_stream_next(os_dma_stream *stream,
                             os_dma_mapping_info *out_seg)
{
  uint32_t rem;
  uint32_t step_len;
  uint32_t align;
  bool in_zero_copy_mid;
  bool has_topo = false;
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
  in_zero_copy_mid = (stream->offset >= stream->mid_start &&
                      stream->offset < stream->mid_end);

  if (in_zero_copy_mid)
    {
      rem = stream->mid_end - stream->offset;
      step_len = rem;
      if (step_len > stream->max_step_bytes)
        {
          os_memory_window w;
          uintptr_t cur_addr = stream->dir == OS_DMA_DIR_TX ?
                               (uintptr_t)(stream->tx_buf + stream->offset) :
                               (uintptr_t)(stream->rx_buf + stream->offset);
          uint32_t gran = align;
          if (os_dma_priv_lookup_live_window_snapshot(cur_addr, step_len,
                                          &w, NULL, NULL) &&
              stream->dir == OS_DMA_DIR_RX &&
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
      uint32_t max_blk;
      uint32_t region_end = (stream->mid_end > stream->mid_start &&
                             stream->offset < stream->mid_start) ?
                            stream->mid_start : stream->total_len;
      uint32_t cap;

      if (up_interrupt_context())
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
          if ((step_len & ~(align - 1u)) < step_len &&
              ((step_len + (align - 1u)) & ~(align - 1u)) > max_blk)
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

  if (stream->dir == OS_DMA_DIR_TX)
    {
      res = os_dma_prepare_tx(stream->master_id,
                              stream->tx_buf + stream->offset,
                              step_len,
                              stream->align_bytes,
                              in_zero_copy_mid ? false : stream->allow_bounce,
                              &stream->active_mapping);
    }
  else
    {
      res = os_dma_prepare_rx(stream->master_id,
                              stream->rx_buf + stream->offset,
                              step_len,
                              stream->align_bytes,
                              in_zero_copy_mid ? false : stream->allow_bounce,
                              &stream->active_mapping);
    }

  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_dma_mapping_get_info(&stream->active_mapping, out_seg);
  if (res.code != OS_OK)
    {
      (void)os_dma_mapping_release(&stream->active_mapping);
      return res;
    }

  if (!out_seg->bounced)
    {
      out_seg->length = step_len;
    }

  return OS_RESULT_OK;
}

os_result os_dma_stream_complete_step(os_dma_stream *stream,
                                      uint32_t valid_bytes,
                                      bool hardware_quiesced)
{
  uint32_t step_logical_len;
  irqstate_t flags;
  os_result res;

  if (stream == NULL || !os_dma_mapping_is_active(&stream->active_mapping))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (stream->active_mapping.state_magic != OS_DMA_MAPPING_ACTIVE_MAGIC)
    {
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      return dma_res(OS_NOT_FOUND);
    }
  step_logical_len = stream->active_mapping.length;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  if (valid_bytes > step_logical_len)
    {
      valid_bytes = step_logical_len;
    }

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
  return OS_RESULT_OK;
}

void os_dma_stream_close(os_dma_stream *stream)
{
  if (stream == NULL)
    {
      return;
    }

  if (os_dma_mapping_is_active(&stream->active_mapping))
    {
      (void)os_dma_mapping_release(&stream->active_mapping);
    }
}

static os_result alloc_internal_bounce_block(uint8_t master_id,
                                             uint8_t dir,
                                             uint32_t min_bytes,
                                             uint32_t preferred_bytes,
                                             uint32_t max_bytes,
                                             uint32_t align,
                                             os_memory_window *out_win_copy,
                                             const os_cache_ops **out_cache_ops,
                                             uint8_t **out_cpu_buf,
                                             uintptr_t *out_bus_addr,
                                             uint32_t *out_bytes,
                                             os_dma_mapping *out_mapping)
{
  uint8_t *dma_buf = NULL;
  os_memory_window dma_win_copy;
  const os_cache_ops *cache_ops = NULL;
  uintptr_t bus_addr = 0u;
  uint32_t chosen_bytes = 0u;
  irqstate_t flags;
  os_result alloc_res;
  uint32_t req;

  *out_mapping = OS_DMA_MAPPING_NONE;
  memset(&dma_win_copy, 0, sizeof(dma_win_copy));

  if (up_interrupt_context())
    {
      return dma_res(OS_INVALID_CONTEXT);
    }

  if (master_id == 0u)
    {
      return dma_res(OS_DMA_UNREACHABLE);
    }

  req = preferred_bytes >= min_bytes ? preferred_bytes : min_bytes;
  if (req > max_bytes)
    {
      req = max_bytes;
    }

  alloc_res = os_dma_alloc(master_id, OS_DMA_ALLOC_FAST, (size_t)req,
                           (size_t)align, &dma_buf, &bus_addr);
  if (alloc_res.code != OS_OK)
    {
      return alloc_res;
    }

  if ((bus_addr % align) != 0u ||
      !os_dma_priv_lookup_live_window_snapshot((uintptr_t)dma_buf,
                                   (size_t)req,
                                   &dma_win_copy,
                                   &cache_ops,
                                   NULL))
    {
      (void)os_dma_free(dma_buf);
      return dma_res(OS_ALIGNMENT_ERROR);
    }

  chosen_bytes = req;
  if (dma_win_copy.cache_policy != OS_CACHE_POLICY_NONE)
    {
      uint32_t line = dma_win_copy.cache_line_bytes;
      if (line > 0u && (chosen_bytes % line) != 0u)
        {
          chosen_bytes = (chosen_bytes + (line - 1u)) & ~(line - 1u);
        }
      if (cache_ops == NULL ||
          (dir == OS_DMA_DIR_RX && cache_ops->invalidate == NULL) ||
          (dir == OS_DMA_DIR_TX &&
           dma_win_copy.cache_policy == OS_CACHE_POLICY_WRITE_BACK &&
           cache_ops->clean == NULL &&
           cache_ops->clean_invalidate == NULL))
        {
          (void)os_dma_free(dma_buf);
          return dma_res(OS_CONFIG_CONFLICT);
        }
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  if (!g_os_dma_has_topology || g_os_dma_active_mappings == UINT32_MAX)
    {
      bool had_topo = g_os_dma_has_topology;
      spin_unlock_irqrestore(&g_os_dma_lock, flags);
      (void)os_dma_free(dma_buf);
      return dma_res(had_topo ? OS_NO_MEMORY : OS_UNAVAILABLE);
    }
  g_os_dma_active_mappings++;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);

  memset(out_mapping, 0, sizeof(*out_mapping));
  out_mapping->caller_buf = NULL;
  out_mapping->dma_buf = dma_buf;
  out_mapping->bus_addr = bus_addr;
  out_mapping->length = chosen_bytes;
  out_mapping->dma_span = chosen_bytes;
  out_mapping->state_magic = OS_DMA_MAPPING_ACTIVE_MAGIC;
  out_mapping->cache_line_bytes = dma_win_copy.cache_line_bytes;
  out_mapping->cache_policy = dma_win_copy.cache_policy;
  out_mapping->direction = dir;
  out_mapping->master_id = master_id;
  out_mapping->flags =
    OS_DMA_MAP_FLAG_BOUNCED |
    ((dma_win_copy.cache_policy == OS_CACHE_POLICY_NONE)
       ? OS_DMA_MAP_FLAG_COHERENT
       : 0u);

  *out_win_copy = dma_win_copy;
  *out_cache_ops = cache_ops;
  *out_cpu_buf = dma_buf;
  *out_bus_addr = bus_addr;
  *out_bytes = chosen_bytes;
  return OS_RESULT_OK;
}

os_result os_dma_prepare_circular_rx(uint8_t master_id,
                                     uint8_t *ring_cpu,
                                     uint32_t ring_bytes,
                                     uint16_t align_bytes,
                                     uint32_t max_step_bytes,
                                     uintptr_t *out_bus_addr)
{
  os_memory_window ring_win;
  const os_cache_ops *cache_ops = NULL;
  bool has_topo = false;
  uint32_t align = align_bytes > 1u ? (uint32_t)align_bytes : 1u;
  uint32_t max_step = max_step_bytes > 0u ? max_step_bytes : UINT32_MAX;
  uint64_t master_bit;
  uintptr_t bus_addr;
  os_result res;

  if (out_bus_addr != NULL)
    {
      *out_bus_addr = 0u;
    }

  if (ring_cpu == NULL || ring_bytes < 4u || master_id >= 64u ||
      (align & (align - 1u)) != 0u || out_bus_addr == NULL)
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  if (!os_dma_priv_lookup_live_window_snapshot((uintptr_t)ring_cpu, (size_t)ring_bytes,
                                   &ring_win, &cache_ops, &has_topo))
    {
      return dma_res(has_topo ? OS_DMA_UNREACHABLE : OS_UNAVAILABLE);
    }

  if ((ring_win.access & OS_MEMORY_ACCESS_WRITE) == 0u)
    {
      return dma_res(OS_PERMISSION_DENIED);
    }

  master_bit = UINT64_C(1) << master_id;
  if ((ring_win.master_mask & master_bit) == 0ULL)
    {
      return dma_res(OS_DMA_UNREACHABLE);
    }

  bus_addr = ring_win.dma_base + ((uintptr_t)ring_cpu - ring_win.cpu_base);
  if ((bus_addr % align) != 0u ||
      (ring_bytes % align) != 0u ||
      ring_bytes > max_step)
    {
      return dma_res(OS_ALIGNMENT_ERROR);
    }

  if (ring_win.cache_policy != OS_CACHE_POLICY_NONE)
    {
      uint16_t line = ring_win.cache_line_bytes;
      if (line == 0u ||
          (((uintptr_t)ring_cpu % line) != 0u) ||
          ((ring_bytes % line) != 0u))
        {
          return dma_res(OS_ALIGNMENT_ERROR);
        }
    }

  res = os_dma_priv_cache_clean_invalidate_span(cache_ops, &ring_win,
                                    (uintptr_t)ring_cpu,
                                    (size_t)ring_bytes);
  if (res.code != OS_OK)
    {
      return res;
    }

  *out_bus_addr = bus_addr;
  return OS_RESULT_OK;
}

void os_dma_rearm_circular_rx(const uint8_t *ring_cpu, uint32_t ring_bytes)
{
  os_memory_window win;
  const os_cache_ops *cache_ops = NULL;

  if (ring_cpu == NULL || ring_bytes == 0u)
    {
      return;
    }

  if (!os_dma_priv_lookup_live_window_snapshot((uintptr_t)ring_cpu, (size_t)ring_bytes,
                                   &win, &cache_ops, NULL))
    {
      return;
    }

  (void)os_dma_priv_cache_clean_invalidate_span(cache_ops, &win,
                                    (uintptr_t)ring_cpu, (size_t)ring_bytes);
}

void os_dma_invalidate_circular_range(const uint8_t *ring_cpu,
                                      uint32_t ring_bytes,
                                      uint32_t offset,
                                      uint32_t count)
{
  os_memory_window win;
  const os_cache_ops *cache_ops = NULL;
  uint32_t first;
  uintptr_t c_start = 0u;
  size_t c_len = 0u;

  if (ring_cpu == NULL || ring_bytes == 0u || count == 0u)
    {
      return;
    }

  if (!os_dma_priv_lookup_live_window_snapshot((uintptr_t)ring_cpu, (size_t)ring_bytes,
                                   &win, &cache_ops, NULL))
    {
      return;
    }

  if (win.cache_policy == OS_CACHE_POLICY_NONE ||
      cache_ops == NULL || cache_ops->invalidate == NULL)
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

  first = ring_bytes - offset;
  if (count < first)
    {
      first = count;
    }

  if (os_dma_priv_cache_align_range((uintptr_t)(ring_cpu + offset), (size_t)first,
                        win.cache_line_bytes, &c_start, &c_len))
    {
      cache_ops->invalidate(c_start, c_len);
    }

  if (count > first)
    {
      uint32_t second = count - first;
      if (os_dma_priv_cache_align_range((uintptr_t)ring_cpu, (size_t)second,
                            win.cache_line_bytes, &c_start, &c_len))
        {
          cache_ops->invalidate(c_start, c_len);
        }
    }
}

os_result os_dma_prepare_fixed_byte(uint8_t master_id,
                                    uint8_t dir,
                                    uint8_t *local_line,
                                    uint32_t local_bytes,
                                    uint8_t fill_byte,
                                    uint16_t align_bytes,
                                    uintptr_t *out_bus_addr,
                                    os_dma_mapping *out_fallback_mapping)
{
  bool has_topo = false;
  uint32_t align = align_bytes > 1u ? (uint32_t)align_bytes : 1u;
  uint64_t master_bit;
  irqstate_t flags;
  os_result res;

  if (out_fallback_mapping != NULL)
    {
      *out_fallback_mapping = OS_DMA_MAPPING_NONE;
    }

  if (master_id >= 64u || (align & (align - 1u)) != 0u ||
      out_bus_addr == NULL || out_fallback_mapping == NULL ||
      (dir != OS_DMA_DIR_TX && dir != OS_DMA_DIR_RX))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_os_dma_lock);
  has_topo = g_os_dma_has_topology;
  spin_unlock_irqrestore(&g_os_dma_lock, flags);
  if (!has_topo)
    {
      return dma_res(OS_UNAVAILABLE);
    }

  master_bit = UINT64_C(1) << master_id;

  if (local_line != NULL && local_bytes >= align)
    {
      os_memory_window win;
      const os_cache_ops *cache_ops = NULL;
      if (os_dma_priv_lookup_live_window_snapshot((uintptr_t)local_line,
                                      (size_t)local_bytes,
                                      &win, &cache_ops, NULL) &&
          (win.access & OS_MEMORY_ACCESS_RW) == OS_MEMORY_ACCESS_RW &&
          (win.master_mask & master_bit) != 0ULL)
        {
          uintptr_t bus =
            win.dma_base + ((uintptr_t)local_line - win.cpu_base);
          bool cache_ok = true;
          if (win.cache_policy != OS_CACHE_POLICY_NONE)
            {
              uint16_t line = win.cache_line_bytes;
              cache_ok = (line > 0u) &&
                         (((uintptr_t)local_line % line) == 0u) &&
                         ((local_bytes % line) == 0u);
            }

          if ((bus % align) == 0u && cache_ok)
            {
              if (dir == OS_DMA_DIR_TX)
                {
                  memset(local_line, fill_byte, align);
                  if (win.cache_policy == OS_CACHE_POLICY_WRITE_BACK)
                    {
                      if (cache_ops == NULL)
                        {
                          return dma_res(OS_CONFIG_CONFLICT);
                        }
                      if (cache_ops->clean != NULL)
                        {
                          cache_ops->clean((uintptr_t)local_line,
                                           (size_t)local_bytes);
                        }
                      else if (cache_ops->clean_invalidate != NULL)
                        {
                          cache_ops->clean_invalidate(
                              (uintptr_t)local_line, (size_t)local_bytes);
                        }
                      else
                        {
                          return dma_res(OS_CONFIG_CONFLICT);
                        }
                    }
                }
              else if (win.cache_policy != OS_CACHE_POLICY_NONE)
                {
                  if (cache_ops == NULL || cache_ops->invalidate == NULL)
                    {
                      return dma_res(OS_CONFIG_CONFLICT);
                    }
                  cache_ops->invalidate((uintptr_t)local_line,
                                        (size_t)local_bytes);
                }

              *out_bus_addr = bus;
              return OS_RESULT_OK;
            }
        }
    }

  {
    os_memory_window b_win;
    const os_cache_ops *cache_ops = NULL;
    uint8_t *b_cpu = NULL;
    uintptr_t b_bus = 0u;
    uint32_t b_bytes = 0u;

    res = alloc_internal_bounce_block(master_id, dir,
                                      align, align, UINT32_MAX, align,
                                      &b_win, &cache_ops, &b_cpu, &b_bus,
                                      &b_bytes, out_fallback_mapping);
    if (res.code != OS_OK)
      {
        return res;
      }

    if (dir == OS_DMA_DIR_TX)
      {
        memset(b_cpu, fill_byte, b_bytes);
        if (b_win.cache_policy == OS_CACHE_POLICY_WRITE_BACK &&
            cache_ops != NULL)
          {
            if (cache_ops->clean != NULL)
              {
                cache_ops->clean((uintptr_t)b_cpu, (size_t)b_bytes);
              }
            else if (cache_ops->clean_invalidate != NULL)
              {
                cache_ops->clean_invalidate((uintptr_t)b_cpu, (size_t)b_bytes);
              }
          }
      }
    else if (b_win.cache_policy != OS_CACHE_POLICY_NONE &&
             cache_ops != NULL && cache_ops->invalidate != NULL)
      {
        cache_ops->invalidate((uintptr_t)b_cpu, (size_t)b_bytes);
      }

    *out_bus_addr = b_bus;
    return OS_RESULT_OK;
  }
}
