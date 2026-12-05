#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>

#include <nuttx/typed/backend/i2c.h>
#include <nuttx/typed/backend/i2c_storage.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/i2c.h>
#include <nuttx/typed/platform.h>
#ifdef __NuttX__
#  include <nuttx/kmalloc.h>
#else
#  include <stdlib.h>
#endif
#include <string.h>

typedef struct i2c_close_waiter
{
  sem_t sem;
  bool poster_claiming;
} i2c_close_waiter;

struct os_i2c_slave_session
{
  struct os_i2c_slave_session *next;
  os_i2c_slave_config slave;
  i2c_close_waiter *close_waiter;
  uint32_t active_ops;
  uint32_t abort_seq;
  uint16_t session_id;
  uint16_t generation;
  bool open;
  bool closing;
};

typedef struct i2c_bus_waiter
{
  struct i2c_bus_waiter *next;
  struct i2c_bus_waiter *wake_next;
  sem_t sem;
  os_i2c_slave_session *session;
  bool granted;
  bool poster_claiming;
} i2c_bus_waiter;

typedef struct i2c_sync_priv
{
  spinlock_t lock;
  sem_t lifecycle_sem;
  sem_t xfer_done_sem;
  i2c_bus_waiter *wait_head;
  bool bus_locked;
  os_i2c_bus *next_bus;
} i2c_sync_priv;

_Static_assert(sizeof(os_i2c) == 4u,
               "os_i2c handle must be 4 bytes");
_Static_assert(sizeof(i2c_sync_priv) <=
               sizeof(((struct os_i2c_bus *)0)->sync_storage),
               "os_i2c_bus.sync_storage too small for i2c_sync_priv");
_Static_assert(_Alignof(i2c_sync_priv) <= _Alignof(uint64_t),
               "os_i2c_bus.sync_storage alignment mismatch");

typedef enum i2c_step_tier
{
  I2C_TIER_POLL = 0u,
  I2C_TIER_IRQ  = 1u,
  I2C_TIER_DMA  = 2u
} i2c_step_tier;

static spinlock_t g_i2c_list_lock = SP_UNLOCKED;
static os_i2c_bus *g_i2c_buses_head;
static uint16_t g_i2c_next_session_id;
static uint16_t g_i2c_next_session_gen;

#ifdef __NuttX__
static inline os_i2c_slave_session *i2c_session_zalloc(void)
{
  return (os_i2c_slave_session *)kmm_zalloc(sizeof(os_i2c_slave_session));
}

static inline void i2c_session_free(os_i2c_slave_session *s)
{
  kmm_free(s);
}
#else
static inline os_i2c_slave_session *i2c_session_zalloc(void)
{
  return (os_i2c_slave_session *)calloc(1u, sizeof(os_i2c_slave_session));
}

static inline void i2c_session_free(os_i2c_slave_session *s)
{
  free(s);
}
#endif

static inline os_result i2c_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_I2C, 0u, 0u);
}

static inline os_result i2c_err(uint16_t code, os_i2c_error_detail detail)
{
  return os_typed_res(code, OS_DOMAIN_I2C, 0u, (uint32_t)detail);
}

static inline i2c_sync_priv *bus_priv(os_i2c_bus *bus)
{
  return (i2c_sync_priv *)(uintptr_t)bus->sync_storage;
}

