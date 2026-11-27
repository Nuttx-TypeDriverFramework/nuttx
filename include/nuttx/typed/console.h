#ifndef __INCLUDE_NUTTX_TYPED_CONSOLE_H
#define __INCLUDE_NUTTX_TYPED_CONSOLE_H

#include <nuttx/typed/types.h>

#ifdef __cplusplus
extern "C" {
#endif

void os_console_early_initialize(void);
os_result os_console_late_initialize(void);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_CONSOLE_H */
