#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/platform/platform_internal.h>

#include <nuttx/typed/backend/can.h>
#include <nuttx/typed/backend/can_storage.h>
#include <nuttx/typed/can.h>
#include <nuttx/typed/platform.h>
#include <string.h>

#define OS_CAN_POLL_SLICE_NS UINT64_C(1000000)

enum
{
  CAN_WAKE_RX             = 1u << 0,
  CAN_WAKE_TX             = 1u << 1,
  CAN_WAKE_TX_GATE        = 1u << 2,
  CAN_WAKE_DRAIN          = 1u << 3,
  CAN_WAKE_HW_IO_WAIT     = 1u << 4,
  CAN_WAKE_CTRL_ABORTABLE = 1u << 5,
  CAN_WAKE_CTRL_ALL       = 1u << 6,
  CAN_WAKE_ALL            = CAN_WAKE_RX | CAN_WAKE_TX | CAN_WAKE_TX_GATE |
                            CAN_WAKE_DRAIN | CAN_WAKE_HW_IO_WAIT |
                            CAN_WAKE_CTRL_ALL,
  CAN_WAKE_ABORT          = CAN_WAKE_RX | CAN_WAKE_TX | CAN_WAKE_TX_GATE |
                            CAN_WAKE_DRAIN | CAN_WAKE_HW_IO_WAIT |
                            CAN_WAKE_CTRL_ABORTABLE
};

typedef struct can_gate
{
  os_typed_fifo_gate  tx_gate;
  os_typed_fifo_gate  ctrl_gate;      /* tag 0: non-abortable, 1: abortable */
  os_typed_drain_ref  hw_io;          /* tag 0: non-abortable, 1: abortable */
  os_typed_wait_queue rx_waiters;
  os_typed_wait_queue tx_waiters;
  os_typed_wait_queue drain_waiters;
  os_typed_wait_queue hw_io_waiters;
  bool                pending_tx_abort;
} can_gate;

typedef struct can_sync_priv
{
  os_typed_dev_sync      sync;
  os_typed_listener_slot listener_slot;
  can_gate               gate;
  uint32_t               bus_off_seq;
  volatile bool          recover_abort;
} can_sync_priv;

typedef struct can_reg_ctx
{
  os_typed_cb_ctx               base;
  os_can_backend               *hw;
  const os_can_family_config_t *fcfg;
} can_reg_ctx;

_Static_assert(offsetof(can_sync_priv, sync) == 0u,
               "can_sync_priv.sync must be first member");
_Static_assert(sizeof(can_sync_priv) <=
               sizeof(((struct os_can_dev *)0)->sync_storage),
               "os_can_dev.sync_storage too small for can_sync_priv");
_Static_assert(_Alignof(can_sync_priv) <= _Alignof(uint64_t),
               "os_can_dev.sync_storage alignment mismatch");

enum
{
  CAN_PRED_LISTEN_ONLY = 1u << 0,
  CAN_PRED_BUS_OFF     = 1u << 1,
  CAN_PRED_HONOR_ABORT = 1u << 2
};

typedef struct can_wait_pred
{
  os_can_dev *st;
  uint32_t    start_abort_seq;
  uint32_t    seq_before;
  uint8_t     flags;
} can_wait_pred;

static os_typed_registry g_can_registry = OS_TYPED_REGISTRY_INIT;

static inline os_result can_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_CAN, 0u, 0u);
}

static inline os_result can_err(uint16_t code, os_can_error_detail detail)
{
  return os_typed_res(code, OS_DOMAIN_CAN, 0u, (uint32_t)detail);
}

static inline bool can_poll_err_is_fatal(os_result pres)
{
  return pres.code != OS_OK &&
         pres.code != OS_TIMEOUT &&
         pres.code != OS_BUSY;
}

static inline can_sync_priv *dev_priv(os_can_dev *st)
{
  return (can_sync_priv *)(uintptr_t)st->sync_storage;
}

static inline const can_sync_priv *dev_priv_const(const os_can_dev *st)
{
  return (const can_sync_priv *)(uintptr_t)st->sync_storage;
}

static inline os_can_dev *can_from_sync(os_typed_dev_sync *sync)
{
  can_sync_priv *priv = OS_CONTAINER_OF(sync, can_sync_priv, sync);
  return (os_can_dev *)(uintptr_t)((uintptr_t)priv -
                                   offsetof(struct os_can_dev, sync_storage));
}

static inline bool valid_can_mode(os_can_mode mode)
{
  return mode == OS_CAN_MODE_NORMAL ||
         mode == OS_CAN_MODE_LISTEN_ONLY ||
         mode == OS_CAN_MODE_INTERNAL_LOOPBACK ||
         mode == OS_CAN_MODE_EXTERNAL_LOOPBACK;
}

static inline os_deadline bounded_poll_deadline(os_deadline deadline)
{
  return os_typed_poll_slice_deadline(deadline, OS_CAN_POLL_SLICE_NS);
}

static void can_gate_init(can_gate *g)
{
  os_typed_fifo_gate_init(&g->tx_gate);
  os_typed_fifo_gate_init(&g->ctrl_gate);
  os_typed_drain_init(&g->hw_io);
  os_typed_wq_init(&g->rx_waiters);
  os_typed_wq_init(&g->tx_waiters);
  os_typed_wq_init(&g->drain_waiters);
  os_typed_wq_init(&g->hw_io_waiters);
  g->pending_tx_abort = false;
}

static void can_reset_ring_and_gate_locked(os_can_dev *st,
                                           can_sync_priv *priv)
{
  st->rx_ring = NULL;
  st->rx_ring_frames = 0u;
  st->rx_head = 0u;
  st->rx_tail = 0u;
  st->rx_count = 0u;
  st->reader_busy = false;
  can_gate_init(&priv->gate);
}

static void can_reset_session_state_locked(os_can_dev *st,
                                           can_sync_priv *priv)
{
  can_reset_ring_and_gate_locked(st, priv);
  st->rx_frames = 0u;
  st->tx_frames = 0u;
  st->rx_hw_overrun_count = 0u;
  st->rx_sw_drop_count = 0u;
  st->tx_abort_count = 0u;
  st->error_warning_count = 0u;
  st->error_passive_count = 0u;
  st->bus_off_count = 0u;
  st->tx_space_seq = 0u;
  st->listener = NULL;
  st->listener_mask = 0u;
  st->current_mode = st->config.initial_mode;
  st->bus_off = false;
  priv->bus_off_seq = 0u;
  __atomic_store_n(&priv->recover_abort, false, __ATOMIC_RELEASE);
}

static os_result can_exec_hw_tx_abort(os_can_dev *st)
{
  can_sync_priv *priv = dev_priv(st);
  uint32_t aborted = 0u;
  os_result res = os_typed_norm_res(st->hw->ops->tx_abort_all(st->hw, &aborted),
                                    OS_DOMAIN_CAN);
  if (aborted > 0u)
    {
      irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);
      st->tx_abort_count = os_typed_sat_add_u32(st->tx_abort_count, aborted);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }

  return res;
}

