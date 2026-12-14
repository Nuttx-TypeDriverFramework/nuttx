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
#include <nuttx/typed/backend/gfx2d.h>
#include <nuttx/typed/backend/gfx2d_storage.h>
#include <nuttx/typed/backend/surface.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/gfx2d.h>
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

#define MASTER_GFX  11u
#define CACHE_LINE  32u
#define DMA_OFFSET  ((uintptr_t)0x10000000u)

#define ALL_SRC_FMTS \
  (OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB888) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_XRGB8888) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ARGB8888) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ARGB1555) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ARGB4444) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_A8) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_BGR888) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_XBGR8888) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ABGR8888))

#define ALL_DST_FMTS (ALL_SRC_FMTS & ~OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_A8))

#define ALL_CAPS \
  (OS_GFX2D_CAP_FILL | OS_GFX2D_CAP_FILL_BLEND | OS_GFX2D_CAP_BLIT | \
   OS_GFX2D_CAP_PFC | OS_GFX2D_CAP_BLEND | OS_GFX2D_CAP_BLEND_BG | \
   OS_GFX2D_CAP_MASK_BLEND | OS_GFX2D_CAP_ALPHA_MOD | OS_GFX2D_CAP_BYTE_STRIDE)

/* =========================================================================
 * Simulated Memory Windows & Cache Telemetry
 * =========================================================================
 */

static _Alignas(64) uint8_t g_wb_heap[65536];
static _Alignas(64) uint8_t g_wb_ext[32768];
static _Alignas(64) uint8_t g_alias_cpu[32768];
static _Alignas(64) uint8_t g_flash_ro[16384];
static _Alignas(64) uint8_t g_dtcm_unreach[8192];
static _Alignas(64) uint8_t g_high_buf[4096];

typedef enum cache_event_kind
{
  CACHE_EV_CLEAN = 1u,
  CACHE_EV_INV   = 2u,
  CACHE_EV_CI    = 3u
} cache_event_kind;

typedef struct cache_log_state
{
  uint32_t         clean_calls;
  uint32_t         inv_calls;
  uint32_t         ci_calls;
  uint32_t         seq_count;
  cache_event_kind seq[32];
  uintptr_t        seq_addr[32];
  bool             abort_on_ci;
  os_gfx2d         abort_handle;
} cache_log_state;

static cache_log_state g_clog;

static void clog_reset(void)
{
  memset(&g_clog, 0, sizeof(g_clog));
}

static void clog_record(cache_event_kind k, uintptr_t addr)
{
  if (g_clog.seq_count < 32u)
    {
      g_clog.seq[g_clog.seq_count] = k;
      g_clog.seq_addr[g_clog.seq_count] = addr;
      g_clog.seq_count++;
    }
}

static void sim_clean(uintptr_t addr, size_t len)
{
  (void)len;
  g_clog.clean_calls++;
  clog_record(CACHE_EV_CLEAN, addr);
}

static void sim_inv(uintptr_t addr, size_t len)
{
  (void)len;
  g_clog.inv_calls++;
  clog_record(CACHE_EV_INV, addr);
}

static void sim_ci(uintptr_t addr, size_t len)
{
  (void)len;
  g_clog.ci_calls++;
  clog_record(CACHE_EV_CI, addr);
  if (g_clog.abort_on_ci)
    {
      g_clog.abort_on_ci = false;
      (void)os_gfx2d_abort(g_clog.abort_handle);
    }
}

static const os_cache_ops g_cache_ops =
{
  .clean = sim_clean,
  .invalidate = sim_inv,
  .clean_invalidate = sim_ci
};

static int setup_topology(bool cacheless)
{
  static os_memory_window wins[6];
  static os_dma_heap_desc heaps[1];
  os_memory_topology topo;
  uint8_t policy = cacheless ? OS_CACHE_POLICY_NONE : OS_CACHE_POLICY_WRITE_BACK;
  uint16_t line = cacheless ? 0u : CACHE_LINE;
  uint64_t gfx_mask = (UINT64_C(1) << OS_DMA_MASTER_CPU) |
                      (UINT64_C(1) << MASTER_GFX);

  os_dma_reset();
  clog_reset();
  memset(wins, 0, sizeof(wins));
  memset(heaps, 0, sizeof(heaps));
  memset(&topo, 0, sizeof(topo));

  /* 0: DMA-capable heap RAM (translated bus address) */
  wins[0].name = "WB_HEAP";
  wins[0].cpu_base = (uintptr_t)g_wb_heap;
  wins[0].dma_base = (uintptr_t)g_wb_heap + DMA_OFFSET;
  wins[0].size = sizeof(g_wb_heap);
  wins[0].master_mask = gfx_mask;
  wins[0].access = OS_MEMORY_ACCESS_RW;
  wins[0].cache_policy = policy;
  wins[0].cache_line_bytes = line;

  /* 1: DMA-capable external RAM */
  wins[1].name = "WB_EXT";
  wins[1].cpu_base = (uintptr_t)g_wb_ext;
  wins[1].dma_base = (uintptr_t)g_wb_ext + DMA_OFFSET;
  wins[1].size = sizeof(g_wb_ext);
  wins[1].master_mask = gfx_mask;
  wins[1].access = OS_MEMORY_ACCESS_RW;
  wins[1].cache_policy = policy;
  wins[1].cache_line_bytes = line;

  /* 2: CPU alias window mapping onto the exact same physical dma_base as WB_EXT */
  wins[2].name = "ALIAS_EXT";
  wins[2].cpu_base = (uintptr_t)g_alias_cpu;
  wins[2].dma_base = (uintptr_t)g_wb_ext + DMA_OFFSET;
  wins[2].size = sizeof(g_alias_cpu);
  wins[2].master_mask = gfx_mask;
  wins[2].access = OS_MEMORY_ACCESS_RW;
  wins[2].cache_policy = policy;
  wins[2].cache_line_bytes = line;

  /* 3: Immutable ROM/Flash read-only window */
  wins[3].name = "FLASH_RO";
  wins[3].cpu_base = (uintptr_t)g_flash_ro;
  wins[3].dma_base = (uintptr_t)g_flash_ro + DMA_OFFSET;
  wins[3].size = sizeof(g_flash_ro);
  wins[3].master_mask = gfx_mask;
  wins[3].access = OS_MEMORY_ACCESS_READ;
  wins[3].cache_policy = OS_CACHE_POLICY_NONE;
  wins[3].cache_line_bytes = 0u;

  /* 4: CPU-only RAM (unreachable by MASTER_GFX, e.g. tight local RAM) */
  wins[4].name = "CPU_ONLY";
  wins[4].cpu_base = (uintptr_t)g_dtcm_unreach;
  wins[4].dma_base = (uintptr_t)g_dtcm_unreach;
  wins[4].size = sizeof(g_dtcm_unreach);
  wins[4].master_mask = (UINT64_C(1) << OS_DMA_MASTER_CPU);
  wins[4].access = OS_MEMORY_ACCESS_RW;
  wins[4].cache_policy = OS_CACHE_POLICY_NONE;
  wins[4].cache_line_bytes = 0u;

  /* 5: High physical bus window touching UINTPTR_MAX (wraparound boundary test) */
  wins[5].name = "HIGH_END";
  wins[5].cpu_base = (uintptr_t)g_high_buf;
  wins[5].dma_base = UINTPTR_MAX - (sizeof(g_high_buf) - 1u);
  wins[5].size = sizeof(g_high_buf);
  wins[5].master_mask = gfx_mask;
  wins[5].access = OS_MEMORY_ACCESS_RW;
  wins[5].cache_policy = policy;
  wins[5].cache_line_bytes = line;

  heaps[0].name = "main_heap";
  heaps[0].cpu_base = (uintptr_t)g_wb_heap;
  heaps[0].dma_base = (uintptr_t)g_wb_heap + DMA_OFFSET;
  heaps[0].size = sizeof(g_wb_heap);
  heaps[0].master_mask = gfx_mask;
  heaps[0].preference = OS_DMA_HEAP_ONCHIP_FAST;

  topo.windows = wins;
  topo.window_count = 6u;
  topo.cache_ops = cacheless ? NULL : &g_cache_ops;
  topo.heaps = heaps;
  topo.heap_count = 1u;

  TEST_CHECK(os_dma_set_memory_topology(&topo).code == OS_OK);
  return 0;
}

/* =========================================================================
 * Reference Straight-Alpha Software Rasterizer (for pixel-exact checks)
 * =========================================================================
 */

static uint8_t *bus_to_cpu_rw(uintptr_t bus_addr)
{
  if (bus_addr >= (uintptr_t)g_wb_heap + DMA_OFFSET &&
      bus_addr < (uintptr_t)g_wb_heap + DMA_OFFSET + sizeof(g_wb_heap))
    {
      return (uint8_t *)(bus_addr - DMA_OFFSET);
    }
  if (bus_addr >= (uintptr_t)g_wb_ext + DMA_OFFSET &&
      bus_addr < (uintptr_t)g_wb_ext + DMA_OFFSET + sizeof(g_wb_ext))
    {
      return (uint8_t *)(bus_addr - DMA_OFFSET);
    }
  if (bus_addr >= (uintptr_t)g_flash_ro + DMA_OFFSET &&
      bus_addr < (uintptr_t)g_flash_ro + DMA_OFFSET + sizeof(g_flash_ro))
    {
      return (uint8_t *)(bus_addr - DMA_OFFSET);
    }
  return NULL;
}

