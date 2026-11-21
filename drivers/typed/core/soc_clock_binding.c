/* Ownership for compiled SoC clock decoders and deep-copied private payloads. */
#include <nuttx/typed/backend/soc_clock_binding.h>
#include <nuttx/typed/platform.h>
#include <nuttx/irq.h>
#include <nuttx/spinlock.h>
#include <generated/typed/product_profile.h>
#include <stdbool.h>
#include "soc_clock_binding_internal.h"
#include "internal.h"

#define RESULT(c) ((os_result){(c), OS_DOMAIN_PLATFORM, 0, 0})
#define NONZERO(n) ((n) == 0 ? 1 : (n))

struct decoder_slot
{
  uint32_t binding_id;
  uint16_t major;
  uint16_t minor;
  const os_soc_clock_binding_ops *ops;
  void *context;
};

struct os_clock_private_config
{
  uint32_t references;
  uint8_t state;
  bool orphan_fault;
  os_clock_private_config_info info;
  const struct decoder_slot *decoder;
  os_clock_private_payload *payload;
};

static struct decoder_slot g_decoders[NONZERO(OS_CFG_PLATFORM_CLOCK_BINDINGS)];
static struct os_clock_private_config
  g_configs[NONZERO(OS_CFG_PLATFORM_PRIVATE_CLOCK_CONFIGS)];
static spinlock_t g_binding_lock = SP_UNLOCKED;
static bool g_decoders_frozen;

