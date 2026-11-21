/* Test-only host BSP: observed writable image memory and one software UART. */
#include "../host_compat.h"
#include "../soft_uart_backend.h"

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <nuttx/typed/bsp.h>
#include <nuttx/typed/backend/dma-route.h>
#include <nuttx/typed/memory.h>
#include <nuttx/typed/platform.h>

#define N1_MAX_IMAGE_REGIONS 16u
#define N1_DMA_GROUP 2u
#define N1_RESULT(code) ((os_result){ (code), OS_DOMAIN_PLATFORM, 0, 0 })

static struct n1_soft_uart g_soft_uart;
static struct
{
  bool reserved;
  bool idle;
  uint32_t reserve_count;
  uint32_t release_count;
} g_dma_route;
static os_memory_region_desc g_regions[N1_MAX_IMAGE_REGIONS];
static os_master_address_view g_views[N1_MAX_IMAGE_REGIONS + 1u];
static os_master_region_edge g_edges[N1_MAX_IMAGE_REGIONS + 1u];
static os_cpu_memory_snapshot g_cpu_state[N1_MAX_IMAGE_REGIONS];
static os_bus_master_desc g_masters[2] =
{
  { .id = 1u, .kind = OS_MASTER_CPU },
  { .id = 2u, .kind = OS_MASTER_DMA }
};
static const os_transport_path_desc g_dma_path =
{
  .id = 17u,
  .device_id = 1u,
  .master_id = 2u,
  .direction_mask = 3u,
  .width_mask = 1u,
  .address_alignment = 1u,
  .length_granule = 1u,
  .maximum_bytes = 64u,
  .burst_bytes = 1u,
  .route_id = 41u,
  .channel_group_id = N1_DMA_GROUP
};
static uint32_t g_region_count;
static bool g_registered;

struct n1_soft_uart *n1_fixture_uart(void)
{
  return &g_soft_uart;
}

void n1_fixture_dma_set_idle(bool idle)
{
  g_dma_route.idle = idle;
}

uint32_t n1_fixture_dma_reserve_count(void)
{
  return g_dma_route.reserve_count;
}

uint32_t n1_fixture_dma_release_count(void)
{
  return g_dma_route.release_count;
}

static os_result dma_reserve(void *context,
    const os_dma_route_options *selected, uint32_t constraint_index,
    os_epoch epoch, os_dma_channel_info *out_info, void **out_token)
{
  const uint32_t *channels;
  if (context != &g_dma_route || selected == NULL || out_info == NULL ||
      out_token == NULL || constraint_index != 0u || epoch == 0 ||
      selected->channel_group != N1_DMA_GROUP ||
      selected->path_id != 17u || selected->master_id != 2u ||
      selected->route_id != 41u || selected->channel_ids_count != 1u ||
      selected->channel_ids_offset != sizeof(*selected))
    {
      return N1_RESULT(OS_CONFIG_CONFLICT);
    }

  channels = (const uint32_t *)((const uint8_t *)selected +
                                selected->channel_ids_offset);
  if (channels[0] != 3u)
    {
      return N1_RESULT(OS_CONFIG_CONFLICT);
    }

  if (g_dma_route.reserved)
    {
      return N1_RESULT(OS_BUSY);
    }

  memset(out_info, 0, sizeof(*out_info));
  out_info->abi.abi_size = sizeof(*out_info);
  out_info->abi.abi_major = 1u;
  out_info->epoch = epoch;
  out_info->channel_group = selected->channel_group;
  out_info->channel_id = channels[0];
  out_info->master_id = selected->master_id;
  out_info->path_id = selected->path_id;
  out_info->route_id = selected->route_id;
  out_info->reservation_id = selected->reservation_id;
  *out_token = &g_dma_route;
  g_dma_route.reserved = true;
  g_dma_route.idle = false;
  g_dma_route.reserve_count++;
  return N1_RESULT(OS_OK);
}

static os_result dma_observe_idle(void *context, void *token, bool *out_idle)
{
  if (context != &g_dma_route || token != &g_dma_route ||
      out_idle == NULL || !g_dma_route.reserved)
    {
      return N1_RESULT(OS_INVALID_ARGUMENT);
    }

  *out_idle = g_dma_route.idle;
  return N1_RESULT(OS_OK);
}

static os_result dma_release(void *context, void *token)
{
  if (context != &g_dma_route || token != &g_dma_route ||
      !g_dma_route.reserved || !g_dma_route.idle)
    {
      return N1_RESULT(OS_BUSY);
    }

  g_dma_route.reserved = false;
  g_dma_route.release_count++;
  return N1_RESULT(OS_OK);
}

