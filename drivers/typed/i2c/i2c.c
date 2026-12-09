#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/shared_bus.h>

#include <nuttx/typed/backend/i2c.h>
#include <nuttx/typed/backend/i2c_storage.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/i2c.h>
#include <nuttx/typed/platform.h>
#include <string.h>

typedef struct os_i2c_slave_session
{
  os_typed_msess_node base; /* First member: intrusive multi-session node */
  os_i2c_slave_config slave;
} os_i2c_slave_session;

typedef struct i2c_sync_priv
{
  os_typed_shared_bus shared;          /* First member (<= 168 B on 64-bit) */
  bool                step_hw_aborted; /* Owned by current gate holder */
} i2c_sync_priv;

typedef struct i2c_reg_pending
{
  os_typed_msess_reg_ctx        base;
  os_i2c_bus                   *bus;
  const os_device_desc         *dev;
  os_i2c_backend               *hw;
  const os_i2c_family_config_t *fcfg;
} i2c_reg_pending;

typedef enum i2c_step_tier
{
  I2C_TIER_POLL = 0u,
  I2C_TIER_IRQ  = 1u,
  I2C_TIER_DMA  = 2u
} i2c_step_tier;

_Static_assert(sizeof(os_i2c) == 4u,
               "os_i2c handle must be 4 bytes");
_Static_assert(offsetof(os_i2c_slave_session, base) == 0u,
               "os_i2c_slave_session.base must be first member");
_Static_assert(offsetof(i2c_sync_priv, shared) == 0u,
               "i2c_sync_priv.shared must be first member");
_Static_assert(sizeof(i2c_sync_priv) <=
               sizeof(((struct os_i2c_bus *)0)->sync_storage),
               "os_i2c_bus.sync_storage too small for i2c_sync_priv");
_Static_assert(_Alignof(i2c_sync_priv) <= _Alignof(uint64_t),
               "os_i2c_bus.sync_storage alignment mismatch");

static os_typed_msess_registry g_i2c_registry = OS_TYPED_MSESS_REGISTRY_INIT;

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

static inline os_i2c_bus *bus_from_shared(os_typed_shared_bus *shared)
{
  i2c_sync_priv *priv = OS_CONTAINER_OF(shared, i2c_sync_priv, shared);
  return (os_i2c_bus *)(uintptr_t)((uintptr_t)priv -
                                   offsetof(struct os_i2c_bus, sync_storage));
}

static inline os_i2c_bus *bus_from_msess(os_typed_msess_dev *msess)
{
  return bus_from_shared(OS_CONTAINER_OF(msess, os_typed_shared_bus, msess));
}

static inline os_i2c_slave_session *sess_from_node(os_typed_msess_node *node)
{
  return OS_CONTAINER_OF(node, os_i2c_slave_session, base);
}

static inline bool i2c_needs_irq(const os_i2c_bus *bus)
{
  return bus->config.dma.tx_mode != OS_TRANSPORT_POLL;
}

static bool valid_slave_config(const os_i2c_slave_config *slave)
{
  /* 7-bit non-reserved slave addresses 0x08..0x77 only */
  return slave != NULL && slave->addr >= 0x08u && slave->addr <= 0x77u;
}

static void record_i2c_error_locked(os_i2c_bus *bus, os_result res)
{
  if (res.code == OS_TIMEOUT)
    {
      bus->timeout_count = os_typed_sat_add_u32(bus->timeout_count, 1u);
    }

  if (res.domain != OS_DOMAIN_I2C)
    {
      return;
    }

  switch ((os_i2c_error_detail)res.detail)
    {
      case OS_I2C_ERR_NACK_ADDR:
        bus->nack_addr_count = os_typed_sat_add_u32(bus->nack_addr_count, 1u);
        break;
      case OS_I2C_ERR_NACK_DATA:
        bus->nack_data_count = os_typed_sat_add_u32(bus->nack_data_count, 1u);
        break;
      case OS_I2C_ERR_ARBITRATION_LOST:
        bus->arlo_count = os_typed_sat_add_u32(bus->arlo_count, 1u);
        break;
      case OS_I2C_ERR_BUS_ERROR:
        bus->berr_count = os_typed_sat_add_u32(bus->berr_count, 1u);
        break;
      case OS_I2C_ERR_CLOCK_STRETCH_TIMEOUT:
        if (res.code != OS_TIMEOUT)
          {
            bus->timeout_count = os_typed_sat_add_u32(bus->timeout_count, 1u);
          }
        break;
      default:
        break;
    }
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

      if ((m->dir != OS_I2C_DIR_WRITE && m->dir != OS_I2C_DIR_READ) ||
          (m->flags & ~known_flags) != 0u)
        {
          return i2c_res(OS_INVALID_ARGUMENT);
        }

      if ((m->flags & OS_I2C_MSG_NO_START) != 0u &&
          (i == 0u ||
           m->dir != msgs[i - 1u].dir ||
           (msgs[i - 1u].flags & OS_I2C_MSG_STOP) != 0u ||
           m->len == 0u))
        {
          return i2c_res(OS_INVALID_ARGUMENT);
        }

      if (m->len == 0u)
        {
          /* Zero-length message is only valid as a single-segment WRITE probe */
          if (msg_count != 1u || m->dir != OS_I2C_DIR_WRITE)
            {
              return i2c_res(OS_INVALID_ARGUMENT);
            }
        }
      else if ((m->dir == OS_I2C_DIR_WRITE && m->tx_buf == NULL) ||
               (m->dir == OS_I2C_DIR_READ && m->rx_buf == NULL))
        {
          return i2c_res(OS_INVALID_ARGUMENT);
        }
    }

  return OS_RESULT_OK;
}

