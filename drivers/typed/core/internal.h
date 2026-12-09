#ifndef __DRIVERS_TYPED_CORE_INTERNAL_H
#define __DRIVERS_TYPED_CORE_INTERNAL_H

#include <nuttx/irq.h>
#include <nuttx/mutex.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/sync.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define OS_DMA_MAX_MASTERS UINT8_C(64)

static inline os_result os_typed_res(uint16_t code,
                                     uint8_t domain,
                                     uint8_t flags,
                                     uint32_t detail)
{
  os_result r;
  r.code = code;
  r.domain = domain;
  r.flags = flags;
  r.detail = detail;
  return r;
}

static inline os_result os_core_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_CORE, 0u, 0u);
}

static inline os_result os_plat_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_PLATFORM, 0u, 0u);
}

static inline uint16_t os_handle_next_gen(uint16_t gen)
{
  uint16_t next = (uint16_t)(gen + 1u);
  return next == 0u ? 1u : next;
}

static inline uint32_t os_handle_pack(uint16_t slot, uint16_t gen)
{
  if (gen == 0u)
    {
      return 0u;
    }

  return ((uint32_t)gen << 16) | (uint32_t)slot;
}

static inline bool os_handle_unpack(uint32_t raw,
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

static inline os_result os_typed_norm_res(os_result res, uint8_t domain)
{
  if (res.code != OS_OK && res.domain == 0u)
    {
      res.domain = domain;
    }

  return res;
}

static inline uint32_t os_typed_sat_add_u32(uint32_t a, uint32_t b)
{
  return (b > UINT32_MAX - a) ? UINT32_MAX : (a + b);
}

static inline uint32_t os_typed_next_pow2_u32(uint32_t v)
{
  uint32_t p = 1u;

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
      if (p > (UINT32_MAX / 2u))
        {
          return 0u;
        }
      p <<= 1u;
    }

  return p;
}

static inline size_t os_typed_next_pow2_size(size_t v)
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

static inline bool os_typed_is_pow2_or_zero_u16(uint16_t v)
{
  return v == 0u || ((uint32_t)v & ((uint32_t)v - 1u)) == 0u;
}

bool os_typed_irqs_disabled(void);

static inline bool os_typed_in_bad_thread_context(void)
{
  return up_interrupt_context() || os_typed_irqs_disabled();
}

void *os_typed_malloc(size_t size);
void *os_typed_zalloc(size_t size);
void os_typed_free(void *ptr);
uint32_t os_typed_dma_align_bytes(void);
void os_typed_force_wait_backoff(void);
void os_typed_mutex_lock_force(mutex_t *m);
void os_typed_sem_post_n(sem_t *sem, uint32_t count);
void os_typed_sem_drain_guaranteed_post(sem_t *sem);

/* =========================================================================
 * Unified Stack-Local Waiter & LIFO Wait Queue
 * =========================================================================
 */

typedef enum os_typed_wait_outcome
{
  OS_TYPED_WAIT_NONE      = 0u, /* Not yet harvested by any producer */
  OS_TYPED_WAIT_WOKEN     = 1u, /* Normal wake / drain complete / baton granted */
  OS_TYPED_WAIT_CANCELLED = 2u, /* Aborted by abort / close / family_reset */
  OS_TYPED_WAIT_REJECTED  = 3u  /* Rejected by incompatible state (e.g. XIP -> OS_BUSY) */
} os_typed_wait_outcome;

typedef struct os_typed_waiter
{
  struct os_typed_waiter *next;    /* Queue link when linked; ready-list link when harvested */
  sem_t                   sem;     /* Stack-local SEM_PRIO_NONE; init/destroy outside lock */
  uintptr_t               tag;     /* Optional filter key; 0 = untagged */
  uint8_t                 outcome; /* os_typed_wait_outcome; != NONE <=> harvested */
  bool                    linked;  /* true <=> currently linked in a queue or gate */
} os_typed_waiter;

typedef struct os_typed_wait_queue
{
  os_typed_waiter *head;
} os_typed_wait_queue;

static inline bool os_typed_waiter_is_harvested(const os_typed_waiter *w)
{
  return w != NULL && w->outcome != (uint8_t)OS_TYPED_WAIT_NONE;
}

bool os_typed_waiter_init(os_typed_waiter *w, uintptr_t tag);
void os_typed_waiter_destroy(os_typed_waiter *w);