static os_i2c_slave_session *find_session_locked(uint16_t session_id,
                                                 uint16_t gen,
                                                 os_i2c_bus **out_bus)
{
  os_i2c_bus *bus = g_i2c_buses_head;

  while (bus != NULL)
    {
      if (bus->initialized)
        {
          os_i2c_slave_session *s = bus->sessions_head;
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
      bus = bus_priv(bus)->next_bus;
    }

  return NULL;
}

static bool valid_slave_config(const os_i2c_slave_config *slave)
{
  if (slave == NULL)
    {
      return false;
    }

  /* Phase 1: 7-bit non-reserved slave addresses 0x08..0x77 only */
  return slave->addr >= 0x08u && slave->addr <= 0x77u;
}

static inline uint8_t i2c_transport_mode(const os_i2c_bus *bus)
{
  return bus->config.dma.tx_mode;
}

static inline bool i2c_needs_irq(const os_i2c_bus *bus)
{
  return bus->config.dma.tx_mode != OS_TRANSPORT_POLL;
}

static void record_i2c_error_locked(os_i2c_bus *bus, os_result res)
{
  if (res.code == OS_TIMEOUT)
    {
      bus->timeout_count++;
    }

  if (res.domain != OS_DOMAIN_I2C)
    {
      return;
    }

  switch ((os_i2c_error_detail)res.detail)
    {
      case OS_I2C_ERR_NACK_ADDR:
        bus->nack_addr_count++;
        break;
      case OS_I2C_ERR_NACK_DATA:
        bus->nack_data_count++;
        break;
      case OS_I2C_ERR_ARBITRATION_LOST:
        bus->arlo_count++;
        break;
      case OS_I2C_ERR_BUS_ERROR:
        bus->berr_count++;
        break;
      case OS_I2C_ERR_CLOCK_STRETCH_TIMEOUT:
        if (res.code != OS_TIMEOUT)
          {
            bus->timeout_count++;
          }
        break;
      default:
        break;
    }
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

static os_result validate_msgs(const os_i2c_msg *msgs, uint32_t msg_count)
{
  const uint32_t known_flags = (uint32_t)(OS_I2C_MSG_NO_START | OS_I2C_MSG_STOP);
  uint32_t i;

  if (msgs == NULL || msg_count == 0u)
    {
      return i2c_res(OS_INVALID_ARGUMENT);
    }

  for (i = 0u; i < msg_count; i++)
    {
      const os_i2c_msg *m = &msgs[i];

      if (m->dir != OS_I2C_DIR_WRITE && m->dir != OS_I2C_DIR_READ)
        {
          return i2c_res(OS_INVALID_ARGUMENT);
        }

      if ((m->flags & ~known_flags) != 0u)
        {
          return i2c_res(OS_INVALID_ARGUMENT);
        }

      if ((m->flags & OS_I2C_MSG_NO_START) != 0u)
        {
          if (i == 0u ||
              m->dir != msgs[i - 1u].dir ||
              (msgs[i - 1u].flags & OS_I2C_MSG_STOP) != 0u ||
              m->len == 0u)
            {
              return i2c_res(OS_INVALID_ARGUMENT);
            }
        }

      if (m->len == 0u)
        {
          /* Zero-length message is only valid as a single-segment WRITE probe */
          if (msg_count != 1u || m->dir != OS_I2C_DIR_WRITE)
            {
              return i2c_res(OS_INVALID_ARGUMENT);
            }
        }
      else
        {
          if (m->dir == OS_I2C_DIR_WRITE && m->tx_buf == NULL)
            {
              return i2c_res(OS_INVALID_ARGUMENT);
            }
          if (m->dir == OS_I2C_DIR_READ && m->rx_buf == NULL)
            {
              return i2c_res(OS_INVALID_ARGUMENT);
            }
        }
    }

  return OS_RESULT_OK;
}

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
static void cleanup_dma_stream_quiesced(os_i2c_bus *bus)
{
  if (bus->dma_stream_open)
    {
      os_dma_stream_close(&bus->dma_stream);
      bus->dma_stream_open = false;
    }
  bus->step_len = 0u;
}

static os_result setup_i2c_dma_stream(os_i2c_bus *bus,
                                      const os_i2c_step_desc *base_step,
                                      const os_i2c_msg *msg)
{
  os_result res;

  bus->cur_msg_base = *base_step;
  bus->xfer_total = msg->len;
  bus->xfer_done = 0u;
  bus->step_len = 0u;
  bus->dma_stream_open = false;
  memset(&bus->dma_stream, 0, sizeof(bus->dma_stream));

  if (msg->dir == OS_I2C_DIR_WRITE)
    {
      uint32_t max_step = bus->config.dma.tx_max_step_bytes > 0u ?
                          bus->config.dma.tx_max_step_bytes : UINT32_MAX;
      res = os_dma_stream_init_tx(&bus->dma_stream,
                                  bus->config.dma.tx_master_id,
                                  msg->tx_buf,
                                  msg->len,
                                  bus->config.dma.tx_align_bytes,
                                  max_step,
                                  true);
    }
  else
    {
      uint32_t max_step = bus->config.dma.rx_max_step_bytes > 0u ?
                          bus->config.dma.rx_max_step_bytes : UINT32_MAX;
      res = os_dma_stream_init_rx(&bus->dma_stream,
                                  bus->config.dma.rx_master_id,
                                  msg->rx_buf,
                                  msg->len,
                                  bus->config.dma.rx_align_bytes,
                                  max_step,
                                  true);
    }

  if (res.code != OS_OK)
    {
      return res;
    }

  bus->dma_stream_open = true;
  return OS_RESULT_OK;
}

static os_result prepare_next_dma_step_locked(os_i2c_bus *bus,
                                              os_i2c_step_desc *out_step,
                                              uintptr_t *out_dma_addr)
{
  os_result res;
  uint32_t chunk_len;
  bool is_first;
  bool is_last;
  uint32_t base_flags;
  uint32_t chunk_flags = OS_I2C_STEP_NONE;

  memset(&bus->dma_seg, 0, sizeof(bus->dma_seg));
  res = os_dma_stream_next(&bus->dma_stream, &bus->dma_seg);
  if (res.code != OS_OK)
    {
      return res;
    }

  chunk_len = bus->dma_seg.length;
  if (chunk_len == 0u)
    {
      return i2c_err(OS_IO_ERROR, OS_I2C_ERR_DMA);
    }

  is_first = (bus->xfer_done == 0u);
  is_last = (bus->xfer_done + chunk_len >= bus->xfer_total);
  base_flags = bus->cur_msg_base.step_flags;

  /* Cross-chunk seamless framing:
   * - START only on the first chunk if the logical message requests START.
   * - RELOAD on every non-final chunk (or if the logical message requests RELOAD).
   * - STOP only on the final chunk if the logical message requests STOP.
   */
  if (is_first && (base_flags & OS_I2C_STEP_START) != 0u)
    {
      chunk_flags |= OS_I2C_STEP_START;
    }
  if (!is_last || (base_flags & OS_I2C_STEP_RELOAD) != 0u)
    {
      chunk_flags |= OS_I2C_STEP_RELOAD;
    }
  if (is_last && (base_flags & OS_I2C_STEP_STOP) != 0u)
    {
      chunk_flags |= OS_I2C_STEP_STOP;
    }

  out_step->addr = bus->cur_msg_base.addr;
  out_step->dir = bus->cur_msg_base.dir;
  out_step->step_flags = chunk_flags;
  out_step->len = chunk_len;
  *out_dma_addr = bus->dma_seg.bus_addr;
  bus->step_len = chunk_len;
  return OS_RESULT_OK;
}

static void complete_current_dma_step_locked(os_i2c_bus *bus)
{
  uint32_t step = bus->step_len;

  if (bus->dma_stream_open)
    {
      (void)os_dma_stream_complete_step(&bus->dma_stream, step, true);
    }

  bus->xfer_done += step;
  bus->step_len = 0u;
}

static void advance_dma_steps(os_i2c_bus *bus, os_result initial_status)
{
  i2c_sync_priv *priv = bus_priv(bus);
  os_result status = initial_status;
  irqstate_t flags;
  bool wake = false;

  flags = spin_lock_irqsave(&priv->lock);
  for (;;)
    {
      if (!bus->xfer_active)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          return;
        }

      if (status.code != OS_OK)
        {
          cleanup_dma_stream_quiesced(bus);
          bus->xfer_status = status;
          bus->xfer_active = false;
          wake = true;
          break;
        }

      complete_current_dma_step_locked(bus);

      if (bus->xfer_done >= bus->xfer_total)
        {
          cleanup_dma_stream_quiesced(bus);
          bus->xfer_status = OS_RESULT_OK;
          bus->xfer_active = false;
          wake = true;
          break;
        }

      {
        os_i2c_step_desc next_step;
        uintptr_t next_addr = 0u;
        os_result step_res = prepare_next_dma_step_locked(bus,
                                                          &next_step,
                                                          &next_addr);
        if (step_res.code != OS_OK)
          {
            cleanup_dma_stream_quiesced(bus);
            bus->xfer_status = step_res;
            bus->xfer_active = false;
            wake = true;
            break;
          }

        bus->xfer_launching_step = true;
        bus->xfer_pending_step_done = false;
        bus->xfer_pending_status = OS_RESULT_OK;
        spin_unlock_irqrestore(&priv->lock, flags);

        step_res = bus->hw->ops->step_dma(bus->hw, &next_step, next_addr);

        flags = spin_lock_irqsave(&priv->lock);
        bus->xfer_launching_step = false;
        if (!bus->xfer_active)
          {
            spin_unlock_irqrestore(&priv->lock, flags);
            return;
          }

        if (step_res.code != OS_OK)
          {
            cleanup_dma_stream_quiesced(bus);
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

static os_result acquire_session_op(os_i2c h,
                                    os_i2c_bus **out_bus,
                                    os_i2c_slave_session **out_session)
{
  uint16_t session_id;
  uint16_t gen;
  os_i2c_bus *bus = NULL;
  i2c_sync_priv *priv;
  os_i2c_slave_session *session;
  irqstate_t list_flags;
  irqstate_t flags;

  if (!os_handle_unpack(h.v, &session_id, &gen))
    {
      return i2c_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_i2c_list_lock);
  session = find_session_locked(session_id, gen, &bus);
  if (session == NULL || bus == NULL || !bus->initialized)
    {
      spin_unlock_irqrestore(&g_i2c_list_lock, list_flags);
      return i2c_res(OS_NOT_FOUND);
    }

  priv = bus_priv(bus);
  flags = spin_lock_irqsave(&priv->lock);
  if (!session->open || session->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_i2c_list_lock, list_flags);
      return i2c_res(OS_NOT_FOUND);
    }

  session->active_ops++;
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_i2c_list_lock, list_flags);

  *out_bus = bus;
  *out_session = session;
  return OS_RESULT_OK;
}

static void release_session_op(os_i2c_bus *bus,
                               os_i2c_slave_session *session)
{
  i2c_sync_priv *priv = bus_priv(bus);
  i2c_close_waiter *wake_cw = NULL;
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

static i2c_bus_waiter *detach_session_bus_waiters_locked(
    i2c_sync_priv *priv,
    const os_i2c_slave_session *session)
{
  i2c_bus_waiter **pp = &priv->wait_head;
  i2c_bus_waiter *wake_head = NULL;
  i2c_bus_waiter **wake_tail = &wake_head;

  while (*pp != NULL)
    {
      i2c_bus_waiter *cur = *pp;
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

static void post_detached_bus_waiters(i2c_bus_waiter *wake_head)
{
  while (wake_head != NULL)
    {
      i2c_bus_waiter *next = wake_head->wake_next;
      wake_head->wake_next = NULL;
      (void)nxsem_post(&wake_head->sem);
      wake_head = next;
    }
}

static void release_bus_tx(i2c_sync_priv *priv)
{
  i2c_bus_waiter *next_owner = NULL;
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

static os_result acquire_bus_tx(os_i2c_bus *bus,
                                os_i2c_slave_session *session,
                                uint32_t start_abort_seq,
                                os_deadline deadline)
{
  i2c_sync_priv *priv = bus_priv(bus);
  i2c_bus_waiter w;
  i2c_bus_waiter **tail;
  os_result wres;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  if (session->closing || session->abort_seq != start_abort_seq)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return i2c_res(OS_CANCELLED);
    }

  if (!priv->bus_locked)
    {
      priv->bus_locked = true;
      spin_unlock_irqrestore(&priv->lock, flags);
      return OS_RESULT_OK;
    }

  memset(&w, 0, sizeof(w));
  (void)nxsem_init(&w.sem, 0, 0);
  w.session = session;
  tail = &priv->wait_head;
  while (*tail != NULL)
    {
      tail = &(*tail)->next;
    }
  *tail = &w;
  spin_unlock_irqrestore(&priv->lock, flags);

  wres = os_typed_sem_wait_deadline(&w.sem, deadline, OS_DOMAIN_I2C);

  flags = spin_lock_irqsave(&priv->lock);
  if (!w.poster_claiming)
    {
      i2c_bus_waiter **pp = &priv->wait_head;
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
      return i2c_res(wres.code != OS_OK ? wres.code : OS_TIMEOUT);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wres.code != OS_OK)
    {
      (void)os_typed_sem_wait_deadline(&w.sem,
                                       OS_DEADLINE_INFINITE,
                                       OS_DOMAIN_I2C);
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
          return i2c_res(OS_CANCELLED);
        }
      return OS_RESULT_OK;
    }

  return i2c_res(OS_CANCELLED);
}

void os_i2c_family_reset(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_i2c_list_lock);
  os_i2c_bus *cur = g_i2c_buses_head;

  g_i2c_buses_head = NULL;
  g_i2c_next_session_id = 0u;
  g_i2c_next_session_gen = 0u;
  spin_unlock_irqrestore(&g_i2c_list_lock, flags);

  while (cur != NULL)
    {
      i2c_sync_priv *priv = bus_priv(cur);
      os_i2c_bus *next = priv->next_bus;

      if (cur->initialized)
        {
          os_i2c_slave_session *s = cur->sessions_head;
          cur->sessions_head = NULL;
          cur->active_session = NULL;
          while (s != NULL)
            {
              os_i2c_slave_session *s_next = s->next;
              i2c_session_free(s);
              s = s_next;
            }
          (void)nxsem_destroy(&priv->lifecycle_sem);
          (void)nxsem_destroy(&priv->xfer_done_sem);
          priv->wait_head = NULL;
          priv->bus_locked = false;
          cur->initialized = false;
          cur->registered = false;
          cur->open_count = 0u;
        }

      cur = next;
    }
}

os_i2c_bus *os_i2c_backend_register(const os_device_desc *dev,
                                    os_i2c_backend *hw)
{
  os_i2c_bus *bus;
  const os_i2c_family_config_t *fcfg;
  const os_i2c_backend_ops *ops;
  i2c_sync_priv *priv;
  irqstate_t flags;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_I2C || hw == NULL || hw->ops == NULL)
    {
      return NULL;
    }

  ops = hw->ops;
  if (ops->shutdown == NULL)
    {
      return NULL;
    }

  if (ops->step_poll == NULL && ops->step_irq == NULL && ops->step_dma == NULL)
    {
      return NULL;
    }

  fcfg = (const os_i2c_family_config_t *)(uintptr_t)dev->family_config;
  if (fcfg->speed_hz == 0u)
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
      if (ops->step_poll == NULL)
        {
          return NULL;
        }
    }
  else if (fcfg->dma.tx_mode == OS_TRANSPORT_IRQ)
    {
      if (ops->step_irq == NULL || ops->abort == NULL)
        {
          return NULL;
        }
    }
  else
    {
      if (ops->step_dma == NULL || ops->abort == NULL)
        {
          return NULL;
        }
    }

  bus = (os_i2c_bus *)(uintptr_t)dev->runtime;
  priv = bus_priv(bus);

  if (!bus->initialized)
    {
      memset(bus, 0, sizeof(*bus));
      priv = bus_priv(bus);
      priv->lock = SP_UNLOCKED;
      (void)nxsem_init(&priv->lifecycle_sem, 0, 1);
      (void)nxsem_init(&priv->xfer_done_sem, 0, 0);
      priv->wait_head = NULL;
      priv->bus_locked = false;
      bus->sessions_head = NULL;
      bus->active_session = NULL;
      bus->initialized = true;
    }

  bus->dev = dev;
  bus->hw = hw;
  bus->config = *fcfg;

  flags = spin_lock_irqsave(&g_i2c_list_lock);
  if (!bus->registered)
    {
      os_i2c_bus *it = g_i2c_buses_head;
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
          priv->next_bus = g_i2c_buses_head;
          g_i2c_buses_head = bus;
        }
      bus->registered = true;
    }
  spin_unlock_irqrestore(&g_i2c_list_lock, flags);

  return bus;
}

void os_i2c_backend_step_done(os_i2c_bus *bus, os_result status)
{
  i2c_sync_priv *priv;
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
          advance_dma_steps(bus, status);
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

os_result os_i2c_open_device(const struct os_device_desc *bus_dev,
                             const os_i2c_slave_config *slave,
                             os_i2c *out)
{
  os_i2c_bus *bus;
  i2c_sync_priv *priv;
  os_i2c_slave_session *session;
  os_i2c_slave_session *cur;
  uint16_t session_id;
  uint16_t gen;
  bool first_open = false;
  irqstate_t list_flags;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      *out = OS_I2C_INVALID;
    }

  if (bus_dev == NULL || out == NULL || !valid_slave_config(slave))
    {
      return i2c_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return i2c_res(OS_INVALID_CONTEXT);
    }

  if (bus_dev->family != OS_FAMILY_I2C)
    {
      return i2c_res(OS_TYPE_MISMATCH);
    }

  if (bus_dev->state != OS_DEVICE_STATE_READY || bus_dev->runtime == NULL)
    {
      return i2c_res(OS_UNAVAILABLE);
    }

  bus = (os_i2c_bus *)(uintptr_t)bus_dev->runtime;
  if (!bus->initialized || !bus->registered || bus->hw == NULL)
    {
      return i2c_res(OS_UNAVAILABLE);
    }

  priv = bus_priv(bus);
  res = os_typed_sem_wait_deadline(&priv->lifecycle_sem,
                                   OS_DEADLINE_INFINITE,
                                   OS_DOMAIN_I2C);
  if (res.code != OS_OK)
    {
      return res;
    }

  flags = spin_lock_irqsave(&priv->lock);
  cur = bus->sessions_head;
  while (cur != NULL)
    {
      if ((cur->open || cur->closing) && cur->slave.addr == slave->addr)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          (void)nxsem_post(&priv->lifecycle_sem);
          return i2c_res(OS_BUSY);
        }
      cur = cur->next;
    }

  if (bus->config.max_sessions > 0u &&
      bus->open_count >= bus->config.max_sessions)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxsem_post(&priv->lifecycle_sem);
      return i2c_res(OS_NO_MEMORY);
    }

  first_open = (bus->open_count == 0u);
  spin_unlock_irqrestore(&priv->lock, flags);

  session = i2c_session_zalloc();
  if (session == NULL)
    {
      (void)nxsem_post(&priv->lifecycle_sem);
      return i2c_res(OS_NO_MEMORY);
    }

  if (first_open)
    {
      res = os_device_clock_enable(bus_dev);
      if (res.code != OS_OK)
        {
          i2c_session_free(session);
          (void)nxsem_post(&priv->lifecycle_sem);
          return res;
        }

      res = os_device_dma_reserve(bus_dev);
      if (res.code != OS_OK)
        {
          os_device_clock_disable(bus_dev);
          i2c_session_free(session);
          (void)nxsem_post(&priv->lifecycle_sem);
          return res;
        }

      if (i2c_needs_irq(bus))
        {
          res = os_device_irq_enable(bus_dev);
          if (res.code != OS_OK)
            {
              os_device_dma_release(bus_dev);
              os_device_clock_disable(bus_dev);
              i2c_session_free(session);
              (void)nxsem_post(&priv->lifecycle_sem);
              return res;
            }
        }

      os_typed_sem_drain(&priv->xfer_done_sem);

      flags = spin_lock_irqsave(&priv->lock);
      priv->wait_head = NULL;
      priv->bus_locked = false;
      bus->active_session = NULL;
      bus->xfer_active = false;
      bus->xfer_dma_mode = false;
      bus->xfer_launching_step = false;
      bus->xfer_pending_step_done = false;
      bus->poll_abort = false;
      spin_unlock_irqrestore(&priv->lock, flags);

      if (bus->config.auto_recover &&
          bus->hw->ops->is_bus_busy != NULL &&
          bus->hw->ops->recover_bus != NULL &&
          bus->hw->ops->is_bus_busy(bus->hw))
        {
          (void)bus->hw->ops->recover_bus(bus->hw, OS_DEADLINE_MS(100));
          flags = spin_lock_irqsave(&priv->lock);
          bus->recover_count++;
          spin_unlock_irqrestore(&priv->lock, flags);
        }
    }

  list_flags = spin_lock_irqsave(&g_i2c_list_lock);
  flags = spin_lock_irqsave(&priv->lock);
  do
    {
      session_id = g_i2c_next_session_id++;
      g_i2c_next_session_gen = os_handle_next_gen(g_i2c_next_session_gen);
      gen = g_i2c_next_session_gen;
    }
  while (find_session_locked(session_id, gen, NULL) != NULL);

  session->session_id = session_id;
  session->generation = gen;
  session->slave = *slave;
  session->close_waiter = NULL;
  session->active_ops = 0u;
  session->abort_seq = 0u;
  session->closing = false;
  session->open = true;
  session->next = bus->sessions_head;
  bus->sessions_head = session;
  bus->open_count++;
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_i2c_list_lock, list_flags);

  (void)nxsem_post(&priv->lifecycle_sem);
  out->v = os_handle_pack(session_id, gen);
  return OS_RESULT_OK;
}

