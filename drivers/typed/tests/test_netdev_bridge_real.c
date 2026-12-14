#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

#include <drivers/typed/core/internal.h>
#include <net/if.h>
#include <nuttx/net/netdev_lowerhalf.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/netdev_bridge.h>
#include <nuttx/wqueue.h>

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define TEST_CHECK(cond)                                                    \
  do                                                                        \
    {                                                                       \
      if (!(cond))                                                          \
        {                                                                   \
          fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);   \
          return 1;                                                         \
        }                                                                   \
    }                                                                       \
  while (0)

typedef struct mock_upper_state
{
  FAR struct netdev_lowerhalf_s *lower;
  bool     inject_premature_ifup;
  int      premature_ifup_rc;
  uint32_t register_calls;
  uint32_t unregister_calls;
  uint32_t carrier_on_calls;
  uint32_t carrier_off_calls;
  uint32_t rxready_calls;
  uint32_t txdone_calls;
  uint32_t netdev_ifdown_calls;
  uint32_t d_ifdown_calls;
  uint32_t work_queue_calls;
  uint32_t work_cancel_calls;
  int      last_work_qid;
  FAR struct work_s *last_work;
  uint32_t carrier_off_seq;
  uint32_t netdev_ifdown_seq;
  uint32_t d_ifdown_seq;
  uint32_t unregister_seq;
  uint32_t ops_ifdown_seq;
  uint32_t seq;
  uint32_t rx_freed;
  uint32_t tx_freed;
  netpkt_t rx_pkt_buf;
  HANDLE   copyout_entered;
  HANDLE   copyout_release;
  bool     pause_copyout;
} mock_upper_state;

typedef struct mock_driver_state
{
  uint32_t ifup_calls;
  uint32_t ifdown_calls;
  uint32_t tx_begin_calls;
  uint32_t tx_commit_calls;
  uint32_t tx_abort_calls;
  bool     rx_pending;
  bool     rx_consume_ret;
  uint8_t  rx_data[64];
  uint16_t rx_len;
  uint8_t  tx_buf[1600];
  os_result tx_begin_res;
  HANDLE   ifup_entered;
  HANDLE   ifup_release;
  bool     pause_ifup;
} mock_driver_state;

static mock_upper_state g_up;
static mock_driver_state g_drv;

static uint32_t next_seq(void)
{
  return __atomic_add_fetch(&g_up.seq, 1u, __ATOMIC_SEQ_CST);
}

static int mock_d_ifdown(FAR struct net_driver_s *dev)
{
  g_up.d_ifdown_calls++;
  g_up.d_ifdown_seq = next_seq();
  if (g_up.lower != NULL && g_up.lower->ops != NULL &&
      g_up.lower->ops->ifdown != NULL)
    {
      (void)g_up.lower->ops->ifdown(g_up.lower);
    }
  dev->d_flags &= (uint16_t)~IFF_UP;
  return OK;
}

int work_queue(int qid, FAR struct work_s *work, worker_t worker,
               FAR void *arg, clock_t delay)
{
  (void)delay;
  g_up.work_queue_calls++;
  g_up.last_work_qid = qid;
  g_up.last_work = work;
  work->worker = worker;
  work->arg = arg;
  work->qid = qid;
  work->queued = true;
  return OK;
}

int work_cancel_sync(int qid, FAR struct work_s *work)
{
  g_up.work_cancel_calls++;
  g_up.last_work_qid = qid;
  work->queued = false;
  return OK;
}

int netdev_lower_register(FAR struct netdev_lowerhalf_s *dev, int lltype)
{
  (void)lltype;
  g_up.register_calls++;
  g_up.lower = dev;
  snprintf(dev->netdev.d_ifname, IFNAMSIZ, "eth0");
  dev->netdev.d_ifdown = mock_d_ifdown;
  if (g_up.inject_premature_ifup)
    {
      g_up.premature_ifup_rc = dev->ops->ifup(dev);
    }
  return OK;
}

