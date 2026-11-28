#include "drivers/typed/core/internal.h"

#include <nuttx/typed/dma.h>
#include <string.h>

#ifndef OS_CFG_MAX_DMA_MAPPINGS
#  define OS_CFG_MAX_DMA_MAPPINGS 32u
#endif

#ifndef OS_CFG_MAX_BOUNCE_POOLS
#  define OS_CFG_MAX_BOUNCE_POOLS 8u
#endif

typedef struct os_dma_mapping_slot
{
  const os_memory_window *dma_win;
  const uint8_t *tx_caller;
  uint8_t *rx_caller;
  uint8_t *dma_buf;
  uintptr_t bus_addr;
  uint32_t length;
  uint32_t dma_span;
  uint16_t generation;
  uint8_t direction;
  uint8_t master_id;
  uint8_t bounce_pool_idx;
  uint8_t bounce_block_idx;
  bool in_use;
  bool bounced;
  bool coherent;
  bool completed;
} os_dma_mapping_slot;

static spinlock_t g_dma_lock = SP_UNLOCKED;
static const os_memory_topology *g_topology;
static uint64_t g_bounce_used_mask[OS_CFG_MAX_BOUNCE_POOLS];
static os_dma_mapping_slot g_mappings[OS_CFG_MAX_DMA_MAPPINGS];

static inline os_result dma_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_MEMORY, 0u, 0u);
}

static const os_memory_window *find_window(const os_memory_topology *topo,
                                           uintptr_t addr,
                                           size_t len)
{
  uint32_t i;

  if (topo == NULL || topo->windows == NULL || len == 0u ||
      addr > UINTPTR_MAX - (len - 1u))
    {
      return NULL;
    }

  for (i = 0u; i < topo->window_count; i++)
    {
      const os_memory_window *w = &topo->windows[i];
      if (addr >= w->cpu_base && len <= w->size &&
          (addr - w->cpu_base) <= (w->size - len))
        {
          return w;
        }
    }

  return NULL;
}

static bool valid_bounce_pool(const os_memory_topology *topo,
                              const os_dma_bounce_pool *pool)
{
  size_t total;
  const os_memory_window *win;

  if (pool == NULL || pool->buffer == NULL || pool->block_bytes == 0u ||
      pool->block_count == 0u || pool->block_count > 64u ||
      pool->master_mask == 0ULL ||
      (size_t)pool->block_bytes > SIZE_MAX / (size_t)pool->block_count)
    {
      return false;
    }

  total = (size_t)pool->block_bytes * (size_t)pool->block_count;
  if ((uintptr_t)pool->buffer > UINTPTR_MAX - (total - 1u))
    {
      return false;
    }

  win = find_window(topo, (uintptr_t)pool->buffer, total);
  if (win == NULL ||
      (win->access & OS_MEMORY_ACCESS_RW) != OS_MEMORY_ACCESS_RW ||
      (win->master_mask & pool->master_mask) != pool->master_mask)
    {
      return false;
    }

  if (win->cache_policy != OS_CACHE_POLICY_NONE)
    {
      /* ADR-005 §1 & §3.2: Cacheable bounce pools MUST be strictly aligned to
       * cache_line_bytes on both pool base and block_bytes so adjacent blocks
       * and neighboring variables never share a cache line.
       */
      uint16_t line = win->cache_line_bytes;
      if (line == 0u || (line & (line - 1u)) != 0u ||
          ((uintptr_t)pool->buffer % line) != 0u ||
          (pool->block_bytes % line) != 0u)
        {
          return false;
        }

      if (topo->cache_ops == NULL || topo->cache_ops->invalidate == NULL)
        {
          return false;
        }

      if (win->cache_policy == OS_CACHE_POLICY_WRITE_BACK &&
          topo->cache_ops->clean == NULL &&
          topo->cache_ops->clean_invalidate == NULL)
        {
          return false;
        }
    }

  return true;
}

static os_result cache_clean_invalidate_span(const os_memory_topology *topo,
                                             const os_memory_window *win,
                                             uintptr_t addr,
                                             size_t len)
{
  uintptr_t c_start = 0u;
  size_t c_len = 0u;

  if (win == NULL || win->cache_policy == OS_CACHE_POLICY_NONE || len == 0u)
    {
      return OS_RESULT_OK;
    }

  if (win->cache_line_bytes == 0u ||
      (win->cache_line_bytes & (win->cache_line_bytes - 1u)) != 0u)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }

  c_start = addr & ~((uintptr_t)win->cache_line_bytes - 1u);
  c_len = (((addr + len + ((uintptr_t)win->cache_line_bytes - 1u)) &
            ~((uintptr_t)win->cache_line_bytes - 1u)) - c_start);

  if (topo == NULL || topo->cache_ops == NULL)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }

  if (win->cache_policy == OS_CACHE_POLICY_WRITE_BACK)
    {
      if (topo->cache_ops->clean_invalidate != NULL)
        {
          topo->cache_ops->clean_invalidate(c_start, c_len);
          return OS_RESULT_OK;
        }
      if (topo->cache_ops->clean != NULL && topo->cache_ops->invalidate != NULL)
        {
          topo->cache_ops->clean(c_start, c_len);
          topo->cache_ops->invalidate(c_start, c_len);
          return OS_RESULT_OK;
        }
      return dma_res(OS_CONFIG_CONFLICT);
    }

  if (topo->cache_ops->invalidate == NULL)
    {
      return dma_res(OS_CONFIG_CONFLICT);
    }

  topo->cache_ops->invalidate(c_start, c_len);
  return OS_RESULT_OK;
}

