#ifndef __INCLUDE_NUTTX_TYPED_REQUEST_H
#define __INCLUDE_NUTTX_TYPED_REQUEST_H

#include <nuttx/typed/types.h>

#ifdef __cplusplus
extern "C" {
#endif

os_result os_request_wait(os_request *request, os_deadline deadline,
                          os_request_result *out);
os_result os_request_get_result(os_request *request, os_request_result *out);
os_result os_request_cancel(os_request *request);
os_result os_request_wait_callbacks(os_request *request, os_deadline deadline);
os_result os_request_release(os_request *request);

os_result os_subscription_close(os_subscription *subscription,
                                os_deadline deadline);
os_result os_subscription_release(os_subscription *subscription);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_REQUEST_H */
