#include <nuttx/config.h>

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <drivers/typed/block/block_internal.h>
#include <drivers/typed/core/internal.h>

static inline os_result am_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_STORAGE, 0u, 0u);
}

#if (defined(__NuttX__) || defined(OS_BLOCK_AUTOMOUNT_HOST_TEST)) && \
    defined(CONFIG_OS_BLOCK_AUTOMOUNT) && !defined(CONFIG_DISABLE_MOUNTPOINT)

#include <errno.h>
#include <inttypes.h>
#include <nuttx/fs/fs.h>
#include <nuttx/mutex.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <string.h>

#ifdef __NuttX__
#  include <nuttx/kthread.h>
#  include <sys/mount.h>
#  include <syslog.h>
#else
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <Windows.h>
#  ifndef MNT_FORCE
#    define MNT_FORCE 1
#  endif
int os_block_am_host_mount(const char *source, const char *target,
                           const char *fstype);
int os_block_am_host_umount2(const char *target, unsigned int flags);
#endif

#define OS_BLOCK_AM_PATH_CAP   64u
#define OS_BLOCK_AM_FSTYPE_CAP 16u
#define OS_BLOCK_AM_STACK_SIZE 4096
#define OS_BLOCK_AM_PRIORITY   100

#define AM_EV_INSERTED (1u << 0)
#define AM_EV_REMOVED  (1u << 1)

typedef struct block_automount_state
{
  spinlock_t        ev_lock;
  mutex_t           ctrl_lock;
  mutex_t           mount_lock;
  sem_t             ev_sem;
  sem_t             started_sem;
  sem_t             stopped_sem;
  os_block_listener listener;
  os_block_port    *port;
#ifdef __NuttX__
  pid_t             tid;
#else
  HANDLE            thread_handle;
#endif
  os_result         start_res;
  uint32_t          pending_events;
  uint32_t          insert_count;
  uint32_t          remove_count;
  uint32_t          mount_ok_count;
  uint32_t          mount_fail_count;
  int               last_mount_errno;
  bool              locks_inited;
  bool              sync_inited;
  bool              running;
  bool              start_ok;
  bool              present;
  bool              mounted;
  bool              suspended;
  bool              stop_req;
  char              dev_path[OS_BLOCK_AM_PATH_CAP];
  char              mount_point[OS_BLOCK_AM_PATH_CAP];
  char              fstype[OS_BLOCK_AM_FSTYPE_CAP];
  os_block_info     geo_scratch;
} block_automount_state;

static block_automount_state g_am =
{
  .ev_lock    = SP_UNLOCKED,
#ifdef __NuttX__
  .ctrl_lock  = NXMUTEX_INITIALIZER,
  .mount_lock = NXMUTEX_INITIALIZER,
  .tid        = -1,
  .locks_inited = true,
#else
  .thread_handle = NULL,
  .locks_inited  = false,
#endif
};

