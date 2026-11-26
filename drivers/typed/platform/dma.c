#include "drivers/typed/core/internal.h"

#include <nuttx/typed/dma.h>

#include <string.h>

#ifndef OS_CFG_MAX_DMA_MAPPINGS
#  define OS_CFG_MAX_DMA_MAPPINGS 32u
#endif

#if defined(__ELF__)
__attribute__((weak))
const os_dma_bounce_pool *const g_os_board_dma_bounce_pool = NULL;
#else
const os_dma_bounce_pool *const g_os_board_dma_bounce_pool = NULL;
#endif

struct os_dma_provider_slot
{
  os_device_id device_id;
  const os_dma_provider_ops *ops;
  void *context;
  bool in_use;
};

struct os_dma_mapping
{
  const os_memory_window *dma_win;
  void *caller_buf;
  uint8_t *dma_buf;
  uintptr_t bus_addr;
  uint32_t length;
  uint32_t dma_span;
  uint8_t direction;
  uint8_t master_id;
  uint8_t bounce_block;
  bool in_use;
  bool bounced;
  bool coherent;
  bool submitted;
  bool quiesced;
};

static spinlock_t g_dma_lock = SP_UNLOCKED;
static const os_memory_topology *g_topology;
static const os_dma_bounce_pool *g_registered_bounce_pool;
static uint64_t g_bounce_used_mask;
static struct os_dma_mapping g_mappings[OS_CFG_MAX_DMA_MAPPINGS];
static struct os_dma_provider_slot g_dma_providers[OS_CFG_MAX_PROVIDERS];

static inline os_result dma_res(uint32_t code, uint16_t flags)
{
  return os_typed_res(code, OS_DOMAIN_MEMORY, flags, 0u);
}

static bool valid_bounce_pool(const os_dma_bounce_pool *pool)
{
  size_t total;

  if (pool == NULL || pool->buffer == NULL || pool->block_bytes == 0u ||
      pool->block_count == 0u || pool->block_count > 64u ||
      (size_t)pool->block_bytes > SIZE_MAX / (size_t)pool->block_count)
    {
      return false;
    }

  total = (size_t)pool->block_bytes * (size_t)pool->block_count;
  return (uintptr_t)pool->buffer <= UINTPTR_MAX - (total - 1u);
}

static os_result dma_sys_reset(const struct os_platform_boot_desc *boot)
{
  irqstate_t flags;
  (void)boot;

  flags = spin_lock_irqsave(&g_dma_lock);
  g_topology = NULL;
  g_registered_bounce_pool = NULL;
  g_bounce_used_mask = 0u;
  memset(g_mappings, 0, sizeof(g_mappings));
  memset(g_dma_providers, 0, sizeof(g_dma_providers));
  spin_unlock_irqrestore(&g_dma_lock, flags);
  return OS_RESULT_OK;
}
OS_SYS_INIT(os_dma_core_reset, dma_sys_reset, OS_INIT_LEVEL_SOC_CORE, 00);

static struct os_dma_provider_slot *find_dma_provider(os_device_id device_id)
{
  irqstate_t flags;
  struct os_dma_provider_slot *found = NULL;
  uint32_t i;