static bool select_step_tier(const os_i2c_bus *bus,
                             uint32_t len,
                             i2c_step_tier *out_tier)
{
  uint8_t mode = bus->config.dma.tx_mode;
  const os_i2c_backend_ops *ops = bus->hw->ops;

  if (mode == OS_TRANSPORT_POLL)
    {
      *out_tier = I2C_TIER_POLL;
      return true;
    }

  if (mode == OS_TRANSPORT_IRQ)
    {
      *out_tier = I2C_TIER_IRQ;
      return true;
    }

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
  if (len <= OS_I2C_DMA_MIN_BYTES)
    {
      if (ops->step_irq != NULL)
        {
          *out_tier = I2C_TIER_IRQ;
          return true;
        }
      if (ops->step_poll != NULL)
        {
          *out_tier = I2C_TIER_POLL;
          return true;
        }
      if (len == 0u)
        {
          return false;
        }
    }

  *out_tier = I2C_TIER_DMA;
  return true;
#else
  (void)len;
  (void)ops;
  (void)out_tier;
  return false;
#endif
}

static os_result acquire_session_op(os_i2c h,
                                    bool allow_isr,
                                    uint32_t *out_abort_seq,
                                    os_i2c_bus **out_bus,
                                    os_i2c_slave_session **out_session)
{
  os_typed_msess_dev *mdev = NULL;
  os_typed_msess_node *node = NULL;

  *out_bus = NULL;
  *out_session = NULL;
  OS_TRY(os_typed_msess_acquire_op(&g_i2c_registry, h.v, OS_DOMAIN_I2C,
                                   allow_isr, false, out_abort_seq,
                                   &mdev, &node));
  *out_bus = bus_from_msess(mdev);
  *out_session = sess_from_node(node);
  return OS_RESULT_OK;
}

