#ifndef __DRIVERS_TYPED_CORE_INTERNAL_H
#define __DRIVERS_TYPED_CORE_INTERNAL_H

#include <nuttx/irq.h>
#include <nuttx/mutex.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/sync.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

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

bool os_typed_irqs_disabled(void);
void *os_typed_malloc(size_t size);
void *os_typed_zalloc(size_t size);
void os_typed_free(void *ptr);
uint32_t os_typed_dma_align_bytes(void);
void os_typed_sem_post_n(sem_t *sem, uint32_t count);

/* Intrusive device registry */

typedef struct os_typed_reg_node
{
  struct os_typed_reg_node *next;
  uint16_t                  slot;
} os_typed_reg_node;

typedef struct os_typed_registry
{
  spinlock_t         lock;
  os_typed_reg_node *head;
  uint16_t           next_slot;
} os_typed_registry;

#ifdef __NuttX__
#  define OS_TYPED_REGISTRY_INIT { SP_UNLOCKED, NULL, 0u }
#else
#  define OS_TYPED_REGISTRY_INIT { { 0u }, NULL, 0u }
#endif

os_result os_typed_reg_add(os_typed_registry *reg, os_typed_reg_node *node);
os_typed_reg_node *os_typed_reg_find_locked(const os_typed_registry *reg,
                                            uint16_t slot);
os_typed_reg_node *os_typed_reg_find(os_typed_registry *reg, uint16_t slot);
os_typed_reg_node *os_typed_reg_reset(os_typed_registry *reg);

/* Universal exclusive session lifecycle with rollback-safe close */

typedef struct os_typed_session
{
  spinlock_t lock;
  sem_t      quiesce_sem;
  uint32_t   active_ops;
  uint32_t   abort_seq;
  uint16_t   slot;
  uint16_t   generation;
  uint16_t   quiesce_waiters;
  bool       open;
  bool       closing;
} os_typed_session;

os_result os_typed_session_init(os_typed_session *s, uint16_t slot);
void os_typed_session_destroy(os_typed_session *s);
os_result os_typed_session_try_open(os_typed_session *s,
                                    uint32_t *out_handle_u32,
                                    uint8_t domain);
os_result os_typed_session_acquire_op(os_typed_session *s,
                                      uint32_t handle_u32,
                                      uint8_t domain,
                                      bool allow_isr,
                                      uint32_t *out_abort_seq);
void os_typed_session_release_op(os_typed_session *s);
bool os_typed_session_try_enter_op_locked(os_typed_session *s);
uint32_t os_typed_session_leave_op_locked(os_typed_session *s);
void os_typed_session_notify_quiesce(os_typed_session *s,
                                     uint32_t wake_count);
bool os_typed_session_is_idle_locked(const os_typed_session *s);
os_result os_typed_session_abort(os_typed_session *s,
                                 uint32_t handle_u32,
                                 uint8_t domain);
os_result os_typed_session_begin_close(os_typed_session *s,
                                       uint32_t handle_u32,
                                       uint8_t domain);
void os_typed_session_cancel_close_locked(os_typed_session *s);
void os_typed_session_cancel_close(os_typed_session *s);
os_result os_typed_session_wait_quiesce(os_typed_session *s,
                                        os_deadline deadline,
                                        uint8_t domain);
void os_typed_session_finish_close(os_typed_session *s);

static inline bool os_typed_session_is_aborted_locked(
  const os_typed_session *s,
  uint32_t start_abort_seq)
{
  return s->closing || s->abort_seq != start_abort_seq;
}

/* Priority-inheritance timed mutual-exclusion lock (task-context owned).
 * Uses a binary sem_t (value=1, SEM_PRIO_INHERIT on NuttX) instead of mutex_t
 * because upstream NuttX sem_waitirq/sem_post leaves NXSEM_MBLOCKING_BIT
 * latched after a mutex_t timeout.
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
void os_typed_pi_lock_release(os_typed_pi_lock *l);

/* Self-contained UAF-proof listener slot (Detach -> Drain -> Install).
 * quiesce_sem is dedicated solely to callback drain; contending updaters
 * serialize on stack-local update_waiters to prevent wakeup token theft.
 */

typedef struct os_typed_listener_waiter os_typed_listener_waiter;

typedef struct os_typed_listener_slot
{
  sem_t                     quiesce_sem;
  os_typed_listener_waiter *update_waiters;
  uint16_t                  active_callbacks;
  uint16_t                  quiesce_waiters;
  bool                      updating;
} os_typed_listener_slot;

os_result os_typed_listener_slot_init(os_typed_listener_slot *slot);
void os_typed_listener_slot_destroy(os_typed_listener_slot *slot);
bool os_typed_listener_slot_enter_locked(os_typed_listener_slot *slot);
uint32_t os_typed_listener_slot_leave_locked(os_typed_listener_slot *slot);
void os_typed_listener_slot_notify_quiesce(os_typed_listener_slot *slot,
                                           uint32_t wake_count);
void os_typed_listener_slot_leave(os_typed_listener_slot *slot,
                                  spinlock_t *lock);
bool os_typed_listener_slot_is_idle_locked(
  const os_typed_listener_slot *slot);
os_result os_typed_listener_slot_wait_quiesce_locked(
  os_typed_listener_slot *slot,
  spinlock_t *lock,
  irqstate_t *flags_io,
  os_deadline deadline,
  uint8_t domain);
bool os_typed_listener_slot_begin_update(os_typed_listener_slot *slot,
                                         spinlock_t *lock,
                                         const bool *closing,
                                         const bool *resetting,
                                         irqstate_t *out_flags);
void os_typed_listener_slot_drain_locked(os_typed_listener_slot *slot,
                                         spinlock_t *lock,
                                         irqstate_t *io_flags);
void os_typed_listener_slot_end_update(os_typed_listener_slot *slot,
                                       spinlock_t *lock,
                                       irqstate_t flags);

/* Self-contained ISR-safe intrusive multi-watcher list with strict
 * Detach -> Drain (per-node callback_running, zero unrelated-watcher
 * starvation) and stack-local sentinel cursor batch iteration (uncapped
 * watcher count, zero void* callback context).
 */

#define OS_TYPED_WATCHER_BATCH 8u

typedef os_watcher_node os_typed_watcher_node;
typedef struct os_typed_watcher_waiter os_typed_watcher_waiter;

typedef struct os_typed_watcher_list
{
  os_typed_watcher_node   *head;
  os_typed_watcher_waiter *drain_waiters;
  uint32_t                 active_dispatches;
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

bool os_typed_ascii_ieq(const char *a, const char *b);
uint32_t os_typed_crc32_ieee_update(uint32_t crc,
                                    const uint8_t *data,
                                    size_t len);
uint32_t os_typed_crc32_ieee(const uint8_t *data, size_t len);

void os_platform_set_console_boot_clock_hold(bool enable);
void os_platform_release_console_boot_clock(void);
void os_platform_reset(void);

#endif /* __DRIVERS_TYPED_CORE_INTERNAL_H */
