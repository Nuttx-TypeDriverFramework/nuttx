#include "private.h"
#include "../core/internal.h"

#include <limits.h>
#include <assert.h>
#include <string.h>

static bool uart_terminator(struct uart_adapter *adapter, uint8_t byte)
{
  struct os_uart_assembler_state *a = adapter->assembler;
  bool ended;

  if (adapter->profile.delimiter == OS_UART_DELIMITER_CR)
    {
      ended = byte == '\r';
    }
  else if (adapter->profile.delimiter == OS_UART_DELIMITER_LF)
    {
      ended = byte == '\n';
    }
  else
    {
      ended = a->prev_cr && byte == '\n';
    }

  a->prev_cr = byte == '\r';
  return ended;
}

static void uart_drop_finish(struct os_uart_assembler_state *a,
                             os_uart_rx_drop *drop)
{
  drop->reason = a->drop_reason;
  drop->discarded_bytes = a->drop_bytes_valid ? a->discarded_bytes : 0;
  drop->bytes_count_valid = a->drop_bytes_valid;
  drop->discarded_packets = a->drop_packets_valid ? 1 : 0;
  drop->packets_count_valid = a->drop_packets_valid;
  a->discarding = 0;
  a->discarded_bytes = 0;
  a->prev_cr = 0;
}

void uart_packet_feed(struct uart_adapter *adapter, uint8_t byte,
                      uint64_t timestamp_ns, uint32_t timestamp_valid,
                      uint32_t *completed_slot, os_uart_rx_drop *drop)
{
  struct os_uart_assembler_state *a = adapter->assembler;
  struct os_uart_packet_slot *slot;
  uint32_t i;
  bool ended;

  DEBUGASSERT(a != NULL && completed_slot != NULL && drop != NULL);
  *completed_slot = UINT32_MAX;
  memset(drop, 0, sizeof(*drop));
  ended = uart_terminator(adapter, byte);
  if (a->discarding)
    {
      if (a->drop_bytes_valid && a->discarded_bytes < UINT32_MAX)
        {
          a->discarded_bytes++;
        }

      if (ended)
        {
          uart_drop_finish(a, drop);
        }

      return;
    }

  if (a->slot == UINT32_MAX)
    {
      for (i = 0; i < adapter->packet_count; i++)
        {
          if (adapter->packets[i].owner == UART_SLOT_FREE)
            {
              break;
            }
        }

      if (i == adapter->packet_count)
        {
          a->discarding = 1;
          a->drop_reason = OS_UART_DROP_PACKET_POOL_FULL;
          a->drop_bytes_valid = 1;
          a->drop_packets_valid = 1;
          a->discarded_bytes = 1;
          if (ended)
            {
              uart_drop_finish(a, drop);
            }

          return;
        }

      a->slot = i;
      a->length = 0;
      a->first_timestamp_ns = timestamp_valid ? timestamp_ns : 0;
      a->timestamp_valid = timestamp_valid;
      adapter->packets[i].owner = UART_SLOT_ASSEMBLING;
    }

  slot = &adapter->packets[a->slot];
  DEBUGASSERT(slot->capacity >= adapter->profile.max_packet_bytes);
  if (a->length == adapter->profile.max_packet_bytes ||
      a->length == slot->capacity)
    {
      slot->owner = UART_SLOT_FREE;
      a->slot = UINT32_MAX;
      a->discarding = 1;
      a->drop_reason = OS_UART_DROP_PACKET_TOO_LONG;
      a->drop_bytes_valid = 1;
      a->drop_packets_valid = 1;
      a->discarded_bytes = a->length + 1;
      a->length = 0;
      if (ended)
        {
          uart_drop_finish(a, drop);
        }

      return;
    }

  slot->payload[a->length++] = byte;
  if (!ended)
    {
      return;
    }

  memset(&slot->view, 0, sizeof(slot->view));
  slot->view.abi.abi_size = sizeof(slot->view);
  slot->view.abi.abi_major = 1;
  slot->view.bytes = slot->payload;
  slot->view.length = a->length;
  slot->view.flags = OS_UART_RX_PACKET_COMPLETE |
                     OS_UART_RX_TERMINATOR_INCLUDED;
  if (++adapter->next_packet_id == 0)
    {
      adapter->next_packet_id++;
    }

  slot->view.packet_id = adapter->next_packet_id;
  slot->view.source_device_id =
      os_typed_session_device_id(adapter->session);
  slot->view.delivery_mode = OS_UART_RX_DELIMITED_PACKET;
  slot->view.terminator_kind = adapter->profile.delimiter;
  slot->view.first_timestamp_ns = a->first_timestamp_ns;
  slot->view.timestamp_valid = a->timestamp_valid;
  slot->view.config_epoch = adapter->state.config_epoch;
  /* RX worker reserves every metadata receipt before publishing Ready. */
  a->slot = UINT32_MAX;
  a->length = 0;
  a->prev_cr = 0;
  *completed_slot = (uint32_t)(slot - adapter->packets);
}

void uart_packet_gap(struct uart_adapter *adapter, uint32_t reason,
                     os_uart_rx_drop *drop)
{
  struct os_uart_assembler_state *a = adapter->assembler;

  memset(drop, 0, sizeof(*drop));
  if (a->slot != UINT32_MAX)
    {
      adapter->packets[a->slot].owner = UART_SLOT_FREE;
      a->slot = UINT32_MAX;
    }

  a->discarding = 1;
  a->drop_reason = reason;
  a->drop_bytes_valid = 0;
  a->drop_packets_valid = 0;
  a->discarded_bytes = 0;
  a->length = 0;
  a->prev_cr = 0;
}
