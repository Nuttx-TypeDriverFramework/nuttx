/* Fixed TargetAbi rows; physical claim intervals outlive report frames. */
#ifndef __DRIVERS_TYPED_PLATFORM_MEMORY_PLAN_LAYOUT_H
#define __DRIVERS_TYPED_PLATFORM_MEMORY_PLAN_LAYOUT_H

#include "memory_plan.h"
#include <stdbool.h>

struct os_typed_memory_claim
{
  os_memory_reservation reservation;
  uint8_t state;
};

struct os_typed_memory_gap
{
  uint64_t first;
  uint64_t end;
};

struct os_typed_memory_plan
{
  const os_platform_snapshot *snapshot; /* sole coordinator owns its pin */
  uint32_t base_count;
  uint32_t claim_count;
  bool used;
  bool irreversible;
  bool verified;
};

#endif
