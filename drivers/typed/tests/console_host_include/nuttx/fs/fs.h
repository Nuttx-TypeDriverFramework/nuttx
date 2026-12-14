#ifndef __CONSOLE_HOST_INCLUDE_NUTTX_FS_FS_H
#define __CONSOLE_HOST_INCLUDE_NUTTX_FS_FS_H

#include <drivers/typed/tests/host_include/nuttx/fs/fs.h>
#include <poll.h>

struct file
{
  int f_oflags;
};

struct file_operations
{
  int     (*open)(FAR struct file *filep);
  int     (*close)(FAR struct file *filep);
  ssize_t (*read)(FAR struct file *filep, FAR char *buffer, size_t buflen);
  ssize_t (*write)(FAR struct file *filep, FAR const char *buffer,
                   size_t buflen);
  int     (*ioctl)(FAR struct file *filep, int cmd, unsigned long arg);
  int     (*poll)(FAR struct file *filep, FAR struct pollfd *fds, bool setup);
};

int register_driver(FAR const char *path,
                    FAR const struct file_operations *fops,
                    mode_t mode,
                    FAR void *priv);

#endif /* __CONSOLE_HOST_INCLUDE_NUTTX_FS_FS_H */