static uint32_t unpack_px(const uint8_t *p, os_pixel_format fmt)
{
  switch (fmt)
    {
      case OS_PIXEL_FMT_RGB565:
        {
          uint16_t v = (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
          uint32_t r = ((v >> 11) & 0x1Fu);
          uint32_t g = ((v >> 5) & 0x3Fu);
          uint32_t b = (v & 0x1Fu);
          r = (r << 3) | (r >> 2);
          g = (g << 2) | (g >> 4);
          b = (b << 3) | (b >> 2);
          return 0xFF000000u | (r << 16) | (g << 8) | b;
        }
      case OS_PIXEL_FMT_RGB888:
        return 0xFF000000u | ((uint32_t)p[2] << 16) |
               ((uint32_t)p[1] << 8) | (uint32_t)p[0];
      case OS_PIXEL_FMT_BGR888:
        return 0xFF000000u | ((uint32_t)p[0] << 16) |
               ((uint32_t)p[1] << 8) | (uint32_t)p[2];
      case OS_PIXEL_FMT_XRGB8888:
        return 0xFF000000u | ((uint32_t)p[2] << 16) |
               ((uint32_t)p[1] << 8) | (uint32_t)p[0];
      case OS_PIXEL_FMT_ARGB8888:
        return ((uint32_t)p[3] << 24) | ((uint32_t)p[2] << 16) |
               ((uint32_t)p[1] << 8) | (uint32_t)p[0];
      case OS_PIXEL_FMT_XBGR8888:
        return 0xFF000000u | ((uint32_t)p[0] << 16) |
               ((uint32_t)p[1] << 8) | (uint32_t)p[2];
      case OS_PIXEL_FMT_ABGR8888:
        return ((uint32_t)p[3] << 24) | ((uint32_t)p[0] << 16) |
               ((uint32_t)p[1] << 8) | (uint32_t)p[2];
      case OS_PIXEL_FMT_A8:
        return ((uint32_t)p[0] << 24);
      default:
        return 0u;
    }
}

static void pack_px(uint8_t *p, os_pixel_format fmt, uint32_t argb)
{
  uint8_t a = (uint8_t)(argb >> 24);
  uint8_t r = (uint8_t)(argb >> 16);
  uint8_t g = (uint8_t)(argb >> 8);
  uint8_t b = (uint8_t)argb;

  switch (fmt)
    {
      case OS_PIXEL_FMT_RGB565:
        {
          uint16_t v = (uint16_t)((((uint16_t)r & 0xF8u) << 8) |
                                  (((uint16_t)g & 0xFCu) << 3) |
                                  ((uint16_t)b >> 3));
          p[0] = (uint8_t)(v & 0xFFu);
          p[1] = (uint8_t)(v >> 8);
          break;
        }
      case OS_PIXEL_FMT_RGB888:
        p[0] = b;
        p[1] = g;
        p[2] = r;
        break;
      case OS_PIXEL_FMT_BGR888:
        p[0] = r;
        p[1] = g;
        p[2] = b;
        break;
      case OS_PIXEL_FMT_XRGB8888:
        p[0] = b;
        p[1] = g;
        p[2] = r;
        p[3] = a;
        break;
      case OS_PIXEL_FMT_ARGB8888:
        p[0] = b;
        p[1] = g;
        p[2] = r;
        p[3] = a;
        break;
      case OS_PIXEL_FMT_XBGR8888:
        p[0] = r;
        p[1] = g;
        p[2] = b;
        p[3] = a;
        break;
      case OS_PIXEL_FMT_ABGR8888:
        p[0] = r;
        p[1] = g;
        p[2] = b;
        p[3] = a;
        break;
      default:
        break;
    }
}

static uint32_t apply_alpha_mod(uint32_t argb, uint8_t mode, uint8_t alpha)
{
  uint32_t a = (argb >> 24) & 0xFFu;
  if (mode == (uint8_t)OS_GFX2D_ALPHA_REPLACE)
    {
      a = alpha;
    }
  else if (mode == (uint8_t)OS_GFX2D_ALPHA_MULTIPLY)
    {
      a = (a * (uint32_t)alpha) / 255u;
    }
  return (a << 24) | (argb & 0x00FFFFFFu);
}

static uint32_t src_over_straight(uint32_t fg, uint32_t bg)
{
  uint32_t af = (fg >> 24) & 0xFFu;
  uint32_t ab = (bg >> 24) & 0xFFu;
  uint32_t a_out = af + ab - (af * ab) / 255u;
  uint32_t r_out;
  uint32_t g_out;
  uint32_t b_out;
  uint32_t bg_w;

  if (a_out == 0u)
    {
      return 0u;
    }

  bg_w = ab * (255u - af);
  r_out = (((fg >> 16) & 0xFFu) * af * 255u + ((bg >> 16) & 0xFFu) * bg_w) /
          (a_out * 255u);
  g_out = (((fg >> 8) & 0xFFu) * af * 255u + ((bg >> 8) & 0xFFu) * bg_w) /
          (a_out * 255u);
  b_out = ((fg & 0xFFu) * af * 255u + (bg & 0xFFu) * bg_w) / (a_out * 255u);
  return (a_out << 24) | (r_out << 16) | (g_out << 8) | b_out;
}

static void sw_raster_op(const os_gfx2d_hw_op *op)
{
  uint8_t *dst_base = bus_to_cpu_rw(op->dst_addr);
  const uint8_t *fg_base = op->fg_addr ? bus_to_cpu_rw(op->fg_addr) : NULL;
  const uint8_t *bg_base = op->bg_addr ? bus_to_cpu_rw(op->bg_addr) : NULL;
  os_pixel_format dfmt = (os_pixel_format)op->dst_format;
  os_pixel_format ffmt = (os_pixel_format)op->fg_format;
  os_pixel_format bfmt = (os_pixel_format)op->bg_format;
  uint32_t dbpp = os_pixel_format_bpp(dfmt);
  uint32_t fbpp = op->fg_format ? os_pixel_format_bpp(ffmt) : 0u;
  uint32_t bbpp = op->bg_format ? os_pixel_format_bpp(bfmt) : 0u;
  uint16_t row;
  uint16_t col;

  if (dst_base == NULL)
    {
      return;
    }

  for (row = 0u; row < op->height; row++)
    {
      uint8_t *dp = dst_base + (size_t)row * op->dst_stride_bytes;
      const uint8_t *fp = fg_base
                            ? fg_base + (size_t)row * op->fg_stride_bytes
                            : NULL;
      const uint8_t *bp = bg_base
                            ? bg_base + (size_t)row * op->bg_stride_bytes
                            : NULL;

      for (col = 0u; col < op->width; col++)
        {
          uint32_t out = 0u;
          switch ((os_gfx2d_op)op->op)
            {
              case OS_GFX2D_OP_FILL:
                out = op->color_argb8888;
                if (dfmt == OS_PIXEL_FMT_XRGB8888 ||
                    dfmt == OS_PIXEL_FMT_XBGR8888)
                  {
                    out |= 0xFF000000u;
                  }
                break;

              case OS_GFX2D_OP_FILL_BLEND:
                out = src_over_straight(op->color_argb8888,
                                        unpack_px(bp + col * bbpp, bfmt));
                break;

              case OS_GFX2D_OP_BLIT:
                if (ffmt == dfmt &&
                    op->fg_alpha_mode == (uint8_t)OS_GFX2D_ALPHA_PASSTHROUGH)
                  {
                    memcpy(dp + col * dbpp, fp + col * fbpp, dbpp);
                    continue;
                  }
                out = apply_alpha_mod(unpack_px(fp + col * fbpp, ffmt),
                                      op->fg_alpha_mode, op->fg_alpha);
                if (dfmt == OS_PIXEL_FMT_XRGB8888 ||
                    dfmt == OS_PIXEL_FMT_XBGR8888)
                  {
                    out |= 0xFF000000u;
                  }
                break;

              case OS_GFX2D_OP_BLEND:
                out = src_over_straight(
                    apply_alpha_mod(unpack_px(fp + col * fbpp, ffmt),
                                    op->fg_alpha_mode, op->fg_alpha),
                    unpack_px(bp + col * bbpp, bfmt));
                break;

              case OS_GFX2D_OP_BLEND_BG:
                out = src_over_straight(
                    apply_alpha_mod(unpack_px(fp + col * fbpp, ffmt),
                                    op->fg_alpha_mode, op->fg_alpha),
                    op->color_argb8888);
                break;

              case OS_GFX2D_OP_MASK_BLEND:
                {
                  uint32_t m = fp[col];
                  uint32_t ca = (op->color_argb8888 >> 24) & 0xFFu;
                  uint32_t eff_a = (ca * m) / 255u;
                  uint32_t ink = (eff_a << 24) |
                                 (op->color_argb8888 & 0x00FFFFFFu);
                  out = src_over_straight(ink, unpack_px(bp + col * bbpp, bfmt));
                  break;
                }

              default:
                break;
            }
          pack_px(dp + col * dbpp, dfmt, out);
        }
    }
}

/* =========================================================================
 * Configurable Sync (OS_OK) / Async (OS_PENDING) Mock Backend
 * =========================================================================
 */

typedef struct mock_gfx2d_t
{
  os_gfx2d_backend backend;
  spinlock_t       lock;
  bool             async_mode;
  bool             mixed_mode; /* odd ops OS_OK, even ops OS_PENDING */
  bool             raster_enabled;
  bool             auto_complete_async;
  bool             hw_active;
  bool             session_open_fail;
  bool             abort_returns_timeout;
  bool             abort_fires_tcif_race;
  bool             abort_wait_gate;
  bool             saw_faulted_in_session_close;
  uint32_t         fail_start_at_call; /* 1-based; 0 = disabled */
  os_result        fail_start_res;
  uint32_t         fail_irq_at_call;   /* 1-based; 0 = disabled */
  os_result        fail_irq_res;
  uint32_t         open_calls;
  uint32_t         open_ok_calls;
  uint32_t         close_calls;
  uint32_t         start_calls;
  uint32_t         abort_calls;
  uint32_t         lifecycle_seq_count;
  uint8_t          lifecycle_seq[16];
  uint32_t         max_log;
  uint32_t         log_count;
  os_gfx2d_hw_op   last_op;
  os_gfx2d_hw_op   log[64];
  uint32_t         fifo_order[8];
  uint32_t         fifo_count;

  /* Optional hooks invoked during start() */
  void           (*on_start_hook)(struct mock_gfx2d_t *m, uint32_t call_idx);
  os_surface      *hook_surf;
  os_gfx2d         hook_handle;

  /* Threaded IRQ simulation & synchronization gates */
  sem_t            irq_kick_sem;
  sem_t            started_sem;
  sem_t            abort_entered_sem;
  sem_t            abort_gate_sem;
  bool             irq_thread_stop;
  bool             irq_thread_running;
  test_thread_t    irq_thread;
} mock_gfx2d_t;

static os_gfx2d_dev g_dev_storage;
static os_gfx2d_family_config_t g_fcfg;
static os_device_desc g_dev_desc;
static mock_gfx2d_t g_mock;

static test_thread_ret_t TEST_THREAD_CALL mock_irq_worker(void *arg)
{
  mock_gfx2d_t *m = (mock_gfx2d_t *)arg;

  for (;;)
    {
      bool should_complete = false;
      os_result status = OS_RESULT_OK;
      irqstate_t flags;

      (void)nxsem_wait_uninterruptible(&m->irq_kick_sem);
      flags = spin_lock_irqsave(&m->lock);
      if (m->irq_thread_stop)
        {
          spin_unlock_irqrestore(&m->lock, flags);
          break;
        }
      if (m->hw_active)
        {
          m->hw_active = false;
          should_complete = true;
          if (m->fail_irq_at_call != 0u && m->start_calls == m->fail_irq_at_call)
            {
              status = m->fail_irq_res;
            }
        }
      /* Release backend lock BEFORE invoking os_gfx2d_backend_on_done()! */
      spin_unlock_irqrestore(&m->lock, flags);

      if (should_complete)
        {
          os_gfx2d_backend_on_done(&m->backend, status);
        }
    }

  return TEST_THREAD_RET_ZERO;
}

static void mock_record_lifecycle(mock_gfx2d_t *m, uint8_t ev)
{
  if (m->lifecycle_seq_count < 16u)
    {
      m->lifecycle_seq[m->lifecycle_seq_count++] = ev;
    }
}

static os_result mock_session_open(os_gfx2d_backend *b)
{
  mock_gfx2d_t *m = OS_CONTAINER_OF(b, mock_gfx2d_t, backend);
  irqstate_t flags = spin_lock_irqsave(&m->lock);
  m->open_calls++;
  mock_record_lifecycle(m, 1u);
  if (m->session_open_fail)
    {
      spin_unlock_irqrestore(&m->lock, flags);
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_GFX2D, 0u, 0u };
    }
  m->open_ok_calls++;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static void mock_session_close(os_gfx2d_backend *b)
{
  mock_gfx2d_t *m = OS_CONTAINER_OF(b, mock_gfx2d_t, backend);
  irqstate_t flags = spin_lock_irqsave(&m->lock);
  m->close_calls++;
  mock_record_lifecycle(m, 2u);
  if (b->owner != NULL)
    {
      m->saw_faulted_in_session_close = b->owner->faulted;
    }
  spin_unlock_irqrestore(&m->lock, flags);
}

static os_result mock_start(os_gfx2d_backend *b, const os_gfx2d_hw_op *op)
{
  mock_gfx2d_t *m = OS_CONTAINER_OF(b, mock_gfx2d_t, backend);
  uint32_t call_idx;
  bool use_async;
  bool auto_kick;
  void (*hook)(mock_gfx2d_t *, uint32_t);
  irqstate_t flags;

  flags = spin_lock_irqsave(&m->lock);
  m->start_calls++;
  call_idx = m->start_calls;
  if (m->fail_start_at_call != 0u && call_idx == m->fail_start_at_call)
    {
      os_result r = m->fail_start_res;
      spin_unlock_irqrestore(&m->lock, flags);
      return r;
    }

  m->last_op = *op;
  if (m->log_count < 64u)
    {
      m->log[m->log_count++] = *op;
    }
  if (m->raster_enabled)
    {
      sw_raster_op(op);
    }

  if (m->mixed_mode)
    {
      use_async = ((call_idx % 2u) == 0u);
    }
  else
    {
      use_async = m->async_mode;
    }

  auto_kick = m->auto_complete_async;
  hook = m->on_start_hook;
  if (use_async)
    {
      m->hw_active = true;
    }
  spin_unlock_irqrestore(&m->lock, flags);

  if (hook != NULL)
    {
      hook(m, call_idx);
    }

  (void)nxsem_post(&m->started_sem);
  if (use_async)
    {
      if (auto_kick)
        {
          (void)nxsem_post(&m->irq_kick_sem);
        }
      return (os_result){ OS_PENDING, 0u, 0u, 0u };
    }

  return OS_RESULT_OK;
}

static os_result mock_abort_hw(os_gfx2d_backend *b)
{
  mock_gfx2d_t *m = OS_CONTAINER_OF(b, mock_gfx2d_t, backend);
  bool fire_race;
  bool wait_gate;
  bool ret_timeout;
  irqstate_t flags;

  /* abort_hw MUST run in thread context, never ISR */
  if (up_interrupt_context())
    {
      return (os_result){ OS_INVALID_CONTEXT, OS_DOMAIN_GFX2D, 0u, 0u };
    }

  flags = spin_lock_irqsave(&m->lock);
  m->abort_calls++;
  mock_record_lifecycle(m, 3u);
  fire_race = m->abort_fires_tcif_race && m->hw_active;
  wait_gate = m->abort_wait_gate;
  ret_timeout = m->abort_returns_timeout;
  m->hw_active = false;
  spin_unlock_irqrestore(&m->lock, flags);

  (void)nxsem_post(&m->abort_entered_sem);

  if (wait_gate)
    {
      (void)nxsem_wait_uninterruptible(&m->abort_gate_sem);
    }

  if (fire_race)
    {
      /* Simulate TCIF completing the in-flight op just before abort settled */
      os_gfx2d_backend_on_done(b, OS_RESULT_OK);
    }

  return ret_timeout
           ? (os_result){ OS_TIMEOUT, OS_DOMAIN_GFX2D, 0u, 0u }
           : OS_RESULT_OK;
}

static const os_gfx2d_backend_ops g_mock_ops =
{
  .session_open = mock_session_open,
  .session_close = mock_session_close,
  .start = mock_start,
  .abort_hw = mock_abort_hw
};

static void mock_teardown(void)
{
  if (g_mock.irq_thread_running)
    {
      irqstate_t flags = spin_lock_irqsave(&g_mock.lock);
      g_mock.irq_thread_stop = true;
      spin_unlock_irqrestore(&g_mock.lock, flags);
      (void)nxsem_post(&g_mock.irq_kick_sem);
      (void)test_thread_join(g_mock.irq_thread);
      g_mock.irq_thread_running = false;
    }

  os_gfx2d_family_reset();
  (void)nxsem_destroy(&g_mock.irq_kick_sem);
  (void)nxsem_destroy(&g_mock.started_sem);
  (void)nxsem_destroy(&g_mock.abort_entered_sem);
  (void)nxsem_destroy(&g_mock.abort_gate_sem);
}

static int mock_setup_ex(bool cacheless,
                         uint32_t caps,
                         uint16_t surf_align,
                         uint16_t src_align,
                         uint32_t max_line_off,
                         bool start_irq_thread)
{
  if (setup_topology(cacheless) != 0)
    {
      return 1;
    }

  memset(&g_dev_storage, 0, sizeof(g_dev_storage));
  memset(&g_fcfg, 0, sizeof(g_fcfg));
  memset(&g_dev_desc, 0, sizeof(g_dev_desc));
  memset(&g_mock, 0, sizeof(g_mock));

  spin_lock_init(&g_mock.lock);
  TEST_CHECK(nxsem_init(&g_mock.irq_kick_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&g_mock.started_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&g_mock.abort_entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&g_mock.abort_gate_sem, 0, 0) == 0);

  g_mock.backend.ops = &g_mock_ops;
  g_mock.backend.dma_master_id = MASTER_GFX;
  g_mock.backend.info.caps = caps;
  g_mock.backend.info.supported_src_formats = ALL_SRC_FMTS;
  g_mock.backend.info.supported_dst_formats = ALL_DST_FMTS;
  g_mock.backend.info.clock_hz = 240000000u;
  g_mock.backend.info.max_line_offset_bytes = max_line_off;
  g_mock.backend.info.max_width = 4096u;
  g_mock.backend.info.max_height = 4096u;
  g_mock.backend.info.surface_align_bytes = surf_align;
  g_mock.backend.info.src_align_bytes = src_align;

  g_dev_desc.name = "gfx0";
  g_dev_desc.family = OS_FAMILY_GFX2D;
  g_dev_desc.state = OS_DEVICE_STATE_READY;
  g_dev_desc.family_config = (uint8_t *)(uintptr_t)&g_fcfg;
  g_dev_desc.runtime = (uint8_t *)(uintptr_t)&g_dev_storage;

  TEST_CHECK(os_gfx2d_register_device(&g_dev_desc, &g_mock.backend).code == OS_OK);
  TEST_CHECK(g_mock.backend.owner == &g_dev_storage);

  if (start_irq_thread)
    {
      TEST_CHECK(test_thread_start(&g_mock.irq_thread, mock_irq_worker, &g_mock));
      g_mock.irq_thread_running = true;
    }

  return 0;
}

/* =========================================================================
 * 1. Registration Negative Gates, Lifecycle & ISR Safety
 * =========================================================================
 */

static int test_registration_and_lifecycle(void)
{
  os_gfx2d h1 = OS_GFX2D_INVALID;
  os_gfx2d h2 = OS_GFX2D_INVALID;
  os_gfx2d_info info;
  os_gfx2d_state st;
  os_gfx2d_backend bad_b;
  os_gfx2d_backend_ops bad_ops;
  os_device_desc bad_dev;
  os_gfx2d_family_config_t bad_fcfg;
  os_gfx2d_alias bad_alias = { "missing_gfx", false };
  uint32_t done = 99u;
  os_result r;

  TEST_CHECK(setup_topology(false) == 0);
  memset(&g_dev_storage, 0, sizeof(g_dev_storage));
  memset(&g_fcfg, 0, sizeof(g_fcfg));
  memset(&bad_dev, 0, sizeof(bad_dev));
  memset(&bad_b, 0, sizeof(bad_b));

  bad_dev.family = OS_FAMILY_GFX2D;
  bad_dev.state = OS_DEVICE_STATE_READY;
  bad_dev.family_config = (uint8_t *)(uintptr_t)&g_fcfg;
  bad_dev.runtime = (uint8_t *)(uintptr_t)&g_dev_storage;

  bad_b.ops = &g_mock_ops;
  bad_b.dma_master_id = MASTER_GFX;
  bad_b.info.caps = ALL_CAPS;
  bad_b.info.supported_src_formats = ALL_SRC_FMTS;
  bad_b.info.supported_dst_formats = ALL_DST_FMTS;
  bad_b.info.max_width = 1024u;
  bad_b.info.max_height = 1024u;
  bad_b.info.surface_align_bytes = 1u;
  bad_b.info.src_align_bytes = 1u;

  TEST_CHECK(os_gfx2d_register_device(NULL, &bad_b).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_gfx2d_register_device(&bad_dev, NULL).code == OS_INVALID_ARGUMENT);

  bad_dev.family = OS_FAMILY_DISPLAY;
  TEST_CHECK(os_gfx2d_register_device(&bad_dev, &bad_b).code == OS_TYPE_MISMATCH);
  bad_dev.family = OS_FAMILY_GFX2D;

  bad_ops = g_mock_ops;
  bad_ops.start = NULL;
  bad_b.ops = &bad_ops;
  TEST_CHECK(os_gfx2d_register_device(&bad_dev, &bad_b).code == OS_INVALID_ARGUMENT);
  bad_ops.start = mock_start;
  bad_ops.abort_hw = NULL;
  TEST_CHECK(os_gfx2d_register_device(&bad_dev, &bad_b).code == OS_INVALID_ARGUMENT);
  bad_b.ops = &g_mock_ops;

  bad_fcfg.flags = 1u;
  bad_dev.family_config = (uint8_t *)(uintptr_t)&bad_fcfg;
  TEST_CHECK(os_gfx2d_register_device(&bad_dev, &bad_b).code == OS_CONFIG_CONFLICT);
  bad_dev.family_config = (uint8_t *)(uintptr_t)&g_fcfg;

  bad_b.dma_master_id = 64u;
  TEST_CHECK(os_gfx2d_register_device(&bad_dev, &bad_b).code == OS_CONFIG_CONFLICT);
  bad_b.dma_master_id = MASTER_GFX;

  bad_b.info.surface_align_bytes = 3u;
  TEST_CHECK(os_gfx2d_register_device(&bad_dev, &bad_b).code == OS_CONFIG_CONFLICT);
  bad_b.info.surface_align_bytes = 1u;

  bad_b.info.src_align_bytes = 6u;
  TEST_CHECK(os_gfx2d_register_device(&bad_dev, &bad_b).code == OS_CONFIG_CONFLICT);
  bad_b.info.src_align_bytes = 1u;

  bad_b.info.supported_dst_formats = 0u;
  TEST_CHECK(os_gfx2d_register_device(&bad_dev, &bad_b).code == OS_CONFIG_CONFLICT);
  bad_b.info.supported_dst_formats = OS_PIXEL_FMT_BIT(30);
  TEST_CHECK(os_gfx2d_register_device(&bad_dev, &bad_b).code == OS_CONFIG_CONFLICT);

  TEST_CHECK(mock_setup_ex(false, ALL_CAPS, 1u, 1u, 65535u, false) == 0);
  TEST_CHECK(g_mock.backend.info.surface_align_bytes == 1u);
  TEST_CHECK(g_mock.backend.info.batch_chunk_size == 0u);
  {
    os_gfx2d hinfo = OS_GFX2D_INVALID;
    os_gfx2d_info eff_info;
    TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &hinfo).code == OS_OK);
    TEST_CHECK(os_gfx2d_get_info(hinfo, &eff_info).code == OS_OK);
    TEST_CHECK(eff_info.surface_align_bytes == CACHE_LINE);
    TEST_CHECK(eff_info.batch_chunk_size == CONFIG_OS_GFX2D_BATCH_CHUNK);
    TEST_CHECK(os_gfx2d_close(hinfo, OS_DEADLINE_MS(100)).code == OS_OK);
    g_mock.open_calls = 0u;
    g_mock.close_calls = 0u;
  }

  /* Open alias / path invalid & unbooted platform */
  TEST_CHECK(os_gfx2d_open(NULL, &h1).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_gfx2d_open(&bad_alias, &h1).code == OS_UNAVAILABLE);
  TEST_CHECK(os_gfx2d_open_path(NULL, &h1).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_gfx2d_open_path("/dev/typed/missing", &h1).code == OS_UNAVAILABLE);

  /* Type mismatch & unavailable device */
  bad_dev = g_dev_desc;
  bad_dev.family = OS_FAMILY_DISPLAY;
  TEST_CHECK(os_gfx2d_open_device(&bad_dev, &h1).code == OS_TYPE_MISMATCH);
  bad_dev.family = OS_FAMILY_GFX2D;
  bad_dev.state = OS_DEVICE_STATE_FAILED;
  TEST_CHECK(os_gfx2d_open_device(&bad_dev, &h1).code == OS_UNAVAILABLE);

  /* session_open failure rolls back cleanly */
  g_mock.session_open_fail = true;
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &h1).code == OS_IO_ERROR);
  TEST_CHECK(h1.v == 0u && g_mock.open_calls == 1u);
  g_mock.session_open_fail = false;

  /* Refcounted 0->1 (re-runs session_open after rollback) and 1->2 open */
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &h1).code == OS_OK);
  TEST_CHECK(g_mock.open_calls == 2u);
  {
    os_gfx2d_state st_open;
    TEST_CHECK(os_gfx2d_get_state(h1, &st_open).code == OS_OK &&
               st_open.open_sessions == 1u);
  }
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &h2).code == OS_OK);
  TEST_CHECK(g_mock.open_calls == 2u);
  TEST_CHECK(h1.v != h2.v);

  /* Re-register rejected while open */
  TEST_CHECK(os_gfx2d_register_device(&g_dev_desc, &g_mock.backend).code == OS_BUSY);

  /* Empty batch (count == 0) succeeds and sets *out_completed = 0 */
  TEST_CHECK(os_gfx2d_submit_batch(h1, NULL, 0u, &done, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(done == 0u);
  TEST_CHECK(os_gfx2d_submit_batch(h1, NULL, 1u, &done, OS_DEADLINE_MS(50)).code == OS_INVALID_ARGUMENT);

  /* ISR-safety contract: get_info, get_state, abort succeed; open/close/submit/alloc reject */
  g_host_in_isr = true;
  TEST_CHECK(os_gfx2d_get_info(h1, &info).code == OS_OK);
  TEST_CHECK(info.clock_hz == 240000000u &&
             info.surface_align_bytes == CACHE_LINE &&
             info.src_align_bytes == 1u &&
             info.batch_chunk_size == CONFIG_OS_GFX2D_BATCH_CHUNK &&
             info.max_line_offset_bytes == 65535u &&
             info.supported_src_formats == ALL_SRC_FMTS &&
             info.supported_dst_formats == ALL_DST_FMTS);
  TEST_CHECK(os_gfx2d_get_state(h1, &st).code == OS_OK);
  TEST_CHECK(st.open_sessions == 2u && !st.busy && !st.faulted);
  TEST_CHECK(os_gfx2d_abort(h1).code == OS_OK);
  {
    os_gfx2d h_isr = OS_GFX2D_INVALID;
    TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &h_isr).code == OS_INVALID_CONTEXT);
  }
  TEST_CHECK(os_gfx2d_close(h1, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_gfx2d_submit_batch(h1, NULL, 0u, NULL, OS_DEADLINE_IMMEDIATE).code == OS_INVALID_CONTEXT);
  {
    os_surface s;
    os_surface_spec sp = { 8u, 8u, OS_PIXEL_FMT_ARGB8888 };
    TEST_CHECK(os_gfx2d_surface_alloc(h1, &sp, OS_DMA_ALLOC_FAST, &s).code == OS_INVALID_CONTEXT);
    TEST_CHECK(os_gfx2d_surface_wrap(h1, g_wb_ext, 256u, 32u, &sp, &s).code == OS_INVALID_CONTEXT);
  }
  g_host_in_isr = false;

  /* os_gfx2d_result_detail returns NONE for foreign domains */
  r = (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_CORE, 0u, OS_GFX2D_ERR_OVERLAP_HAZARD };
  TEST_CHECK(os_gfx2d_result_detail(r) == OS_GFX2D_ERR_NONE);
  r.domain = OS_DOMAIN_GFX2D;
  TEST_CHECK(os_gfx2d_result_detail(r) == OS_GFX2D_ERR_OVERLAP_HAZARD);

  /* Close 2->1 (no session_close), then 1->0 (calls session_close) */
  TEST_CHECK(os_gfx2d_close(h1, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(g_mock.close_calls == 0u);
  TEST_CHECK(os_gfx2d_get_state(h1, &st).code == OS_NOT_FOUND);
  TEST_CHECK(os_gfx2d_close(h2, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(g_mock.close_calls == 1u);

  /* family_reset when NOT open must NOT call abort_hw or session_close */
  TEST_CHECK(g_mock.abort_calls == 0u);
  mock_teardown();
  TEST_CHECK(g_mock.abort_calls == 0u && g_mock.close_calls == 1u);
  TEST_CHECK(g_mock.backend.owner == NULL);

  /* family_reset when OPEN MUST call abort_hw and session_close and free sessions */
  TEST_CHECK(mock_setup_ex(false, ALL_CAPS, 1u, 1u, 65535u, false) == 0);
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &h1).code == OS_OK);
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &h2).code == OS_OK);
  mock_teardown();
  TEST_CHECK(g_mock.abort_calls == 1u && g_mock.close_calls == 1u);
  TEST_CHECK(g_mock.backend.owner == NULL);

  return 0;
}

