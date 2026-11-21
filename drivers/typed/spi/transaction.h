#ifndef __DRIVERS_TYPED_SPI_TRANSACTION_H
#define __DRIVERS_TYPED_SPI_TRANSACTION_H

#include <nuttx/typed/spi.h>

/* Validate every segment before acquiring CS or borrowing payload. */
os_result os_spi_validate_transaction(const os_spi_transaction *transaction,
                                      const os_spi_config *config,
                                      const os_spi_capabilities *caps,
                                      uint32_t buffer_policy);

#endif
