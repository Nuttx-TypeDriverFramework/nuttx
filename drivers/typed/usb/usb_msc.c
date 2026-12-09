#include <drivers/typed/usb/usb_msc_internal.h>

#include <string.h>

#ifdef __NuttX__
#  include <inttypes.h>
#  include <nuttx/kthread.h>
#  include <stdio.h>
#  include <stdlib.h>
#elif defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <Windows.h>
_Static_assert(sizeof(HANDLE) == sizeof(uintptr_t),
               "Win32 HANDLE must fit in uintptr_t");
#endif

typedef struct msc_listener_install
{
  os_usb_msc_listener *listener;
  uint32_t             event_mask;
} msc_listener_install;

typedef struct msc_event_pred_arg
{
  uint32_t start_abort;
  uint32_t event_mask;
} msc_event_pred_arg;

static os_typed_registry g_msc_registry = OS_TYPED_REGISTRY_INIT;

static void msc_copy_cstr(char *dst, size_t dst_cap, const char *src)
{
  size_t i = 0u;

  if (dst == NULL || dst_cap == 0u)
    {
      return;
    }

  if (src != NULL)
    {
      while (i + 1u < dst_cap && src[i] != '\0')
        {
          dst[i] = src[i];
          i++;
        }
    }
  dst[i] = '\0';
}

/* =========================================================================
 * Shared Wait-Queue, Op Acquire & Event Notification Helpers
 * ========================================================================= */

os_result msc_wq_wait_once_locked(os_typed_wait_queue *q,
                                  uint32_t *counter,
                                  spinlock_t *lock,
                                  irqstate_t *flags_io,
                                  os_deadline deadline,
                                  msc_wait_pred_fn still_waiting_locked,
                                  const struct os_usb_msc_port *port,
                                  uintptr_t arg)
{
  os_typed_waiter w;
  os_result wres;

  if (deadline.monotonic_ns == 0u || os_typed_deadline_expired(deadline))
    {
      return usb_class_res(OS_TIMEOUT);
    }

  spin_unlock_irqrestore(lock, *flags_io);
  if (!os_typed_waiter_init(&w, 0u))
    {
      *flags_io = spin_lock_irqsave(lock);
      return usb_class_res(OS_NO_MEMORY);
    }

  *flags_io = spin_lock_irqsave(lock);
  if (!still_waiting_locked(port, arg))
    {
      spin_unlock_irqrestore(lock, *flags_io);
      os_typed_waiter_destroy(&w);
      *flags_io = spin_lock_irqsave(lock);
      return OS_RESULT_OK;
    }

  if (counter != NULL)
    {
      __atomic_store_n(counter, *counter + 1u, __ATOMIC_RELEASE);
    }
  os_typed_wq_push_head_locked(q, &w);
  spin_unlock_irqrestore(lock, *flags_io);

  wres = os_typed_sem_wait_deadline(&w.sem, deadline, OS_DOMAIN_USB);

  *flags_io = spin_lock_irqsave(lock);
  (void)os_typed_wq_wait_finish_locked(q, &w, lock, flags_io, wres);
  if (counter != NULL && *counter > 0u)
    {
      __atomic_store_n(counter, *counter - 1u, __ATOMIC_RELEASE);
    }
  spin_unlock_irqrestore(lock, *flags_io);
  os_typed_waiter_destroy(&w);
  *flags_io = spin_lock_irqsave(lock);
  return wres;
}

static os_result msc_acquire_op(os_usb_msc handle,
                                bool allow_isr,
                                struct os_usb_msc_port **out_port,
                                uint32_t *out_abort_seq)
{
  os_typed_dev_sync *sync = NULL;
  os_result res;

  *out_port = NULL;
  res = os_typed_reg_acquire_op(&g_msc_registry, handle.v, OS_DOMAIN_USB,
                                allow_isr, false, out_abort_seq, &sync);
  if (res.code != OS_OK)
    {
      return res;
    }

  *out_port = msc_port_from_sync(sync);
  return OS_RESULT_OK;
}

static inline void msc_release_op(struct os_usb_msc_port *port)
{
  os_typed_session_release_op(&msc_priv(port)->sync.session);
}

void msc_emit_event(struct os_usb_msc_port *port, uint32_t events)
{
  usb_msc_sync_priv *priv;
  os_usb_msc_listener *cb = NULL;
  void (*cb_fn)(os_usb_msc_listener *self, uint32_t ev) = NULL;
  os_typed_waiter *wake_ev = NULL;
  uint32_t hit = 0u;
  irqstate_t flags;

  if (events == 0u || port == NULL ||
      !usb_class_init_load_acq(&port->initialized))
    {
      return;
    }

  priv = msc_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (os_typed_session_is_active_locked(&priv->sync.session))
    {
      port->pending_events |= events;
      wake_ev = msc_wake_event_locked(priv, OS_TYPED_WAIT_WOKEN);

      hit = port->listener_mask & events;
      if (port->listener != NULL && port->listener->on_event != NULL &&
          hit != 0u &&
          os_typed_session_try_enter_listener_locked(&priv->sync.session,
                                                     &priv->listener_slot))
        {
          cb = port->listener;
          cb_fn = cb->on_event;
        }
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake_ev);

  if (cb != NULL)
    {
      cb_fn(cb, hit);
      os_typed_session_leave_listener(&priv->sync.session,
                                      &priv->listener_slot);
    }
}

/* =========================================================================
 * Block Media Watcher & Unified Media Release (Detach / Media-Lost)
 * ========================================================================= */

static void msc_block_on_event(os_block_listener *self, uint32_t events)
{
  usb_msc_sync_priv *priv =
    OS_CONTAINER_OF(self, usb_msc_sync_priv, block_listener);
  struct os_usb_msc_port *port = msc_port_from_priv(priv);
  os_typed_waiter *wake = NULL;
  irqstate_t flags;

  if ((events & OS_BLOCK_EV_MEDIA_REMOVED) == 0u || port == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (usb_class_init_load_rlx(&port->initialized) &&
      !os_typed_session_is_resetting_locked(&priv->sync.session) &&
      (port->media_attached || priv->media_attaching))
    {
      port->media_removed_pending = true;
      wake = msc_wake_bot_locked(priv, OS_TYPED_WAIT_WOKEN);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake);
}

static void msc_unwatch_block_locked(struct os_usb_msc_port *port)
{
  usb_msc_sync_priv *priv = msc_priv(port);

  if (port->block_watch_dev != NULL)
    {
      (void)os_block_unwatch_media_device(port->block_watch_dev,
                                          &priv->block_listener);
      port->block_watch_dev = NULL;
    }
}

/* Caller MUST hold priv->media_lock */
os_result msc_release_media_locked(struct os_usb_msc_port *port,
                                   os_deadline deadline,
                                   bool sync_first,
                                   uint32_t event_bit)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  os_block old_blk;
  bool had_media;
  os_result close_res = OS_RESULT_OK;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  had_media = port->media_attached;
  old_blk = port->blk;
  port->blk.v = 0u;
  port->media_attached = false;
  port->media_read_only = false;
  port->host_ejected = false;
  port->ua_pending = false;
  port->prevent_removal = false;
  port->media_removed_pending = false;
  port->sector_count = 0u;
  port->sector_bytes = OS_USB_MSC_SECTOR_BYTES;
  port->sense_key = OS_USB_SCSI_SENSE_NOT_READY;
  port->sense_asc = OS_USB_SCSI_ASC_MEDIUM_NOT_PRESENT;
  port->sense_ascq = 0u;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (old_blk.v != 0u)
    {
      if (sync_first)
        {
          (void)os_block_sync(old_blk, deadline);
        }
      close_res = os_block_close(old_blk, deadline);
      if (close_res.code == OS_NOT_FOUND ||
          close_res.code == OS_NO_MEDIA ||
          close_res.code == OS_MEDIA_CHANGED)
        {
          close_res = OS_RESULT_OK;
        }
    }

  msc_unwatch_block_locked(port);

  if (had_media && event_bit != 0u)
    {
      msc_emit_event(port, event_bit);
    }

  return close_res;
}