static int am_ensure_locks(void)
{
#ifdef __NuttX__
  return 0;
#else
  irqstate_t flags = spin_lock_irqsave(&g_am.ev_lock);
  if (!g_am.locks_inited)
    {
      if (nxmutex_init(&g_am.ctrl_lock) != 0)
        {
          spin_unlock_irqrestore(&g_am.ev_lock, flags);
          return -ENOMEM;
        }
      if (nxmutex_init(&g_am.mount_lock) != 0)
        {
          (void)nxmutex_destroy(&g_am.ctrl_lock);
          spin_unlock_irqrestore(&g_am.ev_lock, flags);
          return -ENOMEM;
        }
      g_am.locks_inited = true;
    }
  spin_unlock_irqrestore(&g_am.ev_lock, flags);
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

static void automount_on_event(os_block_listener *self, uint32_t events)
{
  block_automount_state *am =
    OS_CONTAINER_OF(self, block_automount_state, listener);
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

  flags = spin_lock_irqsave(&am->ev_lock);
  am->pending_events |= bits;
  spin_unlock_irqrestore(&am->ev_lock, flags);

  (void)nxsem_post(&am->ev_sem);
}

/* Caller MUST hold g_am.mount_lock */
static int automount_do_unmount_locked(bool force)
{
  int rc = am_fs_umount2(g_am.mount_point, force ? MNT_FORCE : 0u);
  irqstate_t flags;

  if (rc == 0 || (force && (rc == -ENOENT || rc == -EINVAL)))
    {
      flags = spin_lock_irqsave(&g_am.ev_lock);
      g_am.mounted = false;
      spin_unlock_irqrestore(&g_am.ev_lock, flags);
      return 0;
    }

  return rc;
}

/* Caller MUST hold g_am.mount_lock */
static void automount_try_mount_locked(bool at_boot)
{
  int rc;
  irqstate_t flags;
  bool skip;

  flags = spin_lock_irqsave(&g_am.ev_lock);
  skip = g_am.suspended || g_am.stop_req || g_am.mounted;
  spin_unlock_irqrestore(&g_am.ev_lock, flags);
  if (skip)
    {
      return;
    }

  rc = am_fs_mount(g_am.dev_path, g_am.mount_point, g_am.fstype);
  if (rc == 0)
    {
      bool avail = false;
      bool changed = false;
      bool writable = false;
      uint64_t mib = 0u;

      memset(&g_am.geo_scratch, 0, sizeof(g_am.geo_scratch));
      if (os_block_vfs_probe_geometry(g_am.port,
                                      &g_am.geo_scratch,
                                      &avail,
                                      &changed,
                                      &writable).code == OS_OK && avail)
        {
          uint64_t bytes = g_am.geo_scratch.sector_count *
                           (uint64_t)g_am.geo_scratch.sector_bytes;
          mib = bytes >> 20;
        }
      (void)mib;

      flags = spin_lock_irqsave(&g_am.ev_lock);
      g_am.mounted = true;
      g_am.mount_ok_count++;
      g_am.last_mount_errno = 0;
      spin_unlock_irqrestore(&g_am.ev_lock, flags);

#ifdef __NuttX__
      if (at_boot)
        {
          syslog(LOG_NOTICE,
                 "[SD-AUTO] Card present at boot (%s) -> mounted at %s (%s, %" PRIu64 " MiB)\n",
                 g_am.dev_path,
                 g_am.mount_point,
                 g_am.fstype,
                 mib);
        }
      else
        {
          syslog(LOG_NOTICE,
                 "[SD-AUTO] Card INSERTED (%s) -> mounted at %s (%s, %" PRIu64 " MiB)\n",
                 g_am.dev_path,
                 g_am.mount_point,
                 g_am.fstype,
                 mib);
        }
#else
      (void)at_boot;
#endif
    }
  else
    {
      int err = (rc < 0) ? -rc : rc;

      flags = spin_lock_irqsave(&g_am.ev_lock);
      g_am.mounted = false;
      g_am.mount_fail_count++;
      g_am.last_mount_errno = err;
      spin_unlock_irqrestore(&g_am.ev_lock, flags);

#ifdef __NuttX__
      if (at_boot)
        {
          syslog(LOG_NOTICE,
                 "[SD-AUTO] Card present at boot (%s), mount at %s failed "
                 "(errno=%d; if unformatted run 'mkfatfs %s')\n",
                 g_am.dev_path,
                 g_am.mount_point,
                 err,
                 g_am.dev_path);
        }
      else
        {
          syslog(LOG_NOTICE,
                 "[SD-AUTO] Card INSERTED (%s), mount at %s failed "
                 "(errno=%d; if unformatted run 'mkfatfs %s')\n",
                 g_am.dev_path,
                 g_am.mount_point,
                 err,
                 g_am.dev_path);
        }
#endif
    }
}

static void automount_worker_body(void)
{
  os_block_media_state init_state;
  os_result res;
  irqstate_t flags;
  bool was_mounted;

  memset(&init_state, 0, sizeof(init_state));
  memset(&g_am.listener, 0, sizeof(g_am.listener));
  g_am.listener.on_event = automount_on_event;

  res = os_block_watch_media_port(g_am.port,
                                  &g_am.listener,
                                  OS_BLOCK_EV_MEDIA_INSERTED |
                                  OS_BLOCK_EV_MEDIA_REMOVED,
                                  &init_state);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&g_am.ev_lock);
      g_am.start_res = res;
      g_am.start_ok = false;
      g_am.running = false;
#ifdef __NuttX__
      g_am.tid = -1;
#endif
      g_am.port = NULL;
      spin_unlock_irqrestore(&g_am.ev_lock, flags);

      (void)nxsem_post(&g_am.started_sem);
      (void)nxsem_post(&g_am.stopped_sem);
      return;
    }

  flags = spin_lock_irqsave(&g_am.ev_lock);
  g_am.present = init_state.present;
  g_am.mounted = false;
  g_am.suspended = false;
  g_am.start_res = OS_RESULT_OK;
  g_am.start_ok = true;
  g_am.running = true;
  spin_unlock_irqrestore(&g_am.ev_lock, flags);

  (void)nxsem_post(&g_am.started_sem);

  if (init_state.present)
    {
      if (nxmutex_lock(&g_am.mount_lock) == 0)
        {
          automount_try_mount_locked(true);
          (void)nxmutex_unlock(&g_am.mount_lock);
        }
    }
  else
    {
#ifdef __NuttX__
      syslog(LOG_NOTICE,
             "[SD-AUTO] Watching %s -> %s (no card inserted, interrupt-driven)\n",
             g_am.dev_path,
             g_am.mount_point);
#endif
    }

  /* Pure event-driven wait loop: ZERO polling! Sleeps indefinitely on ev_sem
   * until woken by interrupt-driven hot-plug events or an explicit stop.
   */
  for (;;)
    {
      uint32_t ev;
      bool stop_now;

      flags = spin_lock_irqsave(&g_am.ev_lock);
      ev = g_am.pending_events;
      g_am.pending_events = 0u;
      stop_now = g_am.stop_req;
      spin_unlock_irqrestore(&g_am.ev_lock, flags);

      if (stop_now)
        {
          break;
        }

      if (ev == 0u)
        {
          (void)nxsem_wait_uninterruptible(&g_am.ev_sem);
          continue;
        }

      if (nxmutex_lock(&g_am.mount_lock) < 0)
        {
          continue;
        }

      /* Always process REMOVED before INSERTED so any stale mount is torn down
       * prior to mounting a newly inserted card on rapid hot-swap.
       */
      if ((ev & AM_EV_REMOVED) != 0u)
        {
          flags = spin_lock_irqsave(&g_am.ev_lock);
          g_am.remove_count++;
          g_am.present = false;
          was_mounted = g_am.mounted;
          spin_unlock_irqrestore(&g_am.ev_lock, flags);

          if (was_mounted)
            {
              int um_rc = automount_do_unmount_locked(true);
#ifdef __NuttX__
              syslog(LOG_NOTICE,
                     "[SD-AUTO] Card REMOVED (%s) -> unmounted %s (rc=%d)\n",
                     g_am.dev_path,
                     g_am.mount_point,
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
                     g_am.dev_path);
#endif
            }
        }

      if ((ev & AM_EV_INSERTED) != 0u)
        {
          bool live_present = true;
          bool is_suspended;

          if ((ev & AM_EV_REMOVED) != 0u)
            {
              (void)os_block_query_port_presence(g_am.port, &live_present);
            }

          flags = spin_lock_irqsave(&g_am.ev_lock);
          g_am.insert_count++;
          g_am.present = live_present;
          was_mounted = g_am.mounted;
          is_suspended = g_am.suspended;
          spin_unlock_irqrestore(&g_am.ev_lock, flags);

          if (!is_suspended)
            {
              if (was_mounted)
                {
                  (void)automount_do_unmount_locked(true);
                }

              if (live_present)
                {
                  automount_try_mount_locked(false);
                }
            }
        }

      (void)nxmutex_unlock(&g_am.mount_lock);
    }

  (void)os_block_unwatch_media_port(g_am.port, &g_am.listener);

  if (nxmutex_lock(&g_am.mount_lock) == 0)
    {
      flags = spin_lock_irqsave(&g_am.ev_lock);
      was_mounted = g_am.mounted;
      spin_unlock_irqrestore(&g_am.ev_lock, flags);

      if (was_mounted)
        {
          int um_rc = automount_do_unmount_locked(true);
#ifdef __NuttX__
          syslog(LOG_NOTICE,
                 "[SD-AUTO] Stopped (unmounted %s, rc=%d)\n",
                 g_am.mount_point,
                 um_rc);
#else
          (void)um_rc;
#endif
        }

      (void)nxmutex_unlock(&g_am.mount_lock);
    }

  flags = spin_lock_irqsave(&g_am.ev_lock);
  g_am.running = false;
  g_am.suspended = false;
  g_am.stop_req = false;