static bool cache_align_range(uintptr_t addr,
                              size_t len,
                              uint16_t line,
                              uintptr_t *out_start,
                              size_t *out_len)
{
  uintptr_t mask;
  uintptr_t start;
  uintptr_t end;

  if (len == 0u || line == 0u || (line & (line - 1u)) != 0u)
    {
      return false;
    }

  mask = (uintptr_t)line - 1u;
  if (addr > UINTPTR_MAX - len || (addr + len) > UINTPTR_MAX - mask)
    {
      return false;
    }

  start = addr & ~mask;
  end = (addr + len + mask) & ~mask;
  if (end - start > SIZE_MAX)
    {
      return false;
    }

  *out_start = start;
  *out_len = (size_t)(end - start);
  return true;
}

static os_dma_mapping_slot *validate_mapping_locked(os_dma_mapping handle)
{
  uint16_t slot_idx = 0u;
  uint16_t gen = 0u;
  os_dma_mapping_slot *m;

  if (!os_handle_unpack(handle.v, &slot_idx, &gen) ||
      slot_idx >= OS_CFG_MAX_DMA_MAPPINGS)
    {
      return NULL;
    }

  m = &g_mappings[slot_idx];
  if (!m->in_use || m->generation != gen)
    {
      return NULL;
    }

  return m;
}

void os_dma_reset(void)
{
  uint32_t i;
  irqstate_t flags = spin_lock_irqsave(&g_dma_lock);

  g_topology = NULL;
  memset(g_bounce_used_mask, 0, sizeof(g_bounce_used_mask));
  for (i = 0u; i < OS_CFG_MAX_DMA_MAPPINGS; i++)
    {
      uint16_t next_gen = os_handle_next_gen(g_mappings[i].generation);
      memset(&g_mappings[i], 0, sizeof(g_mappings[i]));
      g_mappings[i].generation = next_gen;
    }

  spin_unlock_irqrestore(&g_dma_lock, flags);
}

os_result os_dma_set_memory_topology(const os_memory_topology *topo)
{
  irqstate_t flags;
  uint32_t i;

  if (topo == NULL || topo->windows == NULL || topo->window_count == 0u ||
      topo->bounce_pool_count > OS_CFG_MAX_BOUNCE_POOLS ||
      (topo->bounce_pool_count > 0u && topo->bounce_pools == NULL))
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  for (i = 0u; i < topo->window_count; i++)
    {
      const os_memory_window *w = &topo->windows[i];
      if (w->size == 0u ||
          w->cpu_base > UINTPTR_MAX - (w->size - 1u) ||
          w->dma_base > UINTPTR_MAX - (w->size - 1u))
        {
          return dma_res(OS_CONFIG_CONFLICT);
        }

      if (w->cache_policy != OS_CACHE_POLICY_NONE &&
          w->cache_policy != OS_CACHE_POLICY_WRITE_THROUGH &&
          w->cache_policy != OS_CACHE_POLICY_WRITE_BACK)
        {
          return dma_res(OS_CONFIG_CONFLICT);
        }

      if (w->cache_policy != OS_CACHE_POLICY_NONE)
        {
          uintptr_t line_mask;
          if (w->cache_line_bytes == 0u ||
              (w->cache_line_bytes & (w->cache_line_bytes - 1u)) != 0u)
            {
              return dma_res(OS_CONFIG_CONFLICT);
            }
          line_mask = (uintptr_t)w->cache_line_bytes - 1u;
          if (w->cpu_base > UINTPTR_MAX - w->size ||
              (w->cpu_base + w->size) > UINTPTR_MAX - line_mask)
            {
              return dma_res(OS_CONFIG_CONFLICT);
            }
        }
    }

  for (i = 0u; i < topo->bounce_pool_count; i++)
    {
      if (!valid_bounce_pool(topo, &topo->bounce_pools[i]))
        {
          return dma_res(OS_CONFIG_CONFLICT);
        }
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  for (i = 0u; i < OS_CFG_MAX_BOUNCE_POOLS; i++)
    {
      if (g_bounce_used_mask[i] != 0ULL)
        {
          spin_unlock_irqrestore(&g_dma_lock, flags);
          return dma_res(OS_BUSY);
        }
    }
  g_topology = topo;
  spin_unlock_irqrestore(&g_dma_lock, flags);
  return OS_RESULT_OK;
}

const os_memory_topology *os_dma_get_memory_topology(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_dma_lock);
  const os_memory_topology *t = g_topology;
  spin_unlock_irqrestore(&g_dma_lock, flags);
  return t;
}

