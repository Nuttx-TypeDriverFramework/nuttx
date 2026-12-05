#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>
#include <nuttx/typed/backend/usb_bulk_storage.h>
#include <nuttx/typed/backend/usb_dev.h>
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
#  include <nuttx/typed/dma.h>
#endif
#include <nuttx/typed/platform.h>
#include <nuttx/typed/usb_bulk.h>
#include <nuttx/typed/usb_spec.h>
#include <string.h>

static inline uint32_t usb_bulk_dma_align_bytes(void)
{
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
  uint32_t line = os_dma_cache_line_bytes();
  return line > 4u ? line : 4u;
#else
  return 4u;
#endif
}

typedef struct usb_bulk_sync_priv
{
  spinlock_t               lock;
  sem_t                    rx_sem;
  sem_t                    tx_done_sem;
  sem_t                    quiesce_sem;
  struct os_usb_bulk_port *next_port;
} usb_bulk_sync_priv;

_Static_assert(sizeof(os_usb_bulk) == 4u,
               "os_usb_bulk handle must be 4 bytes");
_Static_assert(sizeof(usb_bulk_sync_priv) <=
               sizeof(((struct os_usb_bulk_port *)0)->sync_storage),
               "os_usb_bulk_port.sync_storage too small");
_Static_assert(_Alignof(usb_bulk_sync_priv) <= _Alignof(uintptr_t),
               "os_usb_bulk_port.sync_storage alignment mismatch");

static spinlock_t g_bulk_list_lock = SP_UNLOCKED;
static struct os_usb_bulk_port *g_bulk_ports_head;
static uint16_t g_next_bulk_slot;

static inline os_result usb_bulk_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_USB, 0u, 0u);
}

static inline os_result usb_bulk_norm_res(os_result res)
{
  if (res.code != OS_OK && res.domain == 0u)
    {
      res.domain = OS_DOMAIN_USB;
    }

  return res;
}

static inline usb_bulk_sync_priv *bulk_priv(struct os_usb_bulk_port *port)
{
  return (usb_bulk_sync_priv *)(uintptr_t)port->sync_storage;
}

static inline bool is_bulk_port_ready(const struct os_usb_bulk_port *port)
{
  return port != NULL &&
         port->initialized &&
         port->registered &&
         !port->resetting &&
         port->dev != NULL &&
         port->dev->state == OS_DEVICE_STATE_READY;
}

static struct os_usb_bulk_port *find_bulk_port_by_slot(uint16_t slot)
{
  irqstate_t flags = spin_lock_irqsave(&g_bulk_list_lock);
  struct os_usb_bulk_port *cur = g_bulk_ports_head;

  while (cur != NULL)
    {
      if (cur->slot_index == slot)
        {
          spin_unlock_irqrestore(&g_bulk_list_lock, flags);
          return cur;
        }
      cur = bulk_priv(cur)->next_port;
    }

  spin_unlock_irqrestore(&g_bulk_list_lock, flags);
  return NULL;
}

static struct os_usb_bulk_port *bulk_port_from_device(
    const os_device_desc *dev)
{
  os_usb_bulk_instance *inst;

  if (dev == NULL || dev->family != OS_FAMILY_USB_BULK ||
      dev->runtime == NULL)
    {
      return NULL;
    }

  inst = (os_usb_bulk_instance *)(uintptr_t)dev->runtime;
  if (!inst->port.initialized || !inst->port.registered ||
      inst->port.resetting)
    {
      return NULL;
    }

  return &inst->port;
}

static void post_sem_n(sem_t *sem, uint32_t count)
{
  while (count > 0u)
    {
      (void)nxsem_post(sem);
      count--;
    }
}

/* =========================================================================
 * Event Notification & Operation Reference Counting
 * ========================================================================= */

