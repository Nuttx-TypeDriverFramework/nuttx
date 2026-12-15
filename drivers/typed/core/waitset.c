#include <nuttx/config.h>

#include <drivers/typed/core/internal.h>
#include <nuttx/typed/waitset.h>
#include <string.h>

#define OS_WAITSET_MAGIC UINT32_C(0x57534554) /* 'WSET' */

typedef struct waitset_waiter
{
  os_typed_waiter        base; /* base.next links doubly-linked queue & post list */
  struct waitset_waiter *prev;
} waitset_waiter;

typedef struct waitset_entry_priv
{
  _Alignas(8) uint64_t       user_key;       /* 0..7 */
  os_waitset                *ws;             /* 8..11 (32b) / 8..15 (64b); __atomic_* */
  struct waitset_entry_priv *ready_next;     /* 12..15 (32b) / 16..23 (64b) */
  struct waitset_entry_priv *ready_prev;     /* 16..19 (32b) / 24..31 (64b) */
  uint32_t                   source_kind;    /* 20..23 (32b) / 32..35 (64b) */
  uint32_t                   flags;          /* 24..27 (32b) / 36..39 (64b) */
  uint32_t                   pending_events; /* 28..31 (32b) / 40..43 (64b) */
  uint8_t                    in_ready_queue; /* 32 (32b) / 44 (64b) */
  uint8_t                    disarmed;       /* 33 (32b) / 45 (64b) */
  uint8_t                    reserved[2];    /* 34..35 (32b) / 46..47 (64b) */
} waitset_entry_priv;

typedef struct waitset_priv
{
  spinlock_t          lock;           /* 1..8 B */
  waitset_entry_priv *ready_head;     /* 4 B (32b) / 8 B (64b) */
  waitset_entry_priv *ready_tail;     /* 4 B / 8 B */
  waitset_waiter     *waiters_head;   /* 4 B / 8 B */
  waitset_waiter     *waiters_tail;   /* 4 B / 8 B */
  uint32_t            magic;          /* 4 B; __atomic_* */
  uint32_t            bound_count;    /* 4 B */
  uint32_t            ready_count;    /* 4 B */
  uint32_t            active_waiters; /* 4 B */
  uint32_t            signal_count;   /* 4 B */
  uint32_t            wake_count;     /* 4 B */
  bool                aborted;        /* 1 B */
  bool                wake_pending;   /* 1 B */
  uint8_t             reserved[2];    /* 2 B */
} waitset_priv;

_Static_assert(offsetof(waitset_waiter, base) == 0u,
               "waitset_waiter.base must be the first member");
_Static_assert(sizeof(((waitset_priv *)0)->magic) == sizeof(uint32_t) &&
               sizeof(((waitset_entry_priv *)0)->ws) == sizeof(os_waitset *),
               "waitset atomic fields must remain native lock-free word sizes");
_Static_assert(sizeof(waitset_priv) <= sizeof(os_waitset) &&
               _Alignof(waitset_priv) <= _Alignof(os_waitset),
               "os_waitset storage too small or under-aligned for waitset_priv");
_Static_assert(sizeof(waitset_entry_priv) <= sizeof(os_waitset_entry) &&
               _Alignof(waitset_entry_priv) <= _Alignof(os_waitset_entry),
               "os_waitset_entry storage too small or under-aligned");

static inline waitset_priv *ws_priv(os_waitset *ws)
{
  return (waitset_priv *)(uintptr_t)ws->_priv;
}

static inline waitset_entry_priv *entry_priv(os_waitset_entry *entry)
{
  return (waitset_entry_priv *)(uintptr_t)entry->_priv;
}

static inline waitset_waiter *waiter_next(const waitset_waiter *w)
{
  return (w->base.next != NULL)
           ? OS_CONTAINER_OF(w->base.next, waitset_waiter, base)
           : NULL;
}

static inline bool ws_lock_valid(os_waitset *ws,
                                 waitset_priv **out_priv,
                                 irqstate_t *out_flags)
{
  waitset_priv *priv;
  irqstate_t flags;

  if (ws == NULL)
    {
      return false;
    }

  priv = ws_priv(ws);
  if (__atomic_load_n(&priv->magic, __ATOMIC_ACQUIRE) != OS_WAITSET_MAGIC)
    {
      return false;
    }

  flags = spin_lock_irqsave(&priv->lock);
  if (__atomic_load_n(&priv->magic, __ATOMIC_ACQUIRE) != OS_WAITSET_MAGIC)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return false;
    }

  *out_priv = priv;
  *out_flags = flags;
  return true;
}