os_result os_i2c_open(const os_i2c_alias *alias,
                      const os_i2c_slave_config *slave,
                      os_i2c *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_I2C_INVALID;
    }
  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return i2c_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_I2C, &dev);
  if (res.code != OS_OK)
    {
      return i2c_res(res.code);
    }

  return os_i2c_open_device(dev, slave, out);
}

os_result os_i2c_open_path(const char *path,
                           const os_i2c_slave_config *slave,
                           os_i2c *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_I2C_INVALID;
    }
  if (path == NULL || out == NULL)
    {
      return i2c_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_I2C, &dev);
  if (res.code != OS_OK)
    {
      return i2c_res(res.code);
    }

  return os_i2c_open_device(dev, slave, out);
}

os_result os_i2c_abort(os_i2c i2c)
{
  uint16_t session_id;
  uint16_t gen;
  os_i2c_bus *bus = NULL;
  i2c_sync_priv *priv;
  os_i2c_slave_session *session;
  i2c_bus_waiter *wake_waiters;
  bool wake_xfer = false;
  irqstate_t list_flags;
  irqstate_t flags;

  if (!os_handle_unpack(i2c.v, &session_id, &gen))
    {
      return i2c_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_i2c_list_lock);
  session = find_session_locked(session_id, gen, &bus);
  if (session == NULL || bus == NULL || !bus->initialized)
    {
      spin_unlock_irqrestore(&g_i2c_list_lock, list_flags);
      return i2c_res(OS_NOT_FOUND);
    }

  priv = bus_priv(bus);
  flags = spin_lock_irqsave(&priv->lock);
  if (!session->open || session->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_i2c_list_lock, list_flags);
      return i2c_res(OS_NOT_FOUND);
    }

  session->abort_seq++;
  wake_waiters = detach_session_bus_waiters_locked(priv, session);
  if (bus->xfer_active && bus->active_session == session)
    {
      bus->poll_abort = true;
      wake_xfer = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_i2c_list_lock, list_flags);

  post_detached_bus_waiters(wake_waiters);
  if (wake_xfer)
    {
      (void)nxsem_post(&priv->xfer_done_sem);
    }

  return OS_RESULT_OK;
}

