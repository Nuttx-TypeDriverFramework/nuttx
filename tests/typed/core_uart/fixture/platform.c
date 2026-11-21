/* Test-only canonical image and compiled UART binding catalog. */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <nuttx/typed/bsp.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/uart.h>
#include "../../../../drivers/typed/config/internal.h"
#include "../../../../drivers/typed/config/config_coordinator.h"
#include "../../../../drivers/typed/core/internal.h"
#include "../../../../drivers/typed/core/registry_epoch.h"

#define N1_DEVICE_ID UINT64_C(1)
#define N1_DESCRIPTOR_ID 1u
#define N1_UART_BINDING 65540u
#define N1_DMA_GROUP 2u
#define N1_TRANSPORT_BINDING (OS_BINDING_SUBBINDING_BASE + \
    OS_FAMILY_UART * OS_BINDING_FAMILY_STRIDE + \
    OS_BINDING_TRANSPORT_POLICY_LOCAL_ID)
#define N1_PATH "/dev/uart-test"
#define N1_COMPAT "n1,soft-uart"
#define N1_ALIAS "/dev/console-test"
#define N1_CPU "n1,cpu"
#define N1_COMPAT_OFF sizeof(N1_PATH)
#define N1_ALIAS_OFF (N1_COMPAT_OFF + sizeof(N1_COMPAT))
#define N1_CPU_OFF (N1_ALIAS_OFF + sizeof(N1_ALIAS))
#define N1_STRING_BYTES (N1_CPU_OFF + sizeof(N1_CPU))
#define N1_OFF(member) ((uint32_t)offsetof(struct n1_image, member))
#define N1_STR(offset, literal) { N1_OFF(strings) + (offset), sizeof(literal) - 1u }
#define N1_RESULT(code) ((os_result){ (code), OS_DOMAIN_PLATFORM, 0, 0 })

struct n1_transport_bytes
{
  os_transport_policy_options root;
  os_transport_policy_entry entries[2];
};

struct n1_dma_route_bytes
{
  os_dma_route_options root;
  uint32_t channels[1];
};

struct n1_image
{
  os_platform_description root;
  os_platform_cpu cpu;
  os_platform_device device;
  os_platform_alias alias;
  os_platform_default defaults[2];
  os_platform_resource dma_resource;
  char strings[N1_STRING_BYTES];
  struct n1_transport_bytes transport;
  os_uart_default_options uart;
  struct n1_dma_route_bytes dma_route;
};