static inline void os_typed_wq_init(os_typed_wait_queue *q)
{
  if (q != NULL)
    {
      q->head = NULL;
    }
}

static inline bool os_typed_wq_empty_locked(const os_typed_wait_queue *q)
{
  return q == NULL || q->head == NULL;
}

static inline uint8_t os_typed_norm_wait_outcome(os_typed_wait_outcome outcome)
{
  return (outcome == OS_TYPED_WAIT_NONE)
           ? (uint8_t)OS_TYPED_WAIT_WOKEN
           : (uint8_t)outcome;
}

void os_typed_wq_push_head_locked(os_typed_wait_queue *q, os_typed_waiter *w);
os_typed_waiter *os_typed_wq_harvest_all_locked(os_typed_wait_queue *q,
                                                os_typed_wait_outcome outcome);
void os_typed_wq_harvest_tag_locked(os_typed_wait_queue *q,
                                    uintptr_t tag,
                                    bool match_equal,
                                    os_typed_wait_outcome outcome,
                                    os_typed_waiter **ready_head);
void os_typed_wq_splice(os_typed_waiter ***dst_tail, os_typed_waiter *src);
void os_typed_wq_post(os_typed_waiter *ready);
bool os_typed_wq_wait_finish_locked(os_typed_wait_queue *q,
                                    os_typed_waiter *w,
                                    spinlock_t *lock,
                                    irqstate_t *flags_io,
                                    os_result wres);

typedef bool (*os_typed_wait_pred_fn)(os_typed_wait_queue *q, uintptr_t arg);

void os_typed_wq_wait_force_locked(os_typed_wait_queue *q,
                                   spinlock_t *lock,
                                   irqstate_t *flags_io,
                                   uintptr_t tag,
                                   os_typed_wait_pred_fn still_busy_locked,
                                   uintptr_t pred_arg);
bool os_typed_wq_wait_force_oom_locked(os_typed_wait_queue *q,
                                       spinlock_t *lock,
                                       irqstate_t *flags_io,
                                       uintptr_t tag,
                                       os_typed_wait_pred_fn still_busy_locked,
                                       uintptr_t pred_arg);
os_result os_typed_wq_wait_deadline_locked(
  os_typed_wait_queue *q,
  spinlock_t *lock,
  irqstate_t *flags_io,
  uintptr_t tag,
  os_typed_wait_pred_fn still_busy_locked,
  uintptr_t pred_arg,
  os_deadline deadline,
  uint8_t domain);

/* =========================================================================
 * Drain Reference Gate (8 B on ARM32 ILP32 / 16 B on 64-bit Host)
 * =========================================================================
 */

typedef struct os_typed_drain_ref
{
  os_typed_wait_queue waiters;
  uint32_t            count;
} os_typed_drain_ref;

void os_typed_drain_init(os_typed_drain_ref *r);

static inline bool os_typed_drain_is_idle_locked(const os_typed_drain_ref *r)
{
  return r == NULL || r->count == 0u;
}

bool os_typed_drain_try_enter_locked(os_typed_drain_ref *r);
os_typed_waiter *os_typed_drain_leave_locked(os_typed_drain_ref *r);

static inline void os_typed_drain_post(os_typed_waiter *ready)
{
  os_typed_wq_post(ready);
}

void os_typed_drain_leave(os_typed_drain_ref *r, spinlock_t *lock);
void os_typed_drain_wait_locked(os_typed_drain_ref *r,
                                spinlock_t *lock,
                                irqstate_t *flags_io);
os_result os_typed_drain_wait_deadline_locked(os_typed_drain_ref *r,
                                              spinlock_t *lock,
                                              irqstate_t *flags_io,
                                              os_deadline deadline,
                                              uint8_t domain);

/* =========================================================================
 * Fair FIFO Admission Gate (O(1) tail push / O(1) baton-pass head pop)
 * =========================================================================
 */

typedef struct os_typed_fifo_gate
{
  os_typed_waiter *head;
  os_typed_waiter *tail;
  uintptr_t        owner_tag;
  bool             locked;
} os_typed_fifo_gate;

typedef os_result (*os_typed_fifo_gate_check_fn)(os_typed_fifo_gate *gate,
                                                 uintptr_t tag,
                                                 uint32_t check_arg,
                                                 bool post_grant);

