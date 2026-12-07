#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/core/internal.h>

#include <nuttx/typed/backend/can.h>
#include <nuttx/typed/backend/can_storage.h>
#include <nuttx/typed/can.h>
#include <nuttx/typed/platform.h>
#include <string.h>

#define OS_CAN_POLL_SLICE_NS UINT64_C(1000000)

typedef struct can_waiter
{
  struct can_waiter *next;
  struct can_waiter *wake_next;
  sem_t              sem;
  bool               granted;
  bool               poster_claiming;
} can_waiter;

typedef struct can_sync_priv
{
  os_typed_session       session;
  sem_t                  rx_sem;
  sem_t                  tx_sem;
  os_typed_listener_slot listener_slot;
  os_typed_reg_node      reg_node;
  can_waiter            *tx_lock_waiters;
  can_waiter            *drain_waiters;
  can_waiter            *ctrl_waiters;
  can_waiter            *ctrl_quiesce_waiter;
  can_waiter            *hw_io_waiters;
  uint32_t               hw_io_active;
  bool                   tx_locked;
  bool                   ctrl_busy;
  bool                   pending_tx_abort;
} can_sync_priv;

_Static_assert(sizeof(can_sync_priv) <=
               sizeof(((struct os_can_dev *)0)->sync_storage),
               "os_can_dev.sync_storage too small for can_sync_priv");
_Static_assert(_Alignof(can_sync_priv) <= _Alignof(uint64_t),
               "os_can_dev.sync_storage alignment mismatch");

static os_typed_registry g_can_registry = OS_TYPED_REGISTRY_INIT;

static inline os_result can_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_CAN, 0u, 0u);
}

static inline os_result can_err(uint16_t code, os_can_error_detail detail)
{
  return os_typed_res(code, OS_DOMAIN_CAN, 0u, (uint32_t)detail);
}

static inline can_sync_priv *dev_priv(os_can_dev *st)
{
  return (can_sync_priv *)(uintptr_t)st->sync_storage;
}

static inline uint32_t sat_add_u32(uint32_t a, uint32_t b)
{
  return os_typed_sat_add_u32(a, b);
}

static inline bool deadline_expired(os_deadline deadline)
{
  return os_typed_deadline_expired(deadline);
}

static inline os_deadline bounded_poll_deadline(os_deadline deadline)
{
  os_deadline slice;
  uint64_t now = os_typed_now_ns();
  uint64_t target = (now <= UINT64_MAX - OS_CAN_POLL_SLICE_NS)
                      ? (now + OS_CAN_POLL_SLICE_NS)
                      : UINT64_MAX;

  if (deadline.monotonic_ns == UINT64_MAX || target < deadline.monotonic_ns)
    {
      slice.monotonic_ns = target;
      return slice;
    }

  return deadline;
}

static inline bool valid_can_mode(os_can_mode mode)
{
  return mode == OS_CAN_MODE_NORMAL ||
         mode == OS_CAN_MODE_LISTEN_ONLY ||
         mode == OS_CAN_MODE_INTERNAL_LOOPBACK ||
         mode == OS_CAN_MODE_EXTERNAL_LOOPBACK;
}

static inline os_can_dev *dev_from_reg_node(os_typed_reg_node *node)
{
  can_sync_priv *priv = OS_CONTAINER_OF(node, can_sync_priv, reg_node);
  return (os_can_dev *)((uintptr_t)priv -
                        offsetof(struct os_can_dev, sync_storage));
}

static os_can_dev *find_dev_by_slot(uint16_t slot)
{
  os_typed_reg_node *node = os_typed_reg_find(&g_can_registry, slot);
  return (node != NULL) ? dev_from_reg_node(node) : NULL;
}

static can_waiter *detach_all_waiters_locked(can_waiter **list_head)
{
  can_waiter *wake_head = NULL;
  can_waiter **wake_tail = &wake_head;
  can_waiter *cur = *list_head;

  *list_head = NULL;
  while (cur != NULL)
    {
      can_waiter *next = cur->next;
      cur->next = NULL;
      cur->granted = false;
      cur->poster_claiming = true;
      cur->wake_next = NULL;
      *wake_tail = cur;
      wake_tail = &cur->wake_next;
      cur = next;
    }

  return wake_head;
}

static void post_detached_waiters(can_waiter *wake_head)
{
  while (wake_head != NULL)
    {
      can_waiter *next = wake_head->wake_next;
      wake_head->wake_next = NULL;
      (void)nxsem_post(&wake_head->sem);
      wake_head = next;
    }
}

static os_result acquire_session_op(os_can handle, os_can_dev **out_st)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_can_dev *st;

  *out_st = NULL;
  if (!os_handle_unpack(handle.v, &slot, &gen))
    {
      return can_res(OS_NOT_FOUND);
    }

  st = find_dev_by_slot(slot);
  if (st == NULL || !st->initialized)
    {
      return can_res(OS_NOT_FOUND);
    }

  OS_TRY(os_typed_session_acquire_op(&dev_priv(st)->session,
                                     handle.v,
                                     OS_DOMAIN_CAN,
                                     true,
                                     NULL));
  *out_st = st;
  return OS_RESULT_OK;
}

static void release_session_op(os_can_dev *st)
{
  os_typed_session_release_op(&dev_priv(st)->session);
}

static void invoke_listener_unlocked(os_can_dev *st, uint32_t raw_events)
{
  can_sync_priv *priv = dev_priv(st);
  os_can_listener *cb = NULL;
  uint32_t matched = 0u;
  uint32_t drain_posts;
  uint32_t session_posts;
  irqstate_t flags;

  if (raw_events == 0u)
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (st->listener != NULL && st->listener->on_event != NULL)
    {
      matched = raw_events & st->listener_mask;
      if (matched != 0u &&
          os_typed_session_try_enter_op_locked(&priv->session))
        {
          if (os_typed_listener_slot_enter_locked(&priv->listener_slot))
            {
              cb = st->listener;
            }
          else
            {
              uint32_t wake_s =
                os_typed_session_leave_op_locked(&priv->session);
              spin_unlock_irqrestore(&priv->session.lock, flags);
              os_typed_session_notify_quiesce(&priv->session, wake_s);
              return;
            }
        }
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (cb == NULL)
    {
      return;
    }

  cb->on_event(cb, matched);

  flags = spin_lock_irqsave(&priv->session.lock);
  drain_posts = os_typed_listener_slot_leave_locked(&priv->listener_slot);
  session_posts = os_typed_session_leave_op_locked(&priv->session);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_listener_slot_notify_quiesce(&priv->listener_slot, drain_posts);
  os_typed_session_notify_quiesce(&priv->session, session_posts);
}

static void release_tx_lock(can_sync_priv *priv)
{
  can_waiter *next_owner = NULL;
  irqstate_t flags = spin_lock_irqsave(&priv->session.lock);

  if (priv->tx_lock_waiters != NULL)
    {
      next_owner = priv->tx_lock_waiters;
      priv->tx_lock_waiters = next_owner->next;
      next_owner->next = NULL;
      next_owner->granted = true;
      next_owner->poster_claiming = true;
    }
  else
    {
      priv->tx_locked = false;
    }

  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (next_owner != NULL)
    {
      (void)nxsem_post(&next_owner->sem);
    }
}

static os_result acquire_tx_lock(os_can_dev *st,
                                 uint32_t start_abort_seq,
                                 os_deadline deadline)
{
  can_sync_priv *priv = dev_priv(st);
  can_waiter w;
  can_waiter **tail;
  os_result wres;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->session.lock);
  if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return can_res(OS_CANCELLED);
    }

  if (st->current_mode == OS_CAN_MODE_LISTEN_ONLY)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return can_err(OS_PERMISSION_DENIED, OS_CAN_ERR_LISTEN_ONLY);
    }

  if (st->bus_off)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return can_err(OS_IO_ERROR, OS_CAN_ERR_BUS_OFF);
    }

  if (!priv->tx_locked)
    {
      priv->tx_locked = true;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return OS_RESULT_OK;
    }

  if (deadline.monotonic_ns == 0u)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return can_res(OS_TIMEOUT);
    }

  memset(&w, 0, sizeof(w));
  (void)nxsem_init(&w.sem, 0, 0);
  (void)nxsem_set_protocol(&w.sem, SEM_PRIO_NONE);
  tail = &priv->tx_lock_waiters;
  while (*tail != NULL)
    {
      tail = &(*tail)->next;
    }
  *tail = &w;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  wres = os_typed_sem_wait_deadline(&w.sem, deadline, OS_DOMAIN_CAN);

  flags = spin_lock_irqsave(&priv->session.lock);
  if (!w.poster_claiming)
    {
      can_waiter **pp = &priv->tx_lock_waiters;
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
      spin_unlock_irqrestore(&priv->session.lock, flags);
      (void)nxsem_destroy(&w.sem);
      return can_res(wres.code != OS_OK ? wres.code : OS_TIMEOUT);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (wres.code != OS_OK)
    {
      (void)os_typed_sem_wait_deadline(&w.sem,
                                       OS_DEADLINE_INFINITE,
                                       OS_DOMAIN_CAN);
    }
  (void)nxsem_destroy(&w.sem);

  if (w.granted)
    {
      bool cancelled;
      bool listen_only;
      bool bus_off;

      flags = spin_lock_irqsave(&priv->session.lock);
      cancelled =
        os_typed_session_is_aborted_locked(&priv->session, start_abort_seq);
      listen_only = (st->current_mode == OS_CAN_MODE_LISTEN_ONLY);
      bus_off = st->bus_off;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (cancelled)
        {
          release_tx_lock(priv);
          return can_res(OS_CANCELLED);
        }
      if (listen_only)
        {
          release_tx_lock(priv);
          return can_err(OS_PERMISSION_DENIED, OS_CAN_ERR_LISTEN_ONLY);
        }
      if (bus_off)
        {
          release_tx_lock(priv);
          return can_err(OS_IO_ERROR, OS_CAN_ERR_BUS_OFF);
        }
      return OS_RESULT_OK;
    }

  {
    bool cancelled;
    bool listen_only;
    bool bus_off;

    flags = spin_lock_irqsave(&priv->session.lock);
    cancelled =
      os_typed_session_is_aborted_locked(&priv->session, start_abort_seq);
    listen_only = (st->current_mode == OS_CAN_MODE_LISTEN_ONLY);
    bus_off = st->bus_off;
    spin_unlock_irqrestore(&priv->session.lock, flags);

    if (cancelled)
      {
        return can_res(OS_CANCELLED);
      }
    if (bus_off)
      {
        return can_err(OS_IO_ERROR, OS_CAN_ERR_BUS_OFF);
      }
    if (listen_only)
      {
        return can_err(OS_PERMISSION_DENIED, OS_CAN_ERR_LISTEN_ONLY);
      }
  }

  return can_res(OS_CANCELLED);
}