static inline bool entry_lock_valid(os_waitset_entry *entry,
                                    waitset_entry_priv **out_ep,
                                    waitset_priv **out_priv,
                                    irqstate_t *out_flags)
{
  waitset_entry_priv *ep = entry_priv(entry);
  os_waitset *ws = __atomic_load_n(&ep->ws, __ATOMIC_ACQUIRE);
  waitset_priv *priv;
  irqstate_t flags;

  if (!ws_lock_valid(ws, &priv, &flags))
    {
      return false;
    }

  if (__atomic_load_n(&ep->ws, __ATOMIC_ACQUIRE) != ws)
    {
      spin_unlock_irqrestore(&priv->lock, flags);
      return false;
    }

  *out_ep = ep;
  *out_priv = priv;
  *out_flags = flags;
  return true;
}

static inline void clear_entry_fields_except_ws(waitset_entry_priv *ep)
{
  ep->user_key = 0u;
  ep->ready_next = NULL;
  ep->ready_prev = NULL;
  ep->source_kind = 0u;
  ep->flags = 0u;
  ep->pending_events = 0u;
  ep->in_ready_queue = 0u;
  ep->disarmed = 0u;
  ep->reserved[0] = 0u;
  ep->reserved[1] = 0u;
}

static inline void push_ready_tail_locked(waitset_priv *priv,
                                          waitset_entry_priv *ep)
{
  ep->ready_next = NULL;
  ep->ready_prev = priv->ready_tail;
  if (priv->ready_tail != NULL)
    {
      priv->ready_tail->ready_next = ep;
    }
  else
    {
      priv->ready_head = ep;
    }

  priv->ready_tail = ep;
  ep->in_ready_queue = 1u;
  priv->ready_count++;
}

static inline void unlink_ready_locked(waitset_priv *priv,
                                       waitset_entry_priv *ep)
{
  if (ep->ready_prev != NULL)
    {
      ep->ready_prev->ready_next = ep->ready_next;
    }
  else
    {
      priv->ready_head = ep->ready_next;
    }

  if (ep->ready_next != NULL)
    {
      ep->ready_next->ready_prev = ep->ready_prev;
    }
  else
    {
      priv->ready_tail = ep->ready_prev;
    }

  ep->ready_next = NULL;
  ep->ready_prev = NULL;
  ep->in_ready_queue = 0u;
  if (priv->ready_count > 0u)
    {
      priv->ready_count--;
    }
}

static inline waitset_entry_priv *pop_ready_head_locked(waitset_priv *priv)
{
  waitset_entry_priv *ep = priv->ready_head;

  if (ep != NULL)
    {
      unlink_ready_locked(priv, ep);
    }

  return ep;
}

static inline void push_waiter_tail_locked(waitset_priv *priv,
                                           waitset_waiter *w)
{
  w->base.next = NULL;
  w->base.outcome = (uint8_t)OS_TYPED_WAIT_NONE;
  w->base.linked = true;
  w->base.post_done = 0u;
  w->prev = priv->waiters_tail;
  if (priv->waiters_tail != NULL)
    {
      priv->waiters_tail->base.next = &w->base;
    }
  else
    {
      priv->waiters_head = w;
    }

  priv->waiters_tail = w;
}

static inline void unlink_waiter_locked(waitset_priv *priv,
                                        waitset_waiter *w)
{
  waitset_waiter *next = waiter_next(w);

  if (w->prev != NULL)
    {
      w->prev->base.next = w->base.next;
    }
  else
    {
      priv->waiters_head = next;
    }

  if (next != NULL)
    {
      next->prev = w->prev;
    }
  else
    {
      priv->waiters_tail = w->prev;
    }

  w->base.next = NULL;
  w->prev = NULL;
  w->base.linked = false;
}

static inline os_typed_waiter *pop_waiter_head_locked(waitset_priv *priv)
{
  waitset_waiter *w = priv->waiters_head;

  if (w == NULL)
    {
      return NULL;
    }

  unlink_waiter_locked(priv, w);
  w->base.outcome = (uint8_t)OS_TYPED_WAIT_WOKEN;
  return &w->base;
}

