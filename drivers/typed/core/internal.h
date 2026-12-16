#ifndef __DRIVERS_TYPED_CORE_INTERNAL_H
#define __DRIVERS_TYPED_CORE_INTERNAL_H

#ifdef __NuttX__
#  include <nuttx/config.h>
#  include <limits.h>
#endif

#include <assert.h>
#include <nuttx/irq.h>
#include <nuttx/mutex.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/sync.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifndef DEBUGASSERT
#  define DEBUGASSERT(expr) assert(expr)
#endif

/* Strict ISO C11 static synchronization initializers across NuttX SMP/UP
 * spinlock/semaphore/mutex feature matrices and Host test builds.
 */
#if defined(CONFIG_SPINLOCK) && defined(CONFIG_TICKET_SPINLOCK)
#  define OS_TYPED_SPINLOCK_STATIC_INIT { 0u, 0u }
#elif !defined(__NuttX__)
#  define OS_TYPED_SPINLOCK_STATIC_INIT { 0u }
#else
#  define OS_TYPED_SPINLOCK_STATIC_INIT SP_UNLOCKED
#endif

#ifdef __NuttX__
#  ifdef CONFIG_CUSTOM_SEMAPHORE_MAXVALUE
#    define OS_TYPED_SEM_INIT_MAXVAL_ , .maxvalue = SEM_VALUE_MAX
#  else
#    define OS_TYPED_SEM_INIT_MAXVAL_
#  endif
#  ifdef CONFIG_PRIORITY_INHERITANCE
#    if CONFIG_SEM_PREALLOCHOLDERS > 0
#      define OS_TYPED_SEM_INIT_PI_ , .hhead = NULL
#    else
#      define OS_TYPED_SEM_INIT_PI_ , .holder = SEMHOLDER_INITIALIZER
#    endif
#  else
#    define OS_TYPED_SEM_INIT_PI_
#  endif
#  ifdef CONFIG_PRIORITY_PROTECT
#    define OS_TYPED_SEM_INIT_PP_ , .ceiling = 0u, .saved = 0u
#  else
#    define OS_TYPED_SEM_INIT_PP_
#  endif
#  define OS_TYPED_SEM_STATIC_INIT_RAW_(val_init, f) \
     { \
       .val = val_init, \
       .flags = (uint8_t)(f), \
       .waitlist = SEM_WAITLIST_INITIALIZER \
       OS_TYPED_SEM_INIT_MAXVAL_ \
       OS_TYPED_SEM_INIT_PI_ \
       OS_TYPED_SEM_INIT_PP_ \
     }
#  define OS_TYPED_SEM_STATIC_INIT(c, f) \
     OS_TYPED_SEM_STATIC_INIT_RAW_({ .semcount = (int32_t)(c) }, (f))
#  if defined(CONFIG_LIBC_MUTEX_BACKTRACE) && CONFIG_LIBC_MUTEX_BACKTRACE > 0
#    define OS_TYPED_MUTEX_STATIC_INIT \
       { \
         .sem = OS_TYPED_SEM_STATIC_INIT_RAW_( \
           { .mholder = NXSEM_NO_MHOLDER }, \
           SEM_TYPE_MUTEX | SEM_PRIO_INHERIT), \
         .backtrace = { NULL } \
       }
#  else
#    define OS_TYPED_MUTEX_STATIC_INIT \
       { \
         .sem = OS_TYPED_SEM_STATIC_INIT_RAW_( \
           { .mholder = NXSEM_NO_MHOLDER }, \
           SEM_TYPE_MUTEX | SEM_PRIO_INHERIT) \
       }
#  endif
#else
#  define OS_TYPED_SEM_STATIC_INIT(c, f) { { (uintptr_t)(c), 0u } }
#  define OS_TYPED_MUTEX_STATIC_INIT     NXMUTEX_INITIALIZER
#endif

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