static void release_hw_io(os_can_dev *st)
{
  can_sync_priv *priv = dev_priv(st);
  can_waiter *wake_ctrl = NULL;
  irqstate_t flags = spin_lock_irqsave(&priv->session.lock);

  if (priv->hw_io_active > 0u)
    {
      priv->hw_io_active--;
    }

  if (priv->hw_io_active == 0u && priv->ctrl_quiesce_waiter != NULL)
    {
      wake_ctrl = priv->ctrl_quiesce_waiter;
      priv->ctrl_quiesce_waiter = NULL;
      wake_ctrl->poster_claiming = true;
    }

  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (wake_ctrl != NULL)
    {
      (void)nxsem_post(&wake_ctrl->sem);
    }
}

static os_result acquire_hw_io(os_can_dev *st,
                               uint32_t start_abort_seq,
                               bool check_tx_state,
                               bool check_bus_off,
                               os_deadline deadline)
{
  can_sync_priv *priv = dev_priv(st);
  irqstate_t flags;

  for (;;)
    {
      can_waiter w;
      can_waiter **tail;
      os_result wres;

      flags = spin_lock_irqsave(&priv->session.lock);
      if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return can_res(OS_CANCELLED);
        }
      if (check_tx_state && st->current_mode == OS_CAN_MODE_LISTEN_ONLY)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return can_err(OS_PERMISSION_DENIED, OS_CAN_ERR_LISTEN_ONLY);
        }
      if (check_bus_off && st->bus_off)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return can_err(OS_IO_ERROR, OS_CAN_ERR_BUS_OFF);
        }
      if (!priv->ctrl_busy)
        {
          priv->hw_io_active++;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return OS_RESULT_OK;
        }
      if (deadline_expired(deadline))
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return can_res(OS_TIMEOUT);
        }

      memset(&w, 0, sizeof(w));
      (void)nxsem_init(&w.sem, 0, 0);
      (void)nxsem_set_protocol(&w.sem, SEM_PRIO_NONE);
      tail = &priv->hw_io_waiters;
      while (*tail != NULL)
        {
          tail = &(*tail)->next;
        }
      *tail = &w;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      wres = os_typed_sem_wait_deadline(&w.sem, deadline, OS_DOMAIN_CAN);

      flags = spin_lock_irqsave(&priv->session.lock);
      if (!w.poster_claiming)
        {
          can_waiter **pp = &priv->hw_io_waiters;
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
          spin_unlock_irqrestore(&priv->session.lock, flags);
          (void)nxsem_destroy(&w.sem);
          return can_res(wres.code != OS_OK ? wres.code : OS_TIMEOUT);
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (wres.code != OS_OK)
        {
          (void)os_typed_sem_wait_deadline(&w.sem,
                                           OS_DEADLINE_INFINITE,
                                           OS_DOMAIN_CAN);
        }
      (void)nxsem_destroy(&w.sem);
    }
}

static void release_ctrl_quiesce(os_can_dev *st)
{
  can_sync_priv *priv = dev_priv(st);
  can_waiter *next_ctrl = NULL;
  can_waiter *io_wake = NULL;
  irqstate_t flags;

  for (;;)
    {
      bool run_abort = false;

      flags = spin_lock_irqsave(&priv->session.lock);
      if (priv->pending_tx_abort && !priv->session.closing &&
          st->hw != NULL && st->hw->ops != NULL &&
          st->hw->ops->tx_abort_all != NULL)
        {
          priv->pending_tx_abort = false;
          run_abort = true;
          spin_unlock_irqrestore(&priv->session.lock, flags);
        }
      else
        {
          priv->pending_tx_abort = false;
          if (priv->ctrl_waiters != NULL)
            {
              next_ctrl = priv->ctrl_waiters;
              priv->ctrl_waiters = next_ctrl->next;
              next_ctrl->next = NULL;
              next_ctrl->granted = true;
              next_ctrl->poster_claiming = true;
            }
          else
            {
              priv->ctrl_busy = false;
              io_wake = detach_all_waiters_locked(&priv->hw_io_waiters);
            }
          spin_unlock_irqrestore(&priv->session.lock, flags);
          break;
        }

      if (run_abort)
        {
          uint32_t aborted = 0u;
          (void)st->hw->ops->tx_abort_all(st->hw, &aborted);
          if (aborted > 0u)
            {
              flags = spin_lock_irqsave(&priv->session.lock);
              st->tx_abort_count = sat_add_u32(st->tx_abort_count, aborted);
              spin_unlock_irqrestore(&priv->session.lock, flags);
            }
        }
    }

  if (next_ctrl != NULL)
    {
      (void)nxsem_post(&next_ctrl->sem);
    }
  post_detached_waiters(io_wake);
}

