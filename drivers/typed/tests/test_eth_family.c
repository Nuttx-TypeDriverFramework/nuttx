#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/platform/platform_internal.h>
#include <drivers/typed/tests/host_runtime.h>
#include <host_fault_inject.h>
#include <nuttx/typed/backend/eth.h>
#include <nuttx/typed/backend/eth_storage.h>
#include <nuttx/typed/backend/netdev_bridge.h>
#include <drivers/typed/tests/host_netdev_bridge.h>
#include <drivers/typed/tests/host_wqueue.h>
#include <nuttx/typed/eth.h>
#include <nuttx/typed/platform.h>

static os_eth_dev *test_eth_reg(const os_device_desc *dev, os_eth_backend *hw)
{
  if (os_eth_register_device(dev, hw).code != OS_OK)
    {
      return NULL;
    }
  return __atomic_load_n(&hw->owner, __ATOMIC_ACQUIRE);
}
#include <nuttx/typed/types.h>
#include <errno.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <Windows.h>
#endif

_Static_assert(sizeof(os_eth) == 4u, "os_eth must be 4 bytes");
_Static_assert(OS_FAMILY_ETH == 16u, "OS_FAMILY_ETH must be 16u");

#define TEST_CHECK(cond) \
  do \
    { \
      if (!(cond)) \
        { \
          fprintf(stderr, "FAIL: %s (%s:%d)\n", #cond, __FILE__, __LINE__); \
          return 1; \
        } \
    } \
  while (0)

#define MOCK_TX_SLOTS 4u
#define MOCK_RX_SLOTS 8u
#define MOCK_FRAME_MAX 1536u

/* =========================================================================
 * Mock MAC Backend & Mock PHY Backend (Zero void*, OS_CONTAINER_OF)
 * ========================================================================= */

typedef struct mock_eth_mac
{
  os_eth_backend      base;
  os_eth_dev         *eth_dev;
  uint8_t             mac[6];
  bool                is_up;
  os_phy_link_status  last_link;
  uint32_t            ifup_count;
  uint32_t            ifdown_count;
  uint32_t            set_link_count;
  uint32_t            shutdown_order;
  uint32_t            tx_abort_count;
  bool                fail_next_tx_commit;
  bool                fail_next_ifup;

  /* 4-slot TX descriptor ring simulation */
  uint8_t             tx_buf[MOCK_TX_SLOTS][MOCK_FRAME_MAX];
  uint32_t            tx_len[MOCK_TX_SLOTS];
  bool                tx_slot_used[MOCK_TX_SLOTS];
  uint32_t            tx_head;
  uint32_t            tx_tail;
  uint32_t            tx_in_flight;
  uint32_t            tx_poll_ready;
  uint32_t            tx_committed_total;

  /* 8-slot RX descriptor ring simulation */
  uint8_t             rx_buf[MOCK_RX_SLOTS][MOCK_FRAME_MAX];
  uint16_t            rx_len[MOCK_RX_SLOTS];
  bool                rx_slot_ready[MOCK_RX_SLOTS];
  uint32_t            rx_head;
  uint32_t            rx_tail;
  uint32_t            rx_consumed_ok;
  uint32_t            rx_consumed_drop;

  /* Clause 22 MDIO register file [phy_addr][reg] */
  uint16_t            mdio_regs[32][32];
  uint32_t            mdio_read_count;
  uint32_t            mdio_write_count;
  bool                hold_in_ifup;
  bool                fail_next_shutdown;
  sem_t               ifup_entered_sem;
  sem_t               ifup_release_sem;
} mock_eth_mac;

typedef struct mock_phy
{
  os_phy_backend     base;
  os_eth_dev        *parent_eth;
  uint8_t            phy_addr;
  os_phy_link_status desired_status;
  uint32_t           poll_count;
  uint32_t           shutdown_order;
  bool               fail_next_shutdown;
} mock_phy;

static uint32_t g_shutdown_seq;

static os_result mock_mac_ifup(os_eth_backend *hw)
{
  mock_eth_mac *m = OS_CONTAINER_OF(hw, mock_eth_mac, base);
  if (m->hold_in_ifup)
    {
      (void)nxsem_post(&m->ifup_entered_sem);
      (void)nxsem_wait_uninterruptible(&m->ifup_release_sem);
      m->hold_in_ifup = false;
    }
  if (m->fail_next_ifup)
    {
      m->fail_next_ifup = false;
      return os_typed_res(OS_NO_MEMORY, OS_DOMAIN_NET, 0u, 0u);
    }
  m->is_up = true;
  m->ifup_count++;
  m->tx_head = 0u;
  m->tx_tail = 0u;
  m->tx_in_flight = 0u;
  m->tx_poll_ready = 0u;
  memset(m->tx_slot_used, 0, sizeof(m->tx_slot_used));
  return OS_RESULT_OK;
}

static void mock_mac_ifdown(os_eth_backend *hw)
{
  mock_eth_mac *m = OS_CONTAINER_OF(hw, mock_eth_mac, base);
  m->is_up = false;
  m->ifdown_count++;
  m->tx_head = 0u;
  m->tx_tail = 0u;
  m->tx_in_flight = 0u;
  m->tx_poll_ready = 0u;
  memset(m->tx_slot_used, 0, sizeof(m->tx_slot_used));
}

static os_result mock_mac_set_link(os_eth_backend *hw,
                                   const os_phy_link_status *status)
{
  mock_eth_mac *m = OS_CONTAINER_OF(hw, mock_eth_mac, base);
  m->last_link = *status;
  m->set_link_count++;
  return OS_RESULT_OK;
}

static os_result mock_mac_tx_begin(os_eth_backend *hw,
                                   uint32_t frame_len,
                                   uint8_t **out_dst,
                                   uint32_t *out_token)
{
  mock_eth_mac *m = OS_CONTAINER_OF(hw, mock_eth_mac, base);
  uint32_t slot;

  if (!m->is_up || m->tx_in_flight >= MOCK_TX_SLOTS)
    {
      return os_typed_res(OS_BUSY, OS_DOMAIN_NET, 0u, 0u);
    }

  if (frame_len > MOCK_FRAME_MAX)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_NET, 0u, 0u);
    }

  slot = m->tx_tail;
  if (m->tx_slot_used[slot])
    {
      return os_typed_res(OS_BUSY, OS_DOMAIN_NET, 0u, 0u);
    }

  m->tx_slot_used[slot] = true;
  *out_dst = m->tx_buf[slot];
  *out_token = slot;
  return OS_RESULT_OK;
}

static os_result mock_mac_tx_commit(os_eth_backend *hw,
                                    uint32_t frame_len,
                                    uint32_t token)
{
  mock_eth_mac *m = OS_CONTAINER_OF(hw, mock_eth_mac, base);

  if (token >= MOCK_TX_SLOTS || !m->tx_slot_used[token])
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_NET, 0u, 0u);
    }

  if (m->fail_next_tx_commit)
    {
      m->fail_next_tx_commit = false;
      m->tx_slot_used[token] = false;
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_NET, 0u, 0u);
    }

  m->tx_len[token] = frame_len;
  m->tx_tail = (token + 1u) % MOCK_TX_SLOTS;
  m->tx_in_flight++;
  m->tx_committed_total++;
  return OS_RESULT_OK;
}

static void mock_mac_tx_abort(os_eth_backend *hw, uint32_t token)
{
  mock_eth_mac *m = OS_CONTAINER_OF(hw, mock_eth_mac, base);
  if (token < MOCK_TX_SLOTS)
    {
      m->tx_slot_used[token] = false;
    }
  m->tx_abort_count++;
}

static uint32_t mock_mac_tx_reclaim_poll(os_eth_backend *hw)
{
  mock_eth_mac *m = OS_CONTAINER_OF(hw, mock_eth_mac, base);
  uint32_t done = m->tx_poll_ready;
  uint32_t i;

  if (done > m->tx_in_flight)
    {
      done = m->tx_in_flight;
    }

  for (i = 0u; i < done; i++)
    {
      m->tx_slot_used[m->tx_head] = false;
      m->tx_head = (m->tx_head + 1u) % MOCK_TX_SLOTS;
      m->tx_in_flight--;
    }

  m->tx_poll_ready -= done;
  return done;
}

static void mock_mac_complete_tx_via_isr(mock_eth_mac *m, uint32_t count)
{
  uint32_t done = count < m->tx_in_flight ? count : m->tx_in_flight;
  uint32_t i;

  for (i = 0u; i < done; i++)
    {
      m->tx_slot_used[m->tx_head] = false;
      m->tx_head = (m->tx_head + 1u) % MOCK_TX_SLOTS;
      m->tx_in_flight--;
    }

  os_eth_backend_notify_tx_done(m->eth_dev, done);
}

static void mock_mac_complete_tx_via_poll(mock_eth_mac *m, uint32_t count)
{
  m->tx_poll_ready += count;
  /* Signal txdone with 0 direct count so bridge wakes and uses tx_reclaim_poll */
  os_eth_backend_notify_tx_done(m->eth_dev, 0u);
}

static bool mock_mac_rx_peek(os_eth_backend *hw,
                             const uint8_t **out_frame,
                             uint16_t *out_len,
                             uint32_t *out_token)
{
  mock_eth_mac *m = OS_CONTAINER_OF(hw, mock_eth_mac, base);
  uint32_t slot = m->rx_head;

  if (!m->rx_slot_ready[slot])
    {
      return false;
    }

  *out_frame = m->rx_buf[slot];
  *out_len = m->rx_len[slot];
  *out_token = slot;
  return true;
}

static void mock_mac_rx_consume(os_eth_backend *hw,
                                uint32_t token,
                                bool delivered)
{
  mock_eth_mac *m = OS_CONTAINER_OF(hw, mock_eth_mac, base);

  if (token < MOCK_RX_SLOTS && m->rx_slot_ready[token])
    {
      m->rx_slot_ready[token] = false;
      m->rx_head = (m->rx_head + 1u) % MOCK_RX_SLOTS;
      if (delivered)
        {
          m->rx_consumed_ok++;
        }
      else
        {
          m->rx_consumed_drop++;
        }
    }
}

static bool mock_mac_inject_rx(mock_eth_mac *m, const uint8_t *frame, uint16_t len)
{
  uint32_t slot = m->rx_tail;

  if (m->rx_slot_ready[slot] || len > MOCK_FRAME_MAX)
    {
      return false;
    }

  memcpy(m->rx_buf[slot], frame, len);
  m->rx_len[slot] = len;
  m->rx_slot_ready[slot] = true;
  m->rx_tail = (slot + 1u) % MOCK_RX_SLOTS;
  return true;
}

static os_result mock_mac_mdio_read(os_eth_backend *hw,
                                    uint8_t phy_addr,
                                    uint8_t reg,
                                    uint16_t *out_val)
{
  mock_eth_mac *m = OS_CONTAINER_OF(hw, mock_eth_mac, base);
  if (phy_addr >= 32u || reg >= 32u || out_val == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_NET, 0u, 0u);
    }
  *out_val = m->mdio_regs[phy_addr][reg];
  m->mdio_read_count++;
  return OS_RESULT_OK;
}

static os_result mock_mac_mdio_write(os_eth_backend *hw,
                                     uint8_t phy_addr,
                                     uint8_t reg,
                                     uint16_t val)
{
  mock_eth_mac *m = OS_CONTAINER_OF(hw, mock_eth_mac, base);
  if (phy_addr >= 32u || reg >= 32u)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_NET, 0u, 0u);
    }
  m->mdio_regs[phy_addr][reg] = val;
  m->mdio_write_count++;
  return OS_RESULT_OK;
}

static os_result mock_mac_get_mac(os_eth_backend *hw, uint8_t out_mac[6])
{
  mock_eth_mac *m = OS_CONTAINER_OF(hw, mock_eth_mac, base);
  memcpy(out_mac, m->mac, 6u);
  return OS_RESULT_OK;
}

static os_result mock_mac_shutdown(os_eth_backend *hw)
{
  mock_eth_mac *m = OS_CONTAINER_OF(hw, mock_eth_mac, base);
  m->is_up = false;
  m->shutdown_order = ++g_shutdown_seq;
  if (m->fail_next_shutdown)
    {
      m->fail_next_shutdown = false;
      return os_typed_res(OS_BUSY, OS_DOMAIN_NET, 0u, 0u);
    }
  return OS_RESULT_OK;
}

static const os_eth_backend_ops g_mock_mac_ops =
{
  .ifup            = mock_mac_ifup,
  .ifdown          = mock_mac_ifdown,
  .set_link        = mock_mac_set_link,
  .tx_begin        = mock_mac_tx_begin,
  .tx_commit       = mock_mac_tx_commit,
  .tx_abort        = mock_mac_tx_abort,
  .tx_reclaim_poll = mock_mac_tx_reclaim_poll,
  .rx_peek         = mock_mac_rx_peek,
  .rx_consume      = mock_mac_rx_consume,
  .mdio_read       = mock_mac_mdio_read,
  .mdio_write      = mock_mac_mdio_write,
  .get_mac         = mock_mac_get_mac,
  .shutdown        = mock_mac_shutdown,
};

static os_result mock_phy_poll_link(os_phy_backend *phy,
                                    os_phy_link_status *out_status)
{
  mock_phy *p = OS_CONTAINER_OF(phy, mock_phy, base);
  uint16_t bmsr = 0u;
  os_result res;

  /* Exercise real MDIO path through os_eth_mdio_read (mutex-protected) */
  res = os_eth_mdio_read(p->parent_eth, p->phy_addr, 1u, &bmsr);
  if (res.code != OS_OK)
    {
      return res;
    }

  p->poll_count++;
  *out_status = p->desired_status;
  return OS_RESULT_OK;
}

static os_result mock_phy_shutdown(os_phy_backend *phy)
{
  mock_phy *p = OS_CONTAINER_OF(phy, mock_phy, base);
  p->shutdown_order = ++g_shutdown_seq;
  if (p->fail_next_shutdown)
    {
      p->fail_next_shutdown = false;
      return os_typed_res(OS_BUSY, OS_DOMAIN_NET, 0u, 0u);
    }
  return OS_RESULT_OK;
}

static const os_phy_backend_ops g_mock_phy_ops =
{
  .poll_link = mock_phy_poll_link,
  .shutdown  = mock_phy_shutdown,
};

/* =========================================================================
 * Static Fixture & Platform Boot Descriptor Helpers
 * ========================================================================= */

static const uint8_t k_uid_mac[6] = { 0x02u, 0x11u, 0x22u, 0x33u, 0x44u, 0x55u };
static const uint8_t k_cfg_mac[6] = { 0x02u, 0xAAu, 0xBBu, 0xCCu, 0xDDu, 0xEEu };

static mock_eth_mac g_mac;
static mock_phy g_phy;
static os_eth_dev g_eth_storage;
static os_eth_family_config_t g_eth_cfg;
static os_device_desc g_eth_dev_desc;
static os_alias_entry g_eth_alias_entry;

