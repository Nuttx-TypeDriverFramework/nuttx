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
#  include <nuttx/signal.h>
#  include <signal.h>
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
#ifndef CONFIG_OS_BLOCK_AUTOMOUNT_MOUNT_PREFIX
#  define CONFIG_OS_BLOCK_AUTOMOUNT_MOUNT_PREFIX "/mnt/sd"
#endif
#ifndef CONFIG_OS_BLOCK_AUTOMOUNT_FSTYPE
#  define CONFIG_OS_BLOCK_AUTOMOUNT_FSTYPE "vfat"
#endif

#define AM_EV_INSERTED   (1u << 0)
#define AM_EV_REMOVED    (1u << 1)
#define AM_EV_BOOT_MOUNT (1u << 2)

/* Single flexible blob holds dev_path\0 + mount_point\0 + fstype\0 with exact
 * byte sizing (zero fixed path cap, zero post-start deref of port->config).
 */
typedef struct block_automount_slot
{
  struct block_automount_slot *next;
  os_block_listener            listener;
  os_block_port               *port;
  size_t                       mp_offset;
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
  char                         str_blob[];
} block_automount_slot;

static inline const char *am_slot_dev_path(const block_automount_slot *slot)
{
  return slot->str_blob;
}

static inline const char *am_slot_mount_point(const block_automount_slot *slot)
{
  return &slot->str_blob[slot->mp_offset];
}

static inline const char *am_slot_fstype(const block_automount_slot *slot)
{
  return &slot->str_blob[slot->fstype_offset];
}

/* Lock order: ctrl_lock -> mount_lock -> (block locks / ev_lock). */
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
  bool       sync_inited;
  bool       worker_running;
  bool       worker_stop_req;
} block_automount_mgr;

static block_automount_slot *g_am_head;

static block_automount_mgr g_am_mgr =
{
  .ev_lock = SP_UNLOCKED,
#ifdef __NuttX__
  .ctrl_lock  = NXMUTEX_INITIALIZER,
  .mount_lock = NXMUTEX_INITIALIZER,
  .tid        = -1,
#elif defined(_WIN32)
  .thread_handle = NULL,
#else
  .thread_valid  = false,
#endif
};

#if !defined(__NuttX__) && defined(_WIN32)
static INIT_ONCE g_am_locks_once = INIT_ONCE_STATIC_INIT;
static int g_am_locks_rc;

static BOOL CALLBACK am_init_locks_win32(PINIT_ONCE once, PVOID param,
                                         PVOID *ctx)
{
  (void)once;
  (void)param;
  (void)ctx;

  if (nxmutex_init(&g_am_mgr.ctrl_lock) != 0)
    {
      g_am_locks_rc = -ENOMEM;
      return TRUE;
    }
  if (nxmutex_init(&g_am_mgr.mount_lock) != 0)
    {
      (void)nxmutex_destroy(&g_am_mgr.ctrl_lock);
      g_am_locks_rc = -ENOMEM;
      return TRUE;
    }
  g_am_locks_rc = 0;
  return TRUE;
}
#elif !defined(__NuttX__)
static pthread_once_t g_am_locks_once = PTHREAD_ONCE_INIT;
static int g_am_locks_rc;

static void am_init_locks_posix(void)
{
  if (nxmutex_init(&g_am_mgr.ctrl_lock) != 0)
    {
      g_am_locks_rc = -ENOMEM;
      return;
    }
  if (nxmutex_init(&g_am_mgr.mount_lock) != 0)
    {
      (void)nxmutex_destroy(&g_am_mgr.ctrl_lock);
      g_am_locks_rc = -ENOMEM;
      return;
    }
  g_am_locks_rc = 0;
}
#endif

static int am_ensure_locks(void)
{
#ifdef __NuttX__
  return 0;
#elif defined(_WIN32)
  (void)InitOnceExecuteOnce(&g_am_locks_once, am_init_locks_win32, NULL, NULL);
  return g_am_locks_rc;
#else
  (void)pthread_once(&g_am_locks_once, am_init_locks_posix);
  return g_am_locks_rc;
#endif
}

