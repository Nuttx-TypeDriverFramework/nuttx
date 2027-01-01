#ifndef __INCLUDE_NUTTX_TYPED_PLATFORM_H
#define __INCLUDE_NUTTX_TYPED_PLATFORM_H

#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#include <nuttx/typed/dma.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/provider.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OS_DTB_FDT_MAGIC           UINT32_C(0xd00dfeed)
#ifndef OS_DTB_FORMAT_VERSION
#  define OS_DTB_FORMAT_VERSION    UINT32_C(2)
#endif
#define OS_DTB_FINGERPRINT_BYTES   32u
#define OS_DTB_CLOCK_HASH_BYTES    32u
#define OS_DTB_BYTES_MAX_LEN       16384u

#ifdef CONFIG_OS_PLATFORM_OVERLAY_MAX_BYTES
#  define OS_PLATFORM_OVERLAY_MAX_BYTES \
     ((uint32_t)CONFIG_OS_PLATFORM_OVERLAY_MAX_BYTES)
#else
#  define OS_PLATFORM_OVERLAY_MAX_BYTES UINT32_C(16384)
#endif

#ifdef CONFIG_OS_PLATFORM_OVERLAY_MAX_DEVICES
#  define OS_PLATFORM_OVERLAY_MAX_DEVICES \
     ((uint32_t)CONFIG_OS_PLATFORM_OVERLAY_MAX_DEVICES)
#else
#  define OS_PLATFORM_OVERLAY_MAX_DEVICES UINT32_C(64)
#endif

typedef struct os_dtb_bytes
{
  const uint8_t *data;
  uint32_t len;
} os_dtb_bytes;

typedef enum os_boot_flags
{
  OS_BOOT_FLAG_NONE                 = 0u,
  OS_BOOT_FLAG_FALLBACK_DTB         = 1u << 0,
  OS_BOOT_FLAG_FINGERPRINT_MISMATCH = 1u << 1,
  OS_BOOT_FLAG_OVERLAY_APPLIED      = 1u << 2
} os_boot_flags;

typedef enum os_dtb_field_kind
{
  OS_DTB_FIELD_U8 = 1u,
  OS_DTB_FIELD_I8,
  OS_DTB_FIELD_U16,
  OS_DTB_FIELD_I16,
  OS_DTB_FIELD_U32,
  OS_DTB_FIELD_I32,
  OS_DTB_FIELD_U64,
  OS_DTB_FIELD_I64,
  OS_DTB_FIELD_BOOL,
  OS_DTB_FIELD_SIZE,
  OS_DTB_FIELD_UINTPTR,
  OS_DTB_FIELD_STR,
  OS_DTB_FIELD_STRUCT,
  OS_DTB_FIELD_ARRAY,
  OS_DTB_FIELD_REF_NODE,
  OS_DTB_FIELD_REF_PROVIDER,
  OS_DTB_FIELD_REF_STORAGE,
  OS_DTB_FIELD_PTR_OR_NULL,
  OS_DTB_FIELD_BYTES = 19u,
  OS_DTB_FIELD_ARRAY_U8 = 20u,
  OS_DTB_FIELD_ARRAY_I8,
  OS_DTB_FIELD_ARRAY_U16,
  OS_DTB_FIELD_ARRAY_I16,
  OS_DTB_FIELD_ARRAY_U32,
  OS_DTB_FIELD_ARRAY_I32,
  OS_DTB_FIELD_ARRAY_U64,
  OS_DTB_FIELD_ARRAY_I64,
  OS_DTB_FIELD_ARRAY_BOOL,
  OS_DTB_FIELD_ARRAY_SIZE,
  OS_DTB_FIELD_ARRAY_UINTPTR
} os_dtb_field_kind;

typedef struct os_dtb_field_desc
{
  const char *name;
  os_dtb_field_kind kind;
  uint16_t offset;
  uint16_t size;
  const struct os_dtb_field_desc *subfields;
  uint16_t subfield_count;
  uint16_t elem_size;
  uint16_t max_count;
  uint16_t count_field_idx_plus1;
} os_dtb_field_desc;

#define OS_FAMILY_FLAG_SESSION_PARKED  UINT8_C(1u << 0)
#define OS_FAMILY_FLAG_CONSOLE_CAPABLE UINT8_C(1u << 1)

struct os_console_transport_ops;
struct os_device_desc;

typedef struct os_family_entry
{
  const char *name;
  os_family_kind family;
  uint32_t family_config_size;
  uint32_t family_config_align;
  const os_dtb_field_desc *family_fields;
  uint16_t family_field_count;
  uint8_t flags;
  uint32_t dev_align;
  uint32_t dev_stride;
  void (*reset)(void);
  void (*post_boot)(void);
  const struct os_console_transport_ops *console_ops;
  const char *(*posix_bridge_path)(const struct os_device_desc *dev);
} os_family_entry;

