#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/block/block_internal.h>
#include <drivers/typed/core/internal.h>
#include <string.h>

static inline os_result am_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_STORAGE, 0u, 0u);
}

static bool am_prepare_info_out(os_block_automount_info *out,
                                char *dev_path_buf,
                                size_t dev_path_buf_size,
                                char *mount_point_buf,
                                size_t mount_point_buf_size)
{
  if (out == NULL ||
      (dev_path_buf == NULL && dev_path_buf_size > 0u) ||
      (mount_point_buf == NULL && mount_point_buf_size > 0u))
    {
      return false;
    }

  memset(out, 0, sizeof(*out));
  if (dev_path_buf != NULL && dev_path_buf_size > 0u)
    {
      dev_path_buf[0] = '\0';
    }
  if (mount_point_buf != NULL && mount_point_buf_size > 0u)
    {
      mount_point_buf[0] = '\0';
    }

  return true;
}

#if (defined(__NuttX__) || defined(OS_BLOCK_AUTOMOUNT_HOST_TEST)) && \
    defined(CONFIG_OS_BLOCK_AUTOMOUNT) && !defined(CONFIG_DISABLE_MOUNTPOINT)

#include <errno.h>
#include <inttypes.h>
#include <nuttx/fs/fs.h>
#include <nuttx/mutex.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <stdio.h>

#ifdef __NuttX__
#  include <nuttx/kthread.h>
#  include <sys/mount.h>
#  include <syslog.h>
#elif defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <Windows.h>
#else
#  include <pthread.h>
#endif

#ifndef __NuttX__
#  ifndef MNT_FORCE
#    define MNT_FORCE 1
#  endif
int os_block_am_host_mount(const char *source, const char *target,
                           const char *fstype);
int os_block_am_host_umount2(const char *target, unsigned int flags);
#endif

#ifndef CONFIG_OS_BLOCK_AUTOMOUNT_STACKSIZE
#  define CONFIG_OS_BLOCK_AUTOMOUNT_STACKSIZE 4096
#endif
#ifndef CONFIG_OS_BLOCK_AUTOMOUNT_PRIORITY
#  define CONFIG_OS_BLOCK_AUTOMOUNT_PRIORITY 100
#endif

#define AM_EV_INSERTED   (1u << 0)
#define AM_EV_REMOVED    (1u << 1)
#define AM_EV_BOOT_MOUNT (1u << 2)

typedef struct block_automount_slot
{
  struct block_automount_slot *next;
  os_block_listener            listener;
  os_block_port               *port;
  size_t                       fstype_offset;
  uint32_t                     pending_events;
  uint32_t                     insert_count;
  uint32_t                     remove_count;
  uint32_t                     mount_ok_count;
  uint32_t                     mount_fail_count;
  int                          last_mount_errno;
  bool                         running;
  bool                         present;
  bool                         mounted;
  bool                         suspended;
  char                         str_blob[]; /* mount_point\0 + fstype\0 */
} block_automount_slot;

static inline const char *am_slot_dev_path(const block_automount_slot *slot)
{
  return (slot != NULL && slot->port != NULL &&
          slot->port->config.vfs_path != NULL)
           ? slot->port->config.vfs_path
           : "";
}

static inline const char *am_slot_mount_point(const block_automount_slot *slot)
{
  return slot->str_blob;
}

static inline const char *am_slot_fstype(const block_automount_slot *slot)
{
  return &slot->str_blob[slot->fstype_offset];
}

typedef struct block_automount_mgr
{
  spinlock_t ev_lock;
  mutex_t    ctrl_lock;
  mutex_t    mount_lock;
  sem_t      ev_sem;
  sem_t      stopped_sem;
#ifdef __NuttX__
  pid_t      tid;
#elif defined(_WIN32)
  HANDLE     thread_handle;
#else
  pthread_t  thread_handle;
  bool       thread_valid;
#endif
  uint32_t   slot_count;
  uint32_t   worker_spawn_count;
  bool       locks_inited;
  bool       sync_inited;
  bool       worker_running;
  bool       worker_stop_req;
} block_automount_mgr;

static block_automount_slot *g_am_head;

static block_automount_mgr g_am_mgr =
{
  .ev_lock    = SP_UNLOCKED,
#ifdef __NuttX__
  .ctrl_lock  = NXMUTEX_INITIALIZER,
  .mount_lock = NXMUTEX_INITIALIZER,
  .tid        = -1,
  .locks_inited = true,
#elif defined(_WIN32)
  .thread_handle = NULL,
  .locks_inited  = false,
#else
  .thread_valid  = false,
  .locks_inited  = false,
#endif
};

static inline void *am_zalloc(size_t bytes)
{
  return os_typed_zalloc(bytes);
}

static inline void am_free(void *ptr)
{
  os_typed_free(ptr);
}

static int am_ensure_locks(void)
{
#ifdef __NuttX__
  return 0;
#else
  irqstate_t flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  if (!g_am_mgr.locks_inited)
    {
      if (nxmutex_init(&g_am_mgr.ctrl_lock) != 0)
        {
          spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
          return -ENOMEM;
        }
      if (nxmutex_init(&g_am_mgr.mount_lock) != 0)
        {
          (void)nxmutex_destroy(&g_am_mgr.ctrl_lock);
          spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
          return -ENOMEM;
        }
      g_am_mgr.locks_inited = true;
    }
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
  return 0;
#endif
}

static int am_fs_mount(const char *dev_path,
                       const char *mount_point,
                       const char *fstype)
{
#ifdef __NuttX__
  return nx_mount(dev_path, mount_point, fstype, 0, NULL);
#else
  return os_block_am_host_mount(dev_path, mount_point, fstype);
#endif
}