/* =========================================================================
 * Poll Step & Opt-In Managed Service Worker Thread
 * ========================================================================= */

static bool msc_poll_still_waiting_locked(const struct os_usb_msc_port *port,
                                          uintptr_t arg)
{
  const msc_xfer_ctx *ctx = (const msc_xfer_ctx *)arg;

  return !msc_is_xfer_cancelled_locked(port, ctx) &&
         !(port->media_attached && port->media_removed_pending) &&
         port->configured &&
         !port->cbw_ready;
}

static bool msc_svc_idle_still_waiting_locked(
  const struct os_usb_msc_port *port,
  uintptr_t arg)
{
  const usb_msc_sync_priv *priv = msc_priv_const(port);
  (void)arg;

  return !port->service_stop_req &&
         !os_typed_session_is_closing_locked(&priv->sync.session) &&
         !port->configured &&
         !(port->media_attached && port->media_removed_pending);
}

static os_result msc_poll_step_port(struct os_usb_msc_port *port,
                                    uint32_t start_abort,
                                    os_deadline deadline,
                                    bool is_service)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  msc_xfer_ctx ctx;
  irqstate_t flags;

  memset(&ctx, 0, sizeof(ctx));
  ctx.start_abort = start_abort;
  ctx.is_service = is_service;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  for (; ; )
    {
      uint8_t cbw_copy[OS_USB_MSC_CBW_LEN];
      uint32_t cbw_len = 0u;
      os_result res;

      if (msc_is_xfer_cancelled_locked(port, &ctx))
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          return usb_class_res(OS_CANCELLED);
        }

      if (port->media_attached && port->media_removed_pending)
        {
          bool still_lost;

          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          res = os_typed_pi_lock_acquire(&priv->media_lock,
                                         OS_DEADLINE_INFINITE, OS_DOMAIN_USB);
          if (res.code != OS_OK)
            {
              return usb_class_norm_res(res);
            }

          flags = spin_lock_irqsave(&priv->sync.session.lock);
          still_lost = port->media_attached && port->media_removed_pending;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          if (still_lost)
            {
              msc_handle_media_lost_locked(port);
            }
          os_typed_pi_lock_release(&priv->media_lock);
          return OS_RESULT_OK;
        }

      if (port->configured && port->cbw_ready)
        {
          cbw_len = port->cbw_rx_len;
          if (cbw_len == OS_USB_MSC_CBW_LEN)
            {
              memcpy(cbw_copy, port->cbw_raw, OS_USB_MSC_CBW_LEN);
            }
          port->cbw_ready = false;
          port->cbw_rx_len = 0u;
          ctx.conn_gen = port->conn_gen;
          ctx.active_mps = port->active_mps;
          ctx.deadline = is_service
                           ? OS_DEADLINE_MS(OS_USB_MSC_IO_TIMEOUT_MS)
                           : deadline;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);

          res = os_typed_pi_lock_acquire(&priv->media_lock,
                                         OS_DEADLINE_INFINITE, OS_DOMAIN_USB);
          if (res.code != OS_OK)
            {
              return usb_class_norm_res(res);
            }
          res = msc_process_cbw_locked(port, cbw_len, cbw_copy, &ctx);
          os_typed_pi_lock_release(&priv->media_lock);
          return res;
        }

      if (!port->configured)
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          return usb_class_res(OS_DISCONNECTED);
        }

      res = msc_wq_wait_once_locked(&priv->bot_waiters_q, &port->bot_waiters,
                                    &priv->sync.session.lock, &flags,
                                    deadline, msc_poll_still_waiting_locked,
                                    port, (uintptr_t)&ctx);
      if (res.code != OS_OK)
        {
          bool pending_work =
            (port->media_attached && port->media_removed_pending) ||
            (port->configured && port->cbw_ready);
          bool canc = msc_is_xfer_cancelled_locked(port, &ctx);
          bool disc = !port->configured;

          if (pending_work)
            {
              continue;
            }
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          if (canc)
            {
              return usb_class_res(OS_CANCELLED);
            }
          return disc ? usb_class_res(OS_DISCONNECTED) : res;
        }
    }
}

static void msc_service_loop(struct os_usb_msc_port *port)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  irqstate_t flags;

  for (; ; )
    {
      os_result res;

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (port->service_stop_req ||
          os_typed_session_is_closing_locked(&priv->sync.session))
        {
          priv->svc_exiting = true;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          break;
        }

      if (!port->configured &&
          !(port->media_attached && port->media_removed_pending))
        {
          res = msc_wq_wait_once_locked(&priv->bot_waiters_q,
                                        &port->bot_waiters,
                                        &priv->sync.session.lock, &flags,
                                        OS_DEADLINE_MS(MSC_SVC_IDLE_WAIT_MS),
                                        msc_svc_idle_still_waiting_locked,
                                        port, 0u);
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          if (res.code != OS_OK && res.code != OS_TIMEOUT)
            {
              os_typed_force_wait_backoff();
            }
          continue;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      res = msc_poll_step_port(port, 0u,
                               OS_DEADLINE_MS(MSC_SVC_IDLE_WAIT_MS), true);
      if (res.code == OS_NO_MEMORY || res.code == OS_IO_ERROR)
        {
          os_typed_force_wait_backoff();
        }
    }

  (void)nxsem_post(&priv->svc_stopped_sem);
}

/* Isolated platform thread entry/spawn/join helpers (opt-in service only) */
#ifdef __NuttX__
static int msc_service_kthread(int argc, FAR char *argv[])
{
  if (argc >= 2 && argv[1] != NULL)
    {
      struct os_usb_msc_port *port =
        (struct os_usb_msc_port *)(uintptr_t)strtoull(argv[1], NULL, 16);
      if (port != NULL)
        {
          msc_service_loop(port);
        }
    }
  return 0;
}

