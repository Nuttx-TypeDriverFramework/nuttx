#define OS_TYPED_ALLOW_STORAGE_HEADERS 1

#include <drivers/typed/core/internal.h>
#include <drivers/typed/tests/host_runtime.h>
#include <errno.h>
#include <host_fault_inject.h>
#include <nuttx/irq.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <stdatomic.h>
#include <nuttx/typed/backend/dac.h>
#include <nuttx/typed/backend/dac_storage.h>
#include <nuttx/typed/dac.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <Windows.h>
#else
#  include <pthread.h>
#endif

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

#define TEST_MASTER_DMA1 2u
#define TEST_CACHE_LINE  32u
#define TEST_AXI_BYTES   16384u
#define TEST_DTCM_BYTES  2048u

static _Alignas(64) uint8_t g_axi_ram[TEST_AXI_BYTES];
static _Alignas(64) uint8_t g_dtcm_ram[TEST_DTCM_BYTES];

static uint32_t g_cache_clean_calls;
static uintptr_t g_last_clean_addr;
static size_t g_last_clean_len;

static void test_cache_clean(uintptr_t addr, size_t len)
{
  g_cache_clean_calls++;
  g_last_clean_addr = addr;
  g_last_clean_len = len;
}

static void test_cache_invalidate(uintptr_t addr, size_t len)
{
  (void)addr;
  (void)len;
}

static void test_cache_clean_inv(uintptr_t addr, size_t len)
{
  test_cache_clean(addr, len);
}

static const os_cache_ops g_test_cache_ops =
{
  .clean            = test_cache_clean,
  .invalidate       = test_cache_invalidate,
  .clean_invalidate = test_cache_clean_inv
};

static int setup_dma_topology(void)
{
  os_memory_window windows[2];
  os_dma_heap_desc heap_desc;
  os_memory_topology topo;
  os_result res;

  os_dma_reset();
  g_cache_clean_calls = 0u;
  g_last_clean_addr = 0u;
  g_last_clean_len = 0u;

  memset(windows, 0, sizeof(windows));
  windows[0].name = "axi_sram";
  windows[0].cpu_base = (uintptr_t)g_axi_ram;
  windows[0].dma_base = (uintptr_t)g_axi_ram;
  windows[0].size = TEST_AXI_BYTES;
  windows[0].master_mask = (UINT64_C(1) << TEST_MASTER_DMA1);
  windows[0].access = OS_MEMORY_ACCESS_RW;
  windows[0].cache_policy = OS_CACHE_POLICY_WRITE_BACK;
  windows[0].cache_line_bytes = TEST_CACHE_LINE;

  windows[1].name = "dtcm";
  windows[1].cpu_base = (uintptr_t)g_dtcm_ram;
  windows[1].dma_base = (uintptr_t)g_dtcm_ram;
  windows[1].size = TEST_DTCM_BYTES;
  windows[1].master_mask = 0u; /* CPU-only, unreachable by DMA1 */
  windows[1].access = OS_MEMORY_ACCESS_RW;
  windows[1].cache_policy = OS_CACHE_POLICY_NONE;
  windows[1].cache_line_bytes = 0u;

  memset(&topo, 0, sizeof(topo));
  topo.windows = windows;
  topo.window_count = 2u;
  topo.cache_ops = &g_test_cache_ops;

  res = os_dma_set_memory_topology(&topo);
  TEST_CHECK(res.code == OS_OK);

  memset(&heap_desc, 0, sizeof(heap_desc));
  heap_desc.name = "axi_heap";
  heap_desc.cpu_base = (uintptr_t)g_axi_ram + 4096u;
  heap_desc.dma_base = (uintptr_t)g_axi_ram + 4096u;
  heap_desc.size = TEST_AXI_BYTES - 4096u;
  heap_desc.master_mask = (UINT64_C(1) << TEST_MASTER_DMA1);
  heap_desc.preference = OS_DMA_HEAP_ONCHIP_FAST;
  heap_desc.use_krn_heap = false;

  res = os_dma_register_heap(&heap_desc);
  TEST_CHECK(res.code == OS_OK);
  return 0;
}

typedef struct mock_dac_hw
{
  os_dac_backend base;
  spinlock_t     lock;
  uint32_t       dor[OS_DAC_MAX_CHANNELS];
  uint32_t       open_calls;
  uint32_t       close_calls;
  uint32_t       write_raw_calls;
  uint32_t       write_dual_calls;
  uint32_t       read_calls;
  uint32_t       calibrate_calls;
  uint32_t       stream_start_calls;
  uint32_t       stream_stop_calls;
  uint32_t       shutdown_calls;
  uint8_t        persisted_cal_mask;
  uint8_t        calibrated_channels_mask;
  uint8_t        last_stream_channel;
  bool           last_stream_dual;
  uintptr_t      last_stream_bus_addr;
  uint32_t       last_stream_count;
  os_dac_stream_mode last_stream_mode;
  bool           fail_next_open;
  bool           fail_next_close;
  bool           fail_next_stream_start;
  bool           fail_next_stream_stop;
  bool           abort_after_first_cal;
  os_dac         abort_target_handle;
  bool           block_in_write;
  sem_t          write_entered_sem;
  sem_t          write_release_sem;
  bool           block_in_cal;
  bool           fail_next_cal;
  os_result      cal_err;
  sem_t          cal_entered_sem;
  sem_t          cal_release_sem;
} mock_dac_hw;

static os_result mock_open(os_dac_backend *hw, uint8_t *out_cal_mask)
{
  mock_dac_hw *m = OS_CONTAINER_OF(hw, mock_dac_hw, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);

  m->open_calls++;
  if (m->fail_next_open)
    {
      m->fail_next_open = false;
      spin_unlock_irqrestore(&m->lock, flags);
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_DAC, 0u,
                          (uint32_t)OS_DAC_ERR_HW_FAULT };
    }

  if (out_cal_mask != NULL)
    {
      *out_cal_mask = m->persisted_cal_mask;
    }

  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_close(os_dac_backend *hw, os_deadline deadline)
{
  mock_dac_hw *m = OS_CONTAINER_OF(hw, mock_dac_hw, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);

  (void)deadline;
  m->close_calls++;
  if (m->fail_next_close)
    {
      m->fail_next_close = false;
      spin_unlock_irqrestore(&m->lock, flags);
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_DAC, 0u,
                          (uint32_t)OS_DAC_ERR_HW_FAULT };
    }

  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_write_raw(os_dac_backend *hw,
                                uint8_t channel,
                                uint32_t raw_code)
{
  mock_dac_hw *m = OS_CONTAINER_OF(hw, mock_dac_hw, base);
  bool should_block;
  irqstate_t flags = spin_lock_irqsave(&m->lock);

  m->write_raw_calls++;
  m->dor[channel] = raw_code;
  should_block = m->block_in_write;
  spin_unlock_irqrestore(&m->lock, flags);

  if (should_block)
    {
      (void)nxsem_post(&m->write_entered_sem);
      (void)nxsem_wait(&m->write_release_sem);
    }

  return OS_RESULT_OK;
}