static int am_fs_umount2(const char *mount_point, unsigned int flags)
{
#ifdef __NuttX__
  return nx_umount2(mount_point, flags);
#else
  return os_block_am_host_umount2(mount_point, flags);
#endif
}

/* Caller MUST hold g_am_mgr.ev_lock */
static block_automount_slot *am_find_slot_by_port_locked(const os_block_port *port)
{
  block_automount_slot *cur = g_am_head;

  while (cur != NULL)
    {
      if (cur->port == port)
        {
          return cur;
        }
      cur = cur->next;
    }

  return NULL;
}

static void am_copy_str(const char *src,
                        char *buf,
                        size_t buf_size,
                        const char **out_ptr,
                        size_t *out_len)
{
  size_t len = (src != NULL) ? strlen(src) : 0u;

  *out_len = len;
  if (buf != NULL && buf_size > 0u)
    {
      size_t copy_len = len < (buf_size - 1u) ? len : (buf_size - 1u);
      if (copy_len > 0u)
        {
          memcpy(buf, src, copy_len);
        }
      buf[copy_len] = '\0';
      *out_ptr = buf;
    }
  else
    {
      *out_ptr = NULL;
    }
}

/* Caller MUST hold g_am_mgr.ev_lock */
static void am_fill_info_locked(const block_automount_slot *slot,
                                os_block_automount_info *out,
                                char *dev_path_buf,
                                size_t dev_path_buf_size,
                                char *mount_point_buf,
                                size_t mount_point_buf_size)
{
  if (slot == NULL || !slot->running)
    {
      return;
    }

  out->running          = slot->running;
  out->present          = slot->present;
  out->mounted          = slot->mounted;
  out->suspended        = slot->suspended;
  out->insert_count     = slot->insert_count;
  out->remove_count     = slot->remove_count;
  out->mount_ok_count   = slot->mount_ok_count;
  out->mount_fail_count = slot->mount_fail_count;
  out->last_mount_errno = slot->last_mount_errno;
  am_copy_str(am_slot_dev_path(slot),
              dev_path_buf,
              dev_path_buf_size,
              &out->dev_path,
              &out->dev_path_len);
  am_copy_str(am_slot_mount_point(slot),
              mount_point_buf,
              mount_point_buf_size,
              &out->mount_point,
              &out->mount_point_len);
}

static void automount_on_event(os_block_listener *self, uint32_t events)
{
  block_automount_slot *slot =
    OS_CONTAINER_OF(self, block_automount_slot, listener);
  uint32_t bits = 0u;
  irqstate_t flags;

  if ((events & OS_BLOCK_EV_MEDIA_INSERTED) != 0u)
    {
      bits |= AM_EV_INSERTED;
    }
  if ((events & OS_BLOCK_EV_MEDIA_REMOVED) != 0u)
    {
      bits |= AM_EV_REMOVED;
    }
  if (bits == 0u)
    {
      return;
    }

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  slot->pending_events |= bits;
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

  (void)nxsem_post(&g_am_mgr.ev_sem);
}

/* Caller MUST hold g_am_mgr.mount_lock */
static int automount_do_unmount_slot_locked(block_automount_slot *slot,
                                            bool force)
{
  int rc = am_fs_umount2(am_slot_mount_point(slot), force ? MNT_FORCE : 0u);
  irqstate_t flags;

  if (rc == 0 || (force && (rc == -ENOENT || rc == -EINVAL)))
    {
      flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
      slot->mounted = false;
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
      return 0;
    }

  return rc;
}

/* Caller MUST hold g_am_mgr.mount_lock */
static void automount_try_mount_slot_locked(block_automount_slot *slot,
                                            bool at_boot)
{
  const char *dev_path = am_slot_dev_path(slot);
  const char *mount_point = am_slot_mount_point(slot);
  const char *fstype = am_slot_fstype(slot);
  int rc;
  irqstate_t flags;
  bool skip;

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  skip = slot->suspended || !slot->running || slot->mounted ||
         g_am_mgr.worker_stop_req;
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
  if (skip)
    {
      return;
    }

  rc = am_fs_mount(dev_path, mount_point, fstype);
  if (rc == 0)
    {
      os_block_info geo;
      bool avail = false;
      bool changed = false;
      bool writable = false;
      uint64_t mib = 0u;

      memset(&geo, 0, sizeof(geo));
      if (os_block_vfs_probe_geometry(slot->port,
                                      &geo,
                                      &avail,
                                      &changed,
                                      &writable).code == OS_OK && avail)
        {
          uint64_t bytes = geo.sector_count * (uint64_t)geo.sector_bytes;
          mib = bytes >> 20;
        }
      (void)mib;

      flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
      slot->mounted = true;
      slot->mount_ok_count++;
      slot->last_mount_errno = 0;
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

#ifdef __NuttX__
      if (at_boot)
        {
          syslog(LOG_NOTICE,
                 "[SD-AUTO] Card present at boot (%s) -> mounted at %s (%s, %" PRIu64 " MiB)\n",
                 dev_path,
                 mount_point,
                 fstype,
                 mib);
        }
      else
        {
          syslog(LOG_NOTICE,
                 "[SD-AUTO] Card INSERTED (%s) -> mounted at %s (%s, %" PRIu64 " MiB)\n",
                 dev_path,
                 mount_point,
                 fstype,
                 mib);
        }
#else
      (void)at_boot;
#endif
    }
  else
    {
      int err = (rc < 0) ? -rc : rc;

      flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
      slot->mounted = false;
      slot->mount_fail_count++;
      slot->last_mount_errno = err;
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

#ifdef __NuttX__
      if (at_boot)
        {
          syslog(LOG_NOTICE,
                 "[SD-AUTO] Card present at boot (%s), mount at %s failed "
                 "(errno=%d; if unformatted run 'mkfatfs %s')\n",
                 dev_path,
                 mount_point,
                 err,
                 dev_path);
        }
      else
        {
          syslog(LOG_NOTICE,
                 "[SD-AUTO] Card INSERTED (%s), mount at %s failed "
                 "(errno=%d; if unformatted run 'mkfatfs %s')\n",
                 dev_path,
                 mount_point,
                 err,
                 dev_path);
        }
#endif
    }
}

