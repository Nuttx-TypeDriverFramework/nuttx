#include "drivers/typed/uart/uart_internal.h"

#include <string.h>

#define UART_OP_SEND 1u

static uint32_t alloc_copy_slice_locked(struct os_uart_port *port,
                                        uint32_t length)
{
  uint32_t offset = 0u;
  uint32_t i;

  if (length > port->tx_copy_quota)
    {
      return UINT32_MAX;
    }

  while (offset <= port->tx_copy_quota - length)
    {
      bool collided = false;
      for (i = 0u; i < port->tx_quota; i++)
        {
          const struct os_uart_tx_item *other = &port->transfers[i];
          if (other->in_use && other->copy_length != 0u &&
              offset < other->copy_offset + other->copy_length &&
              other->copy_offset < offset + length)
            {
              offset = other->copy_offset + other->copy_length;
              collided = true;
              break;
            }
        }

      if (!collided)
        {
          return offset;
        }
    }

  return UINT32_MAX;
}

static void uart_tx_destroy(void *ctx)
{
  struct os_uart_tx_item *tx = ctx;
  struct os_uart_port *port;
  irqstate_t flags;

  if (tx == NULL || tx->port == NULL)
    {
      return;
    }

  port = tx->port;
#ifdef CONFIG_OS_DMA
  if (tx->mapping != NULL)
    {
      (void)os_dma_mapping_release(tx->mapping);
      tx->mapping = NULL;
    }
#endif

  flags = spin_lock_irqsave(&port->lock);
  if (tx->copy_length != 0u)
    {
      port->tx_copy_used -= tx->copy_length;
    }

  if (port->tx_used > 0u)
    {
      port->tx_used--;
    }

  memset(tx, 0, sizeof(*tx));
  spin_unlock_irqrestore(&port->lock, flags);
}

static void uart_tx_deliver(void *ctx, os_request *request)
{
  struct os_uart_tx_item *tx = ctx;
  if (tx != NULL && tx->completion != NULL)
    {
      tx->completion(tx->completion_ctx, os_typed_request_id(request),
                     &tx->progress);
    }
}

static void uart_tx_finish_item(struct os_uart_tx_item *tx, os_result status)
{
  struct os_uart_port *port = tx->port;
  struct os_uart_tx_item *next;
  irqstate_t flags;
  bool restart_rx = false;

#ifdef CONFIG_OS_DMA
  if (tx->mapping != NULL)
    {
      (void)os_dma_mapping_complete(tx->mapping, 0u, true);
      (void)os_dma_mapping_release(tx->mapping);
      tx->mapping = NULL;
    }
#endif

  flags = spin_lock_irqsave(&port->lock);
  if (port->tx_head == tx)
    {
      port->tx_head = tx->next;
      if (port->tx_head == NULL)
        {
          port->tx_tail = NULL;
        }
    }
  else
    {
      struct os_uart_tx_item *prev = port->tx_head;
      while (prev != NULL && prev->next != tx)
        {
          prev = prev->next;
        }

      if (prev != NULL)
        {
          prev->next = tx->next;
          if (port->tx_tail == tx)
            {
              port->tx_tail = prev;
            }
        }
    }

  struct os_session_core *sess = port->session;
  bool notify_close = false;

  tx->next = NULL;
  tx->queued = false;
  port->tx_active = false;
  next = port->tx_head;
  if (next == NULL)
    {
      port->rs485_tx_wait = false;
      if (!port->closing && !port->configuring && port->configured &&
          port->state.state != OS_UART_STATE_UNAVAILABLE)
        {
          if (port->state.state == OS_UART_STATE_TX_BUSY)
            {
              port->state.state = OS_UART_STATE_READY;
            }

          if (!port->rx_active)
            {
              restart_rx = true;
            }
        }
      else if (port->closing)
        {
          notify_close = true;
        }
    }

  tx->progress.completion.request_id = tx->plan.marker;
  tx->progress.completion.result = status;
  spin_unlock_irqrestore(&port->lock, flags);

  nxsem_post(&port->drain_sem);
  if (next != NULL)
    {
      (void)os_typed_request_schedule(next->request);
    }
  else if (restart_rx && sess != NULL)
    {
      (void)os_typed_session_schedule_producer(sess);
    }
  else if (notify_close && sess != NULL)
    {
      os_typed_session_notify_close_progress(sess);
    }

  os_typed_request_complete(tx->request, status);
}