static void release_session_op(os_i2c_bus *bus, os_i2c_slave_session *session)
{
  os_typed_msess_release_op(&bus_priv(bus)->shared.msess, &session->base);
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
      uint32_t max_step = bus->config.dma.tx_max_step_bytes > 0u
                            ? bus->config.dma.tx_max_step_bytes
                            : UINT32_MAX;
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
      uint32_t max_step = bus->config.dma.rx_max_step_bytes > 0u
                            ? bus->config.dma.rx_max_step_bytes
                            : UINT32_MAX;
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

static os_result prepare_next_dma_step(os_i2c_bus *bus,
                                       os_i2c_step_desc *out_step,
                                       uintptr_t *out_dma_addr)
{
  uint32_t chunk_len;
  bool is_first;
  bool is_last;
  uint32_t base_flags;
  uint32_t chunk_flags = OS_I2C_STEP_NONE;

  memset(&bus->dma_seg, 0, sizeof(bus->dma_seg));
  OS_TRY(os_dma_stream_next(&bus->dma_stream, &bus->dma_seg));

  chunk_len = bus->dma_seg.length;
  if (chunk_len == 0u)
    {
      return i2c_err(OS_IO_ERROR, OS_I2C_ERR_DMA);
    }

  is_first = (bus->xfer_done == 0u);
  is_last = (bus->xfer_done + chunk_len >= bus->xfer_total);
  base_flags = bus->cur_msg_base.step_flags;

  /* Seamless cross-chunk framing: START on first, RELOAD on non-final, STOP on last */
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

static os_result complete_current_dma_step(os_i2c_bus *bus)
{
  uint32_t step = bus->step_len;

  if (bus->dma_stream_open)
    {
      OS_TRY(os_dma_stream_complete_step(&bus->dma_stream, step, true));
    }

  bus->xfer_done += step;
  bus->step_len = 0u;
  return OS_RESULT_OK;
}
#endif

/* =========================================================================
 * Shared-Bus Lifecycle Callbacks
 * =========================================================================
 */

static os_result i2c_can_open_locked(os_typed_shared_bus *shared,
                                     const os_typed_msess_node *cand)
{
  const os_i2c_slave_session *c =
    OS_CONTAINER_OF(cand, os_i2c_slave_session, base);
  const os_typed_msess_node *cur;

  for (cur = shared->msess.sessions_head; cur != NULL; cur = cur->next)
    {
      const os_i2c_slave_session *s =
        OS_CONTAINER_OF(cur, os_i2c_slave_session, base);
      if (s->slave.addr == c->slave.addr)
        {
          return i2c_res(OS_BUSY);
        }
    }

  return OS_RESULT_OK;
}

static os_result i2c_on_first_open(os_typed_shared_bus *shared,
                                   os_typed_msess_node *first_node)
{
  os_i2c_bus *bus = bus_from_shared(shared);
  irqstate_t flags;
  os_result res;

  (void)first_node;

  res = os_typed_norm_res(os_device_clock_enable(bus->dev), OS_DOMAIN_I2C);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_typed_norm_res(os_device_dma_reserve(bus->dev), OS_DOMAIN_I2C);
  if (res.code != OS_OK)
    {
      os_device_clock_disable(bus->dev);
      return res;
    }

  if (i2c_needs_irq(bus))
    {
      res = os_typed_norm_res(os_device_irq_enable(bus->dev), OS_DOMAIN_I2C);
      if (res.code != OS_OK)
        {
          os_device_dma_release(bus->dev);
          os_device_clock_disable(bus->dev);
          return res;
        }
    }

  os_typed_sem_drain(&shared->xfer_done_sem);

  flags = spin_lock_irqsave(&shared->msess.lock);
  bus->tx_count = 0u;
  bus->nack_addr_count = 0u;
  bus->nack_data_count = 0u;
  bus->arlo_count = 0u;
  bus->berr_count = 0u;
  bus->timeout_count = 0u;
  bus->recover_count = 0u;
  spin_unlock_irqrestore(&shared->msess.lock, flags);

  if (bus->config.auto_recover &&
      bus->hw->ops->is_bus_busy != NULL &&
      bus->hw->ops->recover_bus != NULL &&
      bus->hw->ops->is_bus_busy(bus->hw))
    {
      (void)bus->hw->ops->recover_bus(bus->hw, OS_DEADLINE_MS(100));
      flags = spin_lock_irqsave(&shared->msess.lock);
      bus->recover_count = os_typed_sat_add_u32(bus->recover_count, 1u);
      spin_unlock_irqrestore(&shared->msess.lock, flags);
    }

  return OS_RESULT_OK;
}

static void i2c_on_last_close(os_typed_shared_bus *shared)
{
  os_i2c_bus *bus = bus_from_shared(shared);

  if (bus->hw != NULL && bus->hw->ops != NULL)
    {
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
      cleanup_dma_stream_quiesced(bus);
#endif
      if (bus->hw->ops->shutdown != NULL)
        {
          (void)bus->hw->ops->shutdown(bus->hw);
        }
    }

  if (bus->dev != NULL)
    {
      if (i2c_needs_irq(bus))
        {
          os_device_irq_disable(bus->dev);
        }
      os_device_dma_release(bus->dev);
      os_device_clock_disable(bus->dev);
    }
}

static void i2c_hw_abort_xfer(os_typed_shared_bus *shared)
{
  i2c_sync_priv *priv = OS_CONTAINER_OF(shared, i2c_sync_priv, shared);
  os_i2c_bus *bus = bus_from_shared(shared);

  if (bus->hw != NULL && bus->hw->ops != NULL && bus->hw->ops->abort != NULL)
    {
      bus->hw->ops->abort(bus->hw);
      priv->step_hw_aborted = true;
    }
}

static void i2c_on_reset_destroy(os_typed_shared_bus *shared)
{
  i2c_sync_priv *priv = OS_CONTAINER_OF(shared, i2c_sync_priv, shared);
  os_i2c_bus *bus = bus_from_shared(shared);

  priv->step_hw_aborted = false;
  /* Preserve sync_storage: concurrent ISRs may still observe msess.lock */
  memset(bus, 0, offsetof(struct os_i2c_bus, sync_storage));
}

static const os_typed_shared_bus_ops g_i2c_bus_ops =
{
  .on_first_open    = i2c_on_first_open,
  .on_last_close    = i2c_on_last_close,
  .can_open_locked  = i2c_can_open_locked,
  .hw_abort_xfer    = i2c_hw_abort_xfer,
  .on_reset_destroy = i2c_on_reset_destroy
};

static os_result i2c_apply_register_locked(os_typed_msess_dev *msess,
                                           os_typed_msess_reg_ctx *ctx)
{
  const i2c_reg_pending *p = OS_CONTAINER_OF(ctx, i2c_reg_pending, base);
  os_i2c_bus *bus = p->bus;

  if (!__atomic_load_n(&msess->initialized, __ATOMIC_RELAXED))
    {
      memset(bus, 0, offsetof(struct os_i2c_bus, sync_storage));
    }

  bus_priv(bus)->step_hw_aborted = false;
  bus->dev = p->dev;
  bus->hw = p->hw;
  bus->config = *p->fcfg;
  return OS_RESULT_OK;
}

/* =========================================================================
 * Backend Registration, ISR Completion & Family Reset
 * =========================================================================
 */

void os_i2c_family_reset(void)
{
  if (os_typed_in_bad_thread_context())
    {
      return;
    }

  os_typed_msess_family_reset(&g_i2c_registry);
}

os_i2c_bus *os_i2c_backend_register(const os_device_desc *dev,
                                    os_i2c_backend *hw)
{
  os_i2c_dev *idev;
  os_i2c_bus *bus;
  const os_i2c_family_config_t *fcfg;
  const os_i2c_backend_ops *ops;
  i2c_reg_pending pending;
  os_result res;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_I2C || hw == NULL || hw->ops == NULL)
    {
      return NULL;
    }

  if (os_typed_in_bad_thread_context())
    {
      return NULL;
    }

  ops = hw->ops;
  if (ops->shutdown == NULL)
    {
      return NULL;
    }

  fcfg = (const os_i2c_family_config_t *)(uintptr_t)dev->family_config;
  if (fcfg->speed_hz == 0u ||
      fcfg->dma.tx_mode > OS_TRANSPORT_DMA ||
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
  else if (ops->step_dma == NULL || ops->abort == NULL)
    {
      return NULL;
    }

  idev = (os_i2c_dev *)(uintptr_t)dev->runtime;
  bus = &idev->bus;

  pending.base._tag = 0u;
  pending.bus = bus;
  pending.dev = dev;
  pending.hw = hw;
  pending.fcfg = fcfg;

  res = os_typed_shared_bus_register_or_update(&g_i2c_registry,
                                               &bus_priv(bus)->shared,
                                               &g_i2c_bus_ops,
                                               fcfg->max_sessions,
                                               OS_DOMAIN_I2C,
                                               i2c_apply_register_locked,
                                               &pending.base);

  return res.code == OS_OK ? bus : NULL;
}

void os_i2c_backend_step_done(os_i2c_bus *bus, os_result status)
{
  if (bus == NULL)
    {
      return;
    }

  os_typed_shared_bus_xfer_done(&bus_priv(bus)->shared, status);
}

/* =========================================================================
 * Public Session Lifecycle, Recovery & Diagnostics
 * =========================================================================
 */

os_result os_i2c_open_device(const struct os_device_desc *bus_dev,
                             const os_i2c_slave_config *slave,
                             os_i2c *out)
{
  os_i2c_dev *idev;
  os_i2c_bus *bus;
  os_typed_shared_bus *shared;
  os_i2c_slave_session *session;
  uint32_t handle_u32 = 0u;
  os_result res;

  if (out != NULL)
    {
      *out = OS_I2C_INVALID;
    }
  if (bus_dev == NULL || out == NULL || !valid_slave_config(slave))
    {
      return i2c_res(OS_INVALID_ARGUMENT);
    }
  if (os_typed_in_bad_thread_context())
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

  idev = (os_i2c_dev *)(uintptr_t)bus_dev->runtime;
  bus = &idev->bus;
  shared = &bus_priv(bus)->shared;

  if (!__atomic_load_n(&shared->msess.initialized, __ATOMIC_ACQUIRE))
    {
      return i2c_res(OS_UNAVAILABLE);
    }

  session = (os_i2c_slave_session *)os_typed_zalloc(sizeof(*session));
  if (session == NULL)
    {
      return i2c_res(OS_NO_MEMORY);
    }

  session->slave = *slave;
  res = os_typed_msess_open(&g_i2c_registry, &shared->msess,
                            &session->base, &handle_u32);
  if (res.code != OS_OK)
    {
      os_typed_free(session);
      return res;
    }

  out->v = handle_u32;
  return OS_RESULT_OK;
}

os_result os_i2c_open(const os_i2c_alias *alias,
                      const os_i2c_slave_config *slave,
                      os_i2c *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_I2C_INVALID;
    }
  if (alias == NULL || out == NULL)
    {
      return i2c_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_I2C, OS_DOMAIN_I2C, &dev));
  return os_i2c_open_device(dev, slave, out);
}

