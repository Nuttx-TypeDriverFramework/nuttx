#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>

#include <nuttx/typed/backend/spi.h>
#include <nuttx/typed/backend/spi_storage.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/spi.h>
#include <string.h>

typedef struct spi_bus_waiter
{
  struct spi_bus_waiter *next;
  struct spi_bus_waiter *wake_next;
  sem_t sem;
  uint16_t slot_idx;
  bool granted;
  bool poster_claiming;
} spi_bus_waiter;

typedef struct spi_sync_priv
{
  spinlock_t lock;
  sem_t lifecycle_sem;
  sem_t xfer_done_sem;
  sem_t close_quiesce_sem;
  spi_bus_waiter *wait_head;
  bool bus_locked;
  os_spi_bus *next_bus;
} spi_sync_priv;

_Static_assert(sizeof(spi_sync_priv) <=
               sizeof(((struct os_spi_bus *)0)->sync_storage),
               "os_spi_bus.sync_storage too small for spi_sync_priv");
_Static_assert(_Alignof(spi_sync_priv) <= _Alignof(uintptr_t),
               "os_spi_bus.sync_storage alignment mismatch");

static spinlock_t g_spi_list_lock = SP_UNLOCKED;
static os_spi_bus *g_spi_buses_head;
static uint16_t g_next_spi_bus_idx;

static inline os_result spi_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_SPI, 0u, 0u);
}

static inline spi_sync_priv *bus_priv(os_spi_bus *bus)
{
  return (spi_sync_priv *)(uintptr_t)bus->sync_storage;
}

static inline uint32_t make_spi_handle(uint16_t bus_idx,
                                       uint16_t slot_idx,
                                       uint16_t gen)
{
  return ((uint32_t)gen << 16u) |
         (((uint32_t)bus_idx & 0xFFu) << 8u) |
         ((uint32_t)slot_idx & 0xFFu);
}

static inline void unpack_spi_handle(os_spi h,
                                     uint16_t *out_bus,
                                     uint16_t *out_slot,
                                     uint16_t *out_gen)
{
  *out_gen  = (uint16_t)(h.v >> 16u);
  *out_bus  = (uint16_t)((h.v >> 8u) & 0xFFu);
  *out_slot = (uint16_t)(h.v & 0xFFu);
}

static os_spi_bus *find_bus_by_index(uint16_t bus_idx)
{
  irqstate_t flags = spin_lock_irqsave(&g_spi_list_lock);
  os_spi_bus *cur = g_spi_buses_head;

  while (cur != NULL)
    {
      if (cur->bus_index == bus_idx)
        {
          spin_unlock_irqrestore(&g_spi_list_lock, flags);
          return cur;
        }
      cur = bus_priv(cur)->next_bus;
    }

  spin_unlock_irqrestore(&g_spi_list_lock, flags);
  return NULL;
}

static bool valid_slave_config(const os_spi_slave_config *slave)
{
  if (slave == NULL || slave->max_hz == 0u)
    {
      return false;
    }
  if (slave->mode > OS_SPI_MODE_3)
    {
      return false;
    }
  if (slave->bits_per_word != 0u &&
      slave->bits_per_word != 8u &&
      slave->bits_per_word != 16u)
    {
      return false;
    }
  return true;
}

static bool same_bus_format(const os_spi_slave_config *a,
                            const os_spi_slave_config *b)
{
  uint8_t bpw_a = a->bits_per_word == 0u ? 8u : a->bits_per_word;
  uint8_t bpw_b = b->bits_per_word == 0u ? 8u : b->bits_per_word;
  return a->max_hz == b->max_hz &&
         a->mode == b->mode &&
         bpw_a == bpw_b &&
         a->lsb_first == b->lsb_first;
}

static uint32_t effective_max_sessions(const os_spi_bus *bus)
{
  uint32_t cap = bus->config.max_sessions;
  if (cap == 0u || cap > OS_SPI_MAX_SLAVE_SESSIONS)
    {
      cap = OS_SPI_MAX_SLAVE_SESSIONS;
    }
  return cap;
}

static inline uint8_t spi_transport_mode(const os_spi_bus *bus)
{
  return bus->config.dma.tx_mode;
}

