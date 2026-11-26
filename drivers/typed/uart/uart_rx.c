#include "drivers/typed/uart/uart_internal.h"

#include <string.h>

static uint8_t *chunk_buf(struct os_uart_port *port, uint32_t idx)
{
  return port->rx_bytes + (size_t)idx * port->chunk_bytes;
}

static bool is_raw_sink_slot(const struct os_uart_port *port, uint32_t idx)
{
  return port->profile.mode == OS_UART_RX_RAW_CHUNK &&
         (port->caps.flags & OS_UART_CAP_RX_STOP) == 0u &&
         idx + 1u == port->chunk_count;
}

static bool has_free_packet_locked(const struct os_uart_port *port)
{
  uint32_t i;
  for (i = 0u; i < port->packet_count; i++)
    {
      if (port->packets[i].owner == UART_SLOT_FREE)
        {
          return true;
        }
    }

  return false;
}

static void disarm_chunk_mapping(struct os_uart_chunk_slot *slot)
{
#ifdef CONFIG_OS_DMA
  if (slot->mapping != NULL)
    {
      (void)os_dma_mapping_complete(slot->mapping, 0u, true);
      (void)os_dma_mapping_release(slot->mapping);
      slot->mapping = NULL;
    }
#else
  slot->mapping = NULL;
#endif
}

static os_result arm_chunk_slot(struct os_uart_port *port, uint32_t idx,
                                uint64_t marker, uint32_t slot_seq,
                                uint8_t target_owner)
{
  struct os_uart_chunk_slot *slot = &port->chunks[idx];
  uint8_t rx_mode = uart_rx_mode(port->dev);
  const os_dma_link_desc *rx_dma = uart_rx_dma_link(port->dev);
  uint8_t *buf = chunk_buf(port, idx);
  os_dma_mapping *mapping = NULL;
  os_dma_mapping_info dma_info;
  irqstate_t flags;

  memset(&dma_info, 0, sizeof(dma_info));
  if (rx_mode == OS_TRANSPORT_MODE_DMA)
    {
      if (rx_dma == NULL)
        {
          return uart_res(OS_CONFIG_CONFLICT);
        }

#ifdef CONFIG_OS_DMA
      {
        os_result res = os_dma_prepare(rx_dma, OS_DMA_DIR_RX, buf,
                                       port->chunk_bytes, &mapping);
        if (res.code != OS_OK)
          {
            return res;
          }

        res = os_dma_mapping_get_info(mapping, &dma_info);
        if (res.code != OS_OK)
          {
            (void)os_dma_mapping_release(mapping);
            return res;
          }

        if (target_owner == UART_SLOT_PRODUCER)
          {
            (void)os_dma_mapping_mark_submitted(mapping);
          }
      }
#else
      return uart_res(OS_UNSUPPORTED);
#endif
    }

  flags = spin_lock_irqsave(&port->lock);
  memset(&slot->reported, 0, sizeof(slot->reported));
  slot->mapping = mapping;
  slot->producer_marker = marker;
  slot->report_pending = false;
  slot->slot_quiesced_seen = false;
  slot->owner = target_owner;
  slot->backend.slot = slot_seq;
  slot->backend.capacity = port->chunk_bytes;
  slot->backend.pio_rx = rx_mode == OS_TRANSPORT_MODE_DMA ? NULL : buf;
  slot->backend.dma = dma_info;
  spin_unlock_irqrestore(&port->lock, flags);
  return OS_RESULT_OK;
}

static void wake_rx_transition_waiters(struct os_uart_port *port,
                                       struct os_session_core *session,
                                       bool notify_rx_sem,
                                       bool notify_close)
{
  if (notify_rx_sem)
    {
      nxsem_post(&port->rx_sem);
    }

  if (notify_close && session != NULL)
    {
      os_typed_session_notify_close_progress(session);
    }
}

