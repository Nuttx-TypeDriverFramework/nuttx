#include "drivers/typed/core/internal.h"
#include "fs/inode/fs_typed_namespace.h"

#include <string.h>

static const uint8_t k_boot_levels[6] =
{
  OS_INIT_LEVEL_SOC_CORE,
  OS_INIT_LEVEL_SOC_INFRA,
  OS_INIT_LEVEL_BUS,
  OS_INIT_LEVEL_EXTERNAL,
  OS_INIT_LEVEL_FILESYSTEM,
  OS_INIT_LEVEL_SERVICE
};

static spinlock_t g_boot_lock = SP_UNLOCKED;
static const os_platform_boot_desc *g_current_boot;
static bool g_boot_running;

#if !defined(__ELF__)
static const os_init_entry *g_init_entries[OS_CFG_MAX_INIT_ENTRIES];
static uint32_t g_init_count;
static const os_driver_desc *g_drivers[OS_CFG_MAX_DRIVERS];
static uint32_t g_driver_count;
#endif

static bool valid_level(uint8_t level)
{
  uint32_t i;
  for (i = 0u; i < 6u; i++)
    {
      if (k_boot_levels[i] == level)
        {
          return true;
        }
    }

  return false;
}

static bool parse_prio(const char prio[3], uint8_t *out_val)
{
  if (prio[0] < '0' || prio[0] > '9' ||
      prio[1] < '0' || prio[1] > '9' ||
      prio[2] != '\0')
    {
      return false;
    }

  *out_val = (uint8_t)((prio[0] - '0') * 10 + (prio[1] - '0'));
  return true;
}

#if defined(__ELF__)

os_result os_init_register(const os_init_entry *entry)
{
  (void)entry;
  return os_plat_res(OS_UNSUPPORTED);
}

os_result os_driver_register(const os_driver_desc *driver)
{
  (void)driver;
  return os_plat_res(OS_UNSUPPORTED);
}

static os_result validate_elf_sections(void)
{
  if (__os_init_start != NULL && __os_init_end != NULL)
    {
      const os_init_entry *it;
      for (it = __os_init_start; it < __os_init_end; it++)
        {
          uint8_t pval = 0u;
          if (it->name == NULL || it->fn == NULL ||
              !valid_level(it->level) || !parse_prio(it->prio, &pval))
            {
              return os_plat_res(OS_INVALID_ARGUMENT);
            }
        }
    }

  if (__os_driver_reg_start != NULL && __os_driver_reg_end != NULL)
    {
      const os_driver_desc *a;
      for (a = __os_driver_reg_start; a < __os_driver_reg_end; a++)
        {
          const os_driver_desc *b;
          if (a->name == NULL || a->compatible == NULL ||
              a->compatible[0] == '\0' || a->probe == NULL)
            {
              return os_plat_res(OS_INVALID_ARGUMENT);
            }

          for (b = __os_driver_reg_start; b < a; b++)
            {
              if (strcmp(a->compatible, b->compatible) == 0)
                {
                  return os_plat_res(OS_CONFIG_CONFLICT);
                }
            }
        }
    }

  return OS_RESULT_OK;
}

static const os_driver_desc *find_registered_driver(const char *compatible)
{
  if (compatible != NULL &&
      __os_driver_reg_start != NULL && __os_driver_reg_end != NULL)
    {
      const os_driver_desc *drv;
      for (drv = __os_driver_reg_start; drv < __os_driver_reg_end; drv++)
        {
          if (strcmp(drv->compatible, compatible) == 0)
            {
              return drv;
            }
        }
    }

  return NULL;
}

static os_result run_init_stage(const os_platform_boot_desc *desc,
                                uint8_t level)
{
  if (__os_init_start != NULL && __os_init_end != NULL)
    {
      const os_init_entry *it;
      for (it = __os_init_start; it < __os_init_end; it++)
        {
          if (it->level == level)
            {
              os_result res = it->fn(desc);
              if (res.code != OS_OK)
                {
                  return res;
                }
            }
        }
    }

  return OS_RESULT_OK;
}

