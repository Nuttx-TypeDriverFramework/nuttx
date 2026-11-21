#ifndef __DRIVERS_TYPED_CAN_FRAME_H
#define __DRIVERS_TYPED_CAN_FRAME_H

#include <nuttx/typed/can.h>

os_result os_can_validate_frame(const os_can_frame *frame,
                                const os_can_capabilities *caps,
                                int transmitting);

#endif
