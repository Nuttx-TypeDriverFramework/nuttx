#include <nuttx/config.h>

#include <drivers/typed/core/internal.h>
#include <drivers/typed/core/thread_internal.h>

#include <errno.h>
#include <nuttx/sched.h>
#include <string.h>
#include <time.h>

#ifdef __NuttX__
#  include <limits.h>
#  include <nuttx/clock.h>
#  include <nuttx/kmalloc.h>
#  include <nuttx/kthread.h>
#  ifdef CONFIG_ENABLE_ALL_SIGNALS
#    include <nuttx/signal.h>
#    include <signal.h>
#  endif
#  include <sched.h>
#  include <stdio.h>
#  include <stdlib.h>
#else
#  include <stdlib.h>
#  ifdef _WIN32
#    include <malloc.h>
#  endif
#endif

#ifndef CLOCK_MONOTONIC
#  define CLOCK_MONOTONIC 1
#endif

#ifndef ETIMEDOUT
#  define ETIMEDOUT 138
#endif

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
  if (us == 0u || os_typed_in_bad_thread_context())
    {
      return;
    }

  nxsched_usleep((useconds_t)us);
}

typedef struct typed_nx_thread_state
{
  sem_t                 exit_sem;
  os_typed_thread_task *task;
  uint8_t               exited;
} typed_nx_thread_state;

_Static_assert(sizeof(typed_nx_thread_state) <=
                 sizeof(((os_typed_thread *)0)->opaque) &&
               _Alignof(typed_nx_thread_state) <=
                 _Alignof(((os_typed_thread *)0)->opaque),
               "os_typed_thread.opaque too small for NuttX thread state");

bool os_typed_thread_priority_valid(int priority)
{
  return priority >= SCHED_PRIORITY_MIN && priority <= SCHED_PRIORITY_MAX;
}

static int typed_kthread_trampoline(int argc, FAR char *argv[])
{
  char *end = NULL;
  unsigned long long raw;
  os_typed_thread *th;
  typed_nx_thread_state *st;
  os_typed_thread_task *task;

  if (argc < 2 || argv == NULL || argv[1] == NULL)
    {
      return -EINVAL;
    }

  raw = strtoull(argv[1], &end, 16);
  if (end == argv[1] || *end != '\0' || raw == 0ULL)
    {
      return -EINVAL;
    }

  th = (os_typed_thread *)(uintptr_t)raw;
  st = (typed_nx_thread_state *)(uintptr_t)th->opaque;
#ifdef CONFIG_ENABLE_ALL_SIGNALS
  {
    sigset_t set;
    sigfillset(&set);
    (void)nxsig_procmask(SIG_SETMASK, &set, NULL);
  }
#endif
  task = st->task;
  if (task != NULL && task->run != NULL)
    {
      task->run(task);
    }

  /* Lock scheduler across exit_sem post + release fence so neither a local
   * higher-priority joiner nor a peer-CPU lockless sem_wait fastpath can
   * destroy exit_sem before nxsem_post completes.
   */
  sched_lock();
  (void)nxsem_post(&st->exit_sem);
  __atomic_store_n(&st->exited, 1u, __ATOMIC_RELEASE);
  sched_unlock();
  return 0;
}

bool os_typed_thread_spawn(os_typed_thread *th,
                           const char *name,
                           int priority,
                           uint32_t stack_bytes,
                           os_typed_thread_task *task)
{
  typed_nx_thread_state *st;
  char ptr_buf[24];
  FAR char *argv[2];
  int pid;

  if (th == NULL || name == NULL || name[0] == '\0' ||
      task == NULL || task->run == NULL ||
      os_typed_in_bad_thread_context())
    {
      return false;
    }

  if (!os_typed_thread_priority_valid(priority) ||
      stack_bytes == 0u || stack_bytes > (uint32_t)INT_MAX)
    {
      return false;
    }

  memset(th, 0, sizeof(*th));
  st = (typed_nx_thread_state *)(uintptr_t)th->opaque;
  if (nxsem_init(&st->exit_sem, 0, 0) < 0)
    {
      return false;
    }

  (void)nxsem_set_protocol(&st->exit_sem, SEM_PRIO_NONE);
  st->task = task;
  st->exited = 0u;
  snprintf(ptr_buf, sizeof(ptr_buf), "%llx",
           (unsigned long long)(uintptr_t)th);
  argv[0] = ptr_buf;
  argv[1] = NULL;
  pid = kthread_create(name, priority, (int)stack_bytes,
                       typed_kthread_trampoline, argv);
  if (pid < 0)
    {
      (void)nxsem_destroy(&st->exit_sem);
      memset(th, 0, sizeof(*th));
      return false;
    }

  th->active = true;
  return true;
}

