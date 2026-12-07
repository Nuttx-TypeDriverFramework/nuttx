#include <nuttx/config.h>

#include <drivers/typed/core/internal.h>
#include <drivers/typed/platform/dtb_decode.h>

#include <nuttx/typed/platform.h>
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
#  include <nuttx/typed/dma.h>
#endif
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#ifdef __NuttX__
#  include <assert.h>
#  include <nuttx/board.h>
#  include <syslog.h>
#  ifdef CONFIG_DEV_CONSOLE
#    include <nuttx/typed/console.h>
#  endif
#  if defined(CONFIG_FS_PROCFS) && !defined(CONFIG_DISABLE_MOUNTPOINT)
#    include <errno.h>
#    include <nuttx/fs/fs.h>
#  endif
#endif

typedef struct dev_dma_binding
{
  const os_device_desc *dev;
  uint32_t dma_index;
  uint32_t refcount;
  os_dma_token token;
  bool active;
} dev_dma_binding;

static const os_init_level k_boot_stages[6] =
{
  OS_INIT_LEVEL_SOC_CORE,
  OS_INIT_LEVEL_SOC_INFRA,
  OS_INIT_LEVEL_BUS,
  OS_INIT_LEVEL_EXTERNAL,
  OS_INIT_LEVEL_FILESYSTEM,
  OS_INIT_LEVEL_SERVICE
};

static spinlock_t g_boot_lock = SP_UNLOCKED;
static bool g_boot_running;
static bool g_has_active_boot;
static uint32_t g_boot_flags;
#if defined(__NuttX__) && defined(CONFIG_OS_CONSOLE) && \
    defined(CONFIG_DEV_CONSOLE)
static bool g_hold_console_boot_clock = true;
#else
static bool g_hold_console_boot_clock = false;
#endif
static const os_device_desc *g_console_boot_clock_dev;
static os_platform_memory_init_fn g_memory_init_fn;
static os_platform_memory_sync_fn g_memory_sync_fn;
#if defined(__NuttX__) && defined(CONFIG_DEV_CONSOLE)
static os_platform_console_handoff_fn g_console_handoff_fn =
    os_console_late_initialize;
#else
static os_platform_console_handoff_fn g_console_handoff_fn;
#endif
static os_platform_early_retire_fn g_early_retire_fn;
static os_platform_board_late_fn g_board_late_fn;
static os_platform_boot_desc g_active_boot_copy;
static const os_platform_boot_desc *g_active_boot_desc;
static os_dtb_decoded_meta g_active_meta;
static char g_last_boot_error[160];
static dev_dma_binding *g_dma_bindings;
static uint32_t g_dma_binding_cap;

void os_platform_set_console_boot_clock_hold(bool enable)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  g_hold_console_boot_clock = enable;
  spin_unlock_irqrestore(&g_boot_lock, irq);
}