typedef struct os_driver_entry
{
  const char *compatible;
  const os_driver *driver;
  const os_dtb_field_desc *hw_fields;
  uint16_t hw_field_count;
  os_family_kind family;
} os_driver_entry;

typedef struct os_provider_entry
{
  const char *symbol;
  const os_provider *provider;
  const os_dtb_field_desc *cfg_fields;
  uint16_t cfg_field_count;
} os_provider_entry;

typedef enum os_device_state
{
  OS_DEVICE_STATE_UNPROBED = 0u,
  OS_DEVICE_STATE_READY    = 1u,
  OS_DEVICE_STATE_FAILED   = 2u
} os_device_state;

typedef struct os_device_desc
{
  const char *name;
  const char *compatible;
  os_family_kind family;
  os_init_level init_level;
  os_device_state state;
  const struct os_device_desc *parent;
  const os_driver *driver;
  const os_resource *resources;
  uint32_t resource_count;
  uint8_t *hw_config;
  uint8_t *family_config;
  uint8_t *runtime;
  uintptr_t drv_priv;
} os_device_desc;

typedef struct os_device_alias
{
  const char *name;
  const char *compatible;
  bool optional;
} os_device_alias;

typedef struct os_alias_entry
{
  const char *alias;
  os_family_kind family;
  bool optional;
  const os_device_desc *target;
  const char *compatible;
} os_alias_entry;

typedef struct os_platform_boot_desc
{
  const os_driver_entry *drivers;
  uint32_t driver_count;
  const os_provider_entry *providers;
  uint32_t provider_count;
  const os_family_entry *families;
  uint32_t family_count;
  const os_memory_window *memory_windows;
  uint32_t memory_window_count;
  const os_onchip_heap_table_header *onchip_heaps;
  os_alias_entry *aliases;
  uint32_t alias_count;
  uint64_t system_clock_hz;
  const uint8_t *default_dtb;
  uint32_t default_dtb_size;
  uint8_t expected_fingerprint[OS_DTB_FINGERPRINT_BYTES];
} os_platform_boot_desc;

extern const os_platform_boot_desc g_os_platform_boot_desc;

bool os_dtb_valid(const uint8_t *blob,
                  uint32_t max_bytes,
                  const uint8_t expected_fingerprint[OS_DTB_FINGERPRINT_BYTES]);

bool os_dtb_check(const uint8_t *blob,
                  uint32_t max_bytes,
                  const uint8_t expected_fingerprint[OS_DTB_FINGERPRINT_BYTES],
                  uint32_t *out_boot_flags);

os_result os_platform_boot(const uint8_t *blob,
                           uint32_t blob_bytes,
                           const os_platform_boot_desc *boot_desc);

os_result os_platform_boot_partition(const uint8_t *partition_blob,
                                     uint32_t partition_bytes,
                                     const os_platform_boot_desc *boot_desc);

typedef os_result (*os_platform_memory_init_fn)(
    const os_platform_boot_desc *boot_desc);
typedef os_result (*os_platform_memory_sync_fn)(const os_memory_window *windows,
                                                uint32_t count);
typedef void (*os_platform_early_retire_fn)(void);
typedef os_result (*os_platform_board_late_fn)(void);

typedef struct os_platform_console_ops
{
  os_result (*handoff)(void);
  void      (*quiesce)(void);
} os_platform_console_ops;

typedef struct os_platform_chainload_ops
{
  os_result (*validate)(uintptr_t image_base,
                        const os_memory_window *windows,
                        uint32_t window_count);
  void      (*jump)(uintptr_t image_base);
} os_platform_chainload_ops;

void os_platform_set_memory_init_hook(os_platform_memory_init_fn fn);
void os_platform_set_memory_sync_hook(os_platform_memory_sync_fn fn);
void os_platform_set_console_ops(const os_platform_console_ops *ops);
void os_platform_set_early_retire_hook(os_platform_early_retire_fn fn);
void os_platform_set_board_late_hook(os_platform_board_late_fn fn);
void os_platform_set_chainload_ops(const os_platform_chainload_ops *ops);

bool os_platform_chainload_valid(uintptr_t image_base);
os_result os_platform_chainload(uintptr_t image_base);
bool os_platform_mem_range_accessible(uintptr_t start, size_t len, bool write);

os_result os_board_late_hook(void);

os_result os_platform_boot_late(const uint8_t *partition_blob,
                                uint32_t partition_bytes,
                                const os_platform_boot_desc *boot_desc);

