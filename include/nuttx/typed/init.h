#ifndef __INCLUDE_NUTTX_TYPED_INIT_H
#define __INCLUDE_NUTTX_TYPED_INIT_H

#include <nuttx/typed/types.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_platform_boot_desc;
struct os_device_boot_desc;

/* Six canonical staged-boot initialization levels */

#define OS_INIT_LEVEL_SOC_CORE    10u /* SoC clocks, power, memory/cache hooks */
#define OS_INIT_LEVEL_SOC_INFRA   20u /* Shared SoC providers (GPIO, IRQ, DMA) */
#define OS_INIT_LEVEL_BUS         30u /* On-chip bus/peripheral controllers */
#define OS_INIT_LEVEL_EXTERNAL    40u /* External bus child devices (W25Q, etc.) */
#define OS_INIT_LEVEL_FILESYSTEM  50u /* Storage & filesystem mount hooks */
#define OS_INIT_LEVEL_SERVICE     60u /* High-level system services / console */

typedef os_result (*os_init_fn)(const struct os_platform_boot_desc *boot);
typedef os_result (*os_driver_probe_fn)(const struct os_device_boot_desc *dev);

typedef struct os_init_entry
{
  const char *name;
  os_init_fn fn;
  uint8_t level;
  char prio[3];
} os_init_entry;

typedef struct os_driver_desc
{
  const char *name;
  const char *compatible;
  os_driver_probe_fn probe;
} os_driver_desc;

/* Explicit registration APIs (used on non-ELF hosts and unit tests) */

os_result os_init_register(const os_init_entry *entry);
os_result os_driver_register(const os_driver_desc *driver);

#if defined(__ELF__)
extern const os_init_entry __os_init_start[] __attribute__((weak));
extern const os_init_entry __os_init_end[] __attribute__((weak));
extern const os_driver_desc __os_driver_reg_start[] __attribute__((weak));
extern const os_driver_desc __os_driver_reg_end[] __attribute__((weak));
#endif

#ifdef __cplusplus
#  define _OS_STATIC_ASSERT(cond, msg) static_assert(cond, msg)
#else
#  define _OS_STATIC_ASSERT(cond, msg) _Static_assert(cond, msg)
#endif

#define _OS_INIT_CAT_RAW(a, b) a##b
#define _OS_INIT_CAT(a, b)     _OS_INIT_CAT_RAW(a, b)
#define _OS_INIT_STR_RAW(x)    #x
#define _OS_INIT_STR(x)        _OS_INIT_STR_RAW(x)

#define _OS_INIT_LVL_S_10   "10"
#define _OS_INIT_LVL_S_10u  "10"
#define _OS_INIT_LVL_S_20   "20"
#define _OS_INIT_LVL_S_20u  "20"
#define _OS_INIT_LVL_S_30   "30"
#define _OS_INIT_LVL_S_30u  "30"
#define _OS_INIT_LVL_S_40   "40"
#define _OS_INIT_LVL_S_40u  "40"
#define _OS_INIT_LVL_S_50   "50"
#define _OS_INIT_LVL_S_50u  "50"
#define _OS_INIT_LVL_S_60   "60"
#define _OS_INIT_LVL_S_60u  "60"
#define _OS_INIT_LVL_SEC(l) _OS_INIT_CAT(_OS_INIT_LVL_S_, l)

#define _OS_ASSERT_PRIO_2DIGIT(name, prio) \
  _OS_STATIC_ASSERT(sizeof(_OS_INIT_STR(prio)) == 3, \
                    "OS_SYS_INIT(" #name "): prio must be two digits 00..99")

#if defined(__ELF__)

#define OS_SYS_INIT(name, init_fn, level, prio) \
  _OS_ASSERT_PRIO_2DIGIT(name, prio); \
  extern const os_init_entry __os_init_entry_##name; \
  const os_init_entry __os_init_entry_##name \
    __attribute__((used, section(".os_init." _OS_INIT_LVL_SEC(level) "." _OS_INIT_STR(prio)))) = { \
      #name, \
      (init_fn), \
      (uint8_t)(level), \
      _OS_INIT_STR(prio) \
    }

#define OS_DRIVER_DEFINE(name, compat_str, probe_fn) \
  extern const os_driver_desc __os_driver_desc_##name; \
  const os_driver_desc __os_driver_desc_##name \
    __attribute__((used, section(".os_driver_reg"))) = { \
      #name, \
      (compat_str), \
      (probe_fn) \
    }

#elif defined(_MSC_VER)

#pragma section(".CRT$XCU", read)

#if defined(_M_IX86)
#  define _OS_COFF_SYM_PREFIX "_"
#else
#  define _OS_COFF_SYM_PREFIX ""
#endif

#define OS_SYS_INIT(name, init_fn, level, prio) \
  _OS_ASSERT_PRIO_2DIGIT(name, prio); \
  static const os_init_entry __os_init_entry_##name = { \
    #name, \
    (init_fn), \
    (uint8_t)(level), \
    _OS_INIT_STR(prio) \
  }; \
  static void __cdecl __os_init_ctor_##name(void) \
  { \
    (void)os_init_register(&__os_init_entry_##name); \
  } \
  __declspec(allocate(".CRT$XCU")) \
  void (__cdecl * const __os_init_ptr_##name)(void) = __os_init_ctor_##name; \
  __pragma(comment(linker, "/include:" _OS_COFF_SYM_PREFIX "__os_init_ptr_" #name))

#define OS_DRIVER_DEFINE(name, compat_str, probe_fn) \
  static const os_driver_desc __os_driver_desc_##name = { \
    #name, \
    (compat_str), \
    (probe_fn) \
  }; \
  static void __cdecl __os_driver_ctor_##name(void) \
  { \
    (void)os_driver_register(&__os_driver_desc_##name); \
  } \
  __declspec(allocate(".CRT$XCU")) \
  void (__cdecl * const __os_driver_ptr_##name)(void) = __os_driver_ctor_##name; \
  __pragma(comment(linker, "/include:" _OS_COFF_SYM_PREFIX "__os_driver_ptr_" #name))

#else

#define OS_SYS_INIT(name, init_fn, level, prio) \
  _OS_ASSERT_PRIO_2DIGIT(name, prio); \
  static const os_init_entry __os_init_entry_##name = { \
    #name, \
    (init_fn), \
    (uint8_t)(level), \
    _OS_INIT_STR(prio) \
  }; \
  __attribute__((constructor)) static void __os_init_ctor_##name(void) \
  { \
    (void)os_init_register(&__os_init_entry_##name); \
  }

#define OS_DRIVER_DEFINE(name, compat_str, probe_fn) \
  static const os_driver_desc __os_driver_desc_##name = { \
    #name, \
    (compat_str), \
    (probe_fn) \
  }; \
  __attribute__((constructor)) static void __os_driver_ctor_##name(void) \
  { \
    (void)os_driver_register(&__os_driver_desc_##name); \
  }

#endif

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_INIT_H */
