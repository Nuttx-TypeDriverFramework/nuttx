#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/block/block_internal.h>

#ifndef CONFIG_DISABLE_MOUNTPOINT

#include <errno.h>
#include <limits.h>
#include <nuttx/fs/fs.h>
#include <nuttx/fs/ioctl.h>
#include <string.h>
#include <sys/types.h>

_Static_assert((blkcnt_t)-1 > (blkcnt_t)0, "blkcnt_t must be unsigned");

static inline bool vfs_nsectors_valid(unsigned int nsectors)
{
  size_t n = (size_t)nsectors;

#if SIZE_MAX > UINT32_MAX
  if (n > (size_t)UINT32_MAX)
    {
      return false;
    }
#endif
  return n <= (size_t)SSIZE_MAX;
}

static inline bool sector_count_exceeds_blkcnt(uint64_t sector_count)
{
  const unsigned int shift =
    (sizeof(blkcnt_t) < sizeof(uint64_t))
      ? (unsigned int)(sizeof(blkcnt_t) * CHAR_BIT)
      : 0u;

  if (shift == 0u)
    {
      (void)sector_count;
      return false;
    }

  return sector_count >= (UINT64_C(1) << shift);
}

static inline bool sector_bytes_valid(uint32_t sector_bytes)
{
  return sector_bytes != 0u && sector_bytes <= (uint32_t)INT16_MAX;
}

static int block_status_to_errno(os_result res)
{
  switch (res.code)
    {
      case OS_OK:
        return OK;
      case OS_NO_MEDIA:
        return -ENOMEDIUM;
      case OS_MEDIA_CHANGED:
      case OS_NOT_FOUND:
      case OS_UNAVAILABLE:
        return -ENODEV;
      case OS_BUSY:
        return -EBUSY;
      case OS_TIMEOUT:
        return -ETIMEDOUT;
      case OS_PERMISSION_DENIED:
        return res.domain == OS_DOMAIN_MEMORY ? -EACCES : -EROFS;
      case OS_INVALID_ARGUMENT:
        return -EINVAL;
      case OS_UNSUPPORTED:
        return -ENOTTY;
      case OS_NO_MEMORY:
        return -ENOMEM;
      case OS_CANCELLED:
        return -ECANCELED;
      case OS_INVALID_CONTEXT:
        return -EPERM;
      default:
        return -EIO;
    }
}

static void copy_product_model(char *dst, size_t dst_cap, const char *src)
{
  size_t i = 0u;

  if (dst == NULL || dst_cap == 0u)
    {
      return;
    }

  if (src != NULL)
    {
      while (i + 1u < dst_cap && i < 8u && src[i] != '\0')
        {
          dst[i] = src[i];
          i++;
        }
    }
  dst[i] = '\0';
}

static int vfs_probe_live_media(os_block_port *port, os_block_info *out_info)
{
  os_block_info info;
  bool available = false;
  bool mediachanged = false;
  bool writeenabled = false;
  os_result res;

  res = os_block_vfs_probe_geometry(port, &info, &available,
                                    &mediachanged, &writeenabled);
  if (res.code != OS_OK)
    {
      return block_status_to_errno(res);
    }
  if (mediachanged)
    {
      return -ENODEV;
    }
  if (!available)
    {
      return -ENOMEDIUM;
    }
  if (out_info != NULL)
    {
      *out_info = info;
    }
  return OK;
}

static int block_vfs_open(FAR struct inode *inode)
{
  if (inode == NULL || inode->i_private == NULL)
    {
      return -EINVAL;
    }

  return block_status_to_errno(
    os_block_vfs_open_session((os_block_port *)inode->i_private));
}

static int block_vfs_close(FAR struct inode *inode)
{
  if (inode == NULL || inode->i_private == NULL)
    {
      return -EINVAL;
    }

  return block_status_to_errno(
    os_block_vfs_close_session((os_block_port *)inode->i_private));
}

static ssize_t block_vfs_read(FAR struct inode *inode,
                              FAR unsigned char *buffer,
                              blkcnt_t start_sector,
                              unsigned int nsectors)
{
  os_result res;

  if (inode == NULL || inode->i_private == NULL || buffer == NULL ||
      !vfs_nsectors_valid(nsectors))
    {
      return -EINVAL;
    }

  res = os_block_vfs_read_sectors((os_block_port *)inode->i_private,
                                  (uint64_t)start_sector,
                                  (uint8_t *)buffer,
                                  (uint32_t)nsectors);
  return res.code == OS_OK ? (ssize_t)nsectors
                           : (ssize_t)block_status_to_errno(res);
}

static ssize_t block_vfs_write(FAR struct inode *inode,
                               FAR const unsigned char *buffer,
                               blkcnt_t start_sector,
                               unsigned int nsectors)
{
  os_result res;

  if (inode == NULL || inode->i_private == NULL || buffer == NULL ||
      !vfs_nsectors_valid(nsectors))
    {
      return -EINVAL;
    }

  res = os_block_vfs_write_sectors((os_block_port *)inode->i_private,
                                   (uint64_t)start_sector,
                                   (const uint8_t *)buffer,
                                   (uint32_t)nsectors);
  return res.code == OS_OK ? (ssize_t)nsectors
                           : (ssize_t)block_status_to_errno(res);
}

