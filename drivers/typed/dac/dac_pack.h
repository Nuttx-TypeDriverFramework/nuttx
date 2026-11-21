#ifndef __DRIVERS_TYPED_DAC_PACK_H
#define __DRIVERS_TYPED_DAC_PACK_H

#include <nuttx/typed/dac.h>

os_result os_typed_dac_validate_format(const os_dac_native_format *format);
os_result os_typed_dac_pack(const os_dac_native_format *format,
                            const uint32_t *codes, uint32_t frames,
                            uint8_t *native_bytes, uint32_t capacity_bytes,
                            uint32_t *written_bytes);

#endif
