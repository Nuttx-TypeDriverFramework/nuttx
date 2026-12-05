#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>

#include <nuttx/typed/backend/mtd.h>
#include <nuttx/typed/backend/mtd_storage.h>
#include <nuttx/typed/mtd.h>
#include <nuttx/typed/platform.h>
#include <string.h>

typedef enum mtd_io_op_kind
{
  MTD_IO_OP_INDIRECT  = 0u,
  MTD_IO_OP_XIP_ENTER = 1u,
  MTD_IO_OP_XIP_EXIT  = 2u
} mtd_io_op_kind;

typedef enum mtd_wait_outcome
{
  MTD_WAIT_NONE      = 0u,
  MTD_WAIT_GRANTED   = 1u,
  MTD_WAIT_CANCELLED = 2u,
  MTD_WAIT_BUSY      = 3u
} mtd_wait_outcome;

typedef struct mtd_io_waiter
{
  struct mtd_io_waiter *next;
  struct mtd_io_waiter *wake_next;
  sem_t sem;
  mtd_io_op_kind kind;
  mtd_wait_outcome outcome;
  bool poster_claiming;
} mtd_io_waiter;

typedef struct mtd_sync_priv
{
  spinlock_t lock;
  sem_t close_quiesce_sem;
  mtd_io_waiter *wait_head;
  bool io_locked;
  bool xip_entering;
  bool xip_exiting;
  os_mtd_port *next_port;
} mtd_sync_priv;

_Static_assert(sizeof(mtd_sync_priv) <=
               sizeof(((struct os_mtd_port *)0)->sync_storage),
               "os_mtd_port.sync_storage too small for mtd_sync_priv");
_Static_assert(_Alignof(mtd_sync_priv) <= _Alignof(uintptr_t),
               "os_mtd_port.sync_storage alignment mismatch");

static spinlock_t g_mtd_list_lock = SP_UNLOCKED;
static os_mtd_port *g_mtd_ports_head;
static uint16_t g_next_mtd_slot;

static inline os_result mtd_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_STORAGE, 0u, 0u);
}

static inline mtd_sync_priv *port_priv(os_mtd_port *port)
{
  return (mtd_sync_priv *)(uintptr_t)port->sync_storage;
}

static os_mtd_port *find_port_by_slot(uint16_t slot)
{
  irqstate_t flags = spin_lock_irqsave(&g_mtd_list_lock);
  os_mtd_port *cur = g_mtd_ports_head;

  while (cur != NULL)
    {
      if (cur->slot_index == slot)
        {
          spin_unlock_irqrestore(&g_mtd_list_lock, flags);
          return cur;
        }
      cur = port_priv(cur)->next_port;
    }

  spin_unlock_irqrestore(&g_mtd_list_lock, flags);
  return NULL;
}

