#include "transaction.h"

static os_result i2c_validation_error(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_I2C, 0, 0};
  return result;
}

os_result os_i2c_validate_transaction(const os_i2c_transaction *transaction,
                                      const os_i2c_capabilities *caps,
                                      uint32_t buffer_policy)
{
  uint32_t i;

  if (transaction == NULL || caps == NULL)
    {
      return i2c_validation_error(OS_INVALID_ARGUMENT);
    }

  if (transaction->abi.abi_major != 1 ||
      transaction->abi.abi_size < sizeof(*transaction) ||
      caps->abi.abi_major != 1 || caps->abi.abi_size < sizeof(*caps))
    {
      return i2c_validation_error(OS_VERSION_MISMATCH);
    }

  if (transaction->messages == NULL || transaction->message_count == 0 ||
      transaction->message_count > caps->max_messages ||
      transaction->reserved != 0 ||
      (buffer_policy != OS_BUFFER_BORROW &&
       buffer_policy != OS_BUFFER_COPY_TX))
    {
      return i2c_validation_error(OS_INVALID_ARGUMENT);
    }

  if (transaction->address_bits == 7)
    {
      if (transaction->address < 0x08 || transaction->address > 0x77)
        {
          return i2c_validation_error(OS_UNSUPPORTED);
        }
    }
  else if (transaction->address_bits == 10)
    {
      if (transaction->address > 0x3ff)
        {
          return i2c_validation_error(OS_INVALID_ARGUMENT);
        }

      if ((caps->flags & OS_I2C_CAP_TEN_BIT) == 0)
        {
          return i2c_validation_error(OS_UNSUPPORTED);
        }
    }
  else
    {
      return i2c_validation_error(OS_INVALID_ARGUMENT);
    }

  for (i = 0; i < transaction->message_count; i++)
    {
      const os_i2c_message *message = &transaction->messages[i];
      int read;

      if (message->abi.abi_major != 1 ||
          message->abi.abi_size < sizeof(*message))
        {
          return i2c_validation_error(OS_VERSION_MISMATCH);
        }

      if (message->length == 0 ||
          message->length > caps->max_bytes_per_message ||
          (message->flags & ~(OS_I2C_MESSAGE_READ |
                              OS_I2C_MESSAGE_STOP_AFTER)) != 0)
        {
          return i2c_validation_error(OS_INVALID_ARGUMENT);
        }

      read = (message->flags & OS_I2C_MESSAGE_READ) != 0;
      if ((read && (message->rx == NULL || message->tx != NULL)) ||
          (!read && (message->tx == NULL || message->rx != NULL)))
        {
          return i2c_validation_error(OS_INVALID_ARGUMENT);
        }

      if (read && buffer_policy == OS_BUFFER_COPY_TX)
        {
          return i2c_validation_error(OS_UNSUPPORTED);
        }

      if (i + 1 < transaction->message_count &&
          (message->flags & OS_I2C_MESSAGE_STOP_AFTER) == 0 &&
          (caps->flags & OS_I2C_CAP_REPEATED_START) == 0)
        {
          return i2c_validation_error(OS_UNSUPPORTED);
        }
    }

  if ((transaction->messages[transaction->message_count - 1].flags &
       OS_I2C_MESSAGE_STOP_AFTER) == 0)
    {
      return i2c_validation_error(OS_INVALID_ARGUMENT);
    }

  return i2c_validation_error(OS_OK);
}
