/* Strongly-typed zero-heap O(1) I/O multiplexing engine (os_waitset). */

#ifndef __INCLUDE_NUTTX_TYPED_WAITSET_H
#define __INCLUDE_NUTTX_TYPED_WAITSET_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Opaque caller-owned storage sizing:
 * - os_waitset:       64 B on 32-bit MCU (ILP32), 80 B on 64-bit Host (LP64/LLP64)
 * - os_waitset_entry: 40 B on 32-bit MCU (ILP32), 48 B on 64-bit Host (LP64/LLP64)
 */
#define OS_WAITSET_STORAGE_WORDS       (sizeof(uintptr_t) == 4u ? 8u : 10u)
#define OS_WAITSET_ENTRY_STORAGE_WORDS (sizeof(uintptr_t) == 4u ? 5u : 6u)

/* Event source kind:
 * - 1..255 mirror os_family_kind verbatim (e.g. OS_FAMILY_UART == 1u) so there
 *   is ZERO translation table and ZERO drift when new families are added.
 * - 0x100 (WAKE) is synthetic; 0x101 (SIGNAL) is attachable software signal.
 * - 0x102..0x0FFF are reserved and rejected by os_waitset_attach().
 * - 0x1000+ are reserved for caller-defined custom sources.
 */
typedef enum os_waitset_source_kind
{
  OS_WAITSET_SOURCE_NONE       = 0u,
  OS_WAITSET_SOURCE_WAKE       = 0x100u, /* Synthetic event from os_waitset_wake() */
  OS_WAITSET_SOURCE_SIGNAL     = 0x101u, /* Attached software signal entry */
  OS_WAITSET_SOURCE_CUSTOM_MIN = 0x1000u /* Caller-defined custom source kinds */
} os_waitset_source_kind;

_Static_assert(sizeof(os_waitset_source_kind) == 4u,
               "os_waitset_source_kind must be 4 bytes");

/* Synthetic event bit delivered with OS_WAITSET_SOURCE_WAKE */
typedef enum os_waitset_wake_event
{
  OS_WAITSET_EV_WAKE = 1u << 0
} os_waitset_wake_event;

/* Per-entry delivery behavior flags */
typedef enum os_waitset_flags
{
  OS_WAITSET_FLAG_NONE    = 0u,
  OS_WAITSET_FLAG_ONESHOT = 1u << 0 /* Auto-disarm on delivery; re-arm via os_waitset_rearm() */
} os_waitset_flags;

#define OS_WAITSET_FLAG_ALL ((uint32_t)OS_WAITSET_FLAG_ONESHOT)

_Static_assert(sizeof(os_waitset_flags) == 4u,
               "os_waitset_flags must be 4 bytes");

/* Caller-allocated zero-heap waitset object (opaque; init via os_waitset_init) */
typedef struct os_waitset
{
  _Alignas(8) uint64_t _priv[OS_WAITSET_STORAGE_WORDS];
} os_waitset;

_Static_assert(sizeof(uintptr_t) != 4u || sizeof(os_waitset) == 64u,
               "os_waitset must be 64 bytes on 32-bit targets");
_Static_assert(sizeof(uintptr_t) != 8u || sizeof(os_waitset) == 80u,
               "os_waitset must be 80 bytes on 64-bit targets");
_Static_assert(_Alignof(os_waitset) == 8u,
               "os_waitset must be 8-byte aligned");

/* Caller-allocated intrusive entry node (zero-init before first attach; never access _priv) */
typedef struct os_waitset_entry
{
  _Alignas(8) uint64_t _priv[OS_WAITSET_ENTRY_STORAGE_WORDS];
} os_waitset_entry;

_Static_assert(sizeof(uintptr_t) != 4u || sizeof(os_waitset_entry) == 40u,
               "os_waitset_entry must be 40 bytes on 32-bit targets");
_Static_assert(sizeof(uintptr_t) != 8u || sizeof(os_waitset_entry) == 48u,
               "os_waitset_entry must be 48 bytes on 64-bit targets");
_Static_assert(_Alignof(os_waitset_entry) == 8u,
               "os_waitset_entry must be 8-byte aligned");

/* Fixed 24-byte zero-padding output event record across ALL 32-bit & 64-bit ISAs.
 * 100% blittable for .NET NativeAOT P/Invoke and C OS_CONTAINER_OF recovery.
 */
