#include "tests/typed/core_uart/soft_uart_backend.h"

#include <string.h>

#define OK_RESULT          ((os_result){ OS_OK, OS_DOMAIN_UART, 0, 0 })
#define ERROR_RESULT(code) ((os_result){ (code), OS_DOMAIN_UART, 0, 0 })

extern void n1_fixture_dma_set_idle(bool idle);
extern void *n1_fixture_dma_token(void);

static uint64_t now_ns(void)
{
  return (uint64_t)GetTickCount64() * UINT64_C(1000000);
}

void n1_soft_uart_init(struct n1_soft_uart *uart, os_device_id device_id)
{
  memset(uart, 0, sizeof(*uart));
  InitializeSRWLock(&uart->lock);
  uart->device_id = device_id;
  uart->rx_can_pause = true;
}

static os_result describe(void *context, os_uart_capabilities *out)
{
  struct n1_soft_uart *uart = context;
  bool primary;

  if (uart == NULL || out == NULL)
    {
      return ERROR_RESULT(OS_INVALID_ARGUMENT);
    }

  primary = uart->device_id == 1u;
  memset(out, 0, sizeof(*out));
  out->flags = uart->rx_can_pause ? OS_UART_CAP_RX_STOP : 0u;
  out->baudrate_min = 1200u;
  out->baudrate_max = 115200u;
  out->data_bits_mask = 1u << 8;
  out->rx_ring_max_bytes = primary ? 32u : 128u;
  out->rx_chunk_max_bytes = primary ? 8u : 32u;
  out->max_tx_bytes = N1_SOFT_UART_TX_CAPTURE;
  out->max_requests = primary ? 2u : 8u;
  out->max_packet_bytes = primary ? 16u : 64u;
  out->packet_pool_max_count = primary ? 2u : 4u;
  return OK_RESULT;
}

static os_result configure(void *context, const os_uart_config *desired,
                           os_uart_config *actual)
{
  struct n1_soft_uart *uart = context;
  if (uart == NULL || desired == NULL || actual == NULL ||
      desired->baudrate < 1200u || desired->baudrate > 115200u ||
      desired->data_bits != 8u || desired->parity != OS_UART_PARITY_NONE ||
      desired->stop_half_bits != 2u || desired->flow_control != 0u ||
      desired->rs485_mode != 0u || desired->rx_idle_us != 0u)
    {
      return ERROR_RESULT(OS_UNSUPPORTED);
    }

  if (uart->configure_enter_event != NULL)
    {
      SetEvent(uart->configure_enter_event);
    }

  if (uart->configure_continue_event != NULL)
    {
      (void)WaitForSingleObject(uart->configure_continue_event, 2000u);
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
  enum n1_tx_start action;

  if (uart == NULL || plan == NULL || plan->execution != OS_UART_EXEC_PIO ||
      plan->pio_tx == NULL || plan->length == 0u ||
      plan->length > N1_SOFT_UART_TX_CAPTURE)
    {
      return ERROR_RESULT(OS_UNSUPPORTED);
    }

  if (uart->start_tx_enter_event != NULL)
    {
      SetEvent(uart->start_tx_enter_event);
    }

  if (uart->start_tx_continue_event != NULL)
    {
      (void)WaitForSingleObject(uart->start_tx_continue_event, 2000u);
    }

  AcquireSRWLockExclusive(&uart->lock);
  if (uart->tx_active)
    {
      ReleaseSRWLockExclusive(&uart->lock);
      return ERROR_RESULT(OS_BUSY);
    }

  action = uart->next_tx_start;
  uart->next_tx_start = N1_TX_DEFERRED;
  if (action == N1_TX_REJECT)
    {
      ReleaseSRWLockExclusive(&uart->lock);
      return (os_result){ OS_IO_ERROR, OS_DOMAIN_UART, 0, 17u };
    }

  uart->tx = *plan;
  uart->tx_active = 1u;
  uart->tx_stop_requested = 0u;
  ReleaseSRWLockExclusive(&uart->lock);
  if (action == N1_TX_COMPLETE_INLINE)
    {
      return n1_soft_uart_finish_tx(uart);
    }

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

  uart->tx_stop_requested = 1u;
  if (uart->tx_stop_event != NULL)
    {
      SetEvent(uart->tx_stop_event);
    }

  ReleaseSRWLockExclusive(&uart->lock);
  return OK_RESULT;
}

os_result n1_soft_uart_finish_tx(struct n1_soft_uart *uart)
{
  os_uart_backend_tx_progress progress;
  os_device_id dev_id;

  if (uart == NULL)
    {
      return ERROR_RESULT(OS_INVALID_ARGUMENT);
    }

  memset(&progress, 0, sizeof(progress));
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
      progress.progress_valid = 1u;
      progress.uart_tc = 1u;
      progress.line_complete_ns = now_ns();
    }

  progress.hardware_quiesced = 1u;
  progress.de_released = 1u;
  uart->tx_active = 0u;
  dev_id = uart->device_id;
  ReleaseSRWLockExclusive(&uart->lock);
  return os_uart_backend_report_tx(dev_id, &progress);
}