os_result os_i2c_close(os_i2c i2c, os_deadline deadline)
{
  uint16_t session_id;
  uint16_t gen;
  os_i2c_bus *bus = NULL;
  i2c_sync_priv *priv;
  os_i2c_slave_session *session;
  os_i2c_slave_session **pp;
  i2c_bus_waiter *wake_waiters;
  i2c_close_waiter cw;
  bool cw_armed = false;
  bool wake_xfer = false;
  bool need_wait = false;
  bool last_close = false;
  irqstate_t list_flags;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return i2c_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(i2c.v, &session_id, &gen))
    {
      return i2c_res(OS_NOT_FOUND);
    }

  list_flags = spin_lock_irqsave(&g_i2c_list_lock);
  session = find_session_locked(session_id, gen, &bus);
  if (session == NULL || bus == NULL || !bus->initialized)
    {
      spin_unlock_irqrestore(&g_i2c_list_lock, list_flags);
      return i2c_res(OS_NOT_FOUND);
    }

  priv = bus_priv(bus);
  flags = spin_lock_irqsave(&priv->lock);
  if (!session->open || session->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      spin_unlock_irqrestore(&g_i2c_list_lock, list_flags);
      return i2c_res(OS_NOT_FOUND);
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
      session->close_waiter = &cw;
      cw_armed = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_i2c_list_lock, list_flags);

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
                                                      OS_DOMAIN_I2C);
          bool claimed;

          flags = spin_lock_irqsave(&priv->lock);
          claimed = cw.poster_claiming;
          if (!claimed)
            {
              need_wait = (session->active_ops > 0u);
              if (need_wait && wres.code == OS_OK)
                {
                  /* Spurious wakeup while ops are still draining */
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
                  return i2c_res(wres.code != OS_OK ? wres.code : OS_TIMEOUT);
                }
              break;
            }
          spin_unlock_irqrestore(&priv->lock, flags);

          /* Poster already detached cw and will post cw.sem outside the lock:
           * drain that post before destroying stack-resident cw.sem!
           */
          if (wres.code != OS_OK)
            {
              (void)os_typed_sem_wait_deadline(&cw.sem,
                                               OS_DEADLINE_INFINITE,
                                               OS_DOMAIN_I2C);
            }
          (void)nxsem_destroy(&cw.sem);
          break;
        }
    }

  res = os_typed_sem_wait_deadline(&priv->lifecycle_sem,
                                   deadline,
                                   OS_DOMAIN_I2C);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      session->closing = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      return i2c_res(res.code);
    }

  list_flags = spin_lock_irqsave(&g_i2c_list_lock);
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
  spin_unlock_irqrestore(&priv->lock, flags);
  spin_unlock_irqrestore(&g_i2c_list_lock, list_flags);

  i2c_session_free(session);

  if (last_close)
    {
      (void)bus->hw->ops->shutdown(bus->hw);
      if (i2c_needs_irq(bus))
        {
          os_device_irq_disable(bus->dev);
        }
      os_device_dma_release(bus->dev);
      os_device_clock_disable(bus->dev);
    }

  (void)nxsem_post(&priv->lifecycle_sem);
  return OS_RESULT_OK;
}

