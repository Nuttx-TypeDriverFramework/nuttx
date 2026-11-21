#include "session_private.h"
#include "request_layout.h"
#include "publication_internal.h"
#include "../platform/memory_internal.h"

#include <limits.h>
#include <string.h>
#include <nuttx/irq.h>
#include <nuttx/sched.h>
#include <nuttx/typed/device.h>
#include <generated/typed/product_profile.h>

static struct os_request g_requests[OS_CFG_CORE_REQUESTS];
#if OS_CFG_CORE_REQUESTS > 0 && \
    OS_CFG_CORE_RELIABLE_RECIPIENTS_PER_REQUEST > 0
static os_subscription *g_request_receivers[OS_CFG_CORE_REQUESTS]
    [OS_CFG_CORE_RELIABLE_RECIPIENTS_PER_REQUEST];
#define TYPED_RECEIVERS_AT(index) g_request_receivers[index]
#else
#define TYPED_RECEIVERS_AT(index) NULL
#endif
static struct os_subscription g_subscriptions[OS_CFG_CORE_SUBSCRIPTIONS];
static struct typed_subscription_event g_events[OS_CFG_CORE_LOSSY_EVENTS];
static uint32_t g_reliable_deliveries_used;
static uint64_t g_next_event_batch = 1;
static uint64_t g_registry_event_overflow;
static os_request_id g_next_request_id = 1;
static pid_t g_dispatch_tid;
static pid_t g_engine_tid;
static bool g_dispatch_active;
static bool g_prefer_producer;
static sem_t g_engine_wake = SEM_INITIALIZER(0);
static sem_t g_dispatch_wake = SEM_INITIALIZER(0);
static sem_t g_release_changed[OS_CFG_CORE_REQUESTS];
static uint32_t g_release_waiters[OS_CFG_CORE_REQUESTS];
static bool g_release_changed_initialized;
static bool g_receipt_pending;

#ifdef CONFIG_TYPED_CORE_UART_HOSTED_TEST
extern void n1_probe_request_wait_blocking(void);
extern void n1_probe_terminal_before_changed_post(void);
extern void n1_probe_engine_before_final_unpin(os_request *request);
extern void n1_probe_engine_ready_query(void);
extern void n1_probe_release_wait_registered(void);
#endif

#ifdef CONFIG_TYPED_SPI_W25_HOSTED_TEST
extern void nspi_probe_before_admit(os_epoch expected_epoch);
#endif

static void typed_release_wake(uint32_t slot, uint32_t count)
{
  while (count-- > 0)
    {
      nxsem_post(&g_release_changed[slot]);
    }
}

os_result os_typed_request_worker_sems_init(void)
{
  uint32_t i;
  int ret = nxsem_init(&g_engine_wake, 0, 0);
  if (ret < 0)
    {
      return os_typed_result(OS_NO_MEMORY);
    }

  ret = nxsem_init(&g_dispatch_wake, 0, 0);
  if (ret < 0)
    {
      nxsem_destroy(&g_engine_wake);
      return os_typed_result(OS_NO_MEMORY);
    }

  if (!g_release_changed_initialized)
    {
      for (i = 0; i < OS_CFG_CORE_REQUESTS; i++)
        {
          if (nxsem_init(&g_release_changed[i], 0, 0) < 0)
            {
              while (i != 0)
                {
                  nxsem_destroy(&g_release_changed[--i]);
                }

              nxsem_destroy(&g_dispatch_wake);
              nxsem_destroy(&g_engine_wake);
              return os_typed_result(OS_NO_MEMORY);
            }
        }

      g_release_changed_initialized = true;
    }

  return os_typed_result(OS_OK);
}

void os_typed_request_worker_sems_destroy(void)
{
  nxsem_destroy(&g_dispatch_wake);
  nxsem_destroy(&g_engine_wake);
}

os_result os_typed_engine_wait(os_deadline deadline)
{
  return os_typed_wait_changed(&g_engine_wake, deadline);
}

void os_typed_engine_notify(void)
{
  nxsem_post(&g_engine_wake);
}

void os_typed_dispatch_notify(void)
{
  nxsem_post(&g_dispatch_wake);
}

void os_typed_dispatch_bind_tid(int32_t tid)
{
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  g_dispatch_tid = tid;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
}

void os_typed_engine_bind_tid(int32_t tid)
{
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  g_engine_tid = tid;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
}

bool os_typed_in_engine(void)
{
  return g_engine_tid > 0 && g_engine_tid == nxsched_gettid();
}

bool os_typed_request_runtime_drained(void)
{
  irqstate_t flags;
  uint32_t i;
  bool drained = true;

  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < OS_CFG_CORE_REQUESTS; i++)
    {
      drained &= g_requests[i].state == TYPED_REQUEST_FREE;
    }

  for (i = 0; i < OS_CFG_CORE_SUBSCRIPTIONS; i++)
    {
      drained &= g_subscriptions[i].state == TYPED_SUBSCRIPTION_FREE;
    }

  for (i = 0; i < OS_CFG_CORE_LOSSY_EVENTS; i++)
    {
      drained &= !g_events[i].used;
    }

  drained &= g_reliable_deliveries_used == 0 && !g_dispatch_active;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return drained;
}

os_result os_typed_request_sync_placement_check(void)
{
  os_result result = os_typed_internal_range_check(g_requests,
                                                   sizeof(g_requests));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(g_subscriptions,
                                          sizeof(g_subscriptions));
  if (result.code != OS_OK)
    {
      return result;
    }

#if OS_CFG_CORE_REQUESTS > 0 && \
    OS_CFG_CORE_RELIABLE_RECIPIENTS_PER_REQUEST > 0
  result = os_typed_internal_range_check(g_request_receivers,
                                          sizeof(g_request_receivers));
  if (result.code != OS_OK)
    {
      return result;
    }
#endif

  result = os_typed_internal_range_check(g_events, sizeof(g_events));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_engine_wake,
                                          sizeof(g_engine_wake));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(g_release_changed,
                                          sizeof(g_release_changed));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(g_release_waiters,
                                          sizeof(g_release_waiters));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_receipt_pending,
                                          sizeof(g_receipt_pending));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_prefer_producer,
                                          sizeof(g_prefer_producer));
  if (result.code != OS_OK)
    {
      return result;
    }

  return os_typed_internal_range_check(&g_dispatch_wake,
                                        sizeof(g_dispatch_wake));
}

os_result os_typed_dispatch_wait(os_deadline deadline)
{
  return os_typed_wait_changed(&g_dispatch_wake, deadline);
}

bool os_typed_in_dispatcher(void)
{
  return g_dispatch_tid > 0 && g_dispatch_tid == nxsched_gettid();
}

static uint16_t typed_retained(const os_request *request)
{
  return (request->borrow_active ? OS_RESULT_BUFFER_RETAINED : 0) |
         ((request->callback_pending || request->callback_running ||
           request->receiver_next != request->receiver_count) ?
          OS_RESULT_CONTEXT_RETAINED : 0);
}

static bool typed_callbacks_drained_locked(const os_request *request)
{
  return request->state == TYPED_REQUEST_TERMINAL &&
         !request->callback_pending && !request->callback_running &&
         request->receiver_next == request->receiver_count &&
         request->pins == 0;
}

static bool request_release_ready_locked(const os_request *request)
{
  return typed_callbacks_drained_locked(request) &&
         request->waiters == 0 &&
         g_release_waiters[request - g_requests] == 0;
}

