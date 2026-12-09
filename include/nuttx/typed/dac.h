#ifndef __INCLUDE_NUTTX_TYPED_DAC_H
#define __INCLUDE_NUTTX_TYPED_DAC_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

/* Value-typed generational exclusive session handle (4 B) */
typedef struct os_dac
{
  uint32_t v; /* (generation << 16) | slot */
} os_dac;

_Static_assert(sizeof(os_dac) == 4u, "os_dac handle must be 4 bytes");
#define OS_DAC_INVALID ((os_dac){ 0u })

typedef struct os_dac_alias
{
  const char *name;
  bool        optional;
} os_dac_alias;

#define OS_DAC_MAX_CHANNELS 4u

typedef enum os_dac_output_mode
{
  OS_DAC_OUTPUT_BUFFERED             = 0u, /* External pin with unity-gain output buffer */
  OS_DAC_OUTPUT_UNBUFFERED           = 1u, /* External pin without buffer (rail-to-rail, high-Z) */
  OS_DAC_OUTPUT_INTERNAL_ONLY        = 2u, /* On-chip analog routing only (external pin disconnected) */
  OS_DAC_OUTPUT_INTERNAL_SAMPLE_HOLD = 3u  /* Low-power on-chip sample-and-hold mode */
} os_dac_output_mode;

typedef enum os_dac_stream_mode
{
  OS_DAC_STREAM_ONESHOT  = 0u, /* Transfer N samples/frames once and hold final output code */
  OS_DAC_STREAM_CIRCULAR = 1u  /* Loop N (even, >= 2) samples/frames continuously with HT/TC */
} os_dac_stream_mode;

typedef enum os_dac_stream_state
{
  OS_DAC_STREAM_IDLE    = 0u, /* Stream idle; single-shot writes, calibrate, and stream_start allowed */
  OS_DAC_STREAM_RUNNING = 1u, /* DMA stream running; stream_commit_region allowed */
  OS_DAC_STREAM_HALTED  = 2u  /* Stream ended/faulted in ISR; call os_dac_stream_stop() to return to IDLE */
} os_dac_stream_state;

typedef enum os_dac_caps
{
  OS_DAC_CAP_NONE            = 0u,
  OS_DAC_CAP_READBACK        = 1u << 0, /* Hardware live output register readback */
  OS_DAC_CAP_DUAL_SYNC       = 1u << 1, /* Simultaneous atomic dual-channel write */
  OS_DAC_CAP_SELF_CALIBRATE  = 1u << 2, /* Hardware output-buffer offset self-calibration */
  OS_DAC_CAP_DMA_STREAM      = 1u << 3, /* Hardware-triggered DMA waveform streaming */
  OS_DAC_CAP_DUAL_STREAM     = 1u << 4, /* Simultaneous dual-channel packed DMA streaming */
  OS_DAC_CAP_UNDERRUN_DETECT = 1u << 5  /* Hardware DMA underrun interrupt & telemetry */
} os_dac_caps;

typedef enum os_dac_event_mask
{
  OS_DAC_EV_HALF_COMPLETE = 1u << 0, /* First half [0 .. N/2) consumed; safe to refill */
  OS_DAC_EV_COMPLETE      = 1u << 1, /* Second half [N/2 .. N) consumed, or one-shot done */
  OS_DAC_EV_UNDERRUN      = 1u << 2, /* Hardware DMA underrun detected; stream transitioned to HALTED */
  OS_DAC_EV_DMA_ERROR     = 1u << 3  /* Bus/DMA transfer error detected; stream transitioned to HALTED */
} os_dac_event_mask;

#define OS_DAC_EV_ALL \
  (OS_DAC_EV_HALF_COMPLETE | OS_DAC_EV_COMPLETE | \
   OS_DAC_EV_UNDERRUN | OS_DAC_EV_DMA_ERROR)