os_result os_i2c_recover_bus(os_i2c i2c, os_deadline deadline)
{
  os_i2c_bus *bus = NULL;
  os_i2c_slave_session *session = NULL;
  i2c_sync_priv *priv;
  uint32_t start_abort_seq;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return i2c_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_session_op(i2c, &bus, &session));
  priv = bus_priv(bus);

  if (bus->hw->ops->recover_bus == NULL)
    {
      release_session_op(bus, session);
      return i2c_res(OS_UNSUPPORTED);
    }

  flags = spin_lock_irqsave(&priv->lock);
  start_abort_seq = session->abort_seq;
  spin_unlock_irqrestore(&priv->lock, flags);

  res = acquire_bus_tx(bus, session, start_abort_seq, deadline);
  if (res.code != OS_OK)
    {
      release_session_op(bus, session);
      return res;
    }

  res = bus->hw->ops->recover_bus(bus->hw, deadline);
  flags = spin_lock_irqsave(&priv->lock);
  bus->recover_count++;
  spin_unlock_irqrestore(&priv->lock, flags);

  release_bus_tx(priv);
  release_session_op(bus, session);
  return res;
}

os_result os_i2c_get_info(os_i2c i2c, os_i2c_info *out)
{
  os_i2c_bus *bus = NULL;
  os_i2c_slave_session *session = NULL;

  if (out == NULL)
    {
      return i2c_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(i2c, &bus, &session));

  out->speed_hz = bus->config.speed_hz;
  out->addr = session->slave.addr;
  out->auto_recover = bus->config.auto_recover;

  release_session_op(bus, session);
  return OS_RESULT_OK;
}

