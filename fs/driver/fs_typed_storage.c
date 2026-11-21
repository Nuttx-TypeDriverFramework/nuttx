#include "fs_typed_storage.h"
#include "inode/inode.h"

#include <generated/typed/product_profile.h>
#include <nuttx/typed/block.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/device_query.h>
#include <nuttx/typed/runtime_services.h>
#include <nuttx/fs/ioctl.h>
#include <nuttx/spinlock.h>
#include <nuttx/semaphore.h>
#include <nuttx/sched.h>
#include <nuttx/clock.h>

#include <sys/mount.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#define STORAGE_SLOTS (OS_CFG_STORAGE_MOUNTS ? OS_CFG_STORAGE_MOUNTS : 1)

struct fs_typed_storage
{
  bool used;
  bool closing;
  bool session_closed;
  bool session_released;
  bool unmount_active;
  pid_t prepare_owner;
  os_deadline prepare_deadline;
  uint32_t active_calls;
  uint32_t bops_opens;
  int sticky_error;
  uint64_t failed_lba;
  uint32_t failed_count;
  bool sticky_multi;
  bool sticky_from_flush;
  os_block_session *block;
  os_device_id device_id;
  uint64_t media_generation;
  os_epoch configuration_epoch;
  os_block_caps caps;
  os_block_geometry geometry;
  void *handle;
  struct inode *mountpoint;
  struct inode inode;
};

static spinlock_t g_storage_lock = SP_UNLOCKED;
static struct fs_typed_storage g_storage[STORAGE_SLOTS];
static sem_t g_storage_changed = SEM_INITIALIZER(0);
static bool g_transition_active;

struct os_runtime_service_cookie
{
  bool active;
  uint8_t pinned[STORAGE_SLOTS];
  uint8_t frozen[STORAGE_SLOTS];
  uint8_t compatible[STORAGE_SLOTS];
  os_epoch source_epoch;
  os_epoch actual_epoch;
};

static struct os_runtime_service_cookie g_storage_cookie;

int fat_typed_prepare_unmount(void *handle, unsigned int flags);
#ifdef CONFIG_FS_FAT
extern const struct mountpt_operations g_fat_operations;
#endif

static int storage_errno(os_result result)
{
  switch (result.code)
    {
      case OS_OK: return 0;
      case OS_BUSY: return -EBUSY;
      case OS_NO_MEMORY: return -ENOMEM;
      case OS_NOT_FOUND: return -ENOENT;
      case OS_REMOVED: return -ENODEV;
      case OS_PERMISSION_DENIED: return -EACCES;
      case OS_INVALID_ARGUMENT: return -EINVAL;
      case OS_UNSUPPORTED: return -ENOTSUP;
      case OS_TIMEOUT: return -ETIMEDOUT;
      default: return -EIO;
    }
}

static int storage_enter(struct fs_typed_storage *storage)
{
  irqstate_t flags = spin_lock_irqsave(&g_storage_lock);
  if (!storage->used ||
      (storage->closing && storage->prepare_owner != nxsched_gettid()) ||
      storage->block == NULL ||
      storage->active_calls == UINT32_MAX)
    {
      spin_unlock_irqrestore(&g_storage_lock, flags);
      return -ENODEV;
    }

  storage->active_calls++;
  spin_unlock_irqrestore(&g_storage_lock, flags);
  return 0;
}

static void storage_leave(struct fs_typed_storage *storage)
{
  irqstate_t flags = spin_lock_irqsave(&g_storage_lock);
  storage->active_calls--;
  if (storage->closing && storage->active_calls == 0)
    {
      nxsem_post(&g_storage_changed);
    }

  spin_unlock_irqrestore(&g_storage_lock, flags);
}

static void storage_mark_write_error(struct fs_typed_storage *storage,
                                     int error, uint64_t lba,
                                     uint32_t count)
{
  irqstate_t flags = spin_lock_irqsave(&g_storage_lock);
  if (storage->sticky_error == 0)
    {
      storage->sticky_error = error;
      storage->failed_lba = lba;
      storage->failed_count = count;
      storage->sticky_from_flush = false;
    }
  else if (storage->sticky_from_flush || storage->failed_lba != lba ||
           storage->failed_count != count)
    {
      storage->sticky_multi = true;
    }

  spin_unlock_irqrestore(&g_storage_lock, flags);
}