int netdev_lower_unregister(FAR struct netdev_lowerhalf_s *dev)
{
  (void)dev;
  g_up.unregister_calls++;
  g_up.unregister_seq = next_seq();
  return OK;
}

void netdev_lower_carrier_on(FAR struct netdev_lowerhalf_s *dev)
{
  dev->netdev.d_flags |= IFF_RUNNING;
  g_up.carrier_on_calls++;
}

void netdev_lower_carrier_off(FAR struct netdev_lowerhalf_s *dev)
{
  dev->netdev.d_flags &= (uint16_t)~IFF_RUNNING;
  g_up.carrier_off_calls++;
  g_up.carrier_off_seq = next_seq();
}

void netdev_lower_rxready(FAR struct netdev_lowerhalf_s *dev)
{
  (void)dev;
  g_up.rxready_calls++;
}

void netdev_lower_txdone(FAR struct netdev_lowerhalf_s *dev)
{
  (void)dev;
  g_up.txdone_calls++;
}

int netdev_ifdown(FAR struct net_driver_s *dev)
{
  g_up.netdev_ifdown_calls++;
  g_up.netdev_ifdown_seq = next_seq();
  dev->d_flags &= (uint16_t)~IFF_UP;
  return OK;
}

FAR netpkt_t *netpkt_alloc(FAR struct netdev_lowerhalf_s *dev, int type)
{
  (void)dev;
  (void)type;
  memset(&g_up.rx_pkt_buf, 0, sizeof(g_up.rx_pkt_buf));
  return &g_up.rx_pkt_buf;
}

void netpkt_free(FAR struct netdev_lowerhalf_s *dev, FAR netpkt_t *pkt,
                 int type)
{
  (void)dev;
  pkt->freed = true;
  if (type == NETPKT_RX)
    {
      g_up.rx_freed++;
    }
  else
    {
      g_up.tx_freed++;
    }
}

unsigned int netpkt_getdatalen(FAR struct netdev_lowerhalf_s *dev,
                               FAR netpkt_t *pkt)
{
  (void)dev;
  return pkt->len;
}

int netpkt_copyout(FAR struct netdev_lowerhalf_s *dev, FAR uint8_t *dest,
                   FAR const netpkt_t *src, unsigned int len,
                   unsigned int offset)
{
  (void)dev;
  if (g_up.pause_copyout)
    {
      SetEvent(g_up.copyout_entered);
      WaitForSingleObject(g_up.copyout_release, 2000u);
    }
  memcpy(dest, src->data + offset, len);
  return OK;
}

int netpkt_copyin(FAR struct netdev_lowerhalf_s *dev, FAR netpkt_t *dest,
                  FAR const uint8_t *src, unsigned int len,
                  unsigned int offset)
{
  (void)dev;
  memcpy(dest->data + offset, src, len);
  dest->len = len;
  return OK;
}

static os_result drv_ifup(os_netdev_bridge *br)
{
  (void)br;
  __atomic_add_fetch(&g_drv.ifup_calls, 1u, __ATOMIC_SEQ_CST);
  if (g_drv.pause_ifup)
    {
      SetEvent(g_drv.ifup_entered);
      WaitForSingleObject(g_drv.ifup_release, 2000u);
    }
  return OS_RESULT_OK;
}

static void drv_ifdown(os_netdev_bridge *br)
{
  (void)br;
  __atomic_add_fetch(&g_drv.ifdown_calls, 1u, __ATOMIC_SEQ_CST);
  g_up.ops_ifdown_seq = next_seq();
}

static os_result drv_tx_begin(os_netdev_bridge *br, uint32_t frame_len,
                              uint8_t **out_dst, uint32_t *out_token)
{
  (void)br;
  (void)frame_len;
  g_drv.tx_begin_calls++;
  if (g_drv.tx_begin_res.code != OS_OK)
    {
      return g_drv.tx_begin_res;
    }
  *out_dst = g_drv.tx_buf;
  *out_token = 1u;
  return OS_RESULT_OK;
}

