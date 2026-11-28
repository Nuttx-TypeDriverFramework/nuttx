#include <nuttx/config.h>

#include "drivers/typed/core/internal.h"
#include "drivers/typed/platform/dtb_decode.h"

#include <nuttx/typed/platform.h>
#include <stdio.h>
#include <string.h>

#ifdef __NuttX__
#  include <syslog.h>
#  if defined(CONFIG_FS_PROCFS) && !defined(CONFIG_DISABLE_MOUNTPOINT)
#    include <errno.h>
#    include <nuttx/fs/fs.h>
#  endif
#endif

#define OS_BOOT_MAX_DMA_SLOTS 64u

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
    defined(CONFIG_OS_UART) && defined(CONFIG_DEV_CONSOLE)
static bool g_hold_console_boot_clock = true;
#else
static bool g_hold_console_boot_clock = false;
#endif
static const os_device_desc *g_console_boot_clock_dev;
static os_platform_memory_sync_fn g_memory_sync_fn;
static os_platform_boot_desc g_active_boot_copy;
static const os_platform_boot_desc *g_active_boot_desc;
static os_dtb_decoded_meta g_active_meta;
static char g_last_boot_error[160];
static dev_dma_binding g_dma_bindings[OS_BOOT_MAX_DMA_SLOTS];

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

void os_platform_set_memory_sync_hook(os_platform_memory_sync_fn fn)
{
  irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
  g_memory_sync_fn = fn;
  spin_unlock_irqrestore(&g_boot_lock, irq);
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

static void record_boot_error(const char *msg)
{
  if (msg != NULL && msg[0] != '\0')
    {
      snprintf(g_last_boot_error, sizeof(g_last_boot_error), "%s", msg);
#ifdef __NuttX__
      syslog(LOG_ERR, "typed boot error: %s\n", g_last_boot_error);
#endif
    }
}

static bool is_session_parked_family(os_family_kind family)
{
  return family == OS_FAMILY_UART ||
         family == OS_FAMILY_SPI ||
         family == OS_FAMILY_I2C;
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
  return g_active_meta.system_clock_hz;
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

const os_device_desc *os_platform_chosen_console(void)
{
  return g_active_meta.chosen_console;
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

os_result os_device_irq_attach(const os_device_desc *dev,
                               uint32_t index,
                               os_irq_listener *listener)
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
              const os_irq_provider *ip =
                OS_CONTAINER_OF(r->provider, const os_irq_provider, base);
              if (ip->attach == NULL)
                {
                  return os_plat_res(OS_UNSUPPORTED);
                }
              return ip->attach(ip, r->config, listener);
            }
          seen++;
        }
    }

  return os_plat_res(OS_NOT_FOUND);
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
          uint32_t s;

          irq = spin_lock_irqsave(&g_boot_lock);
          for (s = 0u; s < OS_BOOT_MAX_DMA_SLOTS; s++)
            {
              if (g_dma_bindings[s].active &&
                  g_dma_bindings[s].dev == dev &&
                  g_dma_bindings[s].dma_index == dma_idx)
                {
                  g_dma_bindings[s].refcount++;
                  free_slot = UINT32_MAX - 1u;
                  break;
                }
              if (!g_dma_bindings[s].active && free_slot == UINT32_MAX)
                {
                  free_slot = s;
                }
            }
          spin_unlock_irqrestore(&g_boot_lock, irq);

          if (free_slot == UINT32_MAX - 1u)
            {
              dma_idx++;
              continue;
            }
          if (free_slot == UINT32_MAX)
            {
              os_device_dma_release(dev);
              return os_plat_res(OS_NO_MEMORY);
            }

          if (dp->reserve != NULL)
            {
              os_result res = dp->reserve(dp, r->config, &tok);
              if (res.code != OS_OK)
                {
                  os_device_dma_release(dev);
                  return res;
                }
            }
          else
            {
              tok.provider = r->provider;
              tok.slot = dma_idx;
            }

          irq = spin_lock_irqsave(&g_boot_lock);
          g_dma_bindings[free_slot].dev = dev;
          g_dma_bindings[free_slot].dma_index = dma_idx;
          g_dma_bindings[free_slot].refcount = 1u;
          g_dma_bindings[free_slot].token = tok;
          g_dma_bindings[free_slot].active = true;
          spin_unlock_irqrestore(&g_boot_lock, irq);

          dma_idx++;
        }
    }

  return OS_RESULT_OK;
}

