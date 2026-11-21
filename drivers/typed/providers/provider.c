/* Typed provider registry and the resource graph's hardware observation edge. */
#include "provider_internal.h"
#include "provider_layout.h"
#include "../config/internal.h"
#include "../core/internal.h"
#include "../core/publication_internal.h"
#include "../core/registry_epoch.h"
#include "../platform/resource_internal.h"
#include "../platform/arch_critical_internal.h"
#include "../platform/memory_internal.h"
#include "../platform/root_validators.h"

#include <generated/typed/product_profile.h>
#include <generated/typed/typed_source_projection.h>
#include <nuttx/typed/backend/dma-route.h>
#include <nuttx/mutex.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <assert.h>

#define NONZERO(n) ((n) == 0 ? 1 : (n))

static struct os_provider g_providers[NONZERO(OS_CFG_RESOURCES_NODES)];
static struct clock_output_owner
  g_clock_outputs[NONZERO(OS_CFG_RESOURCES_NODES)];
static struct os_typed_clock_boot_plan
  g_clock_boot_plans[NONZERO(OS_CFG_PLATFORM_PREPARED_PLANS)];
static os_clock_prepared_plan *
  g_clock_boot_plan_list[NONZERO(OS_CFG_PLATFORM_PREPARED_PLANS)];
static mutex_t g_provider_lock = NXMUTEX_INITIALIZER;

static void clock_boot_lock_nofail(void)
{
  int locked;
  do
    {
      locked = nxmutex_lock(&g_provider_lock);
    }
  while (locked == -EINTR);

  if (locked < 0)
    {
      PANIC();
    }
}

static os_result provider_result(uint32_t code)
{
  os_result result = { code, OS_DOMAIN_PLATFORM, 0, 0 };
  return result;
}

static void release_validation_snapshot(const os_platform_snapshot *snapshot)
{
  if (os_platform_snapshot_release(
          (os_platform_snapshot *)snapshot).code != OS_OK)
    {
      /* The Host snapshot owner retries EINTR for a valid pin.  A remaining
       * failure is an internal ownership invariant, not a releasable slot. */
      PANIC();
    }
}

static void release_observation_frame(os_typed_publication_frame *frame)
{
  if (os_typed_publication_release(frame).code != OS_OK)
    {
      PANIC();
    }
}

static bool provider_abi(const os_abi_header *abi, size_t size)
{
  return abi != NULL && abi->abi_size == size && abi->abi_major == 1 &&
         abi->abi_minor == 0;
}

static bool provider_lifecycle_valid(const os_provider_lifecycle_ops *ops)
{
  return provider_abi(&ops->abi, sizeof(*ops)) &&
         ops->initialize != NULL && ops->enable != NULL &&
         ops->disable != NULL && ops->shutdown != NULL;
}

os_result os_clock_validate_plan_default(const os_clock_switch_plan *d,
                                         uint32_t bytes)
{
  if (d == NULL || bytes < sizeof(*d) ||
      !provider_abi(&d->abi, sizeof(*d)) || d->resource_id == 0 ||
      d->reserved != 0 || d->enabled > 1 || d->ready_timeout_ns == 0 ||
      d->output_count == 0 ||
      (d->apply_flags & ~OS_CLOCK_RUNTIME_REQUESTED) != 0)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  return provider_result(OS_OK);
}

os_result os_clock_validate_output_default(const os_clock_output_desc *d,
                                           uint32_t bytes)
{
  if (d == NULL || bytes < sizeof(*d) ||
      !provider_abi(&d->abi, sizeof(*d)) || d->output_id == 0 ||
      d->clock_id == 0 || d->desired_hz == 0 ||
      d->tolerance_ppm > 1000000 || d->enabled > 1)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  return provider_result(OS_OK);
}

os_result os_irq_validate_descriptor(const os_irq_descriptor *d,
                                     uint32_t bytes)
{
  if (d == NULL || bytes < sizeof(*d) ||
      !provider_abi(&d->abi, sizeof(*d)) || d->resource_id == 0 ||
      d->interrupt_id == 0 || d->trigger < OS_IRQ_EDGE_RISING ||
      d->trigger > OS_IRQ_LEVEL_LOW || d->shared > 1)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  return provider_result(OS_OK);
}

os_result os_pin_validate_state_options(const os_pin_state_descriptor *d,
                                        uint32_t bytes)
{
  uint32_t i;
  if (d == NULL || bytes < sizeof(*d) ||
      !provider_abi(&d->abi, sizeof(*d)) || d->resource_id == 0 ||
      (d->state != OS_PIN_STATE_ACTIVE && d->state != OS_PIN_STATE_SLEEP) ||
      d->pins == NULL || d->pin_count == 0 ||
      d->pin_count > UINT32_MAX / sizeof(*d->pins) ||
      d->shared_identical > 1)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  for (i = 0; i < d->pin_count; i++)
    {
      const os_pin_setting *pin = &d->pins[i];
      if (pin->pin_id == 0 || pin->function_id == 0 ||
          pin->pull > OS_PIN_PULL_DOWN ||
          (pin->drive != OS_PIN_DRIVE_PUSH_PULL &&
           pin->drive != OS_PIN_DRIVE_OPEN_DRAIN) ||
          pin->output_initial > 1 || pin->flags != 0 || pin->reserved != 0)
        {
          return provider_result(OS_INVALID_ARGUMENT);
        }
    }

  return provider_result(OS_OK);
}

os_result os_pin_validate_pair_options(const os_typed_pin_pair_view *pair,
                                        uint32_t bytes)
{
  static const os_pin_state_descriptor empty;
  os_result result;
  if (pair == NULL || bytes < sizeof(*pair) || pair->has_sleep > 1)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  result = os_pin_validate_state_options(&pair->active,
                                          sizeof(pair->active));
  if (result.code != OS_OK || pair->active.state != OS_PIN_STATE_ACTIVE)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  if (pair->has_sleep == 0)
    {
      return memcmp(&pair->sleep, &empty, sizeof(empty)) == 0 ?
             provider_result(OS_OK) : provider_result(OS_INVALID_ARGUMENT);
    }

  result = os_pin_validate_state_options(&pair->sleep,
                                          sizeof(pair->sleep));
  return result.code == OS_OK &&
         pair->sleep.state == OS_PIN_STATE_SLEEP &&
         pair->sleep.resource_id == pair->active.resource_id ?
         provider_result(OS_OK) : provider_result(OS_INVALID_ARGUMENT);
}

os_result os_power_validate_descriptor(const os_power_domain_descriptor *d,
                                       uint32_t bytes)
{
  if (d == NULL || bytes < sizeof(*d) ||
      !provider_abi(&d->abi, sizeof(*d)) || d->resource_id == 0 ||
      d->initial_state < OS_POWER_OFF || d->initial_state > OS_POWER_ON ||
      d->retention_required > 1 || d->reserved != 0 ||
      d->ready_timeout_ns == 0)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  return provider_result(OS_OK);
}

os_result os_regulator_validate_descriptor(const os_regulator_descriptor *d,
                                           uint32_t bytes)
{
  if (d == NULL || bytes < sizeof(*d) ||
      !provider_abi(&d->abi, sizeof(*d)) || d->resource_id == 0 ||
      d->minimum_uv == 0 || d->minimum_uv > d->initial_uv ||
      d->initial_uv > d->maximum_uv || d->initially_enabled > 1 ||
      d->ready_timeout_ns == 0)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  return provider_result(OS_OK);
}

os_result os_reset_validate_descriptor(const os_reset_descriptor *d,
                                       uint32_t bytes)
{
  if (d == NULL || bytes < sizeof(*d) ||
      !provider_abi(&d->abi, sizeof(*d)) || d->resource_id == 0 ||
      d->reserved != 0 ||
      (d->flags & ~(OS_RESET_SHARED | OS_RESET_PULSE_SUPPORTED)) != 0)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  return provider_result(OS_OK);
}

static bool same_key(os_resource_key a, os_resource_key b)
{
  return a.kind == b.kind && a.id == b.id;
}

static os_result provider_reserve(uint32_t kind, os_resource_id id,
                                  const void *ops, void *context,
                                  os_provider **out)
{
  uint32_t i;
  os_provider *free_slot = NULL;

  *out = NULL;
  if (id == 0 || ops == NULL)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  if (nxmutex_lock(&g_provider_lock) < 0)
    {
      return provider_result(OS_BUSY);
    }

  for (i = 0; i < OS_CFG_RESOURCES_NODES; i++)
    {
      if ((g_providers[i].occupied || g_providers[i].registering) &&
          g_providers[i].key.kind == kind &&
          g_providers[i].key.id == id)
        {
          nxmutex_unlock(&g_provider_lock);
          return provider_result(OS_CONFIG_CONFLICT);
        }

      if (!g_providers[i].occupied && !g_providers[i].registering &&
          free_slot == NULL)
        {
          free_slot = &g_providers[i];
        }
    }

  if (free_slot == NULL)
    {
      nxmutex_unlock(&g_provider_lock);
      return provider_result(OS_NO_MEMORY);
    }

  memset(free_slot, 0, sizeof(*free_slot));
  free_slot->key.kind = kind;
  free_slot->key.id = id;
  free_slot->ops = ops;
  free_slot->backend_context = context;
  free_slot->registering = true;
  *out = free_slot;
  nxmutex_unlock(&g_provider_lock);
  return provider_result(OS_OK);
}