static inline bool spi_needs_irq(const os_spi_bus *bus)
{
  return bus->config.dma.tx_mode != OS_TRANSPORT_POLL;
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

  if (tx_buf != NULL && (uintptr_t)tx_buf > UINTPTR_MAX - (len - 1u))
    {
      return os_typed_res(OS_PERMISSION_DENIED, OS_DOMAIN_MEMORY, 0u, 0u);
    }

  if (rx_buf != NULL && (uintptr_t)rx_buf > UINTPTR_MAX - (len - 1u))
    {
      return os_typed_res(OS_PERMISSION_DENIED, OS_DOMAIN_MEMORY, 0u, 0u);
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
      uintptr_t t_last = t_start + (len - 1u);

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
      uintptr_t r_last = r_start + (len - 1u);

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
static void cleanup_dma_mappings_quiesced(os_spi_bus *bus)
{
  if (bus->duplex_tx_map.v != 0u)
    {
      (void)os_dma_mapping_release(bus->duplex_tx_map);
      bus->duplex_tx_map = OS_DMA_MAPPING_NONE;
    }
  if (bus->dummy_tx_map.v != 0u)
    {
      (void)os_dma_mapping_release(bus->dummy_tx_map);
      bus->dummy_tx_map = OS_DMA_MAPPING_NONE;
    }
  if (bus->dummy_rx_map.v != 0u)
    {
      (void)os_dma_mapping_release(bus->dummy_rx_map);
      bus->dummy_rx_map = OS_DMA_MAPPING_NONE;
    }
  if (bus->tx_stream_open)
    {
      os_dma_stream_close(&bus->tx_stream);
      bus->tx_stream_open = false;
    }
  if (bus->rx_stream_open)
    {
      os_dma_stream_close(&bus->rx_stream);
      bus->rx_stream_open = false;
    }
  bus->dummy_tx_bus_addr = 0u;
  bus->dummy_rx_bus_addr = 0u;
}

static os_result prepare_next_dma_step_locked(os_spi_bus *bus,
                                              uintptr_t *out_tx_addr,
                                              bool *out_tx_inc,
                                              uintptr_t *out_rx_addr,
                                              bool *out_rx_inc,
                                              uint32_t *out_step,
                                              bool *out_is_last)
{
  uint32_t step = 0u;
  uintptr_t tx_addr = 0u;
  uintptr_t rx_addr = 0u;
  bool tx_inc = false;
  bool rx_inc = false;
  os_result res;

  if (bus->rx_stream_open)
    {
      memset(&bus->rx_seg, 0, sizeof(bus->rx_seg));
      res = os_dma_stream_next(&bus->rx_stream, &bus->rx_seg);
      if (res.code != OS_OK)
        {
          return res;
        }
      step = bus->rx_seg.length;
      rx_addr = bus->rx_seg.bus_addr;
      rx_inc = true;

      if (bus->xfer_tx_buf != NULL)
        {
          memset(&bus->tx_seg, 0, sizeof(bus->tx_seg));
          res = os_dma_prepare_tx(bus->config.dma.tx_master_id,
                                  bus->xfer_tx_buf + bus->xfer_done,
                                  step,
                                  bus->config.dma.tx_align_bytes,
                                  true,
                                  &bus->duplex_tx_map);
          if (res.code != OS_OK)
            {
              return res;
            }
          res = os_dma_mapping_get_info(bus->duplex_tx_map, &bus->tx_seg);
          if (res.code != OS_OK)
            {
              (void)os_dma_mapping_release(bus->duplex_tx_map);
              bus->duplex_tx_map = OS_DMA_MAPPING_NONE;
              return res;
            }
          tx_addr = bus->tx_seg.bus_addr;
          tx_inc = true;
        }
      else
        {
          tx_addr = bus->dummy_tx_bus_addr;
          tx_inc = false;
        }
    }
  else
    {
      memset(&bus->tx_seg, 0, sizeof(bus->tx_seg));
      res = os_dma_stream_next(&bus->tx_stream, &bus->tx_seg);
      if (res.code != OS_OK)
        {
          return res;
        }
      step = bus->tx_seg.length;
      tx_addr = bus->tx_seg.bus_addr;
      tx_inc = true;
      rx_addr = bus->dummy_rx_bus_addr;
      rx_inc = false;
    }

  if (step == 0u)
    {
      return spi_res(OS_IO_ERROR);
    }

  bus->step_len = step;
  *out_tx_addr = tx_addr;
  *out_tx_inc = tx_inc;
  *out_rx_addr = rx_addr;
  *out_rx_inc = rx_inc;
  *out_step = step;
  *out_is_last = (bus->xfer_done + step >= bus->xfer_total);
  return OS_RESULT_OK;
}

static void complete_current_dma_step_locked(os_spi_bus *bus)
{
  uint32_t step = bus->step_len;

  if (bus->duplex_tx_map.v != 0u)
    {
      (void)os_dma_mapping_complete(bus->duplex_tx_map, step, true);
      (void)os_dma_mapping_release(bus->duplex_tx_map);
      bus->duplex_tx_map = OS_DMA_MAPPING_NONE;
    }

  if (bus->rx_stream_open)
    {
      (void)os_dma_stream_complete_step(&bus->rx_stream, step, true);
    }
  else if (bus->tx_stream_open)
    {
      (void)os_dma_stream_complete_step(&bus->tx_stream, step, true);
    }

  bus->xfer_done += step;
  bus->step_len = 0u;
}

static void advance_dma_xfer_steps(os_spi_bus *bus, os_result initial_status)
{
  spi_sync_priv *priv = bus_priv(bus);
  os_result status = initial_status;
  irqstate_t flags;
  bool wake = false;

  flags = spin_lock_irqsave(&priv->lock);
  for (; ; )
    {
      if (!bus->xfer_active)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          return;
        }

      if (status.code != OS_OK)
        {
          cleanup_dma_mappings_quiesced(bus);
          bus->xfer_status = status;
          bus->xfer_active = false;
          wake = true;
          break;
        }

      complete_current_dma_step_locked(bus);

      if (bus->xfer_done >= bus->xfer_total)
        {
          cleanup_dma_mappings_quiesced(bus);
          bus->xfer_status = OS_RESULT_OK;
          bus->xfer_active = false;
          wake = true;
          break;
        }

      {
        uintptr_t tx_addr = 0u;
        uintptr_t rx_addr = 0u;
        bool tx_inc = false;
        bool rx_inc = false;
        uint32_t step = 0u;
        bool is_last = false;
        os_result step_res = prepare_next_dma_step_locked(
            bus, &tx_addr, &tx_inc, &rx_addr, &rx_inc, &step, &is_last);
        if (step_res.code != OS_OK)
          {
            cleanup_dma_mappings_quiesced(bus);
            bus->xfer_status = step_res;
            bus->xfer_active = false;
            wake = true;
            break;
          }

        bus->xfer_launching_step = true;
        bus->xfer_pending_step_done = false;
        bus->xfer_pending_status = OS_RESULT_OK;
        spin_unlock_irqrestore(&priv->lock, flags);

        step_res = bus->hw->ops->xfer_dma(bus->hw, tx_addr, tx_inc,
                                          rx_addr, rx_inc, step, is_last);

        flags = spin_lock_irqsave(&priv->lock);
        bus->xfer_launching_step = false;
        if (!bus->xfer_active)
          {
            spin_unlock_irqrestore(&priv->lock, flags);
            return;
          }

        if (step_res.code != OS_OK)
          {
            cleanup_dma_mappings_quiesced(bus);
            bus->xfer_status = step_res;
            bus->xfer_active = false;
            wake = true;
            break;
          }

        if (bus->xfer_pending_step_done)
          {
            status = bus->xfer_pending_status;
            bus->xfer_pending_step_done = false;
            continue;
          }

        spin_unlock_irqrestore(&priv->lock, flags);
        return;
      }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake)
    {
      (void)nxsem_post(&priv->xfer_done_sem);
    }
}
#endif

static os_result acquire_session_op(os_spi h,
                                    os_spi_bus **out_bus,
                                    uint16_t *out_slot)
{
  uint16_t bus_idx;
  uint16_t slot_idx;
  uint16_t gen;
  os_spi_bus *bus;
  spi_sync_priv *priv;
  os_spi_session_slot *slot;
  irqstate_t flags;

  unpack_spi_handle(h, &bus_idx, &slot_idx, &gen);
  if (gen == 0u || slot_idx >= OS_SPI_MAX_SLAVE_SESSIONS)
    {
      return spi_res(OS_NOT_FOUND);
    }

  bus = find_bus_by_index(bus_idx);
  if (bus == NULL || !bus->initialized)
    {
      return spi_res(OS_NOT_FOUND);
    }

  priv = bus_priv(bus);
  flags = spin_lock_irqsave(&priv->lock);
  slot = &bus->sessions[slot_idx];
  if (!slot->open || slot->closing || slot->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return spi_res(OS_NOT_FOUND);
    }

  slot->active_ops++;
  spin_unlock_irqrestore(&priv->lock, flags);

  *out_bus = bus;
  *out_slot = slot_idx;
  return OS_RESULT_OK;
}

static void release_session_op(os_spi_bus *bus, uint16_t slot_idx)
{
  spi_sync_priv *priv = bus_priv(bus);
  os_spi_session_slot *slot = &bus->sessions[slot_idx];
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  if (slot->active_ops > 0u)
    {
      slot->active_ops--;
    }
  if (slot->closing && slot->active_ops == 0u)
    {
      (void)nxsem_post(&priv->close_quiesce_sem);
    }

  spin_unlock_irqrestore(&priv->lock, flags);
}

static spi_bus_waiter *detach_session_bus_waiters_locked(spi_sync_priv *priv,
                                                         uint16_t slot_idx)
{
  spi_bus_waiter **pp = &priv->wait_head;
  spi_bus_waiter *wake_head = NULL;
  spi_bus_waiter **wake_tail = &wake_head;

  while (*pp != NULL)
    {
      spi_bus_waiter *cur = *pp;
      if (cur->slot_idx == slot_idx)
        {
          *pp = cur->next;
          cur->next = NULL;
          cur->poster_claiming = true;
          cur->wake_next = NULL;
          *wake_tail = cur;
          wake_tail = &cur->wake_next;
        }
      else
        {
          pp = &cur->next;
        }
    }

  return wake_head;
}

static void post_detached_bus_waiters(spi_bus_waiter *wake_head)
{
  while (wake_head != NULL)
    {
      spi_bus_waiter *next = wake_head->wake_next;
      wake_head->wake_next = NULL;
      (void)nxsem_post(&wake_head->sem);
      wake_head = next;
    }
}

static void release_bus_tx(spi_sync_priv *priv)
{
  spi_bus_waiter *next_owner = NULL;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  if (priv->wait_head != NULL)
    {
      next_owner = priv->wait_head;
      priv->wait_head = next_owner->next;
      next_owner->next = NULL;
      next_owner->granted = true;
      next_owner->poster_claiming = true;
    }
  else
    {
      priv->bus_locked = false;
    }

  spin_unlock_irqrestore(&priv->lock, flags);

  if (next_owner != NULL)
    {
      (void)nxsem_post(&next_owner->sem);
    }
}

static os_result acquire_bus_tx(os_spi_bus *bus,
                                uint16_t slot_idx,
                                uint32_t start_abort_seq,
                                os_deadline deadline)
{
  spi_sync_priv *priv = bus_priv(bus);
  os_spi_session_slot *slot = &bus->sessions[slot_idx];
  spi_bus_waiter w;
  spi_bus_waiter **tail;
  os_result wres;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  if (slot->closing || slot->abort_seq != start_abort_seq)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return spi_res(OS_CANCELLED);
    }

  if (!priv->bus_locked)
    {
      priv->bus_locked = true;
      spin_unlock_irqrestore(&priv->lock, flags);
      return OS_RESULT_OK;
    }

  memset(&w, 0, sizeof(w));
  (void)nxsem_init(&w.sem, 0, 0);
  w.slot_idx = slot_idx;
  tail = &priv->wait_head;
  while (*tail != NULL)
    {
      tail = &(*tail)->next;
    }
  *tail = &w;
  spin_unlock_irqrestore(&priv->lock, flags);

  wres = os_typed_sem_wait_deadline(&w.sem, deadline, OS_DOMAIN_SPI);

  flags = spin_lock_irqsave(&priv->lock);
  if (!w.poster_claiming)
    {
      spi_bus_waiter **pp = &priv->wait_head;
      while (*pp != NULL)
        {
          if (*pp == &w)
            {
              *pp = w.next;
              w.next = NULL;
              break;
            }
          pp = &(*pp)->next;
        }
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxsem_destroy(&w.sem);
      return spi_res(wres.code != OS_OK ? wres.code : OS_TIMEOUT);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wres.code != OS_OK)
    {
      (void)os_typed_sem_wait_deadline(&w.sem,
                                       OS_DEADLINE_INFINITE,
                                       OS_DOMAIN_SPI);
    }
  (void)nxsem_destroy(&w.sem);

  if (w.granted)
    {
      bool cancelled;
      flags = spin_lock_irqsave(&priv->lock);
      cancelled = slot->closing || (slot->abort_seq != start_abort_seq);
      spin_unlock_irqrestore(&priv->lock, flags);

      if (cancelled)
        {
          release_bus_tx(priv);
          return spi_res(OS_CANCELLED);
        }
      return OS_RESULT_OK;
    }

  return spi_res(OS_CANCELLED);
}