static inline uint16_t os_handle_next_gen(uint16_t gen)
{
  uint16_t next = (uint16_t)(gen + 1u);
  return next == 0u ? 1u : next;
}

uint32_t os_typed_seq_bump_nonzero_u32_atomic(uint32_t *seq);

static inline uint32_t os_handle_pack(uint16_t slot, uint16_t gen)
{
  if (gen == 0u)
    {
      return 0u;
    }

  return ((uint32_t)gen << 16) | (uint32_t)slot;
}

bool os_handle_unpack(uint32_t raw,
                      uint16_t *out_slot,
                      uint16_t *out_gen);

os_result os_typed_norm_res(os_result res, uint8_t domain);

static inline uint32_t os_typed_sat_add_u32(uint32_t a, uint32_t b)
{
  return (b > UINT32_MAX - a) ? UINT32_MAX : (a + b);
}

size_t os_typed_next_pow2_size(size_t v);

static inline uint32_t os_typed_next_pow2_u32(uint32_t v)
{
  if (v > (UINT32_MAX / 2u + 1u))
    {
      return 0u;
    }

  return (uint32_t)os_typed_next_pow2_size((size_t)v);
}

bool os_typed_spans_overlap(uintptr_t a,
                            size_t a_len,
                            uintptr_t b,
                            size_t b_len);

os_deadline os_typed_poll_slice_deadline(os_deadline deadline,
                                         uint64_t slice_ns);

static inline bool os_typed_is_pow2_or_zero_u16(uint16_t v)
{
  return v == 0u || ((uint32_t)v & ((uint32_t)v - 1u)) == 0u;
}

bool os_typed_irqs_disabled(void);
bool os_typed_in_bad_thread_context(void);

void *os_typed_malloc(size_t size);
void *os_typed_zalloc(size_t size);
void os_typed_free(void *ptr);
void *os_typed_zalloc_aligned(size_t bytes, size_t align);
void os_typed_free_aligned(void *ptr);

void os_typed_force_wait_backoff(void);
void os_typed_mutex_lock_force(mutex_t *m);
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
  struct os_typed_waiter *next;      /* Queue link when linked; ready-list link when harvested */
  sem_t                   sem;       /* Stack-local SEM_PRIO_NONE; init/destroy outside lock */
  uintptr_t               tag;       /* Optional filter key; 0 = untagged */
  uint8_t                 outcome;   /* os_typed_wait_outcome; != NONE <=> harvested */
  bool                    linked;    /* true <=> currently linked in a queue or gate */
  uint8_t                 post_done; /* 1u (RELEASE) once os_typed_wq_post completes nxsem_post */
} os_typed_waiter;

typedef struct os_typed_wait_queue
{
  os_typed_waiter *head;
} os_typed_wait_queue;

static inline bool os_typed_waiter_is_harvested(const os_typed_waiter *w)
{
  return w != NULL && w->outcome != (uint8_t)OS_TYPED_WAIT_NONE;
}