static void bulk_notify_event(struct os_usb_bulk_port *port, uint32_t events)
{
  usb_bulk_sync_priv *priv;
  os_usb_bulk_listener *cb = NULL;
  uint32_t hit = 0u;
  uint32_t wake_quiesce = 0u;
  irqstate_t flags;

  if (port == NULL || !port->initialized || events == 0u)
    {
      return;
    }

  priv = bulk_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (port->open && !port->closing && !port->resetting &&
      port->listener != NULL && port->listener->on_event != NULL)
    {
      hit = port->listener_mask & events;
      if (hit != 0u)
        {
          cb = port->listener;
          port->callback_running++;
        }
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (cb == NULL)
    {
      return;
    }

  cb->on_event(cb, hit);

  flags = spin_lock_irqsave(&priv->lock);
  if (port->callback_running > 0u)
    {
      port->callback_running--;
    }
  if (port->callback_running == 0u && port->quiesce_waiters > 0u)
    {
      wake_quiesce = port->quiesce_waiters;
      port->quiesce_waiters = 0u;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  post_sem_n(&priv->quiesce_sem, wake_quiesce);
}

static os_result bulk_acquire_op(os_usb_bulk handle,
                                 struct os_usb_bulk_port **out_port,
                                 uint32_t *out_abort_seq)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  struct os_usb_bulk_port *port;
  usb_bulk_sync_priv *priv;
  irqstate_t flags;

  *out_port = NULL;
  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return usb_bulk_res(OS_NOT_FOUND);
    }

  port = find_bulk_port_by_slot(slot);
  if (!is_bulk_port_ready(port))
    {
      return usb_bulk_res(OS_NOT_FOUND);
    }

  priv = bulk_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (!port->open || port->closing || port->resetting ||
      port->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_bulk_res(OS_NOT_FOUND);
    }

  port->active_ops++;
  if (out_abort_seq != NULL)
    {
      *out_abort_seq = port->abort_seq;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  *out_port = port;
  return OS_RESULT_OK;
}

static void bulk_release_op(struct os_usb_bulk_port *port)
{
  usb_bulk_sync_priv *priv = bulk_priv(port);
  uint32_t wake_quiesce = 0u;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  if (port->active_ops > 0u)
    {
      port->active_ops--;
    }
  if (port->active_ops == 0u && port->quiesce_waiters > 0u)
    {
      wake_quiesce = port->quiesce_waiters;
      port->quiesce_waiters = 0u;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  post_sem_n(&priv->quiesce_sem, wake_quiesce);
}

/* =========================================================================
 * RX Pre-Arm Helper (1 active_mps packet at a time in _Alignas(32) rx_buf)
 * ========================================================================= */

static os_result bulk_arm_rx(struct os_usb_bulk_port *port)
{
  usb_bulk_sync_priv *priv = bulk_priv(port);
  bool should_arm = false;
  uint16_t arm_mps = 0u;
  uint32_t arm_gen = 0u;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  if (port->configured && !port->resetting && !port->rx_armed &&
      !port->rx_pkt_ready && port->active_mps > 0u)
    {
      port->rx_armed = true;
      arm_mps = port->active_mps;
      arm_gen = port->conn_gen;
      should_arm = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (!should_arm)
    {
      return OS_RESULT_OK;
    }

  {
    os_result res = os_usb_dev_ep_rx(
      port->parent,
      os_usb_ep_addr_out(port->config.ep_bulk_out),
      port->config.rx_buf,
      (uint32_t)arm_mps);
    if (res.code != OS_OK)
      {
        flags = spin_lock_irqsave(&priv->lock);
        if (port->conn_gen == arm_gen)
          {
            port->rx_armed = false;
          }
        spin_unlock_irqrestore(&priv->lock, flags);
        return usb_bulk_norm_res(res);
      }
  }

  return OS_RESULT_OK;
}

/* =========================================================================
 * USB Function Callbacks (Vendor Bulk / WinUSB)
 * ========================================================================= */

static void bulk_handle_disconnect_or_reset(struct os_usb_bulk_port *port)
{
  usb_bulk_sync_priv *priv = bulk_priv(port);
  bool was_configured;
  uint32_t wake_rx;
  uint32_t wake_tx;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  was_configured = port->configured;
  port->configured = false;
  port->active_mps = 0u;
  port->rx_armed = false;
  port->rx_pkt_ready = false;
  port->rx_pkt_len = 0u;
  port->tx_ep_busy = false;
  port->tx_disconnected = true;
  port->conn_gen++;
  wake_rx = port->rx_waiters;
  wake_tx = port->tx_waiters;
  spin_unlock_irqrestore(&priv->lock, flags);

  post_sem_n(&priv->rx_sem, wake_rx);
  post_sem_n(&priv->tx_done_sem, wake_tx);

  if (was_configured)
    {
      bulk_notify_event(port, OS_USB_BULK_EV_DISCONNECTED);
    }
}

static os_result bulk_fn_set_config(os_usb_function *fn,
                                    bool active,
                                    os_usb_speed speed)
{
  struct os_usb_bulk_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_bulk_port, fn);
  usb_bulk_sync_priv *priv = bulk_priv(port);
  uint16_t active_mps;
  uint8_t ep_in;
  uint8_t ep_out;
  os_result res;
  irqstate_t flags;

  if (!active)
    {
      bulk_handle_disconnect_or_reset(port);
      return OS_RESULT_OK;
    }

  active_mps = (speed == OS_USB_SPEED_HIGH)
                 ? port->config.hs_mps
                 : port->config.fs_mps;
  if (active_mps == 0u || (uint32_t)active_mps > port->config.rx_buf_bytes ||
      (uint32_t)active_mps > port->config.tx_buf_bytes)
    {
      return usb_bulk_res(OS_INVALID_ARGUMENT);
    }

  ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  ep_out = os_usb_ep_addr_out(port->config.ep_bulk_out);

  res = os_usb_dev_ep_open(port->parent, fn, ep_in,
                           OS_USB_EP_TYPE_BULK, active_mps);
  if (res.code != OS_OK)
    {
      return usb_bulk_norm_res(res);
    }

  res = os_usb_dev_ep_open(port->parent, fn, ep_out,
                           OS_USB_EP_TYPE_BULK, active_mps);
  if (res.code != OS_OK)
    {
      os_usb_dev_ep_close(port->parent, ep_in);
      return usb_bulk_norm_res(res);
    }

  flags = spin_lock_irqsave(&priv->lock);
  port->configured = true;
  port->active_mps = active_mps;
  port->rx_armed = false;
  port->rx_pkt_ready = false;
  port->rx_pkt_len = 0u;
  port->tx_ep_busy = false;
  port->tx_completed = false;
  port->tx_disconnected = false;
  port->conn_gen++;
  spin_unlock_irqrestore(&priv->lock, flags);

  /* Pre-arm ep_out immediately so EV_RX_READY fires before recv_packet() */
  (void)bulk_arm_rx(port);
  bulk_notify_event(port, OS_USB_BULK_EV_CONNECTED);
  return OS_RESULT_OK;
}

static void bulk_fn_on_ep_in_done(os_usb_function *fn,
                                  uint8_t ep_in,
                                  uint32_t xferred)
{
  struct os_usb_bulk_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_bulk_port, fn);
  usb_bulk_sync_priv *priv = bulk_priv(port);
  uint32_t wake_tx;
  irqstate_t flags;

  if (ep_in != os_usb_ep_addr_in(port->config.ep_bulk_in))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->lock);
  port->tx_ep_busy = false;
  port->tx_completed = true;
  port->tx_last_xferred = xferred;
  port->tx_bytes += xferred;
  wake_tx = port->tx_waiters;
  spin_unlock_irqrestore(&priv->lock, flags);

  post_sem_n(&priv->tx_done_sem, wake_tx);
}