static os_result am_lock_ctrl_mount(bool force)
{
  if (am_ensure_locks() != 0)
    {
      return am_res(OS_NO_MEMORY);
    }

  if (force)
    {
      os_typed_mutex_lock_force(&g_am_mgr.ctrl_lock);
      os_typed_mutex_lock_force(&g_am_mgr.mount_lock);
      return OS_RESULT_OK;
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
  return OS_RESULT_OK;
}

static void am_unlock_ctrl_mount(void)
{
  (void)nxmutex_unlock(&g_am_mgr.mount_lock);
  (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
}

/* Caller holds ctrl_lock; worker must be stopped and watcher list empty. */
static void am_destroy_sync_locked(void)
{
  if (g_am_mgr.sync_inited && !g_am_mgr.worker_running && g_am_head == NULL)
    {
      (void)nxsem_destroy(&g_am_mgr.stopped_sem);
      (void)nxsem_destroy(&g_am_mgr.ev_sem);
      g_am_mgr.sync_inited = false;
    }
}

static bool am_ensure_sync_locked(void)
{
  if (g_am_mgr.sync_inited)
    {
      return true;
    }

  if (nxsem_init(&g_am_mgr.ev_sem, 0, 0) != 0)
    {
      return false;
    }
  if (nxsem_init(&g_am_mgr.stopped_sem, 0, 0) != 0)
    {
      (void)nxsem_destroy(&g_am_mgr.ev_sem);
      return false;
    }

  (void)nxsem_set_protocol(&g_am_mgr.ev_sem, SEM_PRIO_NONE);
  (void)nxsem_set_protocol(&g_am_mgr.stopped_sem, SEM_PRIO_NONE);
  g_am_mgr.sync_inited = true;
  return true;
}

static int am_fs_mount(const char *dev_path, const char *mount_point,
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

static uint64_t am_sectors_to_mib(uint64_t sectors, uint32_t sector_bytes)
{
  uint64_t hi = (sectors >> 20) * (uint64_t)sector_bytes;
  uint64_t lo = ((sectors & UINT64_C(0xFFFFF)) * (uint64_t)sector_bytes) >> 20;
  return hi + lo;
}

static block_automount_slot *am_find_slot_by_port_locked(
  const os_block_port *port)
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

static block_automount_slot *am_unlink_slot_by_port_locked(
  const os_block_port *port)
{
  block_automount_slot **pp = &g_am_head;

  while (*pp != NULL)
    {
      if ((*pp)->port == port)
        {
          block_automount_slot *slot = *pp;
          *pp = slot->next;
          slot->next = NULL;
          slot->running = false;
          if (g_am_mgr.slot_count > 0u)
            {
              g_am_mgr.slot_count--;
            }
          return slot;
        }
      pp = &(*pp)->next;
    }
  return NULL;
}

static block_automount_slot *am_find_pending_slot_locked(bool consume,
                                                         uint32_t *out_ev)
{
  block_automount_slot *cur = g_am_head;

  while (cur != NULL)
    {
      if (cur->pending_events != 0u)
        {
          if (out_ev != NULL)
            {
              *out_ev = cur->pending_events;
            }
          if (consume)
            {
              cur->pending_events = 0u;
            }
          return cur;
        }
      cur = cur->next;
    }
  return NULL;
}

static void am_copy_str(const char *src, char *buf, size_t buf_size,
                        const char **out_ptr, size_t *out_len)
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

static void am_fill_info_locked(const block_automount_slot *slot,
                                os_block_automount_info *out,
                                char *dev_path_buf, size_t dev_path_buf_size,
                                char *mp_buf, size_t mp_buf_size)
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
  am_copy_str(am_slot_dev_path(slot), dev_path_buf, dev_path_buf_size,
              &out->dev_path, &out->dev_path_len);
  am_copy_str(am_slot_mount_point(slot), mp_buf, mp_buf_size,
              &out->mount_point, &out->mount_point_len);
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

/* Caller holds g_am_mgr.mount_lock */
static int am_unmount_slot_locked(block_automount_slot *slot, bool force)
{
  int rc = am_fs_umount2(am_slot_mount_point(slot), force ? MNT_FORCE : 0u);

  if (rc == 0 || (force && (rc == -ENOENT || rc == -EINVAL)))
    {
      irqstate_t flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
      slot->mounted = false;
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
      return 0;
    }
  return rc;
}

/* Caller holds g_am_mgr.mount_lock */
static void am_try_mount_slot_locked(block_automount_slot *slot, bool at_boot)
{
  const char *dev_path = am_slot_dev_path(slot);
  const char *mount_point = am_slot_mount_point(slot);
  const char *fstype = am_slot_fstype(slot);
  const char *when = at_boot ? "present at boot" : "INSERTED";
  irqstate_t flags;
  bool skip;
  int rc;

  (void)when;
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
      if (os_block_vfs_probe_geometry(slot->port, &geo, &avail,
                                      &changed, &writable).code == OS_OK &&
          avail)
        {
          mib = am_sectors_to_mib(geo.sector_count, geo.sector_bytes);
        }
      (void)mib;

      flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
      slot->mounted = true;
      slot->mount_ok_count = os_typed_sat_add_u32(slot->mount_ok_count, 1u);
      slot->last_mount_errno = 0;
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

#ifdef __NuttX__
      syslog(LOG_NOTICE,
             "[BLK-AUTO] Media %s (%s) -> mounted at %s (%s, %" PRIu64 " MiB)\n",
             when, dev_path, mount_point, fstype, mib);
#endif
    }
  else
    {
      int err = (rc < 0) ? -rc : rc;

      flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
      slot->mounted = false;
      slot->mount_fail_count = os_typed_sat_add_u32(slot->mount_fail_count, 1u);
      slot->last_mount_errno = err;
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

#ifdef __NuttX__
      syslog(LOG_NOTICE,
             "[BLK-AUTO] Media %s (%s), mount at %s failed (errno=%d)\n",
             when, dev_path, mount_point, err);
#endif
    }
}

/* Caller holds g_am_mgr.mount_lock */
static void am_process_slot_events_locked(block_automount_slot *slot,
                                          uint32_t ev)
{
  irqstate_t flags;
  bool was_mounted;

  /* Process REMOVED before INSERTED to tear down stale mounts on hot-swap. */
  if ((ev & AM_EV_REMOVED) != 0u)
    {
      flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
      slot->remove_count = os_typed_sat_add_u32(slot->remove_count, 1u);
      slot->present = false;
      was_mounted = slot->mounted;
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

      if (was_mounted)
        {
          int um_rc = am_unmount_slot_locked(slot, true);
#ifdef __NuttX__
          syslog(LOG_NOTICE,
                 "[BLK-AUTO] Media REMOVED (%s) -> unmounted %s (rc=%d)\n",
                 am_slot_dev_path(slot), am_slot_mount_point(slot), um_rc);
#else
          (void)um_rc;
#endif
        }
#ifdef __NuttX__
      else
        {
          syslog(LOG_NOTICE, "[BLK-AUTO] Media REMOVED (%s)\n",
                 am_slot_dev_path(slot));
        }
#endif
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
      slot->insert_count = os_typed_sat_add_u32(slot->insert_count, 1u);
      slot->present = live_present;
      was_mounted = slot->mounted;
      is_suspended = slot->suspended;
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

      if (!is_suspended)
        {
          if (was_mounted)
            {
              (void)am_unmount_slot_locked(slot, true);
            }
          if (live_present)
            {
              am_try_mount_slot_locked(slot, false);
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
          am_try_mount_slot_locked(slot, true);
        }
    }
}

/* Caller holds ctrl_lock + mount_lock; slot must already be unlinked. */
static void am_teardown_slot_locked(block_automount_slot *slot,
                                    bool was_mounted)
{
  (void)os_block_unwatch_media_port(slot->port, &slot->listener);

  if (was_mounted)
    {
      int um_rc = am_unmount_slot_locked(slot, true);
#ifdef __NuttX__
      syslog(LOG_NOTICE, "[BLK-AUTO] Stopped %s (unmounted %s, rc=%d)\n",
             am_slot_dev_path(slot), am_slot_mount_point(slot), um_rc);
#else
      (void)um_rc;
#endif
    }

  os_typed_free(slot);
}

static void automount_worker_body(void)
{
  irqstate_t flags;

  for (;;)
    {
      block_automount_slot *target;
      uint32_t ev = 0u;
      bool stop_now;

      flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
      stop_now = g_am_mgr.worker_stop_req;
      target = stop_now ? NULL : am_find_pending_slot_locked(false, NULL);
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

      if (stop_now)
        {
          break;
        }
      if (target == NULL)
        {
          if (nxsem_wait_uninterruptible(&g_am_mgr.ev_sem) < 0)
            {
              os_typed_force_wait_backoff();
            }
          continue;
        }

      os_typed_mutex_lock_force(&g_am_mgr.mount_lock);

      flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
      stop_now = g_am_mgr.worker_stop_req;
      target = stop_now ? NULL : am_find_pending_slot_locked(true, &ev);
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

      if (stop_now)
        {
          (void)nxmutex_unlock(&g_am_mgr.mount_lock);
          break;
        }

      if (target != NULL && ev != 0u)
        {
          am_process_slot_events_locked(target, ev);
        }

      (void)nxmutex_unlock(&g_am_mgr.mount_lock);
    }

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
#ifdef __NuttX__
  g_am_mgr.tid = -1;
#endif
  g_am_mgr.worker_stop_req = false;
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
  (void)nxsem_post(&g_am_mgr.stopped_sem);
}

#ifdef __NuttX__
static int automount_thread(int argc, FAR char *argv[])
{
  (void)argc;
  (void)argv;
#  ifdef CONFIG_ENABLE_ALL_SIGNALS
  {
    sigset_t set;
    sigfillset(&set);
    (void)nxsig_procmask(SIG_SETMASK, &set, NULL);
  }
#  endif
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

static bool am_spawn_worker_thread_locked(void)
{
  irqstate_t flags;

#ifdef __NuttX__
  pid_t tid = kthread_create("blk_automount",
                             CONFIG_OS_BLOCK_AUTOMOUNT_PRIORITY,
                             CONFIG_OS_BLOCK_AUTOMOUNT_STACKSIZE,
                             automount_thread, NULL);
  if (tid < 0)
    {
      return false;
    }
  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  g_am_mgr.tid = tid;
#elif defined(_WIN32)
  HANDLE th = CreateThread(NULL, 0, automount_host_thread, NULL, 0, NULL);
  if (th == NULL)
    {
      return false;
    }
  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  g_am_mgr.thread_handle = th;
#else
  if (pthread_create(&g_am_mgr.thread_handle, NULL,
                     automount_host_thread, NULL) != 0)
    {
      return false;
    }
  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  g_am_mgr.thread_valid = true;
#endif
  g_am_mgr.worker_running = true;
  g_am_mgr.worker_spawn_count++;
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
  return true;
}

/* Caller holds ctrl_lock and MUST NOT hold mount_lock. */
static void am_stop_worker_locked(void)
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
      am_destroy_sync_locked();
      return;
    }

  (void)nxsem_post(&g_am_mgr.ev_sem);
  os_typed_sem_drain_guaranteed_post(&g_am_mgr.stopped_sem);

#if !defined(__NuttX__) && defined(_WIN32)
  if (g_am_mgr.thread_handle != NULL)
    {
      (void)WaitForSingleObject(g_am_mgr.thread_handle, INFINITE);
      CloseHandle(g_am_mgr.thread_handle);
      g_am_mgr.thread_handle = NULL;
    }
#elif !defined(__NuttX__)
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

  am_destroy_sync_locked();
}

static block_automount_slot *am_alloc_slot(os_block_port *port,
                                           const char *dev_path,
                                           const char *mount_point,
                                           const char *fstype)
{
  size_t dev_len = strlen(dev_path);
  size_t mp_len = strlen(mount_point);
  size_t fs_len = strlen(fstype);
  size_t head = sizeof(block_automount_slot) + 3u;
  block_automount_slot *slot;

  if (dev_len > SIZE_MAX - head ||
      mp_len > SIZE_MAX - head - dev_len ||
      fs_len > SIZE_MAX - head - dev_len - mp_len)
    {
      return NULL;
    }

  slot = (block_automount_slot *)os_typed_zalloc(head + dev_len + mp_len + fs_len);
  if (slot == NULL)
    {
      return NULL;
    }

  slot->port = port;
  slot->listener.on_event = automount_on_event;
  slot->running = true;
  slot->mp_offset = dev_len + 1u;
  slot->fstype_offset = slot->mp_offset + mp_len + 1u;
  memcpy(slot->str_blob, dev_path, dev_len + 1u);
  memcpy(&slot->str_blob[slot->mp_offset], mount_point, mp_len + 1u);
  memcpy(&slot->str_blob[slot->fstype_offset], fstype, fs_len + 1u);
  return slot;
}

static void am_append_slot_locked(block_automount_slot *slot, bool present)
{
  block_automount_slot **tail = &g_am_head;

  slot->present = present;
  if (present)
    {
      slot->pending_events |= AM_EV_BOOT_MOUNT;
    }
  slot->next = NULL;
  while (*tail != NULL)
    {
      tail = &(*tail)->next;
    }
  *tail = slot;
  g_am_mgr.slot_count++;
}

static os_result am_start_port(os_block_port *port,
                               const char *mount_point,
                               const char *fstype)
{
  os_block_media_state init_state;
  block_automount_slot *slot;
  block_automount_slot *cur;
  const char *dev_path = "";
  irqstate_t flags;
  bool need_spawn;
  os_result res;

  if (port == NULL || mount_point == NULL || mount_point[0] != '/' ||
      fstype == NULL || fstype[0] == '\0')
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(am_lock_ctrl_mount(false));

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  for (cur = g_am_head; cur != NULL; cur = cur->next)
    {
      if (cur->port == port ||
          strcmp(am_slot_mount_point(cur), mount_point) == 0)
        {
          spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
          res = am_res(OS_BUSY);
          goto out_unlock;
        }
    }
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

  /* Validate VFS export + removable flag safely under block lifecycle pin. */
  res = os_block_query_automount_eligible(port, &dev_path);
  if (res.code != OS_OK)
    {
      goto out_unlock;
    }

  if (!am_ensure_sync_locked())
    {
      res = am_res(OS_NO_MEMORY);
      goto out_unlock;
    }

  slot = am_alloc_slot(port, dev_path, mount_point, fstype);
  if (slot == NULL)
    {
      res = am_res(OS_NO_MEMORY);
      goto fail_cleanup_sync;
    }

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
  res = os_block_watch_media_port(port, &slot->listener,
                                  OS_BLOCK_EV_MEDIA_INSERTED |
                                  OS_BLOCK_EV_MEDIA_REMOVED,
                                  &init_state);
  if (res.code != OS_OK)
    {
      os_typed_free(slot);
      goto fail_cleanup_sync;
    }

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  am_append_slot_locked(slot, init_state.present);
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

  if (need_spawn && !am_spawn_worker_thread_locked())
    {
      flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
      (void)am_unlink_slot_by_port_locked(port);
      spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
      (void)os_block_unwatch_media_port(port, &slot->listener);
      os_typed_free(slot);
      res = am_res(OS_NO_MEMORY);
      goto fail_cleanup_sync;
    }

#ifdef __NuttX__
  if (!init_state.present)
    {
      syslog(LOG_NOTICE,
             "[BLK-AUTO] Watching %s -> %s (no media, interrupt-driven)\n",
             am_slot_dev_path(slot), am_slot_mount_point(slot));
    }
#endif

  (void)nxmutex_unlock(&g_am_mgr.mount_lock);
  (void)nxsem_post(&g_am_mgr.ev_sem);
  (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
  return OS_RESULT_OK;

fail_cleanup_sync:
  am_destroy_sync_locked();
out_unlock:
  am_unlock_ctrl_mount();
  return res;
}

static os_result am_stop_port(os_block_port *port)
{
  block_automount_slot *slot;
  irqstate_t flags;
  bool was_mounted = false;
  bool list_empty;

  if (os_typed_in_bad_thread_context())
    {
      return am_res(OS_INVALID_CONTEXT);
    }
  if (port == NULL)
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(am_lock_ctrl_mount(true));

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  slot = am_unlink_slot_by_port_locked(port);
  if (slot != NULL)
    {
      was_mounted = slot->mounted;
    }
  list_empty = (g_am_head == NULL);
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

  if (slot == NULL)
    {
      am_unlock_ctrl_mount();
      return am_res(OS_NOT_FOUND);
    }

  am_teardown_slot_locked(slot, was_mounted);
  (void)nxmutex_unlock(&g_am_mgr.mount_lock);

  if (list_empty)
    {
      am_stop_worker_locked();
    }

  (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
  return OS_RESULT_OK;
}

static os_result am_suspend_port(os_block_port *port, bool force)
{
  block_automount_slot *slot;
  irqstate_t flags;
  bool was_suspended;
  bool was_mounted;
  os_result res = OS_RESULT_OK;

  if (os_typed_in_bad_thread_context())
    {
      return am_res(OS_INVALID_CONTEXT);
    }
  if (port == NULL)
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(am_lock_ctrl_mount(false));

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  slot = am_find_slot_by_port_locked(port);
  was_suspended = (slot != NULL) && slot->suspended;
  was_mounted = (slot != NULL) && slot->mounted;
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

  /* Uniform semantics across 0-slot and N-slot states: unwatched -> NOT_FOUND. */
  if (slot == NULL)
    {
      res = am_res(OS_NOT_FOUND);
      goto out_unlock;
    }

  if (was_suspended && !was_mounted)
    {
      goto out_unlock;
    }

  if (was_mounted)
    {
      int rc = am_unmount_slot_locked(slot, force);
      if (rc < 0)
        {
          /* Never latch suspended=true when graceful unmount returns -EBUSY. */
          res = am_res((!force && rc == -EBUSY) ? OS_BUSY : OS_IO_ERROR);
          goto out_unlock;
        }
    }

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  slot->suspended = true;
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

out_unlock:
  am_unlock_ctrl_mount();
  return res;
}

static os_result am_resume_port(os_block_port *port)
{
  block_automount_slot *slot;
  irqstate_t flags;
  bool live_present = false;

  if (os_typed_in_bad_thread_context())
    {
      return am_res(OS_INVALID_CONTEXT);
    }
  if (port == NULL)
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(am_lock_ctrl_mount(false));

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  slot = am_find_slot_by_port_locked(port);
  if (slot != NULL)
    {
      slot->suspended = false;
      live_present = slot->present;
    }
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);

  /* Uniform semantics across 0-slot and N-slot states: unwatched -> NOT_FOUND. */
  if (slot == NULL)
    {
      am_unlock_ctrl_mount();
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
      am_try_mount_slot_locked(slot, false);
    }

  am_unlock_ctrl_mount();
  return OS_RESULT_OK;
}

static os_result am_get_info_port(os_block_port *port,
                                  os_block_automount_info *out,
                                  char *dev_buf, size_t dev_sz,
                                  char *mp_buf, size_t mp_sz)
{
  block_automount_slot *slot;
  irqstate_t flags;

  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  slot = am_find_slot_by_port_locked(port);
  am_fill_info_locked(slot, out, dev_buf, dev_sz, mp_buf, mp_sz);
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
  return slot != NULL ? OS_RESULT_OK : am_res(OS_NOT_FOUND);
}

/* =========================================================================
 * Public automount API
 * ========================================================================= */

os_result os_block_automount_start(const os_block_alias *alias,
                                   const char *mount_point,
                                   const char *fstype)
{
  os_block_port *port = NULL;

  if (os_typed_in_bad_thread_context())
    {
      return am_res(OS_INVALID_CONTEXT);
    }
  if (mount_point == NULL || mount_point[0] != '/' ||
      fstype == NULL || fstype[0] == '\0')
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_block_resolve_port_by_alias(alias, true, &port));
  return am_start_port(port, mount_point, fstype);
}

os_result os_block_automount_start_path(const char *path,
                                        const char *mount_point,
                                        const char *fstype)
{
  os_block_port *port = NULL;

  if (os_typed_in_bad_thread_context())
    {
      return am_res(OS_INVALID_CONTEXT);
    }
  if (mount_point == NULL || mount_point[0] != '/' ||
      fstype == NULL || fstype[0] == '\0')
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_block_resolve_port_by_path(path, true, &port));
  return am_start_port(port, mount_point, fstype);
}

os_result os_block_automount_stop_all(void)
{
  block_automount_slot *detached;
  irqstate_t flags;

  if (os_typed_in_bad_thread_context())
    {
      return am_res(OS_INVALID_CONTEXT);
    }

  OS_TRY(am_lock_ctrl_mount(true));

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

      am_teardown_slot_locked(slot, was_mounted);
    }

  (void)nxmutex_unlock(&g_am_mgr.mount_lock);
  am_stop_worker_locked();
  (void)nxmutex_unlock(&g_am_mgr.ctrl_lock);
  return OS_RESULT_OK;
}

