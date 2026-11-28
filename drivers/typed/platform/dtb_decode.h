#ifndef __DRIVERS_TYPED_PLATFORM_DTB_DECODE_H
#define __DRIVERS_TYPED_PLATFORM_DTB_DECODE_H

#include <nuttx/typed/platform.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct os_dtb_decoded_meta
{
  const char *board_name;
  uint64_t system_clock_hz;
  uint32_t device_count;
  const os_device_desc *chosen_console;
  const os_memory_window *memory_windows;
  uint32_t memory_window_count;
} os_dtb_decoded_meta;

os_result os_dtb_decode_into_pools(const uint8_t *blob,
                                   uint32_t blob_bytes,
                                   const os_platform_boot_desc *boot_desc,
                                   os_dtb_decoded_meta *out_meta,
                                   char *err_buf,
                                   size_t err_cap);

#endif /* __DRIVERS_TYPED_PLATFORM_DTB_DECODE_H */