static os_result acquire_mtd_op(os_mtd h, os_mtd_port **out_port)
{
  uint16_t slot = 0u;
  uint16_t gen  = 0u;
  os_mtd_port *port;
  mtd_sync_priv *priv;
  irqstate_t flags;

  if (!os_handle_unpack(h.v, &slot, &gen))
    {
      return mtd_res(OS_NOT_FOUND);
    }

  port = find_port_by_slot(slot);
  if (port == NULL || !port->initialized)
    {
      return mtd_res(OS_NOT_FOUND);
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (!port->open || port->closing || port->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return mtd_res(OS_NOT_FOUND);
    }

  port->active_ops++;
  spin_unlock_irqrestore(&priv->lock, flags);
  *out_port = port;
  return OS_RESULT_OK;
}

static void release_mtd_op(os_mtd_port *port)
{
  mtd_sync_priv *priv = port_priv(port);
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  if (port->active_ops > 0u)
    {
      port->active_ops--;
    }
  if (port->closing && port->active_ops == 0u)
    {
      (void)nxsem_post(&priv->close_quiesce_sem);
    }

  spin_unlock_irqrestore(&priv->lock, flags);
}

static mtd_io_waiter *detach_all_mtd_waiters_locked(mtd_sync_priv *priv)
{
  mtd_io_waiter *head = priv->wait_head;
  mtd_io_waiter *cur = head;

  priv->wait_head = NULL;
  while (cur != NULL)
    {
      mtd_io_waiter *next = cur->next;
      cur->next = NULL;
      cur->outcome = MTD_WAIT_CANCELLED;
      cur->poster_claiming = true;
      cur->wake_next = next;
      cur = next;
    }

  return head;
}

static mtd_io_waiter *detach_xip_incompatible_waiters_locked(
    mtd_sync_priv *priv)
{
  mtd_io_waiter *detached_head = NULL;
  mtd_io_waiter **detached_tail = &detached_head;
  mtd_io_waiter **pp = &priv->wait_head;

  while (*pp != NULL)
    {
      mtd_io_waiter *cur = *pp;
      if (cur->kind != MTD_IO_OP_XIP_EXIT)
        {
          *pp = cur->next;
          cur->next = NULL;
          cur->outcome = MTD_WAIT_BUSY;
          cur->poster_claiming = true;
          cur->wake_next = NULL;
          *detached_tail = cur;
          detached_tail = &cur->wake_next;
        }
      else
        {
          pp = &cur->next;
        }
    }

  return detached_head;
}

static void post_detached_mtd_waiters(mtd_io_waiter *head)
{
  while (head != NULL)
    {
      mtd_io_waiter *next = head->wake_next;
      head->wake_next = NULL;
      (void)nxsem_post(&head->sem);
      head = next;
    }
}

static void release_mtd_io(mtd_sync_priv *priv)
{
  mtd_io_waiter *next_owner = NULL;
  irqstate_t flags = spin_lock_irqsave(&priv->lock);

  if (priv->wait_head != NULL)
    {
      next_owner = priv->wait_head;
      priv->wait_head = next_owner->next;
      next_owner->next = NULL;
      next_owner->outcome = MTD_WAIT_GRANTED;
      next_owner->poster_claiming = true;
    }
  else
    {
      priv->io_locked = false;
    }

  spin_unlock_irqrestore(&priv->lock, flags);

  if (next_owner != NULL)
    {
      (void)nxsem_post(&next_owner->sem);
    }
}

static os_result acquire_mtd_io(os_mtd_port *port,
                                mtd_io_op_kind kind,
                                os_deadline deadline,
                                bool *out_acquired)
{
  mtd_sync_priv *priv = port_priv(port);
  mtd_io_waiter w;
  mtd_io_waiter **tail;
  os_result wres;
  irqstate_t flags;

  if (out_acquired != NULL)
    {
      *out_acquired = false;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (port->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return mtd_res(OS_CANCELLED);
    }

  if (kind != MTD_IO_OP_XIP_EXIT &&
      (port->xip_active || priv->xip_entering || priv->xip_exiting))
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return mtd_res(OS_BUSY);
    }

  if (!priv->io_locked)
    {
      if (kind == MTD_IO_OP_XIP_EXIT)
        {
          if (!port->xip_active)
            {
              spin_unlock_irqrestore(&priv->lock, flags);
              return OS_RESULT_OK;
            }
          priv->xip_exiting = true;
        }
      else if (kind == MTD_IO_OP_XIP_ENTER)
        {
          priv->xip_entering = true;
        }

      priv->io_locked = true;
      spin_unlock_irqrestore(&priv->lock, flags);
      if (out_acquired != NULL)
        {
          *out_acquired = true;
        }
      return OS_RESULT_OK;
    }

  memset(&w, 0, sizeof(w));
  w.kind = kind;
  w.outcome = MTD_WAIT_NONE;
  (void)nxsem_init(&w.sem, 0, 0);
  tail = &priv->wait_head;
  while (*tail != NULL)
    {
      tail = &(*tail)->next;
    }
  *tail = &w;
  spin_unlock_irqrestore(&priv->lock, flags);

  wres = os_typed_sem_wait_deadline(&w.sem, deadline, OS_DOMAIN_STORAGE);

  flags = spin_lock_irqsave(&priv->lock);
  if (!w.poster_claiming)
    {
      mtd_io_waiter **pp = &priv->wait_head;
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
      return mtd_res(wres.code != OS_OK ? wres.code : OS_TIMEOUT);
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (wres.code != OS_OK)
    {
      while (os_typed_sem_wait_deadline(&w.sem,
                                        OS_DEADLINE_INFINITE,
                                        OS_DOMAIN_STORAGE).code != OS_OK)
        {
        }
    }
  (void)nxsem_destroy(&w.sem);

  if (w.outcome == MTD_WAIT_GRANTED)
    {
      flags = spin_lock_irqsave(&priv->lock);
      if (port->closing)
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          release_mtd_io(priv);
          return mtd_res(OS_CANCELLED);
        }

      if (kind != MTD_IO_OP_XIP_EXIT &&
          (port->xip_active || priv->xip_entering || priv->xip_exiting))
        {
          spin_unlock_irqrestore(&priv->lock, flags);
          release_mtd_io(priv);
          return mtd_res(OS_BUSY);
        }

      if (kind == MTD_IO_OP_XIP_EXIT)
        {
          if (!port->xip_active)
            {
              spin_unlock_irqrestore(&priv->lock, flags);
              release_mtd_io(priv);
              return OS_RESULT_OK;
            }
          priv->xip_exiting = true;
        }
      else if (kind == MTD_IO_OP_XIP_ENTER)
        {
          priv->xip_entering = true;
        }

      spin_unlock_irqrestore(&priv->lock, flags);
      if (out_acquired != NULL)
        {
          *out_acquired = true;
        }
      return OS_RESULT_OK;
    }

  if (w.outcome == MTD_WAIT_BUSY)
    {
      return mtd_res(OS_BUSY);
    }

  return mtd_res(OS_CANCELLED);
}

void os_mtd_family_reset(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_mtd_list_lock);
  os_mtd_port *cur = g_mtd_ports_head;

  g_mtd_ports_head = NULL;
  g_next_mtd_slot = 0u;
  spin_unlock_irqrestore(&g_mtd_list_lock, flags);

  while (cur != NULL)
    {
      mtd_sync_priv *priv = port_priv(cur);
      os_mtd_port *next = priv->next_port;

      if (cur->initialized)
        {
          (void)nxsem_destroy(&priv->close_quiesce_sem);
          priv->wait_head = NULL;
          priv->io_locked = false;
          priv->xip_entering = false;
          priv->xip_exiting = false;
          cur->initialized = false;
          cur->registered = false;
          cur->open = false;
          cur->closing = false;
          cur->xip_active = false;
          cur->active_ops = 0u;
        }

      cur = next;
    }
}

