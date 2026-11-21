#include "private.h"
#include "../core/internal.h"

#include <nuttx/typed/request.h>

os_result os_uart_request_get_result(os_request *request,
                                     os_uart_progress *out)
{
  const void *payload;
  os_request_result base;
  os_result result;

  if (out == NULL)
    {
      return uart_result(OS_INVALID_ARGUMENT);
    }

  if (out->completion.abi.abi_size < sizeof(*out) ||
      out->completion.abi.abi_major != 1)
    {
      return uart_result(OS_VERSION_MISMATCH);
    }

  result = os_typed_request_get_payload(request, UART_SEND_OPERATION,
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

  *out = ((const struct uart_transfer *)payload)->result;
  out->completion = base.completion;
  return uart_result(OS_OK);
}