static void provider_registered(os_provider *provider)
{
  int lock_result;
  do
    {
      lock_result = nxmutex_lock(&g_provider_lock);
    }
  while (lock_result == -EINTR);

  if (lock_result < 0)
    {
      PANIC();
    }

  provider->occupied = true;
  provider->registering = false;
  nxmutex_unlock(&g_provider_lock);
}

os_result os_dma_route_provider_register(os_resource_id channel_group,
    const os_dma_route_backend_ops *ops, void *context)
{
  os_provider *provider;
  os_result result;
  if (ops == NULL || !provider_abi(&ops->abi, sizeof(*ops)) ||
      ops->reserve == NULL || ops->observe_idle == NULL ||
      ops->release == NULL)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }
  result = provider_reserve(OS_TYPED_DMA_ROUTE, channel_group,
                            ops, context, &provider);
  if (result.code == OS_OK)
    {
      provider_registered(provider);
    }
  return result;
}

void *os_provider_backend_context(os_provider *provider)
{
  uint32_t i;

  if (nxmutex_lock(&g_provider_lock) < 0)
    {
      return NULL;
    }

  for (i = 0; i < OS_CFG_RESOURCES_NODES; i++)
    {
      if (provider == &g_providers[i] && provider->occupied)
        {
          void *context = provider->backend_context;
          nxmutex_unlock(&g_provider_lock);
          return context;
        }
    }

  nxmutex_unlock(&g_provider_lock);
  return NULL;
}

os_result os_clock_provider_register(const os_clock_switch_plan *descriptor,
                                     const os_clock_output_desc *outputs,
                                     uint32_t output_count,
                                     const os_clock_provider_ops *ops,
                                     void *backend_context, os_provider **out)
{
  uint32_t i;
  os_result result;
  const os_platform_snapshot *snapshot;

  if (out == NULL)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (descriptor == NULL || outputs == NULL || ops == NULL ||
      os_clock_validate_plan_default(descriptor, sizeof(*descriptor)).code !=
        OS_OK ||
      !provider_abi(&ops->abi, sizeof(*ops)) ||
      descriptor->output_count != output_count ||
      ops->get_capabilities == NULL || ops->observe == NULL)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  if ((ops->prepare == NULL) != (ops->apply == NULL) ||
      (ops->prepare == NULL) != (ops->release_plan == NULL))
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  if (output_count > UINT32_MAX / sizeof(*outputs))
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_snapshot_pin_span(outputs,
                                     output_count * sizeof(*outputs),
                                     &snapshot);
  if (result.code != OS_OK)
    {
      return result;
    }

  for (i = 0; i < output_count; i++)
    {
      uint32_t j;
      if (os_clock_validate_output_default(&outputs[i],
                                           sizeof(outputs[i])).code != OS_OK ||
          outputs[i].clock_id != descriptor->resource_id ||
          (!descriptor->enabled && outputs[i].enabled))
        {
          result = provider_result(OS_INVALID_ARGUMENT);
          goto clock_invalid;
        }

      for (j = 0; j < i; j++)
        {
          if (outputs[j].output_id == outputs[i].output_id)
            {
              result = provider_result(OS_CONFIG_CONFLICT);
              goto clock_invalid;
            }
        }
    }

  result = provider_reserve(OS_TYPED_CLOCK, descriptor->resource_id, ops,
                            backend_context, out);
  if (result.code == OS_OK)
    {
      uint32_t assigned = 0;
      uint32_t slot;
      int lock_result;
      do
        {
          lock_result = nxmutex_lock(&g_provider_lock);
        }
      while (lock_result == -EINTR);

      if (lock_result < 0)
        {
          PANIC();
        }

      for (slot = 0; slot < OS_CFG_RESOURCES_NODES &&
                     assigned < output_count; slot++)
        {
          if (g_clock_outputs[slot].provider == NULL)
            {
              g_clock_outputs[slot].id = outputs[assigned].output_id;
              g_clock_outputs[slot].provider = *out;
              assigned++;
            }
        }

      if (assigned != output_count)
        {
          for (slot = 0; slot < OS_CFG_RESOURCES_NODES; slot++)
            {
              if (g_clock_outputs[slot].provider == *out)
                {
                  memset(&g_clock_outputs[slot], 0,
                         sizeof(g_clock_outputs[slot]));
                }
            }

          memset(*out, 0, sizeof(**out));
          *out = NULL;
          result = provider_result(OS_NO_MEMORY);
          nxmutex_unlock(&g_provider_lock);
          goto clock_done;
        }

      nxmutex_unlock(&g_provider_lock);
      (*out)->descriptor.clock = *descriptor;
      (*out)->output_count = output_count;
      provider_registered(*out);
    }

clock_done:
  release_validation_snapshot(snapshot);
  return result;

clock_invalid:
  release_validation_snapshot(snapshot);
  return result;
}

os_result os_reset_provider_register(const os_reset_descriptor *descriptor,
                                     const os_reset_provider_ops *ops,
                                     void *backend_context, os_provider **out)
{
  os_result result;
  if (out == NULL)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (descriptor == NULL || ops == NULL ||
      os_reset_validate_descriptor(descriptor, sizeof(*descriptor)).code !=
        OS_OK ||
      !provider_lifecycle_valid(&ops->lifecycle) ||
      ops->get_capabilities == NULL || ops->set_asserted == NULL ||
      ops->observe == NULL ||
      ((descriptor->flags & OS_RESET_PULSE_SUPPORTED) && ops->pulse == NULL))
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  result = provider_reserve(OS_TYPED_RESET, descriptor->resource_id, ops,
                            backend_context, out);
  if (result.code == OS_OK)
    {
      (*out)->descriptor.reset = *descriptor;
      provider_registered(*out);
    }

  return result;
}

static bool provider_pin_valid(const os_pin_state_descriptor *descriptor,
                               uint32_t expected_state)
{
  return descriptor != NULL &&
         provider_abi(&descriptor->abi, sizeof(*descriptor)) &&
         descriptor->resource_id != 0 &&
         descriptor->state == expected_state && descriptor->pins != NULL &&
         descriptor->pin_count != 0 && descriptor->shared_identical <= 1;
}

os_result os_pin_provider_register(const os_pin_state_descriptor *active,
                                   const os_pin_state_descriptor *sleep,
                                   const os_pin_provider_ops *ops,
                                   void *backend_context, os_provider **out)
{
  os_result result;
  const os_platform_snapshot *snapshot;
  const os_platform_snapshot *sleep_snapshot = NULL;
  if (out == NULL)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (!provider_pin_valid(active, OS_PIN_STATE_ACTIVE) ||
      (sleep != NULL &&
       (!provider_pin_valid(sleep, OS_PIN_STATE_SLEEP) ||
        sleep->resource_id != active->resource_id)) ||
      ops == NULL || !provider_lifecycle_valid(&ops->lifecycle) ||
      ops->get_capabilities == NULL || ops->preflight == NULL ||
      ops->apply == NULL || ops->observe == NULL)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  if (active->pin_count > UINT32_MAX / sizeof(*active->pins) ||
      (sleep != NULL && sleep->pin_count > UINT32_MAX / sizeof(*sleep->pins)))
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_snapshot_pin_span(active->pins,
                                     active->pin_count * sizeof(*active->pins),
                                     &snapshot);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (sleep != NULL)
    {
      result = os_typed_snapshot_pin_span(sleep->pins,
                                         sleep->pin_count *
                                         sizeof(*sleep->pins),
                                         &sleep_snapshot);
      if (result.code != OS_OK)
        {
          release_validation_snapshot(snapshot);
          return result;
        }

      if (snapshot != sleep_snapshot)
        {
          release_validation_snapshot(snapshot);
          release_validation_snapshot(sleep_snapshot);
          return provider_result(OS_CONFIG_CONFLICT);
        }
    }

  if (os_pin_validate_state_options(active, sizeof(*active)).code != OS_OK ||
      (sleep != NULL &&
       os_pin_validate_state_options(sleep, sizeof(*sleep)).code != OS_OK))
    {
      release_validation_snapshot(snapshot);
      if (sleep_snapshot != NULL)
        {
          release_validation_snapshot(sleep_snapshot);
        }

      return provider_result(OS_INVALID_ARGUMENT);
    }

  result = provider_reserve(OS_TYPED_PIN, active->resource_id, ops,
                            backend_context, out);
  if (result.code == OS_OK)
    {
      (*out)->descriptor.pin[0] = *active;
      (*out)->descriptor.pin[0].pins = NULL;
      if (sleep != NULL)
        {
          (*out)->descriptor.pin[1] = *sleep;
          (*out)->descriptor.pin[1].pins = NULL;
          (*out)->pin_state_count = 2;
        }
      else
        {
          (*out)->pin_state_count = 1;
        }
      provider_registered(*out);
    }
  else
    {
      release_validation_snapshot(snapshot);
    }

  if (result.code == OS_OK)
    {
      release_validation_snapshot(snapshot);
    }

  if (sleep_snapshot != NULL)
    {
      release_validation_snapshot(sleep_snapshot);
    }

  return result;
}

