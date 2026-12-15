#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <Windows.h>
#else
#  include <pthread.h>
#  include <unistd.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <nuttx/config.h>
#include <nuttx/irq.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/jpeg.h>
#include <nuttx/typed/backend/jpeg_storage.h>
#include <nuttx/typed/backend/surface.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/jpeg.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/surface.h>
#include <nuttx/typed/types.h>

#include <errno.h>
#include <host_fault_inject.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void host_set_interrupt_context(bool in_isr)
{
  g_host_in_isr = in_isr;
}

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

#ifdef _WIN32
typedef HANDLE test_thread_t;
typedef DWORD test_thread_ret_t;
#  define TEST_THREAD_CALL     WINAPI
#  define TEST_THREAD_RET_ZERO 0u

static bool test_thread_start(test_thread_t *t,
                              LPTHREAD_START_ROUTINE fn,
                              void *arg)
{
  *t = CreateThread(NULL, 0u, fn, arg, 0u, NULL);
  return *t != NULL;
}

static bool test_thread_join(test_thread_t t)
{
  DWORD r = WaitForSingleObject(t, 10000u);
  CloseHandle(t);
  return r == WAIT_OBJECT_0;
}

static void test_sleep_ms(uint32_t ms)
{
  Sleep(ms);
}
#else
typedef pthread_t test_thread_t;
typedef void *test_thread_ret_t;
#  define TEST_THREAD_CALL
#  define TEST_THREAD_RET_ZERO NULL

static bool test_thread_start(test_thread_t *t,
                              void *(*fn)(void *),
                              void *arg)
{
  return pthread_create(t, NULL, fn, arg) == 0;
}

static bool test_thread_join(test_thread_t t)
{
  return pthread_join(t, NULL) == 0;
}

static void test_sleep_ms(uint32_t ms)
{
  usleep((useconds_t)ms * 1000u);
}
#endif

#define MASTER_JPEG 5u
#define CACHE_LINE  32u
#define DMA_OFFSET  ((uintptr_t)0x10000000u)

#define ALL_COLOR_FMTS \
  (OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB888) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_XRGB8888) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ARGB8888) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ARGB1555) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ARGB4444) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_BGR888) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_XBGR8888) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ABGR8888))

#define FULL_MCU_CAPS \
  ((uint32_t)OS_JPEG_CAP_DECODE | \
   (uint32_t)OS_JPEG_CAP_ENCODE | \
   (uint32_t)OS_JPEG_CAP_CHROMA_420 | \
   (uint32_t)OS_JPEG_CAP_CHROMA_422 | \
   (uint32_t)OS_JPEG_CAP_CHROMA_444 | \
   (uint32_t)OS_JPEG_CAP_CHROMA_GRAY | \
   (uint32_t)OS_JPEG_CAP_MJPEG_AUTO_DHT | \
   (uint32_t)OS_JPEG_CAP_RESTART_MARKERS)

/* =========================================================================
 * Simulated Memory Windows & Cache Telemetry
 * =========================================================================
 */

static _Alignas(64) uint8_t g_wb_heap[131072];
static _Alignas(64) uint8_t g_wb_ext[65536];
static _Alignas(64) uint8_t g_flash_ro[16384];
static _Alignas(64) uint8_t g_cpu_only[16384];

typedef struct cache_log_state
{
  uint32_t clean_calls;
  uint32_t inv_calls;
  uint32_t ci_calls;
} cache_log_state;

static cache_log_state g_clog;

static void clog_reset(void)
{
  memset(&g_clog, 0, sizeof(g_clog));
}

static void sim_clean(uintptr_t addr, size_t len)
{
  (void)addr;
  (void)len;
  g_clog.clean_calls++;
}

static void sim_inv(uintptr_t addr, size_t len)
{
  (void)addr;
  (void)len;
  g_clog.inv_calls++;
}

static void sim_ci(uintptr_t addr, size_t len)
{
  (void)addr;
  (void)len;
  g_clog.ci_calls++;
}

static const os_cache_ops g_cache_ops =
{
  .clean = sim_clean,
  .invalidate = sim_inv,
  .clean_invalidate = sim_ci
};

static int setup_topology(void)
{
  static os_memory_window wins[4];
  static os_dma_heap_desc heaps[1];
  os_memory_topology topo;
  uint64_t jpeg_mask = (UINT64_C(1) << OS_DMA_MASTER_CPU) |
                       (UINT64_C(1) << MASTER_JPEG);

  os_dma_reset();
  clog_reset();
  memset(wins, 0, sizeof(wins));
  memset(heaps, 0, sizeof(heaps));
  memset(&topo, 0, sizeof(topo));

  wins[0].name = "WB_HEAP";
  wins[0].cpu_base = (uintptr_t)g_wb_heap;
  wins[0].dma_base = (uintptr_t)g_wb_heap + DMA_OFFSET;
  wins[0].size = sizeof(g_wb_heap);
  wins[0].master_mask = jpeg_mask;
  wins[0].access = OS_MEMORY_ACCESS_RW;
  wins[0].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  wins[0].cache_line_bytes = CACHE_LINE;

  wins[1].name = "WB_EXT";
  wins[1].cpu_base = (uintptr_t)g_wb_ext;
  wins[1].dma_base = (uintptr_t)g_wb_ext + DMA_OFFSET;
  wins[1].size = sizeof(g_wb_ext);
  wins[1].master_mask = jpeg_mask;
  wins[1].access = OS_MEMORY_ACCESS_RW;
  wins[1].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  wins[1].cache_line_bytes = CACHE_LINE;

  wins[2].name = "FLASH_RO";
  wins[2].cpu_base = (uintptr_t)g_flash_ro;
  wins[2].dma_base = (uintptr_t)g_flash_ro + DMA_OFFSET;
  wins[2].size = sizeof(g_flash_ro);
  wins[2].master_mask = jpeg_mask;
  wins[2].access = OS_MEMORY_ACCESS_READ;
  wins[2].cache_policy = OS_CACHE_POLICY_NONE;
  wins[2].cache_line_bytes = 0u;

  wins[3].name = "CPU_ONLY";
  wins[3].cpu_base = (uintptr_t)g_cpu_only;
  wins[3].dma_base = (uintptr_t)g_cpu_only;
  wins[3].size = sizeof(g_cpu_only);
  wins[3].master_mask = (UINT64_C(1) << OS_DMA_MASTER_CPU);
  wins[3].access = OS_MEMORY_ACCESS_RW;
  wins[3].cache_policy = OS_CACHE_POLICY_NONE;
  wins[3].cache_line_bytes = 0u;

  heaps[0].name = "main_heap";
  heaps[0].cpu_base = (uintptr_t)g_wb_heap;
  heaps[0].dma_base = (uintptr_t)g_wb_heap + DMA_OFFSET;
  heaps[0].size = sizeof(g_wb_heap);
  heaps[0].master_mask = jpeg_mask;
  heaps[0].preference = OS_DMA_HEAP_ONCHIP_FAST;

  topo.windows = wins;
  topo.window_count = 4u;
  topo.heaps = heaps;
  topo.heap_count = 1u;
  topo.cache_ops = &g_cache_ops;

  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
  return 0;
}

/* =========================================================================
 * Synthetic Valid JPEG Builder (Stores Raw MCU Payload After SOS For Mock)
 * =========================================================================
 */

typedef struct jpeg_builder
{
  uint8_t *buf;
  size_t   cap;
  size_t   len;
} jpeg_builder;

static void jb_init(jpeg_builder *jb, uint8_t *buf, size_t cap)
{
  jb->buf = buf;
  jb->cap = cap;
  jb->len = 0u;
}

static void jb_u8(jpeg_builder *jb, uint8_t v)
{
  if (jb->len < jb->cap)
    {
      jb->buf[jb->len++] = v;
    }
}

static void jb_be16(jpeg_builder *jb, uint16_t v)
{
  jb_u8(jb, (uint8_t)(v >> 8));
  jb_u8(jb, (uint8_t)(v & 0xFFu));
}

static void jb_bytes(jpeg_builder *jb, const uint8_t *p, size_t n)
{
  if (jb->len + n <= jb->cap)
    {
      memcpy(&jb->buf[jb->len], p, n);
      jb->len += n;
    }
}

static size_t build_test_jpeg(uint8_t *out,
                              size_t cap,
                              uint16_t width,
                              uint16_t height,
                              os_jpeg_chroma chroma,
                              uint8_t sof_marker,
                              bool with_jfif,
                              bool with_exif,
                              bool with_dqt,
                              bool dqt_16bit,
                              bool with_dht,
                              uint16_t dri,
                              const uint8_t *payload,
                              size_t payload_len,
                              size_t *out_sos_off)
{
  jpeg_builder jb;
  uint8_t nf = (chroma == OS_JPEG_CHROMA_GRAY) ? 1u : 3u;
  uint8_t h0 = (chroma == OS_JPEG_CHROMA_420 || chroma == OS_JPEG_CHROMA_422) ? 2u : 1u;
  uint8_t v0 = (chroma == OS_JPEG_CHROMA_420) ? 2u : 1u;
  uint8_t dummy_dqt[128];
  uint8_t dummy_dht_counts[16];
  uint8_t dummy_payload[2] = { 0x12u, 0x34u };

  memset(dummy_dqt, 16, sizeof(dummy_dqt));
  memset(dummy_dht_counts, 0, sizeof(dummy_dht_counts));
  dummy_dht_counts[0] = 1u;

  jb_init(&jb, out, cap);
  jb_u8(&jb, 0xFFu);
  jb_u8(&jb, 0xD8u);

  if (with_jfif)
    {
      const uint8_t jfif[14] =
      {
        'J', 'F', 'I', 'F', 0u, 1u, 1u, 0u, 0u, 1u, 0u, 1u, 0u, 0u
      };
      jb_u8(&jb, 0xFFu);
      jb_u8(&jb, 0xE0u);
      jb_be16(&jb, 16u);
      jb_bytes(&jb, jfif, sizeof(jfif));
    }

  if (with_exif)
    {
      const uint8_t exif[6] = { 'E', 'x', 'i', 'f', 0u, 0u };
      jb_u8(&jb, 0xFFu);
      jb_u8(&jb, 0xE1u);
      jb_be16(&jb, 8u);
      jb_bytes(&jb, exif, sizeof(exif));
    }

  if (with_dqt)
    {
      size_t qbytes = dqt_16bit ? 128u : 64u;
      jb_u8(&jb, 0xFFu);
      jb_u8(&jb, 0xDBu);
      jb_be16(&jb, (uint16_t)(2u + 1u + qbytes));
      jb_u8(&jb, dqt_16bit ? 0x10u : 0x00u);
      jb_bytes(&jb, dummy_dqt, qbytes);
    }

  if (dri > 0u)
    {
      jb_u8(&jb, 0xFFu);
      jb_u8(&jb, 0xDDu);
      jb_be16(&jb, 4u);
      jb_be16(&jb, dri);
    }

  /* SOF */
  jb_u8(&jb, 0xFFu);
  jb_u8(&jb, sof_marker);
  jb_be16(&jb, (uint16_t)(8u + 3u * nf));
  jb_u8(&jb, 8u);
  jb_be16(&jb, height);
  jb_be16(&jb, width);
  jb_u8(&jb, nf);
  jb_u8(&jb, 1u);
  jb_u8(&jb, (uint8_t)((h0 << 4) | v0));
  jb_u8(&jb, 0u);
  if (nf == 3u)
    {
      jb_u8(&jb, 2u);
      jb_u8(&jb, 0x11u);
      jb_u8(&jb, 0u);
      jb_u8(&jb, 3u);
      jb_u8(&jb, 0x11u);
      jb_u8(&jb, 0u);
    }

  if (with_dht)
    {
      uint8_t tbl_count = (nf == 3u) ? 4u : 2u;
      jb_u8(&jb, 0xFFu);
      jb_u8(&jb, 0xC4u);
      jb_be16(&jb, (uint16_t)(2u + 18u * tbl_count));
      jb_u8(&jb, 0x00u); /* DC table 0 */
      jb_bytes(&jb, dummy_dht_counts, 16u);
      jb_u8(&jb, 0x00u);
      jb_u8(&jb, 0x10u); /* AC table 0 */
      jb_bytes(&jb, dummy_dht_counts, 16u);
      jb_u8(&jb, 0x00u);
      if (nf == 3u)
        {
          jb_u8(&jb, 0x01u); /* DC table 1 */
          jb_bytes(&jb, dummy_dht_counts, 16u);
          jb_u8(&jb, 0x00u);
          jb_u8(&jb, 0x11u); /* AC table 1 */
          jb_bytes(&jb, dummy_dht_counts, 16u);
          jb_u8(&jb, 0x00u);
        }
    }

  /* SOS */
  if (out_sos_off != NULL)
    {
      *out_sos_off = jb.len;
    }
  jb_u8(&jb, 0xFFu);
  jb_u8(&jb, 0xDAu);
  if (sof_marker == 0xC2u)
    {
      /* Progressive DC-only scan (Ns=1, Ss=0, Se=0 -> single_scan_baseline_ok=false) */
      jb_be16(&jb, 8u);
      jb_u8(&jb, 1u);
      jb_u8(&jb, 1u);
      jb_u8(&jb, 0x00u);
      jb_u8(&jb, 0u);
      jb_u8(&jb, 0u);
      jb_u8(&jb, 0u);
    }
  else
    {
      jb_be16(&jb, (uint16_t)(6u + 2u * nf));
      jb_u8(&jb, nf);
      jb_u8(&jb, 1u);
      jb_u8(&jb, 0x00u);
      if (nf == 3u)
        {
          jb_u8(&jb, 2u);
          jb_u8(&jb, 0x11u);
          jb_u8(&jb, 3u);
          jb_u8(&jb, 0x11u);
        }
      jb_u8(&jb, 0u);
      jb_u8(&jb, 63u);
      jb_u8(&jb, 0u);
    }

  if (payload != NULL && payload_len > 0u)
    {
      jb_bytes(&jb, payload, payload_len);
    }
  else
    {
      jb_bytes(&jb, dummy_payload, sizeof(dummy_payload));
    }

  /* EOI */
  jb_u8(&jb, 0xFFu);
  jb_u8(&jb, 0xD9u);
  return jb.len;
}

/* =========================================================================
 * Dual-Mode Mock Backend (MCU_YCBCR + DIRECT_RGB)
 * =========================================================================
 */

typedef struct mock_jpeg_backend
{
  os_jpeg_backend base;

  uint32_t session_open_calls;
  uint32_t session_open_ok_calls;
  uint32_t session_close_calls;
  uint32_t decode_calls;
  uint32_t encode_calls;
  uint32_t signal_abort_calls;
  uint32_t abort_hw_calls;
  uint32_t lifecycle_seq_count;
  uint8_t  lifecycle_seq[16];

  /* Observed request fields */
  size_t          last_sos_offset;
  bool            last_inject_dht;
  uint8_t         last_quality;
  os_jpeg_chroma  last_chroma;
  uintptr_t       last_bus_addr;
  uint32_t        last_stride;
  uint16_t        last_img_w;
  uint16_t        last_img_h;
  uint16_t        last_copy_w;
  uint16_t        last_copy_h;

  /* Behavioral hooks */
  bool            drop_last_mcu;
  bool            fail_abort_hw;
  bool            fail_session_open;
  bool            saw_faulted_in_session_close;
  bool            saw_cancelled_in_job;
  bool            check_dst_mapped_in_abort;
  os_surface     *watch_dst;
  bool            abort_saw_dst_mapped;
  bool            ignore_cancel_until_release;

  /* Blocking / synchronization for multi-session & abort tests */
  bool            block_in_decode;
  bool            hold_signal_abort;
  sem_t           entered_sem;
  sem_t           gate_sem;
  sem_t           sig_abort_entered_sem;
  sem_t           sig_abort_release_sem;
  bool            sems_init;
  bool            sig_abort_sems_init;

  /* Raw MCU capture buffer for encode -> decode lossless MCU loopback */
  uint8_t        *captured_mcus;
  size_t          captured_mcu_bytes;
  size_t          captured_mcu_cap;
  bool            raw_mcu_stream_mode; /* SOS payload contains raw MCU bytes */
} mock_jpeg_backend;

