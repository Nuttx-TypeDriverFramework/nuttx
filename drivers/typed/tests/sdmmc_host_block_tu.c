/* Host test wrapper TU combining unmodified production sdmmc_block.c with a
 * test-local os_block_register_device() interceptor for registration-window
 * race and rollback testing.
 */

#include <nuttx/config.h>
#include <drivers/typed/sdmmc/sdmmc_internal.h>

os_result test_sdmmc_intercept_block_register(const os_device_desc *dev,
                                              os_block_backend *hw);

#define os_block_register_device test_sdmmc_intercept_block_register
#include <drivers/typed/sdmmc/sdmmc_block.c>
#undef os_block_register_device