static uint32_t harvest_and_relay_locked(waitset_priv *priv,
                                         os_waitset_event *out_events,
                                         uint32_t max_events,
                                         os_typed_waiter **out_relay)
{
  uint32_t count = 0u;

  *out_relay = NULL;
  if (priv->wake_pending && count < max_events)
    {
      os_waitset_event *ev = &out_events[count];
      memset(ev, 0, sizeof(*ev));
      ev->user_key = 0u;
      ev->events = (uint32_t)OS_WAITSET_EV_WAKE;
      ev->source_kind = (uint32_t)OS_WAITSET_SOURCE_WAKE;
      ev->entry = NULL;
      priv->wake_pending = false;
      count++;
    }

  while (count < max_events && priv->ready_head != NULL)
    {
      waitset_entry_priv *ep = pop_ready_head_locked(priv);
      os_waitset_event *ev = &out_events[count];

      memset(ev, 0, sizeof(*ev));
      ev->user_key = ep->user_key;
      ev->events = ep->pending_events;
      ev->source_kind = ep->source_kind;
      ev->entry = (os_waitset_entry *)(uintptr_t)ep;
      ep->pending_events = 0u;
      if ((ep->flags & (uint32_t)OS_WAITSET_FLAG_ONESHOT) != 0u)
        {
          ep->disarmed = 1u;
        }

      count++;
    }

  if (count > 0u && (priv->ready_head != NULL || priv->wake_pending) &&
      priv->waiters_head != NULL)
    {
      *out_relay = pop_waiter_head_locked(priv);
    }

  return count;
}