void os_typed_fifo_gate_init(os_typed_fifo_gate *g);

static inline bool os_typed_fifo_gate_is_locked(const os_typed_fifo_gate *g)
{
  return g != NULL && g->locked;
}

static inline uintptr_t os_typed_fifo_gate_owner_locked(
  const os_typed_fifo_gate *g)
{
  return (g != NULL && g->locked) ? g->owner_tag : 0u;
}

os_result os_typed_fifo_gate_acquire(os_typed_fifo_gate *g,
                                     spinlock_t *lock,
                                     uintptr_t tag,
                                     uint32_t check_arg,
                                     os_deadline deadline,
                                     uint8_t domain,
                                     os_typed_fifo_gate_check_fn check_fn);
os_typed_waiter *os_typed_fifo_gate_release_locked(os_typed_fifo_gate *g);
void os_typed_fifo_gate_release(os_typed_fifo_gate *g, spinlock_t *lock);
os_typed_waiter *os_typed_fifo_gate_abort_all_locked(
  os_typed_fifo_gate *g,
  os_typed_wait_outcome outcome);
os_typed_waiter *os_typed_fifo_gate_abort_tag_locked(
  os_typed_fifo_gate *g,
  uintptr_t tag,
  bool match_equal,
  os_typed_wait_outcome outcome);

/* =========================================================================
 * Intrusive Device Registry
 * =========================================================================
 */

typedef struct os_typed_reg_node
{
  struct os_typed_reg_node *next;
  uint16_t                  slot;
} os_typed_reg_node;

typedef struct os_typed_registry
{
  spinlock_t          lock;
  os_typed_reg_node  *head;
  os_typed_wait_queue reset_waiters;
  uint16_t            next_slot;
  bool                resetting;
} os_typed_registry;

#ifdef __NuttX__
#  define OS_TYPED_REGISTRY_INIT { SP_UNLOCKED, NULL, { NULL }, 0u, false }
#else
#  define OS_TYPED_REGISTRY_INIT { { 0u }, NULL, { NULL }, 0u, false }
#endif

bool os_typed_reg_is_resetting_locked(os_typed_wait_queue *q, uintptr_t arg);
os_result os_typed_reg_add(os_typed_registry *reg, os_typed_reg_node *node);
os_typed_reg_node *os_typed_reg_find_locked(const os_typed_registry *reg,
                                            uint16_t slot);

/* =========================================================================
 * 4-State Exclusive Session Lifecycle
 * =========================================================================
 */

typedef enum os_typed_session_state
{
  OS_TYPED_SESS_CLOSED  = 0u,
  OS_TYPED_SESS_OPENING = 1u,
  OS_TYPED_SESS_OPEN    = 2u,
  OS_TYPED_SESS_CLOSING = 3u
} os_typed_session_state;

typedef struct os_typed_session
{
  spinlock_t             lock;
  os_typed_wait_queue    _quiesce_waiters; /* tag=0: ops==0; tag=1: full quiesce */
  uint32_t               active_ops;
  uint32_t               abort_seq;
  uint16_t               slot;
  uint16_t               generation;
  os_typed_session_state _state;
  bool                   _force_reset;
} os_typed_session;

typedef struct os_typed_dev_sync
{
  os_typed_reg_node reg_node;
  os_typed_session  session;
} os_typed_dev_sync;

static inline os_typed_session_state os_typed_session_state_locked(
  const os_typed_session *s)
{
  return s != NULL ? s->_state : OS_TYPED_SESS_CLOSED;
}

static inline bool os_typed_session_has_handle_locked(
  const os_typed_session *s)
{
  return s != NULL && s->_state != OS_TYPED_SESS_CLOSED;
}

static inline bool os_typed_session_is_active_locked(
  const os_typed_session *s)
{
  return s != NULL && s->_state == OS_TYPED_SESS_OPEN && !s->_force_reset;
}

static inline bool os_typed_session_is_closing_locked(
  const os_typed_session *s)
{
  return s == NULL ||
         s->_state == OS_TYPED_SESS_OPENING ||
         s->_state == OS_TYPED_SESS_CLOSING ||
         s->_force_reset;
}

static inline bool os_typed_session_is_resetting_locked(
  const os_typed_session *s)
{
  return s != NULL && s->_force_reset;
}