/* [W4-BLK-P3-1] Use teardown resolver (require_ready=false) so stop succeeds
 * while a port is already marked resetting / unregistered.
 */
os_result os_block_automount_stop_alias(const os_block_alias *alias)
{
  os_block_port *port = NULL;
  OS_TRY(os_block_resolve_port_by_alias(alias, false, &port));
  return am_stop_port(port);
}

os_result os_block_automount_stop_path(const char *path)
{
  os_block_port *port = NULL;
  OS_TRY(os_block_resolve_port_by_path(path, false, &port));
  return am_stop_port(port);
}

os_result os_block_automount_suspend(const os_block_alias *alias, bool force)
{
  os_block_port *port = NULL;
  OS_TRY(os_block_resolve_port_by_alias(alias, true, &port));
  return am_suspend_port(port, force);
}

os_result os_block_automount_resume(const os_block_alias *alias)
{
  os_block_port *port = NULL;
  OS_TRY(os_block_resolve_port_by_alias(alias, true, &port));
  return am_resume_port(port);
}

os_result os_block_automount_suspend_path(const char *path, bool force)
{
  os_block_port *port = NULL;
  OS_TRY(os_block_resolve_port_by_path(path, true, &port));
  return am_suspend_port(port, force);
}

os_result os_block_automount_resume_path(const char *path)
{
  os_block_port *port = NULL;
  OS_TRY(os_block_resolve_port_by_path(path, true, &port));
  return am_resume_port(port);
}