static uint32_t mock_mcu_bytes(os_jpeg_chroma c)
{
  switch (c)
    {
      case OS_JPEG_CHROMA_420:  return 384u;
      case OS_JPEG_CHROMA_422:  return 256u;
      case OS_JPEG_CHROMA_444:  return 192u;
      case OS_JPEG_CHROMA_GRAY: return 64u;
      default:                  return 0u;
    }
}

static void mock_record_lifecycle(mock_jpeg_backend *m, uint8_t ev)
{
  if (m->lifecycle_seq_count < 16u)
    {
      m->lifecycle_seq[m->lifecycle_seq_count++] = ev;
    }
}

static os_result mock_session_open(os_jpeg_backend *b)
{
  mock_jpeg_backend *m = OS_CONTAINER_OF(b, mock_jpeg_backend, base);
  m->session_open_calls++;
  mock_record_lifecycle(m, 1u);
  if (m->fail_session_open)
    {
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_JPEG, 0u, 0u };
    }
  m->session_open_ok_calls++;
  return OS_RESULT_OK;
}

static void mock_session_close(os_jpeg_backend *b)
{
  mock_jpeg_backend *m = OS_CONTAINER_OF(b, mock_jpeg_backend, base);
  m->session_close_calls++;
  mock_record_lifecycle(m, 2u);
  if (b->owner != NULL)
    {
      m->saw_faulted_in_session_close = b->owner->faulted;
    }
}

static void mock_signal_abort(os_jpeg_backend *b)
{
  mock_jpeg_backend *m = OS_CONTAINER_OF(b, mock_jpeg_backend, base);
  m->signal_abort_calls++;
  if (m->hold_signal_abort && m->sig_abort_sems_init)
    {
      (void)nxsem_post(&m->sig_abort_entered_sem);
      (void)nxsem_wait(&m->sig_abort_release_sem);
    }
  if (m->sems_init && !m->ignore_cancel_until_release)
    {
      (void)nxsem_post(&m->gate_sem);
    }
}

static os_result mock_abort_hw(os_jpeg_backend *b)
{
  mock_jpeg_backend *m = OS_CONTAINER_OF(b, mock_jpeg_backend, base);
  m->abort_hw_calls++;
  mock_record_lifecycle(m, 3u);
  if (m->check_dst_mapped_in_abort && m->watch_dst != NULL)
    {
      m->abort_saw_dst_mapped = (m->watch_dst->_map_state == OS_SURFACE_MAP_STATE_RW);
    }
  if (m->fail_abort_hw)
    {
      return (os_result){ OS_TIMEOUT, OS_DOMAIN_JPEG, 0u, OS_JPEG_ERR_ABORT_TIMEOUT };
    }
  return OS_RESULT_OK;
}

static os_result mock_decode_mcu(os_jpeg_backend *b,
                                 const os_jpeg_decode_mcu_req *req,
                                 os_jpeg_mcu_consumer *consumer,
                                 os_deadline deadline)
{
  mock_jpeg_backend *m = OS_CONTAINER_OF(b, mock_jpeg_backend, base);
  uint32_t mcu_sz = mock_mcu_bytes(req->chroma);
  uint32_t mcu_w = (req->chroma == OS_JPEG_CHROMA_420 || req->chroma == OS_JPEG_CHROMA_422) ? 16u : 8u;
  uint32_t mcu_h = (req->chroma == OS_JPEG_CHROMA_420) ? 16u : 8u;
  uint32_t cols = ((uint32_t)req->width + mcu_w - 1u) / mcu_w;
  uint32_t rows = ((uint32_t)req->height + mcu_h - 1u) / mcu_h;
  uint32_t total = cols * rows;
  uint32_t deliver;
  uint32_t i;

  (void)deadline;
  m->decode_calls++;
  m->last_sos_offset = req->sos_offset;
  m->last_inject_dht = req->inject_dht;
  m->last_chroma = req->chroma;
  m->last_img_w = req->width;
  m->last_img_h = req->height;

  if (m->block_in_decode && m->sems_init)
    {
      (void)nxsem_post(&m->entered_sem);
      (void)nxsem_wait(&m->gate_sem);
    }

  if (os_jpeg_backend_is_cancelled(b))
    {
      m->saw_cancelled_in_job = true;
      return (os_result){ OS_CANCELLED, OS_DOMAIN_JPEG, 0u, 0u };
    }

  deliver = (m->drop_last_mcu && total > 0u) ? (total - 1u) : total;

  if (m->raw_mcu_stream_mode)
    {
      /* Extract raw MCU bytes located directly after SOS header (before trailing EOI). */
      size_t sos_len = ((size_t)req->src[req->sos_offset + 2u] << 8) |
                       (size_t)req->src[req->sos_offset + 3u];
      size_t pay_off = req->sos_offset + 2u + sos_len;
      size_t pay_len = (req->src_len >= pay_off + 2u) ? (req->src_len - pay_off - 2u) : 0u;
      size_t need = (size_t)deliver * (size_t)mcu_sz;
      size_t chunk_cap = m->base.info.mcu_buf_bytes;
      size_t sent = 0u;

      if (pay_len < need)
        {
          return (os_result){ OS_IO_ERROR, OS_DOMAIN_JPEG, 0u, OS_JPEG_ERR_TRUNCATED };
        }

      while (sent < need)
        {
          size_t rem = need - sent;
          uint32_t n = (rem > chunk_cap) ? (uint32_t)chunk_cap : (uint32_t)rem;
          os_result r = consumer->on_mcu_chunk(consumer, req->src + pay_off + sent, n);
          if (r.code != OS_OK)
            {
              return r;
            }
          sent += n;
        }
      return OS_RESULT_OK;
    }

  /* Default synthetic fill: deterministic per-MCU gray/color blocks */
  {
    uint8_t mcu[384];
    for (i = 0u; i < deliver; i++)
      {
        uint8_t yv = (uint8_t)((i * 17u + 32u) & 0xFFu);
        memset(mcu, 128, sizeof(mcu));
        if (req->chroma == OS_JPEG_CHROMA_420)
          {
            memset(mcu, yv, 256u);
          }
        else if (req->chroma == OS_JPEG_CHROMA_422)
          {
            memset(mcu, yv, 128u);
          }
        else
          {
            memset(mcu, yv, 64u);
          }
        os_result r = consumer->on_mcu_chunk(consumer, mcu, mcu_sz);
        if (r.code != OS_OK)
          {
            return r;
          }
      }
  }

  return OS_RESULT_OK;
}

static os_result mock_encode_mcu(os_jpeg_backend *b,
                                 const os_jpeg_encode_mcu_req *req,
                                 os_jpeg_mcu_producer *producer,
                                 size_t *out_len,
                                 os_deadline deadline)
{
  mock_jpeg_backend *m = OS_CONTAINER_OF(b, mock_jpeg_backend, base);
  uint8_t staging[768];
  size_t total_mcu_bytes = 0u;
  size_t jpeg_len;

  (void)deadline;
  m->encode_calls++;
  m->last_quality = req->quality;
  m->last_chroma = req->chroma;
  m->last_img_w = req->width;
  m->last_img_h = req->height;
  m->captured_mcu_bytes = 0u;

  for (;;)
    {
      uint32_t produced = 0u;
      os_result r = producer->fill_mcu_chunk(producer, staging, sizeof(staging), &produced);
      if (r.code != OS_OK)
        {
          return r;
        }
      if (produced == 0u)
        {
          break;
        }
      if (m->captured_mcus != NULL &&
          total_mcu_bytes + produced <= m->captured_mcu_cap)
        {
          memcpy(m->captured_mcus + total_mcu_bytes, staging, produced);
        }
      total_mcu_bytes += produced;
    }

  m->captured_mcu_bytes = total_mcu_bytes;

  /* Wrap captured MCU bytes (or dummy payload if capture disabled) in valid SOF0 JPEG */
  {
    const uint8_t *pay_ptr = (m->captured_mcus != NULL) ? m->captured_mcus : NULL;
    size_t pay_len = (m->captured_mcus != NULL) ? total_mcu_bytes : 0u;
    uint8_t hdr_probe[256];
    size_t hdr_only = build_test_jpeg(hdr_probe, sizeof(hdr_probe),
                                      req->width, req->height, req->chroma,
                                      0xC0u, true, false, true, false, true, 0u,
                                      NULL, 0u, NULL);
    size_t needed = (pay_len > 0u) ? ((hdr_only - 2u) + pay_len) : hdr_only;
    if (req->dst_cap < needed)
      {
        return (os_result){ OS_NO_MEMORY, OS_DOMAIN_JPEG, 0u, OS_JPEG_ERR_OUTPUT_TOO_SMALL };
      }

    jpeg_len = build_test_jpeg(req->dst, req->dst_cap,
                               req->width, req->height, req->chroma,
                               0xC0u, true, false, true, false, true, 0u,
                               pay_ptr, pay_len, NULL);
  }
  *out_len = jpeg_len;
  return OS_RESULT_OK;
}

static os_result mock_decode_rgb(os_jpeg_backend *b,
                                 const os_jpeg_decode_rgb_req *req,
                                 os_deadline deadline)
{
  mock_jpeg_backend *m = OS_CONTAINER_OF(b, mock_jpeg_backend, base);

  (void)deadline;
  m->decode_calls++;
  m->last_sos_offset = req->sos_offset;
  m->last_inject_dht = req->inject_dht;
  m->last_bus_addr = req->dst_bus_addr;
  m->last_stride = req->dst_stride_bytes;
  m->last_img_w = req->img_width;
  m->last_img_h = req->img_height;
  m->last_copy_w = req->copy_width;
  m->last_copy_h = req->copy_height;
  return OS_RESULT_OK;
}

static os_result mock_encode_rgb(os_jpeg_backend *b,
                                 const os_jpeg_encode_rgb_req *req,
                                 size_t *out_len,
                                 os_deadline deadline)
{
  mock_jpeg_backend *m = OS_CONTAINER_OF(b, mock_jpeg_backend, base);

  (void)deadline;
  m->encode_calls++;
  m->last_bus_addr = req->src_bus_addr;
  m->last_stride = req->src_stride_bytes;
  m->last_quality = req->quality;
  m->last_chroma = req->chroma;
  m->last_img_w = req->width;
  m->last_img_h = req->height;

  if (req->dst_cap < 4u)
    {
      return (os_result){ OS_NO_MEMORY, OS_DOMAIN_JPEG, 0u, OS_JPEG_ERR_OUTPUT_TOO_SMALL };
    }

  req->dst[0] = 0xFFu;
  req->dst[1] = 0xD8u;
  req->dst[2] = 0xFFu;
  req->dst[3] = 0xD9u;
  *out_len = 4u;
  return OS_RESULT_OK;
}

static const os_jpeg_backend_ops g_mcu_ops =
{
  .session_open  = mock_session_open,
  .session_close = mock_session_close,
  .decode_mcu    = mock_decode_mcu,
  .encode_mcu    = mock_encode_mcu,
  .signal_abort  = mock_signal_abort,
  .abort_hw      = mock_abort_hw
};

static const os_jpeg_backend_ops g_rgb_ops =
{
  .session_open  = mock_session_open,
  .session_close = mock_session_close,
  .decode_rgb    = mock_decode_rgb,
  .encode_rgb    = mock_encode_rgb,
  .signal_abort  = mock_signal_abort,
  .abort_hw      = mock_abort_hw
};

static os_jpeg_dev g_dev_storage;
static os_jpeg_family_config_t g_fcfg;
static os_device_desc g_dev_desc;
static mock_jpeg_backend g_mock;

static void init_mock_device(os_jpeg_backend_mode mode,
                             uint32_t caps,
                             uint16_t max_w,
                             uint16_t max_h)
{
  os_jpeg_family_reset();
  memset(&g_dev_storage, 0, sizeof(g_dev_storage));
  memset(&g_fcfg, 0, sizeof(g_fcfg));
  memset(&g_dev_desc, 0, sizeof(g_dev_desc));
  memset(&g_mock, 0, sizeof(g_mock));

  g_dev_desc.name = "jpeg0";
  g_dev_desc.family = OS_FAMILY_JPEG;
  g_dev_desc.state = OS_DEVICE_STATE_READY;
  g_dev_desc.runtime = (uint8_t *)&g_dev_storage;
  g_dev_desc.family_config = (uint8_t *)&g_fcfg;

  g_mock.base.mode = mode;
  g_mock.base.dma_master_id = MASTER_JPEG;
  g_mock.base.ops = (mode == OS_JPEG_BACKEND_MCU_YCBCR) ? &g_mcu_ops : &g_rgb_ops;
  g_mock.base.info.caps = caps;
  g_mock.base.info.supported_pixel_formats = ALL_COLOR_FMTS;
  g_mock.base.info.clock_hz = 240000000u;
  g_mock.base.info.mcu_buf_bytes = (mode == OS_JPEG_BACKEND_MCU_YCBCR) ? 12288u : 0u;
  g_mock.base.info.max_width = max_w;
  g_mock.base.info.max_height = max_h;
  g_mock.base.info.surface_align_bytes = 32u;
  g_mock.base.info.src_align_bytes = (mode == OS_JPEG_BACKEND_DIRECT_RGB) ? 4u : 0u;
}

/* =========================================================================
 * Test 1: Registration Invariants, Info/State & ISR Safety
 * =========================================================================
 */