/* =========================================================================
 * 2. All 6 Ops & 6 Static-Inline Helpers (Sync OS_OK, Async OS_PENDING, Mixed)
 * =========================================================================
 */

static int run_six_ops_suite(bool async_mode, bool mixed_mode)
{
  os_gfx2d gfx = OS_GFX2D_INVALID;
  os_surface dst, src_abgr, mask_a8, dst_xrgb;
  os_surface_spec sp_argb = { 8u, 4u, OS_PIXEL_FMT_ARGB8888 };
  os_surface_spec sp_abgr = { 8u, 4u, OS_PIXEL_FMT_ABGR8888 };
  os_surface_spec sp_a8 = { 8u, 4u, OS_PIXEL_FMT_A8 };
  os_surface_spec sp_xrgb = { 8u, 4u, OS_PIXEL_FMT_XRGB8888 };
  uint8_t *px = NULL;
  const uint8_t *ro = NULL;
  os_gfx2d_state st;

  TEST_CHECK(mock_setup_ex(false, ALL_CAPS, 1u, 1u, 65535u, async_mode || mixed_mode) == 0);
  g_mock.async_mode = async_mode;
  g_mock.mixed_mode = mixed_mode;
  g_mock.auto_complete_async = true;
  g_mock.raster_enabled = true;

  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &gfx).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_alloc(gfx, &sp_argb, OS_DMA_ALLOC_FAST, &dst).code == OS_OK);
  TEST_CHECK((dst.flags & OS_SURFACE_DEVICE_MANAGED) == 0u);
  TEST_CHECK(os_gfx2d_surface_alloc(gfx, &sp_abgr, OS_DMA_ALLOC_FAST, &src_abgr).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_alloc(gfx, &sp_a8, OS_DMA_ALLOC_FAST, &mask_a8).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_alloc(gfx, &sp_xrgb, OS_DMA_ALLOC_FAST, &dst_xrgb).code == OS_OK);

  /* Populate ABGR8888 source with semi-transparent red (R=200, G=40, B=20, A=128) */
  TEST_CHECK(os_surface_map_cpu(&src_abgr, OS_SURFACE_MAP_WRITE_DISCARD, &px).code == OS_OK);
  for (uint32_t y = 0u; y < 4u; y++)
    {
      uint8_t *row = px + y * src_abgr.stride_bytes;
      for (uint32_t x = 0u; x < 8u; x++)
        {
          row[x * 4u + 0u] = 200u; /* R */
          row[x * 4u + 1u] = 40u;  /* G */
          row[x * 4u + 2u] = 20u;  /* B */
          row[x * 4u + 3u] = 128u; /* A */
        }
    }
  TEST_CHECK(os_surface_unmap_cpu(&src_abgr).code == OS_OK);

  /* Populate A8 glyph mask with coverage = 128 */
  TEST_CHECK(os_surface_map_cpu(&mask_a8, OS_SURFACE_MAP_WRITE_DISCARD, &px).code == OS_OK);
  memset(px, 128, mask_a8.size_bytes);
  TEST_CHECK(os_surface_unmap_cpu(&mask_a8).code == OS_OK);

  /* 1) os_gfx2d_fill */
  TEST_CHECK(os_gfx2d_fill(gfx, &dst, (os_rect){ 0, 0, 8, 4 }, 0xFF004080u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_mock.last_op.op == OS_GFX2D_OP_FILL);
  TEST_CHECK(g_mock.last_op.dst_addr == (uintptr_t)dst._addr.rw + DMA_OFFSET);

  /* 2a) os_gfx2d_fill_blend (alpha < 0xFF) */
  TEST_CHECK(os_gfx2d_fill_blend(gfx, &dst, (os_rect){ 0, 0, 4, 2 }, 0x80FF0000u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_mock.last_op.op == OS_GFX2D_OP_FILL_BLEND);
  TEST_CHECK(g_mock.last_op.bg_addr == (uintptr_t)dst._addr.rw + DMA_OFFSET);

  /* 2b) os_gfx2d_fill_blend opaque alpha == 0xFF fast-paths cleanly to OP_FILL */
  TEST_CHECK(os_gfx2d_fill_blend(gfx, &dst, (os_rect){ 4, 0, 4, 2 }, 0xFF112233u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_mock.last_op.op == OS_GFX2D_OP_FILL && g_mock.last_op.bg_addr == 0u);

  /* 3) os_gfx2d_blit (ABGR8888 -> XRGB8888 PFC normalizes X=0xFF) */
  TEST_CHECK(os_gfx2d_blit(gfx, &dst_xrgb, 0u, 0u, &src_abgr, (os_rect){ 0, 0, 8, 4 }, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_mock.last_op.op == OS_GFX2D_OP_BLIT);
  TEST_CHECK(os_surface_map_cpu_ro(&dst_xrgb, &ro).code == OS_OK);
  TEST_CHECK(ro[0] == 20u && ro[1] == 40u && ro[2] == 200u && ro[3] == 0xFFu);
  TEST_CHECK(os_surface_unmap_cpu(&dst_xrgb).code == OS_OK);

  /* 4) os_gfx2d_blend (opacity 0xFF -> PASSTHROUGH, opacity 0x80 -> MULTIPLY) */
  TEST_CHECK(os_gfx2d_blend(gfx, &dst, 0u, 2u, &src_abgr, (os_rect){ 0, 0, 4, 2 }, 0xFFu, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_mock.last_op.op == OS_GFX2D_OP_BLEND &&
             g_mock.last_op.fg_alpha_mode == OS_GFX2D_ALPHA_PASSTHROUGH);
  TEST_CHECK(os_gfx2d_blend(gfx, &dst, 4u, 2u, &src_abgr, (os_rect){ 0, 0, 4, 2 }, 0x80u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_mock.last_op.op == OS_GFX2D_OP_BLEND &&
             g_mock.last_op.fg_alpha_mode == OS_GFX2D_ALPHA_MULTIPLY &&
             g_mock.last_op.fg_alpha == 0x80u);

  /* 5) os_gfx2d_blend_bg (A_out == 0 -> (0,0) and non-zero opaque bg) */
  {
    os_gfx2d_cmd c;
    c.op = OS_GFX2D_OP_BLEND_BG;
    c.dst = &dst;
    c.rect = (os_rect){ 0, 0, 2, 1 };
    c.u.blend_bg.fg = &src_abgr;
    c.u.blend_bg.bg_color_argb8888 = 0x00123456u;
    c.u.blend_bg.fg_x = 0u;
    c.u.blend_bg.fg_y = 0u;
    c.u.blend_bg.fg_alpha_mode = OS_GFX2D_ALPHA_REPLACE;
    c.u.blend_bg.fg_alpha = 0u;
    TEST_CHECK(os_gfx2d_submit(gfx, &c, OS_DEADLINE_MS(500)).code == OS_OK);
    TEST_CHECK(os_surface_map_cpu_ro(&dst, &ro).code == OS_OK);
    TEST_CHECK(ro[0] == 0u && ro[1] == 0u && ro[2] == 0u && ro[3] == 0u);
    TEST_CHECK(os_surface_unmap_cpu(&dst).code == OS_OK);
  }
  TEST_CHECK(os_gfx2d_blend_bg(gfx, &dst, 0u, 0u, &src_abgr, (os_rect){ 0, 0, 4, 2 }, 0xFF0000FFu, 0xFFu, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_mock.last_op.op == OS_GFX2D_OP_BLEND_BG);

  /* 6) os_gfx2d_draw_mask (A8 mask tinted with white @ 0xFF over dst) */
  TEST_CHECK(os_gfx2d_fill(gfx, &dst, (os_rect){ 0, 0, 8, 4 }, 0xFF000000u, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_gfx2d_draw_mask(gfx, &dst, 1u, 1u, &mask_a8, (os_rect){ 0, 0, 4, 2 }, 0xFFFFFFFFu, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(g_mock.last_op.op == OS_GFX2D_OP_MASK_BLEND);
  TEST_CHECK(os_surface_map_cpu_ro(&dst, &ro).code == OS_OK);
  {
    const uint8_t *p = ro + dst.stride_bytes + 4u; /* (1, 1) */
    TEST_CHECK(p[0] >= 127u && p[0] <= 129u &&
               p[1] >= 127u && p[1] <= 129u &&
               p[2] >= 127u && p[2] <= 129u &&
               p[3] == 0xFFu);
  }
  TEST_CHECK(os_surface_unmap_cpu(&dst).code == OS_OK);

  TEST_CHECK(os_gfx2d_get_state(gfx, &st).code == OS_OK);
  TEST_CHECK(st.op_count == 10u && st.batch_count == 10u && st.error_count == 0u);

  /* Single-chunk (16) and multi-chunk (40 > 16) batches */
  {
    os_gfx2d_cmd cmds[40];
    uint32_t done = 0u;
    for (uint32_t i = 0u; i < 40u; i++)
      {
        cmds[i].op = OS_GFX2D_OP_FILL;
        cmds[i].dst = &dst;
        cmds[i].rect = (os_rect){ 0, 0, 4, 2 };
        cmds[i].u.fill.color_argb8888 = 0xFF000000u | i;
      }

    g_mock.start_calls = 0u;
    TEST_CHECK(os_gfx2d_submit_batch(gfx, cmds, 16u, &done, OS_DEADLINE_MS(1000)).code == OS_OK);
    TEST_CHECK(done == 16u && g_mock.start_calls == 16u);

    g_mock.start_calls = 0u;
    TEST_CHECK(os_gfx2d_submit_batch(gfx, cmds, 40u, &done, OS_DEADLINE_MS(1000)).code == OS_OK);
    TEST_CHECK(done == 40u && g_mock.start_calls == 40u);
  }

  TEST_CHECK(os_surface_free(&dst).code == OS_OK);
  TEST_CHECK(os_surface_free(&src_abgr).code == OS_OK);
  TEST_CHECK(os_surface_free(&mask_a8).code == OS_OK);
  TEST_CHECK(os_surface_free(&dst_xrgb).code == OS_OK);
  TEST_CHECK(os_gfx2d_close(gfx, OS_DEADLINE_MS(500)).code == OS_OK);
  mock_teardown();
  return 0;
}

static void hook_map_surf_on_op16(mock_gfx2d_t *m, uint32_t call_idx)
{
  if (call_idx == 16u && m->hook_surf != NULL)
    {
      m->hook_surf->_map_state = OS_SURFACE_MAP_STATE_RW;
      m->hook_surf->_hw_dirty_y0 = 0u;
      m->hook_surf->_hw_dirty_y1 = 0u;
      m->hook_surf->_cpu_dirty_y0 = 0u;
      m->hook_surf->_cpu_dirty_y1 = m->hook_surf->height;
    }
}

static int test_multichunk_toctou_revalidation(void)
{
  os_gfx2d gfx = OS_GFX2D_INVALID;
  os_surface dst0, dst1;
  os_surface_spec sp = { 8u, 4u, OS_PIXEL_FMT_ARGB8888 };
  os_gfx2d_cmd cmds[24];
  uint32_t done = 0u;
  os_result r;

  TEST_CHECK(mock_setup_ex(false, ALL_CAPS, 1u, 1u, 65535u, false) == 0);
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &gfx).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_alloc(gfx, &sp, OS_DMA_ALLOC_FAST, &dst0).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_alloc(gfx, &sp, OS_DMA_ALLOC_FAST, &dst1).code == OS_OK);

  for (uint32_t i = 0u; i < 24u; i++)
    {
      cmds[i].op = OS_GFX2D_OP_FILL;
      cmds[i].dst = (i < 16u) ? &dst0 : &dst1;
      cmds[i].rect = (os_rect){ 0, 0, 4, 2 };
      cmds[i].u.fill.color_argb8888 = 0xFF112233u;
    }

  /* Mutate dst1._map_state on final op of chunk 0 -> chunk 1 revalidation catches it */
  g_mock.hook_surf = &dst1;
  g_mock.on_start_hook = hook_map_surf_on_op16;
  r = os_gfx2d_submit_batch(gfx, cmds, 24u, &done, OS_DEADLINE_MS(500));
  TEST_CHECK(r.code == OS_BUSY &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_SURFACE_MAPPED &&
             done == 16u);

  dst1._map_state = OS_SURFACE_MAP_STATE_NONE;
  TEST_CHECK(os_surface_free(&dst0).code == OS_OK);
  TEST_CHECK(os_surface_free(&dst1).code == OS_OK);
  TEST_CHECK(os_gfx2d_close(gfx, OS_DEADLINE_MS(500)).code == OS_OK);
  mock_teardown();
  return 0;
}

/* =========================================================================
 * 3. Validation, Caps, A8 Atlas, DTCM Unreachable, Mapped, Two-Pass Sync
 * =========================================================================
 */

static int test_validation_caps_and_cache_sync(void)
{
  os_gfx2d gfx = OS_GFX2D_INVALID;
  os_surface dst, src, a8_surf, flash_surf, dtcm_surf;
  os_surface_spec sp_argb = { 8u, 4u, OS_PIXEL_FMT_ARGB8888 };
  os_surface_spec sp_rgb565 = { 8u, 4u, OS_PIXEL_FMT_RGB565 };
  os_surface_spec sp_rgb888 = { 10u, 2u, OS_PIXEL_FMT_RGB888 };
  os_surface_spec sp_a8 = { 8u, 4u, OS_PIXEL_FMT_A8 };
  os_gfx2d_cmd cmd;
  os_gfx2d_info info;
  uint8_t *px = NULL;
  const uint8_t *ro = NULL;
  os_result r;

  TEST_CHECK(mock_setup_ex(false, ALL_CAPS, 1u, 1u, 64u, false) == 0);
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &gfx).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_alloc(gfx, &sp_argb, OS_DMA_ALLOC_FAST, &dst).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_alloc(gfx, &sp_rgb565, OS_DMA_ALLOC_FAST, &src).code == OS_OK);
  /* Dynamic RAM A8 atlas allowed for alloc/wrap */
  TEST_CHECK(os_gfx2d_surface_alloc(gfx, &sp_a8, OS_DMA_ALLOC_FAST, &a8_surf).code == OS_OK);
  TEST_CHECK(os_surface_wrap_ro(g_flash_ro, 1024u, 32u, &sp_argb, &flash_surf).code == OS_OK);
  TEST_CHECK(os_surface_wrap_ro(g_dtcm_unreach, 1024u, 32u, &sp_argb, &dtcm_surf).code == OS_OK);

  /* Invalid op 0 and 7 */
  memset(&cmd, 0, sizeof(cmd));
  cmd.dst = &dst;
  cmd.rect = (os_rect){ 0, 0, 4, 2 };
  r = os_gfx2d_submit(gfx, &cmd, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_INVALID_OP);
  cmd.op = (os_gfx2d_op)7u;
  r = os_gfx2d_submit(gfx, &cmd, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_INVALID_OP);

  /* A8 rejected as dst (OS_UNSUPPORTED) and as color src (OS_INVALID_ARGUMENT) */
  r = os_gfx2d_fill(gfx, &a8_surf, (os_rect){ 0, 0, 4, 2 }, 0xFFFFFFFFu, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_UNSUPPORTED &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_FORMAT_MISMATCH);
  r = os_gfx2d_blit(gfx, &dst, 0u, 0u, &a8_surf, (os_rect){ 0, 0, 4, 2 }, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_FORMAT_MISMATCH);
  /* Non-A8 rejected as mask */
  r = os_gfx2d_draw_mask(gfx, &dst, 0u, 0u, &src, (os_rect){ 0, 0, 4, 2 }, 0xFFFFFFFFu, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_FORMAT_MISMATCH);

  /* Flash RO rejected as dst, allowed as src with 0 CLEANs */
  r = os_gfx2d_fill(gfx, &flash_surf, (os_rect){ 0, 0, 4, 2 }, 0xFFFFFFFFu, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_PERMISSION_DENIED &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_SURFACE_READONLY);
  clog_reset();
  TEST_CHECK(os_gfx2d_blit(gfx, &dst, 0u, 0u, &flash_surf, (os_rect){ 0, 0, 4, 2 }, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(g_clog.clean_calls == 0u);

  /* CPU-only RAM (DTCM) rejected with OS_DMA_UNREACHABLE */
  r = os_gfx2d_blit(gfx, &dst, 0u, 0u, &dtcm_surf, (os_rect){ 0, 0, 4, 2 }, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_DMA_UNREACHABLE);
  TEST_CHECK(os_gfx2d_surface_wrap(gfx, g_dtcm_unreach, 1024u, 32u, &sp_argb, &dtcm_surf).code == OS_DMA_UNREACHABLE);

  /* CPU RW-mapped rejected on both dst and src; RO-mapped allowed on src, rejected on dst */
  TEST_CHECK(os_surface_map_cpu(&dst, OS_SURFACE_MAP_READ_WRITE, &px).code == OS_OK);
  r = os_gfx2d_fill(gfx, &dst, (os_rect){ 0, 0, 4, 2 }, 0xFF000000u, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_BUSY && os_gfx2d_result_detail(r) == OS_GFX2D_ERR_SURFACE_MAPPED);
  TEST_CHECK(os_surface_unmap_cpu(&dst).code == OS_OK);

  TEST_CHECK(os_surface_map_cpu(&src, OS_SURFACE_MAP_READ_WRITE, &px).code == OS_OK);
  r = os_gfx2d_blit(gfx, &dst, 0u, 0u, &src, (os_rect){ 0, 0, 4, 2 }, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_BUSY && os_gfx2d_result_detail(r) == OS_GFX2D_ERR_SURFACE_MAPPED);
  TEST_CHECK(os_surface_unmap_cpu(&src).code == OS_OK);

  /* RO map preserves C and allows src read (auto-CLEAN), rejects dst write */
  TEST_CHECK(os_surface_map_cpu_ro(&src, &ro).code == OS_OK);
  clog_reset();
  TEST_CHECK(os_gfx2d_blit(gfx, &dst, 0u, 0u, &src, (os_rect){ 0, 0, 4, 2 }, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(g_clog.clean_calls == 1u);
  r = os_gfx2d_fill(gfx, &src, (os_rect){ 0, 0, 4, 2 }, 0xFF000000u, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_BUSY && os_gfx2d_result_detail(r) == OS_GFX2D_ERR_SURFACE_MAPPED);
  TEST_CHECK(os_surface_unmap_cpu(&src).code == OS_OK);

  /* Two-pass Phase 2 cache sync order: Pass A dst CLEAN_INVALIDATE BEFORE Pass B src CLEAN */
  TEST_CHECK(os_surface_map_cpu(&dst, OS_SURFACE_MAP_WRITE_DISCARD, &px).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&dst).code == OS_OK);
  TEST_CHECK(os_surface_map_cpu(&src, OS_SURFACE_MAP_WRITE_DISCARD, &px).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&src).code == OS_OK);
  clog_reset();
  TEST_CHECK(os_gfx2d_blit(gfx, &dst, 0u, 0u, &src, (os_rect){ 0, 0, 4, 2 }, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(g_clog.seq_count == 2u &&
             g_clog.seq[0] == CACHE_EV_CI &&
             g_clog.seq[1] == CACHE_EV_CLEAN);

  /* Out-of-bounds rect & invalid alpha_mode */
  r = os_gfx2d_fill(gfx, &dst, (os_rect){ 6, 0, 4, 2 }, 0xFF000000u, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_INVALID_GEOMETRY);
  cmd.op = OS_GFX2D_OP_BLIT;
  cmd.dst = &dst;
  cmd.rect = (os_rect){ 0, 0, 4, 2 };
  cmd.u.blit.src = &src;
  cmd.u.blit.src_x = 0u;
  cmd.u.blit.src_y = 0u;
  cmd.u.blit.alpha_mode = (os_gfx2d_alpha_mode)3u;
  cmd.u.blit.alpha = 0x80u;
  r = os_gfx2d_submit(gfx, &cmd, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_CONFIG_ERROR);

  /* max_line_offset_bytes (64) exceeded */
  {
    os_surface wide;
    TEST_CHECK(os_gfx2d_surface_wrap(gfx, g_wb_ext, 1024u, 128u, &sp_argb, &wide).code == OS_OK);
    /* width=1, bpp=4 -> offset=124 > 64 */
    r = os_gfx2d_fill(gfx, &wide, (os_rect){ 0, 0, 1, 1 }, 0xFF000000u, OS_DEADLINE_MS(50));
    TEST_CHECK(r.code == OS_INVALID_ARGUMENT &&
               os_gfx2d_result_detail(r) == OS_GFX2D_ERR_STRIDE_OVERFLOW);
  }

  /* Runtime cache_line increase 32 -> 64 updates get_info & rejects 32-B stride dst */
  TEST_CHECK(os_dma_update_window_policy((uintptr_t)g_wb_heap, sizeof(g_wb_heap),
                                         OS_MEMORY_ACCESS_RW,
                                         OS_CACHE_POLICY_WRITE_BACK, 64u).code == OS_OK);
  TEST_CHECK(os_gfx2d_get_info(gfx, &info).code == OS_OK);
  TEST_CHECK(info.surface_align_bytes == 64u);
  r = os_gfx2d_fill(gfx, &dst, (os_rect){ 0, 0, 4, 2 }, 0xFF000000u, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_ALIGNMENT_ERROR);

  TEST_CHECK(os_surface_free(&dst).code == OS_OK);
  TEST_CHECK(os_surface_free(&src).code == OS_OK);
  TEST_CHECK(os_surface_free(&a8_surf).code == OS_OK);
  TEST_CHECK(os_gfx2d_close(gfx, OS_DEADLINE_MS(50)).code == OS_OK);
  mock_teardown();

  /* Missing capability bits rejected cleanly (including !CAP_BYTE_STRIDE) */
  TEST_CHECK(mock_setup_ex(false, OS_GFX2D_CAP_FILL | OS_GFX2D_CAP_BLIT, 1u, 1u, 65535u, false) == 0);
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &gfx).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_alloc(gfx, &sp_rgb888, OS_DMA_ALLOC_FAST, &dst).code == OS_OK);
  /* stride = 32 (not divisible by bpp = 3) -> rejected when !CAP_BYTE_STRIDE */
  r = os_gfx2d_fill(gfx, &dst, (os_rect){ 0, 0, 4, 2 }, 0xFF000000u, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_UNSUPPORTED &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_STRIDE_OVERFLOW);
  TEST_CHECK(os_surface_free(&dst).code == OS_OK);

  TEST_CHECK(os_gfx2d_surface_alloc(gfx, &sp_argb, OS_DMA_ALLOC_FAST, &dst).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_alloc(gfx, &sp_rgb565, OS_DMA_ALLOC_FAST, &src).code == OS_OK);
  TEST_CHECK(os_gfx2d_blit(gfx, &dst, 0u, 0u, &src, (os_rect){ 0, 0, 4, 2 }, OS_DEADLINE_MS(50)).code == OS_UNSUPPORTED);
  TEST_CHECK(os_gfx2d_fill_blend(gfx, &dst, (os_rect){ 0, 0, 4, 2 }, 0x80FFFFFFu, OS_DEADLINE_MS(50)).code == OS_UNSUPPORTED);
  TEST_CHECK(os_gfx2d_blend(gfx, &dst, 0u, 0u, &dst, (os_rect){ 0, 0, 4, 2 }, 0xFFu, OS_DEADLINE_MS(50)).code == OS_UNSUPPORTED);
  TEST_CHECK(os_gfx2d_blend_bg(gfx, &dst, 0u, 0u, &dst, (os_rect){ 0, 0, 4, 2 }, 0xFF000000u, 0xFFu, OS_DEADLINE_MS(50)).code == OS_UNSUPPORTED);
  cmd.op = OS_GFX2D_OP_BLIT;
  cmd.dst = &dst;
  cmd.rect = (os_rect){ 0, 0, 4, 2 };
  cmd.u.blit.src = &dst;
  cmd.u.blit.src_x = 0u;
  cmd.u.blit.src_y = 0u;
  cmd.u.blit.alpha_mode = OS_GFX2D_ALPHA_REPLACE;
  cmd.u.blit.alpha = 0x80u;
  TEST_CHECK(os_gfx2d_submit(gfx, &cmd, OS_DEADLINE_MS(50)).code == OS_UNSUPPORTED);

  TEST_CHECK(os_surface_free(&dst).code == OS_OK);
  TEST_CHECK(os_surface_free(&src).code == OS_OK);
  TEST_CHECK(os_gfx2d_close(gfx, OS_DEADLINE_MS(50)).code == OS_OK);
  mock_teardown();
  return 0;
}

/* =========================================================================
 * 4. A2-R2-P2-1 (Cacheless dst natural align) & R2-P2-2 (Multi-row src align)
 * =========================================================================
 */

static int test_alignment_gates(void)
{
  os_gfx2d gfx = OS_GFX2D_INVALID;
  os_surface dst, src;
  os_surface_spec sp_565 = { 4u, 2u, OS_PIXEL_FMT_RGB565 };
  os_surface_spec sp_8888 = { 4u, 2u, OS_PIXEL_FMT_ARGB8888 };
  os_surface_spec sp_888 = { 4u, 2u, OS_PIXEL_FMT_RGB888 };
  os_surface_spec sp_a8 = { 8u, 4u, OS_PIXEL_FMT_A8 };

  /* Cacheless topology (cache_line == 0, hw_surface_align == 1) -> A2-R2-P2-1 */
  TEST_CHECK(mock_setup_ex(true, ALL_CAPS, 1u, 1u, 65535u, false) == 0);
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &gfx).code == OS_OK);

  /* Hand-crafted unaligned RGB565 dst (nat_align = 2): odd addr / odd stride -> reject */
  memset(&dst, 0, sizeof(dst));
  dst._addr.rw = g_wb_ext + 1u;
  dst.width = 4u;
  dst.height = 2u;
  dst.stride_bytes = 8u;
  dst.size_bytes = 16u;
  dst.format = OS_PIXEL_FMT_RGB565;
  dst.flags = OS_SURFACE_EXTERNAL;
  TEST_CHECK(os_gfx2d_fill(gfx, &dst, (os_rect){ 0, 0, 4, 2 }, 0xFFFFFFFFu, OS_DEADLINE_MS(50)).code == OS_ALIGNMENT_ERROR);

  dst._addr.rw = g_wb_ext + 2u;
  dst.stride_bytes = 9u;
  dst.size_bytes = 18u;
  TEST_CHECK(os_gfx2d_fill(gfx, &dst, (os_rect){ 0, 0, 4, 2 }, 0xFFFFFFFFu, OS_DEADLINE_MS(50)).code == OS_ALIGNMENT_ERROR);

  dst.stride_bytes = 8u;
  dst.size_bytes = 16u;
  TEST_CHECK(os_gfx2d_fill(gfx, &dst, (os_rect){ 0, 0, 4, 2 }, 0xFFFFFFFFu, OS_DEADLINE_MS(50)).code == OS_OK);

  /* ARGB8888 dst (nat_align = 4): 2-B aligned addr / stride -> reject; 4-B passes */
  TEST_CHECK(os_gfx2d_surface_wrap(gfx, g_wb_ext + 2u, 64u, 16u, &sp_8888, &dst).code == OS_ALIGNMENT_ERROR);
  dst._addr.rw = g_wb_ext + 2u;
  dst.width = 4u;
  dst.height = 2u;
  dst.stride_bytes = 16u;
  dst.size_bytes = 32u;
  dst.format = OS_PIXEL_FMT_ARGB8888;
  dst.flags = OS_SURFACE_EXTERNAL;
  TEST_CHECK(os_gfx2d_fill(gfx, &dst, (os_rect){ 0, 0, 4, 2 }, 0xFFFFFFFFu, OS_DEADLINE_MS(50)).code == OS_ALIGNMENT_ERROR);

  dst._addr.rw = g_wb_ext + 4u;
  dst.stride_bytes = 18u;
  dst.size_bytes = 36u;
  TEST_CHECK(os_gfx2d_fill(gfx, &dst, (os_rect){ 0, 0, 4, 2 }, 0xFFFFFFFFu, OS_DEADLINE_MS(50)).code == OS_ALIGNMENT_ERROR);

  dst.stride_bytes = 16u;
  dst.size_bytes = 32u;
  TEST_CHECK(os_gfx2d_fill(gfx, &dst, (os_rect){ 0, 0, 4, 2 }, 0xFFFFFFFFu, OS_DEADLINE_MS(50)).code == OS_OK);

  /* RGB888 dst (nat_align = 1): 1-B aligned passes on cacheless target */
  TEST_CHECK(os_gfx2d_surface_wrap(gfx, g_wb_ext + 1u, 64u, 13u, &sp_888, &dst).code == OS_OK);
  TEST_CHECK(os_gfx2d_fill(gfx, &dst, (os_rect){ 0, 0, 4, 2 }, 0xFFFFFFFFu, OS_DEADLINE_MS(50)).code == OS_OK);

  /* Source natural alignment (16-bpp & 32-bpp) with src_align_bytes == 1 */
  TEST_CHECK(os_gfx2d_surface_wrap(gfx, g_wb_ext, 64u, 16u, &sp_8888, &dst).code == OS_OK);
  TEST_CHECK(os_surface_wrap_ro(g_flash_ro + 1u, 64u, 8u, &sp_565, &src).code == OS_OK);
  TEST_CHECK(os_gfx2d_blit(gfx, &dst, 0u, 0u, &src, (os_rect){ 0, 0, 4, 1 }, OS_DEADLINE_MS(50)).code == OS_ALIGNMENT_ERROR);
  TEST_CHECK(os_surface_wrap_ro(g_flash_ro + 2u, 64u, 9u, &sp_565, &src).code == OS_OK);
  TEST_CHECK(os_gfx2d_blit(gfx, &dst, 0u, 0u, &src, (os_rect){ 0, 0, 4, 2 }, OS_DEADLINE_MS(50)).code == OS_ALIGNMENT_ERROR);
  TEST_CHECK(os_surface_wrap_ro(g_flash_ro + 2u, 64u, 16u, &sp_8888, &src).code == OS_OK);
  TEST_CHECK(os_gfx2d_blit(gfx, &dst, 0u, 0u, &src, (os_rect){ 0, 0, 4, 1 }, OS_DEADLINE_MS(50)).code == OS_ALIGNMENT_ERROR);

  TEST_CHECK(os_gfx2d_close(gfx, OS_DEADLINE_MS(50)).code == OS_OK);
  mock_teardown();

  /* R2-P2-2: src_align_bytes == 4 enforces addr % 4 == 0 AND (h == 1 || stride % 4 == 0) */
  TEST_CHECK(mock_setup_ex(false, ALL_CAPS, 1u, 4u, 65535u, false) == 0);
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &gfx).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_alloc(gfx, &sp_8888, OS_DMA_ALLOC_FAST, &dst).code == OS_OK);

  /* Unaligned start addr (offset 2) fails even when height == 1 */
  TEST_CHECK(os_surface_wrap_ro(g_flash_ro + 2u, 128u, 12u, &sp_a8, &src).code == OS_OK);
  TEST_CHECK(os_gfx2d_draw_mask(gfx, &dst, 0u, 0u, &src, (os_rect){ 0, 0, 4, 1 }, 0xFFFFFFFFu, OS_DEADLINE_MS(50)).code == OS_ALIGNMENT_ERROR);

  /* Aligned start addr, non-4B stride (10): height == 1 PASSES, height == 2 FAILS */
  TEST_CHECK(os_surface_wrap_ro(g_flash_ro, 128u, 10u, &sp_a8, &src).code == OS_OK);
  TEST_CHECK(os_gfx2d_draw_mask(gfx, &dst, 0u, 0u, &src, (os_rect){ 0, 0, 4, 1 }, 0xFFFFFFFFu, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(os_gfx2d_draw_mask(gfx, &dst, 0u, 0u, &src, (os_rect){ 0, 0, 4, 2 }, 0xFFFFFFFFu, OS_DEADLINE_MS(50)).code == OS_ALIGNMENT_ERROR);

  /* Sub-rect x=1 shifts addr by +1 -> fails */
  TEST_CHECK(os_gfx2d_draw_mask(gfx, &dst, 0u, 0u, &src, (os_rect){ 1, 0, 4, 1 }, 0xFFFFFFFFu, OS_DEADLINE_MS(50)).code == OS_ALIGNMENT_ERROR);

  /* Aligned start addr + 4B-aligned stride (12): height == 2 PASSES */
  TEST_CHECK(os_surface_wrap_ro(g_flash_ro, 128u, 12u, &sp_a8, &src).code == OS_OK);
  TEST_CHECK(os_gfx2d_draw_mask(gfx, &dst, 0u, 0u, &src, (os_rect){ 0, 0, 4, 2 }, 0xFFFFFFFFu, OS_DEADLINE_MS(50)).code == OS_OK);

  TEST_CHECK(os_surface_free(&dst).code == OS_OK);
  TEST_CHECK(os_gfx2d_close(gfx, OS_DEADLINE_MS(50)).code == OS_OK);
  mock_teardown();
  return 0;
}

/* =========================================================================
 * 5. Physical Alias, High-Address Closed-Interval & Overlap Hazards
 * =========================================================================
 */

static int test_overlap_and_physical_alias(void)
{
  os_gfx2d gfx = OS_GFX2D_INVALID;
  os_surface surf_a, alias_same, alias_565, alias_shifted;
  os_surface hi_a, hi_b;
  os_surface_spec sp_32 = { 16u, 8u, OS_PIXEL_FMT_ARGB8888 };
  os_surface_spec sp_16 = { 16u, 8u, OS_PIXEL_FMT_RGB565 };
  os_surface_spec sp_hi = { 8u, 2u, OS_PIXEL_FMT_ARGB8888 };
  os_result r;

  TEST_CHECK(mock_setup_ex(false, ALL_CAPS, 1u, 1u, 65535u, false) == 0);
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &gfx).code == OS_OK);

  TEST_CHECK(os_gfx2d_surface_wrap(gfx, g_wb_ext, 4096u, 64u, &sp_32, &surf_a).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_wrap(gfx, g_alias_cpu, 4096u, 64u, &sp_32, &alias_same).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_wrap(gfx, g_alias_cpu, 4096u, 64u, &sp_16, &alias_565).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_wrap(gfx, g_alias_cpu + 64u, 4096u, 64u, &sp_32, &alias_shifted).code == OS_OK);

  /* Exact in-place on physical alias (same addr, stride, bpp) -> ALLOWED */
  TEST_CHECK(os_gfx2d_blit(gfx, &surf_a, 2u, 2u, &alias_same, (os_rect){ 2, 2, 6, 4 }, OS_DEADLINE_MS(50)).code == OS_OK);

  /* Same addr & stride but cross-bpp (RGB565 -> ARGB8888) -> OVERLAP_HAZARD */
  r = os_gfx2d_blit(gfx, &surf_a, 0u, 0u, &alias_565, (os_rect){ 0, 0, 8, 4 }, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_OVERLAP_HAZARD);

  /* 2D-disjoint rects on same physical alias -> ALLOWED (horizontal & vertical) */
  TEST_CHECK(os_gfx2d_blit(gfx, &surf_a, 8u, 0u, &alias_same, (os_rect){ 0, 0, 8, 4 }, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(os_gfx2d_blit(gfx, &surf_a, 0u, 4u, &alias_same, (os_rect){ 0, 0, 8, 4 }, OS_DEADLINE_MS(50)).code == OS_OK);

  /* Offset overlapping rects on same physical alias -> OVERLAP_HAZARD */
  r = os_gfx2d_blit(gfx, &surf_a, 1u, 0u, &alias_same, (os_rect){ 0, 0, 8, 4 }, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_OVERLAP_HAZARD);
  r = os_gfx2d_blit(gfx, &surf_a, 0u, 1u, &alias_same, (os_rect){ 0, 0, 8, 4 }, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_OVERLAP_HAZARD);

  /* Shifted-base physical alias overlapping rows -> OVERLAP_HAZARD */
  r = os_gfx2d_blit(gfx, &surf_a, 0u, 0u, &alias_shifted, (os_rect){ 0, 0, 8, 4 }, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_OVERLAP_HAZARD);

  /* High physical address ending at exact UINTPTR_MAX (closed-interval no wrap!) */
  TEST_CHECK(os_gfx2d_surface_wrap(gfx, g_high_buf + sizeof(g_high_buf) - 64u,
                                   64u, 32u, &sp_hi, &hi_a).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_wrap(gfx, g_high_buf + sizeof(g_high_buf) - 128u,
                                   64u, 32u, &sp_hi, &hi_b).code == OS_OK);
  TEST_CHECK(os_gfx2d_blit(gfx, &hi_a, 0u, 0u, &hi_b, (os_rect){ 0, 0, 8, 2 }, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(os_gfx2d_blit(gfx, &hi_b, 0u, 0u, &hi_a, (os_rect){ 0, 0, 8, 2 }, OS_DEADLINE_MS(50)).code == OS_OK);

  TEST_CHECK(os_gfx2d_close(gfx, OS_DEADLINE_MS(50)).code == OS_OK);
  mock_teardown();
  return 0;
}

/* =========================================================================
 * 6. Multi-Session FIFO, Isolated abort(sess_B), R2-P3-3, ISR Chained Error
 * =========================================================================
 */

typedef struct submit_worker_arg
{
  os_gfx2d            handle;
  const os_gfx2d_cmd *cmds;
  uint32_t            count;
  os_deadline         deadline;
  uint32_t            completed;
  os_result           res;
} submit_worker_arg;

static test_thread_ret_t TEST_THREAD_CALL submit_worker_fn(void *p)
{
  submit_worker_arg *a = (submit_worker_arg *)p;
  a->res = os_gfx2d_submit_batch(a->handle, a->cmds, a->count,
                                 &a->completed, a->deadline);
  return TEST_THREAD_RET_ZERO;
}

static int test_multisession_fifo_and_abort(void)
{
  os_gfx2d sa = OS_GFX2D_INVALID;
  os_gfx2d sb = OS_GFX2D_INVALID;
  os_gfx2d sc = OS_GFX2D_INVALID;
  os_surface dst;
  os_surface_spec sp = { 8u, 4u, OS_PIXEL_FMT_ARGB8888 };
  os_gfx2d_cmd ca, cb, cc;
  submit_worker_arg wa, wb, wc;
  test_thread_t ta, tb, tc;
  os_gfx2d_state st;

  TEST_CHECK(mock_setup_ex(false, ALL_CAPS, 1u, 1u, 65535u, true) == 0);
  g_mock.async_mode = true;
  g_mock.auto_complete_async = false;

  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &sa).code == OS_OK);
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &sb).code == OS_OK);
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &sc).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_alloc(sa, &sp, OS_DMA_ALLOC_FAST, &dst).code == OS_OK);

  ca.op = OS_GFX2D_OP_FILL;
  ca.dst = &dst;
  ca.rect = (os_rect){ 0, 0, 4, 2 };
  ca.u.fill.color_argb8888 = 0xFF000001u;
  cb = ca;
  cb.u.fill.color_argb8888 = 0xFF000002u;
  cc = ca;
  cc.u.fill.color_argb8888 = 0xFF000003u;

  memset(&wa, 0, sizeof(wa));
  wa.handle = sa;
  wa.cmds = &ca;
  wa.count = 1u;
  wa.deadline = OS_DEADLINE_MS(2000);
  TEST_CHECK(test_thread_start(&ta, submit_worker_fn, &wa));
  TEST_CHECK(nxsem_wait_uninterruptible(&g_mock.started_sem) == 0);

  TEST_CHECK(os_gfx2d_get_state(sa, &st).code == OS_OK);
  TEST_CHECK(st.busy && st.open_sessions == 3u);

  /* Queue sess_B then sess_C behind sess_A */
  memset(&wb, 0, sizeof(wb));
  wb.handle = sb;
  wb.cmds = &cb;
  wb.count = 1u;
  wb.deadline = OS_DEADLINE_MS(2000);
  TEST_CHECK(test_thread_start(&tb, submit_worker_fn, &wb));
  test_sleep_ms(20u);

  memset(&wc, 0, sizeof(wc));
  wc.handle = sc;
  wc.cmds = &cc;
  wc.count = 1u;
  wc.deadline = OS_DEADLINE_MS(2000);
  TEST_CHECK(test_thread_start(&tc, submit_worker_fn, &wc));
  test_sleep_ms(20u);

  /* Abort sess_B only -> wakes sess_B with OS_CANCELLED, sess_A & sess_C unaffected */
  TEST_CHECK(os_gfx2d_abort(sb).code == OS_OK);
  TEST_CHECK(test_thread_join(tb));
  TEST_CHECK(wb.res.code == OS_CANCELLED && wb.completed == 0u);
  TEST_CHECK(g_mock.abort_calls == 0u);

  /* Complete sess_A -> hands off FIFO directly to sess_C */
  (void)nxsem_post(&g_mock.irq_kick_sem);
  TEST_CHECK(test_thread_join(ta));
  TEST_CHECK(wa.res.code == OS_OK && wa.completed == 1u);

  TEST_CHECK(nxsem_wait_uninterruptible(&g_mock.started_sem) == 0);
  TEST_CHECK(g_mock.last_op.color_argb8888 == 0xFF000003u);
  (void)nxsem_post(&g_mock.irq_kick_sem);
  TEST_CHECK(test_thread_join(tc));
  TEST_CHECK(wc.res.code == OS_OK && wc.completed == 1u);

  /* Duplicate abort on active sess_A (rising-edge-only post) */
  memset(&wa, 0, sizeof(wa));
  wa.handle = sa;
  wa.cmds = &ca;
  wa.count = 1u;
  wa.deadline = OS_DEADLINE_MS(2000);
  TEST_CHECK(test_thread_start(&ta, submit_worker_fn, &wa));
  TEST_CHECK(nxsem_wait_uninterruptible(&g_mock.started_sem) == 0);
  TEST_CHECK(os_gfx2d_abort(sa).code == OS_OK);
  TEST_CHECK(os_gfx2d_abort(sa).code == OS_OK);
  TEST_CHECK(test_thread_join(ta));
  TEST_CHECK(wa.res.code == OS_CANCELLED && wa.completed == 0u);
  TEST_CHECK(g_mock.abort_calls == 1u);

  /* R2-P3-3 (a): abort arriving during Phase 2 cache sync (outside priv->lock)
   * is caught inside execute_chunk() before batch_active=true / start()!
   */
  {
    uint8_t *px = NULL;
    uint32_t done = 0u;
    os_result r;

    TEST_CHECK(os_surface_map_cpu(&dst, OS_SURFACE_MAP_WRITE_DISCARD, &px).code == OS_OK);
    TEST_CHECK(os_surface_unmap_cpu(&dst).code == OS_OK);
    clog_reset();
    g_clog.abort_on_ci = true;
    g_clog.abort_handle = sa;
    g_mock.async_mode = false;
    g_mock.start_calls = 0u;
    r = os_gfx2d_submit_batch(sa, &ca, 1u, &done, OS_DEADLINE_MS(500));
    TEST_CHECK(r.code == OS_CANCELLED && done == 0u && g_mock.start_calls == 0u);
  }

  /* R2-P3-3 (b): abort arriving on op #16 (last op of chunk 0) while op #16
   * completes inside abort_hw() prevents chunk 1 from calling start()!
   */
  {
    os_gfx2d_cmd cmds[24];
    submit_worker_arg wm;
    test_thread_t tm;

    for (uint32_t i = 0u; i < 24u; i++)
      {
        cmds[i] = ca;
      }
    g_mock.async_mode = true;
    g_mock.auto_complete_async = false;
    g_mock.abort_fires_tcif_race = true;
    g_mock.start_calls = 0u;

    memset(&wm, 0, sizeof(wm));
    wm.handle = sa;
    wm.cmds = cmds;
    wm.count = 24u;
    wm.deadline = OS_DEADLINE_MS(2000);
    TEST_CHECK(test_thread_start(&tm, submit_worker_fn, &wm));
    for (uint32_t i = 0u; i < 15u; i++)
      {
        TEST_CHECK(nxsem_wait_uninterruptible(&g_mock.started_sem) == 0);
        (void)nxsem_post(&g_mock.irq_kick_sem);
      }
    TEST_CHECK(nxsem_wait_uninterruptible(&g_mock.started_sem) == 0);
    TEST_CHECK(os_gfx2d_abort(sa).code == OS_OK);
    TEST_CHECK(test_thread_join(tm));
    g_mock.abort_fires_tcif_race = false;
    TEST_CHECK(wm.res.code == OS_CANCELLED && wm.completed == 16u &&
               g_mock.start_calls == 16u);
  }

  /* ISR-chained start() error wakes waiter immediately without stalling */
  {
    os_gfx2d_cmd cmds[5];
    uint32_t done = 0u;
    os_result r;

    for (uint32_t i = 0u; i < 5u; i++)
      {
        cmds[i] = ca;
      }
    g_mock.async_mode = true;
    g_mock.auto_complete_async = true;
    g_mock.start_calls = 0u;
    g_mock.fail_start_at_call = 3u;
    g_mock.fail_start_res = (os_result){
      OS_IO_ERROR, OS_DOMAIN_GFX2D, 0u, OS_GFX2D_ERR_CONFIG_ERROR
    };
    r = os_gfx2d_submit_batch(sa, cmds, 5u, &done, OS_DEADLINE_MS(2000));
    g_mock.fail_start_at_call = 0u;
    TEST_CHECK(r.code == OS_IO_ERROR &&
               os_gfx2d_result_detail(r) == OS_GFX2D_ERR_CONFIG_ERROR &&
               done == 2u);

    /* Async IRQ bus error wakeup */
    g_mock.start_calls = 0u;
    g_mock.fail_irq_at_call = 2u;
    g_mock.fail_irq_res = (os_result){
      OS_IO_ERROR, OS_DOMAIN_GFX2D, 0u, OS_GFX2D_ERR_BUS_ERROR
    };
    r = os_gfx2d_submit_batch(sa, cmds, 5u, &done, OS_DEADLINE_MS(2000));
    g_mock.fail_irq_at_call = 0u;
    TEST_CHECK(r.code == OS_IO_ERROR &&
               os_gfx2d_result_detail(r) == OS_GFX2D_ERR_BUS_ERROR &&
               done == 1u);
  }

  TEST_CHECK(os_surface_free(&dst).code == OS_OK);
  TEST_CHECK(os_gfx2d_close(sa, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_gfx2d_close(sb, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_gfx2d_close(sc, OS_DEADLINE_MS(500)).code == OS_OK);
  mock_teardown();
  return 0;
}

/* =========================================================================
 * 7. Timeout + abort_hw() Racing TCIF, ABORT_TIMEOUT Faulted Latch
 * =========================================================================
 */

static int test_timeout_race_and_fault_recovery(void)
{
  os_gfx2d sa = OS_GFX2D_INVALID;
  os_gfx2d sb = OS_GFX2D_INVALID;
  os_gfx2d sc = OS_GFX2D_INVALID;
  os_surface dst;
  os_surface_spec sp = { 8u, 4u, OS_PIXEL_FMT_ARGB8888 };
  os_gfx2d_cmd cmds[2];
  os_gfx2d_state st;
  uint32_t done = 0u;
  os_result r;

  TEST_CHECK(mock_setup_ex(false, ALL_CAPS, 1u, 1u, 65535u, false) == 0);
  g_mock.async_mode = true;
  g_mock.auto_complete_async = false;

  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &sa).code == OS_OK);
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &sb).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_alloc(sa, &sp, OS_DMA_ALLOC_FAST, &dst).code == OS_OK);

  cmds[0].op = OS_GFX2D_OP_FILL;
  cmds[0].dst = &dst;
  cmds[0].rect = (os_rect){ 0, 0, 4, 2 };
  cmds[0].u.fill.color_argb8888 = 0xFFAAAAAAu;
  cmds[1] = cmds[0];

  /* Case A: 1-op batch times out, TCIF completes inside abort_hw() -> OS_OK, done == 1 */
  g_mock.abort_fires_tcif_race = true;
  r = os_gfx2d_submit_batch(sa, cmds, 1u, &done, OS_DEADLINE_MS(10));
  TEST_CHECK(r.code == OS_OK && done == 1u && g_mock.abort_calls == 1u);

  /* Case B: 2-op batch times out on op #0, TCIF finishes op #0 inside abort_hw();
   * op #1 MUST NOT launch (batch_cancel_req == true), returns OS_TIMEOUT, done == 1.
   */
  g_mock.start_calls = 0u;
  r = os_gfx2d_submit_batch(sa, cmds, 2u, &done, OS_DEADLINE_MS(10));
  TEST_CHECK(r.code == OS_TIMEOUT && done == 1u && g_mock.start_calls == 1u);
  TEST_CHECK(os_gfx2d_get_state(sa, &st).code == OS_OK && st.timeout_count == 1u);

  /* Case C: abort_hw() returns OS_TIMEOUT -> latches faulted until last close AFTER session_close */
  g_mock.abort_fires_tcif_race = false;
  g_mock.abort_returns_timeout = true;
  r = os_gfx2d_submit_batch(sa, cmds, 1u, &done, OS_DEADLINE_MS(10));
  TEST_CHECK(r.code == OS_IO_ERROR &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_ABORT_TIMEOUT &&
             done == 0u);
  TEST_CHECK(os_gfx2d_get_state(sb, &st).code == OS_OK && st.faulted);

  /* Fast-fail on sibling session without calling start() */
  g_mock.start_calls = 0u;
  r = os_gfx2d_submit_batch(sb, cmds, 1u, &done, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_IO_ERROR &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_ABORT_TIMEOUT &&
             g_mock.start_calls == 0u);

  /* First close (2->1) does NOT clear faulted */
  TEST_CHECK(os_gfx2d_close(sa, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(g_mock.close_calls == 0u);
  TEST_CHECK(os_gfx2d_get_state(sb, &st).code == OS_OK && st.faulted);

  /* [F8] Last close (1->0) while abort_hw() still fails MUST fail closed:
   * skip session_close() and keep faulted latched; subsequent open() while
   * abort_hw() still fails MUST fail OS_IO_ERROR without calling session_open().
   */
  g_mock.saw_faulted_in_session_close = false;
  TEST_CHECK(os_gfx2d_close(sb, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(g_mock.close_calls == 0u && g_dev_storage.faulted);

  {
    uint32_t open_before = g_mock.open_calls;
    TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &sc).code == OS_IO_ERROR);
    TEST_CHECK(g_mock.open_calls == open_before && g_dev_storage.faulted);
  }

  /* Once abort_hw() succeeds, first open closes the deferred prior session,
   * clears faulted, and then opens the new session cleanly.
   */
  g_mock.abort_returns_timeout = false;
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &sc).code == OS_OK);
  TEST_CHECK(g_mock.close_calls == 1u && g_mock.open_calls == 2u &&
             g_mock.open_ok_calls == 2u && g_mock.saw_faulted_in_session_close);
  TEST_CHECK(os_gfx2d_get_state(sc, &st).code == OS_OK && !st.faulted);

  /* Also verify faulted last-close when abort_hw() succeeds runs session_close()
   * while faulted is visible and then clears faulted.
   */
  g_mock.abort_returns_timeout = true;
  r = os_gfx2d_submit_batch(sc, cmds, 1u, &done, OS_DEADLINE_MS(10));
  TEST_CHECK(r.code == OS_IO_ERROR && g_dev_storage.faulted);
  g_mock.abort_returns_timeout = false;
  g_mock.saw_faulted_in_session_close = false;
  TEST_CHECK(os_gfx2d_close(sc, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(g_mock.close_calls == 2u && g_mock.open_ok_calls == 2u &&
             g_mock.saw_faulted_in_session_close && !g_dev_storage.faulted);

  /* Fresh synchronous reopen succeeds cleanly */
  g_mock.async_mode = false;
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &sc).code == OS_OK);
  TEST_CHECK(os_gfx2d_get_state(sc, &st).code == OS_OK && !st.faulted);
  TEST_CHECK(os_gfx2d_submit_batch(sc, cmds, 1u, &done, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(done == 1u);

  /* [C-Q1] family_reset while faulted & abort_hw() fails latches sticky
   * quarantine, retains hw->owner + faulted, and rejects re-registration.
   */
  g_mock.async_mode = true;
  g_mock.auto_complete_async = false;
  g_mock.abort_returns_timeout = true;
  r = os_gfx2d_submit_batch(sc, cmds, 1u, &done, OS_DEADLINE_MS(10));
  TEST_CHECK(r.code == OS_IO_ERROR && g_dev_storage.faulted);
  TEST_CHECK(os_gfx2d_close(sc, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(g_dev_storage.faulted);
  g_mock.close_calls = 0u;
  os_gfx2d_family_reset();
  TEST_CHECK(g_mock.close_calls == 0u);
  TEST_CHECK(g_dev_storage.faulted);
  TEST_CHECK(g_mock.backend.owner == &g_dev_storage);
  TEST_CHECK(os_gfx2d_register_device(&g_dev_desc, &g_mock.backend).code ==
             OS_BUSY);

  TEST_CHECK(os_surface_free(&dst).code == OS_OK);
  g_mock.abort_returns_timeout = false;
  g_mock.backend.owner = NULL;
  memset(&g_dev_storage, 0, sizeof(g_dev_storage));
  mock_teardown();
  return 0;
}

/* =========================================================================
 * 8. os_gfx2d_close(deadline): Timeout/Retry, Duplicate OS_BUSY & Sibling Open
 * =========================================================================
 */

typedef struct close_worker_arg
{
  os_gfx2d    handle;
  os_deadline deadline;
  os_result   res;
} close_worker_arg;

static test_thread_ret_t TEST_THREAD_CALL close_worker_fn(void *p)
{
  close_worker_arg *a = (close_worker_arg *)p;
  a->res = os_gfx2d_close(a->handle, a->deadline);
  return TEST_THREAD_RET_ZERO;
}

static int test_close_timeout_retry_and_duplicate_busy(void)
{
  os_gfx2d sa = OS_GFX2D_INVALID;
  os_gfx2d sib = OS_GFX2D_INVALID;
  os_surface dst;
  os_surface_spec sp = { 8u, 4u, OS_PIXEL_FMT_ARGB8888 };
  os_gfx2d_cmd cmd;
  submit_worker_arg wa;
  close_worker_arg ca;
  test_thread_t ts, tc;

  TEST_CHECK(mock_setup_ex(false, ALL_CAPS, 1u, 1u, 65535u, false) == 0);
  g_mock.async_mode = true;
  g_mock.auto_complete_async = false;
  g_mock.abort_wait_gate = true;

  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &sa).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_alloc(sa, &sp, OS_DMA_ALLOC_FAST, &dst).code == OS_OK);

  cmd.op = OS_GFX2D_OP_FILL;
  cmd.dst = &dst;
  cmd.rect = (os_rect){ 0, 0, 4, 2 };
  cmd.u.fill.color_argb8888 = 0xFF556677u;

  memset(&wa, 0, sizeof(wa));
  wa.handle = sa;
  wa.cmds = &cmd;
  wa.count = 1u;
  wa.deadline = OS_DEADLINE_MS(5000);
  TEST_CHECK(test_thread_start(&ts, submit_worker_fn, &wa));
  TEST_CHECK(nxsem_wait_uninterruptible(&g_mock.started_sem) == 0);

  /* Close #1 starts draining, triggers abort_hw() which blocks on abort_gate_sem */
  memset(&ca, 0, sizeof(ca));
  ca.handle = sa;
  ca.deadline = OS_DEADLINE_MS(5000);
  TEST_CHECK(test_thread_start(&tc, close_worker_fn, &ca));
  TEST_CHECK(nxsem_wait_uninterruptible(&g_mock.abort_entered_sem) == 0);
  test_sleep_ms(15u);

  /* Duplicate concurrent close -> OS_NOT_FOUND (unified os_typed_msess_close) */
  TEST_CHECK(os_gfx2d_close(sa, OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);

  /* Sibling open must NOT block while close(sa) drains active_ops */
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &sib).code == OS_OK);
  TEST_CHECK(os_gfx2d_close(sib, OS_DEADLINE_MS(100)).code == OS_OK);

  /* Release abort_hw() gate -> both submit and close complete */
  (void)nxsem_post(&g_mock.abort_gate_sem);
  TEST_CHECK(test_thread_join(ts));
  TEST_CHECK(test_thread_join(tc));
  TEST_CHECK(wa.res.code == OS_CANCELLED);
  TEST_CHECK(ca.res.code == OS_OK);

  /* Now verify close() timeout leaves closing == true and retry succeeds */
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &sa).code == OS_OK);
  memset(&wa, 0, sizeof(wa));
  wa.handle = sa;
  wa.cmds = &cmd;
  wa.count = 1u;
  wa.deadline = OS_DEADLINE_MS(5000);
  TEST_CHECK(test_thread_start(&ts, submit_worker_fn, &wa));
  TEST_CHECK(nxsem_wait_uninterruptible(&g_mock.started_sem) == 0);

  TEST_CHECK(os_gfx2d_close(sa, OS_DEADLINE_MS(15)).code == OS_TIMEOUT);
  /* Wait until submit thread is inside abort_hw */
  TEST_CHECK(nxsem_wait_uninterruptible(&g_mock.abort_entered_sem) == 0);
  /* New submit on closing handle rejected */
  TEST_CHECK(os_gfx2d_submit(sa, &cmd, OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);

  (void)nxsem_post(&g_mock.abort_gate_sem);
  TEST_CHECK(test_thread_join(ts));
  TEST_CHECK(wa.res.code == OS_CANCELLED);

  /* Retry close succeeds cleanly */
  TEST_CHECK(os_gfx2d_close(sa, OS_DEADLINE_MS(500)).code == OS_OK);
  TEST_CHECK(os_gfx2d_close(sa, OS_DEADLINE_IMMEDIATE).code == OS_NOT_FOUND);

  TEST_CHECK(os_surface_free(&dst).code == OS_OK);
  mock_teardown();
  return 0;
}