os_result os_block_automount_get_info_alias(const os_block_alias *alias,
                                            os_block_automount_info *out,
                                            char *dev_path_buf,
                                            size_t dev_path_buf_size,
                                            char *mount_point_buf,
                                            size_t mount_point_buf_size)
{
  os_block_port *port = NULL;

  if (!am_prepare_info_out(out, dev_path_buf, dev_path_buf_size,
                           mount_point_buf, mount_point_buf_size))
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_block_resolve_port_by_alias(alias, true, &port));
  return am_get_info_port(port, out, dev_path_buf, dev_path_buf_size,
                          mount_point_buf, mount_point_buf_size);
}

os_result os_block_automount_get_info_path(const char *path,
                                           os_block_automount_info *out,
                                           char *dev_path_buf,
                                           size_t dev_path_buf_size,
                                           char *mount_point_buf,
                                           size_t mount_point_buf_size)
{
  os_block_port *port = NULL;

  if (!am_prepare_info_out(out, dev_path_buf, dev_path_buf_size,
                           mount_point_buf, mount_point_buf_size))
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  OS_TRY(os_block_resolve_port_by_path(path, true, &port));
  return am_get_info_port(port, out, dev_path_buf, dev_path_buf_size,
                          mount_point_buf, mount_point_buf_size);
}