static void bulk_fn_on_ep_out_done(os_usb_function *fn,
                                   uint8_t ep_out,
                                   uint32_t xferred)
{
  struct os_usb_bulk_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_bulk_port, fn);
  usb_bulk_sync_priv *priv = bulk_priv(port);
  uint32_t wake_rx;
  irqstate_t flags;

  if (ep_out != os_usb_ep_addr_out(port->config.ep_bulk_out))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->lock);
  port->rx_armed = false;
  if (!port->configured || port->resetting)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return;
    }

  if (xferred > port->config.rx_buf_bytes)
    {
      xferred = port->config.rx_buf_bytes;
    }

  port->rx_pkt_len = xferred;
  port->rx_pkt_ready = true;
  port->rx_bytes += xferred;
  wake_rx = port->rx_waiters;
  spin_unlock_irqrestore(&priv->lock, flags);

  post_sem_n(&priv->rx_sem, wake_rx);
  bulk_notify_event(port, OS_USB_BULK_EV_RX_READY);
}

static void bulk_fn_on_reset(os_usb_function *fn)
{
  struct os_usb_bulk_port *port =
    OS_CONTAINER_OF(fn, struct os_usb_bulk_port, fn);
  bulk_handle_disconnect_or_reset(port);
}

static const os_usb_function_ops g_usb_bulk_fn_ops =
{
  .bind = NULL,
  .set_config = bulk_fn_set_config,
  .set_interface = NULL,
  .get_interface = NULL,
  .class_setup = NULL,
  .on_ep_in_done = bulk_fn_on_ep_in_done,
  .on_ep_out_done = bulk_fn_on_ep_out_done,
  .on_ep_clear_halt = NULL,
  .on_reset = bulk_fn_on_reset
};

/* =========================================================================
 * Driver Probe & Family Reset
 * ========================================================================= */

static bool validate_bulk_config(const os_usb_bulk_family_config_t *cfg)
{
  uint32_t max_mps;
  uint32_t min_rx_align;

  if (cfg == NULL)
    {
      return false;
    }

  if (cfg->ep_bulk_in == 0u || cfg->ep_bulk_in >= OS_USB_DEV_MAX_ENDPOINTS ||
      cfg->ep_bulk_out == 0u || cfg->ep_bulk_out >= OS_USB_DEV_MAX_ENDPOINTS)
    {
      return false;
    }

  if (cfg->fs_mps == 0u || cfg->fs_mps > OS_USB_FS_BULK_MPS ||
      cfg->hs_mps == 0u || cfg->hs_mps > OS_USB_HS_BULK_MPS)
    {
      return false;
    }

  {
    uint32_t dma_align = usb_bulk_dma_align_bytes();

    max_mps = cfg->hs_mps > cfg->fs_mps ? cfg->hs_mps : cfg->fs_mps;
    min_rx_align = max_mps > dma_align ? max_mps : dma_align;

    if (cfg->rx_buf == NULL ||
        ((uintptr_t)cfg->rx_buf % dma_align) != 0u ||
        cfg->rx_buf_bytes < max_mps ||
        (cfg->rx_buf_bytes % min_rx_align) != 0u)
      {
        return false;
      }

    if (cfg->tx_buf == NULL ||
        ((uintptr_t)cfg->tx_buf % dma_align) != 0u ||
        cfg->tx_buf_bytes < max_mps ||
        (cfg->tx_buf_bytes % dma_align) != 0u)
      {
        return false;
      }
  }

  return true;
}

