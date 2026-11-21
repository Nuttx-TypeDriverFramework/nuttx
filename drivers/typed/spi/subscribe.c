#include <nuttx/typed/spi.h>
#include <nuttx/typed/device.h>

#include "../core/internal.h"

#include <nuttx/kmalloc.h>

struct spi_callback_box
{
  os_spi_callback callback;
  void *context;
};

static os_result spi_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_SPI, 0, 0};
  return result;
}

static void spi_callback_delivery(void *context, const void *event)
{
  struct spi_callback_box *box = context;
  box->callback(box->context, event);
}

static void spi_callback_destroy(void *context)
{
  kmm_free(context);
}

os_result os_spi_subscribe(os_spi_session *spi, uint32_t mask,
                            os_spi_callback callback, void *context,
                            os_subscription **out)
{
  struct os_session_core *session;
  struct spi_callback_box *box;
  os_result result;

  if (out == NULL)
    {
      return spi_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (callback == NULL || mask == 0 || mask & ~7u)
    {
      return spi_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_view_session(spi, OS_FAMILY_SPI, &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  box = kmm_malloc(sizeof(*box));
  if (box == NULL)
    {
      return spi_result(OS_NO_MEMORY);
    }

  box->callback = callback;
  box->context = context;
  result = os_typed_subscription_create(
      session, mask, spi_callback_delivery, box, spi_callback_destroy, out);
  if (result.code != OS_OK)
    {
      kmm_free(box);
    }

  return result;
}
