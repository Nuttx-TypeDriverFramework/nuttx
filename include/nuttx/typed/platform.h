#ifndef __INCLUDE_NUTTX_TYPED_PLATFORM_H
#define __INCLUDE_NUTTX_TYPED_PLATFORM_H

#include <nuttx/typed/provider.h>
#include <nuttx/typed/types.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_device_boot_desc
{
  os_device_id device_id;
  os_device_id parent_device_id;
  os_family_id family_id;
  uint8_t init_level;
  const char *path;
  const char *compatible;
  const os_device_resource *resources;
  uint32_t resource_count;
  const void *hw_config;
  const void *family_config;
} os_device_boot_desc;

typedef struct os_platform_boot_desc
{
  const char *board_name;
  os_device_id console_device_id;
  const os_device_boot_desc *devices;
  uint32_t device_count;
} os_platform_boot_desc;

extern const os_platform_boot_desc g_os_platform_boot_desc;

os_result os_platform_boot(const os_platform_boot_desc *desc,
                           os_deadline deadline);
const os_platform_boot_desc *os_platform_boot_current(void);
const os_device_boot_desc *os_platform_find_device(os_device_id device_id);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_PLATFORM_H */
