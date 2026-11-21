/* Pure validation of a snapshot-owned ADC default view. */
#include <nuttx/typed/adc.h>

#include <stdint.h>

static os_result adc_default_result(uint32_t code, uint32_t detail)
{
  os_result result = { code, OS_DOMAIN_ADC, 0, detail };
  return result;
}

static int adc_default_abi_valid(const os_abi_header *abi,
                                 uint32_t expected_size)
{
  return abi != NULL && abi->abi_size == expected_size &&
         abi->abi_major == 1 && abi->abi_minor == 0;
}

os_result os_adc_validate_default(const os_adc_config *view,
                                  uint32_t view_bytes)
{
  uint32_t i;
  uint32_t j;

  if (view == NULL || view_bytes < sizeof(*view) ||
      !adc_default_abi_valid(&view->abi, sizeof(*view)) ||
      view->channel_count == 0 || view->channels == NULL ||
      view->channel_count > (view_bytes - sizeof(*view)) /
                            sizeof(os_adc_channel_config) ||
      view->resolution_bits == 0 || view->resolution_bits > 31 ||
      (view->trigger != 0 && view->frame_rate_hz == 0) ||
      view->oversample_ratio == 0 ||
      (view->oversample_ratio & (view->oversample_ratio - 1u)) != 0 ||
      view->reserved != 0)
    {
      return adc_default_result(OS_INVALID_ARGUMENT, 0);
    }

  for (i = 0; i < view->channel_count; i++)
    {
      const os_adc_channel_config *channel = &view->channels[i];
      if (!adc_default_abi_valid(&channel->abi, sizeof(*channel)) ||
          channel->sample_cycles_x2 == 0 || channel->differential > 1 ||
          channel->reserved != 0)
        {
          return adc_default_result(OS_INVALID_ARGUMENT, i + 1u);
        }

      for (j = 0; j < i; j++)
        {
          if (view->channels[j].channel_id == channel->channel_id)
            {
              return adc_default_result(OS_CONFIG_CONFLICT, i + 1u);
            }
        }
    }

  return adc_default_result(OS_OK, 0);
}
