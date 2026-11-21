/* Test-only canonical controller and two target instances. */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <nuttx/typed/bsp.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/spi.h>
#include <generated/typed/typed_source_projection.h>
#include "../../../../drivers/typed/config/internal.h"
#include "../../../../drivers/typed/config/config_coordinator.h"
#include "../../../../drivers/typed/core/internal.h"
#include "../../../../drivers/typed/core/registry_epoch.h"

#define SPI_CONTROLLER UINT64_C(1)
#define SPI_TARGET_A UINT64_C(2)
#define SPI_TARGET_B UINT64_C(3)
#define SPI_CONTROLLER_BINDING (OS_BINDING_FAMILY_BASE + OS_FAMILY_SPI)
#define SPI_TRANSPORT_BINDING (OS_BINDING_SUBBINDING_BASE + \
    OS_FAMILY_SPI * OS_BINDING_FAMILY_STRIDE + \
    OS_BINDING_TRANSPORT_POLICY_LOCAL_ID)
#define SPI_CONTROLLER_PATH "/dev/spi0"
#define SPI_TARGET_A_PATH "/dev/spi-target-a"
#define SPI_TARGET_B_PATH "/dev/spi-target-b"
#define SPI_COMPAT "test,soft-spi"
#define SPI_CPU "test,cpu"
#define STR_A sizeof(SPI_CONTROLLER_PATH)
#define STR_B (STR_A + sizeof(SPI_TARGET_A_PATH))
#define STR_C (STR_B + sizeof(SPI_TARGET_B_PATH))
#define STR_CPU (STR_C + sizeof(SPI_COMPAT))
#define SPI_STRING_BYTES (STR_CPU + sizeof(SPI_CPU))
#define OFF(member) ((uint32_t)offsetof(struct spi_image, member))
#define STR(offset, literal) { OFF(strings) + (offset), sizeof(literal) - 1u }
#define RESULT(code) ((os_result){ (code), OS_DOMAIN_PLATFORM, 0, 0 })

struct transport_bytes
{
  os_transport_policy_options root;
  os_transport_policy_entry entries[2];
};

struct spi_image
{
  os_platform_description root;
  os_platform_cpu cpu;
  os_platform_device devices[3];
  os_platform_default defaults[6];
  char strings[SPI_STRING_BYTES];
  struct transport_bytes transport[2];
  os_spi_config config[2];
  os_spi_target_connection connection[2];
};

#define PIO_TRANSPORT { \
  .root = { .abi = { sizeof(os_transport_policy_options), 1u, 0u }, \
            .entries_offset = sizeof(os_transport_policy_options), \
            .entries_count = 2u }, \
  .entries = { \
    { 0u, OS_TRANSPORT_DIRECTION_TX, OS_TRANSPORT_MODE_PIO, 0u, 0u, 0u }, \
    { 0u, OS_TRANSPORT_DIRECTION_RX, OS_TRANSPORT_MODE_PIO, 0u, 0u, 0u } \
  } \
}
#define SPI_CONFIG { \
  .abi = { sizeof(os_spi_config), 1u, 0u }, \
  .frequency_hz = 1000000u, .rate_goal_kind = OS_RATE_GOAL_EXACT, \
  .mode = OS_SPI_MODE_0, .word_bits = 8u, .bit_order = OS_SPI_MSB_FIRST \
}
#define SPI_CONNECTION(cs) { \
  .abi = { sizeof(os_spi_target_connection), 1u, 0u }, \
  .controller_device_id = SPI_CONTROLLER, .chip_select_id = (cs) \
}

