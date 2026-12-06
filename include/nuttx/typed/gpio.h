#ifndef __INCLUDE_NUTTX_TYPED_GPIO_H
#define __INCLUDE_NUTTX_TYPED_GPIO_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_gpio
{
  uint32_t v; /* (generation << 16) | slot_index */
} os_gpio;

_Static_assert(sizeof(os_gpio) == 4u, "os_gpio handle must be 4 bytes");
#define OS_GPIO_INVALID ((os_gpio){ 0u })

typedef struct os_gpio_alias
{
  const char *name;
  bool        optional;
} os_gpio_alias;

typedef enum os_gpio_level
{
  OS_GPIO_INACTIVE = 0u,
  OS_GPIO_ACTIVE   = 1u
} os_gpio_level;

typedef enum os_gpio_direction
{
  OS_GPIO_DIR_INPUT  = 0u,
  OS_GPIO_DIR_OUTPUT = 1u
} os_gpio_direction;

typedef enum os_gpio_drive
{
  OS_GPIO_DRIVE_PUSH_PULL  = 0u,
  OS_GPIO_DRIVE_OPEN_DRAIN = 1u
} os_gpio_drive;

typedef enum os_gpio_pull
{
  OS_GPIO_PULL_NONE = 0u,
  OS_GPIO_PULL_UP   = 1u,
  OS_GPIO_PULL_DOWN = 2u
} os_gpio_pull;

/* Logical edge mask (automatically mapped to physical rising/falling via active_low) */
typedef enum os_gpio_edge
{
  OS_GPIO_EDGE_NONE       = 0u,
  OS_GPIO_EDGE_ACTIVATE   = 1u << 0, /* INACTIVE -> ACTIVE */
  OS_GPIO_EDGE_DEACTIVATE = 1u << 1, /* ACTIVE -> INACTIVE */
  OS_GPIO_EDGE_BOTH       = (1u << 0) | (1u << 1)
} os_gpio_edge;

#define OS_GPIO_EV_ALL (OS_GPIO_EDGE_ACTIVATE | OS_GPIO_EDGE_DEACTIVATE)

typedef enum os_gpio_caps
{
  OS_GPIO_CAP_NONE   = 0u,
  OS_GPIO_CAP_INPUT  = 1u << 0,
  OS_GPIO_CAP_OUTPUT = 1u << 1,
  OS_GPIO_CAP_IRQ    = 1u << 2
} os_gpio_caps;

typedef struct os_gpio_event
{
  uint64_t      timestamp_ns;
  os_gpio_edge  edge;
  os_gpio_level level;
  uint32_t      seq;
} os_gpio_event;

typedef struct os_gpio_listener
{
  void (*on_edge)(struct os_gpio_listener *self, const os_gpio_event *event);
} os_gpio_listener;

/* Static capability and configuration snapshot (immutable) */
typedef struct os_gpio_info
{
  os_gpio_direction direction;
  os_gpio_drive     drive;
  os_gpio_pull      pull;
  uint32_t          caps;
  uint32_t          debounce_ms;
  bool              active_low;
} os_gpio_info;

/* Dynamic runtime statistics */
typedef struct os_gpio_state
{
  uint32_t edge_count;
} os_gpio_state;

/* Lifecycle */
os_result os_gpio_open(const os_gpio_alias *alias, os_gpio *out);
os_result os_gpio_open_path(const char *path, os_gpio *out);
os_result os_gpio_open_device(const struct os_device_desc *dev, os_gpio *out);
os_result os_gpio_close(os_gpio gpio, os_deadline deadline);

/* Core I/O, static info, and dynamic state */
os_result os_gpio_read(os_gpio gpio, os_gpio_level *out_level);
os_result os_gpio_write(os_gpio gpio, os_gpio_level level);
os_result os_gpio_toggle(os_gpio gpio);
os_result os_gpio_get_info(os_gpio gpio, os_gpio_info *out);
os_result os_gpio_get_state(os_gpio gpio, os_gpio_state *out);

/* Edge listener and synchronous blocking wait (zero background threads) */
os_result os_gpio_set_listener(os_gpio gpio,
                               os_gpio_listener *listener,
                               uint32_t edge_mask);
os_result os_gpio_wait_edge(os_gpio gpio,
                            uint32_t edge_mask,
                            os_gpio_event *out_event,
                            os_deadline deadline);
os_result os_gpio_abort(os_gpio gpio);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_GPIO_H */