/* =========================================================================
 * 9. 16-bit session_id Wraparound Skips Active Sessions
 * =========================================================================
 */

static int test_session_id_wraparound(void)
{
  os_gfx2d anchor = OS_GFX2D_INVALID;
  os_gfx2d tmp = OS_GFX2D_INVALID;
  os_gfx2d_state st;
  uint16_t anchor_id;
  uint32_t i;

  TEST_CHECK(mock_setup_ex(false, ALL_CAPS, 1u, 1u, 65535u, false) == 0);
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &anchor).code == OS_OK);
  anchor_id = (uint16_t)(anchor.v & 0xFFFFu);

  for (i = 0u; i < 65538u; i++)
    {
      TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &tmp).code == OS_OK);
      TEST_CHECK((uint16_t)(tmp.v & 0xFFFFu) != anchor_id);
      TEST_CHECK(tmp.v != anchor.v);
      TEST_CHECK(os_gfx2d_close(tmp, OS_DEADLINE_IMMEDIATE).code == OS_OK);
    }

  TEST_CHECK(os_gfx2d_get_state(anchor, &st).code == OS_OK && st.open_sessions == 1u);
  TEST_CHECK(os_gfx2d_close(anchor, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  mock_teardown();
  return 0;
}

/* =========================================================================
 * 10. [T-W2-GFX-1] FIFO Gate Contention, Timeout, TLS Fault Injection & Reset
 * =========================================================================
 */

typedef struct gfx_fi_submit_arg
{
  os_gfx2d            handle;
  const os_gfx2d_cmd *cmd;
  os_deadline         deadline;
  int                 sem_init_err;
  uint32_t            sem_init_cnt;
  int                 sem_wait_err;
  uint32_t            sem_wait_cnt;
  uint32_t            worker_init_hits;
  uint32_t            worker_wait_hits;
  uint32_t            completed;
  os_result           res;
} gfx_fi_submit_arg;

static test_thread_ret_t TEST_THREAD_CALL gfx_fi_submit_worker(void *p)
{
  gfx_fi_submit_arg *a = (gfx_fi_submit_arg *)p;

  host_fault_inject_reset();
  if (a->sem_init_cnt > 0u)
    {
      host_fault_inject_sem_init_err(a->sem_init_err, a->sem_init_cnt);
    }
  if (a->sem_wait_cnt > 0u)
    {
      host_fault_inject_sem_wait_err(a->sem_wait_err, a->sem_wait_cnt);
    }

  a->res = os_gfx2d_submit_batch(a->handle, a->cmd, 1u,
                                 &a->completed, a->deadline);
  a->worker_init_hits = host_fault_inject_sem_init_hits();
  a->worker_wait_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

typedef struct gfx_fi_close_arg
{
  os_gfx2d    handle;
  os_deadline deadline;
  uint32_t    sem_wait_cnt;
  uint32_t    worker_hits;
  os_result   res;
} gfx_fi_close_arg;

static test_thread_ret_t TEST_THREAD_CALL gfx_fi_close_worker(void *p)
{
  gfx_fi_close_arg *a = (gfx_fi_close_arg *)p;

  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, a->sem_wait_cnt);
  a->res = os_gfx2d_close(a->handle, a->deadline);
  a->worker_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();
  return TEST_THREAD_RET_ZERO;
}

static test_thread_ret_t TEST_THREAD_CALL gfx_delayed_abort_release(void *p)
{
  mock_gfx2d_t *m = (mock_gfx2d_t *)p;
  irqstate_t flags;

  test_sleep_ms(25u);
  flags = spin_lock_irqsave(&m->lock);
  m->abort_wait_gate = false;
  spin_unlock_irqrestore(&m->lock, flags);
  (void)nxsem_post(&m->abort_gate_sem);
  return TEST_THREAD_RET_ZERO;
}

static int test_w2_gfx_1_fifo_gate_and_reset_drain(void)
{
  os_gfx2d sa = OS_GFX2D_INVALID;
  os_gfx2d sb = OS_GFX2D_INVALID;
  os_gfx2d sc = OS_GFX2D_INVALID;
  os_surface dst;
  os_surface_spec sp = { 8u, 4u, OS_PIXEL_FMT_ARGB8888 };
  os_gfx2d_cmd cmd;
  os_gfx2d_state st;
  submit_worker_arg wa;
  gfx_fi_submit_arg wb;
  gfx_fi_submit_arg wc;
  gfx_fi_close_arg wclose;
  test_thread_t ta;
  test_thread_t tb;
  test_thread_t tc;
  test_thread_t tclose;
  test_thread_t trel;
  uint32_t done = 99u;
  uint32_t reset_hits;

  TEST_CHECK(mock_setup_ex(false, ALL_CAPS, 1u, 1u, 65535u, false) == 0);
  g_mock.async_mode = true;
  g_mock.auto_complete_async = false;
  g_mock.abort_wait_gate = true;

  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &sa).code == OS_OK);
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &sb).code == OS_OK);
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &sc).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_alloc(sa, &sp, OS_DMA_ALLOC_FAST, &dst).code == OS_OK);

  memset(&cmd, 0, sizeof(cmd));
  cmd.op = OS_GFX2D_OP_FILL;
  cmd.dst = &dst;
  cmd.rect = (os_rect){ 0u, 0u, 4u, 2u };
  cmd.u.fill.color_argb8888 = 0xFF224466u;

  memset(&wa, 0, sizeof(wa));
  wa.handle = sa;
  wa.cmds = &cmd;
  wa.count = 1u;
  wa.deadline = OS_DEADLINE_MS(5000);
  TEST_CHECK(test_thread_start(&ta, submit_worker_fn, &wa));
  TEST_CHECK(nxsem_wait_uninterruptible(&g_mock.started_sem) == 0);

  /* Immediate & timed gate contention timeout accounting */
  TEST_CHECK(os_gfx2d_submit_batch(sb, &cmd, 1u, &done,
                                   OS_DEADLINE_IMMEDIATE).code == OS_TIMEOUT);
  TEST_CHECK(done == 0u);
  TEST_CHECK(os_gfx2d_submit_batch(sb, &cmd, 1u, &done,
                                   OS_DEADLINE_MS(10)).code == OS_TIMEOUT);
  TEST_CHECK(os_gfx2d_get_state(sa, &st).code == OS_OK &&
             st.busy && st.timeout_count == 2u);

  /* [W2-GFX-P3-1] sem_init failure in real worker thread executes outside lock */
  memset(&wb, 0, sizeof(wb));
  wb.handle = sb;
  wb.cmd = &cmd;
  wb.deadline = OS_DEADLINE_MS(2000);
  wb.sem_init_err = -ENOMEM;
  wb.sem_init_cnt = 1u;
  TEST_CHECK(test_thread_start(&tb, gfx_fi_submit_worker, &wb));
  TEST_CHECK(test_thread_join(tb));
  TEST_CHECK(wb.worker_init_hits > 0u && wb.res.code == OS_NO_MEMORY);
  /* Device lock must not remain stuck after failed waiter init */
  TEST_CHECK(os_gfx2d_get_state(sa, &st).code == OS_OK && st.busy);

  /* Contended FIFO gate wait under worker-thread TLS -ECANCELED */
  memset(&wc, 0, sizeof(wc));
  wc.handle = sc;
  wc.cmd = &cmd;
  wc.deadline = OS_DEADLINE_MS(2000);
  wc.sem_wait_err = -ECANCELED;
  wc.sem_wait_cnt = 1u;
  TEST_CHECK(test_thread_start(&tc, gfx_fi_submit_worker, &wc));
  TEST_CHECK(test_thread_join(tc));
  TEST_CHECK(wc.worker_wait_hits > 0u && wc.res.code == OS_IO_ERROR);

  /* [W2-GFX-P2-1] close() waiter under worker TLS -ECANCELED + family_reset drain */
  memset(&wclose, 0, sizeof(wclose));
  wclose.handle = sa;
  wclose.deadline = OS_DEADLINE_MS(2000);
  wclose.sem_wait_cnt = 1u;
  TEST_CHECK(test_thread_start(&tclose, gfx_fi_close_worker, &wclose));
  TEST_CHECK(nxsem_wait_uninterruptible(&g_mock.abort_entered_sem) == 0);
  TEST_CHECK(test_thread_join(tclose));
  TEST_CHECK(wclose.worker_hits > 0u && wclose.res.code == OS_IO_ERROR);

  /* Queue sb behind sa (held inside abort_hw), then drain via family_reset */
  memset(&wb, 0, sizeof(wb));
  wb.handle = sb;
  wb.cmd = &cmd;
  wb.deadline = OS_DEADLINE_MS(5000);
  TEST_CHECK(test_thread_start(&tb, gfx_fi_submit_worker, &wb));
  test_sleep_ms(10u);

  TEST_CHECK(test_thread_start(&trel, gfx_delayed_abort_release, &g_mock));
  host_fault_inject_reset();
  host_fault_inject_sem_wait_err(-ECANCELED, 2u);
  os_gfx2d_family_reset();
  reset_hits = host_fault_inject_sem_wait_hits();
  host_fault_inject_reset();

  TEST_CHECK(test_thread_join(trel));
  TEST_CHECK(test_thread_join(tb));
  TEST_CHECK(test_thread_join(ta));
  TEST_CHECK(reset_hits > 0u);
  TEST_CHECK(wa.res.code == OS_CANCELLED);
  TEST_CHECK(wb.res.code == OS_CANCELLED || wb.res.code == OS_NOT_FOUND);
  TEST_CHECK(g_mock.close_calls == 1u && g_mock.backend.owner == NULL);

  TEST_CHECK(os_surface_free(&dst).code == OS_OK);
  mock_teardown();
  return 0;
}