static os_typed_waiter *can_wake_locked(can_sync_priv *priv,
                                        uint32_t mask,
                                        os_typed_wait_outcome outcome)
{
  os_typed_waiter *ready = NULL;
  os_typed_waiter **tail = &ready;

  if ((mask & CAN_WAKE_RX) != 0u)
    {
      os_typed_wq_splice(&tail,
        os_typed_wq_harvest_all_locked(&priv->gate.rx_waiters, outcome));
    }
  if ((mask & CAN_WAKE_TX) != 0u)
    {
      os_typed_wq_splice(&tail,
        os_typed_wq_harvest_all_locked(&priv->gate.tx_waiters, outcome));
    }
  if ((mask & CAN_WAKE_TX_GATE) != 0u)
    {
      os_typed_wq_splice(&tail,
        os_typed_fifo_gate_abort_all_locked(&priv->gate.tx_gate, outcome));
    }
  if ((mask & CAN_WAKE_DRAIN) != 0u)
    {
      os_typed_wq_splice(&tail,
        os_typed_wq_harvest_all_locked(&priv->gate.drain_waiters, outcome));
    }
  if ((mask & CAN_WAKE_HW_IO_WAIT) != 0u)
    {
      os_typed_wq_splice(&tail,
        os_typed_wq_harvest_all_locked(&priv->gate.hw_io_waiters, outcome));
    }
  if ((mask & CAN_WAKE_CTRL_ALL) != 0u)
    {
      os_typed_wq_splice(&tail,
        os_typed_fifo_gate_abort_all_locked(&priv->gate.ctrl_gate, outcome));
      os_typed_wq_splice(&tail,
        os_typed_drain_harvest_all_locked(&priv->gate.hw_io, outcome));
    }
  else if ((mask & CAN_WAKE_CTRL_ABORTABLE) != 0u)
    {
      os_typed_waiter *io_q = NULL;
      os_typed_wq_splice(&tail,
        os_typed_fifo_gate_abort_tag_locked(&priv->gate.ctrl_gate, 1u, true,
                                            outcome));
      os_typed_drain_harvest_tag_locked(&priv->gate.hw_io, 1u, true,
                                        outcome, &io_q);
      os_typed_wq_splice(&tail, io_q);
    }

  return ready;
}

static os_result can_acquire_op(os_can handle,
                                bool allow_isr,
                                bool cancel_on_close,
                                uint32_t *out_abort_seq,
                                os_can_dev **out_st)
{
  os_typed_dev_sync *sync = NULL;
  os_result res;

  *out_st = NULL;
  res = os_typed_reg_acquire_op(&g_can_registry, handle.v, OS_DOMAIN_CAN,
                                allow_isr, cancel_on_close, out_abort_seq,
                                &sync);
  if (res.code == OS_OK)
    {
      *out_st = can_from_sync(sync);
    }

  return res;
}

static inline void can_release_op(os_can_dev *st)
{
  os_typed_session_release_op(&dev_priv(st)->sync.session);
}

/* Single authoritative TX readiness predicate across all TX/drain/hw_io paths:
 *   priority order: aborted/closing > listen_only > bus_off
 */
static os_result can_check_tx_ready_locked(os_can_dev *st,
                                           uint32_t start_abort_seq,
                                           bool check_listen_only,
                                           bool check_bus_off)
{
  can_sync_priv *priv = dev_priv(st);

  if (os_typed_session_is_aborted_locked(&priv->sync.session, start_abort_seq))
    {
      return can_res(OS_CANCELLED);
    }
  if (check_listen_only && st->current_mode == OS_CAN_MODE_LISTEN_ONLY)
    {
      return can_err(OS_PERMISSION_DENIED, OS_CAN_ERR_LISTEN_ONLY);
    }
  if (check_bus_off && st->bus_off)
    {
      return can_err(OS_IO_ERROR, OS_CAN_ERR_BUS_OFF);
    }

  return OS_RESULT_OK;
}

static os_result can_tx_gate_check_locked(os_typed_fifo_gate *gate,
                                          uintptr_t tag,
                                          uint32_t check_arg,
                                          bool post_grant)
{
  can_gate *cg = OS_CONTAINER_OF(gate, can_gate, tx_gate);
  can_sync_priv *priv = OS_CONTAINER_OF(cg, can_sync_priv, gate);
  os_can_dev *st = can_from_sync(&priv->sync);
  (void)tag;
  (void)post_grant;

  return can_check_tx_ready_locked(st, check_arg, true, true);
}

static os_result acquire_tx_lock(os_can_dev *st,
                                 uint32_t start_abort_seq,
                                 os_deadline deadline)
{
  can_sync_priv *priv = dev_priv(st);
  os_result res;

  for (; ; )
    {
      res = os_typed_fifo_gate_acquire(&priv->gate.tx_gate,
                                       &priv->sync.session.lock,
                                       0u, start_abort_seq, deadline,
                                       OS_DOMAIN_CAN,
                                       can_tx_gate_check_locked);
      if (res.code != OS_CANCELLED)
        {
          return res;
        }

      {
        irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);
        os_result st_res = can_check_tx_ready_locked(st, start_abort_seq,
                                                     true, true);
        spin_unlock_irqrestore(&priv->sync.session.lock, flags);
        if (st_res.code != OS_OK)
          {
            return st_res;
          }
      }

      if (os_typed_deadline_expired(deadline))
        {
          return can_res(OS_TIMEOUT);
        }
    }
}

static inline void release_tx_lock(can_sync_priv *priv)
{
  os_typed_fifo_gate_release(&priv->gate.tx_gate, &priv->sync.session.lock);
}

static bool can_hw_io_busy_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  const can_wait_pred *p = (const can_wait_pred *)arg;
  can_sync_priv *priv = dev_priv(p->st);
  (void)q;

  if (can_check_tx_ready_locked(p->st, p->start_abort_seq,
                                (p->flags & CAN_PRED_LISTEN_ONLY) != 0u,
                                (p->flags & CAN_PRED_BUS_OFF) != 0u).code !=
      OS_OK)
    {
      return false;
    }

  return os_typed_fifo_gate_is_locked(&priv->gate.ctrl_gate);
}

static os_result acquire_hw_io(os_can_dev *st,
                               uint32_t start_abort_seq,
                               uint8_t pred_flags,
                               os_deadline deadline)
{
  can_sync_priv *priv = dev_priv(st);
  can_wait_pred pred;
  irqstate_t flags;
  os_result res;

  pred.st = st;
  pred.start_abort_seq = start_abort_seq;
  pred.seq_before = 0u;
  pred.flags = pred_flags;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  res = os_typed_wq_wait_deadline_locked(&priv->gate.hw_io_waiters,
                                         &priv->sync.session.lock,
                                         &flags, 0u,
                                         can_hw_io_busy_locked,
                                         (uintptr_t)&pred,
                                         deadline, OS_DOMAIN_CAN);
  if (res.code == OS_OK)
    {
      res = can_check_tx_ready_locked(st, start_abort_seq,
                                      (pred_flags & CAN_PRED_LISTEN_ONLY) != 0u,
                                      (pred_flags & CAN_PRED_BUS_OFF) != 0u);
      if (res.code == OS_OK &&
          !os_typed_drain_try_enter_locked(&priv->gate.hw_io))
        {
          res = can_res(OS_BUSY);
        }
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  return res;
}

static inline void release_hw_io(os_can_dev *st)
{
  can_sync_priv *priv = dev_priv(st);
  os_typed_drain_leave(&priv->gate.hw_io, &priv->sync.session.lock);
}

static inline bool can_ctrl_cancelled_locked(const can_sync_priv *priv,
                                             uint32_t start_abort_seq,
                                             bool honor_abort)
{
  return os_typed_session_is_teardown_locked(&priv->sync.session) ||
         (honor_abort && priv->sync.session.abort_seq != start_abort_seq);
}

static os_result can_ctrl_gate_check_locked(os_typed_fifo_gate *gate,
                                            uintptr_t tag,
                                            uint32_t check_arg,
                                            bool post_grant)
{
  can_gate *cg = OS_CONTAINER_OF(gate, can_gate, ctrl_gate);
  can_sync_priv *priv = OS_CONTAINER_OF(cg, can_sync_priv, gate);

  /* On post_grant, let acquire_ctrl_quiesce release via release_ctrl_quiesce()
   * so pending_tx_abort and hw_io_waiters are never stranded on rejection.
   */
  if (!post_grant && can_ctrl_cancelled_locked(priv, check_arg, tag != 0u))
    {
      return can_res(OS_CANCELLED);
    }

  return OS_RESULT_OK;
}

static bool can_ctrl_drain_busy_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  const can_wait_pred *p = (const can_wait_pred *)arg;
  can_sync_priv *priv = dev_priv(p->st);
  (void)q;

  return !os_typed_drain_is_idle_locked(&priv->gate.hw_io) &&
         !can_ctrl_cancelled_locked(priv, p->start_abort_seq,
                                    (p->flags & CAN_PRED_HONOR_ABORT) != 0u);
}