os_result os_soc_clock_binding_register(uint32_t binding_id,
                                         uint16_t schema_major,
                                         uint16_t schema_minor,
                                         const os_soc_clock_binding_ops *ops,
                                         void *context)
{
  irqstate_t flags;
  uint32_t i;
  struct decoder_slot *slot = NULL;

  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if ((binding_id & UINT32_C(0x80000000)) == 0 || schema_major == 0 ||
      ops == NULL || ops->decode == NULL ||
      ops->destroy == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (ops->abi.abi_size < sizeof(*ops) || ops->abi.abi_major != 1)
    {
      return RESULT(OS_VERSION_MISMATCH);
    }

  flags = spin_lock_irqsave(&g_binding_lock);
  if (g_decoders_frozen)
    {
      spin_unlock_irqrestore(&g_binding_lock, flags);
      return RESULT(OS_BUSY);
    }

  for (i = 0; i < OS_CFG_PLATFORM_CLOCK_BINDINGS; i++)
    {
      if (g_decoders[i].binding_id == binding_id &&
          g_decoders[i].major == schema_major)
        {
          spin_unlock_irqrestore(&g_binding_lock, flags);
          return RESULT(OS_CONFIG_CONFLICT);
        }

      if (slot == NULL && g_decoders[i].binding_id == 0)
        {
          slot = &g_decoders[i];
        }
    }

  if (slot != NULL)
    {
      slot->binding_id = binding_id;
      slot->major = schema_major;
      slot->minor = schema_minor;
      slot->ops = ops;
      slot->context = context;
    }

  spin_unlock_irqrestore(&g_binding_lock, flags);
  return RESULT(slot == NULL ? OS_NO_MEMORY : OS_OK);
}

os_result os_clock_private_config_decode(
    const os_platform_binding_options *options,
    os_clock_private_config **out)
{
  os_platform_binding_identity identity;
  struct os_clock_private_config *config = NULL;
  const struct decoder_slot *decoder = NULL;
  bool known_binding = false;
  irqstate_t flags;
  os_result result;
  uint32_t i;

  if (out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (options == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  identity.abi.abi_size = sizeof(identity);
  identity.abi.abi_major = 1;
  identity.abi.abi_minor = 0;
  result = os_platform_binding_options_get_identity(options, &identity);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_binding_lock);
  g_decoders_frozen = true;
  for (i = 0; i < OS_CFG_PLATFORM_CLOCK_BINDINGS; i++)
    {
      if (g_decoders[i].binding_id == identity.binding_id)
        {
          known_binding = true;
          if (g_decoders[i].major == identity.schema_major &&
              g_decoders[i].minor >= identity.schema_minor)
            {
              decoder = &g_decoders[i];
              break;
            }
        }
    }

  if (decoder == NULL)
    {
      spin_unlock_irqrestore(&g_binding_lock, flags);
      return RESULT(known_binding ? OS_VERSION_MISMATCH : OS_UNSUPPORTED);
    }

  for (i = 0; i < OS_CFG_PLATFORM_PRIVATE_CLOCK_CONFIGS; i++)
    {
      if (g_configs[i].state == 0)
        {
          config = &g_configs[i];
          config->state = 1;
          config->references = 1;
          config->decoder = decoder;
          config->payload = NULL;
          config->orphan_fault = false;
          break;
        }
    }

  spin_unlock_irqrestore(&g_binding_lock, flags);
  if (config == NULL)
    {
      return RESULT(OS_NO_MEMORY);
    }

  config->info.abi.abi_size = sizeof(config->info);
  config->info.abi.abi_major = 1;
  config->info.abi.abi_minor = 0;
  config->info.binding_id = identity.binding_id;
  config->info.schema_major = identity.schema_major;
  config->info.schema_minor = identity.schema_minor;
  config->info.source_byte_length = identity.byte_length;
  config->info.source_default_index = identity.source_default_index;
  result = decoder->ops->decode(decoder->context, options,
                                 &config->payload);
  if (result.code != OS_OK || config->payload == NULL)
    {
      if (config->payload != NULL)
        {
          os_result cleanup = decoder->ops->destroy(decoder->context,
                                                      config->payload);
          if (cleanup.code != OS_OK)
            {
              flags = spin_lock_irqsave(&g_binding_lock);
              config->state = 2;
              config->orphan_fault = true;
              spin_unlock_irqrestore(&g_binding_lock, flags);
              os_typed_engine_notify();
              return cleanup;
            }
        }

      flags = spin_lock_irqsave(&g_binding_lock);
      config->state = 0;
      config->references = 0;
      config->payload = NULL;
      config->orphan_fault = false;
      spin_unlock_irqrestore(&g_binding_lock, flags);
      return result.code == OS_OK ? RESULT(OS_CONFIG_CONFLICT) : result;
    }

  flags = spin_lock_irqsave(&g_binding_lock);
  config->state = 2;
  spin_unlock_irqrestore(&g_binding_lock, flags);
  *out = config;
  return RESULT(OS_OK);
}

os_result os_clock_private_config_acquire(
    const os_clock_private_config *config, os_clock_private_config **out)
{
  irqstate_t flags;
  if (out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (config == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_binding_lock);
  if (config->state != 2 || config->orphan_fault ||
      config->references == UINT32_MAX)
    {
      spin_unlock_irqrestore(&g_binding_lock, flags);
      return RESULT(OS_BUSY);
    }

  ((os_clock_private_config *)config)->references++;
  *out = (os_clock_private_config *)config;
  spin_unlock_irqrestore(&g_binding_lock, flags);
  return RESULT(OS_OK);
}

os_result os_clock_private_config_get_info(
    const os_clock_private_config *config, os_clock_private_config_info *out)
{
  if (config == NULL || out == NULL || config->state != 2 ||
      config->orphan_fault)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return RESULT(OS_VERSION_MISMATCH);
    }

  *out = config->info;
  return RESULT(OS_OK);
}

os_result os_clock_private_config_get_payload(
    const os_clock_private_config *config, uint32_t expected_binding_id,
    const os_clock_private_payload **out)
{
  if (config == NULL || out == NULL || config->state != 2 ||
      config->orphan_fault)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (config->info.binding_id != expected_binding_id)
    {
      return RESULT(OS_TYPE_MISMATCH);
    }

  *out = config->payload;
  return RESULT(OS_OK);
}

os_result os_clock_private_config_release(os_clock_private_config *config)
{
  irqstate_t flags;
  os_result result;
  if (config == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_binding_lock);
  if (config->state != 2 || config->references == 0)
    {
      spin_unlock_irqrestore(&g_binding_lock, flags);
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (config->orphan_fault)
    {
      spin_unlock_irqrestore(&g_binding_lock, flags);
      return RESULT(OS_BUSY);
    }

  if (config->references > 1)
    {
      config->references--;
      spin_unlock_irqrestore(&g_binding_lock, flags);
      return RESULT(OS_OK);
    }

  config->state = 3;
  spin_unlock_irqrestore(&g_binding_lock, flags);
  result = config->decoder->ops->destroy(config->decoder->context,
                                          config->payload);
  flags = spin_lock_irqsave(&g_binding_lock);
  if (result.code == OS_OK)
    {
      config->references = 0;
      config->payload = NULL;
      config->orphan_fault = false;
      config->state = 0;
    }
  else
    {
      config->state = 2;
      config->orphan_fault = true;
      result.flags |= OS_RESULT_CONTEXT_RETAINED;
    }

  spin_unlock_irqrestore(&g_binding_lock, flags);
  if (result.code != OS_OK)
    {
      os_typed_engine_notify();
    }

  return result;
}

bool os_typed_clock_binding_fault_pending(os_deadline *next_due)
{
  irqstate_t flags;
  uint64_t now;
  uint32_t i;
  bool pending = false;

  if (next_due == NULL)
    {
      return false;
    }

  flags = spin_lock_irqsave(&g_binding_lock);
  for (i = 0; i < OS_CFG_PLATFORM_PRIVATE_CLOCK_CONFIGS; i++)
    {
      if (g_configs[i].orphan_fault && g_configs[i].state == 2 &&
          g_configs[i].references == 1)
        {
          pending = true;
          break;
        }
    }

  spin_unlock_irqrestore(&g_binding_lock, flags);
  if (pending)
    {
      now = os_typed_now_ns();
      next_due->monotonic_ns =
          now > UINT64_MAX - OS_CFG_DEVICE_MANAGEMENT_TIMEOUT_NS ?
          UINT64_MAX : now + OS_CFG_DEVICE_MANAGEMENT_TIMEOUT_NS;
    }

  return pending;
}

os_result os_typed_clock_binding_retry_faults(void)
{
  irqstate_t flags;
  uint32_t i;
  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  for (i = 0; i < OS_CFG_PLATFORM_PRIVATE_CLOCK_CONFIGS; i++)
    {
      struct os_clock_private_config *config = &g_configs[i];
      os_result result;
      flags = spin_lock_irqsave(&g_binding_lock);
      if (!config->orphan_fault || config->state != 2 ||
          config->references != 1)
        {
          spin_unlock_irqrestore(&g_binding_lock, flags);
          continue;
        }

      config->state = 3;
      spin_unlock_irqrestore(&g_binding_lock, flags);
      result = config->decoder->ops->destroy(config->decoder->context,
                                              config->payload);
      flags = spin_lock_irqsave(&g_binding_lock);
      if (result.code == OS_OK)
        {
          config->payload = NULL;
          config->references = 0;
          config->orphan_fault = false;
          config->state = 0;
        }
      else
        {
          config->state = 2;
        }

      spin_unlock_irqrestore(&g_binding_lock, flags);
      return result;
    }

  return RESULT(OS_OK);
}
