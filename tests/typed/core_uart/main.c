/* Wave A Comprehensive Verification Suite:
 * 6-Stage Init + IRQ-After-Probe + Parent->Child DAG + Flat DMA/Cache/Bounce
 * + Local-COM IUnknown/QueryInterface + Lightweight /dev Enum + Full UART PIO/DMA
 */
#include "tests/typed/core_uart/host_compat.h"
#include "tests/typed/core_uart/soft_uart_backend.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include <nuttx/kmalloc.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/init.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/provider.h>
#include <nuttx/typed/request.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/uart.h>

#include "fs/inode/fs_typed_namespace.h"
#include "drivers/typed/core/internal.h"

#define CHECK(cond) \
  do \
    { \
      if (!(cond)) \
        { \
          fprintf(stderr, "CHECK FAILED at %s:%d: %s\n", \
                  __FILE__, __LINE__, #cond); \
          fflush(stderr); \
          return 1; \
        } \
    } \
  while (0)

extern const os_dma_link_desc g_n1_uart0_rx_dma_link;
extern void n1_fixture_select_rx_dma(void);
extern struct n1_soft_uart *n1_fixture_uart(void);
extern struct n1_soft_uart *n1_fixture_uart_aux(void);
extern void n1_fixture_dma_set_idle(bool idle);
extern uint32_t n1_fixture_dma_reserve_count(void);
extern uint32_t n1_fixture_dma_release_count(void);
extern uint32_t n1_fixture_clock_enable_count(void);
extern uint32_t n1_fixture_clock_disable_count(void);
extern uint32_t n1_fixture_pin_apply_count(void);
extern uint32_t n1_fixture_pin_release_count(void);
extern uint32_t n1_fixture_irq_enable_count(void);
extern uint32_t n1_fixture_irq_disable_count(void);
extern bool n1_fixture_spi_bad_irq_enabled(void);
extern uint32_t n1_fixture_irq_premature_count(void);
extern uint32_t n1_fixture_preprobe_missing_count(void);
extern uint32_t n1_fixture_flash_probe_count(void);
extern uint32_t n1_fixture_boot_log_count(void);
extern const char *n1_fixture_boot_log_entry(uint32_t idx);
extern uint8_t *n1_fixture_cached_sram(void);
extern uint8_t *n1_fixture_dtcm_ram(void);
extern const uint8_t *n1_fixture_ro_flash(void);
extern uint32_t n1_fixture_cache_clean_count(void);
extern uint32_t n1_fixture_cache_inv_count(void);
extern const os_memory_topology *n1_fixture_memory_topology(void);
extern uint32_t n1_fixture_fs_stage_clock_disable_count(void);
extern uint32_t n1_fixture_fs_stage_clock_active_mask(void);
extern void n1_fixture_set_claim_console_in_service(bool enable);
extern os_uart_session *n1_fixture_take_service_console_uart(void);

struct callback_context
{
  volatile LONG live;
};

static volatile LONG g_completion_count;
static volatile LONG g_dispatcher_seen;
static volatile LONG g_context_error;
static os_result g_completion_result;

static os_deadline after_ms(uint32_t ms)
{
  return OS_DEADLINE_MS(ms);
}

static void on_tx_completion(void *context, os_request_id id,
                             const os_uart_progress *progress)
{
  struct callback_context *owned = context;
  (void)id;
  if (owned == NULL || InterlockedCompareExchange(&owned->live, 0, 0) != 1)
    {
      InterlockedExchange(&g_context_error, 1);
    }

  g_completion_result = progress->completion.result;
  if (os_typed_in_dispatcher())
    {
      InterlockedExchange(&g_dispatcher_seen, 1);
    }

  InterlockedIncrement(&g_completion_count);
}

static bool wait_tx_active(struct n1_soft_uart *uart)
{
  ULONGLONG end = GetTickCount64() + 2000u;
  do
    {
      AcquireSRWLockShared(&uart->lock);
      bool active = uart->tx_active != 0u;
      ReleaseSRWLockShared(&uart->lock);
      if (active)
        {
          return true;
        }

      Sleep(1);
    }
  while (GetTickCount64() < end);
  return false;
}

static bool wait_rx_active(struct n1_soft_uart *uart)
{
  ULONGLONG end = GetTickCount64() + 2000u;
  do
    {
      AcquireSRWLockShared(&uart->lock);
      bool active = uart->rx_active != 0u;
      ReleaseSRWLockShared(&uart->lock);
      if (active)
        {
          return true;
        }

      Sleep(1);
    }
  while (GetTickCount64() < end);
  return false;
}

static bool wait_rx_stop_requested(struct n1_soft_uart *uart)
{
  ULONGLONG end = GetTickCount64() + 2000u;
  do
    {
      AcquireSRWLockShared(&uart->lock);
      bool stopping = uart->rx_stop_requested != 0u;
      ReleaseSRWLockShared(&uart->lock);
      if (stopping)
        {
          return true;
        }

      Sleep(1);
    }
  while (GetTickCount64() < end);
  return false;
}

/* 1. Verify 6-stage OS_SYS_INIT order, `#prio` `08`, Parent->Child DAG gate,
 *    and strict Clock/Pin BEFORE probe + IRQ ONLY AFTER probe succeeds!
 */
static int check_staged_boot_and_irq_ordering(void)
{
  static const char *const k_expected_order[] =
  {
    "SOC_CORE:05",
    "SOC_CORE:08",
    "SOC_INFRA:10",
    "BUS:uart0",
    "BUS:uart1",
    "BUS:spi0",
    "BUS:spi1-bad",
    "EXT:w25q0",
    "FS:20",
    "SERVICE:30"
  };
  const uint32_t expected_count =
      sizeof(k_expected_order) / sizeof(k_expected_order[0]);
  os_device_info spi0_info = { 0 };
  os_device_info w25_ok_info = { 0 };
  os_device_info spi1_bad_info = { 0 };
  os_device_info w25_blocked_info = { 0 };
  os_result status = { 0 };
  uint32_t clk_hz = 0u;
  uint32_t clk_id_1 = 1u;

  CHECK(n1_fixture_boot_log_count() == expected_count);
  for (uint32_t i = 0u; i < expected_count; i++)
    {
      const char *actual = n1_fixture_boot_log_entry(i);
      CHECK(actual != NULL && strcmp(actual, k_expected_order[i]) == 0);
    }

  /* Healthy parent -> child probe chain */
  CHECK(os_device_lookup("/dev/spi0", &spi0_info).code == OS_OK);
  CHECK(spi0_info.state == OS_DEVICE_STATE_READY);
  CHECK(os_device_lookup("/dev/w25q0", &w25_ok_info).code == OS_OK);
  CHECK(w25_ok_info.state == OS_DEVICE_STATE_READY);
  CHECK(w25_ok_info.parent_device_id == 10u);
  CHECK(os_device_get_status(w25_ok_info.device_id, &status).code == OS_OK &&
        status.code == OS_OK);

  /* Failed parent bus blocks child probe with OS_DEPENDENCY_FAILED */
  CHECK(os_device_lookup("/dev/spi1-bad", &spi1_bad_info).code == OS_OK);
  CHECK(spi1_bad_info.state == OS_DEVICE_STATE_FAILED);
  CHECK(os_device_get_status(spi1_bad_info.device_id, &status).code == OS_OK &&
        status.code == OS_IO_ERROR);

  CHECK(os_device_lookup("/dev/w25q1-blocked", &w25_blocked_info).code == OS_OK);
  CHECK(w25_blocked_info.state == OS_DEVICE_STATE_FAILED);
  CHECK(os_device_get_status(w25_blocked_info.device_id, &status).code == OS_OK &&
        status.code == OS_DEPENDENCY_FAILED);
  CHECK(n1_fixture_flash_probe_count() == 1u);

  /* Verify Clock & Pin were enabled BEFORE probe, rolled back on spi1-bad,
   * IRQ was enabled ONLY AFTER probe succeeded (0 on spi1-bad), and both
   * session-bound UARTs (uart0 & uart1) parked Clock & IRQ until open!
   */
  CHECK(n1_fixture_preprobe_missing_count() == 0u);
  CHECK(n1_fixture_irq_premature_count() == 0u);
  CHECK(n1_fixture_clock_enable_count() == 4u);
  CHECK(n1_fixture_clock_disable_count() == 3u);
  CHECK(n1_fixture_pin_apply_count() == 4u);
  CHECK(n1_fixture_pin_release_count() == 1u);
  CHECK(n1_fixture_irq_enable_count() == 1u);
  CHECK(n1_fixture_irq_disable_count() == 0u);
  CHECK(!n1_fixture_spi_bad_irq_enabled());

  CHECK(os_clock_get_rate_hz(100u, &clk_id_1, &clk_hz).code == OS_OK &&
        clk_hz == 64000000u);

  /* Lightweight /dev VFS path collision guard */
  CHECK(os_typed_namespace_blocks_vfs_path("/dev/uart-test"));
  CHECK(os_typed_namespace_blocks_vfs_path("/dev/uart-test/sub"));
  CHECK(os_typed_namespace_blocks_vfs_path("/dev"));
  CHECK(!os_typed_namespace_blocks_vfs_path("/dev/unrelated"));

  puts("N1 6-stage init, prio 08, IRQ-after-probe rollback & Parent->Child DAG PASS");
  return 0;
}

static DWORD WINAPI finish_primary_rx_stop_worker(LPVOID arg)
{
  struct n1_soft_uart *primary = arg;
  if (wait_rx_stop_requested(primary))
    {
      (void)n1_soft_uart_finish_rx_stop(primary);
    }

  return 0;
}

static int check_console_clock_handoff(void)
{
  os_platform_boot_desc console_boot = g_os_platform_boot_desc;
  struct n1_soft_uart *primary = n1_fixture_uart();
  os_uart_session *claimed = NULL;
  HANDLE stopper;

  console_boot.console_device_id = 1u;

  /* Case A: console_device_id=1u keeps clock ON across Stage 30->50, then
   * parks clock after Stage 60 when no service claims the console session.
   */
  n1_fixture_set_claim_console_in_service(false);
  CHECK(os_platform_boot(&console_boot, after_ms(2000)).code == OS_OK);
  CHECK(n1_fixture_fs_stage_clock_disable_count() == 2u);
  CHECK((n1_fixture_fs_stage_clock_active_mask() & (UINT32_C(1) << 1)) != 0u);
  CHECK((n1_fixture_fs_stage_clock_active_mask() & (UINT32_C(1) << 2)) == 0u);
  CHECK(n1_fixture_clock_disable_count() == 3u);

  /* Case B: Stage 60 service opens console_device_id=1u -> zero intermediate
   * clock gate-off between Stage 30 probe and Stage 60 handoff!
   */
  n1_fixture_set_claim_console_in_service(true);
  CHECK(os_platform_boot(&console_boot, after_ms(2000)).code == OS_OK);
  n1_fixture_set_claim_console_in_service(false);
  claimed = n1_fixture_take_service_console_uart();
  CHECK(claimed != NULL);
  CHECK(n1_fixture_fs_stage_clock_disable_count() == 2u);
  CHECK(n1_fixture_clock_disable_count() == 2u);
  n1_fixture_dma_set_idle(true);
  stopper = CreateThread(NULL, 0, finish_primary_rx_stop_worker, primary, 0,
                         NULL);
  CHECK(stopper != NULL);
  CHECK(os_uart_close(claimed, after_ms(2000)).code == OS_OK);
  CHECK(WaitForSingleObject(stopper, 2000u) == WAIT_OBJECT_0);
  CloseHandle(stopper);
  CHECK(os_uart_release(claimed).code == OS_OK);
  CHECK(n1_fixture_clock_disable_count() == 3u);

  /* Restore baseline headless boot state for subsequent tests */
  CHECK(os_platform_boot(&g_os_platform_boot_desc, after_ms(2000)).code == OS_OK);
  puts("N1 console_device_id Stage 30->60 seamless clock handoff PASS");
  return 0;
}

/* 2. Verify Flat `os_memory_window` + Board `os_dma_bounce_pool`:
 *    - 32B aligned Write-Back RX -> Direct DMA + Invalidate
 *    - Non-32B aligned RX sharing cache line -> Auto-Bounce preserving 0xA5/0x5A sentinels
 *    - CPU-only DTCM (`master_mask == CPU_ONLY`) -> Auto-Bounce + Clean
 *    - Active mapping retention (`OS_RESULT_BUFFER_RETAINED`) & DMA channel exclusivity
 */
static int check_flat_dma_cache_and_bounce(void)
{
  uint8_t *cached = n1_fixture_cached_sram();
  uint8_t *dtcm = n1_fixture_dtcm_ram();
  const uint8_t *ro_flash = n1_fixture_ro_flash();
  os_dma_link_desc link = g_n1_uart0_rx_dma_link;
  os_dma_mapping *map = NULL;
  os_dma_mapping_info info = { 0 };
  void *tok1 = NULL;
  void *tok2 = NULL;
  os_result res;
  uint32_t inv_before;
  uint32_t clean_before;

  CHECK(cached != NULL && dtcm != NULL && ro_flash != NULL);
  CHECK(link.channel_id == 0u);

  /* 2a-0. Read-only Flash `.rodata` window: DMA TX succeeds zero-copy with
   *       `allow_bounce == 0`, while DMA RX into Flash fails with
   *       `OS_PERMISSION_DENIED` even when `allow_bounce == 1`!
   */
  link.allow_bounce = 0u;
  CHECK(os_dma_prepare(&link, OS_DMA_DIR_TX, (void *)ro_flash, 28u, &map).code ==
        OS_OK);
  CHECK(os_dma_mapping_get_info(map, &info).code == OS_OK);
  CHECK(info.bounced == 0u && info.coherent == 1u);
  CHECK(info.bus_addr == (uintptr_t)ro_flash);
  CHECK(memcmp((const void *)info.bus_addr, "FLASH-RODATA-CONST-BANNER-28",
               28u) == 0);
  CHECK(os_dma_mapping_release(map).code == OS_OK);
  map = NULL;

  link.allow_bounce = 1u;
  CHECK(os_dma_prepare(&link, OS_DMA_DIR_RX, (void *)ro_flash, 28u, &map).code ==
        OS_PERMISSION_DENIED && map == NULL);
  link.allow_bounce = 0u;
  CHECK(os_dma_prepare(&link, OS_DMA_DIR_RX, (void *)ro_flash, 28u, &map).code ==
        OS_PERMISSION_DENIED && map == NULL);
  link.allow_bounce = 1u;

  /* 2a. 32B cache-line-aligned RX buffer in cached SRAM -> DIRECT DMA */
  inv_before = n1_fixture_cache_inv_count();
  CHECK(os_dma_prepare(&link, OS_DMA_DIR_RX, cached + 256u, 64u, &map).code ==
        OS_OK);
  CHECK(os_dma_mapping_get_info(map, &info).code == OS_OK);
  CHECK(info.bounced == 0u && info.coherent == 0u);
  CHECK(info.bus_addr == (uintptr_t)(cached + 256u));
  CHECK(n1_fixture_cache_inv_count() == inv_before + 1u);
  CHECK(os_dma_mapping_release(map).code == OS_OK);

  /* 2b. Non-32B-aligned RX buffer sharing cache line with CPU sentinels -> BOUNCE */
  memset(cached + 256u, 0xa5, 5u);
  memset(cached + 256u + 5u, 0x00, 17u);
  memset(cached + 256u + 22u, 0x5a, 10u);

  link.allow_bounce = 0u;
  CHECK(os_dma_prepare(&link, OS_DMA_DIR_RX, cached + 256u + 5u, 17u,
                       &map).code == OS_INVALID_ARGUMENT);

  link.allow_bounce = 1u;
  CHECK(os_dma_prepare(&link, OS_DMA_DIR_RX, cached + 256u + 5u, 17u,
                       &map).code == OS_OK);
  CHECK(os_dma_mapping_get_info(map, &info).code == OS_OK);
  CHECK(info.bounced == 1u);
  CHECK(info.bus_addr == (uintptr_t)cached);
  CHECK(os_dma_mapping_mark_submitted(map).code == OS_OK);

  /* Cannot release submitted mapping before hardware quiesces! */
  res = os_dma_mapping_release(map);
  CHECK(res.code == OS_BUSY && (res.flags & OS_RESULT_BUFFER_RETAINED) != 0u);

  memcpy((void *)info.bus_addr, "HELLO-BOUNCE-17B!", 17u);
  CHECK(os_dma_mapping_complete(map, 17u, true).code == OS_OK);
  CHECK(memcmp(cached + 256u + 5u, "HELLO-BOUNCE-17B!", 17u) == 0);
  for (uint32_t i = 0u; i < 5u; i++)
    {
      CHECK(cached[256u + i] == 0xa5u);
    }

  for (uint32_t i = 22u; i < 32u; i++)
    {
      CHECK(cached[256u + i] == 0x5au);
    }

  CHECK(os_dma_mapping_release(map).code == OS_OK);

  /* 2c. CPU-only DTCM buffer unreachable by DMA master 2 -> BOUNCE + Clean */
  memcpy(dtcm, "DTCM-TX-PAYLOAD-24BYTES!", 24u);
  link.allow_bounce = 0u;
  CHECK(os_dma_prepare(&link, OS_DMA_DIR_TX, dtcm, 24u, &map).code ==
        OS_PERMISSION_DENIED);

  link.allow_bounce = 1u;
  clean_before = n1_fixture_cache_clean_count();
  CHECK(os_dma_prepare(&link, OS_DMA_DIR_TX, dtcm, 24u, &map).code == OS_OK);
  CHECK(os_dma_mapping_get_info(map, &info).code == OS_OK);
  CHECK(info.bounced == 1u);
  CHECK(n1_fixture_cache_clean_count() == clean_before + 1u);
  CHECK(memcmp((const void *)info.bus_addr, "DTCM-TX-PAYLOAD-24BYTES!", 24u) ==
        0);
  CHECK(os_dma_mapping_release(map).code == OS_OK);

  /* 2d. Lean DMA channel provider exclusivity & idle guard */
  CHECK(os_dma_channel_reserve(&link, &tok1).code == OS_OK && tok1 != NULL);
  CHECK(os_dma_channel_reserve(&link, &tok2).code == OS_BUSY && tok2 == NULL);
  CHECK(os_dma_channel_release(link.provider_device_id, tok1).code == OS_BUSY);
  n1_fixture_dma_set_idle(true);
  CHECK(os_dma_channel_release(link.provider_device_id, tok1).code == OS_OK);

  /* 2e. Overflow guards: length = 0xFFFFFFFEu bounce granule wrap & bad topology */
  {
    const os_memory_topology *saved_topo = n1_fixture_memory_topology();
    os_dma_link_desc wrap_link = link;
    wrap_link.max_transfer_bytes = 0u;
    wrap_link.length_granule = 4u;
    wrap_link.allow_bounce = 1u;

    /* Normal topology rejects huge length cleanly */
    CHECK(os_dma_prepare(&wrap_link, OS_DMA_DIR_TX, dtcm, 0xfffffffeu,
                         &map).code == OS_PERMISSION_DENIED);

    /* Cached window whose end + (line - 1) wraps UINTPTR_MAX must fail */
    os_memory_window bad_cache_win =
    {
      .cpu_base = UINTPTR_MAX - 15u,
      .dma_base = 0x24000000u,
      .size = 16u,
      .master_mask = (1u << 1) | (1u << 2),
      .access = OS_MEMORY_ACCESS_RW,
      .cache_policy = OS_CACHE_POLICY_WRITE_BACK,
      .cache_line_bytes = 32u
    };
    os_memory_topology bad_topo = *saved_topo;
    bad_topo.windows = &bad_cache_win;
    bad_topo.window_count = 1u;
    CHECK(os_dma_set_memory_topology(&bad_topo).code == OS_CONFIG_CONFLICT);

    /* Synthetic 4GB CPU-only window forces 0xFFFFFFFEu directly into bounce
     * rounded_len calculation without wrapping (0xFFFFFFFEu + 3u) to 1u!
     */
    if ((uintptr_t)dtcm <= UINTPTR_MAX - UINT32_MAX)
      {
        os_memory_window huge_cpu_win =
        {
          .cpu_base = (uintptr_t)dtcm,
          .dma_base = (uintptr_t)dtcm,
          .size = (size_t)UINT32_MAX,
          .master_mask = (1u << 1),
          .access = OS_MEMORY_ACCESS_RW,
          .cache_policy = OS_CACHE_POLICY_NONE,
          .cache_line_bytes = 0u
        };
        os_memory_topology huge_topo = *saved_topo;
        huge_topo.windows = &huge_cpu_win;
        huge_topo.window_count = 1u;
        CHECK(os_dma_set_memory_topology(&huge_topo).code == OS_OK);
        CHECK(os_dma_prepare(&wrap_link, OS_DMA_DIR_TX, dtcm, 0xfffffffeu,
                             &map).code == OS_NO_MEMORY);
        CHECK(map == NULL);
      }

    CHECK(os_dma_set_memory_topology(saved_topo).code == OS_OK);
  }

  /* 2f. Packet pool 32-bit multiplication overflow rejection */
  {
    os_uart_open_options bad_pkt_opts =
    {
      .flags = OS_OPEN_CONFIG_OWNER,
      .rx_ring_bytes = 32u,
      .rx_chunk_bytes = 16u,
      .rx_profile =
      {
        .mode = OS_UART_RX_DELIMITED_PACKET,
        .delimiter = OS_UART_DELIMITER_LF,
        .packet_pool_count = 4u,
        .max_packet_bytes = 0x40000001u
      }
    };
    os_uart_session *bad_uart = NULL;
    CHECK(os_uart_open("/dev/uart-aux", &bad_pkt_opts, &bad_uart).code ==
          OS_INVALID_ARGUMENT);
    CHECK(bad_uart == NULL);
  }

  puts("N1 flat memory windows, D-Cache unaligned RX bounce, DTCM bounce & retention PASS");
  return 0;
}

static DWORD WINAPI delayed_rx_stop_helper(LPVOID context)
{
  struct n1_soft_uart *aux = context;
  if (wait_rx_stop_requested(aux))
    {
      Sleep(20);
      (void)n1_soft_uart_finish_rx_stop(aux);
    }

  return 0;
}

/* 3. Verify Streaming `/dev` Enum + Local-COM QueryInterface + Immediate IUnknown Release */
static int check_local_com_and_namespace_enum(void)
{
  struct n1_soft_uart *aux = n1_fixture_uart_aux();
  os_namespace_enum *cursor = NULL;
  os_namespace_entry entry = { 0 };
  uint32_t seen_uart0 = 0u;
  uint32_t seen_aux = 0u;
  os_unknown *unk = NULL;
  os_uart_session *uart_com = NULL;
  os_uart_session *uart_com2 = NULL;
  os_uart_rx_lease *lease = NULL;
  os_uart_rx_view view = { 0 };
  os_session_id unk_sid = 0u;
  os_session_id uart_sid = 0u;
  uint8_t hello[] = { 'C', 'O', 'M', '!' };
  HANDLE helper;

  CHECK(aux != NULL);
  CHECK(os_namespace_open_enum("/dev/uart-aux", &cursor).code ==
        OS_TYPE_MISMATCH);
  CHECK(os_namespace_open_enum("/dev", &cursor).code == OS_OK);
  for (;;)
    {
      os_result r = os_namespace_read_next(cursor, &entry);
      if (r.code == OS_NOT_FOUND)
        {
          break;
        }

      CHECK(r.code == OS_OK);
      if (strcmp(entry.name, "uart-test") == 0)
        {
          CHECK(entry.entry_kind == OS_NAMESPACE_ENTRY_TYPED_DEVICE &&
                entry.device_id == 1u);
          seen_uart0++;
        }
      else if (strcmp(entry.name, "uart-aux") == 0)
        {
          CHECK(entry.entry_kind == OS_NAMESPACE_ENTRY_TYPED_DEVICE &&
                entry.device_id == 2u);
          seen_aux++;
        }
    }

  CHECK(seen_uart0 == 1u && seen_aux == 1u);
  CHECK(os_namespace_close_enum(cursor).code == OS_OK);

  /* Authentic Local-COM: os_device_open -> QueryInterface -> immediate os_unknown_release */
  CHECK(os_device_open("/dev/uart-aux", NULL, &unk).code == OS_OK);
  {
    static const os_interface_id k_foreign_spi_iid =
    {
      {
        0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79,
        0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x02
      }
    };
    void *foreign = (void *)0x1;
    CHECK(os_unknown_query_interface(unk, &k_foreign_spi_iid, &foreign).code ==
          OS_TYPE_MISMATCH);
    CHECK(foreign == NULL);
  }
  CHECK(os_unknown_get_session_id(unk, &unk_sid).code == OS_OK && unk_sid != 0u);
  CHECK(os_unknown_query_interface(unk, &OS_INTERFACE_UART,
                                   (void **)&uart_com).code == OS_OK);
  CHECK(uart_com != NULL);
  CHECK(os_uart_get_session_id(uart_com, &uart_sid).code == OS_OK &&
        uart_sid == unk_sid);

  CHECK(os_unknown_query_uart(unk, &uart_com2).code == OS_OK &&
        uart_com2 != NULL);
  CHECK(os_uart_release(uart_com2).code == OS_OK);

  /* Release base IUnknown immediately while keeping derived `uart_com` open! */
  CHECK(os_unknown_release(unk).code == OS_OK);
  unk = NULL;

  CHECK(wait_rx_active(aux));
  aux->next_tx_start = N1_TX_COMPLETE_INLINE;
  CHECK(os_uart_send(uart_com, hello, sizeof(hello), after_ms(1000),
                     NULL).code == OS_OK);
  CHECK(aux->tx_capture_length == sizeof(hello) &&
        memcmp(aux->tx_capture, hello, sizeof(hello)) == 0);

  CHECK(n1_soft_uart_produce(aux, hello, sizeof(hello), 0u).code == OS_OK);
  CHECK(os_uart_receive(uart_com, after_ms(1000), &lease).code == OS_OK);
  CHECK(os_uart_rx_get_view(lease, &view).code == OS_OK);
  CHECK(view.length == sizeof(hello) &&
        memcmp(view.bytes, hello, sizeof(hello)) == 0);
  CHECK(os_uart_release_rx(lease).code == OS_OK);
  CHECK(wait_rx_active(aux));

  helper = CreateThread(NULL, 0, delayed_rx_stop_helper, aux, 0, NULL);
  CHECK(helper != NULL);
  CHECK(os_uart_close(uart_com, after_ms(2000)).code == OS_OK);
  CHECK(WaitForSingleObject(helper, 2000) == WAIT_OBJECT_0);
  CloseHandle(helper);
  CHECK(os_uart_release(uart_com).code == OS_OK);

  /* Direct one-step os_uart_open("/dev/uart-aux", NULL, &uart_com) +
   * verify on-demand session Clock & IRQ enable on open / disable on close!
   */
  {
    uint32_t clk_en_before = n1_fixture_clock_enable_count();
    uint32_t clk_dis_before = n1_fixture_clock_disable_count();
    uint32_t irq_en_before = n1_fixture_irq_enable_count();
    uint32_t irq_dis_before = n1_fixture_irq_disable_count();

    CHECK(os_uart_open("/dev/uart-aux", NULL, &uart_com).code == OS_OK);
    CHECK(n1_fixture_clock_enable_count() == clk_en_before + 1u);
    CHECK(n1_fixture_irq_enable_count() == irq_en_before + 1u);
    CHECK(wait_rx_active(aux));
    helper = CreateThread(NULL, 0, delayed_rx_stop_helper, aux, 0, NULL);
    CHECK(helper != NULL);
    CHECK(os_uart_close(uart_com, after_ms(2000)).code == OS_OK);
    CHECK(WaitForSingleObject(helper, 2000) == WAIT_OBJECT_0);
    CloseHandle(helper);
    CHECK(n1_fixture_irq_disable_count() == irq_dis_before + 1u);
    CHECK(n1_fixture_clock_disable_count() == clk_dis_before + 1u);
    CHECK(os_uart_release(uart_com).code == OS_OK);
  }

  puts("N1 streaming /dev enum, Local-COM QueryInterface & sync close PASS");
  return 0;
}

struct sub_race_ctx
{
  HANDLE entered;
  HANDLE proceed;
};

static void blocking_sub_cb(void *context, const os_uart_event *event)
{
  struct sub_race_ctx *ctx = context;
  if (ctx != NULL && event != NULL && event->kind == OS_UART_EVENT_RX_AVAILABLE)
    {
      SetEvent(ctx->entered);
      (void)WaitForSingleObject(ctx->proceed, 2000u);
    }
}

struct sub_rel_call
{
  os_subscription *sub;
  os_result status;
};

static DWORD WINAPI sub_release_thread(LPVOID context)
{
  struct sub_rel_call *call = context;
  call->status = os_subscription_release(call->sub);
  return 0;
}

struct close_race_call
{
  os_uart_session *uart;
  os_result status;
};

static DWORD WINAPI uart_close_thread(LPVOID context)
{
  struct close_race_call *call = context;
  call->status = os_uart_close(call->uart, after_ms(2000));
  return 0;
}

/* 3b. Verify RTOS concurrency regressions:
 *     - Concurrent os_subscription_release / close while cb_running == true
 *     - Concurrent os_uart_open blocked (OS_BUSY) while finalize_close runs
 */
static int check_subscription_and_close_open_races(void)
{
  struct n1_soft_uart *aux = n1_fixture_uart_aux();
  os_uart_session *uart = NULL;
  os_uart_session *premature = NULL;
  os_unknown *premature_unk = NULL;
  os_uart_rx_lease *lease = NULL;
  os_subscription *sub = NULL;
  struct sub_race_ctx sctx = { 0 };
  struct sub_rel_call rel_call = { 0 };
  struct close_race_call c1 = { 0 };
  struct close_race_call c2 = { 0 };
  uint8_t b = 'R';
  HANDLE th_rel;
  HANDLE th_rx_stop;
  HANDLE th_c1;
  HANDLE th_c2;

  sctx.entered = CreateEventW(NULL, TRUE, FALSE, NULL);
  sctx.proceed = CreateEventW(NULL, TRUE, FALSE, NULL);
  CHECK(sctx.entered != NULL && sctx.proceed != NULL);

  CHECK(os_uart_open("/dev/uart-aux", NULL, &uart).code == OS_OK);
  CHECK(wait_rx_active(aux));
  CHECK(os_uart_subscribe(uart, OS_UART_EVENT_BIT(OS_UART_EVENT_RX_AVAILABLE),
                          blocking_sub_cb, &sctx, &sub).code == OS_OK);

  /* Trigger subscription callback and hold typed_dispatch inside cb_running */
  CHECK(n1_soft_uart_produce(aux, &b, 1u, 0u).code == OS_OK);
  CHECK(WaitForSingleObject(sctx.entered, 2000u) == WAIT_OBJECT_0);
  CHECK(os_uart_receive(uart, after_ms(1000), &lease).code == OS_OK);
  CHECK(os_uart_release_rx(lease).code == OS_OK);
  CHECK(wait_rx_active(aux));

  /* Thread A enters os_subscription_release (sets user_released = true & waits) */
  rel_call.sub = sub;
  th_rel = CreateThread(NULL, 0, sub_release_thread, &rel_call, 0, NULL);
  CHECK(th_rel != NULL);
  Sleep(15);

  /* Duplicate release / close while draining must immediately fail safely! */
  CHECK(os_subscription_release(sub).code == OS_INVALID_ARGUMENT);
  CHECK(os_subscription_close(sub, after_ms(50)).code == OS_INVALID_ARGUMENT);

  SetEvent(sctx.proceed);
  CHECK(WaitForSingleObject(th_rel, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_rel);
  CHECK(rel_call.status.code == OS_OK);
  CHECK(os_subscription_release(sub).code == OS_INVALID_ARGUMENT);
  CloseHandle(sctx.entered);
  CloseHandle(sctx.proceed);

  /* Hold Thread C1 inside finalize_close (shutdown_backend) and verify
   * concurrent os_uart_open / os_device_open is strictly rejected (OS_BUSY)!
   */
  aux->shutdown_enter_event = CreateEventW(NULL, TRUE, FALSE, NULL);
  aux->shutdown_continue_event = CreateEventW(NULL, TRUE, FALSE, NULL);
  CHECK(aux->shutdown_enter_event != NULL &&
        aux->shutdown_continue_event != NULL);

  th_rx_stop = CreateThread(NULL, 0, delayed_rx_stop_helper, aux, 0, NULL);
  c1.uart = uart;
  c2.uart = uart;
  th_c1 = CreateThread(NULL, 0, uart_close_thread, &c1, 0, NULL);
  CHECK(th_rx_stop != NULL && th_c1 != NULL);

  CHECK(WaitForSingleObject(aux->shutdown_enter_event, 2000u) == WAIT_OBJECT_0);
  CHECK(os_uart_open("/dev/uart-aux", NULL, &premature).code == OS_BUSY &&
        premature == NULL);
  CHECK(os_device_open("/dev/uart-aux", NULL, &premature_unk).code == OS_BUSY &&
        premature_unk == NULL);

  /* Concurrent second close waits for finalize_close completion too */
  th_c2 = CreateThread(NULL, 0, uart_close_thread, &c2, 0, NULL);
  CHECK(th_c2 != NULL);
  CHECK(WaitForSingleObject(th_c2, 15u) == WAIT_TIMEOUT);

  SetEvent(aux->shutdown_continue_event);
  CHECK(WaitForSingleObject(th_c1, 2000u) == WAIT_OBJECT_0);
  CHECK(WaitForSingleObject(th_c2, 2000u) == WAIT_OBJECT_0);
  CHECK(WaitForSingleObject(th_rx_stop, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_c1);
  CloseHandle(th_c2);
  CloseHandle(th_rx_stop);
  CloseHandle(aux->shutdown_enter_event);
  CloseHandle(aux->shutdown_continue_event);
  aux->shutdown_enter_event = NULL;
  aux->shutdown_continue_event = NULL;

  CHECK(c1.status.code == OS_OK && c2.status.code == OS_OK);
  CHECK(os_uart_release(uart).code == OS_OK);

  /* Now that finalize_close completed, re-opening succeeds cleanly */
  CHECK(os_uart_open("/dev/uart-aux", NULL, &uart).code == OS_OK);
  CHECK(wait_rx_active(aux));
  th_rx_stop = CreateThread(NULL, 0, delayed_rx_stop_helper, aux, 0, NULL);
  CHECK(th_rx_stop != NULL);
  CHECK(os_uart_close(uart, after_ms(2000)).code == OS_OK);
  CHECK(WaitForSingleObject(th_rx_stop, 2000u) == WAIT_OBJECT_0);
  CloseHandle(th_rx_stop);
  CHECK(os_uart_release(uart).code == OS_OK);

  puts("N1 subscription double-release guard & finalize_close vs open race PASS");
  return 0;
}

struct configure_call
{
  os_uart_session *uart;
  os_uart_config line;
  os_result status;
};

static DWORD WINAPI configure_thread(LPVOID context)
{
  struct configure_call *call = context;
  call->status = os_uart_configure(call->uart, &call->line);
  return 0;
}

static void count_state_event_cb(void *context, const os_uart_event *event)
{
  volatile LONG *counter = context;
  if (counter != NULL && event != NULL && event->kind == OS_UART_EVENT_STATE)
    {
      InterlockedIncrement(counter);
    }
}

/* 3c. Verify Pass-2 Concurrency Regressions:
 *     - 0-byte idle `os_uart_open` -> `os_uart_configure` (RX DMA Stop & Restart) -> `send` / `receive`
 *     - `os_uart_configure` in-flight inside `ops->configure` vs concurrent `os_uart_close` (no deadlock!)
 *     - `start_tx` / `start_rx` launch-window cancel/close never drops `request_stop_*` or causes Use-After-Close!
 */
static int check_launch_and_configure_close_races(bool rx_dma)
{
  struct n1_soft_uart *primary = n1_fixture_uart();
  struct n1_soft_uart *aux = n1_fixture_uart_aux();
  os_uart_session *uart = NULL;
  os_uart_rx_lease *l1 = NULL;
  os_uart_rx_lease *l2 = NULL;
  os_uart_rx_view view = { 0 };
  os_request *tx_req = NULL;
  os_request_result req_base = { 0 };
  os_submit_options sub_opts =
  {
    .deadline = OS_DEADLINE_INFINITE,
    .buffer_policy = OS_BUFFER_COPY_TX
  };
  const uint8_t ping[] = { 'I', 'D', 'L', 'E', '\r', '\n' };
  const uint8_t pkt_a[] = { '1', '\n' };
  const uint8_t pkt_b[] = { '2', '\n' };
  uint32_t dma_res_before = n1_fixture_dma_reserve_count();
  HANDLE th_rx_stop;
  HANDLE th_cfg;
  HANDLE th_close;

  /* Part A: 0-byte idle open -> configure (RX DMA stop & restart) -> send & receive */
  CHECK(os_uart_open("/dev/uart-test", NULL, &uart).code == OS_OK);
  CHECK(wait_rx_active(primary));
  if (rx_dma)
    {
      CHECK(n1_fixture_dma_reserve_count() == dma_res_before + 1u);
    }

  {
    os_subscription *state_sub = NULL;
    os_uart_state post_st = { 0 };
    volatile LONG state_events = 0;
    struct configure_call cfg_call = { .uart = uart, .line = primary->line };

    CHECK(os_uart_subscribe(uart, OS_UART_EVENT_BIT(OS_UART_EVENT_STATE),
                            count_state_event_cb, (void *)&state_events,
                            &state_sub).code == OS_OK);

    cfg_call.line.baudrate = 38400u;
    th_cfg = CreateThread(NULL, 0, configure_thread, &cfg_call, 0, NULL);
    CHECK(th_cfg != NULL);
    CHECK(wait_rx_stop_requested(primary));
    /* Finish RX stop with 0 bytes transferred */
    CHECK(n1_soft_uart_finish_rx_stop(primary).code == OS_OK);
    CHECK(WaitForSingleObject(th_cfg, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th_cfg);
    CHECK(cfg_call.status.code == OS_OK);
    CHECK(wait_rx_active(primary));
    if (rx_dma)
      {
        /* Session-scoped DMA channel reused across 0-byte stop & restart! */
        CHECK(n1_fixture_dma_reserve_count() == dma_res_before + 1u);
      }

    cfg_call.line.baudrate = 115200u;
    th_cfg = CreateThread(NULL, 0, configure_thread, &cfg_call, 0, NULL);
    CHECK(th_cfg != NULL);
    CHECK(wait_rx_stop_requested(primary));
    CHECK(n1_soft_uart_finish_rx_stop(primary).code == OS_OK);
    CHECK(WaitForSingleObject(th_cfg, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th_cfg);
    CHECK(cfg_call.status.code == OS_OK);
    CHECK(wait_rx_active(primary));

    for (uint32_t w = 0u; w < 100u && state_events < 2; w++)
      {
        Sleep(5);
      }

    CHECK(os_subscription_close(state_sub, after_ms(500)).code == OS_OK);
    CHECK(os_subscription_release(state_sub).code == OS_OK);
    CHECK(state_events >= 2);

    primary->next_tx_start = N1_TX_COMPLETE_INLINE;
    CHECK(os_uart_send(uart, ping, sizeof(ping), after_ms(1000), NULL).code ==
          OS_OK);
    CHECK(os_uart_get_state(uart, &post_st).code == OS_OK);
    CHECK(post_st.state == OS_UART_STATE_READY);
  }

  CHECK(n1_soft_uart_produce(primary, ping, sizeof(ping), 0u).code == OS_OK);
  CHECK(os_uart_receive(uart, after_ms(1000), &l1).code == OS_OK);
  CHECK(os_uart_rx_get_view(l1, &view).code == OS_OK);
  CHECK(view.length == sizeof(ping) &&
        memcmp(view.bytes, ping, sizeof(ping)) == 0);
  CHECK(os_uart_release_rx(l1).code == OS_OK);
  l1 = NULL;
  CHECK(wait_rx_active(primary));

  /* Part B: Concurrent `os_uart_close` while `os_uart_configure` is inside `ops->configure` */
  primary->configure_enter_event = CreateEventW(NULL, TRUE, FALSE, NULL);
  primary->configure_continue_event = CreateEventW(NULL, TRUE, FALSE, NULL);
  CHECK(primary->configure_enter_event != NULL &&
        primary->configure_continue_event != NULL);

  {
    struct configure_call cfg_call = { .uart = uart, .line = primary->line };
    struct close_race_call cls_call = { .uart = uart };
    cfg_call.line.baudrate = 19200u;

    th_cfg = CreateThread(NULL, 0, configure_thread, &cfg_call, 0, NULL);
    CHECK(th_cfg != NULL);
    CHECK(wait_rx_stop_requested(primary));
    CHECK(n1_soft_uart_finish_rx_stop(primary).code == OS_OK);
    CHECK(WaitForSingleObject(primary->configure_enter_event, 2000u) ==
          WAIT_OBJECT_0);

    /* Launch concurrent close while `port->configuring == true` */
    th_close = CreateThread(NULL, 0, uart_close_thread, &cls_call, 0, NULL);
    CHECK(th_close != NULL);
    CHECK(WaitForSingleObject(th_close, 15u) == WAIT_TIMEOUT);

    /* Unblock `ops->configure`: `os_uart_configure` must detect `closing`,
     * return `OS_BUSY` without restarting RX, and wake `os_uart_close`!
     */
    SetEvent(primary->configure_continue_event);
    CHECK(WaitForSingleObject(th_cfg, 2000u) == WAIT_OBJECT_0);
    CHECK(WaitForSingleObject(th_close, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th_cfg);
    CloseHandle(th_close);
    CHECK(cfg_call.status.code == OS_BUSY);
    CHECK(cls_call.status.code == OS_OK);
    CHECK(!primary->rx_active);
  }

  CloseHandle(primary->configure_enter_event);
  CloseHandle(primary->configure_continue_event);
  primary->configure_enter_event = NULL;
  primary->configure_continue_event = NULL;
  CHECK(os_uart_release(uart).code == OS_OK);
  uart = NULL;

  /* Part C: `start_tx` & `start_rx` launch-window cancel / close races */
  {
    os_uart_open_options pkt_opts =
    {
      .flags = OS_OPEN_CONFIG_OWNER,
      .rx_ring_bytes = 32u,
      .rx_chunk_bytes = 16u,
      .rx_profile =
      {
        .mode = OS_UART_RX_DELIMITED_PACKET,
        .delimiter = OS_UART_DELIMITER_LF,
        .max_packet_bytes = 16u,
        .packet_pool_count = 2u
      }
    };
    struct close_race_call cls_call = { 0 };

    CHECK(os_uart_open("/dev/uart-aux", &pkt_opts, &uart).code == OS_OK);
    CHECK(wait_rx_active(aux));

    /* C1. Cancel TX while `uart_tx_worker` is paused at entry of `ops->start_tx` */
    aux->start_tx_enter_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    aux->start_tx_continue_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    CHECK(aux->start_tx_enter_event != NULL &&
          aux->start_tx_continue_event != NULL);

    CHECK(os_uart_submit(uart, ping, sizeof(ping), &sub_opts, NULL, NULL,
                         &tx_req).code == OS_OK);
    CHECK(WaitForSingleObject(aux->start_tx_enter_event, 2000u) ==
          WAIT_OBJECT_0);
    CHECK(aux->tx_active == 0u);

    /* Cancel BEFORE `start_tx` sets `tx_active = 1`: must defer `request_stop_tx`! */
    CHECK(os_request_cancel(tx_req).code == OS_OK);
    SetEvent(aux->start_tx_continue_event);

    /* Wait until deferred `request_stop_tx` lands after `start_tx` completes */
    {
      ULONGLONG end = GetTickCount64() + 2000u;
      while (GetTickCount64() < end)
        {
          AcquireSRWLockShared(&aux->lock);
          bool stop_seen = aux->tx_active != 0u && aux->tx_stop_requested != 0u;
          ReleaseSRWLockShared(&aux->lock);
          if (stop_seen)
            {
              break;
            }

          Sleep(1);
        }

      CHECK(aux->tx_active != 0u && aux->tx_stop_requested != 0u);
    }

    CHECK(n1_soft_uart_finish_tx(aux).code == OS_OK);
    CHECK(os_request_wait(tx_req, after_ms(2000), &req_base).code == OS_OK);
    CHECK(req_base.completion.result.code == OS_CANCELLED);
    CHECK(os_request_release(tx_req).code == OS_OK);
    tx_req = NULL;

    CloseHandle(aux->start_tx_enter_event);
    CloseHandle(aux->start_tx_continue_event);
    aux->start_tx_enter_event = NULL;
    aux->start_tx_continue_event = NULL;

    /* C2. Exhaust both chunks & packet slots so `uart_rx_pump` parks in
     *     `OS_UART_STATE_RX_PAUSED` (`!rx_active`), then release leases so
     *     `uart_rx_pump` enters `uart_rx_start` -> `ops->start_rx`!
     */
    CHECK(n1_soft_uart_produce(aux, pkt_a, sizeof(pkt_a), 0u).code == OS_OK);
    CHECK(n1_soft_uart_produce(aux, pkt_b, sizeof(pkt_b), 0u).code == OS_OK);
    CHECK(os_uart_receive(uart, after_ms(1000), &l1).code == OS_OK);
    CHECK(os_uart_receive(uart, after_ms(1000), &l2).code == OS_OK);

    /* Wait until `uart_rx_pump` settles in `OS_UART_STATE_RX_PAUSED` */
    {
      os_uart_state st = { 0 };
      ULONGLONG end = GetTickCount64() + 2000u;
      while (GetTickCount64() < end)
        {
          (void)os_uart_get_state(uart, &st);
          if (aux->rx_active == 0u && st.state == OS_UART_STATE_RX_PAUSED)
            {
              break;
            }

          Sleep(1);
        }

      CHECK(aux->rx_active == 0u && st.state == OS_UART_STATE_RX_PAUSED);
    }

    aux->start_rx_enter_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    aux->start_rx_continue_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    CHECK(aux->start_rx_enter_event != NULL &&
          aux->start_rx_continue_event != NULL);

    CHECK(os_uart_release_rx(l1).code == OS_OK);
    CHECK(os_uart_release_rx(l2).code == OS_OK);
    l1 = NULL;
    l2 = NULL;

    /* `typed_engine` is now paused inside `ops->start_rx` (`rx_starting == true`) */
    CHECK(WaitForSingleObject(aux->start_rx_enter_event, 2000u) ==
          WAIT_OBJECT_0);
    CHECK(aux->rx_active == 0u);

    /* Close MUST block while `rx_starting == true` (preventing Use-After-Close)
     * and defer `request_stop_rx` until `start_rx` sets `rx_active = 1`!
     */
    cls_call.uart = uart;
    th_close = CreateThread(NULL, 0, uart_close_thread, &cls_call, 0, NULL);
    CHECK(th_close != NULL);
    CHECK(WaitForSingleObject(th_close, 15u) == WAIT_TIMEOUT);

    th_rx_stop = CreateThread(NULL, 0, delayed_rx_stop_helper, aux, 0, NULL);
    CHECK(th_rx_stop != NULL);
    SetEvent(aux->start_rx_continue_event);

    CHECK(WaitForSingleObject(th_rx_stop, 2000u) == WAIT_OBJECT_0);
    CHECK(WaitForSingleObject(th_close, 2000u) == WAIT_OBJECT_0);
    CloseHandle(th_rx_stop);
    CloseHandle(th_close);
    CHECK(cls_call.status.code == OS_OK);

    CloseHandle(aux->start_rx_enter_event);
    CloseHandle(aux->start_rx_continue_event);
    aux->start_rx_enter_event = NULL;
    aux->start_rx_continue_event = NULL;
    CHECK(os_uart_release(uart).code == OS_OK);
  }

  puts("N1 0-byte idle configure, configure-vs-close & start_rx/start_tx launch races PASS");
  return 0;
}

struct send_call
{
  os_uart_session *uart;
  uint32_t deadline_ms;
  os_result status;
  os_uart_progress progress;
};

static DWORD WINAPI send_thread(LPVOID context)
{
  struct send_call *call = context;
  static const uint8_t bytes[] = { 'S', 'Y', 'N', 'C' };
  memset(&call->progress, 0, sizeof(call->progress));
  call->status = os_uart_send(call->uart, bytes, sizeof(bytes),
                              after_ms(call->deadline_ms), &call->progress);
  return 0;
}

static int check_live_configure(struct n1_soft_uart *backend,
                                os_uart_session *uart)
{
  struct configure_call call = { .uart = uart, .line = backend->line };
  os_uart_state state = { 0 };
  const uint32_t expected[2] = { OS_OK, OS_UNSUPPORTED };
  uint32_t gen = backend->rx.config_generation;

  for (uint32_t i = 0u; i < 2u; i++)
    {
      call.line.baudrate = 57600u;
      call.line.parity = i == 1u ? OS_UART_PARITY_EVEN : OS_UART_PARITY_NONE;
      HANDLE thread = CreateThread(NULL, 0, configure_thread, &call, 0, NULL);
      CHECK(thread != NULL);
      CHECK(wait_rx_stop_requested(backend));
      CHECK(WaitForSingleObject(thread, 0) == WAIT_TIMEOUT);
      CHECK(os_uart_configure(uart, &call.line).code == OS_BUSY);
      CHECK(n1_soft_uart_finish_rx_stop(backend).code == OS_OK);
      CHECK(WaitForSingleObject(thread, 2000) == WAIT_OBJECT_0);
      CloseHandle(thread);
      CHECK(call.status.code == expected[i]);
      CHECK(wait_rx_active(backend));
      CHECK(os_uart_get_state(uart, &state).code == OS_OK);
      CHECK(state.actual_baudrate == 57600u &&
            state.config_generation == gen + 1u);
    }

  puts("N1 live configure, concurrent refusal and failure rollback PASS");
  return 0;
}

static int check_raw_sink(struct n1_soft_uart *backend)
{
  os_uart_open_options options =
  {
    .flags = OS_OPEN_CONFIG_OWNER,
    .rx_ring_bytes = 16u,
    .rx_chunk_bytes = 8u,
    .rx_profile = { .mode = OS_UART_RX_RAW_CHUNK }
  };
  os_uart_session *uart = NULL;
  os_uart_rx_lease *lease = NULL;
  os_uart_rx_view view = { 0 };
  os_uart_state state = { 0 };
  const uint8_t held[] = { 'H', 'O', 'L', 'D' };
  uint8_t byte;

  backend->rx_can_pause = false;
  CHECK(os_uart_open("/dev/uart-test", &options, &uart).code == OS_OK);
  CHECK(check_live_configure(backend, uart) == 0);
  CHECK(n1_soft_uart_produce(backend, held, sizeof(held),
                             OS_UART_ERROR_PARITY).code == OS_OK);
  CHECK(os_uart_receive(uart, after_ms(2000), &lease).code == OS_OK);
  CHECK(os_uart_rx_get_view(lease, &view).code == OS_OK);
  CHECK((view.flags & OS_UART_RX_ERROR_PRESENT) != 0u);
  for (byte = 1u; byte <= 5u; byte++)
    {
      CHECK(wait_rx_active(backend));
      CHECK(n1_soft_uart_produce(backend, &byte, 1u, 0u).code == OS_OK);
    }

  CHECK(wait_rx_active(backend));
  CHECK(os_uart_get_state(uart, &state).code == OS_OK);
  CHECK(state.rx_lost_bytes == 5u && state.outstanding_rx_leases == 1u);
  CHECK(view.length == sizeof(held) &&
        memcmp(view.bytes, held, sizeof(held)) == 0);
  CHECK(os_uart_release_rx(lease).code == OS_OK);
  CHECK(n1_soft_uart_produce(backend, &byte, 1u, 0u).code == OS_OK);
  CHECK(os_uart_receive(uart, after_ms(2000), &lease).code == OS_OK);
  CHECK(os_uart_rx_get_view(lease, &view).code == OS_OK);
  CHECK(view.length == 1u && view.bytes[0] == byte);
  CHECK(os_uart_release_rx(lease).code == OS_OK);

  uint8_t burst[8];
  for (uint32_t chunk = 0u; chunk < 10u; chunk++)
    {
      for (uint32_t i = 0u; i < sizeof(burst); i++)
        {
          burst[i] = (uint8_t)(chunk * sizeof(burst) + i);
        }

      CHECK(wait_rx_active(backend));
      CHECK(n1_soft_uart_produce(backend, burst, sizeof(burst), 0u).code ==
            OS_OK);
      CHECK(os_uart_receive(uart, after_ms(2000), &lease).code == OS_OK);
      CHECK(os_uart_rx_get_view(lease, &view).code == OS_OK);
      CHECK(view.length == sizeof(burst) &&
            memcmp(view.bytes, burst, sizeof(burst)) == 0);
      CHECK(os_uart_release_rx(lease).code == OS_OK);
    }

  CHECK(os_uart_get_state(uart, &state).code == OS_OK);
  CHECK(state.rx_lost_bytes == 5u);
  CHECK(wait_rx_active(backend));

  struct configure_call call = { .uart = uart, .line = backend->line };
  HANDLE thread = CreateThread(NULL, 0, configure_thread, &call, 0, NULL);
  CHECK(thread != NULL && wait_rx_stop_requested(backend));
  CHECK(os_uart_close(uart, after_ms(10)).code == OS_TIMEOUT);
  CHECK(n1_soft_uart_finish_rx_stop(backend).code == OS_OK);
  CHECK(WaitForSingleObject(thread, 2000) == WAIT_OBJECT_0);
  CloseHandle(thread);
  CHECK(call.status.code == OS_BUSY && !backend->rx_active);
  CHECK(os_uart_close(uart, after_ms(2000)).code == OS_OK);
  CHECK(os_uart_release(uart).code == OS_OK);
  puts("N1 RAW held prefix, five counted sink drops, 80 ordered bytes and close PASS");
  return 0;
}

static int check_rolling_rx(struct n1_soft_uart *backend)
{
  os_uart_open_options options =
  {
    .flags = OS_OPEN_CONFIG_OWNER,
    .rx_ring_bytes = 16u,
    .rx_chunk_bytes = 8u,
    .rx_profile =
    {
      .mode = OS_UART_RX_DELIMITED_PACKET,
      .delimiter = OS_UART_DELIMITER_CRLF,
      .max_packet_bytes = 16u,
      .packet_pool_count = 2u
    }
  };
  os_uart_session *uart = NULL;
  os_uart_rx_lease *lease = NULL;
  os_uart_rx_view view = { 0 };
  uint8_t packet[] = { 0, '\r', '\n' };

  backend->rx_extend = true;
  CHECK(os_uart_open("/dev/uart-test", &options, &uart).code == OS_OK);
  for (uint8_t i = 0u; i < 20u; i++)
    {
      packet[0] = (uint8_t)('A' + i);
      CHECK(wait_rx_active(backend));
      CHECK(n1_soft_uart_produce(backend, packet, sizeof(packet), 0u).code ==
            OS_OK);
      CHECK(os_uart_receive(uart, after_ms(2000), &lease).code == OS_OK);
      CHECK(os_uart_rx_get_view(lease, &view).code == OS_OK);
      CHECK(view.length == sizeof(packet) &&
            memcmp(view.bytes, packet, sizeof(packet)) == 0);
      CHECK(os_uart_release_rx(lease).code == OS_OK);
      Sleep(1);
    }

  CHECK(backend->rx_extensions > 10u);
  CHECK(wait_rx_active(backend));
  CHECK(os_uart_close(uart, after_ms(10)).code == OS_TIMEOUT);
  CHECK(n1_soft_uart_finish_rx_stop(backend).code == OS_OK);
  CHECK(os_uart_close(uart, after_ms(2000)).code == OS_OK);
  CHECK(os_uart_release(uart).code == OS_OK);
  puts("N1 rolling RX-DMA slots, 20 ordered packets and stop PASS");
  return 0;
}

int main(int argc, char **argv)
{
  struct n1_soft_uart *backend;
  os_device_open_options open_options = { .deadline = OS_DEADLINE_INFINITE };
  os_submit_options submit_options = { .deadline = OS_DEADLINE_INFINITE };
  os_request_result base = { 0 };
  os_uart_rx_view rx_view = { 0 };
  os_unknown *unknown = NULL;
  os_unknown *second = NULL;
  os_uart_session *uart = NULL;
  os_uart_session *queried_uart = NULL;
  os_uart_rx_lease *lease = NULL;
  os_request *request = NULL;
  os_request *rejected = (os_request *)(uintptr_t)1;
  os_session_id unknown_id = 0u;
  os_session_id uart_id = 0u;
  uint8_t borrowed[] = { 'B', 'O', 'R', 'R', 'O', 'W' };
  uint8_t copied[] = { 'C', 'O', 'P', 'Y' };
  static const uint8_t packet[] = { 'P', 'S', '\r', '\n' };
  struct send_call send = { 0 };
  struct callback_context cb_ctx = { 1 };
  HANDLE sender;
  os_result result;
  void *internal_alloc;
  bool rx_dma = argc == 2 && strcmp(argv[1], "--rx-dma") == 0;

  internal_alloc = kmm_malloc(32u);
  CHECK(internal_alloc != NULL);
  memset(internal_alloc, 0x5a, 32u);
  kmm_free(internal_alloc);

  if (rx_dma)
    {
      n1_fixture_select_rx_dma();
    }

  result = os_platform_boot(&g_os_platform_boot_desc, after_ms(2000));
  CHECK(result.code == OS_OK);
  CHECK(os_platform_boot_current() == &g_os_platform_boot_desc);

  CHECK(check_staged_boot_and_irq_ordering() == 0);
  CHECK(check_console_clock_handoff() == 0);
  CHECK(check_flat_dma_cache_and_bounce() == 0);
  CHECK(check_local_com_and_namespace_enum() == 0);
  CHECK(check_subscription_and_close_open_races() == 0);
  CHECK(check_launch_and_configure_close_races(rx_dma) == 0);

  backend = n1_fixture_uart();
  CHECK(backend != NULL);

  result = os_device_open("/dev/uart-test", &open_options, &unknown);
  CHECK(result.code == OS_OK);
  CHECK(os_unknown_query_uart(unknown, &uart).code == OS_OK);
  CHECK(backend->rx.execution == (rx_dma ? OS_UART_EXEC_DMA : OS_UART_EXEC_PIO));
  CHECK(os_unknown_get_session_id(unknown, &unknown_id).code == OS_OK);
  CHECK(os_unknown_query_interface(unknown, &OS_INTERFACE_UART,
                                   (void **)&queried_uart).code == OS_OK);
  CHECK(os_uart_get_session_id(queried_uart, &uart_id).code == OS_OK);
  CHECK(unknown_id != 0u && unknown_id == uart_id);
  CHECK(os_uart_release(queried_uart).code == OS_OK);

  /* Exclusive single-session open refusal */
  result = os_device_open("/dev/uart-test", &open_options, &second);
  CHECK(result.code == OS_BUSY && second == NULL);

  /* Borrowed TX: cannot release request while buffer is active on wire! */
  submit_options.buffer_policy = OS_BUFFER_BORROW;
  CHECK(os_uart_submit(uart, NULL, 0u, &submit_options,
                       on_tx_completion, &cb_ctx, &rejected).code ==
        OS_INVALID_ARGUMENT);
  CHECK(rejected == NULL &&
        InterlockedCompareExchange(&g_completion_count, 0, 0) == 0);

  CHECK(os_uart_submit(uart, borrowed, sizeof(borrowed), &submit_options,
                       on_tx_completion, &cb_ctx, &request).code == OS_OK);
  CHECK(wait_tx_active(backend));
  result = os_request_wait(request, after_ms(10), &base);
  CHECK(result.code == OS_TIMEOUT);
  result = os_request_release(request);
  CHECK(result.code == OS_BUSY &&
        (result.flags & OS_RESULT_BUFFER_RETAINED) != 0u);
  CHECK(InterlockedCompareExchange(&g_completion_count, 0, 0) == 0);

  CHECK(n1_soft_uart_finish_tx(backend).code == OS_OK);
  CHECK(os_request_wait(request, after_ms(2000), &base).code == OS_OK);
  CHECK(base.completion.result.code == OS_OK);
  CHECK(os_request_wait_callbacks(request, after_ms(2000)).code == OS_OK);
  CHECK(InterlockedCompareExchange(&g_completion_count, 0, 0) == 1);
  CHECK(InterlockedCompareExchange(&g_dispatcher_seen, 0, 0) == 1);
  CHECK(backend->tx_capture_length == sizeof(borrowed) &&
        memcmp(backend->tx_capture, borrowed, sizeof(borrowed)) == 0);
  CHECK(os_request_release(request).code == OS_OK);
  request = NULL;

  /* COPY_TX: caller mutates buffer immediately after submit; wire sees original */
  submit_options.buffer_policy = OS_BUFFER_COPY_TX;
  CHECK(os_uart_submit(uart, copied, sizeof(copied), &submit_options,
                       on_tx_completion, &cb_ctx, &request).code == OS_OK);
  copied[0] = 'X';
  CHECK(wait_tx_active(backend));
  CHECK(n1_soft_uart_finish_tx(backend).code == OS_OK);
  CHECK(os_request_wait(request, after_ms(2000), &base).code == OS_OK);
  CHECK(os_request_wait_callbacks(request, after_ms(2000)).code == OS_OK);
  CHECK(backend->tx_capture_length == sizeof(copied) &&
        memcmp(backend->tx_capture, "COPY", sizeof(copied)) == 0);
  CHECK(os_request_release(request).code == OS_OK);
  request = NULL;

  /* Immediate TX rejection and inline completion */
  send.uart = uart;
  send.deadline_ms = 2000u;
  backend->next_tx_start = N1_TX_REJECT;
  sender = CreateThread(NULL, 0, send_thread, &send, 0, NULL);
  CHECK(sender != NULL && WaitForSingleObject(sender, 1000) == WAIT_OBJECT_0);
  CloseHandle(sender);
  CHECK(send.status.code == OS_IO_ERROR &&
        send.status.domain == OS_DOMAIN_UART &&
        send.status.detail == 17u && send.progress.progress_valid != 0u &&
        send.progress.bytes_on_wire == 0u && !send.progress.line_complete);

  backend->next_tx_start = N1_TX_COMPLETE_INLINE;
  sender = CreateThread(NULL, 0, send_thread, &send, 0, NULL);
  CHECK(sender != NULL && WaitForSingleObject(sender, 1000) == WAIT_OBJECT_0);
  CloseHandle(sender);
  CHECK(send.status.code == OS_OK && send.progress.line_complete != 0u &&
        send.progress.bytes_on_wire == 4u && backend->tx_capture_length == 4u &&
        memcmp(backend->tx_capture, "SYNC", 4u) == 0);
  puts("N1 TX borrow retention, COPY_TX, immediate rejection and inline completion PASS");

  /* Synchronous os_uart_send deadline timeout waits for hardware quiescence */
  backend->tx_stop_event = CreateEventW(NULL, FALSE, FALSE, NULL);
  CHECK(backend->tx_stop_event != NULL);
  send.deadline_ms = 80u;
  sender = CreateThread(NULL, 0, send_thread, &send, 0, NULL);
  CHECK(sender != NULL &&
        WaitForSingleObject(backend->tx_stop_event, 2000) == WAIT_OBJECT_0);
  CHECK(WaitForSingleObject(sender, 0) == WAIT_TIMEOUT);
  CHECK(n1_soft_uart_finish_tx(backend).code == OS_OK);
  CHECK(WaitForSingleObject(sender, 2000) == WAIT_OBJECT_0);
  CloseHandle(sender);
  CloseHandle(backend->tx_stop_event);
  backend->tx_stop_event = NULL;
  CHECK(send.status.code == OS_TIMEOUT && !send.progress.line_complete);
  puts("N1 TX deadline waits for quiescence and preserves OS_TIMEOUT PASS");

  /* Delimited RX: damaged delimiter resync across plans and split CRLF */
  CHECK(backend->rx.slot_count == 2u);
  CHECK(n1_soft_uart_produce(backend, (const uint8_t *)"bad", 3u,
                             OS_UART_ERROR_FRAMING).code == OS_OK);
  CHECK(n1_soft_uart_produce(backend, (const uint8_t *)"\n\r", 2u, 0u).code ==
        OS_OK);
  CHECK(wait_rx_active(backend));
  CHECK(n1_soft_uart_produce(backend, (const uint8_t *)"\nPS\r", 4u, 0u).code ==
        OS_OK);
  CHECK(n1_soft_uart_produce(backend, (const uint8_t *)"\n", 1u, 0u).code ==
        OS_OK);
  CHECK(os_uart_receive(uart, after_ms(2000), &lease).code == OS_OK);
  CHECK(os_uart_rx_get_view(lease, &rx_view).code == OS_OK);
  CHECK(rx_view.length == sizeof(packet) &&
        memcmp(rx_view.bytes, packet, sizeof(packet)) == 0 &&
        rx_view.delivery_mode == OS_UART_RX_DELIMITED_PACKET &&
        (rx_view.flags & OS_UART_RX_PACKET_COMPLETE) != 0u);
  CHECK(wait_rx_active(backend));
  puts("N1 RX damaged delimiter, cross-plan resync and split CRLF PASS");

  /* Explicit cancel + close waiting on active TX & held RX lease */
  submit_options.buffer_policy = OS_BUFFER_BORROW;
  CHECK(os_uart_submit(uart, borrowed, sizeof(borrowed), &submit_options,
                       on_tx_completion, &cb_ctx, &request).code == OS_OK);
  CHECK(wait_tx_active(backend));
  CHECK(os_request_cancel(request).code == OS_OK);
  CHECK(os_request_wait(request, after_ms(10), &base).code == OS_TIMEOUT);
  CHECK(os_device_close(unknown, after_ms(10)).code == OS_TIMEOUT);
  CHECK(backend->tx_stop_requested != 0u && backend->rx_stop_requested != 0u);
  CHECK(n1_soft_uart_finish_tx(backend).code == OS_OK);
  CHECK(n1_soft_uart_finish_rx_stop(backend).code == OS_OK);
  CHECK(os_request_wait(request, after_ms(2000), &base).code == OS_OK);
  CHECK(base.completion.result.code == OS_CANCELLED);
  CHECK(os_request_wait_callbacks(request, after_ms(2000)).code == OS_OK);
  CHECK(os_request_release(request).code == OS_OK);
  CHECK(os_device_close(unknown, after_ms(10)).code == OS_TIMEOUT);
  CHECK(os_uart_release_rx(lease).code == OS_OK);
  CHECK(os_device_close(unknown, after_ms(2000)).code == OS_OK);

  CHECK(InterlockedCompareExchange(&g_context_error, 0, 0) == 0);
  CHECK(InterlockedCompareExchange(&g_completion_count, 0, 0) == 3);
  InterlockedExchange(&cb_ctx.live, 0);
  CHECK(os_uart_release(uart).code == OS_OK);
  CHECK(os_unknown_release(unknown).code == OS_OK);

  CHECK(check_raw_sink(backend) == 0);
  if (rx_dma)
    {
      CHECK(check_rolling_rx(backend) == 0);
      /* 1 explicit reserve in 2d + exactly 4 session-level reserves across
       * 3c (with idle 0-byte reconfig!) + main + check_raw_sink (with 2 live
       * reconfigs!) + check_rolling_rx!
       */
      CHECK(n1_fixture_dma_reserve_count() == 5u);
    }

  CHECK(n1_fixture_dma_reserve_count() == n1_fixture_dma_release_count());

  printf("N1 Wave-A Clean Typed Core+UART (%s) ALL TESTS PASS\n",
         rx_dma ? "RX-DMA" : "PIO");
  return 0;
}