static void release_ctrl_quiesce(os_can_dev *st)
{
  can_sync_priv *priv = dev_priv(st);
  os_typed_waiter *ready = NULL;
  os_typed_waiter **tail = &ready;
  irqstate_t flags;

  for (; ; )
    {
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (priv->gate.pending_tx_abort &&
          !os_typed_session_is_teardown_locked(&priv->sync.session) &&
          st->hw != NULL && st->hw->ops != NULL &&
          st->hw->ops->tx_abort_all != NULL)
        {
          priv->gate.pending_tx_abort = false;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          (void)can_exec_hw_tx_abort(st);
          continue;
        }

      priv->gate.pending_tx_abort = false;
      os_typed_wq_splice(&tail,
        os_typed_fifo_gate_release_locked(&priv->gate.ctrl_gate));
      if (!os_typed_fifo_gate_is_locked(&priv->gate.ctrl_gate))
        {
          os_typed_wq_splice(&tail,
            os_typed_wq_harvest_all_locked(&priv->gate.hw_io_waiters,
                                           OS_TYPED_WAIT_WOKEN));
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      break;
    }

  os_typed_wq_post(ready);
}

static os_result acquire_ctrl_quiesce(os_can_dev *st,
                                      uint32_t start_abort_seq,
                                      bool honor_abort,
                                      os_deadline deadline)
{
  can_sync_priv *priv = dev_priv(st);
  uintptr_t tag = honor_abort ? 1u : 0u;
  can_wait_pred pred;
  irqstate_t flags;
  os_result res;

  /* Phase A: fair FIFO ownership of control plane */
  OS_TRY(os_typed_fifo_gate_acquire(&priv->gate.ctrl_gate,
                                    &priv->sync.session.lock,
                                    tag, start_abort_seq, deadline,
                                    OS_DOMAIN_CAN,
                                    can_ctrl_gate_check_locked));

  /* Phase B: drain in-flight data-plane HW operations */
  pred.st = st;
  pred.start_abort_seq = start_abort_seq;
  pred.seq_before = 0u;
  pred.flags = honor_abort ? (uint8_t)CAN_PRED_HONOR_ABORT : 0u;

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (can_ctrl_cancelled_locked(priv, start_abort_seq, honor_abort))
    {
      res = can_res(OS_CANCELLED);
    }
  else
    {
      res = os_typed_drain_wait_pred_deadline_locked(
        &priv->gate.hw_io,
        &priv->sync.session.lock,
        &flags, tag,
        can_ctrl_drain_busy_locked,
        (uintptr_t)&pred,
        deadline, OS_DOMAIN_CAN);
      if (res.code == OS_OK &&
          can_ctrl_cancelled_locked(priv, start_abort_seq, honor_abort))
        {
          res = can_res(OS_CANCELLED);
        }
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (res.code != OS_OK)
    {
      release_ctrl_quiesce(st);
    }

  return res;
}

static bool can_tx_seq_unchanged_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  const can_wait_pred *p = (const can_wait_pred *)arg;
  (void)q;

  if (can_check_tx_ready_locked(p->st, p->start_abort_seq,
                                (p->flags & CAN_PRED_LISTEN_ONLY) != 0u,
                                true).code != OS_OK)
    {
      return false;
    }

  return p->st->tx_space_seq == p->seq_before;
}

static bool can_rx_empty_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  const can_wait_pred *p = (const can_wait_pred *)arg;
  can_sync_priv *priv = dev_priv(p->st);
  (void)q;

  return p->st->rx_count == 0u &&
         !os_typed_session_is_aborted_locked(&priv->sync.session,
                                             p->start_abort_seq);
}

static os_result can_wait_tx_seq_locked(os_can_dev *st,
                                        os_typed_wait_queue *wq,
                                        uint32_t start_abort_seq,
                                        uint32_t seq_before,
                                        bool check_listen_only,
                                        os_deadline deadline,
                                        irqstate_t *flags_io)
{
  can_sync_priv *priv = dev_priv(st);
  bool has_poll = (st->hw->ops->poll_rx != NULL);
  os_deadline wait_dl = has_poll ? bounded_poll_deadline(deadline) : deadline;
  can_wait_pred pred;
  os_result wres;
  os_result st_res;

  pred.st = st;
  pred.start_abort_seq = start_abort_seq;
  pred.seq_before = seq_before;
  pred.flags = check_listen_only ? (uint8_t)CAN_PRED_LISTEN_ONLY : 0u;

  wres = os_typed_wq_wait_deadline_locked(wq, &priv->sync.session.lock,
                                          flags_io, 0u,
                                          can_tx_seq_unchanged_locked,
                                          (uintptr_t)&pred,
                                          wait_dl, OS_DOMAIN_CAN);
  st_res = can_check_tx_ready_locked(st, start_abort_seq,
                                     check_listen_only, true);
  if (st_res.code != OS_OK)
    {
      return st_res;
    }

  if (wres.code != OS_OK)
    {
      if (wres.code != OS_TIMEOUT ||
          (st->tx_space_seq == seq_before &&
           (!has_poll || os_typed_deadline_expired(deadline))))
        {
          return wres;
        }
    }

  return OS_RESULT_OK;
}

typedef struct can_listener_ctx
{
  os_typed_cb_ctx  base;
  os_can_listener *listener;
  uint32_t         event_mask;
} can_listener_ctx;

static os_typed_listener_slot *can_get_listener_slot(os_typed_dev_sync *sync)
{
  return &OS_CONTAINER_OF(sync, can_sync_priv, sync)->listener_slot;
}

static void can_detach_listener_locked(os_typed_dev_sync *sync)
{
  os_can_dev *st = can_from_sync(sync);

  st->listener = NULL;
  st->listener_mask = 0u;
}

static void can_install_listener_locked(os_typed_dev_sync *sync,
                                        os_typed_cb_ctx *base)
{
  os_can_dev *st = can_from_sync(sync);
  can_listener_ctx *ctx = OS_CONTAINER_OF(base, can_listener_ctx, base);

  st->listener = ctx->listener;
  st->listener_mask = ctx->event_mask;
}

static const os_typed_listener_update_ops g_can_listener_ops =
{
  .get_slot             = can_get_listener_slot,
  .check_locked         = NULL,
  .detach_locked        = can_detach_listener_locked,
  .install_locked       = can_install_listener_locked,
  .post_change_unlocked = NULL
};

/* =========================================================================
 * Family Reset, Backend Registration & Single-Lock ISR Notifications
 * =========================================================================
 */

static os_typed_waiter *can_reset_pass1_locked(os_typed_dev_sync *sync)
{
  os_can_dev *dev = can_from_sync(sync);
  can_sync_priv *priv = OS_CONTAINER_OF(sync, can_sync_priv, sync);

  dev->listener = NULL;
  dev->listener_mask = 0u;
  __atomic_store_n(&priv->recover_abort, true, __ATOMIC_RELEASE);
  return can_wake_locked(priv, CAN_WAKE_ALL, OS_TYPED_WAIT_CANCELLED);
}

static void can_reset_pass1_drain(os_typed_dev_sync *sync)
{
  can_sync_priv *priv = OS_CONTAINER_OF(sync, can_sync_priv, sync);

  if (!os_typed_dev_is_ready_acq(&sync->slot_state))
    {
      return;
    }

  os_typed_reg_reset_pass1_drain(sync, &priv->listener_slot);
}