static const struct n1_image g_image =
{
  .root =
  {
    .abi = { sizeof(os_platform_description), 1u, 0u },
    .schema_id = 1u,
    .total_size = sizeof(struct n1_image),
    .product_id = N1_DEVICE_ID,
    .revision = 1u,
    .strings = { N1_OFF(strings), N1_STRING_BYTES },
    .cpus = { N1_OFF(cpu), 1u },
    .devices = { N1_OFF(device), 1u },
    .aliases = { N1_OFF(alias), 1u },
    .defaults = { N1_OFF(defaults), 2u },
    .resources = { N1_OFF(dma_resource), 1u },
    .option_bytes = { N1_OFF(transport),
                      N1_OFF(dma_route) + sizeof(struct n1_dma_route_bytes) -
                      N1_OFF(transport) }
  },
  .cpu =
  {
    .id = 1u, .cpu_index = 0u, .master_id = 1u, .enabled = 1u,
    .compatible = N1_STR(N1_CPU_OFF, N1_CPU)
  },
  .device =
  {
    .device_id = N1_DEVICE_ID,
    .path = N1_STR(0u, N1_PATH),
    .compatible = N1_STR(N1_COMPAT_OFF, N1_COMPAT),
    .family_id = OS_FAMILY_UART,
    .binding_id = N1_UART_BINDING,
    .binding_major = 1u,
    .enabled = 1u,
    .descriptor_id = N1_DESCRIPTOR_ID,
    .default_count = 2u
  },
  .alias = { .device_id = N1_DEVICE_ID,
             .path = N1_STR(N1_ALIAS_OFF, N1_ALIAS) },
  .defaults =
  {
    { N1_DEVICE_ID, OS_DEVICE_ROLE_PRIMARY, N1_TRANSPORT_BINDING,
      1u, 0u, N1_OFF(transport), sizeof(struct n1_transport_bytes), 0u },
    { N1_DEVICE_ID, OS_DEVICE_ROLE_PRIMARY, N1_UART_BINDING,
      1u, 0u, N1_OFF(uart), sizeof(os_uart_default_options), 0u }
  },
  .dma_resource =
  {
    .id = N1_DMA_GROUP,
    .kind = OS_RESOURCE_DMA_ROUTE,
    .provider_device_id = N1_DEVICE_ID,
    .option_binding_id = OS_BINDING_DMA_ROUTE,
    .option_major = 1u,
    .option_offset = N1_OFF(dma_route),
    .option_size = sizeof(struct n1_dma_route_bytes)
  },
  .strings = N1_PATH "\0" N1_COMPAT "\0" N1_ALIAS "\0" N1_CPU,
  .transport =
  {
    .root = { .abi = { sizeof(os_transport_policy_options), 1u, 0u },
              .entries_offset = sizeof(os_transport_policy_options),
              .entries_count = 2u },
    .entries =
    {
      { 0u, OS_TRANSPORT_DIRECTION_TX, OS_TRANSPORT_MODE_PIO,
        0u, 0u, 0u },
      { 0u, OS_TRANSPORT_DIRECTION_RX, OS_TRANSPORT_MODE_PIO,
        0u, 0u, 0u }
    }
  },
  .uart =
  {
    .abi = { sizeof(os_uart_default_options), 1u, 0u },
    .open =
    {
      .abi = { sizeof(os_uart_open_options), 1u, 0u },
      .rx_ring_bytes = 16u,
      .rx_chunk_bytes = 8u,
      .rx_profile =
      {
        .abi = { sizeof(os_uart_rx_profile), 1u, 0u },
        .mode = OS_UART_RX_DELIMITED_PACKET,
        .delimiter = OS_UART_DELIMITER_CR,
        .max_packet_bytes = 16u,
        .packet_pool_count = 2u
      }
    },
    .initial_line =
    {
      .abi = { sizeof(os_uart_config), 1u, 0u },
      .baudrate = 115200u,
      .data_bits = 8u,
      .parity = OS_UART_PARITY_NONE,
      .stop_half_bits = 2u
    }
  },
  .dma_route =
  {
    .root =
    {
      .abi = { sizeof(os_dma_route_options), 1u, 0u },
      .path_id = 17u,
      .channel_group = N1_DMA_GROUP,
      .master_id = 2u,
      .route_id = 41u,
      .direction_mask = 3u,
      .width_mask = 1u,
      .burst_bytes = 1u,
      .channel_ids_offset = sizeof(os_dma_route_options),
      .channel_ids_count = 1u
    },
    .channels = { 3u }
  }
};

const os_platform_description *const os_generated_platform_description =
    &g_image.root;