void os_spi_family_reset(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_spi_list_lock);
  os_spi_bus *cur = g_spi_buses_head;

  g_spi_buses_head = NULL;
  g_next_spi_bus_idx = 0u;
  spin_unlock_irqrestore(&g_spi_list_lock, flags);

  while (cur != NULL)
    {
      spi_sync_priv *priv = bus_priv(cur);
      os_spi_bus *next = priv->next_bus;

      if (cur->initialized)
        {
          (void)nxsem_destroy(&priv->lifecycle_sem);
          (void)nxsem_destroy(&priv->xfer_done_sem);
          (void)nxsem_destroy(&priv->close_quiesce_sem);
          priv->wait_head = NULL;
          priv->bus_locked = false;
          cur->initialized = false;
          cur->registered = false;
          cur->open_count = 0u;
        }

      cur = next;
    }
}

os_spi_bus *os_spi_backend_register(const os_device_desc *dev,
                                    os_spi_backend *hw)
{
  os_spi_dev *sdev;
  os_spi_bus *bus;
  const os_spi_family_config_t *fcfg;
  const os_spi_backend_ops *ops;
  spi_sync_priv *priv;
  irqstate_t flags;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_SPI || hw == NULL || hw->ops == NULL)
    {
      return NULL;
    }

  ops = hw->ops;
  if (ops->configure == NULL || ops->shutdown == NULL)
    {
      return NULL;
    }

  if (ops->xfer_poll == NULL && ops->xfer_irq == NULL && ops->xfer_dma == NULL)
    {
      return NULL;
    }

  fcfg = (const os_spi_family_config_t *)(uintptr_t)dev->family_config;
  if (fcfg->max_hz == 0u)
    {
      return NULL;
    }

  if (fcfg->dma.tx_mode > OS_TRANSPORT_DMA ||
      fcfg->dma.tx_mode != fcfg->dma.rx_mode)
    {
      return NULL;
    }