/* =========================================================================
 * 11. [T-W2-GFX-2] Atomic Re-Registration OS_BUSY & Pre-Resolve ISR Guard
 * =========================================================================
 */

typedef struct gfx_rereg_arg
{
  os_gfx2d_backend *alt;
  uint32_t          iters;
  uint32_t          busy_count;
  uint32_t          other_count;
} gfx_rereg_arg;

static test_thread_ret_t TEST_THREAD_CALL gfx_rereg_worker(void *p)
{
  gfx_rereg_arg *a = (gfx_rereg_arg *)p;
  uint32_t i;

  for (i = 0u; i < a->iters; i++)
    {
      os_result r = os_gfx2d_register_device(&g_dev_desc, a->alt);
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

static int test_w2_gfx_2_reregister_and_isr_guard(void)
{
  static mock_gfx2d_t alt_mock;
  os_gfx2d h = OS_GFX2D_INVALID;
  os_gfx2d h_isr = OS_GFX2D_INVALID;
  os_gfx2d_alias alias = { "unbooted_gfx", false };
  os_gfx2d_info info;
  gfx_rereg_arg ra;
  test_thread_t tr;

  TEST_CHECK(mock_setup_ex(false, ALL_CAPS, 1u, 1u, 65535u, false) == 0);

  memset(&alt_mock, 0, sizeof(alt_mock));
  spin_lock_init(&alt_mock.lock);
  alt_mock.backend = g_mock.backend;
  alt_mock.backend.owner = NULL;
  alt_mock.backend.info.clock_hz = 123456789u;
  alt_mock.backend.info.surface_align_bytes = 1u;
  alt_mock.backend.info.batch_chunk_size = 0u;

  /* ISR check MUST trigger BEFORE os_platform_resolve_* (unbooted -> would be OS_UNAVAILABLE) */
  g_host_in_isr = true;
  TEST_CHECK(os_gfx2d_open(&alias, &h_isr).code == OS_INVALID_CONTEXT);
  TEST_CHECK(h_isr.v == 0u);
  TEST_CHECK(os_gfx2d_open_path("/dev/typed/gfx0", &h_isr).code == OS_INVALID_CONTEXT);
  TEST_CHECK(h_isr.v == 0u);
  TEST_CHECK(os_gfx2d_register_device(&g_dev_desc, &alt_mock.backend).code == OS_INVALID_CONTEXT);
  g_host_in_isr = false;

  /* Concurrent re-registration while open returns OS_BUSY without mutating hw/info/alt */
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &h).code == OS_OK);
  memset(&ra, 0, sizeof(ra));
  ra.alt = &alt_mock.backend;
  ra.iters = 64u;
  TEST_CHECK(test_thread_start(&tr, gfx_rereg_worker, &ra));
  TEST_CHECK(test_thread_join(tr));
  TEST_CHECK(ra.busy_count == 64u && ra.other_count == 0u);
  TEST_CHECK(alt_mock.backend.owner == NULL &&
             alt_mock.backend.info.batch_chunk_size == 0u);
  TEST_CHECK(os_gfx2d_get_info(h, &info).code == OS_OK &&
             info.clock_hz == 240000000u);

  /* Close last session -> idle re-registration succeeds atomically and detaches old_hw */
  TEST_CHECK(os_gfx2d_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_gfx2d_register_device(&g_dev_desc, &alt_mock.backend).code == OS_OK);
  TEST_CHECK(g_mock.backend.owner == NULL);
  TEST_CHECK(alt_mock.backend.owner == &g_dev_storage &&
             alt_mock.backend.info.batch_chunk_size == 0u);
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &h).code == OS_OK);
  TEST_CHECK(alt_mock.open_calls == 1u);
  TEST_CHECK(os_gfx2d_get_info(h, &info).code == OS_OK &&
             info.clock_hz == 123456789u &&
             info.batch_chunk_size == CONFIG_OS_GFX2D_BATCH_CHUNK);

  /* Late on_done() from detached old_hw MUST be ignored and leave alt_mock's batch intact */
  {
    os_surface dst;
    os_surface_spec sp = { 8u, 4u, OS_PIXEL_FMT_ARGB8888 };
    os_gfx2d_cmd cmd;
    os_gfx2d_state st;
    submit_worker_arg wa;
    test_thread_t tw;

    TEST_CHECK(nxsem_init(&alt_mock.started_sem, 0, 0) == 0);
    alt_mock.async_mode = true;
    alt_mock.auto_complete_async = false;
    TEST_CHECK(os_gfx2d_surface_alloc(h, &sp, OS_DMA_ALLOC_FAST, &dst).code == OS_OK);

    memset(&cmd, 0, sizeof(cmd));
    cmd.op = OS_GFX2D_OP_FILL;
    cmd.dst = &dst;
    cmd.rect = (os_rect){ 0u, 0u, 8u, 4u };
    cmd.u.fill.color_argb8888 = 0xFF112233u;

    memset(&wa, 0, sizeof(wa));
    wa.handle = h;
    wa.cmds = &cmd;
    wa.count = 1u;
    wa.deadline = OS_DEADLINE_MS(1000);
    TEST_CHECK(test_thread_start(&tw, submit_worker_fn, &wa));
    TEST_CHECK(nxsem_wait_uninterruptible(&alt_mock.started_sem) == 0);

    os_gfx2d_backend_on_done(
      &g_mock.backend,
      (os_result){ OS_IO_ERROR, OS_DOMAIN_GFX2D, 0u, OS_GFX2D_ERR_BUS_ERROR });
    os_gfx2d_backend_on_done(&g_mock.backend, OS_RESULT_OK);
    TEST_CHECK(os_gfx2d_get_state(h, &st).code == OS_OK &&
               st.op_count == 0u && st.error_count == 0u);

    alt_mock.hw_active = false;
    os_gfx2d_backend_on_done(&alt_mock.backend, OS_RESULT_OK);
    TEST_CHECK(test_thread_join(tw));
    TEST_CHECK(wa.res.code == OS_OK && wa.completed == 1u);
    TEST_CHECK(os_gfx2d_get_state(h, &st).code == OS_OK &&
               st.op_count == 1u && st.error_count == 0u);
    TEST_CHECK(os_surface_free(&dst).code == OS_OK);
    (void)nxsem_destroy(&alt_mock.started_sem);
  }

  /* Detached old_hw can be registered cleanly onto a second independent device */
  {
    static os_gfx2d_dev dev2_storage;
    os_device_desc dev2_desc = g_dev_desc;

    memset(&dev2_storage, 0, sizeof(dev2_storage));
    dev2_desc.runtime = (uint8_t *)&dev2_storage;
    TEST_CHECK(os_gfx2d_register_device(&dev2_desc, &g_mock.backend).code == OS_OK);
    TEST_CHECK(g_mock.backend.owner == &dev2_storage);
    os_gfx2d_backend_on_done(&g_mock.backend, OS_RESULT_OK);
  }

  TEST_CHECK(os_gfx2d_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(alt_mock.close_calls == 1u);

  mock_teardown();
  TEST_CHECK(alt_mock.backend.owner == NULL && g_mock.backend.owner == NULL);
  return 0;
}