static const struct spi_image g_image =
{
  .root =
  {
    .abi = { sizeof(os_platform_description), 1u, 0u },
    .schema_id = 1u,
    .total_size = sizeof(struct spi_image),
    .product_id = SPI_CONTROLLER,
    .revision = 1u,
    .strings = { OFF(strings), SPI_STRING_BYTES },
    .cpus = { OFF(cpu), 1u },
    .devices = { OFF(devices), 3u },
    .defaults = { OFF(defaults), 6u },
    .option_bytes = { OFF(transport),
        sizeof(((struct spi_image *)0)->transport) +
        sizeof(((struct spi_image *)0)->config) +
        sizeof(((struct spi_image *)0)->connection) }
  },
  .cpu = { .id = 1u, .cpu_index = 0u, .master_id = 1u, .enabled = 1u,
           .compatible = STR(STR_CPU, SPI_CPU) },
  .devices =
  {
    { .device_id = SPI_CONTROLLER, .path = STR(0u, SPI_CONTROLLER_PATH),
      .compatible = STR(STR_C, SPI_COMPAT), .family_id = OS_FAMILY_SPI,
      .binding_id = SPI_CONTROLLER_BINDING, .binding_major = 1u,
      .enabled = 1u, .descriptor_id = 1u },
    { .device_id = SPI_TARGET_A, .parent_device_id = SPI_CONTROLLER,
      .path = STR(STR_A, SPI_TARGET_A_PATH),
      .compatible = STR(STR_C, SPI_COMPAT), .family_id = OS_FAMILY_SPI,
      .binding_id = OS_BINDING_SPI_TARGET, .binding_major = 1u,
      .enabled = 1u, .descriptor_id = 2u, .default_count = 3u },
    { .device_id = SPI_TARGET_B, .parent_device_id = SPI_CONTROLLER,
      .path = STR(STR_B, SPI_TARGET_B_PATH),
      .compatible = STR(STR_C, SPI_COMPAT), .family_id = OS_FAMILY_SPI,
      .binding_id = OS_BINDING_SPI_TARGET, .binding_major = 1u,
      .enabled = 1u, .descriptor_id = 3u,
      .default_first = 3u, .default_count = 3u }
  },
  .defaults =
  {
    { SPI_TARGET_A, OS_DEVICE_ROLE_PRIMARY, SPI_TRANSPORT_BINDING,
      1u, 0u, OFF(transport[0]), sizeof(struct transport_bytes), 0u },
    { SPI_TARGET_A, OS_DEVICE_ROLE_PRIMARY, SPI_CONTROLLER_BINDING,
      1u, 0u, OFF(config[0]), sizeof(os_spi_config), 0u },
    { SPI_TARGET_A, OS_DEVICE_ROLE_PRIMARY, OS_BINDING_SPI_TARGET,
      1u, 0u, OFF(connection[0]), sizeof(os_spi_target_connection), 0u },
    { SPI_TARGET_B, OS_DEVICE_ROLE_PRIMARY, SPI_TRANSPORT_BINDING,
      1u, 0u, OFF(transport[1]), sizeof(struct transport_bytes), 0u },
    { SPI_TARGET_B, OS_DEVICE_ROLE_PRIMARY, SPI_CONTROLLER_BINDING,
      1u, 0u, OFF(config[1]), sizeof(os_spi_config), 0u },
    { SPI_TARGET_B, OS_DEVICE_ROLE_PRIMARY, OS_BINDING_SPI_TARGET,
      1u, 0u, OFF(connection[1]), sizeof(os_spi_target_connection), 0u }
  },
  .strings = SPI_CONTROLLER_PATH "\0" SPI_TARGET_A_PATH "\0"
             SPI_TARGET_B_PATH "\0" SPI_COMPAT "\0" SPI_CPU,
  .transport = { PIO_TRANSPORT, PIO_TRANSPORT },
  .config = { SPI_CONFIG, SPI_CONFIG },
  .connection = { SPI_CONNECTION(11u), SPI_CONNECTION(12u) }
};

const os_platform_description *const os_generated_platform_description =
    &g_image.root;