os_result os_irq_provider_register(const os_irq_descriptor *descriptor,
                                   const os_irq_provider_ops *ops,
                                   void *backend_context, os_provider **out)
{
  os_result result;
  if (out == NULL)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (descriptor == NULL || ops == NULL ||
      os_irq_validate_descriptor(descriptor, sizeof(*descriptor)).code !=
        OS_OK ||
      !provider_lifecycle_valid(&ops->lifecycle) ||
      ops->get_capabilities == NULL || ops->bind == NULL ||
      ops->mask == NULL || ops->unmask == NULL || ops->drain == NULL ||
      ops->observe == NULL)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  result = provider_reserve(OS_TYPED_IRQ, descriptor->resource_id, ops,
                            backend_context, out);
  if (result.code == OS_OK)
    {
      (*out)->descriptor.irq = *descriptor;
      provider_registered(*out);
    }

  return result;
}

os_result os_power_domain_provider_register(
    const os_power_domain_descriptor *descriptor,
    const os_power_domain_provider_ops *ops, void *backend_context,
    os_provider **out)
{
  os_result result;
  if (out == NULL)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (descriptor == NULL || ops == NULL ||
      os_power_validate_descriptor(descriptor, sizeof(*descriptor)).code !=
        OS_OK ||
      !provider_lifecycle_valid(&ops->lifecycle) ||
      ops->get_capabilities == NULL || ops->preflight == NULL ||
      ops->set_state == NULL || ops->observe == NULL)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  result = provider_reserve(OS_TYPED_POWER, descriptor->resource_id, ops,
                            backend_context, out);
  if (result.code == OS_OK)
    {
      (*out)->descriptor.power = *descriptor;
      provider_registered(*out);
    }

  return result;
}

os_result os_regulator_provider_register(
    const os_regulator_descriptor *descriptor,
    const os_regulator_provider_ops *ops, void *backend_context,
    os_provider **out)
{
  os_result result;
  if (out == NULL)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (descriptor == NULL || ops == NULL ||
      os_regulator_validate_descriptor(descriptor, sizeof(*descriptor)).code !=
        OS_OK ||
      !provider_lifecycle_valid(&ops->lifecycle) ||
      ops->get_capabilities == NULL || ops->preflight == NULL ||
      ops->set_voltage == NULL || ops->set_enabled == NULL ||
      ops->observe == NULL)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  result = provider_reserve(OS_TYPED_REGULATOR, descriptor->resource_id,
                            ops, backend_context, out);
  if (result.code == OS_OK)
    {
      (*out)->descriptor.regulator = *descriptor;
      provider_registered(*out);
    }

  return result;
}

static os_result provider_observe(os_provider *provider,
                                  const os_platform_snapshot *snapshot,
                                  os_resource_key key, bool ready,
                                  bool *actual)
{
  os_result result;

  *actual = false;
  switch (provider->key.kind)
    {
      case OS_TYPED_CLOCK:
        {
          const os_clock_provider_ops *ops = provider->ops;
          const os_clock_output_desc *target;
          const os_clock_switch_plan *plan;
          os_clock_observed observed;
          uint64_t difference;
          uint64_t limit;
          result = os_platform_snapshot_get_clock_output(snapshot, key.id,
                                                           &target);
          if (result.code != OS_OK || target->clock_id != provider->key.id)
            {
              return provider_result(OS_CONFIG_CONFLICT);
            }

          result = os_platform_snapshot_get_clock_plan(snapshot,
                                                        target->clock_id,
                                                        &plan);
          if (result.code != OS_OK)
            {
              return result;
            }

          memset(&observed, 0, sizeof(observed));
          observed.abi.abi_size = sizeof(observed);
          observed.abi.abi_major = 1;
          result = ops->observe(provider, target->output_id, &observed);
          if (result.code != OS_OK)
            {
              return result;
            }

          if (observed.status.code != OS_OK ||
              observed.output_id != target->output_id)
            {
              return provider_result(OS_IO_ERROR);
            }

          if (!ready)
            {
              *actual = observed.enabled == 0;
              return provider_result(OS_OK);
            }

          difference = observed.actual_hz > target->desired_hz
            ? observed.actual_hz - target->desired_hz
            : target->desired_hz - observed.actual_hz;
          limit = (target->desired_hz % 1000000 *
                   target->tolerance_ppm) / 1000000;
          if (target->tolerance_ppm != 0 &&
              target->desired_hz / 1000000 >
                  (UINT64_MAX - limit) / target->tolerance_ppm)
            {
              limit = UINT64_MAX;
            }
          else
            {
              limit += target->desired_hz / 1000000 *
                       target->tolerance_ppm;
            }

          *actual = observed.ready == 1 &&
                    observed.enabled == target->enabled &&
                    observed.source_output_id == plan->source_output_id &&
                    difference <= limit;
          return provider_result(OS_OK);
        }

      case OS_TYPED_RESET:
        {
          os_reset_observed observed;
          const os_reset_provider_ops *ops = provider->ops;
          memset(&observed, 0, sizeof(observed));
          observed.abi.abi_size = sizeof(observed);
          observed.abi.abi_major = 1;
          result = ops->observe(provider, &observed);
          if (result.code == OS_OK)
            {
              *actual = observed.status.code == OS_OK &&
                        observed.asserted == (ready ? 0u : 1u);
            }

          return result;
        }

      case OS_TYPED_PIN:
        {
          os_pin_observed observed;
          const os_pin_provider_ops *ops = provider->ops;
          memset(&observed, 0, sizeof(observed));
          observed.abi.abi_size = sizeof(observed);
          observed.abi.abi_major = 1;
          result = ops->observe(provider, &observed);
          if (result.code == OS_OK)
            {
              *actual = observed.status.code == OS_OK &&
                        observed.state == (ready ? OS_PIN_STATE_ACTIVE :
                                          OS_PIN_STATE_SLEEP) &&
                        observed.verified == 1;
            }

          return result;
        }

      case OS_TYPED_IRQ:
        {
          os_irq_observed observed;
          const os_irq_provider_ops *ops = provider->ops;
          memset(&observed, 0, sizeof(observed));
          observed.abi.abi_size = sizeof(observed);
          observed.abi.abi_major = 1;
          result = ops->observe(provider, &observed);
          if (result.code == OS_OK)
            {
              *actual = observed.status.code == OS_OK &&
                        observed.enabled == (ready ? 1u : 0u) &&
                        (ready || observed.active_handlers == 0);
            }

          return result;
        }

      case OS_TYPED_POWER:
        {
          os_power_domain_observed observed;
          const os_power_domain_provider_ops *ops = provider->ops;
          memset(&observed, 0, sizeof(observed));
          observed.abi.abi_size = sizeof(observed);
          observed.abi.abi_major = 1;
          result = ops->observe(provider, &observed);
          if (result.code == OS_OK)
            {
              *actual = observed.status.code == OS_OK &&
                        observed.state == (ready ? OS_POWER_ON :
                                          OS_POWER_OFF) &&
                        (!ready || observed.ready == 1);
            }

          return result;
        }

      case OS_TYPED_REGULATOR:
        {
          os_regulator_observed observed;
          const os_regulator_descriptor *target;
          const os_regulator_provider_ops *ops = provider->ops;
          result = os_platform_snapshot_get_regulator(snapshot, key.id,
                                                       &target);
          if (result.code != OS_OK)
            {
              return result;
            }

          memset(&observed, 0, sizeof(observed));
          observed.abi.abi_size = sizeof(observed);
          observed.abi.abi_major = 1;
          result = ops->observe(provider, &observed);
          if (result.code == OS_OK)
            {
              *actual = observed.status.code == OS_OK &&
                        observed.enabled == (ready ? 1u : 0u) &&
                        (!ready || (observed.ready == 1 &&
                         observed.actual_uv >=
                         target->minimum_uv &&
                         observed.actual_uv <=
                         target->maximum_uv));
            }

          return result;
        }

      default:
        return provider_result(OS_INVALID_ARGUMENT);
    }
}

static os_result provider_ready(os_provider *provider,
                                const os_platform_snapshot *snapshot,
                                os_resource_key key, bool *ready)
{
  return provider_observe(provider, snapshot, key, true, ready);
}

static os_result provider_idle(os_provider *provider,
                               const os_platform_snapshot *snapshot,
                               os_resource_key key, bool *idle)
{
  return provider_observe(provider, snapshot, key, false, idle);
}

