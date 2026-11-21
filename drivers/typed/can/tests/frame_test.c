#include "../frame.h"

#include <assert.h>
#include <string.h>

int main(void)
{
  os_can_frame frame;
  os_can_capabilities caps;

  memset(&frame, 0, sizeof(frame));
  memset(&caps, 0, sizeof(caps));
  frame.abi.abi_size = sizeof(frame);
  frame.abi.abi_major = 1;
  caps.abi.abi_size = sizeof(caps);
  caps.abi.abi_major = 1;
  caps.flags = OS_CAN_CAP_FD | OS_CAN_CAP_BRS;
  frame.id = 0x7ff;
  frame.length = 8;
  frame.dlc = 8;
  assert(os_can_validate_frame(&frame, &caps, 1).code == OS_OK);
  frame.id = 0x800;
  assert(os_can_validate_frame(&frame, &caps, 1).code ==
         OS_INVALID_ARGUMENT);
  frame.id = 0x7ff;
  frame.flags = OS_CAN_FRAME_FD | OS_CAN_FRAME_BRS;
  frame.length = 12;
  frame.dlc = 9;
  assert(os_can_validate_frame(&frame, &caps, 1).code == OS_OK);
  frame.flags |= OS_CAN_FRAME_RTR;
  assert(os_can_validate_frame(&frame, &caps, 1).code ==
         OS_INVALID_ARGUMENT);
  return 0;
}
