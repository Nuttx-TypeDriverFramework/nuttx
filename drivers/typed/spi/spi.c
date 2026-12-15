#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/shared_bus.h>
#include <drivers/typed/platform/platform_internal.h>

#include <nuttx/typed/backend/spi.h>
#include <nuttx/typed/backend/spi_storage.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/spi.h>
#include <string.h>

typedef struct os_spi_slave_session
{
  os_typed_msess_node base; /* First member: intrusive multi-session node */
  os_spi_slave_config slave;
} os_spi_slave_session;

typedef struct spi_sync_priv
{
  os_typed_shared_bus shared; /* First member: msess + fifo_gate + xfer sync */
} spi_sync_priv;

typedef struct spi_reg_pending
{
  os_typed_cb_ctx               base;
  os_spi_bus                   *bus;
  const os_device_desc         *dev;
  os_spi_backend               *hw;
  const os_spi_family_config_t *fcfg;
} spi_reg_pending;

_Static_assert(sizeof(os_spi) == 4u,
               "os_spi handle must be 4 bytes");
_Static_assert(offsetof(os_spi_slave_session, base) == 0u,
               "os_spi_slave_session.base must be first member");
_Static_assert(offsetof(spi_sync_priv, shared) == 0u,
               "spi_sync_priv.shared must be first member");
_Static_assert(sizeof(spi_sync_priv) <=
               sizeof(((struct os_spi_bus *)0)->sync_storage),
               "os_spi_bus.sync_storage too small for spi_sync_priv");
_Static_assert(_Alignof(spi_sync_priv) <= _Alignof(uint64_t),
               "os_spi_bus.sync_storage alignment mismatch");

static os_typed_msess_registry g_spi_registry = OS_TYPED_MSESS_REGISTRY_INIT;

static inline os_result spi_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_SPI, 0u, 0u);
}

static inline spi_sync_priv *bus_priv(os_spi_bus *bus)
{
  return (spi_sync_priv *)(uintptr_t)bus->sync_storage;
}

static inline os_spi_bus *bus_from_shared(os_typed_shared_bus *shared)
{
  spi_sync_priv *priv = OS_CONTAINER_OF(shared, spi_sync_priv, shared);
  return (os_spi_bus *)(uintptr_t)((uintptr_t)priv -
                                   offsetof(struct os_spi_bus, sync_storage));
}

static inline os_spi_bus *bus_from_msess(os_typed_msess_dev *msess)
{
  return bus_from_shared(os_typed_shared_bus_from_msess(msess));
}

static inline os_spi_slave_session *sess_from_node(os_typed_msess_node *node)
{
  return OS_CONTAINER_OF(node, os_spi_slave_session, base);
}

static inline bool spi_needs_irq(const os_spi_bus *bus)
{
  return bus->config.dma.tx_mode != OS_TRANSPORT_POLL;
}

static bool valid_slave_config(const os_spi_slave_config *slave)
{
  if (slave == NULL || slave->max_hz == 0u || slave->mode > OS_SPI_MODE_3)
    {
      return false;
    }

  return slave->bits_per_word == 0u ||
         slave->bits_per_word == 8u ||
         slave->bits_per_word == 16u;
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

static os_spi_slave_config spi_effective_slave(
  const os_spi_bus *bus,
  const os_spi_slave_session *s)
{
  os_spi_slave_config cfg = s->slave;

  if (bus->config.max_hz != 0u &&
      (cfg.max_hz == 0u || cfg.max_hz > bus->config.max_hz))
    {
      cfg.max_hz = bus->config.max_hz;
    }

  return cfg;
}

static os_result check_spi_cpu_access(const uint8_t *tx_buf,
                                      const uint8_t *rx_buf,
                                      uint32_t len)
{
  if (tx_buf != NULL)
    {
      OS_TRY(os_dma_check_cpu_access((uintptr_t)tx_buf, (size_t)len,
                                     OS_MEMORY_ACCESS_READ));
    }

  if (rx_buf != NULL)
    {
      OS_TRY(os_dma_check_cpu_access((uintptr_t)rx_buf, (size_t)len,
                                     OS_MEMORY_ACCESS_WRITE));
    }

  return OS_RESULT_OK;
}

static os_result acquire_session_op(os_spi h,
                                    bool allow_isr,
                                    uint32_t *out_abort_seq,
                                    os_spi_bus **out_bus,
                                    os_spi_slave_session **out_session)
{
  os_typed_msess_dev *mdev = NULL;
  os_typed_msess_node *node = NULL;

  *out_bus = NULL;
  *out_session = NULL;
  OS_TRY(os_typed_msess_acquire_op(&g_spi_registry, h.v, OS_DOMAIN_SPI,
                                   allow_isr, false, out_abort_seq,
                                   &mdev, &node));
  *out_bus = bus_from_msess(mdev);
  *out_session = sess_from_node(node);
  return OS_RESULT_OK;
}

static void release_session_op(os_spi_bus *bus, os_spi_slave_session *session)
{
  os_typed_msess_release_op(&bus_priv(bus)->shared.gate_dev.msess,
                            &session->base);
}

#ifdef CONFIG_OS_DMA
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
  bus->step_len = 0u;
}