static os_result provider_initialize(os_provider *provider,
                                     const os_platform_snapshot *snapshot,
                                     os_resource_key key,
                                     os_provider_transaction *transaction)
{
  os_result result = os_resource_transaction_validate_provider(transaction,
      provider, OS_RESOURCE_TX_INITIALIZE);
  (void)snapshot;
  (void)key;
  if (result.code != OS_OK)
    {
      return result;
    }

  if (provider->key.kind == OS_TYPED_CLOCK)
    {
      const os_clock_provider_ops *ops = provider->ops;
      return ops->initialize != NULL ? ops->initialize(provider) :
             provider_result(OS_OK);
    }

  switch (provider->key.kind)
    {
      case OS_TYPED_RESET:
        return ((const os_reset_provider_ops *)provider->ops)->
          lifecycle.initialize(provider);
      case OS_TYPED_PIN:
        return ((const os_pin_provider_ops *)provider->ops)->
          lifecycle.initialize(provider);
      case OS_TYPED_IRQ:
        return ((const os_irq_provider_ops *)provider->ops)->
          lifecycle.initialize(provider);
      case OS_TYPED_POWER:
        return ((const os_power_domain_provider_ops *)provider->ops)->
          lifecycle.initialize(provider);
      case OS_TYPED_REGULATOR:
        return ((const os_regulator_provider_ops *)provider->ops)->
          lifecycle.initialize(provider);
      default:
        return provider_result(OS_INVALID_ARGUMENT);
    }
}

static os_result provider_enable(os_provider *provider,
                                 const os_platform_snapshot *snapshot,
                                 os_resource_key key,
                                 os_provider_transaction *transaction)
{
  os_result result = os_resource_transaction_validate_provider(transaction,
      provider, OS_RESOURCE_TX_ENABLE);
  if (result.code != OS_OK)
    {
      return result;
    }

  switch (provider->key.kind)
    {
      case OS_TYPED_CLOCK:
        {
          bool matched;
          /* Mutable clock plans are prepared/applied by the sole platform
           * coordinator before group admission.  An already-ready goal is
           * a real no-write success, not a fabricated hardware apply. */
          result = provider_ready(provider, snapshot, key, &matched);
          return result.code != OS_OK ? result :
                 provider_result(matched ? OS_OK : OS_UNAVAILABLE);
        }

      case OS_TYPED_RESET:
        return ((const os_reset_provider_ops *)provider->ops)->
            set_asserted(provider, transaction, 0);

      case OS_TYPED_PIN:
        {
          const os_pin_state_descriptor *goal;
          const os_pin_provider_ops *ops = provider->ops;
          result = os_platform_snapshot_get_pin_state(snapshot, key.id,
                                                       &goal);
          if (result.code != OS_OK || goal->state != OS_PIN_STATE_ACTIVE)
            {
              return provider_result(OS_CONFIG_CONFLICT);
            }

          result = ops->preflight(provider, goal);
          return result.code == OS_OK ?
                 ops->apply(provider, transaction, goal) : result;
        }

      case OS_TYPED_IRQ:
        {
          os_irq_observed observed;
          const os_irq_provider_ops *ops = provider->ops;
          memset(&observed, 0, sizeof(observed));
          observed.abi.abi_size = sizeof(observed);
          observed.abi.abi_major = 1;
          result = ops->observe(provider, &observed);
          if (result.code != OS_OK || observed.status.code != OS_OK)
            {
              return result.code != OS_OK ? result :
                     provider_result(OS_IO_ERROR);
            }

          if (observed.active_handlers == 0)
            {
              return provider_result(OS_BUSY);
            }

          return ops->unmask(provider, transaction);
        }

      case OS_TYPED_POWER:
        {
          const os_power_domain_descriptor *goal;
          const os_power_domain_provider_ops *ops = provider->ops;
          os_deadline deadline;
          uint64_t now;
          result = os_platform_snapshot_get_power(snapshot, key.id, &goal);
          if (result.code != OS_OK)
            {
              return result;
            }

          result = ops->preflight(provider, OS_POWER_ON);
          if (result.code != OS_OK)
            {
              return result;
            }

          now = os_typed_now_ns();
          deadline.monotonic_ns =
              now > UINT64_MAX - goal->ready_timeout_ns ? UINT64_MAX :
              now + goal->ready_timeout_ns;
          return ops->set_state(provider, transaction, OS_POWER_ON,
                                deadline);
        }

      case OS_TYPED_REGULATOR:
        {
          const os_regulator_descriptor *goal;
          const os_regulator_provider_ops *ops = provider->ops;
          os_deadline deadline;
          uint64_t now;
          result = os_platform_snapshot_get_regulator(snapshot, key.id,
                                                       &goal);
          if (result.code != OS_OK)
            {
              return result;
            }

          result = ops->preflight(provider, goal->initial_uv, 1);
          if (result.code != OS_OK)
            {
              return result;
            }

          now = os_typed_now_ns();
          deadline.monotonic_ns =
              now > UINT64_MAX - goal->ready_timeout_ns ? UINT64_MAX :
              now + goal->ready_timeout_ns;
          result = ops->set_voltage(provider, transaction,
                                    goal->initial_uv, deadline);
          return result.code == OS_OK ?
                 ops->set_enabled(provider, transaction, 1, deadline) :
                 result;
        }

      default:
        return provider_result(OS_INVALID_ARGUMENT);
    }
}

static os_result provider_disable(os_provider *provider,
                                  const os_platform_snapshot *snapshot,
                                  os_resource_key key,
                                  os_provider_transaction *transaction)
{
  os_result result = os_resource_transaction_validate_provider(transaction,
      provider, OS_RESOURCE_TX_DISABLE);
  if (result.code != OS_OK)
    {
      return result;
    }

  switch (provider->key.kind)
    {
      case OS_TYPED_CLOCK:
        {
          bool idle;
          /* A mutable clock's prepared disable plan belongs to the sole
           * coordinator.  If it has already applied that goal, Observe is
           * enough to return this lease without another hardware write. */
          result = provider_idle(provider, snapshot, key, &idle);
          return result.code != OS_OK ? result :
                 provider_result(idle ? OS_OK : OS_UNAVAILABLE);
        }

      case OS_TYPED_RESET:
        {
          os_reset_capabilities caps;
          const os_reset_provider_ops *ops = provider->ops;
          memset(&caps, 0, sizeof(caps));
          caps.abi.abi_size = sizeof(caps);
          caps.abi.abi_major = 1;
          result = ops->get_capabilities(provider, &caps);
          if (result.code != OS_OK)
            {
              return result;
            }

          return caps.can_assert != 0 ?
                 ops->set_asserted(provider, transaction, 1) :
                 provider_result(OS_UNAVAILABLE);
        }

      case OS_TYPED_IRQ:
        {
          const os_irq_provider_ops *ops = provider->ops;
          os_deadline deadline;
          result = ops->mask(provider, transaction);
          if (result.code != OS_OK)
            {
              return result;
            }

          deadline.monotonic_ns = UINT64_MAX;
          return ops->drain(provider, deadline);
        }

      case OS_TYPED_PIN:
        {
          bool idle;
          result = provider_idle(provider, snapshot, key, &idle);
          return result.code != OS_OK ? result :
                 provider_result(idle ? OS_OK : OS_UNAVAILABLE);
        }

      case OS_TYPED_POWER:
        {
          const os_power_domain_descriptor *goal;
          const os_power_domain_provider_ops *ops = provider->ops;
          os_deadline deadline;
          uint64_t now;
          result = os_platform_snapshot_get_power(snapshot, key.id, &goal);
          if (result.code != OS_OK)
            {
              return result;
            }

          result = ops->preflight(provider, OS_POWER_OFF);
          if (result.code != OS_OK)
            {
              return result;
            }

          now = os_typed_now_ns();
          deadline.monotonic_ns =
              now > UINT64_MAX - goal->ready_timeout_ns ? UINT64_MAX :
              now + goal->ready_timeout_ns;
          return ops->set_state(provider, transaction, OS_POWER_OFF,
                                deadline);
        }

      case OS_TYPED_REGULATOR:
        {
          const os_regulator_provider_ops *ops = provider->ops;
          os_regulator_capabilities caps;
          os_deadline deadline;
          memset(&caps, 0, sizeof(caps));
          caps.abi.abi_size = sizeof(caps);
          caps.abi.abi_major = 1;
          result = ops->get_capabilities(provider, &caps);
          if (result.code != OS_OK)
            {
              return result;
            }

          if (!caps.can_disable)
            {
              bool idle;
              result = provider_idle(provider, snapshot, key, &idle);
              return result.code != OS_OK ? result :
                     provider_result(idle ? OS_OK : OS_UNAVAILABLE);
            }

          deadline.monotonic_ns = UINT64_MAX;
          return ops->set_enabled(provider, transaction, 0, deadline);
        }

      default:
        return provider_result(OS_INVALID_ARGUMENT);
    }
}

static const struct os_resource_node_ops g_resource_ops =
{
  .initialize = provider_initialize,
  .enable = provider_enable,
  .observe_ready = provider_ready,
  .disable = provider_disable,
  .observe_idle = provider_idle,
};

