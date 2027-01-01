#include <nuttx/config.h>

#include <drivers/typed/platform/dtb_decode.h>
#include <drivers/typed/platform/platform_internal.h>

#include <nuttx/typed/platform.h>
#ifdef CONFIG_OS_DMA
#  include <nuttx/typed/dma.h>
#endif
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <syslog.h>

#if defined(__has_include)
#  if __has_include(<generated/typed/sdk_versions.h>)
#    include <generated/typed/sdk_versions.h>
#  endif
#endif

#ifdef __NuttX__
#  include <assert.h>
#  include <nuttx/arch.h>
#  include <nuttx/board.h>
#  include <nuttx/sched.h>
#  if defined(CONFIG_FS_PROCFS) && !defined(CONFIG_DISABLE_MOUNTPOINT)
#    include <errno.h>
#    include <nuttx/fs/fs.h>
#  endif
#endif

typedef struct dev_dma_binding
{
  const os_device_desc *dev;
  uint32_t              dma_index;
  uint32_t              refcount; /* > 0 <=> slot active */
  os_dma_token          token;
} dev_dma_binding;

typedef enum dma_find_status
{
  DMA_FIND_MISS     = 0u,
  DMA_FIND_REUSED   = 1u,
  DMA_FIND_NO_SPACE = 2u,
  DMA_FIND_OVERFLOW = 3u
} dma_find_status;

typedef enum overlay_lifecycle_state
{
  OVERLAY_NONE       = 0u,
  OVERLAY_VALIDATING = 1u,
  OVERLAY_PROBING    = 2u,
  OVERLAY_APPLIED    = 3u
} overlay_lifecycle_state;

typedef struct boot_attempt
{
  uint32_t flags;
  bool     decode_failed;
  bool     did_teardown;
  bool     did_mem_sync;
} boot_attempt;

static const os_init_level k_boot_stages[6] =
{
  OS_INIT_LEVEL_SOC_CORE,
  OS_INIT_LEVEL_SOC_INFRA,
  OS_INIT_LEVEL_BUS,
  OS_INIT_LEVEL_EXTERNAL,
  OS_INIT_LEVEL_FILESYSTEM,
  OS_INIT_LEVEL_SERVICE
};

/* Lock order: g_boot_running -> g_dma_op_busy (dma_op_lock) -> g_boot_lock */

static spinlock_t g_boot_lock = OS_TYPED_SPINLOCK_STATIC_INIT;
static bool g_boot_running;
static uint32_t g_boot_flags;
static bool g_hold_console_boot_clock = false;
static const os_device_desc *g_console_boot_clock_dev;
static os_platform_memory_init_fn g_memory_init_fn;
static os_platform_memory_sync_fn g_memory_sync_fn;
static const os_platform_console_ops *g_console_ops = NULL;
static os_platform_early_retire_fn g_early_retire_fn;
static os_platform_board_late_fn g_board_late_fn;
static const os_platform_chainload_ops *g_chainload_ops_override = NULL;
static os_platform_boot_desc g_active_boot_copy;
static const os_platform_boot_desc *g_active_boot_desc;
static os_dtb_bundle *g_base_bundle;
static overlay_lifecycle_state g_overlay_state;
static os_dtb_bundle *g_overlay_bundle;
static char g_last_boot_error[160];
static char g_last_overlay_error[128];
static os_typed_wait_queue g_dma_op_waiters;
static bool g_dma_op_busy;
static dev_dma_binding *g_dma_bindings;
static uint32_t g_dma_binding_cap;

#ifdef NUTTX_SDK_COMPILER_VERSION
static void log_sdk_versions(void)
{
  uint32_t i;

  syslog(LOG_INFO, "[TYPED-BOOT] SDK (%s), %u module(s):\n",
         NUTTX_SDK_COMPILER_VERSION,
         (unsigned int)NUTTX_SDK_MODULE_VERSION_COUNT);
  for (i = 0u; i < NUTTX_SDK_MODULE_VERSION_COUNT; i++)
    {
      syslog(LOG_INFO, "[TYPED-BOOT]   %s@%s\n",
             g_nuttx_sdk_versions[i].id,
             g_nuttx_sdk_versions[i].version);
    }
}
#endif

static void set_overlay_error_locked(const char *msg)
{
  size_t i = 0u;

  if (msg == NULL)
    {
      g_last_overlay_error[0] = '\0';
      return;
    }
  while (i + 1u < sizeof(g_last_overlay_error) && msg[i] != '\0')
    {
      g_last_overlay_error[i] = msg[i];
      i++;
    }
  g_last_overlay_error[i] = '\0';
}

static bool boot_try_begin(bool clear_flags, bool clear_error)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  if (g_boot_running ||
      g_overlay_state == OVERLAY_VALIDATING ||
      g_overlay_state == OVERLAY_PROBING)
    {
      spin_unlock_irqrestore(&g_boot_lock, irq);
      return false;
    }

  g_boot_running = true;
  if (clear_flags) g_boot_flags = OS_BOOT_FLAG_NONE;
  if (clear_error) g_last_boot_error[0] = '\0';
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return true;
}

static os_result boot_enter(const os_platform_boot_desc *boot_desc, bool clear_flags)
{
  if (os_typed_in_bad_thread_context()) return os_plat_res(OS_INVALID_CONTEXT);
  if (boot_desc == NULL) return os_plat_res(OS_INVALID_ARGUMENT);
  if (!boot_try_begin(clear_flags, true)) return os_plat_res(OS_BUSY);
  return OS_RESULT_OK;
}

static void boot_end(void)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  g_boot_running = false;
  spin_unlock_irqrestore(&g_boot_lock, irq);
}

static void clear_base_alias_targets_locked(void)
{
  if (g_active_boot_desc != NULL && g_active_boot_copy.aliases != NULL)
    {
      uint32_t i;
      for (i = 0u; i < g_active_boot_copy.alias_count; i++)
        {
          g_active_boot_copy.aliases[i].target = NULL;
        }
    }
}

static void clear_active_boot_locked(void)
{
  clear_base_alias_targets_locked();
  g_active_boot_desc = NULL;
  g_base_bundle = NULL;
}

static void set_device_state(os_device_desc *dev, os_device_state state)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  __atomic_store_n(&dev->state, state, __ATOMIC_RELEASE);
  spin_unlock_irqrestore(&g_boot_lock, irq);
}

static void record_boot_errorf(const char *fmt, ...)
{
  char tmp[sizeof(g_last_boot_error)];
  irqstate_t irq;
  va_list ap;

  if (fmt == NULL || fmt[0] == '\0')
    {
      return;
    }

  tmp[0] = '\0';
  va_start(ap, fmt);
  vsnprintf(tmp, sizeof(tmp), fmt, ap);
  va_end(ap);

  irq = spin_lock_irqsave(&g_boot_lock);
  memcpy(g_last_boot_error, tmp, sizeof(g_last_boot_error));
  spin_unlock_irqrestore(&g_boot_lock, irq);
  syslog(LOG_ERR, "typed boot error: %s\n", tmp);
}

static const os_family_entry *find_family_in_table(const os_family_entry *families,
                                                   uint32_t count,
                                                   os_family_kind family)
{
  uint32_t i;

  if (families == NULL) return NULL;
  for (i = 0u; i < count; i++)
    {
      if (families[i].family == family) return &families[i];
    }
  return NULL;
}

static bool is_session_parked_family(const os_family_entry *families,
                                     uint32_t count,
                                     os_family_kind family)
{
  const os_family_entry *fam = find_family_in_table(families, count, family);
  return fam != NULL && (fam->flags & OS_FAMILY_FLAG_SESSION_PARKED) != 0u;
}

static const os_device_desc *find_device_by_name_locked(const char *name)
{
  uint32_t i;

  if (name == NULL || name[0] == '\0' || g_active_boot_desc == NULL)
    {
      return NULL;
    }

  if (g_base_bundle != NULL && g_base_bundle->devices != NULL)
    {
      for (i = 0u; i < g_base_bundle->device_count; i++)
        {
          const os_device_desc *dev = &g_base_bundle->devices[i];
          if (dev->name != NULL && strcmp(dev->name, name) == 0) return dev;
        }
    }

  if (g_overlay_bundle != NULL && g_overlay_bundle->devices != NULL)
    {
      for (i = 0u; i < g_overlay_bundle->device_count; i++)
        {
          const os_device_desc *dev = &g_overlay_bundle->devices[i];
          if (dev->name != NULL && strcmp(dev->name, name) == 0) return dev;
        }
    }
  return NULL;
}

static os_result check_device_ready_locked(const os_device_desc *dev,
                                           os_family_kind expected_family,
                                           const os_device_desc **out_dev)
{
  if (dev == NULL) return os_plat_res(OS_NOT_FOUND);
  if (expected_family != OS_FAMILY_NONE && dev->family != expected_family)
    {
      return os_plat_res(OS_TYPE_MISMATCH);
    }
  if (os_device_state_load_acq(dev) != OS_DEVICE_STATE_READY) return os_plat_res(OS_UNAVAILABLE);
  *out_dev = dev;
  return OS_RESULT_OK;
}

static os_result resolve_alias_locked(const char *alias_name,
                                      bool optional,
                                      os_family_kind expected_family,
                                      const os_device_desc **out_dev)
{
  uint32_t i;

  if (g_active_boot_desc == NULL) return os_plat_res(OS_UNAVAILABLE);

  for (i = 0u; i < g_active_boot_desc->alias_count; i++)
    {
      const os_alias_entry *ae = &g_active_boot_desc->aliases[i];
      if (ae->alias != NULL && strcmp(ae->alias, alias_name) == 0)
        {
          if (expected_family != OS_FAMILY_NONE && ae->family != expected_family)
            {
              return os_plat_res(OS_TYPE_MISMATCH);
            }
          return check_device_ready_locked(ae->target, expected_family, out_dev);
        }
    }

  if (g_overlay_bundle != NULL && g_overlay_bundle->aliases != NULL)
    {
      for (i = 0u; i < g_overlay_bundle->alias_count; i++)
        {
          const os_alias_entry *ae = &g_overlay_bundle->aliases[i];
          if (ae->alias != NULL && strcmp(ae->alias, alias_name) == 0)
            {
              if (expected_family != OS_FAMILY_NONE && ae->family != expected_family)
                {
                  return os_plat_res(OS_TYPE_MISMATCH);
                }
              return check_device_ready_locked(ae->target, expected_family, out_dev);
            }
        }
    }

  return os_plat_res(optional ? OS_NOT_FOUND : OS_INVALID_ARGUMENT);
}

