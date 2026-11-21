/* Pure validation of the compiled SPI target connection default. */
#include <nuttx/typed/spi.h>

#include <stdint.h>

os_result os_spi_validate_target_connection(
    const os_spi_target_connection *view, uint32_t view_bytes)
{
  os_result result = { OS_INVALID_ARGUMENT, OS_DOMAIN_SPI, 0, 0 };
  if (view == NULL || view_bytes != sizeof(*view) ||
      view->abi.abi_size != sizeof(*view) ||
      view->abi.abi_major != 1 || view->abi.abi_minor != 0 ||
      view->controller_device_id == 0 || view->chip_select_id == 0 ||
      view->reserved != 0)
    {
      return result;
    }

  result.code = OS_OK;
  return result;
}

os_result os_spi_validate_default_config(const os_spi_config *source,
                                          uint32_t source_bytes)
{
  os_result result = { OS_INVALID_ARGUMENT, OS_DOMAIN_SPI, 0, 0 };
  if (source == NULL || source_bytes != sizeof(*source) ||
      source->abi.abi_size != sizeof(*source) ||
      source->abi.abi_major != 1 || source->abi.abi_minor != 0 ||
      source->frequency_hz == 0 ||
      (source->rate_goal_kind != OS_RATE_GOAL_EXACT &&
       source->rate_goal_kind != OS_RATE_GOAL_CEILING) ||
      source->mode > OS_SPI_MODE_3 ||
      source->word_bits == 0 || source->word_bits > 64 ||
      source->bit_order > OS_SPI_LSB_FIRST ||
      source->reserved0 != 0 || source->reserved1 != 0)
    {
      return result;
    }

  /* CS timing is a full uint32 minimum in ns; backend checks feasibility. */
  result.code = OS_OK;
  return result;
}