static os_result usb_bulk_probe(const os_device_desc *dev,
                                const os_usb_bulk_hw_config *hw_cfg)
{
  const os_usb_bulk_family_config_t *cfg;
  os_usb_dev_port *parent;
  os_usb_bulk_instance *inst;
  struct os_usb_bulk_port *port;
  usb_bulk_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  (void)hw_cfg;

  if (dev == NULL || dev->family != OS_FAMILY_USB_BULK ||
      dev->parent == NULL || dev->family_config == NULL ||
      dev->runtime == NULL)
    {
      return usb_bulk_res(OS_INVALID_ARGUMENT);
    }

  parent = os_usb_dev_port_from_device(dev->parent);
  if (parent == NULL)
    {
      return usb_bulk_res(OS_DEPENDENCY_FAILED);
    }

  cfg = (const os_usb_bulk_family_config_t *)(uintptr_t)dev->family_config;
  if (!validate_bulk_config(cfg))
    {
      return usb_bulk_res(OS_INVALID_ARGUMENT);
    }

  inst = (os_usb_bulk_instance *)(uintptr_t)dev->runtime;
  port = &inst->port;
  memset(port, 0, sizeof(*port));

  port->dev = dev;
  port->parent = parent;
  port->config = *cfg;
  port->generation = 1u;

  port->fn.ops = &g_usb_bulk_fn_ops;
  port->fn.parent = parent;
  port->fn.first_interface = cfg->first_interface;
  port->fn.interface_count = 1u;

  priv = bulk_priv(port);
  spin_lock_init(&priv->lock);
  if (nxsem_init(&priv->rx_sem, 0, 0) != 0)
    {
      return usb_bulk_res(OS_NO_MEMORY);
    }
  if (nxsem_init(&priv->tx_done_sem, 0, 0) != 0)
    {
      (void)nxsem_destroy(&priv->rx_sem);
      return usb_bulk_res(OS_NO_MEMORY);
    }
  if (nxsem_init(&priv->quiesce_sem, 0, 0) != 0)
    {
      (void)nxsem_destroy(&priv->tx_done_sem);
      (void)nxsem_destroy(&priv->rx_sem);
      return usb_bulk_res(OS_NO_MEMORY);
    }
  (void)nxsem_set_protocol(&priv->rx_sem, SEM_PRIO_NONE);
  (void)nxsem_set_protocol(&priv->tx_done_sem, SEM_PRIO_NONE);
  (void)nxsem_set_protocol(&priv->quiesce_sem, SEM_PRIO_NONE);

  port->initialized = true;
  port->registered = true;

  res = os_usb_dev_register_function(parent, &port->fn);
  if (res.code != OS_OK)
    {
      port->initialized = false;
      port->registered = false;
      (void)nxsem_destroy(&priv->quiesce_sem);
      (void)nxsem_destroy(&priv->tx_done_sem);
      (void)nxsem_destroy(&priv->rx_sem);
      return usb_bulk_norm_res(res);
    }

  flags = spin_lock_irqsave(&g_bulk_list_lock);
  port->slot_index = g_next_bulk_slot++;
  priv->next_port = g_bulk_ports_head;
  g_bulk_ports_head = port;
  spin_unlock_irqrestore(&g_bulk_list_lock, flags);

  return OS_RESULT_OK;
}

OS_DRIVER(os_usb_bulk_driver, os_usb_bulk_hw_config, usb_bulk_probe);

void os_usb_bulk_family_reset(void)
{
  struct os_usb_bulk_port *head;
  struct os_usb_bulk_port *cur;
  irqstate_t flags;

  flags = spin_lock_irqsave(&g_bulk_list_lock);
  head = g_bulk_ports_head;
  g_bulk_ports_head = NULL;
  g_next_bulk_slot = 0u;
  spin_unlock_irqrestore(&g_bulk_list_lock, flags);

  cur = head;
  while (cur != NULL)
    {
      usb_bulk_sync_priv *priv = bulk_priv(cur);
      struct os_usb_bulk_port *next = priv->next_port;
      uint32_t wake_rx;
      uint32_t wake_tx;

      priv->next_port = NULL;

      flags = spin_lock_irqsave(&priv->lock);
      cur->resetting = true;
      cur->closing = true;
      cur->registered = false;
      cur->configured = false;
      cur->abort_seq++;
      wake_rx = cur->rx_waiters;
      wake_tx = cur->tx_waiters;
      spin_unlock_irqrestore(&priv->lock, flags);

      if (cur->parent != NULL)
        {
          os_usb_dev_ep_abort(cur->parent,
                              os_usb_ep_addr_in(cur->config.ep_bulk_in));
          os_usb_dev_ep_abort(cur->parent,
                              os_usb_ep_addr_out(cur->config.ep_bulk_out));
        }

      post_sem_n(&priv->rx_sem, wake_rx);
      post_sem_n(&priv->tx_done_sem, wake_tx);

      flags = spin_lock_irqsave(&priv->lock);
      while (cur->active_ops > 0u || cur->callback_running > 0u)
        {
          cur->quiesce_waiters++;
          spin_unlock_irqrestore(&priv->lock, flags);
          (void)nxsem_wait_uninterruptible(&priv->quiesce_sem);
          flags = spin_lock_irqsave(&priv->lock);
        }
      cur->open = false;
      cur->listener = NULL;
      cur->listener_mask = 0u;
      cur->generation = os_handle_next_gen(cur->generation);
      spin_unlock_irqrestore(&priv->lock, flags);

      if (cur->parent != NULL)
        {
          (void)os_usb_dev_unregister_function(cur->parent, &cur->fn);
          cur->parent = NULL;
        }

      cur->initialized = false;
      (void)nxsem_destroy(&priv->quiesce_sem);
      (void)nxsem_destroy(&priv->tx_done_sem);
      (void)nxsem_destroy(&priv->rx_sem);

      cur = next;
    }
}