os_result os_waitset_init(os_waitset *ws)
{
  waitset_priv *priv;

  if (os_typed_in_bad_thread_context())
    {
      return os_core_res(OS_INVALID_CONTEXT);
    }

  if (ws == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  memset(ws, 0, sizeof(*ws));
  priv = ws_priv(ws);
  spin_lock_init(&priv->lock);
  __atomic_store_n(&priv->magic, OS_WAITSET_MAGIC, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

os_result os_waitset_destroy(os_waitset *ws)
{
  waitset_priv *priv;
  irqstate_t irq_flags;

  if (os_typed_in_bad_thread_context())
    {
      return os_core_res(OS_INVALID_CONTEXT);
    }

  if (!ws_lock_valid(ws, &priv, &irq_flags))
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (priv->bound_count != 0u || priv->active_waiters != 0u)
    {
      spin_unlock_irqrestore(&priv->lock, irq_flags);
      return os_core_res(OS_BUSY);
    }

  __atomic_store_n(&priv->magic, 0u, __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&priv->lock, irq_flags);
  return OS_RESULT_OK;
}

os_result os_waitset_attach(os_waitset *ws,
                            os_waitset_entry *entry,
                            uint32_t source_kind,
                            uint64_t user_key,
                            uint32_t flags)
{
  waitset_priv *priv;
  waitset_entry_priv *ep;
  os_waitset *expected_ws = NULL;
  irqstate_t irq_flags;

  if (os_typed_in_bad_thread_context())
    {
      return os_core_res(OS_INVALID_CONTEXT);
    }

  if (ws == NULL || entry == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (source_kind == (uint32_t)OS_WAITSET_SOURCE_NONE ||
      (source_kind > 0xFFu &&
       source_kind != (uint32_t)OS_WAITSET_SOURCE_SIGNAL &&
       source_kind < (uint32_t)OS_WAITSET_SOURCE_CUSTOM_MIN))
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if ((flags & ~OS_WAITSET_FLAG_ALL) != 0u)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (!ws_lock_valid(ws, &priv, &irq_flags))
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (priv->bound_count == UINT32_MAX)
    {
      spin_unlock_irqrestore(&priv->lock, irq_flags);
      return os_core_res(OS_NO_MEMORY);
    }

  ep = entry_priv(entry);
  if (!__atomic_compare_exchange_n(&ep->ws, &expected_ws, ws, false,
                                   __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
    {
      spin_unlock_irqrestore(&priv->lock, irq_flags);
      return os_core_res(OS_ALREADY_EXISTS);
    }

  clear_entry_fields_except_ws(ep);
  ep->user_key = user_key;
  ep->source_kind = source_kind;
  ep->flags = flags;
  priv->bound_count++;
  spin_unlock_irqrestore(&priv->lock, irq_flags);
  return OS_RESULT_OK;
}

os_result os_waitset_detach(os_waitset_entry *entry)
{
  waitset_entry_priv *ep;
  waitset_priv *priv;
  irqstate_t irq_flags;

  if (os_typed_in_bad_thread_context())
    {
      return os_core_res(OS_INVALID_CONTEXT);
    }

  if (entry == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (!entry_lock_valid(entry, &ep, &priv, &irq_flags))
    {
      return os_core_res(OS_NOT_FOUND);
    }

  if (ep->in_ready_queue != 0u)
    {
      unlink_ready_locked(priv, ep);
    }

  if (priv->bound_count > 0u)
    {
      priv->bound_count--;
    }

  clear_entry_fields_except_ws(ep);
  __atomic_store_n(&ep->ws, NULL, __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&priv->lock, irq_flags);
  return OS_RESULT_OK;
}

os_result os_waitset_signal(os_waitset_entry *entry, uint32_t events)
{
  waitset_entry_priv *ep;
  waitset_priv *priv;
  os_typed_waiter *wake = NULL;
  irqstate_t irq_flags;

  if (entry == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (events == 0u)
    {
      return OS_RESULT_OK;
    }

  if (!entry_lock_valid(entry, &ep, &priv, &irq_flags))
    {
      return os_core_res(OS_NOT_FOUND);
    }

  ep->pending_events |= events;
  priv->signal_count = os_typed_sat_add_u32(priv->signal_count, 1u);

  if (ep->in_ready_queue == 0u && ep->disarmed == 0u)
    {
      push_ready_tail_locked(priv, ep);
      wake = pop_waiter_head_locked(priv);
    }

  spin_unlock_irqrestore(&priv->lock, irq_flags);
  os_typed_wq_post(wake);
  return OS_RESULT_OK;
}

os_result os_waitset_rearm(os_waitset_entry *entry)
{
  waitset_entry_priv *ep;
  waitset_priv *priv;
  os_typed_waiter *wake = NULL;
  irqstate_t irq_flags;

  if (entry == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (!entry_lock_valid(entry, &ep, &priv, &irq_flags))
    {
      return os_core_res(OS_NOT_FOUND);
    }

  ep->disarmed = 0u;
  if (ep->pending_events != 0u && ep->in_ready_queue == 0u)
    {
      push_ready_tail_locked(priv, ep);
      wake = pop_waiter_head_locked(priv);
    }

  spin_unlock_irqrestore(&priv->lock, irq_flags);
  os_typed_wq_post(wake);
  return OS_RESULT_OK;
}

static bool try_harvest_or_fail_locked(waitset_priv *priv,
                                       os_waitset_event *out_events,
                                       uint32_t max_events,
                                       os_deadline deadline,
                                       uint32_t *out_count,
                                       os_typed_waiter **out_relay,
                                       os_result *out_res)
{
  uint32_t count;

  if (priv->aborted)
    {
      *out_count = 0u;
      *out_res = os_core_res(OS_CANCELLED);
      return true;
    }

  count = harvest_and_relay_locked(priv, out_events, max_events, out_relay);
  if (count > 0u)
    {
      *out_count = count;
      *out_res = OS_RESULT_OK;
      return true;
    }

  if (deadline.monotonic_ns == 0u || os_typed_deadline_expired(deadline))
    {
      *out_count = 0u;
      *out_res = os_core_res(OS_TIMEOUT);
      return true;
    }

  *out_count = 0u;
  return false;
}

os_result os_waitset_wait(os_waitset *ws,
                          os_waitset_event *out_events,
                          uint32_t max_events,
                          uint32_t *out_count,
                          os_deadline deadline)
{
  waitset_priv *priv;
  waitset_waiter w;
  os_typed_waiter *relay = NULL;
  os_result ret = OS_RESULT_OK;
  irqstate_t irq_flags;
  uint32_t count = 0u;

  if (os_typed_in_bad_thread_context())
    {
      return os_core_res(OS_INVALID_CONTEXT);
    }

  if (out_count != NULL)
    {
      *out_count = 0u;
    }

  if (ws == NULL || out_events == NULL || out_count == NULL ||
      max_events == 0u)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  /* Fast path: no sem_t initialization, no active_waiters bump */
  if (!ws_lock_valid(ws, &priv, &irq_flags))
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (try_harvest_or_fail_locked(priv, out_events, max_events, deadline,
                                 &count, &relay, &ret))
    {
      spin_unlock_irqrestore(&priv->lock, irq_flags);
      os_typed_wq_post(relay);
      *out_count = count;
      return ret;
    }

  if (priv->active_waiters == UINT32_MAX)
    {
      spin_unlock_irqrestore(&priv->lock, irq_flags);
      return os_core_res(OS_BUSY);
    }

  priv->active_waiters++;
  spin_unlock_irqrestore(&priv->lock, irq_flags);

  /* Slow path: lazily initialize stack-local waiter once and reuse */
  w.prev = NULL;
  if (!os_typed_waiter_init(&w.base, 0u))
    {
      irq_flags = spin_lock_irqsave(&priv->lock);
      priv->active_waiters--;
      spin_unlock_irqrestore(&priv->lock, irq_flags);
      return os_core_res(OS_NO_MEMORY);
    }

  irq_flags = spin_lock_irqsave(&priv->lock);
  if (try_harvest_or_fail_locked(priv, out_events, max_events, deadline,
                                 &count, &relay, &ret))
    {
      goto out_unlock;
    }

  push_waiter_tail_locked(priv, &w);
  spin_unlock_irqrestore(&priv->lock, irq_flags);

  for (; ; )
    {
      os_result wres = os_typed_sem_wait_deadline(&w.base.sem, deadline,
                                                  OS_DOMAIN_CORE);

      irq_flags = spin_lock_irqsave(&priv->lock);
      if (w.base.linked)
        {
          unlink_waiter_locked(priv, &w);
        }
      else if (os_typed_waiter_is_harvested(&w.base))
        {
          spin_unlock_irqrestore(&priv->lock, irq_flags);
          if (wres.code != OS_OK)
            {
              os_typed_sem_drain_guaranteed_post(&w.base.sem);
            }
          os_typed_waiter_wait_post_done(&w.base);
          irq_flags = spin_lock_irqsave(&priv->lock);
        }

      /* Post-Rendezvous Step 1: Abort priority */
      if (w.base.outcome == (uint8_t)OS_TYPED_WAIT_CANCELLED || priv->aborted)
        {
          ret = os_core_res(OS_CANCELLED);
          goto out_unlock;
        }

      /* Post-Rendezvous Step 2: Harvest + Baton-Pass Relay */
      count = harvest_and_relay_locked(priv, out_events, max_events, &relay);
      if (count > 0u)
        {
          ret = OS_RESULT_OK;
          goto out_unlock;
        }

      /* Post-Rendezvous Step 3: No ready events and no wake_pending */
      if (wres.code != OS_OK || os_typed_deadline_expired(deadline))
        {
          ret = (wres.code != OS_OK) ? wres : os_core_res(OS_TIMEOUT);
          goto out_unlock;
        }

      push_waiter_tail_locked(priv, &w);
      spin_unlock_irqrestore(&priv->lock, irq_flags);
    }

out_unlock:
  priv->active_waiters--;
  spin_unlock_irqrestore(&priv->lock, irq_flags);
  os_typed_wq_post(relay);
  os_typed_waiter_destroy(&w.base);
  if (ret.code == OS_OK)
    {
      *out_count = count;
    }
  return ret;
}

os_result os_waitset_wake(os_waitset *ws)
{
  waitset_priv *priv;
  os_typed_waiter *wake;
  irqstate_t irq_flags;

  if (!ws_lock_valid(ws, &priv, &irq_flags))
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  priv->wake_pending = true;
  priv->wake_count = os_typed_sat_add_u32(priv->wake_count, 1u);
  wake = pop_waiter_head_locked(priv);
  spin_unlock_irqrestore(&priv->lock, irq_flags);

  os_typed_wq_post(wake);
  return OS_RESULT_OK;
}

os_result os_waitset_abort(os_waitset *ws)
{
  waitset_priv *priv;
  waitset_waiter *head;
  waitset_waiter *it;
  irqstate_t irq_flags;

  if (!ws_lock_valid(ws, &priv, &irq_flags))
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  priv->aborted = true;
  head = priv->waiters_head;
  priv->waiters_head = NULL;
  priv->waiters_tail = NULL;
  for (it = head; it != NULL; it = waiter_next(it))
    {
      it->base.linked = false;
      it->base.outcome = (uint8_t)OS_TYPED_WAIT_CANCELLED;
      it->prev = NULL;
    }

  spin_unlock_irqrestore(&priv->lock, irq_flags);
  os_typed_wq_post(head != NULL ? &head->base : NULL);
  return OS_RESULT_OK;
}

os_result os_waitset_reset_abort(os_waitset *ws)
{
  waitset_priv *priv;
  irqstate_t irq_flags;

  if (!ws_lock_valid(ws, &priv, &irq_flags))
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  priv->aborted = false;
  spin_unlock_irqrestore(&priv->lock, irq_flags);
  return OS_RESULT_OK;
}

os_result os_waitset_get_state(os_waitset *ws, os_waitset_state *out)
{
  waitset_priv *priv;
  irqstate_t irq_flags;

  if (out != NULL)
    {
      memset(out, 0, sizeof(*out));
    }

  if (out == NULL || !ws_lock_valid(ws, &priv, &irq_flags))
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  out->bound_count = priv->bound_count;
  out->ready_count = priv->ready_count;
  out->active_waiters = priv->active_waiters;
  out->signal_count = priv->signal_count;
  out->wake_count = priv->wake_count;
  out->wake_pending = priv->wake_pending;
  out->aborted = priv->aborted;
  out->reserved[0] = 0u;
  out->reserved[1] = 0u;
  spin_unlock_irqrestore(&priv->lock, irq_flags);
  return OS_RESULT_OK;
}
