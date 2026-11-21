#include "camera_geometry.h"

#include <stdint.h>

static os_result camera_geometry_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_CAMERA, 0, 0};
  return result;
}

os_result os_typed_camera_geometry(const os_camera_config *config,
                                   const os_camera_caps *caps,
                                   uint32_t stride_bytes,
                                   uint32_t *frame_bytes)
{
  uint32_t pixel_bytes;
  uint64_t minimum_stride;
  uint64_t length;

  if (config == NULL || caps == NULL || frame_bytes == NULL)
    {
      return camera_geometry_result(OS_INVALID_ARGUMENT);
    }

  if (config->abi.abi_size < sizeof(*config) ||
      config->abi.abi_major != 1 ||
      caps->abi.abi_size < sizeof(*caps) || caps->abi.abi_major != 1)
    {
      return camera_geometry_result(OS_VERSION_MISMATCH);
    }

  if (config->width_pixels == 0 || config->height_pixels == 0 ||
      config->width_pixels > caps->max_width_pixels ||
      config->height_pixels > caps->max_height_pixels ||
      config->frame_rate_millihz == 0 || config->drop_policy != 0 ||
      config->reserved != 0 || config->format < 1 || config->format > 4 ||
      (caps->format_mask & (1u << (config->format - 1))) == 0 ||
      (config->format == 2 && (config->width_pixels & 1) != 0))
    {
      return camera_geometry_result(OS_INVALID_ARGUMENT);
    }

  pixel_bytes = config->format == 3 ? 1 : 2;
  minimum_stride = (uint64_t)config->width_pixels * pixel_bytes;
  length = (uint64_t)stride_bytes * config->height_pixels;
  if (stride_bytes < minimum_stride || length > UINT32_MAX)
    {
      return camera_geometry_result(OS_INVALID_ARGUMENT);
    }

  *frame_bytes = (uint32_t)length;
  return camera_geometry_result(OS_OK);
}
