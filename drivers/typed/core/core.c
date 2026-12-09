#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#if defined(__NuttX__) && defined(CONFIG_SMP)
#  error "Typed driver stack-local os_typed_waiter requires UP (upstream SEM_PRIO_NONE fastpath races sem_post_slow on SMP)"
#endif

#include <drivers/typed/core/internal.h>

#ifdef __NuttX__
#  include <assert.h>
#endif
#ifndef DEBUGASSERT
#  include <assert.h>
#  define DEBUGASSERT(expr) assert(expr)
#endif

#include <errno.h>
#include <string.h>
#include <time.h>

#ifdef __NuttX__
#  include <nuttx/clock.h>
#  include <nuttx/kmalloc.h>
#  include <nuttx/sched.h>
#  include <sched.h>
#else
#  include <stdlib.h>
#endif

#ifndef CLOCK_MONOTONIC
#  define CLOCK_MONOTONIC 1
#endif

#ifndef ETIMEDOUT
#  define ETIMEDOUT 138
#endif

#define OS_TYPED_VALID_ACCESS_MASK \
  ((uint8_t)(OS_MEMORY_ACCESS_RW | OS_MEMORY_ACCESS_EXECUTE))

#ifdef __NuttX__
uint64_t os_typed_now_ns(void)
{
  struct timespec ts;

  ts.tv_sec = 0;
  ts.tv_nsec = 0;
  clock_systime_timespec(&ts);
  if (ts.tv_sec < 0 || ts.tv_nsec < 0)
    {
      return 0u;
    }

  return (uint64_t)ts.tv_sec * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec;
}

void os_typed_sleep_us(uint32_t us)
{
  if (us == 0u || up_interrupt_context())
    {
      return;
    }

  nxsched_usleep((useconds_t)us);
}
#endif

os_deadline os_deadline_after_ms(uint32_t ms)
{
  return os_typed_deadline_after_ms(ms);
}

