#ifndef __INCLUDE_NUTTX_TYPED_MTD_H
#define __INCLUDE_NUTTX_TYPED_MTD_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_mtd
{
  uint32_t v;
} os_mtd;

_Static_assert(sizeof(os_mtd) == 4u, "os_mtd handle must be 4 bytes");
#define OS_MTD_INVALID ((os_mtd){ 0u })

typedef struct os_mtd_alias
{
  const char *name;
  bool optional;
} os_mtd_alias;

typedef enum os_mtd_caps
{
  OS_MTD_CAP_NONE     = 0u,
  OS_MTD_CAP_XIP      = 1u << 0,
  OS_MTD_CAP_NO_ERASE = 1u << 1 /* Byte-granular overwrite without prior os_mtd_erase() */
} os_mtd_caps;

typedef struct os_mtd_info
{
  uint64_t  total_bytes;
  uint32_t  erase_size;
  uint32_t  block_erase_size; /* Block erase granularity in bytes; 0 means equal to erase_size */
  uint32_t  page_size;
  uint32_t  jedec_id;
  uintptr_t xip_base;
  uint32_t  caps;
} os_mtd_info;

typedef struct os_mtd_xip_view
{
  const uint8_t *base;
  uintptr_t      bus_addr;
  uint64_t       size_bytes;
  bool           executable;
} os_mtd_xip_view;

typedef struct os_mtd_state
{
  uint64_t read_bytes;
  uint64_t write_bytes;
  uint64_t erase_bytes;
  uint32_t error_count;
  bool     xip_active;
} os_mtd_state;

os_result os_mtd_open(const os_mtd_alias *alias, os_mtd *out);
os_result os_mtd_open_path(const char *path, os_mtd *out);
os_result os_mtd_open_device(const struct os_device_desc *dev, os_mtd *out);
os_result os_mtd_close(os_mtd mtd, os_deadline deadline);
os_result os_mtd_get_info(os_mtd mtd, os_mtd_info *out);
os_result os_mtd_get_state(os_mtd mtd, os_mtd_state *out);
os_result os_mtd_read(os_mtd mtd,
                      uint64_t offset,
                      uint8_t *buf,
                      uint32_t len,
                      os_deadline deadline);
os_result os_mtd_write(os_mtd mtd,
                       uint64_t offset,
                       const uint8_t *buf,
                       uint32_t len,
                       os_deadline deadline);
os_result os_mtd_erase(os_mtd mtd,
                       uint64_t offset,
                       uint64_t len,
                       os_deadline deadline);
os_result os_mtd_xip_enter(os_mtd mtd,
                           os_mtd_xip_view *out,
                           os_deadline deadline);
os_result os_mtd_xip_exit(os_mtd mtd);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_MTD_H */