static bool typed_receipt_maybe_pending_locked(const os_request *request)
{
  if (request->receipt_armed && request_release_ready_locked(request) &&
      !g_receipt_pending)
    {
      g_receipt_pending = true;
      return true;
    }

  return false;
}

struct request_release_claim
{
  void (*release)(void *);
  void *payload;
  struct os_session_core *session;
  os_typed_publication_frame *execution_frame;
};

static bool request_release_claim_locked(os_request *request,
                                         struct request_release_claim *claim)
{
  if (!request_release_ready_locked(request))
    {
      return false;
    }

  claim->release = request->payload_release;
  claim->payload = request->payload;
  claim->session = request->session;
  claim->execution_frame = request->execution_frame;
  request->state = TYPED_REQUEST_RELEASING;
  return true;
}

static void request_release_finalize(os_request *request,
                                     const struct request_release_claim *claim)
{
  irqstate_t flags;

  if (claim->release != NULL)
    {
      claim->release(claim->payload);
    }

  nxsem_destroy(&request->changed);
  os_typed_diag_request_released(claim->session);
  flags = spin_lock_irqsave(&g_typed_core_lock);
  memset(request, 0, sizeof(*request));
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  os_typed_publication_release(claim->execution_frame);
  os_typed_session_release_internal(claim->session);
}

static os_result typed_subscription_create(
    struct os_session_core *session, uint32_t event_mask,
    os_typed_subscription_delivery callback, void *context,
    os_result (*on_close)(void *), void (*destroy_context)(void *),
    uint32_t initial_state,
    os_subscription **out)
{
  os_subscription *slot = NULL;
  irqstate_t flags;
  uint32_t i;

  if (session == NULL || out == NULL || event_mask == 0 || callback == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (up_interrupt_context())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  if (!os_typed_workers_running())
    {
      return os_typed_result(OS_UNAVAILABLE);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (session->state != TYPED_SESSION_OPEN)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_UNAVAILABLE);
    }

  for (i = 0; i < OS_CFG_CORE_SUBSCRIPTIONS; i++)
    {
      if (g_subscriptions[i].state == TYPED_SUBSCRIPTION_FREE)
        {
          if (session->references == UINT32_MAX)
            {
              spin_unlock_irqrestore(&g_typed_core_lock, flags);
              return os_typed_result(OS_NO_MEMORY);
            }

          session->references++;
          g_subscriptions[i].state = TYPED_SUBSCRIPTION_RELEASING;
          g_subscriptions[i].event_mask = event_mask;
          g_subscriptions[i].session = session;
          g_subscriptions[i].callback = callback;
          g_subscriptions[i].on_close = on_close;
          g_subscriptions[i].destroy_context = destroy_context;
          g_subscriptions[i].context = context;
          slot = &g_subscriptions[i];
          break;
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (slot == NULL)
    {
      return os_typed_result(OS_NO_MEMORY);
    }

  nxsem_init(&slot->changed, 0, 0);
  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (session->state != TYPED_SESSION_OPEN)
    {
      slot->state = TYPED_SUBSCRIPTION_RELEASING;
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      nxsem_destroy(&slot->changed);
      flags = spin_lock_irqsave(&g_typed_core_lock);
      memset(slot, 0, sizeof(*slot));
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_session_release_internal(session);
      return os_typed_result(OS_UNAVAILABLE);
    }

  slot->state = initial_state;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  *out = slot;
  return os_typed_result(OS_OK);
}

os_result os_typed_subscription_create(
    struct os_session_core *session, uint32_t event_mask,
    os_typed_subscription_delivery callback, void *context,
    void (*destroy_context)(void *),
    os_subscription **out)
{
  return typed_subscription_create(session, event_mask, callback, context,
                                    NULL, destroy_context,
                                    TYPED_SUBSCRIPTION_ACTIVE, out);
}

os_result os_typed_subscription_create_armed(
    struct os_session_core *session, uint32_t event_mask,
    os_typed_subscription_delivery callback, void *context,
    os_result (*on_close)(void *context),
    void (*destroy_context)(void *context), os_subscription **out)
{
  return typed_subscription_create(session, event_mask, callback, context,
                                    on_close, destroy_context,
                                    TYPED_SUBSCRIPTION_ARMED, out);
}

os_result os_registry_subscribe(uint32_t event_mask,
                                os_registry_callback callback, void *context,
                                os_subscription **out)
{
  os_subscription *slot = NULL;
  irqstate_t flags;
  uint32_t i;

  if (out == NULL || callback == NULL || event_mask == 0 ||
      (event_mask & ~0x0fu) != 0)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  if (!os_typed_workers_running() || os_typed_registry_gate_is_closed())
    {
      return os_typed_result(OS_UNAVAILABLE);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < OS_CFG_CORE_SUBSCRIPTIONS; i++)
    {
      if (g_subscriptions[i].state == TYPED_SUBSCRIPTION_FREE)
        {
          slot = &g_subscriptions[i];
          slot->state = TYPED_SUBSCRIPTION_RELEASING;
          slot->event_mask = event_mask;
          slot->registry_callback = callback;
          slot->context = context;
          break;
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (slot == NULL)
    {
      return os_typed_result(OS_NO_MEMORY);
    }

  nxsem_init(&slot->changed, 0, 0);
  flags = spin_lock_irqsave(&g_typed_core_lock);
  slot->state = TYPED_SUBSCRIPTION_ACTIVE;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  *out = slot;
  return os_typed_result(OS_OK);
}

os_result os_typed_registry_emit_event(const os_registry_event *event)
{
  uint32_t needed = 0;
  uint32_t free_slots = 0;
  uint32_t i;
  uint32_t j = 0;
  uint32_t mask;
  irqstate_t flags;

  if (event == NULL || event->event_kind == 0 || event->event_kind > 4)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  mask = 1u << (event->event_kind - 1);
  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < OS_CFG_CORE_SUBSCRIPTIONS; i++)
    {
      if (g_subscriptions[i].state == TYPED_SUBSCRIPTION_ACTIVE &&
          g_subscriptions[i].registry_callback != NULL &&
          (g_subscriptions[i].event_mask & mask) != 0)
        {
          needed++;
        }
    }

  for (i = 0; i < OS_CFG_CORE_LOSSY_EVENTS; i++)
    {
      free_slots += !g_events[i].used;
    }

  if (needed > free_slots)
    {
      if (g_registry_event_overflow != UINT64_MAX)
        {
          g_registry_event_overflow++;
        }

      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_NO_MEMORY);
    }

  for (i = 0; i < OS_CFG_CORE_SUBSCRIPTIONS; i++)
    {
      if (g_subscriptions[i].state != TYPED_SUBSCRIPTION_ACTIVE ||
          g_subscriptions[i].registry_callback == NULL ||
          (g_subscriptions[i].event_mask & mask) == 0)
        {
          continue;
        }

      while (g_events[j].used)
        {
          j++;
        }

      g_events[j].used = true;
      g_events[j].ready = true;
      g_events[j].subscription = &g_subscriptions[i];
      g_events[j].registry_event = *event;
      g_events[j].event = &g_events[j].registry_event;
      g_subscriptions[i].pending++;
      j++;
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (needed != 0)
    {
      nxsem_post(&g_dispatch_wake);
    }

  return os_typed_result(OS_OK);
}

uint64_t os_typed_registry_event_overflow_count(void)
{
  irqstate_t flags;
  uint64_t count;

  flags = spin_lock_irqsave(&g_typed_core_lock);
  count = g_registry_event_overflow;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return count;
}

os_result os_typed_subscription_activate(os_subscription *subscription)
{
  irqstate_t flags;

  if (subscription == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (subscription->state != TYPED_SUBSCRIPTION_ARMED ||
      subscription->session->state != TYPED_SESSION_OPEN)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_UNAVAILABLE);
    }

  subscription->state = TYPED_SUBSCRIPTION_ACTIVE;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_subscription_publish(os_subscription *subscription,
                                         const void *event,
                                         void (*release_event)(const void *))
{
  irqstate_t flags;
  uint32_t i;

  if (subscription == NULL || event == NULL || release_event == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (subscription->state != TYPED_SUBSCRIPTION_ACTIVE)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_UNAVAILABLE);
    }

  for (i = 0; i < OS_CFG_CORE_LOSSY_EVENTS; i++)
    {
      if (!g_events[i].used)
        {
          g_events[i].used = true;
          g_events[i].ready = true;
          g_events[i].subscription = subscription;
          g_events[i].event = event;
          g_events[i].release_event = release_event;
          subscription->pending++;
          subscription->session->callback_pending++;
          os_typed_diag_callback_added_locked(
              subscription->session);
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          nxsem_post(&g_dispatch_wake);
          return os_typed_result(OS_OK);
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_NO_MEMORY);
}

static os_result typed_subscription_prepare(
    struct os_session_core *target_session,
    os_device_id device_id, os_epoch epoch, os_family_id family_id,
    uint32_t event_mask, const void *event,
    os_result (*retain_event)(const void *, const void **),
    void (*release_event)(const void *), uint64_t *out_batch)
{
  uint32_t i;
  uint32_t j;
  uint32_t needed = 0;
  uint32_t free_slots = 0;
  uint64_t batch;
  irqstate_t flags;
  os_result result;
  const void *owned;

  if (out_batch == NULL || device_id == 0 || epoch == 0 ||
      family_id == 0 || event_mask == 0 ||
      event == NULL || retain_event == NULL || release_event == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out_batch = 0;
  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < OS_CFG_CORE_SUBSCRIPTIONS; i++)
    {
      if (g_subscriptions[i].state == TYPED_SUBSCRIPTION_ACTIVE &&
          (target_session != NULL ?
           g_subscriptions[i].session == target_session :
           (g_subscriptions[i].session != NULL &&
            g_subscriptions[i].session->device_id == device_id &&
            g_subscriptions[i].session->epoch == epoch &&
            g_subscriptions[i].session->family_id == family_id)) &&
          (g_subscriptions[i].event_mask & event_mask) != 0)
        {
          needed++;
        }
    }

  for (i = 0; i < OS_CFG_CORE_LOSSY_EVENTS; i++)
    {
      free_slots += !g_events[i].used;
    }

  if (needed > free_slots)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_NO_MEMORY);
    }

  if (needed == 0)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_OK);
    }

  batch = g_next_event_batch++;
  if (g_next_event_batch == 0)
    {
      g_next_event_batch = 1;
    }

  j = 0;
  for (i = 0; i < OS_CFG_CORE_SUBSCRIPTIONS; i++)
    {
      if (g_subscriptions[i].state != TYPED_SUBSCRIPTION_ACTIVE ||
          (target_session != NULL ?
           g_subscriptions[i].session != target_session :
           (g_subscriptions[i].session == NULL ||
            g_subscriptions[i].session->device_id != device_id ||
            g_subscriptions[i].session->epoch != epoch ||
            g_subscriptions[i].session->family_id != family_id)) ||
          (g_subscriptions[i].event_mask & event_mask) == 0)
        {
          continue;
        }

      while (g_events[j].used)
        {
          j++;
        }

      g_events[j].used = true;
      g_events[j].ready = false;
      g_events[j].batch_id = batch;
      g_events[j].subscription = &g_subscriptions[i];
      g_events[j].release_event = release_event;
      g_subscriptions[i].pending++;
      g_subscriptions[i].session->callback_pending++;
      os_typed_diag_callback_added_locked(
          g_subscriptions[i].session);
      j++;
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  for (i = 0; i < OS_CFG_CORE_LOSSY_EVENTS; i++)
    {
      if (g_events[i].used && g_events[i].batch_id == batch)
        {
          result = retain_event(event, &owned);
          if (result.code != OS_OK)
            {
              break;
            }

          flags = spin_lock_irqsave(&g_typed_core_lock);
          g_events[i].event = owned;
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
        }
    }

  if (i != OS_CFG_CORE_LOSSY_EVENTS)
    {
      os_typed_subscription_cancel_batch(batch);
      return result;
    }

  *out_batch = batch;
  return os_typed_result(OS_OK);
}

