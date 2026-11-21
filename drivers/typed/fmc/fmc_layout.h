/* Fixed FMC runtime rows for the selected target ABI probe. */
#ifndef __DRIVERS_TYPED_FMC_LAYOUT_H
#define __DRIVERS_TYPED_FMC_LAYOUT_H

#include <stdbool.h>
#include <stdint.h>
#include <nuttx/typed/backend/fmc-memory.h>
#include <nuttx/typed/platform.h>

struct fmc_controller
{
  bool used;
  bool initializing;
  bool registering;
  bool retiring;
  os_descriptor_id descriptor;
  os_device_id device;
  uint64_t generation;
  os_epoch epoch;
  const os_platform_snapshot *snapshot;
  const os_fmc_options *options;
  uint32_t option_bytes;
  const os_fmc_backend_ops *ops;
  void *context;
  os_fmc_caps caps;
  uint32_t bank_first;
  uint32_t bank_count;
};

struct fmc_bank
{
  bool used;
  uint32_t controller_index;
  const os_fmc_target_desc *target;
  os_memory_state state;
  uint32_t command_cursor;
};

struct os_memory_domain
{
  bool used;
  bool closed;
  uint32_t bank_index;
  os_platform_report *report;
};

#endif