#ifdef __NuttX__
  g_am.tid = -1;
#endif
  g_am.port = NULL;
  spin_unlock_irqrestore(&g_am.ev_lock, flags);

  (void)nxsem_post(&g_am.stopped_sem);
}

#ifdef __NuttX__
static int automount_thread(int argc, FAR char *argv[])
{
  (void)argc;
  (void)argv;
  automount_worker_body();
  return 0;
}
#else
static DWORD WINAPI automount_host_thread(LPVOID arg)
{
  (void)arg;
  automount_worker_body();
  return 0u;
}
#endif

static os_result automount_start_port(os_block_port *port,
                                      const char *mount_point,
                                      const char *fstype)
{
  size_t dev_len;
  size_t mp_len;
  size_t fs_len;
  irqstate_t flags;
  os_result res;
  bool ok;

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

  dev_len = strlen(port->config.vfs_path);
  mp_len = strlen(mount_point);
  fs_len = strlen(fstype);
  if (dev_len >= OS_BLOCK_AM_PATH_CAP ||
      mp_len >= OS_BLOCK_AM_PATH_CAP ||
      fs_len >= OS_BLOCK_AM_FSTYPE_CAP)
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  if (am_ensure_locks() != 0)
    {
      return am_res(OS_NO_MEMORY);
    }

  if (nxmutex_lock(&g_am.ctrl_lock) < 0)
    {
      return am_res(OS_IO_ERROR);
    }

  flags = spin_lock_irqsave(&g_am.ev_lock);
  if (g_am.running)
    {
      spin_unlock_irqrestore(&g_am.ev_lock, flags);
      (void)nxmutex_unlock(&g_am.ctrl_lock);
      return am_res(OS_BUSY);
    }
  spin_unlock_irqrestore(&g_am.ev_lock, flags);

  memset(&g_am.geo_scratch, 0, sizeof(g_am.geo_scratch));
  res = port->hw->ops->get_info(port->hw, &g_am.geo_scratch);
  if (res.code != OS_OK)
    {
      (void)nxmutex_unlock(&g_am.ctrl_lock);
      return res;
    }
  if ((g_am.geo_scratch.flags & OS_BLOCK_FLAG_REMOVABLE) == 0u)
    {
      (void)nxmutex_unlock(&g_am.ctrl_lock);
      return am_res(OS_UNSUPPORTED);
    }

  if (!g_am.sync_inited)
    {
      if (nxsem_init(&g_am.ev_sem, 0, 0) != 0)
        {
          (void)nxmutex_unlock(&g_am.ctrl_lock);
          return am_res(OS_NO_MEMORY);
        }
      if (nxsem_init(&g_am.started_sem, 0, 0) != 0)
        {
          (void)nxsem_destroy(&g_am.ev_sem);
          (void)nxmutex_unlock(&g_am.ctrl_lock);
          return am_res(OS_NO_MEMORY);
        }
      if (nxsem_init(&g_am.stopped_sem, 0, 0) != 0)
        {
          (void)nxsem_destroy(&g_am.started_sem);
          (void)nxsem_destroy(&g_am.ev_sem);
          (void)nxmutex_unlock(&g_am.ctrl_lock);
          return am_res(OS_NO_MEMORY);
        }
      (void)nxsem_set_protocol(&g_am.ev_sem, SEM_PRIO_NONE);
      (void)nxsem_set_protocol(&g_am.started_sem, SEM_PRIO_NONE);
      (void)nxsem_set_protocol(&g_am.stopped_sem, SEM_PRIO_NONE);
      g_am.sync_inited = true;
    }

  os_typed_sem_drain(&g_am.ev_sem);
  os_typed_sem_drain(&g_am.started_sem);
  os_typed_sem_drain(&g_am.stopped_sem);

  flags = spin_lock_irqsave(&g_am.ev_lock);
  g_am.port = port;
  g_am.pending_events = 0u;
  g_am.insert_count = 0u;
  g_am.remove_count = 0u;
  g_am.mount_ok_count = 0u;
  g_am.mount_fail_count = 0u;
  g_am.last_mount_errno = 0;
  g_am.start_ok = false;
  g_am.start_res = OS_RESULT_OK;
  g_am.present = false;
  g_am.mounted = false;
  g_am.suspended = false;
  g_am.stop_req = false;
  memcpy(g_am.dev_path, port->config.vfs_path, dev_len + 1u);
  memcpy(g_am.mount_point, mount_point, mp_len + 1u);
  memcpy(g_am.fstype, fstype, fs_len + 1u);
  spin_unlock_irqrestore(&g_am.ev_lock, flags);

#ifdef __NuttX__
  {
    pid_t tid = kthread_create("sd_automount",
                               OS_BLOCK_AM_PRIORITY,
                               OS_BLOCK_AM_STACK_SIZE,
                               automount_thread,
                               NULL);
    if (tid < 0)
      {
        flags = spin_lock_irqsave(&g_am.ev_lock);
        g_am.port = NULL;
        g_am.tid = -1;
        spin_unlock_irqrestore(&g_am.ev_lock, flags);
        (void)nxmutex_unlock(&g_am.ctrl_lock);
        return am_res(OS_NO_MEMORY);
      }

    flags = spin_lock_irqsave(&g_am.ev_lock);
    g_am.tid = tid;
    spin_unlock_irqrestore(&g_am.ev_lock, flags);
  }
#else
  {
    HANDLE th = CreateThread(NULL, 0, automount_host_thread, NULL, 0, NULL);
    if (th == NULL)
      {
        flags = spin_lock_irqsave(&g_am.ev_lock);
        g_am.port = NULL;
        g_am.thread_handle = NULL;
        spin_unlock_irqrestore(&g_am.ev_lock, flags);
        (void)nxmutex_unlock(&g_am.ctrl_lock);
        return am_res(OS_NO_MEMORY);
      }

    flags = spin_lock_irqsave(&g_am.ev_lock);
    g_am.thread_handle = th;
    spin_unlock_irqrestore(&g_am.ev_lock, flags);
  }
#endif

  (void)nxsem_wait_uninterruptible(&g_am.started_sem);

  flags = spin_lock_irqsave(&g_am.ev_lock);
  ok = g_am.start_ok;
  res = g_am.start_res;
  spin_unlock_irqrestore(&g_am.ev_lock, flags);

  if (!ok)
    {
      (void)nxsem_wait_uninterruptible(&g_am.stopped_sem);
#ifdef __NuttX__
      flags = spin_lock_irqsave(&g_am.ev_lock);
      g_am.tid = -1;
      spin_unlock_irqrestore(&g_am.ev_lock, flags);
#else
      if (g_am.thread_handle != NULL)
        {
          (void)WaitForSingleObject(g_am.thread_handle, 2000u);
          CloseHandle(g_am.thread_handle);
          g_am.thread_handle = NULL;
        }
#endif
      (void)nxmutex_unlock(&g_am.ctrl_lock);
      return res.code != OS_OK ? res : am_res(OS_IO_ERROR);
    }

  (void)nxmutex_unlock(&g_am.ctrl_lock);
  return OS_RESULT_OK;
}