#else /* !defined(__ELF__) */

os_result os_init_register(const os_init_entry *entry)
{
  irqstate_t flags;
  uint8_t pval = 0u;
  uint32_t pos;
  uint32_t i;

  if (entry == NULL || entry->name == NULL || entry->fn == NULL ||
      !valid_level(entry->level) || !parse_prio(entry->prio, &pval))
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_boot_lock);
  for (i = 0u; i < g_init_count; i++)
    {
      if (g_init_entries[i] == entry)
        {
          spin_unlock_irqrestore(&g_boot_lock, flags);
          return OS_RESULT_OK;
        }
    }

  if (g_init_count >= OS_CFG_MAX_INIT_ENTRIES)
    {
      spin_unlock_irqrestore(&g_boot_lock, flags);
      return os_plat_res(OS_NO_MEMORY);
    }

  pos = g_init_count;
  for (i = 0u; i < g_init_count; i++)
    {
      uint8_t cur_p = 0u;
      (void)parse_prio(g_init_entries[i]->prio, &cur_p);
      if (entry->level < g_init_entries[i]->level ||
          (entry->level == g_init_entries[i]->level && pval < cur_p))
        {
          pos = i;
          break;
        }
    }

  for (i = g_init_count; i > pos; i--)
    {
      g_init_entries[i] = g_init_entries[i - 1u];
    }

  g_init_entries[pos] = entry;
  g_init_count++;
  spin_unlock_irqrestore(&g_boot_lock, flags);
  return OS_RESULT_OK;
}

os_result os_driver_register(const os_driver_desc *driver)
{
  irqstate_t flags;
  uint32_t i;

  if (driver == NULL || driver->name == NULL || driver->compatible == NULL ||
      driver->compatible[0] == '\0' || driver->probe == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_boot_lock);
  for (i = 0u; i < g_driver_count; i++)
    {
      if (g_drivers[i] == driver)
        {
          spin_unlock_irqrestore(&g_boot_lock, flags);
          return OS_RESULT_OK;
        }

      if (strcmp(g_drivers[i]->compatible, driver->compatible) == 0)
        {
          spin_unlock_irqrestore(&g_boot_lock, flags);
          return os_plat_res(OS_CONFIG_CONFLICT);
        }
    }

  if (g_driver_count >= OS_CFG_MAX_DRIVERS)
    {
      spin_unlock_irqrestore(&g_boot_lock, flags);
      return os_plat_res(OS_NO_MEMORY);
    }

  g_drivers[g_driver_count++] = driver;
  spin_unlock_irqrestore(&g_boot_lock, flags);
  return OS_RESULT_OK;
}

static os_result validate_elf_sections(void)
{
  return OS_RESULT_OK;
}

static const os_driver_desc *find_registered_driver(const char *compatible)
{
  irqstate_t flags;
  const os_driver_desc *found = NULL;
  uint32_t i;

  if (compatible == NULL)
    {
      return NULL;
    }

  flags = spin_lock_irqsave(&g_boot_lock);
  for (i = 0u; i < g_driver_count; i++)
    {
      if (strcmp(g_drivers[i]->compatible, compatible) == 0)
        {
          found = g_drivers[i];
          break;
        }
    }

  spin_unlock_irqrestore(&g_boot_lock, flags);
  return found;
}

static os_result run_init_stage(const os_platform_boot_desc *desc,
                                uint8_t level)
{
  irqstate_t flags = spin_lock_irqsave(&g_boot_lock);
  uint32_t total = g_init_count;
  uint32_t i;

  spin_unlock_irqrestore(&g_boot_lock, flags);
  for (i = 0u; i < total; i++)
    {
      const os_init_entry *entry = g_init_entries[i];
      if (entry != NULL && entry->level == level)
        {
          os_result res = entry->fn(desc);
          if (res.code != OS_OK)
            {
              return res;
            }
        }
    }

  return OS_RESULT_OK;
}

#endif /* defined(__ELF__) */