static os_result resolve_path_locked(const char *leaf,
                                     os_family_kind expected_family,
                                     const os_device_desc **out_dev)
{
  /* Aliases first, preserving resolve_alias's family-before-target check order. */
  os_result res = resolve_alias_locked(leaf, false, expected_family, out_dev);
  if (res.code != OS_INVALID_ARGUMENT) return res;
  return check_device_ready_locked(find_device_by_name_locked(leaf),
                                   expected_family, out_dev);
}

static os_result extract_typed_path_leaf(const char *path, const char **out_leaf)
{
  const char *leaf;

  if (path == NULL || strncmp(path, "/dev/typed/", 11u) != 0)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }
  leaf = path + 11u;
  if (leaf[0] == '\0' || strchr(leaf, '/') != NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }
  *out_leaf = leaf;
  return OS_RESULT_OK;
}

static os_result resolve_device_by_compat(bool is_path,
                                          const char *key,
                                          bool optional,
                                          const char *expected_compatible,
                                          const os_device_desc **out_dev)
{
  const os_device_desc *dev = NULL;
  irqstate_t irq;
  os_result res;

  if (is_path)
    {
      OS_TRY(extract_typed_path_leaf(key, &key));
    }

  irq = spin_lock_irqsave(&g_boot_lock);
  res = is_path ? resolve_path_locked(key, OS_FAMILY_NONE, &dev)
                : resolve_alias_locked(key, optional, OS_FAMILY_NONE, &dev);
  if (res.code == OS_OK)
    {
      if (dev->compatible == NULL || strcmp(dev->compatible, expected_compatible) != 0)
        {
          res = os_plat_res(OS_TYPE_MISMATCH);
        }
      else
        {
          *out_dev = dev;
        }
    }
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return res;
}

/* Hook registration & console boot-clock hold */

void os_platform_set_console_boot_clock_hold(bool enable)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  g_hold_console_boot_clock = enable;
  spin_unlock_irqrestore(&g_boot_lock, irq);
}

void os_platform_release_console_boot_clock(void)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  const os_device_desc *dev = g_console_boot_clock_dev;
  g_console_boot_clock_dev = NULL;
  spin_unlock_irqrestore(&g_boot_lock, irq);

  if (dev != NULL) os_device_clock_disable(dev);
}

void os_platform_set_memory_init_hook(os_platform_memory_init_fn fn)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  g_memory_init_fn = fn;
  spin_unlock_irqrestore(&g_boot_lock, irq);
}

void os_platform_set_memory_sync_hook(os_platform_memory_sync_fn fn)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  g_memory_sync_fn = fn;
  spin_unlock_irqrestore(&g_boot_lock, irq);
}

void os_platform_set_console_ops(const os_platform_console_ops *ops)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  g_console_ops = ops;
  spin_unlock_irqrestore(&g_boot_lock, irq);
}

void os_platform_set_early_retire_hook(os_platform_early_retire_fn fn)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  g_early_retire_fn = fn;
  spin_unlock_irqrestore(&g_boot_lock, irq);
}

void os_platform_set_board_late_hook(os_platform_board_late_fn fn)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  g_board_late_fn = fn;
  spin_unlock_irqrestore(&g_boot_lock, irq);
}

void os_platform_set_chainload_ops(const os_platform_chainload_ops *ops)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  g_chainload_ops_override = ops;
  spin_unlock_irqrestore(&g_boot_lock, irq);
}

static const os_platform_chainload_ops *resolve_chainload_ops(void)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  const os_platform_chainload_ops *ops = g_chainload_ops_override;
  spin_unlock_irqrestore(&g_boot_lock, irq);

  return ops != NULL ? ops : os_platform_arch_default_chainload_ops();
}

#ifdef __ELF__
__attribute__((weak))
#endif
os_result os_board_late_hook(void)
{
  return OS_RESULT_OK;
}

/* Lock-protected platform metadata readers & resolution API */

const os_memory_window *os_platform_memory_windows(uint32_t *out_count)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  const os_memory_window *wins =
    g_active_boot_desc != NULL ? g_active_boot_desc->memory_windows : NULL;
  uint32_t count =
    g_active_boot_desc != NULL ? g_active_boot_desc->memory_window_count : 0u;
  spin_unlock_irqrestore(&g_boot_lock, irq);

  if (out_count != NULL) *out_count = count;
  return wins;
}

void os_platform_note_boot_flags(uint32_t flags)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  g_boot_flags |= flags;
  spin_unlock_irqrestore(&g_boot_lock, irq);
}

uint32_t os_platform_get_boot_flags(void)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  uint32_t flags = g_boot_flags;
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return flags;
}

const char *os_platform_board_name(void)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  const char *name = g_base_bundle != NULL ? g_base_bundle->meta.board_name : NULL;
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return name != NULL ? name : "";
}

uint64_t os_platform_system_clock_hz(void)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  uint64_t hz = g_active_boot_desc != NULL ? g_active_boot_desc->system_clock_hz : 0u;
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return hz;
}

const os_platform_boot_desc *os_platform_current_boot_desc(void)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  const os_platform_boot_desc *desc = g_active_boot_desc;
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return desc;
}

uint32_t os_platform_device_count(void)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  uint32_t count = g_base_bundle != NULL ? g_base_bundle->device_count : 0u;
  if (g_overlay_bundle != NULL)
    {
      count += g_overlay_bundle->device_count;
    }
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return count;
}

const os_device_desc *os_platform_device_at(uint32_t index)
{
  const os_device_desc *dev = NULL;
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);

  if (g_base_bundle != NULL)
    {
      if (index < g_base_bundle->device_count)
        {
          if (g_base_bundle->devices != NULL)
            {
              dev = &g_base_bundle->devices[index];
            }
        }
      else if (g_overlay_bundle != NULL && g_overlay_bundle->devices != NULL)
        {
          uint32_t ov_idx = index - g_base_bundle->device_count;
          if (ov_idx < g_overlay_bundle->device_count)
            {
              dev = &g_overlay_bundle->devices[ov_idx];
            }
        }
    }
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return dev;
}

const os_device_desc *os_platform_find_by_name(const char *name)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  const os_device_desc *dev = find_device_by_name_locked(name);
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return dev;
}

uint32_t os_platform_alias_count(void)
{
  uint32_t count = 0u;
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);

  if (g_active_boot_desc != NULL)
    {
      count = g_active_boot_desc->alias_count;
      if (g_overlay_bundle != NULL)
        {
          count += g_overlay_bundle->alias_count;
        }
    }
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return count;
}

bool os_platform_alias_at(uint32_t index, os_alias_entry *out_entry)
{
  bool ok = false;
  irqstate_t irq;

  if (out_entry == NULL)
    {
      return false;
    }

  irq = spin_lock_irqsave(&g_boot_lock);
  if (g_active_boot_desc != NULL)
    {
      if (index < g_active_boot_desc->alias_count)
        {
          if (g_active_boot_desc->aliases != NULL)
            {
              *out_entry = g_active_boot_desc->aliases[index];
              ok = true;
            }
        }
      else if (g_overlay_bundle != NULL && g_overlay_bundle->aliases != NULL)
        {
          uint32_t ov_idx = index - g_active_boot_desc->alias_count;
          if (ov_idx < g_overlay_bundle->alias_count)
            {
              *out_entry = g_overlay_bundle->aliases[ov_idx];
              ok = true;
            }
        }
    }
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return ok;
}

const os_family_entry *os_platform_find_family(os_family_kind family)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  const os_family_entry *fam = g_active_boot_desc != NULL
    ? find_family_in_table(g_active_boot_desc->families,
                           g_active_boot_desc->family_count, family)
    : NULL;
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return fam;
}

const os_device_desc *os_platform_chosen_console(void)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  const os_device_desc *dev = g_base_bundle != NULL ? g_base_bundle->meta.chosen_console : NULL;
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return dev;
}

const struct os_console_transport_ops *os_platform_chosen_console_ops(void)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  const os_device_desc *dev = g_base_bundle != NULL ? g_base_bundle->meta.chosen_console : NULL;
  const struct os_console_transport_ops *ops = NULL;

  if (dev != NULL && g_active_boot_desc != NULL)
    {
      const os_family_entry *fam = find_family_in_table(
        g_active_boot_desc->families, g_active_boot_desc->family_count, dev->family);
      if (fam != NULL && (fam->flags & OS_FAMILY_FLAG_CONSOLE_CAPABLE) != 0u)
        {
          ops = fam->console_ops;
        }
    }
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return ops;
}

const char *os_platform_last_boot_error(void)
{
  return g_last_boot_error;
}

size_t os_platform_last_overlay_error(char *buf, size_t cap)
{
  size_t len;
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);

  len = strlen(g_last_overlay_error);
  if (buf != NULL && cap > 0u)
    {
      size_t copy_len = len < (cap - 1u) ? len : (cap - 1u);
      if (copy_len > 0u)
        {
          memcpy(buf, g_last_overlay_error, copy_len);
        }
      buf[copy_len] = '\0';
    }
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return len;
}