os_result os_i2c_get_state(os_i2c i2c, os_i2c_state *out)
{
  os_i2c_bus *bus = NULL;
  os_i2c_slave_session *session = NULL;
  i2c_sync_priv *priv;
  irqstate_t flags;
  bool active;
  bool hw_busy = false;

  if (out == NULL)
    {
      return i2c_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(i2c, &bus, &session));
  priv = bus_priv(bus);

  flags = spin_lock_irqsave(&priv->lock);
  out->tx_count = bus->tx_count;
  out->nack_addr_count = bus->nack_addr_count;
  out->nack_data_count = bus->nack_data_count;
  out->arlo_count = bus->arlo_count;
  out->berr_count = bus->berr_count;
  out->timeout_count = bus->timeout_count;
  out->recover_count = bus->recover_count;
  active = bus->xfer_active;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (bus->hw->ops->is_bus_busy != NULL)
    {
      hw_busy = bus->hw->ops->is_bus_busy(bus->hw);
    }

  out->bus_busy = active || hw_busy;
  release_session_op(bus, session);
  return OS_RESULT_OK;
}

static bool select_step_tier(const os_i2c_bus *bus,
                             uint32_t len,
                             i2c_step_tier *out_tier)
{
  uint8_t mode = i2c_transport_mode(bus);
  const os_i2c_backend_ops *ops = bus->hw->ops;

  if (mode == OS_TRANSPORT_POLL)
    {
      if (ops->step_poll == NULL)
        {
          return false;
        }
      *out_tier = I2C_TIER_POLL;
      return true;
    }

  if (mode == OS_TRANSPORT_IRQ)
    {
      if (ops->step_irq == NULL || ops->abort == NULL)
        {
          return false;
        }
      *out_tier = I2C_TIER_IRQ;
      return true;
    }

  if (mode == OS_TRANSPORT_DMA)
    {
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      if (len == 0u)
        {
          if (ops->step_irq != NULL && ops->abort != NULL)
            {
              *out_tier = I2C_TIER_IRQ;
              return true;
            }
          if (ops->step_poll != NULL)
            {
              *out_tier = I2C_TIER_POLL;
              return true;
            }
          return false;
        }

      if (len <= OS_I2C_DMA_MIN_BYTES)
        {
          if (ops->step_irq != NULL && ops->abort != NULL)
            {
              *out_tier = I2C_TIER_IRQ;
              return true;
            }
          if (ops->step_poll != NULL)
            {
              *out_tier = I2C_TIER_POLL;
              return true;
            }
        }

      if (ops->step_dma != NULL && ops->abort != NULL)
        {
          *out_tier = I2C_TIER_DMA;
          return true;
        }
#else
      (void)len;
      (void)out_tier;
#endif
      return false;
    }

  return false;
}

