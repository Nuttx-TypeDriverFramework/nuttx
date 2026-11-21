#include "private.h"
#include "../core/internal.h"

#include <nuttx/typed/request.h>

static os_result spi_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_SPI, 0, 0};
  return result;
}

os_result os_spi_request_get_result(os_request *request,
                                     os_spi_progress *out)
{
  const void *payload;
  os_request_result base;
  os_spi_progress snapshot;
  os_result result;

  if (out == NULL)
    {
      return spi_result(OS_INVALID_ARGUMENT);
    }

  if (out->completion.abi.abi_size < sizeof(*out) ||
      out->completion.abi.abi_major != 1)
    {
      return spi_result(OS_VERSION_MISMATCH);
    }

  result = os_typed_request_get_payload(request, SPI_TRANSFER_OPERATION,
                                        &payload);
  if (result.code != OS_OK)
    {
      return result;
    }

  base.completion.abi.abi_size = sizeof(base);
  base.completion.abi.abi_major = 1;
  result = os_request_get_result(request, &base);
  if (result.code != OS_OK)
    {
      return result;
    }

  snapshot = ((const struct spi_transfer *)payload)->result;
  snapshot.completion = base.completion;
  *out = snapshot;
  return spi_result(OS_OK);
}