os_result os_platform_resolve_alias(const char *alias_name, bool optional,
                                    os_family_kind expected_family,
                                    const os_device_desc **out_dev)
{
  irqstate_t irq;
  os_result res;

  if (out_dev != NULL) *out_dev = NULL;
  if (alias_name == NULL || alias_name[0] == '\0' || out_dev == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  irq = spin_lock_irqsave(&g_boot_lock);
  res = resolve_alias_locked(alias_name, optional, expected_family, out_dev);
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return res;
}

os_result os_platform_resolve_path(const char *path,
                                   os_family_kind expected_family,
                                   const os_device_desc **out_dev)
{
  const char *leaf = NULL;
  irqstate_t irq;
  os_result res;

  if (out_dev != NULL) *out_dev = NULL;
  if (out_dev == NULL) return os_plat_res(OS_INVALID_ARGUMENT);
  OS_TRY(extract_typed_path_leaf(path, &leaf));

  irq = spin_lock_irqsave(&g_boot_lock);
  res = resolve_path_locked(leaf, expected_family, out_dev);
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return res;
}

os_result os_platform_resolve_device_alias(const os_device_alias *alias,
                                           const char *expected_compatible,
                                           const os_device_desc **out_dev)
{
  if (out_dev != NULL) *out_dev = NULL;
  if (alias == NULL || alias->name == NULL || alias->name[0] == '\0' ||
      expected_compatible == NULL || expected_compatible[0] == '\0' ||
      out_dev == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }
  if (alias->compatible != NULL && alias->compatible[0] != '\0' &&
      strcmp(alias->compatible, expected_compatible) != 0)
    {
      return os_plat_res(OS_TYPE_MISMATCH);
    }
  return resolve_device_by_compat(false, alias->name, alias->optional,
                                  expected_compatible, out_dev);
}

os_result os_platform_resolve_device_path(const char *path,
                                          const char *expected_compatible,
                                          const os_device_desc **out_dev)
{
  if (out_dev != NULL) *out_dev = NULL;
  if (expected_compatible == NULL || expected_compatible[0] == '\0' ||
      out_dev == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }
  return resolve_device_by_compat(true, path, false, expected_compatible, out_dev);
}

/* Generic forward-apply / reverse-rollback device resource walker */

static os_result find_resource_at(const os_device_desc *dev,
                                  os_resource_kind kind,
                                  uint32_t index,
                                  const os_resource **out_res)
{
  uint32_t seen = 0u;
  uint32_t i;

  if (dev == NULL) return os_plat_res(OS_INVALID_ARGUMENT);
  if (dev->resources == NULL) return os_plat_res(OS_NOT_FOUND);

  for (i = 0u; i < dev->resource_count; i++)
    {
      const os_resource *r = &dev->resources[i];
      if (r->kind == kind && r->provider != NULL)
        {
          if (seen == index)
            {
              *out_res = r;
              return OS_RESULT_OK;
            }
          seen++;
        }
    }
  return os_plat_res(OS_NOT_FOUND);
}

static os_result step_resource_one(const os_resource *r, bool enable)
{
  switch (r->kind)
    {
      case OS_RESOURCE_CLOCK:
        {
          const os_clock_provider *cp =
            OS_CONTAINER_OF(r->provider, const os_clock_provider, base);
          if (enable) return cp->enable != NULL ? cp->enable(cp, r->config) : OS_RESULT_OK;
          if (cp->disable != NULL) (void)cp->disable(cp, r->config);
          return OS_RESULT_OK;
        }
      case OS_RESOURCE_PIN:
        {
          const os_pin_provider *pp =
            OS_CONTAINER_OF(r->provider, const os_pin_provider, base);
          if (enable) return pp->apply != NULL ? pp->apply(pp, r->config) : OS_RESULT_OK;
          if (pp->release != NULL) (void)pp->release(pp, r->config);
          return OS_RESULT_OK;
        }
      case OS_RESOURCE_IRQ:
        {
          const os_irq_provider *ip =
            OS_CONTAINER_OF(r->provider, const os_irq_provider, base);
          if (enable) return ip->enable != NULL ? ip->enable(ip, r->config) : OS_RESULT_OK;
          if (ip->disable != NULL) (void)ip->disable(ip, r->config);
          return OS_RESULT_OK;
        }
      default:
        return OS_RESULT_OK;
    }
}

static void device_res_undo_prefix(const os_device_desc *dev,
                                   os_resource_kind kind,
                                   uint32_t limit)
{
  if (dev == NULL || dev->resources == NULL) return;
  while (limit > 0u)
    {
      const os_resource *r = &dev->resources[--limit];
      if (r->kind == kind && r->provider != NULL) (void)step_resource_one(r, false);
    }
}

static os_result device_res_apply_all(const os_device_desc *dev, os_resource_kind kind)
{
  uint32_t i;

  if (dev == NULL) return os_plat_res(OS_INVALID_ARGUMENT);
  if (dev->resources == NULL || dev->resource_count == 0u) return OS_RESULT_OK;

  for (i = 0u; i < dev->resource_count; i++)
    {
      const os_resource *r = &dev->resources[i];
      if (r->kind == kind && r->provider != NULL)
        {
          os_result res = step_resource_one(r, true);
          if (res.code != OS_OK)
            {
              device_res_undo_prefix(dev, kind, i);
              return res;
            }
        }
    }
  return OS_RESULT_OK;
}

os_result os_device_clock_enable(const os_device_desc *dev)
{
  return device_res_apply_all(dev, OS_RESOURCE_CLOCK);
}

void os_device_clock_disable(const os_device_desc *dev)
{
  if (dev != NULL) device_res_undo_prefix(dev, OS_RESOURCE_CLOCK, dev->resource_count);
}

os_result os_device_clock_rate_hz(const os_device_desc *dev,
                                  uint32_t index, uint64_t *out_hz)
{
  const os_resource *r = NULL;
  const os_clock_provider *cp;

  if (dev == NULL || out_hz == NULL) return os_plat_res(OS_INVALID_ARGUMENT);
  *out_hz = 0u;
  OS_TRY(find_resource_at(dev, OS_RESOURCE_CLOCK, index, &r));
  cp = OS_CONTAINER_OF(r->provider, const os_clock_provider, base);
  return cp->get_rate_hz != NULL ? cp->get_rate_hz(cp, r->config, out_hz)
                                 : os_plat_res(OS_UNSUPPORTED);
}

os_result os_device_pin_apply(const os_device_desc *dev)
{
  return device_res_apply_all(dev, OS_RESOURCE_PIN);
}

void os_device_pin_release(const os_device_desc *dev)
{
  if (dev != NULL) device_res_undo_prefix(dev, OS_RESOURCE_PIN, dev->resource_count);
}

static inline bool irq_provider_smp_supported(const os_irq_provider *ip)
{
#ifdef CONFIG_SMP
  return ip != NULL && ip->synchronize != NULL;
#else
  (void)ip;
  return true;
#endif
}

#ifdef CONFIG_SMP
static os_result device_irq_check_smp_support(const os_device_desc *dev)
{
  uint32_t i;

  if (dev->resources == NULL || dev->resource_count == 0u) return OS_RESULT_OK;
  for (i = 0u; i < dev->resource_count; i++)
    {
      const os_resource *r = &dev->resources[i];
      if (r->kind == OS_RESOURCE_IRQ && r->provider != NULL)
        {
          const os_irq_provider *ip =
            OS_CONTAINER_OF(r->provider, const os_irq_provider, base);
          if (ip->synchronize == NULL)
            {
              return os_plat_res(OS_UNSUPPORTED);
            }
        }
    }
  return OS_RESULT_OK;
}
#endif

static os_result irq_detach_one(const os_irq_provider *ip, const uint8_t *cfg)
{
  os_result sync_res = OS_RESULT_OK;
  os_result att_res = OS_RESULT_OK;
  bool had_disable = (ip->disable != NULL);

  if (had_disable)
    {
      (void)ip->disable(ip, cfg);
      if (ip->synchronize != NULL)
        {
          sync_res = ip->synchronize(ip, cfg);
        }
    }
  if (ip->attach != NULL)
    {
      att_res = ip->attach(ip, cfg, NULL);
    }
  if (!had_disable && ip->synchronize != NULL)
    {
      sync_res = ip->synchronize(ip, cfg);
    }
  return att_res.code != OS_OK ? att_res : sync_res;
}

os_result os_device_irq_attach(const os_device_desc *dev,
                               uint32_t index, os_irq_listener *listener)
{
  const os_resource *r = NULL;
  const os_irq_provider *ip;

  if (os_typed_in_bad_thread_context()) return os_plat_res(OS_INVALID_CONTEXT);
  if (listener == NULL || listener->on_irq == NULL) return os_plat_res(OS_INVALID_ARGUMENT);
  OS_TRY(find_resource_at(dev, OS_RESOURCE_IRQ, index, &r));
  ip = OS_CONTAINER_OF(r->provider, const os_irq_provider, base);
  if (ip->attach == NULL || !irq_provider_smp_supported(ip))
    {
      return os_plat_res(OS_UNSUPPORTED);
    }
  return ip->attach(ip, r->config, listener);
}

os_result os_device_irq_detach(const os_device_desc *dev, uint32_t index)
{
  const os_resource *r = NULL;
  const os_irq_provider *ip;

  if (os_typed_in_bad_thread_context()) return os_plat_res(OS_INVALID_CONTEXT);
  OS_TRY(find_resource_at(dev, OS_RESOURCE_IRQ, index, &r));
  ip = OS_CONTAINER_OF(r->provider, const os_irq_provider, base);
  if (ip->attach == NULL || !irq_provider_smp_supported(ip))
    {
      return os_plat_res(OS_UNSUPPORTED);
    }
  return irq_detach_one(ip, r->config);
}

os_result os_device_irq_enable(const os_device_desc *dev)
{
#ifndef CONFIG_SMP
  return device_res_apply_all(dev, OS_RESOURCE_IRQ);
#else
  uint32_t i;

  if (dev == NULL) return os_plat_res(OS_INVALID_ARGUMENT);
  if (dev->resources == NULL || dev->resource_count == 0u) return OS_RESULT_OK;
  OS_TRY(device_irq_check_smp_support(dev));

  for (i = 0u; i < dev->resource_count; i++)
    {
      const os_resource *r = &dev->resources[i];
      if (r->kind == OS_RESOURCE_IRQ && r->provider != NULL)
        {
          os_result res = step_resource_one(r, true);
          if (res.code != OS_OK)
            {
              bool can_sync = !os_typed_in_bad_thread_context();
              uint32_t j = i;
              while (j > 0u)
                {
                  const os_resource *prev = &dev->resources[--j];
                  if (prev->kind == OS_RESOURCE_IRQ && prev->provider != NULL)
                    {
                      const os_irq_provider *rp =
                        OS_CONTAINER_OF(prev->provider,
                                        const os_irq_provider, base);
                      if (rp->disable != NULL) (void)rp->disable(rp, prev->config);
                      if (can_sync && rp->synchronize != NULL)
                        {
                          (void)rp->synchronize(rp, prev->config);
                        }
                    }
                }
              return res;
            }
        }
    }
  return OS_RESULT_OK;
#endif
}

void os_device_irq_disable(const os_device_desc *dev)
{
  if (dev != NULL) device_res_undo_prefix(dev, OS_RESOURCE_IRQ, dev->resource_count);
}

os_result os_device_irq_synchronize(const os_device_desc *dev, uint32_t index)
{
  const os_resource *r = NULL;
  const os_irq_provider *ip;

  if (os_typed_in_bad_thread_context()) return os_plat_res(OS_INVALID_CONTEXT);
  OS_TRY(find_resource_at(dev, OS_RESOURCE_IRQ, index, &r));
  ip = OS_CONTAINER_OF(r->provider, const os_irq_provider, base);
  if (ip->synchronize == NULL)
    {
#ifdef CONFIG_SMP
      return os_plat_res(OS_UNSUPPORTED);
#else
      return OS_RESULT_OK;
#endif
    }
  return ip->synchronize(ip, r->config);
}

os_result os_device_irq_synchronize_all(const os_device_desc *dev)
{
  os_result first_err = OS_RESULT_OK;
  uint32_t i;

  if (os_typed_in_bad_thread_context()) return os_plat_res(OS_INVALID_CONTEXT);
  if (dev == NULL) return os_plat_res(OS_INVALID_ARGUMENT);
  if (dev->resources == NULL || dev->resource_count == 0u) return OS_RESULT_OK;

#ifdef CONFIG_SMP
  OS_TRY(device_irq_check_smp_support(dev));
#endif

  for (i = 0u; i < dev->resource_count; i++)
    {
      const os_resource *r = &dev->resources[i];
      if (r->kind == OS_RESOURCE_IRQ && r->provider != NULL)
        {
          const os_irq_provider *ip =
            OS_CONTAINER_OF(r->provider, const os_irq_provider, base);
          if (ip->synchronize != NULL)
            {
              os_result res = ip->synchronize(ip, r->config);
              if (res.code != OS_OK && first_err.code == OS_OK)
                {
                  first_err = res;
                }
            }
        }
    }
  return first_err;
}

static void device_irq_detach_all(const os_device_desc *dev)
{
  uint32_t r;

  if (dev == NULL || dev->resources == NULL) return;
  for (r = dev->resource_count; r > 0u; )
    {
      const os_resource *res = &dev->resources[--r];
      if (res->kind == OS_RESOURCE_IRQ && res->provider != NULL)
        {
          const os_irq_provider *ip =
            OS_CONTAINER_OF(res->provider, const os_irq_provider, base);
          (void)irq_detach_one(ip, res->config);
        }
    }
}

/* Serialized DMA stream binding gate (eliminates reserve/release TOCTOU) */

static bool dma_op_busy_pred(os_typed_wait_queue *q, uintptr_t arg)
{
  (void)q;
  (void)arg;
  return g_dma_op_busy;
}

static void dma_op_lock(void)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  os_typed_wq_wait_force_locked(&g_dma_op_waiters, &g_boot_lock, &irq,
                                0u, dma_op_busy_pred, 0u);
  g_dma_op_busy = true;
  spin_unlock_irqrestore(&g_boot_lock, irq);
}