static int block_vfs_geometry(FAR struct inode *inode,
                              FAR struct geometry *geometry)
{
  os_block_info info;
  bool available = false;
  bool mediachanged = false;
  bool writeenabled = false;
  os_result res;

  if (inode == NULL || inode->i_private == NULL || geometry == NULL)
    {
      return -EINVAL;
    }

  memset(geometry, 0, sizeof(*geometry));
  res = os_block_vfs_probe_geometry((os_block_port *)inode->i_private,
                                    &info, &available,
                                    &mediachanged, &writeenabled);
  if (res.code != OS_OK)
    {
      return block_status_to_errno(res);
    }

  if (available)
    {
      if (sector_count_exceeds_blkcnt(info.sector_count) ||
          !sector_bytes_valid(info.sector_bytes))
        {
          return -EOVERFLOW;
        }
      geometry->geo_nsectors = (blkcnt_t)info.sector_count;
      geometry->geo_sectorsize = (blksize_t)info.sector_bytes;
      copy_product_model(geometry->geo_model,
                         sizeof(geometry->geo_model),
                         info.product_name);
    }
  else
    {
      geometry->geo_nsectors = 0u;
      geometry->geo_sectorsize =
        (blksize_t)(sector_bytes_valid(info.sector_bytes) ? info.sector_bytes
                                                          : 512u);
    }

  geometry->geo_available = available;
  geometry->geo_mediachanged = mediachanged;
  geometry->geo_writeenabled = writeenabled;
  return OK;
}

static int block_vfs_ioctl(FAR struct inode *inode, int cmd, unsigned long arg)
{
  os_block_port *port;
  os_block_info info;
  os_result res;
  int rc;

  if (inode == NULL || inode->i_private == NULL)
    {
      return -EINVAL;
    }

  port = (os_block_port *)inode->i_private;
  res = os_block_vfs_check_ready(port);
  if (res.code != OS_OK)
    {
      return block_status_to_errno(res);
    }

  switch (cmd)
    {
      case BIOC_GEOMETRY:
        return arg == 0UL
                 ? -EINVAL
                 : block_vfs_geometry(inode,
                                      (FAR struct geometry *)(uintptr_t)arg);

      case BIOC_BLKSSZGET:
        if (arg == 0UL)
          {
            return -EINVAL;
          }
        rc = vfs_probe_live_media(port, &info);
        if (rc != OK)
          {
            return rc;
          }
        if (!sector_bytes_valid(info.sector_bytes))
          {
            return -EOVERFLOW;
          }
        /* Exact blksize_t store — never clobber neighbor stack bytes ([D-4]) */
        *(FAR blksize_t *)(uintptr_t)arg = (blksize_t)info.sector_bytes;
        return OK;

      case BIOC_BLKGETSIZE:
        if (arg == 0UL)
          {
            return -EINVAL;
          }
        rc = vfs_probe_live_media(port, &info);
        if (rc != OK)
          {
            return rc;
          }
        if (sector_count_exceeds_blkcnt(info.sector_count))
          {
            return -EOVERFLOW;
          }
        *(FAR blkcnt_t *)(uintptr_t)arg = (blkcnt_t)info.sector_count;
        return OK;

      case BIOC_FLUSH:
        return block_status_to_errno(os_block_vfs_sync_session(port));

      case BIOC_PROBE:
      case BIOC_DISCARD:
        /* Upstream NuttX BIOC_DISCARD (_BIOC(0x0011), IN: None) discards any
         * block-device read-ahead buffer (not sector TRIM); read-only media
         * must succeed with OK once presence and media generation match.
         */
        return vfs_probe_live_media(port, NULL);

      default:
        return -ENOTTY;
    }
}

static const struct block_operations g_os_block_vfs_bops =
{
  .open     = block_vfs_open,
  .close    = block_vfs_close,
  .read     = block_vfs_read,
  .write    = block_vfs_write,
  .geometry = block_vfs_geometry,
  .ioctl    = block_vfs_ioctl,
#ifndef CONFIG_DISABLE_PSEUDOFS_OPERATIONS
  .unlink   = NULL,
#endif
};

int os_block_vfs_register(os_block_port *port)
{
  int rc;

  if (port == NULL || port->config.vfs_path == NULL ||
      port->config.vfs_path[0] == '\0')
    {
      return OK;
    }

  rc = register_blockdriver(port->config.vfs_path,
                            &g_os_block_vfs_bops,
                            0660,
                            port);
  if (rc == OK)
    {
      os_block_port_set_vfs_registered(port, true);
    }

  return rc;
}

void os_block_vfs_unregister(os_block_port *port)
{
  if (port != NULL &&
      __atomic_exchange_n(&port->vfs_registered, false, __ATOMIC_ACQ_REL) &&
      port->config.vfs_path != NULL && port->config.vfs_path[0] != '\0')
    {
      (void)unregister_blockdriver(port->config.vfs_path);
    }
}

#else /* CONFIG_DISABLE_MOUNTPOINT */

int os_block_vfs_register(os_block_port *port)
{
  (void)port;
  return 0;
}

void os_block_vfs_unregister(os_block_port *port)
{
  os_block_port_set_vfs_registered(port, false);
}

#endif /* !CONFIG_DISABLE_MOUNTPOINT */