#if defined(__NuttX__) && !defined(CONFIG_OS_DMA)
  if (fcfg->dma.tx_mode == OS_TRANSPORT_DMA)
    {
      return NULL;
    }
#endif

  if (fcfg->dma.tx_mode == OS_TRANSPORT_POLL)
    {
      if (ops->xfer_poll == NULL)
        {
          return NULL;
        }
    }
  else if (fcfg->dma.tx_mode == OS_TRANSPORT_IRQ)
    {
      if (ops->xfer_irq == NULL || ops->abort == NULL)
        {
          return NULL;
        }
    }
  else
    {
      if (ops->xfer_dma == NULL || ops->abort == NULL)
        {
          return NULL;
        }
    }

  sdev = (os_spi_dev *)(uintptr_t)dev->runtime;
  bus = &sdev->bus;
  priv = bus_priv(bus);

  if (!bus->initialized)
    {
      memset(bus, 0, sizeof(*bus));
      priv = bus_priv(bus);
      priv->lock = SP_UNLOCKED;
      (void)nxsem_init(&priv->lifecycle_sem, 0, 1);
      (void)nxsem_init(&priv->xfer_done_sem, 0, 0);
      (void)nxsem_init(&priv->close_quiesce_sem, 0, 0);
      priv->wait_head = NULL;
      priv->bus_locked = false;
      bus->initialized = true;
    }

  bus->dev = dev;
  bus->hw = hw;
  bus->config = *fcfg;

  flags = spin_lock_irqsave(&g_spi_list_lock);
  if (!bus->registered)
    {
      os_spi_bus *it = g_spi_buses_head;
      bool already_linked = false;
      while (it != NULL)
        {
          if (it == bus)
            {
              already_linked = true;
              break;
            }
          it = bus_priv(it)->next_bus;
        }
      if (!already_linked)
        {
          if (g_next_spi_bus_idx >= 256u)
            {
              spin_unlock_irqrestore(&g_spi_list_lock, flags);
              return NULL;
            }
          bus->bus_index = g_next_spi_bus_idx++;
          priv->next_bus = g_spi_buses_head;
          g_spi_buses_head = bus;
        }
      bus->registered = true;
    }
  spin_unlock_irqrestore(&g_spi_list_lock, flags);

  return bus;
}

void os_spi_backend_transfer_done(os_spi_bus *bus, os_result status)
{
  spi_sync_priv *priv;
  irqstate_t flags;
  bool wake = false;

  if (bus == NULL || !bus->initialized)
    {
      return;
    }

  priv = bus_priv(bus);
  flags = spin_lock_irqsave(&priv->lock);
  if (bus->xfer_active)
    {
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      if (bus->xfer_dma_mode)
        {
          if (bus->xfer_launching_step)
            {
              bus->xfer_pending_step_done = true;
              bus->xfer_pending_status = status;
              spin_unlock_irqrestore(&priv->lock, flags);
              return;
            }
          spin_unlock_irqrestore(&priv->lock, flags);
          advance_dma_xfer_steps(bus, status);
          return;
        }
#endif

      bus->xfer_status = status;
      bus->xfer_active = false;
      wake = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake)
    {
      (void)nxsem_post(&priv->xfer_done_sem);
    }
}