os_mtd_port *os_mtd_backend_register(const os_device_desc *dev,
                                    os_mtd_backend *hw)
{
  os_mtd_dev *mdev;
  os_mtd_port *port;
  const os_mtd_family_config_t *fcfg;
  mtd_sync_priv *priv;
  irqstate_t flags;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_MTD || hw == NULL || hw->ops == NULL ||
      hw->ops->get_info == NULL || hw->ops->read == NULL ||
      hw->ops->write == NULL || hw->ops->erase == NULL)
    {
      return NULL;
    }

  fcfg = (const os_mtd_family_config_t *)(uintptr_t)dev->family_config;
  mdev = (os_mtd_dev *)(uintptr_t)dev->runtime;
  port = &mdev->port;
  priv = port_priv(port);

  if (!port->initialized)
    {
      memset(port, 0, sizeof(*port));
      priv = port_priv(port);
      priv->lock = SP_UNLOCKED;
      (void)nxsem_init(&priv->close_quiesce_sem, 0, 0);
      priv->wait_head = NULL;
      priv->io_locked = false;
      port->generation = 1u;
      port->initialized = true;
    }

  port->dev = dev;
  port->hw = hw;
  port->config = *fcfg;

  flags = spin_lock_irqsave(&g_mtd_list_lock);
  if (!port->registered)
    {
      os_mtd_port *it = g_mtd_ports_head;
      bool already_linked = false;
      while (it != NULL)
        {
          if (it == port)
            {
              already_linked = true;
              break;
            }
          it = port_priv(it)->next_port;
        }
      if (!already_linked)
        {
          port->slot_index = g_next_mtd_slot++;
          priv->next_port = g_mtd_ports_head;
          g_mtd_ports_head = port;
        }
      port->registered = true;
    }
  spin_unlock_irqrestore(&g_mtd_list_lock, flags);

  return port;
}

