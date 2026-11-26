#include "drivers/typed/core/internal.h"

#include <string.h>

struct os_request
{
  os_request_id id;
  struct os_session_core *session;
  uint32_t family_op;
  os_deadline deadline;
  os_result status;
  void (*work_fn)(void *ctx);
  void (*cancel_fn)(void *ctx, uint32_t reason);
  void (*deliver_fn)(void *ctx, os_request *req);
  void *ctx;
  void (*destroy_fn)(void *ctx);
  uint32_t waiters;
  uint32_t post_pins;
  bool in_use;
  bool reaping;
  bool borrows_buffer;
  bool work_queued;
  bool work_running;
  bool cancel_requested;
  bool completed;
  bool cb_queued;
  bool cb_running;
  bool cb_done;
  bool user_released;
  sem_t wait_sem;
  sem_t cb_sem;
};

struct os_subscription
{
  struct os_session_core *session;
  os_subscription_deliver_fn deliver_fn;
  void *user_cb;
  void *user_ctx;
  uint32_t mask;
  uint32_t close_waiters;
  uint32_t post_pins;
  uint16_t head;
  uint16_t count;
  uint16_t event_size;
  bool in_use;
  bool reaping;
  bool closing;
  bool closed;
  bool user_released;
  bool cb_running;
  sem_t close_sem;
  uint8_t ring[OS_CFG_SUB_EVENT_RING_DEPTH][OS_CFG_SUB_EVENT_MAX_BYTES];
};

static spinlock_t g_req_lock = SP_UNLOCKED;
static struct os_request g_requests[OS_CFG_MAX_REQUESTS];
static struct os_subscription g_subs[OS_CFG_MAX_SUBSCRIPTIONS];
static uint64_t g_next_request_id = 1u;

static void try_finalize_request(struct os_request *req, irqstate_t flags)
{
  void *ctx;
  void (*destroy_fn)(void *ctx);
  struct os_session_core *sess;

  if (!req->in_use || req->reaping || !req->completed || !req->cb_done ||
      !req->user_released || req->work_queued || req->work_running ||
      req->cb_queued || req->cb_running || req->waiters != 0u ||
      req->post_pins != 0u)
    {
      spin_unlock_irqrestore(&g_req_lock, flags);
      return;
    }

  req->reaping = true;
  ctx = req->ctx;
  destroy_fn = req->destroy_fn;
  sess = req->session;
  spin_unlock_irqrestore(&g_req_lock, flags);

  (void)nxsem_destroy(&req->wait_sem);
  (void)nxsem_destroy(&req->cb_sem);

  flags = spin_lock_irqsave(&g_req_lock);
  memset(req, 0, sizeof(*req));
  spin_unlock_irqrestore(&g_req_lock, flags);

  if (destroy_fn != NULL)
    {
      destroy_fn(ctx);
    }

  os_typed_session_notify_close_progress(sess);
}

static void try_finalize_sub(struct os_subscription *s, irqstate_t flags)
{
  struct os_session_core *sess;

  if (!s->in_use || s->reaping || !s->closed || !s->user_released ||
      s->cb_running || s->close_waiters != 0u || s->post_pins != 0u)
    {
      spin_unlock_irqrestore(&g_req_lock, flags);
      return;
    }

  s->reaping = true;
  sess = s->session;
  spin_unlock_irqrestore(&g_req_lock, flags);

  (void)nxsem_destroy(&s->close_sem);

  flags = spin_lock_irqsave(&g_req_lock);
  memset(s, 0, sizeof(*s));
  spin_unlock_irqrestore(&g_req_lock, flags);

  os_typed_session_notify_close_progress(sess);
}

void os_typed_requests_reset(void)
{
  uint32_t i;

  for (i = 0u; i < OS_CFG_MAX_REQUESTS; i++)
    {
      if (g_requests[i].in_use && !g_requests[i].reaping)
        {
          (void)nxsem_destroy(&g_requests[i].wait_sem);
          (void)nxsem_destroy(&g_requests[i].cb_sem);
        }
    }

  for (i = 0u; i < OS_CFG_MAX_SUBSCRIPTIONS; i++)
    {
      if (g_subs[i].in_use && !g_subs[i].reaping)
        {
          (void)nxsem_destroy(&g_subs[i].close_sem);
        }
    }

  irqstate_t flags = spin_lock_irqsave(&g_req_lock);
  memset(g_requests, 0, sizeof(g_requests));
  memset(g_subs, 0, sizeof(g_subs));
  g_next_request_id = 1u;
  spin_unlock_irqrestore(&g_req_lock, flags);
}