static void dma_op_unlock(void)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  os_typed_waiter *ready;
  g_dma_op_busy = false;
  ready = os_typed_wq_harvest_all_locked(&g_dma_op_waiters, OS_TYPED_WAIT_WOKEN);
  spin_unlock_irqrestore(&g_boot_lock, irq);
  os_typed_wq_post(ready);
}

static dma_find_status find_or_bump_dma_binding_locked(const os_device_desc *dev,
                                                       uint32_t dma_idx,
                                                       uint32_t *out_free_slot)
{
  uint32_t free_slot = UINT32_MAX;
  uint32_t s;

  if (g_dma_bindings != NULL)
    {
      for (s = 0u; s < g_dma_binding_cap; s++)
        {
          if (g_dma_bindings[s].refcount > 0u)
            {
              if (g_dma_bindings[s].dev == dev &&
                  g_dma_bindings[s].dma_index == dma_idx)
                {
                  if (g_dma_bindings[s].refcount == UINT32_MAX) return DMA_FIND_OVERFLOW;
                  g_dma_bindings[s].refcount++;
                  return DMA_FIND_REUSED;
                }
            }
          else if (free_slot == UINT32_MAX)
            {
              free_slot = s;
            }
        }
    }

  *out_free_slot = free_slot;
  return free_slot != UINT32_MAX ? DMA_FIND_MISS : DMA_FIND_NO_SPACE;
}

/* Caller MUST hold dma_op_lock(). */
static void release_dma_bindings_filtered(const os_device_desc *dev,
                                          uint32_t max_dma_idx,
                                          bool force_all)
{
  irqstate_t irq;
  uint32_t s;

  if (max_dma_idx == 0u) return;

  irq = spin_lock_irqsave(&g_boot_lock);
  s = g_dma_binding_cap;
  spin_unlock_irqrestore(&g_boot_lock, irq);

  while (s > 0u)
    {
      os_dma_token tok = { NULL, 0u };
      bool do_rel = false;

      s--;
      irq = spin_lock_irqsave(&g_boot_lock);
      if (g_dma_bindings != NULL && s < g_dma_binding_cap &&
          g_dma_bindings[s].refcount > 0u &&
          (dev == NULL || g_dma_bindings[s].dev == dev) &&
          g_dma_bindings[s].dma_index < max_dma_idx)
        {
          if (!force_all && g_dma_bindings[s].refcount > 1u)
            {
              g_dma_bindings[s].refcount--;
            }
          else
            {
              tok = g_dma_bindings[s].token;
              memset(&g_dma_bindings[s], 0, sizeof(g_dma_bindings[s]));
              do_rel = true;
            }
        }
      spin_unlock_irqrestore(&g_boot_lock, irq);

      if (do_rel && tok.provider != NULL)
        {
          const os_dma_provider *dp =
            OS_CONTAINER_OF(tok.provider, const os_dma_provider, base);
          if (dp->release != NULL) (void)dp->release(dp, &tok);
        }
    }
}

os_result os_device_dma_reserve(const os_device_desc *dev)
{
  uint32_t dma_idx = 0u;
  uint32_t i;
  os_result res = OS_RESULT_OK;

  if (dev == NULL) return os_plat_res(OS_INVALID_ARGUMENT);
  if (os_typed_in_bad_thread_context()) return os_plat_res(OS_INVALID_CONTEXT);
  if (dev->resources == NULL || dev->resource_count == 0u) return OS_RESULT_OK;

  dma_op_lock();

  for (i = 0u; i < dev->resource_count; i++)
    {
      const os_resource *r = &dev->resources[i];
      const os_dma_provider *dp;
      os_dma_token tok = { NULL, 0u };
      uint32_t free_slot = UINT32_MAX;
      dma_find_status st;
      irqstate_t irq;

      if (r->kind != OS_RESOURCE_DMA || r->provider == NULL) continue;

      irq = spin_lock_irqsave(&g_boot_lock);
      st = find_or_bump_dma_binding_locked(dev, dma_idx, &free_slot);
      spin_unlock_irqrestore(&g_boot_lock, irq);

      if (st == DMA_FIND_REUSED)
        {
          dma_idx++;
          continue;
        }
      if (st != DMA_FIND_MISS)
        {
          res = os_plat_res(st == DMA_FIND_OVERFLOW ? OS_BUSY : OS_NO_MEMORY);
          goto fail_rollback;
        }

      dp = OS_CONTAINER_OF(r->provider, const os_dma_provider, base);
      if (dp->reserve != NULL)
        {
          res = dp->reserve(dp, r->config, &tok);
          if (res.code != OS_OK) goto fail_rollback;
        }
      else
        {
          tok.provider = r->provider;
          tok.slot = dma_idx;
        }

      /* Safe without re-scan: dma_op_lock serializes all table mutations. */
      irq = spin_lock_irqsave(&g_boot_lock);
      g_dma_bindings[free_slot].dev = dev;
      g_dma_bindings[free_slot].dma_index = dma_idx;
      g_dma_bindings[free_slot].refcount = 1u;
      g_dma_bindings[free_slot].token = tok;
      spin_unlock_irqrestore(&g_boot_lock, irq);
      dma_idx++;
    }

  dma_op_unlock();
  return OS_RESULT_OK;

fail_rollback:
  release_dma_bindings_filtered(dev, dma_idx, false);
  dma_op_unlock();
  return res;
}

void os_device_dma_release(const os_device_desc *dev)
{
  if (dev == NULL || os_typed_in_bad_thread_context()) return;
  dma_op_lock();
  release_dma_bindings_filtered(dev, UINT32_MAX, false);
  dma_op_unlock();
}

os_result os_device_dma_token(const os_device_desc *dev,
                              uint32_t index, os_dma_token *out_token)
{
  irqstate_t irq;
  uint32_t s;

  if (dev == NULL || out_token == NULL) return os_plat_res(OS_INVALID_ARGUMENT);
  memset(out_token, 0, sizeof(*out_token));

  irq = spin_lock_irqsave(&g_boot_lock);
  if (g_dma_bindings != NULL)
    {
      for (s = 0u; s < g_dma_binding_cap; s++)
        {
          if (g_dma_bindings[s].refcount > 0u &&
              g_dma_bindings[s].dev == dev &&
              g_dma_bindings[s].dma_index == index)
            {
              *out_token = g_dma_bindings[s].token;
              spin_unlock_irqrestore(&g_boot_lock, irq);
              return OS_RESULT_OK;
            }
        }
    }
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return os_plat_res(OS_NOT_FOUND);
}

/* Multi-stage device probe & teardown */

static os_result probe_one_device(const os_platform_boot_desc *boot_desc,
                                  os_device_desc *dev)
{
  os_result res;

  if (dev->driver == NULL || dev->driver->probe == NULL)
    {
      res = os_plat_res(OS_NOT_FOUND);
      goto fail;
    }

  /* Phase A: Validate SMP IRQ support, enable CLOCK, apply PIN, reserve DMA before probe */
#ifdef CONFIG_SMP
  res = device_irq_check_smp_support(dev);
  if (res.code != OS_OK) goto fail;
#endif
  res = os_device_clock_enable(dev);
  if (res.code != OS_OK) goto fail;
  res = os_device_pin_apply(dev);
  if (res.code != OS_OK) goto fail_clk;
  res = os_device_dma_reserve(dev);
  if (res.code != OS_OK) goto fail_pin;

  /* Phase B: Probe driver while device IRQ remains masked */
  res = dev->driver->probe(dev, dev->hw_config);
  if (res.code != OS_OK)
    {
      device_irq_detach_all(dev);
      goto fail_dma;
    }

  /* Phase C: Session-bound peripherals park clock and keep IRQ masked until open;
   * DMA stays held across all 6 stages so cross-device conflicts fail probe.
   */
  if (is_session_parked_family(boot_desc->families, boot_desc->family_count, dev->family))
    {
      bool keep_console_clock = false;
      irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
      if (g_hold_console_boot_clock &&
          g_base_bundle != NULL && g_base_bundle->meta.chosen_console == dev &&
          g_console_boot_clock_dev == NULL)
        {
          g_console_boot_clock_dev = dev;
          keep_console_clock = true;
        }
      spin_unlock_irqrestore(&g_boot_lock, irq);
      if (!keep_console_clock) os_device_clock_disable(dev);
    }
  else
    {
      res = os_device_irq_enable(dev);
      if (res.code != OS_OK)
        {
          device_irq_detach_all(dev);
          goto fail_dma;
        }
    }

  set_device_state(dev, OS_DEVICE_STATE_READY);
  return OS_RESULT_OK;

fail_dma:
  os_device_dma_release(dev);
fail_pin:
  os_device_pin_release(dev);
fail_clk:
  os_device_clock_disable(dev);
fail:
  set_device_state(dev, OS_DEVICE_STATE_FAILED);
  return res;
}