static void storage_note_successful_write(struct fs_typed_storage *storage,
                                          uint64_t lba, uint32_t count)
{
  irqstate_t flags = spin_lock_irqsave(&g_storage_lock);
  if (storage->sticky_error != 0 && !storage->sticky_multi &&
      !storage->sticky_from_flush && storage->failed_lba == lba &&
      storage->failed_count == count)
    {
      storage->sticky_error = 0;
    }

  spin_unlock_irqrestore(&g_storage_lock, flags);
}

static void storage_note_flush(struct fs_typed_storage *storage,
                                os_result result)
{
  irqstate_t flags = spin_lock_irqsave(&g_storage_lock);
  if (result.code == OS_OK)
    {
      if (storage->sticky_from_flush && !storage->sticky_multi)
        {
          storage->sticky_error = 0;
          storage->sticky_from_flush = false;
        }
    }
  else if (storage->sticky_error == 0)
    {
      storage->sticky_error = storage_errno(result);
      storage->sticky_from_flush = true;
    }

  spin_unlock_irqrestore(&g_storage_lock, flags);
}

static int storage_open(struct inode *inode)
{
  struct fs_typed_storage *storage = inode->i_private;
  irqstate_t flags = spin_lock_irqsave(&g_storage_lock);
  if (!storage->used || storage->closing ||
      storage->bops_opens == UINT32_MAX)
    {
      spin_unlock_irqrestore(&g_storage_lock, flags);
      return -ENODEV;
    }

  storage->bops_opens++;
  spin_unlock_irqrestore(&g_storage_lock, flags);
  return 0;
}

static int storage_close(struct inode *inode)
{
  struct fs_typed_storage *storage = inode->i_private;
  irqstate_t flags = spin_lock_irqsave(&g_storage_lock);
  if (storage->bops_opens == 0)
    {
      spin_unlock_irqrestore(&g_storage_lock, flags);
      return -EINVAL;
    }

  storage->bops_opens--;
  spin_unlock_irqrestore(&g_storage_lock, flags);
  return 0;
}

static ssize_t storage_read(struct inode *inode, unsigned char *buffer,
                            blkcnt_t sector, unsigned int count)
{
  struct fs_typed_storage *storage = inode->i_private;
  os_block_read read;
  os_block_progress progress;
  os_deadline deadline = {UINT64_MAX};
  os_result result;
  int error;
  uint32_t completed = 0;

  if (buffer == NULL || count == 0 ||
      (uint64_t)sector > UINT64_MAX - count ||
      (uint64_t)count * storage->geometry.block_bytes > UINT32_MAX)
    {
      return -EINVAL;
    }

  error = storage_enter(storage);
  if (error < 0)
    {
      return error;
    }

  if (storage->closing)
    {
      deadline = storage->prepare_deadline;
    }

  while (completed < count)
    {
      uint32_t chunk = count - completed;
      if (chunk > storage->caps.max_blocks_per_request)
        {
          chunk = storage->caps.max_blocks_per_request;
        }

      read.lba = (uint64_t)sector + completed;
      read.count = chunk;
      read.buffer_bytes = chunk * storage->geometry.block_bytes;
      read.buffer = buffer +
                    (size_t)completed * storage->geometry.block_bytes;
      memset(&progress, 0, sizeof(progress));
      progress.completion.abi.abi_size = sizeof(progress);
      progress.completion.abi.abi_major = 1;
      result = os_block_read_blocks(storage->block, &read, deadline,
                                     &progress);
      if (result.code != OS_OK || progress.completed_blocks != chunk)
        {
          storage_leave(storage);
          return storage_errno(result.code == OS_OK ?
                               (os_result){OS_IO_ERROR, OS_DOMAIN_STORAGE,
                                           0, 0} : result);
        }

      completed += chunk;
    }

  storage_leave(storage);
  return count;
}