os_result uart_rx_start(struct os_uart_port *port)
{
  uint8_t rx_mode = uart_rx_mode(port->dev);
  uint64_t marker;
  uint32_t initial_count = 0u;
  uint32_t exec_mode;
  bool needs_pump;
  bool send_deferred_stop = false;
  bool set_ready;
  bool notify_started_rx;
  bool notify_started_close;
  struct os_uart_tx_item *started_rs485_tx;
  struct os_session_core *started_session;
  irqstate_t flags;
  os_result res;
  uint32_t i;

  if (rx_mode == OS_TRANSPORT_MODE_PIO)
    {
      exec_mode = OS_UART_EXEC_PIO;
    }
  else if (rx_mode == OS_TRANSPORT_MODE_IRQ)
    {
      exec_mode = OS_UART_EXEC_IRQ;
    }
  else if (rx_mode == OS_TRANSPORT_MODE_DMA)
    {
#ifdef CONFIG_OS_DMA
      if (port->rx_dma_token == NULL)
        {
          return uart_res(OS_CONFIG_CONFLICT);
        }

      exec_mode = OS_UART_EXEC_DMA;
#else
      return uart_res(OS_UNSUPPORTED);
#endif
    }
  else
    {
      return uart_res(OS_CONFIG_CONFLICT);
    }

  flags = spin_lock_irqsave(&port->lock);
  if (!port->opened || port->closing || port->configuring || !port->configured ||
      port->rx_active || port->rx_starting || port->rs485_tx_wait)
    {
      spin_unlock_irqrestore(&port->lock, flags);
      return OS_RESULT_OK;
    }

  if (port->profile.mode == OS_UART_RX_DELIMITED_PACKET &&
      (port->caps.flags & OS_UART_CAP_RX_STOP) != 0u &&
      port->asm_state.slot == UINT32_MAX && !has_free_packet_locked(port))
    {
      spin_unlock_irqrestore(&port->lock, flags);
      uart_set_state(port, OS_UART_STATE_RX_PAUSED);
      return OS_RESULT_OK;
    }

  port->rx_starting = true;
  port->rx_stop_requested = false;
  port->rx_stop_sent = false;
  marker = ++port->next_producer_marker;
  if (marker == 0u)
    {
      marker = ++port->next_producer_marker;
    }

  port->rx_next_slot_id = 0u;
  spin_unlock_irqrestore(&port->lock, flags);

  for (i = 0u; i < port->chunk_count; i++)
    {
      bool can_use;
      flags = spin_lock_irqsave(&port->lock);
      can_use = port->chunks[i].owner == UART_SLOT_FREE;
      if (can_use)
        {
          port->chunks[i].owner = UART_SLOT_PREPARING;
        }

      spin_unlock_irqrestore(&port->lock, flags);
      if (!can_use)
        {
          continue;
        }

      res = arm_chunk_slot(port, i, marker, initial_count, UART_SLOT_PRODUCER);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&port->lock);
          port->chunks[i].owner = UART_SLOT_FREE;
          spin_unlock_irqrestore(&port->lock, flags);
          break;
        }

      port->rx_initial_slots[initial_count] = port->chunks[i].backend;
      initial_count++;
    }

  if (initial_count == 0u)
    {
      bool notify_rx;
      bool notify_close;
      struct os_uart_tx_item *rs485_tx;
      struct os_session_core *sess;

      flags = spin_lock_irqsave(&port->lock);
      sess = port->session;
      notify_rx = port->closing || port->configuring ||
                  port->rs485_tx_wait || port->rx_stop_requested;
      notify_close = port->closing;
      rs485_tx = port->rs485_tx_wait ? port->tx_head : NULL;
      port->rx_starting = false;
      port->rx_stop_requested = false;
      port->rx_stop_sent = false;
      spin_unlock_irqrestore(&port->lock, flags);

      wake_rx_transition_waiters(port, sess, notify_rx, notify_close);
      if (rs485_tx != NULL && !notify_close)
        {
          (void)os_typed_request_schedule(rs485_tx->request);
        }

      return uart_res(OS_NO_MEMORY);
    }

  flags = spin_lock_irqsave(&port->lock);
  if (!port->opened || port->closing || port->configuring ||
      !port->configured || port->rs485_tx_wait || port->rx_stop_requested)
    {
      bool notify_rx;
      bool notify_close;
      struct os_uart_tx_item *rs485_tx;
      struct os_session_core *sess;

      /* Keep rx_starting == true across disarm_chunk_mapping so concurrent
       * close cannot enter uart_family_finalize_close and double-release
       * slot->mapping.
       */
      spin_unlock_irqrestore(&port->lock, flags);

      for (i = 0u; i < port->chunk_count; i++)
        {
          if (port->chunks[i].producer_marker == marker &&
              port->chunks[i].owner == UART_SLOT_PRODUCER)
            {
              disarm_chunk_mapping(&port->chunks[i]);
              flags = spin_lock_irqsave(&port->lock);
              port->chunks[i].owner = UART_SLOT_FREE;
              spin_unlock_irqrestore(&port->lock, flags);
            }
        }

      flags = spin_lock_irqsave(&port->lock);
      sess = port->session;
      notify_rx = port->closing || port->configuring ||
                  port->rs485_tx_wait || port->rx_stop_requested;
      notify_close = port->closing;
      rs485_tx = port->rs485_tx_wait ? port->tx_head : NULL;
      port->rx_starting = false;
      port->rx_stop_requested = false;
      port->rx_stop_sent = false;
      spin_unlock_irqrestore(&port->lock, flags);

      wake_rx_transition_waiters(port, sess, notify_rx, notify_close);
      if (rs485_tx != NULL && !notify_close)
        {
          (void)os_typed_request_schedule(rs485_tx->request);
        }

      return OS_RESULT_OK;
    }

  port->rx_next_slot_id = initial_count;
  port->rx_plan.producer_marker = marker;
  port->rx_plan.slots = port->rx_initial_slots;
  port->rx_plan.dma_token = exec_mode == OS_UART_EXEC_DMA ?
                            port->rx_dma_token : NULL;
  port->rx_plan.slot_count = initial_count;
  port->rx_plan.execution = exec_mode;
  port->rx_plan.config_generation = port->state.config_generation;
  port->rx_active = true;
  port->rx_quiesced = false;
  port->rx_final_seen = false;
  spin_unlock_irqrestore(&port->lock, flags);

  res = port->ops->start_rx(port->backend_ctx, &port->rx_plan);

  flags = spin_lock_irqsave(&port->lock);
  if (res.code != OS_OK)
    {
      bool notify_rx;
      bool notify_close;
      struct os_uart_tx_item *rs485_tx;
      struct os_session_core *sess;

      /* Keep rx_starting == true across disarm_chunk_mapping before clearing */
      port->rx_active = false;
      port->rx_quiesced = true;
      spin_unlock_irqrestore(&port->lock, flags);

      for (i = 0u; i < port->chunk_count; i++)
        {
          if (port->chunks[i].producer_marker == marker &&
              port->chunks[i].owner == UART_SLOT_PRODUCER)
            {
              disarm_chunk_mapping(&port->chunks[i]);
              flags = spin_lock_irqsave(&port->lock);
              port->chunks[i].owner = UART_SLOT_FREE;
              spin_unlock_irqrestore(&port->lock, flags);
            }
        }

      flags = spin_lock_irqsave(&port->lock);
      sess = port->session;
      notify_rx = port->closing || port->configuring ||
                  port->rs485_tx_wait || port->rx_stop_requested;
      notify_close = port->closing;
      rs485_tx = port->rs485_tx_wait ? port->tx_head : NULL;
      port->rx_starting = false;
      port->rx_stop_requested = false;
      port->rx_stop_sent = false;
      spin_unlock_irqrestore(&port->lock, flags);

      wake_rx_transition_waiters(port, sess, notify_rx, notify_close);
      if (rs485_tx != NULL && !notify_close)
        {
          (void)os_typed_request_schedule(rs485_tx->request);
        }

      return res;
    }

  port->rx_starting = false;
  if (port->closing || port->configuring || port->rs485_tx_wait)
    {
      port->rx_stop_requested = true;
    }

  if (port->rx_stop_requested && !port->rx_stop_sent && !port->rx_final_seen)
    {
      port->rx_stop_sent = true;
      send_deferred_stop = true;
    }

  notify_started_rx = port->closing || port->configuring ||
                      port->rs485_tx_wait || port->rx_stop_requested;
  notify_started_close = port->closing;
  started_rs485_tx =
      (port->rs485_tx_wait && !port->rx_active && port->rx_quiesced) ?
      port->tx_head : NULL;
  started_session = port->session;

  needs_pump = port->rx_final_seen;
  if (!needs_pump)
    {
      for (i = 0u; i < port->chunk_count; i++)
        {
          if (port->chunks[i].report_pending)
            {
              needs_pump = true;
              break;
            }
        }
    }

  set_ready = port->state.state == OS_UART_STATE_RX_PAUSED &&
              !port->closing && !port->rx_stop_requested;
  spin_unlock_irqrestore(&port->lock, flags);

  if (set_ready)
    {
      uart_set_state(port, OS_UART_STATE_READY);
    }

  if (send_deferred_stop)
    {
      (void)port->ops->request_stop_rx(port->backend_ctx, marker);
    }

  if (needs_pump && started_session != NULL)
    {
      (void)os_typed_session_schedule_producer(started_session);
    }

  wake_rx_transition_waiters(port, started_session, notify_started_rx,
                             notify_started_close);
  if (started_rs485_tx != NULL && !notify_started_close)
    {
      (void)os_typed_request_schedule(started_rs485_tx->request);
    }

  return OS_RESULT_OK;
}