static void run_probe_stage(const os_platform_boot_desc *boot_desc,
                            os_device_desc *devices,
                            uint32_t device_count,
                            os_init_level stage,
                            os_result *io_first_err,
                            const char **io_first_err_dev)
{
  bool progressed;
  uint32_t i;

  if (devices == NULL || device_count == 0u) return;

  do
    {
      progressed = false;
      for (i = 0u; i < device_count; i++)
        {
          os_device_desc *dev = &devices[i];
          os_result pres;
          if (dev->init_level != stage ||
              os_device_state_load_acq(dev) != OS_DEVICE_STATE_UNPROBED) continue;
          if (dev->parent != NULL)
            {
              os_device_state pstate = os_device_state_load_acq(dev->parent);
              if (pstate == OS_DEVICE_STATE_FAILED)
                {
                  set_device_state(dev, OS_DEVICE_STATE_FAILED);
                  if (io_first_err != NULL && io_first_err->code == OS_OK)
                    {
                      *io_first_err = os_plat_res(OS_DEPENDENCY_FAILED);
                      if (io_first_err_dev != NULL) *io_first_err_dev = dev->name;
                    }
                  progressed = true;
                  continue;
                }
              if (pstate != OS_DEVICE_STATE_READY) continue;
            }
          pres = probe_one_device(boot_desc, dev);
          if (pres.code != OS_OK &&
              io_first_err != NULL && io_first_err->code == OS_OK)
            {
              *io_first_err = pres;
              if (io_first_err_dev != NULL) *io_first_err_dev = dev->name;
            }
          progressed = true;
        }
    }
  while (progressed);

  for (i = 0u; i < device_count; i++)
    {
      os_device_desc *dev = &devices[i];
      if (dev->init_level == stage &&
          os_device_state_load_acq(dev) == OS_DEVICE_STATE_UNPROBED)
        {
          set_device_state(dev, OS_DEVICE_STATE_FAILED);
          if (io_first_err != NULL && io_first_err->code == OS_OK)
            {
              *io_first_err = os_plat_res(OS_DEPENDENCY_FAILED);
              if (io_first_err_dev != NULL) *io_first_err_dev = dev->name;
            }
        }
    }
}

static os_result run_stage_post_hook(os_init_level stage)
{
#if defined(__NuttX__) && defined(CONFIG_FS_PROCFS) && !defined(CONFIG_DISABLE_MOUNTPOINT)
  if (stage == OS_INIT_LEVEL_FILESYSTEM)
    {
#  ifdef CONFIG_NSH_PROC_MOUNTPOINT
      const char *mountpoint = CONFIG_NSH_PROC_MOUNTPOINT;
#  else
      const char *mountpoint = "/proc";
#  endif
      int mret = nx_mount(NULL, mountpoint, "procfs", 0, NULL);
      if (mret < 0 && mret != -EEXIST)
        {
          record_boot_errorf("procfs auto-mount at '%s' failed (%d)", mountpoint, mret);
          return os_plat_res(OS_IO_ERROR);
        }
    }
#else
  (void)stage;
#endif
  return OS_RESULT_OK;
}

static void park_session_dma_reservations(const os_platform_boot_desc *boot_desc,
                                          const os_device_desc *devices,
                                          uint32_t device_count)
{
  uint32_t i;

  if (boot_desc == NULL || devices == NULL) return;
  for (i = 0u; i < device_count; i++)
    {
      const os_device_desc *dev = &devices[i];
      if (os_device_state_load_acq(dev) == OS_DEVICE_STATE_READY &&
          is_session_parked_family(boot_desc->families, boot_desc->family_count, dev->family))
        {
          os_device_dma_release(dev);
        }
    }
}

static os_result allocate_dma_bindings(uint32_t dma_total)
{
  dev_dma_binding *bindings;
  irqstate_t irq;

  if (dma_total == 0u) return OS_RESULT_OK;
  if ((size_t)dma_total > SIZE_MAX / sizeof(dev_dma_binding))
    {
      record_boot_errorf("DMA binding table size overflow");
      return os_plat_res(OS_NO_MEMORY);
    }

  bindings = (dev_dma_binding *)os_typed_zalloc((size_t)dma_total * sizeof(dev_dma_binding));
  if (bindings == NULL)
    {
      record_boot_errorf("out of memory allocating DMA binding table");
      return os_plat_res(OS_NO_MEMORY);
    }

  dma_op_lock();
  irq = spin_lock_irqsave(&g_boot_lock);
  g_dma_bindings = bindings;
  g_dma_binding_cap = dma_total;
  spin_unlock_irqrestore(&g_boot_lock, irq);
  dma_op_unlock();
  return OS_RESULT_OK;
}

static void teardown_device_array(os_device_desc *devs,
                                  uint32_t count,
                                  const os_family_entry *active_fams,
                                  uint32_t active_fam_count)
{
  if (devs == NULL) return;
  while (count > 0u)
    {
      os_device_desc *dev = &devs[--count];
      if (os_device_state_load_acq(dev) == OS_DEVICE_STATE_READY)
        {
          bool parked = is_session_parked_family(active_fams, active_fam_count, dev->family);
          device_irq_detach_all(dev);
          dma_op_lock();
          release_dma_bindings_filtered(dev, UINT32_MAX, true);
          dma_op_unlock();
          os_device_pin_release(dev);
          if (!parked) os_device_clock_disable(dev);
        }
      set_device_state(dev, OS_DEVICE_STATE_UNPROBED);
    }
}

/* Exact reset teardown sequence (base + overlay):
 * 0. Quiesce active typed console (drain TX, unregister syslog, close console handle)
 * 1. Release console boot clock
 * 2. Reverse family reset() while runtime/drv_priv/storage_bufs/g_dma_bindings are live
 * 3. Detach g_overlay_bundle & g_base_bundle, clear base alias targets, clear active boot & flags
 * 4. Reverse-teardown READY overlay then base devices (honoring !parked)
 * 5. Drain/swap/free g_dma_bindings
 * 6. Free ov_bundle & base_bundle (including storage_bufs[] strictly BEFORE os_dma_reset_heaps)
 * 7. Reset DMA heaps (optional) and set g_overlay_state = OVERLAY_NONE
 */
static void teardown_active_boot_resources(bool reset_dma_heaps,
                                           const os_platform_boot_desc *fallback_desc)
{
  void (*console_quiesce)(void) = NULL;
  const os_family_entry *active_fams = NULL;
  uint32_t active_fam_count = 0u;
  const os_family_entry *reset_fams = NULL;
  uint32_t reset_fam_count = 0u;
  os_dtb_bundle *ov_bundle = NULL;
  os_dtb_bundle *base_bundle = NULL;
  dev_dma_binding *old_bindings;
  irqstate_t irq;

  /* Step 0 */
  irq = spin_lock_irqsave(&g_boot_lock);
  if (g_console_ops != NULL)
    {
      console_quiesce = g_console_ops->quiesce;
    }
  spin_unlock_irqrestore(&g_boot_lock, irq);
  if (console_quiesce != NULL)
    {
      console_quiesce();
    }

  /* Step 1 */
  os_platform_release_console_boot_clock();

  /* Step 2 */
  irq = spin_lock_irqsave(&g_boot_lock);
  if (g_active_boot_desc != NULL)
    {
      active_fams = g_active_boot_copy.families;
      active_fam_count = g_active_boot_copy.family_count;
      reset_fams = active_fams;
      reset_fam_count = active_fam_count;
    }
  else if (fallback_desc != NULL)
    {
      reset_fams = fallback_desc->families;
      reset_fam_count = fallback_desc->family_count;
    }
  spin_unlock_irqrestore(&g_boot_lock, irq);

  if (reset_fams != NULL)
    {
      uint32_t f = reset_fam_count;
      while (f > 0u)
        {
          f--;
          if (reset_fams[f].reset != NULL) reset_fams[f].reset();
        }
    }

  /* Step 3 */
  irq = spin_lock_irqsave(&g_boot_lock);
  ov_bundle = g_overlay_bundle;
  g_overlay_bundle = NULL;
  base_bundle = g_base_bundle;
  g_boot_flags &= ~OS_BOOT_FLAG_OVERLAY_APPLIED;
  g_last_overlay_error[0] = '\0';
  clear_active_boot_locked();
  spin_unlock_irqrestore(&g_boot_lock, irq);

  /* Step 4 */
  if (ov_bundle != NULL)
    {
      teardown_device_array(ov_bundle->devices, ov_bundle->device_count,
                            active_fams, active_fam_count);
    }
  if (base_bundle != NULL)
    {
      teardown_device_array(base_bundle->devices, base_bundle->device_count,
                            active_fams, active_fam_count);
    }

  /* Step 5 */
  dma_op_lock();
  release_dma_bindings_filtered(NULL, UINT32_MAX, true);
  irq = spin_lock_irqsave(&g_boot_lock);
  old_bindings = g_dma_bindings;
  g_dma_bindings = NULL;
  g_dma_binding_cap = 0u;
  spin_unlock_irqrestore(&g_boot_lock, irq);
  dma_op_unlock();

  if (old_bindings != NULL) os_typed_free(old_bindings);

  /* Step 6: free bundle storage_bufs[] strictly BEFORE os_dma_reset_heaps() */
  os_dtb_bundle_free(ov_bundle);
  os_dtb_bundle_free(base_bundle);

  /* Step 7 */
#ifdef CONFIG_OS_DMA
  if (reset_dma_heaps) os_dma_reset_heaps();
#else
  (void)reset_dma_heaps;
#endif

  irq = spin_lock_irqsave(&g_boot_lock);
  g_overlay_state = OVERLAY_NONE;
  spin_unlock_irqrestore(&g_boot_lock, irq);
}

void os_platform_reset(void)
{
  if (os_typed_in_bad_thread_context() || !boot_try_begin(false, false)) return;
  teardown_active_boot_resources(true, NULL);
  boot_end();
}

