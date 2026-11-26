#ifndef __INCLUDE_NUTTX_TYPED_DEVICE_H
#define __INCLUDE_NUTTX_TYPED_DEVICE_H

#include <nuttx/typed/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Device lifecycle states */

#define OS_DEVICE_STATE_REGISTERED      1u
#define OS_DEVICE_STATE_INITIALIZING    2u
#define OS_DEVICE_STATE_READY           3u
#define OS_DEVICE_STATE_FAILED          4u

/* Device family identifiers */

#define OS_FAMILY_NONE          0u
#define OS_FAMILY_CAN           1u
#define OS_FAMILY_SPI           2u
#define OS_FAMILY_I2C           3u
#define OS_FAMILY_UART          4u
#define OS_FAMILY_GPIO          5u
#define OS_FAMILY_TIMER         6u
#define OS_FAMILY_PWM           7u
#define OS_FAMILY_ADC           8u
#define OS_FAMILY_DAC           9u
#define OS_FAMILY_SD_HOST       10u
#define OS_FAMILY_BLOCK         11u
#define OS_FAMILY_MTD           12u
#define OS_FAMILY_QSPI          13u
#define OS_FAMILY_FMC           14u
#define OS_FAMILY_NET           15u
#define OS_FAMILY_USB_HOST      16u
#define OS_FAMILY_USB_DEVICE    17u
#define OS_FAMILY_RTC           18u
#define OS_FAMILY_WATCHDOG      19u
#define OS_FAMILY_CRC           20u

typedef struct os_device_info
{
  os_device_id device_id;
  os_device_id parent_device_id;
  os_family_id family_id;
  uint16_t state;
  const char *path;
  const char *compatible;
} os_device_info;

/* Device discovery & status queries */

os_result os_device_lookup(const char *path, os_device_info *out);
os_result os_device_get_info(os_device_id device_id, os_device_info *out);
os_result os_device_get_status(os_device_id device_id, os_result *out);

/* Local-COM base object (IUnknown) & session open/close */

os_result os_device_open(const char *path,
                         const os_device_open_options *options,
                         os_unknown **out);
os_result os_device_close(os_unknown *unk, os_deadline deadline);

os_result os_unknown_retain(os_unknown *unk);
os_result os_unknown_release(os_unknown *unk);
os_result os_unknown_query_interface(os_unknown *unk,
                                     const os_interface_id *iid,
                                     void **out);
os_result os_unknown_get_info(os_unknown *unk, os_device_info *out);
os_result os_unknown_get_session_id(os_unknown *unk, os_session_id *out);

/* Lightweight streaming /dev namespace enumeration (< 256B static BSS) */

#define OS_DEVICE_PATH_MAX              64u

#define OS_NAMESPACE_ENTRY_DIRECTORY     1u
#define OS_NAMESPACE_ENTRY_TYPED_DEVICE  2u

typedef struct os_namespace_enum os_namespace_enum;

typedef struct os_namespace_entry
{
  char name[OS_DEVICE_PATH_MAX];
  uint16_t entry_kind;
  uint16_t state;
  os_family_id family_id;
  os_device_id device_id;
} os_namespace_entry;

os_result os_namespace_open_enum(const char *directory,
                                 os_namespace_enum **out);
os_result os_namespace_read_next(os_namespace_enum *enumerator,
                                 os_namespace_entry *out);
os_result os_namespace_close_enum(os_namespace_enum *enumerator);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_DEVICE_H */