static const os_dma_route_backend_ops g_dma_route_ops =
{
  .abi = { sizeof(os_dma_route_backend_ops), 1u, 0u },
  .reserve = dma_reserve,
  .observe_idle = dma_observe_idle,
  .release = dma_release
};

os_result os_typed_current_cpu_master_id(os_master_id *out)
{
  if (out == NULL)
    {
      return N1_RESULT(OS_INVALID_ARGUMENT);
    }

  *out = 1u;
  return N1_RESULT(OS_OK);
}

static bool writable(DWORD protection)
{
  if ((protection & PAGE_GUARD) != 0)
    {
      return false;
    }

  protection &= 0xffu;
  return protection == PAGE_READWRITE || protection == PAGE_WRITECOPY ||
         protection == PAGE_EXECUTE_READWRITE ||
         protection == PAGE_EXECUTE_WRITECOPY;
}

static os_result add_writable_region(uint64_t base, uint64_t length,
                                     uint32_t *count)
{
  uint32_t index = *count;
  if (base > UINT64_MAX - length)
    {
      return N1_RESULT(OS_NO_MEMORY);
    }

  if (index != 0 &&
      g_views[index - 1].address_base + g_views[index - 1].length == base)
    {
      g_regions[index - 1].length += length;
      g_views[index - 1].length += length;
      g_cpu_state[index - 1].length += length;
      return N1_RESULT(OS_OK);
    }

  if (index == N1_MAX_IMAGE_REGIONS)
    {
      return N1_RESULT(OS_NO_MEMORY);
    }

  g_regions[index] = (os_memory_region_desc)
    { index + 1u, OS_MEMORY_RAM, base, length, 0u,
      OS_MEMORY_READY, 0u, 0u };
  g_views[index] = (os_master_address_view)
    { index + 1u, index + 1u, 1u, 0u, base, length };
  g_edges[index] = (os_master_region_edge)
    { 1u, index + 1u, OS_MEM_READ | OS_MEM_WRITE, 1u };
  g_cpu_state[index] = (os_cpu_memory_snapshot)
    { 1u, index + 1u, 0u, length,
      OS_MEM_READ | OS_MEM_WRITE, OS_CACHE_NONE, 0u, 0u, 0u, 0u };
  *count = index + 1u;
  return N1_RESULT(OS_OK);
}

static os_result observe_image_memory(void)
{
  HMODULE module = GetModuleHandleW(NULL);
  IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)module;
  IMAGE_NT_HEADERS *nt;
  uintptr_t cursor;
  uintptr_t end;
  ULONG_PTR stack_low;
  ULONG_PTR stack_high;
  uint32_t count = 0;
  if (module == NULL || dos->e_magic != IMAGE_DOS_SIGNATURE)
    {
      return N1_RESULT(OS_UNAVAILABLE);
    }

  nt = (IMAGE_NT_HEADERS *)((uint8_t *)module + dos->e_lfanew);
  if (nt->Signature != IMAGE_NT_SIGNATURE)
    {
      return N1_RESULT(OS_UNAVAILABLE);
    }

  cursor = (uintptr_t)module;
  end = cursor + nt->OptionalHeader.SizeOfImage;
  while (cursor < end)
    {
      MEMORY_BASIC_INFORMATION info;
      uintptr_t next;
      if (VirtualQuery((const void *)cursor, &info, sizeof(info)) == 0 ||
          info.RegionSize == 0)
        {
          return N1_RESULT(OS_UNAVAILABLE);
        }

      next = (uintptr_t)info.BaseAddress + info.RegionSize;
      if (next <= cursor)
        {
          return N1_RESULT(OS_CONFIG_CONFLICT);
        }

      if (info.State == MEM_COMMIT && writable(info.Protect) &&
          (uintptr_t)info.BaseAddress >= (uintptr_t)module &&
          (uintptr_t)info.BaseAddress < end)
        {
          os_result result = add_writable_region(
              (uintptr_t)info.BaseAddress, info.RegionSize, &count);
          if (result.code != OS_OK)
            {
              return result;
            }
        }

      cursor = next;
    }

  GetCurrentThreadStackLimits(&stack_low, &stack_high);
  for (cursor = (uintptr_t)stack_low; cursor < (uintptr_t)stack_high; )
    {
      MEMORY_BASIC_INFORMATION info;
      uintptr_t next;
      if (VirtualQuery((const void *)cursor, &info, sizeof(info)) == 0 ||
          info.RegionSize == 0)
        {
          return N1_RESULT(OS_UNAVAILABLE);
        }

      next = (uintptr_t)info.BaseAddress + info.RegionSize;
      if (next <= cursor)
        {
          return N1_RESULT(OS_CONFIG_CONFLICT);
        }

      if (info.State == MEM_COMMIT && writable(info.Protect))
        {
          os_result result = add_writable_region(
              (uintptr_t)info.BaseAddress, info.RegionSize, &count);
          if (result.code != OS_OK)
            {
              return result;
            }
        }

      cursor = next;
    }

  if (count == 0)
    {
      return N1_RESULT(OS_UNAVAILABLE);
    }

  g_views[count] = (os_master_address_view)
    { count + 1u, g_regions[0].id, 2u, 0u,
      g_regions[0].physical_base, g_regions[0].length };
  g_edges[count] = (os_master_region_edge)
    { 2u, count + 1u, OS_MEM_READ | OS_MEM_WRITE, 1u };
  g_region_count = count;
  return N1_RESULT(OS_OK);
}

