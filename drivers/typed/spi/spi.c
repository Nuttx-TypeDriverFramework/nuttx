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

typedef struct spi_close_waiter
{
  sem_t sem;
  bool poster_claiming;
} spi_close_waiter;

struct os_spi_slave_session
{
  struct os_spi_slave_session *next;
  os_spi_slave_config slave;
  spi_close_waiter *close_waiter;
  uint32_t active_ops;
  uint32_t abort_seq;
  uint16_t session_id;
  uint16_t generation;
  bool open;
  bool closing;
};

typedef struct spi_bus_waiter
{
  struct spi_bus_waiter *next;
  struct spi_bus_waiter *wake_next;
  sem_t sem;
  os_spi_slave_session *session;
  bool granted;
  bool poster_claiming;
} spi_bus_waiter;

typedef struct spi_sync_priv
{
  spinlock_t lock;
  os_typed_pi_lock lifecycle_lock;
  sem_t xfer_done_sem;
  os_typed_reg_node reg_node;
  spi_bus_waiter *wait_head;
  bool bus_locked;
} spi_sync_priv;

_Static_assert(sizeof(os_spi) == 4u,
               "os_spi handle must be 4 bytes");
_Static_assert(sizeof(spi_sync_priv) <=
               sizeof(((struct os_spi_bus *)0)->sync_storage),
               "os_spi_bus.sync_storage too small for spi_sync_priv");
_Static_assert(_Alignof(spi_sync_priv) <= _Alignof(uint64_t),
               "os_spi_bus.sync_storage alignment mismatch");

static os_typed_registry g_spi_registry = OS_TYPED_REGISTRY_INIT;
static uint16_t g_spi_next_session_id;
static uint16_t g_spi_next_session_gen;

static inline os_spi_slave_session *spi_session_zalloc(void)
{
  return (os_spi_slave_session *)os_typed_zalloc(sizeof(os_spi_slave_session));
}

static inline void spi_session_free(os_spi_slave_session *s)
{
  os_typed_free(s);
}

static inline os_result spi_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_SPI, 0u, 0u);
}

static inline spi_sync_priv *bus_priv(os_spi_bus *bus)
{
  return (spi_sync_priv *)(uintptr_t)bus->sync_storage;
}

static inline os_spi_bus *bus_from_reg_node(os_typed_reg_node *node)
{
  spi_sync_priv *priv = OS_CONTAINER_OF(node, spi_sync_priv, reg_node);
  return (os_spi_bus *)((uintptr_t)priv -
                        offsetof(struct os_spi_bus, sync_storage));
}