static void uart_tx_cancel_reason(struct os_uart_tx_item *tx, uint32_t code)
{
  struct os_uart_port *port;
  irqstate_t flags;
  bool call_stop = false;
  bool finish_unstarted = false;

  if (tx == NULL || tx->port == NULL)
    {
      return;
    }

  port = tx->port;
  flags = spin_lock_irqsave(&port->lock);
  if (tx->stop_reason_code == 0u)
    {
      tx->stop_reason_code = code;
    }

  if (tx->backend_active && !tx->done_reported && !tx->stop_sent)
    {
      tx->stop_sent = true;
      call_stop = true;
    }
  else if (tx->queued && !tx->started)
    {
      finish_unstarted = true;
    }

  spin_unlock_irqrestore(&port->lock, flags);

  if (call_stop)
    {
      (void)port->ops->request_stop_tx(port->backend_ctx, tx->plan.marker);
    }
  else if (finish_unstarted)
    {
      tx->progress.progress_valid = 1u;
      tx->progress.bytes_on_wire = 0u;
      tx->progress.line_complete = 0u;
      uart_tx_finish_item(tx, uart_res(tx->stop_reason_code));
    }
}

static void uart_tx_cancel_cb(void *ctx, uint32_t reason)
{
  struct os_uart_tx_item *tx = ctx;
  uart_tx_cancel_reason(tx, reason != 0u ? reason : OS_CANCELLED);
}

static os_result prepare_tx_transport(struct os_uart_port *port,
                                      struct os_uart_tx_item *tx)
{
  uint8_t tx_mode = uart_tx_mode(port->dev);

  if (tx_mode == OS_TRANSPORT_MODE_PIO)
    {
      tx->plan.execution = OS_UART_EXEC_PIO;
      tx->plan.dma_token = NULL;
      return OS_RESULT_OK;
    }

  if (tx_mode == OS_TRANSPORT_MODE_IRQ)
    {
      tx->plan.execution = OS_UART_EXEC_IRQ;
      tx->plan.dma_token = NULL;
      return OS_RESULT_OK;
    }

  if (tx_mode != OS_TRANSPORT_MODE_DMA)
    {
      return uart_res(OS_CONFIG_CONFLICT);
    }

#ifdef CONFIG_OS_DMA
  {
    const os_dma_link_desc *dma = uart_tx_dma_link(port->dev);
    void *src = (void *)tx->plan.pio_tx;
    os_result res;

    if (dma == NULL || port->tx_dma_token == NULL)
      {
        return uart_res(OS_CONFIG_CONFLICT);
      }

    res = os_dma_prepare(dma, OS_DMA_DIR_TX, src, tx->plan.length,
                         &tx->mapping);
    if (res.code != OS_OK)
      {
        return res;
      }

    res = os_dma_mapping_get_info(tx->mapping, &tx->plan.dma);
    if (res.code != OS_OK)
      {
        (void)os_dma_mapping_release(tx->mapping);
        tx->mapping = NULL;
        return res;
      }

    (void)os_dma_mapping_mark_submitted(tx->mapping);
    tx->plan.execution = OS_UART_EXEC_DMA;
    tx->plan.dma_token = port->tx_dma_token;
    tx->plan.pio_tx = NULL;
    return OS_RESULT_OK;
  }
#else
  return uart_res(OS_UNSUPPORTED);
#endif
}