static inline void os_typed_waiter_wait_post_done(const os_typed_waiter *w)
{
  if (w == NULL)
    {
      return;
    }

  while (__atomic_load_n(&w->post_done, __ATOMIC_ACQUIRE) == 0u)
    {
      os_typed_cpu_relax();
    }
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

static inline os_typed_waiter *os_typed_drain_harvest_all_locked(
  os_typed_drain_ref *ref,
  os_typed_wait_outcome outcome)
{
  return os_typed_wq_harvest_all_locked(&ref->waiters, outcome);
}

static inline void os_typed_drain_harvest_tag_locked(
  os_typed_drain_ref *ref,
  uintptr_t tag,
  bool match_equal,
  os_typed_wait_outcome outcome,
  os_typed_waiter **ready_head)
{
  os_typed_wq_harvest_tag_locked(&ref->waiters, tag, match_equal,
                                 outcome, ready_head);
}

static inline os_result os_typed_drain_wait_pred_deadline_locked(
  os_typed_drain_ref *ref,
  spinlock_t *lock,
  irqstate_t *flags_io,
  uintptr_t tag,
  os_typed_wait_pred_fn still_busy_locked,
  uintptr_t arg,
  os_deadline deadline,
  uint8_t domain)
{
  return os_typed_wq_wait_deadline_locked(&ref->waiters, lock, flags_io, tag,
                                          still_busy_locked, arg, deadline,
                                          domain);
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
  os_typed_wait_queue q;
  os_typed_waiter    *tail;
  uintptr_t           owner_tag;
  bool                locked;
} os_typed_fifo_gate;

struct os_typed_cb_ctx;
typedef os_result (*os_typed_fifo_gate_check_fn)(os_typed_fifo_gate *gate,
                                                 uintptr_t tag,
                                                 uint32_t check_arg,
                                                 bool post_grant);
typedef os_result (*os_typed_fifo_gate_check_ctx_fn)(
  os_typed_fifo_gate *gate,
  uintptr_t tag,
  struct os_typed_cb_ctx *ctx,
  bool post_grant);

void os_typed_fifo_gate_init(os_typed_fifo_gate *g);

static inline bool os_typed_fifo_gate_is_locked(const os_typed_fifo_gate *g)
{
  return g != NULL && g->locked;
}

os_result os_typed_fifo_gate_acquire(os_typed_fifo_gate *g,
                                     spinlock_t *lock,
                                     uintptr_t tag,
                                     uint32_t check_arg,
                                     os_deadline deadline,
                                     uint8_t domain,
                                     os_typed_fifo_gate_check_fn check_fn);
os_result os_typed_fifo_gate_acquire_ctx(
  os_typed_fifo_gate *g,
  spinlock_t *lock,
  uintptr_t tag,
  os_deadline deadline,
  uint8_t domain,
  os_typed_fifo_gate_check_ctx_fn check_fn,
  struct os_typed_cb_ctx *ctx);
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

typedef enum os_typed_slot_state
{
  OS_TYPED_SLOT_EMPTY   = 0u,
  OS_TYPED_SLOT_INITING = 1u,
  OS_TYPED_SLOT_READY   = 2u
} os_typed_slot_state;

/* Single neutral intrusive callback-context base across all core/ APIs. */
typedef struct os_typed_cb_ctx
{
  uint8_t _tag;
} os_typed_cb_ctx;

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
  os_typed_drain_ref  initing_ref;
  uint16_t            next_slot;
  uint16_t            last_gen;
  bool                resetting;
} os_typed_registry;

#define OS_TYPED_REGISTRY_INIT \
  { OS_TYPED_SPINLOCK_STATIC_INIT, NULL, { NULL }, { { NULL }, 0u }, 0u, 0u, false }

bool os_typed_dev_is_ready_acq(const uint8_t *slot_state);

bool os_typed_dev_is_inited_or_ready_acq(const uint8_t *slot_state);

bool os_typed_reg_is_resetting_locked(os_typed_wait_queue *q, uintptr_t arg);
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
  spinlock_t          lock;
  os_typed_wait_queue _quiesce_waiters; /* tag=0: ops==0; tag=1: full quiesce */
  uint32_t            active_ops;
  uint32_t            abort_seq;
  uint16_t            slot;
  uint16_t            generation;
  uint8_t             _state;           /* os_typed_session_state (0..3) */
  bool                _force_reset;
} os_typed_session;

typedef struct os_typed_dev_sync
{
  os_typed_reg_node reg_node;
  os_typed_session  session;
  uint8_t           slot_state;     /* Written only under reg->lock via __ATOMIC_RELEASE */
  bool              lock_ready;     /* Set once; preserved across family_reset */
  bool              hw_quarantined; /* Sticky teardown-failure latch (__ATOMIC_ACQ/REL) */
} os_typed_dev_sync;