  if (device_id == 0u)
    {
      return NULL;
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  for (i = 0u; i < OS_CFG_MAX_PROVIDERS; i++)
    {
      if (g_dma_providers[i].in_use &&
          g_dma_providers[i].device_id == device_id)
        {
          found = &g_dma_providers[i];
          break;
        }
    }

  spin_unlock_irqrestore(&g_dma_lock, flags);
  return found;
}

os_result os_dma_provider_register(os_device_id provider_device_id,
                                   const os_dma_provider_ops *ops,
                                   void *context)
{
  irqstate_t flags;
  uint32_t free_idx = UINT32_MAX;
  uint32_t i;

  if (provider_device_id == 0u || ops == NULL || ops->reserve == NULL ||
      ops->observe_idle == NULL || ops->release == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  for (i = 0u; i < OS_CFG_MAX_PROVIDERS; i++)
    {
      if (g_dma_providers[i].in_use)
        {
          if (g_dma_providers[i].device_id == provider_device_id)
            {
              spin_unlock_irqrestore(&g_dma_lock, flags);
              return os_plat_res(OS_ALREADY_EXISTS);
            }
        }
      else if (free_idx == UINT32_MAX)
        {
          free_idx = i;
        }
    }

  if (free_idx == UINT32_MAX)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return os_plat_res(OS_NO_MEMORY);
    }

  g_dma_providers[free_idx].device_id = provider_device_id;
  g_dma_providers[free_idx].ops = ops;
  g_dma_providers[free_idx].context = context;
  g_dma_providers[free_idx].in_use = true;
  spin_unlock_irqrestore(&g_dma_lock, flags);
  return OS_RESULT_OK;
}

os_result os_dma_channel_reserve(const os_dma_link_desc *link,
                                 void **out_token)
{
  struct os_dma_provider_slot *p;
  if (link == NULL || out_token == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  *out_token = NULL;
  p = find_dma_provider(link->provider_device_id);
  if (p == NULL)
    {
      return os_plat_res(OS_NOT_FOUND);
    }

  return p->ops->reserve(p->context, link, out_token);
}

os_result os_dma_channel_observe_idle(os_device_id provider_device_id,
                                      void *token, bool *out_idle)
{
  struct os_dma_provider_slot *p;
  if (token == NULL || out_idle == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  *out_idle = false;
  p = find_dma_provider(provider_device_id);
  if (p == NULL)
    {
      return os_plat_res(OS_NOT_FOUND);
    }

  return p->ops->observe_idle(p->context, token, out_idle);
}

os_result os_dma_channel_release(os_device_id provider_device_id, void *token)
{
  struct os_dma_provider_slot *p;
  bool idle = false;
  os_result res;

  if (token == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  p = find_dma_provider(provider_device_id);
  if (p == NULL)
    {
      return os_plat_res(OS_NOT_FOUND);
    }

  res = p->ops->observe_idle(p->context, token, &idle);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (!idle)
    {
      return os_plat_res(OS_BUSY);
    }

  return p->ops->release(p->context, token);
}

os_result os_dma_register_bounce_pool(const os_dma_bounce_pool *pool)
{
  irqstate_t flags;

  if (pool == NULL)
    {
      return dma_res(OS_INVALID_ARGUMENT, 0u);
    }

  if (!valid_bounce_pool(pool))
    {
      return dma_res(OS_CONFIG_CONFLICT, 0u);
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  if (g_bounce_used_mask != 0u)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_BUSY, 0u);
    }

  g_registered_bounce_pool = pool;
  spin_unlock_irqrestore(&g_dma_lock, flags);
  return OS_RESULT_OK;
}

os_result os_dma_set_memory_topology(const os_memory_topology *topo)
{
  irqstate_t flags;
  uint32_t i;

  if (topo == NULL || topo->windows == NULL || topo->window_count == 0u)
    {
      return dma_res(OS_INVALID_ARGUMENT, 0u);
    }

  for (i = 0u; i < topo->window_count; i++)
    {
      const os_memory_window *w = &topo->windows[i];
      if (w->size == 0u || w->cpu_base > UINTPTR_MAX - (w->size - 1u) ||
          w->dma_base > UINTPTR_MAX - (w->size - 1u))
        {
          return dma_res(OS_CONFIG_CONFLICT, 0u);
        }

      if (w->cache_policy != OS_CACHE_POLICY_NONE)
        {
          uintptr_t line_mask;
          if (w->cache_line_bytes == 0u ||
              (w->cache_line_bytes & (w->cache_line_bytes - 1u)) != 0u)
            {
              return dma_res(OS_CONFIG_CONFLICT, 0u);
            }

          line_mask = (uintptr_t)w->cache_line_bytes - 1u;
          if (w->cpu_base > UINTPTR_MAX - w->size ||
              (w->cpu_base + w->size) > UINTPTR_MAX - line_mask)
            {
              return dma_res(OS_CONFIG_CONFLICT, 0u);
            }
        }
    }

  if (topo->bounce_pool != NULL && !valid_bounce_pool(topo->bounce_pool))
    {
      return dma_res(OS_CONFIG_CONFLICT, 0u);
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  g_topology = topo;
  spin_unlock_irqrestore(&g_dma_lock, flags);
  return OS_RESULT_OK;
}

static const os_memory_window *find_window(const os_memory_topology *topo,
                                           uintptr_t addr, size_t len)
{
  uint32_t i;

  if (topo == NULL || len == 0u || addr > UINTPTR_MAX - (len - 1u))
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

static bool cache_align_range(uintptr_t addr, size_t len, uint16_t line,
                              uintptr_t *out_start, size_t *out_len)
{
  uintptr_t mask = (uintptr_t)line - 1u;
  uintptr_t start;
  uintptr_t end;

  if (len == 0u || addr > UINTPTR_MAX - len ||
      (addr + len) > UINTPTR_MAX - mask)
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

static struct os_dma_mapping *validate_mapping_locked(
    const os_dma_mapping *raw)
{
  uintptr_t addr = (uintptr_t)raw;
  uintptr_t start = (uintptr_t)&g_mappings[0];
  uintptr_t end = (uintptr_t)&g_mappings[OS_CFG_MAX_DMA_MAPPINGS];
  struct os_dma_mapping *m = (struct os_dma_mapping *)raw;

  if (m == NULL || addr < start || addr >= end ||
      ((addr - start) % sizeof(*m)) != 0u || !m->in_use)
    {
      return NULL;
    }

  return m;
}

os_result os_dma_prepare(const os_dma_link_desc *link, uint8_t direction,
                         void *buffer, uint32_t length,
                         os_dma_mapping **out)
{
  const os_memory_topology *topo;
  const os_dma_bounce_pool *pool;
  const os_memory_window *caller_win;
  const os_memory_window *dma_win;
  struct os_dma_mapping *slot = NULL;
  uintptr_t bus_addr;
  uint8_t *dma_buf;
  uint32_t dma_span;
  uint32_t align;
  uint32_t granule;
  uint32_t master_bit;
  uint8_t bounce_idx = 0u;
  bool reachable;
  bool aligned;
  bool rx_cache_hazard = false;
  bool bounced = false;
  irqstate_t flags;
  uint32_t i;

  if (out != NULL)
    {
      *out = NULL;
    }

  if (link == NULL || buffer == NULL || length == 0u || out == NULL ||
      (direction != OS_DMA_DIR_RX && direction != OS_DMA_DIR_TX) ||
      link->master_id >= 32u)
    {
      return dma_res(OS_INVALID_ARGUMENT, 0u);
    }

  if (link->max_transfer_bytes != 0u && length > link->max_transfer_bytes)
    {
      return dma_res(OS_INVALID_ARGUMENT, 0u);
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  topo = g_topology;
  pool = g_registered_bounce_pool != NULL ? g_registered_bounce_pool :
         (valid_bounce_pool(g_os_board_dma_bounce_pool) ?
          g_os_board_dma_bounce_pool :
          (topo != NULL ? topo->bounce_pool : NULL));
  spin_unlock_irqrestore(&g_dma_lock, flags);

  if (topo == NULL)
    {
      return dma_res(OS_UNAVAILABLE, 0u);
    }

  caller_win = find_window(topo, (uintptr_t)buffer, (size_t)length);
  if (caller_win == NULL)
    {
      return dma_res(OS_PERMISSION_DENIED, 0u);
    }

  if ((direction == OS_DMA_DIR_RX &&
       (caller_win->access & OS_MEMORY_ACCESS_WRITE) == 0u) ||
      (direction == OS_DMA_DIR_TX &&
       (caller_win->access & OS_MEMORY_ACCESS_READ) == 0u))
    {
      return dma_res(OS_PERMISSION_DENIED, 0u);
    }

  master_bit = UINT32_C(1) << link->master_id;
  align = link->address_align > 1u ? link->address_align : 1u;
  granule = link->length_granule > 1u ? link->length_granule : 1u;

  reachable = (caller_win->master_mask & master_bit) != 0u;
  bus_addr = caller_win->dma_base + ((uintptr_t)buffer - caller_win->cpu_base);
  aligned = (bus_addr % align) == 0u && (length % granule) == 0u;

  if (direction == OS_DMA_DIR_RX &&
      caller_win->cache_policy != OS_CACHE_POLICY_NONE)
    {
      uint16_t line = caller_win->cache_line_bytes;
      if (line == 0u || ((uintptr_t)buffer % line) != 0u ||
          (length % line) != 0u)
        {
          rx_cache_hazard = true;
        }
    }

  if (reachable && aligned && !rx_cache_hazard)
    {
      dma_win = caller_win;
      dma_buf = buffer;
      dma_span = length;
      bounced = false;
    }
  else
    {
      uint32_t rounded_len;
      uint32_t q;

      if (link->allow_bounce == 0u)
        {
          return dma_res(reachable ? OS_INVALID_ARGUMENT : OS_PERMISSION_DENIED,
                         0u);
        }

      if (!valid_bounce_pool(pool) || (pool->master_mask & master_bit) == 0u)
        {
          return dma_res(OS_NO_MEMORY, 0u);
        }

      /* Guard against uint32_t wrap-around BEFORE rounding up to granule */
      if (length > pool->block_bytes ||
          length > UINT32_MAX - (granule - 1u))
        {
          return dma_res(OS_NO_MEMORY, 0u);
        }

      q = (length + (granule - 1u)) / granule;
      if (q > UINT32_MAX / granule)
        {
          return dma_res(OS_NO_MEMORY, 0u);
        }

      rounded_len = q * granule;
      if (rounded_len > pool->block_bytes ||
          (link->max_transfer_bytes != 0u &&
           rounded_len > link->max_transfer_bytes))
        {
          return dma_res(OS_NO_MEMORY, 0u);
        }

      flags = spin_lock_irqsave(&g_dma_lock);
      bounce_idx = 0xffu;
      for (i = 0u; i < pool->block_count; i++)
        {
          uint64_t bit = UINT64_C(1) << i;
          if ((g_bounce_used_mask & bit) == 0u)
            {
              g_bounce_used_mask |= bit;
              bounce_idx = (uint8_t)i;
              break;
            }
        }

      spin_unlock_irqrestore(&g_dma_lock, flags);
      if (bounce_idx == 0xffu)
        {
          return dma_res(OS_NO_MEMORY, 0u);
        }

      dma_buf = pool->buffer + (size_t)bounce_idx * (size_t)pool->block_bytes;
      dma_win = find_window(topo, (uintptr_t)dma_buf, pool->block_bytes);
      if (dma_win == NULL || (dma_win->master_mask & master_bit) == 0u ||
          (direction == OS_DMA_DIR_RX &&
           (dma_win->access & OS_MEMORY_ACCESS_WRITE) == 0u))
        {
          flags = spin_lock_irqsave(&g_dma_lock);
          g_bounce_used_mask &= ~(UINT64_C(1) << bounce_idx);
          spin_unlock_irqrestore(&g_dma_lock, flags);
          return dma_res(OS_CONFIG_CONFLICT, 0u);
        }

      bus_addr = dma_win->dma_base + ((uintptr_t)dma_buf - dma_win->cpu_base);
      if ((bus_addr % align) != 0u)
        {
          flags = spin_lock_irqsave(&g_dma_lock);
          g_bounce_used_mask &= ~(UINT64_C(1) << bounce_idx);
          spin_unlock_irqrestore(&g_dma_lock, flags);
          return dma_res(OS_CONFIG_CONFLICT, 0u);
        }

      if (dma_win->cache_policy != OS_CACHE_POLICY_NONE &&
          direction == OS_DMA_DIR_RX &&
          (((uintptr_t)dma_buf % dma_win->cache_line_bytes) != 0u ||
           (pool->block_bytes % dma_win->cache_line_bytes) != 0u))
        {
          flags = spin_lock_irqsave(&g_dma_lock);
          g_bounce_used_mask &= ~(UINT64_C(1) << bounce_idx);
          spin_unlock_irqrestore(&g_dma_lock, flags);
          return dma_res(OS_CONFIG_CONFLICT, 0u);
        }

      dma_span = rounded_len;
      bounced = true;
      if (direction == OS_DMA_DIR_TX)
        {
          if (rounded_len > length)
            {
              memset(dma_buf + length, 0, rounded_len - length);
            }

          memcpy(dma_buf, buffer, length);
        }
    }

  /* Perform pre-DMA D-Cache maintenance if window is cached */
  if (dma_win->cache_policy != OS_CACHE_POLICY_NONE)
    {
      uintptr_t c_start = 0u;
      size_t c_len = 0u;
      size_t raw_len = bounced && direction == OS_DMA_DIR_RX ?
                       pool->block_bytes : dma_span;

      if (!cache_align_range((uintptr_t)dma_buf, raw_len,
                             dma_win->cache_line_bytes, &c_start, &c_len))
        {
          if (bounced)
            {
              flags = spin_lock_irqsave(&g_dma_lock);
              g_bounce_used_mask &= ~(UINT64_C(1) << bounce_idx);
              spin_unlock_irqrestore(&g_dma_lock, flags);
            }

          return dma_res(OS_CONFIG_CONFLICT, 0u);
        }

      if (direction == OS_DMA_DIR_TX &&
          dma_win->cache_policy == OS_CACHE_POLICY_WRITE_BACK)
        {
          if (topo->cache_ops == NULL || topo->cache_ops->clean == NULL)
            {
              if (bounced)
                {
                  flags = spin_lock_irqsave(&g_dma_lock);
                  g_bounce_used_mask &= ~(UINT64_C(1) << bounce_idx);
                  spin_unlock_irqrestore(&g_dma_lock, flags);
                }

              return dma_res(OS_CONFIG_CONFLICT, 0u);
            }

          topo->cache_ops->clean(c_start, c_len);
        }
      else if (direction == OS_DMA_DIR_RX)
        {
          if (topo->cache_ops == NULL || topo->cache_ops->invalidate == NULL)
            {
              if (bounced)
                {
                  flags = spin_lock_irqsave(&g_dma_lock);
                  g_bounce_used_mask &= ~(UINT64_C(1) << bounce_idx);
                  spin_unlock_irqrestore(&g_dma_lock, flags);
                }

              return dma_res(OS_CONFIG_CONFLICT, 0u);
            }

          topo->cache_ops->invalidate(c_start, c_len);
        }
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  for (i = 0u; i < OS_CFG_MAX_DMA_MAPPINGS; i++)
    {
      if (!g_mappings[i].in_use)
        {
          slot = &g_mappings[i];
          memset(slot, 0, sizeof(*slot));
          slot->dma_win = dma_win;
          slot->caller_buf = buffer;
          slot->dma_buf = dma_buf;
          slot->bus_addr = bus_addr;
          slot->length = length;
          slot->dma_span = dma_span;
          slot->direction = direction;
          slot->master_id = link->master_id;
          slot->bounce_block = bounce_idx;
          slot->bounced = bounced;
          slot->coherent = dma_win->cache_policy == OS_CACHE_POLICY_NONE;
          slot->in_use = true;
          break;
        }
    }

  if (slot == NULL && bounced)
    {
      g_bounce_used_mask &= ~(UINT64_C(1) << bounce_idx);
    }

  spin_unlock_irqrestore(&g_dma_lock, flags);

  if (slot == NULL)
    {
      return dma_res(OS_NO_MEMORY, 0u);
    }

  *out = slot;
  return OS_RESULT_OK;
}

os_result os_dma_mapping_get_info(const os_dma_mapping *mapping,
                                  os_dma_mapping_info *out)
{
  irqstate_t flags;
  struct os_dma_mapping *m;

  if (mapping == NULL || out == NULL)
    {
      return dma_res(OS_INVALID_ARGUMENT, 0u);
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  m = validate_mapping_locked(mapping);
  if (m == NULL)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_INVALID_ARGUMENT, 0u);
    }

  memset(out, 0, sizeof(*out));
  out->bus_addr = m->bus_addr;
  out->cpu_addr = m->dma_buf;
  out->length = m->dma_span;
  out->master_id = m->master_id;
  out->bounced = m->bounced ? 1u : 0u;
  out->coherent = m->coherent ? 1u : 0u;
  out->submitted = m->submitted ? 1u : 0u;
  spin_unlock_irqrestore(&g_dma_lock, flags);
  return OS_RESULT_OK;
}

os_result os_dma_mapping_mark_submitted(os_dma_mapping *mapping)
{
  irqstate_t flags = spin_lock_irqsave(&g_dma_lock);
  struct os_dma_mapping *m = validate_mapping_locked(mapping);

  if (m == NULL || m->quiesced)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_INVALID_ARGUMENT, 0u);
    }

  m->submitted = true;
  spin_unlock_irqrestore(&g_dma_lock, flags);
  return OS_RESULT_OK;
}

os_result os_dma_mapping_complete(os_dma_mapping *mapping,
                                  uint32_t valid_bytes,
                                  bool hardware_quiesced)
{
  irqstate_t flags;
  struct os_dma_mapping *m;
  const os_memory_topology *topo;
  const os_memory_window *dma_win;
  void *caller_buf;
  uint8_t *dma_buf;
  uint8_t dir;
  bool bounced;

  if (!hardware_quiesced)
    {
      return dma_res(OS_BUSY, OS_RESULT_BUFFER_RETAINED);
    }

  flags = spin_lock_irqsave(&g_dma_lock);
  m = validate_mapping_locked(mapping);
  if (m == NULL || valid_bytes > m->length)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_INVALID_ARGUMENT, 0u);
    }

  if (m->quiesced)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return OS_RESULT_OK;
    }

  m->quiesced = true;
  topo = g_topology;
  dma_win = m->dma_win;
  caller_buf = m->caller_buf;
  dma_buf = m->dma_buf;
  dir = m->direction;
  bounced = m->bounced;
  spin_unlock_irqrestore(&g_dma_lock, flags);

  if (dir == OS_DMA_DIR_RX && valid_bytes > 0u)
    {
      if (dma_win->cache_policy != OS_CACHE_POLICY_NONE &&
          topo != NULL && topo->cache_ops != NULL &&
          topo->cache_ops->invalidate != NULL)
        {
          uintptr_t c_start = 0u;
          size_t c_len = 0u;
          if (cache_align_range((uintptr_t)dma_buf, valid_bytes,
                                dma_win->cache_line_bytes, &c_start, &c_len))
            {
              topo->cache_ops->invalidate(c_start, c_len);
            }
        }

      if (bounced)
        {
          memcpy(caller_buf, dma_buf, valid_bytes);
        }
    }

  return OS_RESULT_OK;
}

os_result os_dma_mapping_release(os_dma_mapping *mapping)
{
  irqstate_t flags = spin_lock_irqsave(&g_dma_lock);
  struct os_dma_mapping *m = validate_mapping_locked(mapping);

  if (m == NULL)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_INVALID_ARGUMENT, 0u);
    }

  if (m->submitted && !m->quiesced)
    {
      spin_unlock_irqrestore(&g_dma_lock, flags);
      return dma_res(OS_BUSY, OS_RESULT_BUFFER_RETAINED);
    }

  if (m->bounced)
    {
      g_bounce_used_mask &= ~(UINT64_C(1) << m->bounce_block);
    }

  memset(m, 0, sizeof(*m));
  spin_unlock_irqrestore(&g_dma_lock, flags);
  return OS_RESULT_OK;
}