static void finalize_reported_tx(struct os_uart_tx_item *tx)
{
  struct os_uart_port *port = tx->port;
  os_uart_backend_tx_progress rep = tx->hw_report;
  os_result status = rep.status;
  bool rs485 = port->config.rs485_mode == OS_UART_RS485_HALF_DUPLEX;
  bool line_done = status.code == OS_OK && rep.uart_tc != 0u &&
                   (!rs485 || rep.de_released != 0u);

  tx->progress.bytes_on_wire = rep.progress_valid != 0u ?
                               rep.bytes_on_wire : 0u;
  tx->progress.progress_valid = rep.progress_valid;
  tx->progress.line_complete = line_done ? 1u : 0u;
  tx->progress.line_complete_ns = line_done ? rep.line_complete_ns : 0u;

  if (status.code == OS_OK && !line_done)
    {
      uint32_t code = tx->stop_reason_code != 0u ?
                      tx->stop_reason_code : OS_CANCELLED;
      status = uart_res(code);
      if (rep.progress_valid != 0u && rep.bytes_on_wire > 0u)
        {
          status.flags |= OS_RESULT_PARTIAL;
        }
    }
  else if (status.code == OS_CANCELLED && tx->stop_reason_code == OS_TIMEOUT)
    {
      status.code = OS_TIMEOUT;
    }

  uart_tx_finish_item(tx, status);
}

void uart_tx_worker(void *ctx)
{
  struct os_uart_tx_item *tx = ctx;
  struct os_uart_port *port;
  irqstate_t flags;
  os_result res;
  bool stop_after_start = false;

  if (tx == NULL || tx->port == NULL)
    {
      return;
    }

  port = tx->port;
  flags = spin_lock_irqsave(&port->lock);
  if (tx->done_reported)
    {
      spin_unlock_irqrestore(&port->lock, flags);
      finalize_reported_tx(tx);
      return;
    }

  if (port->tx_head != tx || tx->started)
    {
      spin_unlock_irqrestore(&port->lock, flags);
      return;
    }

  if (tx->stop_reason_code != 0u ||
      os_typed_request_cancel_requested(tx->request) || port->closing)
    {
      uint32_t code = tx->stop_reason_code != 0u ?
                      tx->stop_reason_code : OS_CANCELLED;
      spin_unlock_irqrestore(&port->lock, flags);
      tx->progress.progress_valid = 1u;
      tx->progress.bytes_on_wire = 0u;
      tx->progress.line_complete = 0u;
      uart_tx_finish_item(tx, uart_res(code));
      return;
    }

  /* RS-485 Half-Duplex: pause RX before driving DE + TX */
  if (port->config.rs485_mode == OS_UART_RS485_HALF_DUPLEX &&
      (port->rx_starting || port->rx_active || !port->rx_quiesced))
    {
      port->rs485_tx_wait = true;
      spin_unlock_irqrestore(&port->lock, flags);
      uart_rx_request_stop(port);
      return;
    }

  port->rs485_tx_wait = false;
  port->tx_active = true;
  tx->started = true;
  tx->backend_active = false;
  if (port->state.state == OS_UART_STATE_READY)
    {
      port->state.state = OS_UART_STATE_TX_BUSY;
    }

  spin_unlock_irqrestore(&port->lock, flags);

  res = prepare_tx_transport(port, tx);
  if (res.code != OS_OK)
    {
      tx->progress.progress_valid = 1u;
      tx->progress.bytes_on_wire = 0u;
      tx->progress.line_complete = 0u;
      uart_tx_finish_item(tx, res);
      return;
    }

  flags = spin_lock_irqsave(&port->lock);
  if (tx->stop_reason_code != 0u ||
      os_typed_request_cancel_requested(tx->request) || port->closing)
    {
      uint32_t code = tx->stop_reason_code != 0u ?
                      tx->stop_reason_code : OS_CANCELLED;
      spin_unlock_irqrestore(&port->lock, flags);
      tx->progress.progress_valid = 1u;
      tx->progress.bytes_on_wire = 0u;
      tx->progress.line_complete = 0u;
      uart_tx_finish_item(tx, uart_res(code));
      return;
    }

  spin_unlock_irqrestore(&port->lock, flags);

  res = port->ops->start_tx(port->backend_ctx, &tx->plan);
  if (res.code != OS_OK)
    {
      tx->progress.progress_valid = 1u;
      tx->progress.bytes_on_wire = 0u;
      tx->progress.line_complete = 0u;
      uart_tx_finish_item(tx, res);
      return;
    }

  flags = spin_lock_irqsave(&port->lock);
  tx->backend_active = true;
  if (tx->done_reported)
    {
      spin_unlock_irqrestore(&port->lock, flags);
      finalize_reported_tx(tx);
      return;
    }

  if ((tx->stop_reason_code != 0u ||
       os_typed_request_cancel_requested(tx->request) || port->closing) &&
      !tx->stop_sent)
    {
      tx->stop_sent = true;
      stop_after_start = true;
    }

  spin_unlock_irqrestore(&port->lock, flags);
  if (stop_after_start)
    {
      (void)port->ops->request_stop_tx(port->backend_ctx, tx->plan.marker);
    }
}