/* Caller MUST hold g_am_mgr.mount_lock */
static void automount_process_slot_events_locked(block_automount_slot *slot,
                                                 uint32_t ev)
{
  irqstate_t flags;
  bool was_mounted;

  /* Always process REMOVED before INSERTED so any stale mount is torn down
   * prior to mounting a newly inserted card on rapid hot-swap.
   */
  if ((ev & AM_EV_REMOVED) != 0u)
    {
      flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
      slot->remove_count++;
      slot->present = false;
      was_mounted = slot->mounted;
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

      if (was_mounted)
        {
          int um_rc = automount_do_unmount_slot_locked(slot, true);
#ifdef __NuttX__
          syslog(LOG_NOTICE,
                 "[SD-AUTO] Card REMOVED (%s) -> unmounted %s (rc=%d)\n",
                 am_slot_dev_path(slot),
                 am_slot_mount_point(slot),
                 um_rc);
#else
          (void)um_rc;
#endif
        }
      else
        {
#ifdef __NuttX__
          syslog(LOG_NOTICE,
                 "[SD-AUTO] Card REMOVED (%s)\n",
                 am_slot_dev_path(slot));
#endif
        }
    }

  if ((ev & AM_EV_INSERTED) != 0u)
    {
      bool live_present = true;
      bool is_suspended;

      if ((ev & AM_EV_REMOVED) != 0u)
        {
          (void)os_block_query_port_presence(slot->port, &live_present);
        }

      flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
      slot->insert_count++;
      slot->present = live_present;
      was_mounted = slot->mounted;
      is_suspended = slot->suspended;
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

      if (!is_suspended)
        {
          if (was_mounted)
            {
              (void)automount_do_unmount_slot_locked(slot, true);
            }

          if (live_present)
            {
              automount_try_mount_slot_locked(slot, false);
            }
        }
    }
  else if ((ev & AM_EV_BOOT_MOUNT) != 0u && (ev & AM_EV_REMOVED) == 0u)
    {
      bool boot_present;
      bool is_suspended;

      flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
      boot_present = slot->present;
      is_suspended = slot->suspended;
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

      if (boot_present && !is_suspended)
        {
          automount_try_mount_slot_locked(slot, true);
        }
    }
}

static void automount_worker_body(void)
{
  /* Pure event-driven shared worker loop for ALL active block slots:
   * ZERO polling, ONE thread stack shared across 1..N cards!
   */
  for (;;)
    {
      block_automount_slot *target = NULL;
      uint32_t ev = 0u;
      bool stop_now = false;
      irqstate_t flags;

      flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
      stop_now = g_am_mgr.worker_stop_req;
      if (!stop_now)
        {
          block_automount_slot *cur = g_am_head;
          while (cur != NULL)
            {
              if (cur->pending_events != 0u)
                {
                  target = cur;
                  break;
                }
              cur = cur->next;
            }
        }
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

      if (stop_now)
        {
          break;
        }

      if (target == NULL)
        {
          (void)nxsem_wait_uninterruptible(&g_am_mgr.ev_sem);
          continue;
        }

      if (nxmutex_lock(&g_am_mgr.mount_lock) < 0)
        {
          continue;
        }

      /* Re-scan under mount_lock + ev_lock so target cannot be unlinked or
       * freed while mount_lock is held.
       */
      target = NULL;
      ev = 0u;
      flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
      stop_now = g_am_mgr.worker_stop_req;
      if (!stop_now)
        {
          block_automount_slot *cur = g_am_head;
          while (cur != NULL)
            {
              if (cur->pending_events != 0u)
                {
                  target = cur;
                  ev = cur->pending_events;
                  cur->pending_events = 0u;
                  break;
                }
              cur = cur->next;
            }
        }
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

      if (stop_now)
        {
          (void)nxmutex_unlock(&g_am_mgr.mount_lock);
          break;
        }

      if (target != NULL && ev != 0u)
        {
          automount_process_slot_events_locked(target, ev);
        }

      (void)nxmutex_unlock(&g_am_mgr.mount_lock);
    }

  {
    irqstate_t flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
#ifdef __NuttX__
    g_am_mgr.tid = -1;
#endif
    g_am_mgr.worker_stop_req = false;
    spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
  }

  (void)nxsem_post(&g_am_mgr.stopped_sem);
}

#ifdef __NuttX__
static int automount_thread(int argc, FAR char *argv[])
{
  (void)argc;
  (void)argv;
  automount_worker_body();
  return 0;
}
#elif defined(_WIN32)
static DWORD WINAPI automount_host_thread(LPVOID arg)
{
  (void)arg;
  automount_worker_body();
  return 0u;
}
#else
static void *automount_host_thread(void *arg)
{
  (void)arg;
  automount_worker_body();
  return NULL;
}
#endif

