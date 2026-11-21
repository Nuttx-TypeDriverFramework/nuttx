#include "../transaction.h"

#include <assert.h>
#include <string.h>

int main(void)
{
  uint8_t tx = 0x10;
  uint8_t rx = 0;
  os_i2c_capabilities caps;
  os_i2c_message messages[2];
  os_i2c_transaction transaction;

  memset(&caps, 0, sizeof(caps));
  memset(messages, 0, sizeof(messages));
  memset(&transaction, 0, sizeof(transaction));
  caps.abi.abi_size = sizeof(caps);
  caps.abi.abi_major = 1;
  caps.flags = OS_I2C_CAP_REPEATED_START;
  caps.max_messages = 2;
  caps.max_bytes_per_message = 1;
  messages[0].abi.abi_size = sizeof(messages[0]);
  messages[0].abi.abi_major = 1;
  messages[0].tx = &tx;
  messages[0].length = 1;
  messages[1].abi.abi_size = sizeof(messages[1]);
  messages[1].abi.abi_major = 1;
  messages[1].rx = &rx;
  messages[1].length = 1;
  messages[1].flags = OS_I2C_MESSAGE_READ | OS_I2C_MESSAGE_STOP_AFTER;
  transaction.abi.abi_size = sizeof(transaction);
  transaction.abi.abi_major = 1;
  transaction.messages = messages;
  transaction.message_count = 2;
  transaction.address = 0x50;
  transaction.address_bits = 7;

  assert(os_i2c_validate_transaction(&transaction, &caps,
                                     OS_BUFFER_BORROW).code == OS_OK);
  caps.flags = 0;
  assert(os_i2c_validate_transaction(&transaction, &caps,
                                     OS_BUFFER_BORROW).code ==
         OS_UNSUPPORTED);
  caps.flags = OS_I2C_CAP_REPEATED_START;
  transaction.address = 0x02;
  assert(os_i2c_validate_transaction(&transaction, &caps,
                                     OS_BUFFER_BORROW).code ==
         OS_UNSUPPORTED);
  return 0;
}