static os_result acquire_ctrl_quiesce(os_can_dev *st,
                                      uint32_t start_abort_seq,
                                      bool honor_abort,
                                      os_deadline deadline)
{
  can_sync_priv *priv = dev_priv(st);
  irqstate_t flags;

  /* Phase A: acquire exclusive control-plane ownership (priv->ctrl_busy) */
  for (;;)
    {
      can_waiter w;
      can_waiter **tail;
      os_result wres;

      flags = spin_lock_irqsave(&priv->session.lock);
      if (priv->session.closing ||
          (honor_abort && priv->session.abort_seq != start_abort_seq))
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return can_res(OS_CANCELLED);
        }
      if (!priv->ctrl_busy)
        {
          priv->ctrl_busy = true;
          break;
        }
      if (deadline_expired(deadline))
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          return can_res(OS_TIMEOUT);
        }

      memset(&w, 0, sizeof(w));
      (void)nxsem_init(&w.sem, 0, 0);
      (void)nxsem_set_protocol(&w.sem, SEM_PRIO_NONE);
      tail = &priv->ctrl_waiters;
      while (*tail != NULL)
        {
          tail = &(*tail)->next;
        }
      *tail = &w;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      wres = os_typed_sem_wait_deadline(&w.sem, deadline, OS_DOMAIN_CAN);

      flags = spin_lock_irqsave(&priv->session.lock);
      if (!w.poster_claiming)
        {
          can_waiter **pp = &priv->ctrl_waiters;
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
          spin_unlock_irqrestore(&priv->session.lock, flags);
          (void)nxsem_destroy(&w.sem);
          return can_res(wres.code != OS_OK ? wres.code : OS_TIMEOUT);
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (wres.code != OS_OK)
        {
          (void)os_typed_sem_wait_deadline(&w.sem,
                                           OS_DEADLINE_INFINITE,
                                           OS_DOMAIN_CAN);
        }
      (void)nxsem_destroy(&w.sem);

      if (w.granted)
        {
          flags = spin_lock_irqsave(&priv->session.lock);
          if (priv->session.closing ||
              (honor_abort && priv->session.abort_seq != start_abort_seq))
            {
              spin_unlock_irqrestore(&priv->session.lock, flags);
              release_ctrl_quiesce(st);
              return can_res(OS_CANCELLED);
            }
          break;
        }
    }

  /* Phase B: priv->session.lock is held and priv->ctrl_busy is owned.
   * Drain any in-flight data-plane HW operations before reconfiguring HW.
   */
  while (priv->hw_io_active > 0u)
    {
      can_waiter w;
      os_result wres;

      if (priv->session.closing ||
          (honor_abort && priv->session.abort_seq != start_abort_seq))
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          release_ctrl_quiesce(st);
          return can_res(OS_CANCELLED);
        }
      if (deadline_expired(deadline))
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          release_ctrl_quiesce(st);
          return can_res(OS_TIMEOUT);
        }

      memset(&w, 0, sizeof(w));
      (void)nxsem_init(&w.sem, 0, 0);
      (void)nxsem_set_protocol(&w.sem, SEM_PRIO_NONE);
      priv->ctrl_quiesce_waiter = &w;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      wres = os_typed_sem_wait_deadline(&w.sem, deadline, OS_DOMAIN_CAN);

      flags = spin_lock_irqsave(&priv->session.lock);
      if (!w.poster_claiming)
        {
          if (priv->ctrl_quiesce_waiter == &w)
            {
              priv->ctrl_quiesce_waiter = NULL;
            }
          spin_unlock_irqrestore(&priv->session.lock, flags);
          (void)nxsem_destroy(&w.sem);
          release_ctrl_quiesce(st);
          return can_res(wres.code != OS_OK ? wres.code : OS_TIMEOUT);
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (wres.code != OS_OK)
        {
          (void)os_typed_sem_wait_deadline(&w.sem,
                                           OS_DEADLINE_INFINITE,
                                           OS_DOMAIN_CAN);
        }
      (void)nxsem_destroy(&w.sem);
      flags = spin_lock_irqsave(&priv->session.lock);
    }

  if (priv->session.closing ||
      (honor_abort && priv->session.abort_seq != start_abort_seq))
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_ctrl_quiesce(st);
      return can_res(OS_CANCELLED);
    }

  spin_unlock_irqrestore(&priv->session.lock, flags);
  return OS_RESULT_OK;
}

void os_can_family_reset(void)
{
  os_typed_reg_node *cur = os_typed_reg_reset(&g_can_registry);

  while (cur != NULL)
    {
      os_typed_reg_node *next = cur->next;
      os_can_dev *dev = dev_from_reg_node(cur);
      can_sync_priv *priv = dev_priv(dev);

      cur->next = NULL;
      cur->slot = 0u;
      if (dev->initialized)
        {
          irqstate_t flags;
          bool was_open;
          bool wake_rx;
          bool wake_tx;
          can_waiter *tx_lock_wake;
          can_waiter *drain_wake;
          can_waiter *ctrl_wake;
          can_waiter *ctrl_q_wake = NULL;
          can_waiter *hw_io_wake;

          flags = spin_lock_irqsave(&priv->session.lock);
          priv->session.closing = true;
          priv->session.abort_seq++;
          was_open = priv->session.open;
          dev->listener = NULL;
          dev->listener_mask = 0u;
          wake_rx = dev->reader_waiting;
          dev->reader_waiting = false;
          wake_tx = dev->tx_waiting;
          dev->tx_waiting = false;
          tx_lock_wake = detach_all_waiters_locked(&priv->tx_lock_waiters);
          drain_wake = detach_all_waiters_locked(&priv->drain_waiters);
          ctrl_wake = detach_all_waiters_locked(&priv->ctrl_waiters);
          hw_io_wake = detach_all_waiters_locked(&priv->hw_io_waiters);
          if (priv->ctrl_quiesce_waiter != NULL)
            {
              ctrl_q_wake = priv->ctrl_quiesce_waiter;
              priv->ctrl_quiesce_waiter = NULL;
              ctrl_q_wake->poster_claiming = true;
            }
          spin_unlock_irqrestore(&priv->session.lock, flags);

          if (wake_rx)
            {
              (void)nxsem_post(&priv->rx_sem);
            }
          if (wake_tx)
            {
              (void)nxsem_post(&priv->tx_sem);
            }
          post_detached_waiters(tx_lock_wake);
          post_detached_waiters(drain_wake);
          post_detached_waiters(ctrl_wake);
          post_detached_waiters(hw_io_wake);
          if (ctrl_q_wake != NULL)
            {
              (void)nxsem_post(&ctrl_q_wake->sem);
            }

          flags = spin_lock_irqsave(&priv->session.lock);
          os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                              &priv->session.lock,
                                              &flags);
          spin_unlock_irqrestore(&priv->session.lock, flags);

          (void)os_typed_session_wait_quiesce(&priv->session,
                                              OS_DEADLINE_INFINITE,
                                              OS_DOMAIN_CAN);

          if (dev->hw != NULL && dev->hw->ops != NULL)
            {
              if (was_open && dev->hw->ops->close != NULL)
                {
                  (void)dev->hw->ops->close(dev->hw, OS_DEADLINE_IMMEDIATE);
                }

              if (dev->hw->ops->shutdown != NULL)
                {
                  (void)dev->hw->ops->shutdown(dev->hw);
                }
            }

          os_typed_listener_slot_destroy(&priv->listener_slot);
          (void)nxsem_destroy(&priv->tx_sem);
          (void)nxsem_destroy(&priv->rx_sem);
          os_typed_session_destroy(&priv->session);
          priv->tx_lock_waiters = NULL;
          priv->drain_waiters = NULL;
          priv->ctrl_waiters = NULL;
          priv->ctrl_quiesce_waiter = NULL;
          priv->hw_io_waiters = NULL;
          priv->hw_io_active = 0u;
          priv->tx_locked = false;
          priv->ctrl_busy = false;
          priv->pending_tx_abort = false;
          dev->initialized = false;
          dev->registered = false;
          dev->rx_ring = NULL;
          dev->rx_ring_frames = 0u;
        }

      cur = next;
    }
}

