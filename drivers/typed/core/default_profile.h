/* The caller owns a live Session reference. The typed view is borrowed from
 * that Session's pinned publication frame until the caller releases it. */
#ifndef __DRIVERS_TYPED_CORE_DEFAULT_PROFILE_H
#define __DRIVERS_TYPED_CORE_DEFAULT_PROFILE_H

#include "internal.h"
#include <generated/typed/typed_source_projection.h>
#include <generated/typed/product_profile.h>

os_result os_typed_session_default_get(
    struct os_session_core *session, os_typed_source_key key,
    const void **out_view, uint32_t *out_view_bytes);
os_result os_typed_session_uart_capacity(
    struct os_session_core *session, const os_cfg_uart_capacity **out);

#endif
