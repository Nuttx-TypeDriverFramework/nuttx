#ifndef __DRIVERS_TYPED_I2C_TRANSACTION_H
#define __DRIVERS_TYPED_I2C_TRANSACTION_H

#include <nuttx/typed/i2c.h>

os_result os_i2c_validate_transaction(const os_i2c_transaction *transaction,
                                      const os_i2c_capabilities *caps,
                                      uint32_t buffer_policy);

#endif
