#ifndef __DRIVERS_TYPED_PLATFORM_PLATFORM_INTERNAL_H
#define __DRIVERS_TYPED_PLATFORM_PLATFORM_INTERNAL_H

#include <nuttx/config.h>
#include <drivers/typed/core/internal.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define OS_DMA_MAX_MASTERS UINT8_C(64)

static inline os_result os_plat_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_PLATFORM, 0u, 0u);
}

uint32_t os_typed_dma_align_bytes(void);

/* Out-of-line checked validation & platform resolution helpers (defined in
 * platform/resolve_checked.c so minimal-link unit tests stubbing
 * os_platform_resolve_{alias,path} stay decoupled from platform/boot.c while
 * eliminating duplicate inlined prologue code across every driver family).
 */
os_result os_typed_validate_reg_dev(const struct os_device_desc *dev,
                                    os_family_kind expected,
                                    uint8_t domain);

os_result os_typed_open_device_checked(const struct os_device_desc *dev,
                                       os_family_kind expected_family,
                                       uint8_t domain,
                                       uint32_t *out_handle_u32);

os_result os_typed_resolve_alias_checked(
  const char *alias_name,
  bool optional,
  os_family_kind family,
  uint8_t domain,
  const struct os_device_desc **out_dev);

os_result os_typed_resolve_path_checked(
  const char *path,
  os_family_kind family,
  uint8_t domain,
  const struct os_device_desc **out_dev);

/* =========================================================================
 * Memory Window & DMA Internal Helpers
 * =========================================================================
 */

os_result os_typed_validate_cpu_span_in_windows(
  const os_memory_window *windows,
  uint32_t window_count,
  uintptr_t addr,
  size_t len,
  uint8_t req_access);
os_result os_typed_check_cpu_span_overlap(
  const os_memory_window *windows,
  uint32_t window_count,
  uintptr_t addr,
  size_t len,
  uint8_t req_access);
os_result os_typed_validate_window_policy_fields(uintptr_t cpu_base,
                                                 size_t size,
                                                 uint8_t access,
                                                 uint8_t cache_policy,
                                                 uint32_t cache_line_bytes,
                                                 uint8_t domain);
os_result os_platform_check_memory_window(uintptr_t addr,
                                          size_t len,
                                          uint8_t req_access,
                                          bool full_coverage);

typedef struct os_dma_range_info
{
  uintptr_t       dma_addr;
  uint32_t        cache_line_bytes;
  os_cache_policy cache_policy;
} os_dma_range_info;

os_result os_dma_resolve_range_info(uint8_t master_id,
                                    uintptr_t cpu_addr,
                                    size_t len,
                                    uint8_t req_access,
                                    bool check_cpu_master_bit,
                                    os_dma_range_info *out);
os_result os_dma_validate_cpu_span_access(uintptr_t addr,
                                          size_t len,
                                          uint8_t req_access);

void os_platform_set_console_boot_clock_hold(bool enable);
void os_platform_release_console_boot_clock(void);
void os_platform_reset(void);
const os_platform_chainload_ops *os_platform_arch_default_chainload_ops(void);

#endif /* __DRIVERS_TYPED_PLATFORM_PLATFORM_INTERNAL_H */