/* =========================================================================
 * 12. [T-W2-GFX-3] Shared os_surface_desc_valid() & Atomic 6-Op Batch Gates
 * =========================================================================
 */

static int test_w2_gfx_3_surface_desc_and_atomic_batch(void)
{
  os_gfx2d gfx = OS_GFX2D_INVALID;
  os_surface dst;
  os_surface src;
  os_surface bad;
  os_surface_spec sp = { 8u, 8u, OS_PIXEL_FMT_ARGB8888 };
  os_gfx2d_cmd cmds[3];
  uint32_t done = 99u;
  uint8_t *px = NULL;
  os_result r;

  TEST_CHECK(mock_setup_ex(false, ALL_CAPS, 1u, 1u, 65535u, false) == 0);
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &gfx).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_alloc(gfx, &sp, OS_DMA_ALLOC_FAST, &dst).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_alloc(gfx, &sp, OS_DMA_ALLOC_FAST, &src).code == OS_OK);

  /* (a) READ_ONLY without EXTERNAL rejected as both dst and src */
  bad = dst;
  bad.flags = OS_SURFACE_READ_ONLY;
  r = os_gfx2d_fill(gfx, &bad, (os_rect){ 0u, 0u, 4u, 4u }, 0xFF010203u,
                    OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_INVALID_GEOMETRY);
  r = os_gfx2d_blit(gfx, &dst, 0u, 0u, &bad, (os_rect){ 0u, 0u, 4u, 4u },
                    OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_INVALID_GEOMETRY);

  /* (b) base + size_bytes - 1 address wraparound rejected */
  bad = dst;
  bad._addr.rw = (uint8_t *)(UINTPTR_MAX - 15u);
  r = os_gfx2d_fill(gfx, &bad, (os_rect){ 0u, 0u, 4u, 4u }, 0xFF010203u,
                    OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_INVALID_GEOMETRY);

  /* (c) Non-canonical dirty-band (y0 > y1, y1 > height) rejected */
  bad = dst;
  bad._cpu_dirty_y0 = 4u;
  bad._cpu_dirty_y1 = 2u;
  r = os_gfx2d_fill(gfx, &bad, (os_rect){ 0u, 0u, 4u, 4u }, 0xFF010203u,
                    OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_INVALID_GEOMETRY);

  bad = dst;
  bad._hw_dirty_y0 = 0u;
  bad._hw_dirty_y1 = 9u;
  r = os_gfx2d_fill(gfx, &bad, (os_rect){ 0u, 0u, 4u, 4u }, 0xFF010203u,
                    OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_INVALID_GEOMETRY);

  /* (d) Overlapping C and H bands rejected */
  bad = src;
  bad._cpu_dirty_y0 = 0u;
  bad._cpu_dirty_y1 = 4u;
  bad._hw_dirty_y0 = 2u;
  bad._hw_dirty_y1 = 6u;
  r = os_gfx2d_blit(gfx, &dst, 0u, 0u, &bad, (os_rect){ 0u, 0u, 4u, 4u },
                    OS_DEADLINE_IMMEDIATE);
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_INVALID_GEOMETRY);

  /* (e) High-bit invalid fg_alpha_mode (0x100) must not truncate to uint8_t 0;
   *     failing command at index 2 keeps Phase 1 strictly atomic (0 starts, C intact).
   */
  TEST_CHECK(os_surface_map_cpu(&dst, OS_SURFACE_MAP_WRITE_DISCARD, &px).code == OS_OK);
  TEST_CHECK(os_surface_unmap_cpu(&dst).code == OS_OK);
  TEST_CHECK(dst._cpu_dirty_y0 == 0u && dst._cpu_dirty_y1 == 8u);

  memset(cmds, 0, sizeof(cmds));
  cmds[0].op = OS_GFX2D_OP_FILL;
  cmds[0].dst = &dst;
  cmds[0].rect = (os_rect){ 0u, 0u, 4u, 4u };
  cmds[0].u.fill.color_argb8888 = 0xFF112233u;

  cmds[1].op = OS_GFX2D_OP_BLIT;
  cmds[1].dst = &dst;
  cmds[1].rect = (os_rect){ 4u, 0u, 4u, 4u };
  cmds[1].u.blit.src = &src;

  cmds[2].op = OS_GFX2D_OP_BLEND;
  cmds[2].dst = &dst;
  cmds[2].rect = (os_rect){ 0u, 4u, 4u, 4u };
  cmds[2].u.blend.fg = &src;
  cmds[2].u.blend.bg = &dst;
  cmds[2].u.blend.fg_alpha_mode = (os_gfx2d_alpha_mode)0x100u;

  g_mock.start_calls = 0u;
  r = os_gfx2d_submit_batch(gfx, cmds, 3u, &done, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_CONFIG_ERROR &&
             done == 0u && g_mock.start_calls == 0u);
  TEST_CHECK(dst._cpu_dirty_y0 == 0u && dst._cpu_dirty_y1 == 8u &&
             dst._hw_dirty_y0 == 0u && dst._hw_dirty_y1 == 0u);

  cmds[2].op = OS_GFX2D_OP_BLEND_BG;
  cmds[2].u.blend_bg.fg = &src;
  cmds[2].u.blend_bg.fg_alpha_mode = (os_gfx2d_alpha_mode)0x100u;
  r = os_gfx2d_submit_batch(gfx, cmds, 3u, &done, OS_DEADLINE_MS(50));
  TEST_CHECK(r.code == OS_INVALID_ARGUMENT &&
             os_gfx2d_result_detail(r) == OS_GFX2D_ERR_CONFIG_ERROR &&
             g_mock.start_calls == 0u);

  TEST_CHECK(os_surface_free(&src).code == OS_OK);
  TEST_CHECK(os_surface_free(&dst).code == OS_OK);
  TEST_CHECK(os_gfx2d_close(gfx, OS_DEADLINE_MS(50)).code == OS_OK);
  mock_teardown();
  return 0;
}