static bool memory_windows_equal(const os_memory_window *a, uint32_t a_count,
                                 const os_memory_window *b, uint32_t b_count)
{
  uint32_t i;

  if (a_count != b_count) return false;
  if (a == b || a_count == 0u) return true;
  if (a == NULL || b == NULL) return false;

  for (i = 0u; i < a_count; i++)
    {
      if (a[i].cpu_base != b[i].cpu_base || a[i].dma_base != b[i].dma_base ||
          a[i].size != b[i].size || a[i].master_mask != b[i].master_mask ||
          a[i].access != b[i].access || a[i].cache_policy != b[i].cache_policy ||
          a[i].cache_line_bytes != b[i].cache_line_bytes)
        {
          return false;
        }
      if (a[i].name != b[i].name &&
          (a[i].name == NULL || b[i].name == NULL || strcmp(a[i].name, b[i].name) != 0))
        {
          return false;
        }
    }
  return true;
}

typedef struct boot_mem_sync_ctx
{
  os_dtb_mem_sync_hook         base;
  os_platform_memory_sync_fn   mem_sync_fn;
  const os_platform_boot_desc *boot_desc;
  boot_attempt                *info;
  bool                         cold_mem_inited;
  bool                         sync_failed;
} boot_mem_sync_ctx;

static os_result boot_on_memory_windows(os_dtb_mem_sync_hook *hook,
                                        const os_memory_window *windows,
                                        uint32_t count)
{
  boot_mem_sync_ctx *sc = OS_CONTAINER_OF(hook, boot_mem_sync_ctx, base);
  os_result res;

  if (sc->mem_sync_fn == NULL)
    {
      return OS_RESULT_OK;
    }

  if (sc->cold_mem_inited && !sc->info->did_teardown &&
      memory_windows_equal(sc->boot_desc->memory_windows,
                           sc->boot_desc->memory_window_count,
                           windows, count))
    {
      return OS_RESULT_OK;
    }

  sc->info->did_mem_sync = true;
  res = sc->mem_sync_fn(windows, count);
  if (res.code != OS_OK)
    {
      sc->sync_failed = true;
    }
  return res;
}

/* Single-pass FDT check + decode + probe pipeline (caller holds g_boot_running) */

static bool has_active_boot_locked(void)
{
  return g_active_boot_desc != NULL || g_base_bundle != NULL ||
         g_dma_bindings != NULL ||
         g_console_boot_clock_dev != NULL ||
         g_overlay_bundle != NULL ||
         g_overlay_state != OVERLAY_NONE;
}

static os_result boot_from_blob_locked(const uint8_t *blob, uint32_t blob_bytes,
                                       const os_platform_boot_desc *boot_desc,
                                       boot_attempt *out_info,
                                       bool force_teardown, bool cold_mem_inited)
{
  boot_attempt info = { OS_BOOT_FLAG_NONE, false, false, false };
  boot_mem_sync_ctx sync_ctx;
  os_platform_memory_sync_fn mem_sync_fn;
  os_dtb_bundle *base_bundle = NULL;
  bool had_active_boot;
  irqstate_t irq;
  os_result res;
  uint32_t s;
  uint32_t i;

  irq = spin_lock_irqsave(&g_boot_lock);
  g_last_boot_error[0] = '\0';
  mem_sync_fn = g_memory_sync_fn;
  had_active_boot = has_active_boot_locked();
  spin_unlock_irqrestore(&g_boot_lock, irq);

  if (had_active_boot || force_teardown)
    {
      teardown_active_boot_resources(mem_sync_fn != NULL, boot_desc);
      info.did_teardown = true;
    }

  sync_ctx.base.on_memory_windows = boot_on_memory_windows;
  sync_ctx.mem_sync_fn = mem_sync_fn;
  sync_ctx.boot_desc = boot_desc;
  sync_ctx.info = &info;
  sync_ctx.cold_mem_inited = cold_mem_inited;
  sync_ctx.sync_failed = false;

  {
    char err_buf[sizeof(g_last_boot_error)];

    err_buf[0] = '\0';
    res = os_dtb_decode_boot(blob, blob_bytes, boot_desc,
                             &sync_ctx.base, &base_bundle,
                             err_buf, sizeof(err_buf));
    if (res.code != OS_OK)
      {
        if (sync_ctx.sync_failed)
          {
            info.decode_failed = true;
            info.flags = OS_BOOT_FLAG_FALLBACK_DTB;
            record_boot_errorf("platform memory window sync failed (code=%u)",
                               (unsigned int)res.code);
          }
        else
          {
            uint32_t dflags = res.detail &
              (OS_BOOT_FLAG_FALLBACK_DTB | OS_BOOT_FLAG_FINGERPRINT_MISMATCH);
            irq = spin_lock_irqsave(&g_boot_lock);
            memcpy(g_last_boot_error, err_buf, sizeof(g_last_boot_error));
            spin_unlock_irqrestore(&g_boot_lock, irq);
            info.flags = dflags != 0u ? dflags : OS_BOOT_FLAG_FALLBACK_DTB;
            info.decode_failed = true;
            res.detail = 0u;
            if (err_buf[0] != '\0')
              {
                syslog(LOG_ERR, "typed boot error: %s\n", err_buf);
              }
          }
        goto done;
      }
  }

  res = allocate_dma_bindings(base_bundle->dma_resource_count);
  if (res.code != OS_OK)
    {
      if (boot_desc->aliases != NULL)
        {
          for (i = 0u; i < boot_desc->alias_count; i++)
            {
              boot_desc->aliases[i].target = NULL;
            }
        }
      os_dtb_bundle_free(base_bundle);
      info.decode_failed = true;
      info.flags = OS_BOOT_FLAG_FALLBACK_DTB;
      goto done;
    }

  irq = spin_lock_irqsave(&g_boot_lock);
  g_active_boot_copy = *boot_desc;
  g_active_boot_copy.memory_windows = base_bundle->meta.memory_windows;
  g_active_boot_copy.memory_window_count = base_bundle->meta.memory_window_count;
  g_base_bundle = base_bundle;
  g_active_boot_desc = &g_active_boot_copy;
  spin_unlock_irqrestore(&g_boot_lock, irq);

  for (s = 0u; s < 6u; s++)
    {
      run_probe_stage(boot_desc, base_bundle->devices, base_bundle->device_count,
                      k_boot_stages[s], NULL, NULL);
      res = run_stage_post_hook(k_boot_stages[s]);
      if (res.code != OS_OK)
        {
          park_session_dma_reservations(boot_desc, base_bundle->devices,
                                        base_bundle->device_count);
          goto done;
        }
    }

  park_session_dma_reservations(boot_desc, base_bundle->devices,
                                base_bundle->device_count);

  for (i = 0u; i < boot_desc->alias_count; i++)
    {
      const os_alias_entry *ae = &boot_desc->aliases[i];
      if (!ae->optional &&
          (ae->target == NULL ||
           os_device_state_load_acq(ae->target) != OS_DEVICE_STATE_READY))
        {
          record_boot_errorf("required alias '%s' target device failed to probe",
                             ae->alias != NULL ? ae->alias : "<null>");
          res = os_plat_res(OS_DEPENDENCY_FAILED);
          goto done;
        }
    }

  if (base_bundle->meta.chosen_console != NULL &&
      os_device_state_load_acq(base_bundle->meta.chosen_console) != OS_DEVICE_STATE_READY)
    {
      record_boot_errorf("chosen.console '%s' failed to probe",
                         base_bundle->meta.chosen_console->name != NULL
                           ? base_bundle->meta.chosen_console->name : "<null>");
      res = os_plat_res(OS_DEPENDENCY_FAILED);
      goto done;
    }

  res = OS_RESULT_OK;

done:
  if (res.code != OS_OK)
    {
      os_platform_release_console_boot_clock();
    }
  if (out_info != NULL)
    {
      *out_info = info;
    }
  return res;
}

static os_result boot_partition_locked(const uint8_t *partition_blob,
                                       uint32_t partition_bytes,
                                       const os_platform_boot_desc *boot_desc,
                                       bool cold_mem_inited)
{
  uint32_t part_flags = OS_BOOT_FLAG_FALLBACK_DTB;
  bool fallback_teardown = false;
  bool fallback_cold_mem = cold_mem_inited;

  if (partition_blob != NULL && partition_bytes > 0u)
    {
      boot_attempt ext;
      os_result ext_res = boot_from_blob_locked(partition_blob, partition_bytes,
                                                boot_desc, &ext, false, cold_mem_inited);
      if (ext_res.code == OS_OK || !ext.decode_failed) return ext_res;

      part_flags = ext.flags | OS_BOOT_FLAG_FALLBACK_DTB;
      fallback_teardown = ext.did_mem_sync;
      fallback_cold_mem = cold_mem_inited && !ext.did_teardown && !ext.did_mem_sync;
    }

  os_platform_note_boot_flags(part_flags | OS_BOOT_FLAG_FALLBACK_DTB);

  if (boot_desc->default_dtb == NULL || boot_desc->default_dtb_size == 0u)
    {
      record_boot_errorf("embedded default DTB missing");
      return os_plat_res(OS_CONFIG_CONFLICT);
    }

  return boot_from_blob_locked(boot_desc->default_dtb, boot_desc->default_dtb_size,
                               boot_desc, NULL, fallback_teardown, fallback_cold_mem);
}

os_result os_platform_boot(const uint8_t *blob, uint32_t blob_bytes,
                           const os_platform_boot_desc *boot_desc)
{
  os_result res;
  OS_TRY(boot_enter(boot_desc, false));
  res = boot_from_blob_locked(blob, blob_bytes, boot_desc, NULL, false, false);
  boot_end();
  return res;
}

os_result os_platform_boot_partition(const uint8_t *partition_blob,
                                     uint32_t partition_bytes,
                                     const os_platform_boot_desc *boot_desc)
{
  os_result res;
  OS_TRY(boot_enter(boot_desc, true));
  res = boot_partition_locked(partition_blob, partition_bytes, boot_desc, false);
  boot_end();
  return res;
}