os_result os_i2c_open_path(const char *path,
                           const os_i2c_slave_config *slave,
                           os_i2c *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_I2C_INVALID;
    }
  if (out == NULL)
    {
      return i2c_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_I2C,
                                       OS_DOMAIN_I2C, &dev));
  return os_i2c_open_device(dev, slave, out);
}

os_result os_i2c_abort(os_i2c i2c)
{
  return os_typed_msess_abort(&g_i2c_registry, i2c.v, OS_DOMAIN_I2C);
}

os_result os_i2c_close(os_i2c i2c, os_deadline deadline)
{
  if (os_typed_in_bad_thread_context())
    {
      return i2c_res(OS_INVALID_CONTEXT);
    }

  return os_typed_msess_close(&g_i2c_registry, i2c.v, deadline, OS_DOMAIN_I2C);
}

os_result os_i2c_recover_bus(os_i2c i2c, os_deadline deadline)
{
  os_i2c_bus *bus = NULL;
  os_i2c_slave_session *session = NULL;
  os_typed_shared_bus *shared;
  uint32_t start_abort_seq = 0u;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return i2c_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_session_op(i2c, false, &start_abort_seq, &bus, &session));
  if (bus->hw->ops->recover_bus == NULL)
    {
      release_session_op(bus, session);
      return i2c_res(OS_UNSUPPORTED);
    }

  shared = &bus_priv(bus)->shared;
  res = os_typed_shared_bus_acquire_gate(shared, &session->base,
                                         start_abort_seq, deadline,
                                         OS_DOMAIN_I2C);
  if (res.code != OS_OK)
    {
      release_session_op(bus, session);
      return res;
    }

  res = os_typed_norm_res(bus->hw->ops->recover_bus(bus->hw, deadline),
                          OS_DOMAIN_I2C);
  flags = spin_lock_irqsave(&shared->msess.lock);
  bus->recover_count = os_typed_sat_add_u32(bus->recover_count, 1u);
  spin_unlock_irqrestore(&shared->msess.lock, flags);

  os_typed_shared_bus_release_gate(shared);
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

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(i2c, true, NULL, &bus, &session));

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
  os_typed_shared_bus *shared;
  irqstate_t flags;
  bool active;
  bool hw_busy = false;

  if (out == NULL)
    {
      return i2c_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(i2c, true, NULL, &bus, &session));
  shared = &bus_priv(bus)->shared;

  flags = spin_lock_irqsave(&shared->msess.lock);
  out->tx_count = bus->tx_count;
  out->nack_addr_count = bus->nack_addr_count;
  out->nack_data_count = bus->nack_data_count;
  out->arlo_count = bus->arlo_count;
  out->berr_count = bus->berr_count;
  out->timeout_count = bus->timeout_count;
  out->recover_count = bus->recover_count;
  active = shared->xfer_active || os_typed_fifo_gate_is_locked(&shared->gate);
  spin_unlock_irqrestore(&shared->msess.lock, flags);

  if (bus->hw->ops->is_bus_busy != NULL)
    {
      hw_busy = bus->hw->ops->is_bus_busy(bus->hw);
    }

  out->bus_busy = active || hw_busy;
  release_session_op(bus, session);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Pre-Recovery, Three-Tier Message Execution & Failure Handling
 * =========================================================================
 */

