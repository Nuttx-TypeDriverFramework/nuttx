#ifndef __DRIVERS_TYPED_TESTS_HOST_WQUEUE_H
#define __DRIVERS_TYPED_TESTS_HOST_WQUEUE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Dequeue and execute one queued LPWORK item whose argument equals target_arg
 * (or the head LPWORK item when target_arg == NULL). Returns true if an item
 * was executed.
 */
bool os_host_lpwork_pump_once(void *target_arg);

/* Return the number of currently queued LPWORK items matching target_arg
 * (or all queued LPWORK items when target_arg == NULL).
 */
uint32_t os_host_lpwork_pending_count(void *target_arg);

#ifdef __cplusplus
}
#endif

#endif /* __DRIVERS_TYPED_TESTS_HOST_WQUEUE_H */