static int test_registration_and_info(void)
{
  os_jpeg h = OS_JPEG_INVALID;
  os_jpeg_info info;
  os_jpeg_state st;
  os_result res;

  TEST_CHECK(setup_topology() == 0);

  /* Reject A8 in supported_pixel_formats */
  init_mock_device(OS_JPEG_BACKEND_MCU_YCBCR, FULL_MCU_CAPS, 4096u, 4096u);
  g_mock.base.info.supported_pixel_formats |= OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_A8);
  TEST_CHECK(os_jpeg_register_device(&g_dev_desc, &g_mock.base).code == OS_CONFIG_CONFLICT);

  /* Reject non-768-multiple mcu_buf_bytes */
  init_mock_device(OS_JPEG_BACKEND_MCU_YCBCR, FULL_MCU_CAPS, 4096u, 4096u);
  g_mock.base.info.mcu_buf_bytes = 1024u;
  TEST_CHECK(os_jpeg_register_device(&g_dev_desc, &g_mock.base).code == OS_CONFIG_CONFLICT);

  /* Reject MCU_YCBCR advertising DIRECT_RGB_DMA */
  init_mock_device(OS_JPEG_BACKEND_MCU_YCBCR,
                   FULL_MCU_CAPS | OS_JPEG_CAP_DIRECT_RGB_DMA, 4096u, 4096u);
  TEST_CHECK(os_jpeg_register_device(&g_dev_desc, &g_mock.base).code == OS_CONFIG_CONFLICT);

  /* Valid MCU_YCBCR registration forces CAP_SUBRECT_CLIP and src_align_bytes=1 */
  init_mock_device(OS_JPEG_BACKEND_MCU_YCBCR, FULL_MCU_CAPS, 65535u, 65535u);
  TEST_CHECK(os_jpeg_register_device(&g_dev_desc, &g_mock.base).code == OS_OK);

  /* Open in ISR rejected */
  host_set_interrupt_context(true);
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h).code == OS_INVALID_CONTEXT);
  host_set_interrupt_context(false);

  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h).code == OS_OK);
  TEST_CHECK(h.v != 0u);
  TEST_CHECK(g_mock.session_open_calls == 1u);

  /* get_info and get_state are ISR-safe */
  host_set_interrupt_context(true);
  res = os_jpeg_get_info(h, &info);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK((info.caps & OS_JPEG_CAP_SUBRECT_CLIP) != 0u);
  TEST_CHECK((info.caps & OS_JPEG_CAP_DIRECT_RGB_DMA) == 0u);
  TEST_CHECK(info.src_align_bytes == 1u);
  TEST_CHECK(info.surface_align_bytes == CACHE_LINE);
  TEST_CHECK(info.mcu_buf_bytes == 12288u);
  TEST_CHECK(info.max_width == 65535u && info.max_height == 65535u);

  res = os_jpeg_get_state(h, &st);
  TEST_CHECK(res.code == OS_OK);
  TEST_CHECK(st.open_sessions == 1u && !st.busy && !st.faulted);
  host_set_interrupt_context(false);

  /* surface_alloc rejects A8 and zero dims */
  {
    os_surface surf;
    os_surface_spec bad_a8 = { 16u, 16u, OS_PIXEL_FMT_A8 };
    os_surface_spec bad_zero = { 0u, 16u, OS_PIXEL_FMT_RGB565 };
    os_surface_spec ok_spec = { 32u, 16u, OS_PIXEL_FMT_RGB565 };

    res = os_jpeg_surface_alloc(h, &bad_a8, OS_DMA_ALLOC_FAST, &surf);
    TEST_CHECK(res.code == OS_UNSUPPORTED);
    TEST_CHECK(os_jpeg_result_detail(res) == OS_JPEG_ERR_FORMAT_UNSUPPORTED);

    res = os_jpeg_surface_alloc(h, &bad_zero, OS_DMA_ALLOC_FAST, &surf);
    TEST_CHECK(res.code == OS_INVALID_ARGUMENT);

    res = os_jpeg_surface_alloc(h, &ok_spec, OS_DMA_ALLOC_FAST, &surf);
    TEST_CHECK(res.code == OS_OK);
    TEST_CHECK((surf.flags & OS_SURFACE_DEVICE_MANAGED) == 0u);
    TEST_CHECK(os_surface_free(&surf).code == OS_OK);
  }

  TEST_CHECK(os_jpeg_close(h, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(g_mock.session_close_calls == 1u);
  /* Stale handle rejected */
  TEST_CHECK(os_jpeg_get_info(h, &info).code == OS_NOT_FOUND);
  return 0;
}

/* =========================================================================
 * Test 2: Pure-C Header Parser Full Matrix (including Gate A P3-1)
 * =========================================================================
 */

static int test_header_parser_matrix(void)
{
  uint8_t buf[512];
  os_jpeg h = OS_JPEG_INVALID;
  os_jpeg_image_info img;
  os_surface dst;
  os_surface_spec spec = { 32u, 32u, OS_PIXEL_FMT_RGB888 };
  size_t len;
  size_t sos_off = 0u;
  os_result res;

  TEST_CHECK(setup_topology() == 0);
  init_mock_device(OS_JPEG_BACKEND_MCU_YCBCR, FULL_MCU_CAPS, 1024u, 768u);
  TEST_CHECK(os_jpeg_register_device(&g_dev_desc, &g_mock.base).code == OS_OK);
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h).code == OS_OK);
  TEST_CHECK(os_jpeg_surface_alloc(h, &spec, OS_DMA_ALLOC_FAST, &dst).code == OS_OK);

  /* Valid baseline 4:2:0 / 4:2:2 / 4:4:4 / GRAY with JFIF + EXIF + DRI */
  {
    const os_jpeg_chroma chromas[4] =
    {
      OS_JPEG_CHROMA_420, OS_JPEG_CHROMA_422,
      OS_JPEG_CHROMA_444, OS_JPEG_CHROMA_GRAY
    };
    uint32_t i;
    for (i = 0u; i < 4u; i++)
      {
        len = build_test_jpeg(buf, sizeof(buf), 32u, 16u, chromas[i],
                              0xC0u, true, true, true, false, true, 8u,
                              NULL, 0u, &sos_off);
        host_set_interrupt_context(true);
        res = os_jpeg_probe(h, buf, len, &img);
        host_set_interrupt_context(false);
        TEST_CHECK(res.code == OS_OK);
        TEST_CHECK(img.width == 32u && img.height == 16u);
        TEST_CHECK(img.chroma == chromas[i]);
        TEST_CHECK(img.has_jfif && img.has_exif && img.has_dqt && img.has_dht);
        TEST_CHECK(img.restart_interval == 8u);
        TEST_CHECK(!img.progressive && img.hw_decodable);
      }
  }

  /* MJPEG without DHT -> hw_decodable=true and inject_dht=true on decode */
  len = build_test_jpeg(buf, sizeof(buf), 16u, 16u, OS_JPEG_CHROMA_420,
                        0xC0u, true, false, true, false, false, 0u,
                        NULL, 0u, &sos_off);
  TEST_CHECK(os_jpeg_probe(h, buf, len, &img).code == OS_OK);
  TEST_CHECK(!img.has_dht && img.hw_decodable);
  TEST_CHECK(os_jpeg_decode(h, buf, len, &dst, NULL, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(g_mock.last_inject_dht == true);
  TEST_CHECK(g_mock.last_sos_offset == sos_off);

  /* SOF2 Progressive without CAP_PROGRESSIVE_DEC: probe OK (hw_decodable=false),
   * decode returns OS_UNSUPPORTED / OS_JPEG_ERR_PROGRESSIVE.
   */
  len = build_test_jpeg(buf, sizeof(buf), 16u, 16u, OS_JPEG_CHROMA_420,
                        0xC2u, true, false, true, false, true, 0u,
                        NULL, 0u, NULL);
  TEST_CHECK(os_jpeg_probe(h, buf, len, &img).code == OS_OK);
  TEST_CHECK(img.progressive && !img.hw_decodable && img.sof_marker == 0xC2u);
  res = os_jpeg_decode(h, buf, len, &dst, NULL, OS_DEADLINE_INFINITE);
  TEST_CHECK(res.code == OS_UNSUPPORTED);
  TEST_CHECK(os_jpeg_result_detail(res) == OS_JPEG_ERR_PROGRESSIVE);

  /* 16-bit DQT (Pq==1): probe OK (hw_decodable=false), decode UNSUPPORTED_SOF */
  len = build_test_jpeg(buf, sizeof(buf), 16u, 16u, OS_JPEG_CHROMA_420,
                        0xC0u, false, false, true, true, true, 0u,
                        NULL, 0u, NULL);
  TEST_CHECK(os_jpeg_probe(h, buf, len, &img).code == OS_OK);
  TEST_CHECK(!img.hw_decodable);
  res = os_jpeg_decode(h, buf, len, &dst, NULL, OS_DEADLINE_INFINITE);
  TEST_CHECK(res.code == OS_UNSUPPORTED);
  TEST_CHECK(os_jpeg_result_detail(res) == OS_JPEG_ERR_UNSUPPORTED_SOF);

  /* Oversized image (> max_width=1024): probe hw_decodable=false,
   * decode returns OS_UNSUPPORTED / OS_JPEG_ERR_DIMENSION_EXCEEDED.
   */
  len = build_test_jpeg(buf, sizeof(buf), 2048u, 16u, OS_JPEG_CHROMA_420,
                        0xC0u, false, false, true, false, true, 0u,
                        NULL, 0u, NULL);
  TEST_CHECK(os_jpeg_probe(h, buf, len, &img).code == OS_OK);
  TEST_CHECK(!img.hw_decodable && img.width == 2048u);
  res = os_jpeg_decode(h, buf, len, &dst, NULL, OS_DEADLINE_INFINITE);
  TEST_CHECK(res.code == OS_UNSUPPORTED);
  TEST_CHECK(os_jpeg_result_detail(res) == OS_JPEG_ERR_DIMENSION_EXCEEDED);

  /* Non-interleaved multi-scan SOF0 (Ns=1 != components=3) */
  {
    uint8_t ms[256];
    jpeg_builder jb;
    uint8_t q[64];
    uint8_t dh[16];
    memset(q, 8, sizeof(q));
    memset(dh, 0, sizeof(dh));
    dh[0] = 1u;
    jb_init(&jb, ms, sizeof(ms));
    jb_u8(&jb, 0xFFu); jb_u8(&jb, 0xD8u);
    jb_u8(&jb, 0xFFu); jb_u8(&jb, 0xDBu); jb_be16(&jb, 67u); jb_u8(&jb, 0u); jb_bytes(&jb, q, 64u);
    jb_u8(&jb, 0xFFu); jb_u8(&jb, 0xC0u); jb_be16(&jb, 17u); jb_u8(&jb, 8u);
    jb_be16(&jb, 16u); jb_be16(&jb, 16u); jb_u8(&jb, 3u);
    jb_u8(&jb, 1u); jb_u8(&jb, 0x22u); jb_u8(&jb, 0u);
    jb_u8(&jb, 2u); jb_u8(&jb, 0x11u); jb_u8(&jb, 0u);
    jb_u8(&jb, 3u); jb_u8(&jb, 0x11u); jb_u8(&jb, 0u);
    jb_u8(&jb, 0xFFu); jb_u8(&jb, 0xC4u); jb_be16(&jb, 20u); jb_u8(&jb, 0u);
    jb_bytes(&jb, dh, 16u); jb_u8(&jb, 0u);
    jb_u8(&jb, 0xFFu); jb_u8(&jb, 0xDAu); jb_be16(&jb, 8u); jb_u8(&jb, 1u);
    jb_u8(&jb, 1u); jb_u8(&jb, 0x00u); jb_u8(&jb, 0u); jb_u8(&jb, 63u); jb_u8(&jb, 0u);
    jb_u8(&jb, 0x00u); jb_u8(&jb, 0xFFu); jb_u8(&jb, 0xD9u);

    TEST_CHECK(os_jpeg_probe(h, ms, jb.len, &img).code == OS_OK);
    TEST_CHECK(!img.hw_decodable);
    res = os_jpeg_decode(h, ms, jb.len, &dst, NULL, OS_DEADLINE_INFINITE);
    TEST_CHECK(res.code == OS_UNSUPPORTED);
    TEST_CHECK(os_jpeg_result_detail(res) == OS_JPEG_ERR_UNSUPPORTED_SOF);
  }

  /* Adobe APP14 transform=0 (RGB) rejected as hw_decodable=false */
  {
    uint8_t adobe[256];
    jpeg_builder jb;
    uint8_t q[64];
    const uint8_t app14[12] = { 'A', 'd', 'o', 'b', 'e', 0u, 100u, 0u, 0u, 0u, 0u, 0u };
    memset(q, 8, sizeof(q));
    jb_init(&jb, adobe, sizeof(adobe));
    jb_u8(&jb, 0xFFu); jb_u8(&jb, 0xD8u);
    jb_u8(&jb, 0xFFu); jb_u8(&jb, 0xEEu); jb_be16(&jb, 14u); jb_bytes(&jb, app14, 12u);
    jb_u8(&jb, 0xFFu); jb_u8(&jb, 0xDBu); jb_be16(&jb, 67u); jb_u8(&jb, 0u); jb_bytes(&jb, q, 64u);
    jb_u8(&jb, 0xFFu); jb_u8(&jb, 0xC0u); jb_be16(&jb, 17u); jb_u8(&jb, 8u);
    jb_be16(&jb, 16u); jb_be16(&jb, 16u); jb_u8(&jb, 3u);
    jb_u8(&jb, 1u); jb_u8(&jb, 0x11u); jb_u8(&jb, 0u);
    jb_u8(&jb, 2u); jb_u8(&jb, 0x11u); jb_u8(&jb, 0u);
    jb_u8(&jb, 3u); jb_u8(&jb, 0x11u); jb_u8(&jb, 0u);
    jb_u8(&jb, 0xFFu); jb_u8(&jb, 0xDAu); jb_be16(&jb, 12u); jb_u8(&jb, 3u);
    jb_u8(&jb, 1u); jb_u8(&jb, 0u); jb_u8(&jb, 2u); jb_u8(&jb, 0u); jb_u8(&jb, 3u); jb_u8(&jb, 0u);
    jb_u8(&jb, 0u); jb_u8(&jb, 63u); jb_u8(&jb, 0u);
    jb_u8(&jb, 0x55u); jb_u8(&jb, 0xFFu); jb_u8(&jb, 0xD9u);

    TEST_CHECK(os_jpeg_probe(h, adobe, jb.len, &img).code == OS_OK);
    TEST_CHECK(!img.hw_decodable);
  }

  /* Malformed headers: missing SOI, pre-SOS 0xFF 0x00, duplicate SOI, DNL height==0,
   * truncated SOS with 0 entropy bytes, out-of-bounds seg_len.
   */
  {
    const uint8_t bad_soi[4] = { 0x00u, 0xD8u, 0xFFu, 0xD9u };
    const uint8_t bad_stuff[6] = { 0xFFu, 0xD8u, 0xFFu, 0x00u, 0xFFu, 0xD9u };
    const uint8_t dup_soi[6] = { 0xFFu, 0xD8u, 0xFFu, 0xD8u, 0xFFu, 0xD9u };
    const uint8_t oob_len[8] = { 0xFFu, 0xD8u, 0xFFu, 0xE0u, 0xFFu, 0xFFu, 0x00u, 0x00u };
    const uint8_t dnl_sof[15] =
    {
      0xFFu, 0xD8u, 0xFFu, 0xC0u, 0x00u, 0x0Bu, 8u, 0u, 0u, 0u, 16u, 1u, 1u, 0x11u, 0u
    };

    res = os_jpeg_probe(h, bad_soi, sizeof(bad_soi), &img);
    TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
               os_jpeg_result_detail(res) == OS_JPEG_ERR_BAD_HEADER);

    res = os_jpeg_probe(h, bad_stuff, sizeof(bad_stuff), &img);
    TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
               os_jpeg_result_detail(res) == OS_JPEG_ERR_BAD_HEADER);

    res = os_jpeg_probe(h, dup_soi, sizeof(dup_soi), &img);
    TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
               os_jpeg_result_detail(res) == OS_JPEG_ERR_BAD_HEADER);

    res = os_jpeg_probe(h, oob_len, sizeof(oob_len), &img);
    TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
               os_jpeg_result_detail(res) == OS_JPEG_ERR_TRUNCATED);

    res = os_jpeg_probe(h, dnl_sof, sizeof(dnl_sof), &img);
    TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
               os_jpeg_result_detail(res) == OS_JPEG_ERR_UNSUPPORTED_SOF);
  }

  /* Truncated SOS (no entropy byte after SOS header) */
  len = build_test_jpeg(buf, sizeof(buf), 16u, 16u, OS_JPEG_CHROMA_420,
                        0xC0u, false, false, true, false, true, 0u,
                        NULL, 0u, &sos_off);
  res = os_jpeg_probe(h, buf, sos_off + 2u + 12u, &img);
  TEST_CHECK(res.code == OS_INVALID_ARGUMENT &&
             os_jpeg_result_detail(res) == OS_JPEG_ERR_TRUNCATED);

  TEST_CHECK(os_surface_free(&dst).code == OS_OK);
  TEST_CHECK(os_jpeg_close(h, OS_DEADLINE_INFINITE).code == OS_OK);

  /* Gate A P3-1 verification: backend WITH OS_JPEG_CAP_PROGRESSIVE_DEC MUST
   * report hw_decodable=true for valid SOF2 progressive even though
   * single_scan_baseline_ok == false (Ns=1, Ss=0, Se=0).
   */
  init_mock_device(OS_JPEG_BACKEND_MCU_YCBCR,
                   FULL_MCU_CAPS | OS_JPEG_CAP_PROGRESSIVE_DEC, 1024u, 768u);
  TEST_CHECK(os_jpeg_register_device(&g_dev_desc, &g_mock.base).code == OS_OK);
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h).code == OS_OK);

  len = build_test_jpeg(buf, sizeof(buf), 16u, 16u, OS_JPEG_CHROMA_420,
                        0xC2u, true, false, true, false, true, 0u,
                        NULL, 0u, NULL);
  TEST_CHECK(os_jpeg_probe(h, buf, len, &img).code == OS_OK);
  TEST_CHECK(img.progressive == true);
  TEST_CHECK(img.hw_decodable == true);

  TEST_CHECK(os_jpeg_close(h, OS_DEADLINE_INFINITE).code == OS_OK);
  return 0;
}