static os_result i2c_pre_recover(os_i2c_bus *bus, os_deadline deadline)
{
  os_typed_shared_bus *shared = &bus_priv(bus)->shared;
  irqstate_t flags;
  os_result rres;

  if (bus->hw->ops->is_bus_busy == NULL || !bus->hw->ops->is_bus_busy(bus->hw))
    {
      return OS_RESULT_OK;
    }

  if (!bus->config.auto_recover || bus->hw->ops->recover_bus == NULL)
    {
      return i2c_err(OS_IO_ERROR, OS_I2C_ERR_BUS_STUCK);
    }

  rres = os_typed_norm_res(bus->hw->ops->recover_bus(bus->hw, deadline),
                           OS_DOMAIN_I2C);
  flags = spin_lock_irqsave(&shared->msess.lock);
  bus->recover_count = os_typed_sat_add_u32(bus->recover_count, 1u);
  if (rres.code != OS_OK)
    {
      record_i2c_error_locked(bus, rres);
    }
  spin_unlock_irqrestore(&shared->msess.lock, flags);

  if (rres.code != OS_OK)
    {
      return rres;
    }

  return bus->hw->ops->is_bus_busy(bus->hw)
           ? i2c_err(OS_IO_ERROR, OS_I2C_ERR_BUS_STUCK)
           : OS_RESULT_OK;
}