static os_spi_slave_session *find_session_locked(uint16_t session_id,
                                                 uint16_t gen,
                                                 os_spi_bus **out_bus)
{
  os_typed_reg_node *node = g_spi_registry.head;

  while (node != NULL)
    {
      os_spi_bus *bus = bus_from_reg_node(node);
      if (bus->initialized)
        {
          os_spi_slave_session *s = bus->sessions_head;
          while (s != NULL)
            {
              if (s->session_id == session_id && s->generation == gen)
                {
                  if (out_bus != NULL)
                    {
                      *out_bus = bus;
                    }
                  return s;
                }
              s = s->next;
            }
        }
      node = node->next;
    }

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

static inline uint8_t spi_transport_mode(const os_spi_bus *bus)
{
  return bus->config.dma.tx_mode;
}

static inline bool spi_needs_irq(const os_spi_bus *bus)
{
  return bus->config.dma.tx_mode != OS_TRANSPORT_POLL;
}

static os_result check_spi_cpu_access(const uint8_t *tx_buf,
                                      const uint8_t *rx_buf,
                                      uint32_t len)
{
  os_result res;

  if (tx_buf != NULL)
    {
      res = os_dma_check_cpu_access((uintptr_t)tx_buf, (size_t)len,
                                    OS_MEMORY_ACCESS_READ);
      if (res.code != OS_OK)
        {
          return res;
        }
    }

  if (rx_buf != NULL)
    {
      res = os_dma_check_cpu_access((uintptr_t)rx_buf, (size_t)len,
                                    OS_MEMORY_ACCESS_WRITE);
      if (res.code != OS_OK)
        {
          return res;
        }
    }

  return OS_RESULT_OK;
}

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
static void cleanup_dma_mappings_quiesced(os_spi_bus *bus)
{
  if (os_dma_mapping_is_active(&bus->duplex_tx_map))
    {
      (void)os_dma_mapping_release(&bus->duplex_tx_map);
    }
  if (os_dma_mapping_is_active(&bus->dummy_tx_map))
    {
      (void)os_dma_mapping_release(&bus->dummy_tx_map);
    }
  if (os_dma_mapping_is_active(&bus->dummy_rx_map))
    {
      (void)os_dma_mapping_release(&bus->dummy_rx_map);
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

static os_result prepare_next_dma_step(os_spi_bus *bus,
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
          res = os_dma_mapping_get_info(&bus->duplex_tx_map, &bus->tx_seg);
          if (res.code != OS_OK)
            {
              (void)os_dma_mapping_release(&bus->duplex_tx_map);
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

static os_result complete_current_dma_step(os_spi_bus *bus)
{
  uint32_t step = bus->step_len;
  os_result first_err = OS_RESULT_OK;
  os_result res;

  if (os_dma_mapping_is_active(&bus->duplex_tx_map))
    {
      res = os_dma_mapping_complete(&bus->duplex_tx_map, step, true);
      if (res.code != OS_OK && first_err.code == OS_OK)
        {
          first_err = res;
        }
      res = os_dma_mapping_release(&bus->duplex_tx_map);
      if (res.code != OS_OK && first_err.code == OS_OK)
        {
          first_err = res;
        }
    }

  if (bus->rx_stream_open)
    {
      res = os_dma_stream_complete_step(&bus->rx_stream, step, true);
      if (res.code != OS_OK && first_err.code == OS_OK)
        {
          first_err = res;
        }
    }
  else if (bus->tx_stream_open)
    {
      res = os_dma_stream_complete_step(&bus->tx_stream, step, true);
      if (res.code != OS_OK && first_err.code == OS_OK)
        {
          first_err = res;
        }
    }

  if (first_err.code != OS_OK)
    {
      return first_err;
    }

  bus->xfer_done += step;
  bus->step_len = 0u;
  return OS_RESULT_OK;
}
#endif

static os_result acquire_session_op(os_spi h,
                                    os_spi_bus **out_bus,
                                    os_spi_slave_session **out_session)
{
  uint16_t session_id;
  uint16_t gen;
  os_spi_bus *bus = NULL;
  spi_sync_priv *priv;
  os_spi_slave_session *session;
  irqstate_t list_flags;
  irqstate_t flags;

  if (!os_handle_unpack(h.v, &session_id, &gen))
    {
      return spi_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_spi_registry.lock);
  session = find_session_locked(session_id, gen, &bus);
  if (session == NULL || bus == NULL || !bus->initialized)
    {
      spin_unlock_irqrestore(&g_spi_registry.lock, list_flags);
      return spi_res(OS_NOT_FOUND);
    }

  priv = bus_priv(bus);
  flags = spin_lock_irqsave(&priv->lock);
  if (!session->open || session->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_spi_registry.lock, list_flags);
      return spi_res(OS_NOT_FOUND);
    }

  session->active_ops++;
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_spi_registry.lock, list_flags);

  *out_bus = bus;
  *out_session = session;
  return OS_RESULT_OK;
}

static void release_session_op(os_spi_bus *bus,
                               os_spi_slave_session *session)
{
  spi_sync_priv *priv = bus_priv(bus);
  spi_close_waiter *wake_cw = NULL;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  if (session->active_ops > 0u)
    {
      session->active_ops--;
    }
  if (session->closing && session->active_ops == 0u &&
      session->close_waiter != NULL)
    {
      wake_cw = session->close_waiter;
      session->close_waiter = NULL;
      wake_cw->poster_claiming = true;
    }

  spin_unlock_irqrestore(&priv->lock, flags);

  if (wake_cw != NULL)
    {
      (void)nxsem_post(&wake_cw->sem);
    }
}

static spi_bus_waiter *detach_session_bus_waiters_locked(
    spi_sync_priv *priv,
    const os_spi_slave_session *session)
{
  spi_bus_waiter **pp = &priv->wait_head;
  spi_bus_waiter *wake_head = NULL;
  spi_bus_waiter **wake_tail = &wake_head;

  while (*pp != NULL)
    {
      spi_bus_waiter *cur = *pp;
      if (cur->session == session)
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
                                os_spi_slave_session *session,
                                uint32_t start_abort_seq,
                                os_deadline deadline)
{
  spi_sync_priv *priv = bus_priv(bus);
  spi_bus_waiter w;
  spi_bus_waiter **tail;
  os_result wres;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  if (session->closing || session->abort_seq != start_abort_seq)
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
  (void)nxsem_set_protocol(&w.sem, SEM_PRIO_NONE);
  w.session = session;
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
      cancelled = session->closing || (session->abort_seq != start_abort_seq);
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
  os_typed_reg_node *cur = os_typed_reg_reset(&g_spi_registry);
  irqstate_t flags = spin_lock_irqsave(&g_spi_registry.lock);

  g_spi_next_session_id = 0u;
  g_spi_next_session_gen = 0u;
  spin_unlock_irqrestore(&g_spi_registry.lock, flags);

  while (cur != NULL)
    {
      os_typed_reg_node *next = cur->next;
      os_spi_bus *bus = bus_from_reg_node(cur);
      spi_sync_priv *priv = bus_priv(bus);

      cur->next = NULL;
      cur->slot = 0u;

      if (bus->initialized)
        {
          bool was_open;
          bool was_xfer;
          irqstate_t bflags;
          os_spi_slave_session *s;

          bflags = spin_lock_irqsave(&priv->lock);
          was_open = (bus->open_count > 0u);
          was_xfer = bus->xfer_active;
          bus->xfer_active = false;
          bus->xfer_dma_mode = false;
          bus->xfer_launching_step = false;
          bus->xfer_pending_step_done = false;
          bus->poll_abort = true;
          bus->has_applied_slave = false;
          bus->open_count = 0u;
          s = bus->sessions_head;
          bus->sessions_head = NULL;
          bus->active_session = NULL;
          spin_unlock_irqrestore(&priv->lock, bflags);

          if (was_open)
            {
              if (bus->hw != NULL && bus->hw->ops != NULL)
                {
                  if (was_xfer && bus->hw->ops->abort != NULL)
                    {
                      bus->hw->ops->abort(bus->hw);
                    }
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
                  cleanup_dma_mappings_quiesced(bus);
#endif
                  if (bus->hw->ops->shutdown != NULL)
                    {
                      (void)bus->hw->ops->shutdown(bus->hw);
                    }
                }
              if (bus->dev != NULL)
                {
                  if (spi_needs_irq(bus))
                    {
                      os_device_irq_disable(bus->dev);
                    }
                  os_device_dma_release(bus->dev);
                  os_device_clock_disable(bus->dev);
                }
            }

          while (s != NULL)
            {
              os_spi_slave_session *s_next = s->next;
              spi_session_free(s);
              s = s_next;
            }
          os_typed_pi_lock_destroy(&priv->lifecycle_lock);
          (void)nxsem_destroy(&priv->xfer_done_sem);
          priv->wait_head = NULL;
          priv->bus_locked = false;
          bus->initialized = false;
          bus->registered = false;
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
  bool newly_initialized = false;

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
      spin_lock_init(&priv->lock);
      if (os_typed_pi_lock_init(&priv->lifecycle_lock).code != OS_OK)
        {
          return NULL;
        }
      if (nxsem_init(&priv->xfer_done_sem, 0, 0) != 0)
        {
          os_typed_pi_lock_destroy(&priv->lifecycle_lock);
          return NULL;
        }
      (void)nxsem_set_protocol(&priv->xfer_done_sem, SEM_PRIO_NONE);
      priv->wait_head = NULL;
      priv->bus_locked = false;
      bus->sessions_head = NULL;
      bus->active_session = NULL;
      bus->initialized = true;
      newly_initialized = true;
    }

  bus->dev = dev;
  bus->hw = hw;
  bus->config = *fcfg;

  if (!bus->registered)
    {
      if (os_typed_reg_add(&g_spi_registry, &priv->reg_node).code != OS_OK)
        {
          if (newly_initialized)
            {
              (void)nxsem_destroy(&priv->xfer_done_sem);
              os_typed_pi_lock_destroy(&priv->lifecycle_lock);
              bus->initialized = false;
            }
          return NULL;
        }
      bus->registered = true;
    }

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
          if (!bus->xfer_pending_step_done)
            {
              bus->xfer_pending_step_done = true;
              bus->xfer_pending_status = status;
              wake = true;
            }
        }
      else
#endif
        {
          bus->xfer_status = status;
          bus->xfer_active = false;
          wake = true;
        }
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
  os_spi_slave_session *session;
  os_spi_slave_session *cur;
  uint16_t session_id;
  uint16_t gen;
  bool first_open = false;
  irqstate_t list_flags;
  irqstate_t flags;
  os_result res;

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
  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                 OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_SPI);
  if (res.code != OS_OK)
    {
      return res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  cur = bus->sessions_head;
  while (cur != NULL)
    {
      if ((cur->open || cur->closing) &&
          norm_slave.cs_id != OS_SPI_CS_NONE &&
          cur->slave.cs_id == norm_slave.cs_id)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return spi_res(OS_BUSY);
        }
      cur = cur->next;
    }

  if (bus->config.max_sessions > 0u &&
      bus->open_count >= bus->config.max_sessions)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return spi_res(OS_NO_MEMORY);
    }

  first_open = (bus->open_count == 0u);
  spin_unlock_irqrestore(&priv->lock, flags);

  session = spi_session_zalloc();
  if (session == NULL)
    {
      os_typed_pi_lock_release(&priv->lifecycle_lock);
      return spi_res(OS_NO_MEMORY);
    }

  if (first_open)
    {
      uint32_t actual_hz = 0u;

      res = os_device_clock_enable(bus_dev);
      if (res.code != OS_OK)
        {
          spi_session_free(session);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return res;
        }

      res = os_device_dma_reserve(bus_dev);
      if (res.code != OS_OK)
        {
          os_device_clock_disable(bus_dev);
          spi_session_free(session);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
          return res;
        }

      res = bus->hw->ops->configure(bus->hw, &norm_slave, &actual_hz);
      if (res.code != OS_OK)
        {
          os_device_dma_release(bus_dev);
          os_device_clock_disable(bus_dev);
          spi_session_free(session);
          os_typed_pi_lock_release(&priv->lifecycle_lock);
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
              spi_session_free(session);
              os_typed_pi_lock_release(&priv->lifecycle_lock);
              return res;
            }
        }

      os_typed_sem_drain(&priv->xfer_done_sem);

      flags = spin_lock_irqsave(&priv->lock);
      priv->wait_head = NULL;
      priv->bus_locked = false;
      bus->applied_slave = norm_slave;
      bus->actual_hz = actual_hz;
      bus->tx_bytes = 0u;
      bus->rx_bytes = 0u;
      bus->transfers = 0u;
      bus->error_count = 0u;
      bus->has_applied_slave = true;
      bus->active_session = NULL;
      bus->xfer_active = false;
      bus->xfer_dma_mode = false;
      bus->poll_abort = false;
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  list_flags = spin_lock_irqsave(&g_spi_registry.lock);
  flags = spin_lock_irqsave(&priv->lock);
  do
    {
      session_id = g_spi_next_session_id++;
      g_spi_next_session_gen = os_handle_next_gen(g_spi_next_session_gen);
      gen = g_spi_next_session_gen;
    }
  while (find_session_locked(session_id, gen, NULL) != NULL);

  session->session_id = session_id;
  session->generation = gen;
  session->slave = norm_slave;
  session->close_waiter = NULL;
  session->active_ops = 0u;
  session->abort_seq = 0u;
  session->closing = false;
  session->open = true;
  session->next = bus->sessions_head;
  bus->sessions_head = session;
  bus->open_count++;
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_spi_registry.lock, list_flags);

  os_typed_pi_lock_release(&priv->lifecycle_lock);
  out->v = os_handle_pack(session_id, gen);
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
  uint16_t session_id;
  uint16_t gen;
  os_spi_bus *bus = NULL;
  spi_sync_priv *priv;
  os_spi_slave_session *session;
  spi_bus_waiter *wake_waiters;
  bool wake_xfer = false;
  irqstate_t list_flags;
  irqstate_t flags;

  if (!os_handle_unpack(spi.v, &session_id, &gen))
    {
      return spi_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_spi_registry.lock);
  session = find_session_locked(session_id, gen, &bus);
  if (session == NULL || bus == NULL || !bus->initialized)
    {
      spin_unlock_irqrestore(&g_spi_registry.lock, list_flags);
      return spi_res(OS_NOT_FOUND);
    }

  priv = bus_priv(bus);
  flags = spin_lock_irqsave(&priv->lock);
  if (!session->open || session->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_spi_registry.lock, list_flags);
      return spi_res(OS_NOT_FOUND);
    }

  session->abort_seq++;
  wake_waiters = detach_session_bus_waiters_locked(priv, session);
  if (bus->xfer_active && bus->active_session == session)
    {
      bus->poll_abort = true;
      wake_xfer = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_spi_registry.lock, list_flags);

  post_detached_bus_waiters(wake_waiters);
  if (wake_xfer)
    {
      (void)nxsem_post(&priv->xfer_done_sem);
    }

  return OS_RESULT_OK;
}