static os_result mock_write_dual_raw(os_dac_backend *hw,
                                     uint32_t raw0,
                                     uint32_t raw1)
{
  mock_dac_hw *m = OS_CONTAINER_OF(hw, mock_dac_hw, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);

  m->write_dual_calls++;
  m->dor[0] = raw0;
  m->dor[1] = raw1;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_read_output_raw(os_dac_backend *hw,
                                      uint8_t channel,
                                      uint32_t *out_raw)
{
  mock_dac_hw *m = OS_CONTAINER_OF(hw, mock_dac_hw, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);

  m->read_calls++;
  *out_raw = m->dor[channel];
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_calibrate_channel(os_dac_backend *hw,
                                        uint8_t channel,
                                        os_deadline deadline)
{
  mock_dac_hw *m = OS_CONTAINER_OF(hw, mock_dac_hw, base);
  bool do_abort = false;
  bool should_block;
  bool should_fail;
  os_result err;
  os_dac target = OS_DAC_INVALID;
  irqstate_t flags = spin_lock_irqsave(&m->lock);

  (void)deadline;
  m->calibrate_calls++;
  should_block = m->block_in_cal;
  spin_unlock_irqrestore(&m->lock, flags);

  if (should_block)
    {
      (void)nxsem_post(&m->cal_entered_sem);
      (void)nxsem_wait(&m->cal_release_sem);
    }

  flags = spin_lock_irqsave(&m->lock);
  should_fail = m->fail_next_cal;
  err = m->cal_err;
  if (should_fail)
    {
      m->fail_next_cal = false;
      spin_unlock_irqrestore(&m->lock, flags);
      return err;
    }

  m->calibrated_channels_mask |= (uint8_t)(1u << channel);
  m->persisted_cal_mask |= (uint8_t)(1u << channel);
  if (m->abort_after_first_cal)
    {
      m->abort_after_first_cal = false;
      do_abort = true;
      target = m->abort_target_handle;
    }
  spin_unlock_irqrestore(&m->lock, flags);

  if (do_abort)
    {
      (void)os_dac_abort(target);
    }

  return OS_RESULT_OK;
}

static os_result mock_stream_start(os_dac_backend *hw,
                                   uint8_t channel,
                                   bool dual,
                                   uintptr_t bus_addr,
                                   uint32_t count,
                                   os_dac_stream_mode mode)
{
  mock_dac_hw *m = OS_CONTAINER_OF(hw, mock_dac_hw, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);

  m->stream_start_calls++;
  if (m->fail_next_stream_start)
    {
      m->fail_next_stream_start = false;
      spin_unlock_irqrestore(&m->lock, flags);
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_DAC, 0u,
                          (uint32_t)OS_DAC_ERR_TRIGGER_FAULT };
    }

  m->last_stream_channel = channel;
  m->last_stream_dual = dual;
  m->last_stream_bus_addr = bus_addr;
  m->last_stream_count = count;
  m->last_stream_mode = mode;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_stream_stop(os_dac_backend *hw, os_deadline deadline)
{
  mock_dac_hw *m = OS_CONTAINER_OF(hw, mock_dac_hw, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);

  (void)deadline;
  m->stream_stop_calls++;
  if (m->fail_next_stream_stop)
    {
      m->fail_next_stream_stop = false;
      spin_unlock_irqrestore(&m->lock, flags);
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_DAC, 0u,
                          (uint32_t)OS_DAC_ERR_TRIGGER_FAULT };
    }

  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static os_result mock_shutdown(os_dac_backend *hw)
{
  mock_dac_hw *m = OS_CONTAINER_OF(hw, mock_dac_hw, base);
  irqstate_t flags = spin_lock_irqsave(&m->lock);
  m->shutdown_calls++;
  spin_unlock_irqrestore(&m->lock, flags);
  return OS_RESULT_OK;
}

static const os_dac_backend_ops g_full_ops =
{
  .open              = mock_open,
  .close             = mock_close,
  .write_raw         = mock_write_raw,
  .write_dual_raw    = mock_write_dual_raw,
  .read_output_raw   = mock_read_output_raw,
  .calibrate_channel = mock_calibrate_channel,
  .stream_start      = mock_stream_start,
  .stream_stop       = mock_stream_stop,
  .shutdown          = mock_shutdown
};

static const os_dac_backend_ops g_minimal_ops =
{
  .open      = mock_open,
  .close     = mock_close,
  .write_raw = mock_write_raw
};

static uint32_t pack_modes2(uint8_t m0, uint8_t m1)
{
  return (uint32_t)m0 | ((uint32_t)m1 << 8);
}

static os_dac_family_config_t make_full_cfg(void)
{
  os_dac_family_config_t cfg;
  memset(&cfg, 0, sizeof(cfg));
  cfg.full_scale_code = 4095u;
  cfg.vref_mv = 3300u;
  cfg.stream_sample_hz = 48000u;
  cfg.max_stream_samples = 65535u;
  cfg.caps = OS_DAC_CAP_READBACK |
             OS_DAC_CAP_DUAL_SYNC |
             OS_DAC_CAP_SELF_CALIBRATE |
             OS_DAC_CAP_DMA_STREAM |
             OS_DAC_CAP_DUAL_STREAM |
             OS_DAC_CAP_UNDERRUN_DETECT;
  cfg.output_modes_packed = pack_modes2(OS_DAC_OUTPUT_BUFFERED,
                                        OS_DAC_OUTPUT_BUFFERED);
  cfg.resolution_bits = 12u;
  cfg.channel_count = 2u;
  cfg.stream_channel_mask = 0x01u;
  cfg.dma_master_id = TEST_MASTER_DMA1;
  return cfg;
}

static void init_mock_hw(mock_dac_hw *m, const os_dac_backend_ops *ops)
{
  memset(m, 0, sizeof(*m));
  m->base.ops = ops;
  spin_lock_init(&m->lock);
}

static void init_desc(os_device_desc *desc,
                      const char *name,
                      os_dac_family_config_t *fcfg,
                      os_dac_dev *rt)
{
  memset(desc, 0, sizeof(*desc));
  memset(rt, 0, sizeof(*rt));
  desc->name = name;
  desc->compatible = "test,mock-dac";
  desc->family = OS_FAMILY_DAC;
  desc->init_level = OS_INIT_LEVEL_BUS;
  desc->state = OS_DEVICE_STATE_READY;
  desc->family_config = (uint8_t *)fcfg;
  desc->runtime = (uint8_t *)rt;
}

/* =========================================================================
 * Test 1: Registration Fail-Closed Matrix & Active Session Re-reg Rejection
 * =========================================================================
 */

static int test_register_fail_closed(void)
{
  os_dac_family_config_t cfg;
  os_dac_dev rt;
  os_device_desc desc;
  mock_dac_hw hw;
  os_dac_backend_ops bad_ops;
  os_dac_dev *reg;
  os_dac h = OS_DAC_INVALID;

  os_dac_family_reset();
  init_mock_hw(&hw, &g_full_ops);
  cfg = make_full_cfg();
  init_desc(&desc, "dac0", &cfg, &rt);

  /* NULL & family checks */
  TEST_CHECK(os_dac_register_device(NULL, &hw.base).code != OS_OK);
  TEST_CHECK(os_dac_register_device(&desc, NULL).code != OS_OK);
  desc.family = OS_FAMILY_RNG;
  TEST_CHECK(os_dac_register_device(&desc, &hw.base).code != OS_OK);
  desc.family = OS_FAMILY_DAC;

  /* Missing required ops */
  bad_ops = g_full_ops;
  bad_ops.write_raw = NULL;
  hw.base.ops = &bad_ops;
  TEST_CHECK(os_dac_register_device(&desc, &hw.base).code != OS_OK);
  hw.base.ops = &g_full_ops;

  /* Unknown cap bit */
  cfg = make_full_cfg();
  cfg.caps |= (1u << 15);
  TEST_CHECK(os_dac_register_device(&desc, &hw.base).code != OS_OK);

  /* Unused output_modes_packed byte non-zero */
  cfg = make_full_cfg();
  cfg.output_modes_packed |= (1u << 16);
  TEST_CHECK(os_dac_register_device(&desc, &hw.base).code != OS_OK);

  /* Invalid active channel output mode */
  cfg = make_full_cfg();
  cfg.output_modes_packed = pack_modes2(4u, OS_DAC_OUTPUT_BUFFERED);
  TEST_CHECK(os_dac_register_device(&desc, &hw.base).code != OS_OK);

  /* SELF_CALIBRATE with no BUFFERED channel */
  cfg = make_full_cfg();
  cfg.output_modes_packed = pack_modes2(OS_DAC_OUTPUT_INTERNAL_ONLY,
                                        OS_DAC_OUTPUT_INTERNAL_ONLY);
  TEST_CHECK(os_dac_register_device(&desc, &hw.base).code != OS_OK);

  /* DMA with resolution_bits > 16 */
  cfg = make_full_cfg();
  cfg.resolution_bits = 20u;
  cfg.full_scale_code = (1u << 20) - 1u;
  TEST_CHECK(os_dac_register_device(&desc, &hw.base).code != OS_OK);

  /* full_scale_code > (1 << bits) - 1 */
  cfg = make_full_cfg();
  cfg.full_scale_code = 4096u;
  TEST_CHECK(os_dac_register_device(&desc, &hw.base).code != OS_OK);

  /* dma_master_id == 0 or >= 64 with DMA */
  cfg = make_full_cfg();
  cfg.dma_master_id = 0u;
  TEST_CHECK(os_dac_register_device(&desc, &hw.base).code != OS_OK);
  cfg.dma_master_id = 64u;
  TEST_CHECK(os_dac_register_device(&desc, &hw.base).code != OS_OK);

  /* max_stream_samples > UINT32_MAX / 4 */
  cfg = make_full_cfg();
  cfg.max_stream_samples = (UINT32_MAX / 4u) + 1u;
  TEST_CHECK(os_dac_register_device(&desc, &hw.base).code != OS_OK);

  /* No DMA cap with stream_channel_mask or DUAL_STREAM */
  cfg = make_full_cfg();
  cfg.caps &= ~(OS_DAC_CAP_DMA_STREAM | OS_DAC_CAP_DUAL_STREAM);
  cfg.stream_channel_mask = 0x01u;
  TEST_CHECK(os_dac_register_device(&desc, &hw.base).code != OS_OK);

  /* stream_channel_mask bit out of channel_count range */
  cfg = make_full_cfg();
  cfg.stream_channel_mask = 0x04u;
  TEST_CHECK(os_dac_register_device(&desc, &hw.base).code != OS_OK);

  /* Valid registration succeeds */
  cfg = make_full_cfg();
  reg = (os_dac_register_device(&desc, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
  TEST_CHECK(reg == &rt);

  /* Active session blocks re-registration */
  TEST_CHECK(os_dac_open_device(&desc, &h).code == OS_OK);
  TEST_CHECK(os_dac_register_device(&desc, &hw.base).code != OS_OK);
  TEST_CHECK(os_dac_close(h, OS_DEADLINE_INFINITE).code == OS_OK);

  /* After close, re-registration succeeds */
  TEST_CHECK(os_dac_register_device(&desc, &hw.base).code == OS_OK && hw.base.owner == &rt);

  os_dac_family_reset();
  return 0;
}

/* =========================================================================
 * Test 2: Lifecycle, Rounding, Dual-Sync, Calibration + Abort, ISR Matrix
 * =========================================================================
 */

static int test_core_ops_and_isr_matrix(void)
{
  os_dac_family_config_t cfg;
  os_dac_family_config_t min_cfg;
  os_dac_dev rt;
  os_dac_dev min_rt;
  os_device_desc desc;
  os_device_desc min_desc;
  mock_dac_hw hw;
  mock_dac_hw min_hw;
  os_dac h = OS_DAC_INVALID;
  os_dac h2 = OS_DAC_INVALID;
  os_dac min_h = OS_DAC_INVALID;
  os_dac_info info;
  os_dac_state st;
  uint32_t raw_val = 0u;
  uint16_t *u16_sentinel;
  uint32_t *u32_sentinel;
  os_dac_listener dummy_l;
  os_result res;

  TEST_CHECK(setup_dma_topology() == 0);
  os_dac_family_reset();

  /* Packing helpers */
  TEST_CHECK(os_dac_pack_dual_u16(0x1234u, 0xABCDu) == 0xABCD1234u);
  TEST_CHECK(os_dac_pack_dual_12b(0x1FFFu, 0xF555u) == 0x05550FFFu);

  init_mock_hw(&hw, &g_full_ops);
  cfg = make_full_cfg();
  init_desc(&desc, "dac0", &cfg, &rt);
  TEST_CHECK(os_dac_register_device(&desc, &hw.base).code == OS_OK && hw.base.owner == &rt);

  /* Minimal single-channel non-DMA device */
  init_mock_hw(&min_hw, &g_minimal_ops);
  memset(&min_cfg, 0, sizeof(min_cfg));
  min_cfg.full_scale_code = 4095u;
  min_cfg.vref_mv = 3300u;
  min_cfg.caps = OS_DAC_CAP_NONE;
  min_cfg.output_modes_packed = (uint32_t)OS_DAC_OUTPUT_UNBUFFERED;
  min_cfg.resolution_bits = 12u;
  min_cfg.channel_count = 1u;
  init_desc(&min_desc, "dac1", &min_cfg, &min_rt);
  TEST_CHECK(os_dac_register_device(&min_desc, &min_hw.base).code == OS_OK && min_hw.base.owner == &min_rt);

  /* Open failure rolls back cleanly */
  hw.fail_next_open = true;
  res = os_dac_open_device(&desc, &h);
  TEST_CHECK(res.code == OS_IO_ERROR &&
             os_dac_result_detail(res) == OS_DAC_ERR_HW_FAULT &&
             h.v == 0u);

  /* Successful exclusive open + second open OS_BUSY */
  hw.persisted_cal_mask = 0x01u;
  TEST_CHECK(os_dac_open_device(&desc, &h).code == OS_OK);
  TEST_CHECK(h.v != 0u);
  TEST_CHECK(os_dac_open_device(&desc, &h2).code == OS_BUSY && h2.v == 0u);

  /* Info & State inspection */
  TEST_CHECK(os_dac_get_info(h, &info).code == OS_OK);
  TEST_CHECK(info.caps == cfg.caps &&
             info.full_scale_code == 4095u &&
             info.vref_mv == 3300u &&
             info.stream_sample_hz == 48000u &&
             info.max_stream_samples == 65535u &&
             info.resolution_bits == 12u &&
             info.channel_count == 2u &&
             info.stream_channel_mask == 0x01u &&
             info.dma_align_bytes == TEST_CACHE_LINE &&
             info.output_modes[0] == OS_DAC_OUTPUT_BUFFERED &&
             info.output_modes[1] == OS_DAC_OUTPUT_BUFFERED &&
             info.output_modes[2] == 0u &&
             info.output_modes[3] == 0u);

  TEST_CHECK(os_dac_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.single_write_count == 0u &&
             st.calibrated_mask == 0x01u &&
             st.stream_state == OS_DAC_STREAM_IDLE);

  /* Single-shot & mV rounding (0 -> 0, 1650 -> 2048, 3300 -> 4095) */
  TEST_CHECK(os_dac_write_mv(h, 0u, 0u).code == OS_OK);
  TEST_CHECK(hw.dor[0] == 0u);
  TEST_CHECK(os_dac_write_mv(h, 0u, 1650u).code == OS_OK);
  TEST_CHECK(hw.dor[0] == 2048u);
  TEST_CHECK(os_dac_write_mv(h, 1u, 3300u).code == OS_OK);
  TEST_CHECK(hw.dor[1] == 4095u);

  /* Out-of-range arguments rejected without touching HW */
  TEST_CHECK(os_dac_write_raw(h, 2u, 100u).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_dac_write_raw(h, 0u, 4096u).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_dac_write_mv(h, 0u, 3301u).code == OS_INVALID_ARGUMENT);

  /* Dual atomic validation: mv1 out of range does NOT touch HW */
  uint32_t prev_dual = hw.write_dual_calls;
  TEST_CHECK(os_dac_write_dual_mv(h, 1650u, 3301u).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(hw.write_dual_calls == prev_dual);
  TEST_CHECK(os_dac_write_dual_mv(h, 1650u, 3300u).code == OS_OK);
  TEST_CHECK(hw.dor[0] == 2048u && hw.dor[1] == 4095u);
  TEST_CHECK(os_dac_write_dual_raw(h, 100u, 200u).code == OS_OK);

  /* Live readback */
  TEST_CHECK(os_dac_read_output_raw(h, 0u, &raw_val).code == OS_OK && raw_val == 100u);
  TEST_CHECK(os_dac_read_output_raw(h, 1u, &raw_val).code == OS_OK && raw_val == 200u);
  TEST_CHECK(os_dac_read_output_raw(h, 2u, &raw_val).code == OS_INVALID_ARGUMENT && raw_val == 0u);

  /* Calibration + abort between ch0 and ch1 */
  hw.persisted_cal_mask = 0u;
  hw.calibrated_channels_mask = 0u;
  hw.abort_after_first_cal = true;
  hw.abort_target_handle = h;
  res = os_dac_calibrate(h, OS_DEADLINE_INFINITE);
  TEST_CHECK(res.code == OS_CANCELLED);
  TEST_CHECK(hw.calibrated_channels_mask == 0x01u);
  TEST_CHECK(os_dac_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.calibrated_mask == 0x01u && st.calibration_count == 0u);

  /* Full calibration completes both buffered channels */
  TEST_CHECK(os_dac_calibrate(h, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(os_dac_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.calibrated_mask == 0x03u && st.calibration_count == 1u);

  /* Minimal device unsupported checks + Gate A R2 Tip #1 */
  TEST_CHECK(os_dac_open_device(&min_desc, &min_h).code == OS_OK);
  TEST_CHECK(os_dac_get_info(min_h, &info).code == OS_OK && info.dma_align_bytes == 0u);
  TEST_CHECK(os_dac_write_dual_raw(min_h, 0u, 0u).code == OS_UNSUPPORTED);
  TEST_CHECK(os_dac_read_output_raw(min_h, 0u, &raw_val).code == OS_UNSUPPORTED);
  TEST_CHECK(os_dac_calibrate(min_h, OS_DEADLINE_INFINITE).code == OS_UNSUPPORTED);
  dummy_l.on_event = (void (*)(os_dac_listener *, uint32_t))(uintptr_t)0x1234u;
  TEST_CHECK(os_dac_stream_set_listener(min_h, &dummy_l, OS_DAC_EV_COMPLETE).code ==
             OS_UNSUPPORTED);
  /* Detach remains OS_OK on non-DMA device */
  TEST_CHECK(os_dac_stream_set_listener(min_h, NULL, 0u).code == OS_OK);
  TEST_CHECK(os_dac_stream_set_listener(min_h, &dummy_l, 0u).code == OS_OK);
  TEST_CHECK(os_dac_close(min_h, OS_DEADLINE_INFINITE).code == OS_OK);

  /* ISR safety matrix: ISR-safe APIs succeed, thread-only return OS_INVALID_CONTEXT
   * AFTER clearing *out to INVALID / 0 / NULL (Wave 3 checklist convention).
   */
  g_host_in_isr = true;
  TEST_CHECK(os_dac_abort(h).code == OS_OK);
  TEST_CHECK(os_dac_get_info(h, &info).code == OS_OK && info.vref_mv == 3300u);
  TEST_CHECK(os_dac_get_state(h, &st).code == OS_OK && st.single_write_count == 5u);

  h2.v = 0xDEADBEEFu;
  TEST_CHECK(os_dac_open_device(&desc, &h2).code == OS_INVALID_CONTEXT && h2.v == 0u);
  {
    static const os_dac_alias k_bad_alias = { "dac0", false };
    h2.v = 0xDEADBEEFu;
    TEST_CHECK(os_dac_open(&k_bad_alias, &h2).code == OS_INVALID_CONTEXT && h2.v == 0u);
  }
  h2.v = 0xDEADBEEFu;
  TEST_CHECK(os_dac_open_path("/dev/typed/dac0", &h2).code == OS_INVALID_CONTEXT && h2.v == 0u);
  raw_val = 0xCAFEBABEu;
  TEST_CHECK(os_dac_read_output_raw(h, 0u, &raw_val).code == OS_INVALID_CONTEXT && raw_val == 0u);
  u16_sentinel = (uint16_t *)(uintptr_t)0x1234u;
  TEST_CHECK(os_dac_stream_alloc_u16(h, 16u, &u16_sentinel).code == OS_INVALID_CONTEXT &&
             u16_sentinel == NULL);
  u32_sentinel = (uint32_t *)(uintptr_t)0x5678u;
  TEST_CHECK(os_dac_stream_alloc_dual(h, 16u, &u32_sentinel).code == OS_INVALID_CONTEXT &&
             u32_sentinel == NULL);
  TEST_CHECK(os_dac_write_raw(h, 0u, 10u).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_dac_write_mv(h, 0u, 10u).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_dac_write_dual_raw(h, 10u, 20u).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_dac_write_dual_mv(h, 10u, 20u).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_dac_calibrate(h, OS_DEADLINE_INFINITE).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_dac_stream_set_listener(h, NULL, 0u).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_dac_stream_start_u16(h, 0u, (const uint16_t *)g_axi_ram, 4u, OS_DAC_STREAM_CIRCULAR).code ==
             OS_INVALID_CONTEXT);
  TEST_CHECK(os_dac_stream_start_dual(h, (const uint32_t *)g_axi_ram, 4u, OS_DAC_STREAM_CIRCULAR).code ==
             OS_INVALID_CONTEXT);
  TEST_CHECK(os_dac_stream_commit_region(h, 0u, 2u).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_dac_stream_stop(h, OS_DEADLINE_INFINITE).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_dac_stream_free_u16(NULL).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_dac_stream_free_dual(NULL).code == OS_INVALID_CONTEXT);
  TEST_CHECK(os_dac_close(h, OS_DEADLINE_INFINITE).code == OS_INVALID_CONTEXT);
  g_host_in_isr = false;

  /* D5: close with backend error is fail-closed (cancels close for retry) */
  hw.fail_next_close = true;
  TEST_CHECK(os_dac_close(h, OS_DEADLINE_INFINITE).code == OS_IO_ERROR);
  TEST_CHECK(os_dac_open_device(&desc, &h2).code == OS_BUSY);
  /* Retry close succeeds once backend close succeeds */
  TEST_CHECK(os_dac_close(h, OS_DEADLINE_INFINITE).code == OS_OK);
  /* Stale generation handle must return OS_NOT_FOUND */
  TEST_CHECK(os_dac_write_raw(h, 0u, 1u).code == OS_NOT_FOUND);
  /* Re-open succeeds and resets telemetry while syncing calibrated_mask */
  TEST_CHECK(os_dac_open_device(&desc, &h2).code == OS_OK);
  TEST_CHECK(h2.v != h.v);
  TEST_CHECK(os_dac_get_state(h2, &st).code == OS_OK);
  TEST_CHECK(st.single_write_count == 0u &&
             st.calibration_count == 0u &&
             st.calibrated_mask == 0x03u);
  TEST_CHECK(os_dac_close(h2, OS_DEADLINE_INFINITE).code == OS_OK);

  os_dac_family_reset();
  return 0;
}

/* =========================================================================
 * Test 3: DMA Reachability, Cache Clean, 3-State Stream & Listeners
 * =========================================================================
 */

typedef struct test_listener_ctx
{
  os_dac_listener base;
  uint32_t        call_count;
  uint32_t        last_events;
  uint32_t        accum_events;
  bool            block_in_cb;
  sem_t           entered_sem;
  sem_t           release_sem;
} test_listener_ctx;

static void on_test_dac_event(os_dac_listener *self, uint32_t events)
{
  test_listener_ctx *ctx = OS_CONTAINER_OF(self, test_listener_ctx, base);
  ctx->call_count++;
  ctx->last_events = events;
  ctx->accum_events |= events;

  if (ctx->block_in_cb)
    {
      (void)nxsem_post(&ctx->entered_sem);
      (void)nxsem_wait(&ctx->release_sem);
    }
}

static int test_dma_streaming_and_states(void)
{
  os_dac_family_config_t cfg;
  os_dac_dev rt;
  os_device_desc desc;
  mock_dac_hw hw;
  os_dac_dev *reg;
  os_dac h = OS_DAC_INVALID;
  os_dac_state st;
  uint16_t *buf_u16 = NULL;
  uint32_t *buf_dual = NULL;
  test_listener_ctx lctx;
  uint32_t raw_val = 0u;
  uint32_t prev_clean;

  TEST_CHECK(setup_dma_topology() == 0);
  os_dac_family_reset();

  init_mock_hw(&hw, &g_full_ops);
  cfg = make_full_cfg();
  init_desc(&desc, "dac0", &cfg, &rt);
  reg = (os_dac_register_device(&desc, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
  TEST_CHECK(reg == &rt);
  TEST_CHECK(os_dac_open_device(&desc, &h).code == OS_OK);

  /* stream_free NULL checks */
  TEST_CHECK(os_dac_stream_free_u16(NULL).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_dac_stream_free_dual(NULL).code == OS_INVALID_ARGUMENT);

  /* stream_alloc bounds & valid allocation */
  TEST_CHECK(os_dac_stream_alloc_u16(h, 0u, &buf_u16).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_dac_stream_alloc_u16(h, 65536u, &buf_u16).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_dac_stream_alloc_u16(h, 64u, &buf_u16).code == OS_OK && buf_u16 != NULL);
  TEST_CHECK(((uintptr_t)buf_u16 % TEST_CACHE_LINE) == 0u);

  TEST_CHECK(os_dac_stream_alloc_dual(h, 32u, &buf_dual).code == OS_OK && buf_dual != NULL);
  TEST_CHECK(((uintptr_t)buf_dual % TEST_CACHE_LINE) == 0u);

  /* Listener validation */
  memset(&lctx, 0, sizeof(lctx));
  TEST_CHECK(os_dac_stream_set_listener(h, &lctx.base, OS_DAC_EV_ALL).code == OS_INVALID_ARGUMENT);
  lctx.base.on_event = on_test_dac_event;
  TEST_CHECK(os_dac_stream_set_listener(h, &lctx.base, 1u << 10).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_dac_stream_set_listener(h, &lctx.base, OS_DAC_EV_ALL).code == OS_OK);

  /* Unreachable DTCM buffer fails deterministically with OS_DMA_UNREACHABLE */
  TEST_CHECK(os_dac_stream_start_u16(h, 0u, (const uint16_t *)g_dtcm_ram, 16u,
                                     OS_DAC_STREAM_CIRCULAR).code == OS_DMA_UNREACHABLE);

  /* Unaligned pointers fail with OS_ALIGNMENT_ERROR */
  TEST_CHECK(os_dac_stream_start_u16(h, 0u, (const uint16_t *)(g_axi_ram + 1u), 16u,
                                     OS_DAC_STREAM_CIRCULAR).code == OS_ALIGNMENT_ERROR);
  TEST_CHECK(os_dac_stream_start_dual(h, (const uint32_t *)(g_axi_ram + 2u), 16u,
                                      OS_DAC_STREAM_CIRCULAR).code == OS_ALIGNMENT_ERROR);

  /* Odd sample count in CIRCULAR fails */
  TEST_CHECK(os_dac_stream_start_u16(h, 0u, buf_u16, 15u, OS_DAC_STREAM_CIRCULAR).code ==
             OS_INVALID_ARGUMENT);

  /* Channel not in stream_channel_mask (ch1) -> OS_UNSUPPORTED; ch2 -> OS_INVALID_ARGUMENT */
  TEST_CHECK(os_dac_stream_start_u16(h, 1u, buf_u16, 16u, OS_DAC_STREAM_CIRCULAR).code ==
             OS_UNSUPPORTED);
  TEST_CHECK(os_dac_stream_start_u16(h, 2u, buf_u16, 16u, OS_DAC_STREAM_CIRCULAR).code ==
             OS_INVALID_ARGUMENT);

  /* Backend stream_start failure rolls back to IDLE */
  hw.fail_next_stream_start = true;
  TEST_CHECK(os_dac_stream_start_u16(h, 0u, buf_u16, 64u, OS_DAC_STREAM_CIRCULAR).code ==
             OS_IO_ERROR);
  TEST_CHECK(os_dac_get_state(h, &st).code == OS_OK && st.stream_state == OS_DAC_STREAM_IDLE);

  /* Start Circular u16 stream: cleans D-Cache before backend start */
  prev_clean = g_cache_clean_calls;
  TEST_CHECK(os_dac_stream_start_u16(h, 0u, buf_u16, 64u, OS_DAC_STREAM_CIRCULAR).code == OS_OK);
  TEST_CHECK(g_cache_clean_calls == prev_clean + 1u &&
             g_last_clean_addr == (uintptr_t)buf_u16 &&
             g_last_clean_len == 64u * sizeof(uint16_t));
  TEST_CHECK(hw.last_stream_channel == 0u &&
             !hw.last_stream_dual &&
             hw.last_stream_count == 64u &&
             hw.last_stream_mode == OS_DAC_STREAM_CIRCULAR);

  /* In RUNNING: write / calibrate / second stream_start -> OS_BUSY; readback works */
  TEST_CHECK(os_dac_write_raw(h, 0u, 100u).code == OS_BUSY);
  TEST_CHECK(os_dac_write_dual_raw(h, 100u, 200u).code == OS_BUSY);
  TEST_CHECK(os_dac_calibrate(h, OS_DEADLINE_INFINITE).code == OS_BUSY);
  TEST_CHECK(os_dac_stream_start_dual(h, buf_dual, 32u, OS_DAC_STREAM_ONESHOT).code == OS_BUSY);
  TEST_CHECK(os_dac_read_output_raw(h, 0u, &raw_val).code == OS_OK);

  /* commit_region cleans exact subrange and rejects out-of-bounds */
  prev_clean = g_cache_clean_calls;
  TEST_CHECK(os_dac_stream_commit_region(h, 32u, 32u).code == OS_OK);
  TEST_CHECK(g_cache_clean_calls == prev_clean + 1u &&
             g_last_clean_addr == (uintptr_t)(buf_u16 + 32u) &&
             g_last_clean_len == 32u * sizeof(uint16_t));
  TEST_CHECK(os_dac_stream_commit_region(h, 32u, 33u).code == OS_INVALID_ARGUMENT);
  TEST_CHECK(os_dac_stream_commit_region(h, 0u, 0u).code == OS_INVALID_ARGUMENT);

  /* Simulate Circular HT & TC: stays RUNNING */
  os_dac_backend_notify_stream_event(reg, OS_DAC_EV_HALF_COMPLETE);
  os_dac_backend_notify_stream_event(reg, OS_DAC_EV_COMPLETE);
  TEST_CHECK(lctx.call_count == 2u);
  TEST_CHECK(os_dac_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.stream_state == OS_DAC_STREAM_RUNNING &&
             st.stream_circular &&
             !st.stream_dual &&
             st.stream_half_count == 1u &&
             st.stream_full_count == 1u);

  /* Simulate UNDERRUN: transitions RUNNING -> HALTED */
  os_dac_backend_notify_stream_event(reg, OS_DAC_EV_UNDERRUN);
  TEST_CHECK(os_dac_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.stream_state == OS_DAC_STREAM_HALTED && st.underrun_count == 1u);

  /* In HALTED: write/calibrate/start/commit_region -> OS_BUSY,
   * readback still succeeds, stream_stop transitions to IDLE and is idempotent.
   */
  TEST_CHECK(os_dac_write_raw(h, 0u, 10u).code == OS_BUSY);
  TEST_CHECK(os_dac_calibrate(h, OS_DEADLINE_INFINITE).code == OS_BUSY);
  TEST_CHECK(os_dac_stream_commit_region(h, 0u, 16u).code == OS_BUSY);
  TEST_CHECK(os_dac_read_output_raw(h, 0u, &raw_val).code == OS_OK);
  TEST_CHECK(os_dac_stream_stop(h, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(os_dac_get_state(h, &st).code == OS_OK && st.stream_state == OS_DAC_STREAM_IDLE);

  /* Idempotent stop in IDLE does NOT invoke backend stream_stop again */
  uint32_t stops_before = hw.stream_stop_calls;
  TEST_CHECK(os_dac_stream_stop(h, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(hw.stream_stop_calls == stops_before);

  /* One-Shot Dual stream: COMPLETE transitions to HALTED, close auto-stops */
  TEST_CHECK(os_dac_stream_start_dual(h, buf_dual, 32u, OS_DAC_STREAM_ONESHOT).code == OS_OK);
  TEST_CHECK(hw.last_stream_dual && hw.last_stream_count == 32u);
  os_dac_backend_notify_stream_event(reg, OS_DAC_EV_COMPLETE);
  TEST_CHECK(os_dac_get_state(h, &st).code == OS_OK &&
             st.stream_state == OS_DAC_STREAM_HALTED &&
             !st.stream_circular &&
             st.stream_dual);

  /* Close while HALTED auto-calls stream_stop & close */
  stops_before = hw.stream_stop_calls;
  TEST_CHECK(os_dac_close(h, OS_DEADLINE_INFINITE).code == OS_OK);
  TEST_CHECK(hw.stream_stop_calls == stops_before + 1u);

  TEST_CHECK(os_dac_stream_free_u16(buf_u16).code == OS_OK);
  TEST_CHECK(os_dac_stream_free_dual(buf_dual).code == OS_OK);

  /* family_reset stops open/streaming device and calls shutdown */
  TEST_CHECK(os_dac_open_device(&desc, &h).code == OS_OK);
  TEST_CHECK(os_dac_stream_start_u16(h, 0u, (const uint16_t *)g_axi_ram, 16u,
                                     OS_DAC_STREAM_CIRCULAR).code == OS_OK);
  os_dac_family_reset();
  TEST_CHECK(hw.shutdown_calls == 1u);

  return 0;
}

/* =========================================================================
 * Test 4: Multithreaded Anti-UAF Drain & Close Rollback
 * =========================================================================
 */

typedef struct isr_thread_arg
{
  os_dac_dev *dev;
  uint32_t    events;
} isr_thread_arg;

typedef struct write_thread_arg
{
  os_dac    handle;
  os_result res;
} write_thread_arg;

#ifdef _WIN32
static DWORD WINAPI isr_notify_thread(LPVOID arg)
{
  isr_thread_arg *a = (isr_thread_arg *)arg;
  os_dac_backend_notify_stream_event(a->dev, a->events);
  return 0;
}

static DWORD WINAPI blocking_write_thread(LPVOID arg)
{
  write_thread_arg *a = (write_thread_arg *)arg;
  a->res = os_dac_write_raw(a->handle, 0u, 123u);
  return 0;
}
#else
static void *isr_notify_thread(void *arg)
{
  isr_thread_arg *a = (isr_thread_arg *)arg;
  os_dac_backend_notify_stream_event(a->dev, a->events);
  return NULL;
}

static void *blocking_write_thread(void *arg)
{
  write_thread_arg *a = (write_thread_arg *)arg;
  a->res = os_dac_write_raw(a->handle, 0u, 123u);
  return NULL;
}
#endif

static int test_concurrency_drain_and_close_rollback(void)
{
  os_dac_family_config_t cfg;
  os_dac_dev rt;
  os_device_desc desc;
  mock_dac_hw hw;
  os_dac_dev *reg;
  os_dac h = OS_DAC_INVALID;
  test_listener_ctx lctx;
  isr_thread_arg iarg;
  write_thread_arg warg;
  os_result res;

  TEST_CHECK(setup_dma_topology() == 0);
  os_dac_family_reset();

  init_mock_hw(&hw, &g_full_ops);
  TEST_CHECK(nxsem_init(&hw.write_entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&hw.write_release_sem, 0, 0) == 0);

  cfg = make_full_cfg();
  init_desc(&desc, "dac0", &cfg, &rt);
  reg = (os_dac_register_device(&desc, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
  TEST_CHECK(reg == &rt);
  TEST_CHECK(os_dac_open_device(&desc, &h).code == OS_OK);

  /* Part A: Close timeout rollback while an op is in flight */
  hw.block_in_write = true;
  warg.handle = h;
  warg.res = OS_RESULT_OK;
#ifdef _WIN32
  HANDLE wt = CreateThread(NULL, 0, blocking_write_thread, &warg, 0, NULL);
  TEST_CHECK(wt != NULL);
#else
  pthread_t wt;
  TEST_CHECK(pthread_create(&wt, NULL, blocking_write_thread, &warg) == 0);
#endif

  TEST_CHECK(nxsem_wait(&hw.write_entered_sem) == 0);

  /* Close with short deadline MUST time out and roll back cleanly */
  res = os_dac_close(h, OS_DEADLINE_MS(25));
  TEST_CHECK(res.code == OS_TIMEOUT);

  /* Release blocked write and join */
  hw.block_in_write = false;
  (void)nxsem_post(&hw.write_release_sem);
#ifdef _WIN32
  WaitForSingleObject(wt, INFINITE);
  CloseHandle(wt);
#else
  pthread_join(wt, NULL);
#endif
  TEST_CHECK(warg.res.code == OS_OK);

  /* Session MUST still be alive after rollback */
  TEST_CHECK(os_dac_write_raw(h, 0u, 456u).code == OS_OK);

  /* Part B: Double-counted ISR callback Detach->Drain anti-UAF */
  memset(&lctx, 0, sizeof(lctx));
  lctx.base.on_event = on_test_dac_event;
  lctx.block_in_cb = true;
  TEST_CHECK(nxsem_init(&lctx.entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&lctx.release_sem, 0, 0) == 0);
  TEST_CHECK(os_dac_stream_set_listener(h, &lctx.base, OS_DAC_EV_HALF_COMPLETE).code == OS_OK);
  TEST_CHECK(os_dac_stream_start_u16(h, 0u, (const uint16_t *)g_axi_ram, 16u,
                                     OS_DAC_STREAM_CIRCULAR).code == OS_OK);

  iarg.dev = reg;
  iarg.events = OS_DAC_EV_HALF_COMPLETE;
#ifdef _WIN32
  HANDLE it = CreateThread(NULL, 0, isr_notify_thread, &iarg, 0, NULL);
  TEST_CHECK(it != NULL);
#else
  pthread_t it;
  TEST_CHECK(pthread_create(&it, NULL, isr_notify_thread, &iarg) == 0);
#endif

  TEST_CHECK(nxsem_wait(&lctx.entered_sem) == 0);

  /* While ISR callback is active, close(25ms) MUST time out (double-counted!) */
  res = os_dac_close(h, OS_DEADLINE_MS(25));
  TEST_CHECK(res.code == OS_TIMEOUT);

  /* Release callback and join; then Detach->Drain and close succeed */
  (void)nxsem_post(&lctx.release_sem);
#ifdef _WIN32
  WaitForSingleObject(it, INFINITE);
  CloseHandle(it);
#else
  pthread_join(it, NULL);
#endif

  TEST_CHECK(os_dac_stream_set_listener(h, NULL, 0u).code == OS_OK);
  TEST_CHECK(os_dac_close(h, OS_DEADLINE_INFINITE).code == OS_OK);

  (void)nxsem_destroy(&lctx.entered_sem);
  (void)nxsem_destroy(&lctx.release_sem);
  (void)nxsem_destroy(&hw.write_entered_sem);
  (void)nxsem_destroy(&hw.write_release_sem);
  os_dac_family_reset();
  return 0;
}

/* =========================================================================
 * Test 5 [T-W3-DAC-1]: set_listener unblocked during calibrate + abort map
 * =========================================================================
 */

typedef struct cal_thread_arg
{
  os_dac      handle;
  os_deadline deadline;
  bool        inject_cancel;
  uint32_t    worker_hits;
  atomic_bool started;
  os_result   res;
} cal_thread_arg;

typedef struct close_thread_arg
{
  os_dac      handle;
  os_deadline deadline;
  bool        inject_cancel;
  uint32_t    worker_hits;
  atomic_bool started;
  os_result   res;
} close_thread_arg;

#ifdef _WIN32
typedef HANDLE dac_thread_t;

static DWORD WINAPI dac_cal_worker(LPVOID arg)
{
  cal_thread_arg *a = (cal_thread_arg *)arg;
  if (a->inject_cancel)
    {
      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 2u);
    }
  atomic_store(&a->started, true);
  a->res = os_dac_calibrate(a->handle, a->deadline);
  if (a->inject_cancel)
    {
      a->worker_hits = host_fault_inject_sem_wait_hits();
      host_fault_inject_reset();
    }
  return 0u;
}

static DWORD WINAPI dac_close_worker(LPVOID arg)
{
  close_thread_arg *a = (close_thread_arg *)arg;
  if (a->inject_cancel)
    {
      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 2u);
    }
  atomic_store(&a->started, true);
  a->res = os_dac_close(a->handle, a->deadline);
  if (a->inject_cancel)
    {
      a->worker_hits = host_fault_inject_sem_wait_hits();
      host_fault_inject_reset();
    }
  return 0u;
}

static bool dac_thread_start(dac_thread_t *t, LPTHREAD_START_ROUTINE fn, void *arg)
{
  *t = CreateThread(NULL, 0u, fn, arg, 0u, NULL);
  return *t != NULL;
}

static void dac_thread_join(dac_thread_t t)
{
  (void)WaitForSingleObject(t, INFINITE);
  CloseHandle(t);
}
#else
typedef pthread_t dac_thread_t;

static void *dac_cal_worker(void *arg)
{
  cal_thread_arg *a = (cal_thread_arg *)arg;
  if (a->inject_cancel)
    {
      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 2u);
    }
  atomic_store(&a->started, true);
  a->res = os_dac_calibrate(a->handle, a->deadline);
  if (a->inject_cancel)
    {
      a->worker_hits = host_fault_inject_sem_wait_hits();
      host_fault_inject_reset();
    }
  return NULL;
}

static void *dac_close_worker(void *arg)
{
  close_thread_arg *a = (close_thread_arg *)arg;
  if (a->inject_cancel)
    {
      host_fault_inject_reset();
      host_fault_inject_sem_wait_err(-ECANCELED, 2u);
    }
  atomic_store(&a->started, true);
  a->res = os_dac_close(a->handle, a->deadline);
  if (a->inject_cancel)
    {
      a->worker_hits = host_fault_inject_sem_wait_hits();
      host_fault_inject_reset();
    }
  return NULL;
}

static bool dac_thread_start(dac_thread_t *t, void *(*fn)(void *), void *arg)
{
  return pthread_create(t, NULL, fn, arg) == 0;
}

static void dac_thread_join(dac_thread_t t)
{
  (void)pthread_join(t, NULL);
}
#endif

static int test_w3_dac_1_listener_unblocked_and_cal_abort(void)
{
  os_dac_family_config_t cfg;
  os_dac_dev rt;
  os_device_desc desc;
  mock_dac_hw hw;
  os_dac h = OS_DAC_INVALID;
  os_dac_state st;
  test_listener_ctx lctx;
  cal_thread_arg carg;
  write_thread_arg warg;
  dac_thread_t ct;
  dac_thread_t wt;

  TEST_CHECK(setup_dma_topology() == 0);
  os_dac_family_reset();
  init_mock_hw(&hw, &g_full_ops);
  TEST_CHECK(nxsem_init(&hw.cal_entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&hw.cal_release_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&hw.write_entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&hw.write_release_sem, 0, 0) == 0);

  cfg = make_full_cfg();
  init_desc(&desc, "dac_w3_1", &cfg, &rt);
  TEST_CHECK(os_dac_register_device(&desc, &hw.base).code == OS_OK && hw.base.owner == &rt);
  TEST_CHECK(os_dac_open_device(&desc, &h).code == OS_OK);

  memset(&lctx, 0, sizeof(lctx));
  lctx.base.on_event = on_test_dac_event;
  TEST_CHECK(os_dac_stream_set_listener(h, &lctx.base, OS_DAC_EV_COMPLETE).code == OS_OK);

  /* Part A: calibrate holds ctrl_lock; set_listener must NOT block on it */
  hw.block_in_cal = true;
  hw.fail_next_cal = true;
  hw.cal_err = (os_result){ OS_TIMEOUT, 0u, 0u, (uint32_t)OS_DAC_ERR_CALIBRATE_FAIL };
  memset(&carg, 0, sizeof(carg));
  carg.handle = h;
  carg.deadline = OS_DEADLINE_MS(5000);
  TEST_CHECK(dac_thread_start(&ct, dac_cal_worker, &carg));
  TEST_CHECK(nxsem_wait(&hw.cal_entered_sem) == 0);

  TEST_CHECK(os_dac_stream_set_listener(h, NULL, 0u).code == OS_OK);
  TEST_CHECK(os_dac_stream_set_listener(h, &lctx.base, OS_DAC_EV_HALF_COMPLETE).code == OS_OK);
  TEST_CHECK(os_dac_stream_set_listener(h, &lctx.base, 0u).code == OS_OK);

  /* Part B: abort while calibrate_channel fails with OS_TIMEOUT -> OS_CANCELLED */
  TEST_CHECK(os_dac_abort(h).code == OS_OK);
  hw.block_in_cal = false;
  (void)nxsem_post(&hw.cal_release_sem);
  dac_thread_join(ct);
  TEST_CHECK(carg.res.code == OS_CANCELLED && carg.res.domain == OS_DOMAIN_DAC);

  /* Part C: abort during ctrl_lock wait under TLS -ECANCELED fault injection */
  hw.block_in_write = true;
  warg.handle = h;
  warg.res = OS_RESULT_OK;
  TEST_CHECK(dac_thread_start(&wt, blocking_write_thread, &warg));
  TEST_CHECK(nxsem_wait(&hw.write_entered_sem) == 0);

  memset(&carg, 0, sizeof(carg));
  carg.handle = h;
  carg.deadline = OS_DEADLINE_MS(200);
  carg.inject_cancel = true;
  TEST_CHECK(os_dac_abort(h).code == OS_OK);
  TEST_CHECK(dac_thread_start(&ct, dac_cal_worker, &carg));
  dac_thread_join(ct);
  TEST_CHECK(carg.worker_hits > 0u);
  TEST_CHECK(carg.res.code != OS_OK && carg.res.domain == OS_DOMAIN_DAC);

  /* Also verify ctrl_lock OS_TIMEOUT after abort maps directly to OS_CANCELLED */
  memset(&carg, 0, sizeof(carg));
  carg.handle = h;
  carg.deadline = OS_DEADLINE_MS(150);
  TEST_CHECK(dac_thread_start(&ct, dac_cal_worker, &carg));
  while (!atomic_load(&carg.started))
    {
    }
#ifdef _WIN32
  Sleep(15u);
#else
  struct timespec ts = { 0, 15000000L };
  (void)nanosleep(&ts, NULL);
#endif
  TEST_CHECK(os_dac_abort(h).code == OS_OK);
  dac_thread_join(ct);
  TEST_CHECK(carg.res.code == OS_CANCELLED && carg.res.domain == OS_DOMAIN_DAC);

  hw.block_in_write = false;
  (void)nxsem_post(&hw.write_release_sem);
  dac_thread_join(wt);
  TEST_CHECK(warg.res.code == OS_OK);

  /* Part D: single buffered channel aborted inside calibrate_channel -> OS_CANCELLED */
  TEST_CHECK(os_dac_close(h, OS_DEADLINE_INFINITE).code == OS_OK);
  cfg.output_modes_packed = pack_modes2(OS_DAC_OUTPUT_BUFFERED,
                                        OS_DAC_OUTPUT_UNBUFFERED);
  hw.persisted_cal_mask = 0u;
  hw.calibrated_channels_mask = 0u;
  TEST_CHECK(os_dac_register_device(&desc, &hw.base).code == OS_OK && hw.base.owner == &rt);
  TEST_CHECK(os_dac_open_device(&desc, &h).code == OS_OK);
  hw.abort_after_first_cal = true;
  hw.abort_target_handle = h;
  TEST_CHECK(os_dac_calibrate(h, OS_DEADLINE_INFINITE).code == OS_CANCELLED);
  TEST_CHECK(os_dac_get_state(h, &st).code == OS_OK);
  TEST_CHECK(st.calibrated_mask == 0x01u && st.calibration_count == 0u);

  TEST_CHECK(os_dac_close(h, OS_DEADLINE_INFINITE).code == OS_OK);
  (void)nxsem_destroy(&hw.cal_entered_sem);
  (void)nxsem_destroy(&hw.cal_release_sem);
  (void)nxsem_destroy(&hw.write_entered_sem);
  (void)nxsem_destroy(&hw.write_release_sem);
  os_dac_family_reset();
  return 0;
}

/* =========================================================================
 * Test 6 [T-W3-DAC-2]: Concurrent op/close vs reset + notify telemetry gate
 * =========================================================================
 */

typedef struct dac_op_churn_arg
{
  os_dac          handle;
  os_device_desc *desc;
  os_dac_backend *alt_hw;
  atomic_bool     allow_rereg;
  atomic_bool     rereg_unexpected_ok;
  atomic_bool     stop;
} dac_op_churn_arg;

#ifdef _WIN32
static DWORD WINAPI dac_op_churn_worker(LPVOID arg)
#else
static void *dac_op_churn_worker(void *arg)
#endif
{
  dac_op_churn_arg *a = (dac_op_churn_arg *)arg;
  os_dac_state st;

  while (!atomic_load(&a->stop))
    {
      (void)os_dac_get_state(a->handle, &st);
      (void)os_dac_abort(a->handle);
      if (atomic_load(&a->allow_rereg))
        {
          if (os_dac_register_device(a->desc, a->alt_hw).code == OS_OK)
            {
              atomic_store(&a->rereg_unexpected_ok, true);
            }
        }
    }

#ifdef _WIN32
  return 0u;
#else
  return NULL;
#endif
}

static int test_w3_dac_2_reset_race_and_notify_gate(void)
{
  os_dac_family_config_t cfg;
  os_dac_dev rt;
  os_device_desc desc;
  mock_dac_hw hw;
  mock_dac_hw alt_hw;
  os_dac_dev *reg;
  os_dac h = OS_DAC_INVALID;
  os_dac_state st;
  test_listener_ctx lctx;
  uint32_t iter;
  uint32_t total_worker_hits = 0u;

  TEST_CHECK(setup_dma_topology() == 0);
  os_dac_family_reset();

  /* Part A: notify_stream_event gated when closed / closing / reset */
  init_mock_hw(&hw, &g_full_ops);
  TEST_CHECK(nxsem_init(&hw.write_entered_sem, 0, 0) == 0);
  TEST_CHECK(nxsem_init(&hw.write_release_sem, 0, 0) == 0);
  cfg = make_full_cfg();
  init_desc(&desc, "dac_w3_2a", &cfg, &rt);
  reg = (os_dac_register_device(&desc, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
  TEST_CHECK(reg == &rt);

  /* Closed: must NOT pollute counters or stream_state */
  os_dac_backend_notify_stream_event(reg, OS_DAC_EV_ALL);
  TEST_CHECK(rt.stream_half_count == 0u &&
             rt.stream_full_count == 0u &&
             rt.underrun_count == 0u &&
             rt.dma_error_count == 0u &&
             rt.stream_state == (uint8_t)OS_DAC_STREAM_IDLE);

  /* Closing: hold active write, start close, fire notify -> ignored */
  TEST_CHECK(os_dac_open_device(&desc, &h).code == OS_OK);
  memset(&lctx, 0, sizeof(lctx));
  lctx.base.on_event = on_test_dac_event;
  TEST_CHECK(os_dac_stream_set_listener(h, &lctx.base, OS_DAC_EV_ALL).code == OS_OK);

  {
    write_thread_arg warg;
    close_thread_arg cctx;
    dac_thread_t wt;
    dac_thread_t ct;

    hw.block_in_write = true;
    warg.handle = h;
    warg.res = OS_RESULT_OK;
    TEST_CHECK(dac_thread_start(&wt, blocking_write_thread, &warg));
    TEST_CHECK(nxsem_wait(&hw.write_entered_sem) == 0);

    memset(&cctx, 0, sizeof(cctx));
    cctx.handle = h;
    cctx.deadline = OS_DEADLINE_MS(2000);
    TEST_CHECK(dac_thread_start(&ct, dac_close_worker, &cctx));
    while (!atomic_load(&cctx.started))
      {
      }
    /* Wait briefly for close to transition session to CLOSING */
    while (os_dac_abort(h).code == OS_OK)
      {
      }

    os_dac_backend_notify_stream_event(reg, OS_DAC_EV_ALL);
    TEST_CHECK(rt.stream_half_count == 0u &&
               rt.stream_full_count == 0u &&
               rt.underrun_count == 0u &&
               rt.dma_error_count == 0u &&
               lctx.call_count == 0u);

    hw.block_in_write = false;
    (void)nxsem_post(&hw.write_release_sem);
    dac_thread_join(ct);
    dac_thread_join(wt);
    TEST_CHECK(cctx.res.code == OS_OK);
  }

  /* After reset: safe no-op */
  os_dac_family_reset();
  os_dac_backend_notify_stream_event(reg, OS_DAC_EV_ALL);
  TEST_CHECK(rt.stream_half_count == 0u && rt.dma_error_count == 0u);
  (void)nxsem_destroy(&hw.write_entered_sem);
  (void)nxsem_destroy(&hw.write_release_sem);

  /* Part B: 16 iterations racing acquire_op + rereg + -ECANCELED close vs reset */
  for (iter = 0u; iter < 16u; iter++)
    {
      write_thread_arg warg;
      close_thread_arg cctx;
      dac_op_churn_arg churn;
      dac_thread_t wt;
      dac_thread_t ct;
      dac_thread_t ot;

      init_mock_hw(&hw, &g_full_ops);
      init_mock_hw(&alt_hw, &g_full_ops);
      TEST_CHECK(nxsem_init(&hw.write_entered_sem, 0, 0) == 0);
      TEST_CHECK(nxsem_init(&hw.write_release_sem, 0, 0) == 0);
      init_desc(&desc, "dac_w3_2b", &cfg, &rt);
      reg = (os_dac_register_device(&desc, &hw.base).code == OS_OK) ? hw.base.owner : NULL;
      TEST_CHECK(reg == &rt);
      TEST_CHECK(os_dac_open_device(&desc, &h).code == OS_OK);

      hw.block_in_write = true;
      warg.handle = h;
      warg.res = OS_RESULT_OK;
      TEST_CHECK(dac_thread_start(&wt, blocking_write_thread, &warg));
      TEST_CHECK(nxsem_wait(&hw.write_entered_sem) == 0);

      memset(&churn, 0, sizeof(churn));
      churn.handle = h;
      churn.desc = &desc;
      churn.alt_hw = &alt_hw.base;
      atomic_store(&churn.allow_rereg, true);
      TEST_CHECK(dac_thread_start(&ot, dac_op_churn_worker, &churn));

      memset(&cctx, 0, sizeof(cctx));
      cctx.handle = h;
      cctx.deadline = OS_DEADLINE_MS(200);
      cctx.inject_cancel = true;
      TEST_CHECK(dac_thread_start(&ct, dac_close_worker, &cctx));
      while (!atomic_load(&cctx.started))
        {
        }

      dac_thread_join(ct);
      total_worker_hits += cctx.worker_hits;

      /* Stop rereg probes right before family_reset completes so ot cannot
       * re-register alt_hw onto stack-local rt after reset clears initialized.
       */
      atomic_store(&churn.allow_rereg, false);
      hw.block_in_write = false;
      (void)nxsem_post(&hw.write_release_sem);
      os_dac_family_reset();
      atomic_store(&churn.stop, true);
      dac_thread_join(ot);
      dac_thread_join(wt);

      TEST_CHECK(!atomic_load(&churn.rereg_unexpected_ok));
      TEST_CHECK(hw.open_calls == 1u && hw.close_calls == 1u);
      TEST_CHECK(alt_hw.open_calls == 0u && alt_hw.close_calls == 0u);
      TEST_CHECK(os_dac_get_state(h, &st).code == OS_NOT_FOUND);
      os_dac_family_reset();
      (void)nxsem_destroy(&hw.write_entered_sem);
      (void)nxsem_destroy(&hw.write_release_sem);
    }

  TEST_CHECK(total_worker_hits > 0u);
  os_dac_family_reset();
  return 0;
}

typedef struct v3_dac_mock
{
  os_dac_backend base;
  bool           fail_stop;
  bool           fail_close;
  uint32_t       stop_calls;
  uint32_t       close_calls;
  uint32_t       shutdown_calls;
} v3_dac_mock;

typedef struct v3_dac_listener_spy
{
  os_dac_listener base;
  uint32_t        events;
} v3_dac_listener_spy;

static void v3_dac_on_event(os_dac_listener *self, uint32_t events)
{
  v3_dac_listener_spy *spy = OS_CONTAINER_OF(self, v3_dac_listener_spy, base);
  spy->events |= events;
}

static os_result v3_dac_open(os_dac_backend *hw, uint8_t *out_cal)
{
  (void)hw;
  *out_cal = 0u;
  return OS_RESULT_OK;
}

static os_result v3_dac_close(os_dac_backend *hw, os_deadline dl)
{
  v3_dac_mock *m = OS_CONTAINER_OF(hw, v3_dac_mock, base);
  (void)dl;
  m->close_calls++;
  return m->fail_close
           ? (os_result){ OS_IO_ERROR, 0u, 0u, 0x55u }
           : OS_RESULT_OK;
}

static os_result v3_dac_shutdown(os_dac_backend *hw)
{
  v3_dac_mock *m = OS_CONTAINER_OF(hw, v3_dac_mock, base);
  m->shutdown_calls++;
  return OS_RESULT_OK;
}

static os_result v3_dac_write_raw(os_dac_backend *hw, uint8_t ch, uint32_t code)
{
  (void)hw;
  (void)ch;
  (void)code;
  return OS_RESULT_OK;
}

static os_result v3_dac_stream_start(os_dac_backend *hw, uint8_t ch, bool dual,
                                     uintptr_t bus, uint32_t cnt,
                                     os_dac_stream_mode mode)
{
  (void)hw;
  (void)ch;
  (void)dual;
  (void)bus;
  (void)cnt;
  (void)mode;
  return OS_RESULT_OK;
}

static os_result v3_dac_stream_stop(os_dac_backend *hw, os_deadline dl)
{
  v3_dac_mock *m = OS_CONTAINER_OF(hw, v3_dac_mock, base);
  (void)dl;
  m->stop_calls++;
  return m->fail_stop
           ? (os_result){ OS_IO_ERROR, 0u, 0u, 0x44u }
           : OS_RESULT_OK;
}

static int test_v3_dac_regressions(void)
{
  static const os_dac_backend_ops k_ops =
  {
    .open         = v3_dac_open,
    .close        = v3_dac_close,
    .write_raw    = v3_dac_write_raw,
    .stream_start = v3_dac_stream_start,
    .stream_stop  = v3_dac_stream_stop,
    .shutdown     = v3_dac_shutdown
  };
  os_dac_family_config_t cfg;
  os_dac_dev rt1;
  os_dac_dev rt2;
  os_device_desc d1;
  os_device_desc d2;
  v3_dac_mock hw;
  os_dac h = OS_DAC_INVALID;
  uint16_t *buf = NULL;
  os_dac_state st;

  TEST_CHECK(setup_dma_topology() == 0);
  os_dac_family_reset();
  memset(&hw, 0, sizeof(hw));
  hw.base.ops = &k_ops;
  memset(&cfg, 0, sizeof(cfg));
  cfg.resolution_bits = 12u;
  cfg.channel_count = 1u;
  cfg.full_scale_code = 4095u;
  cfg.vref_mv = 3300u;
  cfg.stream_sample_hz = 48000u;
  cfg.caps = OS_DAC_CAP_DMA_STREAM;
  cfg.output_modes_packed = (uint32_t)OS_DAC_OUTPUT_BUFFERED;
  cfg.dma_master_id = TEST_MASTER_DMA1;
  cfg.stream_channel_mask = 0x01u;
  cfg.max_stream_samples = 64u;
  init_desc(&d1, "v3_dac1", &cfg, &rt1);
  init_desc(&d2, "v3_dac2", &cfg, &rt2);

  /* Duplicate hw->owner rejected with OS_BUSY */
  TEST_CHECK(os_dac_register_device(&d1, &hw.base).code == OS_OK);
  TEST_CHECK(os_dac_register_device(&d2, &hw.base).code == OS_BUSY);
  TEST_CHECK(os_dac_open_device(&d1, &h).code == OS_OK);

  /* C3-P2-4(a): delayed ISR while OPEN and stream IDLE is ignored */
  os_dac_backend_notify_stream_event(hw.base.owner, OS_DAC_EV_ALL);
  TEST_CHECK(os_dac_get_state(h, &st).code == OS_OK &&
             st.stream_state == OS_DAC_STREAM_IDLE &&
             st.stream_half_count == 0u && st.underrun_count == 0u &&
             st.dma_error_count == 0u);

  /* C3-P1-3: failing stream_stop preserves stream_state until retry succeeds */
  TEST_CHECK(os_dac_stream_alloc_u16(h, 32u, &buf).code == OS_OK);
  TEST_CHECK(os_dac_stream_start_u16(h, 0u, buf, 32u,
                                     OS_DAC_STREAM_CIRCULAR).code == OS_OK);
  hw.fail_stop = true;
  TEST_CHECK(os_dac_stream_stop(h, OS_DEADLINE_MS(100)).code == OS_IO_ERROR);
  TEST_CHECK(os_dac_get_state(h, &st).code == OS_OK &&
             st.stream_state == OS_DAC_STREAM_RUNNING);
  hw.fail_stop = false;
  TEST_CHECK(os_dac_stream_stop(h, OS_DEADLINE_MS(100)).code == OS_OK);
  TEST_CHECK(os_dac_get_state(h, &st).code == OS_OK &&
             st.stream_state == OS_DAC_STREAM_IDLE);

  /* D5: fail-closed close() preserves stream/listener and blocks reopen */
  {
    v3_dac_listener_spy spy;
    os_dac h2 = OS_DAC_INVALID;

    memset(&spy, 0, sizeof(spy));
    spy.base.on_event = v3_dac_on_event;
    TEST_CHECK(os_dac_stream_set_listener(h, &spy.base, OS_DAC_EV_ALL).code ==
               OS_OK);
    TEST_CHECK(os_dac_stream_start_u16(h, 0u, buf, 32u,
                                       OS_DAC_STREAM_CIRCULAR).code == OS_OK);

    /* Case 1: stream_stop fails inside os_dac_close */
    hw.fail_stop = true;
    TEST_CHECK(os_dac_close(h, OS_DEADLINE_MS(100)).code == OS_IO_ERROR);
    TEST_CHECK(os_dac_open_device(&d1, &h2).code == OS_BUSY);
    TEST_CHECK(os_dac_get_state(h, &st).code == OS_OK &&
               st.stream_state == OS_DAC_STREAM_RUNNING);
    os_dac_backend_notify_stream_event(hw.base.owner, OS_DAC_EV_HALF_COMPLETE);
    TEST_CHECK((spy.events & OS_DAC_EV_HALF_COMPLETE) != 0u);

    /* Case 2 (C7): stream_stop succeeds, hw->ops->close fails -> stream_state
     * is immediately cleared to IDLE (ignoring stale stream ISRs), session
     * stays open blocking reopen, and retry close skips stream_stop().
     */
    hw.fail_stop = false;
    hw.fail_close = true;
    hw.stop_calls = 0u;
    spy.events = 0u;
    TEST_CHECK(os_dac_close(h, OS_DEADLINE_MS(100)).code == OS_IO_ERROR);
    TEST_CHECK(hw.stop_calls == 1u);
    TEST_CHECK(os_dac_open_device(&d1, &h2).code == OS_BUSY);
    TEST_CHECK(os_dac_get_state(h, &st).code == OS_OK &&
               st.stream_state == OS_DAC_STREAM_IDLE);
    os_dac_backend_notify_stream_event(hw.base.owner, OS_DAC_EV_COMPLETE);
    TEST_CHECK(spy.events == 0u);

    /* Case 3: retry close succeeds without re-invoking stream_stop, old handle invalid */
    hw.fail_close = false;
    TEST_CHECK(os_dac_close(h, OS_DEADLINE_MS(100)).code == OS_OK);
    TEST_CHECK(hw.stop_calls == 1u);
    TEST_CHECK(os_dac_get_state(h, &st).code == OS_NOT_FOUND);
    TEST_CHECK(os_dac_open_device(&d1, &h2).code == OS_OK);
    TEST_CHECK(os_dac_close(h2, OS_DEADLINE_MS(100)).code == OS_OK);

    /* [F8 + C-Q1] dac_reset_pass2() fail-closed gating & sticky quarantine:
     * (a) stream_stop() fails -> neither close() nor shutdown() is called,
     *     hw->owner is retained, and re-registration is rejected with OS_BUSY.
     */
    TEST_CHECK(os_dac_open_device(&d1, &h2).code == OS_OK);
    TEST_CHECK(os_dac_stream_start_u16(h2, 0u, buf, 32u,
                                       OS_DAC_STREAM_CIRCULAR).code == OS_OK);
    hw.fail_stop = true;
    hw.fail_close = false;
    hw.stop_calls = 0u;
    hw.close_calls = 0u;
    hw.shutdown_calls = 0u;
    os_dac_family_reset();
    TEST_CHECK(hw.stop_calls == 1u && hw.close_calls == 0u &&
               hw.shutdown_calls == 0u);
    TEST_CHECK(hw.base.owner == &rt1);
    TEST_CHECK(os_dac_register_device(&d1, &hw.base).code == OS_BUSY);
    TEST_CHECK(os_dac_register_device(&d2, &hw.base).code == OS_BUSY);

    /* (b) stream_stop() succeeds, close() fails -> shutdown() is NOT called,
     *     hw->owner retained and slot quarantined.
     */
    memset(&rt1, 0, sizeof(rt1));
    hw.base.owner = NULL;
    hw.fail_stop = false;
    hw.fail_close = true;
    hw.stop_calls = 0u;
    hw.close_calls = 0u;
    hw.shutdown_calls = 0u;
    TEST_CHECK(os_dac_register_device(&d1, &hw.base).code == OS_OK);
    TEST_CHECK(os_dac_open_device(&d1, &h2).code == OS_OK);
    TEST_CHECK(os_dac_stream_start_u16(h2, 0u, buf, 32u,
                                       OS_DAC_STREAM_CIRCULAR).code == OS_OK);
    os_dac_family_reset();
    TEST_CHECK(hw.stop_calls == 1u && hw.close_calls == 1u &&
               hw.shutdown_calls == 0u);
    TEST_CHECK(hw.base.owner == &rt1);
    TEST_CHECK(os_dac_register_device(&d1, &hw.base).code == OS_BUSY);
    TEST_CHECK(os_dac_register_device(&d2, &hw.base).code == OS_BUSY);
  }

  TEST_CHECK(os_dac_stream_free_u16(buf).code == OS_OK);
  os_dac_family_reset();
  return 0;
}

int main(void)
{
  if (test_register_fail_closed() != 0)
    {
      return 1;
    }

  if (test_core_ops_and_isr_matrix() != 0)
    {
      return 1;
    }

  if (test_dma_streaming_and_states() != 0)
    {
      return 1;
    }

  if (test_concurrency_drain_and_close_rollback() != 0)
    {
      return 1;
    }

  if (test_w3_dac_1_listener_unblocked_and_cal_abort() != 0)
    {
      return 1;
    }

  if (test_w3_dac_2_reset_race_and_notify_gate() != 0)
    {
      return 1;
    }

  if (test_v3_dac_regressions() != 0)
    {
      return 1;
    }

  printf("PASS: test_dac_family\n");
  return 0;
}