os_result os_typed_sem_wait_deadline(sem_t *sem,
                                     os_deadline deadline,
                                     uint8_t domain)
{
  int rc;

  if (sem == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (deadline.monotonic_ns == 0u)
    {
      rc = nxsem_trywait(sem);
      if (rc == 0)
        {
          return OS_RESULT_OK;
        }

      return os_typed_res(rc == -EAGAIN ? OS_TIMEOUT : OS_IO_ERROR,
                          domain, 0u, 0u);
    }

  if (deadline.monotonic_ns == UINT64_MAX)
    {
      rc = nxsem_wait_uninterruptible(sem);
      return rc == 0 ? OS_RESULT_OK :
             os_typed_res(OS_IO_ERROR, domain, 0u, 0u);
    }

  {
    struct timespec abstime;
    uint64_t sec = deadline.monotonic_ns / UINT64_C(1000000000);
    uint64_t nsec = deadline.monotonic_ns % UINT64_C(1000000000);

    if (nxsem_trywait(sem) == 0)
      {
        return OS_RESULT_OK;
      }

    if (os_typed_now_ns() >= deadline.monotonic_ns)
      {
        return os_typed_res(OS_TIMEOUT, domain, 0u, 0u);
      }

    if (sizeof(time_t) == 4u && sec > (uint64_t)INT32_MAX)
      {
        sec = (uint64_t)INT32_MAX;
        nsec = UINT64_C(999999999);
      }

    abstime.tv_sec = (time_t)sec;
    abstime.tv_nsec = (long)nsec;
    rc = nxsem_clockwait_uninterruptible(sem, CLOCK_MONOTONIC, &abstime);
    if (rc == 0)
      {
        return OS_RESULT_OK;
      }

    return os_typed_res(rc == -ETIMEDOUT ? OS_TIMEOUT : OS_IO_ERROR,
                        domain, 0u, 0u);
  }
}

void os_typed_sem_drain(sem_t *sem)
{
  if (sem == NULL)
    {
      return;
    }

  while (nxsem_trywait(sem) == 0)
    {
    }
}

void os_typed_force_wait_backoff(void)
{
  os_typed_sleep_us(100u);
#ifdef __NuttX__
  (void)sched_yield();
#endif
}

void os_typed_mutex_lock_force(mutex_t *m)
{
  if (m == NULL || up_interrupt_context())
    {
      return;
    }

  while (nxmutex_lock(m) != 0)
    {
      os_typed_force_wait_backoff();
    }
}

void os_typed_sem_post_n(sem_t *sem, uint32_t count)
{
  uint32_t i;

  if (sem == NULL)
    {
      return;
    }

  for (i = 0u; i < count; i++)
    {
      (void)nxsem_post(sem);
    }
}

void os_typed_sem_drain_guaranteed_post(sem_t *sem)
{
  if (sem == NULL || up_interrupt_context())
    {
      return;
    }

  for (; ; )
    {
      if (nxsem_wait_uninterruptible(sem) == 0 || nxsem_trywait(sem) == 0)
        {
          return;
        }

      os_typed_force_wait_backoff();
    }
}

/* =========================================================================
 * Unified Stack-Local Waiter & LIFO Wait Queue
 * =========================================================================
 */

bool os_typed_waiter_init(os_typed_waiter *w, uintptr_t tag)
{
  if (w == NULL || up_interrupt_context())
    {
      return false;
    }

  w->next = NULL;
  w->tag = tag;
  w->outcome = (uint8_t)OS_TYPED_WAIT_NONE;
  w->linked = false;
  if (nxsem_init(&w->sem, 0, 0) != 0)
    {
      return false;
    }

  (void)nxsem_set_protocol(&w->sem, SEM_PRIO_NONE);
  return true;
}

void os_typed_waiter_destroy(os_typed_waiter *w)
{
  if (w == NULL)
    {
      return;
    }

  (void)nxsem_destroy(&w->sem);
  w->next = NULL;
  w->tag = 0u;
  w->outcome = (uint8_t)OS_TYPED_WAIT_NONE;
  w->linked = false;
}

void os_typed_wq_push_head_locked(os_typed_wait_queue *q, os_typed_waiter *w)
{
  if (q == NULL || w == NULL)
    {
      return;
    }

  w->outcome = (uint8_t)OS_TYPED_WAIT_NONE;
  w->linked = true;
  w->next = q->head;
  q->head = w;
}

static bool wq_unlink_locked(os_typed_wait_queue *q, os_typed_waiter *w)
{
  os_typed_waiter **pp;

  if (q == NULL || w == NULL)
    {
      return false;
    }

  pp = &q->head;
  while (*pp != NULL)
    {
      if (*pp == w)
        {
          *pp = w->next;
          w->next = NULL;
          w->linked = false;
          return true;
        }
      pp = &(*pp)->next;
    }

  return false;
}

os_typed_waiter *os_typed_wq_harvest_all_locked(os_typed_wait_queue *q,
                                                os_typed_wait_outcome outcome)
{
  os_typed_waiter *head;
  os_typed_waiter *it;
  uint8_t oc;

  if (q == NULL || q->head == NULL)
    {
      return NULL;
    }

  oc = os_typed_norm_wait_outcome(outcome);
  head = q->head;
  q->head = NULL;
  for (it = head; it != NULL; it = it->next)
    {
      it->linked = false;
      it->outcome = oc;
    }

  return head;
}

void os_typed_wq_harvest_tag_locked(os_typed_wait_queue *q,
                                    uintptr_t tag,
                                    bool match_equal,
                                    os_typed_wait_outcome outcome,
                                    os_typed_waiter **ready_head)
{
  os_typed_waiter **pp;
  uint8_t oc;

  if (q == NULL || ready_head == NULL)
    {
      return;
    }

  oc = os_typed_norm_wait_outcome(outcome);
  pp = &q->head;
  while (*pp != NULL)
    {
      os_typed_waiter *w = *pp;
      bool matched = match_equal ? (w->tag == tag) : (w->tag != tag);
      if (matched)
        {
          *pp = w->next;
          w->linked = false;
          w->outcome = oc;
          w->next = *ready_head;
          *ready_head = w;
        }
      else
        {
          pp = &w->next;
        }
    }
}

void os_typed_wq_splice(os_typed_waiter ***dst_tail, os_typed_waiter *src)
{
  if (dst_tail == NULL || *dst_tail == NULL || src == NULL)
    {
      return;
    }

  **dst_tail = src;
  while (src->next != NULL)
    {
      src = src->next;
    }

  *dst_tail = &src->next;
}

void os_typed_wq_post(os_typed_waiter *ready)
{
  while (ready != NULL)
    {
      os_typed_waiter *next = ready->next;
      ready->next = NULL;
      (void)nxsem_post(&ready->sem);
      ready = next;
    }
}

bool os_typed_wq_wait_finish_locked(os_typed_wait_queue *q,
                                    os_typed_waiter *w,
                                    spinlock_t *lock,
                                    irqstate_t *flags_io,
                                    os_result wres)
{
  if (w == NULL)
    {
      return false;
    }

  if (w->linked)
    {
      (void)wq_unlink_locked(q, w);
      return false;
    }

  if (os_typed_waiter_is_harvested(w) && wres.code != OS_OK &&
      lock != NULL && flags_io != NULL)
    {
      spin_unlock_irqrestore(lock, *flags_io);
      os_typed_sem_drain_guaranteed_post(&w->sem);
      *flags_io = spin_lock_irqsave(lock);
    }

  return os_typed_waiter_is_harvested(w);
}

static bool wq_wait_force_impl(os_typed_wait_queue *q,
                               spinlock_t *lock,
                               irqstate_t *flags_io,
                               uintptr_t tag,
                               os_typed_wait_pred_fn still_busy_locked,
                               uintptr_t pred_arg,
                               bool fail_on_oom)
{
  if (q == NULL || lock == NULL || flags_io == NULL ||
      still_busy_locked == NULL || up_interrupt_context())
    {
      return false;
    }

  while (still_busy_locked(q, pred_arg))
    {
      os_typed_waiter w;

      spin_unlock_irqrestore(lock, *flags_io);
      if (!os_typed_waiter_init(&w, tag))
        {
          if (fail_on_oom)
            {
              *flags_io = spin_lock_irqsave(lock);
              return !still_busy_locked(q, pred_arg);
            }

          os_typed_force_wait_backoff();
          *flags_io = spin_lock_irqsave(lock);
          continue;
        }

      *flags_io = spin_lock_irqsave(lock);
      if (!still_busy_locked(q, pred_arg))
        {
          spin_unlock_irqrestore(lock, *flags_io);
          os_typed_waiter_destroy(&w);
          *flags_io = spin_lock_irqsave(lock);
          continue;
        }

      os_typed_wq_push_head_locked(q, &w);
      spin_unlock_irqrestore(lock, *flags_io);

      os_typed_sem_drain_guaranteed_post(&w.sem);
      *flags_io = spin_lock_irqsave(lock);
      while (!os_typed_waiter_is_harvested(&w))
        {
          spin_unlock_irqrestore(lock, *flags_io);
          os_typed_sem_drain_guaranteed_post(&w.sem);
          *flags_io = spin_lock_irqsave(lock);
        }

      spin_unlock_irqrestore(lock, *flags_io);
      os_typed_waiter_destroy(&w);
      *flags_io = spin_lock_irqsave(lock);
    }

  return true;
}

void os_typed_wq_wait_force_locked(os_typed_wait_queue *q,
                                   spinlock_t *lock,
                                   irqstate_t *flags_io,
                                   uintptr_t tag,
                                   os_typed_wait_pred_fn still_busy_locked,
                                   uintptr_t pred_arg)
{
  (void)wq_wait_force_impl(q, lock, flags_io, tag, still_busy_locked,
                           pred_arg, false);
}

bool os_typed_wq_wait_force_oom_locked(os_typed_wait_queue *q,
                                       spinlock_t *lock,
                                       irqstate_t *flags_io,
                                       uintptr_t tag,
                                       os_typed_wait_pred_fn still_busy_locked,
                                       uintptr_t pred_arg)
{
  return wq_wait_force_impl(q, lock, flags_io, tag, still_busy_locked,
                            pred_arg, true);
}

os_result os_typed_wq_wait_deadline_locked(
  os_typed_wait_queue *q,
  spinlock_t *lock,
  irqstate_t *flags_io,
  uintptr_t tag,
  os_typed_wait_pred_fn still_busy_locked,
  uintptr_t pred_arg,
  os_deadline deadline,
  uint8_t domain)
{
  if (q == NULL || lock == NULL || flags_io == NULL ||
      still_busy_locked == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  while (still_busy_locked(q, pred_arg))
    {
      os_typed_waiter w;
      os_result wres;

      if (deadline.monotonic_ns == 0u || os_typed_deadline_expired(deadline))
        {
          return os_typed_res(OS_TIMEOUT, domain, 0u, 0u);
        }

      spin_unlock_irqrestore(lock, *flags_io);
      if (!os_typed_waiter_init(&w, tag))
        {
          *flags_io = spin_lock_irqsave(lock);
          return still_busy_locked(q, pred_arg)
                   ? os_typed_res(OS_NO_MEMORY, domain, 0u, 0u)
                   : OS_RESULT_OK;
        }

      *flags_io = spin_lock_irqsave(lock);
      if (!still_busy_locked(q, pred_arg))
        {
          spin_unlock_irqrestore(lock, *flags_io);
          os_typed_waiter_destroy(&w);
          *flags_io = spin_lock_irqsave(lock);
          continue;
        }

      os_typed_wq_push_head_locked(q, &w);
      spin_unlock_irqrestore(lock, *flags_io);

      wres = os_typed_sem_wait_deadline(&w.sem, deadline, domain);

      *flags_io = spin_lock_irqsave(lock);
      (void)os_typed_wq_wait_finish_locked(q, &w, lock, flags_io, wres);
      spin_unlock_irqrestore(lock, *flags_io);
      os_typed_waiter_destroy(&w);
      *flags_io = spin_lock_irqsave(lock);

      if (!still_busy_locked(q, pred_arg))
        {
          return OS_RESULT_OK;
        }

      if (wres.code != OS_OK)
        {
          return wres;
        }
    }

  return OS_RESULT_OK;
}

/* =========================================================================
 * Drain Reference Gate
 * =========================================================================
 */

static bool drain_still_busy_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  const os_typed_drain_ref *r = OS_CONTAINER_OF(q, os_typed_drain_ref, waiters);
  (void)arg;
  return r->count > 0u;
}

void os_typed_drain_init(os_typed_drain_ref *r)
{
  if (r == NULL)
    {
      return;
    }

  os_typed_wq_init(&r->waiters);
  r->count = 0u;
}

bool os_typed_drain_try_enter_locked(os_typed_drain_ref *r)
{
  if (r == NULL || r->count == UINT32_MAX)
    {
      return false;
    }

  r->count++;
  return true;
}

os_typed_waiter *os_typed_drain_leave_locked(os_typed_drain_ref *r)
{
  if (r == NULL || r->count == 0u)
    {
      return NULL;
    }

  r->count--;
  if (r->count == 0u)
    {
      return os_typed_wq_harvest_all_locked(&r->waiters, OS_TYPED_WAIT_WOKEN);
    }

  return NULL;
}

void os_typed_drain_leave(os_typed_drain_ref *r, spinlock_t *lock)
{
  os_typed_waiter *ready;
  irqstate_t flags;

  if (r == NULL || lock == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(lock);
  ready = os_typed_drain_leave_locked(r);
  spin_unlock_irqrestore(lock, flags);

  os_typed_drain_post(ready);
}

void os_typed_drain_wait_locked(os_typed_drain_ref *r,
                                spinlock_t *lock,
                                irqstate_t *flags_io)
{
  if (r == NULL || lock == NULL || flags_io == NULL || up_interrupt_context())
    {
      return;
    }

  os_typed_wq_wait_force_locked(&r->waiters, lock, flags_io, 0u,
                                drain_still_busy_locked, 0u);
}

os_result os_typed_drain_wait_deadline_locked(os_typed_drain_ref *r,
                                              spinlock_t *lock,
                                              irqstate_t *flags_io,
                                              os_deadline deadline,
                                              uint8_t domain)
{
  if (r == NULL || lock == NULL || flags_io == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  return os_typed_wq_wait_deadline_locked(&r->waiters, lock, flags_io, 0u,
                                          drain_still_busy_locked, 0u,
                                          deadline, domain);
}

/* =========================================================================
 * Intrusive Device Registry
 * =========================================================================
 */

bool os_typed_reg_is_resetting_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  const os_typed_registry *reg =
    OS_CONTAINER_OF(q, os_typed_registry, reset_waiters);
  (void)arg;
  return reg->resetting;
}

static os_result reg_check_insert_locked(const os_typed_registry *reg,
                                         const os_typed_reg_node *node,
                                         uint8_t domain)
{
  const os_typed_reg_node *cur;

  if (reg->resetting)
    {
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  for (cur = reg->head; cur != NULL; cur = cur->next)
    {
      if (cur == node)
        {
          return os_typed_res(OS_ALREADY_EXISTS, domain, 0u, 0u);
        }
    }

  if (reg->next_slot == UINT16_MAX)
    {
      return os_typed_res(OS_NO_MEMORY, domain, 0u, 0u);
    }

  return OS_RESULT_OK;
}

os_result os_typed_reg_add(os_typed_registry *reg, os_typed_reg_node *node)
{
  irqstate_t flags;
  os_result res;

  if (reg == NULL || node == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&reg->lock);
  res = reg_check_insert_locked(reg, node, OS_DOMAIN_CORE);
  if (res.code == OS_OK)
    {
      reg->next_slot = (uint16_t)(reg->next_slot + 1u);
      node->slot = reg->next_slot;
      node->next = reg->head;
      reg->head = node;
    }
  spin_unlock_irqrestore(&reg->lock, flags);
  return res;
}

os_typed_reg_node *os_typed_reg_find_locked(const os_typed_registry *reg,
                                            uint16_t slot)
{
  os_typed_reg_node *cur;

  if (reg == NULL || slot == 0u)
    {
      return NULL;
    }

  cur = reg->head;
  while (cur != NULL)
    {
      if (cur->slot == slot)
        {
          return cur;
        }
      cur = cur->next;
    }

  return NULL;
}

/* =========================================================================
 * 4-State Exclusive Session Lifecycle
 * =========================================================================
 */

static bool session_ops_busy_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  const os_typed_session *s =
    OS_CONTAINER_OF(q, os_typed_session, _quiesce_waiters);
  (void)arg;
  return s->active_ops > 0u;
}

static bool session_force_busy_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  const os_typed_session *s =
    OS_CONTAINER_OF(q, os_typed_session, _quiesce_waiters);
  (void)arg;
  return s->active_ops > 0u ||
         s->_state == OS_TYPED_SESS_OPENING ||
         s->_state == OS_TYPED_SESS_CLOSING;
}

static void session_reset_fields_locked(os_typed_session *s, uint16_t slot)
{
  os_typed_wq_init(&s->_quiesce_waiters);
  s->active_ops = 0u;
  s->abort_seq = 0u;
  s->slot = slot;
  s->_state = OS_TYPED_SESS_CLOSED;
  s->_force_reset = false;
}

os_result os_typed_session_init(os_typed_session *s, uint16_t slot)
{
  if (s == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  spin_lock_init(&s->lock);
  s->generation = 0u;
  session_reset_fields_locked(s, slot);
  return OS_RESULT_OK;
}

void os_typed_session_reinit_locked(os_typed_session *s, uint16_t slot)
{
  if (s == NULL)
    {
      return;
    }

  DEBUGASSERT(s->_quiesce_waiters.head == NULL && s->active_ops == 0u);
  session_reset_fields_locked(s, slot);
}

void os_typed_session_destroy(os_typed_session *s)
{
  irqstate_t flags;

  if (s == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&s->lock);
  DEBUGASSERT(s->_quiesce_waiters.head == NULL && s->active_ops == 0u);
  s->_quiesce_waiters.head = NULL;
  s->active_ops = 0u;
  s->abort_seq = 0u;
  s->slot = 0u;
  s->generation = 0u;
  s->_state = OS_TYPED_SESS_CLOSED;
  s->_force_reset = true;
  spin_unlock_irqrestore(&s->lock, flags);
}

static os_result session_open_locked_impl(os_typed_session *s,
                                          uint32_t *out_handle_u32,
                                          uint8_t domain,
                                          bool immediate)
{
  uint16_t gen;

  if (out_handle_u32 != NULL)
    {
      *out_handle_u32 = 0u;
    }

  if (s == NULL || out_handle_u32 == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (s->slot == 0u)
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  if (s->_force_reset)
    {
      return os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u);
    }

  if (s->_state != OS_TYPED_SESS_CLOSED || s->active_ops > 0u)
    {
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  gen = os_handle_next_gen(s->generation);
  s->generation = gen;
  s->active_ops = 0u;
  s->abort_seq = 0u;
  s->_state = immediate ? OS_TYPED_SESS_OPEN : OS_TYPED_SESS_OPENING;
  *out_handle_u32 = os_handle_pack(s->slot, gen);
  return OS_RESULT_OK;
}

static os_result session_open_impl(os_typed_session *s,
                                   uint32_t *out_handle_u32,
                                   uint8_t domain,
                                   bool immediate)
{
  irqstate_t flags;
  os_result res;

  if (out_handle_u32 != NULL)
    {
      *out_handle_u32 = 0u;
    }

  if (s == NULL || out_handle_u32 == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  flags = spin_lock_irqsave(&s->lock);
  res = session_open_locked_impl(s, out_handle_u32, domain, immediate);
  spin_unlock_irqrestore(&s->lock, flags);
  return res;
}

os_result os_typed_session_begin_open(os_typed_session *s,
                                      uint32_t *out_handle_u32,
                                      uint8_t domain)
{
  return session_open_impl(s, out_handle_u32, domain, false);
}

os_result os_typed_session_open_immediate(os_typed_session *s,
                                          uint32_t *out_handle_u32,
                                          uint8_t domain)
{
  return session_open_impl(s, out_handle_u32, domain, true);
}

bool os_typed_session_commit_open(os_typed_session *s)
{
  irqstate_t flags;
  bool ok = false;

  if (s == NULL)
    {
      return false;
    }

  flags = spin_lock_irqsave(&s->lock);
  if (s->_state == OS_TYPED_SESS_OPENING && !s->_force_reset)
    {
      s->_state = OS_TYPED_SESS_OPEN;
      ok = true;
    }
  spin_unlock_irqrestore(&s->lock, flags);
  return ok;
}

void os_typed_session_abort_open(os_typed_session *s)
{
  os_typed_waiter *wake = NULL;
  irqstate_t flags;

  if (s == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&s->lock);
  if (s->_state == OS_TYPED_SESS_OPENING)
    {
      s->_state = OS_TYPED_SESS_CLOSED;
      if (s->active_ops == 0u)
        {
          wake = os_typed_wq_harvest_all_locked(&s->_quiesce_waiters,
                                                OS_TYPED_WAIT_WOKEN);
        }
    }
  spin_unlock_irqrestore(&s->lock, flags);

  os_typed_wq_post(wake);
}

void os_typed_session_mark_force_reset_locked(os_typed_session *s)
{
  if (s == NULL)
    {
      return;
    }

  s->_force_reset = true;
  s->abort_seq++;
}

static os_result session_acquire_op_locked(os_typed_session *s,
                                           uint16_t slot,
                                           uint16_t gen,
                                           uint8_t domain,
                                           uint32_t *out_abort_seq,
                                           bool cancel_on_close)
{
  if (s->slot != slot || s->generation != gen)
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  if (s->_state == OS_TYPED_SESS_CLOSED || s->_state == OS_TYPED_SESS_OPENING)
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  if (s->_state == OS_TYPED_SESS_CLOSING || s->_force_reset)
    {
      return os_typed_res(cancel_on_close ? OS_CANCELLED : OS_NOT_FOUND,
                          domain, 0u, 0u);
    }

  if (s->active_ops == UINT32_MAX)
    {
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  s->active_ops++;
  if (out_abort_seq != NULL)
    {
      *out_abort_seq = s->abort_seq;
    }
  return OS_RESULT_OK;
}

static os_result session_acquire_op_impl(os_typed_session *s,
                                         uint32_t handle_u32,
                                         uint8_t domain,
                                         bool allow_isr,
                                         uint32_t *out_abort_seq,
                                         bool cancel_on_close)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  irqstate_t flags;
  os_result res;

  if (out_abort_seq != NULL)
    {
      *out_abort_seq = 0u;
    }

  if (s == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (!allow_isr && up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (!os_handle_unpack(handle_u32, &slot, &gen))
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  flags = spin_lock_irqsave(&s->lock);
  res = session_acquire_op_locked(s, slot, gen, domain, out_abort_seq,
                                  cancel_on_close);
  spin_unlock_irqrestore(&s->lock, flags);
  return res;
}

os_result os_typed_session_acquire_op(os_typed_session *s,
                                      uint32_t handle_u32,
                                      uint8_t domain,
                                      bool allow_isr,
                                      uint32_t *out_abort_seq)
{
  return session_acquire_op_impl(s, handle_u32, domain, allow_isr,
                                 out_abort_seq, false);
}

os_result os_typed_session_acquire_op_cancel_on_close(
  os_typed_session *s,
  uint32_t handle_u32,
  uint8_t domain,
  bool allow_isr,
  uint32_t *out_abort_seq)
{
  return session_acquire_op_impl(s, handle_u32, domain, allow_isr,
                                 out_abort_seq, true);
}

bool os_typed_session_try_enter_op_locked(os_typed_session *s)
{
  if (s == NULL || s->_state != OS_TYPED_SESS_OPEN || s->_force_reset ||
      s->active_ops == UINT32_MAX)
    {
      return false;
    }

  s->active_ops++;
  return true;
}

os_typed_waiter *os_typed_session_leave_op_locked(os_typed_session *s)
{
  if (s == NULL || s->active_ops == 0u)
    {
      return NULL;
    }

  s->active_ops--;
  if (s->active_ops == 0u)
    {
      if (s->_state == OS_TYPED_SESS_OPENING ||
          s->_state == OS_TYPED_SESS_CLOSING)
        {
          os_typed_waiter *ready = NULL;
          os_typed_wq_harvest_tag_locked(&s->_quiesce_waiters, 0u, true,
                                         OS_TYPED_WAIT_WOKEN, &ready);
          return ready;
        }

      return os_typed_wq_harvest_all_locked(&s->_quiesce_waiters,
                                            OS_TYPED_WAIT_WOKEN);
    }

  return NULL;
}

bool os_typed_session_is_idle_locked(const os_typed_session *s)
{
  return s == NULL || s->active_ops == 0u;
}

void os_typed_session_release_op(os_typed_session *s)
{
  os_typed_waiter *wake;
  irqstate_t flags;

  if (s == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&s->lock);
  wake = os_typed_session_leave_op_locked(s);
  spin_unlock_irqrestore(&s->lock, flags);

  os_typed_wq_post(wake);
}

os_result os_typed_session_abort(os_typed_session *s,
                                 uint32_t handle_u32,
                                 uint8_t domain)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  irqstate_t flags;

  if (s == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (!os_handle_unpack(handle_u32, &slot, &gen))
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  flags = spin_lock_irqsave(&s->lock);
  if (s->slot != slot || s->generation != gen ||
      s->_state != OS_TYPED_SESS_OPEN || s->_force_reset)
    {
      spin_unlock_irqrestore(&s->lock, flags);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  s->abort_seq++;
  spin_unlock_irqrestore(&s->lock, flags);
  return OS_RESULT_OK;
}

os_result os_typed_session_begin_close_locked(os_typed_session *s,
                                              uint32_t handle_u32,
                                              uint8_t domain)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;

  if (s == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (!os_handle_unpack(handle_u32, &slot, &gen))
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  if (s->slot != slot || s->generation != gen ||
      s->_state != OS_TYPED_SESS_OPEN || s->_force_reset)
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  s->_state = OS_TYPED_SESS_CLOSING;
  s->abort_seq++;
  return OS_RESULT_OK;
}

os_result os_typed_session_begin_close(os_typed_session *s,
                                       uint32_t handle_u32,
                                       uint8_t domain)
{
  irqstate_t flags;
  os_result res;

  if (s == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  flags = spin_lock_irqsave(&s->lock);
  res = os_typed_session_begin_close_locked(s, handle_u32, domain);
  spin_unlock_irqrestore(&s->lock, flags);
  return res;
}

os_typed_waiter *os_typed_session_cancel_close_locked(os_typed_session *s)
{
  if (s == NULL || s->_state != OS_TYPED_SESS_CLOSING)
    {
      return NULL;
    }

  s->_state = OS_TYPED_SESS_OPEN;
  return (s->active_ops == 0u)
           ? os_typed_wq_harvest_all_locked(&s->_quiesce_waiters,
                                            OS_TYPED_WAIT_WOKEN)
           : NULL;
}

void os_typed_session_cancel_close(os_typed_session *s)
{
  os_typed_waiter *wake;
  irqstate_t flags;

  if (s == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&s->lock);
  wake = os_typed_session_cancel_close_locked(s);
  spin_unlock_irqrestore(&s->lock, flags);

  os_typed_wq_post(wake);
}

static os_result session_wait_quiesce_impl(os_typed_session *s,
                                           os_deadline deadline,
                                           uint8_t domain,
                                           bool keep_close_on_fail)
{
  os_typed_waiter *wake = NULL;
  irqstate_t flags;
  os_result res;

  if (s == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  flags = spin_lock_irqsave(&s->lock);
  res = os_typed_wq_wait_deadline_locked(&s->_quiesce_waiters, &s->lock,
                                         &flags, 0u, session_ops_busy_locked,
                                         0u, deadline, domain);
  if (res.code != OS_OK && !keep_close_on_fail)
    {
      wake = os_typed_session_cancel_close_locked(s);
    }
  spin_unlock_irqrestore(&s->lock, flags);

  os_typed_wq_post(wake);
  return res;
}

os_result os_typed_session_wait_quiesce(os_typed_session *s,
                                        os_deadline deadline,
                                        uint8_t domain)
{
  return session_wait_quiesce_impl(s, deadline, domain, false);
}

os_result os_typed_session_wait_quiesce_keep_close(os_typed_session *s,
                                                   os_deadline deadline,
                                                   uint8_t domain)
{
  return session_wait_quiesce_impl(s, deadline, domain, true);
}

void os_typed_session_wait_quiesce_force(os_typed_session *s)
{
  irqstate_t flags;

  if (s == NULL || up_interrupt_context())
    {
      return;
    }

  flags = spin_lock_irqsave(&s->lock);
  s->_force_reset = true;
  s->abort_seq++;

  for (; ; )
    {
      if (session_force_busy_locked(&s->_quiesce_waiters, 0u))
        {
          os_typed_wq_wait_force_locked(&s->_quiesce_waiters, &s->lock,
                                        &flags, 1u, session_force_busy_locked,
                                        0u);
          continue;
        }

      if (!os_typed_wq_empty_locked(&s->_quiesce_waiters))
        {
          os_typed_waiter *wake =
            os_typed_wq_harvest_all_locked(&s->_quiesce_waiters,
                                           OS_TYPED_WAIT_WOKEN);
          spin_unlock_irqrestore(&s->lock, flags);
          os_typed_wq_post(wake);
          flags = spin_lock_irqsave(&s->lock);
          continue;
        }

      break;
    }

  spin_unlock_irqrestore(&s->lock, flags);
}

void os_typed_session_finish_close(os_typed_session *s)
{
  os_typed_waiter *wake = NULL;
  irqstate_t flags;

  if (s == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&s->lock);
  if (s->_state == OS_TYPED_SESS_CLOSING)
    {
      s->_state = OS_TYPED_SESS_CLOSED;
      s->generation = os_handle_next_gen(s->generation);
      if (s->active_ops == 0u)
        {
          wake = os_typed_wq_harvest_all_locked(&s->_quiesce_waiters,
                                                OS_TYPED_WAIT_WOKEN);
        }
    }
  spin_unlock_irqrestore(&s->lock, flags);

  os_typed_wq_post(wake);
}

/* =========================================================================
 * Priority-Inheritance Timed Mutual-Exclusion Lock
 * =========================================================================
 */

os_result os_typed_pi_lock_init(os_typed_pi_lock *l)
{
  if (l == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  memset(l, 0, sizeof(*l));
  if (nxsem_init(&l->sem, 0, 1) != 0)
    {
      return os_core_res(OS_NO_MEMORY);
    }

#if defined(__NuttX__) && defined(CONFIG_PRIORITY_INHERITANCE)
  (void)nxsem_set_protocol(&l->sem, SEM_PRIO_INHERIT);
#endif
  return OS_RESULT_OK;
}

void os_typed_pi_lock_destroy(os_typed_pi_lock *l)
{
  if (l == NULL)
    {
      return;
    }

  (void)nxsem_destroy(&l->sem);
}

os_result os_typed_pi_lock_acquire(os_typed_pi_lock *l,
                                   os_deadline deadline,
                                   uint8_t domain)
{
  if (l == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (deadline.monotonic_ns == 0u)
    {
      int rc = nxsem_trywait(&l->sem);
      if (rc == 0)
        {
          return OS_RESULT_OK;
        }

      return os_typed_res(rc == -EAGAIN ? OS_BUSY : OS_IO_ERROR,
                          domain, 0u, 0u);
    }

  return os_typed_sem_wait_deadline(&l->sem, deadline, domain);
}

void os_typed_pi_lock_acquire_force(os_typed_pi_lock *l)
{
  if (l == NULL)
    {
      return;
    }

  os_typed_sem_drain_guaranteed_post(&l->sem);
}

void os_typed_pi_lock_release(os_typed_pi_lock *l)
{
  if (l == NULL)
    {
      return;
    }

  (void)nxsem_post(&l->sem);
}

/* =========================================================================
 * Registry + Session Combined Helpers (strict lock order: reg -> session)
 * =========================================================================
 */

os_result os_typed_reg_publish(os_typed_registry *reg,
                               os_typed_dev_sync *sync,
                               os_typed_reg_post_slot_fn post_slot_locked_fn,
                               uint8_t domain)
{
  irqstate_t rflags;
  irqstate_t sflags;
  os_result res;

  if (reg == NULL || sync == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  rflags = spin_lock_irqsave(&reg->lock);
  res = reg_check_insert_locked(reg, &sync->reg_node, domain);
  if (res.code != OS_OK)
    {
      spin_unlock_irqrestore(&reg->lock, rflags);
      return res;
    }

  sflags = spin_lock_irqsave(&sync->session.lock);
  if (os_typed_session_is_busy_for_reregister_locked(&sync->session))
    {
      spin_unlock_irqrestore(&sync->session.lock, sflags);
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  reg->next_slot = (uint16_t)(reg->next_slot + 1u);
  sync->reg_node.slot = reg->next_slot;
  sync->session.slot = sync->reg_node.slot;
  sync->session._force_reset = false;
  sync->reg_node.next = reg->head;
  reg->head = &sync->reg_node;
  if (post_slot_locked_fn != NULL)
    {
      post_slot_locked_fn(sync);
    }
  spin_unlock_irqrestore(&sync->session.lock, sflags);
  spin_unlock_irqrestore(&reg->lock, rflags);
  return OS_RESULT_OK;
}

static os_result reg_open_impl(os_typed_registry *reg,
                               os_typed_dev_sync *sync,
                               uint8_t domain,
                               uint32_t *out_handle_u32,
                               bool immediate)
{
  irqstate_t rflags;
  irqstate_t sflags;
  os_result res;

  if (out_handle_u32 != NULL)
    {
      *out_handle_u32 = 0u;
    }

  if (reg == NULL || sync == NULL || out_handle_u32 == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  rflags = spin_lock_irqsave(&reg->lock);
  if (reg->resetting)
    {
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u);
    }

  if (sync->reg_node.slot == 0u ||
      os_typed_reg_find_locked(reg, sync->reg_node.slot) != &sync->reg_node)
    {
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  sflags = spin_lock_irqsave(&sync->session.lock);
  res = session_open_locked_impl(&sync->session, out_handle_u32, domain,
                                 immediate);
  spin_unlock_irqrestore(&sync->session.lock, sflags);
  spin_unlock_irqrestore(&reg->lock, rflags);
  return res;
}

os_result os_typed_reg_begin_open(os_typed_registry *reg,
                                  os_typed_dev_sync *sync,
                                  uint8_t domain,
                                  uint32_t *out_handle_u32)
{
  return reg_open_impl(reg, sync, domain, out_handle_u32, false);
}

os_result os_typed_reg_open_immediate(os_typed_registry *reg,
                                      os_typed_dev_sync *sync,
                                      uint8_t domain,
                                      uint32_t *out_handle_u32)
{
  return reg_open_impl(reg, sync, domain, out_handle_u32, true);
}

os_result os_typed_reg_begin_close(os_typed_registry *reg,
                                   uint32_t handle_u32,
                                   uint8_t domain,
                                   os_typed_close_guard_fn guard_locked_fn,
                                   os_typed_dev_sync **out_sync)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_typed_reg_node *node;
  os_typed_dev_sync *sync;
  irqstate_t rflags;
  irqstate_t sflags;

  if (out_sync != NULL)
    {
      *out_sync = NULL;
    }

  if (reg == NULL || out_sync == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (!os_handle_unpack(handle_u32, &slot, &gen))
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  rflags = spin_lock_irqsave(&reg->lock);
  node = os_typed_reg_find_locked(reg, slot);
  if (node == NULL)
    {
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  sync = OS_CONTAINER_OF(node, os_typed_dev_sync, reg_node);
  sflags = spin_lock_irqsave(&sync->session.lock);
  if (sync->session.slot != slot || sync->session.generation != gen ||
      sync->session._state != OS_TYPED_SESS_OPEN || sync->session._force_reset)
    {
      spin_unlock_irqrestore(&sync->session.lock, sflags);
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  if (guard_locked_fn != NULL)
    {
      os_result gres = os_typed_norm_res(guard_locked_fn(sync), domain);
      if (gres.code != OS_OK)
        {
          spin_unlock_irqrestore(&sync->session.lock, sflags);
          spin_unlock_irqrestore(&reg->lock, rflags);
          return gres;
        }
    }

  sync->session._state = OS_TYPED_SESS_CLOSING;
  sync->session.abort_seq++;
  *out_sync = sync;
  spin_unlock_irqrestore(&sync->session.lock, sflags);
  spin_unlock_irqrestore(&reg->lock, rflags);
  return OS_RESULT_OK;
}

os_result os_typed_reg_acquire_op(os_typed_registry *reg,
                                  uint32_t handle_u32,
                                  uint8_t domain,
                                  bool allow_isr,
                                  bool cancel_on_close,
                                  uint32_t *out_abort_seq,
                                  os_typed_dev_sync **out_sync)
{
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  os_typed_reg_node *node;
  os_typed_dev_sync *sync;
  irqstate_t rflags;
  irqstate_t sflags;
  os_result res;

  if (out_abort_seq != NULL)
    {
      *out_abort_seq = 0u;
    }

  if (out_sync != NULL)
    {
      *out_sync = NULL;
    }

  if (reg == NULL || out_sync == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (!allow_isr && up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (!os_handle_unpack(handle_u32, &slot, &gen))
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  rflags = spin_lock_irqsave(&reg->lock);
  node = os_typed_reg_find_locked(reg, slot);
  if (node == NULL)
    {
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  sync = OS_CONTAINER_OF(node, os_typed_dev_sync, reg_node);
  sflags = spin_lock_irqsave(&sync->session.lock);
  res = session_acquire_op_locked(&sync->session, slot, gen, domain,
                                  out_abort_seq, cancel_on_close);
  if (res.code == OS_OK)
    {
      *out_sync = sync;
    }
  spin_unlock_irqrestore(&sync->session.lock, sflags);
  spin_unlock_irqrestore(&reg->lock, rflags);
  return res;
}

void os_typed_reg_reset_two_pass(
  os_typed_registry *reg,
  os_typed_reset_pass1_locked_fn pass1_locked_fn,
  os_typed_reset_pass1_drain_fn pass1_drain_fn,
  os_typed_reset_pass2_fn pass2_fn)
{
  os_typed_reg_node *head;
  os_typed_reg_node *cur;
  os_typed_waiter *ready = NULL;
  os_typed_waiter **ready_tail = &ready;
  os_typed_waiter *reset_ready;
  irqstate_t rflags;

  if (reg == NULL || os_typed_in_bad_thread_context())
    {
      return;
    }

  /* Pass 1a: serialize resets, latch resetting=true across Pass 1 + Pass 2 */
  rflags = spin_lock_irqsave(&reg->lock);
  if (reg->resetting)
    {
      os_typed_wq_wait_force_locked(&reg->reset_waiters, &reg->lock, &rflags,
                                    0u, os_typed_reg_is_resetting_locked, 0u);
    }

  reg->resetting = true;
  head = reg->head;
  for (cur = head; cur != NULL; cur = cur->next)
    {
      os_typed_dev_sync *sync = OS_CONTAINER_OF(cur, os_typed_dev_sync,
                                                reg_node);
      irqstate_t sflags = spin_lock_irqsave(&sync->session.lock);
      os_typed_session_mark_force_reset_locked(&sync->session);
      if (pass1_locked_fn != NULL)
        {
          os_typed_wq_splice(&ready_tail, pass1_locked_fn(sync));
        }
      spin_unlock_irqrestore(&sync->session.lock, sflags);
    }
  spin_unlock_irqrestore(&reg->lock, rflags);

  os_typed_wq_post(ready);

  /* Pass 1b: reg->head stays visible for concurrent teardown listener drain */
  if (pass1_drain_fn != NULL)
    {
      for (cur = head; cur != NULL; cur = cur->next)
        {
          pass1_drain_fn(OS_CONTAINER_OF(cur, os_typed_dev_sync, reg_node));
        }
    }

  /* Pass 2: unlink registry list while keeping reg->resetting = true */
  rflags = spin_lock_irqsave(&reg->lock);
  head = reg->head;
  reg->head = NULL;
  reg->next_slot = 0u;
  spin_unlock_irqrestore(&reg->lock, rflags);

  while (head != NULL)
    {
      os_typed_reg_node *next = head->next;
      head->next = NULL;
      head->slot = 0u;
      if (pass2_fn != NULL)
        {
          pass2_fn(OS_CONTAINER_OF(head, os_typed_dev_sync, reg_node));
        }
      head = next;
    }

  /* Release resetting barrier and wake any queued concurrent resets */
  rflags = spin_lock_irqsave(&reg->lock);
  reg->resetting = false;
  reset_ready = os_typed_wq_harvest_all_locked(&reg->reset_waiters,
                                               OS_TYPED_WAIT_WOKEN);
  spin_unlock_irqrestore(&reg->lock, rflags);

  os_typed_wq_post(reset_ready);
}

/* =========================================================================
 * Context, Allocator, Memory Window Validation & Misc Utilities
 * =========================================================================
 */

bool os_typed_irqs_disabled(void)
{
#ifdef __NuttX__
#  if defined(CONFIG_IRQCOUNT)
  FAR const struct tcb_s *rtcb = nxsched_self();
  if (rtcb != NULL && rtcb->irqcount > 0)
    {
      return true;
    }
#  endif

  {
    irqstate_t prev = up_irq_save();
    irqstate_t disabled = up_irq_save();
    up_irq_restore(prev);
    if (prev == disabled)
      {
        return true;
      }
  }
#endif

  return false;
}

void *os_typed_malloc(size_t size)
{
#ifdef __NuttX__
  return kmm_malloc(size);
#else
  return malloc(size);
#endif
}

void *os_typed_zalloc(size_t size)
{
#ifdef __NuttX__
  return kmm_zalloc(size);
#else
  return calloc(1u, size);
#endif
}

void os_typed_free(void *ptr)
{
#ifdef __NuttX__
  kmm_free(ptr);
#else
  free(ptr);
#endif
}

uint32_t os_typed_dma_align_bytes(void)
{
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
  uint32_t line = os_dma_cache_line_bytes();
  return line > 4u ? line : 4u;
#else
  return 4u;
#endif
}

os_result os_typed_validate_cpu_span_in_windows(
  const os_memory_window *windows,
  uint32_t window_count,
  uintptr_t addr,
  size_t len,
  uint8_t req_access)
{
  uintptr_t cur = addr;
  size_t rem = len;

  if (len == 0u)
    {
      return OS_RESULT_OK;
    }

  if (req_access == 0u || (req_access & ~OS_TYPED_VALID_ACCESS_MASK) != 0u ||
      addr == 0u || addr > UINTPTR_MAX - (len - 1u))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_MEMORY, 0u, 0u);
    }

  if (windows == NULL || window_count == 0u)
    {
      return OS_RESULT_OK;
    }

  while (rem > 0u)
    {
      size_t best_step = 0u;
      bool saw_denied = false;
      uint32_t i;

      for (i = 0u; i < window_count; i++)
        {
          const os_memory_window *w = &windows[i];
          size_t avail;

          if (w->size == 0u || w->cpu_base > UINTPTR_MAX - (w->size - 1u))
            {
              continue;
            }
          if (cur < w->cpu_base || (cur - w->cpu_base) >= w->size)
            {
              continue;
            }
          if ((w->access & req_access) != req_access)
            {
              saw_denied = true;
              continue;
            }

          avail = w->size - (size_t)(cur - w->cpu_base);
          if (avail > rem)
            {
              avail = rem;
            }
          if (avail > best_step)
            {
              best_step = avail;
            }
        }

      if (best_step == 0u)
        {
          return os_typed_res(saw_denied ? OS_PERMISSION_DENIED
                                         : OS_DMA_UNREACHABLE,
                              OS_DOMAIN_MEMORY, 0u, 0u);
        }

      rem -= best_step;
      if (rem == 0u)
        {
          break;
        }
      cur += best_step;
    }

  return OS_RESULT_OK;
}

#if defined(__NuttX__) && !defined(CONFIG_OS_DMA)
os_result os_dma_check_cpu_access(uintptr_t addr,
                                  size_t len,
                                  uint8_t req_access)
{
  const os_memory_window *windows = NULL;
  uint32_t window_count = 0u;
  uintptr_t last;
  uint32_t i;

  if (len == 0u || req_access == 0u)
    {
      return OS_RESULT_OK;
    }

  if ((req_access & ~OS_TYPED_VALID_ACCESS_MASK) != 0u)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_MEMORY, 0u, 0u);
    }

  if (addr > UINTPTR_MAX - (len - 1u))
    {
      return os_typed_res(OS_PERMISSION_DENIED, OS_DOMAIN_MEMORY, 0u, 0u);
    }

  windows = os_platform_memory_windows(&window_count);
  if (windows == NULL || window_count == 0u)
    {
      return OS_RESULT_OK;
    }

  last = addr + (len - 1u);
  for (i = 0u; i < window_count; i++)
    {
      const os_memory_window *w = &windows[i];
      uintptr_t w_last;

      if (w->size == 0u || w->cpu_base > UINTPTR_MAX - (w->size - 1u))
        {
          continue;
        }
      w_last = w->cpu_base + (w->size - 1u);
      if (addr <= w_last && w->cpu_base <= last &&
          (w->access & req_access) != req_access)
        {
          return os_typed_res(OS_PERMISSION_DENIED, OS_DOMAIN_MEMORY, 0u, 0u);
        }
    }

  return OS_RESULT_OK;
}

os_result os_dma_validate_cpu_span_access(uintptr_t addr,
                                          size_t len,
                                          uint8_t req_access)
{
  const os_memory_window *plat_windows = NULL;
  uint32_t plat_count = 0u;

  if (len == 0u)
    {
      return OS_RESULT_OK;
    }

  if (req_access == 0u || (req_access & ~OS_TYPED_VALID_ACCESS_MASK) != 0u ||
      addr == 0u || addr > UINTPTR_MAX - (len - 1u))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_MEMORY, 0u, 0u);
    }

  plat_windows = os_platform_memory_windows(&plat_count);
  if (plat_windows == NULL || plat_count == 0u)
    {
      return OS_RESULT_OK;
    }

  return os_typed_validate_cpu_span_in_windows(plat_windows, plat_count,
                                               addr, len, req_access);
}
#endif

bool os_typed_ascii_ieq(const char *a, const char *b)
{
  if (a == NULL || b == NULL)
    {
      return false;
    }

  while (*a != '\0' && *b != '\0')
    {
      unsigned char ca = (unsigned char)*a++;
      unsigned char cb = (unsigned char)*b++;
      if (ca >= (unsigned char)'A' && ca <= (unsigned char)'Z')
        {
          ca = (unsigned char)(ca + ('a' - 'A'));
        }
      if (cb >= (unsigned char)'A' && cb <= (unsigned char)'Z')
        {
          cb = (unsigned char)(cb + ('a' - 'A'));
        }
      if (ca != cb)
        {
          return false;
        }
    }

  return (*a == '\0' && *b == '\0');
}

uint32_t os_typed_crc32_ieee_update(uint32_t crc,
                                    const uint8_t *data,
                                    size_t len)
{
  size_t i;

  if (data == NULL)
    {
      return crc;
    }

  for (i = 0u; i < len; i++)
    {
      uint32_t b = (uint32_t)data[i];
      int bit;

      crc ^= b;
      for (bit = 0; bit < 8; bit++)
        {
          if ((crc & 1u) != 0u)
            {
              crc = (crc >> 1) ^ UINT32_C(0xEDB88320);
            }
          else
            {
              crc >>= 1;
            }
        }
    }

  return crc;
}

uint32_t os_typed_crc32_ieee(const uint8_t *data, size_t len)
{
  return os_typed_crc32_ieee_update(UINT32_C(0xFFFFFFFF), data, len) ^
         UINT32_C(0xFFFFFFFF);
}