static os_result open_mtd_device(const os_device_desc *dev, os_mtd *out)
{
  os_mtd_dev *mdev;
  os_mtd_port *port;
  mtd_sync_priv *priv;
  uint16_t gen;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
    }
  if (dev == NULL || out == NULL)
    {
      return mtd_res(OS_INVALID_ARGUMENT);
    }
  if (up_interrupt_context())
    {
      return mtd_res(OS_INVALID_CONTEXT);
    }
  if (dev->family != OS_FAMILY_MTD)
    {
      return mtd_res(OS_TYPE_MISMATCH);
    }
  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return mtd_res(OS_UNAVAILABLE);
    }

  mdev = (os_mtd_dev *)(uintptr_t)dev->runtime;
  port = &mdev->port;
  if (!port->initialized || !port->registered || port->hw == NULL)
    {
      return mtd_res(OS_UNAVAILABLE);
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (port->open || port->closing)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return mtd_res(OS_BUSY);
    }
  port->open = true;
  port->closing = false;
  port->xip_active = false;
  port->active_ops = 0u;
  spin_unlock_irqrestore(&priv->lock, flags);

  if (port->hw->ops->open != NULL)
    {
      res = port->hw->ops->open(port->hw);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&priv->lock);
          port->open = false;
          spin_unlock_irqrestore(&priv->lock, flags);
          return res;
        }
    }

  flags = spin_lock_irqsave(&priv->lock);
  priv->wait_head = NULL;
  priv->io_locked = false;
  priv->xip_entering = false;
  priv->xip_exiting = false;
  port->xip_active = false;
  if (port->generation == 0u)
    {
      port->generation = 1u;
    }
  gen = port->generation;
  spin_unlock_irqrestore(&priv->lock, flags);

  out->v = os_handle_pack(port->slot_index, gen);
  return OS_RESULT_OK;
}

os_result os_mtd_open(const os_mtd_alias *alias, os_mtd *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
    }
  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return mtd_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_MTD, &dev);
  if (res.code != OS_OK)
    {
      return mtd_res(res.code);
    }

  return open_mtd_device(dev, out);
}

os_result os_mtd_open_path(const char *path, os_mtd *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      out->v = 0u;
    }
  if (path == NULL || out == NULL)
    {
      return mtd_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_MTD, &dev);
  if (res.code != OS_OK)
    {
      return mtd_res(res.code);
    }

  return open_mtd_device(dev, out);
}