static ssize_t storage_write(struct inode *inode,
                             const unsigned char *buffer,
                             blkcnt_t sector, unsigned int count)
{
  struct fs_typed_storage *storage = inode->i_private;
  os_block_write write;
  os_block_progress progress;
  os_deadline deadline = {UINT64_MAX};
  os_result result;
  int error;
  uint32_t completed = 0;

  if (buffer == NULL || count == 0 ||
      (uint64_t)sector > UINT64_MAX - count ||
      (uint64_t)count * storage->geometry.block_bytes > UINT32_MAX)
    {
      return -EINVAL;
    }

  error = storage_enter(storage);
  if (error < 0)
    {
      return error;
    }

  if (storage->closing)
    {
      deadline = storage->prepare_deadline;
    }

  while (completed < count)
    {
      uint32_t chunk = count - completed;
      if (chunk > storage->caps.max_blocks_per_request)
        {
          chunk = storage->caps.max_blocks_per_request;
        }

      write.lba = (uint64_t)sector + completed;
      write.count = chunk;
      write.buffer_bytes = chunk * storage->geometry.block_bytes;
      write.buffer = buffer +
                     (size_t)completed * storage->geometry.block_bytes;
      memset(&progress, 0, sizeof(progress));
      progress.completion.abi.abi_size = sizeof(progress);
      progress.completion.abi.abi_major = 1;
      result = os_block_write_blocks(storage->block, &write, deadline,
                                      &progress);
      if (result.code != OS_OK || progress.completed_blocks != chunk)
        {
          int failure = storage_errno(result.code == OS_OK ?
                                      (os_result){OS_IO_ERROR,
                                                  OS_DOMAIN_STORAGE, 0, 0} :
                                      result);
          storage_mark_write_error(storage, failure, write.lba,
                                    write.count);
          storage_leave(storage);
          return failure;
        }

      storage_note_successful_write(storage, write.lba, write.count);
      completed += chunk;
    }

  storage_leave(storage);
  return count;
}

static int storage_geometry(struct inode *inode, struct geometry *out)
{
  struct fs_typed_storage *storage = inode->i_private;

  if (out == NULL)
    {
      return -EINVAL;
    }

  if (sizeof(blkcnt_t) < 8 &&
      storage->geometry.block_count > UINT32_MAX)
    {
      return -EOVERFLOW;
    }

  memset(out, 0, sizeof(*out));
  out->geo_available = storage->used && !storage->closing;
  out->geo_writeenabled = !storage->geometry.write_protected;
  out->geo_nsectors = storage->geometry.block_count;
  out->geo_sectorsize = storage->geometry.block_bytes;
  return 0;
}

static int storage_ioctl(struct inode *inode, int cmd, unsigned long arg)
{
  struct fs_typed_storage *storage = inode->i_private;
  os_deadline deadline = {UINT64_MAX};
  os_result result;
  int error;

  if (cmd == BIOC_GEOMETRY)
    {
      return storage_geometry(inode, (struct geometry *)(uintptr_t)arg);
    }

  if (cmd != BIOC_FLUSH)
    {
      return -ENOTTY;
    }

  error = storage_enter(storage);
  if (error < 0)
    {
      return error;
    }

  if (storage->closing)
    {
      deadline = storage->prepare_deadline;
    }

  result = os_block_flush(storage->block, deadline);
  storage_note_flush(storage, result);

  storage_leave(storage);
  return storage_errno(result);
}

static const struct block_operations g_storage_bops =
{
  .open = storage_open,
  .close = storage_close,
  .read = storage_read,
  .write = storage_write,
  .geometry = storage_geometry,
  .ioctl = storage_ioctl
};

int fs_typed_storage_acquire(const char *source, const char *fstype,
                             unsigned long mountflags,
                             struct fs_typed_storage **out)
{
  struct fs_typed_storage *slot = NULL;
  os_block_caps caps;
  os_block_session *block;
  os_block_geometry geometry;
  os_device_info info;
  os_device_open_options options;
  os_unknown *unknown = NULL;
  os_result result;
  irqstate_t flags;
  uint32_t i;

  if (out == NULL || source == NULL || fstype == NULL)
    {
      return -EINVAL;
    }

  *out = NULL;
  if (strcmp(fstype, "vfat") != 0)
    {
      return -ENOTSUP;
    }

  memset(&info, 0, sizeof(info));
  info.abi.abi_size = sizeof(info);
  info.abi.abi_major = 1;
  result = os_device_lookup(source, &info);
  if (result.code != OS_OK)
    {
      return storage_errno(result);
    }