os_result os_typed_subscription_prepare_device(
    os_device_id device_id, os_epoch epoch, os_family_id family_id,
    uint32_t event_mask, const void *event,
    os_result (*retain_event)(const void *, const void **),
    void (*release_event)(const void *), uint64_t *out_batch)
{
  return typed_subscription_prepare(NULL, device_id, epoch, family_id,
                                     event_mask, event, retain_event,
                                     release_event, out_batch);
}

os_result os_typed_subscription_prepare_session(
    struct os_session_core *session, uint32_t event_mask,
    const void *event,
    os_result (*retain_event)(const void *, const void **),
    void (*release_event)(const void *), uint64_t *out_batch)
{
  if (session == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  return typed_subscription_prepare(session, session->device_id,
                                     session->epoch, session->family_id,
                                     event_mask, event, retain_event,
                                     release_event, out_batch);
}

os_result os_typed_subscription_commit_batch(uint64_t batch)
{
  irqstate_t flags;
  uint32_t i;
  bool found = false;

  if (batch == 0)
    {
      return os_typed_result(OS_OK);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < OS_CFG_CORE_LOSSY_EVENTS; i++)
    {
      if (g_events[i].used && g_events[i].batch_id == batch)
        {
          found = true;
          if (g_events[i].ready || g_events[i].event == NULL)
            {
              spin_unlock_irqrestore(&g_typed_core_lock, flags);
              return os_typed_result(OS_INVALID_CONTEXT);
            }
        }
    }

  if (!found)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_NOT_FOUND);
    }

  for (i = 0; i < OS_CFG_CORE_LOSSY_EVENTS; i++)
    {
      if (g_events[i].used && g_events[i].batch_id == batch)
        {
          g_events[i].ready = true;
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  nxsem_post(&g_dispatch_wake);
  return os_typed_result(OS_OK);
}

os_result os_typed_subscription_cancel_batch(uint64_t batch)
{
  irqstate_t flags;
  uint32_t i;
  bool found = false;
  const void *owned;
  void (*release_event)(const void *);
  os_subscription *sub;

  if (batch == 0)
    {
      return os_typed_result(OS_OK);
    }

  for (i = 0; i < OS_CFG_CORE_LOSSY_EVENTS; i++)
    {
      flags = spin_lock_irqsave(&g_typed_core_lock);
      if (!g_events[i].used || g_events[i].batch_id != batch)
        {
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          continue;
        }

      if (g_events[i].ready || g_events[i].running)
        {
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_BUSY);
        }

      found = true;
      owned = g_events[i].event;
      release_event = g_events[i].release_event;
      sub = g_events[i].subscription;
      memset(&g_events[i], 0, sizeof(g_events[i]));
      sub->pending--;
      sub->session->callback_pending--;
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      if (owned != NULL)
        {
          release_event(owned);
        }

      nxsem_post(&sub->changed);
      nxsem_post(&sub->session->changed);
      os_typed_diag_callback_done(sub->session);
    }

  return os_typed_result(found ? OS_OK : OS_NOT_FOUND);
}