static void reset_fixture(void)
{
  os_platform_reset();
  os_eth_family_reset();

  g_shutdown_seq = 0u;
  memset(&g_mac, 0, sizeof(g_mac));
  memset(&g_phy, 0, sizeof(g_phy));
  memset(&g_eth_storage, 0, sizeof(g_eth_storage));
  memset(&g_eth_cfg, 0, sizeof(g_eth_cfg));
  memset(&g_eth_dev_desc, 0, sizeof(g_eth_dev_desc));
  memset(&g_eth_alias_entry, 0, sizeof(g_eth_alias_entry));

  g_mac.base.ops = &g_mock_mac_ops;
  memcpy(g_mac.mac, k_uid_mac, 6u);
  /* Populate YT8512H PHYID1=0x0000, PHYID2=0x0128 at PHYADDR=1 */
  g_mac.mdio_regs[1][1] = 0x786Du; /* BMSR */
  g_mac.mdio_regs[1][2] = 0x0000u; /* PHYID1 */
  g_mac.mdio_regs[1][3] = 0x0128u; /* PHYID2 */

  g_phy.base.ops = &g_mock_phy_ops;
  g_phy.phy_addr = 1u;

  g_eth_cfg.netif_prefix = "eth";
  g_eth_cfg.mac.data = NULL;
  g_eth_cfg.mac.len = 0u;
  g_eth_cfg.has_mac = false;
  g_eth_cfg.rmii = true;
  g_eth_cfg.mtu = 1500u;
  g_eth_cfg.tx_desc_count = MOCK_TX_SLOTS;
  g_eth_cfg.rx_desc_count = MOCK_RX_SLOTS;

  g_eth_dev_desc.name = "eth0";
  g_eth_dev_desc.family = OS_FAMILY_ETH;
  g_eth_dev_desc.init_level = OS_INIT_LEVEL_BUS;
  g_eth_dev_desc.runtime = (uint8_t *)&g_eth_storage;
  g_eth_dev_desc.family_config = (uint8_t *)&g_eth_cfg;
  g_eth_dev_desc.state = OS_DEVICE_STATE_READY;
}

/* =========================================================================
 * Event Listener Fixture (including concurrent drain test)
 * ========================================================================= */

typedef struct eth_listener_ctx
{
  os_eth_listener listener;
  uint32_t        up_count;
  uint32_t        down_count;
  uint32_t        last_events;
  bool            block_in_cb;
  volatile bool   cb_exited;
  sem_t           entered_sem;
} eth_listener_ctx;

static void on_eth_event(os_eth_listener *self, uint32_t events)
{
  eth_listener_ctx *ctx = OS_CONTAINER_OF(self, eth_listener_ctx, listener);
  ctx->last_events = events;
  if ((events & OS_ETH_EV_LINK_UP) != 0u)
    {
      ctx->up_count++;
    }
  if ((events & OS_ETH_EV_LINK_DOWN) != 0u)
    {
      ctx->down_count++;
    }
  if (ctx->block_in_cb)
    {
      (void)nxsem_post(&ctx->entered_sem);
#ifdef _WIN32
      Sleep(25u);
#endif
      ctx->cb_exited = true;
    }
}

#ifdef _WIN32
typedef struct poll_thread_arg
{
  os_eth_dev *eth_dev;
} poll_thread_arg;

static DWORD WINAPI poll_link_thread_proc(LPVOID param)
{
  poll_thread_arg *arg = (poll_thread_arg *)param;
  (void)os_host_lpwork_pump_once(arg->eth_dev);
  return 0u;
}

typedef struct mdio_race_arg
{
  os_eth        handle;
  volatile bool done;
  uint16_t      val;
  os_result     res;
} mdio_race_arg;

static DWORD WINAPI mdio_read_thread_proc(LPVOID param)
{
  mdio_race_arg *arg = (mdio_race_arg *)param;
  arg->res = os_eth_phy_read(arg->handle, 3u, &arg->val);
  arg->done = true;
  return 0u;
}

typedef struct ifup_thread_arg
{
  os_netdev_bridge *bridge;
  int               ret;
} ifup_thread_arg;

static DWORD WINAPI ifup_thread_proc(LPVOID param)
{
  ifup_thread_arg *arg = (ifup_thread_arg *)param;
  arg->ret = os_netdev_bridge_host_ifup(arg->bridge);
  return 0u;
}
#endif

/* =========================================================================
 * Test 1: Stage 30 / Stage 40 Lifecycle, MDIO, 4-Slot TX, RX, ifdown/ifup
 * ========================================================================= */

