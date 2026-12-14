#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/block/block_internal.h>

static uint32_t g_block_vfs_epoch_seq;

uint32_t block_next_vfs_epoch(void)
{
  return os_typed_seq_bump_nonzero_u32_atomic(&g_block_vfs_epoch_seq);
}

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

static os_block_port *vfs_load_record(FAR struct inode *inode,
                                      uint32_t *out_epoch)
{
  block_vfs_record *rec = (block_vfs_record *)inode->i_private;
  *out_epoch = rec->reg_epoch;
  return __atomic_load_n(&rec->port, __ATOMIC_ACQUIRE);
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

static int vfs_probe_live_media(os_block_port *port,
                                uint32_t epoch,
                                os_block_info *out_info)
{
  os_block_info info;
  bool available = false;
  bool mediachanged = false;
  bool writeenabled = false;
  os_result res;

  res = os_block_vfs_probe_geometry(port, &info, &available,
                                    &mediachanged, &writeenabled, epoch);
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
  os_block_port *port;
  uint32_t epoch = 0u;

  if (inode == NULL || inode->i_private == NULL)
    {
      return -EINVAL;
    }

  port = vfs_load_record(inode, &epoch);
  if (port == NULL)
    {
      return -ENODEV;
    }

  return block_status_to_errno(os_block_vfs_open_session(port, epoch));
}

static int block_vfs_close(FAR struct inode *inode)
{
  os_block_port *port;
  uint32_t epoch = 0u;
  os_result res;

  if (inode == NULL || inode->i_private == NULL)
    {
      return -EINVAL;
    }

  port = vfs_load_record(inode, &epoch);
  if (port == NULL)
    {
      return OK;
    }

  res = os_block_vfs_close_session(port, epoch);
  return res.code == OS_UNAVAILABLE ? OK : block_status_to_errno(res);
}

static ssize_t block_vfs_read(FAR struct inode *inode,
                              FAR unsigned char *buffer,
                              blkcnt_t start_sector,
                              unsigned int nsectors)
{
  os_block_port *port;
  uint32_t epoch = 0u;
  os_result res;

  if (inode == NULL || inode->i_private == NULL || buffer == NULL ||
      !vfs_nsectors_valid(nsectors))
    {
      return -EINVAL;
    }

  port = vfs_load_record(inode, &epoch);
  if (port == NULL)
    {
      return -ENODEV;
    }

  res = os_block_vfs_read_sectors(port, (uint64_t)start_sector,
                                  (uint8_t *)buffer, (uint32_t)nsectors,
                                  epoch);
  return res.code == OS_OK ? (ssize_t)nsectors
                           : (ssize_t)block_status_to_errno(res);
}

static ssize_t block_vfs_write(FAR struct inode *inode,
                               FAR const unsigned char *buffer,
                               blkcnt_t start_sector,
                               unsigned int nsectors)
{
  os_block_port *port;
  uint32_t epoch = 0u;
  os_result res;

  if (inode == NULL || inode->i_private == NULL || buffer == NULL ||
      !vfs_nsectors_valid(nsectors))
    {
      return -EINVAL;
    }

  port = vfs_load_record(inode, &epoch);
  if (port == NULL)
    {
      return -ENODEV;
    }

  res = os_block_vfs_write_sectors(port, (uint64_t)start_sector,
                                   (const uint8_t *)buffer, (uint32_t)nsectors,
                                   epoch);
  return res.code == OS_OK ? (ssize_t)nsectors
                           : (ssize_t)block_status_to_errno(res);
}

static int block_vfs_geometry(FAR struct inode *inode,
                              FAR struct geometry *geometry)
{
  os_block_port *port;
  uint32_t epoch = 0u;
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
  port = vfs_load_record(inode, &epoch);
  if (port == NULL)
    {
      return -ENODEV;
    }

  res = os_block_vfs_probe_geometry(port, &info, &available,
                                    &mediachanged, &writeenabled, epoch);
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
  uint32_t epoch = 0u;
  os_block_info info;
  os_result res;
  int rc;

  if (inode == NULL || inode->i_private == NULL)
    {
      return -EINVAL;
    }

  port = vfs_load_record(inode, &epoch);
  if (port == NULL)
    {
      return -ENODEV;
    }

  res = os_block_vfs_check_ready(port, epoch);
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
        rc = vfs_probe_live_media(port, epoch, &info);
        if (rc != OK)
          {
            return rc;
          }
        if (!sector_bytes_valid(info.sector_bytes))
          {
            return -EOVERFLOW;
          }
        *(FAR blksize_t *)(uintptr_t)arg = (blksize_t)info.sector_bytes;
        return OK;

      case BIOC_BLKGETSIZE:
        if (arg == 0UL)
          {
            return -EINVAL;
          }
        rc = vfs_probe_live_media(port, epoch, &info);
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
        return block_status_to_errno(os_block_vfs_sync_session(port, epoch));

      case BIOC_PROBE:
      case BIOC_DISCARD:
        return vfs_probe_live_media(port, epoch, NULL);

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

int os_block_vfs_register(os_block_port *port,
                          const char *vfs_path,
                          bool *out_vfs_registered,
                          block_vfs_record **out_vfs_rec,
                          uint32_t *out_reg_epoch)
{
  block_vfs_record *rec;
  uint32_t epoch;
  int rc;

  if (out_vfs_registered != NULL)
    {
      __atomic_store_n(out_vfs_registered, false, __ATOMIC_RELEASE);
    }
  if (out_vfs_rec != NULL)
    {
      __atomic_store_n(out_vfs_rec, NULL, __ATOMIC_RELEASE);
    }
  if (out_reg_epoch != NULL)
    {
      *out_reg_epoch = 0u;
    }

  if (port == NULL || vfs_path == NULL || vfs_path[0] == '\0')
    {
      return OK;
    }
  if (out_vfs_registered == NULL || out_vfs_rec == NULL ||
      out_reg_epoch == NULL)
    {
      return -EINVAL;
    }

  rec = (block_vfs_record *)os_typed_zalloc(sizeof(*rec));
  if (rec == NULL)
    {
      return -ENOMEM;
    }

  epoch = block_next_vfs_epoch();
  rec->reg_epoch = epoch;
  __atomic_store_n(&rec->port, port, __ATOMIC_RELEASE);

  rc = register_blockdriver(vfs_path, &g_os_block_vfs_bops, 0660, rec);
  if (rc != OK)
    {
      os_typed_free(rec);
      return rc;
    }

  __atomic_store_n(out_vfs_rec, rec, __ATOMIC_RELEASE);
  __atomic_store_n(out_vfs_registered, true, __ATOMIC_RELEASE);
  *out_reg_epoch = epoch;
  return OK;
}

void block_vfs_unregister_record(const char *vfs_path,
                                 bool *vfs_registered,
                                 block_vfs_record **vfs_rec)
{
  block_vfs_record *rec;

  if (vfs_registered == NULL || vfs_rec == NULL)
    {
      return;
    }

  if (!__atomic_exchange_n(vfs_registered, false, __ATOMIC_ACQ_REL))
    {
      return;
    }

  rec = __atomic_exchange_n(vfs_rec, NULL, __ATOMIC_ACQ_REL);
  if (rec == NULL)
    {
      return;
    }

  __atomic_store_n(&rec->port, NULL, __ATOMIC_RELEASE);
  if (vfs_path != NULL && vfs_path[0] != '\0')
    {
      if (unregister_blockdriver(vfs_path) == OK)
        {
          os_typed_free(rec);
        }
    }
  else
    {
      os_typed_free(rec);
    }
}

void os_block_vfs_unregister(os_block_port *port)
{
  block_sync_priv *priv;

  if (port == NULL)
    {
      return;
    }

  priv = block_port_priv(port);
  block_vfs_unregister_record(port->config.vfs_path,
                              &priv->vfs_registered,
                              &priv->vfs_rec);
}

#else /* CONFIG_DISABLE_MOUNTPOINT */

int os_block_vfs_register(os_block_port *port,
                          const char *vfs_path,
                          bool *out_vfs_registered,
                          block_vfs_record **out_vfs_rec,
                          uint32_t *out_reg_epoch)
{
  (void)port;
  (void)vfs_path;
  if (out_vfs_registered != NULL)
    {
      __atomic_store_n(out_vfs_registered, false, __ATOMIC_RELEASE);
    }
  if (out_vfs_rec != NULL)
    {
      __atomic_store_n(out_vfs_rec, NULL, __ATOMIC_RELEASE);
    }
  if (out_reg_epoch != NULL)
    {
      *out_reg_epoch = 0u;
    }
  return 0;
}

void block_vfs_unregister_record(const char *vfs_path,
                                 bool *vfs_registered,
                                 block_vfs_record **vfs_rec)
{
  (void)vfs_path;
  if (vfs_registered != NULL)
    {
      __atomic_store_n(vfs_registered, false, __ATOMIC_RELEASE);
    }
  if (vfs_rec != NULL)
    {
      __atomic_store_n(vfs_rec, NULL, __ATOMIC_RELEASE);
    }
}

void os_block_vfs_unregister(os_block_port *port)
{
  if (port != NULL)
    {
      block_sync_priv *priv = block_port_priv(port);
      block_vfs_unregister_record(NULL, &priv->vfs_registered, &priv->vfs_rec);
    }
}

#endif /* !CONFIG_DISABLE_MOUNTPOINT */