static os_result drv_tx_commit(os_netdev_bridge *br, uint32_t frame_len,
                               uint32_t token)
{
  (void)br;
  (void)frame_len;
  (void)token;
  g_drv.tx_commit_calls++;
  return OS_RESULT_OK;
}

static void drv_tx_abort(os_netdev_bridge *br, uint32_t token)
{
  (void)br;
  (void)token;
  g_drv.tx_abort_calls++;
}

static bool drv_rx_peek(os_netdev_bridge *br, const uint8_t **out_frame,
                        uint16_t *out_len, uint32_t *out_token)
{
  (void)br;
  if (!g_drv.rx_pending)
    {
      return false;
    }
  *out_frame = g_drv.rx_data;
  *out_len = g_drv.rx_len;
  *out_token = 7u;
  return true;
}

static bool drv_rx_consume(os_netdev_bridge *br, uint32_t token, bool delivered)
{
  (void)br;
  (void)token;
  (void)delivered;
  g_drv.rx_pending = false;
  return g_drv.rx_consume_ret;
}

static const os_netdev_bridge_ops g_ops =
{
  .ifup       = drv_ifup,
  .ifdown     = drv_ifdown,
  .tx_begin   = drv_tx_begin,
  .tx_commit  = drv_tx_commit,
  .tx_abort   = drv_tx_abort,
  .rx_peek    = drv_rx_peek,
  .rx_consume = drv_rx_consume
};

static const os_netdev_bridge_ops g_ops_no_ifup =
{
  .ifup       = NULL,
  .ifdown     = drv_ifdown,
  .tx_begin   = drv_tx_begin,
  .tx_commit  = drv_tx_commit,
  .tx_abort   = drv_tx_abort,
  .rx_peek    = drv_rx_peek,
  .rx_consume = drv_rx_consume
};

static void reset_mocks(void)
{
  memset(&g_up, 0, sizeof(g_up));
  memset(&g_drv, 0, sizeof(g_drv));
  g_drv.rx_consume_ret = true;
}

static os_netdev_bridge_config default_cfg(os_netdev_bridge_wq wq)
{
  os_netdev_bridge_config cfg;
  memset(&cfg, 0, sizeof(cfg));
  cfg.ifname_prefix = "eth";
  cfg.mac[0] = 0x02u;
  cfg.mac[5] = 0x01u;
  cfg.mtu = 1500u;
  cfg.tx_quota = 4u;
  cfg.rx_quota = 32u; /* > MAX_TX_SLOTS (16), <= MAX_RX_QUOTA (128) */
  cfg.work_queue = wq;
  cfg.err_domain = OS_DOMAIN_NET;
  return cfg;
}

static DWORD WINAPI unreg_thread(LPVOID p)
{
  os_netdev_bridge_unregister((os_netdev_bridge *)p);
  return 0u;
}

typedef struct ifup_arg
{
  FAR struct netdev_lowerhalf_s *lower;
  int rc;
} ifup_arg;

static DWORD WINAPI ifup_thread(LPVOID p)
{
  ifup_arg *a = (ifup_arg *)p;
  a->rc = a->lower->ops->ifup(a->lower);
  return 0u;
}

static DWORD WINAPI ifdown_thread(LPVOID p)
{
  FAR struct netdev_lowerhalf_s *lower = (FAR struct netdev_lowerhalf_s *)p;
  (void)lower->ops->ifdown(lower);
  return 0u;
}

typedef struct tx_arg
{
  FAR struct netdev_lowerhalf_s *lower;
  netpkt_t *pkt;
  int rc;
} tx_arg;

static DWORD WINAPI tx_thread(LPVOID p)
{
  tx_arg *a = (tx_arg *)p;
  a->rc = a->lower->ops->transmit(a->lower, a->pkt);
  return 0u;
}