static uint8_t effective_device_stage(const os_device_boot_desc *dev)
{
  if (dev->init_level != 0u)
    {
      return dev->init_level;
    }

  return dev->parent_device_id == 0u ?
         OS_INIT_LEVEL_BUS : OS_INIT_LEVEL_EXTERNAL;
}

static void rollback_preprobe_resources(const os_device_boot_desc *dev,
                                        uint32_t count)
{
  while (count > 0u)
    {
      const os_device_resource *r = &dev->resources[--count];
      if (r->kind == OS_RESOURCE_PIN)
        {
          (void)os_typed_provider_pin_release(r->provider_device_id,
                                              r->config);
        }
      else if (r->kind == OS_RESOURCE_CLOCK)
        {
          (void)os_typed_provider_clock_disable(r->provider_device_id,
                                                r->config);
        }
    }
}

static void rollback_irq_resources(const os_device_boot_desc *dev,
                                   uint32_t count)
{
  while (count > 0u)
    {
      const os_device_resource *r = &dev->resources[--count];
      if (r->kind == OS_RESOURCE_IRQ)
        {
          (void)os_irq_disable(r->provider_device_id, r->config);
        }
    }
}

os_result os_typed_device_clock_enable(const os_device_boot_desc *dev)
{
  uint32_t i;

  if (dev == NULL || dev->resources == NULL)
    {
      return OS_RESULT_OK;
    }

  for (i = 0u; i < dev->resource_count; i++)
    {
      const os_device_resource *r = &dev->resources[i];
      if (r->kind == OS_RESOURCE_CLOCK)
        {
          os_result res = os_typed_provider_clock_enable(r->provider_device_id,
                                                         r->config);
          if (res.code != OS_OK)
            {
              while (i > 0u)
                {
                  const os_device_resource *prev = &dev->resources[--i];
                  if (prev->kind == OS_RESOURCE_CLOCK)
                    {
                      (void)os_typed_provider_clock_disable(
                          prev->provider_device_id, prev->config);
                    }
                }

              return res;
            }
        }
    }

  return OS_RESULT_OK;
}

void os_typed_device_clock_disable(const os_device_boot_desc *dev)
{
  uint32_t count;

  if (dev == NULL || dev->resources == NULL)
    {
      return;
    }

  count = dev->resource_count;
  while (count > 0u)
    {
      const os_device_resource *r = &dev->resources[--count];
      if (r->kind == OS_RESOURCE_CLOCK)
        {
          (void)os_typed_provider_clock_disable(r->provider_device_id,
                                                r->config);
        }
    }
}

os_result os_typed_device_irq_enable(const os_device_boot_desc *dev)
{
  uint32_t i;

  if (dev == NULL || dev->resources == NULL)
    {
      return OS_RESULT_OK;
    }

  for (i = 0u; i < dev->resource_count; i++)
    {
      const os_device_resource *r = &dev->resources[i];
      if (r->kind == OS_RESOURCE_IRQ)
        {
          os_result res = os_irq_enable(r->provider_device_id, r->config);
          if (res.code != OS_OK)
            {
              rollback_irq_resources(dev, i);
              return res;
            }
        }
    }

  return OS_RESULT_OK;
}

void os_typed_device_irq_disable(const os_device_boot_desc *dev)
{
  if (dev != NULL && dev->resources != NULL)
    {
      rollback_irq_resources(dev, dev->resource_count);
    }
}

