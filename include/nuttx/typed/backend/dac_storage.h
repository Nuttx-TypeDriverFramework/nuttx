#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_DAC_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_DAC_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/dac_storage.h> may only be included by generated firmware code or the kernel DAC family runtime."
#endif

#include <nuttx/typed/backend/dac.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_dac_dev
{
  const os_device_desc   *dev;
  os_dac_backend         *hw;
  os_dac_listener        *listener;
  uintptr_t               active_buf_cpu;
  os_dac_family_config_t  config;
  uint32_t                listener_mask;

  /* Cumulative per-session telemetry (guarded by priv->session.lock, reset on open*) */
  uint64_t                single_write_count;
  uint64_t                stream_half_count;
  uint64_t                stream_full_count;
  uint32_t                active_count;
  uint32_t                underrun_count;
  uint32_t                dma_error_count;
  uint32_t                calibration_count;

  /* 8 x 1-byte state flags (exact 8 B, zero internal padding on 32-bit & 64-bit) */
  uint8_t                 active_elem_bytes;
  uint8_t                 calibrated_mask;
  uint8_t                 stream_state;    /* os_dac_stream_state */
  bool                    stream_circular;
  bool                    stream_dual;
  bool                    initialized;
  bool                    registered;
  bool                    resetting;

  _Alignas(uint64_t) uint64_t sync_storage[28];
};

_Static_assert(sizeof(((struct os_dac_dev *)0)->sync_storage) ==
                 28u * sizeof(uint64_t),
               "os_dac_dev.sync_storage must be 224 bytes");
_Static_assert((offsetof(struct os_dac_dev, sync_storage) %
                _Alignof(uint64_t)) == 0u,
               "os_dac_dev.sync_storage must be 8-byte aligned");

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_DAC_STORAGE_H */