/* =========================================================================
 * Public Session API
 * ========================================================================= */

static os_result bulk_open_port(struct os_usb_bulk_port *port,
                                os_usb_bulk *out)
{
  usb_bulk_sync_priv *priv = bulk_priv(port);
  uint16_t gen;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  if (!port->registered || port->resetting)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_bulk_res(OS_UNAVAILABLE);
    }
  if (port->open || port->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_bulk_res(OS_BUSY);
    }

  port->open = true;
  port->closing = false;
  port->listener = NULL;
  port->listener_mask = 0u;
  port->generation = os_handle_next_gen(port->generation);
  gen = port->generation;
  spin_unlock_irqrestore(&priv->lock, flags);

  out->v = os_handle_pack(port->slot_index, gen);
  return OS_RESULT_OK;
}

os_result os_usb_bulk_open(const os_usb_bulk_alias *alias, os_usb_bulk *out)
{
  const os_device_desc *dev = NULL;
  struct os_usb_bulk_port *port;
  os_result res;

  if (out != NULL)
    {
      *out = OS_USB_BULK_INVALID;
    }

  if (up_interrupt_context())
    {
      return usb_bulk_res(OS_INVALID_CONTEXT);
    }

  if (alias == NULL || alias->name == NULL || alias->name[0] == '\0' ||
      out == NULL)
    {
      return usb_bulk_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_USB_BULK, &dev);
  if (res.code != OS_OK)
    {
      return usb_bulk_norm_res(res);
    }

  port = bulk_port_from_device(dev);
  if (!is_bulk_port_ready(port))
    {
      return usb_bulk_res(OS_UNAVAILABLE);
    }

  return bulk_open_port(port, out);
}

os_result os_usb_bulk_open_path(const char *path, os_usb_bulk *out)
{
  const os_device_desc *dev = NULL;
  struct os_usb_bulk_port *port;
  os_result res;

  if (out != NULL)
    {
      *out = OS_USB_BULK_INVALID;
    }

  if (up_interrupt_context())
    {
      return usb_bulk_res(OS_INVALID_CONTEXT);
    }

  if (path == NULL || out == NULL)
    {
      return usb_bulk_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_USB_BULK, &dev);
  if (res.code != OS_OK)
    {
      return usb_bulk_norm_res(res);
    }

  port = bulk_port_from_device(dev);
  if (!is_bulk_port_ready(port))
    {
      return usb_bulk_res(OS_UNAVAILABLE);
    }

  return bulk_open_port(port, out);
}

os_result os_usb_bulk_close(os_usb_bulk bulk, os_deadline deadline)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  struct os_usb_bulk_port *port;
  usb_bulk_sync_priv *priv;
  uint32_t wake_rx;
  uint32_t wake_tx;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return usb_bulk_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(bulk.v, &slot, &gen))
    {
      return usb_bulk_res(OS_NOT_FOUND);
    }

  port = find_bulk_port_by_slot(slot);
  if (!is_bulk_port_ready(port))
    {
      return usb_bulk_res(OS_NOT_FOUND);
    }

  priv = bulk_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (!port->open || port->closing || port->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_bulk_res(OS_NOT_FOUND);
    }

  /* Signal closing & abort all blocked send/recv calls */
  port->closing = true;
  port->abort_seq++;
  wake_rx = port->rx_waiters;
  wake_tx = port->tx_waiters;
  spin_unlock_irqrestore(&priv->lock, flags);

  post_sem_n(&priv->rx_sem, wake_rx);
  post_sem_n(&priv->tx_done_sem, wake_tx);

  /* Wait up to deadline for active ops to exit, then wait for full quiesce */
  flags = spin_lock_irqsave(&priv->lock);
  while (port->active_ops > 0u || port->callback_running > 0u)
    {
      os_result wres;
      port->quiesce_waiters++;
      spin_unlock_irqrestore(&priv->lock, flags);
      wres = os_typed_sem_wait_deadline(&priv->quiesce_sem, deadline,
                                        OS_DOMAIN_USB);
      flags = spin_lock_irqsave(&priv->lock);
      if (wres.code != OS_OK)
        {
          if (port->quiesce_waiters > 0u)
            {
              port->quiesce_waiters--;
            }
          if (port->tx_ep_busy)
            {
              spin_unlock_irqrestore(&priv->lock, flags);
              os_usb_dev_ep_abort(port->parent,
                                  os_usb_ep_addr_in(port->config.ep_bulk_in));
              flags = spin_lock_irqsave(&priv->lock);
              port->tx_ep_busy = false;
              wake_tx = port->tx_waiters;
              spin_unlock_irqrestore(&priv->lock, flags);
              post_sem_n(&priv->tx_done_sem, wake_tx);
              flags = spin_lock_irqsave(&priv->lock);
            }
          while (port->active_ops > 0u || port->callback_running > 0u)
            {
              port->quiesce_waiters++;
              spin_unlock_irqrestore(&priv->lock, flags);
              (void)nxsem_wait_uninterruptible(&priv->quiesce_sem);
              flags = spin_lock_irqsave(&priv->lock);
            }
          break;
        }
    }

  port->listener = NULL;
  port->listener_mask = 0u;
  port->open = false;
  port->closing = false;
  port->generation = os_handle_next_gen(port->generation);
  spin_unlock_irqrestore(&priv->lock, flags);

  return OS_RESULT_OK;
}