os_result os_uart_backend_report_tx(os_device_id device_id,
                                    const os_uart_backend_tx_progress *progress)
{
  struct os_uart_port *port;
  struct os_uart_tx_item *tx;
  irqstate_t flags;

  if (device_id == 0u || progress == NULL || progress->marker == 0u ||
      progress->hardware_quiesced > 1u || progress->progress_valid > 1u ||
      progress->uart_tc > 1u || progress->de_released > 1u)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  port = uart_find_port(device_id);
  if (port == NULL)
    {
      return uart_res(OS_NOT_FOUND);
    }

  flags = spin_lock_irqsave(&port->lock);
  tx = port->tx_head;
  if (tx == NULL || !tx->started || tx->plan.marker != progress->marker ||
      tx->done_reported)
    {
      spin_unlock_irqrestore(&port->lock, flags);
      return uart_res(OS_INVALID_ARGUMENT);
    }

  if (progress->progress_valid != 0u &&
      progress->bytes_on_wire > tx->plan.length)
    {
      spin_unlock_irqrestore(&port->lock, flags);
      return uart_res(OS_INVALID_ARGUMENT);
    }

  tx->hw_report = *progress;
  if (progress->hardware_quiesced == 0u)
    {
      spin_unlock_irqrestore(&port->lock, flags);
      return OS_RESULT_OK;
    }

  tx->done_reported = true;
  spin_unlock_irqrestore(&port->lock, flags);
  return os_typed_request_schedule(tx->request);
}

