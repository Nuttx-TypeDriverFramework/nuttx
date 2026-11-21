#include "transaction.h"

#include <stdint.h>
#include <limits.h>
#include <stdbool.h>

static os_result spi_error(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_SPI, 0, 0};
  return result;
}

static bool spi_abi_valid(const os_abi_header *abi, size_t bytes)
{
  return abi->abi_size >= bytes && abi->abi_major == 1;
}

static bool spi_ranges_overlap(const void *first, const void *second,
                               uint32_t bytes)
{
  uintptr_t a = (uintptr_t)first;
  uintptr_t b = (uintptr_t)second;

  if (a > UINTPTR_MAX - bytes || b > UINTPTR_MAX - bytes)
    {
      return true;
    }

  return a < b + bytes && b < a + bytes;
}

os_result os_spi_validate_transaction(const os_spi_transaction *transaction,
                                      const os_spi_config *config,
                                      const os_spi_capabilities *caps,
                                      uint32_t buffer_policy)
{
  uint32_t storage_bytes;
  uint32_t i;

  if (transaction == NULL || config == NULL || caps == NULL)
    {
      return spi_error(OS_INVALID_ARGUMENT);
    }

  if (!spi_abi_valid(&transaction->abi, sizeof(*transaction)) ||
      !spi_abi_valid(&config->abi, sizeof(*config)) ||
      !spi_abi_valid(&caps->abi, sizeof(*caps)))
    {
      return spi_error(OS_VERSION_MISMATCH);
    }

  if (config->word_bits == 0 || config->word_bits > 64 ||
      transaction->reserved != 0 || transaction->segments == NULL ||
      transaction->segment_count == 0 ||
      transaction->segment_count > caps->max_segments ||
      (buffer_policy != OS_BUFFER_BORROW &&
       buffer_policy != OS_BUFFER_COPY_TX))
    {
      return spi_error(OS_INVALID_ARGUMENT);
    }

  if ((caps->word_bits_mask &
       (UINT64_C(1) << (config->word_bits - 1))) == 0)
    {
      return spi_error(OS_UNSUPPORTED);
    }

  storage_bytes = (config->word_bits + 7) / 8;
  for (i = 0; i < transaction->segment_count; i++)
    {
      const os_spi_segment *segment = &transaction->segments[i];
      uint32_t bytes;
      uint32_t j;

      if (!spi_abi_valid(&segment->abi, sizeof(*segment)))
        {
          return spi_error(OS_VERSION_MISMATCH);
        }

      if (segment->reserved != 0 ||
          (segment->flags & ~OS_SPI_SEGMENT_CS_TOGGLE_AFTER) != 0 ||
          segment->word_count == 0 ||
          segment->word_count > caps->max_words_per_segment ||
          segment->word_count > UINT32_MAX / storage_bytes ||
          (segment->tx == NULL && segment->rx == NULL) ||
          (i + 1 == transaction->segment_count &&
           ((segment->flags & OS_SPI_SEGMENT_CS_TOGGLE_AFTER) != 0 ||
            segment->delay_after_ns != 0)))
        {
          return spi_error(OS_INVALID_ARGUMENT);
        }

      if ((segment->flags & OS_SPI_SEGMENT_CS_TOGGLE_AFTER) != 0 &&
          (caps->flags & OS_SPI_CAP_CS_TOGGLE) == 0)
        {
          return spi_error(OS_UNSUPPORTED);
        }

      if (segment->delay_after_ns != 0 &&
          (caps->flags & OS_SPI_CAP_INTERSEGMENT_DELAY) == 0)
        {
          return spi_error(OS_UNSUPPORTED);
        }

      if (buffer_policy == OS_BUFFER_COPY_TX && segment->rx != NULL)
        {
          return spi_error(OS_UNSUPPORTED);
        }

      if (segment->tx != NULL && segment->rx != NULL &&
          (caps->flags & OS_SPI_CAP_FULL_DUPLEX) == 0)
        {
          return spi_error(OS_UNSUPPORTED);
        }

      bytes = segment->word_count * storage_bytes;
      if (segment->tx != NULL && segment->rx != NULL &&
          spi_ranges_overlap(segment->tx, segment->rx, bytes))
        {
          if (segment->tx != segment->rx)
            {
              return spi_error(OS_INVALID_ARGUMENT);
            }

          if ((caps->flags & OS_SPI_CAP_IN_PLACE) == 0)
            {
              return spi_error(OS_UNSUPPORTED);
            }
        }

      if (segment->tx != NULL && config->word_bits % 8 != 0)
        {
          uint8_t high_mask =
              (uint8_t)~((1u << (config->word_bits % 8)) - 1u);
          for (j = 0; j < segment->word_count; j++)
            {
              if ((segment->tx[j * storage_bytes + storage_bytes - 1] &
                   high_mask) != 0)
                {
                  return spi_error(OS_INVALID_ARGUMENT);
                }
            }
        }
    }

  return spi_error(OS_OK);
}
