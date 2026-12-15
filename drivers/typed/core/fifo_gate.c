#include <nuttx/config.h>

#include <drivers/typed/core/internal.h>

/* =========================================================================
 * Fair FIFO Admission Gate (O(1) tail push / O(1) baton-pass head pop)
 * =========================================================================
 */

static void fifo_gate_sync_tail_locked(os_typed_fifo_gate *g)
{
  os_typed_waiter *cur = g->q.head;

  while (cur != NULL && cur->next != NULL)
    {
      cur = cur->next;
    }

  g->tail = cur;
}

static void fifo_gate_push_tail_locked(os_typed_fifo_gate *g,
                                       os_typed_waiter *w)
{
  w->next = NULL;
  w->outcome = (uint8_t)OS_TYPED_WAIT_NONE;
  w->linked = true;
  w->post_done = 0u;
  if (g->tail != NULL)
    {
      g->tail->next = w;
    }
  else
    {
      g->q.head = w;
    }

  g->tail = w;
}

static void fifo_gate_unlink_locked(os_typed_fifo_gate *g, os_typed_waiter *w)
{
  os_typed_waiter *prev = NULL;
  os_typed_waiter *cur = g->q.head;

  while (cur != NULL)
    {
      if (cur == w)
        {
          if (prev != NULL)
            {
              prev->next = w->next;
            }
          else
            {
              g->q.head = w->next;
            }

          if (g->tail == w)
            {
              g->tail = prev;
            }

          w->next = NULL;
          w->linked = false;
          return;
        }
      prev = cur;
      cur = cur->next;
    }
}

/* Attempt immediate claim or run pre-wait rejection check while lock is held.
 * Returns true if the acquire resolved (granted or rejected) with *out_res and
 * optional *out_wake set; returns false when the caller must enqueue and wait.
 */
static bool fifo_gate_try_claim_locked(
  os_typed_fifo_gate *g,
  uintptr_t tag,
  uint32_t check_arg,
  uint8_t domain,
  os_typed_fifo_gate_check_fn check_fn,
  os_typed_fifo_gate_check_ctx_fn check_ctx_fn,
  os_typed_cb_ctx *ctx,
  os_result *out_res,
  os_typed_waiter **out_wake)
{
  *out_wake = NULL;
  if (!g->locked)
    {
      g->locked = true;
      g->owner_tag = tag;
      *out_res = OS_RESULT_OK;
      if (check_fn != NULL || check_ctx_fn != NULL)
        {
          os_result raw = (check_ctx_fn != NULL)
                            ? check_ctx_fn(g, tag, ctx, true)
                            : check_fn(g, tag, check_arg, true);
          *out_res = os_typed_norm_res(raw, domain);
          if (out_res->code != OS_OK)
            {
              *out_wake = os_typed_fifo_gate_release_locked(g);
            }
        }
      return true;
    }

  if (check_fn != NULL || check_ctx_fn != NULL)
    {
      os_result raw = (check_ctx_fn != NULL)
                        ? check_ctx_fn(g, tag, ctx, false)
                        : check_fn(g, tag, check_arg, false);
      os_result cres = os_typed_norm_res(raw, domain);
      if (cres.code != OS_OK)
        {
          *out_res = cres;
          return true;
        }
    }

  return false;
}

void os_typed_fifo_gate_init(os_typed_fifo_gate *g)
{
  if (g == NULL)
    {
      return;
    }

  os_typed_wq_init(&g->q);
  g->tail = NULL;
  g->owner_tag = 0u;
  g->locked = false;
}

os_typed_waiter *os_typed_fifo_gate_release_locked(os_typed_fifo_gate *g)
{
  os_typed_waiter *next;

  if (g == NULL)
    {
      return NULL;
    }

  next = g->q.head;
  if (next != NULL)
    {
      g->q.head = next->next;
      if (g->q.head == NULL)
        {
          g->tail = NULL;
        }

      next->next = NULL;
      next->linked = false;
      next->outcome = (uint8_t)OS_TYPED_WAIT_WOKEN;
      g->locked = true;
      g->owner_tag = next->tag;
      return next;
    }

  g->locked = false;
  g->owner_tag = 0u;
  return NULL;
}

