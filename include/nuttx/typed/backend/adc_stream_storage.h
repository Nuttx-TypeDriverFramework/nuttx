#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_ADC_STREAM_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_ADC_STREAM_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/adc_stream_storage.h> may only be included by generated firmware code or the kernel ADC stream family runtime."
#endif

#include <nuttx/typed/backend/adc_stream.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_adc_stream_dev
{
  const os_device_desc          *dev;
  os_adc_stream_backend         *hw;
  os_adc_stream_family_config_t  config;
  uint16_t                      *ring_buf;
  uint32_t                       ring_samples;
  uint16_t                       slot_index;
  uint16_t                       generation;
  uint64_t                       produced_samples;
  uint64_t                       consumed_samples;
  uint64_t                       total_frames;
  uint32_t                       overrun_count;
  uint32_t                       error_count;
  uint32_t                       pending_dropped_frames;
  uint32_t                       pending_flags;
  uint32_t                       active_ops;
  uint32_t                       active_callbacks;
  uint32_t                       listener_drain_waiters;
  uint32_t                       abort_seq;
  os_adc_stream_listener        *listener;
  uint32_t                       listener_mask;
  bool                           expected_second_half;
  bool                           reader_busy;
  bool                           reader_waiting;
  bool                           stream_active;
  bool                           initialized;
  bool                           registered;
  bool                           open;
  bool                           closing;
  _Alignas(uint64_t) uint64_t    sync_storage[16];
};

_Static_assert(sizeof(((struct os_adc_stream_dev *)0)->sync_storage) ==
                 16u * sizeof(uint64_t),
               "os_adc_stream_dev.sync_storage must be 128 bytes");
_Static_assert((offsetof(struct os_adc_stream_dev, sync_storage) %
                 _Alignof(uint64_t)) == 0u,
               "os_adc_stream_dev.sync_storage must be 8-byte aligned");

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_ADC_STREAM_STORAGE_H */
