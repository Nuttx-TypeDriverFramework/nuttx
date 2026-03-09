/*
 * Simple kernel-side char driver that returns STM32 Unique ID on read.
 *
 * Place this file under drivers/misc/uniqueid/ (或合适的 drivers 目录),
 * 添加到 kernel/drivers 的 Makefile SRCS 中，并在 board 初始化时调用
 * uniqueid_register() 来注册设备（或把注册放到 bringup）。
 *
 * 注意：此驱动依赖内核可访问的 stm32_get_uniqueid(uint8_t id[12])
 * 函数。如果没有，需要在 arch/arm/src/stm32 把那个函数导出并在头
 * 文件中声明。
 */

#include <nuttx/config.h>
#include <sys/types.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <errno.h>
#include <nuttx/fs/fs.h>
#include <nuttx/kmalloc.h>
#include <nuttx/board.h>   /* 可能用于 board 自动注册的声明 */
#include <nuttx/arch.h>
#include <syslog.h>

#define UNIQUEID_DEVNAME  "/dev/uniqueid"
#define UNIQUEID_SIZE     12

/* Prototype: 内核中必须有这个函数或等价实现 */
extern void stm32_get_uniqueid(uint8_t id[UNIQUEID_SIZE]);

/* Device state (no persistent state needed for this simple driver) */
struct uniqueid_dev_s
{
  FAR const struct file_operations *fops;
};

/* Read implementation: 当用户 read(/dev/uniqueid, buf, n) 时被调用 */
static ssize_t uniqueid_read(FAR struct file *filep, FAR char *buf,
                             size_t len)
{
  uint8_t uid[UNIQUEID_SIZE];

  if (!buf || len == 0)
    {
      return -EINVAL;
    }

  /* Only support reading from start, and only return UNIQUEID_SIZE bytes */
  if (len < UNIQUEID_SIZE)
    {
      return -EINVAL;
    }

  /* 从芯片/内核 API 获取唯一 ID */
  stm32_get_uniqueid(uid);

  /* copy to user-space buffer (readfs will handle copy) */
  memcpy(buf, uid, UNIQUEID_SIZE);

  return UNIQUEID_SIZE;
}

/* Minimal file operations */
static const struct file_operations g_uniqueid_fops =
{
  NULL,             /* open */
  NULL,             /* close */
  uniqueid_read,    /* read */
  NULL,             /* write */
  NULL,             /* seek */
  NULL,             /* ioctl */
  NULL              /* poll */
#if CONFIG_NFILE_DESCRIPTORS > 0
#ifndef CONFIG_DISABLE_PSEUDOFS_OPERATIONS
  , NULL            /* unlink (unused) */
#endif
#endif
};

int uniqueid_register(void)
{
  /* register driver as read-only char device */
  int ret = register_driver(UNIQUEID_DEVNAME, &g_uniqueid_fops, 0444, NULL);
  return OK;
}