static inline bool os_typed_session_is_isr_live_locked(
  const os_typed_session *s)
{
  return s != NULL &&
         (s->_state == OS_TYPED_SESS_OPEN ||
          s->_state == OS_TYPED_SESS_OPENING) &&
         !s->_force_reset;
}

static inline bool os_typed_session_is_in_transition_locked(
  const os_typed_session *s)
{
  return s != NULL &&
         (s->_state == OS_TYPED_SESS_OPENING ||
          s->_state == OS_TYPED_SESS_CLOSING);
}

static inline bool os_typed_session_is_busy_for_reregister_locked(
  const os_typed_session *s)
{
  return s != NULL &&
         (s->_state != OS_TYPED_SESS_CLOSED ||
          s->active_ops > 0u ||
          (s->_force_reset && s->slot != 0u) ||
          !os_typed_wq_empty_locked(&s->_quiesce_waiters));
}

static inline bool os_typed_session_is_aborted_locked(
  const os_typed_session *s,
  uint32_t start_abort_seq)
{
  return os_typed_session_is_closing_locked(s) ||
         s->abort_seq != start_abort_seq;
}

static inline bool os_typed_session_has_waiters_locked(
  const os_typed_session *s)
{
  return s != NULL && !os_typed_wq_empty_locked(&s->_quiesce_waiters);
}

os_result os_typed_session_init(os_typed_session *s, uint16_t slot);
void os_typed_session_reinit_locked(os_typed_session *s, uint16_t slot);
void os_typed_session_destroy(os_typed_session *s);
os_result os_typed_session_begin_open(os_typed_session *s,
                                      uint32_t *out_handle_u32,
                                      uint8_t domain);
os_result os_typed_session_open_immediate(os_typed_session *s,
                                          uint32_t *out_handle_u32,
                                          uint8_t domain);
bool os_typed_session_commit_open(os_typed_session *s);
void os_typed_session_abort_open(os_typed_session *s);
void os_typed_session_mark_force_reset_locked(os_typed_session *s);
os_result os_typed_session_acquire_op(os_typed_session *s,
                                      uint32_t handle_u32,
                                      uint8_t domain,
                                      bool allow_isr,
                                      uint32_t *out_abort_seq);
os_result os_typed_session_acquire_op_cancel_on_close(
  os_typed_session *s,
  uint32_t handle_u32,
  uint8_t domain,
  bool allow_isr,
  uint32_t *out_abort_seq);
void os_typed_session_release_op(os_typed_session *s);
bool os_typed_session_try_enter_op_locked(os_typed_session *s);
os_typed_waiter *os_typed_session_leave_op_locked(os_typed_session *s);
bool os_typed_session_is_idle_locked(const os_typed_session *s);
os_result os_typed_session_abort(os_typed_session *s,
                                 uint32_t handle_u32,
                                 uint8_t domain);
os_result os_typed_session_begin_close_locked(os_typed_session *s,
                                              uint32_t handle_u32,
                                              uint8_t domain);
os_result os_typed_session_begin_close(os_typed_session *s,
                                       uint32_t handle_u32,
                                       uint8_t domain);
os_typed_waiter *os_typed_session_cancel_close_locked(os_typed_session *s);
void os_typed_session_cancel_close(os_typed_session *s);
os_result os_typed_session_wait_quiesce(os_typed_session *s,
                                        os_deadline deadline,
                                        uint8_t domain);
os_result os_typed_session_wait_quiesce_keep_close(os_typed_session *s,
                                                   os_deadline deadline,
                                                   uint8_t domain);
void os_typed_session_wait_quiesce_force(os_typed_session *s);
void os_typed_session_finish_close(os_typed_session *s);

/* =========================================================================
 * Priority-Inheritance Timed Mutual-Exclusion Lock
 * =========================================================================
 */

typedef struct os_typed_pi_lock
{
  sem_t sem;
} os_typed_pi_lock;

os_result os_typed_pi_lock_init(os_typed_pi_lock *l);
void os_typed_pi_lock_destroy(os_typed_pi_lock *l);
os_result os_typed_pi_lock_acquire(os_typed_pi_lock *l,
                                   os_deadline deadline,
                                   uint8_t domain);
void os_typed_pi_lock_acquire_force(os_typed_pi_lock *l);
void os_typed_pi_lock_release(os_typed_pi_lock *l);

