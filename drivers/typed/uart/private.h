#ifndef __DRIVERS_TYPED_UART_PRIVATE_H
#define __DRIVERS_TYPED_UART_PRIVATE_H

#include "uart_internal.h"

#define UART_SEND_OPERATION ((OS_DOMAIN_UART << 16) | 1u)

struct uart_transfer
{
  os_uart_backend_tx_plan plan;
  os_uart_backend_tx_progress reported;
  os_uart_progress result;
  os_result cleanup_error;
  os_uart_completion completion;
  void *completion_context;
  os_request *request;
  struct uart_adapter *adapter;
  os_dma_mapping *mapping;
  os_resource_group *channel;
  uint8_t *owned_tx;
  struct uart_transfer *next;
  uint32_t copy_offset;
  uint32_t copy_length;
  uint64_t sequence;
  os_descriptor_id descriptor;
  bool occupied;
  bool queued;
  bool started;
  bool report_seen;
  bool settled;
  bool mapping_submitted;
  bool mapping_done;
  uint32_t cleanup_retries;
};

extern spinlock_t g_uart_lock;
os_result uart_result(uint32_t code);
os_result os_uart_validate_default_options(
    const os_uart_default_options *options, uint32_t byte_length);
void uart_transfer_destroy(void *payload);
void uart_tx_worker(void *context);
void uart_tx_finish(struct uart_transfer *transfer, os_result status);
os_result uart_tx_retry_retained(struct uart_adapter *adapter);
os_result uart_tx_retained_error(struct uart_adapter *adapter);

#endif