static void can_reset_pass2(os_typed_dev_sync *sync)
{
  os_can_dev *dev = can_from_sync(sync);
  can_sync_priv *priv = OS_CONTAINER_OF(sync, can_sync_priv, sync);
  os_can_backend *hw;
  irqstate_t flags;
  bool was_open;
  bool was_quarantined;
  bool teardown_ok = true;

  if (!os_typed_dev_is_ready_acq(&sync->slot_state))
    {
      return;
    }

  os_typed_session_wait_quiesce_force(&sync->session);

  flags = spin_lock_irqsave(&sync->session.lock);
  was_open = os_typed_session_state_locked(&sync->session) !=
             OS_TYPED_SESS_CLOSED;
  was_quarantined = os_typed_sync_is_quarantined(sync);
  hw = dev->hw;
  spin_unlock_irqrestore(&sync->session.lock, flags);

  if (hw != NULL && hw->ops != NULL)
    {
      if ((was_open || was_quarantined) && hw->ops->close != NULL)
        {
          if (os_typed_norm_res(hw->ops->close(hw, OS_DEADLINE_MS(100u)),
                                OS_DOMAIN_CAN).code != OS_OK)
            {
              teardown_ok = false;
            }
        }
      if (teardown_ok && hw->ops->shutdown != NULL)
        {
          if (os_typed_norm_res(hw->ops->shutdown(hw),
                                OS_DOMAIN_CAN).code != OS_OK)
            {
              teardown_ok = false;
            }
        }
    }

  os_typed_sync_set_quarantined(sync, !teardown_ok);
  if (hw != NULL && teardown_ok)
    {
      __atomic_store_n(&hw->owner, NULL, __ATOMIC_RELEASE);
    }

  os_typed_reg_reset_pass2_destroy_listener(sync, &priv->listener_slot);
  os_typed_session_destroy(&sync->session);
  /* Preserve sync_storage (including hw_quarantined and spinlock). */
  memset(dev, 0, offsetof(struct os_can_dev, sync_storage));
}

void os_can_family_reset(void)
{
  os_typed_reg_reset_two_pass(&g_can_registry,
                              can_reset_pass1_locked,
                              can_reset_pass1_drain,
                              can_reset_pass2,
                              NULL);
}