void uart_rx_request_stop(struct os_uart_port *port)
{
  irqstate_t flags = spin_lock_irqsave(&port->lock);
  uint64_t marker = port->rx_plan.producer_marker;
  bool do_stop = false;

  if (port->rx_starting || port->rx_active)
    {
      port->rx_stop_requested = true;
      if (port->rx_active && !port->rx_starting && !port->rx_stop_sent &&
          !port->rx_final_seen)
        {
          port->rx_stop_sent = true;
          do_stop = true;
        }
    }

  spin_unlock_irqrestore(&port->lock, flags);
  if (do_stop)
    {
      (void)port->ops->request_stop_rx(port->backend_ctx, marker);
    }
}

os_result uart_rx_stop_and_wait(struct os_uart_port *port,
                                os_deadline deadline)
{
  uart_rx_request_stop(port);
  for (;;)
    {
      os_result w;
      struct os_session_core *sess;
      irqstate_t flags = spin_lock_irqsave(&port->lock);
      bool quiet = !port->rx_starting && !port->rx_active &&
                   port->rx_quiesced && port->rx_preparing_count == 0u;
      sess = port->session;
      spin_unlock_irqrestore(&port->lock, flags);

      if (quiet)
        {
          return OS_RESULT_OK;
        }

      if (sess != NULL)
        {
          (void)os_typed_session_schedule_producer(sess);
        }

      w = os_typed_wait_sem(&port->rx_sem, deadline);
      if (w.code != OS_OK)
        {
          return w;
        }
    }
}

void uart_rx_cleanup_all(struct os_uart_port *port)
{
  uint32_t i;

  for (i = 0u; i < port->chunk_count; i++)
    {
      disarm_chunk_mapping(&port->chunks[i]);
      port->chunks[i].owner = UART_SLOT_FREE;
    }
}

/* Rolling RX slot refill from ISR / DMA callback */

