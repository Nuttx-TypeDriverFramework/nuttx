/* Fixed-shape Unknown and typed View rows for target ABI layout probing. */
#ifndef __DRIVERS_TYPED_CORE_DEVICE_SESSION_LAYOUT_H
#define __DRIVERS_TYPED_CORE_DEVICE_SESSION_LAYOUT_H

#include <nuttx/typed/device.h>

struct os_session_core;

struct os_unknown
{
  uint32_t magic;
  uint32_t references;
  struct os_session_core *session;
};

struct os_interface_ref
{
  uint32_t magic;
  uint32_t references;
  os_family_id family_id;
  os_device_interface_info info;
  struct os_session_core *session;
};

#endif