  memset(&options, 0, sizeof(options));
  options.abi.abi_size = sizeof(options);
  options.abi.abi_major = 1;
  options.flags = OS_OPEN_SHARED;
  result = os_device_open_checked(source, info.device_id, info.generation,
                                   &options, &unknown);
  if (result.code != OS_OK)
    {
      return storage_errno(result);
    }

  result = os_unknown_query_block(unknown, &block);
  if (result.code != OS_OK)
    {
      os_deadline deadline = {UINT64_MAX};
      os_device_close(unknown, deadline);
      os_unknown_release(unknown);
      return storage_errno(result);
    }

  result = os_unknown_release(unknown);
  if (result.code != OS_OK)
    {
      os_deadline deadline = {UINT64_MAX};
      os_block_close(block, deadline);
      os_block_release(block);
      return storage_errno(result);
    }

  memset(&caps, 0, sizeof(caps));
  caps.abi.abi_size = sizeof(caps);
  caps.abi.abi_major = 1;
  result = os_block_get_caps(block, &caps);
  if (result.code == OS_OK)
    {
      result = os_block_get_geometry(block, &geometry);
    }

  if (result.code == OS_OK &&
      ((caps.capability_mask & 1u) == 0 ||
       ((mountflags & MS_RDONLY) == 0 &&
        ((caps.capability_mask & 2u) == 0 ||
         geometry.write_protected))))
    {
      result = (os_result){OS_PERMISSION_DENIED, OS_DOMAIN_STORAGE, 0, 0};
    }

  if (result.code != OS_OK)
    {
      os_deadline deadline = {UINT64_MAX};
      os_block_close(block, deadline);
      os_block_release(block);
      return storage_errno(result);
    }

  flags = spin_lock_irqsave(&g_storage_lock);
  if (g_transition_active)
    {
      spin_unlock_irqrestore(&g_storage_lock, flags);
      os_deadline deadline = {UINT64_MAX};
      os_block_close(block, deadline);
      os_block_release(block);
      return -EBUSY;
    }

  for (i = 0; i < OS_CFG_STORAGE_MOUNTS; i++)
    {
      if (g_storage[i].used &&
          g_storage[i].device_id == info.device_id &&
          g_storage[i].media_generation == info.generation)
        {
          break;
        }
    }

  if (i == OS_CFG_STORAGE_MOUNTS)
    {
      for (i = 0; i < OS_CFG_STORAGE_MOUNTS; i++)
        {
          if (!g_storage[i].used)
            {
              slot = &g_storage[i];
              memset(slot, 0, sizeof(*slot));
              slot->used = true;
              slot->block = block;
              slot->prepare_deadline.monotonic_ns = UINT64_MAX;
              slot->device_id = info.device_id;
              slot->media_generation = info.generation;
              slot->configuration_epoch = info.configuration_epoch;
              slot->caps = caps;
              slot->geometry = geometry;
              slot->inode.i_private = slot;
              slot->inode.u.i_bops = &g_storage_bops;
              atomic_set(&slot->inode.i_crefs, 1);
              INODE_SET_TYPED_BLOCK(&slot->inode);
              break;
            }
        }
    }

  spin_unlock_irqrestore(&g_storage_lock, flags);
  if (slot == NULL)
    {
      os_deadline deadline = {UINT64_MAX};
      os_block_close(block, deadline);
      os_block_release(block);
      return i < OS_CFG_STORAGE_MOUNTS ? -EBUSY : -ENOMEM;
    }

  *out = slot;
  return 0;
}

struct inode *fs_typed_storage_inode(struct fs_typed_storage *storage)
{
  return storage == NULL ? NULL : &storage->inode;
}

void fs_typed_storage_bound(struct fs_typed_storage *storage, void *handle)
{
  irqstate_t flags = spin_lock_irqsave(&g_storage_lock);
  storage->handle = handle;
  spin_unlock_irqrestore(&g_storage_lock, flags);
}

void fs_typed_storage_published(struct fs_typed_storage *storage,
                                struct inode *mountpoint)
{
  irqstate_t flags = spin_lock_irqsave(&g_storage_lock);
  storage->mountpoint = mountpoint;
  spin_unlock_irqrestore(&g_storage_lock, flags);
}