static os_result prepare_internal(uint8_t dir,
                                  uint8_t master_id,
                                  const uint8_t *tx_buf,
                                  uint8_t *rx_buf,
                                  uint32_t len,
                                  uint16_t align_bytes,
                                  bool allow_bounce,
                                  os_dma_mapping *out_mapping)
{
  const os_memory_topology *topo;
  const os_memory_window *caller_win;
  const os_memory_window *dma_win = NULL;
  os_dma_mapping_slot *slot = NULL;
  uint16_t slot_idx = 0u;
  uint16_t slot_gen = 0u;
  uintptr_t caller_addr;
  uintptr_t bus_addr;
  uint8_t *dma_buf = NULL;
  uint32_t dma_span = len;
  uint32_t align = align_bytes > 1u ? (uint32_t)align_bytes : 1u;
  uint64_t master_bit;
  bool reachable;
  bool hw_aligned;
  bool rx_cache_unaligned = false;
  bool bounced = false;
  uint8_t pool_idx = 0xFFu;
  uint8_t block_idx = 0xFFu;
  irqstate_t flags;
  uint32_t i;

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

  topo = os_dma_get_memory_topology();
  if (topo == NULL)
    {
      return dma_res(OS_UNAVAILABLE);
    }

  caller_addr = dir == OS_DMA_DIR_TX ? (uintptr_t)tx_buf : (uintptr_t)rx_buf;
  caller_win = find_window(topo, caller_addr, (size_t)len);
  if (caller_win == NULL)
    {
      return dma_res(OS_DMA_UNREACHABLE);
    }

  /* 1. Access permission check (always enforced, even with bounce) */
  if (dir == OS_DMA_DIR_RX && (caller_win->access & OS_MEMORY_ACCESS_WRITE) == 0u)
    {
      return dma_res(OS_PERMISSION_DENIED);
    }
  if (dir == OS_DMA_DIR_TX && (caller_win->access & OS_MEMORY_ACCESS_READ) == 0u)
    {
      return dma_res(OS_PERMISSION_DENIED);
    }

  /* 2. Master reachability & alignment checks */
  master_bit = UINT64_C(1) << master_id;
  reachable = (caller_win->master_mask & master_bit) != 0ULL;
  bus_addr = caller_win->dma_base + (caller_addr - caller_win->cpu_base);
  hw_aligned = (bus_addr % align) == 0u && (len % align) == 0u;

  if (dir == OS_DMA_DIR_RX && caller_win->cache_policy != OS_CACHE_POLICY_NONE)
    {
      uint16_t line = caller_win->cache_line_bytes;
      if (line == 0u || (caller_addr % line) != 0u || (len % line) != 0u)
        {
          rx_cache_unaligned = true;
        }
    }

  if (reachable && hw_aligned && !rx_cache_unaligned)
    {
      /* Zero-copy path */
      dma_win = caller_win;
      dma_buf = (uint8_t *)caller_addr;
      dma_span = len;
      bounced = false;

      if (dma_win->cache_policy != OS_CACHE_POLICY_NONE)
        {
          uintptr_t c_start = 0u;
          size_t c_len = 0u;
          if (!cache_align_range(caller_addr, (size_t)len,
                                 dma_win->cache_line_bytes, &c_start, &c_len))
            {
              return dma_res(OS_CONFIG_CONFLICT);
            }

          if (dir == OS_DMA_DIR_TX &&
              dma_win->cache_policy == OS_CACHE_POLICY_WRITE_BACK)
            {
              if (topo->cache_ops == NULL || topo->cache_ops->clean == NULL)
                {
                  return dma_res(OS_CONFIG_CONFLICT);
                }
              topo->cache_ops->clean(c_start, c_len);
            }
          else if (dir == OS_DMA_DIR_RX)
            {
              /* Both start and end are guaranteed cache_line_bytes-aligned here */
              if (topo->cache_ops == NULL || topo->cache_ops->invalidate == NULL)
                {
                  return dma_res(OS_CONFIG_CONFLICT);
                }
              topo->cache_ops->invalidate(caller_addr, (size_t)len);
            }
        }
    }
  else
    {
      uint32_t rounded_len;
      bool any_domain_pool = false;
      bool any_large_enough_pool = false;
      uint32_t p;

      if (!allow_bounce)
        {
          return dma_res(!reachable ? OS_DMA_UNREACHABLE : OS_ALIGNMENT_ERROR);
        }

      if (len > UINT32_MAX - (align - 1u))
        {
          return dma_res(OS_NO_MEMORY);
        }
      rounded_len = (len + (align - 1u)) & ~(align - 1u);

      flags = spin_lock_irqsave(&g_dma_lock);
      for (p = 0u; p < topo->bounce_pool_count; p++)
        {
          const os_dma_bounce_pool *pool = &topo->bounce_pools[p];
          uint32_t b;

          if ((pool->master_mask & master_bit) == 0ULL)
            {
              continue;
            }
          any_domain_pool = true;

          if (rounded_len > pool->block_bytes)
            {
              continue;
            }
          any_large_enough_pool = true;

          for (b = 0u; b < pool->block_count; b++)
            {
              uint64_t bit = UINT64_C(1) << b;
              if ((g_bounce_used_mask[p] & bit) == 0ULL)
                {
                  uint8_t *cand_buf = pool->buffer + (size_t)b * (size_t)pool->block_bytes;
                  const os_memory_window *cand_win =
                    find_window(topo, (uintptr_t)cand_buf, pool->block_bytes);
                  if (cand_win != NULL)
                    {
                      uintptr_t cand_bus =
                        cand_win->dma_base + ((uintptr_t)cand_buf - cand_win->cpu_base);
                      if ((cand_bus % align) == 0u)
                        {
                          g_bounce_used_mask[p] |= bit;
                          pool_idx = (uint8_t)p;
                          block_idx = (uint8_t)b;
                          dma_buf = cand_buf;
                          dma_win = cand_win;
                          bus_addr = cand_bus;
                          break;
                        }
                    }
                }
            }

          if (dma_buf != NULL)
            {
              break;
            }
        }
      spin_unlock_irqrestore(&g_dma_lock, flags);

      if (dma_buf == NULL)
        {
          if (!any_domain_pool)
            {
              return dma_res(OS_DMA_UNREACHABLE);
            }
          return dma_res(any_large_enough_pool ? OS_BUSY : OS_NO_MEMORY);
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

          if (dma_win->cache_policy == OS_CACHE_POLICY_WRITE_BACK)
            {
              uintptr_t c_start = 0u;
              size_t c_len = 0u;
              if (cache_align_range((uintptr_t)dma_buf, (size_t)rounded_len,
                                    dma_win->cache_line_bytes, &c_start, &c_len))
                {
                  if (topo->cache_ops->clean != NULL)
                    {
                      topo->cache_ops->clean(c_start, c_len);
                    }
                  else if (topo->cache_ops->clean_invalidate != NULL)
                    {
                      topo->cache_ops->clean_invalidate(c_start, c_len);
                    }
                }
            }
        }
      else if (dir == OS_DMA_DIR_RX &&
               dma_win->cache_policy != OS_CACHE_POLICY_NONE)
        {
          /* Discard any dirty CPU cache lines in this isolated bounce block
           * from a prior reuse before RX DMA writes to physical RAM.
           */
          uintptr_t c_start = 0u;
          size_t c_len = 0u;
          if (cache_align_range((uintptr_t)dma_buf, (size_t)rounded_len,
                                dma_win->cache_line_bytes, &c_start, &c_len))
            {
              topo->cache_ops->invalidate(c_start, c_len);
            }
        }
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  for (i = 0u; i < OS_CFG_MAX_DMA_MAPPINGS; i++)
    {
      if (!g_mappings[i].in_use)
        {
          uint16_t next_gen = os_handle_next_gen(g_mappings[i].generation);
          slot = &g_mappings[i];
          memset(slot, 0, sizeof(*slot));
          slot->generation = next_gen;
          slot->dma_win = dma_win;
          slot->tx_caller = tx_buf;
          slot->rx_caller = rx_buf;
          slot->dma_buf = dma_buf;
          slot->bus_addr = bus_addr;
          slot->length = len;
          slot->dma_span = dma_span;
          slot->direction = dir;
          slot->master_id = master_id;
          slot->bounce_pool_idx = pool_idx;
          slot->bounce_block_idx = block_idx;
          slot->bounced = bounced;
          slot->coherent = (dma_win->cache_policy == OS_CACHE_POLICY_NONE);
          slot->in_use = true;
          slot_idx = (uint16_t)i;
          slot_gen = next_gen;
          break;
        }
    }

  if (slot == NULL && bounced)
    {
      g_bounce_used_mask[pool_idx] &= ~(UINT64_C(1) << block_idx);
    }
  spin_unlock_irqrestore(&g_dma_lock, flags);

  if (slot == NULL)
    {
      return dma_res(OS_NO_MEMORY);
    }

  out_mapping->v = os_handle_pack(slot_idx, slot_gen);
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

os_result os_dma_mapping_get_info(os_dma_mapping mapping,
                                  os_dma_mapping_info *out)
{
  irqstate_t flags;
  os_dma_mapping_slot *m;

  if (out == NULL)
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  m = validate_mapping_locked(mapping);
  if (m == NULL)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_NOT_FOUND);
    }

  memset(out, 0, sizeof(*out));
  out->bus_addr = m->bus_addr;
  out->cpu_addr = m->dma_buf;
  out->length = m->length;
  out->master_id = m->master_id;
  out->bounced = m->bounced;
  out->coherent = m->coherent;
  spin_unlock_irqrestore(&g_dma_lock, flags);
  return OS_RESULT_OK;
}