static os_result spi_clamp_tx_bounce_cap(const os_spi_bus *bus,
                                         uint16_t tx_align,
                                         uint32_t *io_max_step)
{
  uint32_t max_tx_blk = os_dma_max_bounce_block(bus->config.dma.tx_master_id);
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

  if (tx_cap < *io_max_step)
    {
      *io_max_step = tx_cap;
    }

  return OS_RESULT_OK;
}

static os_result setup_spi_dma_streams(os_spi_bus *bus,
                                       const uint8_t *tx_buf,
                                       uint8_t *rx_buf,
                                       uint32_t len)
{
  uint32_t tx_max = bus->config.dma.tx_max_step_bytes > 0u
                      ? bus->config.dma.tx_max_step_bytes
                      : UINT32_MAX;
  uint32_t rx_max = bus->config.dma.rx_max_step_bytes > 0u
                      ? bus->config.dma.rx_max_step_bytes
                      : UINT32_MAX;
  uint32_t max_step = tx_max < rx_max ? tx_max : rx_max;
  bool allow_bounce = bus->config.dma.allow_bounce;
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
          uint32_t rx_head;
          uint16_t tx_align = bus->config.dma.tx_align_bytes > 1u
                                ? bus->config.dma.tx_align_bytes
                                : 1u;
          bool tx_bounces;

          /* Reuse bus->rx_stream / bus->tx_stream as zero-stack probe scratch */
          memset(&bus->rx_stream, 0, sizeof(bus->rx_stream));
          OS_TRY(os_dma_stream_init_rx(&bus->rx_stream,
                                       bus->config.dma.rx_master_id,
                                       rx_buf,
                                       len,
                                       bus->config.dma.rx_align_bytes,
                                       max_step,
                                       allow_bounce));
          rx_head = bus->rx_stream.mid_start;
          os_dma_stream_close(&bus->rx_stream);

          memset(&bus->tx_stream, 0, sizeof(bus->tx_stream));
          OS_TRY(os_dma_stream_init_tx(&bus->tx_stream,
                                       bus->config.dma.tx_master_id,
                                       tx_buf,
                                       len,
                                       bus->config.dma.tx_align_bytes,
                                       tx_max,
                                       allow_bounce));
          tx_bounces = (bus->tx_stream.mid_start > 0u ||
                        bus->tx_stream.mid_end < len);
          os_dma_stream_close(&bus->tx_stream);

          if (tx_bounces || (tx_align > 1u && (rx_head % tx_align) != 0u))
            {
              if (!allow_bounce)
                {
                  return os_typed_res(OS_ALIGNMENT_ERROR, OS_DOMAIN_MEMORY,
                                      0u, 0u);
                }
              OS_TRY(spi_clamp_tx_bounce_cap(bus, tx_align, &max_step));
            }
          else if (tx_align > 1u && len > max_step &&
                   (max_step % tx_align) != 0u)
            {
              if (max_step >= tx_align)
                {
                  max_step = (max_step / tx_align) * tx_align;
                }
              else if (!allow_bounce)
                {
                  return os_typed_res(OS_ALIGNMENT_ERROR, OS_DOMAIN_MEMORY,
                                      0u, 0u);
                }
              else
                {
                  OS_TRY(spi_clamp_tx_bounce_cap(bus, tx_align, &max_step));
                }
            }
        }
      else
        {
          OS_TRY(os_dma_prepare_fixed_byte(bus->config.dma.tx_master_id,
                                           OS_DMA_DIR_TX,
                                           NULL,
                                           0u,
                                           0xFFu,
                                           bus->config.dma.tx_align_bytes,
                                           &bus->dummy_tx_bus_addr,
                                           &bus->dummy_tx_map));
        }

      memset(&bus->rx_stream, 0, sizeof(bus->rx_stream));
      res = os_dma_stream_init_rx(&bus->rx_stream,
                                  bus->config.dma.rx_master_id,
                                  rx_buf,
                                  len,
                                  bus->config.dma.rx_align_bytes,
                                  max_step,
                                  allow_bounce);
      if (res.code != OS_OK)
        {
          cleanup_dma_mappings_quiesced(bus);
          return res;
        }
      bus->rx_stream_open = true;
      return OS_RESULT_OK;
    }

  OS_TRY(os_dma_prepare_fixed_byte(bus->config.dma.rx_master_id,
                                   OS_DMA_DIR_RX,
                                   NULL,
                                   0u,
                                   0x00u,
                                   bus->config.dma.rx_align_bytes,
                                   &bus->dummy_rx_bus_addr,
                                   &bus->dummy_rx_map));

  memset(&bus->tx_stream, 0, sizeof(bus->tx_stream));
  res = os_dma_stream_init_tx(&bus->tx_stream,
                              bus->config.dma.tx_master_id,
                              tx_buf,
                              len,
                              bus->config.dma.tx_align_bytes,
                              max_step,
                              allow_bounce);
  if (res.code != OS_OK)
    {
      cleanup_dma_mappings_quiesced(bus);
      return res;
    }
  bus->tx_stream_open = true;
  return OS_RESULT_OK;
}

