#ifndef __DRIVERS_TYPED_CAMERA_GEOMETRY_H
#define __DRIVERS_TYPED_CAMERA_GEOMETRY_H

#include <nuttx/typed/camera.h>

os_result os_typed_camera_geometry(const os_camera_config *config,
                                   const os_camera_caps *caps,
                                   uint32_t stride_bytes,
                                   uint32_t *frame_bytes);

#endif
