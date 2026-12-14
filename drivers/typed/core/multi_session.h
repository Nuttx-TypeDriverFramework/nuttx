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
  os_typed_registry    reg;        /* Device list + lock + resetting barrier + last_gen */
  os_typed_msess_slot *slots;      /* 1-based dynamic array (cap = 0, 8, 16, ..., 65535) */
  uint32_t             slot_cap;   /* Indices 1..slot_cap map to slots[i - 1u] */
  uint32_t             total_open; /* Total active sessions across all devices */
  uint16_t             free_head;  /* 1-based free slot head; 0 = full */
} os_typed_msess_registry;

#define OS_TYPED_MSESS_REGISTRY_INIT \
  { OS_TYPED_REGISTRY_INIT, NULL, 0u, 0u, 0u }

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
  bool      (*needs_reset_close)(struct os_typed_msess_dev *dev);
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
  uint8_t                   slot_state;     /* os_typed_slot_state; written only under reg->reg.lock */
  bool                      lock_ready;
  bool                      hw_quarantined; /* Sticky teardown-failure latch (__ATOMIC_ACQ/REL) */
} os_typed_msess_dev;

bool os_typed_msess_is_quarantined(const os_typed_msess_dev *dev);
void os_typed_msess_set_quarantined(os_typed_msess_dev *dev, bool quarantined);

typedef struct os_typed_msess_reg_ops
{
  os_result (*init_inplace)(os_typed_msess_dev *dev, os_typed_cb_ctx *ctx);
  void      (*destroy_inplace)(os_typed_msess_dev *dev, os_typed_cb_ctx *ctx);
  bool      (*is_busy_locked)(const os_typed_msess_dev *dev,
                              const os_typed_cb_ctx *ctx);
  os_result (*apply_locked)(os_typed_msess_dev *dev,
                            os_typed_cb_ctx *ctx,
                            bool is_rereg);
} os_typed_msess_reg_ops;

bool os_typed_msess_is_aborted_locked(const os_typed_msess_node *node,
                                      uint32_t start_abort_seq);

os_result os_typed_msess_register_or_update(
  os_typed_msess_registry *reg,
  os_typed_msess_dev *dev,
  const os_typed_msess_ops *sess_ops,
  uint32_t max_sessions,
  uint8_t domain,
  const os_typed_msess_reg_ops *reg_ops,
  os_typed_cb_ctx *ctx);

bool os_typed_msess_lookup_and_lock(os_typed_msess_registry *reg,
                                    uint32_t handle_u32,
                                    bool allow_unregistered,
                                    os_typed_msess_dev **out_dev,
                                    os_typed_msess_node **out_node,
                                    irqstate_t *out_rflags,
                                    irqstate_t *out_dflags);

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

/* Byte-sliced hw_lock runner for caller-pinned multi-session ops (crc/rng).
 * on_error_locked runs under msess->lock on all runner-originated terminations
 * (pre/post-acquire cancel [OS_CANCELLED], pre-acquire deadline expiry
 * [OS_TIMEOUT], hw_lock failure [OS_CANCELLED if cancelled, else res.code]),
 * and never for errors returned by step_locked().
 */
typedef struct os_typed_sliced_msess_ops
{
  os_typed_pi_lock *(*get_hw_lock)(os_typed_msess_dev *dev);
  os_result         (*step_locked)(os_typed_msess_dev *dev,
                                   os_typed_msess_node *node,
                                   os_typed_cb_ctx *ctx,
                                   os_deadline deadline,
                                   bool *out_done);
  void              (*on_error_locked)(os_typed_msess_dev *dev,
                                       uint16_t err_code);
} os_typed_sliced_msess_ops;

os_result os_typed_sliced_msess_run(os_typed_msess_dev *msess,
                                    os_typed_msess_node *node,
                                    uint32_t start_abort_seq,
                                    uint8_t domain,
                                    os_deadline deadline,
                                    const os_typed_sliced_msess_ops *ops,
                                    os_typed_cb_ctx *ctx);

/* Shared FIFO-gated multi-session base (first member of os_typed_shared_bus,
 * gfx2d, and jpeg). extra_check_locked runs under g->msess.lock right after
 * the registered/abort check both pre-enqueue and post-grant.
 */
typedef struct os_typed_msess_gate
{
  os_typed_msess_dev msess;
  os_typed_fifo_gate gate;
} os_typed_msess_gate;

typedef os_result (*os_typed_msess_gate_check_fn)(os_typed_msess_gate *g,
                                                  os_typed_msess_node *node,
                                                  bool post_grant);

os_result os_typed_msess_gate_acquire(
  os_typed_msess_gate *g,
  os_typed_msess_node *node,
  uint32_t start_abort_seq,
  os_deadline deadline,
  uint8_t domain,
  os_typed_msess_gate_check_fn extra_check_locked);
void os_typed_msess_gate_release(os_typed_msess_gate *g);
os_typed_waiter *os_typed_msess_gate_abort_session_locked(
  os_typed_msess_gate *g,
  os_typed_msess_node *node,
  bool *out_was_owner);

#endif /* __DRIVERS_TYPED_CORE_MULTI_SESSION_H */