/* =========================================================================
 * Self-Contained UAF-Proof Listener Slot (dual os_typed_drain_ref)
 * =========================================================================
 */

typedef struct os_typed_listener_slot
{
  os_typed_drain_ref  callbacks;
  os_typed_drain_ref  drain_pins;
  os_typed_wait_queue update_waiters;
  bool                updating;
} os_typed_listener_slot;

os_result os_typed_listener_slot_init(os_typed_listener_slot *slot);
void os_typed_listener_slot_destroy(os_typed_listener_slot *slot);
bool os_typed_listener_slot_enter_locked(os_typed_listener_slot *slot);
os_typed_waiter *os_typed_listener_slot_leave_locked(
  os_typed_listener_slot *slot);
void os_typed_listener_slot_leave(os_typed_listener_slot *slot,
                                  spinlock_t *lock);
bool os_typed_listener_slot_is_idle_locked(
  const os_typed_listener_slot *slot);

static inline bool os_typed_listener_slot_is_busy_locked(
  const os_typed_listener_slot *slot)
{
  return slot != NULL &&
         (!os_typed_drain_is_idle_locked(&slot->callbacks) ||
          !os_typed_drain_is_idle_locked(&slot->drain_pins) ||
          slot->updating ||
          !os_typed_wq_empty_locked(&slot->update_waiters));
}
os_result os_typed_listener_slot_wait_quiesce_locked(
  os_typed_listener_slot *slot,
  spinlock_t *lock,
  irqstate_t *flags_io,
  os_deadline deadline,
  uint8_t domain);
os_result os_typed_listener_slot_lock_update(os_typed_listener_slot *slot,
                                             spinlock_t *lock,
                                             uint8_t domain,
                                             irqstate_t *out_flags);
os_result os_typed_listener_slot_begin_update(os_typed_listener_slot *slot,
                                              os_typed_session *session,
                                              uint8_t domain,
                                              irqstate_t *out_flags);
void os_typed_listener_slot_drain_locked(os_typed_listener_slot *slot,
                                         spinlock_t *lock,
                                         irqstate_t *io_flags);
bool os_typed_listener_slot_pin_drain_locked(os_typed_listener_slot *slot);
os_typed_waiter *os_typed_listener_slot_unpin_drain_locked(
  os_typed_listener_slot *slot);
void os_typed_listener_slot_drain_and_unpin_unlock(
  os_typed_listener_slot *slot,
  spinlock_t *lock,
  irqstate_t flags);
void os_typed_listener_slot_drain_and_unpin(os_typed_listener_slot *slot,
                                            spinlock_t *lock);
void os_typed_listener_slot_wait_destroy_ready_locked(
  os_typed_listener_slot *slot,
  spinlock_t *lock,
  irqstate_t *flags_io);
void os_typed_listener_slot_end_update(os_typed_listener_slot *slot,
                                       spinlock_t *lock,
                                       irqstate_t flags);

bool os_typed_session_try_enter_listener_locked(os_typed_session *s,
                                                os_typed_listener_slot *slot);
void os_typed_session_leave_listener(os_typed_session *s,
                                     os_typed_listener_slot *slot);

/* =========================================================================
 * Registry + Session Combined Helpers (strict lock order: reg -> session)
 * =========================================================================
 */

typedef void (*os_typed_reg_post_slot_fn)(os_typed_dev_sync *sync);
typedef os_result (*os_typed_close_guard_fn)(os_typed_dev_sync *sync);
typedef os_typed_listener_slot *(*os_typed_listener_detach_fn)(
  os_typed_dev_sync *sync);
typedef os_typed_listener_slot *(*os_typed_listener_slot_fn)(
  os_typed_dev_sync *sync);

/* Intrusive base embedded in caller stack-local listener update context
 * (zero void*; recover concrete fields via OS_CONTAINER_OF).
 */
typedef struct os_typed_listener_update_ctx
{
  uint8_t _tag;
} os_typed_listener_update_ctx;

typedef os_result (*os_typed_listener_check_fn)(
  os_typed_dev_sync *sync,
  const os_typed_listener_update_ctx *ctx);
typedef void (*os_typed_listener_install_fn)(
  os_typed_dev_sync *sync,
  os_typed_listener_update_ctx *ctx);