os_result os_dma_mapping_complete(os_dma_mapping mapping,
                                  uint32_t valid_bytes,
                                  bool hardware_quiesced)
{
  irqstate_t flags;
  os_dma_mapping_slot *m;
  const os_memory_topology *topo;
  const os_memory_window *dma_win;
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

  flags = spin_lock_irqsave(&g_dma_lock);
  m = validate_mapping_locked(mapping);
  if (m == NULL)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_NOT_FOUND);
    }
  if (valid_bytes > m->length)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_INVALID_ARGUMENT);
    }

  if (m->completed)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return OS_RESULT_OK;
    }

  m->completed = true;
  topo = g_topology;
  dma_win = m->dma_win;
  rx_caller = m->rx_caller;
  dma_buf = m->dma_buf;
  full_len = m->length;
  dma_span = m->dma_span;
  dir = m->direction;
  bounced = m->bounced;
  spin_unlock_irqrestore(&g_dma_lock, flags);

  if (dir == OS_DMA_DIR_RX && valid_bytes > 0u)
    {
      if (!bounced &&
          dma_win->cache_policy != OS_CACHE_POLICY_NONE &&
          topo != NULL && topo->cache_ops != NULL &&
          topo->cache_ops->invalidate != NULL)
        {
          /* Zero-copy RX buffer was verified cache_line_bytes-aligned at both ends */
          uintptr_t c_start = 0u;
          size_t c_len = 0u;
          if (cache_align_range((uintptr_t)dma_buf, (size_t)full_len,
                                dma_win->cache_line_bytes, &c_start, &c_len))
            {
              topo->cache_ops->invalidate(c_start, c_len);
            }
        }
      else if (bounced && rx_caller != NULL)
        {
          /* ADR-005 §1 & §3.2: Invalidate isolated Cacheable bounce block
           * BEFORE CPU memcpy so CPU reads fresh physical RAM and only touches
           * [0..valid_bytes) in rx_caller (preserving adjacent canary bytes).
           */
          if (dma_win != NULL &&
              dma_win->cache_policy != OS_CACHE_POLICY_NONE &&
              topo != NULL && topo->cache_ops != NULL &&
              topo->cache_ops->invalidate != NULL)
            {
              uintptr_t c_start = 0u;
              size_t c_len = 0u;
              if (cache_align_range((uintptr_t)dma_buf, (size_t)dma_span,
                                    dma_win->cache_line_bytes, &c_start, &c_len))
                {
                  topo->cache_ops->invalidate(c_start, c_len);
                }
            }
          memcpy(rx_caller, dma_buf, valid_bytes);
        }
    }

  return OS_RESULT_OK;
}