static os_result can_reg_init_inplace(os_typed_dev_sync *sync,
                                      os_typed_cb_ctx *base)
{
  can_sync_priv *priv = OS_CONTAINER_OF(sync, can_sync_priv, sync);
  os_result res;
  (void)base;

  res = os_typed_listener_slot_init(&priv->listener_slot);
  if (res.code != OS_OK)
    {
      return res;
    }

  can_gate_init(&priv->gate);
  priv->bus_off_seq = 0u;
  __atomic_store_n(&priv->recover_abort, false, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static void can_reg_destroy_inplace(os_typed_dev_sync *sync,
                                    os_typed_cb_ctx *base)
{
  can_sync_priv *priv = OS_CONTAINER_OF(sync, can_sync_priv, sync);
  (void)base;

  os_typed_listener_slot_destroy(&priv->listener_slot);
}

static bool can_reg_is_busy_locked(const os_typed_dev_sync *sync,
                                   const os_typed_cb_ctx *base)
{
  const can_sync_priv *priv =
    OS_CONTAINER_OF(sync, const can_sync_priv, sync);
  (void)base;

  return os_typed_listener_slot_is_busy_locked(&priv->listener_slot);
}

static os_result can_reg_apply_locked(os_typed_dev_sync *sync,
                                      os_typed_cb_ctx *base,
                                      bool is_rereg)
{
  os_can_dev *st = can_from_sync(sync);
  can_reg_ctx *ctx = OS_CONTAINER_OF(base, can_reg_ctx, base);
  os_can_dev *cur_owner;

  cur_owner = __atomic_load_n(&ctx->hw->owner, __ATOMIC_ACQUIRE);

  if (cur_owner != NULL && cur_owner != st)
    {
      return can_res(OS_BUSY);
    }

  if (is_rereg)
    {
      if (st->hw != NULL && st->hw != ctx->hw)
        {
          __atomic_store_n(&st->hw->owner, NULL, __ATOMIC_RELEASE);
        }
    }
  else
    {
      memset(st, 0, offsetof(struct os_can_dev, sync_storage));
    }

  st->hw = ctx->hw;
  st->config = *ctx->fcfg;
  st->current_mode = ctx->fcfg->initial_mode;
  __atomic_store_n(&ctx->hw->owner, st, __ATOMIC_RELEASE);
  return OS_RESULT_OK;
}

static const os_typed_reg_ops g_can_reg_ops =
{
  .init_inplace    = can_reg_init_inplace,
  .destroy_inplace = can_reg_destroy_inplace,
  .is_busy_locked  = can_reg_is_busy_locked,
  .apply_locked    = can_reg_apply_locked
};

os_result os_can_register_device(const os_device_desc *dev,
                                 os_can_backend *hw)
{
  const os_can_family_config_t *fcfg;
  const os_can_backend_ops *ops;
  os_can_dev *st;
  can_sync_priv *priv;
  can_reg_ctx ctx;
  uint8_t dummy_dlc = 0u;

  if (os_typed_in_bad_thread_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || hw == NULL || hw->ops == NULL)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }
  OS_TRY(os_typed_validate_reg_dev(dev, OS_FAMILY_CAN, OS_DOMAIN_CAN));

  ops = hw->ops;
  if (ops->open == NULL || ops->start == NULL || ops->close == NULL ||
      ops->tx_try_enqueue == NULL || ops->tx_is_idle == NULL)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  fcfg = (const os_can_family_config_t *)(uintptr_t)dev->family_config;
  if (fcfg->rx_ring_buf == NULL ||
      ((uintptr_t)fcfg->rx_ring_buf % _Alignof(os_can_frame)) != 0u ||
      fcfg->nominal_bps == 0u ||
      fcfg->sw_rx_ring_frames < 2u ||
      !valid_can_mode(fcfg->initial_mode) ||
      (fcfg->brs_enabled &&
       (!fcfg->fd_enabled || fcfg->data_bps < fcfg->nominal_bps)) ||
      fcfg->max_payload_bytes == 0u ||
      !os_can_len_to_dlc(fcfg->max_payload_bytes, fcfg->fd_enabled, &dummy_dlc))
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  st = (os_can_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(st);
  ctx.base._tag = 0u;
  ctx.hw = hw;
  ctx.fcfg = fcfg;
  return os_typed_reg_register_or_update(&g_can_registry, &priv->sync,
                                         OS_DOMAIN_CAN, &g_can_reg_ops,
                                         &ctx.base);
}

static bool can_isr_lock_live(os_can_dev *dev,
                              bool require_ring_min2,
                              can_sync_priv **out_priv,
                              irqstate_t *out_flags)
{
  can_sync_priv *priv;
  irqstate_t flags;

  if (dev == NULL ||
      !os_typed_dev_is_ready_acq(&dev_priv_const(dev)->sync.slot_state))
    {
      return false;
    }

  priv = dev_priv(dev);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (!os_typed_dev_is_ready_acq(&priv->sync.slot_state) ||
      !os_typed_session_tracks_hw_locked(&priv->sync.session) ||
      dev->rx_ring == NULL ||
      (require_ring_min2 && dev->rx_ring_frames < 2u))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      return false;
    }

  *out_priv = priv;
  *out_flags = flags;
  return true;
}

static void can_arm_listener_locked(os_can_dev *dev,
                                    can_sync_priv *priv,
                                    uint32_t raw_events,
                                    os_can_listener **out_cb,
                                    void (**out_fn)(os_can_listener *self,
                                                    uint32_t events),
                                    uint32_t *out_matched)
{
  uint32_t matched;

  *out_cb = NULL;
  *out_fn = NULL;
  *out_matched = 0u;

  if (raw_events == 0u || dev->listener == NULL ||
      dev->listener->on_event == NULL)
    {
      return;
    }

  matched = raw_events & dev->listener_mask;
  if (matched != 0u &&
      os_typed_session_accepts_user_io_locked(&priv->sync.session) &&
      os_typed_session_try_enter_listener_locked(&priv->sync.session,
                                                 &priv->listener_slot))
    {
      OS_TYPED_LISTENER_SNAPSHOT(*out_cb, *out_fn, dev->listener, on_event);
      *out_matched = matched;
    }
}

static void can_finish_notify(can_sync_priv *priv,
                              os_typed_waiter *ready,
                              os_can_listener *cb,
                              void (*fn)(os_can_listener *self,
                                         uint32_t events),
                              uint32_t matched)
{
  os_typed_wq_post(ready);

  if (cb != NULL && fn != NULL)
    {
      fn(cb, matched);
      os_typed_session_leave_listener(&priv->sync.session,
                                      &priv->listener_slot);
    }
}

void os_can_backend_notify_rx(os_can_dev *dev, const os_can_frame *frame)
{
  can_sync_priv *priv;
  os_typed_waiter *ready = NULL;
  os_can_listener *cb = NULL;
  void (*fn)(os_can_listener *self, uint32_t events) = NULL;
  uint32_t matched = 0u;
  uint32_t ev;
  irqstate_t flags;

  if (frame == NULL || !can_isr_lock_live(dev, true, &priv, &flags))
    {
      return;
    }

  if (dev->rx_count >= dev->rx_ring_frames)
    {
      dev->rx_sw_drop_count = os_typed_sat_add_u32(dev->rx_sw_drop_count, 1u);
      ev = (uint32_t)OS_CAN_EV_RX_OVERRUN;
    }
  else
    {
      memcpy(&dev->rx_ring[dev->rx_tail], frame, sizeof(os_can_frame));
      dev->rx_tail++;
      if (dev->rx_tail >= dev->rx_ring_frames)
        {
          dev->rx_tail = 0u;
        }
      dev->rx_count++;
      dev->rx_frames++;
      ev = (uint32_t)OS_CAN_EV_RX_READY;
      ready = can_wake_locked(priv, CAN_WAKE_RX, OS_TYPED_WAIT_WOKEN);
    }

  can_arm_listener_locked(dev, priv, ev, &cb, &fn, &matched);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  can_finish_notify(priv, ready, cb, fn, matched);
}

void os_can_backend_notify_tx_space(os_can_dev *dev, uint32_t completed_count)
{
  can_sync_priv *priv;
  os_typed_waiter *ready;
  os_can_listener *cb = NULL;
  void (*fn)(os_can_listener *self, uint32_t events) = NULL;
  uint32_t matched = 0u;
  uint32_t ev = (completed_count > 0u) ? (uint32_t)OS_CAN_EV_TX_COMPLETE : 0u;
  irqstate_t flags;

  if (!can_isr_lock_live(dev, false, &priv, &flags))
    {
      return;
    }

  dev->tx_frames += (uint64_t)completed_count;
  dev->tx_space_seq++;
  ready = can_wake_locked(priv, CAN_WAKE_TX | CAN_WAKE_DRAIN,
                          OS_TYPED_WAIT_WOKEN);
  can_arm_listener_locked(dev, priv, ev, &cb, &fn, &matched);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  can_finish_notify(priv, ready, cb, fn, matched);
}

void os_can_backend_notify_event(os_can_dev *dev, uint32_t events)
{
  can_sync_priv *priv;
  os_typed_waiter *ready = NULL;
  os_can_listener *cb = NULL;
  void (*fn)(os_can_listener *self, uint32_t events) = NULL;
  uint32_t matched = 0u;
  uint32_t masked = events & (uint32_t)OS_CAN_EV_ALL;
  irqstate_t flags;

  if (masked == 0u || !can_isr_lock_live(dev, false, &priv, &flags))
    {
      return;
    }

  if ((masked & (uint32_t)OS_CAN_EV_ERROR_WARNING) != 0u)
    {
      dev->error_warning_count =
        os_typed_sat_add_u32(dev->error_warning_count, 1u);
    }
  if ((masked & (uint32_t)OS_CAN_EV_ERROR_PASSIVE) != 0u)
    {
      dev->error_passive_count =
        os_typed_sat_add_u32(dev->error_passive_count, 1u);
    }
  if ((masked & (uint32_t)OS_CAN_EV_RX_OVERRUN) != 0u)
    {
      dev->rx_hw_overrun_count =
        os_typed_sat_add_u32(dev->rx_hw_overrun_count, 1u);
    }
  if ((masked & (uint32_t)OS_CAN_EV_BUS_OFF) != 0u)
    {
      dev->bus_off_count = os_typed_sat_add_u32(dev->bus_off_count, 1u);
      dev->bus_off = true;
      priv->bus_off_seq++;
      ready = can_wake_locked(priv,
                              CAN_WAKE_TX | CAN_WAKE_TX_GATE |
                              CAN_WAKE_DRAIN | CAN_WAKE_HW_IO_WAIT,
                              OS_TYPED_WAIT_CANCELLED);
    }

  can_arm_listener_locked(dev, priv, masked, &cb, &fn, &matched);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  can_finish_notify(priv, ready, cb, fn, matched);
}

/* =========================================================================
 * Lifecycle APIs
 * =========================================================================
 */

os_result os_can_open_device(const os_device_desc *dev, os_can *out)
{
  os_can_dev *st;
  can_sync_priv *priv;
  uint32_t handle_u32 = 0u;
  irqstate_t flags;
  os_result res;

  OS_TRY(os_typed_open_device_checked(dev, OS_FAMILY_CAN, OS_DOMAIN_CAN,
                                      out != NULL ? &out->v : NULL));

  st = (os_can_dev *)(uintptr_t)dev->runtime;
  priv = dev_priv(st);
  res = os_typed_reg_begin_open(&g_can_registry, &priv->sync,
                                OS_DOMAIN_CAN, &handle_u32);
  if (res.code != OS_OK)
    {
      return (res.code == OS_NOT_FOUND) ? can_res(OS_UNAVAILABLE) : res;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  can_reset_session_state_locked(st, priv);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = st->hw->ops->open(st->hw);
  if (res.code != OS_OK)
    {
      goto fail_abort;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (os_typed_session_is_resetting_locked(&priv->sync.session))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      res = can_res(OS_UNAVAILABLE);
      goto fail_close;
    }
  st->rx_ring = st->config.rx_ring_buf;
  st->rx_ring_frames = (uint32_t)st->config.sw_rx_ring_frames;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  /* Stay OPENING across hw->ops->start(): startup ISRs are live while external
   * threads cannot observe the handle until commit_open succeeds.
   */
  res = st->hw->ops->start(st->hw);
  if (res.code != OS_OK)
    {
      goto fail_close;
    }

  if (!os_typed_session_commit_open(&priv->sync.session))
    {
      res = can_res(OS_UNAVAILABLE);
      goto fail_close;
    }

  out->v = handle_u32;
  return OS_RESULT_OK;

fail_close:
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  st->rx_ring = NULL;
  st->rx_ring_frames = 0u;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (os_typed_norm_res(st->hw->ops->close(st->hw, OS_DEADLINE_MS(100u)),
                        OS_DOMAIN_CAN).code != OS_OK)
    {
      os_typed_sync_set_quarantined(&priv->sync, true);
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  can_reset_session_state_locked(st, priv);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

fail_abort:
  os_typed_session_abort_open(&priv->sync.session);
  return os_typed_norm_res(res, OS_DOMAIN_CAN);
}

os_result os_can_open(const os_can_alias *alias, os_can *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_CAN_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  if (alias == NULL || out == NULL)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_alias_checked(alias->name, alias->optional,
                                        OS_FAMILY_CAN, OS_DOMAIN_CAN, &dev));
  return os_can_open_device(dev, out);
}

os_result os_can_open_path(const char *path, os_can *out)
{
  const os_device_desc *dev = NULL;

  if (out != NULL)
    {
      *out = OS_CAN_INVALID;
    }

  if (os_typed_in_bad_thread_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  if (out == NULL)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_typed_resolve_path_checked(path, OS_FAMILY_CAN,
                                       OS_DOMAIN_CAN, &dev));
  return os_can_open_device(dev, out);
}

os_result os_can_close(os_can can, os_deadline deadline)
{
  os_typed_dev_sync *sync = NULL;
  os_can_dev *st;
  can_sync_priv *priv;
  os_typed_waiter *ready;
  irqstate_t flags;
  os_result close_res;

  if (os_typed_in_bad_thread_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(os_typed_reg_begin_close(&g_can_registry, can.v, OS_DOMAIN_CAN,
                                  NULL, &sync));
  st = can_from_sync(sync);
  priv = OS_CONTAINER_OF(sync, can_sync_priv, sync);

  flags = spin_lock_irqsave(&sync->session.lock);
  __atomic_store_n(&priv->recover_abort, true, __ATOMIC_RELEASE);
  ready = can_wake_locked(priv, CAN_WAKE_ALL, OS_TYPED_WAIT_CANCELLED);
  spin_unlock_irqrestore(&sync->session.lock, flags);
  os_typed_wq_post(ready);

  /* Keep st->listener and ring/gate intact until hw->ops->close() succeeds so
   * failed quiesce or failed close rolls back cleanly for retry without
   * letting a new session attach to unquiesced hardware.
   */
  OS_TRY(os_typed_session_wait_quiesce(&sync->session, deadline,
                                       OS_DOMAIN_CAN));

  close_res = os_typed_norm_res(st->hw->ops->close(st->hw, deadline),
                                OS_DOMAIN_CAN);
  if (close_res.code != OS_OK)
    {
      os_typed_waiter *wake;

      flags = spin_lock_irqsave(&sync->session.lock);
      __atomic_store_n(&priv->recover_abort, false, __ATOMIC_RELEASE);
      wake = os_typed_session_cancel_close_locked(&sync->session);
      spin_unlock_irqrestore(&sync->session.lock, flags);
      os_typed_wq_post(wake);
      return close_res;
    }

  flags = spin_lock_irqsave(&sync->session.lock);
  st->listener = NULL;
  st->listener_mask = 0u;
  can_reset_ring_and_gate_locked(st, priv);
  spin_unlock_irqrestore(&sync->session.lock, flags);

  os_typed_session_finish_close(&sync->session);
  return OS_RESULT_OK;
}

/* =========================================================================
 * Transmit, Drain, Receive & Abort APIs
 * =========================================================================
 */

static os_result validate_tx_frame(const os_can_family_config_t *cfg,
                                   const os_can_frame *frame)
{
  const uint32_t known_flags = (uint32_t)(OS_CAN_FRAME_EXT |
                                          OS_CAN_FRAME_RTR |
                                          OS_CAN_FRAME_FD |
                                          OS_CAN_FRAME_BRS |
                                          OS_CAN_FRAME_ESI);
  bool is_ext;
  bool is_rtr;
  bool is_fd;
  bool is_brs;
  uint32_t max_id;
  uint8_t dlc = 0u;

  if ((frame->flags & ~known_flags) != 0u)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  is_ext = (frame->flags & (uint32_t)OS_CAN_FRAME_EXT) != 0u;
  is_rtr = (frame->flags & (uint32_t)OS_CAN_FRAME_RTR) != 0u;
  is_fd  = (frame->flags & (uint32_t)OS_CAN_FRAME_FD) != 0u;
  is_brs = (frame->flags & (uint32_t)OS_CAN_FRAME_BRS) != 0u;
  max_id = is_ext ? OS_CAN_EXT_ID_MAX : OS_CAN_STD_ID_MAX;

  if (frame->id > max_id || (is_fd && is_rtr))
    {
      return can_res(OS_INVALID_ARGUMENT);
    }
  if (is_fd && !cfg->fd_enabled)
    {
      return can_err(OS_UNSUPPORTED, OS_CAN_ERR_FD_UNSUPPORTED);
    }
  if (is_brs)
    {
      if (!is_fd)
        {
          return can_res(OS_INVALID_ARGUMENT);
        }
      if (!cfg->brs_enabled)
        {
          return can_err(OS_UNSUPPORTED, OS_CAN_ERR_FD_UNSUPPORTED);
        }
    }
  if (!os_can_len_to_dlc(frame->len, is_fd, &dlc) ||
      frame->len > cfg->max_payload_bytes)
    {
      return can_err(OS_INVALID_ARGUMENT, OS_CAN_ERR_INVALID_DLC);
    }

  return OS_RESULT_OK;
}

os_result os_can_send(os_can can,
                      const os_can_frame *frame,
                      os_deadline deadline)
{
  os_can_dev *st = NULL;
  can_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  bool retried_immediate_poll = false;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  if (frame == NULL)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(can_acquire_op(can, false, false, &start_abort_seq, &st));
  priv = dev_priv(st);

  res = validate_tx_frame(&st->config, frame);
  if (res.code != OS_OK)
    {
      goto out_release_op;
    }

  res = acquire_tx_lock(st, start_abort_seq, deadline);
  if (res.code != OS_OK)
    {
      goto out_release_op;
    }

  for (; ; )
    {
      uint32_t seq_before;
      os_result pres = OS_RESULT_OK;

      res = acquire_hw_io(st, start_abort_seq,
                          (uint8_t)(CAN_PRED_LISTEN_ONLY | CAN_PRED_BUS_OFF),
                          deadline);
      if (res.code != OS_OK)
        {
          break;
        }

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      seq_before = st->tx_space_seq;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      res = os_typed_norm_res(st->hw->ops->tx_try_enqueue(st->hw, frame),
                              OS_DOMAIN_CAN);
      if (res.code == OS_BUSY && st->hw->ops->poll_rx != NULL)
        {
          pres = os_typed_norm_res(st->hw->ops->poll_rx(st->hw),
                                   OS_DOMAIN_CAN);
        }

      release_hw_io(st);

      if (res.code != OS_BUSY)
        {
          break;
        }
      if (can_poll_err_is_fatal(pres))
        {
          res = pres;
          break;
        }

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      res = can_check_tx_ready_locked(st, start_abort_seq, true, true);
      if (res.code != OS_OK)
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          break;
        }
      if (st->tx_space_seq != seq_before)
        {
          bool expired = os_typed_deadline_expired(deadline);
          if (!expired || !retried_immediate_poll)
            {
              if (expired)
                {
                  retried_immediate_poll = true;
                }
              spin_unlock_irqrestore(&priv->sync.session.lock, flags);
              continue;
            }
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          res = can_res(OS_TIMEOUT);
          break;
        }

      res = can_wait_tx_seq_locked(st, &priv->gate.tx_waiters,
                                   start_abort_seq, seq_before,
                                   true, deadline, &flags);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      if (res.code != OS_OK)
        {
          break;
        }
    }

  release_tx_lock(priv);
out_release_op:
  can_release_op(st);
  return res;
}

os_result os_can_drain(os_can can, os_deadline deadline)
{
  os_can_dev *st = NULL;
  can_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(can_acquire_op(can, false, false, &start_abort_seq, &st));
  priv = dev_priv(st);

  for (; ; )
    {
      uint32_t seq_before;
      bool tx_idle;

      res = acquire_hw_io(st, start_abort_seq, (uint8_t)CAN_PRED_BUS_OFF,
                          deadline);
      if (res.code != OS_OK)
        {
          break;
        }

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      seq_before = st->tx_space_seq;
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);

      if (st->hw->ops->poll_rx != NULL)
        {
          os_result pres = os_typed_norm_res(st->hw->ops->poll_rx(st->hw),
                                             OS_DOMAIN_CAN);
          if (can_poll_err_is_fatal(pres))
            {
              release_hw_io(st);
              res = pres;
              break;
            }

          flags = spin_lock_irqsave(&priv->sync.session.lock);
          res = can_check_tx_ready_locked(st, start_abort_seq, false, true);
          seq_before = st->tx_space_seq;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          if (res.code != OS_OK)
            {
              release_hw_io(st);
              break;
            }
        }

      tx_idle = st->hw->ops->tx_is_idle(st->hw);
      release_hw_io(st);
      if (tx_idle)
        {
          res = OS_RESULT_OK;
          break;
        }

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      res = can_check_tx_ready_locked(st, start_abort_seq, false, true);
      if (res.code != OS_OK)
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          break;
        }
      if (os_typed_deadline_expired(deadline))
        {
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);
          res = can_res(OS_TIMEOUT);
          break;
        }
      res = can_wait_tx_seq_locked(st, &priv->gate.drain_waiters,
                                   start_abort_seq, seq_before,
                                   false, deadline, &flags);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      if (res.code != OS_OK)
        {
          break;
        }
    }

  can_release_op(st);
  return res;
}