void os_typed_fifo_gate_release(os_typed_fifo_gate *g, spinlock_t *lock)
{
  os_typed_waiter *next;
  irqstate_t flags;

  if (g == NULL || lock == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(lock);
  next = os_typed_fifo_gate_release_locked(g);
  spin_unlock_irqrestore(lock, flags);

  os_typed_wq_post(next);
}

os_typed_waiter *os_typed_fifo_gate_abort_all_locked(
  os_typed_fifo_gate *g,
  os_typed_wait_outcome outcome)
{
  if (g == NULL)
    {
      return NULL;
    }

  g->tail = NULL;
  return os_typed_wq_harvest_all_locked(&g->q, outcome);
}

os_typed_waiter *os_typed_fifo_gate_abort_tag_locked(
  os_typed_fifo_gate *g,
  uintptr_t tag,
  bool match_equal,
  os_typed_wait_outcome outcome)
{
  os_typed_waiter *ready = NULL;

  if (g == NULL)
    {
      return NULL;
    }

  os_typed_wq_harvest_tag_locked(&g->q, tag, match_equal, outcome, &ready);
  fifo_gate_sync_tail_locked(g);
  return ready;
}

static os_result fifo_gate_acquire_impl(
  os_typed_fifo_gate *g,
  spinlock_t *lock,
  uintptr_t tag,
  uint32_t check_arg,
  os_deadline deadline,
  uint8_t domain,
  os_typed_fifo_gate_check_fn check_fn,
  os_typed_fifo_gate_check_ctx_fn check_ctx_fn,
  os_typed_cb_ctx *ctx)
{
  os_typed_waiter w;
  os_typed_waiter *next = NULL;
  os_result res;
  os_result wres;
  irqstate_t flags;

  if (g == NULL || lock == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  flags = spin_lock_irqsave(lock);
  if (fifo_gate_try_claim_locked(g, tag, check_arg, domain, check_fn,
                                 check_ctx_fn, ctx, &res, &next))
    {
      spin_unlock_irqrestore(lock, flags);
      os_typed_wq_post(next);
      return res;
    }

  if (deadline.monotonic_ns == 0u || os_typed_deadline_expired(deadline))
    {
      spin_unlock_irqrestore(lock, flags);
      return os_typed_res(OS_TIMEOUT, domain, 0u, 0u);
    }

  spin_unlock_irqrestore(lock, flags);
  if (!os_typed_waiter_init(&w, tag))
    {
      return os_typed_res(OS_NO_MEMORY, domain, 0u, 0u);
    }

  flags = spin_lock_irqsave(lock);
  if (fifo_gate_try_claim_locked(g, tag, check_arg, domain, check_fn,
                                 check_ctx_fn, ctx, &res, &next))
    {
      spin_unlock_irqrestore(lock, flags);
      os_typed_waiter_destroy(&w);
      os_typed_wq_post(next);
      return res;
    }

  fifo_gate_push_tail_locked(g, &w);
  spin_unlock_irqrestore(lock, flags);

  wres = os_typed_sem_wait_deadline(&w.sem, deadline, domain);

  flags = spin_lock_irqsave(lock);
  if (w.linked)
    {
      fifo_gate_unlink_locked(g, &w);
      spin_unlock_irqrestore(lock, flags);
      os_typed_waiter_destroy(&w);
      return wres.code != OS_OK ? wres
                                : os_typed_res(OS_TIMEOUT, domain, 0u, 0u);
    }

  if (os_typed_waiter_is_harvested(&w) && wres.code != OS_OK)
    {
      spin_unlock_irqrestore(lock, flags);
      os_typed_sem_drain_guaranteed_post(&w.sem);
      flags = spin_lock_irqsave(lock);
    }

  if (w.outcome == (uint8_t)OS_TYPED_WAIT_CANCELLED)
    {
      res = os_typed_res(OS_CANCELLED, domain, 0u, 0u);
    }
  else if (w.outcome == (uint8_t)OS_TYPED_WAIT_REJECTED)
    {
      res = os_typed_res(OS_BUSY, domain, 0u, 0u);
    }
  else
    {
      res = OS_RESULT_OK;
      if (check_fn != NULL || check_ctx_fn != NULL)
        {
          os_result raw = (check_ctx_fn != NULL)
                            ? check_ctx_fn(g, tag, ctx, true)
                            : check_fn(g, tag, check_arg, true);
          res = os_typed_norm_res(raw, domain);
          if (res.code != OS_OK)
            {
              next = os_typed_fifo_gate_release_locked(g);
            }
        }
    }

  spin_unlock_irqrestore(lock, flags);
  os_typed_waiter_destroy(&w);
  os_typed_wq_post(next);
  return res;
}

os_result os_typed_fifo_gate_acquire(os_typed_fifo_gate *g,
                                     spinlock_t *lock,
                                     uintptr_t tag,
                                     uint32_t check_arg,
                                     os_deadline deadline,
                                     uint8_t domain,
                                     os_typed_fifo_gate_check_fn check_fn)
{
  return fifo_gate_acquire_impl(g, lock, tag, check_arg, deadline, domain,
                                check_fn, NULL, NULL);
}

os_result os_typed_fifo_gate_acquire_ctx(
  os_typed_fifo_gate *g,
  spinlock_t *lock,
  uintptr_t tag,
  os_deadline deadline,
  uint8_t domain,
  os_typed_fifo_gate_check_ctx_fn check_fn,
  os_typed_cb_ctx *ctx)
{
  return fifo_gate_acquire_impl(g, lock, tag, 0u, deadline, domain,
                                NULL, check_fn, ctx);
}
