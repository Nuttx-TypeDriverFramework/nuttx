/* FMC controller records observe memory; only the loader publishes report RAM. */
#include "fmc_internal.h"
#include "fmc_layout.h"
#include "../core/internal.h"
#include "../config/internal.h"
#include "../platform/memory_internal.h"
#include "../platform/resource_internal.h"

#include <generated/typed/product_profile.h>
#include <nuttx/mutex.h>
#include <nuttx/irq.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <assert.h>

#define RESULT(c) ((os_result){(c), OS_DOMAIN_MEMORY, 0, 0})
#define NONZERO(n) ((n) == 0 ? 1 : (n))

_Static_assert(sizeof(os_fmc_caps) == 44,
                       "D2 FMC caps ABI size");
_Static_assert(offsetof(os_fmc_caps,
    refresh_counter_min_cycles) == 32, "D2 refresh min offset");
_Static_assert(offsetof(os_fmc_caps,
    refresh_counter_max_cycles) == 36, "D2 refresh max offset");
_Static_assert(offsetof(os_fmc_caps,
    refresh_fixed_latency_cycles) == 40, "D2 refresh fixed offset");
_Static_assert(sizeof(os_fmc_target_desc) == 160,
                       "FMC target layout");
_Static_assert(sizeof(os_fmc_register_plan) == 208,
                       "FMC plan layout");

static mutex_t g_fmc_lock = NXMUTEX_INITIALIZER;

static void fmc_lock_nofail(void)
{
  int lock_result;
  do
    {
      lock_result = nxmutex_lock(&g_fmc_lock);
    }
  while (lock_result == -EINTR);

  if (lock_result < 0)
    {
      PANIC();
    }
}
static struct fmc_controller g_controllers[NONZERO(OS_CFG_FMC_CONTROLLERS)];
static struct fmc_bank g_banks[NONZERO(OS_CFG_FMC_BANKS)];
static struct os_memory_domain
  g_domains[NONZERO(OS_CFG_FMC_OBSERVER_SESSIONS)];
static os_fmc_register_plan g_plans[NONZERO(OS_CFG_FMC_BANKS)];
static os_fmc_init_command g_command;
static bool g_plan_busy;

static struct fmc_controller *controller_for(os_descriptor_id descriptor,
                                              uint64_t generation)
{
  uint32_t i;
  for (i = 0; i < OS_CFG_FMC_CONTROLLERS; i++)
    {
      if (g_controllers[i].used &&
          g_controllers[i].descriptor == descriptor &&
          g_controllers[i].generation == generation)
        {
          return &g_controllers[i];
        }
    }

  return NULL;
}

static struct fmc_controller *controller_for_epoch(
    os_descriptor_id descriptor, os_epoch epoch)
{
  uint32_t i;
  for (i = 0; i < OS_CFG_FMC_CONTROLLERS; i++)
    {
      if (g_controllers[i].used &&
          g_controllers[i].descriptor == descriptor &&
          g_controllers[i].epoch == epoch)
        {
          return &g_controllers[i];
        }
    }

  return NULL;
}

static struct fmc_bank *bank_for_target(os_device_id target,
                                        os_epoch epoch)
{
  uint32_t i;
  for (i = 0; i < OS_CFG_FMC_BANKS; i++)
    {
      if (g_banks[i].used && g_banks[i].target->target_device_id == target &&
          g_controllers[g_banks[i].controller_index].epoch == epoch)
        {
          return &g_banks[i];
        }
    }

  return NULL;
}

static const os_fmc_target_desc *targets(const os_fmc_options *options)
{
  return (const os_fmc_target_desc *)
      ((const uint8_t *)options + options->targets.offset);
}