static os_result automount_suspend_port(os_block_port *port, bool force)
{
  irqstate_t flags;
  bool is_running;
  bool matches;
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

  if (nxmutex_lock(&g_am.ctrl_lock) < 0)
    {
      return am_res(OS_IO_ERROR);
    }

  flags = spin_lock_irqsave(&g_am.ev_lock);
  is_running = g_am.running;
  matches = (g_am.port == port);
  spin_unlock_irqrestore(&g_am.ev_lock, flags);

  if (!is_running)
    {
      (void)nxmutex_unlock(&g_am.ctrl_lock);
      return OS_RESULT_OK;
    }

  if (!matches)
    {
      (void)nxmutex_unlock(&g_am.ctrl_lock);
      return am_res(OS_NOT_FOUND);
    }

  if (nxmutex_lock(&g_am.mount_lock) < 0)
    {
      (void)nxmutex_unlock(&g_am.ctrl_lock);
      return am_res(OS_IO_ERROR);
    }

  flags = spin_lock_irqsave(&g_am.ev_lock);
  is_running = g_am.running;
  matches = (g_am.port == port);
  was_suspended = g_am.suspended;
  was_mounted = g_am.mounted;
  spin_unlock_irqrestore(&g_am.ev_lock, flags);

  if (!is_running)
    {
      (void)nxmutex_unlock(&g_am.mount_lock);
      (void)nxmutex_unlock(&g_am.ctrl_lock);
      return OS_RESULT_OK;
    }
  if (!matches)
    {
      (void)nxmutex_unlock(&g_am.mount_lock);
      (void)nxmutex_unlock(&g_am.ctrl_lock);
      return am_res(OS_NOT_FOUND);
    }
  if (was_suspended && !was_mounted)
    {
      (void)nxmutex_unlock(&g_am.mount_lock);
      (void)nxmutex_unlock(&g_am.ctrl_lock);
      return OS_RESULT_OK;
    }

  if (was_mounted)
    {
      int rc = automount_do_unmount_locked(force);
      if (rc < 0)
        {
          /* NEVER set suspended=true when graceful unmount fails with -EBUSY! */
          (void)nxmutex_unlock(&g_am.mount_lock);
          (void)nxmutex_unlock(&g_am.ctrl_lock);
          if (!force && rc == -EBUSY)
            {
              return am_res(OS_BUSY);
            }
          return am_res(OS_IO_ERROR);
        }
    }

  flags = spin_lock_irqsave(&g_am.ev_lock);
  g_am.suspended = true;
  spin_unlock_irqrestore(&g_am.ev_lock, flags);

  (void)nxmutex_unlock(&g_am.mount_lock);
  (void)nxmutex_unlock(&g_am.ctrl_lock);
  return OS_RESULT_OK;
}