static const struct os_resource_node_ops g_always_on_ops =
{
  .initialize = provider_initialize,
  .enable = provider_enable,
  .observe_ready = provider_ready,
};

static os_result provider_check_fixed_clock(os_provider *provider,
                                            const os_platform_snapshot *snapshot,
                                            os_resource_key key)
{
  const os_clock_provider_ops *ops = provider->ops;
  const os_clock_output_desc *target;
  os_clock_capabilities capabilities;
  os_result result;
  result = os_platform_snapshot_get_clock_output(snapshot, key.id,
                                                  &target);
  if (result.code != OS_OK || target->clock_id != provider->key.id)
    {
      return provider_result(OS_CONFIG_CONFLICT);
    }

  memset(&capabilities, 0, sizeof(capabilities));
  capabilities.abi.abi_size = sizeof(capabilities);
  capabilities.abi.abi_major = 1;
  result = ops->get_capabilities(provider, target->output_id,
                                 &capabilities);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (capabilities.output_id != target->output_id ||
      !(capabilities.flags & OS_CLOCK_CAP_ALWAYS_ON) ||
      (capabilities.flags & (OS_CLOCK_CAP_SET_RATE |
                             OS_CLOCK_CAP_SELECT_PARENT |
                             OS_CLOCK_CAP_ENABLE |
                             OS_CLOCK_CAP_DISABLE)) ||
      capabilities.minimum_rate_hz == 0 ||
      capabilities.minimum_rate_hz > capabilities.maximum_rate_hz ||
      target->desired_hz < capabilities.minimum_rate_hz ||
      target->desired_hz > capabilities.maximum_rate_hz)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  return provider_result(OS_OK);
}

/* Registration identifies a hardware instance.  Desired targets are read
 * from each pinned publication snapshot, so a changed rate/function/voltage
 * is not compared to the initial registration's configuration. */
static os_result dma_route_selected(const os_platform_snapshot *snapshot,
    os_resource_key key, const os_dma_route_options **out)
{
  const os_dma_route_options *route;
  uint32_t bytes;
  os_result result = os_platform_snapshot_get_dma_route(snapshot, key.id,
                                                          &route);
  if (result.code != OS_OK)
    {
      return result;
    }
  if (key.kind != OS_TYPED_DMA_ROUTE || route->channel_group != key.id ||
      route->channel_ids_count >
          (UINT32_MAX - route->channel_ids_offset) / sizeof(uint32_t))
    {
      return provider_result(OS_CONFIG_CONFLICT);
    }
  bytes = route->channel_ids_offset +
          route->channel_ids_count * sizeof(uint32_t);
  result = os_dma_validate_route_options(route, bytes);
  if (result.code != OS_OK)
    {
      return result;
    }
  *out = route;
  return provider_result(OS_OK);
}

static bool provider_snapshot_compatible(os_provider *provider,
                                          const os_platform_snapshot *snapshot,
                                          os_resource_key key)
{
  os_result rc;
  switch (provider->key.kind)
    {
      case OS_TYPED_CLOCK:
        {
          const os_clock_switch_plan *plan;
          const os_clock_output_desc *output;
          rc = os_platform_snapshot_get_clock_output(snapshot, key.id,
                                                      &output);
          if (rc.code != OS_OK || output->clock_id != provider->key.id ||
              os_clock_validate_output_default(output,
                  sizeof(*output)).code != OS_OK)
            {
              return false;
            }

          rc = os_platform_snapshot_get_clock_plan(snapshot,
                                                    provider->key.id, &plan);
          return rc.code == OS_OK &&
                 os_clock_validate_plan_default(plan,
                     sizeof(*plan)).code == OS_OK;
        }

      case OS_TYPED_RESET:
        {
          const os_reset_descriptor *d;
          rc = os_platform_snapshot_get_reset(snapshot, key.id, &d);
          return rc.code == OS_OK &&
                 os_reset_validate_descriptor(d, sizeof(*d)).code == OS_OK &&
                 d->resource_id == provider->key.id;
        }

      case OS_TYPED_PIN:
        {
          const os_pin_state_descriptor *d;
          rc = os_platform_snapshot_get_pin_state(snapshot, key.id, &d);
          return rc.code == OS_OK &&
                 os_pin_validate_state_options(d, sizeof(*d)).code == OS_OK &&
                 d->resource_id == provider->key.id;
        }

      case OS_TYPED_IRQ:
        {
          const os_irq_descriptor *d;
          rc = os_platform_snapshot_get_irq(snapshot, key.id, &d);
          return rc.code == OS_OK &&
                 os_irq_validate_descriptor(d, sizeof(*d)).code == OS_OK &&
                 d->resource_id == provider->key.id &&
                 d->interrupt_id == provider->descriptor.irq.interrupt_id;
        }

      case OS_TYPED_POWER:
        {
          const os_power_domain_descriptor *d;
          rc = os_platform_snapshot_get_power(snapshot, key.id, &d);
          return rc.code == OS_OK &&
                 os_power_validate_descriptor(d, sizeof(*d)).code == OS_OK &&
                 d->resource_id == provider->key.id;
        }

      case OS_TYPED_REGULATOR:
        {
          const os_regulator_descriptor *d;
          rc = os_platform_snapshot_get_regulator(snapshot, key.id, &d);
          return rc.code == OS_OK &&
                 os_regulator_validate_descriptor(d, sizeof(*d)).code ==
                     OS_OK && d->resource_id == provider->key.id;
        }

      case OS_TYPED_DMA_ROUTE:
        {
          const os_dma_route_options *route;
          return dma_route_selected(snapshot, key, &route).code == OS_OK;
        }

      default:
        return false;
    }
}
static os_result provider_snapshot_binding(
    const os_platform_snapshot *snapshot, os_resource_key key,
    const os_platform_resource **out)
{
  const os_platform_resource *resources;
  const os_platform_dependency *dependencies;
  const os_platform_device *devices;
  uint32_t resource_count;
  uint32_t dependency_count;
  uint32_t device_count;
  uint32_t i;
  os_result result = os_typed_config_snapshot_tables(snapshot, &resources,
      &resource_count, &dependencies, &dependency_count, &devices,
      &device_count);
  if (result.code != OS_OK)
    {
      return result;
    }

  *out = NULL;
  for (i = 0; i < resource_count; i++)
    {
      if (resources[i].kind == key.kind && resources[i].id == key.id)
        {
          if (*out != NULL)
            {
              return provider_result(OS_CONFIG_CONFLICT);
            }

          *out = &resources[i];
        }
    }

  return provider_result(*out != NULL ? OS_OK : OS_NOT_FOUND);
}