os_result os_spi_open_device(const struct os_device_desc *bus_dev,
                             const os_spi_slave_config *slave,
                             os_spi *out)
{
  os_spi_dev *sdev;
  os_spi_bus *bus;
  spi_sync_priv *priv;
  os_spi_slave_config norm_slave;
  uint32_t max_sessions;
  uint32_t slot_idx = UINT32_MAX;
  uint16_t gen;
  bool first_open = false;
  irqstate_t flags;
  os_result res;
  uint32_t i;

  if (out != NULL)
    {
      out->v = 0u;
    }

  if (bus_dev == NULL || out == NULL || !valid_slave_config(slave))
    {
      return spi_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return spi_res(OS_INVALID_CONTEXT);
    }

  if (bus_dev->family != OS_FAMILY_SPI)
    {
      return spi_res(OS_TYPE_MISMATCH);
    }

  if (bus_dev->state != OS_DEVICE_STATE_READY || bus_dev->runtime == NULL)
    {
      return spi_res(OS_UNAVAILABLE);
    }

  sdev = (os_spi_dev *)(uintptr_t)bus_dev->runtime;
  bus = &sdev->bus;
  if (!bus->initialized || !bus->registered || bus->hw == NULL)
    {
      return spi_res(OS_UNAVAILABLE);
    }

  norm_slave = *slave;
  if (norm_slave.bits_per_word == 0u)
    {
      norm_slave.bits_per_word = 8u;
    }
  if (norm_slave.max_hz > bus->config.max_hz)
    {
      norm_slave.max_hz = bus->config.max_hz;
    }

  priv = bus_priv(bus);
  res = os_typed_sem_wait_deadline(&priv->lifecycle_sem,
                                   OS_DEADLINE_INFINITE,
                                   OS_DOMAIN_SPI);
  if (res.code != OS_OK)
    {
      return res;
    }

  max_sessions = effective_max_sessions(bus);
  flags = spin_lock_irqsave(&priv->lock);
  for (i = 0u; i < max_sessions; i++)
    {
      os_spi_session_slot *s = &bus->sessions[i];
      if (s->open || s->closing)
        {
          if (norm_slave.cs_id != OS_SPI_CS_NONE &&
              s->slave.cs_id == norm_slave.cs_id)
            {
              spin_unlock_irqrestore(&priv->lock, flags);
              (void)nxsem_post(&priv->lifecycle_sem);
              return spi_res(OS_BUSY);
            }
        }
      else if (slot_idx == UINT32_MAX)
        {
          slot_idx = i;
        }
    }

  if (slot_idx == UINT32_MAX)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxsem_post(&priv->lifecycle_sem);
      return spi_res(OS_NO_MEMORY);
    }

  first_open = (bus->open_count == 0u);
  spin_unlock_irqrestore(&priv->lock, flags);

  if (first_open)
    {
      uint32_t actual_hz = 0u;

      res = os_device_clock_enable(bus_dev);
      if (res.code != OS_OK)
        {
          (void)nxsem_post(&priv->lifecycle_sem);
          return res;
        }

      res = os_device_dma_reserve(bus_dev);
      if (res.code != OS_OK)
        {
          os_device_clock_disable(bus_dev);
          (void)nxsem_post(&priv->lifecycle_sem);
          return res;
        }

      res = bus->hw->ops->configure(bus->hw, &norm_slave, &actual_hz);
      if (res.code != OS_OK)
        {
          os_device_dma_release(bus_dev);
          os_device_clock_disable(bus_dev);
          (void)nxsem_post(&priv->lifecycle_sem);
          return res;
        }

      if (spi_needs_irq(bus))
        {
          res = os_device_irq_enable(bus_dev);
          if (res.code != OS_OK)
            {
              (void)bus->hw->ops->shutdown(bus->hw);
              os_device_dma_release(bus_dev);
              os_device_clock_disable(bus_dev);
              (void)nxsem_post(&priv->lifecycle_sem);
              return res;
            }
        }

      os_typed_sem_drain(&priv->xfer_done_sem);

      flags = spin_lock_irqsave(&priv->lock);
      priv->wait_head = NULL;
      priv->bus_locked = false;
      bus->applied_slave = norm_slave;
      bus->actual_hz = actual_hz;
      bus->has_applied_slave = true;
      bus->xfer_active = false;
      bus->xfer_dma_mode = false;
      bus->poll_abort = false;
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  flags = spin_lock_irqsave(&priv->lock);
  {
    os_spi_session_slot *s = &bus->sessions[slot_idx];
    s->generation = (uint16_t)(s->generation + 1u);
    if (s->generation == 0u)
      {
        s->generation = 1u;
      }
    gen = s->generation;
    s->slave = norm_slave;
    s->active_ops = 0u;
    s->abort_seq = 0u;
    s->closing = false;
    s->open = true;
    bus->open_count++;
  }
  spin_unlock_irqrestore(&priv->lock, flags);

  (void)nxsem_post(&priv->lifecycle_sem);
  out->v = make_spi_handle(bus->bus_index, (uint16_t)slot_idx, gen);
  return OS_RESULT_OK;
}

os_result os_spi_open(const os_spi_alias *alias,
                      const os_spi_slave_config *slave,
                      os_spi *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
    }
  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return spi_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_SPI, &dev);
  if (res.code != OS_OK)
    {
      return spi_res(res.code);
    }

  return os_spi_open_device(dev, slave, out);
}

os_result os_spi_open_path(const char *path,
                           const os_spi_slave_config *slave,
                           os_spi *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
    }
  if (path == NULL || out == NULL)
    {
      return spi_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_SPI, &dev);
  if (res.code != OS_OK)
    {
      return spi_res(res.code);
    }

  return os_spi_open_device(dev, slave, out);
}