static os_result can_read_frames(os_can can,
                                 os_can_frame *out_frames,
                                 uint32_t max_frames,
                                 os_deadline deadline,
                                 uint32_t *out_count)
{
  os_can_dev *st = NULL;
  can_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  irqstate_t flags;
  os_result res;

  if (out_count != NULL)
    {
      *out_count = 0u;
    }

  if (os_typed_in_bad_thread_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  if (out_frames == NULL || max_frames == 0u)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(can_acquire_op(can, false, false, &start_abort_seq, &st));
  priv = dev_priv(st);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (st->reader_busy)
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      can_release_op(st);
      return can_res(OS_BUSY);
    }
  st->reader_busy = true;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  for (; ; )
    {
      bool has_poll = (st->hw->ops->poll_rx != NULL);
      os_deadline wait_dl;
      can_wait_pred pred;
      os_result wres;

      flags = spin_lock_irqsave(&priv->sync.session.lock);
      if (os_typed_session_is_aborted_locked(&priv->sync.session,
                                             start_abort_seq))
        {
          res = can_res(OS_CANCELLED);
          goto out_unlock;
        }

      if (st->rx_count > 0u)
        {
          uint32_t to_copy = (st->rx_count < max_frames) ? st->rx_count
                                                         : max_frames;
          uint32_t head = st->rx_head;
          uint32_t cap = st->rx_ring_frames;
          os_can_frame *ring = st->rx_ring;
          uint32_t first_part = cap - head;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);

          /* Single reader owns [head, head + to_copy): producer drops rather
           * than overwrites, and close() drains active_ops before unmapping.
           */
          if (first_part >= to_copy)
            {
              memcpy(out_frames, ring + head,
                     (size_t)to_copy * sizeof(os_can_frame));
            }
          else
            {
              memcpy(out_frames, ring + head,
                     (size_t)first_part * sizeof(os_can_frame));
              memcpy(out_frames + first_part, ring,
                     (size_t)(to_copy - first_part) * sizeof(os_can_frame));
            }

          flags = spin_lock_irqsave(&priv->sync.session.lock);
          st->rx_head = (head + to_copy) % cap;
          st->rx_count -= to_copy;
          if (out_count != NULL)
            {
              *out_count = to_copy;
            }
          res = OS_RESULT_OK;
          goto out_unlock;
        }

      if (has_poll)
        {
          os_result pres;
          spin_unlock_irqrestore(&priv->sync.session.lock, flags);

          pres = acquire_hw_io(st, start_abort_seq, 0u, deadline);
          if (pres.code != OS_OK)
            {
              flags = spin_lock_irqsave(&priv->sync.session.lock);
              res = pres;
              goto out_unlock;
            }

          pres = os_typed_norm_res(st->hw->ops->poll_rx(st->hw),
                                   OS_DOMAIN_CAN);
          release_hw_io(st);

          flags = spin_lock_irqsave(&priv->sync.session.lock);
          if (can_poll_err_is_fatal(pres))
            {
              res = pres;
              goto out_unlock;
            }
          if (os_typed_session_is_aborted_locked(&priv->sync.session,
                                                 start_abort_seq))
            {
              res = can_res(OS_CANCELLED);
              goto out_unlock;
            }
          if (st->rx_count > 0u)
            {
              spin_unlock_irqrestore(&priv->sync.session.lock, flags);
              continue;
            }
        }

      pred.st = st;
      pred.start_abort_seq = start_abort_seq;
      pred.seq_before = 0u;
      pred.flags = 0u;
      wait_dl = has_poll ? bounded_poll_deadline(deadline) : deadline;
      wres = os_typed_wq_wait_deadline_locked(&priv->gate.rx_waiters,
                                              &priv->sync.session.lock,
                                              &flags, 0u,
                                              can_rx_empty_locked,
                                              (uintptr_t)&pred,
                                              wait_dl, OS_DOMAIN_CAN);
      if (os_typed_session_is_aborted_locked(&priv->sync.session,
                                             start_abort_seq))
        {
          res = can_res(OS_CANCELLED);
          goto out_unlock;
        }
      if (wres.code != OS_OK &&
          (wres.code != OS_TIMEOUT ||
           (st->rx_count == 0u &&
            (!has_poll || os_typed_deadline_expired(deadline)))))
        {
          res = wres;
          goto out_unlock;
        }
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
    }

