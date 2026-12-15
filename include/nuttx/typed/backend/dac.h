#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_DAC_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_DAC_H

#include <nuttx/typed/dac.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_dac_dev     os_dac_dev;
typedef struct os_dac_backend os_dac_backend;

/* Decoded from board.dtb family-config (exact 28 B, zero padding on 32-bit & 64-bit) */
typedef struct os_dac_family_config_t
{
  uint32_t full_scale_code;     /*  0.. 3 */
  uint32_t vref_mv;             /*  4.. 7 */
  uint32_t stream_sample_hz;    /*  8..11 */
  uint32_t max_stream_samples;  /* 12..15 */
  uint32_t caps;                /* 16..19 */
  uint32_t output_modes_packed; /* 20..23: byte i = (output_modes_packed >> (i*8u)) & 0xFFu */
  uint8_t  resolution_bits;     /* 24 */
  uint8_t  channel_count;       /* 25 */
  uint8_t  stream_channel_mask; /* 26 */
  uint8_t  dma_master_id;       /* 27: 0 when DMA streaming is not configured */
} os_dac_family_config_t;

_Static_assert(sizeof(os_dac_family_config_t) == 28u,
               "os_dac_family_config_t must be 28 bytes");

static inline uint8_t os_dac_unpack_output_mode(uint32_t packed, uint8_t ch)
{
  return ch < OS_DAC_MAX_CHANNELS
           ? (uint8_t)((packed >> ((uint32_t)ch * 8u)) & 0xFFu)
           : 0u;
}

typedef struct os_dac_backend_ops
{
  /* Required: exclusive session hardware power-up / clock-park teardown.
   * open() reports hardware-persisted calibration bitmask in *out_calibrated_mask (may be 0).
   * SMP Backend IRQ-Quiesce Contract (see platform.h): close(), stream_stop(),
   * and shutdown() (thread context only) MUST mask affected hardware/DMA IRQ
   * source(s) and invoke os_device_irq_synchronize_all(dev) before returning.
   */
  os_result (*open)(os_dac_backend *hw, uint8_t *out_calibrated_mask);
  os_result (*close)(os_dac_backend *hw, os_deadline deadline);

  /* Required: single-shot immediate write (serialized under ctrl_lock, stream IDLE) */
  os_result (*write_raw)(os_dac_backend *hw, uint8_t channel, uint32_t raw_code);

  /* Optional: hardware-atomic simultaneous dual-channel write (required iff OS_DAC_CAP_DUAL_SYNC) */
  os_result (*write_dual_raw)(os_dac_backend *hw, uint32_t raw0, uint32_t raw1);

  /* Optional: live output register readback (required iff OS_DAC_CAP_READBACK) */
  os_result (*read_output_raw)(os_dac_backend *hw,
                               uint8_t channel,
                               uint32_t *out_raw);

  /* Optional: per-channel hardware output-buffer offset self-calibration
   * (required iff OS_DAC_CAP_SELF_CALIBRATE).
   * Core iterates only OS_DAC_OUTPUT_BUFFERED channels and checks abort_seq between channels.
   * Backend MUST re-verify output_mode == OS_DAC_OUTPUT_BUFFERED as defense-in-depth,
   * persist user trimming, re-enable the channel, and wait tWAKEUP before returning.
   */
  os_result (*calibrate_channel)(os_dac_backend *hw,
                                 uint8_t channel,
                                 os_deadline deadline);

  /* Optional: DMA waveform streaming (required iff OS_DAC_CAP_DMA_STREAM).
   * bus_addr has already been verified DMA-reachable and D-Cache cleaned by core.
   * dual == false: 16-bit elements to logical channel; dual == true: 32-bit packed frames.
   */
  os_result (*stream_start)(os_dac_backend *hw,
                            uint8_t channel,
                            bool dual,
                            uintptr_t bus_addr,
                            uint32_t count,
                            os_dac_stream_mode mode);
  os_result (*stream_stop)(os_dac_backend *hw, os_deadline deadline);

  /* Optional: platform reset / teardown hook */
  os_result (*shutdown)(os_dac_backend *hw);
} os_dac_backend_ops;

struct os_dac_backend
{
  const os_dac_backend_ops *ops;
  os_dac_dev               *owner;
};

os_result os_dac_register_device(const os_device_desc *dev,
                                 os_dac_backend *hw);
void os_dac_family_reset(void);

/* ISR-safe backend notification for HT / TC / UNDERRUN / DMA_ERROR events */
void os_dac_backend_notify_stream_event(os_dac_dev *dev, uint32_t events);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_DAC_H */