static os_result i2c_exec_msg_poll(os_i2c_bus *bus,
                                   os_i2c_slave_session *session,
                                   const os_i2c_step_desc *step,
                                   const os_i2c_msg *msg,
                                   uint32_t start_abort_seq,
                                   os_deadline deadline,
                                   bool *wire_open)
{
  os_typed_shared_bus *shared = &bus_priv(bus)->shared;
  os_result res;

  OS_TRY(os_typed_shared_bus_begin_poll(shared, &session->base,
                                        start_abort_seq));
  *wire_open = true;
  res = bus->hw->ops->step_poll(
    bus->hw,
    step,
    msg->dir == OS_I2C_DIR_WRITE ? msg->tx_buf : NULL,
    msg->dir == OS_I2C_DIR_READ ? msg->rx_buf : NULL,
    deadline,
    os_typed_shared_bus_poll_abort_ptr(shared));
  return os_typed_shared_bus_finish_poll(shared, &session->base,
                                         start_abort_seq, res);
}

static os_result i2c_exec_msg_irq(os_i2c_bus *bus,
                                  os_i2c_slave_session *session,
                                  const os_i2c_step_desc *step,
                                  const os_i2c_msg *msg,
                                  uint32_t start_abort_seq,
                                  os_deadline deadline,
                                  bool *wire_open)
{
  os_typed_shared_bus *shared = &bus_priv(bus)->shared;
  os_result res;

  OS_TRY(os_typed_shared_bus_begin_step(shared, &session->base,
                                        start_abort_seq));
  *wire_open = true;
  res = os_typed_norm_res(
    bus->hw->ops->step_irq(
      bus->hw,
      step,
      msg->dir == OS_I2C_DIR_WRITE ? msg->tx_buf : NULL,
      msg->dir == OS_I2C_DIR_READ ? msg->rx_buf : NULL),
    OS_DOMAIN_I2C);
  if (res.code != OS_OK)
    {
      os_typed_shared_bus_cancel_step(shared);
      return res;
    }

  return os_typed_shared_bus_wait_step(shared, &session->base,
                                       start_abort_seq, deadline);
}

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
static os_result i2c_exec_msg_dma(os_i2c_bus *bus,
                                  os_i2c_slave_session *session,
                                  const os_i2c_step_desc *step,
                                  const os_i2c_msg *msg,
                                  uint32_t start_abort_seq,
                                  os_deadline deadline,
                                  bool *wire_open)
{
  os_typed_shared_bus *shared = &bus_priv(bus)->shared;
  os_result res;

  OS_TRY(setup_i2c_dma_stream(bus, step, msg));

  /* Drive DMA stream stepping in thread context; on failure i2c_handle_fail()
   * aborts hardware first and then calls cleanup_dma_stream_quiesced().
   */
  while (bus->xfer_done < bus->xfer_total)
    {
      os_i2c_step_desc dma_step;
      uintptr_t dma_addr = 0u;

      if (os_typed_shared_bus_is_aborted(shared, &session->base,
                                         start_abort_seq))
        {
          return i2c_res(OS_CANCELLED);
        }

      OS_TRY(prepare_next_dma_step(bus, &dma_step, &dma_addr));
      OS_TRY(os_typed_shared_bus_begin_step(shared, &session->base,
                                            start_abort_seq));
      *wire_open = true;
      res = os_typed_norm_res(
        bus->hw->ops->step_dma(bus->hw, &dma_step, dma_addr),
        OS_DOMAIN_I2C);
      if (res.code != OS_OK)
        {
          os_typed_shared_bus_cancel_step(shared);
          return res;
        }

      OS_TRY(os_typed_shared_bus_wait_step(shared, &session->base,
                                           start_abort_seq, deadline));
      OS_TRY(os_typed_norm_res(complete_current_dma_step(bus), OS_DOMAIN_I2C));
    }

  cleanup_dma_stream_quiesced(bus);
  return OS_RESULT_OK;
}
#endif