static os_result start_rx(void *context, const os_uart_backend_rx_plan *plan)
{
  struct n1_soft_uart *uart = context;
  uint32_t i;

  if (uart == NULL || plan == NULL || plan->slot_count == 0u ||
      plan->slot_count > N1_SOFT_UART_RX_SLOTS)
    {
      return ERROR_RESULT(OS_UNSUPPORTED);
    }

  for (i = 0u; i < plan->slot_count; i++)
    {
      const os_uart_backend_rx_slot *slot = &plan->slots[i];
      if (slot->slot != i || slot->capacity == 0u ||
          (plan->execution == OS_UART_EXEC_DMA ?
           (plan->dma_token != n1_fixture_dma_token() || slot->pio_rx != NULL ||
            slot->dma.bus_addr == 0u || slot->dma.length < slot->capacity) :
           (plan->execution != OS_UART_EXEC_PIO || plan->dma_token != NULL ||
            slot->pio_rx == NULL)))
        {
          return ERROR_RESULT(OS_INVALID_ARGUMENT);
        }
    }

  if (uart->start_rx_enter_event != NULL)
    {
      SetEvent(uart->start_rx_enter_event);
    }

  if (uart->start_rx_continue_event != NULL)
    {
      (void)WaitForSingleObject(uart->start_rx_continue_event, 2000u);
    }

  AcquireSRWLockExclusive(&uart->lock);
  if (uart->rx_active)
    {
      ReleaseSRWLockExclusive(&uart->lock);
      return ERROR_RESULT(OS_BUSY);
    }

  uart->rx = *plan;
  memcpy(uart->rx_slots, plan->slots, plan->slot_count * sizeof(*plan->slots));
  uart->rx.slots = uart->rx_slots;
  memset(uart->rx_slot_quiesced, 0, sizeof(uart->rx_slot_quiesced));
  uart->rx_active = 1u;
  uart->rx_stop_requested = 0u;
  if (plan->execution == OS_UART_EXEC_DMA)
    {
      n1_fixture_dma_set_idle(false);
    }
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

  uart->rx_stop_requested = 1u;
  ReleaseSRWLockExclusive(&uart->lock);
  return OK_RESULT;
}

os_result n1_soft_uart_produce(struct n1_soft_uart *uart,
                               const unsigned char *bytes, uint32_t length,
                               uint32_t errors)
{
  os_uart_backend_rx_progress progress;
  os_device_id dev_id;
  uint32_t slot;
  uint8_t *target;

  if (uart == NULL || bytes == NULL || (length == 0u && errors == 0u))
    {
      return ERROR_RESULT(OS_INVALID_ARGUMENT);
    }

  AcquireSRWLockExclusive(&uart->lock);
  if (!uart->rx_active || uart->rx_stop_requested)
    {
      ReleaseSRWLockExclusive(&uart->lock);
      return ERROR_RESULT(OS_UNAVAILABLE);
    }

  for (slot = 0u; slot < uart->rx.slot_count; slot++)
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

  target = uart->rx.execution == OS_UART_EXEC_DMA ?
           (uint8_t *)uart->rx.slots[slot].dma.bus_addr :
           uart->rx.slots[slot].pio_rx;
  memcpy(target, bytes, length);
  uart->rx_slot_quiesced[slot] = 1u;
  memset(&progress, 0, sizeof(progress));
  progress.producer_marker = uart->rx.producer_marker;
  progress.slot = uart->rx.slots[slot].slot;
  progress.valid_bytes = length;
  progress.slot_quiesced = 1u;
  progress.error.errors = errors;

  if (slot + 1u == uart->rx.slot_count)
    {
      if (uart->rx_extend &&
          os_uart_backend_take_rx_slot(uart->device_id,
                                       uart->rx.producer_marker,
                                       &uart->rx_slots[slot]).code == OS_OK)
        {
          uart->rx_slot_quiesced[slot] = 0u;
          uart->rx_extensions++;
        }
      else
        {
          progress.producer_quiesced = 1u;
          uart->rx_active = 0u;
          if (uart->rx.execution == OS_UART_EXEC_DMA)
            {
              n1_fixture_dma_set_idle(true);
            }
        }
    }

  dev_id = uart->device_id;
  ReleaseSRWLockExclusive(&uart->lock);
  return os_uart_backend_report_rx(dev_id, &progress);
}

os_result n1_soft_uart_finish_rx_stop(struct n1_soft_uart *uart)
{
  os_uart_backend_rx_progress progress;
  os_device_id dev_id;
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

  dev_id = uart->device_id;
  for (slot = 0u; slot < uart->rx.slot_count; slot++)
    {
      if (uart->rx_slot_quiesced[slot])
        {
          continue;
        }

      memset(&progress, 0, sizeof(progress));
      progress.producer_marker = uart->rx.producer_marker;
      progress.slot = uart->rx.slots[slot].slot;
      progress.slot_quiesced = 1u;
      uart->rx_slot_quiesced[slot] = 1u;
      ReleaseSRWLockExclusive(&uart->lock);
      result = os_uart_backend_report_rx(dev_id, &progress);
      if (result.code != OS_OK)
        {
          return result;
        }

      AcquireSRWLockExclusive(&uart->lock);
    }

  memset(&progress, 0, sizeof(progress));
  progress.producer_marker = uart->rx.producer_marker;
  progress.slot = uart->rx.slots[0].slot;
  progress.producer_quiesced = 1u;
  uart->rx_active = 0u;
  if (uart->rx.execution == OS_UART_EXEC_DMA)
    {
      n1_fixture_dma_set_idle(true);
    }

  ReleaseSRWLockExclusive(&uart->lock);
  return os_uart_backend_report_rx(dev_id, &progress);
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
  if (uart->shutdown_enter_event != NULL)
    {
      SetEvent(uart->shutdown_enter_event);
    }

  if (uart->shutdown_continue_event != NULL)
    {
      (void)WaitForSingleObject(uart->shutdown_continue_event, 2000u);
    }

  return OK_RESULT;
}

const os_uart_backend_ops n1_soft_uart_ops =
{
  .describe = describe,
  .configure = configure,
  .start_tx = start_tx,
  .request_stop_tx = request_stop_tx,
  .start_rx = start_rx,
  .request_stop_rx = request_stop_rx,
  .shutdown = shutdown_backend
};