os_result os_dma_mapping_release(os_dma_mapping mapping)
{
  irqstate_t flags = spin_lock_irqsave(&g_dma_lock);
  os_dma_mapping_slot *m = validate_mapping_locked(mapping);
  uint16_t next_gen;

  if (m == NULL)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_NOT_FOUND);
    }

  if (m->bounced && m->bounce_pool_idx < OS_CFG_MAX_BOUNCE_POOLS)
    {
      g_bounce_used_mask[m->bounce_pool_idx] &= ~(UINT64_C(1) << m->bounce_block_idx);
    }

  next_gen = os_handle_next_gen(m->generation);
  memset(m, 0, sizeof(*m));
  m->generation = next_gen;
  spin_unlock_irqrestore(&g_dma_lock, flags);
  return OS_RESULT_OK;
}

static uint32_t max_bounce_block_for_master(const os_memory_topology *topo,
                                            uint8_t master_id)
{
  uint64_t master_bit = UINT64_C(1) << master_id;
  uint32_t best = 0u;
  uint32_t p;

  for (p = 0u; p < topo->bounce_pool_count; p++)
    {
      const os_dma_bounce_pool *pool = &topo->bounce_pools[p];
      if ((pool->master_mask & master_bit) != 0ULL && pool->block_bytes > best)
        {
          best = pool->block_bytes;
        }
    }

  return best;
}