out_unlock:
  st->reader_busy = false;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  can_release_op(st);
  return res;
}

os_result os_can_read(os_can can,
                      os_can_frame *out_frame,
                      os_deadline deadline)
{
  uint32_t got = 0u;
  return can_read_frames(can, out_frame, 1u, deadline, &got);
}

os_result os_can_read_batch(os_can can,
                            os_can_frame *out_frames,
                            uint32_t max_frames,
                            os_deadline deadline,
                            uint32_t *out_count)
{
  if (out_count != NULL)
    {
      *out_count = 0u;
    }

  if (os_typed_in_bad_thread_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  if (out_count == NULL)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  return can_read_frames(can, out_frames, max_frames, deadline, out_count);
}

os_result os_can_abort(os_can can)
{
  os_can_dev *st = NULL;
  can_sync_priv *priv;
  os_typed_waiter *ready;
  bool run_hw_abort = false;
  irqstate_t flags;
  os_result res = OS_RESULT_OK;

  OS_TRY(can_acquire_op(can, true, false, NULL, &st));
  priv = dev_priv(st);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  priv->sync.session.abort_seq++;
  __atomic_store_n(&priv->recover_abort, true, __ATOMIC_RELEASE);
  ready = can_wake_locked(priv, CAN_WAKE_ABORT, OS_TYPED_WAIT_CANCELLED);
  if (st->hw->ops->tx_abort_all != NULL &&
      !os_typed_session_is_teardown_locked(&priv->sync.session))
    {
      if (os_typed_fifo_gate_is_locked(&priv->gate.ctrl_gate))
        {
          priv->gate.pending_tx_abort = true;
        }
      else if (os_typed_drain_try_enter_locked(&priv->gate.hw_io))
        {
          run_hw_abort = true;
        }
      else
        {
          res = can_res(OS_BUSY);
        }
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  os_typed_wq_post(ready);

  if (run_hw_abort)
    {
      res = can_exec_hw_tx_abort(st);
      release_hw_io(st);
    }

  can_release_op(st);
  return res;
}

/* =========================================================================
 * Listener, Filters, Diagnostic Mode, Bus-Off Recovery & Inspection
 * =========================================================================
 */

os_result os_can_set_listener(os_can can,
                              os_can_listener *listener,
                              uint32_t event_mask)
{
  can_listener_ctx ctx;

  if (os_typed_in_bad_thread_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  if (listener != NULL && listener->on_event == NULL)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  ctx.base._tag = 0u;
  ctx.listener = listener;
  ctx.event_mask = event_mask;
  return os_typed_reg_set_listener(&g_can_registry, can.v, OS_DOMAIN_CAN,
                                   event_mask, (uint32_t)OS_CAN_EV_ALL,
                                   listener != NULL, &g_can_listener_ops,
                                   &ctx.base);
}

static os_result validate_can_filters(const os_can_family_config_t *cfg,
                                      const os_can_filter *filters,
                                      uint32_t count)
{
  uint32_t std_count = 0u;
  uint32_t ext_count = 0u;
  uint32_t i;

  for (i = 0u; i < count; i++)
    {
      const os_can_filter *f = &filters[i];
      uint32_t max_id;

      if (f->id_type == OS_CAN_ID_STD)
        {
          std_count++;
          max_id = OS_CAN_STD_ID_MAX;
        }
      else if (f->id_type == OS_CAN_ID_EXT)
        {
          ext_count++;
          max_id = OS_CAN_EXT_ID_MAX;
        }
      else
        {
          return can_res(OS_INVALID_ARGUMENT);
        }

      if ((f->kind != OS_CAN_FILTER_MASK &&
           f->kind != OS_CAN_FILTER_RANGE &&
           f->kind != OS_CAN_FILTER_DUAL) ||
          (f->action != OS_CAN_FILTER_ACCEPT &&
           f->action != OS_CAN_FILTER_REJECT) ||
          f->id1 > max_id || f->id2 > max_id ||
          (f->kind == OS_CAN_FILTER_RANGE && f->id1 > f->id2))
        {
          return can_res(OS_INVALID_ARGUMENT);
        }
    }

  if (std_count > (uint32_t)cfg->std_filter_capacity ||
      ext_count > (uint32_t)cfg->ext_filter_capacity)
    {
      return can_err(OS_INVALID_ARGUMENT, OS_CAN_ERR_FILTER_CAPACITY);
    }

  return OS_RESULT_OK;
}

os_result os_can_set_filters(os_can can,
                             const os_can_filter *filters,
                             uint32_t count,
                             const os_can_global_filter *global_policy)
{
  os_can_dev *st = NULL;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  if (global_policy == NULL || (count > 0u && filters == NULL) ||
      (global_policy->non_matching_std != OS_CAN_NON_MATCH_REJECT &&
       global_policy->non_matching_std != OS_CAN_NON_MATCH_ACCEPT) ||
      (global_policy->non_matching_ext != OS_CAN_NON_MATCH_REJECT &&
       global_policy->non_matching_ext != OS_CAN_NON_MATCH_ACCEPT))
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(can_acquire_op(can, false, false, NULL, &st));

  res = validate_can_filters(&st->config, filters, count);
  if (res.code != OS_OK)
    {
      goto out_release;
    }

  if (st->hw->ops->set_filters == NULL)
    {
      res = can_res(OS_UNSUPPORTED);
      goto out_release;
    }

  res = acquire_ctrl_quiesce(st, 0u, false, OS_DEADLINE_INFINITE);
  if (res.code == OS_OK)
    {
      can_sync_priv *priv = dev_priv(st);
      os_typed_waiter *ready;
      irqstate_t flags;

      res = os_typed_norm_res(
        st->hw->ops->set_filters(st->hw, filters, count, global_policy),
        OS_DOMAIN_CAN);
      flags = spin_lock_irqsave(&priv->sync.session.lock);
      st->tx_space_seq++;
      ready = can_wake_locked(priv, CAN_WAKE_TX | CAN_WAKE_DRAIN,
                              OS_TYPED_WAIT_WOKEN);
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      release_ctrl_quiesce(st);
      os_typed_wq_post(ready);
    }

out_release:
  can_release_op(st);
  return res;
}

os_result os_can_set_mode(os_can can, os_can_mode mode)
{
  os_can_dev *st = NULL;
  can_sync_priv *priv;
  os_typed_waiter *ready = NULL;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  if (!valid_can_mode(mode))
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(can_acquire_op(can, false, false, NULL, &st));
  priv = dev_priv(st);

  if (st->hw->ops->set_mode == NULL)
    {
      res = can_res(OS_UNSUPPORTED);
      goto out_release;
    }

  res = acquire_ctrl_quiesce(st, 0u, false, OS_DEADLINE_INFINITE);
  if (res.code != OS_OK)
    {
      goto out_release;
    }

  res = os_typed_norm_res(st->hw->ops->set_mode(st->hw, mode), OS_DOMAIN_CAN);
  {
    os_typed_waiter **tail = &ready;
    irqstate_t flags = spin_lock_irqsave(&priv->sync.session.lock);
    st->tx_space_seq++;
    if (res.code == OS_OK)
      {
        st->current_mode = mode;
      }
    if (res.code == OS_OK && mode == OS_CAN_MODE_LISTEN_ONLY)
      {
        os_typed_wq_splice(&tail,
          can_wake_locked(priv,
                          CAN_WAKE_TX | CAN_WAKE_TX_GATE | CAN_WAKE_HW_IO_WAIT,
                          OS_TYPED_WAIT_CANCELLED));
        os_typed_wq_splice(&tail,
          can_wake_locked(priv, CAN_WAKE_DRAIN, OS_TYPED_WAIT_WOKEN));
      }
    else
      {
        os_typed_wq_splice(&tail,
          can_wake_locked(priv, CAN_WAKE_TX | CAN_WAKE_DRAIN,
                          OS_TYPED_WAIT_WOKEN));
      }
    spin_unlock_irqrestore(&priv->sync.session.lock, flags);
  }

  release_ctrl_quiesce(st);
  os_typed_wq_post(ready);

out_release:
  can_release_op(st);
  return res;
}

os_result os_can_recover_bus_off(os_can can, os_deadline deadline)
{
  os_can_dev *st = NULL;
  can_sync_priv *priv;
  uint32_t start_abort_seq = 0u;
  uint32_t bo_seq;
  irqstate_t flags;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return can_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(can_acquire_op(can, false, false, &start_abort_seq, &st));
  priv = dev_priv(st);

  if (st->hw->ops->recover_bus_off == NULL)
    {
      res = can_res(OS_UNSUPPORTED);
      goto out_release;
    }

  res = acquire_ctrl_quiesce(st, start_abort_seq, true, deadline);
  if (res.code != OS_OK)
    {
      goto out_release;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (os_typed_session_is_aborted_locked(&priv->sync.session, start_abort_seq))
    {
      spin_unlock_irqrestore(&priv->sync.session.lock, flags);
      release_ctrl_quiesce(st);
      res = can_res(OS_CANCELLED);
      goto out_release;
    }
  bo_seq = priv->bus_off_seq;
  __atomic_store_n(&priv->recover_abort, false, __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  res = os_typed_norm_res(
    st->hw->ops->recover_bus_off(st->hw, deadline, &priv->recover_abort),
    OS_DOMAIN_CAN);
  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (res.code == OS_OK)
    {
      if (priv->bus_off_seq == bo_seq)
        {
          st->bus_off = false;
        }
    }
  else if (os_typed_session_is_aborted_locked(&priv->sync.session,
                                              start_abort_seq))
    {
      res = can_res(OS_CANCELLED);
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  release_ctrl_quiesce(st);

out_release:
  can_release_op(st);
  return res;
}

os_result os_can_get_info(os_can can, os_can_info *out)
{
  os_can_dev *st = NULL;

  if (out == NULL)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(can_acquire_op(can, true, false, NULL, &st));

  out->nominal_bps         = st->config.nominal_bps;
  out->data_bps            = st->config.data_bps;
  out->std_filter_capacity = st->config.std_filter_capacity;
  out->ext_filter_capacity = st->config.ext_filter_capacity;
  out->max_payload_bytes   = st->config.max_payload_bytes;
  out->fd_enabled          = st->config.fd_enabled;
  out->brs_enabled         = st->config.brs_enabled;

  can_release_op(st);
  return OS_RESULT_OK;
}

os_result os_can_get_state(os_can can, os_can_state *out)
{
  os_can_dev *st = NULL;
  can_sync_priv *priv;
  irqstate_t flags;
  os_result res = OS_RESULT_OK;

  if (out == NULL)
    {
      return can_res(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  OS_TRY(can_acquire_op(can, true, false, NULL, &st));
  priv = dev_priv(st);

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  out->bus_state           = st->bus_off ? OS_CAN_STATE_BUS_OFF
                                         : OS_CAN_STATE_ERROR_ACTIVE;
  out->mode                = st->current_mode;
  out->rx_queued_frames    = st->rx_count;
  out->rx_frames           = st->rx_frames;
  out->tx_frames           = st->tx_frames;
  out->rx_hw_overrun_count = st->rx_hw_overrun_count;
  out->rx_sw_drop_count    = st->rx_sw_drop_count;
  out->tx_abort_count      = st->tx_abort_count;
  out->error_warning_count = st->error_warning_count;
  out->error_passive_count = st->error_passive_count;
  out->bus_off_count       = st->bus_off_count;
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (st->hw->ops->get_hw_state != NULL)
    {
      os_can_hw_state hw_st;
      memset(&hw_st, 0, sizeof(hw_st));
      res = os_typed_norm_res(st->hw->ops->get_hw_state(st->hw, &hw_st),
                              OS_DOMAIN_CAN);
      if (res.code == OS_OK)
        {
          out->bus_state       = hw_st.bus_state;
          out->mode            = hw_st.mode;
          out->tec             = hw_st.tec;
          out->rec             = hw_st.rec;
          out->last_error_code = hw_st.last_error_code;
          out->data_last_error = hw_st.data_last_error;
          out->tdc_value       = hw_st.tdc_value;
        }
    }

  can_release_op(st);
  return res;
}