static bool msc_thread_spawn(struct os_usb_msc_port *port,
                             int prio,
                             uint32_t stack_bytes)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  char ptr_str[24];
  FAR char *argv[2];
  pid_t tid;

  (void)snprintf(ptr_str, sizeof(ptr_str), "%" PRIxPTR, (uintptr_t)port);
  argv[0] = ptr_str;
  argv[1] = NULL;
  tid = kthread_create("usb_msc", prio, (int)stack_bytes,
                       msc_service_kthread, argv);
  if (tid < 0)
    {
      return false;
    }

  priv->svc_tid = tid;
  return true;
}

static void msc_thread_join(usb_msc_sync_priv *priv)
{
  priv->svc_tid = -1;
}
#elif defined(_WIN32)
static DWORD WINAPI msc_service_win32_thread(LPVOID arg)
{
  struct os_usb_msc_port *port = (struct os_usb_msc_port *)arg;
  if (port != NULL)
    {
      msc_service_loop(port);
    }
  return 0u;
}

static bool msc_thread_spawn(struct os_usb_msc_port *port,
                             int prio,
                             uint32_t stack_bytes)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  HANDLE th;

  (void)prio;
  (void)stack_bytes;
  th = CreateThread(NULL, 0, msc_service_win32_thread,
                    (LPVOID)port, 0, NULL);
  if (th == NULL)
    {
      return false;
    }

  priv->svc_thread = (uintptr_t)th;
  return true;
}

static void msc_thread_join(usb_msc_sync_priv *priv)
{
  HANDLE th = (HANDLE)priv->svc_thread;

  if (th != NULL)
    {
      (void)WaitForSingleObject(th, 2000u);
      CloseHandle(th);
      priv->svc_thread = 0u;
    }
}
#else
static void *msc_service_pthread(void *arg)
{
  struct os_usb_msc_port *port = (struct os_usb_msc_port *)arg;
  if (port != NULL)
    {
      msc_service_loop(port);
    }
  return NULL;
}

static bool msc_thread_spawn(struct os_usb_msc_port *port,
                             int prio,
                             uint32_t stack_bytes)
{
  usb_msc_sync_priv *priv = msc_priv(port);

  (void)prio;
  (void)stack_bytes;
  if (pthread_create(&priv->svc_thread, NULL, msc_service_pthread, port) != 0)
    {
      return false;
    }

  priv->svc_thread_valid = true;
  return true;
}

static void msc_thread_join(usb_msc_sync_priv *priv)
{
  if (priv->svc_thread_valid)
    {
      (void)pthread_join(priv->svc_thread, NULL);
      priv->svc_thread_valid = false;
    }
}
#endif

static void msc_service_reap_locked(struct os_usb_msc_port *port)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  irqstate_t flags;

  msc_thread_join(priv);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->service_running = false;
  port->service_stop_req = false;
  priv->svc_exiting = false;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
}

static os_result msc_service_stop_port(struct os_usb_msc_port *port,
                                       os_deadline deadline,
                                       bool cancel_close_on_fail)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  os_typed_waiter *wake = NULL;
  bool was_running;
  os_result wres;
  irqstate_t flags;

  wres = os_typed_pi_lock_acquire(&priv->svc_lock, deadline, OS_DOMAIN_USB);
  if (wres.code != OS_OK)
    {
      if (cancel_close_on_fail)
        {
          os_typed_session_cancel_close(&priv->sync.session);
        }
      return wres.code == OS_BUSY ? usb_class_res(OS_TIMEOUT)
                                  : usb_class_norm_res(wres);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  was_running = port->service_running;
  if (was_running)
    {
      port->service_stop_req = true;
      wake = msc_wake_bot_locked(priv, OS_TYPED_WAIT_CANCELLED);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (!was_running)
    {
      os_typed_pi_lock_release(&priv->svc_lock);
      return OS_RESULT_OK;
    }

  os_typed_wq_post(wake);
  wres = os_typed_sem_wait_deadline(&priv->svc_stopped_sem, deadline,
                                    OS_DOMAIN_USB);
  if (wres.code == OS_OK || nxsem_trywait(&priv->svc_stopped_sem) == 0)
    {
      msc_service_reap_locked(port);
      os_typed_pi_lock_release(&priv->svc_lock);
      return OS_RESULT_OK;
    }

  /* Timeout / cancel rollback: check atomically if worker already committed to
   * exiting; if not, clear service_stop_req (and roll back close if requested)
   * inside the same critical section so service_stop_req is never left latched.
   */
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (priv->svc_exiting)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_sem_drain_guaranteed_post(&priv->svc_stopped_sem);
      msc_service_reap_locked(port);
      os_typed_pi_lock_release(&priv->svc_lock);
      return OS_RESULT_OK;
    }

  if (!os_typed_session_is_resetting_locked(&priv->sync.session))
    {
      port->service_stop_req = false;
    }
  wake = cancel_close_on_fail
           ? os_typed_session_cancel_close_locked(&priv->sync.session)
           : NULL;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(wake);
  os_typed_pi_lock_release(&priv->svc_lock);
  return wres;
}

static void msc_service_stop_force(struct os_usb_msc_port *port)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  os_typed_waiter *wake = NULL;
  bool was_running;
  irqstate_t flags;

  os_typed_pi_lock_acquire_force(&priv->svc_lock);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  was_running = port->service_running;
  if (was_running)
    {
      port->service_stop_req = true;
      wake = msc_wake_bot_locked(priv, OS_TYPED_WAIT_CANCELLED);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (was_running)
    {
      os_typed_wq_post(wake);
      os_typed_sem_drain_guaranteed_post(&priv->svc_stopped_sem);
      msc_service_reap_locked(port);
    }
  os_typed_pi_lock_release(&priv->svc_lock);
}

/* =========================================================================
 * Driver Probe & Two-Pass Disconnect-First Family Reset
 * ========================================================================= */

static bool validate_msc_config(const os_usb_msc_family_config_t *cfg)
{
  uint32_t dma_align;
  uint32_t max_mps;
  uint32_t min_io;
  uint32_t min_cbw;
  uint32_t min_cbw_align;

  if (cfg == NULL ||
      !usb_class_ep_num_valid(cfg->ep_bulk_in) ||
      !usb_class_ep_num_valid(cfg->ep_bulk_out) ||
      cfg->fs_mps == 0u || cfg->fs_mps > OS_USB_FS_BULK_MPS ||
      cfg->hs_mps == 0u || cfg->hs_mps > OS_USB_HS_BULK_MPS)
    {
      return false;
    }

  dma_align = os_typed_dma_align_bytes();
  max_mps = usb_class_max_mps(cfg->fs_mps, cfg->hs_mps);
  min_io = max_mps > OS_USB_MSC_SECTOR_BYTES ? max_mps
                                             : OS_USB_MSC_SECTOR_BYTES;
  min_cbw = max_mps > OS_USB_FS_BULK_MPS ? max_mps : OS_USB_FS_BULK_MPS;
  min_cbw_align = max_mps > dma_align ? max_mps : dma_align;

  return usb_class_buf_valid(cfg->io_buf, cfg->io_buf_bytes,
                             min_io, dma_align, OS_USB_MSC_SECTOR_BYTES) &&
         usb_class_buf_valid(cfg->cbw_csw_buf, cfg->cbw_csw_bytes,
                             min_cbw, dma_align, min_cbw_align);
}