static int test_rt01_lifecycle_and_ordering(void)
{
  static os_netdev_bridge br;
  os_netdev_bridge_config cfg = default_cfg(OS_NETDEV_BRIDGE_WQ_HPWORK);

  memset(&br, 0, sizeof(br));
  reset_mocks();

  /* Invalid MTU and work_queue rejected */
  cfg.mtu = 67u;
  TEST_CHECK(os_netdev_bridge_register(&br, &g_ops, &cfg).code ==
             OS_INVALID_ARGUMENT);
  cfg.mtu = 1500u;
  cfg.work_queue = (os_netdev_bridge_wq)2u;
  TEST_CHECK(os_netdev_bridge_register(&br, &g_ops, &cfg).code ==
             OS_INVALID_ARGUMENT);
  cfg.work_queue = OS_NETDEV_BRIDGE_WQ_HPWORK;

  /* RT-01(a): premature ifup during BUSY rejected without calling ops->ifup */
  g_up.inject_premature_ifup = true;
  TEST_CHECK(os_netdev_bridge_register(&br, &g_ops, &cfg).code == OS_OK);
  TEST_CHECK(g_up.premature_ifup_rc == -ENODEV);
  TEST_CHECK(g_drv.ifup_calls == 0u);
  TEST_CHECK(g_up.lower->netdev.d_pktsize == 1514u);
  TEST_CHECK(g_up.lower->priority == HPWORK);
  TEST_CHECK(os_netdev_bridge_is_registered(&br));

  /* RT-01(b): pre-ifup rxready/txdone gated off; ifup kicks rxready */
  os_netdev_bridge_rxready(&br);
  os_netdev_bridge_txdone_n(&br, 1u);
  TEST_CHECK(g_up.rxready_calls == 0u);
  TEST_CHECK(g_up.txdone_calls == 0u);
  TEST_CHECK(g_up.lower->ops->ifup(g_up.lower) == OK);
  TEST_CHECK(g_drv.ifup_calls == 1u);
  TEST_CHECK(g_up.rxready_calls == 1u);
  /* Unplugged ifup queues carrier-off sync because upstream sets IFF_RUNNING */
  TEST_CHECK(g_up.work_queue_calls == 1u && g_up.last_work_qid == HPWORK);

  /* Carrier dispatches to validated HPWORK queue */
  os_netdev_bridge_set_carrier(&br, true);
  TEST_CHECK(g_up.work_queue_calls == 2u && g_up.last_work_qid == HPWORK);

  /* rx_consume() returning false frees copied netpkt */
  g_drv.rx_pending = true;
  g_drv.rx_len = 60u;
  g_drv.rx_consume_ret = false;
  TEST_CHECK(g_up.lower->ops->receive(g_up.lower) == NULL);
  TEST_CHECK(g_up.rx_freed == 1u);

  /* Unregister ordering: carrier_off < ops->ifdown < netdev_ifdown < d_ifdown < unregister */
  os_netdev_bridge_unregister(&br);
  TEST_CHECK(!os_netdev_bridge_is_registered(&br));
  TEST_CHECK(g_drv.ifdown_calls == 1u);
  TEST_CHECK(g_up.work_cancel_calls == 1u && g_up.last_work_qid == HPWORK);
  TEST_CHECK(g_up.carrier_off_seq < g_up.ops_ifdown_seq);
  TEST_CHECK(g_up.ops_ifdown_seq < g_up.netdev_ifdown_seq);
  TEST_CHECK(g_up.netdev_ifdown_seq < g_up.d_ifdown_seq);
  TEST_CHECK(g_up.d_ifdown_seq < g_up.unregister_seq);

  /* RT-01(d): immediate re-register on LPWORK preserves live lock via lock_ready */
  reset_mocks();
  cfg = default_cfg(OS_NETDEV_BRIDGE_WQ_LPWORK);
  TEST_CHECK(os_netdev_bridge_register(&br, &g_ops_no_ifup, &cfg).code ==
             OS_OK);
  TEST_CHECK(g_up.lower->priority == LPWORK);
  TEST_CHECK(g_up.lower->ops->ifup(g_up.lower) == OK);
  TEST_CHECK(g_up.rxready_calls == 1u);
  os_netdev_bridge_unregister(&br);
  TEST_CHECK(g_drv.ifdown_calls == 1u);
  TEST_CHECK(g_up.last_work_qid == LPWORK);
  return 0;
}