static int storage_prepare_with_deadline(struct fs_typed_storage *storage,
    unsigned int flags, os_deadline deadline)
{
  os_result result;
  irqstate_t guard;
  int error;

  if (storage == NULL || flags != 0)
    {
      return -EINVAL;
    }

  guard = spin_lock_irqsave(&g_storage_lock);
  if (!storage->used || storage->closing || storage->handle == NULL)
    {
      spin_unlock_irqrestore(&g_storage_lock, guard);
      return -EBUSY;
    }

  storage->closing = true;
  storage->prepare_owner = nxsched_gettid();
  storage->prepare_deadline = deadline;
  while (storage->active_calls != 0)
    {
      uint64_t remaining;
      spin_unlock_irqrestore(&g_storage_lock, guard);
      if (deadline.monotonic_ns == UINT64_MAX)
        {
          error = nxsem_wait_uninterruptible(&g_storage_changed);
        }
      else
        {
          struct timespec clock_now;
          uint64_t now;
          uint32_t wait_ticks;
          if (clock_gettime(CLOCK_MONOTONIC, &clock_now) < 0)
            {
              fs_typed_storage_unmount_abort(storage);
              return -EIO;
            }

          now = (uint64_t)clock_now.tv_sec * 1000000000ull +
                clock_now.tv_nsec;
          if (now >= deadline.monotonic_ns)
            {
              fs_typed_storage_unmount_abort(storage);
              return -ETIMEDOUT;
            }

          remaining = deadline.monotonic_ns - now;
          wait_ticks = remaining / NSEC_PER_TICK >= UINT32_MAX ?
                       UINT32_MAX : NSEC2TICK(remaining);
          error = nxsem_tickwait(&g_storage_changed, wait_ticks);
        }

      if (error < 0 && error != -EINTR && error != -ETIMEDOUT)
        {
          fs_typed_storage_unmount_abort(storage);
          return error;
        }

      guard = spin_lock_irqsave(&g_storage_lock);
    }

  spin_unlock_irqrestore(&g_storage_lock, guard);
  error = fat_typed_prepare_unmount(storage->handle, flags);
  if (error < 0)
    {
      fs_typed_storage_unmount_abort(storage);
      return error;
    }

  result = os_block_flush(storage->block, deadline);
  storage_note_flush(storage, result);
  if (result.code != OS_OK)
    {
      fs_typed_storage_unmount_abort(storage);
      return storage_errno(result);
    }

  guard = spin_lock_irqsave(&g_storage_lock);
  if (storage->sticky_error != 0)
    {
      error = storage->sticky_error;
      spin_unlock_irqrestore(&g_storage_lock, guard);
      fs_typed_storage_unmount_abort(storage);
      return error;
    }

  storage->prepare_owner = 0;
  spin_unlock_irqrestore(&g_storage_lock, guard);
  return 0;
}

int fs_typed_storage_prepare_unmount(struct fs_typed_storage *storage,
                                     unsigned int flags)
{
  os_deadline deadline = {UINT64_MAX};
  return storage_prepare_with_deadline(storage, flags, deadline);
}

void fs_typed_storage_unbound(struct fs_typed_storage *storage)
{
  irqstate_t flags = spin_lock_irqsave(&g_storage_lock);
  storage->handle = NULL;
  spin_unlock_irqrestore(&g_storage_lock, flags);
}

int fs_typed_storage_cleanup(struct fs_typed_storage *storage)
{
  os_deadline deadline = {UINT64_MAX};
  os_result result;

  if (storage == NULL || !storage->used || storage->handle != NULL ||
      storage->active_calls != 0 || storage->bops_opens != 0)
    {
      return -EBUSY;
    }

  if (!storage->session_closed)
    {
      result = os_block_close(storage->block, deadline);
      if (result.code != OS_OK)
        {
          return storage_errno(result);
        }

      storage->session_closed = true;
    }

  if (!storage->session_released)
    {
      result = os_block_release(storage->block);
      if (result.code != OS_OK)
        {
          return storage_errno(result);
        }

      storage->session_released = true;
      storage->block = NULL;
    }

  inode_release(&storage->inode);
  return 0;
}

