#ifndef __DRIVERS_TYPED_CORE_MULTI_SESSION_H
#define __DRIVERS_TYPED_CORE_MULTI_SESSION_H

#include <drivers/typed/core/internal.h>
#include <stdbool.h>
#include <stdint.h>

struct os_typed_msess_dev;
struct os_typed_msess_node;

typedef struct os_typed_msess_slot
{
  struct os_typed_msess_dev  *dev;
  struct os_typed_msess_node *node;
  uint16_t                    generation; /* Single source of truth (1..65535; 0 = free) */
  uint16_t                    next_free;  /* 1-based free-list index; 0 = tail */
} os_typed_msess_slot;

typedef struct os_typed_msess_registry
{
  os_typed_registry    reg;        /* Device list + lock + resetting barrier */
  os_typed_msess_slot *slots;      /* 1-based dynamic array (cap = 0, 8, 16, ..., 65535) */
  uint32_t             slot_cap;   /* Indices 1..slot_cap map to slots[i - 1u] */
  uint32_t             total_open; /* Total active sessions across all devices */
  uint16_t             free_head;  /* 1-based free slot head; 0 = full */
  uint16_t             last_gen;   /* Monotonic generation seed across resets */
} os_typed_msess_registry;

#define OS_TYPED_MSESS_REGISTRY_INIT \
  { OS_TYPED_REGISTRY_INIT, NULL, 0u, 0u, 0u, 0u }

typedef enum os_typed_msess_state
{
  OS_TYPED_MSESS_OPEN    = 0u,
  OS_TYPED_MSESS_CLOSING = 1u
} os_typed_msess_state;

typedef enum os_typed_msess_timeout_policy
{
  OS_TYPED_MSESS_KEEP_CLOSING = 0u, /* crc/rng/gfx2d/jpeg: keep CLOSING for retry */
  OS_TYPED_MSESS_ROLLBACK     = 1u  /* rtc/spi/i2c: roll back to OPEN if registered */
} os_typed_msess_timeout_policy;

/* Must be embedded as the 1st member of family session structs
 * (_Static_assert(offsetof(T, base) == 0u)). Allocated via os_typed_zalloc
 * and released via os_typed_free.
 */
typedef struct os_typed_msess_node
{
  struct os_typed_msess_node *next;
  os_typed_drain_ref          ops;
  uint32_t                    abort_seq;
  uint16_t                    session_id; /* 1..65535 */
  os_typed_msess_state        state;
  bool                        close_in_progress;
} os_typed_msess_node;

typedef struct os_typed_msess_ops
{
  os_result (*on_first_open)(struct os_typed_msess_dev *dev,
                             os_typed_msess_node *first_node);
  void      (*on_last_close)(struct os_typed_msess_dev *dev);
  os_result (*can_open_locked)(struct os_typed_msess_dev *dev,
                               const os_typed_msess_node *cand);
  os_result (*can_close_locked)(struct os_typed_msess_dev *dev,
                                os_typed_msess_node *node);
  os_typed_waiter *(*on_abort_session_locked)(
    struct os_typed_msess_dev *dev,
    os_typed_msess_node *node,
    bool *out_need_post);
  void      (*on_abort_post)(struct os_typed_msess_dev *dev);
  void      (*on_reset_pass1_drain)(struct os_typed_msess_dev *dev);
  void      (*on_reset_destroy)(struct os_typed_msess_dev *dev);
  os_typed_msess_timeout_policy timeout_policy;
} os_typed_msess_ops;

typedef struct os_typed_msess_dev
{
  os_typed_reg_node         reg_node;
  spinlock_t                lock;
  os_typed_pi_lock          lifecycle_lock;
  os_typed_drain_ref        lifecycle_ref;
  os_typed_wait_queue       close_waiters;
  os_typed_msess_node      *sessions_head;
  const os_typed_msess_ops *ops;
  uint32_t                  open_count;
  uint32_t                  max_sessions; /* 0 = unlimited */
  uint8_t                   domain;
  bool                      registered;
  bool                      initialized;
  bool                      lock_ready;
} os_typed_msess_dev;

/* Intrusive base embedded in caller stack-local registration context (zero void*). */
typedef struct os_typed_msess_reg_ctx
{
  uint8_t _tag;
} os_typed_msess_reg_ctx;

typedef os_result (*os_typed_msess_update_fn)(os_typed_msess_dev *dev,
                                              os_typed_msess_reg_ctx *ctx);

static inline bool os_typed_msess_is_aborted_locked(
  const os_typed_msess_node *node,
  uint32_t start_abort_seq)
{
  return node == NULL ||
         node->state == OS_TYPED_MSESS_CLOSING ||
         node->abort_seq != start_abort_seq;
}

os_result os_typed_msess_register_or_update(
  os_typed_msess_registry *reg,
  os_typed_msess_dev *dev,
  const os_typed_msess_ops *ops,
  uint32_t max_sessions,
  uint8_t domain,
  os_typed_msess_update_fn update_locked_fn,
  os_typed_msess_reg_ctx *ctx);

/* On failure, caller_node remains owned by the caller (caller frees it). */
os_result os_typed_msess_open(os_typed_msess_registry *reg,
                              os_typed_msess_dev *dev,
                              os_typed_msess_node *caller_node,
                              uint32_t *out_handle_u32);

os_result os_typed_msess_acquire_op(os_typed_msess_registry *reg,
                                    uint32_t handle_u32,
                                    uint8_t domain,
                                    bool allow_isr,
                                    bool cancel_on_close,
                                    uint32_t *out_abort_seq,
                                    os_typed_msess_dev **out_dev,
                                    os_typed_msess_node **out_node);

void os_typed_msess_release_op(os_typed_msess_dev *dev,
                               os_typed_msess_node *node);

os_result os_typed_msess_abort(os_typed_msess_registry *reg,
                               uint32_t handle_u32,
                               uint8_t domain);

os_result os_typed_msess_close(os_typed_msess_registry *reg,
                               uint32_t handle_u32,
                               os_deadline deadline,
                               uint8_t domain);

void os_typed_msess_family_reset(os_typed_msess_registry *reg);

#endif /* __DRIVERS_TYPED_CORE_MULTI_SESSION_H */