os_can_dev *os_can_backend_register(const os_device_desc *dev,
                                    os_can_backend *hw)
{
  os_can_dev *st;
  const os_can_family_config_t *fcfg;
  const os_can_backend_ops *ops;
  can_sync_priv *priv;
  uint8_t dummy_dlc = 0u;
  bool newly_init = false;

  if (dev == NULL || dev->runtime == NULL || dev->family_config == NULL ||
      dev->family != OS_FAMILY_CAN || hw == NULL || hw->ops == NULL)
    {
      return NULL;
    }

  ops = hw->ops;
  if (ops->open == NULL || ops->start == NULL || ops->close == NULL ||
      ops->tx_try_enqueue == NULL || ops->tx_is_idle == NULL)
    {
      return NULL;
    }

  fcfg = (const os_can_family_config_t *)(uintptr_t)dev->family_config;
  if (fcfg->nominal_bps == 0u ||
      fcfg->sw_rx_ring_frames < 2u ||
      !valid_can_mode(fcfg->initial_mode))
    {
      return NULL;
    }

  if (fcfg->brs_enabled &&
      (!fcfg->fd_enabled || fcfg->data_bps < fcfg->nominal_bps))
    {
      return NULL;
    }

  if (fcfg->max_payload_bytes == 0u ||
      !os_can_len_to_dlc(fcfg->max_payload_bytes,
                         fcfg->fd_enabled,
                         &dummy_dlc))
    {
      return NULL;
    }

  st = (os_can_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(st);

  if (!st->initialized)
    {
      memset(st, 0, sizeof(*st));
      if (os_typed_session_init(&priv->session, 1u).code != OS_OK)
        {
          return NULL;
        }
      if (nxsem_init(&priv->rx_sem, 0, 0) != 0)
        {
          os_typed_session_destroy(&priv->session);
          return NULL;
        }
      (void)nxsem_set_protocol(&priv->rx_sem, SEM_PRIO_NONE);
      if (nxsem_init(&priv->tx_sem, 0, 0) != 0)
        {
          (void)nxsem_destroy(&priv->rx_sem);
          os_typed_session_destroy(&priv->session);
          return NULL;
        }
      (void)nxsem_set_protocol(&priv->tx_sem, SEM_PRIO_NONE);
      if (os_typed_listener_slot_init(&priv->listener_slot).code != OS_OK)
        {
          (void)nxsem_destroy(&priv->tx_sem);
          (void)nxsem_destroy(&priv->rx_sem);
          os_typed_session_destroy(&priv->session);
          return NULL;
        }

      st->initialized = true;
      newly_init = true;
    }

  st->dev = dev;
  st->hw = hw;
  st->config = *fcfg;
  st->current_mode = fcfg->initial_mode;

  if (!st->registered)
    {
      irqstate_t flags;

      if (os_typed_reg_add(&g_can_registry, &priv->reg_node).code != OS_OK)
        {
          if (newly_init)
            {
              os_typed_listener_slot_destroy(&priv->listener_slot);
              (void)nxsem_destroy(&priv->tx_sem);
              (void)nxsem_destroy(&priv->rx_sem);
              os_typed_session_destroy(&priv->session);
              st->initialized = false;
            }
          return NULL;
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      priv->session.slot = priv->reg_node.slot;
      spin_unlock_irqrestore(&priv->session.lock, flags);
      st->registered = true;
    }

  return st;
}

void os_can_backend_notify_rx(os_can_dev *dev, const os_can_frame *frame)
{
  can_sync_priv *priv;
  irqstate_t flags;
  uint32_t ev = 0u;
  bool wake_reader = false;

  if (dev == NULL || frame == NULL || !dev->initialized)
    {
      return;
    }

  priv = dev_priv(dev);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (!priv->session.open || priv->session.closing ||
      dev->rx_ring == NULL || dev->rx_ring_frames < 2u)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  if (dev->rx_count >= dev->rx_ring_frames)
    {
      dev->rx_sw_drop_count = sat_add_u32(dev->rx_sw_drop_count, 1u);
      ev |= (uint32_t)OS_CAN_EV_RX_OVERRUN;
    }
  else
    {
      memcpy(&dev->rx_ring[dev->rx_tail], frame, sizeof(os_can_frame));
      dev->rx_tail++;
      if (dev->rx_tail >= dev->rx_ring_frames)
        {
          dev->rx_tail = 0u;
        }
      dev->rx_count++;
      dev->rx_frames++;
      ev |= (uint32_t)OS_CAN_EV_RX_READY;

      if (dev->reader_waiting)
        {
          dev->reader_waiting = false;
          wake_reader = true;
        }
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (wake_reader)
    {
      (void)nxsem_post(&priv->rx_sem);
    }

  invoke_listener_unlocked(dev, ev);
}

void os_can_backend_notify_tx_space(os_can_dev *dev, uint32_t completed_count)
{
  can_sync_priv *priv;
  can_waiter *drain_wake = NULL;
  bool wake_tx = false;
  irqstate_t flags;

  if (dev == NULL || !dev->initialized)
    {
      return;
    }

  priv = dev_priv(dev);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (!priv->session.open || priv->session.closing)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  dev->tx_frames += (uint64_t)completed_count;
  dev->tx_space_seq++;

  if (dev->tx_waiting)
    {
      dev->tx_waiting = false;
      wake_tx = true;
    }

  drain_wake = detach_all_waiters_locked(&priv->drain_waiters);
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (wake_tx)
    {
      (void)nxsem_post(&priv->tx_sem);
    }

  post_detached_waiters(drain_wake);

  if (completed_count > 0u)
    {
      invoke_listener_unlocked(dev, (uint32_t)OS_CAN_EV_TX_COMPLETE);
    }
}

void os_can_backend_notify_event(os_can_dev *dev, uint32_t events)
{
  can_sync_priv *priv;
  can_waiter *tx_lock_wake = NULL;
  can_waiter *drain_wake = NULL;
  can_waiter *hw_io_wake = NULL;
  bool wake_tx = false;
  uint32_t masked;
  irqstate_t flags;

  if (dev == NULL || !dev->initialized)
    {
      return;
    }

  masked = events & (uint32_t)OS_CAN_EV_ALL;
  if (masked == 0u)
    {
      return;
    }

  priv = dev_priv(dev);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (!priv->session.open || priv->session.closing)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      return;
    }

  if ((masked & (uint32_t)OS_CAN_EV_ERROR_WARNING) != 0u)
    {
      dev->error_warning_count = sat_add_u32(dev->error_warning_count, 1u);
    }

  if ((masked & (uint32_t)OS_CAN_EV_ERROR_PASSIVE) != 0u)
    {
      dev->error_passive_count = sat_add_u32(dev->error_passive_count, 1u);
    }

  if ((masked & (uint32_t)OS_CAN_EV_RX_OVERRUN) != 0u)
    {
      dev->rx_hw_overrun_count = sat_add_u32(dev->rx_hw_overrun_count, 1u);
    }

  if ((masked & (uint32_t)OS_CAN_EV_BUS_OFF) != 0u)
    {
      dev->bus_off_count = sat_add_u32(dev->bus_off_count, 1u);
      dev->bus_off = true;
      if (dev->tx_waiting)
        {
          dev->tx_waiting = false;
          wake_tx = true;
        }
      tx_lock_wake = detach_all_waiters_locked(&priv->tx_lock_waiters);
      drain_wake = detach_all_waiters_locked(&priv->drain_waiters);
      hw_io_wake = detach_all_waiters_locked(&priv->hw_io_waiters);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (wake_tx)
    {
      (void)nxsem_post(&priv->tx_sem);
    }

  post_detached_waiters(tx_lock_wake);
  post_detached_waiters(drain_wake);
  post_detached_waiters(hw_io_wake);
  invoke_listener_unlocked(dev, masked);
}

os_result os_can_open_device(const os_device_desc *dev, os_can *out)
{
  os_can_dev *st;
  can_sync_priv *priv;
  os_can_frame *rx_ring = NULL;
  uint32_t rx_ring_frames = 0u;
  uint32_t handle_u32 = 0u;
  irqstate_t flags;
  os_result res;

  if (out != NULL)
    {
      *out = OS_CAN_INVALID;
    }

  if (dev == NULL || out == NULL)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  if (dev->family != OS_FAMILY_CAN)
    {
      return can_res(OS_TYPE_MISMATCH);
    }

  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return can_res(OS_UNAVAILABLE);
    }

  st = (os_can_dev *)(uintptr_t)dev->runtime;
  if (!st->initialized || !st->registered ||
      st->hw == NULL || st->hw->ops == NULL)
    {
      return can_res(OS_UNAVAILABLE);
    }

  priv = dev_priv(st);
  OS_TRY(os_typed_session_try_open(&priv->session,
                                   &handle_u32,
                                   OS_DOMAIN_CAN));

  flags = spin_lock_irqsave(&priv->session.lock);
  priv->session.closing = true;
  st->rx_ring = NULL;
  st->rx_ring_frames = 0u;
  st->rx_head = 0u;
  st->rx_tail = 0u;
  st->rx_count = 0u;
  st->rx_frames = 0u;
  st->tx_frames = 0u;
  st->rx_hw_overrun_count = 0u;
  st->rx_sw_drop_count = 0u;
  st->tx_abort_count = 0u;
  st->error_warning_count = 0u;
  st->error_passive_count = 0u;
  st->bus_off_count = 0u;
  st->tx_space_seq = 0u;
  st->listener = NULL;
  st->listener_mask = 0u;
  st->current_mode = st->config.initial_mode;
  st->bus_off = false;
  st->reader_busy = false;
  st->reader_waiting = false;
  st->tx_waiting = false;
  priv->tx_locked = false;
  priv->tx_lock_waiters = NULL;
  priv->drain_waiters = NULL;
  priv->ctrl_waiters = NULL;
  priv->ctrl_quiesce_waiter = NULL;
  priv->hw_io_waiters = NULL;
  priv->hw_io_active = 0u;
  priv->ctrl_busy = false;
  priv->pending_tx_abort = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_sem_drain(&priv->rx_sem);
  os_typed_sem_drain(&priv->tx_sem);

  res = st->hw->ops->open(st->hw, &rx_ring, &rx_ring_frames);
  if (res.code != OS_OK)
    {
      os_typed_session_finish_close(&priv->session);
      return res;
    }

  if (rx_ring == NULL ||
      rx_ring_frames < 2u ||
      rx_ring_frames != (uint32_t)st->config.sw_rx_ring_frames)
    {
      (void)st->hw->ops->close(st->hw, OS_DEADLINE_IMMEDIATE);
      os_typed_session_finish_close(&priv->session);
      return can_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  st->rx_ring = rx_ring;
  st->rx_ring_frames = rx_ring_frames;
  st->rx_head = 0u;
  st->rx_tail = 0u;
  st->rx_count = 0u;
  priv->session.closing = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  /* Software RX ring and session state are ready before hardware IRQ/bus
   * participation begins, guaranteeing zero lost frames in the startup window.
   */
  res = st->hw->ops->start(st->hw);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      priv->session.closing = true;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      (void)st->hw->ops->close(st->hw, OS_DEADLINE_IMMEDIATE);

      flags = spin_lock_irqsave(&priv->session.lock);
      st->rx_ring = NULL;
      st->rx_ring_frames = 0u;
      st->rx_head = 0u;
      st->rx_tail = 0u;
      st->rx_count = 0u;
      st->rx_frames = 0u;
      st->tx_frames = 0u;
      st->rx_hw_overrun_count = 0u;
      st->rx_sw_drop_count = 0u;
      st->tx_abort_count = 0u;
      st->error_warning_count = 0u;
      st->error_passive_count = 0u;
      st->bus_off_count = 0u;
      st->bus_off = false;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      os_typed_session_finish_close(&priv->session);
      return res;
    }

  out->v = handle_u32;
  return OS_RESULT_OK;
}

os_result os_can_open(const os_can_alias *alias, os_can *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_CAN_INVALID;
    }

  if (alias == NULL || alias->name == NULL || out == NULL)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_CAN, &dev);
  if (res.code != OS_OK)
    {
      return can_res(res.code);
    }

  return os_can_open_device(dev, out);
}