/* =========================================================================
 * 13. [D2-P1-1] Faulted Recovery on_first_open Session Open/Close Balance
 * =========================================================================
 */

static int test_d2_p1_1_faulted_recovery_session_balance(void)
{
  os_gfx2d h1 = OS_GFX2D_INVALID;
  os_gfx2d h2 = OS_GFX2D_INVALID;
  os_surface dst;
  os_surface_spec sp = { 8u, 4u, OS_PIXEL_FMT_ARGB8888 };
  os_gfx2d_cmd cmd;
  os_gfx2d_state st;
  uint32_t done = 0u;
  os_result r;

  /* (a) Faulted on_last_close (skipped session_close) followed by successful
   * recovery on_first_open invokes abort_hw -> session_close -> session_open
   * and maintains exact 1:1 open/close balance.
   */
  TEST_CHECK(mock_setup_ex(false, ALL_CAPS, 1u, 1u, 65535u, false) == 0);
  g_mock.async_mode = true;
  g_mock.auto_complete_async = false;
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &h1).code == OS_OK);
  TEST_CHECK(os_gfx2d_surface_alloc(h1, &sp, OS_DMA_ALLOC_FAST, &dst).code == OS_OK);

  memset(&cmd, 0, sizeof(cmd));
  cmd.op = OS_GFX2D_OP_FILL;
  cmd.dst = &dst;
  cmd.rect = (os_rect){ 0u, 0u, 4u, 2u };
  cmd.u.fill.color_argb8888 = 0xFF112233u;

  g_mock.abort_returns_timeout = true;
  r = os_gfx2d_submit_batch(h1, &cmd, 1u, &done, OS_DEADLINE_MS(10));
  TEST_CHECK(r.code == OS_IO_ERROR && g_dev_storage.faulted);
  TEST_CHECK(os_gfx2d_close(h1, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(g_mock.open_ok_calls == 1u && g_mock.close_calls == 0u &&
             g_dev_storage.faulted);

  /* Clear lifecycle trace right before recovery open */
  g_mock.lifecycle_seq_count = 0u;
  g_mock.saw_faulted_in_session_close = false;
  g_mock.abort_returns_timeout = false;
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &h2).code == OS_OK);
  TEST_CHECK(g_mock.lifecycle_seq_count == 3u &&
             g_mock.lifecycle_seq[0] == 3u &&
             g_mock.lifecycle_seq[1] == 2u &&
             g_mock.lifecycle_seq[2] == 1u);
  TEST_CHECK(g_mock.saw_faulted_in_session_close && !g_dev_storage.faulted);
  TEST_CHECK(g_mock.open_calls == 2u && g_mock.open_ok_calls == 2u &&
             g_mock.close_calls == 1u);
  TEST_CHECK(os_gfx2d_get_state(h2, &st).code == OS_OK && !st.faulted);

  TEST_CHECK(os_gfx2d_close(h2, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(g_mock.open_calls == 2u && g_mock.open_ok_calls == 2u &&
             g_mock.close_calls == 2u);

  /* (b) Faulted on_last_close followed by recovery on_first_open where
   * session_open() fails: prior session MUST already be cleanly closed
   * (balanced open_ok_calls == close_calls) with zero leak across family_reset.
   */
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &h1).code == OS_OK);
  TEST_CHECK(g_mock.open_ok_calls == 3u && g_mock.close_calls == 2u);

  g_mock.abort_returns_timeout = true;
  r = os_gfx2d_submit_batch(h1, &cmd, 1u, &done, OS_DEADLINE_MS(10));
  TEST_CHECK(r.code == OS_IO_ERROR && g_dev_storage.faulted);
  TEST_CHECK(os_gfx2d_close(h1, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(g_mock.open_ok_calls == 3u && g_mock.close_calls == 2u &&
             g_dev_storage.faulted);

  g_mock.lifecycle_seq_count = 0u;
  g_mock.saw_faulted_in_session_close = false;
  g_mock.abort_returns_timeout = false;
  g_mock.session_open_fail = true;
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &h2).code == OS_IO_ERROR);
  TEST_CHECK(h2.v == 0u);
  TEST_CHECK(g_mock.lifecycle_seq_count == 3u &&
             g_mock.lifecycle_seq[0] == 3u &&
             g_mock.lifecycle_seq[1] == 2u &&
             g_mock.lifecycle_seq[2] == 1u);
  TEST_CHECK(g_mock.saw_faulted_in_session_close && !g_dev_storage.faulted);
  TEST_CHECK(g_mock.open_ok_calls == 3u && g_mock.close_calls == 3u);

  /* family_reset must NOT double-close or quarantine after clean prior close */
  os_gfx2d_family_reset();
  TEST_CHECK(g_mock.open_ok_calls == 3u && g_mock.close_calls == 3u &&
             g_mock.backend.owner == NULL);

  /* Fresh re-register + open + close works with exact 1:1 balance */
  g_mock.session_open_fail = false;
  TEST_CHECK(os_gfx2d_register_device(&g_dev_desc, &g_mock.backend).code == OS_OK);
  TEST_CHECK(os_gfx2d_open_device(&g_dev_desc, &h2).code == OS_OK);
  TEST_CHECK(os_gfx2d_close(h2, OS_DEADLINE_MS(50)).code == OS_OK);
  TEST_CHECK(g_mock.open_ok_calls == 4u && g_mock.close_calls == 4u);

  TEST_CHECK(os_surface_free(&dst).code == OS_OK);
  mock_teardown();
  return 0;
}

