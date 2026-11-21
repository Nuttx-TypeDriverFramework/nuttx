/* Caller-owned Console admission token; fixed shape for target ABI probe. */
#ifndef __DRIVERS_TYPED_CORE_CONSOLE_ADMISSION_LAYOUT_H
#define __DRIVERS_TYPED_CORE_CONSOLE_ADMISSION_LAYOUT_H

#include "publication_layout.h"

struct os_typed_console_admission
{
  bool active;
  bool releasing;
  bool session_ref_held;
  bool frame_ref_held;
  os_device_id device_id;
  uint64_t generation;
  os_epoch epoch;
  os_typed_publication_frame *frame;
  struct os_session_core *session;
  const void *capacity;
};

#endif