os_result bsp_collect_platform_report(uint32_t boot_stage,
                                      os_platform_report_view *out)
{
  os_result result;
  if (out == NULL || (boot_stage != OS_BOOT_STAGE_SAFE_INTERNAL &&
                      boot_stage != OS_BOOT_STAGE_CORE_CLOCKS &&
                      boot_stage != OS_BOOT_STAGE_EXTERNAL_MEMORY))
    {
      return N1_RESULT(OS_INVALID_ARGUMENT);
    }

  result = observe_image_memory();
  if (result.code != OS_OK)
    {
      return result;
    }

  memset(out, 0, sizeof(*out));
  out->abi.abi_size = sizeof(*out);
  out->abi.abi_major = 1u;
  out->schema_major = 1u;
  out->platform_id = 1u;
  out->boot_stage = boot_stage;
  out->regions = g_regions;
  out->region_count = g_region_count;
  out->masters = g_masters;
  out->master_count = 2u;
  out->views = g_views;
  out->view_count = g_region_count + 1u;
  out->edges = g_edges;
  out->edge_count = g_region_count + 1u;
  out->cpu_state = g_cpu_state;
  out->cpu_state_count = g_region_count;
  out->paths = &g_dma_path;
  out->path_count = 1u;
  return N1_RESULT(OS_OK);
}

static os_result internal_memory(void *context)
{
  os_result result = context == &g_soft_uart ? observe_image_memory() :
                                                N1_RESULT(OS_CONFIG_CONFLICT);
  if (result.code != OS_OK)
    {
      fprintf(stderr, "N1 internal image observation failed: %u\n",
              result.code);
    }

  return result;
}

static os_result register_providers(void *context)
{
  if (context != &g_soft_uart)
    {
      return N1_RESULT(OS_CONFIG_CONFLICT);
    }

  return os_dma_route_provider_register(N1_DMA_GROUP, &g_dma_route_ops,
                                        &g_dma_route);
}

static os_result register_backends(void *context)
{
  os_result result = context == &g_soft_uart ?
      os_uart_backend_register(1u, &n1_soft_uart_ops, context) :
      N1_RESULT(OS_CONFIG_CONFLICT);
  if (result.code != OS_OK)
    {
      fprintf(stderr, "N1 UART backend registration failed: %u/%u/%u\n",
              result.code, result.domain, result.detail);
    }

  return result;
}

static const os_bsp_boot_ops g_boot_ops =
{
  .abi = { sizeof(os_bsp_boot_ops), 1u, 0u },
  .initialize_internal_memory = internal_memory,
  .register_providers = register_providers,
  .register_family_backends = register_backends
};

os_result n1_register_boot_ops(void)
{
  if (g_registered)
    {
      return N1_RESULT(OS_CONFIG_CONFLICT);
    }

  n1_soft_uart_init(&g_soft_uart, 1u);
  g_registered = true;
  return os_bsp_register_boot_ops(&g_boot_ops, &g_soft_uart);
}

void __attribute__((noreturn)) bsp_typed_fatal_memory_loss(
    os_backing_id backing_id, os_epoch epoch, uint32_t reason)
{
  fprintf(stderr, "N1 fatal boot: backing=%u epoch=%llu reason=%u\n",
          backing_id, (unsigned long long)epoch, reason);
  abort();
}