static int test_eth_full_lifecycle(void)
{
  os_eth_dev *eth_dev;
  os_phy_info phy_info;
  os_eth_info info;
  os_eth_state state;
  os_netdev_host_bridge_stats bstats;
  os_netdev_host_pkt tx_pkts[5];
  os_netdev_host_pkt rx_out;
  eth_listener_ctx lctx;
  uint16_t id1 = 0xFFFFu;
  uint16_t id2 = 0xFFFFu;
  uint16_t reg_val = 0u;
  uint32_t i;
  os_eth h;

  reset_fixture();

  /* Stage 30: MAC backend register (does NOT register netdev yet!) */
  eth_dev = test_eth_reg(&g_eth_dev_desc, &g_mac.base);
  TEST_CHECK(eth_dev == &g_eth_storage);
  g_mac.eth_dev = eth_dev;
  TEST_CHECK(os_eth_find_by_device(&g_eth_dev_desc) == eth_dev);
  g_eth_dev_desc.state = OS_DEVICE_STATE_FAILED;
  TEST_CHECK(os_eth_find_by_device(&g_eth_dev_desc) == NULL);
  g_eth_dev_desc.state = OS_DEVICE_STATE_READY;
  TEST_CHECK(os_eth_find_by_device(&g_eth_dev_desc) == eth_dev);
  TEST_CHECK(!os_netdev_bridge_is_registered(&eth_dev->bridge));

  /* Stage 40 PHY probe reads PHYID over parent MDIO before attach_phy */
  TEST_CHECK(os_eth_mdio_read(eth_dev, 1u, 2u, &id1).code == OS_OK);
  TEST_CHECK(os_eth_mdio_read(eth_dev, 1u, 3u, &id2).code == OS_OK);
  TEST_CHECK((((uint32_t)id1 << 16) | (uint32_t)id2) == 0x00000128u);

  /* Open observational handle via public os_eth_open_device before attach */
  TEST_CHECK(os_eth_open_device(&g_eth_dev_desc, &h).code == OS_OK);
  TEST_CHECK(h.v != 0u);

  /* Public phy_read before attach_phy MUST return OS_UNAVAILABLE */
  TEST_CHECK(os_eth_phy_read(h, 2u, &reg_val).code == OS_UNAVAILABLE);
  TEST_CHECK(os_eth_phy_write(h, 0u, 0x1000u).code == OS_UNAVAILABLE);

  /* Stage 40: attach_phy registers netdev bridge immediately ("eth0") */
  g_phy.parent_eth = eth_dev;
  memset(&phy_info, 0, sizeof(phy_info));
  phy_info.phy_addr = 1u;
  phy_info.phy_id = 0x00000128u;
  phy_info.poll_interval_ms = 500u;

  TEST_CHECK(os_eth_attach_phy(eth_dev, &g_phy.base, &phy_info).code == OS_OK);
  /* Duplicate attach rejected */
  TEST_CHECK(os_eth_attach_phy(eth_dev, &g_phy.base, &phy_info).code == OS_ALREADY_EXISTS);

  TEST_CHECK(os_netdev_bridge_host_get_stats(&eth_dev->bridge, &bstats));
  TEST_CHECK(bstats.registered);
  TEST_CHECK(!bstats.ifup);
  TEST_CHECK(!bstats.carrier_on);
  TEST_CHECK(strcmp(bstats.ifname, "eth0") == 0);
  TEST_CHECK(memcmp(bstats.mac, k_uid_mac, 6u) == 0);
  TEST_CHECK(bstats.tx_quota == 4 && bstats.tx_quota_max == 4u);
  TEST_CHECK(bstats.rx_quota_max == 8u);
  TEST_CHECK(bstats.work_queue == 0u); /* HPWORK */

  /* Static info snapshot */
  TEST_CHECK(os_eth_get_info(h, &info).code == OS_OK);
  TEST_CHECK(strcmp(info.ifname, "eth0") == 0);
  TEST_CHECK(memcmp(info.mac, k_uid_mac, 6u) == 0);
  TEST_CHECK(info.phy_addr == 1u);
  TEST_CHECK(info.rmii);
  TEST_CHECK(info.phy_id == 0x00000128u);
  TEST_CHECK(info.mtu == 1500u);
  TEST_CHECK(info.tx_desc_count == 4u && info.rx_desc_count == 8u);

  /* Public MDIO diagnostics now succeed through shared mdio_lock */
  TEST_CHECK(os_eth_phy_read(h, 3u, &reg_val).code == OS_OK && reg_val == 0x0128u);
  TEST_CHECK(os_eth_phy_write(h, 0u, 0x1200u).code == OS_OK);
  TEST_CHECK(os_eth_phy_read(h, 0u, &reg_val).code == OS_OK && reg_val == 0x1200u);

  /* Register listener */
  memset(&lctx, 0, sizeof(lctx));
  lctx.listener.on_event = on_eth_event;
  TEST_CHECK(os_eth_set_listener(h, &lctx.listener, OS_ETH_EV_ALL).code == OS_OK);

  /* Transmit before ifup -> MUST return -EBUSY and NOT free pkt */
  memset(tx_pkts, 0, sizeof(tx_pkts));
  tx_pkts[0].len = 64u;
  TEST_CHECK(os_netdev_bridge_host_transmit(&eth_dev->bridge, &tx_pkts[0]) == -EBUSY);
  TEST_CHECK(!tx_pkts[0].freed);

  /* ifup failure propagates -ENOMEM without marking ifup=true */
  g_mac.fail_next_ifup = true;
  TEST_CHECK(os_netdev_bridge_host_ifup(&eth_dev->bridge) == -ENOMEM);
  TEST_CHECK(os_eth_get_state(h, &state).code == OS_OK && !state.ifup);

  /* Normal ifup succeeds; also verify P0-2 mdio_lock serializes hw->ops->ifup
   * against concurrent os_eth_phy_read() so HAL_ETH_Init() cannot race MDIO.
   */
#ifdef _WIN32
  nxsem_init(&g_mac.ifup_entered_sem, 0, 0);
  nxsem_init(&g_mac.ifup_release_sem, 0, 0);
  g_mac.hold_in_ifup = true;
  {
    ifup_thread_arg ifup_arg = { &eth_dev->bridge, -1 };
    mdio_race_arg mdio_arg = { h, false, 0u, OS_RESULT_OK };
    HANDLE th_ifup = CreateThread(NULL, 0, ifup_thread_proc, &ifup_arg, 0, NULL);
    HANDLE th_mdio;

    TEST_CHECK(th_ifup != NULL);
    TEST_CHECK(nxsem_wait_uninterruptible(&g_mac.ifup_entered_sem) == 0);

    /* Launch concurrent os_eth_phy_read while hw->ops->ifup is executing */
    th_mdio = CreateThread(NULL, 0, mdio_read_thread_proc, &mdio_arg, 0, NULL);
    TEST_CHECK(th_mdio != NULL);
    Sleep(25u);
    /* MUST still be blocked on priv->mdio_lock until hw->ops->ifup returns */
    TEST_CHECK(!mdio_arg.done);

    (void)nxsem_post(&g_mac.ifup_release_sem);
    WaitForSingleObject(th_ifup, INFINITE);
    WaitForSingleObject(th_mdio, INFINITE);
    CloseHandle(th_ifup);
    CloseHandle(th_mdio);

    TEST_CHECK(ifup_arg.ret == 0);
    TEST_CHECK(mdio_arg.done && mdio_arg.res.code == OS_OK &&
               mdio_arg.val == 0x0128u);
  }
  nxsem_destroy(&g_mac.ifup_entered_sem);
  nxsem_destroy(&g_mac.ifup_release_sem);
#else
  TEST_CHECK(os_netdev_bridge_host_ifup(&eth_dev->bridge) == 0);
#endif
  TEST_CHECK(g_mac.ifup_count == 1u && g_mac.is_up);
  TEST_CHECK(os_eth_get_state(h, &state).code == OS_OK && state.ifup && !state.link_up);

  /* Transmit while ifup=true but link_up=false -> -EBUSY and !freed */
  TEST_CHECK(os_netdev_bridge_host_transmit(&eth_dev->bridge, &tx_pkts[0]) == -EBUSY);
  TEST_CHECK(!tx_pkts[0].freed);

  /* Link poll via unified LPWORK worker: 100Mbps Full Duplex UP */
  g_phy.desired_status.link_up = true;
  g_phy.desired_status.full_duplex = true;
  g_phy.desired_status.speed_mbps = 100u;
  TEST_CHECK(os_host_lpwork_pump_once(eth_dev));

  TEST_CHECK(g_mac.set_link_count == 1u);
  TEST_CHECK(g_mac.last_link.link_up && g_mac.last_link.full_duplex &&
             g_mac.last_link.speed_mbps == 100u);
  TEST_CHECK(lctx.up_count == 1u && lctx.down_count == 0u);
  TEST_CHECK(os_netdev_bridge_host_get_stats(&eth_dev->bridge, &bstats));
  TEST_CHECK(bstats.carrier_on && bstats.carrier_on_count == 1u);

  /* Redundant poll with same link status -> no duplicate set_link / carrier / event */
  TEST_CHECK(os_host_lpwork_pump_once(eth_dev));
  TEST_CHECK(g_mac.set_link_count == 1u && lctx.up_count == 1u &&
             bstats.carrier_on_count == 1u);

  /* Speed/duplex change while still UP (100M FD -> 10M HD): calls set_link, no toggle */
  g_phy.desired_status.full_duplex = false;
  g_phy.desired_status.speed_mbps = 10u;
  TEST_CHECK(os_host_lpwork_pump_once(eth_dev));
  TEST_CHECK(g_mac.set_link_count == 2u && g_mac.last_link.speed_mbps == 10u &&
             !g_mac.last_link.full_duplex);
  TEST_CHECK(lctx.up_count == 1u && lctx.down_count == 0u);
  TEST_CHECK(os_eth_get_state(h, &state).code == OS_OK);
  TEST_CHECK(state.link_up && !state.full_duplex && state.speed_mbps == 10u &&
             state.link_changes == 1u);

  /* Restore 100M FD */
  g_phy.desired_status.full_duplex = true;
  g_phy.desired_status.speed_mbps = 100u;
  TEST_CHECK(os_host_lpwork_pump_once(eth_dev));

  /* 4-slot TX burst: fill all 4 slots! */
  for (i = 0u; i < 4u; i++)
    {
      tx_pkts[i].len = 64u + i * 16u;
      tx_pkts[i].freed = false;
      memset(tx_pkts[i].data, (int)(0x30u + i), tx_pkts[i].len);
      TEST_CHECK(os_netdev_bridge_host_transmit(&eth_dev->bridge, &tx_pkts[i]) == 0);
      TEST_CHECK(!tx_pkts[i].freed);
    }

  TEST_CHECK(os_netdev_bridge_host_get_stats(&eth_dev->bridge, &bstats));
  TEST_CHECK(bstats.tx_inflight_count == 4u && bstats.tx_quota == 0);

  /* 5th packet while all 4 slots full -> -EBUSY, ZERO leak (!freed)! */
  tx_pkts[4].len = 128u;
  tx_pkts[4].freed = false;
  TEST_CHECK(os_netdev_bridge_host_transmit(&eth_dev->bridge, &tx_pkts[4]) == -EBUSY);
  TEST_CHECK(!tx_pkts[4].freed);

  /* Premature reclaim while nothing completed -> none freed */
  os_netdev_bridge_host_reclaim(&eth_dev->bridge);
  for (i = 0u; i < 4u; i++)
    {
      TEST_CHECK(!tx_pkts[i].freed);
    }

  /* Complete 2 packets via ISR count (txdone_n(2)) -> reclaim frees pkt[0] & pkt[1] */
  mock_mac_complete_tx_via_isr(&g_mac, 2u);
  TEST_CHECK(!tx_pkts[0].freed && !tx_pkts[1].freed);
  os_netdev_bridge_host_reclaim(&eth_dev->bridge);
  TEST_CHECK(tx_pkts[0].freed && tx_pkts[1].freed);
  TEST_CHECK(!tx_pkts[2].freed && !tx_pkts[3].freed);
  TEST_CHECK(os_netdev_bridge_host_get_stats(&eth_dev->bridge, &bstats));
  TEST_CHECK(bstats.tx_inflight_count == 2u && bstats.tx_quota == 2);

  /* tx_commit failure rollback: MUST rollback tail, restore quota, NOT free pkt */
  g_mac.fail_next_tx_commit = true;
  TEST_CHECK(os_netdev_bridge_host_transmit(&eth_dev->bridge, &tx_pkts[4]) == -EBUSY);
  TEST_CHECK(!tx_pkts[4].freed);
  TEST_CHECK(os_netdev_bridge_host_get_stats(&eth_dev->bridge, &bstats));
  TEST_CHECK(bstats.tx_inflight_count == 2u && bstats.tx_quota == 2);

  /* Complete remaining 2 packets via tx_reclaim_poll (txdone_n(0)) */
  mock_mac_complete_tx_via_poll(&g_mac, 2u);
  os_netdev_bridge_host_reclaim(&eth_dev->bridge);
  TEST_CHECK(tx_pkts[2].freed && tx_pkts[3].freed);
  TEST_CHECK(os_netdev_bridge_host_get_stats(&eth_dev->bridge, &bstats));
  TEST_CHECK(bstats.tx_inflight_count == 0u && bstats.tx_quota == 4 &&
             bstats.tx_pkt_freed_count == 4u && bstats.tx_reclaim_count == 4u);

  /* RX peek / consume / alloc-failure drain */
  {
    uint8_t rx0[64];
    uint8_t rx1[100];
    uint8_t rx2[1500];
    memset(rx0, 0xA1, sizeof(rx0));
    memset(rx1, 0xB2, sizeof(rx1));
    memset(rx2, 0xC3, sizeof(rx2));

    TEST_CHECK(mock_mac_inject_rx(&g_mac, rx0, sizeof(rx0)));
    TEST_CHECK(mock_mac_inject_rx(&g_mac, rx1, sizeof(rx1)));
    TEST_CHECK(mock_mac_inject_rx(&g_mac, rx2, sizeof(rx2)));
    os_eth_backend_notify_rx(eth_dev);

    /* Fail alloc on rx0 -> must drop rx0 and immediately return rx1! */
    os_netdev_bridge_host_fail_next_rx_alloc(&eth_dev->bridge, 1u);
    TEST_CHECK(os_netdev_bridge_host_receive(&eth_dev->bridge, &rx_out));
    TEST_CHECK(rx_out.len == sizeof(rx1) && memcmp(rx_out.data, rx1, sizeof(rx1)) == 0);

    TEST_CHECK(os_netdev_bridge_host_receive(&eth_dev->bridge, &rx_out));
    TEST_CHECK(rx_out.len == sizeof(rx2) && memcmp(rx_out.data, rx2, sizeof(rx2)) == 0);
    TEST_CHECK(!os_netdev_bridge_host_receive(&eth_dev->bridge, &rx_out));
    TEST_CHECK(g_mac.rx_consumed_ok == 2u && g_mac.rx_consumed_drop == 1u);
  }

  /* Record explicit hardware drop & tx error counters */
  os_eth_backend_record_rx_drop(eth_dev);
  os_eth_backend_record_tx_error(eth_dev);

  TEST_CHECK(os_eth_get_state(h, &state).code == OS_OK);
  TEST_CHECK(state.tx_frames == 4u);
  TEST_CHECK(state.tx_bytes == (64u + 80u + 96u + 112u));
  TEST_CHECK(state.rx_frames == 2u);
  TEST_CHECK(state.rx_bytes == (100u + 1500u));
  TEST_CHECK(state.rx_drops == 2u); /* 1 alloc fail + 1 record_rx_drop */
  TEST_CHECK(state.tx_errors == 2u); /* 1 fail_tx_commit + 1 record_tx_error */

  /* Repeated ifdown/ifup cycle WITH in-flight TX packets -> zero leak! */
  for (i = 0u; i < 3u; i++)
    {
      tx_pkts[i].len = 64u;
      tx_pkts[i].freed = false;
      TEST_CHECK(os_netdev_bridge_host_transmit(&eth_dev->bridge, &tx_pkts[i]) == 0);
    }
  os_netdev_bridge_host_ifdown(&eth_dev->bridge);
  for (i = 0u; i < 3u; i++)
    {
      TEST_CHECK(tx_pkts[i].freed);
    }
  TEST_CHECK(lctx.down_count == 1u);
  TEST_CHECK(os_netdev_bridge_host_get_stats(&eth_dev->bridge, &bstats));
  TEST_CHECK(!bstats.ifup && !bstats.carrier_on &&
             bstats.tx_inflight_count == 0u && bstats.tx_quota == 4);

  /* ifdown cancels LPWORK cleanly; re-ifup re-queues and polls cleanly */
  TEST_CHECK(os_host_lpwork_pending_count(eth_dev) == 0u);
  TEST_CHECK(os_netdev_bridge_host_ifup(&eth_dev->bridge) == 0);
  TEST_CHECK(os_host_lpwork_pump_once(eth_dev));
  TEST_CHECK(lctx.up_count == 2u);
  tx_pkts[0].len = 64u;
  tx_pkts[0].freed = false;
  TEST_CHECK(os_netdev_bridge_host_transmit(&eth_dev->bridge, &tx_pkts[0]) == 0);
  mock_mac_complete_tx_via_isr(&g_mac, 1u);
  os_netdev_bridge_host_reclaim(&eth_dev->bridge);
  TEST_CHECK(tx_pkts[0].freed);

  /* Observational close keeps netdev online and invalidates stale handle */
  TEST_CHECK(os_eth_close(h, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_eth_get_info(h, &info).code == OS_NOT_FOUND);
  TEST_CHECK(os_eth_get_state(h, &state).code == OS_NOT_FOUND);
  TEST_CHECK(os_eth_phy_read(h, 0u, &reg_val).code == OS_NOT_FOUND);
  TEST_CHECK(os_eth_phy_write(h, 0u, 0u).code == OS_NOT_FOUND);
  TEST_CHECK(os_eth_close(h, OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);
  TEST_CHECK(os_netdev_bridge_is_registered(&eth_dev->bridge));

  /* Family reset tears down bridge, calls phy->shutdown BEFORE hw->shutdown */
  os_eth_family_reset();
  TEST_CHECK(!os_typed_dev_is_ready_acq(&((const os_typed_dev_sync *)(const void *)g_eth_storage.sync_storage)->slot_state));
  TEST_CHECK(!os_netdev_bridge_is_registered(&g_eth_storage.bridge));
  TEST_CHECK(g_phy.shutdown_order > 0u && g_mac.shutdown_order > g_phy.shutdown_order);
  return 0;
}

/* =========================================================================
 * Test 2: Open / OpenPath / Generation Guard + Concurrent Listener Drain
 * ========================================================================= */

static int test_eth_open_close_and_listener_drain(void)
{
  os_eth_dev *eth_dev;
  os_phy_info phy_info;
  os_eth h1 = OS_ETH_INVALID;
  os_eth h2 = OS_ETH_INVALID;
  os_eth_info info;
  eth_listener_ctx lctx;

  reset_fixture();

  /* Test default netif_prefix (NULL -> "eth") and explicit MAC */
  g_eth_cfg.netif_prefix = NULL;
  g_eth_cfg.has_mac = true;
  g_eth_cfg.mac.data = k_cfg_mac;
  g_eth_cfg.mac.len = sizeof(k_cfg_mac);
  memcpy(g_mac.mac, k_cfg_mac, 6u);

  eth_dev = test_eth_reg(&g_eth_dev_desc, &g_mac.base);
  TEST_CHECK(eth_dev != NULL);
  g_mac.eth_dev = eth_dev;
  g_phy.parent_eth = eth_dev;

  memset(&phy_info, 0, sizeof(phy_info));
  phy_info.phy_addr = 1u;
  phy_info.phy_id = 0x00000128u;
  phy_info.poll_interval_ms = 0u; /* defaults to 500ms */
  TEST_CHECK(os_eth_attach_phy(eth_dev, &g_phy.base, &phy_info).code == OS_OK);
  TEST_CHECK(eth_dev->phy_info.poll_interval_ms == 500u);
  TEST_CHECK(strcmp(eth_dev->bridge.ifname, "eth0") == 0);

  /* Invalid open_path before platform boot returns OS_UNAVAILABLE */
  TEST_CHECK(os_eth_open_path("/dev/typed/eth0", &h1).code == OS_UNAVAILABLE);
  TEST_CHECK(h1.v == 0u);

  /* Invalid open_device checks */
  {
    os_device_desc bad_desc = g_eth_dev_desc;
    TEST_CHECK(os_eth_open_device(NULL, &h1).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_eth_open_device(&g_eth_dev_desc, NULL).code == OS_INVALID_ARGUMENT);
    bad_desc.family = OS_FAMILY_GPIO;
    TEST_CHECK(os_eth_open_device(&bad_desc, &h1).code == OS_TYPE_MISMATCH);
    bad_desc = g_eth_dev_desc;
    bad_desc.state = OS_DEVICE_STATE_FAILED;
    TEST_CHECK(os_eth_open_device(&bad_desc, &h1).code == OS_UNAVAILABLE);
    g_host_in_isr = true;
    TEST_CHECK(os_eth_open_device(&g_eth_dev_desc, &h1).code == OS_INVALID_CONTEXT);
    g_host_in_isr = false;
  }

  /* Open handle directly via os_eth_open_device + verify single-session OS_BUSY */
  TEST_CHECK(os_eth_open_device(&g_eth_dev_desc, &h1).code == OS_OK);
  TEST_CHECK(h1.v != 0u);
  TEST_CHECK(os_eth_open_device(&g_eth_dev_desc, &h2).code == OS_BUSY);
  TEST_CHECK(h2.v == 0u);

  /* Verify explicit MAC and default prefix */
  TEST_CHECK(os_eth_get_info(h1, &info).code == OS_OK);
  TEST_CHECK(strcmp(info.ifname, "eth0") == 0);
  TEST_CHECK(memcmp(info.mac, k_cfg_mac, 6u) == 0);

  /* Test ISR context rejection */
  g_host_in_isr = true;
  TEST_CHECK(os_eth_close(h1, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_eth_set_listener(h1, NULL, 0u).code == OS_INVALID_CONTEXT);
  {
    uint16_t val = 0u;
    TEST_CHECK(os_eth_phy_read(h1, 0u, &val).code == OS_INVALID_CONTEXT);
    TEST_CHECK(os_eth_phy_write(h1, 0u, 0u).code == OS_INVALID_CONTEXT);
    TEST_CHECK(os_eth_mdio_read(eth_dev, 1u, 0u, &val).code == OS_INVALID_CONTEXT);
  }
  g_host_in_isr = false;

  /* Test invalid listener (on_event == NULL) */
  memset(&lctx, 0, sizeof(lctx));
  TEST_CHECK(os_eth_set_listener(h1, &lctx.listener, OS_ETH_EV_ALL).code ==
             OS_INVALID_ARGUMENT);

#ifdef _WIN32
  /* Multi-threaded listener drain + rollback-safe close(h, deadline) test:
   * 1) Worker enters on_event and holds 25ms -> os_eth_close(h1, 5ms) MUST
   *    return OS_TIMEOUT and roll back cleanly preserving listener intact!
   * 2) Second trigger -> os_eth_set_listener(h1, NULL, 0) MUST block until
   *    cb_exited == true.
   */
  TEST_CHECK(os_netdev_bridge_host_ifup(&eth_dev->bridge) == 0);
  nxsem_init(&lctx.entered_sem, 0, 0);
  lctx.listener.on_event = on_eth_event;
  lctx.block_in_cb = true;
  lctx.cb_exited = false;
  TEST_CHECK(os_eth_set_listener(h1, &lctx.listener, OS_ETH_EV_ALL).code == OS_OK);

  g_phy.desired_status.link_up = true;
  g_phy.desired_status.full_duplex = true;
  g_phy.desired_status.speed_mbps = 100u;

  {
    poll_thread_arg arg = { eth_dev };
    HANDLE th = CreateThread(NULL, 0, poll_link_thread_proc, &arg, 0, NULL);
    TEST_CHECK(th != NULL);

    /* Wait until callback is actively executing */
    TEST_CHECK(nxsem_wait_uninterruptible(&lctx.entered_sem) == 0);
    TEST_CHECK(!lctx.cb_exited);

    /* Immediate close deadline while callback is running MUST time out & roll back */
    TEST_CHECK(os_eth_close(h1, OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);

    /* MUST block until callback exits cleanly */
    TEST_CHECK(os_eth_set_listener(h1, NULL, 0u).code == OS_OK);
    TEST_CHECK(lctx.cb_exited);

    WaitForSingleObject(th, INFINITE);
    CloseHandle(th);
  }
  TEST_CHECK(lctx.up_count == 1u);
  nxsem_destroy(&lctx.entered_sem);

  /* Bounded close(h, deadline) while an MDIO op is blocked on mdio_lock */
  os_netdev_bridge_host_ifdown(&eth_dev->bridge);
  nxsem_init(&g_mac.ifup_entered_sem, 0, 0);
  nxsem_init(&g_mac.ifup_release_sem, 0, 0);
  g_mac.hold_in_ifup = true;
  {
    ifup_thread_arg ifup_arg = { &eth_dev->bridge, -1 };
    mdio_race_arg mdio_arg = { h1, false, 0u, OS_RESULT_OK };
    HANDLE th_ifup = CreateThread(NULL, 0, ifup_thread_proc, &ifup_arg, 0, NULL);
    HANDLE th_mdio;

    TEST_CHECK(th_ifup != NULL);
    TEST_CHECK(nxsem_wait_uninterruptible(&g_mac.ifup_entered_sem) == 0);

    th_mdio = CreateThread(NULL, 0, mdio_read_thread_proc, &mdio_arg, 0, NULL);
    TEST_CHECK(th_mdio != NULL);
    Sleep(20u);
    TEST_CHECK(!mdio_arg.done);

    /* os_eth_close(h1, 20ms) MUST NOT block forever on in-flight MDIO op! */
    TEST_CHECK(os_eth_close(h1, OS_DEADLINE_MS(20)).code == OS_TIMEOUT);

    /* Unblock ifup -> MDIO completes -> handle remains usable after rollback */
    (void)nxsem_post(&g_mac.ifup_release_sem);
    WaitForSingleObject(th_ifup, INFINITE);
    WaitForSingleObject(th_mdio, INFINITE);
    CloseHandle(th_ifup);
    CloseHandle(th_mdio);

    TEST_CHECK(ifup_arg.ret == 0);
    TEST_CHECK(mdio_arg.done && mdio_arg.res.code == OS_OK &&
               mdio_arg.val == 0x0128u);
    TEST_CHECK(os_eth_get_info(h1, &info).code == OS_OK);
  }
  nxsem_destroy(&g_mac.ifup_entered_sem);
  nxsem_destroy(&g_mac.ifup_release_sem);
#endif

  /* Close and re-open generation bump */
  TEST_CHECK(os_eth_close(h1, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_eth_open_device(&g_eth_dev_desc, &h2).code == OS_OK);
  TEST_CHECK(h2.v != 0u && h2.v != h1.v);
  TEST_CHECK(os_eth_get_info(h1, &info).code == OS_NOT_FOUND);
  TEST_CHECK(os_eth_get_info(h2, &info).code == OS_OK);
  TEST_CHECK(os_eth_close(h2, OS_DEADLINE_MS(500)).code == OS_OK);

  os_eth_family_reset();
  return 0;
}

/* =========================================================================
 * Test 3: Gate 6 Negative Validations
 * ========================================================================= */

static int test_eth_gate6_negatives(void)
{
  static const char *const bad_prefixes[] =
  {
    "eth0",
    "eth%d",
    "eth-0",
    "abcdefghijk" /* 11 chars > 10 */
  };
  static const uint8_t mcast_mac[6] = { 0x01u, 0x00u, 0x5Eu, 0x00u, 0x00u, 0x01u };
  static const uint8_t zero_mac[6]  = { 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u };
  static const uint8_t short_mac[5] = { 0x02u, 0x11u, 0x22u, 0x33u, 0x44u };
  size_t i;

  for (i = 0u; i < sizeof(bad_prefixes) / sizeof(bad_prefixes[0]); i++)
    {
      reset_fixture();
      g_eth_cfg.netif_prefix = bad_prefixes[i];
      TEST_CHECK(test_eth_reg(&g_eth_dev_desc, &g_mac.base) == NULL);
    }

  /* Multicast MAC in config */
  reset_fixture();
  g_eth_cfg.has_mac = true;
  g_eth_cfg.mac.data = mcast_mac;
  g_eth_cfg.mac.len = sizeof(mcast_mac);
  TEST_CHECK(test_eth_reg(&g_eth_dev_desc, &g_mac.base) == NULL);

  /* Zero MAC in config */
  reset_fixture();
  g_eth_cfg.has_mac = true;
  g_eth_cfg.mac.data = zero_mac;
  g_eth_cfg.mac.len = sizeof(zero_mac);
  TEST_CHECK(test_eth_reg(&g_eth_dev_desc, &g_mac.base) == NULL);

  /* Short MAC in config */
  reset_fixture();
  g_eth_cfg.has_mac = true;
  g_eth_cfg.mac.data = short_mac;
  g_eth_cfg.mac.len = sizeof(short_mac);
  TEST_CHECK(test_eth_reg(&g_eth_dev_desc, &g_mac.base) == NULL);

  /* Invalid tx_desc_count (0 and >16) */
  reset_fixture();
  g_eth_cfg.tx_desc_count = 0u;
  TEST_CHECK(test_eth_reg(&g_eth_dev_desc, &g_mac.base) == NULL);

  reset_fixture();
  g_eth_cfg.tx_desc_count = 17u;
  TEST_CHECK(test_eth_reg(&g_eth_dev_desc, &g_mac.base) == NULL);

  /* Invalid rx_desc_count (0) */
  reset_fixture();
  g_eth_cfg.rx_desc_count = 0u;
  TEST_CHECK(test_eth_reg(&g_eth_dev_desc, &g_mac.base) == NULL);

  /* Invalid MTU (<68 or >1500) */
  reset_fixture();
  g_eth_cfg.mtu = 60u;
  TEST_CHECK(test_eth_reg(&g_eth_dev_desc, &g_mac.base) == NULL);

  reset_fixture();
  g_eth_cfg.mtu = 2000u;
  TEST_CHECK(test_eth_reg(&g_eth_dev_desc, &g_mac.base) == NULL);

  /* Out-of-range MDIO address/reg */
  reset_fixture();
  {
    os_eth_dev *eth_dev = test_eth_reg(&g_eth_dev_desc, &g_mac.base);
    uint16_t val = 0u;
    TEST_CHECK(eth_dev != NULL);
    TEST_CHECK(os_eth_mdio_read(eth_dev, 32u, 0u, &val).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_eth_mdio_read(eth_dev, 1u, 32u, &val).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_eth_mdio_write(eth_dev, 32u, 0u, 0u).code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_eth_mdio_write(eth_dev, 1u, 32u, 0u).code == OS_INVALID_ARGUMENT);
  }

  os_eth_family_reset();
  return 0;
}

/* =========================================================================
 * Test 4: DTB Boot + Alias / Path Open + Non-Parked Clock/IRQ Verification
 * ========================================================================= */

typedef struct mock_eth_hw_cfg
{
  uint8_t reserved;
} mock_eth_hw_cfg;

static os_result mock_eth_drv_probe(const os_device_desc *dev,
                                    const mock_eth_hw_cfg *cfg)
{
  os_eth_dev *eth_dev;
  (void)cfg;
  eth_dev = test_eth_reg(dev, &g_mac.base);
  if (eth_dev == NULL)
    {
      return os_typed_res(OS_IO_ERROR, OS_DOMAIN_NET, 0u, 0u);
    }
  g_mac.eth_dev = eth_dev;
  return OS_RESULT_OK;
}

OS_DRIVER_NO_MMIO_EX(mock_eth_driver, mock_eth_hw_cfg, mock_eth_drv_probe, 0u, 1u);

typedef struct mock_phy_hw_cfg
{
  uint8_t phy_addr;
} mock_phy_hw_cfg;

static os_result mock_phy_drv_probe(const os_device_desc *dev,
                                    const mock_phy_hw_cfg *cfg)
{
  os_eth_dev *parent_eth = os_eth_find_by_device(dev->parent);
  os_phy_info info;
  uint16_t id1 = 0u;
  uint16_t id2 = 0u;
  os_result res;

  if (parent_eth == NULL)
    {
      return os_typed_res(OS_DEPENDENCY_FAILED, OS_DOMAIN_NET, 0u, 0u);
    }

  res = os_eth_mdio_read(parent_eth, cfg->phy_addr, 2u, &id1);
  if (res.code != OS_OK)
    {
      return res;
    }
  res = os_eth_mdio_read(parent_eth, cfg->phy_addr, 3u, &id2);
  if (res.code != OS_OK)
    {
      return res;
    }

  g_phy.parent_eth = parent_eth;
  g_phy.phy_addr = cfg->phy_addr;
  memset(&info, 0, sizeof(info));
  info.phy_addr = cfg->phy_addr;
  info.phy_id = ((uint32_t)id1 << 16) | (uint32_t)id2;
  info.poll_interval_ms = 500u;
  return os_eth_attach_phy(parent_eth, &g_phy.base, &info);
}

OS_DRIVER(mock_phy_driver, mock_phy_hw_cfg, mock_phy_drv_probe);

/* Minimal FDT builder for testing boot.c Stage 30 MAC + Stage 40 PHY + alias */

static uint32_t g_clk_en_count;
static uint32_t g_clk_dis_count;
static uint32_t g_irq_en_count;
static uint32_t g_irq_dis_count;

typedef struct mock_clk_cfg { uint32_t id; } mock_clk_cfg;
typedef struct mock_irq_cfg { uint32_t irqn; } mock_irq_cfg;

static os_result mock_clk_enable(const mock_clk_cfg *c)
{
  (void)c;
  g_clk_en_count++;
  return OS_RESULT_OK;
}
static os_result mock_clk_disable(const mock_clk_cfg *c)
{
  (void)c;
  g_clk_dis_count++;
  return OS_RESULT_OK;
}
static os_result mock_clk_rate(const mock_clk_cfg *c, uint64_t *out_hz)
{
  (void)c;
  *out_hz = UINT64_C(275000000);
  return OS_RESULT_OK;
}
OS_CLOCK_PROVIDER(mock_eth_clk, mock_clk_cfg, mock_clk_enable, mock_clk_disable, mock_clk_rate);

static os_result mock_irq_enable(const mock_irq_cfg *c)
{
  (void)c;
  g_irq_en_count++;
  return OS_RESULT_OK;
}
static os_result mock_irq_disable(const mock_irq_cfg *c)
{
  (void)c;
  g_irq_dis_count++;
  return OS_RESULT_OK;
}
static os_result mock_irq_attach(const mock_irq_cfg *c, os_irq_listener *l)
{
  (void)c;
  (void)l;
  return OS_RESULT_OK;
}
OS_IRQ_PROVIDER(mock_eth_irq, mock_irq_cfg, mock_irq_enable, mock_irq_disable, mock_irq_attach);

/* Simple FDT encoder for test_eth_boot_integration */

static void wr_be32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)(v >> 24);
  p[1] = (uint8_t)(v >> 16);
  p[2] = (uint8_t)(v >> 8);
  p[3] = (uint8_t)v;
}

typedef struct fdt_builder
{
  uint8_t  sblk[2048];
  uint32_t slen;
  char     str[512];
  uint32_t strlen_;
} fdt_builder;

static uint32_t fb_add_str(fdt_builder *fb, const char *s)
{
  uint32_t off = 0u;
  size_t n = strlen(s) + 1u;
  while (off < fb->strlen_)
    {
      if (strcmp(&fb->str[off], s) == 0)
        {
          return off;
        }
      off += (uint32_t)strlen(&fb->str[off]) + 1u;
    }
  off = fb->strlen_;
  memcpy(&fb->str[off], s, n);
  fb->strlen_ += (uint32_t)n;
  return off;
}

static void fb_u32(fdt_builder *fb, uint32_t v)
{
  wr_be32(&fb->sblk[fb->slen], v);
  fb->slen += 4u;
}

static void fb_begin(fdt_builder *fb, const char *name)
{
  size_t n = strlen(name) + 1u;
  fb_u32(fb, 1u); /* FDT_BEGIN_NODE */
  memcpy(&fb->sblk[fb->slen], name, n);
  fb->slen += (uint32_t)n;
  while ((fb->slen & 3u) != 0u)
    {
      fb->sblk[fb->slen++] = 0u;
    }
}

static void fb_end(fdt_builder *fb)
{
  fb_u32(fb, 2u); /* FDT_END_NODE */
}

static void fb_prop(fdt_builder *fb, const char *name, const void *data, uint32_t len)
{
  uint32_t noff = fb_add_str(fb, name);
  fb_u32(fb, 3u); /* FDT_PROP */
  fb_u32(fb, len);
  fb_u32(fb, noff);
  if (len > 0u)
    {
      memcpy(&fb->sblk[fb->slen], data, len);
      fb->slen += len;
      while ((fb->slen & 3u) != 0u)
        {
          fb->sblk[fb->slen++] = 0u;
        }
    }
}

static void fb_prop_u32(fdt_builder *fb, const char *name, uint32_t val)
{
  uint8_t be[4];
  wr_be32(be, val);
  fb_prop(fb, name, be, 4u);
}

static void fb_prop_str(fdt_builder *fb, const char *name, const char *val)
{
  fb_prop(fb, name, val, (uint32_t)strlen(val) + 1u);
}

static uint32_t test_crc32_ieee(const uint8_t *data, size_t len)
{
  uint32_t crc = UINT32_C(0xFFFFFFFF);
  size_t i;
  for (i = 0u; i < len; i++)
    {
      int bit;
      crc ^= (uint32_t)data[i];
      for (bit = 0; bit < 8; bit++)
        {
          crc = (crc & 1u) != 0u ? (crc >> 1) ^ UINT32_C(0xEDB88320) : (crc >> 1);
        }
    }
  return crc ^ UINT32_C(0xFFFFFFFF);
}

static uint32_t fb_finish(fdt_builder *fb, uint8_t *out, uint32_t crc_prop_val_off_in_sblk)
{
  uint32_t off_rsv = 40u;
  uint32_t off_struct = 56u;
  uint32_t off_strings;
  uint32_t totalsize;
  uint32_t crc;

  fb_u32(fb, 9u); /* FDT_END */
  off_strings = off_struct + fb->slen;
  totalsize = (off_strings + fb->strlen_ + 3u) & ~3u;
  memset(out, 0, totalsize);

  wr_be32(out + 0x00u, OS_DTB_FDT_MAGIC);
  wr_be32(out + 0x04u, totalsize);
  wr_be32(out + 0x08u, off_struct);
  wr_be32(out + 0x0Cu, off_strings);
  wr_be32(out + 0x10u, off_rsv);
  wr_be32(out + 0x14u, 17u);
  wr_be32(out + 0x18u, 16u);
  wr_be32(out + 0x20u, fb->strlen_);
  wr_be32(out + 0x24u, fb->slen);

  memcpy(out + off_struct, fb->sblk, fb->slen);
  memcpy(out + off_strings, fb->str, fb->strlen_);

  /* Compute CRC32 with crc32 property slot zeroed */
  memset(out + off_struct + crc_prop_val_off_in_sblk, 0, 4u);
  crc = test_crc32_ieee(out, totalsize);
  wr_be32(out + off_struct + crc_prop_val_off_in_sblk, crc);
  return totalsize;
}

static int test_eth_boot_integration(void)
{
  static const uint8_t k_fp[OS_DTB_FINGERPRINT_BYTES] = { 0x42u };
  static const os_dtb_field_desc k_eth_fam_fields[] =
  {
    { "netif_prefix", OS_DTB_FIELD_STR, offsetof(os_eth_family_config_t, netif_prefix), sizeof(const char *), NULL, 0u, 0u, 0u, 0u },
    { "mac", OS_DTB_FIELD_BYTES, offsetof(os_eth_family_config_t, mac), sizeof(os_dtb_bytes), NULL, 0u, 0u, 6u, 0u },
    { "has_mac", OS_DTB_FIELD_BOOL, offsetof(os_eth_family_config_t, has_mac), sizeof(bool), NULL, 0u, 0u, 0u, 0u },
    { "rmii", OS_DTB_FIELD_BOOL, offsetof(os_eth_family_config_t, rmii), sizeof(bool), NULL, 0u, 0u, 0u, 0u },
    { "mtu", OS_DTB_FIELD_U16, offsetof(os_eth_family_config_t, mtu), sizeof(uint16_t), NULL, 0u, 0u, 0u, 0u },
    { "tx_desc_count", OS_DTB_FIELD_U8, offsetof(os_eth_family_config_t, tx_desc_count), sizeof(uint8_t), NULL, 0u, 0u, 0u, 0u },
    { "rx_desc_count", OS_DTB_FIELD_U8, offsetof(os_eth_family_config_t, rx_desc_count), sizeof(uint8_t), NULL, 0u, 0u, 0u, 0u },
  };
  static const os_dtb_field_desc k_eth_hw_fields[] =
  {
    { "reserved", OS_DTB_FIELD_U8, offsetof(mock_eth_hw_cfg, reserved), sizeof(uint8_t), NULL, 0u, 0u, 0u, 0u },
  };
  static const os_dtb_field_desc k_phy_hw_fields[] =
  {
    { "phy_addr", OS_DTB_FIELD_U8, offsetof(mock_phy_hw_cfg, phy_addr), sizeof(uint8_t), NULL, 0u, 0u, 0u, 0u },
  };
  static const os_dtb_field_desc k_clk_fields[] =
  {
    { "id", OS_DTB_FIELD_U32, offsetof(mock_clk_cfg, id), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  };
  static const os_dtb_field_desc k_irq_fields[] =
  {
    { "irqn", OS_DTB_FIELD_U32, offsetof(mock_irq_cfg, irqn), sizeof(uint32_t), NULL, 0u, 0u, 0u, 0u },
  };
  static const os_provider_entry k_providers[] =
  {
    { "mock_eth_clk", &mock_eth_clk.base, k_clk_fields, 1u },
    { "mock_eth_irq", &mock_eth_irq.base, k_irq_fields, 1u },
  };
  static const os_driver_entry k_drivers[] =
  {
    { .compatible = "mock,eth", .driver = &mock_eth_driver, .hw_fields = k_eth_hw_fields, .hw_field_count = 1u, .family = OS_FAMILY_ETH },
    { .compatible = "mock,phy", .driver = &mock_phy_driver, .hw_fields = k_phy_hw_fields, .hw_field_count = 1u, .family = OS_FAMILY_NONE },
  };

  static os_eth_dev s_eth_pool[1];
  static os_device_desc s_devs[4];
  static os_resource s_res[8];
  static _Alignas(8) uint8_t s_arena[2048];
  static os_alias_entry s_aliases[1];
  static os_family_entry s_families[1];
  static os_platform_boot_desc s_boot;
  static uint8_t s_dtb[4096];

  fdt_builder fb;
  uint32_t crc_val_off;
  uint32_t dtb_len;
  os_eth h = OS_ETH_INVALID;
  os_eth h_dup = OS_ETH_INVALID;
  os_eth_alias alias_lan = { "lan", false };
  os_eth_info info;
  os_result res;

  reset_fixture();
  g_clk_en_count = 0u;
  g_clk_dis_count = 0u;
  g_irq_en_count = 0u;
  g_irq_dis_count = 0u;

  memset(&fb, 0, sizeof(fb));
  fb_begin(&fb, "");
  fb_prop_u32(&fb, "format-version", OS_DTB_FORMAT_VERSION);
  fb_prop(&fb, "firmware-fingerprint", k_fp, sizeof(k_fp));
  fb_prop_str(&fb, "board", "eth-test-board");
  /* Reserve 4B crc32 property and remember its value offset in struct block */
  fb_u32(&fb, 3u);
  fb_u32(&fb, 4u);
  fb_u32(&fb, fb_add_str(&fb, "crc32"));
  crc_val_off = fb.slen;
  fb_u32(&fb, 0u);

  fb_begin(&fb, "providers");
  fb_prop_u32(&fb, "count", 2u);
  fb_begin(&fb, "mock_eth_clk");
  fb_prop_u32(&fb, "phandle", 1u);
  fb_prop_str(&fb, "symbol", "mock_eth_clk");
  fb_prop_u32(&fb, "kind", OS_RESOURCE_CLOCK);
  fb_end(&fb);
  fb_begin(&fb, "mock_eth_irq");
  fb_prop_u32(&fb, "phandle", 2u);
  fb_prop_str(&fb, "symbol", "mock_eth_irq");
  fb_prop_u32(&fb, "kind", OS_RESOURCE_IRQ);
  fb_end(&fb);
  fb_end(&fb); /* providers */

  fb_begin(&fb, "devices");
  fb_prop_u32(&fb, "count", 2u);
  /* Stage 30 MAC */
  fb_begin(&fb, "eth0");
  fb_prop_u32(&fb, "phandle", 10u);
  fb_prop_str(&fb, "compatible", "mock,eth");
  fb_prop_str(&fb, "driver-symbol", "mock_eth_driver");
  fb_prop_str(&fb, "family", "eth");
  fb_prop_u32(&fb, "init-level", OS_INIT_LEVEL_BUS);
  fb_begin(&fb, "resources");
  fb_prop_u32(&fb, "count", 2u);
  fb_begin(&fb, "item-0");
  fb_prop_u32(&fb, "provider", 1u);
  fb_prop_u32(&fb, "kind", OS_RESOURCE_CLOCK);
  fb_begin(&fb, "config");
  fb_prop_u32(&fb, "id", 1u);
  fb_end(&fb);
  fb_end(&fb);
  fb_begin(&fb, "item-1");
  fb_prop_u32(&fb, "provider", 2u);
  fb_prop_u32(&fb, "kind", OS_RESOURCE_IRQ);
  fb_begin(&fb, "config");
  fb_prop_u32(&fb, "irqn", 61u);
  fb_end(&fb);
  fb_end(&fb);
  fb_end(&fb); /* resources */
  fb_begin(&fb, "family-config");
  fb_prop_str(&fb, "netif_prefix", "eth");
  fb_prop(&fb, "mac", NULL, 0u);
  fb_prop_u32(&fb, "has_mac", 0u);
  fb_prop_u32(&fb, "rmii", 1u);
  fb_prop_u32(&fb, "mtu", 1500u);
  fb_prop_u32(&fb, "tx_desc_count", 4u);
  fb_prop_u32(&fb, "rx_desc_count", 8u);
  fb_end(&fb);
  fb_begin(&fb, "hw-config");
  fb_prop_u32(&fb, "reserved", 0u);
  fb_end(&fb);
  fb_end(&fb); /* eth0 */

  /* Stage 40 PHY child */
  fb_begin(&fb, "phy0");
  fb_prop_u32(&fb, "phandle", 11u);
  fb_prop_u32(&fb, "parent", 10u);
  fb_prop_str(&fb, "compatible", "mock,phy");
  fb_prop_str(&fb, "driver-symbol", "mock_phy_driver");
  fb_prop_str(&fb, "family", "none");
  fb_prop_u32(&fb, "init-level", OS_INIT_LEVEL_EXTERNAL);
  fb_begin(&fb, "resources");
  fb_prop_u32(&fb, "count", 0u);
  fb_end(&fb);
  fb_begin(&fb, "hw-config");
  fb_prop_u32(&fb, "phy_addr", 1u);
  fb_end(&fb);
  fb_end(&fb); /* phy0 */
  fb_end(&fb); /* devices */

  fb_begin(&fb, "aliases");
  fb_prop_str(&fb, "lan", "eth0");
  fb_end(&fb);

  fb_begin(&fb, "chosen");
  fb_end(&fb);

  fb_end(&fb); /* root */
  dtb_len = fb_finish(&fb, s_dtb, crc_val_off);

  memset(s_eth_pool, 0, sizeof(s_eth_pool));
  memset(s_devs, 0, sizeof(s_devs));
  memset(s_res, 0, sizeof(s_res));
  memset(s_arena, 0, sizeof(s_arena));
  memset(s_aliases, 0, sizeof(s_aliases));
  memset(s_families, 0, sizeof(s_families));
  memset(&s_boot, 0, sizeof(s_boot));

  s_aliases[0].alias = "lan";
  s_aliases[0].family = OS_FAMILY_ETH;
  s_aliases[0].optional = false;

  s_families[0].name = "eth";
  s_families[0].family = OS_FAMILY_ETH;
  s_families[0].family_config_size = sizeof(os_eth_family_config_t);
  s_families[0].family_config_align = _Alignof(os_eth_family_config_t);
  s_families[0].family_fields = k_eth_fam_fields;
  s_families[0].family_field_count =
    (uint16_t)(sizeof(k_eth_fam_fields) / sizeof(k_eth_fam_fields[0]));
  s_families[0].flags = 0u;
  s_families[0].dev_pool = (uint8_t *)s_eth_pool;
  s_families[0].dev_align = _Alignof(os_eth_dev);
  s_families[0].dev_stride = sizeof(os_eth_dev);
  s_families[0].dev_capacity = 1u;
  s_families[0].reset = os_eth_family_reset;

  memcpy(s_boot.expected_fingerprint, k_fp, sizeof(k_fp));
  s_boot.drivers = k_drivers;
  s_boot.driver_count = 2u;
  s_boot.providers = k_providers;
  s_boot.provider_count = 2u;
  s_boot.families = s_families;
  s_boot.family_count = 1u;
  s_boot.devices = s_devs;
  s_boot.device_capacity = 4u;
  s_boot.resource_pool = s_res;
  s_boot.resource_capacity = 8u;
  s_boot.config_arena = s_arena;
  s_boot.config_arena_bytes = sizeof(s_arena);
  s_boot.aliases = s_aliases;
  s_boot.alias_count = 1u;

  res = os_platform_boot(s_dtb, dtb_len, &s_boot);
  if (res.code != OS_OK)
    {
      fprintf(stderr, "os_platform_boot failed: code=%u err=%s\n",
              (unsigned)res.code, os_platform_last_boot_error());
    }
  TEST_CHECK(res.code == OS_OK);

  /* Critical boot rule: OS_FAMILY_ETH MUST NOT be parked!
   * Clock stays enabled (disable == 0) and IRQ is enabled (enable == 1)!
   */
  TEST_CHECK(g_clk_en_count == 1u && g_clk_dis_count == 0u);
  TEST_CHECK(g_irq_en_count == 1u && g_irq_dis_count == 0u);

  /* Open via alias ("lan") */
  TEST_CHECK(os_eth_open(&alias_lan, &h).code == OS_OK);
  /* Second concurrent open returns OS_BUSY */
  TEST_CHECK(os_eth_open_path("/dev/typed/eth0", &h_dup).code == OS_BUSY);
  TEST_CHECK(h_dup.v == 0u);

  TEST_CHECK(os_eth_get_info(h, &info).code == OS_OK);
  TEST_CHECK(strcmp(info.ifname, "eth0") == 0);
  TEST_CHECK(info.phy_id == 0x00000128u);
  TEST_CHECK(os_eth_close(h, OS_DEADLINE_MS(500)).code == OS_OK);

  /* Open via physical path and alias path */
  TEST_CHECK(os_eth_open_path("/dev/typed/eth0", &h).code == OS_OK);
  TEST_CHECK(os_eth_close(h, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_eth_open_path("/dev/typed/lan", &h).code == OS_OK);
  TEST_CHECK(os_eth_close(h, OS_DEADLINE_MS(500)).code == OS_OK);

  /* Teardown disables non-parked clock and IRQ cleanly */
  os_platform_reset();
  TEST_CHECK(g_clk_dis_count == 1u && g_irq_dis_count == 1u);
  return 0;
}

/* =========================================================================
 * Test 5 [T-W5-ETH-1]: eth_bridge_ifdown vs os_eth_mdio_read/write mdio_lock
 * ========================================================================= */

#ifdef _WIN32
typedef struct w5_eth_race_mac
{
  mock_eth_mac base_mac;
  atomic_int   in_hw_crit;
  atomic_uint  overlap_count;
  atomic_uint  ifdown_calls;
  atomic_bool  hold_ifdown;
  atomic_bool  hold_mdio_read;
  sem_t        entered_sem;
  sem_t        release_sem;
} w5_eth_race_mac;

static void w5_mac_ifdown(os_eth_backend *hw)
{
  mock_eth_mac *bm = OS_CONTAINER_OF(hw, mock_eth_mac, base);
  w5_eth_race_mac *wm = OS_CONTAINER_OF(bm, w5_eth_race_mac, base_mac);

  if (atomic_fetch_add(&wm->in_hw_crit, 1) != 0)
    {
      atomic_fetch_add(&wm->overlap_count, 1u);
    }
  if (atomic_load(&wm->hold_ifdown))
    {
      (void)nxsem_post(&wm->entered_sem);
      (void)nxsem_wait_uninterruptible(&wm->release_sem);
      atomic_store(&wm->hold_ifdown, false);
    }
  mock_mac_ifdown(hw);
  atomic_fetch_add(&wm->ifdown_calls, 1u);
  atomic_fetch_sub(&wm->in_hw_crit, 1);
}

static os_result w5_mac_mdio_read(os_eth_backend *hw,
                                  uint8_t phy_addr,
                                  uint8_t reg,
                                  uint16_t *out_val)
{
  mock_eth_mac *bm = OS_CONTAINER_OF(hw, mock_eth_mac, base);
  w5_eth_race_mac *wm = OS_CONTAINER_OF(bm, w5_eth_race_mac, base_mac);
  os_result res;

  if (atomic_fetch_add(&wm->in_hw_crit, 1) != 0)
    {
      atomic_fetch_add(&wm->overlap_count, 1u);
    }
  if (atomic_load(&wm->hold_mdio_read))
    {
      (void)nxsem_post(&wm->entered_sem);
      (void)nxsem_wait_uninterruptible(&wm->release_sem);
      atomic_store(&wm->hold_mdio_read, false);
    }
  res = mock_mac_mdio_read(hw, phy_addr, reg, out_val);
  atomic_fetch_sub(&wm->in_hw_crit, 1);
  return res;
}

static os_result w5_mac_mdio_write(os_eth_backend *hw,
                                   uint8_t phy_addr,
                                   uint8_t reg,
                                   uint16_t val)
{
  mock_eth_mac *bm = OS_CONTAINER_OF(hw, mock_eth_mac, base);
  w5_eth_race_mac *wm = OS_CONTAINER_OF(bm, w5_eth_race_mac, base_mac);
  os_result res;

  if (atomic_fetch_add(&wm->in_hw_crit, 1) != 0)
    {
      atomic_fetch_add(&wm->overlap_count, 1u);
    }
  res = mock_mac_mdio_write(hw, phy_addr, reg, val);
  atomic_fetch_sub(&wm->in_hw_crit, 1);
  return res;
}

typedef struct w5_eth_worker_arg
{
  os_eth_dev  *eth_dev;
  os_eth       handle;
  int          mode; /* 0=ifdown, 1=mdio_rd, 2=mdio_wr, 3=close, 4=storm */
  int          inject_err;
  uint32_t     inject_count;
  bool         inject_init;
  atomic_bool  started;
  atomic_bool  done;
  uint16_t     val;
  uint32_t     worker_hits;
  os_result    res;
} w5_eth_worker_arg;

static DWORD WINAPI w5_eth_worker_proc(LPVOID param)
{
  w5_eth_worker_arg *arg = (w5_eth_worker_arg *)param;

  host_fault_inject_reset();
  if (arg->inject_count > 0u)
    {
      if (arg->inject_init)
        {
          host_fault_inject_sem_init_err(arg->inject_err, arg->inject_count);
        }
      else
        {
          host_fault_inject_sem_wait_err(arg->inject_err, arg->inject_count);
        }
    }

  atomic_store(&arg->started, true);
  if (arg->mode == 0)
    {
      os_netdev_bridge_host_ifdown(&arg->eth_dev->bridge);
      arg->res = OS_RESULT_OK;
    }
  else if (arg->mode == 1)
    {
      arg->res = os_eth_mdio_read(arg->eth_dev, 1u, 3u, &arg->val);
    }
  else if (arg->mode == 2)
    {
      arg->res = os_eth_mdio_write(arg->eth_dev, 1u, 0u, 0x1140u);
    }
  else if (arg->mode == 3)
    {
      arg->res = os_eth_close(arg->handle, OS_DEADLINE_MS(200));
    }
  else if (arg->mode == 5)
    {
      arg->res = os_eth_phy_read(arg->handle, 3u, &arg->val);
    }
  else
    {
      uint32_t i;
      for (i = 0u; i < 64u; i++)
        {
          uint16_t v = 0u;
          (void)os_eth_mdio_read(arg->eth_dev, 1u, 3u, &v);
          (void)os_eth_mdio_write(arg->eth_dev, 1u, 4u, (uint16_t)(0x01E1u + i));
          os_eth_backend_notify_rx(arg->eth_dev);
          os_eth_backend_notify_tx_done(arg->eth_dev, 0u);
        }
      arg->res = OS_RESULT_OK;
    }

  arg->worker_hits = arg->inject_init ? host_fault_inject_sem_init_hits()
                                      : host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  atomic_store(&arg->done, true);
  return 0u;
}
#endif

static int test_w5_eth_ifdown_mdio_lock_serialization(void)
{
#ifdef _WIN32
  static w5_eth_race_mac wm;
  os_eth_backend_ops ops;
  os_eth_dev *eth_dev;
  os_phy_info pinfo;
  uint32_t iter;

  reset_fixture();
  memset(&wm, 0, sizeof(wm));
  ops = g_mock_mac_ops;
  ops.ifdown = w5_mac_ifdown;
  ops.mdio_read = w5_mac_mdio_read;
  ops.mdio_write = w5_mac_mdio_write;
  wm.base_mac.base.ops = &ops;
  memcpy(wm.base_mac.mac, k_uid_mac, 6u);
  wm.base_mac.mdio_regs[1][1] = 0x786Du;
  wm.base_mac.mdio_regs[1][2] = 0x0000u;
  wm.base_mac.mdio_regs[1][3] = 0x0128u;
  TEST_CHECK(nxsem_init(&wm.entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&wm.release_sem, 0, 0) == 0);

  eth_dev = test_eth_reg(&g_eth_dev_desc, &wm.base_mac.base);
  TEST_CHECK(eth_dev != NULL);
  wm.base_mac.eth_dev = eth_dev;
  g_phy.parent_eth = eth_dev;

  memset(&pinfo, 0, sizeof(pinfo));
  pinfo.phy_addr = 1u;
  pinfo.phy_id = 0x00000128u;
  TEST_CHECK(os_eth_attach_phy(eth_dev, &g_phy.base, &pinfo).code == OS_OK);
  TEST_CHECK(os_netdev_bridge_host_ifup(&eth_dev->bridge) == 0);

  /* Part A: Hold inside hw->ops->ifdown; concurrent mdio_read & mdio_write
   * MUST block on mdio_lock with zero hardware overlap.
   */
  {
    w5_eth_worker_arg a_down;
    w5_eth_worker_arg a_rd;
    w5_eth_worker_arg a_wr;
    HANDLE t_down;
    HANDLE t_rd;
    HANDLE t_wr;

    memset(&a_down, 0, sizeof(a_down));
    memset(&a_rd, 0, sizeof(a_rd));
    memset(&a_wr, 0, sizeof(a_wr));
    a_down.eth_dev = eth_dev;
    a_down.mode = 0;
    a_rd.eth_dev = eth_dev;
    a_rd.mode = 1;
    a_wr.eth_dev = eth_dev;
    a_wr.mode = 2;

    atomic_store(&wm.hold_ifdown, true);
    t_down = CreateThread(NULL, 0, w5_eth_worker_proc, &a_down, 0, NULL);
    TEST_CHECK(t_down != NULL);
    TEST_CHECK(nxsem_wait_uninterruptible(&wm.entered_sem) == 0);

    t_rd = CreateThread(NULL, 0, w5_eth_worker_proc, &a_rd, 0, NULL);
    t_wr = CreateThread(NULL, 0, w5_eth_worker_proc, &a_wr, 0, NULL);
    TEST_CHECK(t_rd != NULL && t_wr != NULL);
    while (!atomic_load(&a_rd.started) || !atomic_load(&a_wr.started))
      {
        Sleep(1u);
      }
    Sleep(20u);
    TEST_CHECK(!atomic_load(&a_rd.done) && !atomic_load(&a_wr.done));
    TEST_CHECK(atomic_load(&wm.overlap_count) == 0u);

    (void)nxsem_post(&wm.release_sem);
    WaitForSingleObject(t_down, INFINITE);
    WaitForSingleObject(t_rd, INFINITE);
    WaitForSingleObject(t_wr, INFINITE);
    CloseHandle(t_down);
    CloseHandle(t_rd);
    CloseHandle(t_wr);

    TEST_CHECK(a_rd.res.code == OS_OK && a_rd.val == 0x0128u);
    TEST_CHECK(a_wr.res.code == OS_OK && wm.base_mac.mdio_regs[1][0] == 0x1140u);
    TEST_CHECK(atomic_load(&wm.overlap_count) == 0u);
  }

  /* Part B: Hold inside hw->ops->mdio_read; concurrent ifdown MUST wait. */
  TEST_CHECK(os_netdev_bridge_host_ifup(&eth_dev->bridge) == 0);
  {
    w5_eth_worker_arg a_rd;
    w5_eth_worker_arg a_down;
    HANDLE t_rd;
    HANDLE t_down;
    uint32_t before_down = atomic_load(&wm.ifdown_calls);

    memset(&a_rd, 0, sizeof(a_rd));
    memset(&a_down, 0, sizeof(a_down));
    a_rd.eth_dev = eth_dev;
    a_rd.mode = 1;
    a_down.eth_dev = eth_dev;
    a_down.mode = 0;

    atomic_store(&wm.hold_mdio_read, true);
    t_rd = CreateThread(NULL, 0, w5_eth_worker_proc, &a_rd, 0, NULL);
    TEST_CHECK(t_rd != NULL);
    TEST_CHECK(nxsem_wait_uninterruptible(&wm.entered_sem) == 0);

    t_down = CreateThread(NULL, 0, w5_eth_worker_proc, &a_down, 0, NULL);
    TEST_CHECK(t_down != NULL);
    while (!atomic_load(&a_down.started))
      {
        Sleep(1u);
      }
    Sleep(20u);
    TEST_CHECK(!atomic_load(&a_down.done));
    TEST_CHECK(atomic_load(&wm.ifdown_calls) == before_down);
    TEST_CHECK(atomic_load(&wm.overlap_count) == 0u);

    (void)nxsem_post(&wm.release_sem);
    WaitForSingleObject(t_rd, INFINITE);
    WaitForSingleObject(t_down, INFINITE);
    CloseHandle(t_rd);
    CloseHandle(t_down);

    TEST_CHECK(a_rd.res.code == OS_OK);
    TEST_CHECK(atomic_load(&wm.ifdown_calls) == before_down + 1u);
    TEST_CHECK(atomic_load(&wm.overlap_count) == 0u);
  }

  /* Part C: Concurrent ifup/ifdown + poll_link vs MDIO + ISR notify storm */
  {
    w5_eth_worker_arg a_storm;
    HANDLE t_storm;

    memset(&a_storm, 0, sizeof(a_storm));
    a_storm.eth_dev = eth_dev;
    a_storm.mode = 4;
    t_storm = CreateThread(NULL, 0, w5_eth_worker_proc, &a_storm, 0, NULL);
    TEST_CHECK(t_storm != NULL);

    for (iter = 0u; iter < 32u; iter++)
      {
        TEST_CHECK(os_netdev_bridge_host_ifup(&eth_dev->bridge) == 0);
        g_phy.desired_status.link_up = ((iter & 1u) == 0u);
        g_phy.desired_status.speed_mbps = 100u;
        g_phy.desired_status.full_duplex = true;
        TEST_CHECK(os_host_lpwork_pump_once(eth_dev));
        os_netdev_bridge_host_ifdown(&eth_dev->bridge);
      }

    WaitForSingleObject(t_storm, INFINITE);
    CloseHandle(t_storm);
    TEST_CHECK(atomic_load(&wm.overlap_count) == 0u);
  }

  os_eth_family_reset();
  (void)nxsem_destroy(&wm.entered_sem);
  (void)nxsem_destroy(&wm.release_sem);
#endif
  return 0;
}

/* =========================================================================
 * Test 6 [T-W5-ETH-2]: Bridge duplicate register, shared prefix validator,
 *                      and worker-thread TLS fault injection (worker_hits>0)
 * ========================================================================= */

static int test_w5_eth_bridge_dup_register_prefix_and_tls_fault(void)
{
  static const char *const good_prefixes[] =
  {
    "a", "eth", "usb", "AbCdEfGhIj"
  };
  static const char *const bad_prefixes[] =
  {
    NULL, "", "eth0", "eth%d", "eth_a", "eth-0", "abcdefghijk", "1abc", "eth "
  };
  os_eth_dev *eth_dev;
  os_phy_info pinfo;
  os_netdev_bridge_config bcfg;
  os_netdev_bridge_ops dummy_ops;
  os_netdev_bridge standalone_br;
  size_t i;

  /* 1. Shared prefix validator boundary matrix */
  for (i = 0u; i < sizeof(good_prefixes) / sizeof(good_prefixes[0]); i++)
    {
      TEST_CHECK(os_netdev_bridge_is_valid_prefix(good_prefixes[i]));
    }
  for (i = 0u; i < sizeof(bad_prefixes) / sizeof(bad_prefixes[0]); i++)
    {
      TEST_CHECK(!os_netdev_bridge_is_valid_prefix(bad_prefixes[i]));
    }

  /* 2. os_netdev_bridge_register rejects duplicate registration & bad prefix */
  reset_fixture();
  eth_dev = test_eth_reg(&g_eth_dev_desc, &g_mac.base);
  TEST_CHECK(eth_dev != NULL);
  g_mac.eth_dev = eth_dev;
  g_phy.parent_eth = eth_dev;

  memset(&pinfo, 0, sizeof(pinfo));
  pinfo.phy_addr = 1u;
  pinfo.phy_id = 0x00000128u;
  TEST_CHECK(os_eth_attach_phy(eth_dev, &g_phy.base, &pinfo).code == OS_OK);
  TEST_CHECK(strcmp(eth_dev->bridge.ifname, "eth0") == 0);

  memset(&bcfg, 0, sizeof(bcfg));
  bcfg.ifname_prefix = "eth";
  memcpy(bcfg.mac, k_uid_mac, 6u);
  bcfg.tx_quota = 4u;
  bcfg.rx_quota = 4u;
  bcfg.work_queue = 0u;
  bcfg.err_domain = OS_DOMAIN_NET;
  TEST_CHECK(os_netdev_bridge_register(&eth_dev->bridge,
                                       eth_dev->bridge.ops,
                                       &bcfg).code == OS_BUSY);
  TEST_CHECK(os_netdev_bridge_is_registered(&eth_dev->bridge));
  TEST_CHECK(strcmp(eth_dev->bridge.ifname, "eth0") == 0);

  /* Bad prefix rejected directly by bridge register */
  memset(&standalone_br, 0, sizeof(standalone_br));
  dummy_ops = *eth_dev->bridge.ops;
  bcfg.ifname_prefix = "usb0";
  TEST_CHECK(os_netdev_bridge_register(&standalone_br, &dummy_ops, &bcfg).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(!os_netdev_bridge_is_registered(&standalone_br));

  /* After unregister, re-registration on same bridge object succeeds */
  bcfg.ifname_prefix = "usb";
  TEST_CHECK(os_netdev_bridge_register(&standalone_br, &dummy_ops, &bcfg).code ==
             OS_OK);
  TEST_CHECK(os_netdev_bridge_is_registered(&standalone_br));
  TEST_CHECK(os_netdev_bridge_register(&standalone_br, &dummy_ops, &bcfg).code ==
             OS_BUSY);
  os_netdev_bridge_unregister(&standalone_br);
  TEST_CHECK(!os_netdev_bridge_is_registered(&standalone_br));
  TEST_CHECK(os_netdev_bridge_register(&standalone_br, &dummy_ops, &bcfg).code ==
             OS_OK);
  os_netdev_bridge_unregister(&standalone_br);

#ifdef _WIN32
  /* 3. Worker-thread TLS -ECANCELED / -ENOMEM fault injection with hits > 0 */
  {
    static w5_eth_race_mac wm;
    os_eth_backend_ops ops;
    os_eth h = OS_ETH_INVALID;
    os_eth_info info;
    w5_eth_worker_arg w_hold;
    w5_eth_worker_arg w_mdio;
    w5_eth_worker_arg w_down;
    w5_eth_worker_arg w_close;
    HANDLE th_hold;
    HANDLE th_mdio;
    HANDLE th_down;
    HANDLE th_close;
    uint32_t before_down;

    os_eth_family_reset();
    reset_fixture();
    memset(&wm, 0, sizeof(wm));
    ops = g_mock_mac_ops;
    ops.ifdown = w5_mac_ifdown;
    ops.mdio_read = w5_mac_mdio_read;
    ops.mdio_write = w5_mac_mdio_write;
    wm.base_mac.base.ops = &ops;
    memcpy(wm.base_mac.mac, k_uid_mac, 6u);
    wm.base_mac.mdio_regs[1][3] = 0x0128u;
    TEST_CHECK(nxsem_init(&wm.entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&wm.release_sem, 0, 0) == 0);

    eth_dev = test_eth_reg(&g_eth_dev_desc, &wm.base_mac.base);
    TEST_CHECK(eth_dev != NULL);
    TEST_CHECK(os_eth_attach_phy(eth_dev, &g_phy.base, &pinfo).code == OS_OK);
    TEST_CHECK(os_eth_open_device(&g_eth_dev_desc, &h).code == OS_OK);
    TEST_CHECK(os_netdev_bridge_host_ifup(&eth_dev->bridge) == 0);

    /* Hold mac_lock + session.active_ops via handle-scoped os_eth_phy_read */
    memset(&w_hold, 0, sizeof(w_hold));
    w_hold.eth_dev = eth_dev;
    w_hold.handle = h;
    w_hold.mode = 5;
    atomic_store(&wm.hold_mdio_read, true);
    th_hold = CreateThread(NULL, 0, w5_eth_worker_proc, &w_hold, 0, NULL);
    TEST_CHECK(th_hold != NULL);
    TEST_CHECK(nxsem_wait_uninterruptible(&wm.entered_sem) == 0);

    /* (a) Worker MDIO read sees -ECANCELED on contended mdio_lock */
    memset(&w_mdio, 0, sizeof(w_mdio));
    w_mdio.eth_dev = eth_dev;
    w_mdio.mode = 1;
    w_mdio.inject_err = -ECANCELED;
    w_mdio.inject_count = 1u;
    th_mdio = CreateThread(NULL, 0, w5_eth_worker_proc, &w_mdio, 0, NULL);
    TEST_CHECK(th_mdio != NULL);
    WaitForSingleObject(th_mdio, INFINITE);
    CloseHandle(th_mdio);
    TEST_CHECK(w_mdio.worker_hits > 0u);
    TEST_CHECK(w_mdio.res.code == OS_IO_ERROR);

    /* (b) Worker os_eth_close sees -ENOMEM allocating quiesce waiter -> rollback */
    memset(&w_close, 0, sizeof(w_close));
    w_close.handle = h;
    w_close.mode = 3;
    w_close.inject_init = true;
    w_close.inject_err = -ENOMEM;
    w_close.inject_count = 1u;
    th_close = CreateThread(NULL, 0, w5_eth_worker_proc, &w_close, 0, NULL);
    TEST_CHECK(th_close != NULL);
    WaitForSingleObject(th_close, INFINITE);
    CloseHandle(th_close);
    TEST_CHECK(w_close.worker_hits > 0u);
    TEST_CHECK(w_close.res.code == OS_NO_MEMORY);
    TEST_CHECK(os_eth_get_info(h, &info).code == OS_OK);

    /* (c) Worker ifdown retries through -ECANCELED via acquire_force */
    before_down = atomic_load(&wm.ifdown_calls);
    memset(&w_down, 0, sizeof(w_down));
    w_down.eth_dev = eth_dev;
    w_down.mode = 0;
    w_down.inject_err = -ECANCELED;
    w_down.inject_count = 2u;
    th_down = CreateThread(NULL, 0, w5_eth_worker_proc, &w_down, 0, NULL);
    TEST_CHECK(th_down != NULL);
    while (!atomic_load(&w_down.started))
      {
        Sleep(1u);
      }
    Sleep(15u);
    (void)nxsem_post(&wm.release_sem);
    WaitForSingleObject(th_hold, INFINITE);
    WaitForSingleObject(th_down, INFINITE);
    CloseHandle(th_hold);
    CloseHandle(th_down);
    TEST_CHECK(w_down.worker_hits > 0u);
    TEST_CHECK(atomic_load(&wm.ifdown_calls) == before_down + 1u);

    TEST_CHECK(os_eth_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
    os_eth_family_reset();
    (void)nxsem_destroy(&wm.entered_sem);
    (void)nxsem_destroy(&wm.release_sem);
  }
#endif

  os_eth_family_reset();
  return 0;
}

#ifdef _WIN32
typedef struct b4_eth_info_reader_ctx
{
  os_eth      handle;
  atomic_bool stop;
  atomic_uint ok_reads;
  atomic_uint bad_ifname;
} b4_eth_info_reader_ctx;

static DWORD WINAPI b4_eth_info_reader_proc(LPVOID arg)
{
  b4_eth_info_reader_ctx *ctx = (b4_eth_info_reader_ctx *)arg;

  while (!atomic_load(&ctx->stop))
    {
      os_eth_info info;
      os_result r = os_eth_get_info(ctx->handle, &info);
      if (r.code == OS_OK)
        {
          if (info.ifname[0] != '\0' && strcmp(info.ifname, "eth0") != 0)
            {
              atomic_fetch_add(&ctx->bad_ifname, 1u);
            }
          atomic_fetch_add(&ctx->ok_reads, 1u);
        }
    }
  return 0u;
}

typedef struct b4_bridge_cas_ctx
{
  os_netdev_bridge              *bridge;
  const os_netdev_bridge_ops    *ops;
  const os_netdev_bridge_config *cfg;
  atomic_bool                   *go;
  atomic_uint                   *ready;
  os_result                      res;
} b4_bridge_cas_ctx;

static DWORD WINAPI b4_bridge_cas_worker(LPVOID arg)
{
  b4_bridge_cas_ctx *ctx = (b4_bridge_cas_ctx *)arg;

  atomic_fetch_add(ctx->ready, 1u);
  while (!atomic_load(ctx->go))
    {
      SwitchToThread();
    }
  ctx->res = os_netdev_bridge_register(ctx->bridge, ctx->ops, ctx->cfg);
  return 0u;
}

typedef struct b4_eth_block_listener
{
  os_eth_listener base;
  sem_t           entered_sem;
  sem_t           release_sem;
} b4_eth_block_listener;

static void b4_eth_block_cb(os_eth_listener *self, uint32_t events)
{
  b4_eth_block_listener *bl =
    OS_CONTAINER_OF(self, b4_eth_block_listener, base);
  (void)events;
  (void)nxsem_post(&bl->entered_sem);
  (void)nxsem_wait_uninterruptible(&bl->release_sem);
}

static DWORD WINAPI b4_eth_reset_worker(LPVOID arg)
{
  (void)arg;
  os_eth_family_reset();
  return 0u;
}

typedef struct r2_eth_reg_race_ctx
{
  const os_device_desc *desc;
  os_eth_backend       *hw;
  atomic_uint          *ready;
  atomic_bool          *go;
  os_eth_dev           *out;
} r2_eth_reg_race_ctx;

static DWORD WINAPI r2_eth_reg_race_worker(LPVOID arg)
{
  r2_eth_reg_race_ctx *ctx = (r2_eth_reg_race_ctx *)arg;

  atomic_fetch_add(ctx->ready, 1u);
  while (!atomic_load(ctx->go))
    {
      SwitchToThread();
    }
  ctx->out = test_eth_reg(ctx->desc, ctx->hw);
  return 0u;
}

typedef struct r2_bridge_unreg_ctx
{
  os_netdev_bridge *bridge;
  atomic_uint      *ready;
  atomic_bool      *go;
} r2_bridge_unreg_ctx;

static DWORD WINAPI r2_bridge_unreg_worker(LPVOID arg)
{
  r2_bridge_unreg_ctx *ctx = (r2_bridge_unreg_ctx *)arg;

  atomic_fetch_add(ctx->ready, 1u);
  while (!atomic_load(ctx->go))
    {
      SwitchToThread();
    }
  while (!os_netdev_bridge_is_registered(ctx->bridge))
    {
      SwitchToThread();
    }
  os_netdev_bridge_unregister(ctx->bridge);
  return 0u;
}
#endif

static void b4_eth_dummy_cb(os_eth_listener *self, uint32_t events)
{
  (void)self;
  (void)events;
}

static int test_b4_eth_ifname_race_isr_reset_and_bridge_cas(void)
{
  os_eth_dev *eth_dev;
  os_phy_info pinfo;
  os_eth h = OS_ETH_INVALID;
  os_eth_info info;
  os_netdev_bridge_ops dummy_ops;
  os_netdev_bridge_config bcfg;

  os_eth_family_reset();
  reset_fixture();

  memset(&pinfo, 0, sizeof(pinfo));
  pinfo.phy_addr = 1u;
  pinfo.phy_id = 0x00000128u;

  /* 1. [ETH-P2-1] Before phy_attached, os_eth_get_info() leaves ifname empty */
  eth_dev = test_eth_reg(&g_eth_dev_desc, &g_mac.base);
  TEST_CHECK(eth_dev != NULL);
  g_mac.eth_dev = eth_dev;
  g_phy.parent_eth = eth_dev;
  TEST_CHECK(os_eth_open_device(&g_eth_dev_desc, &h).code == OS_OK);
  snprintf(eth_dev->bridge.ifname, sizeof(eth_dev->bridge.ifname), "stale0");
  TEST_CHECK(os_eth_get_info(h, &info).code == OS_OK);
  TEST_CHECK(info.ifname[0] == '\0');
  eth_dev->bridge.ifname[0] = '\0';

  /* 2. [ETH-P2-2] os_eth_family_reset() called in ISR is a no-op */
  TEST_CHECK(os_eth_attach_phy(eth_dev, &g_phy.base, &pinfo).code == OS_OK);
  TEST_CHECK(os_eth_get_info(h, &info).code == OS_OK);
  TEST_CHECK(strcmp(info.ifname, "eth0") == 0);
  dummy_ops = *eth_dev->bridge.ops;

  g_host_in_isr = true;
  os_eth_family_reset();
  g_host_in_isr = false;
  TEST_CHECK(os_netdev_bridge_is_registered(&eth_dev->bridge));
  TEST_CHECK(os_eth_get_info(h, &info).code == OS_OK);
  TEST_CHECK(strcmp(info.ifname, "eth0") == 0);

#ifdef _WIN32
  /* 3. [ETH-P3-2] Authentic blocking listener callback + concurrent
   * os_eth_family_reset(): set_listener attach during Pass 1b -> UNAVAILABLE.
   */
  {
    os_typed_dev_sync *sync =
      (os_typed_dev_sync *)(uintptr_t)eth_dev->sync_storage;
    b4_eth_block_listener bl;
    os_eth_listener attach_l = { .on_event = b4_eth_dummy_cb };
    poll_thread_arg parg = { eth_dev };
    HANDLE th_poll;
    HANDLE th_rst;
    os_result lres;

    memset(&bl, 0, sizeof(bl));
    bl.base.on_event = b4_eth_block_cb;
    TEST_CHECK(nxsem_init(&bl.entered_sem, 0, 0) == 0);
    TEST_CHECK(nxsem_init(&bl.release_sem, 0, 0) == 0);
    TEST_CHECK(os_netdev_bridge_host_ifup(&eth_dev->bridge) == 0);
    TEST_CHECK(os_eth_set_listener(h, &bl.base, OS_ETH_EV_LINK_UP).code ==
               OS_OK);

    g_phy.desired_status.link_up = true;
    g_phy.desired_status.full_duplex = true;
    g_phy.desired_status.speed_mbps = 100u;
    th_poll = CreateThread(NULL, 0, poll_link_thread_proc, &parg, 0, NULL);
    TEST_CHECK(th_poll != NULL);
    TEST_CHECK(nxsem_wait_uninterruptible(&bl.entered_sem) == 0);

    th_rst = CreateThread(NULL, 0, b4_eth_reset_worker, NULL, 0, NULL);
    TEST_CHECK(th_rst != NULL);
    for (;;)
      {
        bool resetting;
        irqstate_t flags = spin_lock_irqsave(&sync->session.lock);
        resetting = os_typed_session_is_resetting_locked(&sync->session);
        spin_unlock_irqrestore(&sync->session.lock, flags);
        if (resetting)
          {
            break;
          }
        SwitchToThread();
      }

    lres = os_eth_set_listener(h, &attach_l, OS_ETH_EV_LINK_UP);
    TEST_CHECK(lres.code == OS_UNAVAILABLE);

    (void)nxsem_post(&bl.release_sem);
    TEST_CHECK(WaitForSingleObject(th_poll, 5000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(th_rst, 5000u) == WAIT_OBJECT_0);
    CloseHandle(th_poll);
    CloseHandle(th_rst);
    (void)nxsem_destroy(&bl.entered_sem);
    (void)nxsem_destroy(&bl.release_sem);
    TEST_CHECK(os_eth_get_info(h, &info).code == OS_NOT_FOUND);
  }
#else
  (void)b4_eth_dummy_cb;
  TEST_CHECK(os_eth_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  os_eth_family_reset();
#endif

#ifdef _WIN32
  /* 4. [ETH-P2-1] Concurrent get_info() vs attach_phy() / family_reset() */
  {
    uint32_t iter;
    for (iter = 0u; iter < 16u; iter++)
      {
        b4_eth_info_reader_ctx rctx;
        HANDLE th;

        reset_fixture();
        eth_dev = test_eth_reg(&g_eth_dev_desc, &g_mac.base);
        TEST_CHECK(eth_dev != NULL);
        TEST_CHECK(os_eth_open_device(&g_eth_dev_desc, &h).code == OS_OK);

        memset(&rctx, 0, sizeof(rctx));
        rctx.handle = h;
        atomic_store(&rctx.stop, false);
        th = CreateThread(NULL, 0, b4_eth_info_reader_proc, &rctx, 0, NULL);
        TEST_CHECK(th != NULL);

        while (atomic_load(&rctx.ok_reads) == 0u)
          {
            SwitchToThread();
          }
        TEST_CHECK(os_eth_attach_phy(eth_dev, &g_phy.base, &pinfo).code ==
                   OS_OK);
        if ((iter & 1u) != 0u)
          {
            SwitchToThread();
          }
        os_eth_family_reset();

        atomic_store(&rctx.stop, true);
        WaitForSingleObject(th, INFINITE);
        CloseHandle(th);
        TEST_CHECK(atomic_load(&rctx.bad_ifname) == 0u);
      }
  }

  /* 5. [ETH-P3-1] Concurrent os_netdev_bridge_register() CAS: exactly 1 OK */
  {
    os_netdev_bridge br;
    uint32_t round;

    memset(&bcfg, 0, sizeof(bcfg));
    bcfg.ifname_prefix = "cas";
    memcpy(bcfg.mac, k_uid_mac, 6u);
    bcfg.tx_quota = 4u;
    bcfg.rx_quota = 4u;
    bcfg.work_queue = 0u;
    bcfg.err_domain = OS_DOMAIN_NET;

    for (round = 0u; round < 32u; round++)
      {
        b4_bridge_cas_ctx w[4];
        HANDLE th[4];
        atomic_bool go = false;
        atomic_uint ready = 0u;
        uint32_t ok_cnt = 0u;
        uint32_t busy_cnt = 0u;
        uint32_t t;

        memset(&br, 0, sizeof(br));
        for (t = 0u; t < 4u; t++)
          {
            memset(&w[t], 0, sizeof(w[t]));
            w[t].bridge = &br;
            w[t].ops = &dummy_ops;
            w[t].cfg = &bcfg;
            w[t].go = &go;
            w[t].ready = &ready;
            th[t] = CreateThread(NULL, 0, b4_bridge_cas_worker, &w[t], 0, NULL);
            TEST_CHECK(th[t] != NULL);
          }
        while (atomic_load(&ready) < 4u)
          {
            SwitchToThread();
          }
        atomic_store(&go, true);
        for (t = 0u; t < 4u; t++)
          {
            WaitForSingleObject(th[t], INFINITE);
            CloseHandle(th[t]);
            if (w[t].res.code == OS_OK)
              {
                ok_cnt++;
              }
            else if (w[t].res.code == OS_BUSY)
              {
                busy_cnt++;
              }
          }
        TEST_CHECK(ok_cnt == 1u && busy_cnt == 3u);
        TEST_CHECK(os_netdev_bridge_is_registered(&br));
        TEST_CHECK(br.reg_state == (uint8_t)OS_NETDEV_BRIDGE_REGISTERED);
        os_netdev_bridge_unregister(&br);
        TEST_CHECK(!os_netdev_bridge_is_registered(&br));
        TEST_CHECK(br.reg_state == (uint8_t)OS_NETDEV_BRIDGE_IDLE);
      }
  }

  /* 6. [ETH-R2-P2-1] Dual-thread concurrent test_eth_reg() race:
   * round 0 cold-zeroed; rounds 1..15 post-reset WITHOUT memset (reuses
   * session.lock via priv->lock_ready and preserves bridge storage).
   */
  {
    uint32_t round;

    reset_fixture();
    for (round = 0u; round < 16u; round++)
      {
        r2_eth_reg_race_ctx rw[2];
        HANDLE th[2];
        atomic_uint ready = 0u;
        atomic_bool go = false;
        uint32_t win_cnt = 0u;
        uint32_t t;

        for (t = 0u; t < 2u; t++)
          {
            memset(&rw[t], 0, sizeof(rw[t]));
            rw[t].desc = &g_eth_dev_desc;
            rw[t].hw = &g_mac.base;
            rw[t].ready = &ready;
            rw[t].go = &go;
            th[t] = CreateThread(NULL, 0, r2_eth_reg_race_worker, &rw[t],
                                 0, NULL);
            TEST_CHECK(th[t] != NULL);
          }
        while (atomic_load(&ready) < 2u)
          {
            SwitchToThread();
          }
        atomic_store(&go, true);
        for (t = 0u; t < 2u; t++)
          {
            TEST_CHECK(WaitForSingleObject(th[t], 5000u) == WAIT_OBJECT_0);
            CloseHandle(th[t]);
            if (rw[t].out != NULL)
              {
                TEST_CHECK(rw[t].out == &g_eth_storage);
                win_cnt++;
              }
          }
        TEST_CHECK(win_cnt == 1u);
        TEST_CHECK(os_eth_attach_phy(&g_eth_storage, &g_phy.base, &pinfo).code ==
                   OS_OK);
        TEST_CHECK(os_eth_open_device(&g_eth_dev_desc, &h).code == OS_OK);
        TEST_CHECK(os_eth_get_info(h, &info).code == OS_OK);
        TEST_CHECK(strcmp(info.ifname, "eth0") == 0);
        TEST_CHECK(os_eth_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
        /* Deliberately omit reset_fixture()/memset(&g_eth_storage, ...) */
        os_eth_family_reset();
      }
  }

  /* 7. [ETH-R2-P3-1] Concurrent bridge register vs is_registered()->unregister:
   * reg_state=REGISTERED publishes strictly BEFORE registered=true under lock,
   * so once is_registered() returns true unregister() MUST succeed (never stuck
   * REGISTERED).
   */
  {
    os_netdev_bridge br;
    uint32_t round;

    memset(&br, 0, sizeof(br));
    for (round = 0u; round < 64u; round++)
      {
        b4_bridge_cas_ctx reg_ctx;
        r2_bridge_unreg_ctx unreg_ctx;
        atomic_uint ready = 0u;
        atomic_bool go = false;
        HANDLE th_reg;
        HANDLE th_unreg;

        memset(&reg_ctx, 0, sizeof(reg_ctx));
        reg_ctx.bridge = &br;
        reg_ctx.ops = &dummy_ops;
        reg_ctx.cfg = &bcfg;
        reg_ctx.ready = &ready;
        reg_ctx.go = &go;

        memset(&unreg_ctx, 0, sizeof(unreg_ctx));
        unreg_ctx.bridge = &br;
        unreg_ctx.ready = &ready;
        unreg_ctx.go = &go;

        th_reg = CreateThread(NULL, 0, b4_bridge_cas_worker, &reg_ctx, 0, NULL);
        th_unreg = CreateThread(NULL, 0, r2_bridge_unreg_worker, &unreg_ctx,
                                0, NULL);
        TEST_CHECK(th_reg != NULL && th_unreg != NULL);
        while (atomic_load(&ready) < 2u)
          {
            SwitchToThread();
          }
        atomic_store(&go, true);
        TEST_CHECK(WaitForSingleObject(th_reg, 5000u) == WAIT_OBJECT_0);
        TEST_CHECK(WaitForSingleObject(th_unreg, 5000u) == WAIT_OBJECT_0);
        CloseHandle(th_reg);
        CloseHandle(th_unreg);

        TEST_CHECK(reg_ctx.res.code == OS_OK);
        TEST_CHECK(!os_netdev_bridge_is_registered(&br));
        TEST_CHECK(br.reg_state == (uint8_t)OS_NETDEV_BRIDGE_IDLE);
      }
  }
#else
  (void)dummy_ops;
  (void)bcfg;
#endif

  os_eth_family_reset();
  return 0;
}

static uint32_t g_v3_eth_ifdown_calls;

static void v3_eth_ifdown_cb(os_eth_backend *hw)
{
  (void)hw;
  g_v3_eth_ifdown_calls++;
}

static int test_v3_eth_rt11_reset_ifdown_once(void)
{
  os_eth_backend_ops ops = g_mock_mac_ops;
  os_eth_dev *eth_dev;
  os_phy_info pinfo;

  os_eth_family_reset();
  reset_fixture();
  g_v3_eth_ifdown_calls = 0u;
  ops.ifdown = v3_eth_ifdown_cb;
  ops.shutdown = NULL;
  g_mac.base.ops = &ops;
  memcpy(g_mac.mac, k_uid_mac, 6u);
  memset(&pinfo, 0, sizeof(pinfo));
  pinfo.phy_addr = 1u;
  pinfo.poll_interval_ms = 500u;

  eth_dev = test_eth_reg(&g_eth_dev_desc, &g_mac.base);
  TEST_CHECK(eth_dev != NULL);
  TEST_CHECK(g_mac.base.owner == eth_dev);
  TEST_CHECK(os_eth_attach_phy(eth_dev, &g_phy.base, &pinfo).code == OS_OK);
  TEST_CHECK(os_netdev_bridge_host_ifup(&eth_dev->bridge) == 0);
  TEST_CHECK(g_v3_eth_ifdown_calls == 0u);

  /* Reset while ifup == true with shutdown == NULL calls hw->ops->ifdown once */
  os_eth_family_reset();
  TEST_CHECK(g_v3_eth_ifdown_calls == 1u);
  TEST_CHECK(g_mac.base.owner == NULL);
  return 0;
}

static int test_gb1_eth_ifup_requires_phy_attached(void)
{
  os_eth_dev *eth_dev;
  os_phy_info pinfo;
  os_result r;

  os_eth_family_reset();
  reset_fixture();

  eth_dev = test_eth_reg(&g_eth_dev_desc, &g_mac.base);
  TEST_CHECK(eth_dev != NULL);
  g_mac.eth_dev = eth_dev;
  g_phy.parent_eth = eth_dev;

  memset(&pinfo, 0, sizeof(pinfo));
  pinfo.phy_addr = 1u;
  pinfo.phy_id = 0x00000128u;
  pinfo.poll_interval_ms = 500u;
  TEST_CHECK(os_eth_attach_phy(eth_dev, &g_phy.base, &pinfo).code == OS_OK);
  TEST_CHECK(eth_dev->bridge.ops != NULL && eth_dev->bridge.ops->ifup != NULL);

  /* Simulate the window between os_netdev_bridge_register() and phy_attached = true */
  eth_dev->phy_attached = false;
  g_mac.ifup_count = 0u;
  r = eth_dev->bridge.ops->ifup(&eth_dev->bridge);
  TEST_CHECK(r.code == OS_BUSY);
  TEST_CHECK(g_mac.ifup_count == 0u);
  TEST_CHECK(!eth_dev->ifup);
  TEST_CHECK(os_host_lpwork_pending_count(eth_dev) == 0u);

  /* Once phy_attached is published, ifup succeeds and schedules LPWORK */
  eth_dev->phy_attached = true;
  TEST_CHECK(os_netdev_bridge_host_ifup(&eth_dev->bridge) == 0);
  TEST_CHECK(g_mac.ifup_count == 1u);
  TEST_CHECK(eth_dev->ifup);
  TEST_CHECK(os_host_lpwork_pending_count(eth_dev) == 1u);
  g_phy.desired_status.link_up = true;
  g_phy.desired_status.speed_mbps = 100u;
  g_phy.desired_status.full_duplex = true;
  TEST_CHECK(os_host_lpwork_pump_once(eth_dev));
  TEST_CHECK(eth_dev->link_up);

  os_eth_family_reset();
  TEST_CHECK(os_host_lpwork_pending_count(eth_dev) == 0u);
  return 0;
}

static int test_f7_eth_shutdown_quarantine(void)
{
  os_eth_dev *eth_dev;
  os_phy_info pinfo;
  os_eth_dev alt_storage;
  os_device_desc alt_desc;

  memset(&pinfo, 0, sizeof(pinfo));
  pinfo.phy_addr = 1u;
  pinfo.phy_id = 0x00000128u;
  pinfo.poll_interval_ms = 500u;

  /* 1. MAC shutdown() fails -> hw->owner stays latched and re-reg returns OS_BUSY */
  reset_fixture();
  eth_dev = test_eth_reg(&g_eth_dev_desc, &g_mac.base);
  TEST_CHECK(eth_dev != NULL);
  g_mac.eth_dev = eth_dev;
  g_phy.parent_eth = eth_dev;
  TEST_CHECK(os_eth_attach_phy(eth_dev, &g_phy.base, &pinfo).code == OS_OK);

  g_mac.fail_next_shutdown = true;
  os_eth_family_reset();
  TEST_CHECK(g_mac.base.owner == &g_eth_storage);
  TEST_CHECK(os_eth_register_device(&g_eth_dev_desc, &g_mac.base).code == OS_BUSY);

  memset(&alt_storage, 0, sizeof(alt_storage));
  alt_desc = g_eth_dev_desc;
  alt_desc.runtime = (uint8_t *)&alt_storage;
  TEST_CHECK(os_eth_register_device(&alt_desc, &g_mac.base).code == OS_BUSY);

  /* 2. [D1-F-01] PHY shutdown() fails -> must skip hw->ops->shutdown(),
   *    latch hw_quarantined, reject re-register with OS_BUSY & re-open,
   *    and retain hw->owner.
   */
  {
    static mock_eth_mac s_alt_mac;
    os_eth h = OS_ETH_INVALID;

    reset_fixture();
    eth_dev = test_eth_reg(&g_eth_dev_desc, &g_mac.base);
    TEST_CHECK(eth_dev != NULL);
    g_mac.eth_dev = eth_dev;
    g_phy.parent_eth = eth_dev;
    TEST_CHECK(os_eth_attach_phy(eth_dev, &g_phy.base, &pinfo).code == OS_OK);
    TEST_CHECK(os_netdev_bridge_host_ifup(&eth_dev->bridge) == 0);

    g_phy.fail_next_shutdown = true;
    os_eth_family_reset();

    TEST_CHECK(g_phy.shutdown_order == 1u);
    TEST_CHECK(g_mac.shutdown_order == 0u);
    TEST_CHECK(os_typed_sync_is_quarantined(
      (const os_typed_dev_sync *)(const void *)g_eth_storage.sync_storage));
    TEST_CHECK(g_mac.base.owner == &g_eth_storage);
    TEST_CHECK(os_eth_register_device(&g_eth_dev_desc, &g_mac.base).code ==
               OS_BUSY);

    /* Fresh runtime slot reusing the quarantined MAC backend -> OS_BUSY */
    memset(&alt_storage, 0, sizeof(alt_storage));
    alt_desc = g_eth_dev_desc;
    alt_desc.runtime = (uint8_t *)&alt_storage;
    TEST_CHECK(os_eth_register_device(&alt_desc, &g_mac.base).code == OS_BUSY);

    /* Fresh MAC backend on the quarantined runtime slot -> OS_BUSY */
    memset(&s_alt_mac, 0, sizeof(s_alt_mac));
    s_alt_mac.base.ops = &g_mock_mac_ops;
    memcpy(s_alt_mac.mac, k_uid_mac, 6u);
    TEST_CHECK(os_eth_register_device(&g_eth_dev_desc, &s_alt_mac.base).code ==
               OS_BUSY);

    /* Re-open on reset/quarantined slot is rejected */
    TEST_CHECK(os_eth_open_device(&g_eth_dev_desc, &h).code == OS_UNAVAILABLE);
    TEST_CHECK(h.v == 0u);
  }

  reset_fixture();
  return 0;
}

int main(void)
{
  if (test_eth_full_lifecycle() != 0)
    {
      return 1;
    }
  if (test_eth_open_close_and_listener_drain() != 0)
    {
      return 1;
    }
  if (test_eth_gate6_negatives() != 0)
    {
      return 1;
    }
  if (test_eth_boot_integration() != 0)
    {
      return 1;
    }
  if (test_w5_eth_ifdown_mdio_lock_serialization() != 0)
    {
      return 1;
    }
  if (test_w5_eth_bridge_dup_register_prefix_and_tls_fault() != 0)
    {
      return 1;
    }
  if (test_b4_eth_ifname_race_isr_reset_and_bridge_cas() != 0)
    {
      return 1;
    }
  if (test_v3_eth_rt11_reset_ifdown_once() != 0)
    {
      return 1;
    }
  if (test_gb1_eth_ifup_requires_phy_attached() != 0)
    {
      return 1;
    }
  if (test_f7_eth_shutdown_quarantine() != 0)
    {
      return 1;
    }

  printf("test_eth_family: ALL PASSED\n");
  return 0;
}