static void i2c_handle_fail(os_i2c_bus *bus, bool wire_open, os_result res)
{
  i2c_sync_priv *priv = bus_priv(bus);
  os_typed_shared_bus *shared = &priv->shared;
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
  bool registered;
  irqstate_t flags;

  if (!priv->step_hw_aborted && need_abort && bus->hw->ops->abort != NULL)
    {
      bus->hw->ops->abort(bus->hw);
      bus_busy = (bus->hw->ops->is_bus_busy != NULL) &&
                 bus->hw->ops->is_bus_busy(bus->hw);
    }

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
  cleanup_dma_stream_quiesced(bus);
#endif

  flags = spin_lock_irqsave(&shared->msess.lock);
  record_i2c_error_locked(bus, res);
  registered = shared->msess.registered;
  spin_unlock_irqrestore(&shared->msess.lock, flags);

  /* Recover mid-transaction TIMEOUT/ARLO/BERR/stuck-bus without replaying.
   * Skip the 50 ms recovery on OS_CANCELLED or reset so abort/close/reset
   * complete promptly; the next transfer's i2c_pre_recover() handles it.
   */
  if (need_abort &&
      bus_busy &&
      res.code != OS_CANCELLED &&
      registered &&
      bus->config.auto_recover &&
      bus->hw->ops->recover_bus != NULL)
    {
      (void)bus->hw->ops->recover_bus(bus->hw, OS_DEADLINE_MS(50));
      flags = spin_lock_irqsave(&shared->msess.lock);
      bus->recover_count = os_typed_sat_add_u32(bus->recover_count, 1u);
      spin_unlock_irqrestore(&shared->msess.lock, flags);
    }
}