struct fs_typed_storage *fs_typed_storage_from_inode(struct inode *inode)
{
  return inode != NULL && INODE_IS_TYPED_BLOCK(inode) ?
         inode->i_private : NULL;
}

struct fs_typed_storage *fs_typed_storage_from_handle(void *handle)
{
  struct fs_typed_storage *found = NULL;
  irqstate_t flags;
  uint32_t i;

  if (handle == NULL)
    {
      return NULL;
    }

  flags = spin_lock_irqsave(&g_storage_lock);

  for (i = 0; i < OS_CFG_STORAGE_MOUNTS; i++)
    {
      if (g_storage[i].used && g_storage[i].handle == handle)
        {
          found = &g_storage[i];
          break;
        }
    }

  spin_unlock_irqrestore(&g_storage_lock, flags);
  return found;
}

struct fs_typed_storage *fs_typed_storage_from_placeholder(struct inode *inode)
{
  struct fs_typed_storage *found = NULL;
  irqstate_t flags;
  uint32_t i;

  if (inode == NULL ||
      !INODE_IS_TYPE(inode, FSNODEFLAG_TYPE_TYPED_MOUNT_BUSY))
    {
      return NULL;
    }

  flags = spin_lock_irqsave(&g_storage_lock);
  for (i = 0; i < OS_CFG_STORAGE_MOUNTS; i++)
    {
      if (g_storage[i].used && g_storage[i].handle == NULL &&
          g_storage[i].mountpoint == inode &&
          inode->i_private == &g_storage[i])
        {
          found = &g_storage[i];
          break;
        }
    }

  spin_unlock_irqrestore(&g_storage_lock, flags);
  return found;
}

void fs_typed_storage_cleanup_failed(struct fs_typed_storage *storage)
{
  irqstate_t flags = spin_lock_irqsave(&g_storage_lock);
  storage->unmount_active = false;
  spin_unlock_irqrestore(&g_storage_lock, flags);
}

void fs_typed_storage_unmount_abort(struct fs_typed_storage *storage)
{
  irqstate_t flags = spin_lock_irqsave(&g_storage_lock);
  if (storage->handle != NULL)
    {
      storage->closing = false;
      storage->prepare_owner = 0;
      storage->prepare_deadline.monotonic_ns = UINT64_MAX;
    }

  storage->unmount_active = false;

  spin_unlock_irqrestore(&g_storage_lock, flags);
}

void fs_typed_storage_inode_free(struct inode *inode)
{
  struct fs_typed_storage *storage = inode->i_private;
  irqstate_t flags = spin_lock_irqsave(&g_storage_lock);
  memset(storage, 0, sizeof(*storage));
  spin_unlock_irqrestore(&g_storage_lock, flags);
}

bool fs_typed_storage_transition_active(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_storage_lock);
  bool active = g_transition_active;
  spin_unlock_irqrestore(&g_storage_lock, flags);
  return active;
}

int fs_typed_storage_unmount_claim(struct fs_typed_storage *storage)
{
  irqstate_t flags = spin_lock_irqsave(&g_storage_lock);
  if (storage == NULL || !storage->used || g_transition_active ||
      storage->unmount_active)
    {
      spin_unlock_irqrestore(&g_storage_lock, flags);
      return -EBUSY;
    }

  storage->unmount_active = true;
  spin_unlock_irqrestore(&g_storage_lock, flags);
  return 0;
}

static os_result storage_service_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_STORAGE, 0, 0};
  return result;
}

static bool storage_service_affected(const struct fs_typed_storage *storage,
    const os_runtime_service_options *options)
{
  uint32_t i;
  for (i = 0; i < options->affected_count; i++)
    {
      if (options->affected_devices[i] == storage->device_id)
        {
          return true;
        }
    }

  return false;
}