os_result os_spi_abort(os_spi spi)
{
  uint16_t bus_idx;
  uint16_t slot_idx;
  uint16_t gen;
  os_spi_bus *bus;
  spi_sync_priv *priv;
  os_spi_session_slot *slot;
  spi_bus_waiter *wake_waiters;
  bool wake_xfer = false;
  irqstate_t flags;

  unpack_spi_handle(spi, &bus_idx, &slot_idx, &gen);
  if (gen == 0u || slot_idx >= OS_SPI_MAX_SLAVE_SESSIONS)
    {
      return spi_res(OS_NOT_FOUND);
    }

  bus = find_bus_by_index(bus_idx);
  if (bus == NULL || !bus->initialized)
    {
      return spi_res(OS_NOT_FOUND);
    }

  priv = bus_priv(bus);
  flags = spin_lock_irqsave(&priv->lock);
  slot = &bus->sessions[slot_idx];
  if (!slot->open || slot->closing || slot->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return spi_res(OS_NOT_FOUND);
    }

  slot->abort_seq++;
  wake_waiters = detach_session_bus_waiters_locked(priv, slot_idx);
  if (bus->xfer_active && bus->active_session_idx == slot_idx)
    {
      bus->poll_abort = true;
      wake_xfer = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  post_detached_bus_waiters(wake_waiters);
  if (wake_xfer)
    {
      (void)nxsem_post(&priv->xfer_done_sem);
    }

  return OS_RESULT_OK;
}

os_result os_spi_close(os_spi spi, os_deadline deadline)
{
  uint16_t bus_idx;
  uint16_t slot_idx;
  uint16_t gen;
  os_spi_bus *bus;
  spi_sync_priv *priv;
  os_spi_session_slot *slot;
  spi_bus_waiter *wake_waiters;
  bool wake_xfer = false;
  bool need_wait = false;
  bool last_close = false;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return spi_res(OS_INVALID_CONTEXT);
    }

  unpack_spi_handle(spi, &bus_idx, &slot_idx, &gen);
  if (gen == 0u || slot_idx >= OS_SPI_MAX_SLAVE_SESSIONS)
    {
      return spi_res(OS_NOT_FOUND);
    }

  bus = find_bus_by_index(bus_idx);
  if (bus == NULL || !bus->initialized)
    {
      return spi_res(OS_NOT_FOUND);
    }

  priv = bus_priv(bus);
  flags = spin_lock_irqsave(&priv->lock);
  slot = &bus->sessions[slot_idx];
  if (!slot->open || slot->closing || slot->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return spi_res(OS_NOT_FOUND);
    }

  slot->closing = true;
  slot->abort_seq++;
  wake_waiters = detach_session_bus_waiters_locked(priv, slot_idx);
  if (bus->xfer_active && bus->active_session_idx == slot_idx)
    {
      bus->poll_abort = true;
      wake_xfer = true;
    }
  need_wait = (slot->active_ops > 0u);
  os_typed_sem_drain(&priv->close_quiesce_sem);
  spin_unlock_irqrestore(&priv->lock, flags);

  post_detached_bus_waiters(wake_waiters);
  if (wake_xfer)
    {
      (void)nxsem_post(&priv->xfer_done_sem);
    }

  while (need_wait)
    {
      os_result wres = os_typed_sem_wait_deadline(&priv->close_quiesce_sem,
                                                  deadline,
                                                  OS_DOMAIN_SPI);
      flags = spin_lock_irqsave(&priv->lock);
      need_wait = (slot->active_ops > 0u);
      if (need_wait && wres.code != OS_OK)
        {
          slot->closing = false;
          spin_unlock_irqrestore(&priv->lock, flags);
          return spi_res(wres.code);
        }
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  res = os_typed_sem_wait_deadline(&priv->lifecycle_sem,
                                   deadline,
                                   OS_DOMAIN_SPI);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      slot->closing = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      return spi_res(res.code);
    }

  flags = spin_lock_irqsave(&priv->lock);
  slot->generation = (uint16_t)(slot->generation + 1u);
  if (slot->generation == 0u)
    {
      slot->generation = 1u;
    }
  slot->open = false;
  slot->closing = false;
  if (bus->open_count > 0u)
    {
      bus->open_count--;
    }
  last_close = (bus->open_count == 0u);
  if (last_close)
    {
      bus->has_applied_slave = false;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (last_close)
    {
      (void)bus->hw->ops->shutdown(bus->hw);
      if (spi_needs_irq(bus))
        {
          os_device_irq_disable(bus->dev);
        }
      os_device_dma_release(bus->dev);
      os_device_clock_disable(bus->dev);
    }

  (void)nxsem_post(&priv->lifecycle_sem);
  return OS_RESULT_OK;
}

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
static os_result setup_spi_dma_streams(os_spi_bus *bus,
                                       const uint8_t *tx_buf,
                                       uint8_t *rx_buf,
                                       uint32_t len)
{
  uint32_t tx_max = bus->config.dma.tx_max_step_bytes > 0u ?
                    bus->config.dma.tx_max_step_bytes : UINT32_MAX;
  uint32_t rx_max = bus->config.dma.rx_max_step_bytes > 0u ?
                    bus->config.dma.rx_max_step_bytes : UINT32_MAX;
  uint32_t max_step = tx_max < rx_max ? tx_max : rx_max;
  os_result res;

  bus->xfer_tx_buf = tx_buf;
  bus->xfer_rx_buf = rx_buf;
  bus->xfer_total = len;
  bus->xfer_done = 0u;
  bus->step_len = 0u;
  bus->duplex_tx_map = OS_DMA_MAPPING_NONE;
  bus->dummy_tx_map = OS_DMA_MAPPING_NONE;
  bus->dummy_rx_map = OS_DMA_MAPPING_NONE;
  bus->dummy_tx_bus_addr = 0u;
  bus->dummy_rx_bus_addr = 0u;
  bus->tx_stream_open = false;
  bus->rx_stream_open = false;

  if (rx_buf != NULL)
    {
      if (tx_buf != NULL)
        {
          os_dma_stream tx_probe;
          bool tx_bounces;

          memset(&tx_probe, 0, sizeof(tx_probe));
          res = os_dma_stream_init_tx(&tx_probe,
                                      bus->config.dma.tx_master_id,
                                      tx_buf,
                                      len,
                                      bus->config.dma.tx_align_bytes,
                                      tx_max,
                                      true);
          if (res.code != OS_OK)
            {
              return res;
            }

          tx_bounces = (tx_probe.mid_start > 0u || tx_probe.mid_end < len);
          os_dma_stream_close(&tx_probe);

          if (tx_bounces)
            {
              uint32_t max_tx_blk =
                os_dma_max_bounce_block(bus->config.dma.tx_master_id);
              if (max_tx_blk == 0u)
                {
                  return os_typed_res(OS_DMA_UNREACHABLE, OS_DOMAIN_MEMORY, 0u, 0u);
                }
              if (max_tx_blk < max_step)
                {
                  max_step = max_tx_blk;
                }
            }
        }
      else
        {
          res = os_dma_prepare_fixed_byte(bus->config.dma.tx_master_id,
                                          OS_DMA_DIR_TX,
                                          bus->dma_dummy_tx,
                                          sizeof(bus->dma_dummy_tx),
                                          0xFFu,
                                          bus->config.dma.tx_align_bytes,
                                          &bus->dummy_tx_bus_addr,
                                          &bus->dummy_tx_map);
          if (res.code != OS_OK)
            {
              return res;
            }
        }

      memset(&bus->rx_stream, 0, sizeof(bus->rx_stream));
      res = os_dma_stream_init_rx(&bus->rx_stream,
                                  bus->config.dma.rx_master_id,
                                  rx_buf,
                                  len,
                                  bus->config.dma.rx_align_bytes,
                                  max_step,
                                  true);
      if (res.code != OS_OK)
        {
          cleanup_dma_mappings_quiesced(bus);
          return res;
        }
      bus->rx_stream_open = true;
      return OS_RESULT_OK;
    }

  res = os_dma_prepare_fixed_byte(bus->config.dma.rx_master_id,
                                  OS_DMA_DIR_RX,
                                  bus->dma_dummy_rx,
                                  sizeof(bus->dma_dummy_rx),
                                  0x00u,
                                  bus->config.dma.rx_align_bytes,
                                  &bus->dummy_rx_bus_addr,
                                  &bus->dummy_rx_map);
  if (res.code != OS_OK)
    {
      return res;
    }

  memset(&bus->tx_stream, 0, sizeof(bus->tx_stream));
  res = os_dma_stream_init_tx(&bus->tx_stream,
                              bus->config.dma.tx_master_id,
                              tx_buf,
                              len,
                              bus->config.dma.tx_align_bytes,
                              max_step,
                              true);
  if (res.code != OS_OK)
    {
      cleanup_dma_mappings_quiesced(bus);
      return res;
    }
  bus->tx_stream_open = true;
  return OS_RESULT_OK;
}
#endif

os_result os_spi_transfer_seq(os_spi spi,
                              const os_spi_transfer_desc *segs,
                              uint32_t seg_count,
                              os_deadline deadline)
{
  os_spi_bus *bus = NULL;
  uint16_t slot_idx = 0u;
  spi_sync_priv *priv;
  os_spi_session_slot *slot;
  uint8_t mode;
  uint32_t start_abort_seq;
  bool cs_asserted = false;
  irqstate_t flags;
  os_result res;
  uint32_t s;

  if (up_interrupt_context())
    {
      return spi_res(OS_INVALID_CONTEXT);
    }

  if (segs == NULL || seg_count == 0u)
    {
      return spi_res(OS_INVALID_ARGUMENT);
    }

  for (s = 0u; s < seg_count; s++)
    {
      if (segs[s].len == 0u ||
          (segs[s].tx_buf == NULL && segs[s].rx_buf == NULL))
        {
          return spi_res(OS_INVALID_ARGUMENT);
        }
    }

  OS_TRY(acquire_session_op(spi, &bus, &slot_idx));
  priv = bus_priv(bus);
  slot = &bus->sessions[slot_idx];
  mode = spi_transport_mode(bus);

  if (mode == OS_TRANSPORT_POLL)
    {
      if (bus->hw->ops->xfer_poll == NULL)
        {
          release_session_op(bus, slot_idx);
          return spi_res(OS_UNSUPPORTED);
        }
    }
  else if (mode == OS_TRANSPORT_IRQ)
    {
      if (bus->hw->ops->xfer_irq == NULL || bus->hw->ops->abort == NULL)
        {
          release_session_op(bus, slot_idx);
          return spi_res(OS_UNSUPPORTED);
        }
    }
  else if (mode == OS_TRANSPORT_DMA)
    {
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      if (bus->hw->ops->xfer_dma == NULL || bus->hw->ops->abort == NULL)
        {
          release_session_op(bus, slot_idx);
          return spi_res(OS_UNSUPPORTED);
        }
#else
      release_session_op(bus, slot_idx);
      return spi_res(OS_UNSUPPORTED);
#endif
    }
  else
    {
      release_session_op(bus, slot_idx);
      return spi_res(OS_UNSUPPORTED);
    }

  flags = spin_lock_irqsave(&priv->lock);
  start_abort_seq = slot->abort_seq;
  spin_unlock_irqrestore(&priv->lock, flags);

  /* Per-transaction bus arbitration across all concurrent slave sessions */
  res = acquire_bus_tx(bus, slot_idx, start_abort_seq, deadline);
  if (res.code != OS_OK)
    {
      release_session_op(bus, slot_idx);
      return res;
    }

  if (!bus->has_applied_slave ||
      !same_bus_format(&bus->applied_slave, &slot->slave))
    {
      uint32_t actual_hz = 0u;
      res = bus->hw->ops->configure(bus->hw, &slot->slave, &actual_hz);
      if (res.code != OS_OK)
        {
          release_bus_tx(priv);
          release_session_op(bus, slot_idx);
          return res;
        }
      bus->applied_slave = slot->slave;
      bus->actual_hz = actual_hz;
      bus->has_applied_slave = true;
    }

  for (s = 0u; s < seg_count; s++)
    {
      const os_spi_transfer_desc *seg = &segs[s];
      bool seg_use_poll =
        (mode == OS_TRANSPORT_POLL) ||
        (mode == OS_TRANSPORT_DMA &&
         seg->len <= OS_SPI_POLL_FASTPATH_BYTES &&
         bus->hw->ops->xfer_poll != NULL);
      bool seg_use_dma = (!seg_use_poll && mode == OS_TRANSPORT_DMA);
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      uintptr_t first_tx_addr = 0u;
      uintptr_t first_rx_addr = 0u;
      bool first_tx_inc = false;
      bool first_rx_inc = false;
      uint32_t first_step = 0u;
      bool first_is_last = false;
#endif

      if (!cs_asserted &&
          slot->slave.cs_id != OS_SPI_CS_NONE &&
          bus->hw->ops->set_cs != NULL)
        {
          res = bus->hw->ops->set_cs(bus->hw, slot->slave.cs_id, true);
          if (res.code != OS_OK)
            {
              goto out_unlock;
            }
          cs_asserted = true;
        }

      if (seg_use_poll)
        {
          res = check_cpu_window_access(seg->tx_buf, seg->rx_buf, seg->len);
          if (res.code != OS_OK)
            {
              goto out_unlock;
            }

          flags = spin_lock_irqsave(&priv->lock);
          if (slot->closing || slot->abort_seq != start_abort_seq)
            {
              spin_unlock_irqrestore(&priv->lock, flags);
              res = spi_res(OS_CANCELLED);
              goto out_unlock;
            }
          bus->active_session_idx = slot_idx;
          bus->xfer_status = OS_RESULT_OK;
          bus->xfer_dma_mode = false;
          bus->xfer_launching_step = false;
          bus->xfer_pending_step_done = false;
          bus->poll_abort = false;
          bus->xfer_active = true;
          spin_unlock_irqrestore(&priv->lock, flags);

          res = bus->hw->ops->xfer_poll(bus->hw, seg->tx_buf, seg->rx_buf,
                                        seg->len, deadline, &bus->poll_abort);

          flags = spin_lock_irqsave(&priv->lock);
          bus->xfer_active = false;
          bus->poll_abort = false;
          if (res.code != OS_OK &&
              (slot->closing || slot->abort_seq != start_abort_seq))
            {
              res = spi_res(OS_CANCELLED);
            }
          spin_unlock_irqrestore(&priv->lock, flags);

          if (res.code != OS_OK)
            {
              goto out_unlock;
            }
        }
      else
        {
          if (!seg_use_dma)
            {
              res = check_cpu_window_access(seg->tx_buf, seg->rx_buf, seg->len);
              if (res.code != OS_OK)
                {
                  goto out_unlock;
                }
            }

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
          if (seg_use_dma)
            {
              res = setup_spi_dma_streams(bus, seg->tx_buf, seg->rx_buf, seg->len);
              if (res.code != OS_OK)
                {
                  goto out_unlock;
                }

              res = prepare_next_dma_step_locked(bus,
                                                 &first_tx_addr, &first_tx_inc,
                                                 &first_rx_addr, &first_rx_inc,
                                                 &first_step, &first_is_last);
              if (res.code != OS_OK)
                {
                  cleanup_dma_mappings_quiesced(bus);
                  goto out_unlock;
                }
            }
#endif

          os_typed_sem_drain(&priv->xfer_done_sem);
          flags = spin_lock_irqsave(&priv->lock);
          if (slot->closing || slot->abort_seq != start_abort_seq)
            {
              spin_unlock_irqrestore(&priv->lock, flags);
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
              if (seg_use_dma)
                {
                  cleanup_dma_mappings_quiesced(bus);
                }
#endif
              res = spi_res(OS_CANCELLED);
              goto out_unlock;
            }
          bus->active_session_idx = slot_idx;
          bus->xfer_status = OS_RESULT_OK;
          bus->xfer_dma_mode = seg_use_dma;
          bus->xfer_launching_step = seg_use_dma;
          bus->xfer_pending_step_done = false;
          bus->xfer_pending_status = OS_RESULT_OK;
          bus->xfer_active = true;
          spin_unlock_irqrestore(&priv->lock, flags);

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
          if (seg_use_dma)
            {
              bool pending_done = false;
              os_result pending_status = OS_RESULT_OK;

              res = bus->hw->ops->xfer_dma(bus->hw,
                                           first_tx_addr, first_tx_inc,
                                           first_rx_addr, first_rx_inc,
                                           first_step, first_is_last);

              flags = spin_lock_irqsave(&priv->lock);
              bus->xfer_launching_step = false;
              if (res.code == OS_OK && bus->xfer_pending_step_done)
                {
                  pending_done = true;
                  pending_status = bus->xfer_pending_status;
                  bus->xfer_pending_step_done = false;
                }
              spin_unlock_irqrestore(&priv->lock, flags);

              if (pending_done)
                {
                  advance_dma_xfer_steps(bus, pending_status);
                }
            }
          else
#endif
            {
              res = bus->hw->ops->xfer_irq(bus->hw, seg->tx_buf,
                                           seg->rx_buf, seg->len);
            }

          if (res.code != OS_OK)
            {
              flags = spin_lock_irqsave(&priv->lock);
              bus->xfer_active = false;
              bus->xfer_launching_step = false;
              bus->xfer_pending_step_done = false;
              spin_unlock_irqrestore(&priv->lock, flags);
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
              if (seg_use_dma)
                {
                  cleanup_dma_mappings_quiesced(bus);
                }
#endif
              goto out_unlock;
            }

          for (;;)
            {
              bool finished;
              bool cancelled;
              os_result xfer_rc;

              flags = spin_lock_irqsave(&priv->lock);
              finished = !bus->xfer_active;
              xfer_rc = bus->xfer_status;
              cancelled = slot->closing || (slot->abort_seq != start_abort_seq);
              if (!finished && cancelled)
                {
                  bus->xfer_active = false;
                }
              spin_unlock_irqrestore(&priv->lock, flags);

              if (finished)
                {
                  res = xfer_rc;
                  break;
                }

              if (cancelled)
                {
                  bus->hw->ops->abort(bus->hw);
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
                  if (seg_use_dma)
                    {
                      cleanup_dma_mappings_quiesced(bus);
                    }
#endif
                  res = spi_res(OS_CANCELLED);
                  goto out_unlock;
                }

              res = os_typed_sem_wait_deadline(&priv->xfer_done_sem,
                                               deadline,
                                               OS_DOMAIN_SPI);
              if (res.code == OS_TIMEOUT)
                {
                  bool still_active;
                  flags = spin_lock_irqsave(&priv->lock);
                  still_active = bus->xfer_active;
                  xfer_rc = bus->xfer_status;
                  if (still_active)
                    {
                      bus->xfer_active = false;
                    }
                  spin_unlock_irqrestore(&priv->lock, flags);

                  if (!still_active)
                    {
                      res = xfer_rc;
                      break;
                    }

                  bus->hw->ops->abort(bus->hw);
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
                  if (seg_use_dma)
                    {
                      cleanup_dma_mappings_quiesced(bus);
                    }
#endif
                  res = spi_res(OS_TIMEOUT);
                  goto out_unlock;
                }
              else if (res.code != OS_OK)
                {
                  flags = spin_lock_irqsave(&priv->lock);
                  bus->xfer_active = false;
                  spin_unlock_irqrestore(&priv->lock, flags);
                  bus->hw->ops->abort(bus->hw);
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
                  if (seg_use_dma)
                    {
                      cleanup_dma_mappings_quiesced(bus);
                    }
#endif
                  goto out_unlock;
                }
            }

          if (res.code != OS_OK)
            {
              goto out_unlock;
            }
        }

      if (cs_asserted &&
          (!seg->keep_cs_active || s + 1u == seg_count) &&
          slot->slave.cs_id != OS_SPI_CS_NONE &&
          bus->hw->ops->set_cs != NULL)
        {
          (void)bus->hw->ops->set_cs(bus->hw, slot->slave.cs_id, false);
          cs_asserted = false;
        }
    }

out_unlock:
  if (cs_asserted &&
      slot->slave.cs_id != OS_SPI_CS_NONE &&
      bus->hw->ops->set_cs != NULL)
    {
      (void)bus->hw->ops->set_cs(bus->hw, slot->slave.cs_id, false);
    }

  release_bus_tx(priv);
  release_session_op(bus, slot_idx);
  return res;
}

os_result os_spi_transfer(os_spi spi,
                          const uint8_t *tx_buf,
                          uint8_t *rx_buf,
                          uint32_t len,
                          os_deadline deadline)
{
  os_spi_transfer_desc seg =
  {
    .tx_buf = tx_buf,
    .rx_buf = rx_buf,
    .len = len,
    .keep_cs_active = false
  };
  return os_spi_transfer_seq(spi, &seg, 1u, deadline);
}

os_result os_spi_send(os_spi spi,
                      const uint8_t *tx_buf,
                      uint32_t len,
                      os_deadline deadline)
{
  if (tx_buf == NULL)
    {
      return spi_res(OS_INVALID_ARGUMENT);
    }
  return os_spi_transfer(spi, tx_buf, NULL, len, deadline);
}

os_result os_spi_recv(os_spi spi,
                      uint8_t *rx_buf,
                      uint32_t len,
                      os_deadline deadline)
{
  if (rx_buf == NULL)
    {
      return spi_res(OS_INVALID_ARGUMENT);
    }
  return os_spi_transfer(spi, NULL, rx_buf, len, deadline);
}