os_result os_can_open_path(const char *path, os_can *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_CAN_INVALID;
    }

  if (path == NULL || out == NULL)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_CAN, &dev);
  if (res.code != OS_OK)
    {
      return can_res(res.code);
    }

  return os_can_open_device(dev, out);
}

os_result os_can_close(os_can can, os_deadline deadline)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_can_dev *st;
  can_sync_priv *priv;
  can_waiter *tx_lock_wake = NULL;
  can_waiter *drain_wake = NULL;
  can_waiter *ctrl_wake = NULL;
  can_waiter *ctrl_q_wake = NULL;
  can_waiter *hw_io_wake = NULL;
  bool wake_rx = false;
  bool wake_tx = false;
  irqstate_t flags;
  os_result close_res = OS_RESULT_OK;

  if (up_interrupt_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  if (!os_handle_unpack(can.v, &slot, &gen))
    {
      return can_res(OS_NOT_FOUND);
    }

  st = find_dev_by_slot(slot);
  if (st == NULL || !st->initialized)
    {
      return can_res(OS_NOT_FOUND);
    }

  priv = dev_priv(st);
  OS_TRY(os_typed_session_begin_close(&priv->session, can.v, OS_DOMAIN_CAN));

  flags = spin_lock_irqsave(&priv->session.lock);
  wake_rx = st->reader_waiting;
  st->reader_waiting = false;
  wake_tx = st->tx_waiting;
  st->tx_waiting = false;
  tx_lock_wake = detach_all_waiters_locked(&priv->tx_lock_waiters);
  drain_wake = detach_all_waiters_locked(&priv->drain_waiters);
  ctrl_wake = detach_all_waiters_locked(&priv->ctrl_waiters);
  hw_io_wake = detach_all_waiters_locked(&priv->hw_io_waiters);
  if (priv->ctrl_quiesce_waiter != NULL)
    {
      ctrl_q_wake = priv->ctrl_quiesce_waiter;
      priv->ctrl_quiesce_waiter = NULL;
      ctrl_q_wake->poster_claiming = true;
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (wake_rx)
    {
      (void)nxsem_post(&priv->rx_sem);
    }
  if (wake_tx)
    {
      (void)nxsem_post(&priv->tx_sem);
    }
  post_detached_waiters(tx_lock_wake);
  post_detached_waiters(drain_wake);
  post_detached_waiters(ctrl_wake);
  post_detached_waiters(hw_io_wake);
  if (ctrl_q_wake != NULL)
    {
      (void)nxsem_post(&ctrl_q_wake->sem);
    }

  OS_TRY(os_typed_session_wait_quiesce(&priv->session,
                                       deadline,
                                       OS_DOMAIN_CAN));

  flags = spin_lock_irqsave(&priv->session.lock);
  st->listener = NULL;
  st->listener_mask = 0u;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  close_res = st->hw->ops->close(st->hw, deadline);

  flags = spin_lock_irqsave(&priv->session.lock);
  st->rx_ring = NULL;
  st->rx_ring_frames = 0u;
  st->rx_head = 0u;
  st->rx_tail = 0u;
  st->rx_count = 0u;
  st->reader_busy = false;
  st->reader_waiting = false;
  st->tx_waiting = false;
  priv->tx_locked = false;
  priv->hw_io_active = 0u;
  priv->ctrl_busy = false;
  priv->pending_tx_abort = false;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  os_typed_session_finish_close(&priv->session);
  return close_res;
}

static os_result validate_tx_frame(const os_can_family_config_t *cfg,
                                   const os_can_frame *frame)
{
  const uint32_t known_flags = (uint32_t)(OS_CAN_FRAME_EXT |
                                          OS_CAN_FRAME_RTR |
                                          OS_CAN_FRAME_FD |
                                          OS_CAN_FRAME_BRS |
                                          OS_CAN_FRAME_ESI);
  bool is_ext;
  bool is_rtr;
  bool is_fd;
  bool is_brs;
  uint8_t dlc = 0u;

  if (frame == NULL)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  if ((frame->flags & ~known_flags) != 0u)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  is_ext = (frame->flags & (uint32_t)OS_CAN_FRAME_EXT) != 0u;
  is_rtr = (frame->flags & (uint32_t)OS_CAN_FRAME_RTR) != 0u;
  is_fd  = (frame->flags & (uint32_t)OS_CAN_FRAME_FD) != 0u;
  is_brs = (frame->flags & (uint32_t)OS_CAN_FRAME_BRS) != 0u;

  if (is_ext)
    {
      if (frame->id > OS_CAN_EXT_ID_MAX)
        {
          return can_res(OS_INVALID_ARGUMENT);
        }
    }
  else
    {
      if (frame->id > OS_CAN_STD_ID_MAX)
        {
          return can_res(OS_INVALID_ARGUMENT);
        }
    }

  if (is_fd && is_rtr)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  if (is_fd && !cfg->fd_enabled)
    {
      return can_err(OS_UNSUPPORTED, OS_CAN_ERR_FD_UNSUPPORTED);
    }

  if (is_brs)
    {
      if (!is_fd)
        {
          return can_res(OS_INVALID_ARGUMENT);
        }
      if (!cfg->brs_enabled)
        {
          return can_err(OS_UNSUPPORTED, OS_CAN_ERR_FD_UNSUPPORTED);
        }
    }

  if (!os_can_len_to_dlc(frame->len, is_fd, &dlc) ||
      frame->len > cfg->max_payload_bytes)
    {
      return can_err(OS_INVALID_ARGUMENT, OS_CAN_ERR_INVALID_DLC);
    }

  return OS_RESULT_OK;
}

os_result os_can_send(os_can can,
                      const os_can_frame *frame,
                      os_deadline deadline)
{
  os_can_dev *st = NULL;
  can_sync_priv *priv;
  uint32_t start_abort_seq;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  if (frame == NULL)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(can, &st));
  priv = dev_priv(st);

  res = validate_tx_frame(&st->config, frame);
  if (res.code != OS_OK)
    {
      release_session_op(st);
      return res;
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (priv->session.closing)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_session_op(st);
      return can_res(OS_CANCELLED);
    }
  if (st->current_mode == OS_CAN_MODE_LISTEN_ONLY)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_session_op(st);
      return can_err(OS_PERMISSION_DENIED, OS_CAN_ERR_LISTEN_ONLY);
    }
  if (st->bus_off)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_session_op(st);
      return can_err(OS_IO_ERROR, OS_CAN_ERR_BUS_OFF);
    }
  start_abort_seq = priv->session.abort_seq;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = acquire_tx_lock(st, start_abort_seq, deadline);
  if (res.code != OS_OK)
    {
      release_session_op(st);
      return res;
    }

  /* tx_locked is held and tx_waiting is false, so draining stale posts is safe */
  os_typed_sem_drain(&priv->tx_sem);

  {
    bool retried_immediate_poll = false;

    for (;;)
      {
        uint32_t seq_before;
        os_deadline wait_dl;
        os_result wres;
        os_result pres = OS_RESULT_OK;

        res = acquire_hw_io(st, start_abort_seq, true, true, deadline);
        if (res.code != OS_OK)
          {
            break;
          }

        flags = spin_lock_irqsave(&priv->session.lock);
        seq_before = st->tx_space_seq;
        spin_unlock_irqrestore(&priv->session.lock, flags);

        res = st->hw->ops->tx_try_enqueue(st->hw, frame);
        if (res.code == OS_BUSY && st->hw->ops->poll_rx != NULL)
          {
            pres = st->hw->ops->poll_rx(st->hw);
          }

        release_hw_io(st);

        if (res.code == OS_OK || res.code != OS_BUSY)
          {
            break;
          }
        if (pres.code != OS_OK &&
            pres.code != OS_TIMEOUT &&
            pres.code != OS_BUSY)
          {
            res = pres;
            break;
          }

        flags = spin_lock_irqsave(&priv->session.lock);
        if (os_typed_session_is_aborted_locked(&priv->session,
                                               start_abort_seq))
          {
            spin_unlock_irqrestore(&priv->session.lock, flags);
            res = can_res(OS_CANCELLED);
            break;
          }
        if (st->current_mode == OS_CAN_MODE_LISTEN_ONLY)
          {
            spin_unlock_irqrestore(&priv->session.lock, flags);
            res = can_err(OS_PERMISSION_DENIED, OS_CAN_ERR_LISTEN_ONLY);
            break;
          }
        if (st->bus_off)
          {
            spin_unlock_irqrestore(&priv->session.lock, flags);
            res = can_err(OS_IO_ERROR, OS_CAN_ERR_BUS_OFF);
            break;
          }
        if (st->tx_space_seq != seq_before)
          {
            bool expired = deadline_expired(deadline);
            if (!expired || !retried_immediate_poll)
              {
                if (expired)
                  {
                    retried_immediate_poll = true;
                  }
                spin_unlock_irqrestore(&priv->session.lock, flags);
                continue;
              }
          }
        if (deadline_expired(deadline))
          {
            spin_unlock_irqrestore(&priv->session.lock, flags);
            res = can_res(OS_TIMEOUT);
            break;
          }
        st->tx_waiting = true;
        spin_unlock_irqrestore(&priv->session.lock, flags);

        wait_dl = (st->hw->ops->poll_rx != NULL)
                    ? bounded_poll_deadline(deadline)
                    : deadline;
        wres = os_typed_sem_wait_deadline(&priv->tx_sem, wait_dl, OS_DOMAIN_CAN);

        flags = spin_lock_irqsave(&priv->session.lock);
        st->tx_waiting = false;
        if (os_typed_session_is_aborted_locked(&priv->session,
                                               start_abort_seq))
          {
            spin_unlock_irqrestore(&priv->session.lock, flags);
            res = can_res(OS_CANCELLED);
            break;
          }
        if (st->current_mode == OS_CAN_MODE_LISTEN_ONLY)
          {
            spin_unlock_irqrestore(&priv->session.lock, flags);
            res = can_err(OS_PERMISSION_DENIED, OS_CAN_ERR_LISTEN_ONLY);
            break;
          }
        if (st->bus_off)
          {
            spin_unlock_irqrestore(&priv->session.lock, flags);
            res = can_err(OS_IO_ERROR, OS_CAN_ERR_BUS_OFF);
            break;
          }
        if (wres.code != OS_OK && st->tx_space_seq == seq_before)
          {
            if (st->hw->ops->poll_rx == NULL || deadline_expired(deadline))
              {
                spin_unlock_irqrestore(&priv->session.lock, flags);
                res = wres;
                break;
              }
          }
        spin_unlock_irqrestore(&priv->session.lock, flags);
      }
  }

  release_tx_lock(priv);
  release_session_op(st);
  return res;
}