os_result os_typed_subscription_publish_device(
    os_device_id device_id, os_epoch epoch, os_family_id family_id,
    uint32_t event_mask, const void *event,
    os_result (*retain_event)(const void *, const void **),
    void (*release_event)(const void *))
{
  uint64_t batch;
  os_result result = os_typed_subscription_prepare_device(
      device_id, epoch, family_id, event_mask, event, retain_event,
      release_event, &batch);
  if (result.code != OS_OK)
    {
      return result;
    }

  return os_typed_subscription_commit_batch(batch);
}

os_result os_typed_subscription_publish_session(
    struct os_session_core *session, uint32_t event_mask,
    const void *event,
    os_result (*retain_event)(const void *, const void **),
    void (*release_event)(const void *))
{
  uint64_t batch;
  os_result result = os_typed_subscription_prepare_session(
      session, event_mask, event, retain_event, release_event, &batch);
  if (result.code != OS_OK)
    {
      return result;
    }

  return os_typed_subscription_commit_batch(batch);
}

os_result os_subscription_close(os_subscription *subscription,
                                 os_deadline deadline)
{
  irqstate_t flags;
  os_result result;
  os_result (*on_close)(void *);
  void *context;

  if (subscription == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  for (;;)
    {
      flags = spin_lock_irqsave(&g_typed_core_lock);
      if (subscription->state == TYPED_SUBSCRIPTION_FREE ||
          subscription->state == TYPED_SUBSCRIPTION_RELEASING)
        {
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_INVALID_ARGUMENT);
        }

      if (subscription->state == TYPED_SUBSCRIPTION_ACTIVE ||
          subscription->state == TYPED_SUBSCRIPTION_ARMED)
        {
          subscription->state = TYPED_SUBSCRIPTION_DRAINING;
        }

      on_close = subscription->detached ? NULL : subscription->on_close;
      context = subscription->context;
      if (on_close != NULL)
        {
          if (subscription->detaching)
            {
              spin_unlock_irqrestore(&g_typed_core_lock, flags);
              return os_typed_result(OS_BUSY);
            }

          subscription->detaching = true;
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          result = on_close(context);
          flags = spin_lock_irqsave(&g_typed_core_lock);
          subscription->detaching = false;
          if (result.code != OS_OK)
            {
              spin_unlock_irqrestore(&g_typed_core_lock, flags);
              return result;
            }

          subscription->detached = true;
        }

      if (subscription->pending == 0)
        {
          subscription->state = TYPED_SUBSCRIPTION_INACTIVE;
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_OK);
        }

      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      result = os_typed_wait_changed(&subscription->changed, deadline);
      if (result.code != OS_OK)
        {
          result.flags = OS_RESULT_CONTEXT_RETAINED;
          return result;
        }
    }
}

os_result os_subscription_release(os_subscription *subscription)
{
  void (*destroy_context)(void *);
  void *context;
  struct os_session_core *session;
  irqstate_t flags;

  if (subscription == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (subscription->state != TYPED_SUBSCRIPTION_INACTIVE ||
      subscription->pending != 0 || subscription->management_pins != 0)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  subscription->state = TYPED_SUBSCRIPTION_RELEASING;
  destroy_context = subscription->destroy_context;
  context = subscription->context;
  session = subscription->session;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  nxsem_destroy(&subscription->changed);
  if (destroy_context != NULL)
    {
      destroy_context(context);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  memset(subscription, 0, sizeof(*subscription));
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (session != NULL)
    {
      os_typed_session_release_internal(session);
    }
  return os_typed_result(OS_OK);
}

void os_typed_subscription_close_session(struct os_session_core *session)
{
  irqstate_t flags;
  uint32_t i;

  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < OS_CFG_CORE_SUBSCRIPTIONS; i++)
    {
      if (g_subscriptions[i].session == session &&
          (g_subscriptions[i].state == TYPED_SUBSCRIPTION_ACTIVE ||
           g_subscriptions[i].state == TYPED_SUBSCRIPTION_ARMED))
        {
          g_subscriptions[i].state = TYPED_SUBSCRIPTION_DRAINING;
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
}

os_result os_typed_subscription_drain_session(struct os_session_core *session,
                                               os_deadline deadline)
{
  uint32_t i;
  os_result result;
  irqstate_t flags;
  bool need_close;

  for (i = 0; i < OS_CFG_CORE_SUBSCRIPTIONS; i++)
    {
      flags = spin_lock_irqsave(&g_typed_core_lock);
      need_close = g_subscriptions[i].session == session &&
          (g_subscriptions[i].state == TYPED_SUBSCRIPTION_ACTIVE ||
           g_subscriptions[i].state == TYPED_SUBSCRIPTION_ARMED ||
           g_subscriptions[i].state == TYPED_SUBSCRIPTION_DRAINING);
      if (need_close)
        {
          g_subscriptions[i].state = TYPED_SUBSCRIPTION_DRAINING;
          g_subscriptions[i].management_pins++;
        }

      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      if (need_close)
        {
          result = os_subscription_close(&g_subscriptions[i], deadline);
          flags = spin_lock_irqsave(&g_typed_core_lock);
          g_subscriptions[i].management_pins--;
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          if (result.code != OS_OK)
            {
              return result;
            }
        }
    }

  return os_typed_result(OS_OK);
}

static void typed_wake(struct os_request *request, uint32_t count)
{
  while (count-- > 0)
    {
      nxsem_post(&request->changed);
    }
}

os_result os_typed_request_admit(struct os_session_core *session,
                                 uint32_t family_operation,
                                 uint32_t reliable_event_mask,
                                 os_epoch expected_epoch,
                                 const os_submit_options *options,
                                 bool borrows_buffer,
                                 os_typed_delivery completion,
                                 void *completion_context,
                                 os_request **out)
{
  struct os_request *request = NULL;
  irqstate_t flags;
  uint32_t i;
  os_result gate_result;
  uint32_t receivers = 0;
  os_typed_publication_frame *execution_frame = NULL;
  os_epoch execution_epoch;

  if (out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (up_interrupt_context())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  if (!os_typed_workers_running())
    {
      return os_typed_result(OS_UNAVAILABLE);
    }

  if (session == NULL || options == NULL || family_operation == 0)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (options->abi.abi_size < sizeof(*options) ||
      options->abi.abi_major != 1)
    {
      return os_typed_result(OS_VERSION_MISMATCH);
    }

  if (options->reserved != 0 || options->flags != 0 ||
      options->priority > OS_CFG_CORE_ALLOWED_PRIORITY_MAX ||
      options->buffer_policy > OS_BUFFER_COPY_TX ||
      (options->buffer_policy == OS_BUFFER_COPY_TX && borrows_buffer))
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (options->deadline.monotonic_ns != UINT64_MAX &&
      options->deadline.monotonic_ns <= os_typed_now_ns())
    {
      return os_typed_result(OS_TIMEOUT);
    }

  gate_result = os_typed_session_execution_acquire(session,
      &execution_frame, &execution_epoch);
  if (gate_result.code != OS_OK)
    {
      return gate_result;
    }

  if (expected_epoch != 0 && execution_epoch != expected_epoch)
    {
      os_typed_publication_release(execution_frame);
      return os_typed_result(OS_REMOVED);
    }

#ifdef CONFIG_TYPED_SPI_W25_HOSTED_TEST
  if (expected_epoch != 0)
    {
      nspi_probe_before_admit(expected_epoch);
    }
#endif

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (g_next_request_id == 0)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_publication_release(execution_frame);
      return os_typed_result(OS_NO_MEMORY);
    }

  if (session->state != TYPED_SESSION_OPEN)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_publication_release(execution_frame);
      return os_typed_result(OS_UNAVAILABLE);
    }

  gate_result = os_typed_registry_request_allowed_locked(
      session, execution_frame, expected_epoch);
  if (gate_result.code != OS_OK)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_publication_release(execution_frame);
      return gate_result;
    }

  for (i = 0; i < OS_CFG_CORE_SUBSCRIPTIONS; i++)
    {
      if (g_subscriptions[i].state == TYPED_SUBSCRIPTION_ACTIVE &&
          g_subscriptions[i].session == session &&
          (g_subscriptions[i].event_mask & reliable_event_mask) != 0)
        {
          receivers++;
        }
    }

  if (receivers + (completion != NULL) >
      OS_CFG_CORE_RELIABLE_RECIPIENTS_PER_REQUEST ||
      g_reliable_deliveries_used + receivers + (completion != NULL) >
      OS_CFG_CORE_RELIABLE_DELIVERIES)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_publication_release(execution_frame);
      return os_typed_result(OS_NO_MEMORY);
    }

  if (session->references == UINT32_MAX)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_publication_release(execution_frame);
      return os_typed_result(OS_NO_MEMORY);
    }

  for (i = 0; i < OS_CFG_CORE_REQUESTS; i++)
    {
      if (g_requests[i].state == TYPED_REQUEST_FREE)
        {
          gate_result = os_typed_registry_request_claim_locked(
              session, execution_frame);
          if (gate_result.code != OS_OK)
            {
              spin_unlock_irqrestore(&g_typed_core_lock, flags);
              os_typed_publication_release(execution_frame);
              return gate_result;
            }

          request = &g_requests[i];
          request->receivers = TYPED_RECEIVERS_AT(i);
          request->state = TYPED_REQUEST_SUBMITTED;
          request->id = g_next_request_id++;

          request->family_operation = family_operation;
          request->operation_deadline = options->deadline;
          request->session = session;
          request->execution_frame = execution_frame;
          session->references++;
          request->device_id = session->device_id;
          request->epoch = execution_epoch;
          request->borrow_active = borrows_buffer;
          request->completion = completion;
          request->completion_context = completion_context;
          request->callback_pending = completion != NULL;
          request->receiver_count = 0;
          request->receiver_next = 0;
          for (uint32_t j = 0; j < OS_CFG_CORE_SUBSCRIPTIONS; j++)
            {
              if (g_subscriptions[j].state == TYPED_SUBSCRIPTION_ACTIVE &&
                  g_subscriptions[j].session == session &&
                  (g_subscriptions[j].event_mask &
                   reliable_event_mask) != 0)
                {
                  request->receivers[request->receiver_count++] =
                      &g_subscriptions[j];
                  g_subscriptions[j].pending++;
                  session->callback_pending++;
                }
            }

          g_reliable_deliveries_used +=
              request->receiver_count + (completion != NULL);
          os_typed_diag_request_admitted_locked(
              session,
              request->receiver_count + (completion != NULL));
          request->pins = 0;
          request->worker_queued = false;
          request->worker_pending = false;
          request->worker_running = false;
          request->result.completion.abi.abi_size = sizeof(os_request_result);
          request->result.completion.abi.abi_major = 1;
          request->result.completion.abi.abi_minor = 0;
          request->result.completion.request_id = request->id;
          request->result.family_operation = family_operation;
          os_typed_session_request_added(session, completion != NULL);
          break;
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (request == NULL)
    {
      os_typed_publication_release(execution_frame);
      return os_typed_result(OS_NO_MEMORY);
    }

  nxsem_init(&request->changed, 0, 0);
  *out = request;
  nxsem_post(&g_engine_wake);
  return os_typed_result(OS_OK);
}

os_request_id os_typed_request_id(const os_request *request)
{
  return request == NULL ? 0 : request->id;
}

os_result os_typed_request_lookup(os_request_id id, os_family_id family_id,
                                  os_request **out)
{
  irqstate_t flags;
  uint32_t i;

  if (out == NULL || id == 0 || family_id == 0)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < OS_CFG_CORE_REQUESTS; i++)
    {
      if (g_requests[i].state != TYPED_REQUEST_FREE &&
          g_requests[i].id == id)
        {
          if (g_requests[i].session->family_id != family_id)
            {
              spin_unlock_irqrestore(&g_typed_core_lock, flags);
              return os_typed_result(OS_TYPE_MISMATCH);
            }

          if (g_requests[i].state == TYPED_REQUEST_TERMINAL ||
              g_requests[i].state == TYPED_REQUEST_RELEASING)
            {
              spin_unlock_irqrestore(&g_typed_core_lock, flags);
              return os_typed_result(OS_NOT_FOUND);
            }

          g_requests[i].pins++;
          *out = &g_requests[i];
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_OK);
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_NOT_FOUND);
}

