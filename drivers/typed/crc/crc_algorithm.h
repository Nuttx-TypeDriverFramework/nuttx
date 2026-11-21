#ifndef __DRIVERS_TYPED_CRC_ALGORITHM_H
#define __DRIVERS_TYPED_CRC_ALGORITHM_H

#include <nuttx/typed/crc.h>

os_result os_typed_crc_validate_profile(const os_crc_profile *profile);
uint64_t os_typed_crc_update_normal(const os_crc_profile *profile,
                                     uint64_t state, const uint8_t *bytes,
                                     uint32_t length);
uint64_t os_typed_crc_finish_normal(const os_crc_profile *profile,
                                     uint64_t state);

#endif