static os_result provider_candidate_preflight(
    os_provider *provider, const os_platform_snapshot *snapshot,
    os_resource_key key)
{
  os_result rc;
  switch (provider->key.kind)
    {
      case OS_TYPED_CLOCK:
        {
          const os_clock_switch_plan *plan;
          const os_clock_output_desc *outputs;
          uint32_t output_count;
          uint32_t i;
          bool found_key = false;
          os_clock_capabilities caps;
          const os_clock_provider_ops *ops = provider->ops;
          rc = os_platform_snapshot_get_clock_plan(snapshot,
                                                   provider->key.id, &plan);
          if (rc.code != OS_OK)
            {
              return rc;
            }

          rc = os_typed_config_snapshot_clock_outputs_get(snapshot, plan,
                                                           &outputs,
                                                           &output_count);
          if (rc.code != OS_OK)
            {
              return rc;
            }

          for (i = 0; i < output_count; i++)
            {
              const os_clock_output_desc *goal = &outputs[i];
              if (goal->clock_id != provider->key.id ||
                  os_clock_validate_output_default(goal,
                      sizeof(*goal)).code != OS_OK)
                {
                  return provider_result(OS_CONFIG_CONFLICT);
                }

              found_key |= goal->output_id == key.id;
              memset(&caps, 0, sizeof(caps));
              caps.abi.abi_size = sizeof(caps);
              caps.abi.abi_major = 1;
              rc = ops->get_capabilities(provider, goal->output_id, &caps);
              if (rc.code != OS_OK)
                {
                  return rc;
                }

              if (caps.output_id != goal->output_id ||
                  caps.minimum_rate_hz == 0 ||
                  caps.minimum_rate_hz > caps.maximum_rate_hz ||
                  goal->desired_hz < caps.minimum_rate_hz ||
                  goal->desired_hz > caps.maximum_rate_hz)
                {
                  return provider_result(OS_CONFIG_CONFLICT);
                }
            }

          return provider_result(found_key ? OS_OK : OS_CONFIG_CONFLICT);
        }

      case OS_TYPED_PIN:
        {
          const os_pin_state_descriptor *goal;
          os_pin_capabilities caps;
          const os_pin_provider_ops *ops = provider->ops;
          rc = os_platform_snapshot_get_pin_state(snapshot, key.id, &goal);
          if (rc.code != OS_OK)
            {
              return rc;
            }

          memset(&caps, 0, sizeof(caps));
          caps.abi.abi_size = sizeof(caps);
          caps.abi.abi_major = 1;
          rc = ops->get_capabilities(provider, &caps);
          if (rc.code != OS_OK)
            {
              return rc;
            }

          if (goal->pin_count > caps.maximum_pin_count)
            {
              return provider_result(OS_CONFIG_CONFLICT);
            }

          return ops->preflight(provider, goal);
        }

      case OS_TYPED_IRQ:
        {
          const os_irq_descriptor *goal;
          os_irq_capabilities caps;
          const os_irq_provider_ops *ops = provider->ops;
          rc = os_platform_snapshot_get_irq(snapshot, key.id, &goal);
          if (rc.code != OS_OK)
            {
              return rc;
            }

          memset(&caps, 0, sizeof(caps));
          caps.abi.abi_size = sizeof(caps);
          caps.abi.abi_major = 1;
          rc = ops->get_capabilities(provider, &caps);
          if (rc.code != OS_OK)
            {
              return rc;
            }

          return goal->priority < caps.priority_count &&
                 goal->cpu_index < caps.cpu_count &&
                 (caps.trigger_mask & (1u << (goal->trigger - 1))) != 0 &&
                 (!goal->shared || caps.supports_shared) ?
                 provider_result(OS_OK) :
                 provider_result(OS_CONFIG_CONFLICT);
        }

      case OS_TYPED_POWER:
        {
          const os_power_domain_descriptor *goal;
          os_power_domain_capabilities caps;
          const os_power_domain_provider_ops *ops = provider->ops;
          rc = os_platform_snapshot_get_power(snapshot, key.id, &goal);
          if (rc.code != OS_OK)
            {
              return rc;
            }

          memset(&caps, 0, sizeof(caps));
          caps.abi.abi_size = sizeof(caps);
          caps.abi.abi_major = 1;
          rc = ops->get_capabilities(provider, &caps);
          if (rc.code != OS_OK)
            {
              return rc;
            }

          if (goal->retention_required && !caps.preserves_memory)
            {
              return provider_result(OS_UNSUPPORTED);
            }

          return ops->preflight(provider, OS_POWER_ON);
        }

      case OS_TYPED_REGULATOR:
        {
          const os_regulator_descriptor *goal;
          os_regulator_capabilities caps;
          const os_regulator_provider_ops *ops = provider->ops;
          rc = os_platform_snapshot_get_regulator(snapshot, key.id, &goal);
          if (rc.code != OS_OK)
            {
              return rc;
            }

          memset(&caps, 0, sizeof(caps));
          caps.abi.abi_size = sizeof(caps);
          caps.abi.abi_major = 1;
          rc = ops->get_capabilities(provider, &caps);
          if (rc.code != OS_OK)
            {
              return rc;
            }

          if (goal->initial_uv < caps.minimum_uv ||
              goal->initial_uv > caps.maximum_uv)
            {
              return provider_result(OS_CONFIG_CONFLICT);
            }

          return ops->preflight(provider, goal->initial_uv, 1);
        }

      case OS_TYPED_RESET:
        return provider_result(OS_OK);

      case OS_TYPED_DMA_ROUTE:
        {
          const os_dma_route_options *route;
          return dma_route_selected(snapshot, key, &route);
        }

      default:
        return provider_result(OS_INVALID_ARGUMENT);
    }
}

os_result os_typed_dma_route_reserve(
    os_provider *provider, const os_platform_snapshot *snapshot,
    os_resource_key key, os_device_id consumer, uint32_t constraint_index,
    os_epoch epoch, os_dma_channel_info *out_info, void **out_token)
{
  const os_dma_route_backend_ops *ops;
  const os_dma_route_options *route;
  const uint32_t *channel_ids;
  os_transport_path_desc path;
  os_master_id cpu;
  os_result result;
  if (provider == NULL || snapshot == NULL || out_info == NULL ||
      out_token == NULL || consumer == 0 || epoch == 0 ||
      provider->key.kind != OS_TYPED_DMA_ROUTE ||
      !same_key(provider->key, key))
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }
  *out_token = NULL;
  memset(out_info, 0, sizeof(*out_info));
  out_info->abi.abi_size = sizeof(*out_info);
  out_info->abi.abi_major = 1u;
  result = dma_route_selected(snapshot, key, &route);
  if (result.code != OS_OK)
    {
      return result;
    }
  if (constraint_index >= route->channel_ids_count)
    {
      return provider_result(OS_CONFIG_CONFLICT);
    }
  channel_ids = (const uint32_t *)((const uint8_t *)route +
                                   route->channel_ids_offset);
  memset(&path, 0, sizeof(path));
  result = os_typed_transport_path_get(route->path_id, epoch, &path, &cpu);
  if (result.code != OS_OK)
    {
      return result;
    }
  if (cpu == 0 || path.id != route->path_id ||
      path.device_id != consumer ||
      path.master_id != route->master_id ||
      path.route_id != route->route_id ||
      path.channel_group_id != key.id ||
      (path.direction_mask & route->direction_mask) !=
          route->direction_mask ||
      (path.width_mask & route->width_mask) != route->width_mask ||
      path.burst_bytes < route->burst_bytes)
    {
      return provider_result(OS_CONFIG_CONFLICT);
    }
  ops = provider->ops;
  result = ops->reserve(provider->backend_context, route,
                        constraint_index, epoch, out_info, out_token);
  if (result.code != OS_OK)
    {
      return result;
    }
  if (*out_token == NULL || out_info->abi.abi_size != sizeof(*out_info) ||
      out_info->abi.abi_major != 1u || out_info->abi.abi_minor != 0u ||
      out_info->epoch != epoch || out_info->channel_group != key.id ||
      out_info->channel_id != channel_ids[constraint_index] ||
      out_info->master_id != route->master_id ||
      out_info->path_id != route->path_id ||
      out_info->route_id != route->route_id ||
      out_info->reservation_id != route->reservation_id)
    {
      return provider_result(OS_CONFIG_CONFLICT);
    }
  return provider_result(OS_OK);
}

os_result os_typed_dma_route_observe_idle(os_provider *provider,
    void *token, bool *out_idle)
{
  const os_dma_route_backend_ops *ops;
  if (provider == NULL || provider->key.kind != OS_TYPED_DMA_ROUTE ||
      token == NULL || out_idle == NULL)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }
  *out_idle = false;
  ops = provider->ops;
  return ops->observe_idle(provider->backend_context, token, out_idle);
}

os_result os_typed_dma_route_release(os_provider *provider, void *token)
{
  const os_dma_route_backend_ops *ops;
  if (provider == NULL || provider->key.kind != OS_TYPED_DMA_ROUTE ||
      token == NULL)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }
  ops = provider->ops;
  return ops->release(provider->backend_context, token);
}

os_result os_typed_provider_stage_acquire(
    os_resource_key key, const os_platform_snapshot *snapshot,
    os_provider **out_provider, const struct os_resource_node_ops **out_ops)
{
  os_provider *found = NULL;
  const os_platform_resource *binding;
  const struct os_resource_node_ops *resource_ops = &g_resource_ops;
  uint32_t i;
  os_result result;

  if (out_provider == NULL || out_ops == NULL)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  *out_provider = NULL;
  *out_ops = NULL;
  if (snapshot == NULL || key.id == 0)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }
  if (nxmutex_lock(&g_provider_lock) < 0)
    {
      return provider_result(OS_BUSY);
    }

  for (i = 0; i < OS_CFG_RESOURCES_NODES; i++)
    {
      os_provider *p = &g_providers[i];
      uint32_t output;
      if (!p->occupied || p->key.kind != key.kind)
        {
          continue;
        }

      if (key.kind != OS_TYPED_CLOCK && !same_key(p->key, key))
        {
          continue;
        }

      if (key.kind == OS_TYPED_CLOCK)
        {
          for (output = 0; output < OS_CFG_RESOURCES_NODES; output++)
            {
              if (g_clock_outputs[output].provider == p &&
                  g_clock_outputs[output].id == key.id)
                {
                  break;
                }
            }

          if (output == OS_CFG_RESOURCES_NODES)
            {
              continue;
            }
        }

      if (found != NULL)
        {
          nxmutex_unlock(&g_provider_lock);
          return provider_result(OS_CONFIG_CONFLICT);
        }

      found = p;
    }

  if (found == NULL)
    {
      nxmutex_unlock(&g_provider_lock);
      return provider_result(OS_NOT_FOUND);
    }

  if (!provider_snapshot_compatible(found, snapshot, key))
    {
      nxmutex_unlock(&g_provider_lock);
      return provider_result(OS_CONFIG_CONFLICT);
    }

  result = provider_snapshot_binding(snapshot, key, &binding);
  if (result.code != OS_OK)
    {
      nxmutex_unlock(&g_provider_lock);
      return result;
    }

  if (found->frame_refs != 0 &&
      (found->binding_device_id != binding->provider_device_id ||
       (key.kind != OS_TYPED_CLOCK &&
        (found->binding_index != binding->provider_index ||
         found->binding_id != binding->option_binding_id ||
         found->binding_major != binding->option_major ||
         found->binding_minor != binding->option_minor))))
    {
      nxmutex_unlock(&g_provider_lock);
      return provider_result(OS_CONFIG_CONFLICT);
    }

  if (found->frame_refs == UINT32_MAX)
    {
      nxmutex_unlock(&g_provider_lock);
      return provider_result(OS_NO_MEMORY);
    }

  found->frame_refs++;
  found->binding_device_id = binding->provider_device_id;
  found->binding_index = binding->provider_index;
  found->binding_id = binding->option_binding_id;
  found->binding_major = binding->option_major;
  found->binding_minor = binding->option_minor;
  nxmutex_unlock(&g_provider_lock);
  result = provider_candidate_preflight(found, snapshot, key);
  if (result.code != OS_OK)
    {
      os_typed_provider_stage_release(found);
      return result;
    }

  if (found->key.kind == OS_TYPED_CLOCK)
    {
      const os_clock_provider_ops *ops = found->ops;
      if (ops->prepare == NULL && ops->apply == NULL &&
          ops->release_plan == NULL)
        {
          result = provider_check_fixed_clock(found, snapshot, key);
          if (result.code != OS_OK)
            {
              os_typed_provider_stage_release(found);
              return result;
            }

          resource_ops = &g_always_on_ops;
        }
    }

  if (found->key.kind == OS_TYPED_POWER)
    {
      os_power_domain_capabilities caps;
      const os_power_domain_provider_ops *ops = found->ops;
      memset(&caps, 0, sizeof(caps));
      caps.abi.abi_size = sizeof(caps);
      caps.abi.abi_major = 1;
      result = ops->get_capabilities(found, &caps);
      if (result.code != OS_OK)
        {
          os_typed_provider_stage_release(found);
          return result;
        }

      if (caps.state_mask == (1u << OS_POWER_ON))
        {
          resource_ops = &g_always_on_ops;
        }
    }

  *out_provider = found;
  *out_ops = resource_ops;
  return provider_result(OS_OK);
}