/* =========================================================================
 * Test 3: BT.601 Accuracy, Clamping (Zero 256->0 Wraparound), All 4x9 Matrix,
 *         Odd Dimensions & clip_to_dst Underflow-Proof OOB Safety
 * =========================================================================
 */

static void write_test_rgb888(uint8_t *p, uint8_t r, uint8_t g, uint8_t b)
{
  p[0] = b;
  p[1] = g;
  p[2] = r;
}

static void write_test_pixel(uint8_t *p, os_pixel_format fmt,
                             uint8_t r, uint8_t g, uint8_t b)
{
  uint16_t v16;
  switch (fmt)
    {
      case OS_PIXEL_FMT_RGB565:
        v16 = (uint16_t)((((uint16_t)r & 0xF8u) << 8) |
                         (((uint16_t)g & 0xFCu) << 3) | ((uint16_t)b >> 3));
        p[0] = (uint8_t)v16;
        p[1] = (uint8_t)(v16 >> 8);
        break;
      case OS_PIXEL_FMT_RGB888:
        p[0] = b; p[1] = g; p[2] = r;
        break;
      case OS_PIXEL_FMT_BGR888:
        p[0] = r; p[1] = g; p[2] = b;
        break;
      case OS_PIXEL_FMT_XRGB8888:
      case OS_PIXEL_FMT_ARGB8888:
        p[0] = b; p[1] = g; p[2] = r; p[3] = 0x12u; /* non-opaque to verify decode writes 0xFF */
        break;
      case OS_PIXEL_FMT_XBGR8888:
      case OS_PIXEL_FMT_ABGR8888:
        p[0] = r; p[1] = g; p[2] = b; p[3] = 0x34u;
        break;
      case OS_PIXEL_FMT_ARGB1555:
        v16 = (uint16_t)((((uint16_t)r & 0xF8u) << 7) |
                         (((uint16_t)g & 0xF8u) << 2) | ((uint16_t)b >> 3));
        p[0] = (uint8_t)v16; p[1] = (uint8_t)(v16 >> 8);
        break;
      case OS_PIXEL_FMT_ARGB4444:
        v16 = (uint16_t)((((uint16_t)r & 0xF0u) << 4) |
                         ((uint16_t)g & 0xF0u) | ((uint16_t)b >> 4));
        p[0] = (uint8_t)v16; p[1] = (uint8_t)(v16 >> 8);
        break;
      default:
        break;
    }
}