static os_result bulk_submit_tx_wait(struct os_usb_bulk_port *port,
                                     const uint8_t *tx_ptr,
                                     uint32_t tx_len,
                                     uint32_t start_abort,
                                     uint32_t start_conn_gen,
                                     os_deadline deadline)
{
  usb_bulk_sync_priv *priv = bulk_priv(port);
  uint8_t ep_in = os_usb_ep_addr_in(port->config.ep_bulk_in);
  os_result res;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->lock);
  if (port->closing || port->resetting || port->abort_seq != start_abort)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_bulk_res(OS_CANCELLED);
    }
  if (!port->configured || port->conn_gen != start_conn_gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_bulk_res(OS_DISCONNECTED);
    }

  port->tx_ep_busy = true;
  port->tx_completed = false;
  port->tx_disconnected = false;
  spin_unlock_irqrestore(&priv->lock, flags);

  res = os_usb_dev_ep_tx(port->parent, ep_in, tx_ptr, tx_len);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->lock);
      port->tx_ep_busy = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      return usb_bulk_norm_res(res);
    }

  for (;;)
    {
      os_result wres;

      flags = spin_lock_irqsave(&priv->lock);
      if (port->tx_completed)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          return OS_RESULT_OK;
        }
      if (!port->configured || port->tx_disconnected ||
          port->conn_gen != start_conn_gen)
        {
          port->tx_ep_busy = false;
          spin_unlock_irqrestore(&priv->lock, flags);
          return usb_bulk_res(OS_DISCONNECTED);
        }
      if (port->closing || port->resetting || port->abort_seq != start_abort)
        {
          port->tx_ep_busy = false;
          spin_unlock_irqrestore(&priv->lock, flags);
          os_usb_dev_ep_abort(port->parent, ep_in);
          return usb_bulk_res(OS_CANCELLED);
        }

      port->tx_waiters++;
      spin_unlock_irqrestore(&priv->lock, flags);

      wres = os_typed_sem_wait_deadline(&priv->tx_done_sem, deadline,
                                        OS_DOMAIN_USB);

      flags = spin_lock_irqsave(&priv->lock);
      if (port->tx_waiters > 0u)
        {
          port->tx_waiters--;
        }
      if (wres.code != OS_OK)
        {
          bool done = port->tx_completed;
          bool disc = !port->configured || port->tx_disconnected ||
                      port->conn_gen != start_conn_gen;
          bool canc = port->closing || port->resetting ||
                      port->abort_seq != start_abort;
          if (!done)
            {
              port->tx_ep_busy = false;
            }
          spin_unlock_irqrestore(&priv->lock, flags);

          if (done)
            {
              return OS_RESULT_OK;
            }
          if (disc)
            {
              return usb_bulk_res(OS_DISCONNECTED);
            }
          os_usb_dev_ep_abort(port->parent, ep_in);
          return canc ? usb_bulk_res(OS_CANCELLED) : wres;
        }
      spin_unlock_irqrestore(&priv->lock, flags);
    }
}

