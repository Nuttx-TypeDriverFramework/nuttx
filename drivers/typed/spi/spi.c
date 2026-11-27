#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include "drivers/typed/core/internal.h"

#include <nuttx/typed/backend/spi.h>
#include <nuttx/typed/backend/spi_storage.h>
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

static inline os_result spi_res(uint32_t code)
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
      /* Drain the in-flight post from the poster before destroying stack sem */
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
  spi_sync_priv *priv;
  irqstate_t flags;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_SPI || hw == NULL || hw->ops == NULL ||
      hw->ops->configure == NULL || hw->ops->transfer_start == NULL ||
      hw->ops->transfer_stop == NULL || hw->ops->shutdown == NULL)
    {
      return NULL;
    }

  fcfg = (const os_spi_family_config_t *)(uintptr_t)dev->family_config;
  if (fcfg->max_hz == 0u)
    {
      return NULL;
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

      res = os_device_irq_enable(bus_dev);
      if (res.code != OS_OK)
        {
          (void)bus->hw->ops->shutdown(bus->hw);
          os_device_dma_release(bus_dev);
          os_device_clock_disable(bus_dev);
          (void)nxsem_post(&priv->lifecycle_sem);
          return res;
        }

      os_typed_sem_drain(&priv->xfer_done_sem);

      flags = spin_lock_irqsave(&priv->lock);
      priv->wait_head = NULL;
      priv->bus_locked = false;
      bus->applied_slave = norm_slave;
      bus->actual_hz = actual_hz;
      bus->has_applied_slave = true;
      bus->xfer_active = false;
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
      os_device_irq_disable(bus->dev);
      os_device_dma_release(bus->dev);
      os_device_clock_disable(bus->dev);
    }

  (void)nxsem_post(&priv->lifecycle_sem);
  return OS_RESULT_OK;
}

os_result os_spi_transfer_seq(os_spi spi,
                              const os_spi_transfer_desc *segs,
                              uint32_t seg_count,
                              os_deadline deadline)
{
  os_spi_bus *bus = NULL;
  uint16_t slot_idx = 0u;
  spi_sync_priv *priv;
  os_spi_session_slot *slot;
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

      os_typed_sem_drain(&priv->xfer_done_sem);
      flags = spin_lock_irqsave(&priv->lock);
      if (slot->closing || slot->abort_seq != start_abort_seq)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          res = spi_res(OS_CANCELLED);
          goto out_unlock;
        }
      bus->active_session_idx = slot_idx;
      bus->xfer_status = OS_RESULT_OK;
      bus->xfer_active = true;
      spin_unlock_irqrestore(&priv->lock, flags);

      res = bus->hw->ops->transfer_start(bus->hw, seg->tx_buf,
                                         seg->rx_buf, seg->len);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&priv->lock);
          bus->xfer_active = false;
          spin_unlock_irqrestore(&priv->lock, flags);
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
          spin_unlock_irqrestore(&priv->lock, flags);

          if (finished)
            {
              res = xfer_rc;
              break;
            }

          if (cancelled)
            {
              bus->hw->ops->transfer_stop(bus->hw);
              flags = spin_lock_irqsave(&priv->lock);
              bus->xfer_active = false;
              spin_unlock_irqrestore(&priv->lock, flags);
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
              spin_unlock_irqrestore(&priv->lock, flags);

              if (!still_active)
                {
                  res = xfer_rc;
                  break;
                }

              bus->hw->ops->transfer_stop(bus->hw);
              flags = spin_lock_irqsave(&priv->lock);
              bus->xfer_active = false;
              spin_unlock_irqrestore(&priv->lock, flags);
              res = spi_res(OS_TIMEOUT);
              goto out_unlock;
            }
          else if (res.code != OS_OK)
            {
              bus->hw->ops->transfer_stop(bus->hw);
              flags = spin_lock_irqsave(&priv->lock);
              bus->xfer_active = false;
              spin_unlock_irqrestore(&priv->lock, flags);
              goto out_unlock;
            }
        }

      if (res.code != OS_OK)
        {
          goto out_unlock;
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
