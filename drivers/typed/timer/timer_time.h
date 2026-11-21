#ifndef __DRIVERS_TYPED_TIMER_TIME_H
#define __DRIVERS_TYPED_TIMER_TIME_H

#include <nuttx/typed/backend/timer.h>

os_result os_typed_timer_time_from_ticks(
    const os_timer_counter_sample *anchor, uint64_t event_ticks,
    uint64_t event_epoch, uint64_t *out_monotonic_ns);

#endif
