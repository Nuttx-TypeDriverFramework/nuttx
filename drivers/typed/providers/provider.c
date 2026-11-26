#include "drivers/typed/core/internal.h"

#include <string.h>

enum provider_kind_internal
{
  PROV_KIND_CLOCK = 1u,
  PROV_KIND_PIN   = 2u,
  PROV_KIND_IRQ   = 3u
};

struct os_provider_slot
{
  os_device_id device_id;
  uint16_t kind;
  bool in_use;
  void *context;
  union
    {
      const os_clock_provider_ops *clock;
      const os_pin_provider_ops *pin;
      const os_irq_provider_ops *irq;
    } ops;
};

static spinlock_t g_prov_lock = SP_UNLOCKED;
static struct os_provider_slot g_providers[OS_CFG_MAX_PROVIDERS];

void os_typed_providers_reset(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_prov_lock);
  memset(g_providers, 0, sizeof(g_providers));
  spin_unlock_irqrestore(&g_prov_lock, flags);
}

static struct os_provider_slot *find_provider(os_device_id device_id,
                                              uint16_t kind)
{
  irqstate_t flags;
  struct os_provider_slot *found = NULL;
  uint32_t i;

  if (device_id == 0u)
    {
      return NULL;
    }

  flags = spin_lock_irqsave(&g_prov_lock);
  for (i = 0u; i < OS_CFG_MAX_PROVIDERS; i++)
    {
      if (g_providers[i].in_use && g_providers[i].device_id == device_id &&
          g_providers[i].kind == kind)
        {
          found = &g_providers[i];
          break;
        }
    }

  spin_unlock_irqrestore(&g_prov_lock, flags);
  return found;
}

static os_result register_slot(os_device_id device_id, uint16_t kind,
                               const void *ops_ptr, void *context)
{
  irqstate_t flags;
  uint32_t free_idx = UINT32_MAX;
  uint32_t i;

  if (device_id == 0u || ops_ptr == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_prov_lock);
  for (i = 0u; i < OS_CFG_MAX_PROVIDERS; i++)
    {
      if (g_providers[i].in_use)
        {
          if (g_providers[i].device_id == device_id &&
              g_providers[i].kind == kind)
            {
              spin_unlock_irqrestore(&g_prov_lock, flags);
              return os_plat_res(OS_ALREADY_EXISTS);
            }
        }
      else if (free_idx == UINT32_MAX)
        {
          free_idx = i;
        }
    }

  if (free_idx == UINT32_MAX)
    {
      spin_unlock_irqrestore(&g_prov_lock, flags);
      return os_plat_res(OS_NO_MEMORY);
    }

  g_providers[free_idx].device_id = device_id;
  g_providers[free_idx].kind = kind;
  g_providers[free_idx].context = context;
  g_providers[free_idx].ops.clock = ops_ptr;
  g_providers[free_idx].in_use = true;
  spin_unlock_irqrestore(&g_prov_lock, flags);
  return OS_RESULT_OK;
}

/* 1. Clock Provider */

os_result os_clock_provider_register(os_device_id provider_device_id,
                                     const os_clock_provider_ops *ops,
                                     void *context)
{
  if (ops == NULL || ops->enable == NULL || ops->disable == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  return register_slot(provider_device_id, PROV_KIND_CLOCK, ops, context);
}

os_result os_typed_provider_clock_enable(os_device_id provider_id,
                                         const void *config)
{
  struct os_provider_slot *p = find_provider(provider_id, PROV_KIND_CLOCK);
  if (p == NULL)
    {
      return os_plat_res(OS_NOT_FOUND);
    }

  return p->ops.clock->enable(p->context, config);
}

os_result os_typed_provider_clock_disable(os_device_id provider_id,
                                          const void *config)
{
  struct os_provider_slot *p = find_provider(provider_id, PROV_KIND_CLOCK);
  if (p == NULL)
    {
      return os_plat_res(OS_NOT_FOUND);
    }

  return p->ops.clock->disable(p->context, config);
}

os_result os_clock_get_rate_hz(os_device_id provider_device_id,
                               const void *config, uint32_t *out_hz)
{
  struct os_provider_slot *p;
  if (out_hz == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  *out_hz = 0u;
  p = find_provider(provider_device_id, PROV_KIND_CLOCK);
  if (p == NULL)
    {
      return os_plat_res(OS_NOT_FOUND);
    }

  if (p->ops.clock->get_rate_hz == NULL)
    {
      return os_plat_res(OS_UNSUPPORTED);
    }

  return p->ops.clock->get_rate_hz(p->context, config, out_hz);
}

/* 2. Pin Provider */

os_result os_pin_provider_register(os_device_id provider_device_id,
                                   const os_pin_provider_ops *ops,
                                   void *context)
{
  if (ops == NULL || ops->apply == NULL || ops->release == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  return register_slot(provider_device_id, PROV_KIND_PIN, ops, context);
}

os_result os_typed_provider_pin_apply(os_device_id provider_id,
                                      const void *config)
{
  struct os_provider_slot *p = find_provider(provider_id, PROV_KIND_PIN);
  if (p == NULL)
    {
      return os_plat_res(OS_NOT_FOUND);
    }

  return p->ops.pin->apply(p->context, config);
}

os_result os_typed_provider_pin_release(os_device_id provider_id,
                                        const void *config)
{
  struct os_provider_slot *p = find_provider(provider_id, PROV_KIND_PIN);
  if (p == NULL)
    {
      return os_plat_res(OS_NOT_FOUND);
    }

  return p->ops.pin->release(p->context, config);
}

/* 3. IRQ Provider */

os_result os_irq_provider_register(os_device_id provider_device_id,
                                   const os_irq_provider_ops *ops,
                                   void *context)
{
  if (ops == NULL || ops->enable == NULL || ops->disable == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  return register_slot(provider_device_id, PROV_KIND_IRQ, ops, context);
}

os_result os_irq_attach(os_device_id provider_device_id, const void *config,
                        os_irq_handler handler, void *arg)
{
  struct os_provider_slot *p;
  if (handler == NULL)
    {
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  p = find_provider(provider_device_id, PROV_KIND_IRQ);
  if (p == NULL)
    {
      return os_plat_res(OS_NOT_FOUND);
    }

  if (p->ops.irq->attach == NULL)
    {
      return os_plat_res(OS_UNSUPPORTED);
    }

  return p->ops.irq->attach(p->context, config, handler, arg);
}

os_result os_irq_enable(os_device_id provider_device_id, const void *config)
{
  struct os_provider_slot *p = find_provider(provider_device_id, PROV_KIND_IRQ);
  if (p == NULL)
    {
      return os_plat_res(OS_NOT_FOUND);
    }

  return p->ops.irq->enable(p->context, config);
}

os_result os_irq_disable(os_device_id provider_device_id, const void *config)
{
  struct os_provider_slot *p = find_provider(provider_device_id, PROV_KIND_IRQ);
  if (p == NULL)
    {
      return os_plat_res(OS_NOT_FOUND);
    }

  return p->ops.irq->disable(p->context, config);
}