void os_platform_release_console_boot_clock(void)
{
  const os_device_desc *dev;
  irqstate_t irq;

  irq = spin_lock_irqsave(&g_boot_lock);
  dev = g_console_boot_clock_dev;
  g_console_boot_clock_dev = NULL;
  spin_unlock_irqrestore(&g_boot_lock, irq);

  if (dev != NULL)
    {
      os_device_clock_disable(dev);
    }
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

void os_platform_set_console_handoff_hook(os_platform_console_handoff_fn fn)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  g_console_handoff_fn = fn;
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

#ifdef __ELF__
__attribute__((weak))
#endif
os_result os_board_late_hook(void)
{
  return OS_RESULT_OK;
}

const os_memory_window *os_platform_memory_windows(uint32_t *out_count)
{
  if (out_count != NULL)
    {
      *out_count = g_active_boot_desc != NULL
                     ? g_active_boot_desc->memory_window_count
                     : 0u;
    }

  return g_active_boot_desc != NULL ? g_active_boot_desc->memory_windows : NULL;
}

static void record_boot_errorf(const char *fmt, ...)
{
  va_list ap;

  if (fmt == NULL || fmt[0] == '\0')
    {
      return;
    }

  va_start(ap, fmt);
  vsnprintf(g_last_boot_error, sizeof(g_last_boot_error), fmt, ap);
  va_end(ap);
#ifdef __NuttX__
  syslog(LOG_ERR, "typed boot error: %s\n", g_last_boot_error);
#endif
}

static bool is_session_parked_family(const os_family_entry *families,
                                     uint32_t family_count,
                                     os_family_kind family)
{
  uint32_t i;

  if (families == NULL)
    {
      return false;
    }

  for (i = 0u; i < family_count; i++)
    {
      if (families[i].family == family)
        {
          return (families[i].flags & OS_FAMILY_FLAG_SESSION_PARKED) != 0u;
        }
    }

  return false;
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
  return g_active_meta.board_name != NULL ? g_active_meta.board_name : "";
}

uint64_t os_platform_system_clock_hz(void)
{
  return g_active_boot_desc != NULL ? g_active_boot_desc->system_clock_hz : 0u;
}

const os_platform_boot_desc *os_platform_current_boot_desc(void)
{
  return g_active_boot_desc;
}

uint32_t os_platform_device_count(void)
{
  return g_active_meta.device_count;
}

const os_device_desc *os_platform_device_at(uint32_t index)
{
  if (g_active_boot_desc == NULL || g_active_boot_desc->devices == NULL ||
      index >= g_active_meta.device_count)
    {
      return NULL;
    }

  return &g_active_boot_desc->devices[index];
}

const os_device_desc *os_platform_find_by_name(const char *name)
{
  uint32_t i;

  if (name == NULL || name[0] == '\0' ||
      g_active_boot_desc == NULL || g_active_boot_desc->devices == NULL)
    {
      return NULL;
    }

  for (i = 0u; i < g_active_meta.device_count; i++)
    {
      const os_device_desc *dev = &g_active_boot_desc->devices[i];
      if (dev->name != NULL && strcmp(dev->name, name) == 0)
        {
          return dev;
        }
    }

  return NULL;
}

const os_family_entry *os_platform_find_family(os_family_kind family)
{
  uint32_t i;

  if (g_active_boot_desc == NULL || g_active_boot_desc->families == NULL)
    {
      return NULL;
    }

  for (i = 0u; i < g_active_boot_desc->family_count; i++)
    {
      if (g_active_boot_desc->families[i].family == family)
        {
          return &g_active_boot_desc->families[i];
        }
    }

  return NULL;
}

const os_device_desc *os_platform_chosen_console(void)
{
  return g_active_meta.chosen_console;
}

const struct os_console_transport_ops *os_platform_chosen_console_ops(void)
{
  const os_device_desc *dev = g_active_meta.chosen_console;
  const os_family_entry *fam;

  if (dev == NULL)
    {
      return NULL;
    }

  fam = os_platform_find_family(dev->family);
  if (fam == NULL || (fam->flags & OS_FAMILY_FLAG_CONSOLE_CAPABLE) == 0u)
    {
      return NULL;
    }

  return fam->console_ops;
}

const char *os_platform_last_boot_error(void)
{
  return g_last_boot_error;
}

os_result os_platform_resolve_alias(const char *alias_name,
                                    bool optional,
                                    os_family_kind expected_family,
                                    const os_device_desc **out_dev)
{
  uint32_t i;

  if (out_dev != NULL)
    {
      *out_dev = NULL;
    }

  if (alias_name == NULL || alias_name[0] == '\0' || out_dev == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  if (g_active_boot_desc == NULL)
    {
      return os_plat_res(OS_UNAVAILABLE);
    }

  for (i = 0u; i < g_active_boot_desc->alias_count; i++)
    {
      const os_alias_entry *ae = &g_active_boot_desc->aliases[i];
      if (ae->alias != NULL && strcmp(ae->alias, alias_name) == 0)
        {
          if (expected_family != OS_FAMILY_NONE && ae->family != expected_family)
            {
              return os_plat_res(OS_TYPE_MISMATCH);
            }
          if (ae->target == NULL)
            {
              return os_plat_res(OS_NOT_FOUND);
            }
          if (ae->target->state != OS_DEVICE_STATE_READY)
            {
              return os_plat_res(OS_UNAVAILABLE);
            }
          *out_dev = ae->target;
          return OS_RESULT_OK;
        }
    }

  return os_plat_res(optional ? OS_NOT_FOUND : OS_INVALID_ARGUMENT);
}

os_result os_platform_resolve_path(const char *path,
                                   os_family_kind expected_family,
                                   const os_device_desc **out_dev)
{
  const char *leaf;
  const os_device_desc *dev;
  uint32_t i;

  if (out_dev != NULL)
    {
      *out_dev = NULL;
    }

  if (path == NULL || out_dev == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  if (strncmp(path, "/dev/typed/", 11u) != 0)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  leaf = path + 11u;
  if (leaf[0] == '\0' || strchr(leaf, '/') != NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  if (g_active_boot_desc == NULL)
    {
      return os_plat_res(OS_UNAVAILABLE);
    }

  /* Match aliases first, then physical device names */
  for (i = 0u; i < g_active_boot_desc->alias_count; i++)
    {
      const os_alias_entry *ae = &g_active_boot_desc->aliases[i];
      if (ae->alias != NULL && strcmp(ae->alias, leaf) == 0)
        {
          if (ae->target == NULL)
            {
              return os_plat_res(OS_NOT_FOUND);
            }
          if (expected_family != OS_FAMILY_NONE &&
              ae->target->family != expected_family)
            {
              return os_plat_res(OS_TYPE_MISMATCH);
            }
          if (ae->target->state != OS_DEVICE_STATE_READY)
            {
              return os_plat_res(OS_UNAVAILABLE);
            }
          *out_dev = ae->target;
          return OS_RESULT_OK;
        }
    }

  dev = os_platform_find_by_name(leaf);
  if (dev == NULL)
    {
      return os_plat_res(OS_NOT_FOUND);
    }
  if (expected_family != OS_FAMILY_NONE && dev->family != expected_family)
    {
      return os_plat_res(OS_TYPE_MISMATCH);
    }
  if (dev->state != OS_DEVICE_STATE_READY)
    {
      return os_plat_res(OS_UNAVAILABLE);
    }

  *out_dev = dev;
  return OS_RESULT_OK;
}

os_result os_platform_resolve_device_alias(const os_device_alias *alias,
                                           const char *expected_compatible,
                                           const os_device_desc **out_dev)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out_dev != NULL)
    {
      *out_dev = NULL;
    }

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

  res = os_platform_resolve_alias(alias->name, alias->optional,
                                  OS_FAMILY_NONE, &dev);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (dev->compatible == NULL ||
      strcmp(dev->compatible, expected_compatible) != 0)
    {
      return os_plat_res(OS_TYPE_MISMATCH);
    }

  *out_dev = dev;
  return OS_RESULT_OK;
}

os_result os_platform_resolve_device_path(const char *path,
                                          const char *expected_compatible,
                                          const os_device_desc **out_dev)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out_dev != NULL)
    {
      *out_dev = NULL;
    }

  if (path == NULL ||
      expected_compatible == NULL || expected_compatible[0] == '\0' ||
      out_dev == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  res = os_platform_resolve_path(path, OS_FAMILY_NONE, &dev);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (dev->compatible == NULL ||
      strcmp(dev->compatible, expected_compatible) != 0)
    {
      return os_plat_res(OS_TYPE_MISMATCH);
    }

  *out_dev = dev;
  return OS_RESULT_OK;
}

os_result os_device_clock_enable(const os_device_desc *dev)
{
  uint32_t i;

  if (dev == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }
  if (dev->resources == NULL || dev->resource_count == 0u)
    {
      return OS_RESULT_OK;
    }

  for (i = 0u; i < dev->resource_count; i++)
    {
      const os_resource *r = &dev->resources[i];
      if (r->kind == OS_RESOURCE_CLOCK && r->provider != NULL)
        {
          const os_clock_provider *cp =
            OS_CONTAINER_OF(r->provider, const os_clock_provider, base);
          if (cp->enable != NULL)
            {
              os_result res = cp->enable(cp, r->config);
              if (res.code != OS_OK)
                {
                  while (i > 0u)
                    {
                      const os_resource *prev = &dev->resources[--i];
                      if (prev->kind == OS_RESOURCE_CLOCK && prev->provider != NULL)
                        {
                          const os_clock_provider *pcp =
                            OS_CONTAINER_OF(prev->provider, const os_clock_provider, base);
                          if (pcp->disable != NULL)
                            {
                              (void)pcp->disable(pcp, prev->config);
                            }
                        }
                    }
                  return res;
                }
            }
        }
    }

  return OS_RESULT_OK;
}

void os_device_clock_disable(const os_device_desc *dev)
{
  uint32_t i;

  if (dev == NULL || dev->resources == NULL)
    {
      return;
    }

  i = dev->resource_count;
  while (i > 0u)
    {
      const os_resource *r = &dev->resources[--i];
      if (r->kind == OS_RESOURCE_CLOCK && r->provider != NULL)
        {
          const os_clock_provider *cp =
            OS_CONTAINER_OF(r->provider, const os_clock_provider, base);
          if (cp->disable != NULL)
            {
              (void)cp->disable(cp, r->config);
            }
        }
    }
}

os_result os_device_clock_rate_hz(const os_device_desc *dev,
                                  uint32_t index,
                                  uint64_t *out_hz)
{
  uint32_t seen = 0u;
  uint32_t i;

  if (dev == NULL || out_hz == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  *out_hz = 0u;
  if (dev->resources == NULL)
    {
      return os_plat_res(OS_NOT_FOUND);
    }

  for (i = 0u; i < dev->resource_count; i++)
    {
      const os_resource *r = &dev->resources[i];
      if (r->kind == OS_RESOURCE_CLOCK && r->provider != NULL)
        {
          if (seen == index)
            {
              const os_clock_provider *cp =
                OS_CONTAINER_OF(r->provider, const os_clock_provider, base);
              if (cp->get_rate_hz == NULL)
                {
                  return os_plat_res(OS_UNSUPPORTED);
                }
              return cp->get_rate_hz(cp, r->config, out_hz);
            }
          seen++;
        }
    }

  return os_plat_res(OS_NOT_FOUND);
}

os_result os_device_pin_apply(const os_device_desc *dev)
{
  uint32_t i;

  if (dev == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }
  if (dev->resources == NULL || dev->resource_count == 0u)
    {
      return OS_RESULT_OK;
    }

  for (i = 0u; i < dev->resource_count; i++)
    {
      const os_resource *r = &dev->resources[i];
      if (r->kind == OS_RESOURCE_PIN && r->provider != NULL)
        {
          const os_pin_provider *pp =
            OS_CONTAINER_OF(r->provider, const os_pin_provider, base);
          if (pp->apply != NULL)
            {
              os_result res = pp->apply(pp, r->config);
              if (res.code != OS_OK)
                {
                  while (i > 0u)
                    {
                      const os_resource *prev = &dev->resources[--i];
                      if (prev->kind == OS_RESOURCE_PIN && prev->provider != NULL)
                        {
                          const os_pin_provider *ppp =
                            OS_CONTAINER_OF(prev->provider, const os_pin_provider, base);
                          if (ppp->release != NULL)
                            {
                              (void)ppp->release(ppp, prev->config);
                            }
                        }
                    }
                  return res;
                }
            }
        }
    }

  return OS_RESULT_OK;
}

void os_device_pin_release(const os_device_desc *dev)
{
  uint32_t i;

  if (dev == NULL || dev->resources == NULL)
    {
      return;
    }

  i = dev->resource_count;
  while (i > 0u)
    {
      const os_resource *r = &dev->resources[--i];
      if (r->kind == OS_RESOURCE_PIN && r->provider != NULL)
        {
          const os_pin_provider *pp =
            OS_CONTAINER_OF(r->provider, const os_pin_provider, base);
          if (pp->release != NULL)
            {
              (void)pp->release(pp, r->config);
            }
        }
    }
}

static os_result find_irq_resource(const os_device_desc *dev,
                                   uint32_t index,
                                   const os_resource **out_res)
{
  uint32_t seen = 0u;
  uint32_t i;

  if (dev == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }
  if (dev->resources == NULL)
    {
      return os_plat_res(OS_NOT_FOUND);
    }

  for (i = 0u; i < dev->resource_count; i++)
    {
      const os_resource *r = &dev->resources[i];
      if (r->kind == OS_RESOURCE_IRQ && r->provider != NULL)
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

os_result os_device_irq_attach(const os_device_desc *dev,
                               uint32_t index,
                               os_irq_listener *listener)
{
  const os_resource *r = NULL;
  const os_irq_provider *ip;
  os_result res;

  if (listener == NULL || listener->on_irq == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  res = find_irq_resource(dev, index, &r);
  if (res.code != OS_OK)
    {
      return res;
    }

  ip = OS_CONTAINER_OF(r->provider, const os_irq_provider, base);
  if (ip->attach == NULL)
    {
      return os_plat_res(OS_UNSUPPORTED);
    }
  return ip->attach(ip, r->config, listener);
}

os_result os_device_irq_detach(const os_device_desc *dev, uint32_t index)
{
  const os_resource *r = NULL;
  const os_irq_provider *ip;
  os_result res = find_irq_resource(dev, index, &r);

  if (res.code != OS_OK)
    {
      return res;
    }

  ip = OS_CONTAINER_OF(r->provider, const os_irq_provider, base);
  if (ip->disable != NULL)
    {
      (void)ip->disable(ip, r->config);
    }
  if (ip->attach == NULL)
    {
      return os_plat_res(OS_UNSUPPORTED);
    }
  return ip->attach(ip, r->config, NULL);
}

os_result os_device_irq_enable(const os_device_desc *dev)
{
  uint32_t i;

  if (dev == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }
  if (dev->resources == NULL || dev->resource_count == 0u)
    {
      return OS_RESULT_OK;
    }

  for (i = 0u; i < dev->resource_count; i++)
    {
      const os_resource *r = &dev->resources[i];
      if (r->kind == OS_RESOURCE_IRQ && r->provider != NULL)
        {
          const os_irq_provider *ip =
            OS_CONTAINER_OF(r->provider, const os_irq_provider, base);
          if (ip->enable != NULL)
            {
              os_result res = ip->enable(ip, r->config);
              if (res.code != OS_OK)
                {
                  while (i > 0u)
                    {
                      const os_resource *prev = &dev->resources[--i];
                      if (prev->kind == OS_RESOURCE_IRQ && prev->provider != NULL)
                        {
                          const os_irq_provider *pip =
                            OS_CONTAINER_OF(prev->provider, const os_irq_provider, base);
                          if (pip->disable != NULL)
                            {
                              (void)pip->disable(pip, prev->config);
                            }
                        }
                    }
                  return res;
                }
            }
        }
    }

  return OS_RESULT_OK;
}

void os_device_irq_disable(const os_device_desc *dev)
{
  uint32_t i;

  if (dev == NULL || dev->resources == NULL)
    {
      return;
    }

  i = dev->resource_count;
  while (i > 0u)
    {
      const os_resource *r = &dev->resources[--i];
      if (r->kind == OS_RESOURCE_IRQ && r->provider != NULL)
        {
          const os_irq_provider *ip =
            OS_CONTAINER_OF(r->provider, const os_irq_provider, base);
          if (ip->disable != NULL)
            {
              (void)ip->disable(ip, r->config);
            }
        }
    }
}

static void release_device_dma_prefix(const os_device_desc *dev,
                                      uint32_t max_dma_idx)
{
  irqstate_t irq;
  uint32_t s;

  if (dev == NULL || max_dma_idx == 0u)
    {
      return;
    }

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
          g_dma_bindings[s].active && g_dma_bindings[s].dev == dev &&
          g_dma_bindings[s].dma_index < max_dma_idx)
        {
          if (g_dma_bindings[s].refcount > 1u)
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
          if (dp->release != NULL)
            {
              (void)dp->release(dp, &tok);
            }
        }
    }
}

os_result os_device_dma_reserve(const os_device_desc *dev)
{
  uint32_t dma_idx = 0u;
  uint32_t i;

  if (dev == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }
  if (dev->resources == NULL || dev->resource_count == 0u)
    {
      return OS_RESULT_OK;
    }

  for (i = 0u; i < dev->resource_count; i++)
    {
      const os_resource *r = &dev->resources[i];
      if (r->kind == OS_RESOURCE_DMA && r->provider != NULL)
        {
          const os_dma_provider *dp =
            OS_CONTAINER_OF(r->provider, const os_dma_provider, base);
          os_dma_token tok = { NULL, 0u };
          irqstate_t irq;
          uint32_t free_slot = UINT32_MAX;
          bool reused = false;
          bool ref_overflow = false;
          uint32_t s;

          irq = spin_lock_irqsave(&g_boot_lock);
          if (g_dma_bindings != NULL)
            {
              for (s = 0u; s < g_dma_binding_cap; s++)
                {
                  if (g_dma_bindings[s].active &&
                      g_dma_bindings[s].dev == dev &&
                      g_dma_bindings[s].dma_index == dma_idx)
                    {
                      if (g_dma_bindings[s].refcount == UINT32_MAX)
                        {
                          ref_overflow = true;
                        }
                      else
                        {
                          g_dma_bindings[s].refcount++;
                          reused = true;
                        }
                      break;
                    }
                  if (!g_dma_bindings[s].active && free_slot == UINT32_MAX)
                    {
                      free_slot = s;
                    }
                }
            }
          spin_unlock_irqrestore(&g_boot_lock, irq);

          if (ref_overflow)
            {
              release_device_dma_prefix(dev, dma_idx);
              return os_plat_res(OS_BUSY);
            }
          if (reused)
            {
              dma_idx++;
              continue;
            }
          if (free_slot == UINT32_MAX)
            {
              release_device_dma_prefix(dev, dma_idx);
              return os_plat_res(OS_NO_MEMORY);
            }

          if (dp->reserve != NULL)
            {
              os_result res = dp->reserve(dp, r->config, &tok);
              if (res.code != OS_OK)
                {
                  release_device_dma_prefix(dev, dma_idx);
                  return res;
                }
            }
          else
            {
              tok.provider = r->provider;
              tok.slot = dma_idx;
            }

          irq = spin_lock_irqsave(&g_boot_lock);
          free_slot = UINT32_MAX;
          if (g_dma_bindings != NULL)
            {
              for (s = 0u; s < g_dma_binding_cap; s++)
                {
                  if (g_dma_bindings[s].active &&
                      g_dma_bindings[s].dev == dev &&
                      g_dma_bindings[s].dma_index == dma_idx)
                    {
                      if (g_dma_bindings[s].refcount == UINT32_MAX)
                        {
                          ref_overflow = true;
                        }
                      else
                        {
                          g_dma_bindings[s].refcount++;
                          reused = true;
                        }
                      break;
                    }
                  if (!g_dma_bindings[s].active && free_slot == UINT32_MAX)
                    {
                      free_slot = s;
                    }
                }
            }
          if (!reused && !ref_overflow && free_slot != UINT32_MAX)
            {
              g_dma_bindings[free_slot].dev = dev;
              g_dma_bindings[free_slot].dma_index = dma_idx;
              g_dma_bindings[free_slot].refcount = 1u;
              g_dma_bindings[free_slot].token = tok;
              g_dma_bindings[free_slot].active = true;
            }
          spin_unlock_irqrestore(&g_boot_lock, irq);

          if (ref_overflow)
            {
              if (dp->release != NULL && tok.provider != NULL)
                {
                  (void)dp->release(dp, &tok);
                }
              release_device_dma_prefix(dev, dma_idx);
              return os_plat_res(OS_BUSY);
            }
          if (reused)
            {
              if (dp->release != NULL && tok.provider != NULL)
                {
                  (void)dp->release(dp, &tok);
                }
              dma_idx++;
              continue;
            }
          if (free_slot == UINT32_MAX)
            {
              if (dp->release != NULL && tok.provider != NULL)
                {
                  (void)dp->release(dp, &tok);
                }
              release_device_dma_prefix(dev, dma_idx);
              return os_plat_res(OS_NO_MEMORY);
            }

          dma_idx++;
        }
    }

  return OS_RESULT_OK;
}

void os_device_dma_release(const os_device_desc *dev)
{
  irqstate_t irq;
  uint32_t s;

  if (dev == NULL)
    {
      return;
    }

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
          g_dma_bindings[s].active && g_dma_bindings[s].dev == dev)
        {
          if (g_dma_bindings[s].refcount > 1u)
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
          if (dp->release != NULL)
            {
              (void)dp->release(dp, &tok);
            }
        }
    }
}

os_result os_device_dma_token(const os_device_desc *dev,
                              uint32_t index,
                              os_dma_token *out_token)
{
  irqstate_t irq;
  uint32_t s;

  if (dev == NULL || out_token == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  memset(out_token, 0, sizeof(*out_token));
  irq = spin_lock_irqsave(&g_boot_lock);
  if (g_dma_bindings != NULL)
    {
      for (s = 0u; s < g_dma_binding_cap; s++)
        {
          if (g_dma_bindings[s].active &&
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

static void probe_one_device(const os_platform_boot_desc *boot_desc,
                             os_device_desc *dev)
{
  os_result res;

  if (dev->driver == NULL || dev->driver->probe == NULL)
    {
      dev->state = OS_DEVICE_STATE_FAILED;
      return;
    }

  /* Phase A: Enable CLOCK, apply PIN, reserve DMA before probe */
  res = os_device_clock_enable(dev);
  if (res.code != OS_OK)
    {
      dev->state = OS_DEVICE_STATE_FAILED;
      return;
    }

  res = os_device_pin_apply(dev);
  if (res.code != OS_OK)
    {
      os_device_clock_disable(dev);
      dev->state = OS_DEVICE_STATE_FAILED;
      return;
    }

  res = os_device_dma_reserve(dev);
  if (res.code != OS_OK)
    {
      os_device_pin_release(dev);
      os_device_clock_disable(dev);
      dev->state = OS_DEVICE_STATE_FAILED;
      return;
    }

  /* Phase B: Probe driver while device IRQ remains masked */
  res = dev->driver->probe(dev, dev->hw_config);
  if (res.code != OS_OK)
    {
      os_device_irq_disable(dev);
      os_device_dma_release(dev);
      os_device_pin_release(dev);
      os_device_clock_disable(dev);
      dev->state = OS_DEVICE_STATE_FAILED;
      return;
    }

  /* Phase C: Session-bound peripherals park clock and keep IRQ masked until a
   * session opens. DMA reservations stay held across all boot probe stages so
   * cross-device DMA stream conflicts in untrusted DTBs are guaranteed to fail
   * probe, and are parked once all probe stages complete.
   */
  if (is_session_parked_family(boot_desc->families,
                               boot_desc->family_count,
                               dev->family))
    {
      bool keep_console_clock = false;
      irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
      if (g_hold_console_boot_clock &&
          g_active_meta.chosen_console == dev &&
          g_console_boot_clock_dev == NULL)
        {
          g_console_boot_clock_dev = dev;
          keep_console_clock = true;
        }
      spin_unlock_irqrestore(&g_boot_lock, irq);

      if (!keep_console_clock)
        {
          os_device_clock_disable(dev);
        }
    }
  else
    {
      res = os_device_irq_enable(dev);
      if (res.code != OS_OK)
        {
          os_device_dma_release(dev);
          os_device_pin_release(dev);
          os_device_clock_disable(dev);
          dev->state = OS_DEVICE_STATE_FAILED;
          return;
        }
    }

  dev->state = OS_DEVICE_STATE_READY;
}

static void run_probe_stage(const os_platform_boot_desc *boot_desc,
                            uint32_t device_count,
                            os_init_level stage)
{
  bool progressed;
  uint32_t i;

  do
    {
      progressed = false;
      for (i = 0u; i < device_count; i++)
        {
          os_device_desc *dev = &boot_desc->devices[i];
          if (dev->init_level != stage || dev->state != OS_DEVICE_STATE_UNPROBED)
            {
              continue;
            }

          if (dev->parent != NULL)
            {
              if (dev->parent->state == OS_DEVICE_STATE_FAILED)
                {
                  dev->state = OS_DEVICE_STATE_FAILED;
                  progressed = true;
                  continue;
                }
              if (dev->parent->state != OS_DEVICE_STATE_READY)
                {
                  continue;
                }
            }

          probe_one_device(boot_desc, dev);
          progressed = true;
        }
    }
  while (progressed);

  for (i = 0u; i < device_count; i++)
    {
      os_device_desc *dev = &boot_desc->devices[i];
      if (dev->init_level == stage && dev->state == OS_DEVICE_STATE_UNPROBED)
        {
          dev->state = OS_DEVICE_STATE_FAILED;
        }
    }
}

static void park_session_dma_reservations(const os_platform_boot_desc *boot_desc,
                                          uint32_t device_count)
{
  uint32_t i;

  if (boot_desc == NULL || boot_desc->devices == NULL)
    {
      return;
    }

  for (i = 0u; i < device_count; i++)
    {
      const os_device_desc *dev = &boot_desc->devices[i];
      if (dev->state == OS_DEVICE_STATE_READY &&
          is_session_parked_family(boot_desc->families,
                                   boot_desc->family_count,
                                   dev->family))
        {
          os_device_dma_release(dev);
        }
    }
}

static void force_release_device_dma_bindings(const os_device_desc *dev)
{
  irqstate_t irq;
  uint32_t s;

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
          g_dma_bindings[s].active &&
          (dev == NULL || g_dma_bindings[s].dev == dev))
        {
          tok = g_dma_bindings[s].token;
          memset(&g_dma_bindings[s], 0, sizeof(g_dma_bindings[s]));
          do_rel = true;
        }
      spin_unlock_irqrestore(&g_boot_lock, irq);

      if (do_rel && tok.provider != NULL)
        {
          const os_dma_provider *dp =
            OS_CONTAINER_OF(tok.provider, const os_dma_provider, base);
          if (dp->release != NULL)
            {
              (void)dp->release(dp, &tok);
            }
        }
    }
}

/* [EXP-14] Tear down active family sessions in reverse init order (child
 * families before parent bus/controller families) and release all READY
 * devices' claimed IRQs, DMAs, pins, and non-parked clocks in reverse probe
 * order before clearing g_dma_bindings or overwriting static pools.
 */
static void teardown_active_boot_resources(
    bool reset_dma_heaps,
    const os_platform_boot_desc *fallback_desc)
{
  os_device_desc *active_devs = NULL;
  uint32_t active_count = 0u;
  const os_family_entry *active_fams = NULL;
  uint32_t active_fam_count = 0u;
  const os_family_entry *reset_fams = NULL;
  uint32_t reset_fam_count = 0u;
  irqstate_t irq;

  os_platform_release_console_boot_clock();

  irq = spin_lock_irqsave(&g_boot_lock);
  if (g_has_active_boot)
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
          if (reset_fams[f].reset != NULL)
            {
              reset_fams[f].reset();
            }
        }
    }

  irq = spin_lock_irqsave(&g_boot_lock);
  if (g_has_active_boot && g_active_boot_copy.devices != NULL)
    {
      active_devs = g_active_boot_copy.devices;
      active_count = g_active_meta.device_count;
      if (active_count > g_active_boot_copy.device_capacity)
        {
          active_count = g_active_boot_copy.device_capacity;
        }
    }
  g_has_active_boot = false;
  g_active_boot_desc = NULL;
  memset(&g_active_meta, 0, sizeof(g_active_meta));
  spin_unlock_irqrestore(&g_boot_lock, irq);

  while (active_count > 0u)
    {
      os_device_desc *dev;

      active_count--;
      dev = &active_devs[active_count];
      if (dev->state == OS_DEVICE_STATE_READY)
        {
          bool parked = is_session_parked_family(active_fams,
                                                 active_fam_count,
                                                 dev->family);

          if (!parked)
            {
              os_device_irq_disable(dev);
            }
          force_release_device_dma_bindings(dev);
          os_device_pin_release(dev);
          if (!parked)
            {
              os_device_clock_disable(dev);
            }
        }
      dev->state = OS_DEVICE_STATE_UNPROBED;
    }

  force_release_device_dma_bindings(NULL);
  {
    dev_dma_binding *old_bindings;

    irq = spin_lock_irqsave(&g_boot_lock);
    old_bindings = g_dma_bindings;
    g_dma_bindings = NULL;
    g_dma_binding_cap = 0u;
    spin_unlock_irqrestore(&g_boot_lock, irq);

    if (old_bindings != NULL)
      {
        os_typed_free(old_bindings);
      }
  }
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
  if (reset_dma_heaps)
    {
      os_dma_reset_heaps();
    }
#else
  (void)reset_dma_heaps;
#endif
}

void os_platform_reset(void)
{
  irqstate_t irq;

  if (up_interrupt_context())
    {
      return;
    }

  irq = spin_lock_irqsave(&g_boot_lock);
  if (g_boot_running)
    {
      spin_unlock_irqrestore(&g_boot_lock, irq);
      return;
    }
  g_boot_running = true;
  spin_unlock_irqrestore(&g_boot_lock, irq);

  teardown_active_boot_resources(true, NULL);

  irq = spin_lock_irqsave(&g_boot_lock);
  g_boot_running = false;
  spin_unlock_irqrestore(&g_boot_lock, irq);
}

static bool memory_windows_equal(const os_memory_window *a,
                                 uint32_t a_count,
                                 const os_memory_window *b,
                                 uint32_t b_count)
{
  uint32_t i;

  if (a_count != b_count)
    {
      return false;
    }

  if (a == b || a_count == 0u)
    {
      return true;
    }

  if (a == NULL || b == NULL)
    {
      return false;
    }

  for (i = 0u; i < a_count; i++)
    {
      if (a[i].cpu_base != b[i].cpu_base ||
          a[i].dma_base != b[i].dma_base ||
          a[i].size != b[i].size ||
          a[i].master_mask != b[i].master_mask ||
          a[i].access != b[i].access ||
          a[i].cache_policy != b[i].cache_policy ||
          a[i].cache_line_bytes != b[i].cache_line_bytes)
        {
          return false;
        }

      if (a[i].name != b[i].name)
        {
          if (a[i].name == NULL || b[i].name == NULL ||
              strcmp(a[i].name, b[i].name) != 0)
            {
              return false;
            }
        }
    }

  return true;
}

static os_result boot_from_blob(const uint8_t *blob,
                                uint32_t blob_bytes,
                                const os_platform_boot_desc *boot_desc,
                                bool *out_decode_failed,
                                bool force_teardown,
                                bool cold_mem_inited)
{
  irqstate_t irq;
  os_platform_memory_sync_fn mem_sync_fn;
  bool had_active_boot;
  bool did_teardown = false;
  os_result res;
  os_dtb_decoded_meta meta;
  uint32_t dma_total = 0u;
  uint32_t s;
  uint32_t i;

  if (out_decode_failed != NULL)
    {
      *out_decode_failed = false;
    }

  if (up_interrupt_context())
    {
      return os_plat_res(OS_INVALID_CONTEXT);
    }

  irq = spin_lock_irqsave(&g_boot_lock);
  if (g_boot_running)
    {
      spin_unlock_irqrestore(&g_boot_lock, irq);
      return os_plat_res(OS_BUSY);
    }
  g_boot_running = true;
  g_last_boot_error[0] = '\0';
  mem_sync_fn = g_memory_sync_fn;
  had_active_boot = g_has_active_boot ||
                    g_dma_bindings != NULL ||
                    g_console_boot_clock_dev != NULL;
  spin_unlock_irqrestore(&g_boot_lock, irq);

  if (had_active_boot || force_teardown)
    {
      teardown_active_boot_resources(mem_sync_fn != NULL, boot_desc);
      did_teardown = true;
    }

  res = os_dtb_decode_into_pools(blob, blob_bytes, boot_desc,
                                 &meta, g_last_boot_error,
                                 sizeof(g_last_boot_error));
  if (res.code != OS_OK)
    {
      if (out_decode_failed != NULL)
        {
          *out_decode_failed = true;
        }
#ifdef __NuttX__
      if (g_last_boot_error[0] != '\0')
        {
          syslog(LOG_ERR, "typed boot error: %s\n", g_last_boot_error);
        }
#endif
      goto out;
    }

  irq = spin_lock_irqsave(&g_boot_lock);
  g_active_boot_copy = *boot_desc;
  g_active_boot_copy.memory_windows = meta.memory_windows;
  g_active_boot_copy.memory_window_count = meta.memory_window_count;
  g_active_boot_copy.onchip_heaps = boot_desc->onchip_heaps;
  g_active_meta = meta;
  g_has_active_boot = true;
  g_active_boot_desc = &g_active_boot_copy;
  spin_unlock_irqrestore(&g_boot_lock, irq);

  if (mem_sync_fn != NULL &&
      !(cold_mem_inited && !did_teardown &&
        memory_windows_equal(boot_desc->memory_windows,
                             boot_desc->memory_window_count,
                             g_active_boot_copy.memory_windows,
                             g_active_boot_copy.memory_window_count)))
    {
      res = mem_sync_fn(g_active_boot_copy.memory_windows,
                        g_active_boot_copy.memory_window_count);
      if (res.code != OS_OK)
        {
          irq = spin_lock_irqsave(&g_boot_lock);
          g_has_active_boot = false;
          g_active_boot_desc = NULL;
          memset(&g_active_meta, 0, sizeof(g_active_meta));
          spin_unlock_irqrestore(&g_boot_lock, irq);
          if (out_decode_failed != NULL)
            {
              *out_decode_failed = true;
            }
          record_boot_errorf("platform memory window sync failed (code=%u)",
                             (unsigned int)res.code);
          goto out;
        }
    }

  /* Dynamically allocate exact DMA binding table sized to decoded OS_RESOURCE_DMA count */
  for (i = 0u; i < meta.device_count; i++)
    {
      const os_device_desc *d = &boot_desc->devices[i];
      uint32_t r;

      for (r = 0u; r < d->resource_count; r++)
        {
          if (d->resources[r].kind == OS_RESOURCE_DMA &&
              d->resources[r].provider != NULL)
            {
              dma_total++;
            }
        }
    }

  if (dma_total > 0u)
    {
      dev_dma_binding *bindings;

      if ((size_t)dma_total > SIZE_MAX / sizeof(dev_dma_binding))
        {
          irq = spin_lock_irqsave(&g_boot_lock);
          g_has_active_boot = false;
          g_active_boot_desc = NULL;
          memset(&g_active_meta, 0, sizeof(g_active_meta));
          spin_unlock_irqrestore(&g_boot_lock, irq);
          record_boot_errorf("DMA binding table size overflow");
          res = os_plat_res(OS_NO_MEMORY);
          goto out;
        }

      bindings = (dev_dma_binding *)os_typed_zalloc(
          (size_t)dma_total * sizeof(dev_dma_binding));
      if (bindings == NULL)
        {
          irq = spin_lock_irqsave(&g_boot_lock);
          g_has_active_boot = false;
          g_active_boot_desc = NULL;
          memset(&g_active_meta, 0, sizeof(g_active_meta));
          spin_unlock_irqrestore(&g_boot_lock, irq);
          record_boot_errorf("out of memory allocating DMA binding table");
          res = os_plat_res(OS_NO_MEMORY);
          goto out;
        }

      irq = spin_lock_irqsave(&g_boot_lock);
      g_dma_bindings = bindings;
      g_dma_binding_cap = dma_total;
      spin_unlock_irqrestore(&g_boot_lock, irq);
    }

  for (s = 0u; s < 6u; s++)
    {
      run_probe_stage(boot_desc, meta.device_count, k_boot_stages[s]);
#if defined(__NuttX__) && defined(CONFIG_FS_PROCFS) && \
    !defined(CONFIG_DISABLE_MOUNTPOINT)
      if (k_boot_stages[s] == OS_INIT_LEVEL_FILESYSTEM)
        {
#  ifdef CONFIG_NSH_PROC_MOUNTPOINT
          const char *mountpoint = CONFIG_NSH_PROC_MOUNTPOINT;
#  else
          const char *mountpoint = "/proc";
#  endif
          int mret = nx_mount(NULL, mountpoint, "procfs", 0, NULL);
          if (mret < 0 && mret != -EEXIST)
            {
              park_session_dma_reservations(boot_desc, meta.device_count);
              record_boot_errorf("procfs auto-mount at '%s' failed (%d)",
                                 mountpoint, mret);
              res = os_plat_res(OS_IO_ERROR);
              goto out;
            }
        }
#endif
    }

  /* Park boot-time DMA reservations for session-bound peripherals now that
   * cross-device DMA conflict verification across all 6 stages is complete.
   */
  park_session_dma_reservations(boot_desc, meta.device_count);

  /* Verify all required aliases and chosen.console probed successfully */
  for (i = 0u; i < boot_desc->alias_count; i++)
    {
      const os_alias_entry *ae = &boot_desc->aliases[i];
      if (!ae->optional &&
          (ae->target == NULL || ae->target->state != OS_DEVICE_STATE_READY))
        {
          record_boot_errorf("required alias '%s' target device failed to probe",
                             ae->alias != NULL ? ae->alias : "<null>");
          res = os_plat_res(OS_DEPENDENCY_FAILED);
          goto out;
        }
    }

  if (meta.chosen_console != NULL &&
      meta.chosen_console->state != OS_DEVICE_STATE_READY)
    {
      record_boot_errorf("chosen.console '%s' failed to probe",
                         meta.chosen_console->name != NULL ? meta.chosen_console->name : "<null>");
      res = os_plat_res(OS_DEPENDENCY_FAILED);
      goto out;
    }

  res = OS_RESULT_OK;

out:
  irq = spin_lock_irqsave(&g_boot_lock);
  g_boot_running = false;
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return res;
}

os_result os_platform_boot(const uint8_t *blob,
                           uint32_t blob_bytes,
                           const os_platform_boot_desc *boot_desc)
{
  return boot_from_blob(blob, blob_bytes, boot_desc, NULL, false, false);
}

static os_result boot_partition_internal(const uint8_t *partition_blob,
                                         uint32_t partition_bytes,
                                         const os_platform_boot_desc *boot_desc,
                                         bool cold_mem_inited)
{
  irqstate_t irq;
  uint32_t part_flags = OS_BOOT_FLAG_FALLBACK_DTB;
  bool fallback_needs_teardown = false;

  if (up_interrupt_context())
    {
      return os_plat_res(OS_INVALID_CONTEXT);
    }

  if (boot_desc == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  irq = spin_lock_irqsave(&g_boot_lock);
  if (g_boot_running)
    {
      spin_unlock_irqrestore(&g_boot_lock, irq);
      return os_plat_res(OS_BUSY);
    }
  g_boot_flags = OS_BOOT_FLAG_NONE;
  spin_unlock_irqrestore(&g_boot_lock, irq);

  if (partition_blob != NULL && partition_bytes > 0u)
    {
      if (os_dtb_check(partition_blob, partition_bytes,
                       boot_desc->expected_fingerprint, &part_flags))
        {
          bool decode_failed = false;
          os_result ext_res = boot_from_blob(partition_blob, partition_bytes,
                                             boot_desc, &decode_failed,
                                             false, cold_mem_inited);
          if (ext_res.code == OS_OK || !decode_failed)
            {
              return ext_res;
            }

          part_flags = OS_BOOT_FLAG_FALLBACK_DTB;
          fallback_needs_teardown = true;
        }
    }

  os_platform_note_boot_flags(part_flags | OS_BOOT_FLAG_FALLBACK_DTB);

  if (boot_desc->default_dtb == NULL || boot_desc->default_dtb_size == 0u)
    {
      record_boot_errorf("embedded default DTB missing");
      return os_plat_res(OS_CONFIG_CONFLICT);
    }

  return boot_from_blob(boot_desc->default_dtb,
                        boot_desc->default_dtb_size,
                        boot_desc,
                        NULL,
                        fallback_needs_teardown,
                        cold_mem_inited && !fallback_needs_teardown);
}

os_result os_platform_boot_partition(const uint8_t *partition_blob,
                                     uint32_t partition_bytes,
                                     const os_platform_boot_desc *boot_desc)
{
  return boot_partition_internal(partition_blob, partition_bytes,
                                 boot_desc, false);
}

os_result os_platform_boot_late(const uint8_t *partition_blob,
                                uint32_t partition_bytes,
                                const os_platform_boot_desc *boot_desc)
{
  os_platform_memory_init_fn mem_init_fn;
  os_platform_console_handoff_fn console_fn;
  os_platform_early_retire_fn retire_fn;
  os_platform_board_late_fn board_fn;
  bool cold_mem_inited = false;
  irqstate_t irq;
  os_result res;

  if (up_interrupt_context())
    {
      return os_plat_res(OS_INVALID_CONTEXT);
    }

  if (boot_desc == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  irq = spin_lock_irqsave(&g_boot_lock);
  if (g_boot_running)
    {
      spin_unlock_irqrestore(&g_boot_lock, irq);
      return os_plat_res(OS_BUSY);
    }
  g_boot_flags = OS_BOOT_FLAG_NONE;
  g_last_boot_error[0] = '\0';
  mem_init_fn = g_memory_init_fn;
  spin_unlock_irqrestore(&g_boot_lock, irq);

  /* Step 1: SoC memory / MPU cache-policy & bounce topology initialization
   * strictly BEFORE DTB boot and Stage 10..60 device probes!
   */
  if (mem_init_fn != NULL)
    {
      res = mem_init_fn(boot_desc);
      if (res.code != OS_OK)
        {
          record_boot_errorf("memory/MPU verification failed (code=%u domain=%u)",
                             (unsigned int)res.code, (unsigned int)res.domain);
          os_platform_release_console_boot_clock();
          return res;
        }
      cold_mem_inited = true;
    }

  /* Step 2: External Flash FDT check/fallback -> decode -> live memory_sync
   * -> multi-stage topological device probe (Stages 10..60).
   */
  res = boot_partition_internal(partition_blob, partition_bytes,
                                boot_desc, cold_mem_inited);
  if (res.code != OS_OK)
    {
      os_platform_release_console_boot_clock();
      return res;
    }

  /* Step 3: Late console handoff AFTER device probes (balancing any boot-held
   * +1 console clock reference for session-parked transports) and strictly
   * BEFORE retiring unclaimed Stage-0 early UART resources!
   */
  irq = spin_lock_irqsave(&g_boot_lock);
  console_fn = g_console_handoff_fn;
  spin_unlock_irqrestore(&g_boot_lock, irq);

  if (console_fn != NULL)
    {
      res = console_fn();
      if (res.code != OS_OK)
        {
          record_boot_errorf("console handoff failed (code=%u domain=%u)",
                             (unsigned int)res.code, (unsigned int)res.domain);
          os_platform_release_console_boot_clock();
          return res;
        }

      os_platform_release_console_boot_clock();
    }
  else
    {
      os_platform_release_console_boot_clock();
    }

  /* Step 4: Retire any unclaimed Stage-0 early-boot pin/clock resources now
   * that console handoff has completed cleanly.
   */
  irq = spin_lock_irqsave(&g_boot_lock);
  retire_fn = g_early_retire_fn;
  spin_unlock_irqrestore(&g_boot_lock, irq);

  if (retire_fn != NULL)
    {
      retire_fn();
    }

  /* Step 5: Emit [TYPED-BOOT] diagnostic banner over active console, then run
   * optional board late hook (no-op OS_RESULT_OK on standard boards).
   */
#ifdef __NuttX__
  if ((os_platform_get_boot_flags() & OS_BOOT_FLAG_FALLBACK_DTB) != 0u)
    {
      if ((os_platform_get_boot_flags() &
           OS_BOOT_FLAG_FINGERPRINT_MISMATCH) != 0u)
        {
          syslog(LOG_WARNING,
                 "[TYPED-BOOT] NOTICE: External DTB fingerprint mismatch; "
                 "booted using embedded default DTB (%s).\n",
                 os_platform_board_name());
        }
      else
        {
          syslog(LOG_WARNING,
                 "[TYPED-BOOT] NOTICE: External DTB partition empty or invalid; "
                 "booted using embedded default DTB (%s).\n",
                 os_platform_board_name());
        }
    }
  else
    {
      syslog(LOG_INFO,
             "[TYPED-BOOT] Booted external DTB (%s, %llu Hz).\n",
             os_platform_board_name(),
             (unsigned long long)os_platform_system_clock_hz());
    }
#endif

  if (boot_desc->families != NULL)
    {
      uint32_t i;

      for (i = 0u; i < boot_desc->family_count; i++)
        {
          if (boot_desc->families[i].post_boot != NULL)
            {
              boot_desc->families[i].post_boot();
            }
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
      return res;
    }

  return OS_RESULT_OK;
}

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

  if (dtb_start != 0u && dtb_end > dtb_start &&
      (dtb_end - dtb_start) <= UINT32_MAX)
    {
      part_blob  = __os_dtb_start;
      part_bytes = (uint32_t)(dtb_end - dtb_start);
    }

  res = os_platform_boot_late(part_blob, part_bytes,
                              &g_os_platform_boot_desc);
  if (res.code != OS_OK)
    {
      syslog(LOG_ERR,
             "[TYPED-BOOT] Fatal boot failure: code=%u domain=%u detail=%s\n",
             (unsigned int)res.code,
             (unsigned int)res.domain,
             os_platform_last_boot_error());
      PANIC();
    }
}
#endif