static struct os_request *validate_request_locked(const os_request *raw)
{
  uintptr_t addr = (uintptr_t)raw;
  uintptr_t start = (uintptr_t)&g_requests[0];
  uintptr_t end = (uintptr_t)&g_requests[OS_CFG_MAX_REQUESTS];
  struct os_request *r = (struct os_request *)raw;

  if (r == NULL || addr < start || addr >= end ||
      ((addr - start) % sizeof(*r)) != 0u)
    {
      return NULL;
    }

  if (!r->in_use || r->reaping || r->user_released)
    {
      return NULL;
    }

  return r;
}

bool os_typed_session_has_active_requests(const struct os_session_core *session)
{
  irqstate_t flags = spin_lock_irqsave(&g_req_lock);
  uint32_t i;
  bool active = false;

  for (i = 0u; i < OS_CFG_MAX_REQUESTS; i++)
    {
      const struct os_request *r = &g_requests[i];
      if (r->in_use && !r->reaping && r->session == session &&
          (!r->completed || !r->cb_done || r->work_queued || r->work_running))
        {
          active = true;
          break;
        }
    }

  spin_unlock_irqrestore(&g_req_lock, flags);
  return active;
}

bool os_typed_session_has_active_subscriptions(
    const struct os_session_core *session)
{
  irqstate_t flags = spin_lock_irqsave(&g_req_lock);
  uint32_t i;
  bool active = false;

  for (i = 0u; i < OS_CFG_MAX_SUBSCRIPTIONS; i++)
    {
      const struct os_subscription *s = &g_subs[i];
      if (s->in_use && !s->reaping && s->session == session &&
          (!s->closed || s->cb_running))
        {
          active = true;
          break;
        }
    }

  spin_unlock_irqrestore(&g_req_lock, flags);
  return active;
}