static int test_rt01_races(void)
{
  static os_netdev_bridge br;
  os_netdev_bridge_config cfg = default_cfg(OS_NETDEV_BRIDGE_WQ_HPWORK);
  netpkt_t pkt;
  tx_arg ta;
  ifup_arg ia;
  HANDLE th_a;
  HANDLE th_b;

  /* Pause transmit mid-copyout racing ifdown */
  memset(&br, 0, sizeof(br));
  reset_mocks();
  g_up.copyout_entered = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_up.copyout_release = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_up.pause_copyout = true;
  TEST_CHECK(os_netdev_bridge_register(&br, &g_ops, &cfg).code == OS_OK);
  TEST_CHECK(g_up.lower->ops->ifup(g_up.lower) == OK);
  memset(&pkt, 0, sizeof(pkt));
  pkt.len = 64u;
  ta.lower = g_up.lower;
  ta.pkt = &pkt;
  ta.rc = 0;
  th_a = CreateThread(NULL, 0u, tx_thread, &ta, 0u, NULL);
  TEST_CHECK(WaitForSingleObject(g_up.copyout_entered, 1000u) == WAIT_OBJECT_0);
  th_b = CreateThread(NULL, 0u, ifdown_thread, g_up.lower, 0u, NULL);
  TEST_CHECK(WaitForSingleObject(th_b, 25u) == WAIT_TIMEOUT);
  TEST_CHECK(g_drv.ifdown_calls == 0u);
  SetEvent(g_up.copyout_release);
  TEST_CHECK(WaitForSingleObject(th_a, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_b, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(ta.rc == -EBUSY && g_drv.tx_abort_calls == 1u &&
             g_drv.tx_commit_calls == 0u && g_drv.ifdown_calls == 1u);
  CloseHandle(th_a);
  CloseHandle(th_b);
  CloseHandle(g_up.copyout_entered);
  CloseHandle(g_up.copyout_release);
  os_netdev_bridge_unregister(&br);
  TEST_CHECK(g_drv.ifdown_calls == 1u);

  /* Pause ifup racing unregister -> ops->ifdown called strictly once, no rxready */
  reset_mocks();
  g_drv.ifup_entered = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_drv.ifup_release = CreateEventW(NULL, TRUE, FALSE, NULL);
  g_drv.pause_ifup = true;
  TEST_CHECK(os_netdev_bridge_register(&br, &g_ops, &cfg).code == OS_OK);
  ia.lower = g_up.lower;
  ia.rc = 0;
  th_a = CreateThread(NULL, 0u, ifup_thread, &ia, 0u, NULL);
  TEST_CHECK(WaitForSingleObject(g_drv.ifup_entered, 1000u) == WAIT_OBJECT_0);
  th_b = CreateThread(NULL, 0u, unreg_thread, &br, 0u, NULL);
  TEST_CHECK(WaitForSingleObject(th_b, 25u) == WAIT_TIMEOUT);
  SetEvent(g_drv.ifup_release);
  TEST_CHECK(WaitForSingleObject(th_a, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(WaitForSingleObject(th_b, 2000u) == WAIT_OBJECT_0);
  TEST_CHECK(ia.rc == -ENODEV);
  TEST_CHECK(g_up.rxready_calls == 0u);
  TEST_CHECK(g_drv.ifdown_calls == 1u);
  CloseHandle(th_a);
  CloseHandle(th_b);
  CloseHandle(g_drv.ifup_entered);
  CloseHandle(g_drv.ifup_release);

  /* tx_begin error mapping */
  reset_mocks();
  TEST_CHECK(os_netdev_bridge_register(&br, &g_ops, &cfg).code == OS_OK);
  TEST_CHECK(g_up.lower->ops->ifup(g_up.lower) == OK);
  g_drv.tx_begin_res = os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_NET, 0u, 0u);
  TEST_CHECK(g_up.lower->ops->transmit(g_up.lower, &pkt) == -EMSGSIZE);
  g_drv.tx_begin_res = os_typed_res(OS_DISCONNECTED, OS_DOMAIN_NET, 0u, 0u);
  TEST_CHECK(g_up.lower->ops->transmit(g_up.lower, &pkt) == -ENETDOWN);
  g_drv.tx_begin_res = os_typed_res(OS_IO_ERROR, OS_DOMAIN_NET, 0u, 0u);
  TEST_CHECK(g_up.lower->ops->transmit(g_up.lower, &pkt) == -EIO);
  os_netdev_bridge_unregister(&br);
  return 0;
}

static int test_unplugged_ifup_carrier_sync(void)
{
  static os_netdev_bridge br;
  os_netdev_bridge_config cfg = default_cfg(OS_NETDEV_BRIDGE_WQ_HPWORK);

  memset(&br, 0, sizeof(br));
  reset_mocks();

  TEST_CHECK(os_netdev_bridge_register(&br, &g_ops, &cfg).code == OS_OK);

  /* Simulate upstream netdev_ifup() unconditionally setting IFF_UP | IFF_RUNNING
   * right after bridge_lower_ifup() returns OK while desired_carrier == false.
   */
  TEST_CHECK(g_up.lower->ops->ifup(g_up.lower) == OK);
  g_up.lower->netdev.d_flags |= (uint16_t)(IFF_UP | IFF_RUNNING);
  TEST_CHECK(g_up.work_queue_calls == 1u && g_up.last_work != NULL &&
             g_up.last_work->queued);

  /* Pumping the queued carrier worker MUST call carrier_off to clear IFF_RUNNING */
  g_up.last_work->queued = false;
  g_up.last_work->worker(g_up.last_work->arg);
  TEST_CHECK(g_up.carrier_off_calls == 1u);
  TEST_CHECK(g_up.carrier_on_calls == 0u);
  TEST_CHECK((g_up.lower->netdev.d_flags & IFF_RUNNING) == 0u);

  /* Link comes up -> carrier_on sets IFF_RUNNING */
  os_netdev_bridge_set_carrier(&br, true);
  TEST_CHECK(g_up.work_queue_calls == 2u && g_up.last_work->queued);
  g_up.last_work->queued = false;
  g_up.last_work->worker(g_up.last_work->arg);
  TEST_CHECK(g_up.carrier_on_calls == 1u);
  TEST_CHECK((g_up.lower->netdev.d_flags & IFF_RUNNING) != 0u);

  /* ifdown resets applied_carrier = false; link goes down while interface is down;
   * subsequent unplugged ifup MUST sync carrier_off again.
   */
  TEST_CHECK(g_up.lower->ops->ifdown(g_up.lower) == OK);
  g_up.lower->netdev.d_flags &= (uint16_t)~(IFF_UP | IFF_RUNNING);
  os_netdev_bridge_set_carrier(&br, false);
  g_up.last_work->queued = false;
  g_up.last_work->worker(g_up.last_work->arg);
  TEST_CHECK(g_up.carrier_off_calls == 1u); /* applied already false after ifdown */

  TEST_CHECK(g_up.lower->ops->ifup(g_up.lower) == OK);
  g_up.lower->netdev.d_flags |= (uint16_t)(IFF_UP | IFF_RUNNING);
  TEST_CHECK(g_up.last_work->queued);
  g_up.last_work->queued = false;
  g_up.last_work->worker(g_up.last_work->arg);
  TEST_CHECK(g_up.carrier_off_calls == 2u);
  TEST_CHECK((g_up.lower->netdev.d_flags & IFF_RUNNING) == 0u);

  os_netdev_bridge_unregister(&br);
  return 0;
}

int main(void)
{
  if (test_rt01_lifecycle_and_ordering() != 0 ||
      test_rt01_races() != 0 ||
      test_unplugged_ifup_carrier_sync() != 0)
    {
      return 1;
    }
  printf("typed_netdev_bridge_real: ALL PASSED\n");
  return 0;
}