static os_result automount_resume_port(os_block_port *port)
{
  irqstate_t flags;
  bool is_running;
  bool matches;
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

  if (nxmutex_lock(&g_am.ctrl_lock) < 0)
    {
      return am_res(OS_IO_ERROR);
    }

  flags = spin_lock_irqsave(&g_am.ev_lock);
  is_running = g_am.running;
  matches = (g_am.port == port);
  spin_unlock_irqrestore(&g_am.ev_lock, flags);

  if (!is_running)
    {
      (void)nxmutex_unlock(&g_am.ctrl_lock);
      return OS_RESULT_OK;
    }
  if (!matches)
    {
      (void)nxmutex_unlock(&g_am.ctrl_lock);
      return am_res(OS_NOT_FOUND);
    }

  if (nxmutex_lock(&g_am.mount_lock) < 0)
    {
      (void)nxmutex_unlock(&g_am.ctrl_lock);
      return am_res(OS_IO_ERROR);
    }

  flags = spin_lock_irqsave(&g_am.ev_lock);
  is_running = g_am.running;
  matches = (g_am.port == port);
  if (is_running && matches)
    {
      g_am.suspended = false;
      live_present = g_am.present;
    }
  spin_unlock_irqrestore(&g_am.ev_lock, flags);

  if (!is_running)
    {
      (void)nxmutex_unlock(&g_am.mount_lock);
      (void)nxmutex_unlock(&g_am.ctrl_lock);
      return OS_RESULT_OK;
    }
  if (!matches)
    {
      (void)nxmutex_unlock(&g_am.mount_lock);
      (void)nxmutex_unlock(&g_am.ctrl_lock);
      return am_res(OS_NOT_FOUND);
    }

  if (os_block_query_port_presence(port, &live_present).code == OS_OK)
    {
      flags = spin_lock_irqsave(&g_am.ev_lock);
      g_am.present = live_present;
      spin_unlock_irqrestore(&g_am.ev_lock, flags);
    }

  if (live_present)
    {
      automount_try_mount_locked(false);
    }

  (void)nxmutex_unlock(&g_am.mount_lock);
  (void)nxmutex_unlock(&g_am.ctrl_lock);
  return OS_RESULT_OK;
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

os_result os_block_automount_stop(void)
{
  irqstate_t flags;
  bool is_running;

  if (up_interrupt_context())
    {
      return am_res(OS_INVALID_CONTEXT);
    }

  if (am_ensure_locks() != 0)
    {
      return am_res(OS_NO_MEMORY);
    }

  if (nxmutex_lock(&g_am.ctrl_lock) < 0)
    {
      return am_res(OS_IO_ERROR);
    }

  flags = spin_lock_irqsave(&g_am.ev_lock);
  is_running = g_am.running;
  if (is_running)
    {
      g_am.stop_req = true;
    }
  spin_unlock_irqrestore(&g_am.ev_lock, flags);

  if (!is_running)
    {
      (void)nxmutex_unlock(&g_am.ctrl_lock);
      return OS_RESULT_OK;
    }

  (void)nxsem_post(&g_am.ev_sem);
  (void)nxsem_wait_uninterruptible(&g_am.stopped_sem);

#ifndef __NuttX__
  if (g_am.thread_handle != NULL)
    {
      (void)WaitForSingleObject(g_am.thread_handle, 2000u);
      CloseHandle(g_am.thread_handle);
      g_am.thread_handle = NULL;
    }
#endif

  (void)nxmutex_unlock(&g_am.ctrl_lock);
  return OS_RESULT_OK;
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

os_result os_block_automount_get_info(os_block_automount_info *out)
{
  irqstate_t flags;

  if (out == NULL)
    {
      return am_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_am.ev_lock);
  out->running          = g_am.running;
  out->present          = g_am.present;
  out->mounted          = g_am.mounted;
  out->suspended        = g_am.suspended;
  out->insert_count     = g_am.insert_count;
  out->remove_count     = g_am.remove_count;
  out->mount_ok_count   = g_am.mount_ok_count;
  out->mount_fail_count = g_am.mount_fail_count;
  out->last_mount_errno = g_am.last_mount_errno;
  out->dev_path         = g_am.running ? g_am.dev_path : "";
  out->mount_point      = g_am.running ? g_am.mount_point : "";
  spin_unlock_irqrestore(&g_am.ev_lock, flags);

  return OS_RESULT_OK;
}

void os_block_automount_boot(void)
{
  os_block_port *port = os_block_find_automount_port();

  /* Zero runtime footprint when the active DTB has no removable VFS block port:
   * no kthread, no mount point, and no syslog noise.
   */
  if (port == NULL)
    {
      return;
    }

  (void)automount_start_port(port, "/mnt/sd", "vfat");
}

void os_block_automount_reset(void)
{
  (void)os_block_automount_stop();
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

os_result os_block_automount_stop(void)
{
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

os_result os_block_automount_get_info(os_block_automount_info *out)
{
  if (out != NULL)
    {
      out->running          = false;
      out->present          = false;
      out->mounted          = false;
      out->suspended        = false;
      out->insert_count     = 0u;
      out->remove_count     = 0u;
      out->mount_ok_count   = 0u;
      out->mount_fail_count = 0u;
      out->last_mount_errno = 0;
      out->dev_path         = "";
      out->mount_point      = "";
    }
  return am_res(OS_UNSUPPORTED);
}

void os_block_automount_boot(void)
{
}

void os_block_automount_reset(void)
{
}

#endif /* (__NuttX__ || OS_BLOCK_AUTOMOUNT_HOST_TEST) && CONFIG_OS_BLOCK_AUTOMOUNT && !CONFIG_DISABLE_MOUNTPOINT */