uint32_t os_block_automount_count(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  uint32_t count = g_am_mgr.slot_count;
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

  if (!am_prepare_info_out(out, dev_path_buf, dev_path_buf_size,
                           mount_point_buf, mount_point_buf_size))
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
  am_fill_info_locked(cur, out, dev_path_buf, dev_path_buf_size,
                      mount_point_buf, mount_point_buf_size);
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
  return cur != NULL ? OS_RESULT_OK : am_res(OS_NOT_FOUND);
}

uint32_t os_block_automount_worker_spawn_count(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  uint32_t count = g_am_mgr.worker_spawn_count;
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
  return count;
}

void os_block_automount_boot(void)
{
  const char *prefix = CONFIG_OS_BLOCK_AUTOMOUNT_MOUNT_PREFIX;
  const char *fstype = CONFIG_OS_BLOCK_AUTOMOUNT_FSTYPE;
  uint32_t count = os_block_count_automount_ports();
  size_t prefix_len;
  size_t mp_cap;
  char *mp_buf;
  uint32_t i;

  if (count == 0u || prefix[0] != '/' || fstype[0] == '\0')
    {
      return;
    }

  if (count == 1u)
    {
      os_block_port *port = os_block_get_automount_port_at(0u);
      if (port != NULL)
        {
          (void)am_start_port(port, prefix, fstype);
        }
      return;
    }

  prefix_len = strlen(prefix);
  if (prefix_len > SIZE_MAX - 12u)
    {
      return;
    }
  mp_cap = prefix_len + 12u;
  mp_buf = (char *)os_typed_malloc(mp_cap);
  if (mp_buf == NULL)
    {
      return;
    }

  for (i = 0u; i < count; i++)
    {
      os_block_port *port = os_block_get_automount_port_at(i);
      if (port != NULL)
        {
          (void)snprintf(mp_buf, mp_cap, "%s%" PRIu32, prefix, i);
          (void)am_start_port(port, mp_buf, fstype);
        }
    }

  os_typed_free(mp_buf);
}