static bool msc_port_busy_for_reregister_locked(
  const struct os_usb_msc_port *port,
  const usb_msc_sync_priv *priv)
{
  return priv->sync.session.slot == 0u ||
         os_typed_session_is_busy_for_reregister_locked(&priv->sync.session) ||
         port->configured ||
         port->service_running ||
         port->poll_in_progress ||
         port->media_attached ||
         priv->media_attaching ||
         port->idle_cbw_running > 0u ||
         os_typed_listener_slot_is_busy_locked(&priv->listener_slot) ||
         !os_typed_wq_empty_locked(&priv->bot_waiters_q) ||
         !os_typed_wq_empty_locked(&priv->event_waiters_q);
}

static os_result usb_msc_probe(const os_device_desc *dev)
{
  const os_usb_msc_family_config_t *cfg;
  os_usb_dev_port *parent;
  os_usb_msc_instance *inst;
  struct os_usb_msc_port *port;
  usb_msc_sync_priv *priv;
  os_result res;
  irqstate_t rflags;
  irqstate_t sflags;

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }
  if (dev == NULL || dev->family != OS_FAMILY_USB_MSC ||
      dev->parent == NULL || dev->family_config == NULL ||
      dev->runtime == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  parent = os_usb_dev_port_from_device(dev->parent);
  if (parent == NULL)
    {
      return usb_class_res(OS_DEPENDENCY_FAILED);
    }

  cfg = (const os_usb_msc_family_config_t *)(uintptr_t)dev->family_config;
  if (!validate_msc_config(cfg))
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  inst = (os_usb_msc_instance *)(uintptr_t)dev->runtime;
  port = &inst->port;
  priv = msc_priv(port);

  /* Guard against active re-registration atomically under reg -> session */
  rflags = spin_lock_irqsave(&g_msc_registry.lock);
  if (g_msc_registry.resetting)
    {
      spin_unlock_irqrestore(&g_msc_registry.lock, rflags);
      return usb_class_res(OS_BUSY);
    }
  if (usb_class_init_load_acq(&port->initialized))
    {
      bool in_reg = priv->sync.reg_node.slot != 0u &&
                    os_typed_reg_find_locked(&g_msc_registry,
                                             priv->sync.reg_node.slot) ==
                      &priv->sync.reg_node;
      if (!in_reg)
        {
          spin_unlock_irqrestore(&g_msc_registry.lock, rflags);
          return usb_class_res(OS_BUSY);
        }

      sflags = spin_lock_irqsave(&priv->sync.session.lock);
      if (msc_port_busy_for_reregister_locked(port, priv))
        {
          res = usb_class_res(OS_BUSY);
        }
      else if (port->parent != parent ||
               port->config.first_interface != cfg->first_interface)
        {
          res = usb_class_res(OS_ALREADY_EXISTS);
        }
      else
        {
          port->config = *cfg;
          port->sector_bytes = OS_USB_MSC_SECTOR_BYTES;
          port->sense_key = OS_USB_SCSI_SENSE_NOT_READY;
          port->sense_asc = OS_USB_SCSI_ASC_MEDIUM_NOT_PRESENT;
          port->sense_ascq = 0u;
          port->prevent_removal = false;
          res = OS_RESULT_OK;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
      spin_unlock_irqrestore(&g_msc_registry.lock, rflags);
      return res;
    }
  if (priv->lock_ready)
    {
      sflags = spin_lock_irqsave(&priv->sync.session.lock);
      if (os_typed_session_is_busy_for_reregister_locked(&priv->sync.session) ||
          os_typed_listener_slot_is_busy_locked(&priv->listener_slot))
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
          spin_unlock_irqrestore(&g_msc_registry.lock, rflags);
          return usb_class_res(OS_BUSY);
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, sflags);
    }

  /* First-time (or post-family_reset) claim serialized inside g_msc_registry */
  memset(port, 0, offsetof(struct os_usb_msc_port, initialized));
  usb_class_claim_session_locked(&priv->sync, &priv->lock_ready,
                                 &port->initialized);
  spin_unlock_irqrestore(&g_msc_registry.lock, rflags);

  port->parent = parent;
  port->config = *cfg;
  port->sector_bytes = OS_USB_MSC_SECTOR_BYTES;
  port->sense_key = OS_USB_SCSI_SENSE_NOT_READY;
  port->sense_asc = OS_USB_SCSI_ASC_MEDIUM_NOT_PRESENT;

  port->fn.ops = &g_usb_msc_fn_ops;
  port->fn.parent = parent;
  port->fn.first_interface = cfg->first_interface;
  port->fn.interface_count = 1u;

  res = os_typed_pi_lock_init(&priv->media_lock);
  if (res.code != OS_OK)
    {
      res = usb_class_res(OS_NO_MEMORY);
      goto fail_unclaim;
    }
  res = os_typed_pi_lock_init(&priv->svc_lock);
  if (res.code != OS_OK)
    {
      res = usb_class_res(OS_NO_MEMORY);
      goto fail_media_lock;
    }
  if (nxsem_init(&priv->svc_stopped_sem, 0, 0) != 0)
    {
      res = usb_class_res(OS_NO_MEMORY);
      goto fail_svc_lock;
    }
  (void)nxsem_set_protocol(&priv->svc_stopped_sem, SEM_PRIO_NONE);
  os_typed_wq_init(&priv->bot_waiters_q);
  os_typed_wq_init(&priv->event_waiters_q);
  memset(&priv->block_listener, 0, sizeof(priv->block_listener));
#ifdef __NuttX__
  priv->svc_tid = -1;
#elif defined(_WIN32)
  priv->svc_thread = 0u;
#else
  memset(&priv->svc_thread, 0, sizeof(priv->svc_thread));
  priv->svc_thread_valid = false;
#endif
  priv->media_attaching = false;
  priv->svc_exiting = false;

  res = os_typed_listener_slot_init(&priv->listener_slot);
  if (res.code != OS_OK)
    {
      res = usb_class_res(OS_NO_MEMORY);
      goto fail_stopped_sem;
    }

  /* Zero background threads in probe() (DEC-2); default empty card slot */
  res = os_usb_dev_register_function(parent, &port->fn);
  if (res.code != OS_OK)
    {
      res = usb_class_norm_res(res);
      goto fail_listener_slot;
    }

  res = os_typed_reg_publish(&g_msc_registry, &priv->sync,
                             NULL, OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      (void)os_usb_dev_unregister_function(parent, &port->fn);
      res = usb_class_norm_res(res);
      goto fail_listener_slot;
    }

  return OS_RESULT_OK;

fail_listener_slot:
  os_typed_listener_slot_destroy(&priv->listener_slot);
fail_stopped_sem:
  (void)nxsem_destroy(&priv->svc_stopped_sem);
fail_svc_lock:
  os_typed_pi_lock_destroy(&priv->svc_lock);
fail_media_lock:
  os_typed_pi_lock_destroy(&priv->media_lock);
fail_unclaim:
  memset(port, 0, offsetof(struct os_usb_msc_port, initialized));
  usb_class_unclaim_probe_slot(&g_msc_registry, &priv->sync,
                               &port->initialized);
  return res;
}