os_result os_typed_request_create(struct os_session_core *session,
                                  uint32_t family_op,
                                  const os_submit_options *options,
                                  bool borrows_buffer,
                                  void (*work_fn)(void *ctx),
                                  void (*cancel_fn)(void *ctx, uint32_t reason),
                                  void (*deliver_fn)(void *ctx, os_request *req),
                                  void *ctx,
                                  void (*destroy_fn)(void *ctx),
                                  os_request **out)
{
  irqstate_t flags;
  struct os_request *req = NULL;
  uint32_t i;

  if (session == NULL || options == NULL || out == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (os_typed_session_is_closing(session))
    {
      return os_core_res(OS_UNAVAILABLE);
    }

  flags = spin_lock_irqsave(&g_req_lock);
  for (i = 0u; i < OS_CFG_MAX_REQUESTS; i++)
    {
      if (!g_requests[i].in_use)
        {
          req = &g_requests[i];
          break;
        }
    }

  if (req == NULL)
    {
      spin_unlock_irqrestore(&g_req_lock, flags);
      return os_core_res(OS_NO_MEMORY);
    }

  memset(req, 0, sizeof(*req));
  req->id = g_next_request_id++;
  req->session = session;
  req->family_op = family_op;
  req->deadline = options->deadline;
  req->status = os_core_res(OS_PENDING);
  req->borrows_buffer = borrows_buffer;
  req->work_fn = work_fn;
  req->cancel_fn = cancel_fn;
  req->deliver_fn = deliver_fn;
  req->ctx = ctx;
  req->destroy_fn = destroy_fn;
  req->cb_done = deliver_fn == NULL;
  req->in_use = true;
  req->reaping = true;
  spin_unlock_irqrestore(&g_req_lock, flags);

  (void)nxsem_init(&req->wait_sem, 0, 0);
  (void)nxsem_init(&req->cb_sem, 0, 0);

  flags = spin_lock_irqsave(&g_req_lock);
  req->reaping = false;
  *out = req;
  spin_unlock_irqrestore(&g_req_lock, flags);
  return OS_RESULT_OK;
}

os_request_id os_typed_request_id(const os_request *request)
{
  return request != NULL ? request->id : 0u;
}

void *os_typed_request_context(const os_request *request)
{
  irqstate_t flags = spin_lock_irqsave(&g_req_lock);
  struct os_request *r = validate_request_locked(request);
  void *ctx = r != NULL ? r->ctx : NULL;
  spin_unlock_irqrestore(&g_req_lock, flags);
  return ctx;
}

bool os_typed_request_cancel_requested(const os_request *request)
{
  return request != NULL && request->cancel_requested;
}

os_result os_typed_request_schedule(os_request *request)
{
  irqstate_t flags;
  if (request == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_req_lock);
  if (!request->in_use || request->reaping || request->completed)
    {
      spin_unlock_irqrestore(&g_req_lock, flags);
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  request->work_queued = true;
  spin_unlock_irqrestore(&g_req_lock, flags);
  os_typed_engine_notify();
  return OS_RESULT_OK;
}

void os_typed_request_complete(os_request *request, os_result status)
{
  irqstate_t flags;
  struct os_session_core *sess;
  bool need_dispatch = false;
  bool post_cb = false;
  uint32_t waiters;
  uint32_t i;

  if (request == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&g_req_lock);
  if (!request->in_use || request->reaping || request->completed)
    {
      spin_unlock_irqrestore(&g_req_lock, flags);
      return;
    }

  request->status = status;
  request->completed = true;
  request->work_queued = false;
  sess = request->session;
  waiters = request->waiters + 1u;
  if (request->deliver_fn != NULL)
    {
      request->cb_queued = true;
      request->cb_done = false;
      need_dispatch = true;
    }
  else
    {
      request->cb_done = true;
      post_cb = true;
    }

  /* Pin slot across unlocked semaphore posts to prevent premature reap */
  request->post_pins++;
  spin_unlock_irqrestore(&g_req_lock, flags);

  if (post_cb)
    {
      nxsem_post(&request->cb_sem);
    }

  for (i = 0u; i < waiters; i++)
    {
      nxsem_post(&request->wait_sem);
    }

  flags = spin_lock_irqsave(&g_req_lock);
  request->post_pins--;
  try_finalize_request(request, flags);

  if (need_dispatch)
    {
      os_typed_dispatch_notify();
    }

  os_typed_session_notify_close_progress(sess);
}

void os_typed_session_cancel_requests(struct os_session_core *session)
{
  uint32_t i;
  for (i = 0u; i < OS_CFG_MAX_REQUESTS; i++)
    {
      void (*cancel_fn)(void *ctx, uint32_t reason) = NULL;
      void *ctx = NULL;
      irqstate_t flags = spin_lock_irqsave(&g_req_lock);
      struct os_request *r = &g_requests[i];

      if (r->in_use && !r->reaping && r->session == session && !r->completed &&
          !r->cancel_requested)
        {
          r->cancel_requested = true;
          cancel_fn = r->cancel_fn;
          ctx = r->ctx;
        }

      spin_unlock_irqrestore(&g_req_lock, flags);
      if (cancel_fn != NULL)
        {
          cancel_fn(ctx, OS_CANCELLED);
        }
    }

  os_typed_engine_notify();
}

os_result os_request_cancel(os_request *request)
{
  irqstate_t flags;
  struct os_request *r;
  void (*cancel_fn)(void *ctx, uint32_t reason) = NULL;
  void *ctx = NULL;

  flags = spin_lock_irqsave(&g_req_lock);
  r = validate_request_locked(request);
  if (r == NULL)
    {
      spin_unlock_irqrestore(&g_req_lock, flags);
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (!r->completed && !r->cancel_requested)
    {
      r->cancel_requested = true;
      cancel_fn = r->cancel_fn;
      ctx = r->ctx;
    }

  spin_unlock_irqrestore(&g_req_lock, flags);
  if (cancel_fn != NULL)
    {
      cancel_fn(ctx, OS_CANCELLED);
      os_typed_engine_notify();
    }

  return OS_RESULT_OK;
}

static void fill_request_result(const struct os_request *r,
                                os_request_result *out)
{
  if (out != NULL)
    {
      memset(out, 0, sizeof(*out));
      out->completion.request_id = r->id;
      out->completion.result = r->status;
      out->family_operation = r->family_op;
    }
}

os_result os_request_get_result(os_request *request, os_request_result *out)
{
  irqstate_t flags;
  struct os_request *r;

  if (request == NULL || out == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_req_lock);
  r = validate_request_locked(request);
  if (r == NULL)
    {
      spin_unlock_irqrestore(&g_req_lock, flags);
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (!r->completed)
    {
      spin_unlock_irqrestore(&g_req_lock, flags);
      return os_core_res(OS_PENDING);
    }

  fill_request_result(r, out);
  spin_unlock_irqrestore(&g_req_lock, flags);
  return OS_RESULT_OK;
}

os_result os_request_wait(os_request *request, os_deadline deadline,
                          os_request_result *out)
{
  irqstate_t flags;
  struct os_request *r;

  if (request == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context() || os_typed_in_dispatcher() ||
      os_typed_in_engine())
    {
      return os_core_res(OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_req_lock);
  r = validate_request_locked(request);
  if (r == NULL)
    {
      spin_unlock_irqrestore(&g_req_lock, flags);
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (r->completed)
    {
      fill_request_result(r, out);
      spin_unlock_irqrestore(&g_req_lock, flags);
      return OS_RESULT_OK;
    }

  r->waiters++;
  spin_unlock_irqrestore(&g_req_lock, flags);

  for (;;)
    {
      os_result w;
      flags = spin_lock_irqsave(&g_req_lock);
      if (r->completed)
        {
          r->waiters--;
          fill_request_result(r, out);
          try_finalize_request(r, flags);
          return OS_RESULT_OK;
        }

      spin_unlock_irqrestore(&g_req_lock, flags);
      w = os_typed_wait_sem(&r->wait_sem, deadline);
      if (w.code != OS_OK)
        {
          flags = spin_lock_irqsave(&g_req_lock);
          r->waiters--;
          try_finalize_request(r, flags);
          return w;
        }
    }
}

os_result os_request_wait_callbacks(os_request *request, os_deadline deadline)
{
  irqstate_t flags;
  struct os_request *r;

  if (request == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (deadline.monotonic_ns != 0u &&
      (up_interrupt_context() || os_typed_in_dispatcher() ||
       os_typed_in_engine()))
    {
      return os_core_res(OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_req_lock);
  r = validate_request_locked(request);
  if (r == NULL)
    {
      spin_unlock_irqrestore(&g_req_lock, flags);
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (r->completed && r->cb_done)
    {
      spin_unlock_irqrestore(&g_req_lock, flags);
      return OS_RESULT_OK;
    }

  if (deadline.monotonic_ns == 0u)
    {
      spin_unlock_irqrestore(&g_req_lock, flags);
      return os_core_res(OS_TIMEOUT);
    }

  r->waiters++;
  spin_unlock_irqrestore(&g_req_lock, flags);

  for (;;)
    {
      os_result w;
      flags = spin_lock_irqsave(&g_req_lock);
      if (r->completed && r->cb_done)
        {
          r->waiters--;
          try_finalize_request(r, flags);
          return OS_RESULT_OK;
        }

      spin_unlock_irqrestore(&g_req_lock, flags);
      w = os_typed_wait_sem(&r->cb_sem, deadline);
      if (w.code != OS_OK)
        {
          flags = spin_lock_irqsave(&g_req_lock);
          r->waiters--;
          try_finalize_request(r, flags);
          return w;
        }
    }
}

os_result os_request_release(os_request *request)
{
  irqstate_t flags;
  struct os_request *r;

  if (up_interrupt_context())
    {
      return os_core_res(OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_req_lock);
  r = validate_request_locked(request);
  if (r == NULL)
    {
      spin_unlock_irqrestore(&g_req_lock, flags);
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (!r->completed && r->borrows_buffer)
    {
      spin_unlock_irqrestore(&g_req_lock, flags);
      return os_typed_res(OS_BUSY, OS_DOMAIN_CORE, OS_RESULT_BUFFER_RETAINED,
                          0u);
    }

  if (r->deliver_fn != NULL && !r->cb_done)
    {
      spin_unlock_irqrestore(&g_req_lock, flags);
      return os_typed_res(OS_BUSY, OS_DOMAIN_CORE, OS_RESULT_CONTEXT_RETAINED,
                          0u);
    }

  r->user_released = true;
  try_finalize_request(r, flags);
  return OS_RESULT_OK;
}

/* Subscriptions */

static struct os_subscription *validate_sub_locked(const os_subscription *raw)
{
  uintptr_t addr = (uintptr_t)raw;
  uintptr_t start = (uintptr_t)&g_subs[0];
  uintptr_t end = (uintptr_t)&g_subs[OS_CFG_MAX_SUBSCRIPTIONS];
  struct os_subscription *s = (struct os_subscription *)raw;

  if (s == NULL || addr < start || addr >= end ||
      ((addr - start) % sizeof(*s)) != 0u)
    {
      return NULL;
    }

  if (!s->in_use || s->reaping || s->user_released)
    {
      return NULL;
    }

  return s;
}

os_result os_typed_subscription_create(struct os_session_core *session,
                                       uint32_t mask,
                                       os_subscription_deliver_fn deliver_fn,
                                       void *user_cb, void *user_ctx,
                                       os_subscription **out)
{
  irqstate_t flags;
  struct os_subscription *sub = NULL;
  uint32_t i;

  if (session == NULL || mask == 0u || deliver_fn == NULL || user_cb == NULL ||
      out == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (os_typed_session_is_closing(session))
    {
      return os_core_res(OS_UNAVAILABLE);
    }

  flags = spin_lock_irqsave(&g_req_lock);
  for (i = 0u; i < OS_CFG_MAX_SUBSCRIPTIONS; i++)
    {
      if (!g_subs[i].in_use)
        {
          sub = &g_subs[i];
          break;
        }
    }

  if (sub == NULL)
    {
      spin_unlock_irqrestore(&g_req_lock, flags);
      return os_core_res(OS_NO_MEMORY);
    }

  memset(sub, 0, sizeof(*sub));
  sub->session = session;
  sub->deliver_fn = deliver_fn;
  sub->user_cb = user_cb;
  sub->user_ctx = user_ctx;
  sub->mask = mask;
  sub->in_use = true;
  sub->reaping = true;
  spin_unlock_irqrestore(&g_req_lock, flags);

  (void)nxsem_init(&sub->close_sem, 0, 0);

  flags = spin_lock_irqsave(&g_req_lock);
  sub->reaping = false;
  *out = sub;
  spin_unlock_irqrestore(&g_req_lock, flags);
  return OS_RESULT_OK;
}

void os_typed_subscription_publish(struct os_session_core *session,
                                   uint32_t event_bit,
                                   const void *event_bytes,
                                   size_t event_size)
{
  irqstate_t flags;
  uint32_t i;
  bool queued = false;

  if (session == NULL || event_bytes == NULL || event_size == 0u ||
      event_size > OS_CFG_SUB_EVENT_MAX_BYTES)
    {
      return;
    }

  flags = spin_lock_irqsave(&g_req_lock);
  for (i = 0u; i < OS_CFG_MAX_SUBSCRIPTIONS; i++)
    {
      struct os_subscription *s = &g_subs[i];
      if (s->in_use && !s->reaping && s->session == session &&
          !s->closing && !s->closed && (s->mask & event_bit) != 0u)
        {
          uint16_t slot;
          if (s->count >= OS_CFG_SUB_EVENT_RING_DEPTH)
            {
              /* Drop oldest diagnostic snapshot if subscriber fell behind */
              s->head = (uint16_t)((s->head + 1u) % OS_CFG_SUB_EVENT_RING_DEPTH);
              s->count--;
            }

          slot = (uint16_t)((s->head + s->count) % OS_CFG_SUB_EVENT_RING_DEPTH);
          memcpy(s->ring[slot], event_bytes, event_size);
          s->event_size = (uint16_t)event_size;
          s->count++;
          queued = true;
        }
    }

  spin_unlock_irqrestore(&g_req_lock, flags);
  if (queued)
    {
      os_typed_dispatch_notify();
    }
}

void os_typed_session_close_subscriptions(struct os_session_core *session)
{
  struct os_subscription *to_wake[OS_CFG_MAX_SUBSCRIPTIONS];
  uint32_t wake_posts[OS_CFG_MAX_SUBSCRIPTIONS];
  uint32_t wake_count = 0u;
  irqstate_t flags = spin_lock_irqsave(&g_req_lock);
  uint32_t i;
  uint32_t w;

  for (i = 0u; i < OS_CFG_MAX_SUBSCRIPTIONS; i++)
    {
      struct os_subscription *s = &g_subs[i];
      if (s->in_use && !s->reaping && s->session == session && !s->closed)
        {
          s->closing = true;
          s->count = 0u;
          if (!s->cb_running)
            {
              s->closed = true;
              s->post_pins++;
              to_wake[wake_count] = s;
              wake_posts[wake_count] = s->close_waiters + 1u;
              wake_count++;
            }
        }
    }

  spin_unlock_irqrestore(&g_req_lock, flags);

  for (i = 0u; i < wake_count; i++)
    {
      for (w = 0u; w < wake_posts[i]; w++)
        {
          nxsem_post(&to_wake[i]->close_sem);
        }

      flags = spin_lock_irqsave(&g_req_lock);
      to_wake[i]->post_pins--;
      try_finalize_sub(to_wake[i], flags);
    }
}

static os_result sub_close_wait_locked(struct os_subscription *s,
                                       irqstate_t flags,
                                       os_deadline deadline)
{
  struct os_session_core *sess = s->session;

  s->closing = true;
  s->count = 0u;
  if (!s->cb_running)
    {
      s->closed = true;
      try_finalize_sub(s, flags);
      os_typed_session_notify_close_progress(sess);
      return OS_RESULT_OK;
    }

  s->close_waiters++;
  spin_unlock_irqrestore(&g_req_lock, flags);

  for (;;)
    {
      os_result w;
      flags = spin_lock_irqsave(&g_req_lock);
      if (s->closed)
        {
          s->close_waiters--;
          try_finalize_sub(s, flags);
          os_typed_session_notify_close_progress(sess);
          return OS_RESULT_OK;
        }

      spin_unlock_irqrestore(&g_req_lock, flags);
      w = os_typed_wait_sem(&s->close_sem, deadline);
      if (w.code != OS_OK)
        {
          flags = spin_lock_irqsave(&g_req_lock);
          s->close_waiters--;
          try_finalize_sub(s, flags);
          return w;
        }
    }
}

os_result os_subscription_close(os_subscription *subscription,
                                os_deadline deadline)
{
  irqstate_t flags;
  struct os_subscription *s;

  if (up_interrupt_context() || os_typed_in_dispatcher() ||
      os_typed_in_engine())
    {
      return os_core_res(OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_req_lock);
  s = validate_sub_locked(subscription);
  if (s == NULL)
    {
      spin_unlock_irqrestore(&g_req_lock, flags);
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  return sub_close_wait_locked(s, flags, deadline);
}

os_result os_subscription_release(os_subscription *subscription)
{
  irqstate_t flags;
  struct os_subscription *s;

  if (up_interrupt_context() || os_typed_in_dispatcher() ||
      os_typed_in_engine())
    {
      return os_core_res(OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_req_lock);
  s = validate_sub_locked(subscription);
  if (s == NULL)
    {
      spin_unlock_irqrestore(&g_req_lock, flags);
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  /* Mark user_released immediately under lock to reject concurrent release/close */
  s->user_released = true;
  return sub_close_wait_locked(s, flags, OS_DEADLINE_INFINITE);
}

/* Engine & Dispatcher pumps */

os_deadline os_typed_engine_next_deadline(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_req_lock);
  os_deadline next = OS_DEADLINE_INFINITE;
  uint32_t i;

  for (i = 0u; i < OS_CFG_MAX_REQUESTS; i++)
    {
      const struct os_request *r = &g_requests[i];
      if (r->in_use && !r->reaping && !r->completed && !r->cancel_requested &&
          r->deadline.monotonic_ns != UINT64_MAX &&
          r->deadline.monotonic_ns < next.monotonic_ns)
        {
          next = r->deadline;
        }
    }

  spin_unlock_irqrestore(&g_req_lock, flags);
  return next;
}

bool os_typed_engine_pump_once(void)
{
  irqstate_t flags;
  struct os_request *target = NULL;
  void (*work_fn)(void *ctx) = NULL;
  void *ctx = NULL;
  uint64_t now;
  uint32_t i;

  if (os_typed_sessions_pump_once())
    {
      return true;
    }

  now = os_typed_now_ns();
  for (i = 0u; i < OS_CFG_MAX_REQUESTS; i++)
    {
      void (*cancel_fn)(void *ctx, uint32_t reason) = NULL;
      void *cctx = NULL;

      flags = spin_lock_irqsave(&g_req_lock);
      struct os_request *r = &g_requests[i];
      if (r->in_use && !r->reaping && !r->completed && !r->cancel_requested &&
          r->deadline.monotonic_ns != UINT64_MAX &&
          now >= r->deadline.monotonic_ns)
        {
          r->cancel_requested = true;
          cancel_fn = r->cancel_fn;
          cctx = r->ctx;
        }

      spin_unlock_irqrestore(&g_req_lock, flags);
      if (cancel_fn != NULL)
        {
          cancel_fn(cctx, OS_TIMEOUT);
          return true;
        }
    }

  flags = spin_lock_irqsave(&g_req_lock);
  for (i = 0u; i < OS_CFG_MAX_REQUESTS; i++)
    {
      struct os_request *r = &g_requests[i];
      if (r->in_use && !r->reaping && r->work_queued && !r->work_running &&
          !r->completed)
        {
          target = r;
          target->work_queued = false;
          target->work_running = true;
          work_fn = target->work_fn;
          ctx = target->ctx;
          break;
        }
    }

  spin_unlock_irqrestore(&g_req_lock, flags);
  if (target == NULL)
    {
      return false;
    }

  if (work_fn != NULL)
    {
      work_fn(ctx);
    }

  flags = spin_lock_irqsave(&g_req_lock);
  target->work_running = false;
  try_finalize_request(target, flags);
  return true;
}

bool os_typed_dispatch_pump_once(void)
{
  irqstate_t flags;
  uint32_t i;

  /* 1. Deliver completed request callbacks */
  flags = spin_lock_irqsave(&g_req_lock);
  for (i = 0u; i < OS_CFG_MAX_REQUESTS; i++)
    {
      struct os_request *r = &g_requests[i];
      if (r->in_use && !r->reaping && r->completed && r->cb_queued &&
          !r->cb_running)
        {
          void (*deliver_fn)(void *ctx, os_request *req) = r->deliver_fn;
          void *ctx = r->ctx;
          struct os_session_core *sess = r->session;
          uint32_t waiters;
          uint32_t w;

          r->cb_queued = false;
          r->cb_running = true;
          spin_unlock_irqrestore(&g_req_lock, flags);

          if (deliver_fn != NULL)
            {
              deliver_fn(ctx, r);
            }

          flags = spin_lock_irqsave(&g_req_lock);
          r->cb_running = false;
          r->cb_done = true;
          waiters = r->waiters + 1u;
          r->post_pins++;
          spin_unlock_irqrestore(&g_req_lock, flags);

          for (w = 0u; w < waiters; w++)
            {
              nxsem_post(&r->cb_sem);
            }

          flags = spin_lock_irqsave(&g_req_lock);
          r->post_pins--;
          try_finalize_request(r, flags);
          os_typed_session_notify_close_progress(sess);
          return true;
        }
    }

  /* 2. Deliver queued subscription events */
  for (i = 0u; i < OS_CFG_MAX_SUBSCRIPTIONS; i++)
    {
      struct os_subscription *s = &g_subs[i];
      if (s->in_use && !s->reaping && !s->closing && !s->closed &&
          !s->cb_running && s->count > 0u)
        {
          uint8_t local_ev[OS_CFG_SUB_EVENT_MAX_BYTES];
          os_subscription_deliver_fn deliver_fn = s->deliver_fn;
          void *user_cb = s->user_cb;
          void *user_ctx = s->user_ctx;
          struct os_session_core *sess = s->session;
          uint32_t wake_posts = 0u;
          uint32_t w;
          bool closed_now = false;

          memcpy(local_ev, s->ring[s->head], s->event_size);
          s->head = (uint16_t)((s->head + 1u) % OS_CFG_SUB_EVENT_RING_DEPTH);
          s->count--;
          s->cb_running = true;
          spin_unlock_irqrestore(&g_req_lock, flags);

          deliver_fn(user_cb, user_ctx, local_ev);

          flags = spin_lock_irqsave(&g_req_lock);
          s->cb_running = false;
          if (s->closing && !s->closed)
            {
              s->closed = true;
              s->count = 0u;
              closed_now = true;
              wake_posts = s->close_waiters + 1u;
              s->post_pins++;
            }

          spin_unlock_irqrestore(&g_req_lock, flags);
          if (closed_now)
            {
              for (w = 0u; w < wake_posts; w++)
                {
                  nxsem_post(&s->close_sem);
                }

              flags = spin_lock_irqsave(&g_req_lock);
              s->post_pins--;
              try_finalize_sub(s, flags);
              os_typed_session_notify_close_progress(sess);
            }

          return true;
        }
    }

  spin_unlock_irqrestore(&g_req_lock, flags);
  return false;
}