os_result os_spi_close(os_spi spi, os_deadline deadline)
{
  uint16_t session_id;
  uint16_t gen;
  os_spi_bus *bus = NULL;
  spi_sync_priv *priv;
  os_spi_slave_session *session;
  os_spi_slave_session **pp;
  spi_bus_waiter *wake_waiters;
  spi_close_waiter cw;
  bool cw_armed = false;
  bool wake_xfer = false;
  bool need_wait = false;
  bool last_close = false;
  irqstate_t list_flags;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return spi_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(spi.v, &session_id, &gen))
    {
      return spi_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_spi_registry.lock);
  session = find_session_locked(session_id, gen, &bus);
  if (session == NULL || bus == NULL || !bus->initialized)
    {
      spin_unlock_irqrestore(&g_spi_registry.lock, list_flags);
      return spi_res(OS_NOT_FOUND);
    }

  priv = bus_priv(bus);
  flags = spin_lock_irqsave(&priv->lock);
  if (!session->open || session->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_spi_registry.lock, list_flags);
      return spi_res(OS_NOT_FOUND);
    }

  session->closing = true;
  session->abort_seq++;
  wake_waiters = detach_session_bus_waiters_locked(priv, session);
  if (bus->xfer_active && bus->active_session == session)
    {
      bus->poll_abort = true;
      wake_xfer = true;
    }
  need_wait = (session->active_ops > 0u);
  if (need_wait)
    {
      memset(&cw, 0, sizeof(cw));
      (void)nxsem_init(&cw.sem, 0, 0);
      (void)nxsem_set_protocol(&cw.sem, SEM_PRIO_NONE);
      session->close_waiter = &cw;
      cw_armed = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_spi_registry.lock, list_flags);

  post_detached_bus_waiters(wake_waiters);
  if (wake_xfer)
    {
      (void)nxsem_post(&priv->xfer_done_sem);
    }

  if (cw_armed)
    {
      for (;;)
        {
          os_result wres = os_typed_sem_wait_deadline(&cw.sem,
                                                      deadline,
                                                      OS_DOMAIN_SPI);
          bool claimed;

          flags = spin_lock_irqsave(&priv->lock);
          claimed = cw.poster_claiming;
          if (!claimed)
            {
              need_wait = (session->active_ops > 0u);
              if (need_wait && wres.code == OS_OK)
                {
                  spin_unlock_irqrestore(&priv->lock, flags);
                  continue;
                }
              if (session->close_waiter == &cw)
                {
                  session->close_waiter = NULL;
                }
              if (need_wait)
                {
                  session->closing = false;
                }
              spin_unlock_irqrestore(&priv->lock, flags);
              (void)nxsem_destroy(&cw.sem);
              if (need_wait)
                {
                  return spi_res(wres.code != OS_OK ? wres.code : OS_TIMEOUT);
                }
              break;
            }
          spin_unlock_irqrestore(&priv->lock, flags);

          if (wres.code != OS_OK)
            {
              (void)os_typed_sem_wait_deadline(&cw.sem,
                                               OS_DEADLINE_INFINITE,
                                               OS_DOMAIN_SPI);
            }
          (void)nxsem_destroy(&cw.sem);
          break;
        }
    }

  res = os_typed_pi_lock_acquire(&priv->lifecycle_lock,
                                 deadline,
                                 OS_DOMAIN_SPI);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      session->closing = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      return spi_res(res.code);
    }

  list_flags = spin_lock_irqsave(&g_spi_registry.lock);
  flags = spin_lock_irqsave(&priv->lock);
  pp = &bus->sessions_head;
  while (*pp != NULL)
    {
      if (*pp == session)
        {
          *pp = session->next;
          session->next = NULL;
          break;
        }
      pp = &(*pp)->next;
    }
  session->open = false;
  session->closing = false;
  if (bus->active_session == session)
    {
      bus->active_session = NULL;
    }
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
  spin_unlock_irqrestore(&g_spi_registry.lock, list_flags);

  spi_session_free(session);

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

  os_typed_pi_lock_release(&priv->lifecycle_lock);
  return OS_RESULT_OK;
}