OS_DRIVER_NO_CONFIG(os_usb_msc_driver, usb_msc_probe);

static os_typed_listener_slot *msc_listener_slot(os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, usb_msc_sync_priv, sync)->listener_slot;
}

static os_typed_listener_slot *msc_detach_listener_locked(
  os_typed_dev_sync *sync)
{
  struct os_usb_msc_port *port = msc_port_from_sync(sync);

  port->listener = NULL;
  port->listener_mask = 0u;
  return &msc_priv(port)->listener_slot;
}

static void msc_install_listener_locked(os_typed_dev_sync *sync, uintptr_t ctx)
{
  const msc_listener_install *inst = (const msc_listener_install *)ctx;
  struct os_usb_msc_port *port = msc_port_from_sync(sync);

  port->listener = inst->listener;
  port->listener_mask = inst->event_mask;
}

static os_typed_waiter *msc_reset_pass1_locked(os_typed_dev_sync *sync)
{
  struct os_usb_msc_port *port = msc_port_from_sync(sync);
  usb_msc_sync_priv *priv = msc_priv(port);
  os_typed_waiter *ready = NULL;
  os_typed_waiter **tail = &ready;

  port->listener = NULL;
  port->listener_mask = 0u;
  if (port->service_running)
    {
      port->service_stop_req = true;
    }
  os_typed_wq_splice(&tail,
                     msc_wake_bot_locked(priv, OS_TYPED_WAIT_CANCELLED));
  os_typed_wq_splice(&tail,
                     msc_wake_event_locked(priv, OS_TYPED_WAIT_CANCELLED));
  return ready;
}

static void msc_reset_pass1_drain(os_typed_dev_sync *sync)
{
  struct os_usb_msc_port *port = msc_port_from_sync(sync);
  usb_msc_sync_priv *priv = msc_priv(port);
  os_usb_dev_port *parent;
  irqstate_t flags;

  if (!usb_class_init_load_acq(&port->initialized))
    {
      return;
    }

  /* Disconnect-First (USB Core v3): unregister function FIRST in unlocked task
   * context to stop UDC, close all non-EP0 endpoints, and drain every bus_ref
   * callback (including empty-slot idle CBW responders) before teardown.
   */
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  parent = port->parent;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (parent != NULL)
    {
      (void)os_usb_dev_unregister_function(parent, &port->fn);
    }

  /* Drain active listener callbacks while reg->head remains visible for
   * concurrent os_usb_msc_set_listener(h, NULL, 0) callers.
   */
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  os_typed_listener_slot_drain_locked(&priv->listener_slot,
                                      &priv->sync.session.lock, &flags);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
}

static void msc_reset_pass2(os_typed_dev_sync *sync)
{
  struct os_usb_msc_port *cur = msc_port_from_sync(sync);
  usb_msc_sync_priv *priv = msc_priv(cur);
  os_typed_waiter *ready = NULL;
  os_typed_waiter **tail = &ready;
  irqstate_t flags;

  if (!usb_class_init_load_acq(&cur->initialized))
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  cur->configured = false;
  if (cur->service_running)
    {
      cur->service_stop_req = true;
    }
  os_typed_wq_splice(&tail,
                     msc_wake_bot_locked(priv, OS_TYPED_WAIT_CANCELLED));
  os_typed_wq_splice(&tail,
                     msc_wake_event_locked(priv, OS_TYPED_WAIT_CANCELLED));
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  os_typed_wq_post(ready);

  /* Quiesce all API ops and callbacks before stopping service or freeing media */
  os_typed_session_wait_quiesce_force(&priv->sync.session);
  msc_service_stop_force(cur);

  /* Release exclusive os_block & media watcher BEFORE block_family_reset */
  os_typed_pi_lock_acquire_force(&priv->media_lock);
  (void)msc_detach_media_locked(cur, OS_DEADLINE_MS(MSC_MEDIA_CLOSE_TIMEOUT_MS),
                                false);
  os_typed_pi_lock_release(&priv->media_lock);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  os_typed_listener_slot_wait_destroy_ready_locked(&priv->listener_slot,
                                                   &priv->sync.session.lock,
                                                   &flags);
  usb_class_init_store_rel(&cur->initialized, false);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_listener_slot_destroy(&priv->listener_slot);
  (void)nxsem_destroy(&priv->svc_stopped_sem);
  os_typed_pi_lock_destroy(&priv->svc_lock);
  os_typed_pi_lock_destroy(&priv->media_lock);

  /* Clear port payload strictly before session_destroy(), preserving atomic
   * initialized flag and sync_storage locks across reset.
   */
  memset(cur, 0, offsetof(struct os_usb_msc_port, initialized));
  os_typed_session_destroy(&priv->sync.session);
}

void os_usb_msc_family_reset(void)
{
  if (os_typed_in_bad_thread_context())
    {
      return;
    }

  os_typed_reg_reset_two_pass(&g_msc_registry,
                              msc_reset_pass1_locked,
                              msc_reset_pass1_drain,
                              msc_reset_pass2);
}

/* =========================================================================
 * Public Session, Media, Service & Event API
 * ========================================================================= */

static bool msc_open_still_waiting_locked(const struct os_usb_msc_port *port,
                                          uintptr_t arg)
{
  const usb_msc_sync_priv *priv = msc_priv_const(port);
  (void)arg;

  return !os_typed_session_is_resetting_locked(&priv->sync.session) &&
         !msc_is_ready_to_open_locked(port);
}

