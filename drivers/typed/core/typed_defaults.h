#ifndef __DRIVERS_TYPED_CORE_TYPED_DEFAULTS_H
#define __DRIVERS_TYPED_CORE_TYPED_DEFAULTS_H

#include <nuttx/config.h>

#if defined(__has_include)
#  if __has_include(<generated/typed/product_profile.h>)
#    include <generated/typed/product_profile.h>
#  endif
#endif

/* Core registry, boot & provider static bounds */

#ifndef OS_CFG_MAX_DEVICES
#  define OS_CFG_MAX_DEVICES 32u
#endif

#ifndef OS_CFG_MAX_PROVIDERS
#  define OS_CFG_MAX_PROVIDERS 16u
#endif

#if !defined(__ELF__)
#  ifndef OS_CFG_MAX_INIT_ENTRIES
#    define OS_CFG_MAX_INIT_ENTRIES 32u
#  endif

#  ifndef OS_CFG_MAX_DRIVERS
#    define OS_CFG_MAX_DRIVERS 16u
#  endif
#endif

/* Session, Local-COM handle, request & subscription bounds */

#ifndef OS_CFG_MAX_SESSIONS
#  define OS_CFG_MAX_SESSIONS 8u
#endif

#ifndef OS_CFG_MAX_COM_HANDLES
#  define OS_CFG_MAX_COM_HANDLES (OS_CFG_MAX_SESSIONS * 3u)
#endif

#ifndef OS_CFG_MAX_REQUESTS
#  define OS_CFG_MAX_REQUESTS 16u
#endif

#ifndef OS_CFG_MAX_SUBSCRIPTIONS
#  define OS_CFG_MAX_SUBSCRIPTIONS 16u
#endif

#ifndef OS_CFG_SUB_EVENT_RING_DEPTH
#  define OS_CFG_SUB_EVENT_RING_DEPTH 16u
#endif

#ifndef OS_CFG_SUB_EVENT_MAX_BYTES
#  define OS_CFG_SUB_EVENT_MAX_BYTES 64u
#endif

#ifndef OS_CFG_NAMESPACE_CURSORS
#  define OS_CFG_NAMESPACE_CURSORS 2u
#endif

/* Worker thread parameters */

#ifndef OS_CFG_CORE_ENGINE_STACK_BYTES
#  define OS_CFG_CORE_ENGINE_STACK_BYTES 4096u
#endif

#ifndef OS_CFG_CORE_DISPATCHER_STACK_BYTES
#  define OS_CFG_CORE_DISPATCHER_STACK_BYTES 4096u
#endif

#ifndef OS_CFG_CORE_ENGINE_PRIORITY
#  define OS_CFG_CORE_ENGINE_PRIORITY 100
#endif

#ifndef OS_CFG_CORE_DISPATCHER_PRIORITY
#  define OS_CFG_CORE_DISPATCHER_PRIORITY 98
#endif

#ifndef OS_CFG_CORE_ENGINE_STEPS_PER_ROUND
#  define OS_CFG_CORE_ENGINE_STEPS_PER_ROUND 16u
#endif

#ifndef OS_CFG_CORE_DISPATCH_EVENTS_PER_ROUND
#  define OS_CFG_CORE_DISPATCH_EVENTS_PER_ROUND 16u
#endif

#endif /* __DRIVERS_TYPED_CORE_TYPED_DEFAULTS_H */
