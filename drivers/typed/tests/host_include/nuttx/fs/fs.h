#ifndef __HOST_INCLUDE_NUTTX_FS_FS_H
#define __HOST_INCLUDE_NUTTX_FS_FS_H

#include <nuttx/compiler.h>
#include <nuttx/config.h>
#include <nuttx/fs/ioctl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

struct inode;

#ifndef CONFIG_DISABLE_MOUNTPOINT
struct block_operations
{
  CODE int     (*open)(FAR struct inode *inode);
  CODE int     (*close)(FAR struct inode *inode);
  CODE ssize_t (*read)(FAR struct inode *inode, FAR unsigned char *buffer,
                       blkcnt_t start_sector, unsigned int nsectors);
  CODE ssize_t (*write)(FAR struct inode *inode,
                        FAR const unsigned char *buffer,
                        blkcnt_t start_sector, unsigned int nsectors);
  CODE int     (*geometry)(FAR struct inode *inode,
                           FAR struct geometry *geometry);
  CODE int     (*ioctl)(FAR struct inode *inode, int cmd, unsigned long arg);
#ifndef CONFIG_DISABLE_PSEUDOFS_OPERATIONS
  CODE int     (*unlink)(FAR struct inode *inode);
#endif
};
#endif

union inode_ops_u
{
#ifndef CONFIG_DISABLE_MOUNTPOINT
  FAR const struct block_operations *i_bops;
#endif
  FAR void *i_ops;
};

struct inode
{
  uint16_t          i_flags;
  union inode_ops_u u;
  mode_t            i_mode;
  FAR void         *i_private;
  char              i_name[64];
};

#ifndef CONFIG_DISABLE_MOUNTPOINT
int register_blockdriver(FAR const char *path,
                         FAR const struct block_operations *bops,
                         mode_t mode,
                         FAR void *priv);
#endif

int unregister_blockdriver(FAR const char *path);
int nx_mount(FAR const char *source, FAR const char *target,
             FAR const char *filesystemtype, unsigned long mountflags,
             FAR const void *data);
int nx_umount2(FAR const char *target, unsigned int flags);

/* Host test inspection helpers for the in-memory block driver table */
FAR struct inode *host_fs_find_blockdriver(FAR const char *path);
uint32_t host_fs_blockdriver_count(void);
void host_fs_reset_blockdrivers(void);

#ifdef __cplusplus
}
#endif

#endif /* __HOST_INCLUDE_NUTTX_FS_FS_H */