static os_result msc_open_port(struct os_usb_msc_port *port, os_usb_msc *out)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  os_deadline handoff_dl = OS_DEADLINE_MS(MSC_OPEN_HANDOFF_TIMEOUT_MS);
  uint32_t handle_u32 = 0u;
  os_result res;
  irqstate_t flags;

  res = os_typed_reg_begin_open(&g_msc_registry, &priv->sync,
                                OS_DOMAIN_USB, &handle_u32);
  if (res.code != OS_OK)
    {
      return res.code == OS_NOT_FOUND ? usb_class_res(OS_UNAVAILABLE) : res;
    }

  /* Let any sub-ms in-flight empty-slot BOT reply finish cleanly before
   * handing CBW ownership to the application session.
   */
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  for (; ; )
    {
      os_result wres;

      if (os_typed_session_is_resetting_locked(&priv->sync.session))
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          os_typed_session_abort_open(&priv->sync.session);
          return usb_class_res(OS_UNAVAILABLE);
        }

      if (msc_is_ready_to_open_locked(port))
        {
          port->listener = NULL;
          port->listener_mask = 0u;
          port->pending_events = 0u;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);

          if (!os_typed_session_commit_open(&priv->sync.session))
            {
              os_typed_session_abort_open(&priv->sync.session);
              return usb_class_res(OS_UNAVAILABLE);
            }

          out->v = handle_u32;
          return OS_RESULT_OK;
        }

      wres = msc_wq_wait_once_locked(&priv->bot_waiters_q, &port->bot_waiters,
                                     &priv->sync.session.lock, &flags,
                                     handoff_dl, msc_open_still_waiting_locked,
                                     port, 0u);
      if (wres.code != OS_OK)
        {
          bool resetting =
            os_typed_session_is_resetting_locked(&priv->sync.session);
          bool ready = !resetting && msc_is_ready_to_open_locked(port);

          if (ready)
            {
              continue;
            }
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          os_typed_session_abort_open(&priv->sync.session);
          if (resetting)
            {
              return usb_class_res(OS_UNAVAILABLE);
            }
          return wres.code == OS_NO_MEMORY ? wres : usb_class_res(OS_BUSY);
        }
    }
}

os_result os_usb_msc_open_device(const struct os_device_desc *dev,
                                 os_usb_msc *out)
{
  os_usb_msc_instance *inst;

  if (out != NULL)
    {
      *out = OS_USB_MSC_INVALID;
    }
  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }
  if (dev == NULL || out == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }
  if (dev->family != OS_FAMILY_USB_MSC)
    {
      return usb_class_res(OS_TYPE_MISMATCH);
    }
  if (dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL)
    {
      return usb_class_res(OS_UNAVAILABLE);
    }

  inst = (os_usb_msc_instance *)(uintptr_t)dev->runtime;
  return msc_open_port(&inst->port, out);
}

os_result os_usb_msc_open(const os_usb_msc_alias *alias, os_usb_msc *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_USB_MSC_INVALID;
    }
  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }
  if (alias == NULL || out == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  res = os_typed_resolve_alias_checked(alias->name, alias->optional,
                                       OS_FAMILY_USB_MSC, OS_DOMAIN_USB, &dev);
  return res.code == OS_OK ? os_usb_msc_open_device(dev, out) : res;
}

os_result os_usb_msc_open_path(const char *path, os_usb_msc *out)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out != NULL)
    {
      *out = OS_USB_MSC_INVALID;
    }
  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }
  if (out == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  res = os_typed_resolve_path_checked(path, OS_FAMILY_USB_MSC,
                                      OS_DOMAIN_USB, &dev);
  return res.code == OS_OK ? os_usb_msc_open_device(dev, out) : res;
}