os_result os_uart_backend_take_rx_slot(os_device_id device_id,
                                       uint64_t producer_marker,
                                       os_uart_backend_rx_slot *out)
{
  struct os_uart_port *port;
  struct os_uart_chunk_slot *chosen = NULL;
  struct os_session_core *sess;
  irqstate_t flags;
  uint32_t i;

  if (device_id == 0u || producer_marker == 0u || out == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  port = uart_find_port(device_id);
  if (port == NULL)
    {
      return uart_res(OS_NOT_FOUND);
    }

  flags = spin_lock_irqsave(&port->lock);
  if (!port->rx_active || port->rx_stop_requested || port->rx_final_seen ||
      port->rx_plan.producer_marker != producer_marker)
    {
      spin_unlock_irqrestore(&port->lock, flags);
      return uart_res(OS_BUSY);
    }

  for (i = 0u; i < port->chunk_count; i++)
    {
      uint8_t owner = port->chunks[i].owner;
      if (owner == UART_SLOT_PREPARED ||
          (owner == UART_SLOT_FREE &&
           port->rx_plan.execution != OS_UART_EXEC_DMA))
        {
          chosen = &port->chunks[i];
          break;
        }
    }

  if (chosen == NULL)
    {
      spin_unlock_irqrestore(&port->lock, flags);
      return uart_res(OS_NO_MEMORY);
    }

  if (chosen->owner == UART_SLOT_FREE)
    {
      uint32_t idx = (uint32_t)(chosen - port->chunks);
      memset(&chosen->reported, 0, sizeof(chosen->reported));
      chosen->backend.pio_rx = chunk_buf(port, idx);
      chosen->backend.capacity = port->chunk_bytes;
    }
#ifdef CONFIG_OS_DMA
  else if (chosen->mapping != NULL)
    {
      (void)os_dma_mapping_mark_submitted(chosen->mapping);
    }
#endif

  chosen->producer_marker = producer_marker;
  chosen->backend.slot = port->rx_next_slot_id++;
  chosen->report_pending = false;
  chosen->slot_quiesced_seen = false;
  chosen->owner = UART_SLOT_PRODUCER;
  *out = chosen->backend;
  sess = port->session;
  spin_unlock_irqrestore(&port->lock, flags);

  if (sess != NULL)
    {
      (void)os_typed_session_schedule_producer(sess);
    }

  return OS_RESULT_OK;
}

os_result os_uart_backend_report_rx(os_device_id device_id,
                                    const os_uart_backend_rx_progress *progress)
{
  struct os_uart_port *port;
  struct os_uart_chunk_slot *slot = NULL;
  struct os_session_core *sess;
  os_uart_backend_rx_progress merged;
  irqstate_t flags;
  uint32_t i;

  if (device_id == 0u || progress == NULL || progress->producer_marker == 0u)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  port = uart_find_port(device_id);
  if (port == NULL)
    {
      return uart_res(OS_NOT_FOUND);
    }

  flags = spin_lock_irqsave(&port->lock);
  if (!port->rx_active ||
      progress->producer_marker != port->rx_plan.producer_marker ||
      progress->slot >= port->rx_next_slot_id ||
      progress->slot_quiesced > 1u || progress->idle_end > 1u ||
      progress->timestamp_valid > 1u || progress->producer_quiesced > 1u ||
      progress->error.count_valid > 1u ||
      (!progress->error.count_valid && progress->error.affected_bytes != 0u) ||
      (progress->error.errors & ~0x0fu) != 0u ||
      (progress->timestamp_valid &&
       (port->caps.flags & OS_UART_CAP_RX_TIMESTAMP) == 0u) ||
      (progress->idle_end && port->config.rx_idle_us == 0u) ||
      (!progress->timestamp_valid && progress->first_timestamp_ns != 0u))
    {
      spin_unlock_irqrestore(&port->lock, flags);
      return uart_res(OS_INVALID_ARGUMENT);
    }

  /* Pure producer-quiesced terminal signal after all active slots quiesced */
  if (progress->producer_quiesced != 0u && progress->slot_quiesced == 0u &&
      progress->valid_bytes == 0u && progress->error.errors == 0u)
    {
      port->rx_final_seen = true;
      sess = port->session;
      spin_unlock_irqrestore(&port->lock, flags);
      return sess != NULL ? os_typed_session_schedule_producer(sess) :
                            OS_RESULT_OK;
    }

  for (i = 0u; i < port->chunk_count; i++)
    {
      if (port->chunks[i].producer_marker == progress->producer_marker &&
          port->chunks[i].backend.slot == progress->slot)
        {
          slot = &port->chunks[i];
          break;
        }
    }

  if (slot == NULL || progress->valid_bytes > slot->backend.capacity ||
      (port->rx_final_seen && !progress->producer_quiesced) ||
      (!slot->slot_quiesced_seen && slot->owner != UART_SLOT_PRODUCER) ||
      (slot->slot_quiesced_seen && !progress->producer_quiesced))
    {
      spin_unlock_irqrestore(&port->lock, flags);
      return uart_res(OS_INVALID_ARGUMENT);
    }

  if (slot->slot_quiesced_seen)
    {
      port->rx_final_seen = true;
      sess = port->session;
      spin_unlock_irqrestore(&port->lock, flags);
      return sess != NULL ? os_typed_session_schedule_producer(sess) :
                            OS_RESULT_OK;
    }

  merged = *progress;
  if (slot->reported.producer_marker == progress->producer_marker)
    {
      if (progress->valid_bytes < slot->reported.valid_bytes)
        {
          spin_unlock_irqrestore(&port->lock, flags);
          return uart_res(OS_INVALID_ARGUMENT);
        }

      merged.error.errors |= slot->reported.error.errors;
      merged.idle_end |= slot->reported.idle_end;
      if (slot->reported.timestamp_valid)
        {
          merged.first_timestamp_ns = slot->reported.first_timestamp_ns;
          merged.timestamp_valid = 1u;
        }
    }

  slot->reported = merged;
  slot->report_pending = true;
  if (progress->producer_quiesced != 0u)
    {
      port->rx_final_seen = true;
    }

  if (progress->slot_quiesced != 0u)
    {
      slot->slot_quiesced_seen = true;
      slot->ready_order = ++port->next_ready_order;
    }

  sess = port->session;
  spin_unlock_irqrestore(&port->lock, flags);
  return sess != NULL ? os_typed_session_schedule_producer(sess) :
                        OS_RESULT_OK;
}

/* Delimited packet state machine */

static bool match_delimiter(struct os_uart_port *port, uint8_t byte)
{
  struct os_uart_assembler *a = &port->asm_state;
  bool ended;

  if (port->profile.delimiter == OS_UART_DELIMITER_CR)
    {
      ended = byte == '\r';
    }
  else if (port->profile.delimiter == OS_UART_DELIMITER_LF)
    {
      ended = byte == '\n';
    }
  else
    {
      ended = a->prev_cr != 0u && byte == '\n';
    }

  a->prev_cr = byte == '\r' ? 1u : 0u;
  return ended;
}

static void finish_drop(struct os_uart_assembler *a, os_uart_rx_drop *drop)
{
  drop->reason = a->drop_reason;
  drop->discarded_bytes = a->drop_bytes_valid ? a->discarded_bytes : 0u;
  drop->bytes_count_valid = a->drop_bytes_valid;
  drop->discarded_packets = a->drop_packets_valid ? 1u : 0u;
  drop->packets_count_valid = a->drop_packets_valid;
  a->discarding = 0u;
  a->discarded_bytes = 0u;
  a->prev_cr = 0u;
}

static void packet_feed_byte(struct os_uart_port *port, uint8_t byte,
                             uint64_t ts_ns, uint32_t ts_valid,
                             uint32_t *out_slot, os_uart_rx_drop *drop)
{
  struct os_uart_assembler *a = &port->asm_state;
  struct os_uart_packet_slot *ps;
  uint32_t i;
  bool ended = match_delimiter(port, byte);

  *out_slot = UINT32_MAX;
  memset(drop, 0, sizeof(*drop));

  if (a->discarding != 0u)
    {
      if (a->drop_bytes_valid != 0u && a->discarded_bytes < UINT32_MAX)
        {
          a->discarded_bytes++;
        }

      if (ended)
        {
          finish_drop(a, drop);
        }

      return;
    }

  if (a->slot == UINT32_MAX)
    {
      for (i = 0u; i < port->packet_count; i++)
        {
          if (port->packets[i].owner == UART_SLOT_FREE)
            {
              break;
            }
        }

      if (i == port->packet_count)
        {
          a->discarding = 1u;
          a->drop_reason = OS_UART_DROP_PACKET_POOL_FULL;
          a->drop_bytes_valid = 1u;
          a->drop_packets_valid = 1u;
          a->discarded_bytes = 1u;
          if (ended)
            {
              finish_drop(a, drop);
            }

          return;
        }

      a->slot = i;
      a->length = 0u;
      a->first_timestamp_ns = ts_valid != 0u ? ts_ns : 0u;
      a->timestamp_valid = (uint8_t)ts_valid;
      port->packets[i].owner = UART_SLOT_ASSEMBLING;
    }

  ps = &port->packets[a->slot];
  if (a->length == port->profile.max_packet_bytes || a->length == ps->capacity)
    {
      ps->owner = UART_SLOT_FREE;
      a->slot = UINT32_MAX;
      a->discarding = 1u;
      a->drop_reason = OS_UART_DROP_PACKET_TOO_LONG;
      a->drop_bytes_valid = 1u;
      a->drop_packets_valid = 1u;
      a->discarded_bytes = a->length + 1u;
      a->length = 0u;
      if (ended)
        {
          finish_drop(a, drop);
        }

      return;
    }

  ps->payload[a->length++] = byte;
  if (!ended)
    {
      return;
    }

  memset(&ps->view, 0, sizeof(ps->view));
  ps->view.bytes = ps->payload;
  ps->view.length = a->length;
  ps->view.flags = OS_UART_RX_PACKET_COMPLETE | OS_UART_RX_TERMINATOR_INCLUDED;
  if (++port->next_packet_id == 0u)
    {
      port->next_packet_id = 1u;
    }

  ps->view.packet_id = port->next_packet_id;
  ps->view.source_device_id = port->device_id;
  ps->view.delivery_mode = OS_UART_RX_DELIMITED_PACKET;
  ps->view.terminator_kind = port->profile.delimiter;
  ps->view.first_timestamp_ns = a->first_timestamp_ns;
  ps->view.timestamp_valid = a->timestamp_valid;
  ps->view.config_generation = port->state.config_generation;
  ps->owner = UART_SLOT_READY;
  ps->ready_order = ++port->next_ready_order;
  port->state.rx_available_bytes += ps->view.length;

  *out_slot = a->slot;
  a->slot = UINT32_MAX;
  a->length = 0u;
  a->prev_cr = 0u;
}

static void packet_resync_gap(struct os_uart_port *port, uint32_t reason)
{
  struct os_uart_assembler *a = &port->asm_state;
  if (a->slot != UINT32_MAX)
    {
      port->packets[a->slot].owner = UART_SLOT_FREE;
      a->slot = UINT32_MAX;
    }

  a->discarding = 1u;
  a->drop_reason = reason;
  a->drop_bytes_valid = 0u;
  a->drop_packets_valid = 0u;
  a->discarded_bytes = 0u;
  a->length = 0u;
  a->prev_cr = 0u;
}

static void process_quiesced_slot(struct os_uart_port *port,
                                  struct os_uart_chunk_slot *slot,
                                  const os_uart_backend_rx_progress *rep)
{
  uint32_t idx = (uint32_t)(slot - port->chunks);
  uint8_t *bytes = chunk_buf(port, idx);
  uint32_t valid_bytes = rep->valid_bytes;
  os_uart_rx_error error = rep->error;
  irqstate_t flags;
  uint32_t i;
  bool stopped;

#ifdef CONFIG_OS_DMA
  if (slot->mapping != NULL)
    {
      if (os_dma_mapping_complete(slot->mapping, valid_bytes, true).code !=
              OS_OK ||
          os_dma_mapping_release(slot->mapping).code != OS_OK)
        {
          uart_set_state(port, OS_UART_STATE_UNAVAILABLE);
          return;
        }

      slot->mapping = NULL;
    }
#endif

  flags = spin_lock_irqsave(&port->lock);
  stopped = port->rx_stop_requested;
  if (port->config.data_bits == 7u)
    {
      for (i = 0u; i < valid_bytes; i++)
        {
          if ((bytes[i] & 0x80u) != 0u)
            {
              valid_bytes = i;
              error.errors |= OS_UART_ERROR_FRAMING;
              error.affected_bytes = 0u;
              error.count_valid = 0u;
              break;
            }
        }
    }

  if (error.errors != 0u && error.count_valid != 0u)
    {
      port->state.rx_lost_bytes += error.affected_bytes;
    }

  spin_unlock_irqrestore(&port->lock, flags);

  if (error.errors != 0u)
    {
      os_uart_event ev;
      memset(&ev, 0, sizeof(ev));
      ev.kind = OS_UART_EVENT_RX_ERROR;
      ev.data.error = error;
      uart_publish_event(port, &ev);

      if ((error.errors & OS_UART_ERROR_OVERRUN) != 0u)
        {
          memset(&ev, 0, sizeof(ev));
          ev.kind = OS_UART_EVENT_RX_OVERFLOW;
          ev.data.drop.reason = OS_UART_DROP_TRANSPORT_LOSS;
          ev.data.drop.bytes_count_valid = error.count_valid;
          ev.data.drop.discarded_bytes =
              error.count_valid != 0u ? error.affected_bytes : 0u;
          uart_publish_event(port, &ev);
        }
    }

  if (valid_bytes == 0u)
    {
      flags = spin_lock_irqsave(&port->lock);
      if (error.errors != 0u &&
          port->profile.mode == OS_UART_RX_DELIMITED_PACKET)
        {
          packet_resync_gap(port, OS_UART_DROP_RX_ERROR);
        }

      slot->owner = UART_SLOT_FREE;
      spin_unlock_irqrestore(&port->lock, flags);
      return;
    }

  if (port->profile.mode == OS_UART_RX_RAW_CHUNK)
    {
      os_uart_event ev;
      if (is_raw_sink_slot(port, idx))
        {
          struct os_uart_chunk_slot *target = NULL;
          uint32_t tidx = 0u;

          flags = spin_lock_irqsave(&port->lock);
          for (i = 0u; i + 1u < port->chunk_count; i++)
            {
              if (port->chunks[i].owner == UART_SLOT_FREE ||
                  port->chunks[i].owner == UART_SLOT_PREPARED)
                {
                  target = &port->chunks[i];
                  tidx = i;
                  target->owner = UART_SLOT_PREPARING;
                  break;
                }
            }

          if (target == NULL)
            {
              port->state.rx_lost_bytes += valid_bytes;
              slot->owner = UART_SLOT_FREE;
              spin_unlock_irqrestore(&port->lock, flags);

              memset(&ev, 0, sizeof(ev));
              ev.kind = OS_UART_EVENT_RX_OVERFLOW;
              ev.data.drop.reason = OS_UART_DROP_TRANSPORT_LOSS;
              ev.data.drop.discarded_bytes = valid_bytes;
              ev.data.drop.bytes_count_valid = 1u;
              uart_publish_event(port, &ev);
              return;
            }

          spin_unlock_irqrestore(&port->lock, flags);
          disarm_chunk_mapping(target);
          memcpy(chunk_buf(port, tidx), bytes, valid_bytes);

          flags = spin_lock_irqsave(&port->lock);
          slot->owner = UART_SLOT_FREE;
          spin_unlock_irqrestore(&port->lock, flags);

          slot = target;
          idx = tidx;
          bytes = chunk_buf(port, idx);
        }

      memset(&slot->view, 0, sizeof(slot->view));
      slot->view.bytes = bytes;
      slot->view.length = valid_bytes;
      slot->view.source_device_id = port->device_id;
      slot->view.delivery_mode = OS_UART_RX_RAW_CHUNK;
      slot->view.config_generation = port->rx_plan.config_generation;
      slot->view.first_timestamp_ns =
          rep->timestamp_valid != 0u ? rep->first_timestamp_ns : 0u;
      slot->view.timestamp_valid = rep->timestamp_valid;
      slot->view.flags = rep->idle_end != 0u ? OS_UART_RX_IDLE_END : 0u;
      if (stopped && valid_bytes < port->chunk_bytes)
        {
          slot->view.flags |= OS_UART_RX_PARTIAL;
        }

      if (error.errors != 0u)
        {
          slot->view.flags |= OS_UART_RX_ERROR_PRESENT | OS_UART_RX_PARTIAL;
        }

      flags = spin_lock_irqsave(&port->lock);
      slot->owner = UART_SLOT_READY;
      slot->ready_order = ++port->next_ready_order;
      port->state.rx_available_bytes += valid_bytes;
      memset(&ev, 0, sizeof(ev));
      ev.kind = rep->idle_end != 0u ?
                OS_UART_EVENT_RX_IDLE : OS_UART_EVENT_RX_AVAILABLE;
      ev.data.state = port->state;
      spin_unlock_irqrestore(&port->lock, flags);

      nxsem_post(&port->rx_sem);
      uart_publish_event(port, &ev);
      return;
    }

  /* Delimited packet assembly */
  for (i = 0u; i < valid_bytes; i++)
    {
      uint32_t completed = UINT32_MAX;
      os_uart_rx_drop drop;
      os_uart_event p_ev;
      os_uart_event s_ev;
      bool stop_for_pool = false;

      flags = spin_lock_irqsave(&port->lock);
      packet_feed_byte(port, bytes[i],
                       i == 0u ? rep->first_timestamp_ns : 0u,
                       i == 0u ? rep->timestamp_valid : 0u,
                       &completed, &drop);
      if (completed != UINT32_MAX)
        {
          const os_uart_rx_view *v = &port->packets[completed].view;
          memset(&p_ev, 0, sizeof(p_ev));
          p_ev.kind = OS_UART_EVENT_RX_PACKET;
          p_ev.data.packet.packet_id = v->packet_id;
          p_ev.data.packet.config_generation = v->config_generation;
          p_ev.data.packet.length = v->length;
          p_ev.data.packet.source_device_id = v->source_device_id;
          p_ev.data.packet.flags = v->flags;
          p_ev.data.packet.timestamp_valid = v->timestamp_valid;
          p_ev.data.packet.first_timestamp_ns = v->first_timestamp_ns;
          p_ev.data.packet.delivery_mode = v->delivery_mode;
          p_ev.data.packet.terminator_kind = v->terminator_kind;

          memset(&s_ev, 0, sizeof(s_ev));
          s_ev.kind = OS_UART_EVENT_RX_AVAILABLE;
          s_ev.data.state = port->state;

          if ((port->caps.flags & OS_UART_CAP_RX_STOP) != 0u &&
              !has_free_packet_locked(port))
            {
              stop_for_pool = true;
            }
        }

      spin_unlock_irqrestore(&port->lock, flags);

      if (drop.reason != 0u)
        {
          os_uart_event dev_ev;
          memset(&dev_ev, 0, sizeof(dev_ev));
          dev_ev.kind = OS_UART_EVENT_RX_DISCARD;
          dev_ev.data.drop = drop;
          uart_publish_event(port, &dev_ev);
        }

      if (completed != UINT32_MAX)
        {
          nxsem_post(&port->rx_sem);
          uart_publish_event(port, &p_ev);
          uart_publish_event(port, &s_ev);
          if (stop_for_pool)
            {
              uart_rx_request_stop(port);
            }
        }
    }

  flags = spin_lock_irqsave(&port->lock);
  if (error.errors != 0u)
    {
      packet_resync_gap(port, OS_UART_DROP_RX_ERROR);
    }

  slot->owner = UART_SLOT_FREE;
  spin_unlock_irqrestore(&port->lock, flags);
}

static void preload_free_rx_slots(struct os_uart_port *port)
{
  uint32_t i;
  for (i = 0u; i < port->chunk_count; i++)
    {
      uint64_t marker;
      irqstate_t flags = spin_lock_irqsave(&port->lock);
      if (!port->rx_active || port->rx_stop_requested || port->rx_final_seen ||
          port->closing || port->configuring || port->rs485_tx_wait)
        {
          spin_unlock_irqrestore(&port->lock, flags);
          return;
        }

      if (port->chunks[i].owner != UART_SLOT_FREE)
        {
          spin_unlock_irqrestore(&port->lock, flags);
          continue;
        }

      marker = port->rx_plan.producer_marker;
      port->chunks[i].owner = UART_SLOT_PREPARING;
      port->rx_preparing_count++;
      spin_unlock_irqrestore(&port->lock, flags);

      if (arm_chunk_slot(port, i, marker, UINT32_MAX,
                         UART_SLOT_PREPARED).code != OS_OK)
        {
          bool notify_done;
          bool closing;
          struct os_session_core *sess;

          flags = spin_lock_irqsave(&port->lock);
          port->chunks[i].owner = UART_SLOT_FREE;
          port->rx_preparing_count--;
          sess = port->session;
          closing = port->closing;
          notify_done = port->rx_preparing_count == 0u &&
                        (port->rx_final_seen || port->closing ||
                         port->configuring);
          spin_unlock_irqrestore(&port->lock, flags);
          if (notify_done)
            {
              if (sess != NULL)
                {
                  (void)os_typed_session_schedule_producer(sess);
                }

              wake_rx_transition_waiters(port, sess, true, closing);
            }

          return;
        }

      {
        bool notify_done;
        bool closing;
        struct os_session_core *sess;

        flags = spin_lock_irqsave(&port->lock);
        if (!port->rx_active || port->rx_stop_requested ||
            port->rx_final_seen || port->rx_plan.producer_marker != marker)
          {
            /* Keep rx_preparing_count > 0 across disarm_chunk_mapping so
             * concurrent close cannot finalize before slot->mapping is freed.
             */
            spin_unlock_irqrestore(&port->lock, flags);
            disarm_chunk_mapping(&port->chunks[i]);
            flags = spin_lock_irqsave(&port->lock);
            port->chunks[i].owner = UART_SLOT_FREE;
          }

        port->rx_preparing_count--;
        sess = port->session;
        closing = port->closing;
        notify_done = port->rx_preparing_count == 0u &&
                      (port->rx_final_seen || port->closing ||
                       port->configuring);
        spin_unlock_irqrestore(&port->lock, flags);

        if (notify_done)
          {
            if (sess != NULL)
              {
                (void)os_typed_session_schedule_producer(sess);
              }

            wake_rx_transition_waiters(port, sess, true, closing);
          }
      }
    }
}

void uart_rx_pump(struct os_session_core *session)
{
  struct os_uart_port *port = uart_find_port(os_typed_session_device_id(session));
  irqstate_t flags;
  uint32_t i;

  if (port == NULL)
    {
      return;
    }

  for (;;)
    {
      struct os_uart_chunk_slot *slot = NULL;
      os_uart_backend_rx_progress rep;

      flags = spin_lock_irqsave(&port->lock);
      if (port->rx_starting)
        {
          spin_unlock_irqrestore(&port->lock, flags);
          return;
        }

      for (i = 0u; i < port->chunk_count; i++)
        {
          if (port->chunks[i].report_pending &&
              (slot == NULL || port->chunks[i].ready_order < slot->ready_order))
            {
              slot = &port->chunks[i];
            }
        }

      if (slot != NULL)
        {
          rep = slot->reported;
          slot->report_pending = false;
        }

      spin_unlock_irqrestore(&port->lock, flags);
      if (slot == NULL)
        {
          break;
        }

      if (rep.slot_quiesced != 0u)
        {
          process_quiesced_slot(port, slot, &rep);
        }
    }

  flags = spin_lock_irqsave(&port->lock);
  bool finish_plan = port->rx_active && port->rx_final_seen &&
                     port->rx_preparing_count == 0u;
  spin_unlock_irqrestore(&port->lock, flags);

  if (finish_plan)
    {
      for (i = 0u; i < port->chunk_count; i++)
        {
          flags = spin_lock_irqsave(&port->lock);
          uint8_t owner = port->chunks[i].owner;
          bool same_marker = port->chunks[i].producer_marker ==
                             port->rx_plan.producer_marker;
          spin_unlock_irqrestore(&port->lock, flags);

          if (same_marker && owner == UART_SLOT_PREPARED)
            {
              disarm_chunk_mapping(&port->chunks[i]);
              flags = spin_lock_irqsave(&port->lock);
              port->chunks[i].owner = UART_SLOT_FREE;
              spin_unlock_irqrestore(&port->lock, flags);
            }
          else if (same_marker && owner == UART_SLOT_PRODUCER)
            {
              if (!port->chunks[i].slot_quiesced_seen)
                {
                  uart_set_state(port, OS_UART_STATE_UNAVAILABLE);
                  return;
                }

              process_quiesced_slot(port, &port->chunks[i],
                                    &port->chunks[i].reported);
            }
        }

      flags = spin_lock_irqsave(&port->lock);
      port->rx_active = false;
      port->rx_quiesced = true;
      port->rx_stop_requested = false;
      port->rx_stop_sent = false;
      port->rx_final_seen = false;
      struct os_uart_tx_item *rs485_tx =
          port->rs485_tx_wait ? port->tx_head : NULL;
      bool closing = port->closing;
      spin_unlock_irqrestore(&port->lock, flags);

      nxsem_post(&port->rx_sem);
      if (closing)
        {
          os_typed_session_notify_close_progress(session);
          return;
        }

      if (rs485_tx != NULL)
        {
          (void)os_typed_request_schedule(rs485_tx->request);
          return;
        }
    }

  flags = spin_lock_irqsave(&port->lock);
  bool rx_active = port->rx_active;
  bool can_run = !port->closing && !port->configuring && !port->rs485_tx_wait &&
                 port->configured &&
                 port->state.state != OS_UART_STATE_UNAVAILABLE;
  spin_unlock_irqrestore(&port->lock, flags);

  if (rx_active && can_run)
    {
      preload_free_rx_slots(port);
    }
  else if (!rx_active && can_run)
    {
      (void)uart_rx_start(port);
    }
}

/* Public Zero-Copy RX Lease APIs */

static os_result try_acquire_lease(struct os_session_core *session,
                                   struct os_uart_port *port,
                                   os_uart_rx_lease **out)
{
  struct os_uart_rx_lease *lease = NULL;
  uint64_t best_order = UINT64_MAX;
  irqstate_t flags;
  os_result res;
  uint32_t i;

  if (out == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  res = os_typed_session_acquire_lease(session);
  if (res.code != OS_OK)
    {
      return res;
    }

  flags = spin_lock_irqsave(&port->lock);
  if (!port->opened || port->closing || port->configuring)
    {
      spin_unlock_irqrestore(&port->lock, flags);
      os_typed_session_release_lease(session);
      return uart_res(OS_UNAVAILABLE);
    }

  if (port->profile.mode == OS_UART_RX_DELIMITED_PACKET)
    {
      for (i = 0u; i < port->packet_count; i++)
        {
          if (port->packets[i].owner == UART_SLOT_READY &&
              port->packets[i].ready_order < best_order)
            {
              best_order = port->packets[i].ready_order;
              lease = &port->packets[i].lease;
              lease->slot_index = i;
              lease->is_packet = true;
            }
        }
    }
  else
    {
      for (i = 0u; i < port->chunk_count; i++)
        {
          if (port->chunks[i].owner == UART_SLOT_READY &&
              port->chunks[i].ready_order < best_order)
            {
              best_order = port->chunks[i].ready_order;
              lease = &port->chunks[i].lease;
              lease->slot_index = i;
              lease->is_packet = false;
            }
        }
    }

  if (lease == NULL)
    {
      spin_unlock_irqrestore(&port->lock, flags);
      os_typed_session_release_lease(session);
      return uart_res(OS_PENDING);
    }

  lease->port = port;
  lease->session = session;
  lease->live = true;
  if (lease->is_packet)
    {
      port->packets[lease->slot_index].owner = UART_SLOT_APP_LEASED;
      port->state.rx_available_bytes -=
          port->packets[lease->slot_index].view.length;
    }
  else
    {
      port->chunks[lease->slot_index].owner = UART_SLOT_APP_LEASED;
      port->state.rx_available_bytes -=
          port->chunks[lease->slot_index].view.length;
    }

  port->state.outstanding_rx_leases++;
  spin_unlock_irqrestore(&port->lock, flags);

  *out = lease;
  return OS_RESULT_OK;
}

os_result os_uart_try_receive(os_uart_session *uart, os_uart_rx_lease **out)
{
  struct os_session_core *session = NULL;
  struct os_uart_port *port = NULL;
  os_result res;

  res = uart_resolve_session(uart, &session, &port);
  if (res.code != OS_OK)
    {
      if (out != NULL)
        {
          *out = NULL;
        }

      return res;
    }

  return try_acquire_lease(session, port, out);
}

os_result os_uart_receive(os_uart_session *uart, os_deadline deadline,
                          os_uart_rx_lease **out)
{
  struct os_session_core *session = NULL;
  struct os_uart_port *port = NULL;
  os_result res;

  if (up_interrupt_context() || os_typed_in_dispatcher() ||
      os_typed_in_engine())
    {
      if (out != NULL)
        {
          *out = NULL;
        }

      return uart_res(OS_INVALID_CONTEXT);
    }

  res = uart_resolve_session(uart, &session, &port);
  if (res.code != OS_OK)
    {
      if (out != NULL)
        {
          *out = NULL;
        }

      return res;
    }

  for (;;)
    {
      res = try_acquire_lease(session, port, out);
      if (res.code != OS_PENDING)
        {
          return res;
        }

      if (os_typed_session_is_closing(session))
        {
          return uart_res(OS_UNAVAILABLE);
        }

      res = os_typed_wait_sem(&port->rx_sem, deadline);
      if (res.code != OS_OK)
        {
          return res;
        }
    }
}

os_result os_uart_rx_get_view(os_uart_rx_lease *lease, os_uart_rx_view *out)
{
  struct os_uart_port *port;
  irqstate_t flags;

  if (lease == NULL || out == NULL || lease->port == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  port = lease->port;
  flags = spin_lock_irqsave(&port->lock);
  if (!lease->live)
    {
      spin_unlock_irqrestore(&port->lock, flags);
      return uart_res(OS_INVALID_ARGUMENT);
    }

  *out = lease->is_packet ? port->packets[lease->slot_index].view :
                            port->chunks[lease->slot_index].view;
  spin_unlock_irqrestore(&port->lock, flags);
  return OS_RESULT_OK;
}

os_result os_uart_release_rx(os_uart_rx_lease *lease)
{
  struct os_uart_port *port;
  struct os_session_core *session;
  irqstate_t flags;

  if (lease == NULL || lease->port == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context())
    {
      return uart_res(OS_INVALID_CONTEXT);
    }

  port = lease->port;
  flags = spin_lock_irqsave(&port->lock);
  if (!lease->live)
    {
      spin_unlock_irqrestore(&port->lock, flags);
      return uart_res(OS_INVALID_ARGUMENT);
    }

  session = lease->session;
  lease->live = false;
  if (lease->is_packet)
    {
      port->packets[lease->slot_index].owner = UART_SLOT_FREE;
    }
  else
    {
      port->chunks[lease->slot_index].owner = UART_SLOT_FREE;
    }

  if (port->state.outstanding_rx_leases > 0u)
    {
      port->state.outstanding_rx_leases--;
    }

  spin_unlock_irqrestore(&port->lock, flags);

  os_typed_session_release_lease(session);
  (void)os_typed_session_schedule_producer(session);
  return OS_RESULT_OK;
}