void os_block_automount_reset(void)
{
  irqstate_t flags;

  (void)os_block_automount_stop_all();
  flags = spin_lock_irqsave(&g_am_mgr.ev_lock);
  g_am_mgr.worker_spawn_count = 0u;
  spin_unlock_irqrestore(&g_am_mgr.ev_lock, flags);
}

#else /* Automount disabled stubs */

static os_result am_stub_get_info(os_block_automount_info *out,
                                  char *dev_buf, size_t dev_sz,
                                  char *mp_buf, size_t mp_sz)
{
  (void)am_prepare_info_out(out, dev_buf, dev_sz, mp_buf, mp_sz);
  return am_res(OS_UNSUPPORTED);
}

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
  return am_stub_get_info(out, dev_path_buf, dev_path_buf_size,
                          mount_point_buf, mount_point_buf_size);
}

os_result os_block_automount_get_info_path(const char *path,
                                           os_block_automount_info *out,
                                           char *dev_path_buf,
                                           size_t dev_path_buf_size,
                                           char *mount_point_buf,
                                           size_t mount_point_buf_size)
{
  (void)path;
  return am_stub_get_info(out, dev_path_buf, dev_path_buf_size,
                          mount_point_buf, mount_point_buf_size);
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
  return am_stub_get_info(out, dev_path_buf, dev_path_buf_size,
                          mount_point_buf, mount_point_buf_size);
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

#endif