os_result os_can_drain(os_can can, os_deadline deadline)
{
  os_can_dev *st = NULL;
  can_sync_priv *priv;
  uint32_t start_abort_seq;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_session_op(can, &st));
  priv = dev_priv(st);

  flags = spin_lock_irqsave(&priv->session.lock);
  start_abort_seq = priv->session.abort_seq;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  for (;;)
    {
      uint32_t seq_before;
      can_waiter w;
      can_waiter **tail;
      os_deadline wait_dl;
      os_result wres;
      os_result io_res;
      bool tx_idle;

      io_res = acquire_hw_io(st, start_abort_seq, false, true, deadline);
      if (io_res.code != OS_OK)
        {
          release_session_op(st);
          return io_res;
        }

      flags = spin_lock_irqsave(&priv->session.lock);
      seq_before = st->tx_space_seq;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (st->hw->ops->poll_rx != NULL)
        {
          os_result pres = st->hw->ops->poll_rx(st->hw);
          if (pres.code != OS_OK &&
              pres.code != OS_TIMEOUT &&
              pres.code != OS_BUSY)
            {
              release_hw_io(st);
              release_session_op(st);
              return pres;
            }

          flags = spin_lock_irqsave(&priv->session.lock);
          if (os_typed_session_is_aborted_locked(&priv->session,
                                                 start_abort_seq))
            {
              spin_unlock_irqrestore(&priv->session.lock, flags);
              release_hw_io(st);
              release_session_op(st);
              return can_res(OS_CANCELLED);
            }
          if (st->bus_off)
            {
              spin_unlock_irqrestore(&priv->session.lock, flags);
              release_hw_io(st);
              release_session_op(st);
              return can_err(OS_IO_ERROR, OS_CAN_ERR_BUS_OFF);
            }
          seq_before = st->tx_space_seq;
          spin_unlock_irqrestore(&priv->session.lock, flags);
        }

      tx_idle = st->hw->ops->tx_is_idle(st->hw);
      release_hw_io(st);
      if (tx_idle)
        {
          release_session_op(st);
          return OS_RESULT_OK;
        }

      if (deadline_expired(deadline))
        {
          release_session_op(st);
          return can_res(OS_TIMEOUT);
        }

      memset(&w, 0, sizeof(w));
      (void)nxsem_init(&w.sem, 0, 0);
      (void)nxsem_set_protocol(&w.sem, SEM_PRIO_NONE);

      flags = spin_lock_irqsave(&priv->session.lock);
      if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          (void)nxsem_destroy(&w.sem);
          release_session_op(st);
          return can_res(OS_CANCELLED);
        }
      if (st->bus_off)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          (void)nxsem_destroy(&w.sem);
          release_session_op(st);
          return can_err(OS_IO_ERROR, OS_CAN_ERR_BUS_OFF);
        }
      if (st->tx_space_seq != seq_before)
        {
          spin_unlock_irqrestore(&priv->session.lock, flags);
          (void)nxsem_destroy(&w.sem);
          continue;
        }

      tail = &priv->drain_waiters;
      while (*tail != NULL)
        {
          tail = &(*tail)->next;
        }
      *tail = &w;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      wait_dl = (st->hw->ops->poll_rx != NULL)
                  ? bounded_poll_deadline(deadline)
                  : deadline;
      wres = os_typed_sem_wait_deadline(&w.sem, wait_dl, OS_DOMAIN_CAN);

      flags = spin_lock_irqsave(&priv->session.lock);
      if (!w.poster_claiming)
        {
          can_waiter **pp = &priv->drain_waiters;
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
          spin_unlock_irqrestore(&priv->session.lock, flags);
          (void)nxsem_destroy(&w.sem);

          if (wres.code != OS_OK)
            {
              if (st->hw->ops->poll_rx != NULL && !deadline_expired(deadline))
                {
                  continue;
                }
              release_session_op(st);
              return can_res(wres.code);
            }
          continue;
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);

      if (wres.code != OS_OK)
        {
          (void)os_typed_sem_wait_deadline(&w.sem,
                                           OS_DEADLINE_INFINITE,
                                           OS_DOMAIN_CAN);
        }
      (void)nxsem_destroy(&w.sem);
    }
}