static void probe_one_device(const os_platform_boot_desc *desc,
                             const os_device_boot_desc *dev)
{
  const os_driver_desc *drv;
  os_result res;
  uint32_t i;

  (void)desc;

  (void)os_typed_registry_set_state(dev->device_id,
                                    OS_DEVICE_STATE_INITIALIZING,
                                    os_plat_res(OS_PENDING));

  if (dev->compatible == NULL && dev->family_id == OS_FAMILY_NONE &&
      dev->resource_count == 0u)
    {
      (void)os_typed_registry_set_state(dev->device_id,
                                        OS_DEVICE_STATE_READY, OS_RESULT_OK);
      return;
    }

  drv = find_registered_driver(dev->compatible);
  if (drv == NULL)
    {
      (void)os_typed_registry_set_state(dev->device_id,
                                        OS_DEVICE_STATE_FAILED,
                                        os_plat_res(OS_NOT_FOUND));
      return;
    }

  /* Phase A: Enable CLOCK and PIN resources BEFORE driver->probe(dev) */
  for (i = 0u; i < dev->resource_count; i++)
    {
      const os_device_resource *r = &dev->resources[i];
      if (r->kind == OS_RESOURCE_CLOCK)
        {
          res = os_typed_provider_clock_enable(r->provider_device_id,
                                               r->config);
        }
      else if (r->kind == OS_RESOURCE_PIN)
        {
          res = os_typed_provider_pin_apply(r->provider_device_id, r->config);
        }
      else if (r->kind == OS_RESOURCE_IRQ)
        {
          continue;
        }
      else
        {
          res = os_plat_res(OS_INVALID_ARGUMENT);
        }

      if (res.code != OS_OK)
        {
          rollback_preprobe_resources(dev, i);
          (void)os_typed_registry_set_state(dev->device_id,
                                            OS_DEVICE_STATE_FAILED, res);
          return;
        }
    }

  /* Phase B: Invoke driver->probe(dev) while NVIC IRQ line is still masked */
  res = drv->probe(dev);
  if (res.code != OS_OK)
    {
      rollback_preprobe_resources(dev, dev->resource_count);
      (void)os_typed_registry_set_state(dev->device_id,
                                        OS_DEVICE_STATE_FAILED, res);
      return;
    }

  /* Phase C: Session-bound peripherals park Clock & keep NVIC IRQ masked until
   * opened, except the early-console device whose clock stays active across
   * Stage 30 -> Stage 60 handoff. Non-session kernel controllers enable IRQ
   * immediately after probe.
   */
  if (os_typed_has_family_binding(dev->device_id))
    {
      bool keep_console_clk = false;
#ifdef CONFIG_OS_CONSOLE
      keep_console_clk = desc->console_device_id != 0u &&
                         dev->device_id == desc->console_device_id;
#endif
      if (!keep_console_clk)
        {
          os_typed_device_clock_disable(dev);
        }
    }
  else
    {
      res = os_typed_device_irq_enable(dev);
      if (res.code != OS_OK)
        {
          rollback_preprobe_resources(dev, dev->resource_count);
          (void)os_typed_registry_set_state(dev->device_id,
                                            OS_DEVICE_STATE_FAILED, res);
          return;
        }
    }

  (void)os_typed_registry_set_state(dev->device_id,
                                    OS_DEVICE_STATE_READY, OS_RESULT_OK);
}

static void run_device_stage(const os_platform_boot_desc *desc, uint8_t stage)
{
  bool progressed;
  uint32_t i;

  do
    {
      progressed = false;
      for (i = 0u; i < desc->device_count; i++)
        {
          const os_device_boot_desc *dev = &desc->devices[i];
          uint16_t state = 0u;

          if (effective_device_stage(dev) != stage)
            {
              continue;
            }

          if (os_typed_registry_get_state(dev->device_id, &state, NULL).code !=
                  OS_OK ||
              state != OS_DEVICE_STATE_REGISTERED)
            {
              continue;
            }

          if (dev->parent_device_id != 0u)
            {
              uint16_t pstate = 0u;
              if (dev->parent_device_id == dev->device_id ||
                  os_typed_registry_get_state(dev->parent_device_id, &pstate,
                                              NULL).code != OS_OK)
                {
                  (void)os_typed_registry_set_state(
                      dev->device_id, OS_DEVICE_STATE_FAILED,
                      os_plat_res(OS_CONFIG_CONFLICT));
                  progressed = true;
                  continue;
                }

              if (pstate == OS_DEVICE_STATE_FAILED)
                {
                  (void)os_typed_registry_set_state(
                      dev->device_id, OS_DEVICE_STATE_FAILED,
                      os_plat_res(OS_DEPENDENCY_FAILED));
                  progressed = true;
                  continue;
                }

              if (pstate != OS_DEVICE_STATE_READY)
                {
                  continue;
                }
            }

          probe_one_device(desc, dev);
          progressed = true;
        }
    }
  while (progressed);

  for (i = 0u; i < desc->device_count; i++)
    {
      const os_device_boot_desc *dev = &desc->devices[i];
      uint16_t state = 0u;
      if (effective_device_stage(dev) == stage &&
          os_typed_registry_get_state(dev->device_id, &state, NULL).code ==
              OS_OK &&
          state == OS_DEVICE_STATE_REGISTERED)
        {
          (void)os_typed_registry_set_state(
              dev->device_id, OS_DEVICE_STATE_FAILED,
              os_plat_res(OS_DEPENDENCY_FAILED));
        }
    }
}