typedef struct os_typed_listener_update_ops
{
  os_typed_listener_slot_fn    get_slot;
  os_typed_listener_check_fn   check_locked;   /* Optional install precheck */
  os_typed_listener_detach_fn  detach_locked;  /* Must return device slot */
  os_typed_listener_install_fn install_locked; /* Required if !detach_only */
} os_typed_listener_update_ops;

typedef os_typed_waiter *(*os_typed_reset_pass1_locked_fn)(
  os_typed_dev_sync *sync);
typedef void (*os_typed_reset_pass1_drain_fn)(os_typed_dev_sync *sync);
typedef void (*os_typed_reset_pass2_fn)(os_typed_dev_sync *sync);

os_result os_typed_reg_publish(os_typed_registry *reg,
                               os_typed_dev_sync *sync,
                               os_typed_reg_post_slot_fn post_slot_locked_fn,
                               uint8_t domain);
os_result os_typed_reg_begin_open(os_typed_registry *reg,
                                  os_typed_dev_sync *sync,
                                  uint8_t domain,
                                  uint32_t *out_handle_u32);
os_result os_typed_reg_open_immediate(os_typed_registry *reg,
                                      os_typed_dev_sync *sync,
                                      uint8_t domain,
                                      uint32_t *out_handle_u32);
os_result os_typed_reg_begin_close(os_typed_registry *reg,
                                   uint32_t handle_u32,
                                   uint8_t domain,
                                   os_typed_close_guard_fn guard_locked_fn,
                                   os_typed_dev_sync **out_sync);
os_result os_typed_reg_acquire_op(os_typed_registry *reg,
                                  uint32_t handle_u32,
                                  uint8_t domain,
                                  bool allow_isr,
                                  bool cancel_on_close,
                                  uint32_t *out_abort_seq,
                                  os_typed_dev_sync **out_sync);
/* Entry: caller holds an active op on sync->session (lock NOT held).
 * Exit on OS_OK: sync->session.lock is HELD (*out_flags) with slot->updating
 * set; caller must release via os_typed_listener_slot_end_update().
 * Exit on error: lock NOT held; if detach_only and failure is OS_CANCELLED or
 * OS_UNAVAILABLE, detach_locked_fn has executed and callbacks are drained.
 */
os_result os_typed_listener_slot_begin_update_or_drain_locked(
  os_typed_listener_slot *slot,
  os_typed_dev_sync *sync,
  bool detach_only,
  os_typed_listener_detach_fn detach_locked_fn,
  uint8_t domain,
  irqstate_t *out_flags);
os_result os_typed_reg_classify_teardown_res(os_typed_registry *reg,
                                             uint32_t handle_u32,
                                             uint8_t domain,
                                             os_result fallback);
os_result os_typed_reg_drain_listener_on_teardown(
  os_typed_registry *reg,
  uint32_t handle_u32,
  uint8_t domain,
  os_typed_listener_detach_fn detach_locked_fn);
os_result os_typed_reg_set_listener(
  os_typed_registry *reg,
  uint32_t handle_u32,
  bool detach_only,
  uint8_t domain,
  const os_typed_listener_update_ops *ops,
  os_typed_listener_update_ctx *ctx);
void os_typed_reg_reset_two_pass(
  os_typed_registry *reg,
  os_typed_reset_pass1_locked_fn pass1_locked_fn,
  os_typed_reset_pass1_drain_fn pass1_drain_fn,
  os_typed_reset_pass2_fn pass2_fn);

/* Kept static inline so minimal-link test targets compiling core.c without
 * platform/boot.c (e.g. typed_stm32h7_redteam_regressions) stay decoupled
 * from os_platform_resolve_{alias,path}.
 */
static inline os_result os_typed_resolve_alias_checked(
  const char *alias_name,
  bool optional,
  os_family_kind family,
  uint8_t domain,
  const struct os_device_desc **out_dev)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out_dev != NULL)
    {
      *out_dev = NULL;
    }

  if (alias_name == NULL || alias_name[0] == '\0' || out_dev == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  res = os_platform_resolve_alias(alias_name, optional, family, &dev);
  if (res.code != OS_OK)
    {
      return os_typed_res(res.code, domain, res.flags, res.detail);
    }

  *out_dev = dev;
  return OS_RESULT_OK;
}