os_result nspi_fixture_config(os_spi_session *owner, os_spi_config *out)
{
  struct os_session_core *session;
  const os_platform_snapshot *snapshot;
  const void *view;
  os_typed_source_key key;
  os_epoch epoch;
  uint32_t default_index;
  uint32_t option_kind;
  uint32_t view_bytes;
  uint16_t major;
  uint16_t minor;
  os_result result;

  if (out == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  result = os_typed_view_session(owner, OS_FAMILY_SPI, &session);
  if (result.code == OS_OK)
    {
      result = os_typed_session_snapshot(session, &snapshot, &epoch);
    }

  if (result.code == OS_OK)
    {
      result = os_typed_generated_root_binding_info(
          SPI_CONTROLLER_BINDING, &option_kind, &major, &minor);
    }

  if (result.code == OS_OK)
    {
      result = os_typed_generated_default_root(
          SPI_CONTROLLER_BINDING, option_kind, &key);
    }

  if (result.code == OS_OK)
    {
      result = os_typed_config_snapshot_default_find(snapshot,
          os_typed_session_device_id(session), SPI_CONTROLLER_BINDING,
          OS_DEVICE_ROLE_PRIMARY, &default_index);
    }

  if (result.code == OS_OK)
    {
      result = os_typed_config_snapshot_typed_get(snapshot, default_index,
          SPI_CONTROLLER_BINDING, key, &view, &view_bytes);
    }

  if (result.code == OS_OK && (view_bytes != sizeof(*out) || epoch == 0))
    {
      result = RESULT(OS_CONFIG_CONFLICT);
    }

  if (result.code == OS_OK)
    {
      *out = *(const os_spi_config *)view;
    }

  return result;
}

os_result os_platform_binding_get(uint32_t binding_id,
                                   os_platform_binding_entry *out)
{
  if (out == NULL || out->abi.abi_size < sizeof(*out) ||
      out->abi.abi_major != 1u)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  out->abi.abi_size = sizeof(*out);
  out->abi.abi_major = 1u;
  out->binding_id = binding_id;
  out->family_id = OS_FAMILY_SPI;
  out->binding_major = 1u;
  out->option_kind = OS_OPTION_KIND_DEVICE_DEFAULT;
  if (binding_id == SPI_CONTROLLER_BINDING)
    {
      out->record_size = sizeof(os_spi_config);
      out->record_alignment = _Alignof(os_spi_config);
    }
  else if (binding_id == SPI_TRANSPORT_BINDING)
    {
      out->record_size = sizeof(os_transport_policy_options);
      out->record_alignment = _Alignof(os_transport_policy_options);
    }
  else if (binding_id == OS_BINDING_SPI_TARGET)
    {
      out->record_size = sizeof(os_spi_target_connection);
      out->record_alignment = _Alignof(os_spi_target_connection);
    }
  else
    {
      return RESULT(OS_NOT_FOUND);
    }

  return RESULT(OS_OK);
}

os_result os_generated_platform_instances_register(
    const os_platform_snapshot *snapshot)
{
  const os_platform_resource *resources;
  const os_platform_dependency *dependencies;
  const os_platform_device *devices;
  uint32_t rom_count;
  uint32_t resource_count, dependency_count, device_count;
  uint32_t i;
  os_result result = os_typed_config_snapshot_tables(snapshot,
      &resources, &resource_count, &dependencies, &dependency_count,
      &devices, &device_count);
  if (result.code != OS_OK || device_count != 3u)
    {
      return result.code == OS_OK ? RESULT(OS_CONFIG_CONFLICT) : result;
    }

  for (i = 0; i < 3u; i++)
    {
      struct os_typed_registry_instance instance;
      const char *path;
      const char *const *aliases;
      uint32_t alias_count;
      result = os_typed_config_snapshot_string(snapshot, devices[i].path,
                                                &path);
      if (result.code != OS_OK)
        {
          return result;
        }

      result = os_typed_config_snapshot_alias_paths(snapshot,
          devices[i].device_id, &aliases, &alias_count);
      if (result.code != OS_OK)
        {
          return result;
        }

      memset(&instance, 0, sizeof(instance));
      instance.device_id = devices[i].device_id;
      instance.parent_device_id = devices[i].parent_device_id;
      instance.generation = 1u;
      instance.descriptor_id = devices[i].descriptor_id;
      instance.family_id = OS_FAMILY_SPI;
      instance.binding_id = devices[i].binding_id;
      instance.role = OS_DEVICE_ROLE_PRIMARY;
      instance.state = OS_DEVICE_STATE_REGISTERED;
      instance.path = path;
      instance.aliases = aliases;
      instance.alias_count = alias_count;
      result = os_typed_config_snapshot_interfaces_get(snapshot,
          instance.descriptor_id, &instance.interfaces,
          &instance.interface_count, &instance.template_rows, &rom_count);
      if (result.code != OS_OK)
        {
          return result;
        }

      result = os_typed_registry_register_static(&instance, snapshot);
      if (result.code != OS_OK)
        {
          return result;
        }
    }

  return RESULT(OS_OK);
}

os_result os_generated_platform_registered_states(
    const os_platform_snapshot *snapshot, os_registry_publish_state *rows,
    uint32_t capacity, uint32_t *count)
{
  uint32_t i;
  (void)snapshot;
  if (rows == NULL || count == NULL || capacity < 3u)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  for (i = 0; i < 3u; i++)
    {
      rows[i].device_id = i + 1u;
      rows[i].state = os_typed_registry_published_epoch() == 0 ?
                      OS_DEVICE_STATE_REGISTERED :
                      (i == 2u ? OS_DEVICE_STATE_INITIALIZING :
                                 OS_DEVICE_STATE_READY);
      rows[i].reserved = 0u;
      rows[i].reason = RESULT(OS_OK);
    }

  *count = 3u;
  return RESULT(OS_OK);
}

extern os_result nspi_register_boot_ops(void);
os_result os_generated_platform_boot(os_deadline deadline)
{
  os_platform_snapshot *snapshot = NULL;
  os_result result = os_platform_description_load_static(
      os_generated_platform_description,
      os_generated_platform_description->total_size, &snapshot);
  if (result.code != OS_OK)
    {
      fprintf(stderr, "SPI static load failed: %u/%u/%u\n",
              result.code, result.domain, result.detail);
      return result;
    }

  result = nspi_register_boot_ops();
  if (result.code == OS_OK)
    {
      result = os_typed_config_boot_start(snapshot, deadline);
      if (result.code != OS_OK)
        {
          fprintf(stderr, "SPI Core boot failed: %u/%u/%u\n",
                  result.code, result.domain, result.detail);
        }
    }

  os_result released = os_platform_snapshot_release(snapshot);
  return result.code == OS_OK ? released : result;
}
