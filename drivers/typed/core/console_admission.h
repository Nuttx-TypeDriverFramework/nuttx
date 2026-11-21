#ifndef __DRIVERS_TYPED_CORE_CONSOLE_ADMISSION_H
#define __DRIVERS_TYPED_CORE_CONSOLE_ADMISSION_H

#include "console_admission_layout.h"
#include <generated/typed/product_profile.h>

os_result os_typed_console_admit_uart_view(
    const void *uart_view, struct os_typed_console_admission *token,
    const os_cfg_console_capacity **capacity);
os_result os_typed_console_admission_release(
    struct os_typed_console_admission *token);
bool os_typed_console_affected_busy(const os_device_id *devices,
                                    uint32_t count);
os_result os_typed_console_admission_pool_placement_check(void);

#endif