typedef enum os_dac_error_detail
{
  OS_DAC_ERR_NONE           = 0u,
  OS_DAC_ERR_UNDERRUN       = 1u, /* Hardware DMA underrun flag asserted */
  OS_DAC_ERR_DMA_ERROR      = 2u, /* DMA bus or direct-mode transfer error */
  OS_DAC_ERR_CALIBRATE_FAIL = 3u, /* Hardware self-calibration failed or timed out */
  OS_DAC_ERR_TRIGGER_FAULT  = 4u, /* Hardware trigger timer failed to start/stop */
  OS_DAC_ERR_SH_CLOCK_FAULT = 5u, /* Sample-and-hold low-power clock unavailable or timed out */
  OS_DAC_ERR_HW_FAULT       = 6u  /* Peripheral configuration or state error */
} os_dac_error_detail;

static inline os_dac_error_detail os_dac_result_detail(os_result res)
{
  return res.domain == OS_DOMAIN_DAC
           ? (os_dac_error_detail)res.detail
           : OS_DAC_ERR_NONE;
}

/* Pack two right-aligned <= 16-bit logical channel codes into one 32-bit dual-stream frame:
 * bits [15:0]  = logical channel 0 code,
 * bits [31:16] = logical channel 1 code.
 */
static inline uint32_t os_dac_pack_dual_u16(uint16_t ch0_code,
                                            uint16_t ch1_code)
{
  return ((uint32_t)ch1_code << 16) | (uint32_t)ch0_code;
}

/* Convenience wrapper masking two 12-bit logical channel codes to [0..4095] */
static inline uint32_t os_dac_pack_dual_12b(uint16_t ch0_code,
                                            uint16_t ch1_code)
{
  return os_dac_pack_dual_u16((uint16_t)(ch0_code & UINT16_C(0x0FFF)),
                              (uint16_t)(ch1_code & UINT16_C(0x0FFF)));
}

/* Zero-thread intrusive ISR event listener (MUST NOT block inside on_event) */
typedef struct os_dac_listener
{
  void (*on_event)(struct os_dac_listener *self, uint32_t events);
} os_dac_listener;

/* Immutable static hardware capability & topology snapshot (exact 28 B, zero padding) */
typedef struct os_dac_info
{
  uint32_t caps;                              /* Bitmask of os_dac_caps */
  uint32_t full_scale_code;                   /* Max raw code (e.g. 4095 for 12-bit) */
  uint32_t vref_mv;                           /* Nominal VREF+ in millivolts (e.g. 3300) */
  uint32_t stream_sample_hz;                  /* Hardware trigger rate in Hz (0 if no DMA) */
  uint32_t max_stream_samples;                /* Max samples/frames per DMA cycle (0 if no DMA) */
  uint8_t  resolution_bits;                   /* Resolution in bits (e.g. 12) */
  uint8_t  channel_count;                     /* Configured logical channels (1..OS_DAC_MAX_CHANNELS) */
  uint8_t  stream_channel_mask;               /* Bitmask of logical channels supporting single-ch DMA */
  uint8_t  dma_align_bytes;                   /* Recommended cache-line alignment (0 if no DMA, <= 255) */
  uint8_t  output_modes[OS_DAC_MAX_CHANNELS]; /* os_dac_output_mode per logical channel (0 for unused) */
} os_dac_info;

_Static_assert(sizeof(os_dac_info) == 28u, "os_dac_info must be 28 bytes");

/* Dynamic runtime state & telemetry snapshot (exact 40 B, zero implicit padding) */
typedef struct os_dac_state
{
  uint64_t single_write_count; /*  0.. 7: Cumulative successful single/dual writes in session */
  uint64_t stream_half_count;  /*  8..15: Cumulative DMA half-transfer events in session */
  uint64_t stream_full_count;  /* 16..23: Cumulative DMA transfer-complete events in session */
  uint32_t underrun_count;     /* 24..27: Cumulative hardware DMA underrun events in session */
  uint32_t dma_error_count;    /* 28..31: Cumulative DMA transfer/bus errors in session */
  uint32_t calibration_count;  /* 32..35: Cumulative successful self-calibrations in session */
  uint8_t  calibrated_mask;    /* 36:     Bitmask of calibrated logical channels (persisted on HW) */
  uint8_t  stream_state;       /* 37:     os_dac_stream_state (IDLE / RUNNING / HALTED) */
  bool     stream_circular;    /* 38:     True when stream_state != IDLE and stream is circular */
  bool     stream_dual;        /* 39:     True when stream_state != IDLE and stream is dual packed */
} os_dac_state;