os_result os_usb_bulk_send_packet(os_usb_bulk bulk,
                                  const uint8_t *buf,
                                  uint32_t len,
                                  uint32_t flags_mask,
                                  os_deadline deadline,
                                  uint32_t *out_sent)
{
  struct os_usb_bulk_port *port = NULL;
  usb_bulk_sync_priv *priv;
  uint32_t start_abort = 0u;
  uint32_t start_conn_gen = 0u;
  uint16_t active_mps = 0u;
  uint32_t total_sent = 0u;
  uint32_t wake_tx;
  os_result res;
  irqstate_t flags;

  if (out_sent != NULL)
    {
      *out_sent = 0u;
    }

  if (up_interrupt_context())
    {
      return usb_bulk_res(OS_INVALID_CONTEXT);
    }

  if ((len > 0u && buf == NULL) ||
      (flags_mask & ~(uint32_t)OS_USB_BULK_TX_AUTO_ZLP) != 0u)
    {
      return usb_bulk_res(OS_INVALID_ARGUMENT);
    }

  res = bulk_acquire_op(bulk, &port, &start_abort);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = bulk_priv(port);

  for (;;)
    {
      os_result wres;

      flags = spin_lock_irqsave(&priv->lock);
      if (port->closing || port->resetting || port->abort_seq != start_abort)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          bulk_release_op(port);
          return usb_bulk_res(OS_CANCELLED);
        }
      if (!port->configured)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          bulk_release_op(port);
          return usb_bulk_res(OS_DISCONNECTED);
        }
      if (!port->tx_in_progress)
        {
          port->tx_in_progress = true;
          start_conn_gen = port->conn_gen;
          active_mps = port->active_mps;
          spin_unlock_irqrestore(&priv->lock, flags);
          break;
        }

      port->tx_waiters++;
      spin_unlock_irqrestore(&priv->lock, flags);

      wres = os_typed_sem_wait_deadline(&priv->tx_done_sem, deadline,
                                        OS_DOMAIN_USB);

      flags = spin_lock_irqsave(&priv->lock);
      if (port->tx_waiters > 0u)
        {
          port->tx_waiters--;
        }
      if (wres.code != OS_OK)
        {
          bool canc = port->closing || port->resetting ||
                      port->abort_seq != start_abort;
          bool disc = !port->configured;
          spin_unlock_irqrestore(&priv->lock, flags);
          bulk_release_op(port);
          if (canc)
            {
              return usb_bulk_res(OS_CANCELLED);
            }
          return disc ? usb_bulk_res(OS_DISCONNECTED) : wres;
        }
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  if (len == 0u)
    {
      res = bulk_submit_tx_wait(port, NULL, 0u,
                                start_abort, start_conn_gen, deadline);
    }
  else
    {
      uint32_t chunk_max =
        (port->config.tx_buf_bytes / (uint32_t)active_mps) *
        (uint32_t)active_mps;
      if (chunk_max == 0u)
        {
          chunk_max = active_mps;
        }

      res = OS_RESULT_OK;
      while (total_sent < len)
        {
          uint32_t rem = len - total_sent;
          uint32_t chunk = rem > chunk_max ? chunk_max : rem;

          memcpy(port->config.tx_buf, buf + total_sent, chunk);
          res = bulk_submit_tx_wait(port, port->config.tx_buf, chunk,
                                    start_abort, start_conn_gen, deadline);
          if (res.code != OS_OK)
            {
              break;
            }
          total_sent += chunk;
        }

      if (res.code == OS_OK &&
          (flags_mask & OS_USB_BULK_TX_AUTO_ZLP) != 0u &&
          (len % (uint32_t)active_mps) == 0u)
        {
          res = bulk_submit_tx_wait(port, NULL, 0u,
                                    start_abort, start_conn_gen, deadline);
        }
    }

  flags = spin_lock_irqsave(&priv->lock);
  port->tx_in_progress = false;
  wake_tx = port->tx_waiters;
  spin_unlock_irqrestore(&priv->lock, flags);

  post_sem_n(&priv->tx_done_sem, wake_tx);

  if (out_sent != NULL)
    {
      *out_sent = total_sent;
    }

  if (res.code == OS_OK)
    {
      bulk_notify_event(port, OS_USB_BULK_EV_TX_DONE);
    }

  bulk_release_op(port);
  return res;
}

os_result os_usb_bulk_recv_packet(os_usb_bulk bulk,
                                  uint8_t *buf,
                                  uint32_t cap,
                                  os_deadline deadline,
                                  uint32_t *out_len)
{
  struct os_usb_bulk_port *port = NULL;
  usb_bulk_sync_priv *priv;
  uint32_t start_abort = 0u;
  uint32_t start_conn_gen = 0u;
  uint16_t active_mps = 0u;
  uint32_t total = 0u;
  bool overflowing = false;
  uint32_t wake_rx;
  os_result res;
  irqstate_t flags;

  if (out_len != NULL)
    {
      *out_len = 0u;
    }

  if (up_interrupt_context())
    {
      return usb_bulk_res(OS_INVALID_CONTEXT);
    }

  if (out_len == NULL || (cap > 0u && buf == NULL))
    {
      return usb_bulk_res(OS_INVALID_ARGUMENT);
    }

  res = bulk_acquire_op(bulk, &port, &start_abort);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = bulk_priv(port);

  /* Serialize concurrent recv_packet() calls */
  for (;;)
    {
      os_result wres;

      flags = spin_lock_irqsave(&priv->lock);
      if (port->closing || port->resetting || port->abort_seq != start_abort)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          bulk_release_op(port);
          return usb_bulk_res(OS_CANCELLED);
        }
      if (!port->configured)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          bulk_release_op(port);
          return usb_bulk_res(OS_DISCONNECTED);
        }
      if (!port->rx_in_progress)
        {
          port->rx_in_progress = true;
          start_conn_gen = port->conn_gen;
          active_mps = port->active_mps;
          spin_unlock_irqrestore(&priv->lock, flags);
          break;
        }

      port->rx_waiters++;
      spin_unlock_irqrestore(&priv->lock, flags);

      wres = os_typed_sem_wait_deadline(&priv->rx_sem, deadline,
                                        OS_DOMAIN_USB);

      flags = spin_lock_irqsave(&priv->lock);
      if (port->rx_waiters > 0u)
        {
          port->rx_waiters--;
        }
      if (wres.code != OS_OK)
        {
          bool canc = port->closing || port->resetting ||
                      port->abort_seq != start_abort;
          bool disc = !port->configured;
          spin_unlock_irqrestore(&priv->lock, flags);
          bulk_release_op(port);
          if (canc)
            {
              return usb_bulk_res(OS_CANCELLED);
            }
          return disc ? usb_bulk_res(OS_DISCONNECTED) : wres;
        }
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  /* Ensure ep_out is armed if no pre-received packet is waiting */
  (void)bulk_arm_rx(port);

  /* Receive packets strictly preserving USB transfer boundary:
   * - terminate on short packet (pkt_len < active_mps, including ZLP)
   * - terminate when total == cap (without overflow)
   * - if total + pkt_len > cap: absorb/discard remaining packets until short
   *   packet so next recv_packet() stays in frame sync, then return OS_NO_MEMORY
   */
  for (;;)
    {
      os_result wres;
      uint32_t pkt_len;
      bool is_short;

      flags = spin_lock_irqsave(&priv->lock);
      if (port->closing || port->resetting || port->abort_seq != start_abort)
        {
          res = usb_bulk_res(OS_CANCELLED);
          spin_unlock_irqrestore(&priv->lock, flags);
          break;
        }
      if (!port->configured || port->conn_gen != start_conn_gen)
        {
          res = usb_bulk_res(OS_DISCONNECTED);
          spin_unlock_irqrestore(&priv->lock, flags);
          break;
        }

      if (port->rx_pkt_ready)
        {
          pkt_len = port->rx_pkt_len;
          if (!overflowing)
            {
              if (pkt_len <= cap - total)
                {
                  if (pkt_len > 0u)
                    {
                      memcpy(buf + total, port->config.rx_buf, pkt_len);
                      total += pkt_len;
                    }
                }
              else
                {
                  overflowing = true;
                }
            }

          port->rx_pkt_ready = false;
          port->rx_pkt_len = 0u;
          spin_unlock_irqrestore(&priv->lock, flags);

          is_short = (pkt_len < (uint32_t)active_mps);

          /* Always re-arm OUT EP for either continuation or next message */
          (void)bulk_arm_rx(port);

          if (overflowing)
            {
              if (is_short)
                {
                  total = 0u;
                  res = usb_bulk_res(OS_NO_MEMORY);
                  break;
                }
              continue;
            }

          if (is_short || total == cap)
            {
              res = OS_RESULT_OK;
              break;
            }
          continue;
        }

      port->rx_waiters++;
      spin_unlock_irqrestore(&priv->lock, flags);

      wres = os_typed_sem_wait_deadline(&priv->rx_sem, deadline,
                                        OS_DOMAIN_USB);

      flags = spin_lock_irqsave(&priv->lock);
      if (port->rx_waiters > 0u)
        {
          port->rx_waiters--;
        }
      if (wres.code != OS_OK)
        {
          bool canc = port->closing || port->resetting ||
                      port->abort_seq != start_abort;
          bool disc = !port->configured || port->conn_gen != start_conn_gen;
          bool ready = port->rx_pkt_ready;
          spin_unlock_irqrestore(&priv->lock, flags);

          if (canc)
            {
              res = usb_bulk_res(OS_CANCELLED);
              break;
            }
          if (disc)
            {
              res = usb_bulk_res(OS_DISCONNECTED);
              break;
            }
          if (ready)
            {
              continue;
            }
          res = wres;
          break;
        }
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  flags = spin_lock_irqsave(&priv->lock);
  port->rx_in_progress = false;
  wake_rx = port->rx_waiters;
  spin_unlock_irqrestore(&priv->lock, flags);

  post_sem_n(&priv->rx_sem, wake_rx);

  if (res.code == OS_OK)
    {
      *out_len = total;
    }

  bulk_release_op(port);
  return res;
}