os_result os_typed_request_unpin(os_request *request)
{
  irqstate_t flags;
  uint32_t release_slot = UINT32_MAX;
  uint32_t release_count = 0;
  bool notify_receipt = false;

  if (request == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (request->pins == 0)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  request->pins--;
  if (request->pins == 0 && request->state == TYPED_REQUEST_TERMINAL)
    {
      uint32_t slot = (uint32_t)(request - g_requests);
      if (g_release_waiters[slot] != 0)
        {
          release_slot = slot;
          release_count = g_release_waiters[slot];
        }

      notify_receipt = typed_receipt_maybe_pending_locked(request);
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (release_slot != UINT32_MAX)
    {
      typed_release_wake(release_slot, release_count);
    }

  if (notify_receipt)
    {
      os_typed_engine_notify();
    }

  return os_typed_result(OS_OK);
}

os_result os_typed_engine_pump_once(void)
{
  os_request *request = NULL;
  void (*worker)(void *);
  void *context;
  os_backend_drain_resume resume = NULL;
  void *receipt_context = NULL;
  struct request_release_claim release_claim;
  irqstate_t flags;
  uint32_t i;
  uint32_t release_slot = UINT32_MAX;
  uint32_t release_count = 0;
  uint64_t now = os_typed_now_ns();
  bool notify_receipt;

  if (!os_typed_in_engine())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

#ifdef CONFIG_TYPED_CORE_UART_HOSTED_TEST
  n1_probe_engine_ready_query();
#endif
  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < OS_CFG_CORE_REQUESTS; i++)
    {
      if (g_requests[i].state > TYPED_REQUEST_FREE &&
          g_requests[i].state < TYPED_REQUEST_QUIESCED &&
          g_requests[i].operation_deadline.monotonic_ns != UINT64_MAX &&
          g_requests[i].operation_deadline.monotonic_ns <= now &&
          g_requests[i].stop_reason.code == 0)
        {
          request = &g_requests[i];
          request->pins++;
          break;
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (request != NULL)
    {
      os_typed_request_stop_intent(request, os_typed_result(OS_TIMEOUT));
      os_typed_request_unpin(request);
      return os_typed_result(OS_OK);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < OS_CFG_CORE_REQUESTS; i++)
    {
      if (g_requests[i].state == TYPED_REQUEST_STOPPING &&
          !g_requests[i].stop_called)
        {
          request = &g_requests[i];
          request->stop_called = true;
          request->pins++;
          break;
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (request != NULL)
    {
      os_result stop_result = request->session->backend->request_stop(
          request->session->backend->context, request->id);
      flags = spin_lock_irqsave(&g_typed_core_lock);
      request->stop_last_result = stop_result;
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_request_unpin(request);
      return os_typed_result(OS_OK);
    }

  if (g_prefer_producer)
    {
      os_result producer_result = os_typed_session_producer_pump_once();
      if (producer_result.code == OS_OK)
        {
          g_prefer_producer = false;
          return producer_result;
        }
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (g_receipt_pending)
    {
      g_receipt_pending = false;
      for (i = 0; i < OS_CFG_CORE_REQUESTS; i++)
        {
          os_request *candidate = &g_requests[i];
          if (!candidate->receipt_armed ||
              !request_release_ready_locked(candidate))
            {
              continue;
            }

          if (resume == NULL)
            {
              if (request_release_claim_locked(candidate, &release_claim))
                {
                  request = candidate;
                  resume = candidate->receipt_resume;
                  receipt_context = candidate->receipt_context;
                  candidate->receipt_resume = NULL;
                  candidate->receipt_context = NULL;
                  candidate->receipt_armed = false;
                }
            }
          else
            {
              g_receipt_pending = true;
            }
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (resume != NULL)
    {
      g_prefer_producer = true;
      request_release_finalize(request, &release_claim);
      resume(receipt_context);
      return os_typed_result(OS_OK);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < OS_CFG_CORE_REQUESTS; i++)
    {
      if (g_requests[i].worker_pending && !g_requests[i].worker_running)
        {
          request = &g_requests[i];
          request->worker_pending = false;
          request->worker_running = true;
          worker = request->worker;
          context = request->worker_context;
          break;
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (request == NULL)
    {
      os_result producer_result = os_typed_session_producer_pump_once();
      if (producer_result.code == OS_OK)
        {
          g_prefer_producer = false;
        }

      return producer_result;
    }

  g_prefer_producer = true;
  worker(context);
#ifdef CONFIG_TYPED_CORE_UART_HOSTED_TEST
  n1_probe_engine_before_final_unpin(request);
#endif
  flags = spin_lock_irqsave(&g_typed_core_lock);
  request->worker_running = false;
  if (!request->worker_pending)
    {
      request->worker_queued = false;
      request->pins--;
      if (request->pins == 0 && request->state == TYPED_REQUEST_TERMINAL &&
          g_release_waiters[request - g_requests] != 0)
        {
          release_slot = (uint32_t)(request - g_requests);
          release_count = g_release_waiters[release_slot];
        }
    }

  notify_receipt = typed_receipt_maybe_pending_locked(request);

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (release_slot != UINT32_MAX)
    {
      typed_release_wake(release_slot, release_count);
    }

  if (notify_receipt)
    {
      os_typed_engine_notify();
    }

  return os_typed_result(OS_OK);
}

os_deadline os_typed_engine_next_deadline(void)
{
  os_deadline next = {UINT64_MAX};
  irqstate_t flags;
  uint32_t i;

  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < OS_CFG_CORE_REQUESTS; i++)
    {
      if (g_requests[i].state > TYPED_REQUEST_FREE &&
          g_requests[i].state < TYPED_REQUEST_QUIESCED &&
          g_requests[i].stop_reason.code == 0 &&
          g_requests[i].operation_deadline.monotonic_ns < next.monotonic_ns)
        {
          next = g_requests[i].operation_deadline;
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return next;
}

os_result os_typed_request_schedule(os_request *request,
                                    void (*worker)(void *), void *context)
{
  irqstate_t flags;

  if (request == NULL || worker == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (request->state == TYPED_REQUEST_FREE ||
      request->state >= TYPED_REQUEST_TERMINAL)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (request->worker_queued)
    {
      if (request->worker != worker || request->worker_context != context)
        {
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_CONFIG_CONFLICT);
        }

      request->worker_pending = true;
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_OK);
    }

  request->worker = worker;
  request->worker_context = context;
  request->worker_pending = true;
  request->worker_queued = true;
  request->pins++;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  nxsem_post(&g_engine_wake);
  return os_typed_result(OS_OK);
}

os_result os_typed_session_producer_wait_event_slot(
    struct os_session_core *session)
{
  irqstate_t flags;
  uint32_t i;
  bool available = false;

  if (session == NULL || !os_typed_in_engine())
    {
      return os_typed_result(session == NULL ? OS_INVALID_ARGUMENT :
                             OS_INVALID_CONTEXT);
    }

#if OS_CFG_CORE_LOSSY_EVENTS == 0
  return os_typed_result(OS_NO_MEMORY);
#endif
  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (session->producer_worker == NULL ||
      session->state == TYPED_SESSION_FREE ||
      session->state == TYPED_SESSION_CLOSED)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_UNAVAILABLE);
    }

  for (i = 0; i < OS_CFG_CORE_LOSSY_EVENTS; i++)
    {
      if (!g_events[i].used)
        {
          available = true;
          break;
        }
    }

  if (available)
    {
      session->producer_wait_event_slot = false;
      session->producer_pending = true;
    }
  else
    {
      session->producer_wait_event_slot = true;
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (available)
    {
      os_typed_engine_notify();
    }

  return os_typed_result(OS_OK);
}

os_result os_typed_session_event_slot_wait(struct os_session_core *session,
                                            os_deadline deadline)
{
  irqstate_t flags;
  os_result result;
  uint32_t i;

  if (session == NULL || up_interrupt_context() || os_typed_in_dispatcher())
    {
      return os_typed_result(session == NULL ? OS_INVALID_ARGUMENT :
                             OS_INVALID_CONTEXT);
    }

#if OS_CFG_CORE_LOSSY_EVENTS == 0
  return os_typed_result(OS_NO_MEMORY);
#endif
  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < OS_CFG_CORE_LOSSY_EVENTS; i++)
    {
      if (!g_events[i].used)
        {
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_OK);
        }
    }

  session->close_wait_event_slot = true;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  result = os_typed_wait_changed(&session->changed, deadline);
  flags = spin_lock_irqsave(&g_typed_core_lock);
  session->close_wait_event_slot = false;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return result;
}

os_result os_typed_request_set_payload(os_request *request, void *payload,
                                       void (*release)(void *payload))
{
  irqstate_t flags;

  if (request == NULL || payload == NULL || release == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (request->state == TYPED_REQUEST_FREE || request->payload != NULL)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  request->payload = payload;
  request->payload_release = release;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_request_get_payload(os_request *request,
                                       uint32_t expected_operation,
                                       const void **out)
{
  irqstate_t flags;

  if (request == NULL || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (request->family_operation != expected_operation)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_TYPE_MISMATCH);
    }

  if (request->state != TYPED_REQUEST_TERMINAL)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_PENDING);
    }

  *out = request->payload;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_request_peek_payload(os_request *request,
                                        uint32_t expected_operation,
                                        const void **out)
{
  irqstate_t flags;

  if (request == NULL || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (request->family_operation != expected_operation)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_TYPE_MISMATCH);
    }

  if (request->state == TYPED_REQUEST_FREE ||
      request->state == TYPED_REQUEST_RELEASING)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = request->payload;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_request_mark_prepared(os_request *request)
{
  irqstate_t flags;

  if (!os_typed_in_engine())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  if (request == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (request->state != TYPED_REQUEST_SUBMITTED ||
      request->stop_reason.code != 0)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  request->state = TYPED_REQUEST_PREPARED;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_request_mark_started(os_request *request)
{
  irqstate_t flags;

  if (!os_typed_in_engine())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  if (request == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (request->state != TYPED_REQUEST_PREPARED ||
      request->stop_reason.code != 0)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  request->state = TYPED_REQUEST_IN_FLIGHT;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_request_stop_intent(os_request *request, os_result reason)
{
  irqstate_t flags;

  if (request == NULL || reason.code == OS_OK)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (request->state == TYPED_REQUEST_FREE)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (request->state == TYPED_REQUEST_RELEASING)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (request->state == TYPED_REQUEST_QUIESCED ||
      request->state == TYPED_REQUEST_TERMINAL)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_OK);
    }

  if (request->stop_reason.code == 0)
    {
      request->stop_reason = reason;
    }

  if (request->state == TYPED_REQUEST_IN_FLIGHT)
    {
      request->stop_called = false;
    }
  else if (request->state == TYPED_REQUEST_SUBMITTED ||
           request->state == TYPED_REQUEST_PREPARED)
    {
      request->stop_called = true;
    }

  request->state = TYPED_REQUEST_STOPPING;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  nxsem_post(&g_engine_wake);
  return os_typed_result(OS_OK);
}

os_result os_typed_request_retry_stop(os_request *request)
{
  irqstate_t flags;

  if (request == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (request->state != TYPED_REQUEST_STOPPING ||
      !request->stop_called || request->stop_last_result.code == OS_OK)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  request->stop_called = false;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  nxsem_post(&g_engine_wake);
  return os_typed_result(OS_OK);
}

os_result os_typed_request_stop_reason(os_request *request,
                                       os_result *out_reason)
{
  irqstate_t flags;

  if (request == NULL || out_reason == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (request->state == TYPED_REQUEST_FREE ||
      request->state == TYPED_REQUEST_RELEASING)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (request->stop_reason.code == 0)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_NOT_FOUND);
    }

  *out_reason = request->stop_reason;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_request_cancel(os_request *request)
{
  if (up_interrupt_context())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  return os_typed_request_stop_intent(request,
                                      os_typed_result(OS_CANCELLED));
}

os_result os_typed_request_mark_quiesced(os_request *request,
                                         os_result actual_result)
{
  irqstate_t flags;

  if (!os_typed_in_engine())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  if (request == NULL || actual_result.code == OS_PENDING)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (request->state == TYPED_REQUEST_FREE ||
      request->state == TYPED_REQUEST_TERMINAL ||
      request->state == TYPED_REQUEST_QUIESCED)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  request->state = TYPED_REQUEST_QUIESCED;
  actual_result.flags &= OS_RESULT_PARTIAL;
  request->result.completion.result = actual_result;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_request_quiesced_result(os_request *request,
                                           os_result *out_result)
{
  irqstate_t flags;

  if (request == NULL || out_result == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (request->state != TYPED_REQUEST_QUIESCED &&
      request->state != TYPED_REQUEST_TERMINAL)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_PENDING);
    }

  *out_result = request->result.completion.result;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_dispatch_pump_once(void)
{
  os_request *request = NULL;
  os_subscription *subscription = NULL;
  struct typed_subscription_event *event = NULL;
  os_typed_delivery completion = NULL;
  os_typed_subscription_delivery sub_callback = NULL;
  os_registry_callback registry_callback = NULL;
  void *callback_context = NULL;
  const void *payload = NULL;
  void (*release_event)(const void *) = NULL;
  struct os_session_core *session;
  irqstate_t flags;
  uint32_t waiters;
  uint32_t i;
  uint32_t release_slot = UINT32_MAX;
  uint32_t release_count = 0;
  bool wake_producer = false;
  bool notify_receipt = false;

  if (up_interrupt_context() || !os_typed_in_dispatcher())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (g_dispatch_active)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  for (i = 0; i < OS_CFG_CORE_REQUESTS; i++)
    {
      if (g_requests[i].state == TYPED_REQUEST_TERMINAL &&
          (g_requests[i].callback_pending ||
           g_requests[i].receiver_next < g_requests[i].receiver_count) &&
          !g_requests[i].callback_running)
        {
          request = &g_requests[i];
          break;
        }
    }

  if (request == NULL)
    {
      for (i = 0; i < OS_CFG_CORE_LOSSY_EVENTS; i++)
        {
          if (g_events[i].used && g_events[i].ready &&
              !g_events[i].running)
            {
              event = &g_events[i];
              break;
            }
        }

      if (event == NULL)
        {
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_NOT_FOUND);
        }

      event->running = true;
      subscription = event->subscription;
      sub_callback = subscription->callback;
      registry_callback = subscription->registry_callback;
      callback_context = subscription->context;
      payload = event->event;
      release_event = event->release_event;
      session = subscription->session;
    }
  else
    {
      request->callback_running = true;
      request->pins++;
      session = request->session;
      if (request->callback_pending)
        {
          completion = request->completion;
          callback_context = request->completion_context;
        }
      else
        {
          subscription = request->receivers[request->receiver_next++];
          sub_callback = subscription->callback;
          callback_context = subscription->context;
          payload = request->payload;
        }
    }

  g_dispatch_active = true;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);

  if (completion != NULL)
    {
      completion(callback_context, request);
    }
  else if (registry_callback != NULL)
    {
      registry_callback(callback_context, payload);
    }
  else
    {
      sub_callback(callback_context, payload);
    }

  if (release_event != NULL)
    {
      release_event(payload);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  g_dispatch_active = false;
  if (request != NULL)
    {
      request->callback_running = false;
      waiters = request->waiters;
      if (completion != NULL)
        {
          request->callback_pending = false;
        }
      else
        {
          subscription->pending--;
        }

      g_reliable_deliveries_used--;
    }
  else
    {
      subscription->pending--;
      memset(event, 0, sizeof(*event));
      wake_producer = os_typed_session_producers_event_slot_available_locked();
      waiters = 0;
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (wake_producer)
    {
      os_typed_engine_notify();
    }

  if (event != NULL)
    {
      os_typed_session_event_slot_wake_waiters();
    }
  if (request != NULL)
    {
      typed_wake(request, waiters);
    }

  if (subscription != NULL)
    {
      nxsem_post(&subscription->changed);
    }

  if (session != NULL)
    {
      os_typed_session_callback_done(session);
      os_typed_diag_callback_done(session);
    }

  if (request != NULL)
    {
      flags = spin_lock_irqsave(&g_typed_core_lock);
      request->pins--;
      if (request->pins == 0 && request->state == TYPED_REQUEST_TERMINAL)
        {
          release_slot = (uint32_t)(request - g_requests);
          release_count = g_release_waiters[release_slot];
        }

      notify_receipt = typed_receipt_maybe_pending_locked(request);

      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      if (release_slot != UINT32_MAX)
        {
          typed_release_wake(release_slot, release_count);
        }

      if (notify_receipt)
        {
          os_typed_engine_notify();
        }
    }

  return os_typed_result(OS_OK);
}

os_result os_typed_dispatch_enqueue(os_request *request)
{
  /* Terminal is a persistent queue entry.  A lost wake cannot erase it. */
  (void)request;
  nxsem_post(&g_dispatch_wake);
  return os_typed_result(OS_OK);
}

os_result os_typed_request_publish_terminal(os_request *request)
{
  irqstate_t flags;
  uint32_t waiters;
  uint32_t release_count;
  uint32_t release_slot;
  bool callback;
  bool notify_receipt;

  if (request == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (!os_typed_in_engine())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (request->state != TYPED_REQUEST_QUIESCED)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  request->borrow_active = false;
  request->state = TYPED_REQUEST_TERMINAL;
  os_typed_registry_request_done_locked(request->session,
                                         request->execution_frame);
  waiters = request->waiters;
  release_slot = (uint32_t)(request - g_requests);
  release_count = g_release_waiters[release_slot];
  callback = request->callback_pending || request->receiver_count != 0;
  notify_receipt = typed_receipt_maybe_pending_locked(request);
  spin_unlock_irqrestore(&g_typed_core_lock, flags);

#ifdef CONFIG_TYPED_CORE_UART_HOSTED_TEST
  n1_probe_terminal_before_changed_post();
#endif
  os_typed_session_request_done(request->session);
  os_typed_registry_gate_wake();
  os_typed_diag_request_terminal(request->session);
  typed_wake(request, waiters);
  typed_release_wake(release_slot, release_count);
  if (notify_receipt)
    {
      os_typed_engine_notify();
    }

  if (callback)
    {
      return os_typed_dispatch_enqueue(request);
    }

  return os_typed_result(OS_OK);
}

static os_result typed_request_read(os_request *request,
                                    os_request_result *out)
{
  irqstate_t flags;
  os_result result;

  if (request == NULL || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (out->completion.abi.abi_size < sizeof(*out) ||
      out->completion.abi.abi_major != 1)
    {
      return os_typed_result(OS_VERSION_MISMATCH);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (request->state != TYPED_REQUEST_TERMINAL)
    {
      result = os_typed_result(OS_PENDING);
      result.flags = typed_retained(request);
    }
  else
    {
      *out = request->result;
      result = os_typed_result(OS_OK);
      result.flags = typed_retained(request);
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return result;
}

os_result os_request_get_result(os_request *request, os_request_result *out)
{
  if (up_interrupt_context())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  return typed_request_read(request, out);
}

os_result os_request_wait(os_request *request, os_deadline deadline,
                          os_request_result *out)
{
  os_result result;
  irqstate_t flags;
  bool notify_receipt;
  bool terminal;

  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  for (;;)
    {
      result = typed_request_read(request, out);
      if (result.code != OS_PENDING)
        {
          return result;
        }

      flags = spin_lock_irqsave(&g_typed_core_lock);
      request->waiters++;
      if (request->state == TYPED_REQUEST_TERMINAL)
        {
          *out = request->result;
          result = os_typed_result(OS_OK);
          result.flags = typed_retained(request);
          request->waiters--;
          notify_receipt = typed_receipt_maybe_pending_locked(request);
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          if (notify_receipt)
            {
              os_typed_engine_notify();
            }

          return result;
        }

      spin_unlock_irqrestore(&g_typed_core_lock, flags);
#ifdef CONFIG_TYPED_CORE_UART_HOSTED_TEST
      n1_probe_request_wait_blocking();
#endif
      result = os_typed_wait_changed(&request->changed, deadline);
      flags = spin_lock_irqsave(&g_typed_core_lock);
      terminal = request->state == TYPED_REQUEST_TERMINAL;
      if (terminal)
        {
          *out = request->result;
          result = os_typed_result(OS_OK);
        }

      request->waiters--;
      result.flags = typed_retained(request);
      notify_receipt = typed_receipt_maybe_pending_locked(request);
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      if (notify_receipt)
        {
          os_typed_engine_notify();
        }

      if (terminal || result.code != OS_OK)
        {
          return result;
        }
    }
}

os_result os_request_wait_callbacks(os_request *request,
                                    os_deadline deadline)
{
  os_result result;
  irqstate_t flags;
  uint32_t slot;
  uint64_t now;
  bool done;
  bool notify_receipt;

  if (request == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (slot = 0; slot < OS_CFG_CORE_REQUESTS; slot++)
    {
      if (&g_requests[slot] == request)
        {
          break;
        }
    }

  if (slot == OS_CFG_CORE_REQUESTS || !g_release_changed_initialized)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  for (;;)
    {
      now = os_typed_now_ns();
      flags = spin_lock_irqsave(&g_typed_core_lock);
      if (typed_callbacks_drained_locked(request))
        {
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_OK);
        }

      if (deadline.monotonic_ns == 0 ||
          (deadline.monotonic_ns != UINT64_MAX &&
           deadline.monotonic_ns <= now))
        {
          result = os_typed_result(OS_TIMEOUT);
          result.flags = typed_retained(request);
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return result;
        }

      if (os_typed_in_engine())
        {
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_INVALID_CONTEXT);
        }

      if (g_release_waiters[slot] == UINT32_MAX)
        {
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_NO_MEMORY);
        }

      g_release_waiters[slot]++;
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
#ifdef CONFIG_TYPED_CORE_UART_HOSTED_TEST
      n1_probe_release_wait_registered();
#endif
      result = os_typed_wait_changed(&g_release_changed[slot], deadline);
      flags = spin_lock_irqsave(&g_typed_core_lock);
      g_release_waiters[slot]--;
      done = typed_callbacks_drained_locked(request);
      result.flags = typed_retained(request);
      notify_receipt = typed_receipt_maybe_pending_locked(request);
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      if (notify_receipt)
        {
          os_typed_engine_notify();
        }

      if (done)
        {
          return os_typed_result(OS_OK);
        }

      if (result.code != OS_OK)
        {
          return result;
        }
    }
}

os_result os_request_release(os_request *request)
{
  struct request_release_claim claim;
  irqstate_t flags;

  if (request == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (request->receipt_armed ||
      !request_release_claim_locked(request, &claim))
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  request_release_finalize(request, &claim);
  return os_typed_result(OS_OK);
}

os_result os_backend_request_release_on_drain(
    os_request **owned_parent, os_backend_drain_resume resume,
    void *context)
{
  os_request *request;
  irqstate_t flags;
  uint32_t slot;
  bool notify_receipt;

  if (up_interrupt_context())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  if (owned_parent == NULL || resume == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  request = *owned_parent;
  if (request == NULL)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  for (slot = 0; slot < OS_CFG_CORE_REQUESTS; slot++)
    {
      if (&g_requests[slot] == request)
        {
          break;
        }
    }

  if (slot == OS_CFG_CORE_REQUESTS)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (request->state != TYPED_REQUEST_TERMINAL ||
      request->receipt_armed)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  request->receipt_resume = resume;
  request->receipt_context = context;
  request->receipt_armed = true;
  *owned_parent = NULL;
  notify_receipt = typed_receipt_maybe_pending_locked(request);
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (notify_receipt)
    {
      os_typed_engine_notify();
    }

  return os_typed_result(OS_OK);
}

os_result os_typed_request_stop_session(struct os_session_core *session)
{
  uint32_t i;
  irqstate_t flags;
  bool stop;

  for (i = 0; i < OS_CFG_CORE_REQUESTS; i++)
    {
      flags = spin_lock_irqsave(&g_typed_core_lock);
      stop = g_requests[i].session == session &&
             g_requests[i].state > TYPED_REQUEST_FREE &&
             g_requests[i].state < TYPED_REQUEST_QUIESCED;
      if (stop)
        {
          g_requests[i].pins++;
        }

      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      if (stop)
        {
          os_typed_request_stop_intent(&g_requests[i],
                                       os_typed_result(OS_CANCELLED));
          os_typed_request_unpin(&g_requests[i]);
        }
    }

  return os_typed_result(OS_OK);
}

uint16_t os_typed_request_session_retained_flags_locked(
    struct os_session_core *session)
{
  uint16_t flags = 0;
  uint32_t i;

  for (i = 0; i < OS_CFG_CORE_REQUESTS; i++)
    {
      if (g_requests[i].session == session &&
          g_requests[i].state != TYPED_REQUEST_FREE &&
          g_requests[i].state != TYPED_REQUEST_RELEASING)
        {
          flags |= typed_retained(&g_requests[i]);
        }
    }

  return flags;
}