int main(void)
{
  TEST_CHECK(test_registration_and_lifecycle() == 0);
  TEST_CHECK(run_six_ops_suite(false, false) == 0);
  TEST_CHECK(run_six_ops_suite(true, false) == 0);
  TEST_CHECK(run_six_ops_suite(false, true) == 0);
  TEST_CHECK(test_multichunk_toctou_revalidation() == 0);
  TEST_CHECK(test_validation_caps_and_cache_sync() == 0);
  TEST_CHECK(test_alignment_gates() == 0);
  TEST_CHECK(test_overlap_and_physical_alias() == 0);
  TEST_CHECK(test_multisession_fifo_and_abort() == 0);
  TEST_CHECK(test_timeout_race_and_fault_recovery() == 0);
  TEST_CHECK(test_close_timeout_retry_and_duplicate_busy() == 0);
  TEST_CHECK(test_session_id_wraparound() == 0);
  TEST_CHECK(test_w2_gfx_1_fifo_gate_and_reset_drain() == 0);
  TEST_CHECK(test_w2_gfx_2_reregister_and_isr_guard() == 0);
  TEST_CHECK(test_w2_gfx_3_surface_desc_and_atomic_batch() == 0);
  TEST_CHECK(test_d2_p1_1_faulted_recovery_session_balance() == 0);

  printf("PASS: test_gfx2d_family (all 16 suites passed)\n");
  return 0;
}