os_result os_uart_submit(os_uart_session *uart, const uint8_t *bytes,
                         uint32_t length, const os_submit_options *options,
                         os_uart_completion completion, void *context,
                         os_request **out)
{
  struct os_session_core *session = NULL;
  struct os_uart_port *port = NULL;
  struct os_uart_tx_item *tx = NULL;
  os_request *req = NULL;
  irqstate_t flags;
  os_result res;
  uint32_t i;
  bool first;

  if (out != NULL)
    {
      *out = NULL;
    }

  if (bytes == NULL || length == 0u || options == NULL || out == NULL ||
      (options->buffer_policy != OS_BUFFER_BORROW &&
       options->buffer_policy != OS_BUFFER_COPY_TX))
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  res = uart_resolve_session(uart, &session, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (length > port->caps.max_tx_bytes)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&port->lock);
  if (!port->configured || port->closing || port->configuring ||
      port->state.state == OS_UART_STATE_UNAVAILABLE)
    {
      spin_unlock_irqrestore(&port->lock, flags);
      return uart_res(OS_BUSY);
    }

  if (port->config.data_bits == 7u)
    {
      for (i = 0u; i < length; i++)
        {
          if ((bytes[i] & 0x80u) != 0u)
            {
              spin_unlock_irqrestore(&port->lock, flags);
              return uart_res(OS_INVALID_ARGUMENT);
            }
        }
    }

  if (port->tx_used >= port->tx_quota)
    {
      spin_unlock_irqrestore(&port->lock, flags);
      return uart_res(OS_NO_MEMORY);
    }

  for (i = 0u; i < port->tx_quota; i++)
    {
      if (!port->transfers[i].in_use)
        {
          tx = &port->transfers[i];
          break;
        }
    }

  if (tx == NULL)
    {
      spin_unlock_irqrestore(&port->lock, flags);
      return uart_res(OS_NO_MEMORY);
    }

  memset(tx, 0, sizeof(*tx));
  tx->port = port;
  tx->in_use = true;
  port->tx_used++;

  if (options->buffer_policy == OS_BUFFER_COPY_TX)
    {
      uint32_t off = alloc_copy_slice_locked(port, length);
      if (off == UINT32_MAX)
        {
          port->tx_used--;
          memset(tx, 0, sizeof(*tx));
          spin_unlock_irqrestore(&port->lock, flags);
          return uart_res(OS_NO_MEMORY);
        }

      tx->copy_offset = off;
      tx->copy_length = length;
      port->tx_copy_used += length;
      memcpy(port->tx_copy_buf + off, bytes, length);
      tx->plan.pio_tx = port->tx_copy_buf + off;
    }
  else
    {
      tx->plan.pio_tx = bytes;
    }

  spin_unlock_irqrestore(&port->lock, flags);

  tx->completion = completion;
  tx->completion_ctx = context;
  tx->plan.length = length;

  res = os_typed_request_create(session, UART_OP_SEND, options,
                                options->buffer_policy == OS_BUFFER_BORROW,
                                uart_tx_worker, uart_tx_cancel_cb,
                                completion != NULL ? uart_tx_deliver : NULL,
                                tx, uart_tx_destroy, &req);
  if (res.code != OS_OK)
    {
      uart_tx_destroy(tx);
      return res;
    }

  tx->request = req;
  tx->plan.marker = os_typed_request_id(req);
  tx->progress.completion.request_id = tx->plan.marker;

  flags = spin_lock_irqsave(&port->lock);
  tx->queued = true;
  if (port->tx_tail != NULL)
    {
      port->tx_tail->next = tx;
    }
  else
    {
      port->tx_head = tx;
    }

  port->tx_tail = tx;
  first = port->tx_head == tx;
  spin_unlock_irqrestore(&port->lock, flags);

  *out = req;
  if (first)
    {
      (void)os_typed_request_schedule(req);
    }

  return OS_RESULT_OK;
}

os_result os_uart_request_get_result(os_request *request,
                                     os_uart_progress *out)
{
  os_request_result base;
  struct os_uart_tx_item *tx;
  os_result res;

  if (request == NULL || out == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  res = os_request_get_result(request, &base);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (base.family_operation != UART_OP_SEND)
    {
      return uart_res(OS_TYPE_MISMATCH);
    }

  tx = os_typed_request_context(request);
  if (tx == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  *out = tx->progress;
  return OS_RESULT_OK;
}

os_result os_uart_send(os_uart_session *uart, const uint8_t *bytes,
                       uint32_t length, os_deadline deadline,
                       os_uart_progress *out)
{
  os_uart_progress local_out;
  os_submit_options opts;
  os_request_result base;
  os_request *req = NULL;
  os_result res;

  if (out == NULL)
    {
      out = &local_out;
    }

  if (up_interrupt_context() || os_typed_in_dispatcher() ||
      os_typed_in_engine())
    {
      return uart_res(OS_INVALID_CONTEXT);
    }

  memset(&opts, 0, sizeof(opts));
  opts.deadline = deadline;
  opts.buffer_policy = OS_BUFFER_BORROW;
  res = os_uart_submit(uart, bytes, length, &opts, NULL, NULL, &req);
  if (res.code != OS_OK)
    {
      memset(out, 0, sizeof(*out));
      out->completion.result = res;
      return res;
    }

  res = os_request_wait(req, deadline, &base);
  if (res.code == OS_TIMEOUT)
    {
      struct os_uart_tx_item *tx = os_typed_request_context(req);
      uart_tx_cancel_reason(tx, OS_TIMEOUT);
      (void)os_request_wait(req, OS_DEADLINE_INFINITE, &base);
    }

  (void)os_uart_request_get_result(req, out);
  (void)os_request_wait_callbacks(req, OS_DEADLINE_INFINITE);
  (void)os_request_release(req);
  return out->completion.result;
}
