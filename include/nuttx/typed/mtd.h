#ifndef __INCLUDE_NUTTX_TYPED_MTD_H
#define __INCLUDE_NUTTX_TYPED_MTD_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_mtd
{
  uint32_t v;
} os_mtd;

typedef struct os_mtd_alias
{
  const char *name;
  bool optional;
} os_mtd_alias;

typedef struct os_mtd_info
{
  uint64_t total_bytes;
  uint32_t erase_size;
  uint32_t page_size;
  uint32_t jedec_id;
} os_mtd_info;

os_result os_mtd_open(const os_mtd_alias *alias, os_mtd *out);
os_result os_mtd_open_path(const char *path, os_mtd *out);
os_result os_mtd_close(os_mtd mtd, os_deadline deadline);
os_result os_mtd_get_info(os_mtd mtd, os_mtd_info *out);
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

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_MTD_H */
