#include "soft_uart_backend.h"

#include <string.h>

#define OK_RESULT ((os_result){ OS_OK, OS_DOMAIN_UART, 0, 0 })
#define ERROR_RESULT(code) ((os_result){ (code), OS_DOMAIN_UART, 0, 0 })

static uint64_t now_ns(void)
{
  return (uint64_t)GetTickCount64() * UINT64_C(1000000);
}

void n1_soft_uart_init(struct n1_soft_uart *uart, os_descriptor_id descriptor)
{
  memset(uart, 0, sizeof(*uart));
  InitializeSRWLock(&uart->lock);
  uart->descriptor = descriptor;
}

static os_result describe(void *context, os_uart_capabilities *out)
{
  struct n1_soft_uart *uart = context;
  if (uart == NULL || out == NULL || out->abi.abi_size < sizeof(*out) ||
      out->abi.abi_major != 1)
    {
      return ERROR_RESULT(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  out->abi.abi_size = sizeof(*out);
  out->abi.abi_major = 1;
  out->flags = OS_UART_CAP_RX_STOP;
  out->baudrate_min = 1200;
  out->baudrate_max = 115200;
  out->data_bits_mask = 1u << 8;
  out->rx_ring_max_bytes = 32;
  out->rx_chunk_max_bytes = 8;
  out->max_tx_bytes = N1_SOFT_UART_TX_CAPTURE;
  out->max_requests = 2;
  out->max_packet_bytes = 16;
  out->packet_pool_max_count = 2;
  return OK_RESULT;
}

static os_result configure(void *context, const os_uart_config *desired,
                           os_uart_config *actual)
{
  struct n1_soft_uart *uart = context;
  if (uart == NULL || desired == NULL || actual == NULL ||
      desired->baudrate < 1200 || desired->baudrate > 115200 ||
      desired->data_bits != 8 || desired->parity != OS_UART_PARITY_NONE ||
      desired->stop_half_bits != 2 || desired->flow_control != 0 ||
      desired->rs485_mode != 0 || desired->rx_idle_us != 0)
    {
      return ERROR_RESULT(OS_UNSUPPORTED);
    }

  AcquireSRWLockExclusive(&uart->lock);
  uart->line = *desired;
  *actual = *desired;
  ReleaseSRWLockExclusive(&uart->lock);
  return OK_RESULT;
}

static os_result start_tx(void *context, const os_uart_backend_tx_plan *plan)
{
  struct n1_soft_uart *uart = context;
  if (uart == NULL || plan == NULL || plan->execution != OS_UART_EXEC_PIO ||
      plan->pio_tx == NULL || plan->length == 0 ||
      plan->length > N1_SOFT_UART_TX_CAPTURE)
    {
      return ERROR_RESULT(OS_UNSUPPORTED);
    }

  AcquireSRWLockExclusive(&uart->lock);
  if (uart->tx_active)
    {
      ReleaseSRWLockExclusive(&uart->lock);
      return ERROR_RESULT(OS_BUSY);
    }

  uart->tx = *plan;
  uart->tx_active = 1;
  uart->tx_stop_requested = 0;
  ReleaseSRWLockExclusive(&uart->lock);
  return OK_RESULT;
}

static os_result request_stop_tx(void *context, os_request_id marker)
{
  struct n1_soft_uart *uart = context;
  if (uart == NULL)
    {
      return ERROR_RESULT(OS_INVALID_ARGUMENT);
    }

  AcquireSRWLockExclusive(&uart->lock);
  if (!uart->tx_active || uart->tx.marker != marker)
    {
      ReleaseSRWLockExclusive(&uart->lock);
      return ERROR_RESULT(OS_NOT_FOUND);
    }

  uart->tx_stop_requested = 1;
  ReleaseSRWLockExclusive(&uart->lock);
  return OK_RESULT;
}

static os_result query_tx(void *context, os_request_id marker,
                          os_uart_backend_tx_progress *out)
{
  struct n1_soft_uart *uart = context;
  if (uart == NULL || out == NULL)
    {
      return ERROR_RESULT(OS_INVALID_ARGUMENT);
    }

  AcquireSRWLockShared(&uart->lock);
  if (!uart->tx_active || uart->tx.marker != marker)
    {
      ReleaseSRWLockShared(&uart->lock);
      return ERROR_RESULT(OS_NOT_FOUND);
    }

  memset(out, 0, sizeof(*out));
  out->abi.abi_size = sizeof(*out);
  out->abi.abi_major = 1;
  out->marker = marker;
  out->status = ERROR_RESULT(OS_PENDING);
  ReleaseSRWLockShared(&uart->lock);
  return OK_RESULT;
}

os_result n1_soft_uart_finish_tx(struct n1_soft_uart *uart)
{
  os_uart_backend_tx_progress progress;
  os_descriptor_id descriptor;
  if (uart == NULL)
    {
      return ERROR_RESULT(OS_INVALID_ARGUMENT);
    }

  memset(&progress, 0, sizeof(progress));
  progress.abi.abi_size = sizeof(progress);
  progress.abi.abi_major = 1;
  AcquireSRWLockExclusive(&uart->lock);
  if (!uart->tx_active)
    {
      ReleaseSRWLockExclusive(&uart->lock);
      return ERROR_RESULT(OS_NOT_FOUND);
    }

  progress.marker = uart->tx.marker;
  progress.status = uart->tx_stop_requested ? ERROR_RESULT(OS_CANCELLED) :
                                               OK_RESULT;
  if (!uart->tx_stop_requested)
    {
      memcpy(uart->tx_capture, uart->tx.pio_tx, uart->tx.length);
      uart->tx_capture_length = uart->tx.length;
      progress.bytes_on_wire = uart->tx.length;
      progress.progress_valid = 1;
      progress.uart_tc = 1;
      progress.line_complete_ns = now_ns();
    }

  progress.hardware_quiesced = 1;
  progress.de_released = 1;
  uart->tx_active = 0;
  descriptor = uart->descriptor;
  ReleaseSRWLockExclusive(&uart->lock);
  return os_uart_backend_report_tx(descriptor, &progress);
}

static os_result start_rx(void *context, const os_uart_backend_rx_plan *plan)
{
  struct n1_soft_uart *uart = context;
  uint32_t i;
  if (uart == NULL || plan == NULL || plan->execution != OS_UART_EXEC_PIO ||
      plan->slot_count != 1u)
    {
      return ERROR_RESULT(OS_UNSUPPORTED);
    }

  for (i = 0; i < plan->slot_count; i++)
    {
      if (plan->slots[i].pio_rx == NULL || plan->slots[i].capacity == 0)
        {
          return ERROR_RESULT(OS_INVALID_ARGUMENT);
        }
    }

  AcquireSRWLockExclusive(&uart->lock);
  if (uart->rx_active)
    {
      ReleaseSRWLockExclusive(&uart->lock);
      return ERROR_RESULT(OS_BUSY);
    }

  uart->rx = *plan;
  memset(uart->rx_slot_quiesced, 0, sizeof(uart->rx_slot_quiesced));
  uart->rx_active = 1;
  uart->rx_stop_requested = 0;
  ReleaseSRWLockExclusive(&uart->lock);
  return OK_RESULT;
}

static os_result request_stop_rx(void *context, uint64_t producer_marker)
{
  struct n1_soft_uart *uart = context;
  if (uart == NULL)
    {
      return ERROR_RESULT(OS_INVALID_ARGUMENT);
    }

  AcquireSRWLockExclusive(&uart->lock);
  if (!uart->rx_active || uart->rx.producer_marker != producer_marker)
    {
      ReleaseSRWLockExclusive(&uart->lock);
      return ERROR_RESULT(OS_NOT_FOUND);
    }

  uart->rx_stop_requested = 1;
  ReleaseSRWLockExclusive(&uart->lock);
  return OK_RESULT;
}

static os_result query_rx(void *context, uint64_t producer_marker,
                          os_uart_backend_rx_progress *out)
{
  struct n1_soft_uart *uart = context;
  if (uart == NULL || out == NULL)
    {
      return ERROR_RESULT(OS_INVALID_ARGUMENT);
    }

  AcquireSRWLockShared(&uart->lock);
  if (!uart->rx_active || uart->rx.producer_marker != producer_marker)
    {
      ReleaseSRWLockShared(&uart->lock);
      return ERROR_RESULT(OS_NOT_FOUND);
    }

  memset(out, 0, sizeof(*out));
  out->abi.abi_size = sizeof(*out);
  out->abi.abi_major = 1;
  out->producer_marker = producer_marker;
  ReleaseSRWLockShared(&uart->lock);
  return OK_RESULT;
}

os_result n1_soft_uart_produce(struct n1_soft_uart *uart,
                                const unsigned char *bytes, uint32_t length)
{
  os_uart_backend_rx_progress progress;
  os_descriptor_id descriptor;
  uint32_t slot;
  if (uart == NULL || bytes == NULL || length == 0)
    {
      return ERROR_RESULT(OS_INVALID_ARGUMENT);
    }

  AcquireSRWLockExclusive(&uart->lock);
  if (!uart->rx_active || uart->rx_stop_requested)
    {
      ReleaseSRWLockExclusive(&uart->lock);
      return ERROR_RESULT(OS_UNAVAILABLE);
    }

  for (slot = 0; slot < uart->rx.slot_count; slot++)
    {
      if (!uart->rx_slot_quiesced[slot] &&
          length <= uart->rx.slots[slot].capacity)
        {
          break;
        }
    }

  if (slot == uart->rx.slot_count)
    {
      ReleaseSRWLockExclusive(&uart->lock);
      return ERROR_RESULT(OS_NO_MEMORY);
    }

  memcpy(uart->rx.slots[slot].pio_rx, bytes, length);
  uart->rx_slot_quiesced[slot] = 1;
  memset(&progress, 0, sizeof(progress));
  progress.abi.abi_size = sizeof(progress);
  progress.abi.abi_major = 1;
  progress.producer_marker = uart->rx.producer_marker;
  progress.slot = uart->rx.slots[slot].slot;
  progress.valid_bytes = length;
  progress.slot_quiesced = 1;
  descriptor = uart->descriptor;
  ReleaseSRWLockExclusive(&uart->lock);
  return os_uart_backend_report_rx(descriptor, &progress);
}

os_result n1_soft_uart_finish_rx_stop(struct n1_soft_uart *uart)
{
  os_uart_backend_rx_progress progress;
  os_descriptor_id descriptor;
  uint32_t slot;
  os_result result;
  if (uart == NULL)
    {
      return ERROR_RESULT(OS_INVALID_ARGUMENT);
    }

  AcquireSRWLockExclusive(&uart->lock);
  if (!uart->rx_active || !uart->rx_stop_requested)
    {
      ReleaseSRWLockExclusive(&uart->lock);
      return ERROR_RESULT(OS_INVALID_CONTEXT);
    }

  descriptor = uart->descriptor;
  for (slot = 0; slot < uart->rx.slot_count; slot++)
    {
      if (uart->rx_slot_quiesced[slot])
        {
          continue;
        }

      memset(&progress, 0, sizeof(progress));
      progress.abi.abi_size = sizeof(progress);
      progress.abi.abi_major = 1;
      progress.producer_marker = uart->rx.producer_marker;
      progress.slot = uart->rx.slots[slot].slot;
      progress.slot_quiesced = 1;
      uart->rx_slot_quiesced[slot] = 1;
      ReleaseSRWLockExclusive(&uart->lock);
      result = os_uart_backend_report_rx(descriptor, &progress);
      if (result.code != OS_OK)
        {
          return result;
        }

      AcquireSRWLockExclusive(&uart->lock);
    }

  memset(&progress, 0, sizeof(progress));
  progress.abi.abi_size = sizeof(progress);
  progress.abi.abi_major = 1;
  progress.producer_marker = uart->rx.producer_marker;
  progress.slot = uart->rx.slots[0].slot;
  progress.producer_quiesced = 1;
  uart->rx_active = 0;
  ReleaseSRWLockExclusive(&uart->lock);
  return os_uart_backend_report_rx(descriptor, &progress);
}

static os_result shutdown_backend(void *context)
{
  struct n1_soft_uart *uart = context;
  if (uart == NULL)
    {
      return ERROR_RESULT(OS_INVALID_ARGUMENT);
    }

  AcquireSRWLockShared(&uart->lock);
  if (uart->tx_active || uart->rx_active)
    {
      ReleaseSRWLockShared(&uart->lock);
      return ERROR_RESULT(OS_BUSY);
    }

  ReleaseSRWLockShared(&uart->lock);
  return OK_RESULT;
}

const os_uart_backend_ops n1_soft_uart_ops =
{
  .abi = { sizeof(os_uart_backend_ops), 1, 0 },
  .describe = describe,
  .configure = configure,
  .start_tx = start_tx,
  .request_stop_tx = request_stop_tx,
  .query_tx = query_tx,
  .start_rx = start_rx,
  .request_stop_rx = request_stop_rx,
  .query_rx = query_rx,
  .set_break = NULL,
  .shutdown = shutdown_backend
};