static inline os_result os_typed_resolve_path_checked(
  const char *path,
  os_family_kind family,
  uint8_t domain,
  const struct os_device_desc **out_dev)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out_dev != NULL)
    {
      *out_dev = NULL;
    }

  if (path == NULL || path[0] == '\0' || out_dev == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  res = os_platform_resolve_path(path, family, &dev);
  if (res.code != OS_OK)
    {
      return os_typed_res(res.code, domain, res.flags, res.detail);
    }

  *out_dev = dev;
  return OS_RESULT_OK;
}

/* =========================================================================
 * ISR-Safe Intrusive Multi-Watcher List
 * =========================================================================
 */

#define OS_TYPED_WATCHER_BATCH 8u

typedef os_watcher_node os_typed_watcher_node;

typedef struct os_typed_watcher_list
{
  os_typed_watcher_node *head;
  os_typed_wait_queue    drain_waiters;
  uint32_t               active_dispatches;
} os_typed_watcher_list;

typedef struct os_typed_watcher_cursor
{
  os_typed_watcher_node  sentinel;
  os_typed_watcher_node *batch[OS_TYPED_WATCHER_BATCH];
  uint32_t               hits[OS_TYPED_WATCHER_BATCH];
  uint32_t               count;
  uint32_t               events;
  bool                   active;
  bool                   sentinel_linked;
} os_typed_watcher_cursor;

void os_typed_watcher_list_init(os_typed_watcher_list *list);
void os_typed_watcher_list_destroy(os_typed_watcher_list *list);
os_result os_typed_watcher_list_add_locked(os_typed_watcher_list *list,
                                           os_typed_watcher_node *node,
                                           uint32_t event_mask,
                                           uint8_t domain);
bool os_typed_watcher_list_detach_locked(os_typed_watcher_list *list,
                                         os_typed_watcher_node *node);
void os_typed_watcher_list_drain_node_locked(os_typed_watcher_list *list,
                                             os_typed_watcher_node *node,
                                             spinlock_t *lock,
                                             irqstate_t *flags_io);
bool os_typed_watcher_list_detach_and_drain_locked(
  os_typed_watcher_list *list,
  os_typed_watcher_node *node,
  spinlock_t *lock,
  irqstate_t *flags_io);
void os_typed_watcher_list_drain_all_locked(os_typed_watcher_list *list,
                                            spinlock_t *lock,
                                            irqstate_t *flags_io);
void os_typed_watcher_list_wait_idle_locked(os_typed_watcher_list *list,
                                            spinlock_t *lock,
                                            irqstate_t *flags_io);
bool os_typed_watcher_list_pin_locked(os_typed_watcher_list *list,
                                      os_typed_watcher_node *node);
void os_typed_watcher_list_unpin_batch_unlock(
  os_typed_watcher_list *list,
  os_typed_watcher_node *const *nodes,
  uint32_t count,
  spinlock_t *lock,
  irqstate_t flags);
bool os_typed_watcher_cursor_begin_locked(os_typed_watcher_list *list,
                                          os_typed_watcher_cursor *cursor,
                                          uint32_t events);
bool os_typed_watcher_cursor_next_unlock(os_typed_watcher_list *list,
                                         os_typed_watcher_cursor *cursor,
                                         spinlock_t *lock,
                                         irqstate_t flags);
void os_typed_watcher_cursor_end_unlock(os_typed_watcher_list *list,
                                        os_typed_watcher_cursor *cursor,
                                        spinlock_t *lock,
                                        irqstate_t flags);

/* =========================================================================
 * Misc Helpers & Memory Window Validation
 * =========================================================================
 */

bool os_typed_ascii_ieq(const char *a, const char *b);
uint32_t os_typed_crc32_ieee_update(uint32_t crc,
                                    const uint8_t *data,
                                    size_t len);
uint32_t os_typed_crc32_ieee(const uint8_t *data, size_t len);

os_result os_typed_validate_cpu_span_in_windows(
  const os_memory_window *windows,
  uint32_t window_count,
  uintptr_t addr,
  size_t len,
  uint8_t req_access);

void os_platform_set_console_boot_clock_hold(bool enable);
void os_platform_release_console_boot_clock(void);
void os_platform_reset(void);
os_result os_dma_validate_cpu_span_access(uintptr_t addr,
                                          size_t len,
                                          uint8_t req_access);

#endif /* __DRIVERS_TYPED_CORE_INTERNAL_H */
