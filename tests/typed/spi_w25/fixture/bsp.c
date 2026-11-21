/* Test-only host BSP: observed writable image memory and one SPI controller. */
#include "../../core_uart/host_compat.h"
#include "../soft_spi_backend.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <nuttx/typed/bsp.h>
#include <nuttx/typed/memory.h>
#include <nuttx/typed/platform.h>

#define N1_MAX_IMAGE_REGIONS 16u
#define N1_RESULT(code) ((os_result){ (code), OS_DOMAIN_PLATFORM, 0, 0 })

static struct nspi_soft_spi g_soft_spi;
static os_memory_region_desc g_regions[N1_MAX_IMAGE_REGIONS];
static os_master_address_view g_views[N1_MAX_IMAGE_REGIONS];
static os_master_region_edge g_edges[N1_MAX_IMAGE_REGIONS];
static os_cpu_memory_snapshot g_cpu_state[N1_MAX_IMAGE_REGIONS];
static os_bus_master_desc g_master = { .id = 1u, .kind = OS_MASTER_CPU };
static uint32_t g_region_count;
static bool g_registered;

struct nspi_soft_spi *nspi_fixture_spi(void)
{
  return &g_soft_spi;
}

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
  out->masters = &g_master;
  out->master_count = 1u;
  out->views = g_views;
  out->view_count = g_region_count;
  out->edges = g_edges;
  out->edge_count = g_region_count;
  out->cpu_state = g_cpu_state;
  out->cpu_state_count = g_region_count;
  return N1_RESULT(OS_OK);
}

static os_result internal_memory(void *context)
{
  os_result result = context == &g_soft_spi ? observe_image_memory() :
                                                N1_RESULT(OS_CONFIG_CONFLICT);
  if (result.code != OS_OK)
    {
      fprintf(stderr, "N-SPI internal image observation failed: %u\n",
              result.code);
    }

  return result;
}

static os_result register_providers(void *context)
{
  return context == &g_soft_spi ? N1_RESULT(OS_OK) :
                                   N1_RESULT(OS_CONFIG_CONFLICT);
}

static os_result register_backends(void *context)
{
  os_result result = context == &g_soft_spi ?
      os_spi_backend_register(1u, &nspi_soft_spi_ops, context) :
      N1_RESULT(OS_CONFIG_CONFLICT);
  if (result.code != OS_OK)
    {
      fprintf(stderr, "N-SPI SPI backend registration failed: %u/%u/%u\n",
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

os_result nspi_register_boot_ops(void)
{
  if (g_registered)
    {
      return N1_RESULT(OS_CONFIG_CONFLICT);
    }

  nspi_soft_spi_init(&g_soft_spi, 1u);
  g_registered = true;
  return os_bsp_register_boot_ops(&g_boot_ops, &g_soft_spi);
}

void __attribute__((noreturn)) bsp_typed_fatal_memory_loss(
    os_backing_id backing_id, os_epoch epoch, uint32_t reason)
{
  fprintf(stderr, "N-SPI fatal boot: backing=%u epoch=%llu reason=%u\n",
          backing_id, (unsigned long long)epoch, reason);
  abort();
}

