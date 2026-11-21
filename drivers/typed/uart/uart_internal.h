#ifndef __DRIVERS_TYPED_UART_INTERNAL_H
#define __DRIVERS_TYPED_UART_INTERNAL_H

#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/resource.h>
#include <nuttx/typed/request.h>
#include <nuttx/spinlock.h>
#include <nuttx/semaphore.h>
#include <stdbool.h>

struct os_session_core;
struct uart_adapter;
struct uart_transfer;

struct os_uart_rx_lease
{
  struct uart_adapter *adapter;
  struct os_session_core *session;
  uint32_t slot;
  uint32_t packet;
  uint32_t live;
};

/* These are the physical rows measured by the TargetAbi UART pool probe. */
struct os_uart_rx_chunk_slot
{
  struct os_uart_rx_lease lease;
  os_uart_backend_rx_slot backend;
  os_uart_rx_view view;
  os_uart_backend_rx_progress reported;
  os_dma_mapping *mapping;
  uint32_t mapping_submitted;
  uint32_t mapping_done;
  uint64_t producer_marker;
  uint32_t owner;
  uint64_t ready_order;
  uint32_t report_pending;
  uint32_t slot_quiesced_seen;
};

struct os_uart_packet_slot
{
  struct os_uart_rx_lease lease;
  os_uart_rx_view view;
  uint8_t *payload;
  uint32_t capacity;
  uint32_t owner;
  uint64_t ready_order;
};

struct os_uart_assembler_state
{
  uint32_t slot;
  uint32_t length;
  uint32_t discarded_bytes;
  uint32_t prev_cr;
  uint32_t discarding;
  uint32_t drop_reason;
  uint32_t drop_bytes_valid;
  uint32_t drop_packets_valid;
  uint64_t first_timestamp_ns;
  uint32_t timestamp_valid;
};

struct os_uart_packet_receipt
{
  os_uart_event event;
  struct uart_adapter *adapter;
  uint32_t active;
};

struct os_uart_subscriber
{
  os_uart_callback callback;
  void *context;
  struct uart_adapter *adapter;
  uint32_t active;
  uint32_t packet_receiver;
};

struct os_uart_session_record
{
  struct os_session_core *session;
  struct uart_adapter *adapter;
  os_uart_rx_profile profile;
  os_uart_capabilities caps;
  os_uart_state last_state;
  uint32_t in_use;
};

#define UART_SLOT_FREE       0u
#define UART_SLOT_PRODUCER   1u
#define UART_SLOT_READY      2u
#define UART_SLOT_APP_LEASED 3u
#define UART_SLOT_ASSEMBLING 4u

struct uart_adapter
{
  const os_uart_backend_ops *ops;
  void *context;
  os_uart_capabilities caps;
  os_uart_config config;
  os_uart_state state;
  struct os_session_core *session;
  struct os_uart_session_record *session_record;
  os_uart_rx_profile profile;
  os_uart_rx_drop close_partial_drop;
  os_uart_open_options open_options;
  struct os_session_core *pending_session;
  os_descriptor_id descriptor;
  os_epoch report_epoch;
  os_uart_backend_rx_plan rx_plan;
  os_uart_backend_rx_slot *backend_slots;
  struct os_uart_rx_chunk_slot *chunks;
  struct os_uart_packet_slot *packets;
  struct os_uart_packet_receipt *receipts;
  struct os_uart_packet_receipt *diag_receipts;
  struct os_uart_subscriber *subscribers;
  struct os_uart_assembler_state *assembler;
  uint32_t chunk_count;
  uint32_t rx_waiters;
  uint32_t chunk_bytes;
  uint32_t ring_bytes;
  uint8_t *rx_bytes;
  uint32_t packet_count;
  uint32_t receipt_count;
  uint32_t diag_receipt_count;
  uint32_t subscriber_count;
  uint32_t packet_receiver_max;
  uint32_t packet_receiver_used;
  uint64_t next_packet_id;
  uint64_t next_ready_order;
  uint64_t tx_accepted;
  uint64_t tx_settled;
  uint64_t drain_watermark;
  uint64_t drain_start;
  os_result drain_failure;
  bool drain_waiting;
  uint32_t tx_request_quota;
  uint32_t tx_copy_quota;
  uint32_t tx_request_used;
  uint32_t tx_copy_used;
  uint32_t tx_reserving;
  struct uart_transfer *tx_head;
  struct uart_transfer *tx_tail;
  struct uart_transfer *transfers;
  uint8_t *copy_bytes;
  uint64_t next_producer_marker;
  os_resource_group *rx_channel;
  uint32_t rx_execution;
  uint32_t rx_stop_requested;
  sem_t rx_changed;
  sem_t tx_changed;
  bool configured;
  bool tx_active;
  bool break_active;
  bool opened;
  bool rx_active;
  bool rx_starting;
  bool rx_quiesced;
  bool rx_final_seen;
  bool rx_producer_lease;
  bool rx_bound;
  bool closing;
  bool configuring;
  bool close_finalized;
  bool close_partial_pending;
  bool failed_open_shutdown;
  bool failed_open;
  bool rs485_tx_wait;
};

/* Feed one confirmed, contiguous byte. Completion and discard are returned
 * to the RX worker, which publishes notifications outside the short lock. */
void uart_packet_feed(struct uart_adapter *adapter, uint8_t byte,
                      uint64_t timestamp_ns, uint32_t timestamp_valid,
                      uint32_t *completed_slot, os_uart_rx_drop *drop);
void uart_packet_gap(struct uart_adapter *adapter, uint32_t reason,
                     os_uart_rx_drop *drop);
os_result uart_packet_publish(struct uart_adapter *adapter, uint32_t slot);
os_result uart_diag_publish(struct uart_adapter *adapter,
                            const os_uart_event *event);
void uart_state_publish(struct uart_adapter *adapter);
struct uart_adapter *uart_find_adapter(os_descriptor_id descriptor);
void uart_state_set(struct uart_adapter *adapter, uint32_t state);
void uart_rx_worker(void *context);
os_result uart_rx_start(struct uart_adapter *adapter, bool control_owned);
os_result uart_rx_stop(struct uart_adapter *adapter);
os_result uart_rx_cleanup(struct uart_adapter *adapter);

#endif