os_result os_platform_boot_late(const uint8_t *partition_blob,
                                uint32_t partition_bytes,
                                const os_platform_boot_desc *boot_desc)
{
  os_platform_memory_init_fn mem_init_fn;
  os_result (*console_fn)(void);
  os_platform_early_retire_fn retire_fn;
  os_platform_board_late_fn board_fn;
  bool cold_mem_inited = false;
  bool had_active_boot;
  irqstate_t irq;
  os_result res;

  OS_TRY(boot_enter(boot_desc, true));

  /* Step 1: Tear down any active boot before SoC memory / MPU re-init so
   * external MPU changes and topology resets never collide with live drivers
   * or active CRefStorage DMA slices.
   */
  irq = spin_lock_irqsave(&g_boot_lock);
  mem_init_fn = g_memory_init_fn;
  had_active_boot = has_active_boot_locked();
  spin_unlock_irqrestore(&g_boot_lock, irq);

  if (mem_init_fn != NULL)
    {
      if (had_active_boot)
        {
          teardown_active_boot_resources(true, boot_desc);
        }
      res = mem_init_fn(boot_desc);
      if (res.code != OS_OK)
        {
          record_boot_errorf("memory/MPU verification failed (code=%u domain=%u)",
                             (unsigned int)res.code, (unsigned int)res.domain);
          goto out;
        }
      cold_mem_inited = true;
    }

  /* Step 2: Single-pass external FDT decode/fallback -> memory_sync -> probe */
  res = boot_partition_locked(partition_blob, partition_bytes, boot_desc, cold_mem_inited);
  if (res.code != OS_OK) goto out;

  /* Step 3: Late console handoff strictly BEFORE retiring Stage-0 early UART */
  irq = spin_lock_irqsave(&g_boot_lock);
  console_fn = g_console_ops != NULL ? g_console_ops->handoff : NULL;
  spin_unlock_irqrestore(&g_boot_lock, irq);

  if (console_fn != NULL)
    {
      res = console_fn();
      if (res.code != OS_OK)
        {
          record_boot_errorf("console handoff failed (code=%u domain=%u)",
                             (unsigned int)res.code, (unsigned int)res.domain);
          goto out;
        }
    }
  os_platform_release_console_boot_clock();

  /* Step 4: Retire unclaimed Stage-0 early-boot pin/clock resources */
  irq = spin_lock_irqsave(&g_boot_lock);
  retire_fn = g_early_retire_fn;
  spin_unlock_irqrestore(&g_boot_lock, irq);
  if (retire_fn != NULL) retire_fn();

  /* Step 5: Diagnostic banner, family post_boot hooks, and optional board hook */
  {
    uint32_t bflags = os_platform_get_boot_flags();
    if ((bflags & OS_BOOT_FLAG_FALLBACK_DTB) != 0u)
      {
        const char *reason = (bflags & OS_BOOT_FLAG_FINGERPRINT_MISMATCH) != 0u
                               ? "External DTB fingerprint mismatch"
                               : "External DTB partition empty or invalid";
        syslog(LOG_WARNING,
               "[TYPED-BOOT] NOTICE: %s; booted using embedded default DTB (%s).\n",
               reason, os_platform_board_name());
      }
    else
      {
        syslog(LOG_INFO, "[TYPED-BOOT] Booted external DTB (%s, %llu Hz).\n",
               os_platform_board_name(),
               (unsigned long long)os_platform_system_clock_hz());
      }
#ifdef NUTTX_SDK_COMPILER_VERSION
    log_sdk_versions();
#endif
  }

  if (boot_desc->families != NULL)
    {
      uint32_t i;
      for (i = 0u; i < boot_desc->family_count; i++)
        {
          if (boot_desc->families[i].post_boot != NULL) boot_desc->families[i].post_boot();
        }
    }

  irq = spin_lock_irqsave(&g_boot_lock);
  board_fn = g_board_late_fn;
  spin_unlock_irqrestore(&g_boot_lock, irq);

  res = board_fn != NULL ? board_fn() : os_board_late_hook();
  if (res.code != OS_OK)
    {
      record_boot_errorf("board late hook failed (code=%u domain=%u)",
                         (unsigned int)res.code, (unsigned int)res.domain);
      goto out;
    }

  res = OS_RESULT_OK;

out:
  if (res.code != OS_OK) os_platform_release_console_boot_clock();
  boot_end();
  return res;
}

bool os_platform_chainload_valid(uintptr_t image_base)
{
  const os_platform_chainload_ops *ops;
  const os_memory_window *windows = NULL;
  uint32_t window_count = 0u;
  bool active;
  irqstate_t irq;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return false;
    }

  ops = resolve_chainload_ops();
  if (ops == NULL || ops->validate == NULL || ops->jump == NULL)
    {
      return false;
    }

  if (!boot_try_begin(false, false))
    {
      return false;
    }

  irq = spin_lock_irqsave(&g_boot_lock);
  active = (g_active_boot_desc != NULL);
  if (active)
    {
      windows = g_active_boot_desc->memory_windows;
      window_count = g_active_boot_desc->memory_window_count;
    }
  spin_unlock_irqrestore(&g_boot_lock, irq);

  if (!active || windows == NULL || window_count == 0u)
    {
      boot_end();
      return false;
    }

  res = ops->validate(image_base, windows, window_count);
  boot_end();
  return res.code == OS_OK;
}

os_result os_platform_chainload(uintptr_t image_base)
{
  const os_platform_chainload_ops *ops;
  const os_memory_window *windows = NULL;
  uint32_t window_count = 0u;
  os_platform_early_retire_fn early_retire = NULL;
  void (*console_quiesce)(void) = NULL;
  bool active;
  irqstate_t irq;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return os_plat_res(OS_INVALID_CONTEXT);
    }

  ops = resolve_chainload_ops();
  if (ops == NULL || ops->validate == NULL || ops->jump == NULL)
    {
      return os_plat_res(OS_UNSUPPORTED);
    }

  if (!boot_try_begin(false, false))
    {
      return os_plat_res(OS_BUSY);
    }

  irq = spin_lock_irqsave(&g_boot_lock);
  active = (g_active_boot_desc != NULL);
  if (active)
    {
      windows = g_active_boot_desc->memory_windows;
      window_count = g_active_boot_desc->memory_window_count;
      early_retire = g_early_retire_fn;
      console_quiesce = g_console_ops != NULL ? g_console_ops->quiesce : NULL;
    }
  spin_unlock_irqrestore(&g_boot_lock, irq);

  if (!active || windows == NULL || window_count == 0u)
    {
      boot_end();
      return os_plat_res(OS_UNAVAILABLE);
    }

  res = ops->validate(image_base, windows, window_count);
  if (res.code != OS_OK)
    {
      boot_end();
      return res;
    }

  if (early_retire != NULL)
    {
      early_retire();
    }

  if (console_quiesce != NULL)
    {
      console_quiesce();
    }

#ifdef __NuttX__
  sched_lock();
#endif

  ops->jump(image_base);

#ifdef __NuttX__
  for (; ; )
    {
      __asm__ volatile ("");
    }
#else
  boot_end();
  return OS_RESULT_OK;
#endif
}

os_result os_platform_apply_dtb(const uint8_t *blob, uint32_t blob_bytes)
{
  char err_buf[sizeof(g_last_overlay_error)];
  os_dtb_bundle *bundle = NULL;
  dev_dma_binding *new_bindings = NULL;
  dev_dma_binding *old_bindings = NULL;
  uint32_t new_cap = 0u;
  os_result first_err = OS_RESULT_OK;
  const char *first_err_dev = NULL;
  uint32_t ready_cnt = 0u;
  uint32_t failed_cnt = 0u;
  irqstate_t irq;
  os_result res;
  uint32_t s;
  uint32_t i;

  /* 1. Entry guards (zero hardware touched) */
  if (os_typed_in_bad_thread_context())
    {
      return os_plat_res(OS_INVALID_CONTEXT);
    }
  if (blob == NULL || blob_bytes == 0u ||
      blob_bytes > OS_PLATFORM_OVERLAY_MAX_BYTES)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  irq = spin_lock_irqsave(&g_boot_lock);
  if (g_active_boot_desc == NULL || g_base_bundle == NULL)
    {
      spin_unlock_irqrestore(&g_boot_lock, irq);
      return os_plat_res(OS_UNAVAILABLE);
    }
  if (g_overlay_state == OVERLAY_PROBING || g_overlay_state == OVERLAY_APPLIED)
    {
      spin_unlock_irqrestore(&g_boot_lock, irq);
      return os_plat_res(OS_ALREADY_EXISTS);
    }
  if (g_boot_running || g_overlay_state == OVERLAY_VALIDATING)
    {
      spin_unlock_irqrestore(&g_boot_lock, irq);
      return os_plat_res(OS_BUSY);
    }
  g_overlay_state = OVERLAY_VALIDATING;
  spin_unlock_irqrestore(&g_boot_lock, irq);

  /* 2. Phase 1: atomic decode, allocation & 4-layer conflict pre-validation.
   * g_active_boot_copy and g_base_bundle are immutable while OVERLAY_VALIDATING
   * because boot_try_begin() rejects concurrent boot/reset.
   */
  err_buf[0] = '\0';
  res = os_dtb_decode_overlay(blob, blob_bytes,
                              &g_active_boot_copy, g_base_bundle,
                              &bundle, err_buf, sizeof(err_buf));
  if (res.code != OS_OK)
    {
      os_dtb_bundle_free(bundle);
      irq = spin_lock_irqsave(&g_boot_lock);
      set_overlay_error_locked(err_buf);
      g_overlay_state = OVERLAY_NONE;
      spin_unlock_irqrestore(&g_boot_lock, irq);
      if (err_buf[0] != '\0')
        {
          syslog(LOG_ERR, "typed overlay error: %s\n", err_buf);
        }
      return res;
    }

  /* 3. Phase 1->2 atomic commit (strict lock order: dma_op_lock -> g_boot_lock). */
  dma_op_lock();
  if (bundle->dma_resource_count > 0u)
    {
      uint32_t old_cap;

      irq = spin_lock_irqsave(&g_boot_lock);
      old_cap = g_dma_binding_cap;
      spin_unlock_irqrestore(&g_boot_lock, irq);

      if (old_cap > UINT32_MAX - bundle->dma_resource_count ||
          (size_t)(old_cap + bundle->dma_resource_count) >
            SIZE_MAX / sizeof(dev_dma_binding))
        {
          new_bindings = NULL;
        }
      else
        {
          new_cap = old_cap + bundle->dma_resource_count;
          new_bindings = (dev_dma_binding *)os_typed_zalloc(
            (size_t)new_cap * sizeof(dev_dma_binding));
        }
      if (new_bindings == NULL)
        {
          dma_op_unlock();
          os_dtb_bundle_free(bundle);
          irq = spin_lock_irqsave(&g_boot_lock);
          set_overlay_error_locked("overlay: DMA binding table OOM");
          g_overlay_state = OVERLAY_NONE;
          spin_unlock_irqrestore(&g_boot_lock, irq);
          syslog(LOG_ERR, "typed overlay error: DMA binding table OOM\n");
          return os_plat_res(OS_NO_MEMORY);
        }
    }

  irq = spin_lock_irqsave(&g_boot_lock);
  if (new_bindings != NULL)
    {
      if (g_dma_bindings != NULL && g_dma_binding_cap > 0u)
        {
          memcpy(new_bindings, g_dma_bindings,
                 (size_t)g_dma_binding_cap * sizeof(dev_dma_binding));
        }
      old_bindings = g_dma_bindings;
      g_dma_bindings = new_bindings;
      g_dma_binding_cap = new_cap;
    }
  g_overlay_bundle = bundle;
  if (g_active_boot_copy.aliases != NULL)
    {
      for (i = 0u; i < bundle->base_alias_bind_count; i++)
        {
          uint32_t bidx = bundle->base_alias_binds[i].base_index;
          if (bidx < g_active_boot_copy.alias_count)
            {
              g_active_boot_copy.aliases[bidx].target =
                bundle->base_alias_binds[i].target;
            }
        }
    }
  g_last_overlay_error[0] = '\0';
  g_overlay_state = OVERLAY_PROBING;
  spin_unlock_irqrestore(&g_boot_lock, irq);

  if (old_bindings != NULL)
    {
      os_typed_free(old_bindings);
    }
  dma_op_unlock();

  /* 4. Phase 2: scoped staged probe (stages 20..60) & session DMA park. */
  for (s = 1u; s < 6u; s++)
    {
      run_probe_stage(&g_active_boot_copy, bundle->devices, bundle->device_count,
                      k_boot_stages[s], &first_err, &first_err_dev);
    }

  park_session_dma_reservations(&g_active_boot_copy, bundle->devices,
                                bundle->device_count);

  for (i = 0u; i < bundle->device_count; i++)
    {
      if (os_device_state_load_acq(&bundle->devices[i]) == OS_DEVICE_STATE_READY)
        {
          ready_cnt++;
        }
      else
        {
          failed_cnt++;
        }
    }

  err_buf[0] = '\0';
  if (failed_cnt > 0u)
    {
      snprintf(err_buf, sizeof(err_buf),
               "overlay probe failed on '%s' (code=%u, domain=%u)",
               first_err_dev != NULL ? first_err_dev : "<unknown>",
               (unsigned int)first_err.code,
               (unsigned int)first_err.domain);
      syslog(LOG_ERR, "typed overlay error: %s\n", err_buf);
    }

  irq = spin_lock_irqsave(&g_boot_lock);
  if (failed_cnt > 0u)
    {
      set_overlay_error_locked(err_buf);
    }
  g_boot_flags |= OS_BOOT_FLAG_OVERLAY_APPLIED;
  g_overlay_state = OVERLAY_APPLIED;
  spin_unlock_irqrestore(&g_boot_lock, irq);

  if (failed_cnt == 0u)
    {
      return OS_RESULT_OK;
    }
  if (ready_cnt > 0u)
    {
      return os_plat_res(OS_PARTIAL_FAILURE);
    }
  return first_err.code != OS_OK ? first_err : os_plat_res(OS_IO_ERROR);
}

