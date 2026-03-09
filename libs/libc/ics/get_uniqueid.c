/*
 * User-space wrapper: stm32_get_uniqueid() for applications.
 * This version opens /dev/uniqueid and reads UNIQUEID_SIZE bytes.
 *
 * Compile this into user-space libc (libs/libc/...), 并将源码加入
 * 对应 Makefile 的 SRCS 列表。
 */

#include <nuttx/config.h>
#include <sys/types.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

#define UNIQUEID_DEVNAME  "/dev/uniqueid"
#define UNIQUEID_SIZE     12

/* Only build for user-space library, not for kernel compilation units */
int get_uniqueid(uint8_t id[UNIQUEID_SIZE])
{
  int fd;
  ssize_t n;

  if (!id)
    {
      return -EINVAL;
    }

  fd = open(UNIQUEID_DEVNAME, O_RDONLY);
  if (fd < 0)
    {
      return -errno;
    }

  n = read(fd, id, UNIQUEID_SIZE);
  close(fd);

  if (n < 0)
    {
      return -EIO;
    }
  if (n != UNIQUEID_SIZE)
    {
      return -EIO;
    }

  return 0;
}