typedef struct os_waitset_event
{
  _Alignas(8) uint64_t user_key;    /* Offset  0..7 : Caller opaque key (0 for SOURCE_WAKE) */
  uint32_t             events;      /* Offset  8..11: Lossless native family/user event mask */
  uint32_t             source_kind; /* Offset 12..15: os_family_kind or os_waitset_source_kind */
  os_waitset_entry    *entry;       /* Offset 16..19 (32b) / 16..23 (64b): NULL for SOURCE_WAKE */
#if UINTPTR_MAX == UINT32_MAX
  uint32_t             _entry_pad;  /* Offset 20..23 on 32-bit: always zero-filled */
#endif
} os_waitset_event;

_Static_assert(sizeof(os_waitset_event) == 24u,
               "os_waitset_event must be exact 24 bytes across all ISAs");
_Static_assert(_Alignof(os_waitset_event) == 8u,
               "os_waitset_event must be 8-byte aligned");
_Static_assert(offsetof(os_waitset_event, user_key) == 0u &&
               offsetof(os_waitset_event, events) == 8u &&
               offsetof(os_waitset_event, source_kind) == 12u &&
               offsetof(os_waitset_event, entry) == 16u,
               "os_waitset_event field offsets must be ABI-invariant");

/* O(1) ISR-safe diagnostic telemetry snapshot (exact 24 B, zero implicit padding) */
typedef struct os_waitset_state
{
  uint32_t bound_count;    /* Offset  0..3 : Currently attached entries */
  uint32_t ready_count;    /* Offset  4..7 : Entries currently queued in FIFO ready list */
  uint32_t active_waiters; /* Offset  8..11: Threads currently inside os_waitset_wait() */
  uint32_t signal_count;   /* Offset 12..15: Cumulative os_waitset_signal() calls (saturating) */
  uint32_t wake_count;     /* Offset 16..19: Cumulative os_waitset_wake() calls (saturating) */
  bool     wake_pending;   /* Offset 20    : True if an unconsumed wake event is latched */
  bool     aborted;        /* Offset 21    : True while latched abort barrier is active */
  uint8_t  reserved[2];    /* Offset 22..23: Explicit zero padding */
} os_waitset_state;

_Static_assert(sizeof(os_waitset_state) == 24u,
               "os_waitset_state must be exact 24 bytes");

/* Lifecycle (thread-only; destroy fails closed with OS_BUSY if bound_count > 0 or active_waiters > 0).
 * SMP Producer-Quiesce Contract: all direct os_waitset_signal() producers on
 * peer CPUs MUST be quiesced before os_waitset_detach() + os_waitset_destroy()
 * + freeing ws or its entries.
 */
os_result os_waitset_init(os_waitset *ws);
os_result os_waitset_destroy(os_waitset *ws);

/* Entry binding (thread-only; entry MUST be zero-initialized before first attach) */
os_result os_waitset_attach(os_waitset *ws,
                            os_waitset_entry *entry,
                            uint32_t source_kind,
                            uint64_t user_key,
                            uint32_t flags);
os_result os_waitset_detach(os_waitset_entry *entry);

/* Signaling & ONESHOT re-arm (100% ISR-safe and thread-safe, O(1), non-blocking;
 * callers MUST quiesce peer-CPU signal producers before detach + destroy + free)
 */
os_result os_waitset_signal(os_waitset_entry *entry, uint32_t events);
os_result os_waitset_rearm(os_waitset_entry *entry);

/* Multi-waiter FIFO event harvesting (thread-only; OS_OK strictly guarantees *out_count >= 1) */
os_result os_waitset_wait(os_waitset *ws,
                          os_waitset_event *out_events,
                          uint32_t max_events,
                          uint32_t *out_count,
                          os_deadline deadline);

/* Waitset-level wakeup, latched abort barrier & telemetry (100% ISR-safe and thread-safe) */
os_result os_waitset_wake(os_waitset *ws);
os_result os_waitset_abort(os_waitset *ws);
os_result os_waitset_reset_abort(os_waitset *ws);
os_result os_waitset_get_state(os_waitset *ws, os_waitset_state *out);

/* ===== Inline C convenience helpers (strictly after all external C prototypes) ===== */

/* Attach a software signal source (source_kind = OS_WAITSET_SOURCE_SIGNAL) */
static inline os_result os_waitset_attach_signal(os_waitset *ws,
                                                 os_waitset_entry *entry,
                                                 uint64_t user_key,
                                                 uint32_t flags)
{
  return os_waitset_attach(ws, entry, (uint32_t)OS_WAITSET_SOURCE_SIGNAL,
                           user_key, flags);
}

/* Emit events on an attached software signal source (C alias for exported os_waitset_signal) */
static inline os_result os_waitset_user_signal(os_waitset_entry *entry,
                                               uint32_t events)
{
  return os_waitset_signal(entry, events);
}

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_WAITSET_H */