os_result os_spi_get_info(os_spi spi, os_spi_info *out)
{
  os_spi_bus *bus = NULL;
  os_spi_slave_session *session = NULL;

  if (out == NULL)
    {
      return spi_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(spi, &bus, &session));

  out->bus_max_hz = bus->config.max_hz;
  out->max_hz = session->slave.max_hz;
  out->cs_id = session->slave.cs_id;
  out->mode = session->slave.mode;
  out->bits_per_word = session->slave.bits_per_word;
  out->lsb_first = session->slave.lsb_first;

  release_session_op(bus, session);
  return OS_RESULT_OK;
}

os_result os_spi_get_state(os_spi spi, os_spi_state *out)
{
  os_spi_bus *bus = NULL;
  os_spi_slave_session *session = NULL;
  spi_sync_priv *priv;
  irqstate_t flags;

  if (out == NULL)
    {
      return spi_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(spi, &bus, &session));
  priv = bus_priv(bus);

  flags = spin_lock_irqsave(&priv->lock);
  out->tx_bytes = bus->tx_bytes;
  out->rx_bytes = bus->rx_bytes;
  out->transfers = bus->transfers;
  out->error_count = bus->error_count;
  out->actual_hz = bus->actual_hz;
  out->active_sessions = bus->open_count;
  out->busy = bus->xfer_active || priv->bus_locked;
  out->open = session->open && !session->closing;
  spin_unlock_irqrestore(&priv->lock, flags);

  release_session_op(bus, session);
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
          os_dma_stream probe;
          uint32_t rx_head = 0u;
          uint16_t tx_align = bus->config.dma.tx_align_bytes > 1u ?
                              bus->config.dma.tx_align_bytes : 1u;
          bool tx_bounces;

          memset(&probe, 0, sizeof(probe));
          res = os_dma_stream_init_rx(&probe,
                                      bus->config.dma.rx_master_id,
                                      rx_buf,
                                      len,
                                      bus->config.dma.rx_align_bytes,
                                      max_step,
                                      true);
          if (res.code != OS_OK)
            {
              return res;
            }
          rx_head = probe.mid_start;
          os_dma_stream_close(&probe);

          memset(&probe, 0, sizeof(probe));
          res = os_dma_stream_init_tx(&probe,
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

          tx_bounces = (probe.mid_start > 0u || probe.mid_end < len);
          os_dma_stream_close(&probe);

          if (tx_bounces || (tx_align > 1u && (rx_head % tx_align) != 0u))
            {
              uint32_t max_tx_blk =
                os_dma_max_bounce_block(bus->config.dma.tx_master_id);
              uint32_t tx_cap;
              if (max_tx_blk == 0u)
                {
                  return os_typed_res(OS_DMA_UNREACHABLE, OS_DOMAIN_MEMORY, 0u, 0u);
                }
              tx_cap = (max_tx_blk / tx_align) * tx_align;
              if (tx_cap == 0u)
                {
                  return os_typed_res(OS_NO_MEMORY, OS_DOMAIN_MEMORY, 0u, 0u);
                }
              if (tx_cap < max_step)
                {
                  max_step = tx_cap;
                }
            }
          else if (tx_align > 1u && len > max_step &&
                   (max_step % tx_align) != 0u)
            {
              if (max_step >= tx_align)
                {
                  max_step = (max_step / tx_align) * tx_align;
                }
              else
                {
                  uint32_t max_tx_blk =
                    os_dma_max_bounce_block(bus->config.dma.tx_master_id);
                  uint32_t tx_cap;
                  if (max_tx_blk == 0u)
                    {
                      return os_typed_res(OS_DMA_UNREACHABLE, OS_DOMAIN_MEMORY,
                                          0u, 0u);
                    }
                  tx_cap = (max_tx_blk / tx_align) * tx_align;
                  if (tx_cap == 0u)
                    {
                      return os_typed_res(OS_NO_MEMORY, OS_DOMAIN_MEMORY,
                                          0u, 0u);
                    }
                  if (tx_cap < max_step)
                    {
                      max_step = tx_cap;
                    }
                }
            }
        }
      else
        {
          res = os_dma_prepare_fixed_byte(bus->config.dma.tx_master_id,
                                          OS_DMA_DIR_TX,
                                          NULL,
                                          0u,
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
                                  NULL,
                                  0u,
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
  os_spi_slave_session *session = NULL;
  spi_sync_priv *priv;
  uint8_t mode;
  uint32_t start_abort_seq;
  uint64_t seq_tx_bytes = 0u;
  uint64_t seq_rx_bytes = 0u;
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

  OS_TRY(acquire_session_op(spi, &bus, &session));
  priv = bus_priv(bus);
  mode = spi_transport_mode(bus);

  if (mode == OS_TRANSPORT_POLL)
    {
      if (bus->hw->ops->xfer_poll == NULL)
        {
          release_session_op(bus, session);
          return spi_res(OS_UNSUPPORTED);
        }
    }
  else if (mode == OS_TRANSPORT_IRQ)
    {
      if (bus->hw->ops->xfer_irq == NULL || bus->hw->ops->abort == NULL)
        {
          release_session_op(bus, session);
          return spi_res(OS_UNSUPPORTED);
        }
    }
  else if (mode == OS_TRANSPORT_DMA)
    {
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      if (bus->hw->ops->xfer_dma == NULL || bus->hw->ops->abort == NULL)
        {
          release_session_op(bus, session);
          return spi_res(OS_UNSUPPORTED);
        }
#else
      release_session_op(bus, session);
      return spi_res(OS_UNSUPPORTED);
#endif
    }
  else
    {
      release_session_op(bus, session);
      return spi_res(OS_UNSUPPORTED);
    }

  flags = spin_lock_irqsave(&priv->lock);
  start_abort_seq = session->abort_seq;
  spin_unlock_irqrestore(&priv->lock, flags);

  /* Per-transaction bus arbitration across all concurrent slave sessions */
  res = acquire_bus_tx(bus, session, start_abort_seq, deadline);
  if (res.code != OS_OK)
    {
      if (res.code != OS_CANCELLED)
        {
          flags = spin_lock_irqsave(&priv->lock);
          bus->error_count = os_typed_sat_add_u32(bus->error_count, 1u);
          spin_unlock_irqrestore(&priv->lock, flags);
        }
      release_session_op(bus, session);
      return res;
    }

  if (!bus->has_applied_slave ||
      !same_bus_format(&bus->applied_slave, &session->slave))
    {
      uint32_t actual_hz = 0u;
      res = bus->hw->ops->configure(bus->hw, &session->slave, &actual_hz);
      if (res.code != OS_OK)
        {
          goto out_unlock;
        }
      flags = spin_lock_irqsave(&priv->lock);
      bus->applied_slave = session->slave;
      bus->actual_hz = actual_hz;
      bus->has_applied_slave = true;
      spin_unlock_irqrestore(&priv->lock, flags);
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

      if (!cs_asserted &&
          session->slave.cs_id != OS_SPI_CS_NONE &&
          bus->hw->ops->set_cs != NULL)
        {
          res = bus->hw->ops->set_cs(bus->hw, session->slave.cs_id, true);
          if (res.code != OS_OK)
            {
              goto out_unlock;
            }
          cs_asserted = true;
        }

      if (seg_use_poll)
        {
          res = check_spi_cpu_access(seg->tx_buf, seg->rx_buf, seg->len);
          if (res.code != OS_OK)
            {
              goto out_unlock;
            }

          flags = spin_lock_irqsave(&priv->lock);
          if (session->closing || session->abort_seq != start_abort_seq)
            {
              spin_unlock_irqrestore(&priv->lock, flags);
              res = spi_res(OS_CANCELLED);
              goto out_unlock;
            }
          bus->active_session = session;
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
              (session->closing || session->abort_seq != start_abort_seq))
            {
              res = spi_res(OS_CANCELLED);
            }
          spin_unlock_irqrestore(&priv->lock, flags);

          if (res.code != OS_OK)
            {
              goto out_unlock;
            }
        }
      else if (seg_use_dma)
        {
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
          res = setup_spi_dma_streams(bus, seg->tx_buf, seg->rx_buf, seg->len);
          if (res.code != OS_OK)
            {
              goto out_unlock;
            }

          /* Drive all DMA prepare / launch / complete / release steps strictly
           * in thread context outside priv->lock so bounced DMA heap allocations
           * and frees are never executed from ISR or spinlock context.
           */
          while (bus->xfer_done < bus->xfer_total)
            {
              uintptr_t step_tx_addr = 0u;
              uintptr_t step_rx_addr = 0u;
              bool step_tx_inc = false;
              bool step_rx_inc = false;
              uint32_t step_len = 0u;
              bool step_is_last = false;
              bool cancelled;

              flags = spin_lock_irqsave(&priv->lock);
              cancelled = session->closing ||
                          (session->abort_seq != start_abort_seq);
              spin_unlock_irqrestore(&priv->lock, flags);
              if (cancelled)
                {
                  cleanup_dma_mappings_quiesced(bus);
                  res = spi_res(OS_CANCELLED);
                  goto out_unlock;
                }

              res = prepare_next_dma_step(bus,
                                          &step_tx_addr, &step_tx_inc,
                                          &step_rx_addr, &step_rx_inc,
                                          &step_len, &step_is_last);
              if (res.code != OS_OK)
                {
                  cleanup_dma_mappings_quiesced(bus);
                  goto out_unlock;
                }

              os_typed_sem_drain(&priv->xfer_done_sem);
              flags = spin_lock_irqsave(&priv->lock);
              if (session->closing || session->abort_seq != start_abort_seq)
                {
                  spin_unlock_irqrestore(&priv->lock, flags);
                  cleanup_dma_mappings_quiesced(bus);
                  res = spi_res(OS_CANCELLED);
                  goto out_unlock;
                }
              bus->active_session = session;
              bus->xfer_status = OS_RESULT_OK;
              bus->xfer_dma_mode = true;
              bus->xfer_launching_step = false;
              bus->xfer_pending_step_done = false;
              bus->xfer_pending_status = OS_RESULT_OK;
              bus->xfer_active = true;
              spin_unlock_irqrestore(&priv->lock, flags);

              res = bus->hw->ops->xfer_dma(bus->hw,
                                           step_tx_addr, step_tx_inc,
                                           step_rx_addr, step_rx_inc,
                                           step_len, step_is_last);
              if (res.code != OS_OK)
                {
                  flags = spin_lock_irqsave(&priv->lock);
                  bus->xfer_active = false;
                  bus->xfer_pending_step_done = false;
                  spin_unlock_irqrestore(&priv->lock, flags);
                  cleanup_dma_mappings_quiesced(bus);
                  goto out_unlock;
                }

              for (;;)
                {
                  bool step_done;
                  os_result step_rc;

                  flags = spin_lock_irqsave(&priv->lock);
                  step_done = bus->xfer_pending_step_done;
                  step_rc = bus->xfer_pending_status;
                  cancelled = session->closing ||
                              (session->abort_seq != start_abort_seq);
                  if (step_done || cancelled)
                    {
                      bus->xfer_active = false;
                      bus->xfer_pending_step_done = false;
                    }
                  spin_unlock_irqrestore(&priv->lock, flags);

                  if (step_done)
                    {
                      res = step_rc;
                      break;
                    }

                  if (cancelled)
                    {
                      bus->hw->ops->abort(bus->hw);
                      cleanup_dma_mappings_quiesced(bus);
                      res = spi_res(OS_CANCELLED);
                      goto out_unlock;
                    }

                  res = os_typed_sem_wait_deadline(&priv->xfer_done_sem,
                                                   deadline,
                                                   OS_DOMAIN_SPI);
                  if (res.code == OS_TIMEOUT)
                    {
                      flags = spin_lock_irqsave(&priv->lock);
                      step_done = bus->xfer_pending_step_done;
                      step_rc = bus->xfer_pending_status;
                      bus->xfer_active = false;
                      bus->xfer_pending_step_done = false;
                      spin_unlock_irqrestore(&priv->lock, flags);

                      if (step_done)
                        {
                          res = step_rc;
                          break;
                        }

                      bus->hw->ops->abort(bus->hw);
                      cleanup_dma_mappings_quiesced(bus);
                      res = spi_res(OS_TIMEOUT);
                      goto out_unlock;
                    }
                  else if (res.code != OS_OK)
                    {
                      flags = spin_lock_irqsave(&priv->lock);
                      bus->xfer_active = false;
                      bus->xfer_pending_step_done = false;
                      spin_unlock_irqrestore(&priv->lock, flags);
                      bus->hw->ops->abort(bus->hw);
                      cleanup_dma_mappings_quiesced(bus);
                      goto out_unlock;
                    }
                }

              if (res.code != OS_OK)
                {
                  cleanup_dma_mappings_quiesced(bus);
                  goto out_unlock;
                }

              res = complete_current_dma_step(bus);
              if (res.code != OS_OK)
                {
                  cleanup_dma_mappings_quiesced(bus);
                  goto out_unlock;
                }
            }

          cleanup_dma_mappings_quiesced(bus);
#else
          res = spi_res(OS_UNSUPPORTED);
          goto out_unlock;
#endif
        }
      else
        {
          res = check_spi_cpu_access(seg->tx_buf, seg->rx_buf, seg->len);
          if (res.code != OS_OK)
            {
              goto out_unlock;
            }

          os_typed_sem_drain(&priv->xfer_done_sem);
          flags = spin_lock_irqsave(&priv->lock);
          if (session->closing || session->abort_seq != start_abort_seq)
            {
              spin_unlock_irqrestore(&priv->lock, flags);
              res = spi_res(OS_CANCELLED);
              goto out_unlock;
            }
          bus->active_session = session;
          bus->xfer_status = OS_RESULT_OK;
          bus->xfer_dma_mode = false;
          bus->xfer_launching_step = false;
          bus->xfer_pending_step_done = false;
          bus->xfer_pending_status = OS_RESULT_OK;
          bus->xfer_active = true;
          spin_unlock_irqrestore(&priv->lock, flags);

          res = bus->hw->ops->xfer_irq(bus->hw, seg->tx_buf,
                                       seg->rx_buf, seg->len);
          if (res.code != OS_OK)
            {
              flags = spin_lock_irqsave(&priv->lock);
              bus->xfer_active = false;
              bus->xfer_launching_step = false;
              bus->xfer_pending_step_done = false;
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
              cancelled = session->closing ||
                          (session->abort_seq != start_abort_seq);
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
                  res = spi_res(OS_TIMEOUT);
                  goto out_unlock;
                }
              else if (res.code != OS_OK)
                {
                  flags = spin_lock_irqsave(&priv->lock);
                  bus->xfer_active = false;
                  spin_unlock_irqrestore(&priv->lock, flags);
                  bus->hw->ops->abort(bus->hw);
                  goto out_unlock;
                }
            }

          if (res.code != OS_OK)
            {
              goto out_unlock;
            }
        }

      if (seg->tx_buf != NULL)
        {
          seq_tx_bytes += seg->len;
        }
      if (seg->rx_buf != NULL)
        {
          seq_rx_bytes += seg->len;
        }

      if (cs_asserted &&
          (!seg->keep_cs_active || s + 1u == seg_count) &&
          session->slave.cs_id != OS_SPI_CS_NONE &&
          bus->hw->ops->set_cs != NULL)
        {
          (void)bus->hw->ops->set_cs(bus->hw, session->slave.cs_id, false);
          cs_asserted = false;
        }
    }

out_unlock:
  if (cs_asserted &&
      session->slave.cs_id != OS_SPI_CS_NONE &&
      bus->hw->ops->set_cs != NULL)
    {
      (void)bus->hw->ops->set_cs(bus->hw, session->slave.cs_id, false);
    }

  flags = spin_lock_irqsave(&priv->lock);
  bus->tx_bytes += seq_tx_bytes;
  bus->rx_bytes += seq_rx_bytes;
  if (res.code == OS_OK)
    {
      bus->transfers = os_typed_sat_add_u32(bus->transfers, 1u);
    }
  else if (res.code != OS_CANCELLED)
    {
      bus->error_count = os_typed_sat_add_u32(bus->error_count, 1u);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  release_bus_tx(priv);
  release_session_op(bus, session);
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
