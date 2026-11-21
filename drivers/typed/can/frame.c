#include "frame.h"

#include <stdbool.h>

static os_result can_frame_error(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_CAN, 0, 0};
  return result;
}

os_result os_can_validate_frame(const os_can_frame *frame,
                                const os_can_capabilities *caps,
                                int transmitting)
{
  static const uint8_t fd_lengths[16] =
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 20, 24, 32, 48, 64};
  bool fd;

  if (frame == NULL || caps == NULL)
    {
      return can_frame_error(OS_INVALID_ARGUMENT);
    }

  if (frame->abi.abi_major != 1 ||
      frame->abi.abi_size < sizeof(*frame) ||
      caps->abi.abi_major != 1 ||
      caps->abi.abi_size < sizeof(*caps))
    {
      return can_frame_error(OS_VERSION_MISMATCH);
    }

  fd = (frame->flags & OS_CAN_FRAME_FD) != 0;
  if (frame->reserved != 0 ||
      (frame->flags & ~(OS_CAN_FRAME_EXTENDED | OS_CAN_FRAME_FD |
                        OS_CAN_FRAME_RTR | OS_CAN_FRAME_BRS |
                        OS_CAN_FRAME_ESI)) != 0 ||
      frame->id > ((frame->flags & OS_CAN_FRAME_EXTENDED) != 0 ?
                   0x1fffffffu : 0x7ffu) ||
      frame->dlc > 15 ||
      (transmitting && (frame->flags & OS_CAN_FRAME_ESI) != 0))
    {
      return can_frame_error(OS_INVALID_ARGUMENT);
    }

  if (!fd)
    {
      if (frame->length > 8 || frame->dlc != frame->length ||
          (frame->flags & OS_CAN_FRAME_BRS) != 0)
        {
          return can_frame_error(OS_INVALID_ARGUMENT);
        }
    }
  else
    {
      if ((frame->flags & OS_CAN_FRAME_RTR) != 0 ||
          frame->length != fd_lengths[frame->dlc])
        {
          return can_frame_error(OS_INVALID_ARGUMENT);
        }

      if ((caps->flags & OS_CAN_CAP_FD) == 0 ||
          ((frame->flags & OS_CAN_FRAME_BRS) != 0 &&
           (caps->flags & OS_CAN_CAP_BRS) == 0))
        {
          return can_frame_error(OS_UNSUPPORTED);
        }
    }

  return can_frame_error(OS_OK);
}