_Static_assert(sizeof(bool) == 1u, "ABI requires 1-byte bool");
_Static_assert(sizeof(os_dac_state) == 40u, "os_dac_state must be 40 bytes");
_Static_assert(offsetof(os_dac_state, calibrated_mask) == 36u &&
               offsetof(os_dac_state, stream_state) == 37u &&
               offsetof(os_dac_state, stream_circular) == 38u &&
               offsetof(os_dac_state, stream_dual) == 39u,
               "os_dac_state must have zero implicit padding");

/* Exclusive session lifecycle:
 * - open* / close: thread-only (open* zeroes *out to OS_DAC_INVALID on entry
 *   before checking OS_INVALID_CONTEXT from ISR/IRQ-disabled context).
 * - abort / get_info / get_state: ISR-safe (get_info/get_state zero *out on entry).
 */
os_result os_dac_open(const os_dac_alias *alias, os_dac *out);
os_result os_dac_open_path(const char *path, os_dac *out);
os_result os_dac_open_device(const struct os_device_desc *dev, os_dac *out);
os_result os_dac_close(os_dac dac, os_deadline deadline);
os_result os_dac_abort(os_dac dac);
os_result os_dac_get_info(os_dac dac, os_dac_info *out);
os_result os_dac_get_state(os_dac dac, os_dac_state *out);

/* Single-shot & simultaneous dual-channel writes (thread-only; OS_BUSY when stream_state != IDLE) */
os_result os_dac_write_raw(os_dac dac, uint8_t channel, uint32_t raw_code);
os_result os_dac_write_mv(os_dac dac, uint8_t channel, uint32_t millivolts);
os_result os_dac_write_dual_raw(os_dac dac, uint32_t raw0, uint32_t raw1);
os_result os_dac_write_dual_mv(os_dac dac, uint32_t mv0, uint32_t mv1);

/* Live hardware output register readback (thread-only; valid in IDLE, RUNNING, and HALTED) */
os_result os_dac_read_output_raw(os_dac dac, uint8_t channel, uint32_t *out_raw);

/* Hardware output-buffer offset self-calibration (thread-only; OS_BUSY when stream_state != IDLE,
 * OS_UNSUPPORTED when OS_DAC_CAP_SELF_CALIBRATE is not set, OS_CANCELLED if aborted via os_dac_abort).
 */
os_result os_dac_calibrate(os_dac dac, os_deadline deadline);

/* Hardware-triggered DMA waveform streaming (thread-only, zero background threads):
 * - Buffers MUST be DMA-reachable for this device's DMA master (e.g. from
 *   os_dac_stream_alloc_* or static DMA-reachable SRAM/Flash tables);
 *   unreachable buffers (e.g. non-DMA-reachable TCM/stack) deterministically
 *   fail with OS_DMA_UNREACHABLE.
 * - Framework validates reachability/alignment and cleans D-Cache before DMA starts.
 * - Caller MUST call os_dac_stream_stop() (or os_dac_close()) before freeing an active buffer.
 */
os_result os_dac_stream_set_listener(os_dac dac,
                                     os_dac_listener *listener,
                                     uint32_t event_mask);
os_result os_dac_stream_start_u16(os_dac dac,
                                  uint8_t channel,
                                  const uint16_t *samples,
                                  uint32_t sample_count,
                                  os_dac_stream_mode mode);
os_result os_dac_stream_start_dual(os_dac dac,
                                   const uint32_t *packed_samples,
                                   uint32_t frame_count,
                                   os_dac_stream_mode mode);
os_result os_dac_stream_commit_region(os_dac dac,
                                      uint32_t sample_offset,
                                      uint32_t sample_count);
os_result os_dac_stream_stop(os_dac dac, os_deadline deadline);

/* Typed DMA-reachable cache-line-aligned waveform buffer helpers (thread-only, strongly typed) */
os_result os_dac_stream_alloc_u16(os_dac dac,
                                  uint32_t sample_count,
                                  uint16_t **out_buf);
os_result os_dac_stream_alloc_dual(os_dac dac,
                                   uint32_t frame_count,
                                   uint32_t **out_buf);
os_result os_dac_stream_free_u16(uint16_t *buf);
os_result os_dac_stream_free_dual(uint32_t *buf);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_DAC_H */