os_result os_mtd_close(os_mtd mtd, os_deadline deadline)
{
  uint16_t slot = 0u;
  uint16_t gen  = 0u;
  os_mtd_port *port;
  mtd_sync_priv *priv;
  mtd_io_waiter *wake_waiters;
  bool need_wait;
  bool can_abort;
  bool need_xip_exit;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return mtd_res(OS_INVALID_CONTEXT);
    }
  if (!os_handle_unpack(mtd.v, &slot, &gen))
    {
      return mtd_res(OS_NOT_FOUND);
    }

  port = find_port_by_slot(slot);
  if (port == NULL || !port->initialized)
    {
      return mtd_res(OS_NOT_FOUND);
    }

  priv = port_priv(port);
  flags = spin_lock_irqsave(&priv->lock);
  if (!port->open || port->closing || port->generation != gen)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return mtd_res(OS_NOT_FOUND);
    }

  port->closing = true;
  wake_waiters = detach_all_mtd_waiters_locked(priv);
  need_wait = (port->active_ops > 0u);
  can_abort = need_wait &&
              !port->xip_active &&
              !priv->xip_entering &&
              !priv->xip_exiting;
  os_typed_sem_drain(&priv->close_quiesce_sem);
  spin_unlock_irqrestore(&priv->lock, flags);

  post_detached_mtd_waiters(wake_waiters);
  if (can_abort && port->hw->ops->abort != NULL)
    {
      port->hw->ops->abort(port->hw);
    }

  while (need_wait)
    {
      os_result wres = os_typed_sem_wait_deadline(&priv->close_quiesce_sem,
                                                  deadline,
                                                  OS_DOMAIN_STORAGE);
      flags = spin_lock_irqsave(&priv->lock);
      need_wait = (port->active_ops > 0u);
      if (need_wait && wres.code != OS_OK)
        {
          port->closing = false;
          spin_unlock_irqrestore(&priv->lock, flags);
          return mtd_res(wres.code);
        }
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  flags = spin_lock_irqsave(&priv->lock);
  need_xip_exit = port->xip_active;
  if (need_xip_exit)
    {
      priv->xip_exiting = true;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  if (need_xip_exit)
    {
      if (port->hw->ops->xip_exit != NULL)
        {
          (void)port->hw->ops->xip_exit(port->hw);
        }
      flags = spin_lock_irqsave(&priv->lock);
      port->xip_active = false;
      priv->xip_exiting = false;
      spin_unlock_irqrestore(&priv->lock, flags);
    }

  if (port->hw->ops->close != NULL)
    {
      port->hw->ops->close(port->hw);
    }

  flags = spin_lock_irqsave(&priv->lock);
  port->generation = os_handle_next_gen(port->generation);
  port->open = false;
  port->closing = false;
  port->xip_active = false;
  priv->xip_entering = false;
  priv->xip_exiting = false;
  priv->io_locked = false;
  priv->wait_head = NULL;
  spin_unlock_irqrestore(&priv->lock, flags);
  return OS_RESULT_OK;
}

os_result os_mtd_get_info(os_mtd mtd, os_mtd_info *out)
{
  os_mtd_port *port = NULL;
  os_result res;

  if (out == NULL)
    {
      return mtd_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_mtd_op(mtd, &port));
  memset(out, 0, sizeof(*out));
  res = port->hw->ops->get_info(port->hw, out);
  release_mtd_op(port);
  return res;
}

os_result os_mtd_read(os_mtd mtd,
                      uint64_t offset,
                      uint8_t *buf,
                      uint32_t len,
                      os_deadline deadline)
{
  os_mtd_port *port = NULL;
  mtd_sync_priv *priv;
  os_mtd_info info;
  os_result res;

  if (up_interrupt_context())
    {
      return mtd_res(OS_INVALID_CONTEXT);
    }
  if (buf == NULL || len == 0u)
    {
      return mtd_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_mtd_op(mtd, &port));
  memset(&info, 0, sizeof(info));
  res = port->hw->ops->get_info(port->hw, &info);
  if (res.code != OS_OK)
    {
      release_mtd_op(port);
      return res;
    }
  if (offset > info.total_bytes || (uint64_t)len > (info.total_bytes - offset))
    {
      release_mtd_op(port);
      return mtd_res(OS_INVALID_ARGUMENT);
    }

  priv = port_priv(port);
  res = acquire_mtd_io(port, MTD_IO_OP_INDIRECT, deadline, NULL);
  if (res.code != OS_OK)
    {
      release_mtd_op(port);
      return res;
    }

  res = port->hw->ops->read(port->hw, offset, buf, len, deadline);
  release_mtd_io(priv);
  release_mtd_op(port);
  return res;
}

os_result os_mtd_write(os_mtd mtd,
                       uint64_t offset,
                       const uint8_t *buf,
                       uint32_t len,
                       os_deadline deadline)
{
  os_mtd_port *port = NULL;
  mtd_sync_priv *priv;
  os_mtd_info info;
  os_result res;

  if (up_interrupt_context())
    {
      return mtd_res(OS_INVALID_CONTEXT);
    }
  if (buf == NULL || len == 0u)
    {
      return mtd_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_mtd_op(mtd, &port));
  memset(&info, 0, sizeof(info));
  res = port->hw->ops->get_info(port->hw, &info);
  if (res.code != OS_OK)
    {
      release_mtd_op(port);
      return res;
    }
  if (offset > info.total_bytes || (uint64_t)len > (info.total_bytes - offset))
    {
      release_mtd_op(port);
      return mtd_res(OS_INVALID_ARGUMENT);
    }

  priv = port_priv(port);
  res = acquire_mtd_io(port, MTD_IO_OP_INDIRECT, deadline, NULL);
  if (res.code != OS_OK)
    {
      release_mtd_op(port);
      return res;
    }

  res = port->hw->ops->write(port->hw, offset, buf, len, deadline);
  release_mtd_io(priv);
  release_mtd_op(port);
  return res;
}

os_result os_mtd_erase(os_mtd mtd,
                       uint64_t offset,
                       uint64_t len,
                       os_deadline deadline)
{
  os_mtd_port *port = NULL;
  mtd_sync_priv *priv;
  os_mtd_info info;
  os_result res;

  if (up_interrupt_context())
    {
      return mtd_res(OS_INVALID_CONTEXT);
    }
  if (len == 0u)
    {
      return mtd_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_mtd_op(mtd, &port));
  memset(&info, 0, sizeof(info));
  res = port->hw->ops->get_info(port->hw, &info);
  if (res.code != OS_OK)
    {
      release_mtd_op(port);
      return res;
    }
  if (info.erase_size == 0u ||
      (offset % info.erase_size) != 0u ||
      (len % info.erase_size) != 0u)
    {
      release_mtd_op(port);
      return mtd_res(OS_ALIGNMENT_ERROR);
    }
  if (offset > info.total_bytes || len > (info.total_bytes - offset))
    {
      release_mtd_op(port);
      return mtd_res(OS_INVALID_ARGUMENT);
    }

  priv = port_priv(port);
  res = acquire_mtd_io(port, MTD_IO_OP_INDIRECT, deadline, NULL);
  if (res.code != OS_OK)
    {
      release_mtd_op(port);
      return res;
    }

  res = port->hw->ops->erase(port->hw, offset, len, deadline);
  release_mtd_io(priv);
  release_mtd_op(port);
  return res;
}

os_result os_mtd_xip_enter(os_mtd mtd,
                           os_mtd_xip_view *out,
                           os_deadline deadline)
{
  os_mtd_port *port = NULL;
  mtd_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  if (out != NULL)
    {
      memset(out, 0, sizeof(*out));
    }
  if (up_interrupt_context())
    {
      return mtd_res(OS_INVALID_CONTEXT);
    }
  if (out == NULL)
    {
      return mtd_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_mtd_op(mtd, &port));
  if (port->hw->ops->xip_enter == NULL || port->hw->ops->xip_exit == NULL)
    {
      release_mtd_op(port);
      return mtd_res(OS_UNSUPPORTED);
    }

  priv = port_priv(port);
  res = acquire_mtd_io(port, MTD_IO_OP_XIP_ENTER, deadline, NULL);
  if (res.code != OS_OK)
    {
      release_mtd_op(port);
      return res;
    }

  res = port->hw->ops->xip_enter(port->hw, out, deadline);
  if (res.code == OS_OK)
    {
      mtd_io_waiter *busy_waiters;
      mtd_io_waiter *next_owner = NULL;

      flags = spin_lock_irqsave(&priv->lock);
      priv->xip_entering = false;
      port->xip_active = true;
      busy_waiters = detach_xip_incompatible_waiters_locked(priv);
      if (priv->wait_head != NULL)
        {
          next_owner = priv->wait_head;
          priv->wait_head = next_owner->next;
          next_owner->next = NULL;
          next_owner->outcome = MTD_WAIT_GRANTED;
          next_owner->poster_claiming = true;
        }
      else
        {
          priv->io_locked = false;
        }
      spin_unlock_irqrestore(&priv->lock, flags);

      post_detached_mtd_waiters(busy_waiters);
      if (next_owner != NULL)
        {
          (void)nxsem_post(&next_owner->sem);
        }
    }
  else
    {
      memset(out, 0, sizeof(*out));
      flags = spin_lock_irqsave(&priv->lock);
      priv->xip_entering = false;
      port->xip_active = false;
      spin_unlock_irqrestore(&priv->lock, flags);
      release_mtd_io(priv);
    }

  release_mtd_op(port);
  return res;
}

os_result os_mtd_xip_exit(os_mtd mtd)
{
  os_mtd_port *port = NULL;
  mtd_sync_priv *priv;
  bool acquired = false;
  os_result res;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return mtd_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_mtd_op(mtd, &port));
  if (port->hw->ops->xip_exit == NULL)
    {
      release_mtd_op(port);
      return mtd_res(OS_UNSUPPORTED);
    }

  priv = port_priv(port);
  res = acquire_mtd_io(port, MTD_IO_OP_XIP_EXIT, OS_DEADLINE_INFINITE,
                       &acquired);
  if (res.code != OS_OK)
    {
      release_mtd_op(port);
      return res;
    }

  if (!acquired)
    {
      release_mtd_op(port);
      return OS_RESULT_OK;
    }

  res = port->hw->ops->xip_exit(port->hw);
  flags = spin_lock_irqsave(&priv->lock);
  priv->xip_exiting = false;
  if (res.code == OS_OK)
    {
      port->xip_active = false;
    }
  spin_unlock_irqrestore(&priv->lock, flags);

  release_mtd_io(priv);
  release_mtd_op(port);
  return res;
}