os_result os_platform_boot(const os_platform_boot_desc *desc,
                           os_deadline deadline)
{
  irqstate_t flags;
  os_result res;
  uint32_t s;
  uint32_t i;

  (void)deadline;
  if (desc == NULL ||
      (desc->device_count > 0u && desc->devices == NULL))
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return os_plat_res(OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_boot_lock);
  if (g_boot_running)
    {
      spin_unlock_irqrestore(&g_boot_lock, flags);
      return os_plat_res(OS_BUSY);
    }

  g_boot_running = true;
  g_current_boot = desc;
  spin_unlock_irqrestore(&g_boot_lock, flags);

  res = validate_elf_sections();
  if (res.code != OS_OK)
    {
      goto out;
    }

  /* Reset core kernel registries cleanly before executing staged boot */
  os_typed_namespace_reset();
  os_typed_requests_reset();
  os_typed_sessions_reset();
  os_typed_providers_reset();
  os_typed_registry_reset();

  /* Validate and pre-register all declared devices & reserve /dev paths */
  for (i = 0u; i < desc->device_count; i++)
    {
      const os_device_boot_desc *dev = &desc->devices[i];
      if (dev->init_level != 0u && !valid_level(dev->init_level))
        {
          res = os_plat_res(OS_CONFIG_CONFLICT);
          goto out;
        }

      if (dev->path != NULL && os_typed_namespace_vfs_conflicts(dev->path))
        {
          res = os_plat_res(OS_ALREADY_EXISTS);
          goto out;
        }

      res = os_typed_registry_add(dev);
      if (res.code != OS_OK)
        {
          goto out;
        }
    }

  /* Execute the 6 canonical boot stages in strict ascending order */
  for (s = 0u; s < 6u; s++)
    {
      uint8_t level = k_boot_levels[s];
      res = run_init_stage(desc, level);
      if (res.code != OS_OK)
        {
          goto out;
        }

      run_device_stage(desc, level);
    }

#ifdef CONFIG_OS_CONSOLE
  /* If Stage 60 console service did not claim console_device_id, park clock */
  if (desc->console_device_id != 0u &&
      !os_typed_has_active_session(desc->console_device_id))
    {
      uint16_t cstate = 0u;
      const os_device_boot_desc *cdev =
          os_typed_registry_find_by_id(desc->console_device_id);
      if (cdev != NULL &&
          os_typed_registry_get_state(cdev->device_id, &cstate, NULL).code ==
              OS_OK &&
          cstate == OS_DEVICE_STATE_READY &&
          os_typed_has_family_binding(cdev->device_id))
        {
          os_typed_device_clock_disable(cdev);
        }
    }
#endif

  res = OS_RESULT_OK;

out:
  flags = spin_lock_irqsave(&g_boot_lock);
  g_boot_running = false;
  spin_unlock_irqrestore(&g_boot_lock, flags);
  return res;
}

const os_platform_boot_desc *os_platform_boot_current(void)
{
  return g_current_boot;
}

const os_device_boot_desc *os_platform_find_device(os_device_id device_id)
{
  return os_typed_registry_find_by_id(device_id);
}