void os_typed_thread_join(os_typed_thread *th)
{
  typed_nx_thread_state *st;

  if (th == NULL || !th->active || os_typed_in_bad_thread_context())
    {
      return;
    }

  st = (typed_nx_thread_state *)(uintptr_t)th->opaque;
  os_typed_sem_drain_guaranteed_post(&st->exit_sem);
  while (__atomic_load_n(&st->exited, __ATOMIC_ACQUIRE) == 0u)
    {
      os_typed_cpu_relax();
    }
  (void)nxsem_destroy(&st->exit_sem);
  memset(th, 0, sizeof(*th));
}

uintptr_t os_typed_thread_self(void)
{
  return (uintptr_t)nxsched_gettid();
}
#endif

os_result os_typed_sem_wait_deadline(sem_t *sem,
                                     os_deadline deadline,
                                     uint8_t domain)
{
  int rc;

  if (sem == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (os_typed_in_bad_thread_context())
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
  if (m == NULL || os_typed_in_bad_thread_context())
    {
      return;
    }

  while (nxmutex_lock(m) != 0)
    {
      os_typed_force_wait_backoff();
    }
}

void os_typed_sem_drain_guaranteed_post(sem_t *sem)
{
  if (sem == NULL || os_typed_in_bad_thread_context())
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
  if (w == NULL || os_typed_in_bad_thread_context())
    {
      return false;
    }

  w->next = NULL;
  w->tag = tag;
  w->outcome = (uint8_t)OS_TYPED_WAIT_NONE;
  w->linked = false;
  w->post_done = 0u;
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

  if (os_typed_waiter_is_harvested(w))
    {
      os_typed_waiter_wait_post_done(w);
    }

  (void)nxsem_destroy(&w->sem);
  w->next = NULL;
  w->tag = 0u;
  w->outcome = (uint8_t)OS_TYPED_WAIT_NONE;
  w->linked = false;
  w->post_done = 0u;
}

void os_typed_wq_push_head_locked(os_typed_wait_queue *q, os_typed_waiter *w)
{
  if (q == NULL || w == NULL)
    {
      return;
    }

  w->outcome = (uint8_t)OS_TYPED_WAIT_NONE;
  w->linked = true;
  w->post_done = 0u;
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
      os_typed_waiter *cur = ready;
      ready = cur->next;
      cur->next = NULL;
      sched_lock();
      (void)nxsem_post(&cur->sem);
      __atomic_store_n(&cur->post_done, 1u, __ATOMIC_RELEASE);
      sched_unlock();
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

static bool session_is_busy_for_reregister_locked(const os_typed_session *s)
{
  return s != NULL &&
         (s->_state != OS_TYPED_SESS_CLOSED ||
          s->active_ops > 0u ||
          (s->_force_reset && s->slot != 0u) ||
          !os_typed_wq_empty_locked(&s->_quiesce_waiters));
}

static void session_reinit_locked(os_typed_session *s, uint16_t slot)
{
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
  s->_state = OS_TYPED_SESS_CLOSED;
  s->_force_reset = true;
  spin_unlock_irqrestore(&s->lock, flags);
}

static os_result session_open_locked_impl(os_typed_registry *reg,
                                          os_typed_session *s,
                                          uint32_t *out_handle_u32,
                                          uint8_t domain,
                                          bool immediate)
{
  uint16_t gen;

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

  gen = os_handle_next_gen(reg->last_gen);
  reg->last_gen = gen;
  s->generation = gen;
  s->active_ops = 0u;
  s->abort_seq = 0u;
  s->_state = immediate ? OS_TYPED_SESS_OPEN : OS_TYPED_SESS_OPENING;
  *out_handle_u32 = os_handle_pack(s->slot, gen);
  return OS_RESULT_OK;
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

os_result os_typed_session_acquire_op(os_typed_session *s,
                                      uint32_t handle_u32,
                                      uint8_t domain,
                                      bool allow_isr,
                                      uint32_t *out_abort_seq)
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

  if (!allow_isr && os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (!os_handle_unpack(handle_u32, &slot, &gen))
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  flags = spin_lock_irqsave(&s->lock);
  res = session_acquire_op_locked(s, slot, gen, domain, out_abort_seq, false);
  spin_unlock_irqrestore(&s->lock, flags);
  return res;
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

os_result os_typed_session_abort(os_typed_session *sess,
                                 uint32_t handle_u32,
                                 uint8_t domain,
                                 os_typed_session_abort_hook_fn hook_locked,
                                 os_typed_cb_ctx *hook_ctx)
{
  os_typed_waiter *wake = NULL;
  uint16_t slot = 0u;
  uint16_t gen = 0u;
  irqstate_t flags;

  if (sess == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (!os_handle_unpack(handle_u32, &slot, &gen))
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  flags = spin_lock_irqsave(&sess->lock);
  if (sess->slot != slot || sess->generation != gen ||
      sess->_state != OS_TYPED_SESS_OPEN || sess->_force_reset)
    {
      spin_unlock_irqrestore(&sess->lock, flags);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  sess->abort_seq++;
  if (hook_locked != NULL)
    {
      wake = hook_locked(sess, hook_ctx);
    }
  spin_unlock_irqrestore(&sess->lock, flags);

  os_typed_wq_post(wake);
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

  if (os_typed_in_bad_thread_context())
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

  if (os_typed_in_bad_thread_context())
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

  if (s == NULL || os_typed_in_bad_thread_context())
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

  if (os_typed_in_bad_thread_context())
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

static void reg_abort_initing(os_typed_registry *reg, os_typed_dev_sync *sync)
{
  irqstate_t rflags = spin_lock_irqsave(&reg->lock);
  os_typed_waiter *wake;

  __atomic_store_n(&sync->slot_state, (uint8_t)OS_TYPED_SLOT_EMPTY,
                   __ATOMIC_RELEASE);
  wake = os_typed_drain_leave_locked(&reg->initing_ref);
  spin_unlock_irqrestore(&reg->lock, rflags);
  os_typed_drain_post(wake);
}

os_result os_typed_reg_register_or_update(os_typed_registry *reg,
                                          os_typed_dev_sync *sync,
                                          uint8_t domain,
                                          const os_typed_reg_ops *ops,
                                          os_typed_cb_ctx *ctx)
{
  irqstate_t rflags;
  irqstate_t sflags;
  os_typed_waiter *wake;
  os_result res;
  uint8_t state;
  uint16_t new_slot;

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (reg == NULL || sync == NULL || ops == NULL || ops->apply_locked == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  rflags = spin_lock_irqsave(&reg->lock);
  if (reg->resetting)
    {
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u);
    }

  state = __atomic_load_n(&sync->slot_state, __ATOMIC_RELAXED);
  if (state == (uint8_t)OS_TYPED_SLOT_INITING)
    {
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  if (state == (uint8_t)OS_TYPED_SLOT_READY)
    {
      sflags = spin_lock_irqsave(&sync->session.lock);
      if (os_typed_sync_is_quarantined(sync) ||
          session_is_busy_for_reregister_locked(&sync->session) ||
          (ops->is_busy_locked != NULL && ops->is_busy_locked(sync, ctx)))
        {
          spin_unlock_irqrestore(&sync->session.lock, sflags);
          spin_unlock_irqrestore(&reg->lock, rflags);
          return os_typed_res(OS_BUSY, domain, 0u, 0u);
        }

      res = os_typed_norm_res(ops->apply_locked(sync, ctx, true), domain);
      if (res.code == OS_OK)
        {
          session_reinit_locked(&sync->session, sync->reg_node.slot);
        }
      spin_unlock_irqrestore(&sync->session.lock, sflags);
      spin_unlock_irqrestore(&reg->lock, rflags);
      return res;
    }

  if (os_typed_sync_is_quarantined(sync))
    {
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  if (reg->next_slot == UINT16_MAX)
    {
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_NO_MEMORY, domain, 0u, 0u);
    }

  if (!sync->lock_ready)
    {
      spin_lock_init(&sync->session.lock);
      sync->lock_ready = true;
    }

  sflags = spin_lock_irqsave(&sync->session.lock);
  if (session_is_busy_for_reregister_locked(&sync->session))
    {
      spin_unlock_irqrestore(&sync->session.lock, sflags);
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  session_reinit_locked(&sync->session, 0u);
  sync->session._force_reset = true;
  spin_unlock_irqrestore(&sync->session.lock, sflags);

  if (!os_typed_drain_try_enter_locked(&reg->initing_ref))
    {
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  __atomic_store_n(&sync->slot_state, (uint8_t)OS_TYPED_SLOT_INITING,
                   __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&reg->lock, rflags);

  if (ops->init_inplace != NULL)
    {
      res = os_typed_norm_res(ops->init_inplace(sync, ctx), domain);
      if (res.code != OS_OK)
        {
          if (res.domain == OS_DOMAIN_CORE && domain != 0u)
            {
              res.domain = domain;
            }

          reg_abort_initing(reg, sync);
          return res;
        }
    }

  rflags = spin_lock_irqsave(&reg->lock);
  sflags = spin_lock_irqsave(&sync->session.lock);
  if (reg->resetting)
    {
      res = os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u);
    }
  else if (os_typed_sync_is_quarantined(sync))
    {
      res = os_typed_res(OS_BUSY, domain, 0u, 0u);
    }
  else if (reg->next_slot == UINT16_MAX)
    {
      res = os_typed_res(OS_NO_MEMORY, domain, 0u, 0u);
    }
  else
    {
      res = os_typed_norm_res(ops->apply_locked(sync, ctx, false), domain);
    }

  if (res.code != OS_OK)
    {
      spin_unlock_irqrestore(&sync->session.lock, sflags);
      spin_unlock_irqrestore(&reg->lock, rflags);
      if (ops->destroy_inplace != NULL)
        {
          ops->destroy_inplace(sync, ctx);
        }
      reg_abort_initing(reg, sync);
      return res;
    }

  new_slot = (uint16_t)(reg->next_slot + 1u);
  reg->next_slot = new_slot;
  sync->reg_node.slot = new_slot;
  sync->reg_node.next = reg->head;
  reg->head = &sync->reg_node;
  session_reinit_locked(&sync->session, new_slot);
  __atomic_store_n(&sync->slot_state, (uint8_t)OS_TYPED_SLOT_READY,
                   __ATOMIC_RELEASE);
  wake = os_typed_drain_leave_locked(&reg->initing_ref);
  spin_unlock_irqrestore(&sync->session.lock, sflags);
  spin_unlock_irqrestore(&reg->lock, rflags);
  os_typed_drain_post(wake);
  return OS_RESULT_OK;
}

bool os_typed_reg_lookup_and_lock(os_typed_registry *reg,
                                  uint32_t handle_u32,
                                  uint16_t *out_slot,
                                  uint16_t *out_gen,
                                  os_typed_dev_sync **out_sync,
                                  irqstate_t *out_rflags,
                                  irqstate_t *out_sflags)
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

  if (reg == NULL || out_sync == NULL || out_rflags == NULL ||
      out_sflags == NULL || !os_handle_unpack(handle_u32, &slot, &gen))
    {
      return false;
    }

  rflags = spin_lock_irqsave(&reg->lock);
  node = os_typed_reg_find_locked(reg, slot);
  if (node == NULL)
    {
      spin_unlock_irqrestore(&reg->lock, rflags);
      return false;
    }

  sync = OS_CONTAINER_OF(node, os_typed_dev_sync, reg_node);
  sflags = spin_lock_irqsave(&sync->session.lock);
  if (out_slot != NULL)
    {
      *out_slot = slot;
    }
  if (out_gen != NULL)
    {
      *out_gen = gen;
    }
  *out_sync = sync;
  *out_rflags = rflags;
  *out_sflags = sflags;
  return true;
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

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  rflags = spin_lock_irqsave(&reg->lock);
  if (reg->resetting)
    {
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u);
    }

  if (__atomic_load_n(&sync->slot_state, __ATOMIC_RELAXED) !=
        (uint8_t)OS_TYPED_SLOT_READY ||
      sync->reg_node.slot == 0u ||
      os_typed_reg_find_locked(reg, sync->reg_node.slot) != &sync->reg_node)
    {
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  sflags = spin_lock_irqsave(&sync->session.lock);
  if (os_typed_sync_is_quarantined(sync))
    {
      res = os_typed_res(OS_BUSY, domain, 0u, 0u);
    }
  else
    {
      res = session_open_locked_impl(reg, &sync->session, out_handle_u32,
                                     domain, immediate);
    }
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
  os_typed_dev_sync *sync = NULL;
  irqstate_t rflags = 0u;
  irqstate_t sflags = 0u;
  os_result res;

  if (out_sync != NULL)
    {
      *out_sync = NULL;
    }

  if (reg == NULL || out_sync == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (!os_typed_reg_lookup_and_lock(reg, handle_u32, &slot, &gen, &sync,
                                    &rflags, &sflags))
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  if (sync->session.slot != slot || sync->session.generation != gen ||
      !os_typed_session_accepts_user_io_locked(&sync->session))
    {
      spin_unlock_irqrestore(&sync->session.lock, sflags);
      spin_unlock_irqrestore(&reg->lock, rflags);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  if (guard_locked_fn != NULL)
    {
      res = os_typed_norm_res(guard_locked_fn(sync), domain);
      if (res.code != OS_OK)
        {
          spin_unlock_irqrestore(&sync->session.lock, sflags);
          spin_unlock_irqrestore(&reg->lock, rflags);
          return res;
        }
    }

  res = os_typed_session_begin_close_locked(&sync->session, handle_u32,
                                            domain);
  if (res.code == OS_OK)
    {
      *out_sync = sync;
    }
  spin_unlock_irqrestore(&sync->session.lock, sflags);
  spin_unlock_irqrestore(&reg->lock, rflags);
  return res;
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
  os_typed_dev_sync *sync = NULL;
  irqstate_t rflags = 0u;
  irqstate_t sflags = 0u;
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

  if (!allow_isr && os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (!os_typed_reg_lookup_and_lock(reg, handle_u32, &slot, &gen, &sync,
                                    &rflags, &sflags))
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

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

os_result os_typed_reg_enter_ctrl_op(os_typed_registry *reg,
                                     uint32_t handle_u32,
                                     uint8_t domain,
                                     os_typed_ctrl_lock_fn get_lock,
                                     os_deadline deadline,
                                     uint32_t *out_abort_seq,
                                     os_typed_dev_sync **out_sync)
{
  os_typed_dev_sync *sync = NULL;
  os_typed_pi_lock *lock;
  uint32_t seq = 0u;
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

  if (reg == NULL || get_lock == NULL || out_sync == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  res = os_typed_reg_acquire_op(reg, handle_u32, domain, false, false,
                                &seq, &sync);
  if (res.code != OS_OK)
    {
      return res;
    }

  lock = get_lock(sync);
  if (lock == NULL)
    {
      os_typed_session_release_op(&sync->session);
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  res = os_typed_pi_lock_acquire(lock, deadline, domain);
  if (res.code != OS_OK)
    {
      sflags = spin_lock_irqsave(&sync->session.lock);
      if (out_abort_seq != NULL &&
          os_typed_session_is_aborted_locked(&sync->session, seq))
        {
          res = os_typed_res(OS_CANCELLED, domain, 0u, 0u);
        }
      spin_unlock_irqrestore(&sync->session.lock, sflags);
      os_typed_session_release_op(&sync->session);
      return res;
    }

  sflags = spin_lock_irqsave(&sync->session.lock);
  if (out_abort_seq != NULL)
    {
      if (os_typed_session_is_aborted_locked(&sync->session, seq))
        {
          spin_unlock_irqrestore(&sync->session.lock, sflags);
          os_typed_pi_lock_release(lock);
          os_typed_session_release_op(&sync->session);
          return os_typed_res(OS_CANCELLED, domain, 0u, 0u);
        }
      *out_abort_seq = seq;
    }
  else if (!os_typed_session_accepts_user_io_locked(&sync->session))
    {
      spin_unlock_irqrestore(&sync->session.lock, sflags);
      os_typed_pi_lock_release(lock);
      os_typed_session_release_op(&sync->session);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }
  spin_unlock_irqrestore(&sync->session.lock, sflags);

  *out_sync = sync;
  return OS_RESULT_OK;
}

void os_typed_reg_reset_two_pass(
  os_typed_registry *reg,
  os_typed_reset_pass1_locked_fn pass1_locked_fn,
  os_typed_reset_pass1_drain_fn pass1_drain_fn,
  os_typed_reset_pass2_fn pass2_fn,
  os_typed_reset_post_fn post_pass2_unlocked)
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

  /* Pass 1a: serialize resets, drain INITING threads before reading head */
  rflags = spin_lock_irqsave(&reg->lock);
  while (reg->resetting)
    {
      os_typed_wq_wait_force_locked(&reg->reset_waiters, &reg->lock, &rflags,
                                    0u, os_typed_reg_is_resetting_locked, 0u);
    }

  reg->resetting = true;
  os_typed_drain_wait_locked(&reg->initing_ref, &reg->lock, &rflags);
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
      os_typed_dev_sync *sync = OS_CONTAINER_OF(head, os_typed_dev_sync,
                                                reg_node);
      head->next = NULL;
      head->slot = 0u;
      if (pass2_fn != NULL)
        {
          pass2_fn(sync);
        }
      rflags = spin_lock_irqsave(&reg->lock);
      __atomic_store_n(&sync->slot_state, (uint8_t)OS_TYPED_SLOT_EMPTY,
                       __ATOMIC_RELEASE);
      spin_unlock_irqrestore(&reg->lock, rflags);
      head = next;
    }

  if (post_pass2_unlocked != NULL)
    {
      post_pass2_unlocked();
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

void *os_typed_zalloc_aligned(size_t bytes, size_t align)
{
  void *ptr = NULL;

  if (bytes == 0u || align == 0u || (align & (align - 1u)) != 0u)
    {
      return NULL;
    }

#ifdef __NuttX__
  ptr = kmm_memalign(align, bytes);
#elif defined(_WIN32)
  ptr = _aligned_malloc(bytes, align);
#else
  {
    size_t eff_align = align < sizeof(void *) ? sizeof(void *) : align;
    size_t alloc_bytes;

    if (bytes > SIZE_MAX - (eff_align - 1u))
      {
        return NULL;
      }

    alloc_bytes = (bytes + (eff_align - 1u)) & ~(eff_align - 1u);
    ptr = aligned_alloc(eff_align, alloc_bytes);
  }
#endif

  if (ptr != NULL)
    {
      memset(ptr, 0, bytes);
    }

  return ptr;
}

void os_typed_free_aligned(void *ptr)
{
  if (ptr == NULL)
    {
      return;
    }

#ifdef __NuttX__
  kmm_free(ptr);
#elif defined(_WIN32)
  _aligned_free(ptr);
#else
  free(ptr);
#endif
}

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

os_result os_typed_norm_res(os_result res, uint8_t domain)
{
  if (res.code != OS_OK && res.domain == 0u)
    {
      res.domain = domain;
    }

  return res;
}

size_t os_typed_next_pow2_size(size_t v)
{
  size_t p = 1u;

  if (v <= 1u)
    {
      return 1u;
    }

  if ((v & (v - 1u)) == 0u)
    {
      return v;
    }

  while (p < v)
    {
      if (p > (SIZE_MAX / 2u))
        {
          return 0u;
        }
      p <<= 1u;
    }

  return p;
}

bool os_typed_spans_overlap(uintptr_t a,
                            size_t a_len,
                            uintptr_t b,
                            size_t b_len)
{
  uintptr_t a_end;
  uintptr_t b_end;

  if (a_len == 0u || b_len == 0u)
    {
      return false;
    }

  if (a > UINTPTR_MAX - (uintptr_t)(a_len - 1u) ||
      b > UINTPTR_MAX - (uintptr_t)(b_len - 1u))
    {
      return true;
    }

  a_end = a + (uintptr_t)(a_len - 1u);
  b_end = b + (uintptr_t)(b_len - 1u);
  return a <= b_end && b <= a_end;
}

os_deadline os_typed_poll_slice_deadline(os_deadline deadline,
                                         uint64_t slice_ns)
{
  uint64_t now_ns;
  uint64_t slice_end;
  os_deadline out;

  if (deadline.monotonic_ns == 0u)
    {
      return deadline;
    }

  now_ns = os_typed_now_ns();
  slice_end = (slice_ns > UINT64_MAX - now_ns)
                ? UINT64_MAX
                : (now_ns + slice_ns);
  out.monotonic_ns = (deadline.monotonic_ns < slice_end)
                       ? deadline.monotonic_ns
                       : slice_end;
  return out;
}

bool os_typed_in_bad_thread_context(void)
{
  return up_interrupt_context() || os_typed_irqs_disabled();
}

uint32_t os_typed_seq_bump_nonzero_u32_atomic(uint32_t *seq)
{
  uint32_t cur = __atomic_load_n(seq, __ATOMIC_ACQUIRE);

  for (;;)
    {
      uint32_t next = (cur == UINT32_MAX || cur == 0u) ? 1u : (cur + 1u);
      if (__atomic_compare_exchange_n(seq, &cur, next, false,
                                      __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
        {
          return next;
        }
    }
}

bool os_handle_unpack(uint32_t raw,
                      uint16_t *out_slot,
                      uint16_t *out_gen)
{
  uint16_t gen = (uint16_t)(raw >> 16);
  if (raw == 0u || gen == 0u || out_slot == NULL || out_gen == NULL)
    {
      return false;
    }

  *out_slot = (uint16_t)(raw & 0xFFFFu);
  *out_gen = gen;
  return true;
}

bool os_typed_dev_is_ready_acq(const uint8_t *slot_state)
{
  return slot_state != NULL &&
         __atomic_load_n(slot_state, __ATOMIC_ACQUIRE) ==
           (uint8_t)OS_TYPED_SLOT_READY;
}

bool os_typed_dev_is_inited_or_ready_acq(const uint8_t *slot_state)
{
  return slot_state != NULL &&
         __atomic_load_n(slot_state, __ATOMIC_ACQUIRE) !=
           (uint8_t)OS_TYPED_SLOT_EMPTY;
}

bool os_typed_sync_is_quarantined(const os_typed_dev_sync *s)
{
  return s != NULL && __atomic_load_n(&s->hw_quarantined, __ATOMIC_ACQUIRE);
}

void os_typed_sync_set_quarantined(os_typed_dev_sync *s, bool quarantined)
{
  if (s != NULL)
    {
      __atomic_store_n(&s->hw_quarantined, quarantined, __ATOMIC_RELEASE);
    }
}

bool os_typed_session_accepts_user_io_locked(const os_typed_session *s)
{
  return s != NULL && s->_state == OS_TYPED_SESS_OPEN && !s->_force_reset;
}

bool os_typed_session_tracks_hw_locked(const os_typed_session *s)
{
  return s != NULL &&
         (s->_state == OS_TYPED_SESS_OPENING ||
          s->_state == OS_TYPED_SESS_OPEN ||
          s->_state == OS_TYPED_SESS_CLOSING) &&
         !s->_force_reset;
}

bool os_typed_session_is_teardown_locked(const os_typed_session *s)
{
  return s == NULL ||
         s->_state == OS_TYPED_SESS_CLOSING ||
         s->_force_reset;
}

bool os_typed_session_is_aborted_locked(const os_typed_session *s,
                                        uint32_t start_abort_seq)
{
  return !os_typed_session_accepts_user_io_locked(s) ||
         s->abort_seq != start_abort_seq;
}

bool os_typed_listener_slot_is_busy_locked(const os_typed_listener_slot *slot)
{
  return slot != NULL &&
         (!os_typed_drain_is_idle_locked(&slot->callbacks) ||
          !os_typed_drain_is_idle_locked(&slot->drain_pins) ||
          slot->updating ||
          !os_typed_wq_empty_locked(&slot->update_waiters));
}