void os_device_dma_release(const os_device_desc *dev)
{
  uint32_t s;

  if (dev == NULL)
    {
      return;
    }

  s = OS_BOOT_MAX_DMA_SLOTS;
  while (s > 0u)
    {
      os_dma_token tok = { NULL, 0u };
      bool do_rel = false;
      irqstate_t irq;

      s--;
      irq = spin_lock_irqsave(&g_boot_lock);
      if (g_dma_bindings[s].active && g_dma_bindings[s].dev == dev)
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
  for (s = 0u; s < OS_BOOT_MAX_DMA_SLOTS; s++)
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
  spin_unlock_irqrestore(&g_boot_lock, irq);
  return os_plat_res(OS_NOT_FOUND);
}

static void probe_one_device(os_device_desc *dev)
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
  if (is_session_parked_family(dev->family))
    {
      bool keep_console_clock = false;
      irqstate_t irq = spin_lock_irqsave(&g_boot_lock);
      if (g_hold_console_boot_clock &&
          dev->family == OS_FAMILY_UART &&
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

          probe_one_device(dev);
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

os_result os_platform_boot(const uint8_t *blob,
                           uint32_t blob_bytes,
                           const os_platform_boot_desc *boot_desc)
{
  irqstate_t irq;
  os_result res;
  os_dtb_decoded_meta meta;
  char err_msg[160];
  uint32_t s;
  uint32_t i;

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
  memset(g_dma_bindings, 0, sizeof(g_dma_bindings));
  spin_unlock_irqrestore(&g_boot_lock, irq);

  os_platform_release_console_boot_clock();

  err_msg[0] = '\0';
  res = os_dtb_decode_into_pools(blob, blob_bytes, boot_desc,
                                 &meta, err_msg, sizeof(err_msg));
  if (res.code != OS_OK)
    {
      record_boot_error(err_msg);
      goto out;
    }

  g_active_boot_copy = *boot_desc;
  g_active_boot_copy.memory_windows = meta.memory_windows;
  g_active_boot_copy.memory_window_count = meta.memory_window_count;
  g_has_active_boot = true;
  g_active_boot_desc = &g_active_boot_copy;
  g_active_meta = meta;

  if (g_memory_sync_fn != NULL)
    {
      res = g_memory_sync_fn(g_active_boot_copy.memory_windows,
                             g_active_boot_copy.memory_window_count);
      if (res.code != OS_OK)
        {
          snprintf(err_msg, sizeof(err_msg),
                   "platform memory window sync failed (code=%u)",
                   (unsigned int)res.code);
          record_boot_error(err_msg);
          goto out;
        }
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
              snprintf(err_msg, sizeof(err_msg),
                       "procfs auto-mount at '%s' failed (%d)",
                       mountpoint, mret);
              record_boot_error(err_msg);
              res = os_plat_res(OS_IO_ERROR);
              goto out;
            }
        }
#endif
    }

  /* Park boot-time DMA reservations for session-bound peripherals now that
   * cross-device DMA conflict verification across all 6 stages is complete.
   */
  for (i = 0u; i < meta.device_count; i++)
    {
      const os_device_desc *dev = &boot_desc->devices[i];
      if (dev->state == OS_DEVICE_STATE_READY &&
          is_session_parked_family(dev->family))
        {
          os_device_dma_release(dev);
        }
    }

  /* Verify all required aliases and chosen.console probed successfully */
  for (i = 0u; i < boot_desc->alias_count; i++)
    {
      const os_alias_entry *ae = &boot_desc->aliases[i];
      if (!ae->optional &&
          (ae->target == NULL || ae->target->state != OS_DEVICE_STATE_READY))
        {
          snprintf(err_msg, sizeof(err_msg),
                   "required alias '%s' target device failed to probe",
                   ae->alias != NULL ? ae->alias : "<null>");
          record_boot_error(err_msg);
          res = os_plat_res(OS_DEPENDENCY_FAILED);
          goto out;
        }
    }

  if (meta.chosen_console != NULL &&
      meta.chosen_console->state != OS_DEVICE_STATE_READY)
    {
      snprintf(err_msg, sizeof(err_msg),
               "chosen.console '%s' failed to probe",
               meta.chosen_console->name != NULL ? meta.chosen_console->name : "<null>");
      record_boot_error(err_msg);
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
