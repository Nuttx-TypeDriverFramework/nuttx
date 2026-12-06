#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#include <drivers/typed/core/internal.h>

#include <errno.h>
#include <string.h>
#include <time.h>

#ifdef __NuttX__
#  include <nuttx/clock.h>
#  include <nuttx/kmalloc.h>
#  include <nuttx/sched.h>
#else
#  include <stdlib.h>
#endif

#include <nuttx/typed/dma.h>
#if defined(__NuttX__) && !defined(CONFIG_OS_DMA)
#  include <nuttx/typed/platform.h>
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
  struct timespec ts = { 0, 0 };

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

/* =========================================================================
 * Intrusive Device Registry
 * =========================================================================
 */

os_result os_typed_reg_add(os_typed_registry *reg, os_typed_reg_node *node)
{
  irqstate_t flags;

  if (reg == NULL || node == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&reg->lock);
  if (reg->next_slot == UINT16_MAX)
    {
      spin_unlock_irqrestore(&reg->lock, flags);
      return os_core_res(OS_NO_MEMORY);
    }

  reg->next_slot = (uint16_t)(reg->next_slot + 1u);
  node->slot = reg->next_slot;
  node->next = reg->head;
  reg->head = node;
  spin_unlock_irqrestore(&reg->lock, flags);
  return OS_RESULT_OK;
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

os_typed_reg_node *os_typed_reg_find(os_typed_registry *reg, uint16_t slot)
{
  irqstate_t flags;
  os_typed_reg_node *found;

  if (reg == NULL || slot == 0u)
    {
      return NULL;
    }

  flags = spin_lock_irqsave(&reg->lock);
  found = os_typed_reg_find_locked(reg, slot);
  spin_unlock_irqrestore(&reg->lock, flags);
  return found;
}

os_typed_reg_node *os_typed_reg_reset(os_typed_registry *reg)
{
  irqstate_t flags;
  os_typed_reg_node *old_head;

  if (reg == NULL)
    {
      return NULL;
    }

  flags = spin_lock_irqsave(&reg->lock);
  old_head = reg->head;
  reg->head = NULL;
  reg->next_slot = 0u;
  spin_unlock_irqrestore(&reg->lock, flags);
  return old_head;
}

/* =========================================================================
 * Universal Exclusive Session Lifecycle
 * =========================================================================
 */

os_result os_typed_session_init(os_typed_session *s, uint16_t slot)
{
  if (s == NULL || slot == 0u)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  memset(s, 0, sizeof(*s));
  spin_lock_init(&s->lock);
  if (nxsem_init(&s->quiesce_sem, 0, 0) != 0)
    {
      return os_core_res(OS_NO_MEMORY);
    }

  (void)nxsem_set_protocol(&s->quiesce_sem, SEM_PRIO_NONE);
  s->slot = slot;
  return OS_RESULT_OK;
}

void os_typed_session_destroy(os_typed_session *s)
{
  if (s == NULL)
    {
      return;
    }

  (void)nxsem_destroy(&s->quiesce_sem);
  s->active_ops = 0u;
  s->abort_seq = 0u;
  s->slot = 0u;
  s->generation = 0u;
  s->quiesce_waiters = 0u;
  s->open = false;
  s->closing = false;
}

os_result os_typed_session_try_open(os_typed_session *s,
                                    uint32_t *out_handle_u32,
                                    uint8_t domain)
{
  irqstate_t flags;
  uint16_t slot;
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

  flags = spin_lock_irqsave(&s->lock);
  if (s->slot == 0u)
    {
      spin_unlock_irqrestore(&s->lock, flags);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  if (s->open || s->closing)
    {
      spin_unlock_irqrestore(&s->lock, flags);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  gen = os_handle_next_gen(s->generation);
  slot = s->slot;
  s->generation = gen;
  s->active_ops = 0u;
  s->abort_seq = 0u;
  s->quiesce_waiters = 0u;
  s->open = true;
  s->closing = false;
  spin_unlock_irqrestore(&s->lock, flags);

  os_typed_sem_drain(&s->quiesce_sem);
  *out_handle_u32 = os_handle_pack(slot, gen);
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
  if (s->slot != slot || !s->open || s->closing || s->generation != gen)
    {
      spin_unlock_irqrestore(&s->lock, flags);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  if (s->active_ops == UINT32_MAX)
    {
      spin_unlock_irqrestore(&s->lock, flags);
      return os_typed_res(OS_BUSY, domain, 0u, 0u);
    }

  s->active_ops++;
  if (out_abort_seq != NULL)
    {
      *out_abort_seq = s->abort_seq;
    }
  spin_unlock_irqrestore(&s->lock, flags);
  return OS_RESULT_OK;
}

bool os_typed_session_try_enter_op_locked(os_typed_session *s)
{
  if (s == NULL || !s->open || s->closing || s->active_ops == UINT32_MAX)
    {
      return false;
    }

  s->active_ops++;
  return true;
}

uint32_t os_typed_session_leave_op_locked(os_typed_session *s)
{
  if (s == NULL || s->active_ops == 0u)
    {
      return 0u;
    }

  s->active_ops--;
  if (s->active_ops == 0u)
    {
      return (uint32_t)s->quiesce_waiters;
    }

  return 0u;
}

void os_typed_session_notify_quiesce(os_typed_session *s,
                                     uint32_t wake_count)
{
  if (s == NULL || wake_count == 0u)
    {
      return;
    }

  os_typed_sem_post_n(&s->quiesce_sem, wake_count);
}

bool os_typed_session_is_idle_locked(const os_typed_session *s)
{
  return s == NULL || s->active_ops == 0u;
}

void os_typed_session_release_op(os_typed_session *s)
{
  irqstate_t flags;
  uint32_t wake;

  if (s == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&s->lock);
  wake = os_typed_session_leave_op_locked(s);
  spin_unlock_irqrestore(&s->lock, flags);

  os_typed_session_notify_quiesce(s, wake);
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
  if (s->slot != slot || !s->open || s->closing || s->generation != gen)
    {
      spin_unlock_irqrestore(&s->lock, flags);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  s->abort_seq++;
  spin_unlock_irqrestore(&s->lock, flags);
  return OS_RESULT_OK;
}

os_result os_typed_session_begin_close(os_typed_session *s,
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

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (!os_handle_unpack(handle_u32, &slot, &gen))
    {
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  flags = spin_lock_irqsave(&s->lock);
  if (s->slot != slot || !s->open || s->closing || s->generation != gen)
    {
      spin_unlock_irqrestore(&s->lock, flags);
      return os_typed_res(OS_NOT_FOUND, domain, 0u, 0u);
    }

  s->closing = true;
  s->abort_seq++;
  spin_unlock_irqrestore(&s->lock, flags);

  os_typed_sem_drain(&s->quiesce_sem);
  return OS_RESULT_OK;
}

void os_typed_session_cancel_close_locked(os_typed_session *s)
{
  if (s == NULL || !s->open)
    {
      return;
    }

  s->closing = false;
}

void os_typed_session_cancel_close(os_typed_session *s)
{
  irqstate_t flags;

  if (s == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&s->lock);
  os_typed_session_cancel_close_locked(s);
  spin_unlock_irqrestore(&s->lock, flags);
}

os_result os_typed_session_wait_quiesce(os_typed_session *s,
                                        os_deadline deadline,
                                        uint8_t domain)
{
  irqstate_t flags;

  if (s == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  for (; ; )
    {
      os_result wres;

      flags = spin_lock_irqsave(&s->lock);
      if (s->active_ops == 0u)
        {
          spin_unlock_irqrestore(&s->lock, flags);
          return OS_RESULT_OK;
        }

      if (s->quiesce_waiters == UINT16_MAX)
        {
          os_typed_session_cancel_close_locked(s);
          spin_unlock_irqrestore(&s->lock, flags);
          return os_typed_res(OS_NO_MEMORY, domain, 0u, 0u);
        }

      s->quiesce_waiters++;
      spin_unlock_irqrestore(&s->lock, flags);

      wres = os_typed_sem_wait_deadline(&s->quiesce_sem, deadline, domain);

      flags = spin_lock_irqsave(&s->lock);
      if (s->quiesce_waiters > 0u)
        {
          s->quiesce_waiters--;
        }

      if (s->active_ops == 0u)
        {
          spin_unlock_irqrestore(&s->lock, flags);
          return OS_RESULT_OK;
        }

      if (wres.code != OS_OK)
        {
          os_typed_session_cancel_close_locked(s);
          spin_unlock_irqrestore(&s->lock, flags);
          return wres;
        }

      spin_unlock_irqrestore(&s->lock, flags);
    }
}

void os_typed_session_finish_close(os_typed_session *s)
{
  irqstate_t flags;

  if (s == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&s->lock);
  s->open = false;
  s->closing = false;
  s->generation = os_handle_next_gen(s->generation);
  spin_unlock_irqrestore(&s->lock, flags);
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

void os_typed_pi_lock_release(os_typed_pi_lock *l)
{
  if (l == NULL)
    {
      return;
    }

  (void)nxsem_post(&l->sem);
}

/* =========================================================================
 * Self-Contained UAF-Proof Listener Slot
 * =========================================================================
 */

struct os_typed_listener_waiter
{
  struct os_typed_listener_waiter *next;
  sem_t                            sem;
};

os_result os_typed_listener_slot_init(os_typed_listener_slot *slot)
{
  if (slot == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  memset(slot, 0, sizeof(*slot));
  if (nxsem_init(&slot->quiesce_sem, 0, 0) != 0)
    {
      return os_core_res(OS_NO_MEMORY);
    }

  (void)nxsem_set_protocol(&slot->quiesce_sem, SEM_PRIO_NONE);
  return OS_RESULT_OK;
}

void os_typed_listener_slot_destroy(os_typed_listener_slot *slot)
{
  if (slot == NULL)
    {
      return;
    }

  (void)nxsem_destroy(&slot->quiesce_sem);
  slot->update_waiters = NULL;
  slot->active_callbacks = 0u;
  slot->quiesce_waiters = 0u;
  slot->updating = false;
}

bool os_typed_listener_slot_enter_locked(os_typed_listener_slot *slot)
{
  if (slot == NULL || slot->active_callbacks == UINT16_MAX)
    {
      return false;
    }

  slot->active_callbacks++;
  return true;
}

uint32_t os_typed_listener_slot_leave_locked(os_typed_listener_slot *slot)
{
  if (slot == NULL || slot->active_callbacks == 0u)
    {
      return 0u;
    }

  slot->active_callbacks--;
  if (slot->active_callbacks == 0u)
    {
      return (uint32_t)slot->quiesce_waiters;
    }

  return 0u;
}

void os_typed_listener_slot_notify_quiesce(os_typed_listener_slot *slot,
                                           uint32_t wake_count)
{
  if (slot == NULL || wake_count == 0u)
    {
      return;
    }

  os_typed_sem_post_n(&slot->quiesce_sem, wake_count);
}

void os_typed_listener_slot_leave(os_typed_listener_slot *slot,
                                  spinlock_t *lock)
{
  irqstate_t flags;
  uint32_t wake;

  if (slot == NULL || lock == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(lock);
  wake = os_typed_listener_slot_leave_locked(slot);
  spin_unlock_irqrestore(lock, flags);

  os_typed_listener_slot_notify_quiesce(slot, wake);
}

bool os_typed_listener_slot_is_idle_locked(
  const os_typed_listener_slot *slot)
{
  return slot == NULL || slot->active_callbacks == 0u;
}

os_result os_typed_listener_slot_wait_quiesce_locked(
  os_typed_listener_slot *slot,
  spinlock_t *lock,
  irqstate_t *flags_io,
  os_deadline deadline,
  uint8_t domain)
{
  irqstate_t flags;

  if (slot == NULL || lock == NULL || flags_io == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  flags = *flags_io;
  while (slot->active_callbacks > 0u)
    {
      os_result wres;

      if (deadline.monotonic_ns == 0u)
        {
          *flags_io = flags;
          return os_typed_res(OS_TIMEOUT, domain, 0u, 0u);
        }

      if (slot->quiesce_waiters == UINT16_MAX)
        {
          *flags_io = flags;
          return os_typed_res(OS_NO_MEMORY, domain, 0u, 0u);
        }

      slot->quiesce_waiters++;
      spin_unlock_irqrestore(lock, flags);

      wres = os_typed_sem_wait_deadline(&slot->quiesce_sem, deadline,
                                        domain);

      flags = spin_lock_irqsave(lock);
      if (slot->quiesce_waiters > 0u)
        {
          slot->quiesce_waiters--;
        }

      if (slot->active_callbacks == 0u)
        {
          break;
        }

      if (wres.code != OS_OK)
        {
          *flags_io = flags;
          return wres;
        }
    }

  *flags_io = flags;
  return OS_RESULT_OK;
}

bool os_typed_listener_slot_begin_update(os_typed_listener_slot *slot,
                                         spinlock_t *lock,
                                         const bool *closing,
                                         const bool *resetting,
                                         irqstate_t *out_flags)
{
  irqstate_t flags;

  if (slot == NULL || lock == NULL || out_flags == NULL ||
      up_interrupt_context())
    {
      return false;
    }

  flags = spin_lock_irqsave(lock);
  while (slot->updating)
    {
      os_typed_listener_waiter waiter;

      spin_unlock_irqrestore(lock, flags);
      waiter.next = NULL;
      if (nxsem_init(&waiter.sem, 0, 0) != 0)
        {
          return false;
        }
      (void)nxsem_set_protocol(&waiter.sem, SEM_PRIO_NONE);

      flags = spin_lock_irqsave(lock);
      if (!slot->updating)
        {
          spin_unlock_irqrestore(lock, flags);
          (void)nxsem_destroy(&waiter.sem);
          flags = spin_lock_irqsave(lock);
          continue;
        }

      waiter.next = slot->update_waiters;
      slot->update_waiters = &waiter;
      spin_unlock_irqrestore(lock, flags);

      (void)nxsem_wait_uninterruptible(&waiter.sem);
      (void)nxsem_destroy(&waiter.sem);

      flags = spin_lock_irqsave(lock);
    }

  if ((closing != NULL && *closing) || (resetting != NULL && *resetting))
    {
      spin_unlock_irqrestore(lock, flags);
      return false;
    }

  slot->updating = true;
  *out_flags = flags;
  return true;
}

void os_typed_listener_slot_drain_locked(os_typed_listener_slot *slot,
                                         spinlock_t *lock,
                                         irqstate_t *io_flags)
{
  (void)os_typed_listener_slot_wait_quiesce_locked(slot,
                                                   lock,
                                                   io_flags,
                                                   OS_DEADLINE_INFINITE,
                                                   OS_DOMAIN_CORE);
}

void os_typed_listener_slot_end_update(os_typed_listener_slot *slot,
                                       spinlock_t *lock,
                                       irqstate_t flags)
{
  os_typed_listener_waiter *wake_head;

  if (slot == NULL || lock == NULL)
    {
      return;
    }

  slot->updating = false;
  wake_head = slot->update_waiters;
  slot->update_waiters = NULL;
  spin_unlock_irqrestore(lock, flags);

  while (wake_head != NULL)
    {
      os_typed_listener_waiter *next = wake_head->next;
      wake_head->next = NULL;
      (void)nxsem_post(&wake_head->sem);
      wake_head = next;
    }
}

/* =========================================================================
 * Self-Contained ISR-Safe Intrusive Multi-Watcher List
 * =========================================================================
 */

_Static_assert(sizeof(uintptr_t) >= sizeof(os_typed_watcher_node *),
               "os_watcher_node.priv_ptr must hold a watcher node pointer");

struct os_typed_watcher_waiter
{
  struct os_typed_watcher_waiter *next;
  const os_typed_watcher_node    *target; /* NULL = drain all dispatches */
  sem_t                           sem;
};

static inline os_typed_watcher_node *wn_next(const os_typed_watcher_node *n)
{
  return (os_typed_watcher_node *)n->priv_ptr;
}

static inline void wn_set_next(os_typed_watcher_node *n,
                               os_typed_watcher_node *next)
{
  n->priv_ptr = (uintptr_t)next;
}

static inline uint32_t wn_mask(const os_typed_watcher_node *n)
{
  return n->priv_state[0];
}

static inline void wn_set_mask(os_typed_watcher_node *n, uint32_t mask)
{
  n->priv_state[0] = mask;
}

static inline uint32_t wn_running(const os_typed_watcher_node *n)
{
  return n->priv_state[1];
}

static inline void wn_set_running(os_typed_watcher_node *n, uint32_t running)
{
  n->priv_state[1] = running;
}

static void watcher_harvest_waiters_locked(
  os_typed_watcher_list *list,
  const os_typed_watcher_node *target,
  os_typed_watcher_waiter **ready_head)
{
  os_typed_watcher_waiter **pp = &list->drain_waiters;

  while (*pp != NULL)
    {
      os_typed_watcher_waiter *dw = *pp;
      if (dw->target == target)
        {
          *pp = dw->next;
          dw->next = *ready_head;
          *ready_head = dw;
        }
      else
        {
          pp = &dw->next;
        }
    }
}

static void watcher_post_waiters(os_typed_watcher_waiter *ready)
{
  while (ready != NULL)
    {
      os_typed_watcher_waiter *next = ready->next;
      ready->next = NULL;
      (void)nxsem_post(&ready->sem);
      ready = next;
    }
}

static bool watcher_unlink_locked(os_typed_watcher_list *list,
                                  os_typed_watcher_node *target,
                                  os_typed_watcher_node **out_next)
{
  os_typed_watcher_node *prev = NULL;
  os_typed_watcher_node *cur = list->head;

  if (out_next != NULL)
    {
      *out_next = NULL;
    }

  while (cur != NULL)
    {
      if (cur == target)
        {
          os_typed_watcher_node *next = wn_next(target);
          if (prev == NULL)
            {
              list->head = next;
            }
          else
            {
              wn_set_next(prev, next);
            }
          wn_set_next(target, NULL);
          if (out_next != NULL)
            {
              *out_next = next;
            }
          return true;
        }
      prev = cur;
      cur = wn_next(cur);
    }

  return false;
}

static void watcher_wait_drain_locked(os_typed_watcher_list *list,
                                      const os_typed_watcher_node *target,
                                      spinlock_t *lock,
                                      irqstate_t *flags_io)
{
  if (list == NULL || lock == NULL || flags_io == NULL ||
      up_interrupt_context())
    {
      return;
    }

  while (target != NULL ? (wn_running(target) > 0u)
                        : (list->active_dispatches > 0u))
    {
      os_typed_watcher_waiter dw;

      spin_unlock_irqrestore(lock, *flags_io);
      memset(&dw, 0, sizeof(dw));
      dw.target = target;
      if (nxsem_init(&dw.sem, 0, 0) != 0)
        {
          *flags_io = spin_lock_irqsave(lock);
          continue;
        }
      (void)nxsem_set_protocol(&dw.sem, SEM_PRIO_NONE);

      *flags_io = spin_lock_irqsave(lock);
      if (target != NULL ? (wn_running(target) == 0u)
                         : (list->active_dispatches == 0u))
        {
          spin_unlock_irqrestore(lock, *flags_io);
          (void)nxsem_destroy(&dw.sem);
          *flags_io = spin_lock_irqsave(lock);
          break;
        }

      dw.next = list->drain_waiters;
      list->drain_waiters = &dw;
      spin_unlock_irqrestore(lock, *flags_io);

      (void)nxsem_wait_uninterruptible(&dw.sem);
      (void)nxsem_destroy(&dw.sem);
      *flags_io = spin_lock_irqsave(lock);
    }
}

static void watcher_release_batch_locked(os_typed_watcher_list *list,
                                         os_typed_watcher_node *const *nodes,
                                         uint32_t count,
                                         os_typed_watcher_waiter **ready_head)
{
  uint32_t i;

  for (i = 0u; i < count; i++)
    {
      os_typed_watcher_node *node = nodes[i];
      uint32_t running;

      if (node == NULL)
        {
          continue;
        }

      running = wn_running(node);
      if (running > 0u)
        {
          running--;
          wn_set_running(node, running);
        }

      if (running == 0u && list->drain_waiters != NULL)
        {
          watcher_harvest_waiters_locked(list, node, ready_head);
        }
    }
}

static bool watcher_collect_batch_locked(os_typed_watcher_cursor *cursor,
                                         os_typed_watcher_node *start)
{
  os_typed_watcher_node *prev = NULL;
  os_typed_watcher_node *cur = start;
  uint32_t count = 0u;

  while (cur != NULL && count < OS_TYPED_WATCHER_BATCH)
    {
      uint32_t matched = wn_mask(cur) & cursor->events;
      uint32_t running = wn_running(cur);
      if (matched != 0u && running < UINT32_MAX)
        {
          wn_set_running(cur, running + 1u);
          cursor->batch[count] = cur;
          cursor->hits[count] = matched;
          count++;
        }
      prev = cur;
      cur = wn_next(cur);
    }

  cursor->count = count;
  cursor->sentinel_linked = false;
  if (count == 0u)
    {
      return false;
    }

  /* Skip trailing unmatched nodes and foreign sentinels (mask == 0) so we
   * avoid an extra sentinel link + lock cycle when nothing else matches.
   */
  while (cur != NULL && (wn_mask(cur) & cursor->events) == 0u)
    {
      prev = cur;
      cur = wn_next(cur);
    }

  if (cur != NULL && prev != NULL)
    {
      /* Splice stack-local sentinel (mask == 0) before `cur` in O(1) so
       * concurrent detach of `cur` transparently advances sentinel->next.
       */
      wn_set_mask(&cursor->sentinel, 0u);
      wn_set_running(&cursor->sentinel, 0u);
      wn_set_next(&cursor->sentinel, cur);
      wn_set_next(prev, &cursor->sentinel);
      cursor->sentinel_linked = true;
    }

  return true;
}

void os_typed_watcher_list_init(os_typed_watcher_list *list)
{
  if (list == NULL)
    {
      return;
    }

  list->head = NULL;
  list->drain_waiters = NULL;
  list->active_dispatches = 0u;
}

void os_typed_watcher_list_destroy(os_typed_watcher_list *list)
{
  if (list == NULL)
    {
      return;
    }

  list->head = NULL;
  list->drain_waiters = NULL;
  list->active_dispatches = 0u;
}

os_result os_typed_watcher_list_add_locked(os_typed_watcher_list *list,
                                           os_typed_watcher_node *node,
                                           uint32_t event_mask,
                                           uint8_t domain)
{
  os_typed_watcher_node *cur;

  if (list == NULL || node == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  cur = list->head;
  while (cur != NULL)
    {
      if (cur == node)
        {
          return os_typed_res(OS_ALREADY_EXISTS, domain, 0u, 0u);
        }
      cur = wn_next(cur);
    }

  wn_set_mask(node, event_mask);
  wn_set_running(node, 0u);
  wn_set_next(node, list->head);
  list->head = node;
  return OS_RESULT_OK;
}

bool os_typed_watcher_list_detach_locked(os_typed_watcher_list *list,
                                         os_typed_watcher_node *node)
{
  if (list == NULL || node == NULL)
    {
      return false;
    }

  if (!watcher_unlink_locked(list, node, NULL))
    {
      return false;
    }

  wn_set_mask(node, 0u);
  return true;
}

void os_typed_watcher_list_drain_node_locked(os_typed_watcher_list *list,
                                             os_typed_watcher_node *node,
                                             spinlock_t *lock,
                                             irqstate_t *flags_io)
{
  if (list == NULL || node == NULL)
    {
      return;
    }

  watcher_wait_drain_locked(list, node, lock, flags_io);
}

bool os_typed_watcher_list_detach_and_drain_locked(
  os_typed_watcher_list *list,
  os_typed_watcher_node *node,
  spinlock_t *lock,
  irqstate_t *flags_io)
{
  if (!os_typed_watcher_list_detach_locked(list, node))
    {
      return false;
    }

  os_typed_watcher_list_drain_node_locked(list, node, lock, flags_io);
  return true;
}

void os_typed_watcher_list_drain_all_locked(os_typed_watcher_list *list,
                                            spinlock_t *lock,
                                            irqstate_t *flags_io)
{
  os_typed_watcher_node *cur;

  if (list == NULL || lock == NULL || flags_io == NULL)
    {
      return;
    }

  watcher_wait_drain_locked(list, NULL, lock, flags_io);
  if (list->active_dispatches > 0u)
    {
      return;
    }

  cur = list->head;
  while (cur != NULL)
    {
      os_typed_watcher_node *next = wn_next(cur);
      wn_set_next(cur, NULL);
      wn_set_mask(cur, 0u);
      wn_set_running(cur, 0u);
      cur = next;
    }
  list->head = NULL;
}

bool os_typed_watcher_list_pin_locked(os_typed_watcher_list *list,
                                      os_typed_watcher_node *node)
{
  uint32_t running;

  if (list == NULL || node == NULL || list->active_dispatches == UINT32_MAX)
    {
      return false;
    }

  running = wn_running(node);
  if (running == UINT32_MAX)
    {
      return false;
    }

  wn_set_running(node, running + 1u);
  list->active_dispatches++;
  return true;
}

void os_typed_watcher_list_unpin_batch_unlock(
  os_typed_watcher_list *list,
  os_typed_watcher_node *const *nodes,
  uint32_t count,
  spinlock_t *lock,
  irqstate_t flags)
{
  os_typed_watcher_waiter *ready = NULL;

  if (list != NULL && nodes != NULL && count > 0u)
    {
      watcher_release_batch_locked(list, nodes, count, &ready);
      list->active_dispatches =
        (list->active_dispatches >= count)
          ? (list->active_dispatches - count)
          : 0u;
      if (list->active_dispatches == 0u && list->drain_waiters != NULL)
        {
          watcher_harvest_waiters_locked(list, NULL, &ready);
        }
    }

  if (lock != NULL)
    {
      spin_unlock_irqrestore(lock, flags);
    }

  watcher_post_waiters(ready);
}

bool os_typed_watcher_cursor_begin_locked(os_typed_watcher_list *list,
                                          os_typed_watcher_cursor *cursor,
                                          uint32_t events)
{
  if (cursor == NULL)
    {
      return false;
    }

  wn_set_next(&cursor->sentinel, NULL);
  wn_set_mask(&cursor->sentinel, 0u);
  wn_set_running(&cursor->sentinel, 0u);
  cursor->count = 0u;
  cursor->events = events;
  cursor->active = false;
  cursor->sentinel_linked = false;

  if (list == NULL || events == 0u || list->head == NULL ||
      list->active_dispatches == UINT32_MAX)
    {
      return false;
    }

  if (!watcher_collect_batch_locked(cursor, list->head))
    {
      return false;
    }

  list->active_dispatches++;
  cursor->active = true;
  return true;
}

static bool watcher_cursor_step_unlock(os_typed_watcher_list *list,
                                       os_typed_watcher_cursor *cursor,
                                       bool advance,
                                       spinlock_t *lock,
                                       irqstate_t flags)
{
  os_typed_watcher_waiter *ready = NULL;
  bool has_more = false;

  if (list != NULL && cursor != NULL && cursor->active)
    {
      watcher_release_batch_locked(list, cursor->batch, cursor->count, &ready);
      cursor->count = 0u;

      if (cursor->sentinel_linked)
        {
          os_typed_watcher_node *resume = NULL;
          (void)watcher_unlink_locked(list, &cursor->sentinel,
                                      advance ? &resume : NULL);
          cursor->sentinel_linked = false;
          if (advance)
            {
              has_more = watcher_collect_batch_locked(cursor, resume);
            }
        }

      if (!has_more)
        {
          if (list->active_dispatches > 0u)
            {
              list->active_dispatches--;
            }
          if (list->active_dispatches == 0u && list->drain_waiters != NULL)
            {
              watcher_harvest_waiters_locked(list, NULL, &ready);
            }
          cursor->active = false;
        }
    }

  if (lock != NULL)
    {
      spin_unlock_irqrestore(lock, flags);
    }

  watcher_post_waiters(ready);
  return has_more;
}

bool os_typed_watcher_cursor_next_unlock(os_typed_watcher_list *list,
                                         os_typed_watcher_cursor *cursor,
                                         spinlock_t *lock,
                                         irqstate_t flags)
{
  return watcher_cursor_step_unlock(list, cursor, true, lock, flags);
}

void os_typed_watcher_cursor_end_unlock(os_typed_watcher_list *list,
                                        os_typed_watcher_cursor *cursor,
                                        spinlock_t *lock,
                                        irqstate_t flags)
{
  (void)watcher_cursor_step_unlock(list, cursor, false, lock, flags);
}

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

#if defined(__NuttX__) && !defined(CONFIG_OS_DMA)
os_result os_dma_check_cpu_access(uintptr_t addr,
                                  size_t len,
                                  uint8_t req_access)
{
  const uint8_t valid_mask =
    (uint8_t)(OS_MEMORY_ACCESS_RW | OS_MEMORY_ACCESS_EXECUTE);
  const os_memory_window *windows = NULL;
  uint32_t window_count = 0u;
  uintptr_t last;
  uint32_t i;

  if (len == 0u || req_access == 0u)
    {
      return OS_RESULT_OK;
    }

  if ((req_access & ~valid_mask) != 0u)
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
