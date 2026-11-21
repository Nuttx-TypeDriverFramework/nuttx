#include "../transaction.h"

#include <assert.h>
#include <string.h>

int main(void)
{
  uint8_t bytes[4] = {0xff, 0x01, 0, 0};
  os_spi_config config;
  os_spi_capabilities caps;
  os_spi_segment segment;
  os_spi_transaction transaction;

  memset(&config, 0, sizeof(config));
  memset(&caps, 0, sizeof(caps));
  memset(&segment, 0, sizeof(segment));
  memset(&transaction, 0, sizeof(transaction));
  config.abi.abi_size = sizeof(config);
  config.abi.abi_major = 1;
  config.word_bits = 9;
  caps.abi.abi_size = sizeof(caps);
  caps.abi.abi_major = 1;
  caps.word_bits_mask = UINT64_C(1) << 8;
  caps.max_segments = 1;
  caps.max_words_per_segment = 4;
  segment.abi.abi_size = sizeof(segment);
  segment.abi.abi_major = 1;
  segment.tx = bytes;
  segment.word_count = 1;
  transaction.abi.abi_size = sizeof(transaction);
  transaction.abi.abi_major = 1;
  transaction.segments = &segment;
  transaction.segment_count = 1;

  assert(os_spi_validate_transaction(&transaction, &config, &caps,
                                     OS_BUFFER_BORROW).code == OS_OK);
  bytes[1] = 0x02;
  assert(os_spi_validate_transaction(&transaction, &config, &caps,
                                     OS_BUFFER_BORROW).code ==
         OS_INVALID_ARGUMENT);
  bytes[1] = 0x01;
  segment.flags = OS_SPI_SEGMENT_CS_TOGGLE_AFTER;
  assert(os_spi_validate_transaction(&transaction, &config, &caps,
                                     OS_BUFFER_BORROW).code ==
         OS_INVALID_ARGUMENT);
  segment.flags = 0;
  segment.rx = bytes;
  assert(os_spi_validate_transaction(&transaction, &config, &caps,
                                     OS_BUFFER_COPY_TX).code ==
         OS_UNSUPPORTED);
  return 0;
}