static os_result prepare_next_dma_step(os_spi_bus *bus,
                                       uintptr_t *out_tx_addr,
                                       bool *out_tx_inc,
                                       uintptr_t *out_rx_addr,
                                       bool *out_rx_inc,
                                       uint32_t *out_step,
                                       bool *out_is_last)
{
  uint32_t step;
  uintptr_t tx_addr;
  uintptr_t rx_addr;
  bool tx_inc;
  bool rx_inc;
  os_result res;

  if (bus->rx_stream_open)
    {
      memset(&bus->rx_seg, 0, sizeof(bus->rx_seg));
      OS_TRY(os_dma_stream_next(&bus->rx_stream, &bus->rx_seg));
      step = bus->rx_seg.length;
      rx_addr = bus->rx_seg.bus_addr;
      rx_inc = true;

      if (bus->xfer_tx_buf != NULL)
        {
          memset(&bus->tx_seg, 0, sizeof(bus->tx_seg));
          OS_TRY(os_dma_prepare_tx(bus->config.dma.tx_master_id,
                                   bus->xfer_tx_buf + bus->xfer_done,
                                   step,
                                   bus->config.dma.tx_align_bytes,
                                   bus->config.dma.allow_bounce,
                                   &bus->duplex_tx_map));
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
      OS_TRY(os_dma_stream_next(&bus->tx_stream, &bus->tx_seg));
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

/* =========================================================================
 * Shared-Bus Lifecycle Callbacks
 * =========================================================================
 */

static os_result spi_can_open_locked(os_typed_shared_bus *shared,
                                     const os_typed_msess_node *cand)
{
  os_spi_bus *bus = bus_from_shared(shared);
  const os_spi_slave_session *c =
    OS_CONTAINER_OF(cand, os_spi_slave_session, base);
  const os_typed_msess_node *cur;

  if (c->slave.cs_id == OS_SPI_CS_NONE)
    {
      return OS_RESULT_OK;
    }

  if (bus->hw == NULL || bus->hw->ops == NULL || bus->hw->ops->set_cs == NULL)
    {
      return spi_res(OS_UNSUPPORTED);
    }

  for (cur = shared->gate_dev.msess.sessions_head; cur != NULL; cur = cur->next)
    {
      const os_spi_slave_session *s =
        OS_CONTAINER_OF(cur, os_spi_slave_session, base);
      if (s->slave.cs_id == c->slave.cs_id)
        {
          return spi_res(OS_BUSY);
        }
    }

  return OS_RESULT_OK;
}

static os_result spi_on_first_open(os_typed_shared_bus *shared,
                                   os_typed_msess_node *first_node)
{
  os_spi_bus *bus = bus_from_shared(shared);
  os_spi_slave_session *first = sess_from_node(first_node);
  os_spi_slave_config eff_slave = spi_effective_slave(bus, first);
  uint32_t actual_hz = 0u;
  irqstate_t flags;
  os_result res;

  res = os_typed_norm_res(os_device_clock_enable(bus->dev), OS_DOMAIN_SPI);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_typed_norm_res(os_device_dma_reserve(bus->dev), OS_DOMAIN_SPI);
  if (res.code != OS_OK)
    {
      os_device_clock_disable(bus->dev);
      return res;
    }

  res = os_typed_norm_res(
    bus->hw->ops->configure(bus->hw, &eff_slave, &actual_hz),
    OS_DOMAIN_SPI);
  if (res.code != OS_OK)
    {
      os_device_dma_release(bus->dev);
      os_device_clock_disable(bus->dev);
      return res;
    }

  if (spi_needs_irq(bus))
    {
      res = os_typed_norm_res(os_device_irq_enable(bus->dev), OS_DOMAIN_SPI);
      if (res.code != OS_OK)
        {
          os_result sres = (bus->hw->ops->shutdown != NULL)
                             ? os_typed_norm_res(
                                 bus->hw->ops->shutdown(bus->hw),
                                 OS_DOMAIN_SPI)
                             : OS_RESULT_OK;
          os_typed_msess_set_quarantined(&shared->gate_dev.msess,
                                         sres.code != OS_OK);
          if (sres.code == OS_OK)
            {
              os_device_dma_release(bus->dev);
              os_device_clock_disable(bus->dev);
            }
          return res;
        }
    }

  os_typed_sem_drain(&shared->xfer_done_sem);

  flags = spin_lock_irqsave(&shared->gate_dev.msess.lock);
  bus->applied_slave = eff_slave;
  bus->actual_hz = actual_hz;
  bus->tx_bytes = 0u;
  bus->rx_bytes = 0u;
  bus->transfers = 0u;
  bus->error_count = 0u;
  bus->has_applied_slave = true;
  spin_unlock_irqrestore(&shared->gate_dev.msess.lock, flags);
  return OS_RESULT_OK;
}

static void spi_on_last_close(os_typed_shared_bus *shared)
{
  os_spi_bus *bus = bus_from_shared(shared);
  os_result sres = OS_RESULT_OK;
  irqstate_t flags;

  flags = spin_lock_irqsave(&shared->gate_dev.msess.lock);
  bus->has_applied_slave = false;
  spin_unlock_irqrestore(&shared->gate_dev.msess.lock, flags);

  if (bus->dev != NULL && spi_needs_irq(bus))
    {
      os_device_irq_disable(bus->dev);
      (void)os_device_irq_synchronize_all(bus->dev);
    }

  if (bus->hw != NULL && bus->hw->ops != NULL &&
      bus->hw->ops->shutdown != NULL)
    {
      sres = os_typed_norm_res(bus->hw->ops->shutdown(bus->hw), OS_DOMAIN_SPI);
    }

  os_typed_msess_set_quarantined(&shared->gate_dev.msess, sres.code != OS_OK);

  if (sres.code != OS_OK)
    {
      return;
    }

#ifdef CONFIG_OS_DMA
  if (bus->hw != NULL && bus->hw->ops != NULL)
    {
      cleanup_dma_mappings_quiesced(bus);
    }
#endif

  if (bus->dev != NULL)
    {
      os_device_dma_release(bus->dev);
      os_device_clock_disable(bus->dev);
    }
}

static void spi_hw_abort_xfer(os_typed_shared_bus *shared)
{
  os_spi_bus *bus = bus_from_shared(shared);

  if (bus->hw != NULL && bus->hw->ops != NULL && bus->hw->ops->abort != NULL)
    {
      bus->hw->ops->abort(bus->hw);
    }
}

static void spi_on_reset_destroy(os_typed_shared_bus *shared)
{
  os_spi_bus *bus = bus_from_shared(shared);

  if (bus->hw != NULL &&
      !os_typed_msess_is_quarantined(&shared->gate_dev.msess))
    {
      __atomic_store_n(&bus->hw->owner, NULL, __ATOMIC_RELEASE);
    }

  /* Preserve sync_storage (incl. msess.lock and sticky hw_quarantined). */
  memset(bus, 0, offsetof(struct os_spi_bus, sync_storage));
}

static const os_typed_shared_bus_ops g_spi_bus_ops =
{
  .on_first_open    = spi_on_first_open,
  .on_last_close    = spi_on_last_close,
  .can_open_locked  = spi_can_open_locked,
  .hw_abort_xfer    = spi_hw_abort_xfer,
  .on_reset_destroy = spi_on_reset_destroy
};

static os_result spi_apply_register_locked(os_typed_msess_dev *msess,
                                           os_typed_cb_ctx *ctx,
                                           bool is_rereg)
{
  const spi_reg_pending *p = OS_CONTAINER_OF(ctx, spi_reg_pending, base);
  os_spi_bus *bus = p->bus;
  os_spi_bus *cur_owner;

  (void)msess;
  cur_owner = __atomic_load_n(&p->hw->owner, __ATOMIC_ACQUIRE);
  if (cur_owner != NULL && cur_owner != bus)
    {
      return spi_res(OS_BUSY);
    }

  if (is_rereg)
    {
      if (bus->hw != NULL && bus->hw != p->hw)
        {
          __atomic_store_n(&bus->hw->owner, NULL, __ATOMIC_RELEASE);
        }
    }
  else
    {
      memset(bus, 0, offsetof(struct os_spi_bus, sync_storage));
    }

  bus->dev = p->dev;
  bus->hw = p->hw;
  bus->config = *p->fcfg;
  bus->has_applied_slave = false;
  __atomic_store_n(&p->hw->owner, bus, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static const os_typed_msess_reg_ops g_spi_reg_ops =
{
  .init_inplace    = NULL,
  .destroy_inplace = NULL,
  .is_busy_locked  = NULL,
  .apply_locked    = spi_apply_register_locked
};

/* =========================================================================
 * Backend Registration, ISR Completion & Family Reset
 * =========================================================================
 */

void os_spi_family_reset(void)
{
  os_typed_msess_family_reset(&g_spi_registry);
}

os_result os_spi_register_device(const os_device_desc *dev,
                                 os_spi_backend *hw)
{
  os_spi_dev *sdev;
  os_spi_bus *bus;
  const os_spi_family_config_t *fcfg;
  const os_spi_backend_ops *ops;
  spi_reg_pending pending;

  if (os_typed_in_bad_thread_context())
    {
      return spi_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || hw == NULL || hw->ops == NULL)
    {
      return spi_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(os_typed_validate_reg_dev(dev, OS_FAMILY_SPI, OS_DOMAIN_SPI));

  ops = hw->ops;
  if (ops->configure == NULL || ops->shutdown == NULL)
    {
      return spi_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_spi_family_config_t *)(uintptr_t)dev->family_config;
  if (fcfg->max_hz == 0u ||
      fcfg->dma.tx_mode > OS_TRANSPORT_DMA ||
      fcfg->dma.tx_mode != fcfg->dma.rx_mode)
    {
      return spi_res(OS_INVALID_ARGUMENT);
    }

#ifndef CONFIG_OS_DMA
  if (fcfg->dma.tx_mode == OS_TRANSPORT_DMA)
    {
      return spi_res(OS_UNSUPPORTED);
    }
#endif

  if (fcfg->dma.tx_mode == OS_TRANSPORT_POLL)
    {
      if (ops->xfer_poll == NULL)
        {
          return spi_res(OS_INVALID_ARGUMENT);
        }
    }
  else if (fcfg->dma.tx_mode == OS_TRANSPORT_IRQ)
    {
      if (ops->xfer_irq == NULL || ops->abort == NULL)
        {
          return spi_res(OS_INVALID_ARGUMENT);
        }
    }
  else if (ops->xfer_dma == NULL || ops->abort == NULL)
    {
      return spi_res(OS_INVALID_ARGUMENT);
    }

  sdev = (os_spi_dev *)(uintptr_t)dev->runtime;
  bus = &sdev->bus;

  pending.base._tag = 0u;
  pending.bus = bus;
  pending.dev = dev;
  pending.hw = hw;
  pending.fcfg = fcfg;

  return os_typed_shared_bus_register_or_update(&g_spi_registry,
                                                &bus_priv(bus)->shared,
                                                &g_spi_bus_ops,
                                                fcfg->max_sessions,
                                                OS_DOMAIN_SPI,
                                                &g_spi_reg_ops,
                                                &pending.base);
}

void os_spi_backend_transfer_done(os_spi_bus *bus, os_result status)
{
  if (bus == NULL)
    {
      return;
    }

  os_typed_shared_bus_xfer_done(&bus_priv(bus)->shared, status);
}

/* =========================================================================
 * Public Session Lifecycle & Diagnostics
 * =========================================================================
 */

os_result os_spi_open_device(const struct os_device_desc *bus_dev,
                             const os_spi_slave_config *slave,
                             os_spi *out)
{
  os_spi_dev *sdev;
  os_spi_bus *bus;
  os_typed_shared_bus *shared;
  os_spi_slave_session *session;
  uint32_t handle_u32 = 0u;
  os_result res;

  OS_TRY(os_typed_open_device_checked(bus_dev, OS_FAMILY_SPI, OS_DOMAIN_SPI,
                                      out != NULL ? &out->v : NULL));
  if (!valid_slave_config(slave))
    {
      return spi_res(OS_INVALID_ARGUMENT);
    }

  sdev = (os_spi_dev *)(uintptr_t)bus_dev->runtime;
  bus = &sdev->bus;
  shared = &bus_priv(bus)->shared;

  if (!os_typed_dev_is_ready_acq(&shared->gate_dev.msess.slot_state))
    {
      return spi_res(OS_UNAVAILABLE);
    }

  session = (os_spi_slave_session *)os_typed_zalloc(sizeof(*session));
  if (session == NULL)
    {
      return spi_res(OS_NO_MEMORY);
    }

  session->slave = *slave;
  if (session->slave.bits_per_word == 0u)
    {
      session->slave.bits_per_word = 8u;
    }

  res = os_typed_msess_open(&g_spi_registry, &shared->gate_dev.msess,
                            &session->base, &handle_u32);
  if (res.code != OS_OK)
    {
      os_typed_free(session);
      return res;
    }

  out->v = handle_u32;
  return OS_RESULT_OK;
}

os_result os_spi_open(const os_spi_alias *alias,
                      const os_spi_slave_config *slave,
                      os_spi *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_SPI_INVALID;
    }
  if (os_typed_in_bad_thread_context())
    {
      return spi_res(OS_INVALID_CONTEXT);
    }
  if (alias == NULL || alias->name == NULL || alias->name[0] == '\0' ||
      out == NULL)
    {
      return spi_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_SPI, OS_DOMAIN_SPI, &dev));
  return os_spi_open_device(dev, slave, out);
}

os_result os_spi_open_path(const char *path,
                           const os_spi_slave_config *slave,
                           os_spi *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_SPI_INVALID;
    }
  if (os_typed_in_bad_thread_context())
    {
      return spi_res(OS_INVALID_CONTEXT);
    }
  if (path == NULL || path[0] == '\0' || out == NULL)
    {
      return spi_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_SPI,
                                       OS_DOMAIN_SPI, &dev));
  return os_spi_open_device(dev, slave, out);
}

os_result os_spi_abort(os_spi spi)
{
  return os_typed_msess_abort(&g_spi_registry, spi.v, OS_DOMAIN_SPI);
}

os_result os_spi_close(os_spi spi, os_deadline deadline)
{
  if (os_typed_in_bad_thread_context())
    {
      return spi_res(OS_INVALID_CONTEXT);
    }

  return os_typed_msess_close(&g_spi_registry, spi.v, deadline, OS_DOMAIN_SPI);
}

os_result os_spi_get_info(os_spi spi, os_spi_info *out)
{
  os_spi_bus *bus = NULL;
  os_spi_slave_session *session = NULL;
  os_spi_slave_config eff_slave;

  if (out == NULL)
    {
      return spi_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(spi, true, NULL, &bus, &session));
  eff_slave = spi_effective_slave(bus, session);

  out->bus_max_hz = bus->config.max_hz;
  out->max_hz = eff_slave.max_hz;
  out->cs_id = eff_slave.cs_id;
  out->mode = eff_slave.mode;
  out->bits_per_word = eff_slave.bits_per_word;
  out->lsb_first = eff_slave.lsb_first;

  release_session_op(bus, session);
  return OS_RESULT_OK;
}

os_result os_spi_get_state(os_spi spi, os_spi_state *out)
{
  os_spi_bus *bus = NULL;
  os_spi_slave_session *session = NULL;
  os_typed_shared_bus *shared;
  irqstate_t flags;

  if (out == NULL)
    {
      return spi_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(spi, true, NULL, &bus, &session));
  shared = &bus_priv(bus)->shared;

  flags = spin_lock_irqsave(&shared->gate_dev.msess.lock);
  out->tx_bytes = bus->tx_bytes;
  out->rx_bytes = bus->rx_bytes;
  out->transfers = bus->transfers;
  out->error_count = bus->error_count;
  out->actual_hz = bus->actual_hz;
  out->active_sessions = shared->gate_dev.msess.open_count;
  out->busy = shared->xfer_active ||
              os_typed_fifo_gate_is_locked(&shared->gate_dev.gate);
  spin_unlock_irqrestore(&shared->gate_dev.msess.lock, flags);

  release_session_op(bus, session);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Three-Tier Segment Execution & Transfer API
 * =========================================================================
 */

static os_result spi_exec_seg_poll(os_spi_bus *bus,
                                   os_spi_slave_session *session,
                                   const os_spi_transfer_desc *seg,
                                   uint32_t start_abort_seq,
                                   os_deadline deadline)
{
  os_typed_shared_bus *shared = &bus_priv(bus)->shared;
  os_result res;

  OS_TRY(check_spi_cpu_access(seg->tx_buf, seg->rx_buf, seg->len));
  OS_TRY(os_typed_shared_bus_begin_poll(shared, &session->base,
                                        start_abort_seq));

  res = bus->hw->ops->xfer_poll(bus->hw, seg->tx_buf, seg->rx_buf, seg->len,
                                deadline,
                                os_typed_shared_bus_poll_abort_ptr(shared));
  return os_typed_shared_bus_finish_poll(shared, &session->base,
                                         start_abort_seq, res);
}

static os_result spi_exec_seg_irq(os_spi_bus *bus,
                                  os_spi_slave_session *session,
                                  const os_spi_transfer_desc *seg,
                                  uint32_t start_abort_seq,
                                  os_deadline deadline)
{
  os_typed_shared_bus *shared = &bus_priv(bus)->shared;
  os_result res;

  OS_TRY(check_spi_cpu_access(seg->tx_buf, seg->rx_buf, seg->len));
  OS_TRY(os_typed_shared_bus_begin_step(shared, &session->base,
                                        start_abort_seq));

  res = os_typed_norm_res(
    bus->hw->ops->xfer_irq(bus->hw, seg->tx_buf, seg->rx_buf, seg->len),
    OS_DOMAIN_SPI);
  if (res.code != OS_OK)
    {
      os_typed_shared_bus_cancel_step(shared);
      return res;
    }

  return os_typed_shared_bus_wait_step(shared, &session->base,
                                       start_abort_seq, deadline);
}

#ifdef CONFIG_OS_DMA
static os_result spi_exec_seg_dma(os_spi_bus *bus,
                                  os_spi_slave_session *session,
                                  const os_spi_transfer_desc *seg,
                                  uint32_t start_abort_seq,
                                  os_deadline deadline)
{
  os_typed_shared_bus *shared = &bus_priv(bus)->shared;
  os_result res = OS_RESULT_OK;

  OS_TRY(setup_spi_dma_streams(bus, seg->tx_buf, seg->rx_buf, seg->len));

  /* Drive all DMA prepare / launch / wait / complete steps in thread context
   * outside spinlocks so bounce allocations never execute from ISR context.
   */
  while (bus->xfer_done < bus->xfer_total)
    {
      uintptr_t tx_addr = 0u;
      uintptr_t rx_addr = 0u;
      bool tx_inc = false;
      bool rx_inc = false;
      uint32_t step_len = 0u;
      bool is_last = false;

      if (os_typed_shared_bus_is_aborted(shared, &session->base,
                                         start_abort_seq))
        {
          res = spi_res(OS_CANCELLED);
          break;
        }

      res = prepare_next_dma_step(bus, &tx_addr, &tx_inc,
                                  &rx_addr, &rx_inc, &step_len, &is_last);
      if (res.code != OS_OK)
        {
          break;
        }

      res = os_typed_shared_bus_begin_step(shared, &session->base,
                                           start_abort_seq);
      if (res.code != OS_OK)
        {
          break;
        }

      res = os_typed_norm_res(
        bus->hw->ops->xfer_dma(bus->hw, tx_addr, tx_inc,
                               rx_addr, rx_inc, step_len, is_last),
        OS_DOMAIN_SPI);
      if (res.code != OS_OK)
        {
          os_typed_shared_bus_cancel_step(shared);
          break;
        }

      res = os_typed_shared_bus_wait_step(shared, &session->base,
                                          start_abort_seq, deadline);
      if (res.code != OS_OK)
        {
          break;
        }

      res = complete_current_dma_step(bus);
      if (res.code != OS_OK)
        {
          break;
        }
    }

  cleanup_dma_mappings_quiesced(bus);
  return os_typed_norm_res(res, OS_DOMAIN_SPI);
}
#endif

os_result os_spi_transfer_seq(os_spi spi,
                              const os_spi_transfer_desc *segs,
                              uint32_t seg_count,
                              os_deadline deadline)
{
  os_spi_bus *bus = NULL;
  os_spi_slave_session *session = NULL;
  os_typed_shared_bus *shared;
  os_spi_slave_config eff_slave;
  uint8_t mode;
  uint32_t start_abort_seq = 0u;
  uint64_t seq_tx_bytes = 0u;
  uint64_t seq_rx_bytes = 0u;
  bool cs_asserted = false;
  irqstate_t flags;
  os_result res;
  uint32_t s;

  if (os_typed_in_bad_thread_context())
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

  OS_TRY(acquire_session_op(spi, false, &start_abort_seq, &bus, &session));
  if (session->slave.bits_per_word == 16u)
    {
      for (s = 0u; s < seg_count; s++)
        {
          if ((segs[s].len & 1u) != 0u)
            {
              release_session_op(bus, session);
              return spi_res(OS_INVALID_ARGUMENT);
            }
        }
    }

  shared = &bus_priv(bus)->shared;
  mode = bus->config.dma.tx_mode;

  res = os_typed_shared_bus_acquire_gate(shared, &session->base,
                                         start_abort_seq, deadline,
                                         OS_DOMAIN_SPI);
  if (res.code != OS_OK)
    {
      if (res.code != OS_CANCELLED)
        {
          flags = spin_lock_irqsave(&shared->gate_dev.msess.lock);
          bus->error_count = os_typed_sat_add_u32(bus->error_count, 1u);
          spin_unlock_irqrestore(&shared->gate_dev.msess.lock, flags);
        }
      release_session_op(bus, session);
      return res;
    }

  eff_slave = spi_effective_slave(bus, session);

  if (!bus->has_applied_slave ||
      !same_bus_format(&bus->applied_slave, &eff_slave))
    {
      uint32_t actual_hz = 0u;
      res = os_typed_norm_res(
        bus->hw->ops->configure(bus->hw, &eff_slave, &actual_hz),
        OS_DOMAIN_SPI);
      flags = spin_lock_irqsave(&shared->gate_dev.msess.lock);
      if (res.code != OS_OK)
        {
          bus->has_applied_slave = false;
          spin_unlock_irqrestore(&shared->gate_dev.msess.lock, flags);
          goto out_unlock;
        }
      bus->applied_slave = eff_slave;
      bus->actual_hz = actual_hz;
      bus->has_applied_slave = true;
      spin_unlock_irqrestore(&shared->gate_dev.msess.lock, flags);
    }

  for (s = 0u; s < seg_count; s++)
    {
      const os_spi_transfer_desc *seg = &segs[s];
      bool seg_use_poll =
        (mode == OS_TRANSPORT_POLL) ||
        (mode == OS_TRANSPORT_DMA &&
         seg->len <= OS_SPI_POLL_FASTPATH_BYTES &&
         bus->hw->ops->xfer_poll != NULL);

      if (!cs_asserted &&
          eff_slave.cs_id != OS_SPI_CS_NONE &&
          bus->hw->ops->set_cs != NULL)
        {
          res = os_typed_norm_res(
            bus->hw->ops->set_cs(bus->hw, eff_slave.cs_id, true),
            OS_DOMAIN_SPI);
          if (res.code != OS_OK)
            {
              goto out_unlock;
            }
          cs_asserted = true;
        }

      if (seg_use_poll)
        {
          res = spi_exec_seg_poll(bus, session, seg, start_abort_seq, deadline);
        }
      else if (mode == OS_TRANSPORT_DMA)
        {
#ifdef CONFIG_OS_DMA
          res = spi_exec_seg_dma(bus, session, seg, start_abort_seq, deadline);
#else
          res = spi_res(OS_UNSUPPORTED);
#endif
        }
      else
        {
          res = spi_exec_seg_irq(bus, session, seg, start_abort_seq, deadline);
        }

      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&shared->gate_dev.msess.lock);
          bus->has_applied_slave = false;
          spin_unlock_irqrestore(&shared->gate_dev.msess.lock, flags);
          goto out_unlock;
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
          eff_slave.cs_id != OS_SPI_CS_NONE &&
          bus->hw->ops->set_cs != NULL)
        {
          res = os_typed_norm_res(
            bus->hw->ops->set_cs(bus->hw, eff_slave.cs_id, false),
            OS_DOMAIN_SPI);
          cs_asserted = false;
          if (res.code != OS_OK)
            {
              goto out_unlock;
            }
        }
    }

out_unlock:
  if (cs_asserted &&
      eff_slave.cs_id != OS_SPI_CS_NONE &&
      bus->hw->ops->set_cs != NULL)
    {
      (void)bus->hw->ops->set_cs(bus->hw, eff_slave.cs_id, false);
    }

  flags = spin_lock_irqsave(&shared->gate_dev.msess.lock);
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
  spin_unlock_irqrestore(&shared->gate_dev.msess.lock, flags);

  os_typed_shared_bus_release_gate(shared);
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
  if (os_typed_in_bad_thread_context())
    {
      return spi_res(OS_INVALID_CONTEXT);
    }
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
  if (os_typed_in_bad_thread_context())
    {
      return spi_res(OS_INVALID_CONTEXT);
    }
  if (rx_buf == NULL)
    {
      return spi_res(OS_INVALID_ARGUMENT);
    }

  return os_spi_transfer(spi, NULL, rx_buf, len, deadline);
}
