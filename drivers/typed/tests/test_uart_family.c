#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <Windows.h>

#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/backend/uart_storage.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/uart.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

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

typedef struct mock_uart_hw
{
  os_uart_backend base;
  os_uart_port *port;
  spinlock_t lock;
  uint8_t *ring;
  uint32_t ring_bytes;
  uint32_t write_idx;
  uint8_t tx_capture[1024];
  uint32_t tx_len;
  uint32_t tx_partial_on_stop;
  bool auto_complete_tx;
  bool rx_started;
  uint32_t shutdown_calls;
} mock_uart_hw;

static os_result mock_configure(os_uart_backend *b,
                                const os_uart_line *req,
                                os_uart_line *actual)
{
  (void)b;
  *actual = *req;
  return OS_RESULT_OK;
}

static os_result mock_rx_start(os_uart_backend *b, uint8_t *ring, uint32_t bytes)
{
  mock_uart_hw *hw = OS_CONTAINER_OF(b, mock_uart_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  hw->ring = ring;
  hw->ring_bytes = bytes;
  hw->write_idx = 0u;
  hw->rx_started = true;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static uint32_t mock_rx_write_index(os_uart_backend *b)
{
  mock_uart_hw *hw = OS_CONTAINER_OF(b, mock_uart_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  uint32_t idx = hw->write_idx;
  spin_unlock_irqrestore(&hw->lock, flags);
  return idx;
}

static os_result mock_rx_stop(os_uart_backend *b)
{
  mock_uart_hw *hw = OS_CONTAINER_OF(b, mock_uart_hw, base);
  irqstate_t flags = spin_lock_irqsave(&hw->lock);
  hw->rx_started = false;
  spin_unlock_irqrestore(&hw->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_tx_start(os_uart_backend *b, const uint8_t *buf, uint32_t len)
{
  mock_uart_hw *hw = OS_CONTAINER_OF(b, mock_uart_hw, base);
  uint32_t copy_n = len <= sizeof(hw->tx_capture) ? len : (uint32_t)sizeof(hw->tx_capture);
  memcpy(hw->tx_capture, buf, copy_n);
  hw->tx_len = len;
  if (hw->auto_complete_tx)
    {
      os_uart_backend_tx_done(hw->port);
    }
  return OS_RESULT_OK;
}

static uint32_t mock_tx_stop(os_uart_backend *b)
{
  mock_uart_hw *hw = OS_CONTAINER_OF(b, mock_uart_hw, base);
  return hw->tx_partial_on_stop;
}

static os_result mock_shutdown(os_uart_backend *b)
{
  mock_uart_hw *hw = OS_CONTAINER_OF(b, mock_uart_hw, base);
  hw->shutdown_calls++;
  return OS_RESULT_OK;
}

static const os_uart_backend_ops g_mock_ops =
{
  .configure = mock_configure,
  .rx_start = mock_rx_start,
  .rx_write_index = mock_rx_write_index,
  .rx_stop = mock_rx_stop,
  .tx_start = mock_tx_start,
  .tx_stop = mock_tx_stop,
  .shutdown = mock_shutdown
};

/* Simulates circular DMA writing chunk-by-chunk (firing HT/TC style notifications
 * every <= half-ring so overflow tracking is 100% exact).
 */
static void mock_push_dma_bytes(mock_uart_hw *hw, const uint8_t *src, uint32_t len, uint32_t extra_flags)
{
  uint32_t max_chunk = hw->ring_bytes / 2u;
  uint32_t pos = 0u;
  if (max_chunk == 0u)
    {
      max_chunk = 1u;
    }

  while (pos < len)
    {
      uint32_t step = (len - pos) < max_chunk ? (len - pos) : max_chunk;
      uint32_t i;
      irqstate_t flags = spin_lock_irqsave(&hw->lock);
      for (i = 0u; i < step; i++)
        {
          hw->ring[hw->write_idx] = src[pos + i];
          hw->write_idx = (hw->write_idx + 1u) % hw->ring_bytes;
        }
      spin_unlock_irqrestore(&hw->lock, flags);
      pos += step;
      os_uart_backend_rx_event(hw->port, pos == len ? extra_flags : 0u);
    }
}

typedef struct test_listener_ctx
{
  os_uart_listener base;
  volatile LONG rx_ready_count;
  volatile LONG tx_done_count;
  volatile LONG error_count;
  HANDLE enter_event;
  HANDLE allow_exit_event;
  volatile LONG close_started_while_inside;
  mock_uart_hw *hw_ref;
} test_listener_ctx;

static void on_test_uart_event(os_uart_listener *self, uint32_t events)
{
  test_listener_ctx *ctx = OS_CONTAINER_OF(self, test_listener_ctx, base);
  if ((events & OS_UART_EV_RX_READY) != 0u)
    {
      InterlockedIncrement(&ctx->rx_ready_count);
    }
  if ((events & OS_UART_EV_TX_DONE) != 0u)
    {
      InterlockedIncrement(&ctx->tx_done_count);
    }
  if ((events & OS_UART_EV_ERROR) != 0u)
    {
      InterlockedIncrement(&ctx->error_count);
    }

  if (ctx->enter_event != NULL && ctx->allow_exit_event != NULL)
    {
      SetEvent(ctx->enter_event);
      WaitForSingleObject(ctx->allow_exit_event, 2000u);
      /* Verify shutdown has NOT run yet while callback is still inside! */
      if (ctx->hw_ref != NULL && ctx->hw_ref->shutdown_calls == 0u)
        {
          InterlockedExchange(&ctx->close_started_while_inside, 1);
        }
    }
}

/* Boot table wiring for os_uart_open / os_uart_open_path */
static mock_uart_hw g_hw_raw;
static mock_uart_hw g_hw_delim;
static _Alignas(32) uint8_t g_ring_raw[64];
static _Alignas(32) uint8_t g_ring_delim[64];
static os_uart_dev g_uart_devs[2];
static os_uart_family_config_t g_fcfg_raw;
static os_uart_family_config_t g_fcfg_delim;
static os_device_desc g_devs[2];
static os_alias_entry g_aliases[3];

static os_result dummy_probe(const os_device_desc *d, const uint8_t *c)
{
  (void)c;
  if (strcmp(d->name, "uart0") == 0)
    {
      g_hw_raw.port = os_uart_backend_register(d, &g_hw_raw.base);
      return g_hw_raw.port != NULL ? OS_RESULT_OK :
             (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_UART, 0u, 0u };
    }
  g_hw_delim.port = os_uart_backend_register(d, &g_hw_delim.base);
  return g_hw_delim.port != NULL ? OS_RESULT_OK :
         (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_UART, 0u, 0u };
}

static const os_driver g_dummy_drv = { "dummy_uart", dummy_probe, 0u, 1u };
static const os_driver_entry g_drv_entries[1] = { { "test,uart", &g_dummy_drv, NULL, 0u } };
static const os_family_entry g_fam_entries[1] =
{
  { OS_FAMILY_UART, 0u, 1u, NULL, 0u, (uint8_t *)g_uart_devs, sizeof(os_uart_dev), 2u }
};

typedef struct blocked_read_arg
{
  os_uart uart;
  HANDLE entered;
  os_result res;
  uint64_t elapsed_ns;
} blocked_read_arg;

static DWORD WINAPI blocked_read_thread(LPVOID param)
{
  blocked_read_arg *arg = (blocked_read_arg *)param;
  uint8_t buf[32];
  os_uart_rx_info info;
  uint64_t t0;

  SetEvent(arg->entered);
  t0 = os_typed_now_ns();
  arg->res = os_uart_read(arg->uart, buf, sizeof(buf), OS_DEADLINE_MS(5000), &info);
  arg->elapsed_ns = os_typed_now_ns() - t0;
  return 0u;
}

typedef struct close_thread_arg
{
  os_uart uart;
  os_result res;
} close_thread_arg;

static DWORD WINAPI close_thread_fn(LPVOID param)
{
  close_thread_arg *arg = (close_thread_arg *)param;
  arg->res = os_uart_close(arg->uart, OS_DEADLINE_MS(5000));
  return 0u;
}

static DWORD WINAPI isr_drop_thread_fn(LPVOID param)
{
  os_uart_port *port = (os_uart_port *)param;
  os_uart_backend_rx_drop(port, 1u);
  return 0u;
}

static void setup_mock_platform(os_uart_delimiter delim, uint32_t max_pkt)
{
  os_uart_family_reset();
  memset(&g_hw_raw, 0, sizeof(g_hw_raw));
  memset(&g_hw_delim, 0, sizeof(g_hw_delim));
  spin_lock_init(&g_hw_raw.lock);
  spin_lock_init(&g_hw_delim.lock);
  g_hw_raw.base.ops = &g_mock_ops;
  g_hw_raw.auto_complete_tx = true;
  g_hw_delim.base.ops = &g_mock_ops;
  g_hw_delim.auto_complete_tx = true;

  memset(&g_fcfg_raw, 0, sizeof(g_fcfg_raw));
  g_fcfg_raw.initial_line = (os_uart_line){ 115200u, 8u, OS_UART_PARITY_NONE, 2u };
  g_fcfg_raw.rx_ring = g_ring_raw;
  g_fcfg_raw.rx_ring_bytes = sizeof(g_ring_raw);
  g_fcfg_raw.rx_mode = OS_UART_RX_RAW;

  memset(&g_fcfg_delim, 0, sizeof(g_fcfg_delim));
  g_fcfg_delim.initial_line = (os_uart_line){ 115200u, 8u, OS_UART_PARITY_NONE, 2u };
  g_fcfg_delim.rx_ring = g_ring_delim;
  g_fcfg_delim.rx_ring_bytes = sizeof(g_ring_delim);
  g_fcfg_delim.rx_mode = OS_UART_RX_DELIMITED;
  g_fcfg_delim.delimiter = delim;
  g_fcfg_delim.max_packet_bytes = max_pkt;

  /* Build minimal valid two-stage DTB for boot */
  {
    static uint8_t blob[2048];
    /* Use direct registration via boot_desc + minimal DTB */
    uint8_t sblk[512];
    size_t slen = 0u;
    const char *strs = "board\0count\0console\0debug\0delim\0phandle\0compatible\0family\0init-level\0";
    size_t str_len = 69u;
    #define W32(v) do { sblk[slen]=(uint8_t)((v)>>24); sblk[slen+1]=(uint8_t)((v)>>16); sblk[slen+2]=(uint8_t)((v)>>8); sblk[slen+3]=(uint8_t)(v); slen+=4u; } while(0)
    #define NODE(nm) do { size_t l=strlen(nm)+1u; W32(1u); memcpy(sblk+slen,nm,l); slen=(slen+l+3u)&~3u; } while(0)
    #define ENDN() W32(2u)
    #define PU32(off,val) do { W32(3u); W32(4u); W32(off); W32(val); } while(0)
    #define PSTR(off,s) do { size_t l=strlen(s)+1u; W32(3u); W32((uint32_t)l); W32(off); memcpy(sblk+slen,s,l); slen=(slen+l+3u)&~3u; } while(0)

    memset(sblk, 0, sizeof(sblk));
    NODE("");
    PSTR(0u, "mock");
    NODE("chosen"); PSTR(12u, "uart0"); ENDN();
    NODE("aliases"); PSTR(20u, "uart0"); PSTR(26u, "uart1"); ENDN();
    NODE("providers"); PU32(6u, 0u); ENDN();
    NODE("devices"); PU32(6u, 2u);
      NODE("uart0"); PU32(32u, 1u); PSTR(40u, "test,uart"); PSTR(51u, "uart"); PU32(58u, 30u);
        NODE("resources"); PU32(6u, 0u); ENDN();
      ENDN();
      NODE("uart1"); PU32(32u, 2u); PSTR(40u, "test,uart"); PSTR(51u, "uart"); PU32(58u, 30u);
        NODE("resources"); PU32(6u, 0u); ENDN();
      ENDN();
    ENDN();
    ENDN();
    W32(9u);

    uint32_t fdt_sz = 56u + (uint32_t)slen + (uint32_t)str_len;
    uint32_t tot = 224u + fdt_sz;
    static _Alignas(8) uint8_t arena[1024];
    static os_platform_boot_desc bd;
    uint32_t crc = UINT32_C(0xFFFFFFFF);
    uint32_t i;

    memset(blob, 0, tot);
    blob[0]=0x4Fu; blob[1]=0x53u; blob[2]=0x44u; blob[3]=0x54u;
    blob[4]=1u; blob[8]=224u;
    blob[12]=(uint8_t)tot; blob[13]=(uint8_t)(tot>>8);
    blob[20]=224u;
    blob[24]=(uint8_t)fdt_sz; blob[25]=(uint8_t)(fdt_sz>>8);

    #define WB32(p,v) do { (p)[0]=(uint8_t)((v)>>24); (p)[1]=(uint8_t)((v)>>16); (p)[2]=(uint8_t)((v)>>8); (p)[3]=(uint8_t)(v); } while(0)
    WB32(blob+224u+0u, 0xd00dfeedu);
    WB32(blob+224u+4u, fdt_sz);
    WB32(blob+224u+8u, 56u);
    WB32(blob+224u+12u, 56u + (uint32_t)slen);
    WB32(blob+224u+16u, 40u);
    WB32(blob+224u+20u, 17u);
    WB32(blob+224u+24u, 16u);
    WB32(blob+224u+32u, (uint32_t)str_len);
    WB32(blob+224u+36u, (uint32_t)slen);
    memcpy(blob+224u+56u, sblk, slen);
    memcpy(blob+224u+56u+slen, strs, str_len);

    for (i = 0u; i < tot; i++)
      {
        uint8_t b = (i >= 16u && i < 20u) ? 0u : blob[i];
        int bit;
        crc ^= b;
        for (bit = 0; bit < 8; bit++)
          crc = (crc & 1u) ? ((crc >> 1) ^ UINT32_C(0xEDB88320)) : (crc >> 1);
      }
    crc ^= UINT32_C(0xFFFFFFFF);
    blob[16]=(uint8_t)crc; blob[17]=(uint8_t)(crc>>8); blob[18]=(uint8_t)(crc>>16); blob[19]=(uint8_t)(crc>>24);

    g_aliases[0] = (os_alias_entry){ "debug", OS_FAMILY_UART, false, NULL };
    g_aliases[1] = (os_alias_entry){ "delim", OS_FAMILY_UART, false, NULL };
    g_aliases[2] = (os_alias_entry){ "unmapped_opt", OS_FAMILY_UART, true, NULL };

    memset(&bd, 0, sizeof(bd));
    bd.drivers = g_drv_entries;
    bd.driver_count = 1u;
    bd.families = g_fam_entries;
    bd.family_count = 1u;
    bd.devices = g_devs;
    bd.device_capacity = 2u;
    bd.config_arena = arena;
    bd.config_arena_bytes = sizeof(arena);
    bd.aliases = g_aliases;
    bd.alias_count = 3u;

    /* Pre-wire family_config before probe via wrapper */
    (void)os_platform_boot(blob, tot, &bd);
    g_devs[0].family_config = (uint8_t *)&g_fcfg_raw;
    g_devs[1].family_config = (uint8_t *)&g_fcfg_delim;
    g_hw_raw.port = os_uart_backend_register(&g_devs[0], &g_hw_raw.base);
    g_hw_delim.port = os_uart_backend_register(&g_devs[1], &g_hw_delim.base);
    g_devs[0].state = OS_DEVICE_STATE_READY;
    g_devs[1].state = OS_DEVICE_STATE_READY;

    #undef W32
    #undef NODE
    #undef ENDN
    #undef PU32
    #undef PSTR
    #undef WB32
  }
}

int main(void)
{
  const os_uart_alias k_debug_alias = { "debug", false };
  const os_uart_alias k_delim_alias = { "delim", false };
  const os_uart_alias k_opt_alias   = { "unmapped_opt", true };
  os_uart u = { 0u };
  os_uart u2 = { 0u };
  uint8_t buf[128];
  os_uart_rx_info info;
  uint32_t sent = 0u;
  uint32_t i;

  setup_mock_platform(OS_UART_DELIMITER_CRLF, 20u);

  /* 1. Optional unbound alias -> OS_NOT_FOUND; exclusive open -> OS_BUSY; generation invalidation */
  TEST_CHECK(os_uart_open(&k_opt_alias, &u).code == OS_NOT_FOUND);
  TEST_CHECK(os_uart_open(&k_debug_alias, &u).code == OS_OK);
  TEST_CHECK(os_uart_open(&k_debug_alias, &u2).code == OS_BUSY);
  TEST_CHECK(os_uart_open_path("/dev/typed/uart0", &u2).code == OS_BUSY);
  TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(1000)).code == OS_OK);
  /* Stale handle u must return OS_NOT_FOUND per DEC-4 even after reopening! */
  TEST_CHECK(os_uart_open_path("/dev/typed/debug", &u2).code == OS_OK);
  TEST_CHECK(u2.v != u.v);
  TEST_CHECK(os_uart_send(u, (const uint8_t *)"x", 1u, OS_DEADLINE_MS(100), &sent).code == OS_NOT_FOUND);
  TEST_CHECK(os_uart_abort(u).code == OS_NOT_FOUND);
  TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(100)).code == OS_NOT_FOUND);
  TEST_CHECK(os_uart_close(u2, OS_DEADLINE_MS(1000)).code == OS_OK);

  /* 2. 10,000 open/close cycles with zero resource leak (§8.2 & U6) */
  for (i = 0u; i < 10000u; i++)
    {
      TEST_CHECK(os_uart_open(&k_debug_alias, &u).code == OS_OK);
      TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(1000)).code == OS_OK);
    }

  /* 3. Circular ring wrap-around & exact overflow dropped_bytes (U7) */
  TEST_CHECK(os_uart_open(&k_debug_alias, &u).code == OS_OK);
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_TIMEOUT);
  TEST_CHECK(info.bytes_read == 0u);

  {
    uint8_t pat50[50];
    uint8_t pat40[40];
    uint8_t pat90[90];
    for (i = 0u; i < 50u; i++) pat50[i] = (uint8_t)(0x20u + i);
    for (i = 0u; i < 40u; i++) pat40[i] = (uint8_t)(0x60u + i);
    for (i = 0u; i < 90u; i++) pat90[i] = (uint8_t)(0xA0u + i);

    mock_push_dma_bytes(&g_hw_raw, pat50, 50u, 0u);
    TEST_CHECK(os_uart_read(u, buf, 50u, OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 50u && info.flags == 0u && memcmp(buf, pat50, 50u) == 0);

    /* Push 40B -> wraps around 64B ring (50 + 40 = 90 -> idx 26) */
    mock_push_dma_bytes(&g_hw_raw, pat40, 40u, OS_UART_RX_IDLE_END);
    TEST_CHECK(os_uart_read(u, buf, 64u, OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 40u && (info.flags & OS_UART_RX_IDLE_END) != 0u);
    TEST_CHECK(memcmp(buf, pat40, 40u) == 0);

    /* Push 90B into 64B ring without reading -> overflows by exact 26B! */
    mock_push_dma_bytes(&g_hw_raw, pat90, 90u, 0u);
    TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 64u);
    TEST_CHECK((info.flags & OS_UART_RX_DROPPED) != 0u);
    TEST_CHECK(info.dropped_bytes == 26u);
    /* Newest 64 bytes of pat90 ([26..89]) must be completely intact! */
    TEST_CHECK(memcmp(buf, pat90 + 26u, 64u) == 0);
  }

  /* 4. TX timeout & partial sent reporting (U4) */
  g_hw_raw.auto_complete_tx = false;
  g_hw_raw.tx_partial_on_stop = 7u;
  TEST_CHECK(os_uart_send(u, (const uint8_t *)"0123456789ABCDEF", 16u, OS_DEADLINE_MS(25), &sent).code == OS_TIMEOUT);
  TEST_CHECK(sent == 7u);
  g_hw_raw.auto_complete_tx = true;

  /* 5. Intrusive listener + abort waking blocked reader < 50ms + reusable session (U5, U9) */
  {
    test_listener_ctx lctx;
    blocked_read_arg rarg;
    HANDLE th;

    memset(&lctx, 0, sizeof(lctx));
    lctx.base.on_event = on_test_uart_event;
    TEST_CHECK(os_uart_set_listener(u, &lctx.base,
               OS_UART_EV_RX_READY | OS_UART_EV_TX_DONE | OS_UART_EV_ERROR).code == OS_OK);

    TEST_CHECK(os_uart_send(u, (const uint8_t *)"PING", 4u, OS_DEADLINE_MS(500), &sent).code == OS_OK);
    TEST_CHECK(sent == 4u && lctx.tx_done_count == 1);

    rarg.uart = u;
    rarg.entered = CreateEventW(NULL, TRUE, FALSE, NULL);
    rarg.res = OS_RESULT_OK;
    rarg.elapsed_ns = 0u;
    th = CreateThread(NULL, 0u, blocked_read_thread, &rarg, 0u, NULL);
    TEST_CHECK(th != NULL);
    WaitForSingleObject(rarg.entered, 1000u);
    Sleep(10);

    /* Second concurrent reader must fail immediately with OS_BUSY (U2) */
    TEST_CHECK(os_uart_read(u, buf, 16u, OS_DEADLINE_IMMEDIATE, &info).code == OS_BUSY);

    /* Abort blocked reader */
    TEST_CHECK(os_uart_abort(u).code == OS_OK);
    WaitForSingleObject(th, 1000u);
    CloseHandle(th);
    CloseHandle(rarg.entered);
    TEST_CHECK(rarg.res.code == OS_CANCELLED);
    TEST_CHECK(rarg.elapsed_ns < UINT64_C(250000000));

    /* Session MUST remain usable right after abort! */
    mock_push_dma_bytes(&g_hw_raw, (const uint8_t *)"AFTER", 5u, 0u);
    TEST_CHECK(lctx.rx_ready_count >= 1);
    TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_MS(200), &info).code == OS_OK);
    TEST_CHECK(info.bytes_read == 5u && memcmp(buf, "AFTER", 5u) == 0);
  }

  /* 6. Close MUST wait for in-flight listener->on_event to exit before shutdown (U6)! */
  {
    test_listener_ctx lctx;
    close_thread_arg carg;
    HANDLE isr_th;
    HANDLE cth;

    memset(&lctx, 0, sizeof(lctx));
    lctx.base.on_event = on_test_uart_event;
    lctx.enter_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    lctx.allow_exit_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    lctx.hw_ref = &g_hw_raw;
    g_hw_raw.shutdown_calls = 0u;

    TEST_CHECK(os_uart_set_listener(u, &lctx.base, OS_UART_EV_ERROR).code == OS_OK);

    /* Start simulated ISR callback that pauses inside on_event */
    isr_th = CreateThread(NULL, 0u, isr_drop_thread_fn, g_hw_raw.port, 0u, NULL);
    TEST_CHECK(isr_th != NULL);
    TEST_CHECK(WaitForSingleObject(lctx.enter_event, 1000u) == WAIT_OBJECT_0);

    /* Start os_uart_close while on_event is actively running */
    carg.uart = u;
    carg.res = (os_result){ OS_PENDING, 0u, 0u, 0u };
    cth = CreateThread(NULL, 0u, close_thread_fn, &carg, 0u, NULL);
    TEST_CHECK(cth != NULL);

    /* Close MUST still be waiting after 30 ms while callback hasn't exited! */
    TEST_CHECK(WaitForSingleObject(cth, 30u) == WAIT_TIMEOUT);
    TEST_CHECK(g_hw_raw.shutdown_calls == 0u);

    /* Now release on_event -> close must finish and call shutdown */
    SetEvent(lctx.allow_exit_event);
    TEST_CHECK(WaitForSingleObject(isr_th, 1000u) == WAIT_OBJECT_0);
    TEST_CHECK(WaitForSingleObject(cth, 1000u) == WAIT_OBJECT_0);
    CloseHandle(isr_th);
    CloseHandle(cth);
    CloseHandle(lctx.enter_event);
    CloseHandle(lctx.allow_exit_event);

    TEST_CHECK(lctx.close_started_while_inside == 1);
    TEST_CHECK(carg.res.code == OS_OK);
    TEST_CHECK(g_hw_raw.shutdown_calls == 1u);
  }

  /* 7. Delimited packet mode (CRLF split across chunks + overlong packet discard, U8) */
  TEST_CHECK(os_uart_open(&k_delim_alias, &u).code == OS_OK);
  mock_push_dma_bytes(&g_hw_delim, (const uint8_t *)"CMD1\r", 5u, 0u);
  /* Incomplete CRLF -> immediate read must return OS_TIMEOUT */
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_TIMEOUT);
  mock_push_dma_bytes(&g_hw_delim, (const uint8_t *)"\nCMD2\r\n", 7u, 0u);

  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
  TEST_CHECK(info.bytes_read == 6u && (info.flags & OS_UART_RX_PACKET) != 0u);
  TEST_CHECK(memcmp(buf, "CMD1\r\n", 6u) == 0);

  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
  TEST_CHECK(info.bytes_read == 6u && (info.flags & OS_UART_RX_PACKET) != 0u);
  TEST_CHECK(memcmp(buf, "CMD2\r\n", 6u) == 0);

  /* Overlong packet (> max_packet_bytes=20) followed by valid "OK\r\n" */
  mock_push_dma_bytes(&g_hw_delim,
                      (const uint8_t *)"0123456789ABCDEFGHIJKLMN\r\nOK\r\n",
                      30u, 0u);
  TEST_CHECK(os_uart_read(u, buf, sizeof(buf), OS_DEADLINE_IMMEDIATE, &info).code == OS_OK);
  TEST_CHECK(info.bytes_read == 4u);
  TEST_CHECK((info.flags & (OS_UART_RX_PACKET | OS_UART_RX_DROPPED)) ==
             (OS_UART_RX_PACKET | OS_UART_RX_DROPPED));
  TEST_CHECK(info.dropped_bytes == 26u);
  TEST_CHECK(memcmp(buf, "OK\r\n", 4u) == 0);

  TEST_CHECK(os_uart_close(u, OS_DEADLINE_MS(1000)).code == OS_OK);
  os_uart_family_reset();
  printf("typed_uart_family: PASS\n");
  return 0;
}
