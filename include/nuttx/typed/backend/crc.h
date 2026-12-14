#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_CRC_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_CRC_H

#include <nuttx/typed/crc.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_crc_dev os_crc_dev;
typedef struct os_crc_backend os_crc_backend;

typedef struct os_crc_family_config_t
{
  uint32_t flags; /* Reserved (0); satisfies ISO C11 non-empty struct */
} os_crc_family_config_t;

typedef struct os_crc_backend_ops
{
  /* Optional; thread context serialized under lifecycle_lock
   * (open_count 0->1 / 1->0).
   */
  os_result (*session_open)(os_crc_backend *backend);
  void      (*session_close)(os_crc_backend *backend);

  /* Required; thread context serialized under hw_lock (PI mutex):
   * Load un-reflected init_state (masked to cfg->width_bits), accumulate
   * data[0..len-1] (0 < len <= slice_bytes), and write resulting un-reflected
   * W-bit LFSR state to *out_state. MUST NOT apply reflect_out or xor_out.
   */
  os_result (*accumulate)(os_crc_backend *backend,
                          const os_crc_config *cfg,
                          uint32_t init_state,
                          const uint8_t *data,
                          size_t len,
                          uint32_t *out_state);
} os_crc_backend_ops;

struct os_crc_backend
{
  const os_crc_backend_ops *ops;
  os_crc_info               info;  /* Immutable metadata populated before register; core reads width_mask & caps */
  struct os_crc_dev        *owner; /* Bound by os_crc_register_device() */
};

os_result os_crc_register_device(const os_device_desc *dev,
                                 os_crc_backend *backend);
void      os_crc_family_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_CRC_H */