static void read_test_pixel(const uint8_t *p, os_pixel_format fmt,
                            uint8_t *r, uint8_t *g, uint8_t *b, uint8_t *a)
{
  uint16_t v16;
  *a = 0xFFu;
  switch (fmt)
    {
      case OS_PIXEL_FMT_RGB565:
        v16 = (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
        *r = (uint8_t)((((v16 >> 11) & 0x1Fu) << 3) | (((v16 >> 11) & 0x1Fu) >> 2));
        *g = (uint8_t)((((v16 >> 5) & 0x3Fu) << 2) | (((v16 >> 5) & 0x3Fu) >> 4));
        *b = (uint8_t)(((v16 & 0x1Fu) << 3) | ((v16 & 0x1Fu) >> 2));
        break;
      case OS_PIXEL_FMT_RGB888:
        *b = p[0]; *g = p[1]; *r = p[2];
        break;
      case OS_PIXEL_FMT_BGR888:
        *r = p[0]; *g = p[1]; *b = p[2];
        break;
      case OS_PIXEL_FMT_XRGB8888:
      case OS_PIXEL_FMT_ARGB8888:
        *b = p[0]; *g = p[1]; *r = p[2]; *a = p[3];
        break;
      case OS_PIXEL_FMT_XBGR8888:
      case OS_PIXEL_FMT_ABGR8888:
        *r = p[0]; *g = p[1]; *b = p[2]; *a = p[3];
        break;
      case OS_PIXEL_FMT_ARGB1555:
        v16 = (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
        *a = (v16 & 0x8000u) ? 0xFFu : 0x00u;
        *r = (uint8_t)((((v16 >> 10) & 0x1Fu) << 3) | (((v16 >> 10) & 0x1Fu) >> 2));
        *g = (uint8_t)((((v16 >> 5) & 0x1Fu) << 3) | (((v16 >> 5) & 0x1Fu) >> 2));
        *b = (uint8_t)(((v16 & 0x1Fu) << 3) | ((v16 & 0x1Fu) >> 2));
        break;
      case OS_PIXEL_FMT_ARGB4444:
        v16 = (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
        *a = (uint8_t)((((v16 >> 12) & 0x0Fu) << 4) | ((v16 >> 12) & 0x0Fu));
        *r = (uint8_t)((((v16 >> 8) & 0x0Fu) << 4) | ((v16 >> 8) & 0x0Fu));
        *g = (uint8_t)((((v16 >> 4) & 0x0Fu) << 4) | ((v16 >> 4) & 0x0Fu));
        *b = (uint8_t)(((v16 & 0x0Fu) << 4) | (v16 & 0x0Fu));
        break;
      default:
        *r = *g = *b = 0u;
        break;
    }
}

static int abs_diff(uint8_t a, uint8_t b)
{
  return (a >= b) ? (int)(a - b) : (int)(b - a);
}

static int test_ycbcr_clamping_matrix_and_clip(void)
{
  static uint8_t mcu_cap[32768];
  static uint8_t jpeg_buf[33792];
  os_jpeg h = OS_JPEG_INVALID;
  os_surface src;
  os_surface dst;
  uint8_t *p = NULL;
  size_t out_len = 0u;
  os_jpeg_encode_opts eopts;
  os_result res;

  TEST_CHECK(setup_topology() == 0);
  init_mock_device(OS_JPEG_BACKEND_MCU_YCBCR, FULL_MCU_CAPS, 4096u, 4096u);
  g_mock.captured_mcus = mcu_cap;
  g_mock.captured_mcu_cap = sizeof(mcu_cap);
  g_mock.raw_mcu_stream_mode = true;
  TEST_CHECK(os_jpeg_register_device(&g_dev_desc, &g_mock.base).code == OS_OK);
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h).code == OS_OK);

  /* 1. Pure Red (255,0,0), Pure Blue (0,0,255), Pure Green (0,255,0), and all
   *    256 grayscale values (v,v,v) in 4:4:4: verify ZERO 256->0 wraparound and
   *    exact Cb=Cr=128 on all grays!
   */
  {
    os_surface_spec sp = { 16u, 16u, OS_PIXEL_FMT_RGB888 };
    uint32_t y;
    uint32_t x;
    TEST_CHECK(os_jpeg_surface_alloc(h, &sp, OS_DMA_ALLOC_FAST, &src).code == OS_OK);
    TEST_CHECK(os_surface_map_cpu(&src, OS_SURFACE_MAP_WRITE_DISCARD, &p).code == OS_OK);
    /* Fill 16x16 with all 256 gray levels */
    for (y = 0u; y < 16u; y++)
      {
        for (x = 0u; x < 16u; x++)
          {
            uint8_t v = (uint8_t)(y * 16u + x);
            write_test_rgb888(p + y * src.stride_bytes + x * 3u, v, v, v);
          }
      }
    TEST_CHECK(os_surface_unmap_cpu(&src).code == OS_OK);

    memset(&eopts, 0, sizeof(eopts));
    eopts.chroma = OS_JPEG_CHROMA_444;
    TEST_CHECK(os_jpeg_encode(h, &src, jpeg_buf, sizeof(jpeg_buf), &out_len,
                              &eopts, OS_DEADLINE_INFINITE).code == OS_OK);
    TEST_CHECK(g_mock.captured_mcu_bytes == 4u * 192u);
    /* Every single Cb and Cr sample across all 4 8x8 MCUs MUST be exact 128! */
    for (uint32_t m = 0u; m < 4u; m++)
      {
        const uint8_t *blk = mcu_cap + m * 192u;
        for (uint32_t k = 0u; k < 64u; k++)
          {
            TEST_CHECK(blk[64u + k] == 128u);
            TEST_CHECK(blk[128u + k] == 128u);
          }
      }

    /* Now test pure Red (255,0,0), pure Blue (0,0,255), pure Green (0,255,0) */
    TEST_CHECK(os_surface_map_cpu(&src, OS_SURFACE_MAP_WRITE_DISCARD, &p).code == OS_OK);
    write_test_rgb888(p + 0u * 3u, 255u, 0u, 0u);
    write_test_rgb888(p + 1u * 3u, 0u, 0u, 255u);
    write_test_rgb888(p + 2u * 3u, 0u, 255u, 0u);
    write_test_rgb888(p + 3u * 3u, 255u, 255u, 0u);
    write_test_rgb888(p + 4u * 3u, 0u, 255u, 255u);
    TEST_CHECK(os_surface_unmap_cpu(&src).code == OS_OK);

    TEST_CHECK(os_jpeg_encode(h, &src, jpeg_buf, sizeof(jpeg_buf), &out_len,
                              &eopts, OS_DEADLINE_INFINITE).code == OS_OK);
    /* Pure red: Cr clamped to 255 (NOT 0!) */
    TEST_CHECK(mcu_cap[128u + 0u] == 255u);
    /* Pure blue: Cb clamped to 255 (NOT 0!) */
    TEST_CHECK(mcu_cap[64u + 1u] == 255u);
    /* Pure green: Cb=44, Cr=21 */
    TEST_CHECK(mcu_cap[64u + 2u] == 44u && mcu_cap[128u + 2u] == 21u);
    /* Yellow: Cb=1, Cyan: Cr=1 (non-negative shift check) */
    TEST_CHECK(mcu_cap[64u + 3u] == 1u && mcu_cap[128u + 4u] == 1u);

    /* Decode back to verify pure Red & Blue round-trip cleanly */
    TEST_CHECK(os_jpeg_surface_alloc(h, &sp, OS_DMA_ALLOC_FAST, &dst).code == OS_OK);
    TEST_CHECK(os_jpeg_decode(h, jpeg_buf, out_len, &dst, NULL,
                              OS_DEADLINE_INFINITE).code == OS_OK);
    const uint8_t *rp = NULL;
    TEST_CHECK(os_surface_map_cpu_ro(&dst, &rp).code == OS_OK);
    uint8_t rr, rg, rb, ra;
    read_test_pixel(rp + 0u * 3u, OS_PIXEL_FMT_RGB888, &rr, &rg, &rb, &ra);
    TEST_CHECK(rr >= 253u && rg <= 2u && rb <= 2u);
    read_test_pixel(rp + 1u * 3u, OS_PIXEL_FMT_RGB888, &rr, &rg, &rb, &ra);
    TEST_CHECK(rr <= 2u && rg <= 2u && rb >= 253u);
    read_test_pixel(rp + 2u * 3u, OS_PIXEL_FMT_RGB888, &rr, &rg, &rb, &ra);
    TEST_CHECK(rr <= 2u && rg >= 253u && rb <= 2u);
    TEST_CHECK(os_surface_unmap_cpu(&dst).code == OS_OK);
    TEST_CHECK(os_surface_free(&dst).code == OS_OK);
    TEST_CHECK(os_surface_free(&src).code == OS_OK);
  }

  /* 2. All 4 subsamplings x all 9 color formats on odd non-16-aligned size 17x9 */
  {
    const os_jpeg_chroma chromas[4] =
    {
      OS_JPEG_CHROMA_420, OS_JPEG_CHROMA_422,
      OS_JPEG_CHROMA_444, OS_JPEG_CHROMA_GRAY
    };
    const os_pixel_format fmts[9] =
    {
      OS_PIXEL_FMT_RGB565, OS_PIXEL_FMT_RGB888, OS_PIXEL_FMT_BGR888,
      OS_PIXEL_FMT_XRGB8888, OS_PIXEL_FMT_ARGB8888,
      OS_PIXEL_FMT_XBGR8888, OS_PIXEL_FMT_ABGR8888,
      OS_PIXEL_FMT_ARGB1555, OS_PIXEL_FMT_ARGB4444
    };
    uint32_t ci;
    uint32_t fi;

    for (ci = 0u; ci < 4u; ci++)
      {
        for (fi = 0u; fi < 9u; fi++)
          {
            os_surface_spec sp = { 17u, 9u, fmts[fi] };
            uint32_t bpp = os_pixel_format_bpp(fmts[fi]);
            uint32_t y;
            uint32_t x;
            const uint8_t *rp = NULL;
            int tol = (fmts[fi] == OS_PIXEL_FMT_ARGB4444) ? 20
                      : (fmts[fi] == OS_PIXEL_FMT_RGB565 ||
                         fmts[fi] == OS_PIXEL_FMT_ARGB1555) ? 12 : 4;

            TEST_CHECK(os_jpeg_surface_alloc(h, &sp, OS_DMA_ALLOC_FAST, &src).code == OS_OK);
            TEST_CHECK(os_jpeg_surface_alloc(h, &sp, OS_DMA_ALLOC_FAST, &dst).code == OS_OK);
            TEST_CHECK(os_surface_map_cpu(&src, OS_SURFACE_MAP_WRITE_DISCARD, &p).code == OS_OK);
            /* Solid color block so subsampling has zero chroma blur */
            for (y = 0u; y < 9u; y++)
              {
                for (x = 0u; x < 17u; x++)
                  {
                    write_test_pixel(p + y * src.stride_bytes + x * bpp,
                                     fmts[fi], 200u, 80u, 40u);
                  }
              }
            TEST_CHECK(os_surface_unmap_cpu(&src).code == OS_OK);

            memset(&eopts, 0, sizeof(eopts));
            eopts.chroma = chromas[ci];
            TEST_CHECK(os_jpeg_encode(h, &src, jpeg_buf, sizeof(jpeg_buf), &out_len,
                                      &eopts, OS_DEADLINE_INFINITE).code == OS_OK);
            TEST_CHECK(out_len >= 4u &&
                       jpeg_buf[out_len - 2u] == 0xFFu &&
                       jpeg_buf[out_len - 1u] == 0xD9u);

            TEST_CHECK(os_jpeg_decode(h, jpeg_buf, out_len, &dst, NULL,
                                      OS_DEADLINE_INFINITE).code == OS_OK);

            TEST_CHECK(os_surface_map_cpu_ro(&dst, &rp).code == OS_OK);
            for (y = 0u; y < 9u; y++)
              {
                for (x = 0u; x < 17u; x++)
                  {
                    uint8_t rr, rg, rb, ra;
                    read_test_pixel(rp + y * dst.stride_bytes + x * bpp,
                                    fmts[fi], &rr, &rg, &rb, &ra);
                    /* Alpha MUST be opaque for all alpha/X formats */
                    TEST_CHECK(ra == 0xFFu);
                    if (chromas[ci] == OS_JPEG_CHROMA_GRAY)
                      {
                        /* Y(200,80,40) ~= 111 */
                        TEST_CHECK(abs_diff(rr, 111u) <= tol);
                        TEST_CHECK(abs_diff(rg, 111u) <= tol);
                        TEST_CHECK(abs_diff(rb, 111u) <= tol);
                      }
                    else
                      {
                        TEST_CHECK(abs_diff(rr, 200u) <= tol);
                        TEST_CHECK(abs_diff(rg, 80u) <= tol);
                        TEST_CHECK(abs_diff(rb, 40u) <= tol);
                      }
                  }
              }
            TEST_CHECK(os_surface_unmap_cpu(&dst).code == OS_OK);
            TEST_CHECK(os_surface_free(&dst).code == OS_OK);
            TEST_CHECK(os_surface_free(&src).code == OS_OK);
          }
      }
  }

  /* 3. Large 64x48 image clipped into small 24x20 surface at (dst_x=5, dst_y=3)
   *    with ASan-allocated buffer + sentinel bytes (zero underflow OOB write!).
   */
  {
    os_surface_spec big_sp = { 64u, 48u, OS_PIXEL_FMT_RGB888 };
    os_surface_spec sml_sp = { 24u, 20u, OS_PIXEL_FMT_RGB888 };
    uint32_t stride = 96u; /* 32 B aligned >= 24*3=72 */
    size_t buf_sz = (size_t)stride * 20u;
    uint8_t *guard_buf = g_wb_ext;
    os_jpeg_decode_opts dopts;
    uint32_t y;
    uint32_t x;

    TEST_CHECK(os_jpeg_surface_alloc(h, &big_sp, OS_DMA_ALLOC_FAST, &src).code == OS_OK);
    TEST_CHECK(os_surface_map_cpu(&src, OS_SURFACE_MAP_WRITE_DISCARD, &p).code == OS_OK);
    for (y = 0u; y < 48u; y++)
      {
        for (x = 0u; x < 64u; x++)
          {
            write_test_rgb888(p + y * src.stride_bytes + x * 3u, 60u, 180u, 90u);
          }
      }
    TEST_CHECK(os_surface_unmap_cpu(&src).code == OS_OK);

    memset(&eopts, 0, sizeof(eopts));
    eopts.chroma = OS_JPEG_CHROMA_420;
    TEST_CHECK(os_jpeg_encode(h, &src, jpeg_buf, sizeof(jpeg_buf), &out_len,
                              &eopts, OS_DEADLINE_INFINITE).code == OS_OK);

    memset(guard_buf, 0xA5, buf_sz + 128u);
    TEST_CHECK(os_jpeg_surface_wrap(h, guard_buf, (uint32_t)buf_sz, stride,
                                    &sml_sp, &dst).code == OS_OK);

    /* Without clip_to_dst, 64x48 into 24x20 MUST fail */
    res = os_jpeg_decode(h, jpeg_buf, out_len, &dst, NULL, OS_DEADLINE_INFINITE);
    TEST_CHECK(res.code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_jpeg_result_detail(res) == OS_JPEG_ERR_DIMENSION_EXCEEDED);

    /* dst_x >= dst->width MUST fail */
    dopts.dst_x = 24u;
    dopts.dst_y = 0u;
    dopts.clip_to_dst = true;
    res = os_jpeg_decode(h, jpeg_buf, out_len, &dst, &dopts, OS_DEADLINE_INFINITE);
    TEST_CHECK(res.code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_jpeg_result_detail(res) == OS_JPEG_ERR_DIMENSION_EXCEEDED);

    /* Valid clipped sub-rect decode: (5, 3) -> copy 19x17 */
    dopts.dst_x = 5u;
    dopts.dst_y = 3u;
    dopts.clip_to_dst = true;
    TEST_CHECK(os_jpeg_decode(h, jpeg_buf, out_len, &dst, &dopts,
                              OS_DEADLINE_INFINITE).code == OS_OK);

    /* Check sentinel bytes outside [5..23, 3..19] and past buf_sz are untouched! */
    for (y = 0u; y < 20u; y++)
      {
        for (x = 0u; x < 24u; x++)
          {
            const uint8_t *px = guard_buf + y * stride + x * 3u;
            if (x >= 5u && y >= 3u)
              {
                TEST_CHECK(abs_diff(px[2], 60u) <= 3);
                TEST_CHECK(abs_diff(px[1], 180u) <= 3);
                TEST_CHECK(abs_diff(px[0], 90u) <= 3);
              }
            else
              {
                TEST_CHECK(px[0] == 0xA5u && px[1] == 0xA5u && px[2] == 0xA5u);
              }
          }
        for (size_t pad = 24u * 3u; pad < stride; pad++)
          {
            TEST_CHECK(guard_buf[y * stride + pad] == 0xA5u);
          }
      }
    for (size_t tail = buf_sz; tail < buf_sz + 128u; tail++)
      {
        TEST_CHECK(guard_buf[tail] == 0xA5u);
      }

    /* Negative encode option checks: *out_len zeroed on entry! */
    out_len = 0xDEADBEEFu;
    memset(&eopts, 0, sizeof(eopts));
    eopts.quality = 101u;
    res = os_jpeg_encode(h, &src, jpeg_buf, sizeof(jpeg_buf), &out_len,
                         &eopts, OS_DEADLINE_INFINITE);
    TEST_CHECK(res.code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_jpeg_result_detail(res) == OS_JPEG_ERR_INVALID_QUALITY);
    TEST_CHECK(out_len == 0u);

    /* Partial-zero src_rect rejected */
    out_len = 0x1234u;
    memset(&eopts, 0, sizeof(eopts));
    eopts.src_rect.x = 4u;
    eopts.src_rect.width = 0u;
    res = os_jpeg_encode(h, &src, jpeg_buf, sizeof(jpeg_buf), &out_len,
                         &eopts, OS_DEADLINE_INFINITE);
    TEST_CHECK(res.code == OS_INVALID_ARGUMENT);
    TEST_CHECK(os_jpeg_result_detail(res) == OS_JPEG_ERR_DIMENSION_EXCEEDED);
    TEST_CHECK(out_len == 0u);

    /* Truncated MCU delivery detected by jpeg.c + triggers abort_hw() */
    g_mock.drop_last_mcu = true;
    g_mock.abort_hw_calls = 0u;
    res = os_jpeg_decode(h, jpeg_buf, out_len + 20000u, &dst, &dopts,
                         OS_DEADLINE_INFINITE);
    TEST_CHECK(res.code == OS_IO_ERROR);
    TEST_CHECK(os_jpeg_result_detail(res) == OS_JPEG_ERR_TRUNCATED);
    TEST_CHECK(g_mock.abort_hw_calls == 1u);
    g_mock.drop_last_mcu = false;

    TEST_CHECK(os_surface_free(&dst).code == OS_OK);
    TEST_CHECK(os_surface_free(&src).code == OS_OK);
  }

  TEST_CHECK(os_jpeg_close(h, OS_DEADLINE_INFINITE).code == OS_OK);
  return 0;
}

/* =========================================================================
 * Test 4: os_surface Dual Row-Band Coherency (MCU_YCBCR + DIRECT_RGB)
 * =========================================================================
 */

static int test_surface_coherency_both_modes(void)
{
  uint8_t jpg[512];
  uint8_t enc_out[2048];
  size_t jpg_len;
  size_t enc_len = 0u;
  os_jpeg h = OS_JPEG_INVALID;
  os_surface surf;
  os_surface_spec sp = { 32u, 32u, OS_PIXEL_FMT_RGB565 };
  os_jpeg_decode_opts dopts;
  os_jpeg_encode_opts eopts;
  os_result res;

  TEST_CHECK(setup_topology() == 0);
  init_mock_device(OS_JPEG_BACKEND_MCU_YCBCR, FULL_MCU_CAPS, 4096u, 4096u);
  TEST_CHECK(os_jpeg_register_device(&g_dev_desc, &g_mock.base).code == OS_OK);
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h).code == OS_OK);
  TEST_CHECK(os_jpeg_surface_alloc(h, &sp, OS_DMA_ALLOC_FAST, &surf).code == OS_OK);

  /* Case 1: MCU_YCBCR full-frame decode with H != empty -> WRITE_DISCARD
   * skips INVALIDATE(H), so _cpu_band_croppable must be forced to false
   * (0 invalidates, _cpu_band_croppable == false).
   */
  TEST_CHECK(os_surface_prepare_hw_write(&surf, 0u, 32u, OS_DOMAIN_CORE).code == OS_OK);
  TEST_CHECK(os_surface_domain_get(&surf) == OS_SURFACE_DOMAIN_HW_DIRTY);
  clog_reset();
  jpg_len = build_test_jpeg(jpg, sizeof(jpg), 32u, 32u, OS_JPEG_CHROMA_420,
                            0xC0u, true, false, true, false, true, 0u,
                            NULL, 0u, NULL);
  TEST_CHECK(os_jpeg_decode(h, jpg, jpg_len, &surf, NULL, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(g_clog.inv_calls == 0u);
  TEST_CHECK(os_surface_domain_get(&surf) == OS_SURFACE_DOMAIN_CPU_DIRTY);
  TEST_CHECK(surf._cpu_band_croppable == false);

  /* Case 2: MCU_YCBCR full-frame decode with H == empty -> map_cpu_rect
   * (_cpu_band_croppable == false).
   */
  surf._cpu_dirty_y0 = 0u;
  surf._cpu_dirty_y1 = 0u;
  surf._cpu_band_croppable = false;
  clog_reset();
  TEST_CHECK(os_jpeg_decode(h, jpg, jpg_len, &surf, NULL, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(g_clog.inv_calls == 0u);
  TEST_CHECK(os_surface_domain_get(&surf) == OS_SURFACE_DOMAIN_CPU_DIRTY);
  TEST_CHECK(surf._cpu_band_croppable == false);

  /* Case 3: MCU_YCBCR sub-rect decode disjoint from H -> MIXED with 0 invalidates */
  surf._cpu_dirty_y0 = 0u;
  surf._cpu_dirty_y1 = 0u;
  TEST_CHECK(os_surface_prepare_hw_write(&surf, 0u, 16u, OS_DOMAIN_CORE).code == OS_OK);
  clog_reset();
  jpg_len = build_test_jpeg(jpg, sizeof(jpg), 16u, 16u, OS_JPEG_CHROMA_420,
                            0xC0u, true, false, true, false, true, 0u,
                            NULL, 0u, NULL);
  dopts.dst_x = 0u;
  dopts.dst_y = 16u;
  dopts.clip_to_dst = false;
  TEST_CHECK(os_jpeg_decode(h, jpg, jpg_len, &surf, &dopts, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(g_clog.inv_calls == 0u);
  TEST_CHECK(os_surface_domain_get(&surf) == OS_SURFACE_DOMAIN_MIXED);
  TEST_CHECK(surf._hw_dirty_y0 == 0u && surf._hw_dirty_y1 == 16u);
  TEST_CHECK(surf._cpu_dirty_y0 == 16u && surf._cpu_dirty_y1 == 32u);

  /* Case 4: MCU_YCBCR encode with src_rect disjoint from H -> 0 invalidates, H preserved */
  clog_reset();
  memset(&eopts, 0, sizeof(eopts));
  eopts.src_rect.x = 0u;
  eopts.src_rect.y = 16u;
  eopts.src_rect.width = 16u;
  eopts.src_rect.height = 16u;
  TEST_CHECK(os_jpeg_encode(h, &surf, enc_out, sizeof(enc_out), &enc_len,
                            &eopts, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(g_clog.inv_calls == 0u);
  TEST_CHECK(os_surface_domain_get(&surf) == OS_SURFACE_DOMAIN_MIXED);

  /* Case 5: MCU_YCBCR encode with src_rect overlapping H -> invalidates H once, C preserved */
  clog_reset();
  eopts.src_rect.y = 0u;
  TEST_CHECK(os_jpeg_encode(h, &surf, enc_out, sizeof(enc_out), &enc_len,
                            &eopts, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(g_clog.inv_calls == 1u);
  TEST_CHECK(os_surface_domain_get(&surf) == OS_SURFACE_DOMAIN_CPU_DIRTY);

  /* Case 6: Encode permits _map_state == RO and OS_SURFACE_READ_ONLY; rejects RW */
  {
    const uint8_t *ro_ptr = NULL;
    uint8_t *rw_ptr = NULL;
    os_surface ro_surf;

    TEST_CHECK(os_surface_map_cpu_ro(&surf, &ro_ptr).code == OS_OK);
    TEST_CHECK(os_jpeg_encode(h, &surf, enc_out, sizeof(enc_out), &enc_len,
                              NULL, OS_DEADLINE_INFINITE).code == OS_OK);
    /* Decode rejects RO-mapped dst */
    res = os_jpeg_decode(h, jpg, jpg_len, &surf, &dopts, OS_DEADLINE_INFINITE);
    TEST_CHECK(res.code == OS_BUSY &&
               os_jpeg_result_detail(res) == OS_JPEG_ERR_SURFACE_MAPPED);
    TEST_CHECK(os_surface_unmap_cpu(&surf).code == OS_OK);

    TEST_CHECK(os_surface_map_cpu(&surf, OS_SURFACE_MAP_READ_WRITE, &rw_ptr).code == OS_OK);
    res = os_jpeg_encode(h, &surf, enc_out, sizeof(enc_out), &enc_len,
                         NULL, OS_DEADLINE_INFINITE);
    TEST_CHECK(res.code == OS_BUSY &&
               os_jpeg_result_detail(res) == OS_JPEG_ERR_SURFACE_MAPPED);
    TEST_CHECK(os_surface_unmap_cpu(&surf).code == OS_OK);

    /* Immutable FLASH_RO surface: encode OK, decode PERMISSION_DENIED */
    TEST_CHECK(os_surface_wrap_ro(g_flash_ro, 32u * 64u, 64u, &sp, &ro_surf).code == OS_OK);
    TEST_CHECK(os_jpeg_encode(h, &ro_surf, enc_out, sizeof(enc_out), &enc_len,
                              NULL, OS_DEADLINE_INFINITE).code == OS_OK);
    res = os_jpeg_decode(h, jpg, jpg_len, &ro_surf, &dopts, OS_DEADLINE_INFINITE);
    TEST_CHECK(res.code == OS_PERMISSION_DENIED &&
               os_jpeg_result_detail(res) == OS_JPEG_ERR_SURFACE_READONLY);
    TEST_CHECK(os_surface_free(&ro_surf).code == OS_OK);

    /* CPU_ONLY surface: allowed for MCU_YCBCR decode/encode */
    os_surface cpu_surf;
    os_surface_spec csp = { 16u, 16u, OS_PIXEL_FMT_RGB565 };
    TEST_CHECK(os_surface_wrap_for_master(OS_DMA_MASTER_CPU, 1u, g_cpu_only,
                                          16u * 32u, 32u, &csp, 0u,
                                          OS_DOMAIN_CORE, &cpu_surf).code == OS_OK);
    TEST_CHECK(os_jpeg_decode(h, jpg, jpg_len, &cpu_surf, NULL, OS_DEADLINE_INFINITE).code == OS_OK);
    TEST_CHECK(os_jpeg_encode(h, &cpu_surf, enc_out, sizeof(enc_out), &enc_len,
                              NULL, OS_DEADLINE_INFINITE).code == OS_OK);
    TEST_CHECK(os_surface_free(&cpu_surf).code == OS_OK);
  }

  TEST_CHECK(os_surface_free(&surf).code == OS_OK);
  TEST_CHECK(os_jpeg_close(h, OS_DEADLINE_INFINITE).code == OS_OK);

  /* Case 7: DIRECT_RGB backend (without CAP_SUBRECT_CLIP) */
  init_mock_device(OS_JPEG_BACKEND_DIRECT_RGB, FULL_MCU_CAPS, 4096u, 4096u);
  TEST_CHECK(os_jpeg_register_device(&g_dev_desc, &g_mock.base).code == OS_OK);
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h).code == OS_OK);
  TEST_CHECK(os_jpeg_surface_alloc(h, &sp, OS_DMA_ALLOC_FAST, &surf).code == OS_OK);

  /* Dirty CPU band -> DIRECT_RGB decode cleans+invalidates C and transitions to HW_DIRTY */
  {
    uint8_t *rw_ptr = NULL;
    TEST_CHECK(os_surface_map_cpu(&surf, OS_SURFACE_MAP_WRITE_DISCARD, &rw_ptr).code == OS_OK);
    TEST_CHECK(os_surface_unmap_cpu(&surf).code == OS_OK);
    TEST_CHECK(os_surface_domain_get(&surf) == OS_SURFACE_DOMAIN_CPU_DIRTY);

    clog_reset();
    jpg_len = build_test_jpeg(jpg, sizeof(jpg), 32u, 32u, OS_JPEG_CHROMA_420,
                              0xC0u, true, false, true, false, true, 0u,
                              NULL, 0u, NULL);
    TEST_CHECK(os_jpeg_decode(h, jpg, jpg_len, &surf, NULL, OS_DEADLINE_INFINITE).code == OS_OK);
    TEST_CHECK(g_clog.ci_calls == 1u);
    TEST_CHECK(os_surface_domain_get(&surf) == OS_SURFACE_DOMAIN_HW_DIRTY);
    TEST_CHECK(g_mock.last_bus_addr == (uintptr_t)surf._addr.rw + DMA_OFFSET);

    /* Subrect rejected when !CAP_SUBRECT_CLIP */
    dopts.dst_x = 4u;
    dopts.dst_y = 0u;
    dopts.clip_to_dst = true;
    res = os_jpeg_decode(h, jpg, jpg_len, &surf, &dopts, OS_DEADLINE_INFINITE);
    TEST_CHECK(res.code == OS_UNSUPPORTED);
    TEST_CHECK(os_jpeg_result_detail(res) == OS_JPEG_ERR_DIMENSION_EXCEEDED);

    /* DIRECT_RGB encode cleans overlapping CPU_DIRTY band */
    TEST_CHECK(os_surface_map_cpu(&surf, OS_SURFACE_MAP_WRITE_DISCARD, &rw_ptr).code == OS_OK);
    TEST_CHECK(os_surface_unmap_cpu(&surf).code == OS_OK);
    clog_reset();
    TEST_CHECK(os_jpeg_encode(h, &surf, enc_out, sizeof(enc_out), &enc_len,
                              NULL, OS_DEADLINE_INFINITE).code == OS_OK);
    TEST_CHECK(g_clog.clean_calls == 1u);
    TEST_CHECK(enc_len == 4u);
    TEST_CHECK(g_mock.last_bus_addr == (uintptr_t)surf._addr.rw + DMA_OFFSET);

    /* DIRECT_RGB rejects CPU_ONLY unreachable surface */
    os_surface cpu_surf;
    os_surface_spec csp = { 16u, 16u, OS_PIXEL_FMT_RGB565 };
    TEST_CHECK(os_surface_wrap_for_master(OS_DMA_MASTER_CPU, 32u, g_cpu_only,
                                          16u * 32u, 32u, &csp, 0u,
                                          OS_DOMAIN_CORE, &cpu_surf).code == OS_OK);
    jpg_len = build_test_jpeg(jpg, sizeof(jpg), 16u, 16u, OS_JPEG_CHROMA_420,
                              0xC0u, true, false, true, false, true, 0u,
                              NULL, 0u, NULL);
    res = os_jpeg_decode(h, jpg, jpg_len, &cpu_surf, NULL, OS_DEADLINE_INFINITE);
    TEST_CHECK(res.code == OS_DMA_UNREACHABLE);
    TEST_CHECK(os_surface_free(&cpu_surf).code == OS_OK);
  }

  TEST_CHECK(os_surface_free(&surf).code == OS_OK);
  TEST_CHECK(os_jpeg_close(h, OS_DEADLINE_INFINITE).code == OS_OK);
  return 0;
}

/* =========================================================================
 * Test 5: Multi-Session FIFO, Lock-Free Cancel/Abort, abort_hw Before Unmap,
 *         Post-Queue TOCTOU Check, Close Quiesce & Faulted Recovery
 * =========================================================================
 */

typedef struct decode_thread_arg
{
  os_jpeg         h;
  const uint8_t  *jpg;
  size_t          jpg_len;
  os_surface     *dst;
  os_deadline     deadline;
  os_result       res;
} decode_thread_arg;

static test_thread_ret_t TEST_THREAD_CALL decode_worker(void *arg)
{
  decode_thread_arg *a = (decode_thread_arg *)arg;
  a->res = os_jpeg_decode(a->h, a->jpg, a->jpg_len, a->dst, NULL, a->deadline);
  return TEST_THREAD_RET_ZERO;
}

static int test_concurrency_cancel_close_and_fault_recovery(void)
{
  uint8_t jpg[512];
  size_t jpg_len;
  os_jpeg h1 = OS_JPEG_INVALID;
  os_jpeg h2 = OS_JPEG_INVALID;
  os_surface s1;
  os_surface s2;
  os_surface_spec sp = { 16u, 16u, OS_PIXEL_FMT_RGB565 };
  os_jpeg_state st;
  os_jpeg_image_info img;
  test_thread_t t1;
  test_thread_t t2;
  decode_thread_arg a1;
  decode_thread_arg a2;

  TEST_CHECK(setup_topology() == 0);
  init_mock_device(OS_JPEG_BACKEND_MCU_YCBCR, FULL_MCU_CAPS, 4096u, 4096u);
  TEST_CHECK(nxsem_init(&g_mock.entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&g_mock.gate_sem, 0, 0) == 0);
  g_mock.sems_init = true;

  TEST_CHECK(os_jpeg_register_device(&g_dev_desc, &g_mock.base).code == OS_OK);
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h1).code == OS_OK);
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h2).code == OS_OK);
  TEST_CHECK(g_mock.session_open_calls == 1u);

  TEST_CHECK(os_jpeg_surface_alloc(h1, &sp, OS_DMA_ALLOC_FAST, &s1).code == OS_OK);
  TEST_CHECK(os_jpeg_surface_alloc(h2, &sp, OS_DMA_ALLOC_FAST, &s2).code == OS_OK);
  jpg_len = build_test_jpeg(jpg, sizeof(jpg), 16u, 16u, OS_JPEG_CHROMA_420,
                            0xC0u, true, false, true, false, true, 0u,
                            NULL, 0u, NULL);

  /* 1. Active job on h1 + queued job on h2 -> abort queued h2 cleanly */
  g_mock.block_in_decode = true;
  a1.h = h1; a1.jpg = jpg; a1.jpg_len = jpg_len; a1.dst = &s1; a1.deadline = OS_DEADLINE_INFINITE;
  a2.h = h2; a2.jpg = jpg; a2.jpg_len = jpg_len; a2.dst = &s2; a2.deadline = OS_DEADLINE_INFINITE;

  TEST_CHECK(test_thread_start(&t1, decode_worker, &a1));
  TEST_CHECK(nxsem_wait(&g_mock.entered_sem) == 0);
  TEST_CHECK(os_jpeg_get_state(h1, &st).code == OS_OK && st.busy);

  TEST_CHECK(test_thread_start(&t2, decode_worker, &a2));
  test_sleep_ms(20u);

  /* Abort queued h2 from ISR context -> h2 exits OS_CANCELLED, h1 unaffected */
  host_set_interrupt_context(true);
  TEST_CHECK(os_jpeg_abort(h2).code == OS_OK);
  host_set_interrupt_context(false);
  TEST_CHECK(test_thread_join(t2));
  TEST_CHECK(a2.res.code == OS_CANCELLED);
  TEST_CHECK(!os_jpeg_backend_is_cancelled(&g_mock.base));

  /* Now abort active h1 -> verifies signal_abort, lock-free cancel flag,
   * and abort_hw() invoked BEFORE os_surface_unmap_cpu(&s1)!
   */
  g_mock.check_dst_mapped_in_abort = true;
  g_mock.watch_dst = &s1;
  g_mock.abort_saw_dst_mapped = false;
  g_mock.abort_hw_calls = 0u;
  g_mock.signal_abort_calls = 0u;
  TEST_CHECK(os_jpeg_abort(h1).code == OS_OK);
  TEST_CHECK(test_thread_join(t1));
  TEST_CHECK(a1.res.code == OS_CANCELLED);
  TEST_CHECK(g_mock.signal_abort_calls == 1u);
  TEST_CHECK(g_mock.saw_cancelled_in_job == true);
  TEST_CHECK(g_mock.abort_hw_calls == 1u);
  TEST_CHECK(g_mock.abort_saw_dst_mapped == true);
  TEST_CHECK(s1._map_state == OS_SURFACE_MAP_STATE_NONE);
  g_mock.check_dst_mapped_in_abort = false;

  /* Verify ZERO sticky cancel poison on the next job! */
  g_mock.block_in_decode = false;
  g_mock.saw_cancelled_in_job = false;
  TEST_CHECK(!os_jpeg_backend_is_cancelled(&g_mock.base));
  TEST_CHECK(os_jpeg_decode(h1, jpg, jpg_len, &s1, NULL, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(!g_mock.saw_cancelled_in_job);

  /* 2. Post-queue TOCTOU: h2 queues behind h1, caller maps s2 RW before h1 finishes */
  g_mock.block_in_decode = true;
  TEST_CHECK(test_thread_start(&t1, decode_worker, &a1));
  TEST_CHECK(nxsem_wait(&g_mock.entered_sem) == 0);
  TEST_CHECK(test_thread_start(&t2, decode_worker, &a2));
  test_sleep_ms(20u);
  {
    uint8_t *p = NULL;
    TEST_CHECK(os_surface_map_cpu(&s2, OS_SURFACE_MAP_READ_WRITE, &p).code == OS_OK);
    g_mock.block_in_decode = false;
    (void)nxsem_post(&g_mock.gate_sem);
    TEST_CHECK(test_thread_join(t1));
    TEST_CHECK(test_thread_join(t2));
    TEST_CHECK(a1.res.code == OS_OK);
    TEST_CHECK(a2.res.code == OS_BUSY &&
               os_jpeg_result_detail(a2.res) == OS_JPEG_ERR_SURFACE_MAPPED);
    TEST_CHECK(os_surface_unmap_cpu(&s2).code == OS_OK);
  }

  /* 3. Close quiesce timeout + retry close succeeding */
  g_mock.block_in_decode = true;
  g_mock.ignore_cancel_until_release = true;
  TEST_CHECK(test_thread_start(&t1, decode_worker, &a1));
  TEST_CHECK(nxsem_wait(&g_mock.entered_sem) == 0);

  TEST_CHECK(os_jpeg_close(h1, OS_DEADLINE_MS(20)).code == OS_TIMEOUT);
  /* Release worker and retry close */
  g_mock.ignore_cancel_until_release = false;
  (void)nxsem_post(&g_mock.gate_sem);
  TEST_CHECK(test_thread_join(t1));
  TEST_CHECK(a1.res.code == OS_CANCELLED);
  TEST_CHECK(os_jpeg_close(h1, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(g_mock.session_close_calls == 0u); /* h2 still open */

  /* 4. Faulted latch on abort_hw timeout, probe still works, last-close recovers */
  g_mock.block_in_decode = false;
  g_mock.drop_last_mcu = true;
  g_mock.fail_abort_hw = true;
  {
    os_result res = os_jpeg_decode(h2, jpg, jpg_len, &s2, NULL, OS_DEADLINE_INFINITE);
    TEST_CHECK(res.code == OS_IO_ERROR &&
               os_jpeg_result_detail(res) == OS_JPEG_ERR_ABORT_TIMEOUT);

    TEST_CHECK(os_jpeg_get_state(h2, &st).code == OS_OK && st.faulted);

    /* Probe MUST still succeed while faulted */
    TEST_CHECK(os_jpeg_probe(h2, jpg, jpg_len, &img).code == OS_OK);
    TEST_CHECK(img.width == 16u && img.height == 16u);

    /* New decode rejected while faulted */
    g_mock.drop_last_mcu = false;
    g_mock.fail_abort_hw = false;
    res = os_jpeg_decode(h2, jpg, jpg_len, &s2, NULL, OS_DEADLINE_INFINITE);
    TEST_CHECK(res.code == OS_IO_ERROR &&
               os_jpeg_result_detail(res) == OS_JPEG_ERR_ABORT_TIMEOUT);

    /* Last close triggers session_close and clears faulted */
    TEST_CHECK(os_jpeg_close(h2, OS_DEADLINE_INFINITE).code == OS_OK);
    TEST_CHECK(g_mock.session_close_calls == 1u);

    /* Re-open and decode works cleanly again! */
    TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h2).code == OS_OK);
    TEST_CHECK(g_mock.session_open_calls == 2u);
    TEST_CHECK(os_jpeg_get_state(h2, &st).code == OS_OK && !st.faulted);
    TEST_CHECK(os_jpeg_decode(h2, jpg, jpg_len, &s2, NULL, OS_DEADLINE_INFINITE).code == OS_OK);
  }

  TEST_CHECK(os_surface_free(&s1).code == OS_OK);
  TEST_CHECK(os_surface_free(&s2).code == OS_OK);
  TEST_CHECK(os_jpeg_close(h2, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(g_mock.session_close_calls == 2u);

  (void)nxsem_destroy(&g_mock.entered_sem);
  (void)nxsem_destroy(&g_mock.gate_sem);
  g_mock.sems_init = false;
  return 0;
}

/* =========================================================================
 * Test 6: [T-W2-JPG-1] Multi-Session FIFO Gate, TLS Fault Injection,
 *         Single cancel_flag Rising Edge & family_reset Drain
 * =========================================================================
 */

typedef struct jpg_fi_encode_arg
{
  os_jpeg     h;
  os_surface *src;
  uint8_t    *dst;
  size_t      dst_cap;
  size_t      out_len;
  os_deadline deadline;
  int         sem_init_err;
  uint32_t    sem_init_cnt;
  int         sem_wait_err;
  uint32_t    sem_wait_cnt;
  uint32_t    worker_init_hits;
  uint32_t    worker_wait_hits;
  os_result   res;
} jpg_fi_encode_arg;

static test_thread_ret_t TEST_THREAD_CALL jpg_fi_encode_worker(void *arg)
{
  jpg_fi_encode_arg *a = (jpg_fi_encode_arg *)arg;

  host_fault_inject_reset();
  if (a->sem_init_cnt > 0u)
    {
      host_fault_inject_sem_init_err(a->sem_init_err, a->sem_init_cnt);
    }
  if (a->sem_wait_cnt > 0u)
    {
      host_fault_inject_sem_wait_err(a->sem_wait_err, a->sem_wait_cnt);
    }

  a->res = os_jpeg_encode(a->h, a->src, a->dst, a->dst_cap,
                          &a->out_len, NULL, a->deadline);
  a->worker_init_hits = host_fault_inject_sem_init_hits();
  a->worker_wait_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

typedef struct jpg_fi_close_arg
{
  os_jpeg     h;
  os_deadline deadline;
  uint32_t    sem_wait_cnt;
  uint32_t    worker_hits;
  os_result   res;
} jpg_fi_close_arg;

static test_thread_ret_t TEST_THREAD_CALL jpg_fi_close_worker(void *arg)
{
  jpg_fi_close_arg *a = (jpg_fi_close_arg *)arg;

  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, a->sem_wait_cnt);
  a->res = os_jpeg_close(a->h, a->deadline);
  a->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL jpg_delayed_release_worker(void *arg)
{
  mock_jpeg_backend *m = (mock_jpeg_backend *)arg;

  test_sleep_ms(25u);
  m->ignore_cancel_until_release = false;
  (void)nxsem_post(&m->gate_sem);
  return TEST_THREAD_RET_ZERO;
}

static int test_w2_jpg_1_fifo_gate_cancel_and_reset(void)
{
  uint8_t jpg[512];
  uint8_t enc_out[1024];
  size_t jpg_len;
  os_jpeg h1 = OS_JPEG_INVALID;
  os_jpeg h2 = OS_JPEG_INVALID;
  os_jpeg h3 = OS_JPEG_INVALID;
  os_surface s1;
  os_surface s2;
  os_surface_spec sp = { 16u, 16u, OS_PIXEL_FMT_RGB565 };
  os_jpeg_state st;
  decode_thread_arg a1;
  jpg_fi_encode_arg e2;
  jpg_fi_encode_arg e3;
  jpg_fi_close_arg c1;
  test_thread_t t1;
  test_thread_t t2;
  test_thread_t t3;
  test_thread_t tc;
  test_thread_t trel;
  uint32_t reset_hits;

  TEST_CHECK(setup_topology() == 0);
  init_mock_device(OS_JPEG_BACKEND_MCU_YCBCR, FULL_MCU_CAPS, 4096u, 4096u);
  TEST_CHECK(nxsem_init(&g_mock.entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&g_mock.gate_sem, 0, 0) == 0);
  g_mock.sems_init = true;

  TEST_CHECK(os_jpeg_register_device(&g_dev_desc, &g_mock.base).code == OS_OK);
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h1).code == OS_OK);
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h2).code == OS_OK);
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h3).code == OS_OK);
  TEST_CHECK(os_jpeg_surface_alloc(h1, &sp, OS_DMA_ALLOC_FAST, &s1).code == OS_OK);
  TEST_CHECK(os_jpeg_surface_alloc(h2, &sp, OS_DMA_ALLOC_FAST, &s2).code == OS_OK);

  jpg_len = build_test_jpeg(jpg, sizeof(jpg), 16u, 16u, OS_JPEG_CHROMA_420,
                            0xC0u, true, false, true, false, true, 0u,
                            NULL, 0u, NULL);

  g_mock.block_in_decode = true;
  g_mock.ignore_cancel_until_release = true;
  memset(&a1, 0, sizeof(a1));
  a1.h = h1;
  a1.jpg = jpg;
  a1.jpg_len = jpg_len;
  a1.dst = &s1;
  a1.deadline = OS_DEADLINE_INFINITE;
  TEST_CHECK(test_thread_start(&t1, decode_worker, &a1));
  TEST_CHECK(nxsem_wait(&g_mock.entered_sem) == 0);

  /* [W2-JPG-P3-1] sem_init failure in real worker thread executes outside lock */
  memset(&e2, 0, sizeof(e2));
  e2.h = h2;
  e2.src = &s2;
  e2.dst = enc_out;
  e2.dst_cap = sizeof(enc_out);
  e2.deadline = OS_DEADLINE_MS(2000);
  e2.sem_init_err = -ENOMEM;
  e2.sem_init_cnt = 1u;
  TEST_CHECK(test_thread_start(&t2, jpg_fi_encode_worker, &e2));
  TEST_CHECK(test_thread_join(t2));
  TEST_CHECK(e2.worker_init_hits > 0u && e2.res.code == OS_NO_MEMORY);
  TEST_CHECK(os_jpeg_get_state(h1, &st).code == OS_OK && st.busy);

  /* Contended FIFO gate wait under worker TLS -ECANCELED */
  memset(&e3, 0, sizeof(e3));
  e3.h = h3;
  e3.src = &s2;
  e3.dst = enc_out;
  e3.dst_cap = sizeof(enc_out);
  e3.deadline = OS_DEADLINE_MS(2000);
  e3.sem_wait_err = -ECANCELED;
  e3.sem_wait_cnt = 1u;
  TEST_CHECK(test_thread_start(&t3, jpg_fi_encode_worker, &e3));
  TEST_CHECK(test_thread_join(t3));
  TEST_CHECK(e3.worker_wait_hits > 0u && e3.res.code == OS_IO_ERROR);

  /* Single atomic cancel_flag rising-edge: second abort does not re-signal HW */
  g_mock.signal_abort_calls = 0u;
  TEST_CHECK(os_jpeg_abort(h1).code == OS_OK);
  TEST_CHECK(os_jpeg_backend_is_cancelled(&g_mock.base));
  TEST_CHECK(os_jpeg_abort(h1).code == OS_OK);
  TEST_CHECK(g_mock.signal_abort_calls == 1u);

  /* [W2-JPG-P2-1] close() waiter under worker TLS -ECANCELED + family_reset drain */
  memset(&c1, 0, sizeof(c1));
  c1.h = h1;
  c1.deadline = OS_DEADLINE_MS(2000);
  c1.sem_wait_cnt = 1u;
  TEST_CHECK(test_thread_start(&tc, jpg_fi_close_worker, &c1));
  TEST_CHECK(test_thread_join(tc));
  TEST_CHECK(c1.worker_hits > 0u && c1.res.code == OS_IO_ERROR);

  /* Queue h2 behind h1, then exercise family_reset Phase B under -ECANCELED */
  memset(&e2, 0, sizeof(e2));
  e2.h = h2;
  e2.src = &s2;
  e2.dst = enc_out;
  e2.dst_cap = sizeof(enc_out);
  e2.deadline = OS_DEADLINE_MS(5000);
  TEST_CHECK(test_thread_start(&t2, jpg_fi_encode_worker, &e2));
  test_sleep_ms(10u);

  TEST_CHECK(test_thread_start(&trel, jpg_delayed_release_worker, &g_mock));
  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 2u);
  os_jpeg_family_reset();
  reset_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();

  TEST_CHECK(test_thread_join(trel));
  TEST_CHECK(test_thread_join(t2));
  TEST_CHECK(test_thread_join(t1));
  TEST_CHECK(reset_hits > 0u);
  TEST_CHECK(a1.res.code == OS_CANCELLED);
  TEST_CHECK(e2.res.code == OS_CANCELLED || e2.res.code == OS_NOT_FOUND);
  TEST_CHECK(g_mock.session_close_calls == 1u &&
             g_mock.abort_hw_calls >= 1u &&
             g_mock.base.owner == NULL);

  TEST_CHECK(os_surface_free(&s1).code == OS_OK);
  TEST_CHECK(os_surface_free(&s2).code == OS_OK);
  (void)nxsem_destroy(&g_mock.entered_sem);
  (void)nxsem_destroy(&g_mock.gate_sem);
  g_mock.sems_init = false;
  return 0;
}

/* =========================================================================
 * Test 7: [T-W2-JPG-2] Re-Registration OS_BUSY, ISR Pre-Resolve Guard,
 *         os_surface_desc_valid(), DIRECT_RGB Alignment & Full Chroma Matrix
 * =========================================================================
 */

typedef struct jpg_rereg_arg
{
  os_jpeg_backend *alt;
  uint32_t         iters;
  uint32_t         busy_count;
  uint32_t         other_count;
} jpg_rereg_arg;

static test_thread_ret_t TEST_THREAD_CALL jpg_rereg_worker(void *arg)
{
  jpg_rereg_arg *a = (jpg_rereg_arg *)arg;
  uint32_t i;

  for (i = 0u; i < a->iters; i++)
    {
      os_result r = os_jpeg_register_device(&g_dev_desc, a->alt);
      if (r.code == OS_BUSY)
        {
          a->busy_count++;
        }
      else
        {
          a->other_count++;
        }
    }

  return TEST_THREAD_RET_ZERO;
}

static int test_w2_jpg_2_reregister_isr_direct_rgb_and_chroma(void)
{
  static const os_jpeg_chroma k_chromas[4] =
  {
    OS_JPEG_CHROMA_420,
    OS_JPEG_CHROMA_422,
    OS_JPEG_CHROMA_444,
    OS_JPEG_CHROMA_GRAY
  };
  static const uint32_t k_chroma_bits[4] =
  {
    OS_JPEG_CAP_CHROMA_420,
    OS_JPEG_CAP_CHROMA_422,
    OS_JPEG_CAP_CHROMA_444,
    OS_JPEG_CAP_CHROMA_GRAY
  };
  static mock_jpeg_backend alt_mock;
  uint8_t jpg[512];
  uint8_t enc_out[2048];
  size_t jpg_len;
  size_t enc_len = 0u;
  os_jpeg h = OS_JPEG_INVALID;
  os_jpeg h_isr = OS_JPEG_INVALID;
  os_jpeg_alias alias = { "unbooted_jpeg", false };
  os_jpeg_info info;
  os_surface surf;
  os_surface bad;
  os_surface_spec sp = { 16u, 16u, OS_PIXEL_FMT_RGB565 };
  os_jpeg_encode_opts eopts;
  jpg_rereg_arg ra;
  test_thread_t tr;
  os_result res;
  uint32_t i;
  uint32_t j;

  TEST_CHECK(setup_topology() == 0);
  init_mock_device(OS_JPEG_BACKEND_DIRECT_RGB,
                   FULL_MCU_CAPS | OS_JPEG_CAP_SUBRECT_CLIP, 4096u, 4096u);
  TEST_CHECK(os_jpeg_register_device(&g_dev_desc, &g_mock.base).code == OS_OK);

  memset(&alt_mock, 0, sizeof(alt_mock));
  alt_mock.base = g_mock.base;
  alt_mock.base.owner = NULL;
  alt_mock.base.info.clock_hz = 111222333u;
  alt_mock.base.info.mcu_buf_bytes = 768u;

  /* ISR check MUST reject BEFORE os_platform_resolve_* (unbooted -> would be OS_UNAVAILABLE) */
  host_set_interrupt_context(true);
  TEST_CHECK(os_jpeg_open(&alias, &h_isr).code == OS_INVALID_CONTEXT);
  TEST_CHECK(h_isr.v == 0u);
  TEST_CHECK(os_jpeg_open_path("/dev/typed/jpeg0", &h_isr).code == OS_INVALID_CONTEXT);
  TEST_CHECK(h_isr.v == 0u);
  TEST_CHECK(os_jpeg_register_device(&g_dev_desc, &alt_mock.base).code == OS_INVALID_CONTEXT);
  host_set_interrupt_context(false);

  /* Active-session re-registration returns OS_BUSY atomically without mutating hw/info/alt */
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h).code == OS_OK);
  memset(&ra, 0, sizeof(ra));
  ra.alt = &alt_mock.base;
  ra.iters = 64u;
  TEST_CHECK(test_thread_start(&tr, jpg_rereg_worker, &ra));
  TEST_CHECK(test_thread_join(tr));
  TEST_CHECK(ra.busy_count == 64u && ra.other_count == 0u);
  TEST_CHECK(alt_mock.base.owner == NULL &&
             alt_mock.base.info.mcu_buf_bytes == 768u);
  TEST_CHECK(os_jpeg_get_info(h, &info).code == OS_OK &&
             info.clock_hz == 240000000u);

  TEST_CHECK(os_jpeg_surface_wrap(h, g_wb_ext, 16u * 64u, 64u, &sp, &surf).code == OS_OK);
  jpg_len = build_test_jpeg(jpg, sizeof(jpg), 16u, 16u, OS_JPEG_CHROMA_420,
                            0xC0u, true, false, true, false, true, 0u,
                            NULL, 0u, NULL);

  /* Shared os_surface_desc_valid() gates on decode & encode */
  bad = surf;
  bad.flags = OS_SURFACE_READ_ONLY;
  TEST_CHECK(os_jpeg_decode(h, jpg, jpg_len, &bad, NULL,
                            OS_DEADLINE_IMMEDIATE).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_jpeg_encode(h, &bad, enc_out, sizeof(enc_out), &enc_len,
                            NULL, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_ARGUMENT);

  bad = surf;
  bad._addr.rw = (uint8_t *)(UINTPTR_MAX - 15u);
  TEST_CHECK(os_jpeg_decode(h, jpg, jpg_len, &bad, NULL,
                            OS_DEADLINE_IMMEDIATE).code == OS_INVALID_ARGUMENT);

  bad = surf;
  bad._cpu_dirty_y0 = 0u;
  bad._cpu_dirty_y1 = 8u;
  bad._hw_dirty_y0 = 4u;
  bad._hw_dirty_y1 = 12u;
  TEST_CHECK(os_jpeg_encode(h, &bad, enc_out, sizeof(enc_out), &enc_len,
                            NULL, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_ARGUMENT);

  /* DIRECT_RGB alignment gates: decode requires eff_align (32 B) on base & stride */
  bad = surf;
  bad._addr.rw = g_wb_ext + 4u;
  TEST_CHECK(os_jpeg_decode(h, jpg, jpg_len, &bad, NULL,
                            OS_DEADLINE_IMMEDIATE).code == OS_ALIGNMENT_ERROR);
  bad = surf;
  bad.stride_bytes = 36u;
  TEST_CHECK(os_jpeg_decode(h, jpg, jpg_len, &bad, NULL,
                            OS_DEADLINE_IMMEDIATE).code == OS_ALIGNMENT_ERROR);

  /* DIRECT_RGB encode: src_align_bytes = 4 B -> RGB565 x=1 (+2 B) rejected */
  memset(&eopts, 0, sizeof(eopts));
  eopts.src_rect = (os_rect){ 1u, 0u, 8u, 2u };
  TEST_CHECK(os_jpeg_encode(h, &surf, enc_out, sizeof(enc_out), &enc_len,
                            &eopts, OS_DEADLINE_IMMEDIATE).code == OS_ALIGNMENT_ERROR);

  /* DIRECT_RGB encode: stride=34 (% 4 != 0) rejected for h=2, allowed for h=1 */
  bad = surf;
  bad.stride_bytes = 34u;
  bad._cpu_dirty_y0 = 0u;
  bad._cpu_dirty_y1 = 0u;
  eopts.src_rect = (os_rect){ 0u, 0u, 8u, 2u };
  TEST_CHECK(os_jpeg_encode(h, &bad, enc_out, sizeof(enc_out), &enc_len,
                            &eopts, OS_DEADLINE_IMMEDIATE).code == OS_ALIGNMENT_ERROR);
  eopts.src_rect = (os_rect){ 0u, 0u, 8u, 1u };
  TEST_CHECK(os_jpeg_encode(h, &bad, enc_out, sizeof(enc_out), &enc_len,
                            &eopts, OS_DEADLINE_IMMEDIATE).code == OS_OK);

  /* Close -> idle re-registration succeeds, clears old owner, and zeroes mcu_buf_bytes */
  TEST_CHECK(os_jpeg_close(h, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(os_jpeg_register_device(&g_dev_desc, &alt_mock.base).code == OS_OK);
  TEST_CHECK(g_mock.base.owner == NULL &&
             !os_jpeg_backend_is_cancelled(&g_mock.base));
  TEST_CHECK(alt_mock.base.owner == &g_dev_storage);
  /* Detached old backend can be registered cleanly onto a second device */
  {
    static os_jpeg_dev dev2_storage;
    os_device_desc dev2_desc = g_dev_desc;

    memset(&dev2_storage, 0, sizeof(dev2_storage));
    dev2_desc.runtime = (uint8_t *)&dev2_storage;
    TEST_CHECK(os_jpeg_register_device(&dev2_desc, &g_mock.base).code == OS_OK);
    TEST_CHECK(g_mock.base.owner == &dev2_storage);
  }
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h).code == OS_OK);
  TEST_CHECK(alt_mock.session_open_calls == 1u);
  TEST_CHECK(os_jpeg_get_info(h, &info).code == OS_OK &&
             info.clock_hz == 111222333u &&
             info.mcu_buf_bytes == 0u);
  TEST_CHECK(os_jpeg_close(h, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(alt_mock.session_close_calls == 1u);
  os_jpeg_family_reset();
  TEST_CHECK(alt_mock.base.owner == NULL && g_mock.base.owner == NULL);
  TEST_CHECK(os_surface_free(&surf).code == OS_OK);

  /* Unified os_jpeg_chroma_supported_by_caps() full 4x4 matrix (probe + encode) */
  for (i = 0u; i < 4u; i++)
    {
      uint32_t caps = OS_JPEG_CAP_DECODE | OS_JPEG_CAP_ENCODE | k_chroma_bits[i];

      init_mock_device(OS_JPEG_BACKEND_MCU_YCBCR, caps, 4096u, 4096u);
      TEST_CHECK(os_jpeg_register_device(&g_dev_desc, &g_mock.base).code == OS_OK);
      TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h).code == OS_OK);
      TEST_CHECK(os_jpeg_surface_alloc(h, &sp, OS_DMA_ALLOC_FAST, &surf).code == OS_OK);

      for (j = 0u; j < 4u; j++)
        {
          os_jpeg_image_info img;

          jpg_len = build_test_jpeg(jpg, sizeof(jpg), 16u, 16u, k_chromas[j],
                                    0xC0u, true, false, true, false, true, 0u,
                                    NULL, 0u, NULL);
          TEST_CHECK(os_jpeg_probe(h, jpg, jpg_len, &img).code == OS_OK);
          TEST_CHECK(img.chroma == k_chromas[j]);
          TEST_CHECK(img.hw_decodable == (i == j));

          memset(&eopts, 0, sizeof(eopts));
          eopts.chroma = k_chromas[j];
          res = os_jpeg_encode(h, &surf, enc_out, sizeof(enc_out), &enc_len,
                               &eopts, OS_DEADLINE_INFINITE);
          if (i == j)
            {
              TEST_CHECK(res.code == OS_OK && enc_len > 0u);
            }
          else
            {
              TEST_CHECK(res.code == OS_UNSUPPORTED &&
                         os_jpeg_result_detail(res) == OS_JPEG_ERR_UNSUPPORTED_SOF);
            }
        }

      memset(&eopts, 0, sizeof(eopts));
      eopts.chroma = (os_jpeg_chroma)99u;
      TEST_CHECK(os_jpeg_encode(h, &surf, enc_out, sizeof(enc_out), &enc_len,
                                &eopts, OS_DEADLINE_INFINITE).code == OS_INVALID_ARGUMENT);

      TEST_CHECK(os_surface_free(&surf).code == OS_OK);
      TEST_CHECK(os_jpeg_close(h, OS_DEADLINE_INFINITE).code == OS_OK);
    }

  return 0;
}

typedef struct gb1_jpeg_abort_arg
{
  os_jpeg   h;
  os_result res;
} gb1_jpeg_abort_arg;

static test_thread_ret_t TEST_THREAD_CALL gb1_jpeg_abort_worker(void *arg)
{
  gb1_jpeg_abort_arg *a = (gb1_jpeg_abort_arg *)arg;
  a->res = os_jpeg_abort(a->h);
  return TEST_THREAD_RET_ZERO;
}

typedef struct gb1_jpeg_close_arg
{
  os_jpeg   h;
  os_result res;
} gb1_jpeg_close_arg;

static test_thread_ret_t TEST_THREAD_CALL gb1_jpeg_close_worker(void *arg)
{
  gb1_jpeg_close_arg *a = (gb1_jpeg_close_arg *)arg;
  a->res = os_jpeg_close(a->h, OS_DEADLINE_MS(2000));
  return TEST_THREAD_RET_ZERO;
}

static int test_gb1_jpeg_abort_drain_before_session_close(void)
{
  uint8_t jpg[512];
  size_t jpg_len;
  os_jpeg h = OS_JPEG_INVALID;
  os_surface surf;
  os_surface_spec sp = { 16u, 16u, OS_PIXEL_FMT_RGB565 };
  decode_thread_arg da;
  gb1_jpeg_abort_arg aa;
  gb1_jpeg_close_arg ca;
  test_thread_t t_dec;
  test_thread_t t_abort;
  test_thread_t t_close;

  TEST_CHECK(setup_topology() == 0);
  init_mock_device(OS_JPEG_BACKEND_MCU_YCBCR, FULL_MCU_CAPS, 4096u, 4096u);
  TEST_CHECK(nxsem_init(&g_mock.entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&g_mock.gate_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&g_mock.sig_abort_entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&g_mock.sig_abort_release_sem, 0, 0) == 0);
  g_mock.sems_init = true;
  g_mock.sig_abort_sems_init = true;

  TEST_CHECK(os_jpeg_register_device(&g_dev_desc, &g_mock.base).code == OS_OK);
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h).code == OS_OK);
  TEST_CHECK(os_jpeg_surface_alloc(h, &sp, OS_DMA_ALLOC_FAST, &surf).code == OS_OK);
  jpg_len = build_test_jpeg(jpg, sizeof(jpg), 16u, 16u, OS_JPEG_CHROMA_420,
                            0xC0u, true, false, true, false, true, 0u,
                            NULL, 0u, NULL);

  /* Block decode thread, then pause os_jpeg_abort() inside signal_abort() */
  g_mock.block_in_decode = true;
  g_mock.ignore_cancel_until_release = true;
  g_mock.hold_signal_abort = true;

  memset(&da, 0, sizeof(da));
  da.h = h;
  da.jpg = jpg;
  da.jpg_len = jpg_len;
  da.dst = &surf;
  da.deadline = OS_DEADLINE_INFINITE;
  TEST_CHECK(test_thread_start(&t_dec, decode_worker, &da));
  TEST_CHECK(nxsem_wait(&g_mock.entered_sem) == 0);

  memset(&aa, 0, sizeof(aa));
  aa.h = h;
  TEST_CHECK(test_thread_start(&t_abort, gb1_jpeg_abort_worker, &aa));
  TEST_CHECK(nxsem_wait(&g_mock.sig_abort_entered_sem) == 0);

  /* Unblock decode thread: finish_active_job() MUST drain in-flight
   * signal_abort() before calling abort_hw(), and last close MUST wait
   * before calling session_close().
   */
  (void)nxsem_post(&g_mock.gate_sem);
  memset(&ca, 0, sizeof(ca));
  ca.h = h;
  TEST_CHECK(test_thread_start(&t_close, gb1_jpeg_close_worker, &ca));
  test_sleep_ms(30u);
  TEST_CHECK(__atomic_load_n(&g_mock.abort_hw_calls, __ATOMIC_ACQUIRE) == 0u);
  TEST_CHECK(__atomic_load_n(&g_mock.session_close_calls,
                             __ATOMIC_ACQUIRE) == 0u);

  /* Release signal_abort() -> decode drains abort_ref, invokes abort_hw(),
   * exits with OS_CANCELLED, and close finishes calling session_close() once.
   */
  (void)nxsem_post(&g_mock.sig_abort_release_sem);
  TEST_CHECK(test_thread_join(t_abort));
  TEST_CHECK(test_thread_join(t_dec));
  TEST_CHECK(test_thread_join(t_close));
  TEST_CHECK(da.res.code == OS_CANCELLED);
  TEST_CHECK(aa.res.code == OS_OK);
  TEST_CHECK(ca.res.code == OS_OK);
  TEST_CHECK(g_mock.abort_hw_calls == 1u);
  TEST_CHECK(g_mock.session_close_calls == 1u);

  TEST_CHECK(os_surface_free(&surf).code == OS_OK);
  g_mock.hold_signal_abort = false;
  g_mock.sems_init = false;
  g_mock.sig_abort_sems_init = false;
  (void)nxsem_destroy(&g_mock.entered_sem);
  (void)nxsem_destroy(&g_mock.gate_sem);
  (void)nxsem_destroy(&g_mock.sig_abort_entered_sem);
  (void)nxsem_destroy(&g_mock.sig_abort_release_sem);
  return 0;
}

