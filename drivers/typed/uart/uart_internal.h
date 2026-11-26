#ifndef __DRIVERS_TYPED_UART_UART_INTERNAL_H
#define __DRIVERS_TYPED_UART_UART_INTERNAL_H

#include "drivers/typed/core/internal.h"

#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/uart.h>

#ifndef OS_CFG_UARTS_COUNT
#  define OS_CFG_UARTS_COUNT 4u
#endif

#ifndef OS_CFG_UART_MAX_CHUNKS
#  define OS_CFG_UART_MAX_CHUNKS 8u
#endif

#ifndef OS_CFG_UART_RX_POOL_BYTES
#  define OS_CFG_UART_RX_POOL_BYTES 2048u
#endif

#ifndef OS_CFG_UART_MAX_PACKETS
#  define OS_CFG_UART_MAX_PACKETS 8u
#endif

#ifndef OS_CFG_UART_PACKET_POOL_BYTES
#  define OS_CFG_UART_PACKET_POOL_BYTES 1024u
#endif

#ifndef OS_CFG_UART_MAX_TX_REQUESTS
#  define OS_CFG_UART_MAX_TX_REQUESTS 4u
#endif

#ifndef OS_CFG_UART_TX_COPY_BYTES
#  define OS_CFG_UART_TX_COPY_BYTES 512u
#endif

enum uart_slot_owner
{
  UART_SLOT_FREE = 0u,
  UART_SLOT_PREPARING,
  UART_SLOT_PREPARED,
  UART_SLOT_PRODUCER,
  UART_SLOT_READY,
  UART_SLOT_APP_LEASED,
  UART_SLOT_ASSEMBLING
};

struct os_uart_port;

struct os_uart_rx_lease
{
  struct os_uart_port *port;
  struct os_session_core *session;
  uint32_t slot_index;
  bool is_packet;
  bool live;
};

struct os_uart_chunk_slot
{
  os_uart_backend_rx_slot backend;
  os_uart_backend_rx_progress reported;
  os_dma_mapping *mapping;
  os_uart_rx_view view;
  struct os_uart_rx_lease lease;
  uint64_t producer_marker;
  uint64_t ready_order;
  uint8_t owner;
  bool report_pending;
  bool slot_quiesced_seen;
};

struct os_uart_packet_slot
{
  uint8_t *payload;
  uint32_t capacity;
  os_uart_rx_view view;
  struct os_uart_rx_lease lease;
  uint64_t ready_order;
  uint8_t owner;
};

struct os_uart_assembler
{
  uint32_t slot;
  uint32_t length;
  uint32_t discarded_bytes;
  uint32_t drop_reason;
  uint64_t first_timestamp_ns;
  uint8_t timestamp_valid;
  uint8_t prev_cr;
  uint8_t discarding;
  uint8_t drop_bytes_valid;
  uint8_t drop_packets_valid;
};

struct os_uart_tx_item
{
  struct os_uart_port *port;
  struct os_uart_tx_item *next;
  os_request *request;
  os_uart_completion completion;
  void *completion_ctx;
  os_uart_backend_tx_plan plan;
  os_uart_progress progress;
  os_dma_mapping *mapping;
  uint32_t copy_offset;
  uint32_t copy_length;
  uint32_t stop_reason_code;
  bool in_use;
  bool queued;
  bool started;
  bool backend_active;
  bool stop_sent;
  bool done_reported;
  os_uart_backend_tx_progress hw_report;
};

struct os_uart_port
{
  _Alignas(64) uint8_t rx_bytes[OS_CFG_UART_RX_POOL_BYTES];
  uint8_t packet_bytes[OS_CFG_UART_PACKET_POOL_BYTES];
  uint8_t tx_copy_buf[OS_CFG_UART_TX_COPY_BYTES];

  spinlock_t lock;
  os_device_id device_id;
  const os_device_boot_desc *dev;
  const os_uart_backend_ops *ops;
  void *backend_ctx;
  os_uart_capabilities caps;

  struct os_session_core *session;
  os_uart_config config;
  os_uart_rx_profile profile;
  os_uart_state state;