bool os_typed_sync_is_quarantined(const os_typed_dev_sync *s);
void os_typed_sync_set_quarantined(os_typed_dev_sync *s, bool quarantined);

typedef struct os_typed_reg_ops
{
  os_result (*init_inplace)(os_typed_dev_sync *s, os_typed_cb_ctx *ctx);
  void      (*destroy_inplace)(os_typed_dev_sync *s, os_typed_cb_ctx *ctx);
  bool      (*is_busy_locked)(const os_typed_dev_sync *s,
                              const os_typed_cb_ctx *ctx);
  os_result (*apply_locked)(os_typed_dev_sync *s,
                            os_typed_cb_ctx *ctx,
                            bool is_rereg);
} os_typed_reg_ops;

static inline os_typed_session_state os_typed_session_state_locked(
  const os_typed_session *s)
{
  return s != NULL ? (os_typed_session_state)s->_state : OS_TYPED_SESS_CLOSED;
}

bool os_typed_session_accepts_user_io_locked(const os_typed_session *s);

bool os_typed_session_tracks_hw_locked(const os_typed_session *s);

bool os_typed_session_is_teardown_locked(const os_typed_session *s);

static inline bool os_typed_session_is_resetting_locked(
  const os_typed_session *s)
{
  return s != NULL && s->_force_reset;
}

bool os_typed_session_is_aborted_locked(const os_typed_session *s,
                                        uint32_t start_abort_seq);

void os_typed_session_destroy(os_typed_session *s);
bool os_typed_session_commit_open(os_typed_session *s);
void os_typed_session_abort_open(os_typed_session *s);
void os_typed_session_mark_force_reset_locked(os_typed_session *s);
os_result os_typed_session_acquire_op(os_typed_session *s,
                                      uint32_t handle_u32,
                                      uint8_t domain,
                                      bool allow_isr,
                                      uint32_t *out_abort_seq);
void os_typed_session_release_op(os_typed_session *s);
bool os_typed_session_try_enter_op_locked(os_typed_session *s);
os_typed_waiter *os_typed_session_leave_op_locked(os_typed_session *s);
typedef os_typed_waiter *(*os_typed_session_abort_hook_fn)(
  os_typed_session *sess,
  os_typed_cb_ctx *ctx);

os_result os_typed_session_abort(os_typed_session *sess,
                                 uint32_t handle_u32,
                                 uint8_t domain,
                                 os_typed_session_abort_hook_fn hook_locked,
                                 os_typed_cb_ctx *hook_ctx);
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
/* When deadline.monotonic_ns == 0u (OS_DEADLINE_IMMEDIATE), performs a
 * non-blocking nxsem_trywait() returning OS_BUSY on contention (OS_IO_ERROR
 * on unexpected errno). Any non-zero already-expired deadline returns
 * OS_TIMEOUT.
 */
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

bool os_typed_listener_slot_is_busy_locked(const os_typed_listener_slot *slot);

os_result os_typed_listener_slot_wait_quiesce_locked(
  os_typed_listener_slot *slot,
  spinlock_t *lock,
  irqstate_t *flags_io,
  os_deadline deadline,
  uint8_t domain);
void os_typed_listener_slot_drain_locked(os_typed_listener_slot *slot,
                                         spinlock_t *lock,
                                         irqstate_t *io_flags);

bool os_typed_session_try_enter_listener_locked(os_typed_session *s,
                                                os_typed_listener_slot *slot);
void os_typed_session_leave_listener(os_typed_session *s,
                                     os_typed_listener_slot *slot);

/* Capture both listener pointer and callback field while holding session.lock;
 * pair strictly with os_typed_session_{try_enter_listener_locked,leave_listener}
 * and test (dst_fn != NULL) before invoking outside the lock.
 */