#define OS_PLAT_VALID_ACCESS_MASK \
  ((uint8_t)(OS_MEMORY_ACCESS_RW | OS_MEMORY_ACCESS_EXECUTE))

os_result os_typed_validate_cpu_span_in_windows(
  const os_memory_window *windows,
  uint32_t window_count,
  uintptr_t addr,
  size_t len,
  uint8_t req_access)
{
  uintptr_t cur = addr;
  size_t rem = len;

  if (len == 0u)
    {
      return OS_RESULT_OK;
    }

  if (req_access == 0u || (req_access & ~OS_PLAT_VALID_ACCESS_MASK) != 0u ||
      addr == 0u || addr > UINTPTR_MAX - (len - 1u))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_MEMORY, 0u, 0u);
    }

  if (windows == NULL || window_count == 0u)
    {
      return OS_RESULT_OK;
    }

  while (rem > 0u)
    {
      size_t best_step = 0u;
      bool saw_denied = false;
      uint32_t i;

      for (i = 0u; i < window_count; i++)
        {
          const os_memory_window *w = &windows[i];
          size_t avail;

          if (w->size == 0u || w->cpu_base > UINTPTR_MAX - (w->size - 1u))
            {
              continue;
            }
          if (cur < w->cpu_base || (cur - w->cpu_base) >= w->size)
            {
              continue;
            }
          if ((w->access & req_access) != req_access)
            {
              saw_denied = true;
              continue;
            }

          avail = w->size - (size_t)(cur - w->cpu_base);
          if (avail > rem)
            {
              avail = rem;
            }
          if (avail > best_step)
            {
              best_step = avail;
            }
        }

      if (best_step == 0u)
        {
          return os_typed_res(saw_denied ? OS_PERMISSION_DENIED
                                         : OS_DMA_UNREACHABLE,
                              OS_DOMAIN_MEMORY, 0u, 0u);
        }

      rem -= best_step;
      if (rem == 0u)
        {
          break;
        }
      cur += best_step;
    }

  return OS_RESULT_OK;
}

os_result os_typed_check_cpu_span_overlap(
  const os_memory_window *windows,
  uint32_t window_count,
  uintptr_t addr,
  size_t len,
  uint8_t req_access)
{
  uint32_t i;

  if (len == 0u || req_access == 0u)
    {
      return OS_RESULT_OK;
    }

  if ((req_access & ~OS_PLAT_VALID_ACCESS_MASK) != 0u ||
      addr > UINTPTR_MAX - (len - 1u))
    {
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_MEMORY, 0u, 0u);
    }

  if (windows == NULL || window_count == 0u)
    {
      return OS_RESULT_OK;
    }

  for (i = 0u; i < window_count; i++)
    {
      const os_memory_window *w = &windows[i];

      if (w->size == 0u || w->cpu_base > UINTPTR_MAX - (w->size - 1u))
        {
          continue;
        }

      if (os_typed_spans_overlap(addr, len, w->cpu_base, w->size) &&
          (w->access & req_access) != req_access)
        {
          return os_typed_res(OS_PERMISSION_DENIED, OS_DOMAIN_MEMORY, 0u, 0u);
        }
    }

  return OS_RESULT_OK;
}

os_result os_typed_validate_window_policy_fields(uintptr_t cpu_base,
                                                 size_t size,
                                                 uint8_t access,
                                                 uint8_t cache_policy,
                                                 uint32_t cache_line_bytes,
                                                 uint8_t domain)
{
  bool is_pow2;

  if (size == 0u || cpu_base > UINTPTR_MAX - (size - 1u) ||
      (access & ~OS_PLAT_VALID_ACCESS_MASK) != 0u ||
      cache_policy > OS_CACHE_POLICY_WRITE_BACK ||
      cache_line_bytes > UINT16_MAX)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  is_pow2 = cache_line_bytes != 0u &&
            (cache_line_bytes & (cache_line_bytes - 1u)) == 0u;
  if (cache_policy != OS_CACHE_POLICY_NONE)
    {
      uintptr_t mask = (uintptr_t)cache_line_bytes - 1u;

      if (!is_pow2)
        {
          return os_typed_res(OS_ALIGNMENT_ERROR, domain, 0u, 0u);
        }

      if (cpu_base > UINTPTR_MAX - size ||
          (cpu_base + size) > UINTPTR_MAX - mask)
        {
          return os_typed_res(OS_CONFIG_CONFLICT, domain, 0u, 0u);
        }

      return OS_RESULT_OK;
    }

  if (cache_line_bytes != 0u && !is_pow2)
    {
      return os_typed_res(OS_ALIGNMENT_ERROR, domain, 0u, 0u);
    }

  return OS_RESULT_OK;
}

os_result os_platform_check_memory_window(uintptr_t addr,
                                          size_t len,
                                          uint8_t req_access,
                                          bool full_coverage)
{
  const os_memory_window *windows;
  uint32_t window_count;
  irqstate_t irq;
  os_result res;

  irq = spin_lock_irqsave(&g_boot_lock);
  windows = g_active_boot_desc != NULL
              ? g_active_boot_desc->memory_windows
              : NULL;
  window_count = g_active_boot_desc != NULL
                   ? g_active_boot_desc->memory_window_count
                   : 0u;
  res = full_coverage
          ? os_typed_validate_cpu_span_in_windows(windows, window_count,
                                                  addr, len, req_access)
          : os_typed_check_cpu_span_overlap(windows, window_count,
                                            addr, len, req_access);
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return res;
}

#ifndef CONFIG_OS_DMA
os_result os_dma_check_cpu_access(uintptr_t addr,
                                  size_t len,
                                  uint8_t req_access)
{
  return os_platform_check_memory_window(addr, len, req_access, false);
}

os_result os_dma_validate_cpu_span_access(uintptr_t addr,
                                          size_t len,
                                          uint8_t req_access)
{
  return os_platform_check_memory_window(addr, len, req_access, true);
}
#endif

#if defined(__NuttX__) && defined(CONFIG_TYPED_DRIVER_FRAMEWORK) && \
    defined(CONFIG_BOARD_LATE_INITIALIZE)
__attribute__((weak)) extern const uint8_t __os_dtb_start[];
__attribute__((weak)) extern const uint8_t __os_dtb_end[];

void board_late_initialize(void)
{
  uintptr_t dtb_start = (uintptr_t)__os_dtb_start;
  uintptr_t dtb_end   = (uintptr_t)__os_dtb_end;
  const uint8_t *part_blob = NULL;
  uint32_t part_bytes = 0u;
  os_result res;

  if (dtb_start != 0u && dtb_end > dtb_start && (dtb_end - dtb_start) <= UINT32_MAX)
    {
      part_blob  = __os_dtb_start;
      part_bytes = (uint32_t)(dtb_end - dtb_start);
    }

  res = os_platform_boot_late(part_blob, part_bytes, &g_os_platform_boot_desc);
  if (res.code != OS_OK)
    {
      syslog(LOG_ERR,
             "[TYPED-BOOT] Fatal boot failure: code=%u domain=%u detail=%s\n",
             (unsigned int)res.code, (unsigned int)res.domain,
             os_platform_last_boot_error());
      PANIC();
    }
}
#endif

#if defined(__NuttX__) && defined(CONFIG_TYPED_DRIVER_FRAMEWORK) && \
    defined(CONFIG_BOARDCTL_RESET) && defined(CONFIG_ARCH_HAVE_RESET)
__attribute__((weak)) int board_reset(int status)
{
  (void)status;
  up_systemreset();
  return 0;
}
#endif