void os_typed_provider_stage_release(os_provider *provider)
{
  uint32_t i;
  int lock_result;
  if (provider == NULL)
    {
      return;
    }

  do
    {
      lock_result = nxmutex_lock(&g_provider_lock);
    }
  while (lock_result == -EINTR);

  if (lock_result < 0)
    {
      /* Core's frame-dispose callback cannot return a cleanup error.  A
       * statically owned provider mutex failure is an internal invariant
       * failure; never silently lose a live frame reference. */
      PANIC();
    }

  for (i = 0; i < OS_CFG_RESOURCES_NODES; i++)
    {
      if (provider == &g_providers[i] && provider->occupied &&
          provider->frame_refs != 0)
        {
          provider->frame_refs--;
          if (provider->frame_refs == 0)
            {
              provider->binding_device_id = 0;
              provider->binding_index = 0;
              provider->binding_id = 0;
              provider->binding_major = 0;
              provider->binding_minor = 0;
            }
          break;
        }
    }

  nxmutex_unlock(&g_provider_lock);
  if (i == OS_CFG_RESOURCES_NODES)
    {
      PANIC();
    }
}

os_result os_typed_clock_output_observe(
    const os_platform_snapshot *snapshot, os_clock_output_id output_id,
    os_epoch epoch, os_clock_observed *out)
{
  os_typed_publication_frame *frame;
  os_provider *provider = NULL;
  const os_clock_output_desc *goal;
  const os_clock_provider_ops *ops;
  os_result rc;
  uint32_t i;

  if (snapshot == NULL || output_id == 0 || epoch == 0 || out == NULL ||
      !provider_abi(&out->abi, sizeof(*out)))
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  rc = os_typed_publication_acquire_epoch(epoch, &frame);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  if (os_typed_publication_snapshot(frame) != snapshot)
    {
      release_observation_frame(frame);
      return provider_result(OS_CONFIG_CONFLICT);
    }

  rc = os_platform_snapshot_get_clock_output(snapshot, output_id, &goal);
  if (rc.code != OS_OK)
    {
      release_observation_frame(frame);
      return rc;
    }

  if (nxmutex_lock(&g_provider_lock) < 0)
    {
      release_observation_frame(frame);
      return provider_result(OS_BUSY);
    }

  for (i = 0; i < OS_CFG_RESOURCES_NODES; i++)
    {
      if (g_clock_outputs[i].id == output_id &&
          g_clock_outputs[i].provider != NULL &&
          g_clock_outputs[i].provider->occupied &&
          g_clock_outputs[i].provider->frame_refs != 0 &&
          g_clock_outputs[i].provider->key.id == goal->clock_id)
        {
          provider = g_clock_outputs[i].provider;
          break;
        }
    }

  nxmutex_unlock(&g_provider_lock);
  if (provider == NULL)
    {
      release_observation_frame(frame);
      return provider_result(OS_NOT_FOUND);
    }

  ops = provider->ops;
  rc = ops->observe(provider, output_id, out);
  if (rc.code == OS_OK &&
      (out->status.code != OS_OK || out->output_id != output_id ||
       out->ready != 1 || out->enabled != 1 || out->actual_hz == 0))
    {
      rc = provider_result(OS_UNAVAILABLE);
    }

  release_observation_frame(frame);

  return rc;
}

static bool clock_boot_record(const struct os_typed_clock_boot_plan *owned)
{
  uint32_t i;
  for (i = 0; i < OS_CFG_PLATFORM_PREPARED_PLANS; i++)
    {
      if (owned == &g_clock_boot_plans[i] && owned->used)
        {
          return true;
        }
    }

  return false;
}

os_result os_typed_clock_boot_prepare(
    os_registry_epoch_transition *transition,
    const os_platform_snapshot *snapshot, os_resource_id clock_node_id,
    struct os_typed_clock_boot_plan **out)
{
  const os_clock_switch_plan *goal;
  const os_clock_output_desc *outputs;
  const os_clock_private_config *config = NULL;
  const struct os_resource_node_ops *resource_ops;
  const os_clock_provider_ops *ops;
  struct os_typed_clock_boot_plan *owned = NULL;
  os_provider *provider = NULL;
  os_result rc;
  uint32_t count;
  uint32_t default_index;
  uint32_t i;
  bool all_ready = true;

  if (out == NULL || snapshot == NULL || clock_node_id == 0)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  rc = os_typed_registry_boot_token_validate(transition, snapshot);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  rc = os_platform_snapshot_get_clock_plan(snapshot, clock_node_id, &goal);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  rc = os_typed_config_snapshot_clock_outputs_get(snapshot, goal,
                                                   &outputs, &count);
  if (rc.code != OS_OK || count == 0)
    {
      return rc.code == OS_OK ? provider_result(OS_CONFIG_CONFLICT) : rc;
    }

  rc = os_typed_provider_stage_acquire(
      (os_resource_key){OS_RESOURCE_CLOCK, outputs[0].output_id},
      snapshot, &provider, &resource_ops);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  (void)resource_ops;
  if (provider->key.id != clock_node_id)
    {
      rc = provider_result(OS_CONFIG_CONFLICT);
      goto drop_provider;
    }

  ops = provider->ops;
  for (i = 0; i < count; i++)
    {
      bool ready = false;
      rc = provider_observe(provider, snapshot,
          (os_resource_key){OS_RESOURCE_CLOCK, outputs[i].output_id},
          true, &ready);
      if (rc.code != OS_OK)
        {
          goto drop_provider;
        }

      all_ready &= ready;
    }

  if (all_ready)
    {
      rc = provider_result(OS_OK);
      goto drop_provider;
    }

  if (ops->prepare == NULL || ops->apply == NULL ||
      ops->release_plan == NULL)
    {
      rc = provider_result(OS_UNSUPPORTED);
      goto drop_provider;
    }

  for (i = 0; i < count; i++)
    {
      os_clock_capabilities caps;
      memset(&caps, 0, sizeof(caps));
      caps.abi.abi_size = sizeof(caps);
      caps.abi.abi_major = 1;
      rc = ops->get_capabilities(provider, outputs[i].output_id, &caps);
      if (rc.code != OS_OK)
        {
          goto drop_provider;
        }

      if (caps.output_id != outputs[i].output_id ||
          (caps.apply_phase_mask & OS_CLOCK_APPLY_BOOT) == 0)
        {
          rc = provider_result(OS_UNSUPPORTED);
          goto drop_provider;
        }
    }

  rc = os_typed_config_snapshot_clock_attachment_get(
      snapshot, clock_node_id, &default_index, &config);
  if (rc.code != OS_OK && rc.code != OS_NOT_FOUND)
    {
      goto drop_provider;
    }

  if (rc.code == OS_NOT_FOUND)
    {
      config = NULL;
    }

