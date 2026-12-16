#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_IRQ_SMP_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_IRQ_SMP_H

#include <nuttx/sched.h>
#include <nuttx/typed/backend/sync.h>
#include <nuttx/typed/provider.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Provider-lifetime SMP IRQ dispatch & quiesce slot implementing a lock-free
 * ISR 2-bucket alternating-epoch Dekker (__ATOMIC_SEQ_CST) barrier:
 * - Zero-initialized storage starts with enabled == 0u (fail-closed).
 * - os_irq_smp_dispatch() is 100% lock-free in ISR and never touches sync_busy.
 * - os_irq_smp_synchronize() is thread-only, safe both after disable() AND
 *   while enabled == 1u (live sub-source abort without masking the IRQ line or
 *   livelocking under continuous unrelated interrupts).
 * - os_irq_smp_detach() disables, synchronizes all pre-existing ISRs, and ONLY
 *   then clears listener = NULL so concurrent attach() fails closed with OS_BUSY.
 */
typedef struct os_irq_smp_slot
{
  os_irq_listener *listener;
  uint32_t         inflight[2];
  uint32_t         epoch;
  uint8_t          enabled;
  uint8_t          sync_busy;
} os_irq_smp_slot;

static inline os_result os_irq_smp_attach(os_irq_smp_slot *slot,
                                          os_irq_listener *listener)
{
  os_irq_listener *expected = NULL;

  if (slot == NULL || listener == NULL || listener->on_irq == NULL)
    {
      os_result r = { OS_INVALID_ARGUMENT, OS_DOMAIN_PLATFORM, 0u, 0u };
      return r;
    }

  if (!__atomic_compare_exchange_n(&slot->listener, &expected, listener,
                                   false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
    {
      os_result r = { OS_BUSY, OS_DOMAIN_PLATFORM, 0u, 0u };
      return r;
    }

  return OS_RESULT_OK;
}

static inline void os_irq_smp_enable(os_irq_smp_slot *slot)
{
  if (slot != NULL)
    {
      __atomic_store_n(&slot->enabled, 1u, __ATOMIC_SEQ_CST);
    }
}

static inline void os_irq_smp_disable(os_irq_smp_slot *slot)
{
  if (slot != NULL)
    {
      __atomic_store_n(&slot->enabled, 0u, __ATOMIC_SEQ_CST);
    }
}

static inline void os_irq_smp_dispatch(os_irq_smp_slot *slot)
{
  uint32_t e;
  uint32_t idx;

  if (slot == NULL)
    {
      return;
    }

  for (; ; )
    {
      e = __atomic_load_n(&slot->epoch, __ATOMIC_SEQ_CST);
      idx = e & 1u;
      __atomic_fetch_add(&slot->inflight[idx], 1u, __ATOMIC_SEQ_CST);
      if (__atomic_load_n(&slot->epoch, __ATOMIC_SEQ_CST) == e)
        {
          break;
        }

      __atomic_fetch_sub(&slot->inflight[idx], 1u, __ATOMIC_RELEASE);
    }

  if (__atomic_load_n(&slot->enabled, __ATOMIC_SEQ_CST) != 0u)
    {
      os_irq_listener *l = __atomic_load_n(&slot->listener, __ATOMIC_SEQ_CST);
      if (l != NULL && l->on_irq != NULL)
        {
          l->on_irq(l);
        }
    }

  __atomic_fetch_sub(&slot->inflight[idx], 1u, __ATOMIC_RELEASE);
}

static inline void os_irq_smp_synchronize(os_irq_smp_slot *slot)
{
  uint32_t old_e;
  uint32_t old_idx;

  if (slot == NULL)
    {
      return;
    }

  for (; ; )
    {
      while (__atomic_load_n(&slot->sync_busy, __ATOMIC_RELAXED) != 0u)
        {
          os_typed_cpu_relax();
        }

      sched_lock();
      if (__atomic_exchange_n(&slot->sync_busy, 1u, __ATOMIC_ACQUIRE) == 0u)
        {
          break;
        }

      sched_unlock();
      os_typed_cpu_relax();
    }

  old_e = __atomic_load_n(&slot->epoch, __ATOMIC_RELAXED);
  old_idx = old_e & 1u;
  __atomic_store_n(&slot->epoch, old_e + 1u, __ATOMIC_SEQ_CST);
  while (__atomic_load_n(&slot->inflight[old_idx], __ATOMIC_SEQ_CST) != 0u)
    {
      os_typed_cpu_relax();
    }

  __atomic_store_n(&slot->sync_busy, 0u, __ATOMIC_RELEASE);
  sched_unlock();
}

static inline void os_irq_smp_detach(os_irq_smp_slot *slot)
{
  if (slot == NULL)
    {
      return;
    }

  __atomic_store_n(&slot->enabled, 0u, __ATOMIC_SEQ_CST);
  os_irq_smp_synchronize(slot);
  __atomic_store_n(&slot->listener, NULL, __ATOMIC_RELEASE);
}

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_IRQ_SMP_H */