/* Caller MUST hold g_am_mgr.ctrl_lock and MUST NOT hold g_am_mgr.mount_lock */
static void automount_stop_worker_locked(void)
{
  irqstate_t flags;
  bool running;

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  running = g_am_mgr.worker_running;
  if (running)
    {
      g_am_mgr.worker_stop_req = true;
    }
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

  if (!running)
    {
      return;
    }

  (void)nxsem_post(&g_am_mgr.ev_sem);
  (void)nxsem_wait_uninterruptible(&g_am_mgr.stopped_sem);

#ifdef __NuttX__
#elif defined(_WIN32)
  if (g_am_mgr.thread_handle != NULL)
    {
      (void)WaitForSingleObject(g_am_mgr.thread_handle, 2000u);
      CloseHandle(g_am_mgr.thread_handle);
      g_am_mgr.thread_handle = NULL;
    }
#else
  if (g_am_mgr.thread_valid)
    {
      (void)pthread_join(g_am_mgr.thread_handle, NULL);
      g_am_mgr.thread_valid = false;
    }
#endif

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  g_am_mgr.worker_running = false;
  g_am_mgr.worker_stop_req = false;
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
}

static os_result automount_start_port(os_block_port *port,
                                      const char *mount_point,
                                      const char *fstype)
{
  os_block_info info;
  os_block_media_state init_state;
  block_automount_slot *slot;
  block_automount_slot *cur;
  size_t mp_len;
  size_t fs_len;
  irqstate_t flags;
  os_result res;
  bool need_spawn;

  if (port == NULL || mount_point == NULL || mount_point[0] != '/' ||
      fstype == NULL || fstype[0] == '\0')
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  if (!port->vfs_registered ||
      port->config.vfs_path == NULL ||
      port->config.vfs_path[0] == '\0')
    {
      return am_res(OS_UNSUPPORTED);
    }

  mp_len = strlen(mount_point);
  fs_len = strlen(fstype);
  if (mp_len >= SIZE_MAX - sizeof(block_automount_slot) - 1u ||
      fs_len >= SIZE_MAX - sizeof(block_automount_slot) - mp_len - 2u)
    {
      return am_res(OS_NO_MEMORY);
    }

  if (am_ensure_locks() != 0)
    {
      return am_res(OS_NO_MEMORY);
    }

  if (nxmutex_lock(&g_am_mgr.ctrl_lock) < 0)
    {
      return am_res(OS_IO_ERROR);
    }

  if (nxmutex_lock(&g_am_mgr.mount_lock) < 0)
    {
      (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
      return am_res(OS_IO_ERROR);
    }

  /* Reject duplicate block port or duplicate mount point ONLY; different
   * cards mount concurrently on the shared worker thread!
   */
  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  cur = g_am_head;
  while (cur != NULL)
    {
      if (cur->port == port ||
          strcmp(am_slot_mount_point(cur), mount_point) == 0)
        {
          spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
          (void)nxmutex_unlock(&g_am_mgr.mount_lock);
          (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
          return am_res(OS_BUSY);
        }
      cur = cur->next;
    }
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

  memset(&info, 0, sizeof(info));
  res = port->hw->ops->get_info(port->hw, &info);
  if (res.code != OS_OK)
    {
      (void)nxmutex_unlock(&g_am_mgr.mount_lock);
      (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
      return res;
    }
  if ((info.flags & OS_BLOCK_FLAG_REMOVABLE) == 0u)
    {
      (void)nxmutex_unlock(&g_am_mgr.mount_lock);
      (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
      return am_res(OS_UNSUPPORTED);
    }

  if (!g_am_mgr.sync_inited)
    {
      if (nxsem_init(&g_am_mgr.ev_sem, 0, 0) != 0)
        {
          (void)nxmutex_unlock(&g_am_mgr.mount_lock);
          (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
          return am_res(OS_NO_MEMORY);
        }
      if (nxsem_init(&g_am_mgr.stopped_sem, 0, 0) != 0)
        {
          (void)nxsem_destroy(&g_am_mgr.ev_sem);
          (void)nxmutex_unlock(&g_am_mgr.mount_lock);
          (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
          return am_res(OS_NO_MEMORY);
        }
      (void)nxsem_set_protocol(&g_am_mgr.ev_sem, SEM_PRIO_NONE);
      (void)nxsem_set_protocol(&g_am_mgr.stopped_sem, SEM_PRIO_NONE);
      g_am_mgr.sync_inited = true;
    }

  slot = (block_automount_slot *)am_zalloc(sizeof(block_automount_slot) +
                                           mp_len + 1u + fs_len + 1u);
  if (slot == NULL)
    {
      (void)nxmutex_unlock(&g_am_mgr.mount_lock);
      (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
      return am_res(OS_NO_MEMORY);
    }

  slot->port = port;
  slot->listener.on_event = automount_on_event;
  slot->running = true;
  slot->fstype_offset = mp_len + 1u;
  memcpy(slot->str_blob, mount_point, mp_len + 1u);
  memcpy(&slot->str_blob[slot->fstype_offset], fstype, fs_len + 1u);

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  need_spawn = !g_am_mgr.worker_running;
  if (need_spawn)
    {
      g_am_mgr.worker_stop_req = false;
    }
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

  if (need_spawn)
    {
      os_typed_sem_drain(&g_am_mgr.ev_sem);
      os_typed_sem_drain(&g_am_mgr.stopped_sem);
    }

  memset(&init_state, 0, sizeof(init_state));
  res = os_block_watch_media_port(port,
                                  &slot->listener,
                                  OS_BLOCK_EV_MEDIA_INSERTED |
                                  OS_BLOCK_EV_MEDIA_REMOVED,
                                  &init_state);
  if (res.code != OS_OK)
    {
      am_free(slot);
      (void)nxmutex_unlock(&g_am_mgr.mount_lock);
      (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
      return res;
    }

  /* Append slot to tail of intrusive list preserving start order */
  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  slot->present = init_state.present;
  if (init_state.present)
    {
      slot->pending_events |= AM_EV_BOOT_MOUNT;
    }
  slot->next = NULL;
  if (g_am_head == NULL)
    {
      g_am_head = slot;
    }
  else
    {
      block_automount_slot *tail = g_am_head;
      while (tail->next != NULL)
        {
          tail = tail->next;
        }
      tail->next = slot;
    }
  g_am_mgr.slot_count++;
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

  if (need_spawn)
    {
#ifdef __NuttX__
      pid_t tid = kthread_create("sd_automount",
                                 CONFIG_OS_BLOCK_AUTOMOUNT_PRIORITY,
                                 CONFIG_OS_BLOCK_AUTOMOUNT_STACKSIZE,
                                 automount_thread,
                                 NULL);
      if (tid < 0)
        {
          flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
          {
            block_automount_slot **pp = &g_am_head;
            while (*pp != NULL)
              {
                if (*pp == slot)
                  {
                    *pp = slot->next;
                    g_am_mgr.slot_count--;
                    break;
                  }
                pp = &(*pp)->next;
              }
            g_am_mgr.tid = -1;
          }
          spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

          (void)os_block_unwatch_media_port(port, &slot->listener);
          am_free(slot);
          (void)nxmutex_unlock(&g_am_mgr.mount_lock);
          (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
          return am_res(OS_NO_MEMORY);
        }

      flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
      g_am_mgr.tid = tid;
      g_am_mgr.worker_running = true;
      g_am_mgr.worker_spawn_count++;
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
#elif defined(_WIN32)
      HANDLE th = CreateThread(NULL, 0, automount_host_thread, NULL, 0, NULL);
      if (th == NULL)
        {
          flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
          {
            block_automount_slot **pp = &g_am_head;
            while (*pp != NULL)
              {
                if (*pp == slot)
                  {
                    *pp = slot->next;
                    g_am_mgr.slot_count--;
                    break;
                  }
                pp = &(*pp)->next;
              }
            g_am_mgr.thread_handle = NULL;
          }
          spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

          (void)os_block_unwatch_media_port(port, &slot->listener);
          am_free(slot);
          (void)nxmutex_unlock(&g_am_mgr.mount_lock);
          (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
          return am_res(OS_NO_MEMORY);
        }

      flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
      g_am_mgr.thread_handle = th;
      g_am_mgr.worker_running = true;
      g_am_mgr.worker_spawn_count++;
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
#else
      if (pthread_create(&g_am_mgr.thread_handle, NULL,
                         automount_host_thread, NULL) != 0)
        {
          flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
          {
            block_automount_slot **pp = &g_am_head;
            while (*pp != NULL)
              {
                if (*pp == slot)
                  {
                    *pp = slot->next;
                    g_am_mgr.slot_count--;
                    break;
                  }
                pp = &(*pp)->next;
              }
            g_am_mgr.thread_valid = false;
          }
          spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

          (void)os_block_unwatch_media_port(port, &slot->listener);
          am_free(slot);
          (void)nxmutex_unlock(&g_am_mgr.mount_lock);
          (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
          return am_res(OS_NO_MEMORY);
        }

      flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
      g_am_mgr.thread_valid = true;
      g_am_mgr.worker_running = true;
      g_am_mgr.worker_spawn_count++;
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
#endif
    }

#ifdef __NuttX__
  if (!init_state.present)
    {
      syslog(LOG_NOTICE,
             "[SD-AUTO] Watching %s -> %s (no card inserted, interrupt-driven)\n",
             am_slot_dev_path(slot),
             am_slot_mount_point(slot));
    }
#endif

  (void)nxmutex_unlock(&g_am_mgr.mount_lock);
  (void)nxsem_post(&g_am_mgr.ev_sem);
  (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
  return OS_RESULT_OK;
}

static os_result automount_stop_port(os_block_port *port)
{
  block_automount_slot *slot = NULL;
  irqstate_t flags;
  bool was_mounted = false;
  bool list_empty = false;

  if (up_interrupt_context())
    {
      return am_res(OS_INVALID_CONTEXT);
    }
  if (port == NULL)
    {
      return am_res(OS_INVALID_ARGUMENT);
    }
  if (am_ensure_locks() != 0)
    {
      return am_res(OS_NO_MEMORY);
    }

  if (nxmutex_lock(&g_am_mgr.ctrl_lock) < 0)
    {
      return am_res(OS_IO_ERROR);
    }

  if (nxmutex_lock(&g_am_mgr.mount_lock) < 0)
    {
      (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
      return am_res(OS_IO_ERROR);
    }

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  {
    block_automount_slot **pp = &g_am_head;
    while (*pp != NULL)
      {
        if ((*pp)->port == port)
          {
            slot = *pp;
            *pp = slot->next;
            slot->next = NULL;
            slot->running = false;
            was_mounted = slot->mounted;
            if (g_am_mgr.slot_count > 0u)
              {
                g_am_mgr.slot_count--;
              }
            break;
          }
        pp = &(*pp)->next;
      }
    list_empty = (g_am_head == NULL);
  }
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

  if (slot == NULL)
    {
      (void)nxmutex_unlock(&g_am_mgr.mount_lock);
      (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
      return am_res(OS_NOT_FOUND);
    }

  (void)os_block_unwatch_media_port(slot->port, &slot->listener);

  if (was_mounted)
    {
      int um_rc = automount_do_unmount_slot_locked(slot, true);
#ifdef __NuttX__
      syslog(LOG_NOTICE,
             "[SD-AUTO] Stopped %s (unmounted %s, rc=%d)\n",
             am_slot_dev_path(slot),
             am_slot_mount_point(slot),
             um_rc);
#else
      (void)um_rc;
#endif
    }

  (void)nxmutex_unlock(&g_am_mgr.mount_lock);
  am_free(slot);

  if (list_empty)
    {
      automount_stop_worker_locked();
    }

  (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
  return OS_RESULT_OK;
}

static os_result automount_suspend_port(os_block_port *port, bool force)
{
  block_automount_slot *slot;
  irqstate_t flags;
  bool any_running;
  bool was_suspended;
  bool was_mounted;

  if (up_interrupt_context())
    {
      return am_res(OS_INVALID_CONTEXT);
    }
  if (port == NULL)
    {
      return am_res(OS_INVALID_ARGUMENT);
    }
  if (am_ensure_locks() != 0)
    {
      return am_res(OS_NO_MEMORY);
    }

  if (nxmutex_lock(&g_am_mgr.ctrl_lock) < 0)
    {
      return am_res(OS_IO_ERROR);
    }

  if (nxmutex_lock(&g_am_mgr.mount_lock) < 0)
    {
      (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
      return am_res(OS_IO_ERROR);
    }

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  any_running = (g_am_head != NULL);
  slot = am_find_slot_by_port_locked(port);
  was_suspended = (slot != NULL) ? slot->suspended : false;
  was_mounted = (slot != NULL) ? slot->mounted : false;
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

  if (!any_running)
    {
      (void)nxmutex_unlock(&g_am_mgr.mount_lock);
      (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
      return OS_RESULT_OK;
    }

  if (slot == NULL)
    {
      (void)nxmutex_unlock(&g_am_mgr.mount_lock);
      (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
      return am_res(OS_NOT_FOUND);
    }

  if (was_suspended && !was_mounted)
    {
      (void)nxmutex_unlock(&g_am_mgr.mount_lock);
      (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
      return OS_RESULT_OK;
    }

  if (was_mounted)
    {
      int rc = automount_do_unmount_slot_locked(slot, force);
      if (rc < 0)
        {
          /* NEVER set suspended=true when graceful unmount fails with -EBUSY! */
          (void)nxmutex_unlock(&g_am_mgr.mount_lock);
          (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
          if (!force && rc == -EBUSY)
            {
              return am_res(OS_BUSY);
            }
          return am_res(OS_IO_ERROR);
        }
    }

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  slot->suspended = true;
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

  (void)nxmutex_unlock(&g_am_mgr.mount_lock);
  (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
  return OS_RESULT_OK;
}

static os_result automount_resume_port(os_block_port *port)
{
  block_automount_slot *slot;
  irqstate_t flags;
  bool any_running;
  bool live_present = false;

  if (up_interrupt_context())
    {
      return am_res(OS_INVALID_CONTEXT);
    }
  if (port == NULL)
    {
      return am_res(OS_INVALID_ARGUMENT);
    }
  if (am_ensure_locks() != 0)
    {
      return am_res(OS_NO_MEMORY);
    }

  if (nxmutex_lock(&g_am_mgr.ctrl_lock) < 0)
    {
      return am_res(OS_IO_ERROR);
    }

  if (nxmutex_lock(&g_am_mgr.mount_lock) < 0)
    {
      (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
      return am_res(OS_IO_ERROR);
    }

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  any_running = (g_am_head != NULL);
  slot = am_find_slot_by_port_locked(port);
  if (slot != NULL)
    {
      slot->suspended = false;
      live_present = slot->present;
    }
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

  if (!any_running)
    {
      (void)nxmutex_unlock(&g_am_mgr.mount_lock);
      (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
      return OS_RESULT_OK;
    }

  if (slot == NULL)
    {
      (void)nxmutex_unlock(&g_am_mgr.mount_lock);
      (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
      return am_res(OS_NOT_FOUND);
    }

  if (os_block_query_port_presence(port, &live_present).code == OS_OK)
    {
      flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
      slot->present = live_present;
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
    }

  if (live_present)
    {
      automount_try_mount_slot_locked(slot, false);
    }

  (void)nxmutex_unlock(&g_am_mgr.mount_lock);
  (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
  return OS_RESULT_OK;
}

static os_result automount_get_info_port(os_block_port *port,
                                         os_block_automount_info *out,
                                         char *dev_path_buf,
                                         size_t dev_path_buf_size,
                                         char *mount_point_buf,
                                         size_t mount_point_buf_size)
{
  block_automount_slot *slot;
  irqstate_t flags;

  if (port == NULL ||
      !am_prepare_info_out(out,
                           dev_path_buf,
                           dev_path_buf_size,
                           mount_point_buf,
                           mount_point_buf_size))
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  slot = am_find_slot_by_port_locked(port);
  am_fill_info_locked(slot,
                      out,
                      dev_path_buf,
                      dev_path_buf_size,
                      mount_point_buf,
                      mount_point_buf_size);
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

  return (slot != NULL) ? OS_RESULT_OK : am_res(OS_NOT_FOUND);
}

os_result os_block_automount_start(const os_block_alias *alias,
                                   const char *mount_point,
                                   const char *fstype)
{
  os_block_port *port = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return am_res(OS_INVALID_CONTEXT);
    }
  if (alias == NULL || alias->name == NULL ||
      mount_point == NULL || mount_point[0] != '/' ||
      fstype == NULL || fstype[0] == '\0')
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  res = os_block_resolve_port_by_alias(alias, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return automount_start_port(port, mount_point, fstype);
}

os_result os_block_automount_start_path(const char *path,
                                        const char *mount_point,
                                        const char *fstype)
{
  os_block_port *port = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return am_res(OS_INVALID_CONTEXT);
    }
  if (path == NULL ||
      mount_point == NULL || mount_point[0] != '/' ||
      fstype == NULL || fstype[0] == '\0')
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  res = os_block_resolve_port_by_path(path, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return automount_start_port(port, mount_point, fstype);
}

os_result os_block_automount_stop_all(void)
{
  block_automount_slot *detached;
  irqstate_t flags;

  if (up_interrupt_context())
    {
      return am_res(OS_INVALID_CONTEXT);
    }

  if (am_ensure_locks() != 0)
    {
      return am_res(OS_NO_MEMORY);
    }

  if (nxmutex_lock(&g_am_mgr.ctrl_lock) < 0)
    {
      return am_res(OS_IO_ERROR);
    }

  if (nxmutex_lock(&g_am_mgr.mount_lock) < 0)
    {
      (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
      return am_res(OS_IO_ERROR);
    }

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  detached = g_am_head;
  g_am_head = NULL;
  g_am_mgr.slot_count = 0u;
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

  while (detached != NULL)
    {
      block_automount_slot *slot = detached;
      bool was_mounted;

      detached = slot->next;
      slot->next = NULL;

      flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
      slot->running = false;
      was_mounted = slot->mounted;
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

      (void)os_block_unwatch_media_port(slot->port, &slot->listener);

      if (was_mounted)
        {
          int um_rc = automount_do_unmount_slot_locked(slot, true);
#ifdef __NuttX__
          syslog(LOG_NOTICE,
                 "[SD-AUTO] Stopped (unmounted %s, rc=%d)\n",
                 am_slot_mount_point(slot),
                 um_rc);
#else
          (void)um_rc;
#endif
        }

      am_free(slot);
    }

  (void)nxmutex_unlock(&g_am_mgr.mount_lock);

  automount_stop_worker_locked();

  (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
  return OS_RESULT_OK;
}

os_result os_block_automount_stop_alias(const os_block_alias *alias)
{
  os_block_port *port = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return am_res(OS_INVALID_CONTEXT);
    }
  if (alias == NULL || alias->name == NULL)
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  res = os_block_resolve_port_by_alias(alias, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return automount_stop_port(port);
}

os_result os_block_automount_stop_path(const char *path)
{
  os_block_port *port = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return am_res(OS_INVALID_CONTEXT);
    }
  if (path == NULL)
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  res = os_block_resolve_port_by_path(path, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return automount_stop_port(port);
}

os_result os_block_automount_suspend(const os_block_alias *alias, bool force)
{
  os_block_port *port = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return am_res(OS_INVALID_CONTEXT);
    }
  if (alias == NULL || alias->name == NULL)
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  res = os_block_resolve_port_by_alias(alias, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return automount_suspend_port(port, force);
}

os_result os_block_automount_resume(const os_block_alias *alias)
{
  os_block_port *port = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return am_res(OS_INVALID_CONTEXT);
    }
  if (alias == NULL || alias->name == NULL)
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  res = os_block_resolve_port_by_alias(alias, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return automount_resume_port(port);
}

os_result os_block_automount_suspend_path(const char *path, bool force)
{
  os_block_port *port = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return am_res(OS_INVALID_CONTEXT);
    }
  if (path == NULL)
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  res = os_block_resolve_port_by_path(path, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return automount_suspend_port(port, force);
}

os_result os_block_automount_resume_path(const char *path)
{
  os_block_port *port = NULL;
  os_result res;

  if (up_interrupt_context())
    {
      return am_res(OS_INVALID_CONTEXT);
    }
  if (path == NULL)
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  res = os_block_resolve_port_by_path(path, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return automount_resume_port(port);
}

os_result os_block_automount_get_info_alias(const os_block_alias *alias,
                                            os_block_automount_info *out,
                                            char *dev_path_buf,
                                            size_t dev_path_buf_size,
                                            char *mount_point_buf,
                                            size_t mount_point_buf_size)
{
  os_block_port *port = NULL;
  os_result res;

  if (!am_prepare_info_out(out,
                           dev_path_buf,
                           dev_path_buf_size,
                           mount_point_buf,
                           mount_point_buf_size))
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  if (alias == NULL || alias->name == NULL)
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  res = os_block_resolve_port_by_alias(alias, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return automount_get_info_port(port,
                                 out,
                                 dev_path_buf,
                                 dev_path_buf_size,
                                 mount_point_buf,
                                 mount_point_buf_size);
}

os_result os_block_automount_get_info_path(const char *path,
                                           os_block_automount_info *out,
                                           char *dev_path_buf,
                                           size_t dev_path_buf_size,
                                           char *mount_point_buf,
                                           size_t mount_point_buf_size)
{
  os_block_port *port = NULL;
  os_result res;

  if (!am_prepare_info_out(out,
                           dev_path_buf,
                           dev_path_buf_size,
                           mount_point_buf,
                           mount_point_buf_size))
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  if (path == NULL)
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  res = os_block_resolve_port_by_path(path, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  return automount_get_info_port(port,
                                 out,
                                 dev_path_buf,
                                 dev_path_buf_size,
                                 mount_point_buf,
                                 mount_point_buf_size);
}

uint32_t os_block_automount_count(void)
{
  irqstate_t flags;
  uint32_t count;

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  count = g_am_mgr.slot_count;
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
  return count;
}

os_result os_block_automount_get_info_at(uint32_t index,
                                         os_block_automount_info *out,
                                         char *dev_path_buf,
                                         size_t dev_path_buf_size,
                                         char *mount_point_buf,
                                         size_t mount_point_buf_size)
{
  block_automount_slot *cur;
  irqstate_t flags;
  uint32_t i = 0u;

  if (!am_prepare_info_out(out,
                           dev_path_buf,
                           dev_path_buf_size,
                           mount_point_buf,
                           mount_point_buf_size))
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  cur = g_am_head;
  while (cur != NULL && i < index)
    {
      cur = cur->next;
      i++;
    }
  am_fill_info_locked(cur,
                      out,
                      dev_path_buf,
                      dev_path_buf_size,
                      mount_point_buf,
                      mount_point_buf_size);
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

  return (cur != NULL) ? OS_RESULT_OK : am_res(OS_NOT_FOUND);
}

uint32_t os_block_automount_worker_spawn_count(void)
{
  irqstate_t flags;
  uint32_t count;

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  count = g_am_mgr.worker_spawn_count;
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
  return count;
}

void os_block_automount_boot(void)
{
  uint32_t count = os_block_count_automount_ports();
  uint32_t i;

  /* Zero runtime footprint when the active DTB has no removable VFS block port:
   * no kthread, no mount point, and no syslog noise.
   */
  if (count == 0u)
    {
      return;
    }

  if (count == 1u)
    {
      os_block_port *port = os_block_get_automount_port_at(0u);
      if (port != NULL)
        {
          (void)automount_start_port(port, "/mnt/sd", "vfat");
        }
      return;
    }

  for (i = 0u; i < count; i++)
    {
      os_block_port *port = os_block_get_automount_port_at(i);
      char mp[24];

      if (port == NULL)
        {
          continue;
        }

      snprintf(mp, sizeof(mp), "/mnt/sd%u", (unsigned)i);
      (void)automount_start_port(port, mp, "vfat");
    }
}

void os_block_automount_reset(void)
{
  irqstate_t flags;

  (void)os_block_automount_stop_all();

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  g_am_mgr.worker_spawn_count = 0u;
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
}

#else /* !(__NuttX__ || OS_BLOCK_AUTOMOUNT_HOST_TEST) || !CONFIG_OS_BLOCK_AUTOMOUNT || CONFIG_DISABLE_MOUNTPOINT */

os_result os_block_automount_start(const os_block_alias *alias,
                                   const char *mount_point,
                                   const char *fstype)
{
  (void)alias;
  (void)mount_point;
  (void)fstype;
  return am_res(OS_UNSUPPORTED);
}

os_result os_block_automount_start_path(const char *path,
                                        const char *mount_point,
                                        const char *fstype)
{
  (void)path;
  (void)mount_point;
  (void)fstype;
  return am_res(OS_UNSUPPORTED);
}

os_result os_block_automount_stop_all(void)
{
  return am_res(OS_UNSUPPORTED);
}

os_result os_block_automount_stop_alias(const os_block_alias *alias)
{
  (void)alias;
  return am_res(OS_UNSUPPORTED);
}

os_result os_block_automount_stop_path(const char *path)
{
  (void)path;
  return am_res(OS_UNSUPPORTED);
}

os_result os_block_automount_suspend(const os_block_alias *alias, bool force)
{
  (void)alias;
  (void)force;
  return OS_RESULT_OK;
}

os_result os_block_automount_resume(const os_block_alias *alias)
{
  (void)alias;
  return OS_RESULT_OK;
}

os_result os_block_automount_suspend_path(const char *path, bool force)
{
  (void)path;
  (void)force;
  return OS_RESULT_OK;
}

os_result os_block_automount_resume_path(const char *path)
{
  (void)path;
  return OS_RESULT_OK;
}

os_result os_block_automount_get_info_alias(const os_block_alias *alias,
                                            os_block_automount_info *out,
                                            char *dev_path_buf,
                                            size_t dev_path_buf_size,
                                            char *mount_point_buf,
                                            size_t mount_point_buf_size)
{
  (void)alias;
  (void)am_prepare_info_out(out,
                            dev_path_buf,
                            dev_path_buf_size,
                            mount_point_buf,
                            mount_point_buf_size);
  return am_res(OS_UNSUPPORTED);
}

os_result os_block_automount_get_info_path(const char *path,
                                           os_block_automount_info *out,
                                           char *dev_path_buf,
                                           size_t dev_path_buf_size,
                                           char *mount_point_buf,
                                           size_t mount_point_buf_size)
{
  (void)path;
  (void)am_prepare_info_out(out,
                            dev_path_buf,
                            dev_path_buf_size,
                            mount_point_buf,
                            mount_point_buf_size);
  return am_res(OS_UNSUPPORTED);
}

uint32_t os_block_automount_count(void)
{
  return 0u;
}

os_result os_block_automount_get_info_at(uint32_t index,
                                         os_block_automount_info *out,
                                         char *dev_path_buf,
                                         size_t dev_path_buf_size,
                                         char *mount_point_buf,
                                         size_t mount_point_buf_size)
{
  (void)index;
  (void)am_prepare_info_out(out,
                            dev_path_buf,
                            dev_path_buf_size,
                            mount_point_buf,
                            mount_point_buf_size);
  return am_res(OS_UNSUPPORTED);
}

uint32_t os_block_automount_worker_spawn_count(void)
{
  return 0u;
}

void os_block_automount_boot(void)
{
}

void os_block_automount_reset(void)
{
}

#endif /* (__NuttX__ || OS_BLOCK_AUTOMOUNT_HOST_TEST) && CONFIG_OS_BLOCK_AUTOMOUNT && !CONFIG_DISABLE_MOUNTPOINT */