os_result os_i2c_transfer(os_i2c i2c,
                          const os_i2c_msg *msgs,
                          uint32_t msg_count,
                          os_deadline deadline)
{
  os_i2c_bus *bus = NULL;
  os_i2c_slave_session *session = NULL;
  i2c_sync_priv *priv;
  uint32_t start_abort_seq;
  bool wire_open = false;
  bool hw_aborted = false;
  irqstate_t flags;
  os_result res;
  uint32_t s;

  if (up_interrupt_context())
    {
      return i2c_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(validate_msgs(msgs, msg_count));
  OS_TRY(acquire_session_op(i2c, &bus, &session));
  priv = bus_priv(bus);

  /* Pre-validate transport ops & CPU memory access before touching the wire */
  for (s = 0u; s < msg_count; s++)
    {
      i2c_step_tier tier;
      if (!select_step_tier(bus, msgs[s].len, &tier))
        {
          release_session_op(bus, session);
          return i2c_res(OS_UNSUPPORTED);
        }

      res = check_cpu_window_access(
          msgs[s].dir == OS_I2C_DIR_WRITE ? msgs[s].tx_buf : NULL,
          msgs[s].dir == OS_I2C_DIR_READ ? msgs[s].rx_buf : NULL,
          msgs[s].len);
      if (res.code != OS_OK)
        {
          release_session_op(bus, session);
          return res;
        }
    }

  flags = spin_lock_irqsave(&priv->lock);
  start_abort_seq = session->abort_seq;
  spin_unlock_irqrestore(&priv->lock, flags);

  /* Per-transaction FIFO arbitration across all concurrent slave sessions */
  res = acquire_bus_tx(bus, session, start_abort_seq, deadline);
  if (res.code != OS_OK)
    {
      if (res.code == OS_TIMEOUT)
        {
          flags = spin_lock_irqsave(&priv->lock);
          bus->timeout_count++;
          spin_unlock_irqrestore(&priv->lock, flags);
        }
      release_session_op(bus, session);
      return res;
    }

  /* Pre-transfer stuck-bus check: safe to auto-recover BEFORE emitting START */
  if (bus->hw->ops->is_bus_busy != NULL && bus->hw->ops->is_bus_busy(bus->hw))
    {
      if (bus->config.auto_recover && bus->hw->ops->recover_bus != NULL)
        {
          os_result rres = bus->hw->ops->recover_bus(bus->hw, deadline);
          flags = spin_lock_irqsave(&priv->lock);
          bus->recover_count++;
          spin_unlock_irqrestore(&priv->lock, flags);

          if (rres.code != OS_OK)
            {
              res = rres;
              flags = spin_lock_irqsave(&priv->lock);
              record_i2c_error_locked(bus, res);
              spin_unlock_irqrestore(&priv->lock, flags);
              release_bus_tx(priv);
              release_session_op(bus, session);
              return res;
            }

          if (bus->hw->ops->is_bus_busy(bus->hw))
            {
              res = i2c_err(OS_IO_ERROR, OS_I2C_ERR_BUS_STUCK);
              release_bus_tx(priv);
              release_session_op(bus, session);
              return res;
            }
        }
      else
        {
          res = i2c_err(OS_IO_ERROR, OS_I2C_ERR_BUS_STUCK);
          release_bus_tx(priv);
          release_session_op(bus, session);
          return res;
        }
    }

  for (s = 0u; s < msg_count; s++)
    {
      const os_i2c_msg *m = &msgs[s];
      bool has_start = (s == 0u) || ((m->flags & OS_I2C_MSG_NO_START) == 0u);
      bool next_no_start = (s + 1u < msg_count) &&
                           ((msgs[s + 1u].flags & OS_I2C_MSG_NO_START) != 0u);
      bool has_stop = (s + 1u == msg_count) ||
                      ((m->flags & OS_I2C_MSG_STOP) != 0u);
      uint32_t base_step_flags = OS_I2C_STEP_NONE;
      os_i2c_step_desc step;
      i2c_step_tier tier = I2C_TIER_POLL;

      if (has_start)
        {
          base_step_flags |= OS_I2C_STEP_START;
        }
      if (next_no_start)
        {
          base_step_flags |= OS_I2C_STEP_RELOAD;
        }
      if (has_stop)
        {
          base_step_flags |= OS_I2C_STEP_STOP;
        }

      step.addr = session->slave.addr;
      step.dir = m->dir;
      step.step_flags = base_step_flags;
      step.len = m->len;

      (void)select_step_tier(bus, m->len, &tier);

      if (tier == I2C_TIER_POLL)
        {
          flags = spin_lock_irqsave(&priv->lock);
          if (session->closing || session->abort_seq != start_abort_seq)
            {
              spin_unlock_irqrestore(&priv->lock, flags);
              res = i2c_res(OS_CANCELLED);
              goto out_fail;
            }
          bus->active_session = session;
          bus->xfer_status = OS_RESULT_OK;
          bus->xfer_dma_mode = false;
          bus->xfer_launching_step = false;
          bus->xfer_pending_step_done = false;
          bus->poll_abort = false;
          bus->xfer_active = true;
          spin_unlock_irqrestore(&priv->lock, flags);

          wire_open = true;
          res = bus->hw->ops->step_poll(
              bus->hw,
              &step,
              m->dir == OS_I2C_DIR_WRITE ? m->tx_buf : NULL,
              m->dir == OS_I2C_DIR_READ ? m->rx_buf : NULL,
              deadline,
              &bus->poll_abort);

          flags = spin_lock_irqsave(&priv->lock);
          bus->xfer_active = false;
          bus->poll_abort = false;
          if (res.code != OS_OK &&
              (session->closing || session->abort_seq != start_abort_seq))
            {
              res = i2c_res(OS_CANCELLED);
            }
          spin_unlock_irqrestore(&priv->lock, flags);

          if (res.code != OS_OK)
            {
              goto out_fail;
            }
        }
      else
        {
          bool seg_use_dma = (tier == I2C_TIER_DMA);
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
          os_i2c_step_desc first_dma_step;
          uintptr_t first_dma_addr = 0u;

          if (seg_use_dma)
            {
              res = setup_i2c_dma_stream(bus, &step, m);
              if (res.code != OS_OK)
                {
                  goto out_fail;
                }

              res = prepare_next_dma_step_locked(bus,
                                                 &first_dma_step,
                                                 &first_dma_addr);
              if (res.code != OS_OK)
                {
                  cleanup_dma_stream_quiesced(bus);
                  goto out_fail;
                }
            }
#endif

          os_typed_sem_drain(&priv->xfer_done_sem);
          flags = spin_lock_irqsave(&priv->lock);
          if (session->closing || session->abort_seq != start_abort_seq)
            {
              spin_unlock_irqrestore(&priv->lock, flags);
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
              if (seg_use_dma)
                {
                  cleanup_dma_stream_quiesced(bus);
                }
#endif
              res = i2c_res(OS_CANCELLED);
              goto out_fail;
            }
          bus->active_session = session;
          bus->xfer_status = OS_RESULT_OK;
          bus->xfer_dma_mode = seg_use_dma;
          bus->xfer_launching_step = seg_use_dma;
          bus->xfer_pending_step_done = false;
          bus->xfer_pending_status = OS_RESULT_OK;
          bus->xfer_active = true;
          spin_unlock_irqrestore(&priv->lock, flags);

          wire_open = true;

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
          if (seg_use_dma)
            {
              bool pending_done = false;
              os_result pending_status = OS_RESULT_OK;

              res = bus->hw->ops->step_dma(bus->hw,
                                           &first_dma_step,
                                           first_dma_addr);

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
                  advance_dma_steps(bus, pending_status);
                }
            }
          else
#endif
            {
              res = bus->hw->ops->step_irq(
                  bus->hw,
                  &step,
                  m->dir == OS_I2C_DIR_WRITE ? m->tx_buf : NULL,
                  m->dir == OS_I2C_DIR_READ ? m->rx_buf : NULL);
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
                  cleanup_dma_stream_quiesced(bus);
                }
#endif
              goto out_fail;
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
                  if (bus->hw->ops->abort != NULL)
                    {
                      bus->hw->ops->abort(bus->hw);
                      hw_aborted = true;
                    }
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
                  if (seg_use_dma)
                    {
                      cleanup_dma_stream_quiesced(bus);
                    }
#endif
                  res = i2c_res(OS_CANCELLED);
                  goto out_fail;
                }

              res = os_typed_sem_wait_deadline(&priv->xfer_done_sem,
                                               deadline,
                                               OS_DOMAIN_I2C);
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

                  if (bus->hw->ops->abort != NULL)
                    {
                      bus->hw->ops->abort(bus->hw);
                      hw_aborted = true;
                    }
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
                  if (seg_use_dma)
                    {
                      cleanup_dma_stream_quiesced(bus);
                    }
#endif
                  res = i2c_res(OS_TIMEOUT);
                  goto out_fail;
                }
              else if (res.code != OS_OK)
                {
                  flags = spin_lock_irqsave(&priv->lock);
                  bus->xfer_active = false;
                  spin_unlock_irqrestore(&priv->lock, flags);
                  if (bus->hw->ops->abort != NULL)
                    {
                      bus->hw->ops->abort(bus->hw);
                      hw_aborted = true;
                    }
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
                  if (seg_use_dma)
                    {
                      cleanup_dma_stream_quiesced(bus);
                    }
#endif
                  goto out_fail;
                }
            }

          if (res.code != OS_OK)
            {
              goto out_fail;
            }
        }

      if (has_stop)
        {
          wire_open = false;
        }
    }

  flags = spin_lock_irqsave(&priv->lock);
  bus->tx_count++;
  spin_unlock_irqrestore(&priv->lock, flags);

  release_bus_tx(priv);
  release_session_op(bus, session);
  return OS_RESULT_OK;