os_result os_platform_apply_dtb(const uint8_t *blob, uint32_t blob_bytes);

const os_memory_window *os_platform_memory_windows(uint32_t *out_count);

void os_platform_note_boot_flags(uint32_t flags);
uint32_t os_platform_get_boot_flags(void);
const char *os_platform_board_name(void);
uint64_t os_platform_system_clock_hz(void);
const os_platform_boot_desc *os_platform_current_boot_desc(void);
uint32_t os_platform_device_count(void);
const os_device_desc *os_platform_device_at(uint32_t index);
const os_device_desc *os_platform_find_by_name(const char *name);
uint32_t os_platform_alias_count(void);
bool os_platform_alias_at(uint32_t index, os_alias_entry *out_entry);
const os_family_entry *os_platform_find_family(os_family_kind family);
const os_device_desc *os_platform_chosen_console(void);
const struct os_console_transport_ops *os_platform_chosen_console_ops(void);
/* Post-boot / single-boot-owner diagnostic string (not concurrent with
 * os_platform_boot() / os_platform_boot_partition() / os_platform_boot_late()).
 */
const char *os_platform_last_boot_error(void);
size_t os_platform_last_overlay_error(char *buf, size_t cap);

/* Acquire-load a device's published lifecycle state (paired with release store
 * in platform/boot.c). Safe locklessly from thread and ISR contexts.
 */
static inline os_device_state os_device_state_load_acq(
  const os_device_desc *dev)
{
  return (dev != NULL)
           ? __atomic_load_n(&dev->state, __ATOMIC_ACQUIRE)
           : OS_DEVICE_STATE_UNPROBED;
}

os_result os_platform_resolve_alias(const char *alias_name,
                                    bool optional,
                                    os_family_kind expected_family,
                                    const os_device_desc **out_dev);
os_result os_platform_resolve_path(const char *path,
                                   os_family_kind expected_family,
                                   const os_device_desc **out_dev);
os_result os_platform_resolve_device_alias(const os_device_alias *alias,
                                           const char *expected_compatible,
                                           const os_device_desc **out_dev);
os_result os_platform_resolve_device_path(const char *path,
                                          const char *expected_compatible,
                                          const os_device_desc **out_dev);

/* Device resource helpers
 *
 * Canonical SMP Backend IRQ-Quiesce Contract:
 * - Thread-context teardown, stop, abort, close, shutdown, cancel, or re-arm
 *   backend hooks that hand back buffers, unmap DMA/framebuffers, stop rings,
 *   or disable hardware MUST mask the affected hardware interrupt source(s)
 *   and invoke os_device_irq_synchronize_all(dev) before returning.
 * - ISR-callable or spinlock-held abort/wakeup backend hooks MUST stay
 *   strictly non-blocking and MUST NOT invoke os_device_irq_synchronize*();
 *   cross-CPU IRQ quiesce is handled by their thread-context counterparts.
 * - os_device_irq_{attach,detach,synchronize,synchronize_all} are thread-only
 *   (return OS_INVALID_CONTEXT in ISR or with IRQs disabled). Under
 *   CONFIG_SMP=y, all IRQ providers MUST supply non-NULL .synchronize
 *   (otherwise attach/enable/detach/synchronize/synchronize_all fail closed
 *   with OS_UNSUPPORTED before mutating hardware). Under CONFIG_SMP=n,
 *   os_device_irq_synchronize*() validates context/index and returns
 *   OS_RESULT_OK when .synchronize == NULL.
 */

os_result os_device_clock_enable(const os_device_desc *dev);
void os_device_clock_disable(const os_device_desc *dev);
os_result os_device_clock_rate_hz(const os_device_desc *dev,
                                  uint32_t index,
                                  uint64_t *out_hz);
os_result os_device_pin_apply(const os_device_desc *dev);
void os_device_pin_release(const os_device_desc *dev);
os_result os_device_irq_attach(const os_device_desc *dev,
                               uint32_t index,
                               os_irq_listener *listener);
os_result os_device_irq_detach(const os_device_desc *dev, uint32_t index);
os_result os_device_irq_enable(const os_device_desc *dev);
void os_device_irq_disable(const os_device_desc *dev);
os_result os_device_irq_synchronize(const os_device_desc *dev, uint32_t index);
os_result os_device_irq_synchronize_all(const os_device_desc *dev);
os_result os_device_dma_reserve(const os_device_desc *dev);
void os_device_dma_release(const os_device_desc *dev);
os_result os_device_dma_token(const os_device_desc *dev,
                              uint32_t index,
                              os_dma_token *out_token);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_PLATFORM_H */