static os_result can_read_frames(os_can can,
                                 os_can_frame *out_frames,
                                 uint32_t max_frames,
                                 os_deadline deadline,
                                 uint32_t *out_count)
{
  os_can_dev *st = NULL;
  can_sync_priv *priv;
  uint32_t start_abort_seq;
  irqstate_t flags;

  if (out_count != NULL)
    {
      *out_count = 0u;
    }

  if (up_interrupt_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  if (out_frames == NULL || max_frames == 0u)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(can, &st));
  priv = dev_priv(st);

  flags = spin_lock_irqsave(&priv->session.lock);
  if (st->reader_busy)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_session_op(st);
      return can_res(OS_BUSY);
    }
  st->reader_busy = true;
  start_abort_seq = priv->session.abort_seq;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  /* reader_busy is held and reader_waiting is false, so draining any stale
   * wakeup from a prior timed-out read is safe and avoids an extra loop pass.
   */
  os_typed_sem_drain(&priv->rx_sem);

  for (;;)
    {
      uint32_t avail;
      uint32_t to_copy;
      uint32_t head;
      uint32_t cap;
      uint32_t first_part;
      os_can_frame *ring;
      os_deadline wait_dl;
      os_result wres;

      flags = spin_lock_irqsave(&priv->session.lock);
      if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
        {
          st->reader_busy = false;
          st->reader_waiting = false;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          release_session_op(st);
          return can_res(OS_CANCELLED);
        }

      avail = st->rx_count;
      if (avail > 0u)
        {
          to_copy = (avail < max_frames) ? avail : max_frames;
          head = st->rx_head;
          cap = st->rx_ring_frames;
          ring = st->rx_ring;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          /* Single reader owns [head, head + to_copy) because producer drops
           * incoming frames rather than overwriting unread slots, and close()
           * waits for active_ops == 0 before invalidating rx_ring.
           */
          first_part = cap - head;
          if (first_part >= to_copy)
            {
              memcpy(out_frames,
                     ring + head,
                     (size_t)to_copy * sizeof(os_can_frame));
            }
          else
            {
              uint32_t second_part = to_copy - first_part;
              memcpy(out_frames,
                     ring + head,
                     (size_t)first_part * sizeof(os_can_frame));
              memcpy(out_frames + first_part,
                     ring,
                     (size_t)second_part * sizeof(os_can_frame));
            }

          flags = spin_lock_irqsave(&priv->session.lock);
          st->rx_head = (head + to_copy) % cap;
          st->rx_count -= to_copy;
          st->reader_busy = false;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          if (out_count != NULL)
            {
              *out_count = to_copy;
            }
          release_session_op(st);
          return OS_RESULT_OK;
        }

      if (st->hw->ops->poll_rx != NULL)
        {
          os_result pres;
          spin_unlock_irqrestore(&priv->session.lock, flags);

          pres = acquire_hw_io(st, start_abort_seq, false, false, deadline);
          if (pres.code != OS_OK)
            {
              flags = spin_lock_irqsave(&priv->session.lock);
              st->reader_busy = false;
              spin_unlock_irqrestore(&priv->session.lock, flags);
              release_session_op(st);
              return pres;
            }

          pres = st->hw->ops->poll_rx(st->hw);
          release_hw_io(st);
          if (pres.code != OS_OK &&
              pres.code != OS_TIMEOUT &&
              pres.code != OS_BUSY)
            {
              flags = spin_lock_irqsave(&priv->session.lock);
              st->reader_busy = false;
              spin_unlock_irqrestore(&priv->session.lock, flags);
              release_session_op(st);
              return pres;
            }

          flags = spin_lock_irqsave(&priv->session.lock);
          if (os_typed_session_is_aborted_locked(&priv->session,
                                                 start_abort_seq))
            {
              st->reader_busy = false;
              spin_unlock_irqrestore(&priv->session.lock, flags);
              release_session_op(st);
              return can_res(OS_CANCELLED);
            }
          if (st->rx_count > 0u)
            {
              spin_unlock_irqrestore(&priv->session.lock, flags);
              continue;
            }
        }

      if (deadline_expired(deadline))
        {
          st->reader_busy = false;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          release_session_op(st);
          return can_res(OS_TIMEOUT);
        }

      st->reader_waiting = true;
      spin_unlock_irqrestore(&priv->session.lock, flags);

      wait_dl = (st->hw->ops->poll_rx != NULL)
                  ? bounded_poll_deadline(deadline)
                  : deadline;
      wres = os_typed_sem_wait_deadline(&priv->rx_sem, wait_dl, OS_DOMAIN_CAN);

      flags = spin_lock_irqsave(&priv->session.lock);
      st->reader_waiting = false;
      if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
        {
          st->reader_busy = false;
          spin_unlock_irqrestore(&priv->session.lock, flags);
          release_session_op(st);
          return can_res(OS_CANCELLED);
        }

      if (wres.code != OS_OK && st->rx_count == 0u)
        {
          if (st->hw->ops->poll_rx == NULL || deadline_expired(deadline))
            {
              st->reader_busy = false;
              spin_unlock_irqrestore(&priv->session.lock, flags);
              release_session_op(st);
              return wres;
            }
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }
}

os_result os_can_read(os_can can,
                      os_can_frame *out_frame,
                      os_deadline deadline)
{
  uint32_t got = 0u;
  return can_read_frames(can, out_frame, 1u, deadline, &got);
}

os_result os_can_read_batch(os_can can,
                            os_can_frame *out_frames,
                            uint32_t max_frames,
                            os_deadline deadline,
                            uint32_t *out_count)
{
  if (out_count == NULL)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  *out_count = 0u;
  return can_read_frames(can, out_frames, max_frames, deadline, out_count);
}

os_result os_can_abort(os_can can)
{
  os_can_dev *st = NULL;
  can_sync_priv *priv;
  can_waiter *tx_lock_wake = NULL;
  can_waiter *drain_wake = NULL;
  can_waiter *ctrl_wake = NULL;
  can_waiter *ctrl_q_wake = NULL;
  can_waiter *hw_io_wake = NULL;
  bool wake_rx = false;
  bool wake_tx = false;
  bool run_hw_abort = false;
  irqstate_t flags;
  os_result res = OS_RESULT_OK;

  OS_TRY(acquire_session_op(can, &st));
  priv = dev_priv(st);

  flags = spin_lock_irqsave(&priv->session.lock);
  priv->session.abort_seq++;
  wake_rx = st->reader_waiting;
  st->reader_waiting = false;
  wake_tx = st->tx_waiting;
  st->tx_waiting = false;
  tx_lock_wake = detach_all_waiters_locked(&priv->tx_lock_waiters);
  drain_wake = detach_all_waiters_locked(&priv->drain_waiters);
  ctrl_wake = detach_all_waiters_locked(&priv->ctrl_waiters);
  hw_io_wake = detach_all_waiters_locked(&priv->hw_io_waiters);
  if (priv->ctrl_quiesce_waiter != NULL)
    {
      ctrl_q_wake = priv->ctrl_quiesce_waiter;
      priv->ctrl_quiesce_waiter = NULL;
      ctrl_q_wake->poster_claiming = true;
    }
  if (st->hw->ops->tx_abort_all != NULL && !priv->session.closing)
    {
      if (!priv->ctrl_busy)
        {
          priv->hw_io_active++;
          run_hw_abort = true;
        }
      else
        {
          priv->pending_tx_abort = true;
        }
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (wake_rx)
    {
      (void)nxsem_post(&priv->rx_sem);
    }
  if (wake_tx)
    {
      (void)nxsem_post(&priv->tx_sem);
    }
  post_detached_waiters(tx_lock_wake);
  post_detached_waiters(drain_wake);
  post_detached_waiters(ctrl_wake);
  post_detached_waiters(hw_io_wake);
  if (ctrl_q_wake != NULL)
    {
      (void)nxsem_post(&ctrl_q_wake->sem);
    }

  if (run_hw_abort)
    {
      uint32_t aborted = 0u;
      res = st->hw->ops->tx_abort_all(st->hw, &aborted);
      if (aborted > 0u)
        {
          flags = spin_lock_irqsave(&priv->session.lock);
          st->tx_abort_count = sat_add_u32(st->tx_abort_count, aborted);
          spin_unlock_irqrestore(&priv->session.lock, flags);
        }
      release_hw_io(st);
    }

  release_session_op(st);
  return res;
}

os_result os_can_set_listener(os_can can,
                              os_can_listener *listener,
                              uint32_t event_mask)
{
  os_can_dev *st = NULL;
  can_sync_priv *priv;
  irqstate_t flags;
  os_result res = OS_RESULT_OK;

  if (up_interrupt_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  if ((event_mask & ~(uint32_t)OS_CAN_EV_ALL) != 0u)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  if (listener != NULL && listener->on_event == NULL)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(can, &st));
  priv = dev_priv(st);

  if (!os_typed_listener_slot_begin_update(&priv->listener_slot,
                                           &priv->session.lock,
                                           &priv->session.closing,
                                           NULL,
                                           &flags))
    {
      release_session_op(st);
      return can_res(OS_CANCELLED);
    }

  /* Detach -> Drain -> Install */
  st->listener = NULL;
  st->listener_mask = 0u;
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->session.lock,
                                      &flags);
  if (priv->session.closing)
    {
      res = can_res(OS_CANCELLED);
    }
  else
    {
      st->listener = listener;
      st->listener_mask = (listener != NULL) ? event_mask : 0u;
    }
  os_typed_listener_slot_end_update(&priv->listener_slot,
                                    &priv->session.lock,
                                    flags);

  release_session_op(st);
  return res;
}

