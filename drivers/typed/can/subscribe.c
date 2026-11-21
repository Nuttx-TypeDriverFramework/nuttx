#include "private.h"
#include "../core/internal.h"

#include <nuttx/kmalloc.h>

struct can_callback_box
{
  os_can_callback callback;
  void *context;
};

static void can_callback_delivery(void *context, const void *event)
{
  struct can_callback_box *box = context;
  box->callback(box->context, event);
}

static void can_callback_destroy(void *context)
{
  kmm_free(context);
}

os_result os_can_subscribe(os_can_session *can, uint32_t mask,
                            os_can_callback callback, void *context,
                            os_subscription **out)
{
  struct os_session_core *session;
  struct can_callback_box *box;
  os_result result;

  if (out == NULL)
    {
      return can_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (callback == NULL || mask == 0 || (mask & ~0xffu) != 0)
    {
      return can_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_view_session(can, OS_FAMILY_CAN, &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  box = kmm_malloc(sizeof(*box));
  if (box == NULL)
    {
      return can_result(OS_NO_MEMORY);
    }

  box->callback = callback;
  box->context = context;
  result = os_typed_subscription_create(session, mask,
      can_callback_delivery, box, can_callback_destroy, out);
  if (result.code != OS_OK)
    {
      kmm_free(box);
    }

  return result;
}