os_result os_typed_fmc_controller_targets(
    os_descriptor_id descriptor, os_epoch epoch,
    const os_fmc_target_desc **out_targets, uint32_t *count)
{
  struct fmc_controller *controller;
  if (descriptor == 0 || epoch == 0 || out_targets == NULL ||
      count == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  fmc_lock_nofail();
  controller = controller_for_epoch(descriptor, epoch);
  if (controller == NULL || controller->options == NULL ||
      controller->bank_count == 0 || controller->retiring)
    {
      nxmutex_unlock(&g_fmc_lock);
      return RESULT(OS_UNAVAILABLE);
    }

  *out_targets = targets(controller->options);
  *count = controller->bank_count;
  nxmutex_unlock(&g_fmc_lock);
  return RESULT(OS_OK);
}

static const os_sdram_timing *sdram_timings(const os_fmc_options *options)
{
  return (const os_sdram_timing *)
      ((const uint8_t *)options + options->sdram_timings.offset);
}

static const os_fmc_async_timing *async_timings(const os_fmc_options *options)
{
  return (const os_fmc_async_timing *)
      ((const uint8_t *)options + options->async_timings.offset);
}

static const os_fmc_init_sequence *sequences(const os_fmc_options *options)
{
  return (const os_fmc_init_sequence *)
      ((const uint8_t *)options + options->sequences.offset);
}

static const os_fmc_init_command *commands(const os_fmc_options *options)
{
  return (const os_fmc_init_command *)
      ((const uint8_t *)options + options->commands.offset);
}

static os_result validate_commands(const struct fmc_controller *controller)
{
  const os_fmc_options *options = controller->options;
  const os_fmc_target_desc *items = targets(options);
  const os_fmc_init_sequence *seqs = sequences(options);
  const os_fmc_init_command *cmds = commands(options);
  uint32_t selected_mask = 0;
  uint32_t i;
  uint32_t j;
  uint32_t k;

  for (i = 0; i < controller->bank_count; i++)
    {
      if (items[i].bank_id >= 32)
        {
          if (seqs[items[i].initialization_sequence_index].command_count != 0)
            {
              return RESULT(OS_CONFIG_CONFLICT);
            }

          continue;
        }

      selected_mask |= UINT32_C(1) << items[i].bank_id;
    }

  for (i = 0; i < options->sequences.count; i++)
    {
      const os_fmc_init_sequence *seq = &seqs[i];
      for (j = 0; j < seq->command_count; j++)
        {
          const os_fmc_init_command *cmd =
              &cmds[seq->first_command + j];
          if (cmd->opcode < OS_FMC_INIT_CLOCK_ENABLE ||
              cmd->opcode > OS_FMC_INIT_WAIT_READY ||
              (cmd->bank_mask & ~selected_mask) != 0 ||
              (cmd->bank_mask == 0 &&
               cmd->opcode != OS_FMC_INIT_DELAY) ||
              (cmd->opcode == OS_FMC_INIT_AUTO_REFRESH &&
               cmd->count == 0) ||
              (cmd->opcode != OS_FMC_INIT_LOAD_MODE &&
               cmd->mode != 0) ||
              (cmd->opcode != OS_FMC_INIT_AUTO_REFRESH &&
               cmd->opcode != OS_FMC_INIT_SET_REFRESH &&
               cmd->count != 0))
            {
              return RESULT(OS_CONFIG_CONFLICT);
            }

          if (cmd->opcode <= OS_FMC_INIT_SET_REFRESH)
            {
              for (k = 0; k < controller->bank_count; k++)
                {
                  if (items[k].bank_id < 32 &&
                      (cmd->bank_mask &
                       (UINT32_C(1) << items[k].bank_id)) != 0 &&
                      items[k].kind != OS_FMC_SDRAM)
                    {
                      return RESULT(OS_CONFIG_CONFLICT);
                    }
                }
            }
        }
    }

  for (i = 0; i < controller->bank_count; i++)
    {
      const os_fmc_target_desc *target = &items[i];
      const os_fmc_init_sequence *seq =
          &seqs[target->initialization_sequence_index];
      uint32_t stage = 0;
      uint64_t delay_ns = 0;
      if (target->kind != OS_FMC_SDRAM)
        {
          continue;
        }

      if (target->bank_id >= 32)
        {
          return RESULT(OS_CONFIG_CONFLICT);
        }

      uint32_t bit = UINT32_C(1) << target->bank_id;

      for (j = 0; j < seq->command_count; j++)
        {
          const os_fmc_init_command *cmd =
              &cmds[seq->first_command + j];
          if ((cmd->bank_mask & bit) == 0 &&
              !(cmd->opcode == OS_FMC_INIT_DELAY &&
                cmd->bank_mask == 0))
            {
              continue;
            }

          if (cmd->opcode == OS_FMC_INIT_DELAY)
            {
              if (stage == 1)
                {
                  if (delay_ns > UINT64_MAX - cmd->minimum_delay_ns)
                    {
                      return RESULT(OS_CONFIG_CONFLICT);
                    }

                  delay_ns += cmd->minimum_delay_ns;
                }

              continue;
            }

          if (cmd->opcode == OS_FMC_INIT_CLOCK_ENABLE && stage == 0)
            {
              stage = 1;
              delay_ns = cmd->minimum_delay_ns;
            }
          else if (cmd->opcode == OS_FMC_INIT_PRECHARGE_ALL &&
                   stage == 1 && delay_ns >= target->power_up_delay_ns)
            {
              stage = 2;
            }
          else if (cmd->opcode == OS_FMC_INIT_AUTO_REFRESH && stage == 2)
            {
              stage = 3;
            }
          else if (cmd->opcode == OS_FMC_INIT_LOAD_MODE && stage == 3 &&
                   cmd->mode == target->sdram_mode_register)
            {
              stage = 4;
            }
          else if (cmd->opcode == OS_FMC_INIT_SET_REFRESH && stage == 4 &&
                   cmd->count == g_plans[i].refresh_cycles)
            {
              stage = 5;
            }
          else
            {
              return RESULT(OS_CONFIG_CONFLICT);
            }
        }

      if (stage != 5)
        {
          return RESULT(OS_CONFIG_CONFLICT);
        }
    }

  return RESULT(OS_OK);
}

static os_result execute_commands(struct fmc_controller *controller,
                                   os_deadline deadline)
{
  const os_fmc_options *options = controller->options;
  const os_fmc_target_desc *items = targets(options);
  const os_fmc_init_sequence *seqs = sequences(options);
  const os_fmc_init_command *cmds = commands(options);
  uint32_t i;
  uint32_t j;
  uint32_t k;
  for (i = 0; i < controller->bank_count; i++)
    {
      const os_fmc_init_sequence *seq;
      for (k = 0; k < i; k++)
        {
          if (items[k].initialization_sequence_index ==
              items[i].initialization_sequence_index)
            {
              break;
            }
        }

      if (k != i)
        {
          continue;
        }

      seq = &seqs[items[i].initialization_sequence_index];
      for (j = 0; j < seq->command_count; j++)
        {
          const os_fmc_init_command *command =
              &cmds[seq->first_command + j];
          os_result result;
          g_command = *command;
          result = controller->ops->execute_init(
              controller->context, controller->device, &g_command,
              deadline);
          if (result.code != OS_OK)
            {
              return result;
            }

          fmc_lock_nofail();
          for (k = 0; k < controller->bank_count; k++)
            {
              if (items[k].initialization_sequence_index ==
                  items[i].initialization_sequence_index)
                {
                  g_banks[controller->bank_first + k].command_cursor =
                      seq->first_command + j + 1;
                }
            }

          nxmutex_unlock(&g_fmc_lock);
        }
    }

  return RESULT(OS_OK);
}

static os_result resources_ready(const os_fmc_target_desc *items,
                                  uint32_t count, os_epoch epoch)
{
  uint32_t i;
  for (i = 0; i < count; i++)
    {
      const os_resource_key keys[3] =
      {
        {OS_RESOURCE_CLOCK, items[i].clock_resource_id},
        {OS_RESOURCE_PIN_STATE, items[i].pin_group_id},
        {OS_RESOURCE_POWER, items[i].power_resource_id}
      };
      uint32_t j;
      for (j = 0; j < 3; j++)
        {
          bool active;
          os_result result;
          if (keys[j].id == 0)
            {
              continue;
            }

          /* BootReady owns an unpublished group on the same transition.
           * The private scope proves its RUN claim and actual provider
           * Observe; the public active graph remains BootOnly. */
          result = os_typed_resource_boot_fmc_provider_ready(keys[j],
                                                               epoch);
          if (result.code == OS_INVALID_CONTEXT)
            {
              result = os_resource_graph_has_active_epoch(keys[j], epoch,
                                                           &active);
              if (result.code == OS_OK && !active)
                {
                  result = RESULT(OS_UNAVAILABLE);
                }
            }

          if (result.code != OS_OK)
            {
              return result;
            }
        }
    }

  return RESULT(OS_OK);
}

os_result os_typed_fmc_initialize(os_descriptor_id descriptor,
                                   os_epoch epoch,
                                   uint64_t observed_clock_hz,
                                   os_deadline deadline)
{
  struct fmc_controller *controller;
  const os_fmc_target_desc *items;
  const os_sdram_timing *sdram;
  const os_fmc_async_timing *async_timing;
  os_result result;
  uint32_t i;
  bool hardware_attempted = false;

  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (descriptor == 0 || epoch == 0 || observed_clock_hz == 0)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  fmc_lock_nofail();
  controller = controller_for_epoch(descriptor, epoch);
  if (controller == NULL || controller->ops == NULL ||
      controller->bank_count == 0)
    {
      nxmutex_unlock(&g_fmc_lock);
      return RESULT(OS_UNAVAILABLE);
    }

  if (g_plan_busy || controller->initializing || controller->retiring)
    {
      nxmutex_unlock(&g_fmc_lock);
      return RESULT(OS_BUSY);
    }

  for (i = 0; i < controller->bank_count; i++)
    {
      const struct fmc_bank *bank =
          &g_banks[controller->bank_first + i];
      if ((bank->state.state >= OS_MEM_DOMAIN_READY &&
           bank->state.state <= OS_MEM_SELF_REFRESH) ||
          bank->state.allocator_eligible != 0)
        {
          nxmutex_unlock(&g_fmc_lock);
          return RESULT(OS_BUSY);
        }
    }

  g_plan_busy = true;
  controller->initializing = true;
  nxmutex_unlock(&g_fmc_lock);

  items = targets(controller->options);
  result = resources_ready(items, controller->bank_count, epoch);
  if (result.code != OS_OK)
    {
      goto init_done;
    }

  sdram = sdram_timings(controller->options);
  async_timing = async_timings(controller->options);
  for (i = 0; i < controller->bank_count; i++)
    {
      const os_fmc_target_desc *target = &items[i];
      result = os_fmc_solve_plan(
          target,
          target->kind == OS_FMC_SDRAM ?
              &sdram[target->timing_index] : NULL,
          target->kind == OS_FMC_SDRAM ? NULL :
              &async_timing[target->timing_index],
          observed_clock_hz, &controller->caps, &g_plans[i]);
      if (result.code != OS_OK)
        {
          goto init_done;
        }
    }

  result = os_fmc_merge_shared_plans(&controller->caps, g_plans,
                                      controller->bank_count);
  if (result.code != OS_OK)
    {
      goto init_done;
    }

  result = validate_commands(controller);
  if (result.code != OS_OK)
    {
      goto init_done;
    }

  hardware_attempted = true;
  result = controller->ops->configure(controller->context,
                                      controller->device, g_plans,
                                      controller->bank_count);
  if (result.code != OS_OK)
    {
      if (result.code == OS_CONFIG_CONFLICT)
        {
          /* SoC configure promises zero writes for plan precheck conflict. */
          hardware_attempted = false;
        }

      goto init_done;
    }

  fmc_lock_nofail();
  for (i = 0; i < controller->bank_count; i++)
    {
      g_banks[controller->bank_first + i].state.state = OS_MEM_CONFIGURED;
    }

  nxmutex_unlock(&g_fmc_lock);
  result = execute_commands(controller, deadline);
  if (result.code != OS_OK)
    {
      goto init_done;
    }

  fmc_lock_nofail();
  for (i = 0; i < controller->bank_count; i++)
    {
      g_banks[controller->bank_first + i].state.state = OS_MEM_INITIALIZED;
    }

  nxmutex_unlock(&g_fmc_lock);

  for (i = 0; i < controller->bank_count; i++)
    {
      os_memory_state actual;
      const os_fmc_target_desc *target = &items[i];
      if (target->kind != OS_FMC_SDRAM &&
          target->kind != OS_FMC_SRAM)
        {
          continue;
        }

      memset(&actual, 0, sizeof(actual));
      actual.abi.abi_size = sizeof(actual);
      actual.abi.abi_major = 1;
      result = controller->ops->get_actual_state(controller->context,
                         target->target_device_id, &actual);
      if (result.code != OS_OK ||
          actual.abi.abi_size < sizeof(actual) ||
          actual.abi.abi_major != 1 ||
          actual.state != OS_MEM_DOMAIN_READY ||
          actual.last_status.code != OS_OK ||
          actual.actual_clock_hz != observed_clock_hz)
        {
          if (result.code == OS_OK)
            {
              result = RESULT(OS_IO_ERROR);
            }

          goto init_done;
        }
    }

  fmc_lock_nofail();
  for (i = 0; i < controller->bank_count; i++)
    {
      struct fmc_bank *bank = &g_banks[controller->bank_first + i];
      bank->state.actual_clock_hz = observed_clock_hz;
      bank->state.last_status = RESULT(OS_OK);
      if (bank->target->kind == OS_FMC_SDRAM ||
          bank->target->kind == OS_FMC_SRAM)
        {
          bank->state.state = OS_MEM_DOMAIN_READY;
        }
      else
        {
          bank->state.state = OS_MEM_INITIALIZED;
        }
    }

  nxmutex_unlock(&g_fmc_lock);
  result = RESULT(OS_OK);

init_done:
  fmc_lock_nofail();
  if (result.code != OS_OK)
    {
      for (i = 0; i < controller->bank_count; i++)
        {
          struct fmc_bank *bank = &g_banks[controller->bank_first + i];
          bank->state.state = OS_MEM_UNAVAILABLE;
          bank->state.allocator_eligible = 0;
          bank->state.last_status = result;
        }
    }

  controller->initializing = false;
  g_plan_busy = false;
  nxmutex_unlock(&g_fmc_lock);
  if (result.code != OS_OK && hardware_attempted)
    {
      result.flags |= OS_RESULT_CONTEXT_RETAINED;
    }

  return result;
}

os_result os_typed_fmc_controller_attach(
    os_descriptor_id descriptor, const os_fmc_options *options,
    uint32_t byte_length,
    const os_platform_snapshot *snapshot)
{
  struct fmc_controller *controller = NULL;
  const os_fmc_target_desc *items;
  struct os_typed_registration_info info;
  os_result result;
  const os_platform_snapshot *pinned;
  uint32_t i;
  uint32_t j;
  uint32_t first = UINT32_MAX;

  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (descriptor == 0 || options == NULL || snapshot == NULL ||
      byte_length != options->total_bytes)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  result = os_fmc_validate_options(options, byte_length);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_registry_registration_info(descriptor, &info);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (info.snapshot != snapshot || info.descriptor_id != descriptor ||
      info.device_id == 0 || info.generation == 0 ||
      info.family_id != OS_FAMILY_FMC ||
      info.role != OS_DEVICE_ROLE_PRIMARY)
    {
      return RESULT(OS_TYPE_MISMATCH);
    }

  items = targets(options);
  for (i = 0; i < options->targets.count; i++)
    {
      if (items[i].controller_device_id != info.device_id)
        {
          return RESULT(OS_CONFIG_CONFLICT);
        }
    }

  result = os_typed_snapshot_pin_span(options, byte_length, &pinned);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (pinned != snapshot)
    {
      if (os_platform_snapshot_release(
              (os_platform_snapshot *)pinned).code != OS_OK)
        {
          PANIC();
        }

      return RESULT(OS_CONFIG_CONFLICT);
    }

  fmc_lock_nofail();
  if (controller_for(descriptor, info.generation) != NULL)
    {
      result = RESULT(OS_CONFIG_CONFLICT);
      goto fail_locked;
    }

  for (i = 0; i < options->targets.count; i++)
    {
      for (j = 0; j < OS_CFG_FMC_BANKS; j++)
        {
          if (g_banks[j].used &&
              (g_banks[j].target->target_device_id ==
                   items[i].target_device_id ||
               (items[i].backing_id != 0 &&
                g_banks[j].target->backing_id == items[i].backing_id)))
            {
              result = RESULT(OS_CONFIG_CONFLICT);
              goto fail_locked;
            }
        }
    }

  for (i = 0; i < OS_CFG_FMC_CONTROLLERS; i++)
    {
      if (!g_controllers[i].used)
        {
          controller = &g_controllers[i];
          break;
        }
    }

  if (controller == NULL || options->targets.count > OS_CFG_FMC_BANKS)
    {
      result = RESULT(OS_NO_MEMORY);
      goto fail_locked;
    }

  for (i = 0; i < OS_CFG_FMC_BANKS; i++)
    {
      if (!g_banks[i].used)
        {
          if (first == UINT32_MAX)
            {
              first = i;
            }

          if (i - first + 1 == options->targets.count)
            {
              break;
            }
        }
      else
        {
          first = UINT32_MAX;
        }
    }

  if (options->targets.count != 0 &&
      (first == UINT32_MAX || i == OS_CFG_FMC_BANKS))
    {
      result = RESULT(OS_NO_MEMORY);
      goto fail_locked;
    }

  if (options->targets.count == 0)
    {
      first = 0;
    }

  memset(controller, 0, sizeof(*controller));
  controller->used = true;
  controller->descriptor = descriptor;
  controller->device = info.device_id;
  controller->generation = info.generation;
  controller->epoch = 0;
  controller->snapshot = pinned;
  controller->options = options;
  controller->option_bytes = byte_length;
  controller->bank_first = first;
  controller->bank_count = options->targets.count;
  for (j = 0; j < options->targets.count; j++)
    {
      struct fmc_bank *bank = &g_banks[first + j];
      memset(bank, 0, sizeof(*bank));
      bank->used = true;
      bank->controller_index = (uint32_t)(controller - g_controllers);
      bank->target = &items[j];
      bank->state.abi.abi_size = sizeof(bank->state);
      bank->state.abi.abi_major = 1;
      bank->state.abi.abi_minor = 0;
      bank->state.state = OS_MEM_DESCRIBED;
      bank->state.last_status = RESULT(OS_UNAVAILABLE);
    }

  nxmutex_unlock(&g_fmc_lock);
  return RESULT(OS_OK);

fail_locked:
  nxmutex_unlock(&g_fmc_lock);
  if (os_platform_snapshot_release(
          (os_platform_snapshot *)pinned).code != OS_OK)
    {
      PANIC();
    }

  return result;
}

static os_result fmc_open_core(void *context,
                               struct os_session_core *session,
                               const os_device_open_options *options)
{
  struct fmc_controller *controller = context;
  (void)session;
  (void)options;
  return controller != NULL && controller->used &&
         controller->ops != NULL ? RESULT(OS_OK) :
                                   RESULT(OS_UNAVAILABLE);
}

static os_result fmc_stop_request(void *context, os_request_id marker)
{
  (void)context;
  (void)marker;
  /* FMC observation has no Request-producing operation. */
  return RESULT(OS_NOT_FOUND);
}

static os_result fmc_close_core(void *context,
                                struct os_session_core *session)
{
  (void)context;
  (void)session;
  /* Closing an observer never powers off shared system RAM. */
  return RESULT(OS_OK);
}

static os_result fmc_retire_core(void *context,
                                 os_descriptor_id descriptor,
                                 os_epoch epoch)
{
  struct fmc_controller *controller = context;
  const os_platform_snapshot *snapshot;
  os_result result;
  uint32_t i;
  if (controller == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  fmc_lock_nofail();
  /* Core invokes retire only for the final frame referencing this backend
   * context.  Later same-context publications can advance the frame epoch
   * without changing this physical controller's last observed epoch. */
  if (!controller->used || controller->descriptor != descriptor ||
      (epoch == 0 ? controller->epoch != 0 :
       controller->epoch == 0 || controller->epoch > epoch) ||
      controller->initializing ||
      controller->registering || controller->retiring || g_plan_busy)
    {
      nxmutex_unlock(&g_fmc_lock);
      return RESULT(OS_BUSY);
    }

  for (i = 0; i < OS_CFG_FMC_OBSERVER_SESSIONS; i++)
    {
      if (g_domains[i].used &&
          g_banks[g_domains[i].bank_index].controller_index ==
              (uint32_t)(controller - g_controllers))
        {
          nxmutex_unlock(&g_fmc_lock);
          return RESULT(OS_BUSY);
        }
    }

  controller->retiring = true;
  snapshot = controller->snapshot;
  nxmutex_unlock(&g_fmc_lock);
  result = os_platform_snapshot_release((os_platform_snapshot *)snapshot);
  if (result.code != OS_OK)
    {
      fmc_lock_nofail();
      controller->retiring = false;
      nxmutex_unlock(&g_fmc_lock);
      return result;
    }

  fmc_lock_nofail();
  for (i = 0; i < controller->bank_count; i++)
    {
      memset(&g_banks[controller->bank_first + i], 0,
             sizeof(g_banks[0]));
    }

  memset(controller, 0, sizeof(*controller));
  nxmutex_unlock(&g_fmc_lock);
  return RESULT(OS_OK);
}

os_result os_typed_fmc_controller_discard(os_descriptor_id descriptor)
{
  struct fmc_controller *controller;
  if (descriptor == 0)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  fmc_lock_nofail();
  controller = controller_for_epoch(descriptor, 0);
  if (controller == NULL)
    {
      nxmutex_unlock(&g_fmc_lock);
      return RESULT(OS_NOT_FOUND);
    }

  if (controller->ops != NULL || controller->registering)
    {
      nxmutex_unlock(&g_fmc_lock);
      return RESULT(OS_BUSY);
    }

  nxmutex_unlock(&g_fmc_lock);
  return fmc_retire_core(controller, descriptor, 0);
}

/* Core has already committed the frame and proved this backend context is
 * still bound to the same descriptor/generation.  Existing observer tokens
 * keep their bank/report pins; this scalar is for subsequent operations. */
static void fmc_publication_committed(void *context,
                                      os_descriptor_id descriptor,
                                      uint64_t generation, os_epoch epoch)
{
  struct fmc_controller *controller = context;
  if (controller == NULL || descriptor == 0 || generation == 0 ||
      epoch == 0)
    {
      PANIC();
    }

  fmc_lock_nofail();
  if (!controller->used || controller->descriptor != descriptor ||
      controller->generation != generation || controller->retiring ||
      controller->epoch > epoch)
    {
      nxmutex_unlock(&g_fmc_lock);
      PANIC();
    }

  controller->epoch = epoch;
  nxmutex_unlock(&g_fmc_lock);
}

os_result os_fmc_backend_register(os_descriptor_id descriptor,
                                   const os_fmc_backend_ops *ops,
                                   void *context)
{
  struct fmc_controller *controller = NULL;
  struct os_typed_registration_info info;
  struct os_typed_backend backend;
  os_fmc_caps caps;
  os_result result;
  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (descriptor == 0 || ops == NULL || ops->describe == NULL ||
      ops->configure == NULL || ops->execute_init == NULL ||
      ops->get_actual_state == NULL ||
      ((ops->enter_self_refresh == NULL) !=
       (ops->leave_self_refresh == NULL)))
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (ops->abi.abi_size < sizeof(*ops) || ops->abi.abi_major != 1)
    {
      return RESULT(OS_VERSION_MISMATCH);
    }

  result = os_typed_registry_registration_info(descriptor, &info);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (info.descriptor_id != descriptor || info.device_id == 0 ||
      info.generation == 0 || info.family_id != OS_FAMILY_FMC ||
      info.role != OS_DEVICE_ROLE_PRIMARY)
    {
      return RESULT(OS_TYPE_MISMATCH);
    }

  fmc_lock_nofail();
  controller = controller_for(descriptor, info.generation);
  if (controller == NULL || controller->snapshot != info.snapshot ||
      controller->device != info.device_id || controller->epoch != 0)
    {
      nxmutex_unlock(&g_fmc_lock);
      return RESULT(OS_NOT_FOUND);
    }

  if (controller->ops != NULL || controller->registering)
    {
      nxmutex_unlock(&g_fmc_lock);
      return RESULT(OS_CONFIG_CONFLICT);
    }

  controller->registering = true;
  nxmutex_unlock(&g_fmc_lock);

  memset(&caps, 0, sizeof(caps));
  caps.abi.abi_size = sizeof(caps);
  caps.abi.abi_major = 1;
  result = ops->describe(context, info.device_id, &caps);
  if (result.code == OS_OK)
    {
      result = os_fmc_validate_caps(&caps);
    }

  if (result.code == OS_OK &&
      (caps.maximum_banks < controller->bank_count ||
       (caps.supports_runtime_retention != 0 &&
        (ops->enter_self_refresh == NULL ||
         ops->leave_self_refresh == NULL)) ||
       (caps.supports_runtime_retention == 0 &&
        ops->enter_self_refresh != NULL)))
    {
      result = RESULT(OS_CONFIG_CONFLICT);
    }

  if (result.code == OS_OK)
    {
      memset(&backend, 0, sizeof(backend));
      backend.descriptor_id = descriptor;
      backend.epoch = 0;
      backend.family_id = OS_FAMILY_FMC;
      backend.binding_id = info.binding_id;
      backend.role = info.role;
      backend.context = controller;
      backend.open = fmc_open_core;
      backend.request_stop = fmc_stop_request;
      backend.close = fmc_close_core;
      backend.retire = fmc_retire_core;
      backend.publication_committed = fmc_publication_committed;
      result = os_typed_backend_register(&backend);
    }

  fmc_lock_nofail();
  controller->registering = false;
  if (result.code == OS_OK)
    {
      controller->ops = ops;
      controller->context = context;
      controller->caps = caps;
    }

  nxmutex_unlock(&g_fmc_lock);
  return result;
}

static os_result session_controller(os_fmc_session *fmc,
                                     struct os_session_core **out_session,
                                     struct fmc_controller **out_controller,
                                     struct os_control_call_guard **out_guard)
{
  const struct os_typed_backend *backend;
  os_result result = os_typed_view_session(fmc, OS_FAMILY_FMC,
                                            out_session);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_session_control_enter(*out_session, out_guard);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_session_backend(*out_session, OS_FAMILY_FMC,
                                     &backend);
  if (result.code != OS_OK)
    {
      os_session_control_leave(*out_guard);
      return result;
    }

  *out_controller = backend->context;
  if (*out_controller == NULL || !(*out_controller)->used)
    {
      os_session_control_leave(*out_guard);
      return RESULT(OS_UNAVAILABLE);
    }

  return RESULT(OS_OK);
}

os_result os_fmc_open(const char *path, os_fmc_session **out)
{
  os_device_open_options options;
  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (out == NULL || path == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  memset(&options, 0, sizeof(options));
  options.abi.abi_size = sizeof(options);
  options.abi.abi_major = 1;
  options.flags = OS_OPEN_SHARED;
  return os_typed_view_open_path(path, OS_FAMILY_FMC, &options,
                                  (void **)out);
}

os_result os_fmc_close(os_fmc_session *fmc, os_deadline deadline)
{
  return os_typed_view_close(fmc, deadline);
}

os_result os_fmc_release(os_fmc_session *fmc)
{
  return os_typed_view_release(fmc);
}

os_result os_fmc_get_caps(os_fmc_session *fmc, os_fmc_caps *out)
{
  struct os_session_core *session;
  struct fmc_controller *controller;
  struct os_control_call_guard *guard;
  os_result result;
  if (up_interrupt_context())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return RESULT(OS_VERSION_MISMATCH);
    }

  result = session_controller(fmc, &session, &controller, &guard);
  if (result.code == OS_OK)
    {
      *out = controller->caps;
      os_session_control_leave(guard);
    }

  return result;
}

os_result os_fmc_get_banks(os_fmc_session *fmc, os_fmc_bank_info *items,
                            uint32_t capacity, uint32_t *out_count)
{
  struct os_session_core *session;
  struct fmc_controller *controller;
  struct os_control_call_guard *guard;
  os_result result;
  uint32_t i;
  if (up_interrupt_context())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (out_count == NULL || (capacity != 0 && items == NULL))
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  result = session_controller(fmc, &session, &controller, &guard);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (capacity < controller->bank_count)
    {
      *out_count = controller->bank_count;
      os_session_control_leave(guard);
      return RESULT(OS_NO_MEMORY);
    }

  *out_count = controller->bank_count;
  for (i = 0; i < controller->bank_count; i++)
    {
      if (items[i].abi.abi_size < sizeof(items[i]) ||
          items[i].abi.abi_major != 1)
        {
          os_session_control_leave(guard);
          return RESULT(OS_VERSION_MISMATCH);
        }
    }

  for (i = 0; i < controller->bank_count; i++)
    {
      const os_fmc_target_desc *target =
          g_banks[controller->bank_first + i].target;
      items[i].abi.abi_size = sizeof(items[i]);
      items[i].abi.abi_major = 1;
      items[i].abi.abi_minor = 0;
      items[i].bank_id = target->bank_id;
      items[i].target_kind = target->kind;
      items[i].target_id = target->target_device_id;
      items[i].backing_id = target->backing_id;
      items[i].mapped_base = target->geometry.mapped_base;
      items[i].capacity_bytes = target->geometry.capacity_bytes;
    }

  os_session_control_leave(guard);
  return RESULT(OS_OK);
}

os_result os_fmc_get_bank(os_fmc_session *fmc, uint32_t bank_id,
                           os_device_id *out)
{
  struct os_session_core *session;
  struct fmc_controller *controller;
  struct os_control_call_guard *guard;
  os_result result;
  uint32_t i;
  if (up_interrupt_context())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  result = session_controller(fmc, &session, &controller, &guard);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = RESULT(OS_NOT_FOUND);
  for (i = 0; i < controller->bank_count; i++)
    {
      const os_fmc_target_desc *target =
          g_banks[controller->bank_first + i].target;
      if (target->bank_id == bank_id)
        {
          *out = target->target_device_id;
          result = RESULT(OS_OK);
          break;
        }
    }

  os_session_control_leave(guard);
  return result;
}

os_result os_memory_domain_open(os_device_id target,
                                 os_memory_domain **out)
{
  os_platform_report *report;
  os_platform_report_view view;
  os_epoch epoch;
  uint64_t generation;
  struct fmc_bank *bank;
  os_result result;
  uint32_t i;
  bool reported = false;
  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (target == 0)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  result = os_platform_report_acquire(&report);
  if (result.code != OS_OK)
    {
      return result;
    }

  view.abi.abi_size = sizeof(view);
  view.abi.abi_major = 1;
  view.abi.abi_minor = 0;
  result = os_platform_report_get_view(report, &view, &epoch);
  if (result.code == OS_OK)
    {
      result = os_typed_registry_current_generation(target, epoch,
                                                     &generation);
    }

  if (result.code != OS_OK)
    {
      if (os_platform_report_release(report).code != OS_OK)
        {
          PANIC();
        }

      return result;
    }

  fmc_lock_nofail();
  bank = bank_for_target(target, epoch);
  if (bank == NULL)
    {
      result = RESULT(OS_NOT_FOUND);
      goto domain_fail;
    }

  if (bank->target->kind != OS_FMC_SDRAM &&
      bank->target->kind != OS_FMC_SRAM)
    {
      result = RESULT(OS_TYPE_MISMATCH);
      goto domain_fail;
    }

  for (i = 0; i < view.region_count; i++)
    {
      if (view.regions[i].id == bank->target->backing_id &&
          view.regions[i].physical_base ==
              bank->target->geometry.mapped_base &&
          view.regions[i].length ==
              bank->target->geometry.capacity_bytes)
        {
          reported = true;
          break;
        }
    }

  if (!reported)
    {
      result = RESULT(OS_UNAVAILABLE);
      goto domain_fail;
    }

  for (i = 0; i < OS_CFG_FMC_OBSERVER_SESSIONS; i++)
    {
      if (!g_domains[i].used)
        {
          g_domains[i].used = true;
          g_domains[i].closed = false;
          g_domains[i].bank_index = (uint32_t)(bank - g_banks);
          g_domains[i].report = report;
          *out = &g_domains[i];
          break;
        }
    }

  result = *out == NULL ? RESULT(OS_NO_MEMORY) : RESULT(OS_OK);
domain_fail:
  nxmutex_unlock(&g_fmc_lock);
  if (result.code != OS_OK)
    {
      if (os_platform_report_release(report).code != OS_OK)
        {
          PANIC();
        }
    }

  return result;
}

os_result os_memory_domain_close(os_memory_domain *memory,
                                  os_deadline deadline)
{
  (void)deadline;
  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (memory == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  fmc_lock_nofail();
  if (!memory->used)
    {
      nxmutex_unlock(&g_fmc_lock);
      return RESULT(OS_INVALID_ARGUMENT);
    }

  memory->closed = true;
  nxmutex_unlock(&g_fmc_lock);
  return RESULT(OS_OK);
}

os_result os_memory_domain_release(os_memory_domain *memory)
{
  os_platform_report *report;
  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (memory == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  fmc_lock_nofail();
  if (!memory->used || !memory->closed)
    {
      nxmutex_unlock(&g_fmc_lock);
      return RESULT(OS_BUSY);
    }

  report = memory->report;
  memory->used = false;
  memory->report = NULL;
  nxmutex_unlock(&g_fmc_lock);
  if (os_platform_report_release(report).code != OS_OK)
    {
      PANIC();
    }

  return RESULT(OS_OK);
}

os_result os_memory_domain_get_geometry(os_memory_domain *memory,
                                         os_memory_geometry *out)
{
  if (up_interrupt_context())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (memory == NULL || out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return RESULT(OS_VERSION_MISMATCH);
    }

  fmc_lock_nofail();
  if (!memory->used || memory->closed)
    {
      nxmutex_unlock(&g_fmc_lock);
      return RESULT(OS_BUSY);
    }

  *out = g_banks[memory->bank_index].target->geometry;
  nxmutex_unlock(&g_fmc_lock);
  return RESULT(OS_OK);
}

os_result os_memory_domain_query_retention(
    os_memory_domain *memory, os_memory_retention_caps *out)
{
  struct fmc_bank *bank;
  struct fmc_controller *controller;
  bool safe_hook;
  if (up_interrupt_context())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (memory == NULL || out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return RESULT(OS_VERSION_MISMATCH);
    }

  fmc_lock_nofail();
  if (!memory->used || memory->closed)
    {
      nxmutex_unlock(&g_fmc_lock);
      return RESULT(OS_BUSY);
    }

  bank = &g_banks[memory->bank_index];
  controller = &g_controllers[bank->controller_index];
  safe_hook = os_typed_arch_critical_available();
  out->abi.abi_size = sizeof(*out);
  out->abi.abi_major = 1;
  out->abi.abi_minor = 0;
  out->supports_self_refresh =
      controller->caps.supports_runtime_retention;
  out->supports_retention =
      controller->caps.supports_runtime_retention && safe_hook;
  out->runtime_timing_change = out->supports_retention;
  out->internal_execution_hook = safe_hook;
  nxmutex_unlock(&g_fmc_lock);
  return RESULT(OS_OK);
}

os_result os_memory_domain_get_state(os_memory_domain *memory,
                                      os_memory_state *out)
{
  struct fmc_bank *bank;
  struct fmc_controller *controller;
  os_memory_state actual;
  os_result result;
  if (up_interrupt_context())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (memory == NULL || out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return RESULT(OS_VERSION_MISMATCH);
    }

  fmc_lock_nofail();
  if (!memory->used || memory->closed)
    {
      nxmutex_unlock(&g_fmc_lock);
      return RESULT(OS_BUSY);
    }

  bank = &g_banks[memory->bank_index];
  controller = &g_controllers[bank->controller_index];
  if (controller->ops == NULL)
    {
      nxmutex_unlock(&g_fmc_lock);
      return RESULT(OS_UNAVAILABLE);
    }

  actual.abi.abi_size = sizeof(actual);
  actual.abi.abi_major = 1;
  actual.abi.abi_minor = 0;
  nxmutex_unlock(&g_fmc_lock);
  result = controller->ops->get_actual_state(controller->context,
                         bank->target->target_device_id, &actual);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (actual.abi.abi_size < sizeof(actual) ||
      actual.abi.abi_major != 1 ||
      actual.state < OS_MEM_DESCRIBED ||
      actual.state > OS_MEM_UNAVAILABLE)
    {
      return RESULT(OS_IO_ERROR);
    }

  fmc_lock_nofail();
  if (!memory->used || memory->closed)
    {
      nxmutex_unlock(&g_fmc_lock);
      return RESULT(OS_BUSY);
    }

  bank->state.actual_clock_hz = actual.actual_clock_hz;
  bank->state.last_status = actual.last_status;
  if (actual.state == OS_MEM_DOMAIN_READY &&
      bank->state.state >= OS_MEM_PUBLISHED &&
      bank->state.state <= OS_MEM_ALLOCATOR_ELIGIBLE)
    {
      /* Physical Ready does not undo a committed OS publication. */
    }
  else
    {
      bank->state.state = actual.state;
      bank->state.allocator_eligible = 0;
    }

  *out = bank->state;
  nxmutex_unlock(&g_fmc_lock);
  return RESULT(OS_OK);
}

os_result os_typed_fmc_report_published(os_epoch epoch)
{
  os_platform_report *report;
  os_platform_report_view view;
  os_epoch report_epoch;
  os_result result;
  uint32_t i;
  uint32_t j;
  if (epoch == 0)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  result = os_platform_report_acquire(&report);
  if (result.code != OS_OK)
    {
      return result;
    }

  view.abi.abi_size = sizeof(view);
  view.abi.abi_major = 1;
  view.abi.abi_minor = 0;
  result = os_platform_report_get_view(report, &view, &report_epoch);
  if (result.code != OS_OK || report_epoch != epoch)
    {
      if (os_platform_report_release(report).code != OS_OK)
        {
          PANIC();
        }

      return result.code == OS_OK ? RESULT(OS_BUSY) : result;
    }

  /* A registered controller is a physical descriptor+generation object.
   * The new frame supplies its execution epoch only after Core Commit. */
  for (i = 0; i < OS_CFG_FMC_CONTROLLERS; i++)
    {
      os_descriptor_id descriptor;
      os_device_id device;
      os_device_id active_device;
      os_epoch active_epoch;
      os_family_id family;
      uint32_t binding;
      uint32_t role;
      uint64_t generation;
      uint64_t active_generation;
      fmc_lock_nofail();
      if (!g_controllers[i].used)
        {
          nxmutex_unlock(&g_fmc_lock);
          continue;
        }

      descriptor = g_controllers[i].descriptor;
      device = g_controllers[i].device;
      generation = g_controllers[i].generation;
      nxmutex_unlock(&g_fmc_lock);
      result = os_typed_registry_binding_info(descriptor,
          &active_device, &active_epoch, &family, &binding, &role,
          &active_generation);
      if (result.code != OS_OK || active_epoch != epoch ||
          active_device != device || active_generation != generation ||
          family != OS_FAMILY_FMC || role != OS_DEVICE_ROLE_PRIMARY)
        {
          continue;
        }

      fmc_lock_nofail();
      if (g_controllers[i].used &&
          g_controllers[i].descriptor == descriptor &&
          g_controllers[i].generation == generation)
        {
          g_controllers[i].epoch = epoch;
        }

      nxmutex_unlock(&g_fmc_lock);
    }

  fmc_lock_nofail();
  for (i = 0; i < OS_CFG_FMC_BANKS; i++)
    {
      struct fmc_bank *bank = &g_banks[i];
      bool found = false;
      if (!bank->used ||
          g_controllers[bank->controller_index].epoch != epoch ||
          (bank->target->kind != OS_FMC_SDRAM &&
           bank->target->kind != OS_FMC_SRAM))
        {
          continue;
        }

      for (j = 0; j < view.region_count; j++)
        {
          if (view.regions[j].id == bank->target->backing_id)
            {
              break;
            }
        }

      if (j == view.region_count ||
          view.regions[j].readiness != OS_MEMORY_READY)
        {
          continue; /* BootOnly still records this backing NotReady. */
        }

      if (bank->state.state != OS_MEM_DOMAIN_READY &&
          bank->state.state != OS_MEM_PUBLISHED &&
          bank->state.state != OS_MEM_ALLOCATOR_ELIGIBLE)
        {
          result = RESULT(OS_UNAVAILABLE);
          goto published_done;
        }

      for (j = 0; j < view.region_count; j++)
        {
          const os_memory_region_desc *region = &view.regions[j];
          if (region->id == bank->target->backing_id &&
              region->physical_base ==
                  bank->target->geometry.mapped_base &&
              region->length ==
                  bank->target->geometry.capacity_bytes &&
              region->readiness == OS_MEMORY_READY)
            {
              found = true;
              break;
            }
        }

      if (!found)
        {
          result = RESULT(OS_CONFIG_CONFLICT);
          goto published_done;
        }
    }

  for (i = 0; i < OS_CFG_FMC_BANKS; i++)
    {
      struct fmc_bank *bank = &g_banks[i];
      if (!bank->used ||
          g_controllers[bank->controller_index].epoch != epoch ||
          (bank->target->kind != OS_FMC_SDRAM &&
           bank->target->kind != OS_FMC_SRAM))
        {
          continue;
        }

      for (j = 0; j < view.region_count; j++)
        {
          if (view.regions[j].id == bank->target->backing_id &&
              view.regions[j].readiness == OS_MEMORY_READY)
            {
              bank->state.report_epoch = epoch;
              bank->state.allocator_eligible =
                  view.regions[j].allocator_eligible;
              bank->state.state = bank->state.allocator_eligible != 0 ?
                  OS_MEM_ALLOCATOR_ELIGIBLE : OS_MEM_PUBLISHED;
              bank->state.last_status = RESULT(OS_OK);
              break;
            }
        }
    }

  result = RESULT(OS_OK);
published_done:
  nxmutex_unlock(&g_fmc_lock);
  if (os_platform_report_release(report).code != OS_OK)
    {
      PANIC();
    }

  return result;
}