  struct os_uart_chunk_slot chunks[OS_CFG_UART_MAX_CHUNKS];
  os_uart_backend_rx_slot rx_initial_slots[OS_CFG_UART_MAX_CHUNKS];
  struct os_uart_packet_slot packets[OS_CFG_UART_MAX_PACKETS];
  struct os_uart_assembler asm_state;
  struct os_uart_tx_item transfers[OS_CFG_UART_MAX_TX_REQUESTS];

  os_uart_backend_rx_plan rx_plan;
  void *rx_dma_token;
  void *tx_dma_token;
  uint64_t next_producer_marker;
  uint64_t next_ready_order;
  uint64_t next_packet_id;
  uint32_t rx_next_slot_id;
  uint32_t rx_preparing_count;
  uint32_t chunk_count;
  uint32_t chunk_bytes;
  uint32_t packet_count;
  uint32_t packet_stride;
  uint32_t tx_quota;
  uint32_t tx_copy_quota;
  uint32_t tx_used;
  uint32_t tx_copy_used;

  struct os_uart_tx_item *tx_head;
  struct os_uart_tx_item *tx_tail;

  bool in_use;
  bool opened;
  bool configured;
  bool configuring;
  bool closing;
  bool tx_active;
  bool rs485_tx_wait;
  bool rx_active;
  bool rx_starting;
  bool rx_quiesced;
  bool rx_stop_requested;
  bool rx_stop_sent;
  bool rx_final_seen;

  sem_t rx_sem;
  sem_t drain_sem;
};

static inline os_result uart_res(uint32_t code)
{
  return os_typed_res(code, OS_DOMAIN_UART, 0u, 0u);
}

static inline uint32_t uart_event_bit(uint32_t kind)
{
  return (kind >= 1u && kind <= 31u) ? OS_UART_EVENT_BIT(kind) : 0u;
}

static inline const os_uart_port_config *uart_port_cfg(
    const os_device_boot_desc *dev)
{
  return dev != NULL ? (const os_uart_port_config *)dev->family_config : NULL;
}

static inline uint8_t uart_rx_mode(const os_device_boot_desc *dev)
{
  const os_uart_port_config *cfg = uart_port_cfg(dev);
  return cfg != NULL ? cfg->rx_mode : OS_TRANSPORT_MODE_PIO;
}

static inline uint8_t uart_tx_mode(const os_device_boot_desc *dev)
{
  const os_uart_port_config *cfg = uart_port_cfg(dev);
  return cfg != NULL ? cfg->tx_mode : OS_TRANSPORT_MODE_PIO;
}

static inline const os_dma_link_desc *uart_rx_dma_link(
    const os_device_boot_desc *dev)
{
  const os_uart_port_config *cfg = uart_port_cfg(dev);
  return cfg != NULL ? cfg->rx_dma : NULL;
}

static inline const os_dma_link_desc *uart_tx_dma_link(
    const os_device_boot_desc *dev)
{
  const os_uart_port_config *cfg = uart_port_cfg(dev);
  return cfg != NULL ? cfg->tx_dma : NULL;
}

/* Core lookup & helpers (uart_core.c) */

struct os_uart_port *uart_find_port(os_device_id device_id);
os_result uart_resolve_session(os_uart_session *uart,
                               struct os_session_core **out_session,
                               struct os_uart_port **out_port);
void uart_publish_event(struct os_uart_port *port, const os_uart_event *ev);
void uart_set_state(struct os_uart_port *port, uint32_t new_state);

/* TX internal hooks (uart_tx.c) */

void uart_tx_worker(void *ctx);

/* RX internal hooks (uart_rx.c) */

os_result uart_rx_start(struct os_uart_port *port);
void uart_rx_request_stop(struct os_uart_port *port);
os_result uart_rx_stop_and_wait(struct os_uart_port *port,
                                os_deadline deadline);
void uart_rx_pump(struct os_session_core *session);
void uart_rx_cleanup_all(struct os_uart_port *port);

#endif /* __DRIVERS_TYPED_UART_UART_INTERNAL_H */
