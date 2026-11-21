/* Fixed-shape control guard row for target ABI layout probing. */
#ifndef __DRIVERS_TYPED_CORE_CONTROL_GUARD_LAYOUT_H
#define __DRIVERS_TYPED_CORE_CONTROL_GUARD_LAYOUT_H

#include <nuttx/typed/types.h>
#include <stdbool.h>

struct os_session_core;
struct os_typed_publication_frame;

struct os_control_call_guard
{
  struct os_session_core *session;
  struct os_typed_publication_frame *execution_frame;
  os_epoch epoch;
  uint64_t generation;
  bool used;
  bool quiesced;
};

#endif