  clock_boot_lock_nofail();
  for (i = 0; i < OS_CFG_PLATFORM_PREPARED_PLANS; i++)
    {
      if (!g_clock_boot_plans[i].used)
        {
          owned = &g_clock_boot_plans[i];
          memset(owned, 0, sizeof(*owned));
          owned->used = true;
          owned->transition = transition;
          owned->snapshot = snapshot;
          owned->provider = provider;
          owned->clock_node_id = clock_node_id;
          owned->key.kind = OS_RESOURCE_CLOCK;
          owned->key.id = outputs[0].output_id;
          break;
        }
    }

  nxmutex_unlock(&g_provider_lock);
  if (owned == NULL)
    {
      rc = provider_result(OS_NO_MEMORY);
      goto drop_provider;
    }

  rc = ops->prepare(provider, 0, goal, outputs, count, config,
                    &owned->plan);
  if (rc.code == OS_OK && owned->plan != NULL)
    {
      *out = owned;
      return rc;
    }

  if (owned->plan != NULL)
    {
      os_result released = ops->release_plan(provider, owned->plan);
      if (released.code != OS_OK)
        {
          owned->cause = rc.code == OS_OK ?
                         provider_result(OS_CONFIG_CONFLICT) : rc;
          owned->cleanup_error = released;
          owned->cause.flags |= OS_RESULT_CONTEXT_RETAINED;
          *out = owned;
          return owned->cause;
        }
    }

  if (rc.code == OS_OK)
    {
      rc = provider_result(OS_CONFIG_CONFLICT);
    }

  memset(owned, 0, sizeof(*owned));
drop_provider:
  os_typed_provider_stage_release(provider);
  return rc;
}

os_result os_typed_clock_boot_plan_list(
    os_registry_epoch_transition *transition,
    os_clock_prepared_plan *const **plans, uint32_t *count)
{
  uint32_t i;
  uint32_t used = 0;
  if (transition == NULL || plans == NULL || count == NULL)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  clock_boot_lock_nofail();
  for (i = 0; i < OS_CFG_PLATFORM_PREPARED_PLANS; i++)
    {
      if (g_clock_boot_plans[i].used &&
          g_clock_boot_plans[i].transition == transition)
        {
          if (g_clock_boot_plans[i].plan == NULL)
            {
              nxmutex_unlock(&g_provider_lock);
              return provider_result(OS_BUSY);
            }

          g_clock_boot_plan_list[used++] = g_clock_boot_plans[i].plan;
        }
    }

  *plans = used == 0 ? NULL : g_clock_boot_plan_list;
  *count = used;
  nxmutex_unlock(&g_provider_lock);
  return provider_result(OS_OK);
}

os_result os_typed_clock_boot_apply_prepared(os_clock_prepared_plan *plan)
{
  struct os_typed_clock_boot_plan *owned = NULL;
  const os_clock_provider_ops *ops;
  os_result rc;
  uint32_t i;
  if (plan == NULL)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  for (i = 0; i < OS_CFG_PLATFORM_PREPARED_PLANS; i++)
    {
      if (g_clock_boot_plans[i].used && g_clock_boot_plans[i].plan == plan)
        {
          if (owned != NULL)
            {
              return provider_result(OS_CONFIG_CONFLICT);
            }

          owned = &g_clock_boot_plans[i];
        }
    }

  if (owned == NULL)
    {
      return provider_result(OS_NOT_FOUND);
    }

  if (!os_typed_resource_boot_clock_scope_active() ||
      !os_typed_arch_critical_in_callback())
    {
      return provider_result(OS_INVALID_CONTEXT);
    }

  ops = owned->provider->ops;
  owned->attempted = true;
  rc = os_typed_resource_boot_clock_apply(owned->provider, owned->key,
                                          ops, plan);
  if (rc.code != OS_OK)
    {
      owned->cause = rc;
    }

  return rc;
}

os_result os_typed_clock_boot_observe(struct os_typed_clock_boot_plan *owned)
{
  const os_clock_switch_plan *goal;
  const os_clock_output_desc *outputs;
  os_result rc;
  uint32_t count;
  uint32_t i;
  if (!clock_boot_record(owned))
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  rc = os_platform_snapshot_get_clock_plan(owned->snapshot,
                                            owned->clock_node_id, &goal);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  rc = os_typed_config_snapshot_clock_outputs_get(owned->snapshot,
                                                   goal, &outputs, &count);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  if (count == 0)
    {
      return provider_result(OS_CONFIG_CONFLICT);
    }

  for (i = 0; i < count; i++)
    {
      bool ready = false;
      rc = provider_observe(owned->provider, owned->snapshot,
          (os_resource_key){OS_RESOURCE_CLOCK, outputs[i].output_id},
          true, &ready);
      if (rc.code != OS_OK || !ready)
        {
          return rc.code == OS_OK ? provider_result(OS_UNAVAILABLE) : rc;
        }
    }

  owned->observed_goal = true;
  return provider_result(OS_OK);
}

os_result os_typed_clock_boot_undo(struct os_typed_clock_boot_plan *owned)
{
  if (!clock_boot_record(owned))
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  /* There is no generic inverse of a reset-state clock plan.  A write means
   * Boot must retain the plan and use the product fatal/reset boundary. */
  return owned->attempted ?
      (os_result){OS_PARTIAL_FAILURE, OS_DOMAIN_PLATFORM,
                  OS_RESULT_CONTEXT_RETAINED, 0} :
      os_typed_clock_boot_release(owned);
}

os_result os_typed_clock_boot_release(struct os_typed_clock_boot_plan *owned)
{
  const os_clock_provider_ops *ops;
  os_typed_publication_frame *frame = NULL;
  os_result rc;
  if (!clock_boot_record(owned))
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  if (owned->attempted)
    {
      if (!owned->observed_goal)
        {
          return provider_result(OS_BUSY);
        }

      rc = os_typed_publication_acquire(&frame);
      if (rc.code != OS_OK ||
          os_typed_publication_snapshot(frame) != owned->snapshot)
        {
          if (rc.code == OS_OK)
            {
              release_observation_frame(frame);
            }

          return provider_result(OS_BUSY);
        }

      release_observation_frame(frame);
    }

  ops = owned->provider->ops;
  rc = ops->release_plan(owned->provider, owned->plan);
  if (rc.code != OS_OK)
    {
      owned->cleanup_error = rc;
      return rc;
    }

  os_typed_provider_stage_release(owned->provider);
  memset(owned, 0, sizeof(*owned));
  return provider_result(OS_OK);
}

static os_result clock_boot_each(os_registry_epoch_transition *transition,
    os_result (*step)(struct os_typed_clock_boot_plan *))
{
  os_result first = provider_result(OS_OK);
  uint32_t i;
  if (transition == NULL || step == NULL)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  for (i = 0; i < OS_CFG_PLATFORM_PREPARED_PLANS; i++)
    {
      os_result rc;
      if (!g_clock_boot_plans[i].used ||
          g_clock_boot_plans[i].transition != transition)
        {
          continue;
        }

      rc = step(&g_clock_boot_plans[i]);
      if (first.code == OS_OK && rc.code != OS_OK)
        {
          first = rc;
        }
    }

  return first;
}

os_result os_typed_clock_boot_observe_all(
    os_registry_epoch_transition *transition)
{
  return clock_boot_each(transition, os_typed_clock_boot_observe);
}

os_result os_typed_clock_boot_undo_all(
    os_registry_epoch_transition *transition)
{
  return clock_boot_each(transition, os_typed_clock_boot_undo);
}

os_result os_typed_clock_boot_release_all(
    os_registry_epoch_transition *transition)
{
  return clock_boot_each(transition, os_typed_clock_boot_release);
}

os_result os_typed_reset_boot_pulse(
    os_provider *provider, const os_platform_snapshot *snapshot,
    os_resource_key key, os_provider_transaction *transaction)
{
  const os_reset_descriptor *descriptor;
  const os_reset_provider_ops *ops;
  os_reset_capabilities caps;
  uint64_t duration;
  os_result rc;
  if (provider == NULL || snapshot == NULL ||
      key.kind != OS_RESOURCE_RESET || key.id == 0)
    {
      return provider_result(OS_INVALID_ARGUMENT);
    }

  rc = os_resource_transaction_validate_provider(transaction, provider,
      OS_RESOURCE_TX_BOOT_PULSE);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  rc = os_platform_snapshot_get_reset(snapshot, key.id, &descriptor);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  ops = provider->ops;
  memset(&caps, 0, sizeof(caps));
  caps.abi.abi_size = sizeof(caps);
  caps.abi.abi_major = 1;
  rc = ops->get_capabilities(provider, &caps);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  if ((descriptor->flags & OS_RESET_PULSE_SUPPORTED) == 0 ||
      !caps.can_pulse || ops->pulse == NULL ||
      caps.maximum_pulse_ns < caps.minimum_pulse_ns)
    {
      return provider_result(OS_UNSUPPORTED);
    }

  duration = descriptor->minimum_pulse_ns > caps.minimum_pulse_ns ?
             descriptor->minimum_pulse_ns : caps.minimum_pulse_ns;
  if (duration > caps.maximum_pulse_ns)
    {
      return provider_result(OS_CONFIG_CONFLICT);
    }

  return ops->pulse(provider, transaction, duration);
}