os_result os_usb_bulk_abort(os_usb_bulk bulk)
{
  struct os_usb_bulk_port *port = NULL;
  usb_bulk_sync_priv *priv;
  uint32_t wake_rx;
  uint32_t wake_tx;
  os_result res;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return usb_bulk_res(OS_INVALID_CONTEXT);
    }

  res = bulk_acquire_op(bulk, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = bulk_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  port->abort_seq++;
  wake_rx = port->rx_waiters;
  wake_tx = port->tx_waiters;
  spin_unlock_irqrestore(&priv->lock, flags);

  post_sem_n(&priv->rx_sem, wake_rx);
  post_sem_n(&priv->tx_done_sem, wake_tx);

  bulk_release_op(port);
  return OS_RESULT_OK;
}

os_result os_usb_bulk_is_connected(os_usb_bulk bulk, bool *out_connected)
{
  struct os_usb_bulk_port *port = NULL;
  usb_bulk_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  if (out_connected == NULL)
    {
      return usb_bulk_res(OS_INVALID_ARGUMENT);
    }

  res = bulk_acquire_op(bulk, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = bulk_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  *out_connected = port->configured;
  spin_unlock_irqrestore(&priv->lock, flags);

  bulk_release_op(port);
  return OS_RESULT_OK;
}

os_result os_usb_bulk_set_listener(os_usb_bulk bulk,
                                   os_usb_bulk_listener *listener,
                                   uint32_t mask)
{
  struct os_usb_bulk_port *port = NULL;
  usb_bulk_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return usb_bulk_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL && mask != 0u && listener->on_event == NULL)
    {
      return usb_bulk_res(OS_INVALID_ARGUMENT);
    }

  res = bulk_acquire_op(bulk, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = bulk_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (listener == NULL || mask == 0u)
    {
      port->listener = NULL;
      port->listener_mask = 0u;
    }
  else
    {
      port->listener = listener;
      port->listener_mask = mask;
    }

  while (port->callback_running > 0u)
    {
      port->quiesce_waiters++;
      spin_unlock_irqrestore(&priv->lock, flags);
      (void)nxsem_wait_uninterruptible(&priv->quiesce_sem);
      flags = spin_lock_irqsave(&priv->lock);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  bulk_release_op(port);
  return OS_RESULT_OK;
}