#define OS_TYPED_LISTENER_SNAPSHOT(dst_cb, dst_fn, src_cb, fn_field) \
  do                                                                 \
    {                                                                \
      (dst_cb) = (src_cb);                                           \
      (dst_fn) = ((dst_cb) != NULL) ? (dst_cb)->fn_field : NULL;     \
    }                                                                \
  while (0)

/* =========================================================================
 * Registry + Session Combined Helpers (strict lock order: reg -> session)
 * =========================================================================
 */

typedef os_result (*os_typed_close_guard_fn)(os_typed_dev_sync *sync);
typedef os_typed_listener_slot *(*os_typed_listener_slot_fn)(
  os_typed_dev_sync *sync);
typedef os_typed_pi_lock *(*os_typed_ctrl_lock_fn)(os_typed_dev_sync *sync);

typedef struct os_typed_listener_update_ops
{
  os_typed_listener_slot_fn get_slot;
  os_result (*check_locked)(os_typed_dev_sync *s,
                            const os_typed_cb_ctx *ctx,
                            bool detach_only);
  void      (*detach_locked)(os_typed_dev_sync *s);
  void      (*install_locked)(os_typed_dev_sync *s, os_typed_cb_ctx *ctx);
  os_result (*post_change_unlocked)(os_typed_dev_sync *s,
                                    os_typed_cb_ctx *ctx);
} os_typed_listener_update_ops;

typedef os_typed_waiter *(*os_typed_reset_pass1_locked_fn)(
  os_typed_dev_sync *sync);
typedef void (*os_typed_reset_pass1_drain_fn)(os_typed_dev_sync *sync);
typedef void (*os_typed_reset_pass2_fn)(os_typed_dev_sync *sync);
typedef void (*os_typed_reset_post_fn)(void);

os_result os_typed_reg_register_or_update(os_typed_registry *reg,
                                          os_typed_dev_sync *sync,
                                          uint8_t domain,
                                          const os_typed_reg_ops *ops,
                                          os_typed_cb_ctx *ctx);
bool os_typed_reg_lookup_and_lock(os_typed_registry *reg,
                                  uint32_t handle_u32,
                                  uint16_t *out_slot,
                                  uint16_t *out_gen,
                                  os_typed_dev_sync **out_sync,
                                  irqstate_t *out_rflags,
                                  irqstate_t *out_sflags);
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
os_result os_typed_reg_enter_ctrl_op(os_typed_registry *reg,
                                     uint32_t handle_u32,
                                     uint8_t domain,
                                     os_typed_ctrl_lock_fn get_lock,
                                     os_deadline deadline,
                                     uint32_t *out_abort_seq,
                                     os_typed_dev_sync **out_sync);
os_result os_typed_reg_set_listener(os_typed_registry *reg,
                                    uint32_t handle_u32,
                                    uint8_t domain,
                                    uint32_t event_mask,
                                    uint32_t valid_mask,
                                    bool has_listener,
                                    const os_typed_listener_update_ops *ops,
                                    os_typed_cb_ctx *ctx);
void os_typed_reg_reset_pass1_drain(os_typed_dev_sync *sync,
                                    os_typed_listener_slot *slot);
void os_typed_reg_reset_pass2_destroy_listener(os_typed_dev_sync *sync,
                                               os_typed_listener_slot *slot);
void os_typed_reg_reset_two_pass(
  os_typed_registry *reg,
  os_typed_reset_pass1_locked_fn pass1_locked_fn,
  os_typed_reset_pass1_drain_fn pass1_drain_fn,
  os_typed_reset_pass2_fn pass2_fn,
  os_typed_reset_post_fn post_pass2_unlocked);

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
 * Misc Helpers
 * =========================================================================
 */

bool os_typed_ascii_ieq(const char *a, const char *b);
uint32_t os_typed_crc32_ieee_update(uint32_t crc,
                                    const uint8_t *data,
                                    size_t len);

#endif /* __DRIVERS_TYPED_CORE_INTERNAL_H */
