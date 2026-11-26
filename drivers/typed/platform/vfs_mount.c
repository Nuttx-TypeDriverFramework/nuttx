#include "drivers/typed/core/internal.h"

#if defined(CONFIG_FS_PROCFS) && !defined(CONFIG_DISABLE_MOUNTPOINT)
#  include <errno.h>
#  include <nuttx/fs/fs.h>
#endif

static os_result os_vfs_sys_init(const os_platform_boot_desc *boot)
{
  (void)boot;

#if defined(CONFIG_FS_PROCFS) && !defined(CONFIG_DISABLE_MOUNTPOINT)
#  ifdef CONFIG_NSH_PROC_MOUNTPOINT
  const char *mountpoint = CONFIG_NSH_PROC_MOUNTPOINT;
#  else
  const char *mountpoint = "/proc";
#  endif
  int ret = nx_mount(NULL, mountpoint, "procfs", 0, NULL);
  if (ret < 0 && ret != -EEXIST)
    {
      return os_plat_res(OS_IO_ERROR);
    }
#endif

  return OS_RESULT_OK;
}

OS_SYS_INIT(os_vfs_automount, os_vfs_sys_init, OS_INIT_LEVEL_FILESYSTEM, 10);