static int test_f8_jpeg_fail_closed_last_close_and_faulted_open(void)
{
  os_jpeg h = OS_JPEG_INVALID;
  os_jpeg h2 = OS_JPEG_INVALID;
  os_jpeg_state st;
  uint32_t open_before;

  TEST_CHECK(setup_topology() == 0);
  init_mock_device(OS_JPEG_BACKEND_MCU_YCBCR, FULL_MCU_CAPS, 4096u, 4096u);
  TEST_CHECK(os_jpeg_register_device(&g_dev_desc, &g_mock.base).code == OS_OK);
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h).code == OS_OK);

  /* Latch faulted state and make abort_hw() fail */
  g_dev_storage.faulted = true;
  g_mock.fail_abort_hw = true;
  g_mock.abort_hw_calls = 0u;
  g_mock.session_close_calls = 0u;

  /* Last close MUST invoke abort_hw(), skip session_close(), keep faulted */
  TEST_CHECK(os_jpeg_close(h, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(g_mock.abort_hw_calls == 1u &&
             g_mock.session_close_calls == 0u &&
             g_dev_storage.faulted);

  /* First open while abort_hw() still fails MUST fail OS_IO_ERROR without session_open() */
  open_before = g_mock.session_open_calls;
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h2).code == OS_IO_ERROR);
  TEST_CHECK(g_mock.abort_hw_calls == 2u &&
             g_mock.session_open_calls == open_before &&
             g_dev_storage.faulted);

  /* Once abort_hw() succeeds, open closes the deferred prior session,
   * clears faulted, and then opens the new session cleanly.
   */
  g_mock.fail_abort_hw = false;
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h2).code == OS_OK);
  TEST_CHECK(g_mock.abort_hw_calls == 3u &&
             g_mock.session_close_calls == 1u &&
             g_mock.session_open_calls == open_before + 1u &&
             g_mock.session_open_ok_calls == open_before + 1u &&
             g_mock.saw_faulted_in_session_close &&
             !g_dev_storage.faulted);
  TEST_CHECK(os_jpeg_get_state(h2, &st).code == OS_OK && !st.faulted);

  /* Faulted last close when abort_hw() succeeds calls session_close() & clears faulted */
  g_dev_storage.faulted = true;
  TEST_CHECK(os_jpeg_close(h2, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(g_mock.abort_hw_calls == 4u &&
             g_mock.session_close_calls == 2u &&
             g_mock.session_open_ok_calls == 2u &&
             !g_dev_storage.faulted);

  /* [C-Q1] family_reset while faulted & abort_hw() fails latches sticky
   * quarantine, retains hw->owner + faulted, and rejects re-registration.
   */
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h2).code == OS_OK);
  g_dev_storage.faulted = true;
  g_mock.fail_abort_hw = true;
  g_mock.session_close_calls = 0u;
  os_jpeg_family_reset();
  TEST_CHECK(g_mock.session_close_calls == 0u);
  TEST_CHECK(g_dev_storage.faulted);
  TEST_CHECK(g_mock.base.owner == &g_dev_storage);
  TEST_CHECK(os_jpeg_register_device(&g_dev_desc, &g_mock.base).code == OS_BUSY);

  g_mock.fail_abort_hw = false;
  g_mock.base.owner = NULL;
  memset(&g_dev_storage, 0, sizeof(g_dev_storage));
  os_jpeg_family_reset();
  return 0;
}

