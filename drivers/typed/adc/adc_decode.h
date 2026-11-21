#ifndef __DRIVERS_TYPED_ADC_DECODE_H
#define __DRIVERS_TYPED_ADC_DECODE_H

#include <nuttx/typed/adc.h>

os_result os_typed_adc_decode_prefix(
    const uint8_t *canonical, uint32_t canonical_bytes,
    const os_adc_channel_info *channels, uint32_t channel_count,
    uint32_t storage_bytes, uint32_t signed_encoding,
    uint32_t frames, int32_t *codes, uint32_t capacity_codes,
    uint32_t *decoded_frames);

#endif