uint32_t os_dma_max_bounce_block(uint8_t master_id)
{
  const os_memory_topology *topo;

  if (master_id >= 64u)
    {
      return 0u;
    }

  topo = os_dma_get_memory_topology();
  if (topo == NULL)
    {
      return 0u;
    }

  return max_bounce_block_for_master(topo, master_id);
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
  const os_memory_topology *topo;
  const os_memory_window *win;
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

  topo = os_dma_get_memory_topology();
  if (topo == NULL)
    {
      return dma_res(OS_UNAVAILABLE);
    }

  addr = dir == OS_DMA_DIR_TX ? (uintptr_t)tx_buf : (uintptr_t)rx_buf;
  win = find_window(topo, addr, (size_t)len);
  if (win == NULL)
    {
      return dma_res(OS_DMA_UNREACHABLE);
    }

  if (dir == OS_DMA_DIR_RX && (win->access & OS_MEMORY_ACCESS_WRITE) == 0u)
    {
      return dma_res(OS_PERMISSION_DENIED);
    }
  if (dir == OS_DMA_DIR_TX && (win->access & OS_MEMORY_ACCESS_READ) == 0u)
    {
      return dma_res(OS_PERMISSION_DENIED);
    }

  master_bit = UINT64_C(1) << master_id;
  reachable = (win->master_mask & master_bit) != 0ULL;
  bus_addr = win->dma_base + (addr - win->cpu_base);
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
      if (max_bounce_block_for_master(topo, master_id) == 0u)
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
          if (max_bounce_block_for_master(topo, master_id) == 0u)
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
  if (win->cache_policy == OS_CACHE_POLICY_NONE)
    {
      if (!hw_aligned)
        {
          if (!allow_bounce)
            {
              return dma_res(OS_ALIGNMENT_ERROR);
            }
          if (max_bounce_block_for_master(topo, master_id) == 0u)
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
    uint32_t line = win->cache_line_bytes;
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
    if (max_bounce_block_for_master(topo, master_id) == 0u)
      {
        return dma_res(OS_DMA_UNREACHABLE);
      }

    /* §6.9(3): Split into [0..mid_start) head bounce, [mid_start..mid_end)
     * full cache-line-aligned double-invalidate zero-copy, [mid_end..len) tail bounce!
     */
    {
      uintptr_t aligned_start = (addr + ((uintptr_t)line - 1u)) & ~((uintptr_t)line - 1u);
      uintptr_t aligned_end = end & ~((uintptr_t)line - 1u);

      if (aligned_end > aligned_start &&
          (aligned_end - aligned_start) >= (uintptr_t)line &&
          (line % align) == 0u &&
          ((aligned_start - addr) % align) == 0u &&
          ((end - aligned_end) % align) == 0u)
        {
          uintptr_t mid_bus = win->dma_base + (aligned_start - win->cpu_base);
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
  const os_memory_topology *topo;
  uint32_t rem;
  uint32_t step_len;
  uint32_t align;
  bool in_zero_copy_mid;
  os_result res;

  if (stream == NULL || out_seg == NULL)
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  if (stream->active_mapping.v != 0u)
    {
      return dma_res(OS_BUSY);
    }

  if (stream->offset >= stream->total_len)
    {
      memset(out_seg, 0, sizeof(*out_seg));
      return OS_RESULT_OK;
    }

  topo = os_dma_get_memory_topology();
  if (topo == NULL)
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
          uintptr_t cur_addr = stream->dir == OS_DMA_DIR_TX ?
                               (uintptr_t)(stream->tx_buf + stream->offset) :
                               (uintptr_t)(stream->rx_buf + stream->offset);
          const os_memory_window *w = find_window(topo, cur_addr, step_len);
          uint32_t gran = align;
          if (stream->dir == OS_DMA_DIR_RX && w != NULL &&
              w->cache_policy != OS_CACHE_POLICY_NONE &&
              w->cache_line_bytes > gran)
            {
              gran = w->cache_line_bytes;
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
      uint32_t max_blk = max_bounce_block_for_master(topo, stream->master_id);
      uint32_t region_end = (stream->mid_end > stream->mid_start &&
                             stream->offset < stream->mid_start) ?
                            stream->mid_start : stream->total_len;
      uint32_t cap = max_blk < stream->max_step_bytes ? max_blk : stream->max_step_bytes;

      if (max_blk == 0u)
        {
          return dma_res(OS_DMA_UNREACHABLE);
        }

      rem = region_end - stream->offset;
      if (rem <= cap)
        {
          step_len = rem;
          if ((step_len & ~(align - 1u)) < step_len &&
              ((step_len + (align - 1u)) & ~(align - 1u)) > max_blk)
            {
              step_len = (max_blk / align) * align;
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

  res = os_dma_mapping_get_info(stream->active_mapping, out_seg);
  if (res.code != OS_OK)
    {
      (void)os_dma_mapping_release(stream->active_mapping);
      stream->active_mapping = OS_DMA_MAPPING_NONE;
      return res;
    }

  /* Report logical payload length in out_seg->length when zero-copy */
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
  os_dma_mapping map;
  os_dma_mapping_slot *m;
  uint32_t step_logical_len;
  irqstate_t flags;
  os_result res;

  if (stream == NULL || stream->active_mapping.v == 0u)
    {
      return dma_res(OS_INVALID_ARGUMENT);
    }

  map = stream->active_mapping;
  flags = spin_lock_irqsave(&g_dma_lock);
  m = validate_mapping_locked(map);
  if (m == NULL)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_NOT_FOUND);
    }
  step_logical_len = m->length;
  spin_unlock_irqrestore(&g_dma_lock, flags);

  if (valid_bytes > step_logical_len)
    {
      valid_bytes = step_logical_len;
    }

  res = os_dma_mapping_complete(map, valid_bytes, hardware_quiesced);
  if (res.code != OS_OK)
    {
      return res;
    }

  (void)os_dma_mapping_release(map);
  stream->active_mapping = OS_DMA_MAPPING_NONE;
  stream->offset += valid_bytes;
  return OS_RESULT_OK;
}

void os_dma_stream_close(os_dma_stream *stream)
{
  if (stream == NULL)
    {
      return;
    }

  if (stream->active_mapping.v != 0u)
    {
      (void)os_dma_mapping_release(stream->active_mapping);
      stream->active_mapping = OS_DMA_MAPPING_NONE;
    }
}

static os_result alloc_internal_bounce_block(const os_memory_topology *topo,
                                             uint8_t master_id,
                                             uint8_t dir,
                                             uint32_t min_bytes,
                                             uint32_t preferred_bytes,
                                             uint32_t max_bytes,
                                             uint32_t align,
                                             const os_memory_window **out_win,
                                             uint8_t **out_cpu_buf,
                                             uintptr_t *out_bus_addr,
                                             uint32_t *out_bytes,
                                             os_dma_mapping *out_mapping)
{
  uint64_t master_bit = UINT64_C(1) << master_id;
  bool any_domain_pool = false;
  bool any_large_enough = false;
  uint8_t *dma_buf = NULL;
  const os_memory_window *dma_win = NULL;
  uintptr_t bus_addr = 0u;
  uint32_t chosen_bytes = 0u;
  uint8_t pool_idx = 0xFFu;
  uint8_t block_idx = 0xFFu;
  os_dma_mapping_slot *slot = NULL;
  uint16_t slot_idx = 0u;
  uint16_t slot_gen = 0u;
  irqstate_t flags;
  uint32_t p;
  uint32_t i;

  *out_mapping = OS_DMA_MAPPING_NONE;

  flags = spin_lock_irqsave(&g_dma_lock);
  for (p = 0u; p < topo->bounce_pool_count; p++)
    {
      const os_dma_bounce_pool *pool = &topo->bounce_pools[p];
      uint32_t b;

      if ((pool->master_mask & master_bit) == 0ULL)
        {
          continue;
        }
      any_domain_pool = true;

      if (pool->block_bytes < min_bytes)
        {
          continue;
        }

      for (b = 0u; b < pool->block_count; b++)
        {
          uint8_t *cand_buf = pool->buffer + (size_t)b * (size_t)pool->block_bytes;
          const os_memory_window *cand_win =
            find_window(topo, (uintptr_t)cand_buf, pool->block_bytes);
          if (cand_win == NULL)
            {
              continue;
            }

          uint32_t gran = align;
          if (cand_win->cache_policy != OS_CACHE_POLICY_NONE &&
              cand_win->cache_line_bytes > gran)
            {
              gran = cand_win->cache_line_bytes;
            }

          uint32_t cap = pool->block_bytes < max_bytes ?
                         pool->block_bytes : max_bytes;
          uint32_t target = preferred_bytes <= cap ? preferred_bytes : cap;
          uint32_t span = (target / gran) * gran;
          if (span < min_bytes)
            {
              continue;
            }
          any_large_enough = true;

          uint64_t bit = UINT64_C(1) << b;
          if ((g_bounce_used_mask[p] & bit) == 0ULL)
            {
              uintptr_t cand_bus =
                cand_win->dma_base + ((uintptr_t)cand_buf - cand_win->cpu_base);
              if ((cand_bus % align) == 0u)
                {
                  g_bounce_used_mask[p] |= bit;
                  pool_idx = (uint8_t)p;
                  block_idx = (uint8_t)b;
                  dma_buf = cand_buf;
                  dma_win = cand_win;
                  bus_addr = cand_bus;
                  chosen_bytes = span;
                  break;
                }
            }
        }

      if (dma_buf != NULL)
        {
          break;
        }
    }

  if (dma_buf != NULL)
    {
      for (i = 0u; i < OS_CFG_MAX_DMA_MAPPINGS; i++)
        {
          if (!g_mappings[i].in_use)
            {
              uint16_t next_gen = os_handle_next_gen(g_mappings[i].generation);
              slot = &g_mappings[i];
              memset(slot, 0, sizeof(*slot));
              slot->generation = next_gen;
              slot->dma_win = dma_win;
              slot->dma_buf = dma_buf;
              slot->bus_addr = bus_addr;
              slot->length = chosen_bytes;
              slot->dma_span = chosen_bytes;
              slot->direction = dir;
              slot->master_id = master_id;
              slot->bounce_pool_idx = pool_idx;
              slot->bounce_block_idx = block_idx;
              slot->bounced = true;
              slot->coherent = (dma_win->cache_policy == OS_CACHE_POLICY_NONE);
              slot->in_use = true;
              slot_idx = (uint16_t)i;
              slot_gen = next_gen;
              break;
            }
        }

      if (slot == NULL)
        {
          g_bounce_used_mask[pool_idx] &= ~(UINT64_C(1) << block_idx);
        }
    }
  spin_unlock_irqrestore(&g_dma_lock, flags);

  if (dma_buf == NULL)
    {
      if (!any_domain_pool)
        {
          return dma_res(OS_DMA_UNREACHABLE);
        }
      return dma_res(any_large_enough ? OS_BUSY : OS_NO_MEMORY);
    }

  if (slot == NULL)
    {
      return dma_res(OS_NO_MEMORY);
    }

  *out_win = dma_win;
  *out_cpu_buf = dma_buf;
  *out_bus_addr = bus_addr;
  *out_bytes = chosen_bytes;
  out_mapping->v = os_handle_pack(slot_idx, slot_gen);
  return OS_RESULT_OK;
}

os_result os_dma_prepare_circular_rx(uint8_t master_id,
                                     uint8_t *ring_cpu,
                                     uint32_t ring_bytes,
                                     uint16_t align_bytes,
                                     uint32_t max_step_bytes,
                                     uintptr_t *out_bus_addr)
{
  const os_memory_topology *topo;
  const os_memory_window *ring_win;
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

  topo = os_dma_get_memory_topology();
  if (topo == NULL)
    {
      return dma_res(OS_UNAVAILABLE);
    }

  ring_win = find_window(topo, (uintptr_t)ring_cpu, (size_t)ring_bytes);
  if (ring_win == NULL)
    {
      return dma_res(OS_DMA_UNREACHABLE);
    }

  if ((ring_win->access & OS_MEMORY_ACCESS_WRITE) == 0u)
    {
      return dma_res(OS_PERMISSION_DENIED);
    }

  master_bit = UINT64_C(1) << master_id;
  if ((ring_win->master_mask & master_bit) == 0ULL)
    {
      return dma_res(OS_DMA_UNREACHABLE);
    }

  bus_addr = ring_win->dma_base + ((uintptr_t)ring_cpu - ring_win->cpu_base);
  if ((bus_addr % align) != 0u ||
      (ring_bytes % align) != 0u ||
      ring_bytes > max_step)
    {
      return dma_res(OS_ALIGNMENT_ERROR);
    }

  if (ring_win->cache_policy != OS_CACHE_POLICY_NONE)
    {
      uint16_t line = ring_win->cache_line_bytes;
      if (line == 0u ||
          (((uintptr_t)ring_cpu % line) != 0u) ||
          ((ring_bytes % line) != 0u))
        {
          return dma_res(OS_ALIGNMENT_ERROR);
        }
    }

  res = cache_clean_invalidate_span(topo, ring_win,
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
  const os_memory_topology *topo;
  const os_memory_window *win;

  if (ring_cpu == NULL || ring_bytes == 0u)
    {
      return;
    }

  topo = os_dma_get_memory_topology();
  if (topo == NULL)
    {
      return;
    }

  win = find_window(topo, (uintptr_t)ring_cpu, (size_t)ring_bytes);
  if (win == NULL)
    {
      return;
    }

  (void)cache_clean_invalidate_span(topo, win,
                                    (uintptr_t)ring_cpu, (size_t)ring_bytes);
}

void os_dma_invalidate_circular_range(const uint8_t *ring_cpu,
                                      uint32_t ring_bytes,
                                      uint32_t offset,
                                      uint32_t count)
{
  const os_memory_topology *topo;
  const os_memory_window *win;
  uint32_t first;
  uintptr_t c_start = 0u;
  size_t c_len = 0u;

  if (ring_cpu == NULL || ring_bytes == 0u || count == 0u)
    {
      return;
    }

  topo = os_dma_get_memory_topology();
  if (topo == NULL || topo->cache_ops == NULL ||
      topo->cache_ops->invalidate == NULL)
    {
      return;
    }

  win = find_window(topo, (uintptr_t)ring_cpu, (size_t)ring_bytes);
  if (win == NULL || win->cache_policy == OS_CACHE_POLICY_NONE)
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

  if (cache_align_range((uintptr_t)(ring_cpu + offset), (size_t)first,
                        win->cache_line_bytes, &c_start, &c_len))
    {
      topo->cache_ops->invalidate(c_start, c_len);
    }

  if (count > first)
    {
      uint32_t second = count - first;
      if (cache_align_range((uintptr_t)ring_cpu, (size_t)second,
                            win->cache_line_bytes, &c_start, &c_len))
        {
          topo->cache_ops->invalidate(c_start, c_len);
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
  const os_memory_topology *topo;
  uint32_t align = align_bytes > 1u ? (uint32_t)align_bytes : 1u;
  uint64_t master_bit;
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

  topo = os_dma_get_memory_topology();
  if (topo == NULL)
    {
      return dma_res(OS_UNAVAILABLE);
    }

  master_bit = UINT64_C(1) << master_id;

  if (local_line != NULL && local_bytes >= align)
    {
      const os_memory_window *win =
        find_window(topo, (uintptr_t)local_line, (size_t)local_bytes);
      if (win != NULL &&
          (win->access & OS_MEMORY_ACCESS_RW) == OS_MEMORY_ACCESS_RW &&
          (win->master_mask & master_bit) != 0ULL)
        {
          uintptr_t bus =
            win->dma_base + ((uintptr_t)local_line - win->cpu_base);
          bool cache_ok = true;
          if (win->cache_policy != OS_CACHE_POLICY_NONE)
            {
              uint16_t line = win->cache_line_bytes;
              cache_ok = (line > 0u) &&
                         (((uintptr_t)local_line % line) == 0u) &&
                         ((local_bytes % line) == 0u);
            }

          if ((bus % align) == 0u && cache_ok)
            {
              if (dir == OS_DMA_DIR_TX)
                {
                  memset(local_line, fill_byte, align);
                  if (win->cache_policy == OS_CACHE_POLICY_WRITE_BACK)
                    {
                      if (topo->cache_ops == NULL)
                        {
                          return dma_res(OS_CONFIG_CONFLICT);
                        }
                      if (topo->cache_ops->clean != NULL)
                        {
                          topo->cache_ops->clean((uintptr_t)local_line,
                                                 (size_t)local_bytes);
                        }
                      else if (topo->cache_ops->clean_invalidate != NULL)
                        {
                          topo->cache_ops->clean_invalidate(
                              (uintptr_t)local_line, (size_t)local_bytes);
                        }
                      else
                        {
                          return dma_res(OS_CONFIG_CONFLICT);
                        }
                    }
                }
              else if (win->cache_policy != OS_CACHE_POLICY_NONE)
                {
                  if (topo->cache_ops == NULL ||
                      topo->cache_ops->invalidate == NULL)
                    {
                      return dma_res(OS_CONFIG_CONFLICT);
                    }
                  topo->cache_ops->invalidate((uintptr_t)local_line,
                                              (size_t)local_bytes);
                }

              *out_bus_addr = bus;
              return OS_RESULT_OK;
            }
        }
    }

  {
    const os_memory_window *b_win = NULL;
    uint8_t *b_cpu = NULL;
    uintptr_t b_bus = 0u;
    uint32_t b_bytes = 0u;

    res = alloc_internal_bounce_block(topo, master_id, dir,
                                      align, align, UINT32_MAX, align,
                                      &b_win, &b_cpu, &b_bus, &b_bytes,
                                      out_fallback_mapping);
    if (res.code != OS_OK)
      {
        return res;
      }

    if (dir == OS_DMA_DIR_TX)
      {
        memset(b_cpu, fill_byte, b_bytes);
        if (b_win->cache_policy == OS_CACHE_POLICY_WRITE_BACK)
          {
            if (topo->cache_ops->clean != NULL)
              {
                topo->cache_ops->clean((uintptr_t)b_cpu, (size_t)b_bytes);
              }
            else if (topo->cache_ops->clean_invalidate != NULL)
              {
                topo->cache_ops->clean_invalidate((uintptr_t)b_cpu,
                                                  (size_t)b_bytes);
              }
          }
      }
    else if (b_win->cache_policy != OS_CACHE_POLICY_NONE)
      {
        topo->cache_ops->invalidate((uintptr_t)b_cpu, (size_t)b_bytes);
      }

    *out_bus_addr = b_bus;
    return OS_RESULT_OK;
  }
}