static void msc_flush_tail_bot_on_close(struct os_usb_msc_port *port)
{
  usb_msc_sync_priv *priv = msc_priv(port);
  uint8_t cbw_copy[OS_USB_MSC_CBW_LEN];
  uint32_t cbw_len = 0u;
  uint16_t active_mps = 0u;
  uint32_t conn_gen = 0u;
  bool flush_idle_cbw = false;
  bool need_reset_recovery = false;
  os_typed_waiter *wake = NULL;
  irqstate_t flags;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (port->configured &&
      !os_typed_session_is_resetting_locked(&priv->sync.session))
    {
      conn_gen = port->conn_gen;
      if (port->cbw_ready)
        {
          cbw_len = port->cbw_rx_len;
          if (cbw_len == OS_USB_MSC_CBW_LEN)
            {
              memcpy(cbw_copy, port->cbw_raw, OS_USB_MSC_CBW_LEN);
            }
          port->cbw_ready = false;
          port->cbw_rx_len = 0u;
          active_mps = port->active_mps;
          port->idle_cbw_running++;
          flush_idle_cbw = true;
        }
      else if (port->bot_stage == (uint8_t)MSC_BOT_CBW_READY ||
               port->bot_stage == (uint8_t)MSC_BOT_DATA_IN ||
               port->bot_stage == (uint8_t)MSC_BOT_DATA_OUT ||
               port->bot_stage == (uint8_t)MSC_BOT_SEND_CSW)
        {
          need_reset_recovery = true;
        }
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (flush_idle_cbw)
    {
      msc_idle_handle_cbw(port, cbw_len, cbw_copy, active_mps, conn_gen);
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (port->idle_cbw_running > 0u)
        {
          port->idle_cbw_running--;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }
  else if (need_reset_recovery)
    {
      msc_enter_need_reset(port, true, conn_gen, true);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->listener = NULL;
  port->listener_mask = 0u;
  port->pending_events = 0u;
  if (port->idle_cbw_running == 0u)
    {
      wake = msc_wake_bot_locked(priv, OS_TYPED_WAIT_WOKEN);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  os_typed_wq_post(wake);
}

os_result os_usb_msc_close(os_usb_msc msc, os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  struct os_usb_msc_port *port;
  usb_msc_sync_priv *priv;
  os_typed_waiter *ready = NULL;
  os_typed_waiter **tail = &ready;
  os_result res;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  res = os_typed_reg_begin_close(&g_msc_registry, msc.v, OS_DOMAIN_USB,
                                 NULL, &sync);
  if (res.code != OS_OK)
    {
      return res;
    }

  port = msc_port_from_sync(sync);
  priv = msc_priv(port);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  os_typed_wq_splice(&tail,
                     msc_wake_bot_locked(priv, OS_TYPED_WAIT_CANCELLED));
  os_typed_wq_splice(&tail,
                     msc_wake_event_locked(priv, OS_TYPED_WAIT_CANCELLED));
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  os_typed_wq_post(ready);

  /* Stop managed service if running (rolls back stop_req + close on timeout) */
  res = msc_service_stop_port(port, deadline, true);
  if (res.code != OS_OK)
    {
      return res;
    }

  /* Drain active task ops and listener callbacks (auto-cancels close on fail) */
  res = os_typed_session_wait_quiesce(&priv->sync.session, deadline,
                                      OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      return res;
    }

  os_typed_pi_lock_acquire_force(&priv->media_lock);
  (void)msc_detach_media_locked(port, deadline, false);
  os_typed_pi_lock_release(&priv->media_lock);

  msc_flush_tail_bot_on_close(port);
  os_typed_session_finish_close(&priv->sync.session);
  return OS_RESULT_OK;
}

static os_result msc_attach_media_common(os_usb_msc msc,
                                         const os_block_alias *block_alias,
                                         const char *block_path,
                                         bool read_only)
{
  struct os_usb_msc_port *port = NULL;
  usb_msc_sync_priv *priv;
  const os_device_desc *block_dev = NULL;
  os_block blk = OS_BLOCK_INVALID;
  os_block_info binfo;
  bool is_alias = (block_alias != NULL);
  bool effective_ro;
  bool watching = false;
  os_result res;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }
  if (is_alias ? (block_alias->name == NULL || block_alias->name[0] == '\0')
               : (block_path == NULL || block_path[0] == '\0'))
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  res = msc_acquire_op(msc, false, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = msc_priv(port);
  res = os_typed_pi_lock_acquire(&priv->media_lock, OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      msc_release_op(port);
      return usb_class_norm_res(res);
    }

  if (port->media_removed_pending)
    {
      msc_handle_media_lost_locked(port);
    }
  if (port->media_attached)
    {
      res = usb_class_res(OS_BUSY);
      goto fail;
    }

  res = is_alias
          ? os_typed_resolve_alias_checked(block_alias->name,
                                           block_alias->optional,
                                           OS_FAMILY_BLOCK,
                                           OS_DOMAIN_STORAGE, &block_dev)
          : os_typed_resolve_path_checked(block_path, OS_FAMILY_BLOCK,
                                          OS_DOMAIN_STORAGE, &block_dev);
  if (res.code != OS_OK)
    {
      goto fail;
    }

  /* Watch physical removal BEFORE opening block device to close hot-pull race */
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->media_removed_pending = false;
  priv->media_attaching = true;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  memset(&priv->block_listener, 0, sizeof(priv->block_listener));
  priv->block_listener.on_event = msc_block_on_event;
  res = os_block_watch_media_device(block_dev, &priv->block_listener,
                                    OS_BLOCK_EV_MEDIA_REMOVED);
  if (res.code != OS_OK)
    {
      goto fail;
    }
  port->block_watch_dev = block_dev;
  watching = true;

  res = os_block_open_device(block_dev, &blk);
  if (res.code != OS_OK)
    {
      goto fail;
    }

  memset(&binfo, 0, sizeof(binfo));
  res = os_block_get_info(blk, &binfo);
  if (res.code != OS_OK)
    {
      goto fail;
    }
  if (binfo.sector_bytes != OS_USB_MSC_SECTOR_BYTES ||
      binfo.sector_count == 0u ||
      port->config.io_buf_bytes < binfo.sector_bytes)
    {
      res = usb_class_res(OS_UNSUPPORTED);
      goto fail;
    }

  effective_ro = read_only || ((binfo.flags & OS_BLOCK_FLAG_READ_ONLY) != 0u);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (port->media_removed_pending)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = usb_class_res(OS_NO_MEDIA);
      goto fail;
    }
  priv->media_attaching = false;
  port->blk = blk;
  port->media_attached = true;
  port->media_read_only = effective_ro;
  port->host_ejected = false;
  port->prevent_removal = false;
  port->media_removed_pending = false;
  port->ua_pending = true; /* Trigger Unit Attention 06/28/00 on next TUR/IO */
  port->sector_count = binfo.sector_count;
  port->sector_bytes = binfo.sector_bytes;
  port->sense_key = OS_USB_SCSI_SENSE_NO_SENSE;
  port->sense_asc = 0u;
  port->sense_ascq = 0u;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_pi_lock_release(&priv->media_lock);
  msc_emit_event(port, OS_USB_MSC_EV_ATTACHED);
  msc_release_op(port);
  return OS_RESULT_OK;

fail:
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (priv->media_attaching)
    {
      priv->media_attaching = false;
      port->media_removed_pending = false;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  if (blk.v != 0u)
    {
      (void)os_block_close(blk, OS_DEADLINE_MS(MSC_MEDIA_CLOSE_TIMEOUT_MS));
    }
  if (watching)
    {
      msc_unwatch_block_locked(port);
    }
  os_typed_pi_lock_release(&priv->media_lock);
  msc_release_op(port);
  return res;
}

os_result os_usb_msc_attach_media(os_usb_msc msc,
                                  const os_block_alias *block_alias,
                                  bool read_only)
{
  return msc_attach_media_common(msc, block_alias, NULL, read_only);
}

os_result os_usb_msc_attach_media_path(os_usb_msc msc,
                                       const char *block_path,
                                       bool read_only)
{
  return msc_attach_media_common(msc, NULL, block_path, read_only);
}

os_result os_usb_msc_detach_media(os_usb_msc msc, os_deadline deadline)
{
  struct os_usb_msc_port *port = NULL;
  usb_msc_sync_priv *priv;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  res = msc_acquire_op(msc, false, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = msc_priv(port);
  res = os_typed_pi_lock_acquire(&priv->media_lock, deadline, OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      msc_release_op(port);
      return res.code == OS_BUSY ? usb_class_res(OS_TIMEOUT)
                                 : usb_class_norm_res(res);
    }

  res = msc_detach_media_locked(port, deadline, true);
  os_typed_pi_lock_release(&priv->media_lock);
  msc_release_op(port);
  return res;
}

os_result os_usb_msc_poll_step(os_usb_msc msc, os_deadline deadline)
{
  struct os_usb_msc_port *port = NULL;
  usb_msc_sync_priv *priv;
  uint32_t start_abort = 0u;
  os_result res;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  res = msc_acquire_op(msc, false, &port, &start_abort);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = msc_priv(port);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (port->service_running || port->poll_in_progress)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      msc_release_op(port);
      return usb_class_res(OS_BUSY);
    }
  port->poll_in_progress = true;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = msc_poll_step_port(port, start_abort, deadline, false);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  port->poll_in_progress = false;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  msc_release_op(port);
  return res;
}

os_result os_usb_msc_abort(os_usb_msc msc)
{
  struct os_usb_msc_port *port = NULL;
  usb_msc_sync_priv *priv;
  os_typed_waiter *ready = NULL;
  os_typed_waiter **tail = &ready;
  os_result res;
  irqstate_t flags;

  res = msc_acquire_op(msc, true, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = msc_priv(port);
  res = os_typed_session_abort(&priv->sync.session, msc.v, OS_DOMAIN_USB);
  if (res.code == OS_OK)
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      os_typed_wq_splice(&tail,
                         msc_wake_bot_locked(priv, OS_TYPED_WAIT_CANCELLED));
      os_typed_wq_splice(&tail,
                         msc_wake_event_locked(priv, OS_TYPED_WAIT_CANCELLED));
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      os_typed_wq_post(ready);
    }

  msc_release_op(port);
  return res;
}

os_result os_usb_msc_service_start(os_usb_msc msc,
                                   const os_usb_msc_service_config *cfg)
{
  struct os_usb_msc_port *port = NULL;
  usb_msc_sync_priv *priv;
  int prio = OS_USB_MSC_DEFAULT_SVC_PRIO;
  uint32_t stack_bytes = OS_USB_MSC_DEFAULT_SVC_STACK;
  os_result res;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  if (cfg != NULL)
    {
      if (cfg->priority > 0)
        {
          prio = cfg->priority;
        }
      if (cfg->stack_bytes > 0u)
        {
          stack_bytes = cfg->stack_bytes;
        }
    }

  res = msc_acquire_op(msc, false, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = msc_priv(port);
  res = os_typed_pi_lock_acquire(&priv->svc_lock, OS_DEADLINE_INFINITE,
                                 OS_DOMAIN_USB);
  if (res.code != OS_OK)
    {
      msc_release_op(port);
      return usb_class_norm_res(res);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (os_typed_session_is_closing_locked(&priv->sync.session))
    {
      res = usb_class_res(OS_CANCELLED);
    }
  else if (port->service_running || port->poll_in_progress)
    {
      res = usb_class_res(OS_BUSY);
    }
  else
    {
      port->service_running = true;
      port->service_stop_req = false;
      priv->svc_exiting = false;
      res = OS_RESULT_OK;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (res.code == OS_OK)
    {
      os_typed_sem_drain(&priv->svc_stopped_sem);
      if (!msc_thread_spawn(port, prio, stack_bytes))
        {
          flags = spin_lock_irqsave(&priv->sync.session.lock);
          port->service_running = false;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          res = usb_class_res(OS_NO_MEMORY);
        }
    }

  os_typed_pi_lock_release(&priv->svc_lock);
  msc_release_op(port);
  return res;
}

os_result os_usb_msc_service_stop(os_usb_msc msc, os_deadline deadline)
{
  struct os_usb_msc_port *port = NULL;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }

  res = msc_acquire_op(msc, false, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = msc_service_stop_port(port, deadline, false);
  msc_release_op(port);
  return res;
}

os_result os_usb_msc_get_info(os_usb_msc msc, os_usb_msc_info *out)
{
  struct os_usb_msc_port *port = NULL;
  usb_msc_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  if (out == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  res = msc_acquire_op(msc, true, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = msc_priv(port);
  memset(out, 0, sizeof(*out));
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  out->io_buf_bytes = port->config.io_buf_bytes;
  out->bot_buf_bytes = port->config.cbw_csw_bytes;
  out->max_packet_size = port->config.hs_mps > port->config.fs_mps
                           ? port->config.hs_mps
                           : port->config.fs_mps;
  out->interface_number = port->config.first_interface;
  out->in_ep = os_usb_ep_addr_in(port->config.ep_bulk_in);
  out->out_ep = os_usb_ep_addr_out(port->config.ep_bulk_out);
  out->lun_count = 1u;
  msc_copy_cstr(out->vendor, sizeof(out->vendor), port->config.vendor_str);
  msc_copy_cstr(out->product, sizeof(out->product), port->config.product_str);
  msc_copy_cstr(out->revision, sizeof(out->revision),
                port->config.revision_str);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  msc_release_op(port);
  return OS_RESULT_OK;
}

os_result os_usb_msc_get_state(os_usb_msc msc, os_usb_msc_state *out)
{
  struct os_usb_msc_port *port = NULL;
  usb_msc_sync_priv *priv;
  os_result res;
  irqstate_t flags;

  if (out == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  res = msc_acquire_op(msc, true, &port, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = msc_priv(port);
  memset(out, 0, sizeof(*out));
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  out->configured      = port->configured;
  out->media_attached  = port->media_attached;
  out->read_only       = port->media_read_only;
  out->host_ejected    = port->host_ejected;
  out->service_running = port->service_running;
  out->active_mps      = port->active_mps;
  out->sector_count    = port->sector_count;
  out->sector_bytes    = port->sector_bytes;
  out->read_sectors    = port->read_sectors;
  out->write_sectors   = port->write_sectors;
  out->cmd_count       = port->cmd_count;
  out->error_count     = port->error_count;
  out->reset_count     = port->reset_count;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  msc_release_op(port);
  return OS_RESULT_OK;
}

os_result os_usb_msc_set_listener(os_usb_msc msc,
                                  os_usb_msc_listener *listener,
                                  uint32_t event_mask)
{
  bool disabling;
  msc_listener_install inst;

  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }
  if ((event_mask & ~(uint32_t)OS_USB_MSC_EV_ALL) != 0u ||
      (listener != NULL && listener->on_event == NULL))
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  disabling = (listener == NULL || event_mask == 0u);
  inst.listener = listener;
  inst.event_mask = event_mask;
  return usb_class_update_listener(
    &g_msc_registry, msc.v, disabling,
    msc_listener_slot, msc_detach_listener_locked,
    disabling ? NULL : msc_install_listener_locked,
    (uintptr_t)&inst);
}

static bool msc_event_still_waiting_locked(const struct os_usb_msc_port *port,
                                           uintptr_t arg)
{
  const msc_event_pred_arg *pa = (const msc_event_pred_arg *)arg;
  const usb_msc_sync_priv *priv = msc_priv_const(port);

  return !os_typed_session_is_aborted_locked(&priv->sync.session,
                                             pa->start_abort) &&
         (port->pending_events & pa->event_mask) == 0u;
}

os_result os_usb_msc_wait_event(os_usb_msc msc,
                                uint32_t event_mask,
                                os_deadline deadline,
                                uint32_t *out_events)
{
  struct os_usb_msc_port *port = NULL;
  usb_msc_sync_priv *priv;
  msc_event_pred_arg pred_arg;
  uint32_t start_abort = 0u;
  os_result res;
  irqstate_t flags;

  if (out_events != NULL)
    {
      *out_events = 0u;
    }
  if (os_typed_in_bad_thread_context())
    {
      return usb_class_res(OS_INVALID_CONTEXT);
    }
  if (event_mask == 0u ||
      (event_mask & ~(uint32_t)OS_USB_MSC_EV_ALL) != 0u ||
      out_events == NULL)
    {
      return usb_class_res(OS_INVALID_ARGUMENT);
    }

  res = msc_acquire_op(msc, false, &port, &start_abort);
  if (res.code != OS_OK)
    {
      return res;
    }

  priv = msc_priv(port);
  pred_arg.start_abort = start_abort;
  pred_arg.event_mask = event_mask;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  for (; ; )
    {
      uint32_t hit;
      os_result wres;

      if (os_typed_session_is_aborted_locked(&priv->sync.session, start_abort))
        {
          res = usb_class_res(OS_CANCELLED);
          break;
        }

      hit = port->pending_events & event_mask;
      if (hit != 0u)
        {
          port->pending_events &= ~hit;
          *out_events = hit;
          res = OS_RESULT_OK;
          break;
        }

      wres = msc_wq_wait_once_locked(&priv->event_waiters_q,
                                     NULL,
                                     &priv->sync.session.lock, &flags,
                                     deadline, msc_event_still_waiting_locked,
                                     port, (uintptr_t)&pred_arg);
      if (wres.code != OS_OK)
        {
          bool canc = os_typed_session_is_aborted_locked(&priv->sync.session,
                                                         start_abort);
          hit = port->pending_events & event_mask;
          if (!canc && hit != 0u)
            {
              port->pending_events &= ~hit;
              *out_events = hit;
              res = OS_RESULT_OK;
            }
          else
            {
              res = canc ? usb_class_res(OS_CANCELLED) : wres;
            }
          break;
        }
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  msc_release_op(port);
  return res;
}