os_result os_platform_binding_get(uint32_t binding_id,
                                   os_platform_binding_entry *out)
{
  if (out == NULL || out->abi.abi_size < sizeof(*out) ||
      out->abi.abi_major != 1u)
    {
      return N1_RESULT(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  out->abi.abi_size = sizeof(*out);
  out->abi.abi_major = 1u;
  out->binding_id = binding_id;
  out->family_id = binding_id == OS_BINDING_DMA_ROUTE ? 0u : OS_FAMILY_UART;
  out->binding_major = 1u;
  out->option_kind = binding_id == OS_BINDING_DMA_ROUTE ?
      OS_OPTION_KIND_RESOURCE : OS_OPTION_KIND_DEVICE_DEFAULT;
  if (binding_id == N1_UART_BINDING)
    {
      out->record_size = sizeof(os_uart_default_options);
      out->record_alignment = _Alignof(os_uart_default_options);
    }
  else if (binding_id == N1_TRANSPORT_BINDING)
    {
      out->record_size = sizeof(os_transport_policy_options);
      out->record_alignment = _Alignof(os_transport_policy_options);
    }
  else if (binding_id == OS_BINDING_DMA_ROUTE)
    {
      out->record_size = sizeof(os_dma_route_options);
      out->record_alignment = _Alignof(os_dma_route_options);
    }
  else
    {
      return N1_RESULT(OS_NOT_FOUND);
    }

  return N1_RESULT(OS_OK);
}

os_result os_generated_platform_instances_register(
    const os_platform_snapshot *snapshot)
{
  const os_platform_resource *resources;
  const os_platform_dependency *dependencies;
  const os_platform_device *devices;
  const char *path;
  const char *const *aliases;
  uint32_t resource_count, dependency_count, device_count, alias_count;
  uint32_t rom_count;
  struct os_typed_registry_instance instance;
  os_result result = os_typed_config_snapshot_tables(snapshot,
      &resources, &resource_count, &dependencies, &dependency_count,
      &devices, &device_count);
  if (result.code != OS_OK || device_count != 1u ||
      devices[0].device_id != N1_DEVICE_ID || !devices[0].enabled)
    {
      return result.code == OS_OK ? N1_RESULT(OS_CONFIG_CONFLICT) : result;
    }

  result = os_typed_config_snapshot_string(snapshot, devices[0].path, &path);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_config_snapshot_alias_paths(snapshot, N1_DEVICE_ID,
      &aliases, &alias_count);
  if (result.code != OS_OK)
    {
      return result;
    }

  memset(&instance, 0, sizeof(instance));
  instance.device_id = N1_DEVICE_ID;
  instance.generation = 1u;
  instance.descriptor_id = N1_DESCRIPTOR_ID;
  instance.family_id = OS_FAMILY_UART;
  instance.binding_id = N1_UART_BINDING;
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

  return os_typed_registry_register_static(&instance, snapshot);
}

os_result os_generated_platform_registered_states(
    const os_platform_snapshot *snapshot, os_registry_publish_state *rows,
    uint32_t capacity, uint32_t *count)
{
  (void)snapshot;
  if (rows == NULL || count == NULL || capacity < 1u)
    {
      return N1_RESULT(OS_INVALID_ARGUMENT);
    }

  rows[0].device_id = N1_DEVICE_ID;
  rows[0].state = os_typed_registry_published_epoch() == 0 ?
                  OS_DEVICE_STATE_REGISTERED : OS_DEVICE_STATE_READY;
  rows[0].reserved = 0u;
  rows[0].reason = N1_RESULT(OS_OK);
  *count = 1u;
  return N1_RESULT(OS_OK);
}

extern os_result n1_register_boot_ops(void);
os_result os_generated_platform_boot(os_deadline deadline)
{
  os_platform_snapshot *snapshot = NULL;
  os_result result = os_platform_description_load_static(
      os_generated_platform_description,
      os_generated_platform_description->total_size, &snapshot);
  if (result.code != OS_OK)
    {
      fprintf(stderr, "N1 static load failed: %u/%u/%u\n",
              result.code, result.domain, result.detail);
      return result;
    }

  result = n1_register_boot_ops();
  if (result.code != OS_OK)
    {
      fprintf(stderr, "N1 BSP registration failed: %u/%u/%u\n",
              result.code, result.domain, result.detail);
    }
  if (result.code == OS_OK)
    {
      result = os_typed_config_boot_start(snapshot, deadline);
      if (result.code != OS_OK)
        {
          fprintf(stderr, "N1 Core boot failed: %u/%u/%u\n",
                  result.code, result.domain, result.detail);
        }
    }

  os_result released = os_platform_snapshot_release(snapshot);
  return result.code == OS_OK ? released : result;
}