os_result os_i2c_transfer(os_i2c i2c,
                          const os_i2c_msg *msgs,
                          uint32_t msg_count,
                          os_deadline deadline)
{
  os_i2c_bus *bus = NULL;
  os_i2c_slave_session *session = NULL;
  i2c_sync_priv *priv;
  os_typed_shared_bus *shared;
  i2c_step_tier zero_tier = I2C_TIER_POLL;
  uint32_t start_abort_seq = 0u;
  bool wire_open = false;
  irqstate_t flags;
  os_result res;
  uint32_t s;

  if (os_typed_in_bad_thread_context())
    {
      return i2c_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(validate_msgs(msgs, msg_count));
  OS_TRY(acquire_session_op(i2c, false, &start_abort_seq, &bus, &session));
  priv = bus_priv(bus);
  shared = &priv->shared;

  if (msgs[0].len == 0u && !select_step_tier(bus, 0u, &zero_tier))
    {
      release_session_op(bus, session);
      return i2c_res(OS_UNSUPPORTED);
    }

  for (s = 0u; s < msg_count; s++)
    {
      if (msgs[s].len == 0u)
        {
          continue;
        }
      res = os_dma_check_cpu_access(
        msgs[s].dir == OS_I2C_DIR_WRITE ? (uintptr_t)msgs[s].tx_buf
                                        : (uintptr_t)msgs[s].rx_buf,
        (size_t)msgs[s].len,
        msgs[s].dir == OS_I2C_DIR_WRITE ? OS_MEMORY_ACCESS_READ
                                        : OS_MEMORY_ACCESS_WRITE);
      if (res.code != OS_OK)
        {
          release_session_op(bus, session);
          return res;
        }
    }

  res = os_typed_shared_bus_acquire_gate(shared, &session->base,
                                         start_abort_seq, deadline,
                                         OS_DOMAIN_I2C);
  if (res.code != OS_OK)
    {
      if (res.code == OS_TIMEOUT)
        {
          flags = spin_lock_irqsave(&shared->msess.lock);
          bus->timeout_count = os_typed_sat_add_u32(bus->timeout_count, 1u);
          spin_unlock_irqrestore(&shared->msess.lock, flags);
        }
      release_session_op(bus, session);
      return res;
    }

  res = i2c_pre_recover(bus, deadline);
  if (res.code != OS_OK)
    {
      os_typed_shared_bus_release_gate(shared);
      release_session_op(bus, session);
      return res;
    }

  priv->step_hw_aborted = false;

  for (s = 0u; s < msg_count; s++)
    {
      const os_i2c_msg *m = &msgs[s];
      bool has_start = (s == 0u) || ((m->flags & OS_I2C_MSG_NO_START) == 0u);
      bool next_no_start = (s + 1u < msg_count) &&
                           ((msgs[s + 1u].flags & OS_I2C_MSG_NO_START) != 0u);
      bool has_stop = (s + 1u == msg_count) ||
                      ((m->flags & OS_I2C_MSG_STOP) != 0u);
      os_i2c_step_desc step;
      i2c_step_tier tier = zero_tier;

      step.addr = session->slave.addr;
      step.dir = m->dir;
      step.step_flags = (has_start ? (uint32_t)OS_I2C_STEP_START : 0u) |
                        (next_no_start ? (uint32_t)OS_I2C_STEP_RELOAD : 0u) |
                        (has_stop ? (uint32_t)OS_I2C_STEP_STOP : 0u);
      step.len = m->len;

      if (m->len > 0u)
        {
          (void)select_step_tier(bus, m->len, &tier);
        }

      if (tier == I2C_TIER_POLL)
        {
          res = i2c_exec_msg_poll(bus, session, &step, m,
                                  start_abort_seq, deadline, &wire_open);
        }
      else if (tier == I2C_TIER_DMA)
        {
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
          res = i2c_exec_msg_dma(bus, session, &step, m,
                                 start_abort_seq, deadline, &wire_open);
#else
          res = i2c_res(OS_UNSUPPORTED);
#endif
        }
      else
        {
          res = i2c_exec_msg_irq(bus, session, &step, m,
                                 start_abort_seq, deadline, &wire_open);
        }

      if (res.code != OS_OK)
        {
          res = os_typed_norm_res(res, OS_DOMAIN_I2C);
          i2c_handle_fail(bus, wire_open, res);
          os_typed_shared_bus_release_gate(shared);
          release_session_op(bus, session);
          return res;
        }

      if (has_stop)
        {
          wire_open = false;
        }
    }

  flags = spin_lock_irqsave(&shared->msess.lock);
  bus->tx_count = os_typed_sat_add_u32(bus->tx_count, 1u);
  spin_unlock_irqrestore(&shared->msess.lock, flags);

  os_typed_shared_bus_release_gate(shared);
  release_session_op(bus, session);
  return OS_RESULT_OK;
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
  os_i2c_msg msg =
  {
    .dir = OS_I2C_DIR_WRITE,
    .flags = OS_I2C_MSG_STOP,
    .tx_buf = tx_buf,
    .rx_buf = NULL,
    .len = len
  };

  if (tx_buf == NULL || len == 0u)
    {
      return i2c_res(OS_INVALID_ARGUMENT);
    }

  return os_i2c_transfer(i2c, &msg, 1u, deadline);
}

os_result os_i2c_read(os_i2c i2c,
                      uint8_t *rx_buf,
                      uint32_t len,
                      os_deadline deadline)
{
  os_i2c_msg msg =
  {
    .dir = OS_I2C_DIR_READ,
    .flags = OS_I2C_MSG_STOP,
    .tx_buf = NULL,
    .rx_buf = rx_buf,
    .len = len
  };

  if (rx_buf == NULL || len == 0u)
    {
      return i2c_res(OS_INVALID_ARGUMENT);
    }

  return os_i2c_transfer(i2c, &msg, 1u, deadline);
}

os_result os_i2c_write_read(os_i2c i2c,
                            const uint8_t *tx_buf,
                            uint32_t tx_len,
                            uint8_t *rx_buf,
                            uint32_t rx_len,
                            os_deadline deadline)
{
  os_i2c_msg msgs[2] =
  {
    {
      .dir = OS_I2C_DIR_WRITE,
      .flags = OS_I2C_MSG_NONE,
      .tx_buf = tx_buf,
      .rx_buf = NULL,
      .len = tx_len
    },
    {
      .dir = OS_I2C_DIR_READ,
      .flags = OS_I2C_MSG_STOP,
      .tx_buf = NULL,
      .rx_buf = rx_buf,
      .len = rx_len
    }
  };

  if (tx_buf == NULL || tx_len == 0u || rx_buf == NULL || rx_len == 0u)
    {
      return i2c_res(OS_INVALID_ARGUMENT);
    }

  return os_i2c_transfer(i2c, msgs, 2u, deadline);
}