out_fail:
  {
    os_i2c_error_detail detail = os_i2c_result_detail(res);
    bool is_nack = (res.code == OS_IO_ERROR &&
                    (detail == OS_I2C_ERR_NACK_ADDR ||
                     detail == OS_I2C_ERR_NACK_DATA));
    bool bus_busy = (bus->hw->ops->is_bus_busy != NULL) &&
                    bus->hw->ops->is_bus_busy(bus->hw);
    bool clean_nack = is_nack && !bus_busy;
    bool need_abort =
      !clean_nack &&
      (res.code == OS_TIMEOUT ||
       res.code == OS_CANCELLED ||
       detail == OS_I2C_ERR_ARBITRATION_LOST ||
       detail == OS_I2C_ERR_BUS_ERROR ||
       detail == OS_I2C_ERR_BUS_STUCK ||
       detail == OS_I2C_ERR_CLOCK_STRETCH_TIMEOUT ||
       bus_busy ||
       wire_open);

    if (!hw_aborted && need_abort && bus->hw->ops->abort != NULL)
      {
        bus->hw->ops->abort(bus->hw);
        bus_busy = (bus->hw->ops->is_bus_busy != NULL) &&
                   bus->hw->ops->is_bus_busy(bus->hw);
      }

    flags = spin_lock_irqsave(&priv->lock);
    record_i2c_error_locked(bus, res);
    spin_unlock_irqrestore(&priv->lock, flags);

    /* Safety invariant: on mid-transaction TIMEOUT/ARLO/abort/stuck-bus,
     * recover bus back to IDLE if auto_recover is enabled, but NEVER silently
     * replay the failed transaction.
     */
    if (need_abort &&
        bus_busy &&
        bus->config.auto_recover &&
        bus->hw->ops->recover_bus != NULL)
      {
        (void)bus->hw->ops->recover_bus(bus->hw, OS_DEADLINE_MS(50));
        flags = spin_lock_irqsave(&priv->lock);
        bus->recover_count++;
        spin_unlock_irqrestore(&priv->lock, flags);
      }
  }

  release_bus_tx(priv);
  release_session_op(bus, session);
  return res;
}

os_result os_i2c_probe(os_i2c i2c, os_deadline deadline)
{
  os_i2c_msg msg =
  {
    .dir = OS_I2C_DIR_WRITE,
    .flags = OS_I2C_MSG_STOP,
    .tx_buf = NULL,
    .rx_buf = NULL,
    .len = 0u
  };
  return os_i2c_transfer(i2c, &msg, 1u, deadline);
}

os_result os_i2c_write(os_i2c i2c,
                       const uint8_t *tx_buf,
                       uint32_t len,
                       os_deadline deadline)
{
  os_i2c_msg msg;

  if (tx_buf == NULL || len == 0u)
    {
      return i2c_res(OS_INVALID_ARGUMENT);
    }

  msg.dir = OS_I2C_DIR_WRITE;
  msg.flags = OS_I2C_MSG_STOP;
  msg.tx_buf = tx_buf;
  msg.rx_buf = NULL;
  msg.len = len;
  return os_i2c_transfer(i2c, &msg, 1u, deadline);
}

os_result os_i2c_read(os_i2c i2c,
                      uint8_t *rx_buf,
                      uint32_t len,
                      os_deadline deadline)
{
  os_i2c_msg msg;

  if (rx_buf == NULL || len == 0u)
    {
      return i2c_res(OS_INVALID_ARGUMENT);
    }

  msg.dir = OS_I2C_DIR_READ;
  msg.flags = OS_I2C_MSG_STOP;
  msg.tx_buf = NULL;
  msg.rx_buf = rx_buf;
  msg.len = len;
  return os_i2c_transfer(i2c, &msg, 1u, deadline);
}

os_result os_i2c_write_read(os_i2c i2c,
                            const uint8_t *tx_buf,
                            uint32_t tx_len,
                            uint8_t *rx_buf,
                            uint32_t rx_len,
                            os_deadline deadline)
{
  os_i2c_msg msgs[2];

  if (tx_buf == NULL || tx_len == 0u || rx_buf == NULL || rx_len == 0u)
    {
      return i2c_res(OS_INVALID_ARGUMENT);
    }

  msgs[0].dir = OS_I2C_DIR_WRITE;
  msgs[0].flags = OS_I2C_MSG_NONE;
  msgs[0].tx_buf = tx_buf;
  msgs[0].rx_buf = NULL;
  msgs[0].len = tx_len;

  msgs[1].dir = OS_I2C_DIR_READ;
  msgs[1].flags = OS_I2C_MSG_STOP;
  msgs[1].tx_buf = NULL;
  msgs[1].rx_buf = rx_buf;
  msgs[1].len = rx_len;

  return os_i2c_transfer(i2c, msgs, 2u, deadline);
}
