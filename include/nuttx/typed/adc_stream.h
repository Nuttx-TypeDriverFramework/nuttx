#ifndef __INCLUDE_NUTTX_TYPED_ADC_STREAM_H
#define __INCLUDE_NUTTX_TYPED_ADC_STREAM_H

#include <nuttx/typed/adc.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_adc_stream
{
  uint32_t v;
} os_adc_stream;

_Static_assert(sizeof(os_adc_stream) == 4u,
               "os_adc_stream handle must be 4 bytes");
#define OS_ADC_STREAM_INVALID ((os_adc_stream){ 0u })

typedef struct os_adc_stream_alias
{
  const char *name;
  bool        optional;
} os_adc_stream_alias;

typedef enum os_adc_stream_flags
{
  OS_ADC_STREAM_OVERRUN  = 1u << 0,
  OS_ADC_STREAM_HW_ERROR = 1u << 1,
  OS_ADC_STREAM_ALIGNED  = 1u << 2
} os_adc_stream_flags;

/* Auxiliary frame metadata returned by os_adc_stream_read */
typedef struct os_adc_stream_rx_info
{
  uint32_t frames_read;
  uint32_t samples_read;
  uint32_t dropped_frames;
  uint32_t flags;
} os_adc_stream_rx_info;

typedef enum os_adc_stream_event_mask
{
  OS_ADC_STREAM_EV_DATA_READY = 1u << 0,
  OS_ADC_STREAM_EV_OVERRUN    = 1u << 1,
  OS_ADC_STREAM_EV_ERROR      = 1u << 2
} os_adc_stream_event_mask;

#define OS_ADC_STREAM_EV_ALL \
  (OS_ADC_STREAM_EV_DATA_READY | OS_ADC_STREAM_EV_OVERRUN | \
   OS_ADC_STREAM_EV_ERROR)

typedef struct os_adc_stream_listener
{
  void (*on_event)(struct os_adc_stream_listener *self, uint32_t events);
} os_adc_stream_listener;

/* Static stream geometry and configuration snapshot */
typedef struct os_adc_stream_info
{
  uint8_t           resolution_bits;
  uint8_t           channel_count;
  os_adc_input_mode input_mode;
  uint32_t          full_scale_code;
  uint32_t          vref_uv;
  uint32_t          actual_sample_hz;
  uint32_t          ring_frames;
} os_adc_stream_info;

/* Dynamic runtime statistics */
typedef struct os_adc_stream_state
{
  uint64_t total_frames;
  uint32_t overrun_count;
  uint32_t error_count;
  uint32_t queued_frames;
  bool     calibrated;
} os_adc_stream_state;

_Static_assert(sizeof(os_adc_stream_state) == 24u,
               "os_adc_stream_state must remain 24 bytes");

/* Lifecycle, listener, and streaming read */
os_result os_adc_stream_open(const os_adc_stream_alias *alias,
                             os_adc_stream *out);
os_result os_adc_stream_open_path(const char *path, os_adc_stream *out);
os_result os_adc_stream_open_device(const struct os_device_desc *dev,
                                    os_adc_stream *out);
os_result os_adc_stream_close(os_adc_stream stream, os_deadline deadline);
os_result os_adc_stream_get_info(os_adc_stream stream,
                                 os_adc_stream_info *out);
os_result os_adc_stream_get_state(os_adc_stream stream,
                                  os_adc_stream_state *out);
os_result os_adc_stream_set_listener(os_adc_stream stream,
                                     os_adc_stream_listener *listener,
                                     uint32_t event_mask);
os_result os_adc_stream_read(os_adc_stream stream,
                             uint16_t *samples,
                             uint32_t sample_cap,
                             os_deadline deadline,
                             os_adc_stream_rx_info *out_info);
os_result os_adc_stream_abort(os_adc_stream stream);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_ADC_STREAM_H */