static os_result storage_service_prepare(void *context,
    const os_runtime_service_options *options,
    os_runtime_service_cookie **out)
{
  irqstate_t flags;
  uint32_t i;

  (void)context;
  if (options == NULL || out == NULL ||
      options->abi.abi_size < sizeof(*options) ||
      options->abi.abi_major != 1)
    {
      return storage_service_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  flags = spin_lock_irqsave(&g_storage_lock);
  if (g_transition_active)
    {
      spin_unlock_irqrestore(&g_storage_lock, flags);
      return storage_service_result(OS_BUSY);
    }

  memset(&g_storage_cookie, 0, sizeof(g_storage_cookie));
  for (i = 0; i < OS_CFG_STORAGE_MOUNTS; i++)
    {
      if (!g_storage[i].used ||
          !storage_service_affected(&g_storage[i], options))
        {
          continue;
        }

      if (g_storage[i].handle == NULL || g_storage[i].closing ||
          g_storage[i].unmount_active ||
          g_storage[i].mountpoint == NULL)
        {
          spin_unlock_irqrestore(&g_storage_lock, flags);
          return storage_service_result(OS_BUSY);
        }

      g_storage_cookie.pinned[i] = 1;
    }

  g_storage_cookie.active = true;
  g_storage_cookie.source_epoch = options->source_epoch;
  g_storage_cookie.actual_epoch = options->source_epoch;
  g_transition_active = true;
  *out = &g_storage_cookie;
  spin_unlock_irqrestore(&g_storage_lock, flags);
  return storage_service_result(OS_OK);
}

static void storage_service_unfreeze(struct fs_typed_storage *storage)
{
  if (storage->mountpoint != NULL)
    {
      inode_lock();
      if (INODE_IS_TYPE(storage->mountpoint,
                        FSNODEFLAG_TYPE_TYPED_MOUNT_BUSY))
        {
          INODE_SET_MOUNTPT(storage->mountpoint);
        }

      inode_unlock();
    }

  fs_typed_storage_unmount_abort(storage);
}

static os_result storage_service_freeze(void *context,
    os_runtime_service_cookie *cookie, os_deadline deadline)
{
  uint32_t i;
  int error;

  (void)context;
  (void)deadline;
  if (cookie != &g_storage_cookie || !cookie->active)
    {
      return storage_service_result(OS_INVALID_ARGUMENT);
    }

  for (i = 0; i < OS_CFG_STORAGE_MOUNTS; i++)
    {
      struct fs_typed_storage *storage = &g_storage[i];
      if (cookie->pinned[i] == 0)
        {
          continue;
        }

      inode_lock();
      if (storage->mountpoint == NULL ||
          !INODE_IS_MOUNTPT(storage->mountpoint) ||
          atomic_read(&storage->mountpoint->i_crefs) > 2)
        {
          inode_unlock();
          error = -EBUSY;
          goto fail;
        }

      INODE_SET_TYPED_MOUNT_BUSY(storage->mountpoint);
      inode_unlock();
      error = storage_prepare_with_deadline(storage, 0, deadline);
      if (error < 0)
        {
          goto fail;
        }

      cookie->frozen[i] = 1;
    }

  return storage_service_result(OS_OK);

fail:
  for (uint32_t j = 0; j <= i; j++)
    {
      if (cookie->pinned[j] != 0)
        {
          storage_service_unfreeze(&g_storage[j]);
          cookie->frozen[j] = 0;
        }
    }

  return storage_service_result(error == -EBUSY ? OS_BUSY : OS_IO_ERROR);
}

static os_result storage_service_commit(void *context,
    os_runtime_service_cookie *cookie, os_epoch applied_epoch)
{
  (void)context;
  if (cookie != &g_storage_cookie || !cookie->active || applied_epoch == 0)
    {
      return storage_service_result(OS_INVALID_ARGUMENT);
    }

  cookie->actual_epoch = applied_epoch;
  return storage_service_result(OS_OK);
}

static os_result storage_service_restore(void *context,
    os_runtime_service_cookie *cookie, os_epoch actual_epoch)
{
  (void)context;
  if (cookie != &g_storage_cookie || !cookie->active || actual_epoch == 0)
    {
      return storage_service_result(OS_INVALID_ARGUMENT);
    }

  cookie->actual_epoch = actual_epoch;
  return storage_service_result(OS_OK);
}

static os_result storage_service_retire_unavailable(
    struct fs_typed_storage *storage)
{
#ifdef CONFIG_FS_FAT
  struct inode *returned = NULL;
  int error;

  if (storage->handle == NULL)
    {
      return storage->mountpoint != NULL &&
             INODE_IS_TYPE(storage->mountpoint,
                           FSNODEFLAG_TYPE_TYPED_MOUNT_BUSY) &&
             storage->mountpoint->u.i_mops == NULL &&
             storage->mountpoint->i_private == storage ?
             storage_service_result(OS_OK) :
             storage_service_result(OS_BUSY);
    }

  error = g_fat_operations.unbind(storage->handle, &returned, 0);
  if (error != 0)
    {
      return storage_service_result(error > 0 || error == -EBUSY ?
                                    OS_BUSY : OS_IO_ERROR);
    }

  fs_typed_storage_unbound(storage);
  inode_lock();
  if (storage->mountpoint != NULL)
    {
      INODE_SET_TYPED_MOUNT_BUSY(storage->mountpoint);
      storage->mountpoint->i_private = storage;
      storage->mountpoint->u.i_mops = NULL;
    }

  inode_unlock();
  inode_release(returned != NULL ? returned : &storage->inode);
  return storage_service_result(OS_OK);
#else
  (void)storage;
  return storage_service_result(OS_UNSUPPORTED);
#endif
}

static os_result storage_service_release(void *context,
    os_runtime_service_cookie *cookie)
{
  os_device_info info;
  os_result result;
  irqstate_t flags;
  uint32_t i;

  (void)context;
  if (cookie != &g_storage_cookie || !cookie->active ||
      cookie->actual_epoch == 0)
    {
      return storage_service_result(OS_INVALID_ARGUMENT);
    }

  memset(cookie->compatible, 0, sizeof(cookie->compatible));
  for (i = 0; i < OS_CFG_STORAGE_MOUNTS; i++)
    {
      if (cookie->pinned[i] == 0)
        {
          continue;
        }

      memset(&info, 0, sizeof(info));
      info.abi.abi_size = sizeof(info);
      info.abi.abi_major = 1;
      cookie->compatible[i] = os_device_get_info(g_storage[i].device_id,
          g_storage[i].media_generation, &info).code == OS_OK &&
          info.generation == g_storage[i].media_generation &&
          info.configuration_epoch == cookie->actual_epoch;
      if (!cookie->compatible[i])
        {
          if (cookie->frozen[i] == 0)
            {
              return storage_service_result(OS_BUSY);
            }

          result = storage_service_retire_unavailable(&g_storage[i]);
          if (result.code != OS_OK)
            {
              return result;
            }
        }
    }

  for (i = 0; i < OS_CFG_STORAGE_MOUNTS; i++)
    {
      if (cookie->pinned[i] != 0 && cookie->compatible[i] &&
          g_storage[i].handle != NULL)
        {
          g_storage[i].configuration_epoch = cookie->actual_epoch;
          storage_service_unfreeze(&g_storage[i]);
        }
    }

  flags = spin_lock_irqsave(&g_storage_lock);
  g_transition_active = false;
  memset(cookie, 0, sizeof(*cookie));
  spin_unlock_irqrestore(&g_storage_lock, flags);
  return storage_service_result(OS_OK);
}

static const os_runtime_service_ops g_storage_service_ops =
{
  .abi = {sizeof(os_runtime_service_ops), 1, 0},
  .prepare = storage_service_prepare,
  .freeze = storage_service_freeze,
  .commit = storage_service_commit,
  .restore = storage_service_restore,
  .release = storage_service_release
};

int fs_typed_storage_service_register(uint32_t service_id,
    const uint64_t *boot_consumers, uint32_t consumer_count)
{
  os_runtime_service_desc desc;
  os_result result;

  if (service_id == 0 ||
      (consumer_count != 0 && boot_consumers == NULL))
    {
      return -EINVAL;
    }

  memset(&desc, 0, sizeof(desc));
  desc.abi.abi_size = sizeof(desc);
  desc.abi.abi_major = 1;
  desc.service_id = service_id;
  desc.kind = 1;
  desc.consumers = boot_consumers;
  desc.consumer_count = consumer_count;
  desc.capabilities = 1u | 2u | 8u;
  result = os_runtime_service_register(&desc, &g_storage_service_ops, NULL);
  return storage_errno(result);
}