static int test_d2_p1_2_faulted_recovery_session_balance(void)
{
  os_jpeg h1 = OS_JPEG_INVALID;
  os_jpeg h2 = OS_JPEG_INVALID;
  os_jpeg_state st;

  /* (a) Faulted on_last_close (skipped session_close) followed by successful
   * recovery on_first_open invokes abort_hw -> session_close -> session_open
   * and maintains exact 1:1 session open/close balance.
   */
  TEST_CHECK(setup_topology() == 0);
  init_mock_device(OS_JPEG_BACKEND_MCU_YCBCR, FULL_MCU_CAPS, 4096u, 4096u);
  TEST_CHECK(os_jpeg_register_device(&g_dev_desc, &g_mock.base).code == OS_OK);
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h1).code == OS_OK);
  TEST_CHECK(g_mock.session_open_ok_calls == 1u &&
             g_mock.session_close_calls == 0u);

  g_dev_storage.faulted = true;
  g_mock.fail_abort_hw = true;
  TEST_CHECK(os_jpeg_close(h1, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(g_mock.session_open_ok_calls == 1u &&
             g_mock.session_close_calls == 0u &&
             g_dev_storage.faulted);

  g_mock.lifecycle_seq_count = 0u;
  g_mock.saw_faulted_in_session_close = false;
  g_mock.fail_abort_hw = false;
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h2).code == OS_OK);
  TEST_CHECK(g_mock.lifecycle_seq_count == 3u &&
             g_mock.lifecycle_seq[0] == 3u &&
             g_mock.lifecycle_seq[1] == 2u &&
             g_mock.lifecycle_seq[2] == 1u);
  TEST_CHECK(g_mock.saw_faulted_in_session_close && !g_dev_storage.faulted);
  TEST_CHECK(g_mock.session_open_calls == 2u &&
             g_mock.session_open_ok_calls == 2u &&
             g_mock.session_close_calls == 1u);
  TEST_CHECK(os_jpeg_get_state(h2, &st).code == OS_OK && !st.faulted);

  TEST_CHECK(os_jpeg_close(h2, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(g_mock.session_open_calls == 2u &&
             g_mock.session_open_ok_calls == 2u &&
             g_mock.session_close_calls == 2u);

  /* (b) Faulted on_last_close followed by recovery on_first_open where
   * session_open() fails: prior session MUST already be cleanly closed
   * (balanced session_open_ok_calls == session_close_calls) with zero leak
   * across os_jpeg_family_reset().
   */
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h1).code == OS_OK);
  TEST_CHECK(g_mock.session_open_ok_calls == 3u &&
             g_mock.session_close_calls == 2u);

  g_dev_storage.faulted = true;
  g_mock.fail_abort_hw = true;
  TEST_CHECK(os_jpeg_close(h1, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(g_mock.session_open_ok_calls == 3u &&
             g_mock.session_close_calls == 2u &&
             g_dev_storage.faulted);

  g_mock.lifecycle_seq_count = 0u;
  g_mock.saw_faulted_in_session_close = false;
  g_mock.fail_abort_hw = false;
  g_mock.fail_session_open = true;
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h2).code == OS_IO_ERROR);
  TEST_CHECK(h2.v == 0u);
  TEST_CHECK(g_mock.lifecycle_seq_count == 3u &&
             g_mock.lifecycle_seq[0] == 3u &&
             g_mock.lifecycle_seq[1] == 2u &&
             g_mock.lifecycle_seq[2] == 1u);
  TEST_CHECK(g_mock.saw_faulted_in_session_close && !g_dev_storage.faulted);
  TEST_CHECK(g_mock.session_open_ok_calls == 3u &&
             g_mock.session_close_calls == 3u);

  /* family_reset must NOT double-close or quarantine after clean prior close */
  os_jpeg_family_reset();
  TEST_CHECK(g_mock.session_open_ok_calls == 3u &&
             g_mock.session_close_calls == 3u &&
             g_mock.base.owner == NULL);

  /* Fresh re-register + open + close maintains exact 1:1 balance */
  g_mock.fail_session_open = false;
  TEST_CHECK(os_jpeg_register_device(&g_dev_desc, &g_mock.base).code == OS_OK);
  TEST_CHECK(os_jpeg_open_device(&g_dev_desc, &h2).code == OS_OK);
  TEST_CHECK(os_jpeg_close(h2, OS_DEADLINE_MS(200)).code == OS_OK);
  TEST_CHECK(g_mock.session_open_ok_calls == 4u &&
             g_mock.session_close_calls == 4u);

  os_jpeg_family_reset();
  return 0;
}

int main(void)
{
  if (test_registration_and_info() != 0)
    {
      return 1;
    }
  if (test_header_parser_matrix() != 0)
    {
      return 1;
    }
  if (test_ycbcr_clamping_matrix_and_clip() != 0)
    {
      return 1;
    }
  if (test_surface_coherency_both_modes() != 0)
    {
      return 1;
    }
  if (test_concurrency_cancel_close_and_fault_recovery() != 0)
    {
      return 1;
    }
  if (test_w2_jpg_1_fifo_gate_cancel_and_reset() != 0)
    {
      return 1;
    }
  if (test_w2_jpg_2_reregister_isr_direct_rgb_and_chroma() != 0)
    {
      return 1;
    }
  if (test_gb1_jpeg_abort_drain_before_session_close() != 0)
    {
      return 1;
    }
  if (test_f8_jpeg_fail_closed_last_close_and_faulted_open() != 0)
    {
      return 1;
    }
  if (test_d2_p1_2_faulted_recovery_session_balance() != 0)
    {
      return 1;
    }

  os_jpeg_family_reset();
  os_dma_reset();
  printf("ALL JPEG FAMILY TESTS PASSED\n");
  return 0;
}