os_result os_can_set_filters(os_can can,
                             const os_can_filter *filters,
                             uint32_t count,
                             const os_can_global_filter *global_policy)
{
  os_can_dev *st = NULL;
  uint32_t std_count = 0u;
  uint32_t ext_count = 0u;
  uint32_t i;
  os_result res;

  if (up_interrupt_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  if (global_policy == NULL || (count > 0u && filters == NULL))
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  if ((global_policy->non_matching_std != OS_CAN_NON_MATCH_REJECT &&
       global_policy->non_matching_std != OS_CAN_NON_MATCH_ACCEPT) ||
      (global_policy->non_matching_ext != OS_CAN_NON_MATCH_REJECT &&
       global_policy->non_matching_ext != OS_CAN_NON_MATCH_ACCEPT))
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(can, &st));

  for (i = 0u; i < count; i++)
    {
      const os_can_filter *f = &filters[i];
      uint32_t max_id;

      if (f->id_type == OS_CAN_ID_STD)
        {
          std_count++;
          max_id = OS_CAN_STD_ID_MAX;
        }
      else if (f->id_type == OS_CAN_ID_EXT)
        {
          ext_count++;
          max_id = OS_CAN_EXT_ID_MAX;
        }
      else
        {
          release_session_op(st);
          return can_res(OS_INVALID_ARGUMENT);
        }

      if (f->kind != OS_CAN_FILTER_MASK &&
          f->kind != OS_CAN_FILTER_RANGE &&
          f->kind != OS_CAN_FILTER_DUAL)
        {
          release_session_op(st);
          return can_res(OS_INVALID_ARGUMENT);
        }

      if (f->action != OS_CAN_FILTER_ACCEPT &&
          f->action != OS_CAN_FILTER_REJECT)
        {
          release_session_op(st);
          return can_res(OS_INVALID_ARGUMENT);
        }

      if (f->id1 > max_id || f->id2 > max_id)
        {
          release_session_op(st);
          return can_res(OS_INVALID_ARGUMENT);
        }

      if (f->kind == OS_CAN_FILTER_RANGE && f->id1 > f->id2)
        {
          release_session_op(st);
          return can_res(OS_INVALID_ARGUMENT);
        }
    }

  if (std_count > (uint32_t)st->config.std_filter_capacity ||
      ext_count > (uint32_t)st->config.ext_filter_capacity)
    {
      release_session_op(st);
      return can_err(OS_INVALID_ARGUMENT, OS_CAN_ERR_FILTER_CAPACITY);
    }

  if (st->hw->ops->set_filters == NULL)
    {
      release_session_op(st);
      return can_res(OS_UNSUPPORTED);
    }

  res = acquire_ctrl_quiesce(st, 0u, false, OS_DEADLINE_INFINITE);
  if (res.code != OS_OK)
    {
      release_session_op(st);
      return res;
    }

  res = st->hw->ops->set_filters(st->hw, filters, count, global_policy);
  release_ctrl_quiesce(st);
  release_session_op(st);
  return res;
}

os_result os_can_set_mode(os_can can, os_can_mode mode)
{
  os_can_dev *st = NULL;
  can_sync_priv *priv;
  can_waiter *tx_lock_wake = NULL;
  can_waiter *hw_io_wake = NULL;
  bool wake_tx = false;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  if (!valid_can_mode(mode))
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(acquire_session_op(can, &st));
  priv = dev_priv(st);

  if (st->hw->ops->set_mode == NULL)
    {
      release_session_op(st);
      return can_res(OS_UNSUPPORTED);
    }

  res = acquire_ctrl_quiesce(st, 0u, false, OS_DEADLINE_INFINITE);
  if (res.code != OS_OK)
    {
      release_session_op(st);
      return res;
    }

  res = st->hw->ops->set_mode(st->hw, mode);
  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->session.lock);
      st->current_mode = mode;
      if (mode == OS_CAN_MODE_LISTEN_ONLY)
        {
          if (st->tx_waiting)
            {
              st->tx_waiting = false;
              wake_tx = true;
            }
          tx_lock_wake = detach_all_waiters_locked(&priv->tx_lock_waiters);
          hw_io_wake = detach_all_waiters_locked(&priv->hw_io_waiters);
        }
      spin_unlock_irqrestore(&priv->session.lock, flags);
    }

  release_ctrl_quiesce(st);

  if (wake_tx)
    {
      (void)nxsem_post(&priv->tx_sem);
    }
  post_detached_waiters(tx_lock_wake);
  post_detached_waiters(hw_io_wake);

  release_session_op(st);
  return res;
}

os_result os_can_recover_bus_off(os_can can, os_deadline deadline)
{
  os_can_dev *st = NULL;
  can_sync_priv *priv;
  uint32_t start_abort_seq;
  irqstate_t flags;
  os_result res;

  if (up_interrupt_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(acquire_session_op(can, &st));
  priv = dev_priv(st);

  if (st->hw->ops->recover_bus_off == NULL)
    {
      release_session_op(st);
      return can_res(OS_UNSUPPORTED);
    }

  flags = spin_lock_irqsave(&priv->session.lock);
  if (priv->session.closing)
    {
      spin_unlock_irqrestore(&priv->session.lock, flags);
      release_session_op(st);
      return can_res(OS_CANCELLED);
    }
  start_abort_seq = priv->session.abort_seq;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  res = acquire_ctrl_quiesce(st, start_abort_seq, true, deadline);
  if (res.code != OS_OK)
    {
      release_session_op(st);
      return res;
    }

  res = st->hw->ops->recover_bus_off(st->hw, deadline);
  flags = spin_lock_irqsave(&priv->session.lock);
  if (res.code == OS_OK)
    {
      st->bus_off = false;
    }
  else if (os_typed_session_is_aborted_locked(&priv->session, start_abort_seq))
    {
      res = can_res(OS_CANCELLED);
    }
  spin_unlock_irqrestore(&priv->session.lock, flags);

  release_ctrl_quiesce(st);
  release_session_op(st);
  return res;
}

os_result os_can_get_info(os_can can, os_can_info *out)
{
  os_can_dev *st = NULL;

  if (out == NULL)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(can, &st));

  out->nominal_bps         = st->config.nominal_bps;
  out->data_bps            = st->config.data_bps;
  out->std_filter_capacity = st->config.std_filter_capacity;
  out->ext_filter_capacity = st->config.ext_filter_capacity;
  out->max_payload_bytes   = st->config.max_payload_bytes;
  out->fd_enabled          = st->config.fd_enabled;
  out->brs_enabled         = st->config.brs_enabled;

  release_session_op(st);
  return OS_RESULT_OK;
}

os_result os_can_get_state(os_can can, os_can_state *out)
{
  os_can_dev *st = NULL;
  can_sync_priv *priv;
  irqstate_t flags;
  os_result res = OS_RESULT_OK;

  if (out == NULL)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(acquire_session_op(can, &st));
  priv = dev_priv(st);

  flags = spin_lock_irqsave(&priv->session.lock);
  out->bus_state           = st->bus_off ? OS_CAN_STATE_BUS_OFF
                                         : OS_CAN_STATE_ERROR_ACTIVE;
  out->mode                = st->current_mode;
  out->rx_frames           = st->rx_frames;
  out->tx_frames           = st->tx_frames;
  out->rx_hw_overrun_count = st->rx_hw_overrun_count;
  out->rx_sw_drop_count    = st->rx_sw_drop_count;
  out->tx_abort_count      = st->tx_abort_count;
  out->error_warning_count = st->error_warning_count;
  out->error_passive_count = st->error_passive_count;
  out->bus_off_count       = st->bus_off_count;
  spin_unlock_irqrestore(&priv->session.lock, flags);

  if (st->hw->ops->get_hw_state != NULL)
    {
      os_can_hw_state hw_st;
      memset(&hw_st, 0, sizeof(hw_st));
      res = st->hw->ops->get_hw_state(st->hw, &hw_st);
      if (res.code == OS_OK)
        {
          out->bus_state       = hw_st.bus_state;
          out->mode            = hw_st.mode;
          out->tec             = hw_st.tec;
          out->rec             = hw_st.rec;
          out->last_error_code = hw_st.last_error_code;
          out->data_last_error = hw_st.data_last_error;
          out->tdc_value       = hw_st.tdc_value;
        }
    }

  release_session_op(st);
  return res;
}
