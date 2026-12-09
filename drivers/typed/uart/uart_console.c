#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include "uart_internal.h"

#include <string.h>

static void uart_console_on_uart_event(os_uart_listener *self, uint32_t events)
{
  uart_sync_priv *priv =
    OS_CONTAINER_OF(self, uart_sync_priv, console_listener);
  os_console_rx_listener *cb = NULL;
  void (*fn)(os_console_rx_listener *listener) = NULL;
  irqstate_t flags;

  if ((events & (OS_UART_EV_RX_READY | OS_UART_EV_ERROR)) == 0u)
    {
      return;
    }

  flags = spin_lock_irqsave(&priv->sync.session.lock);
  if (priv->console_rx != NULL && priv->console_rx->on_rx_ready != NULL)
    {
      cb = priv->console_rx;
      fn = cb->on_rx_ready;
    }
  spin_unlock_irqrestore(&priv->sync.session.lock, flags);

  if (cb != NULL)
    {
      fn(cb);
    }
}

static os_result uart_console_open_device(const os_device_desc *dev,
                                          uint32_t *out_handle,
                                          os_console_transport_caps *out_caps)
{
  os_uart uart = OS_UART_INVALID;
  os_uart_info uinfo;
  os_uart_state st;
  os_result res;

  if (out_handle != NULL)
    {
      *out_handle = 0u;
    }
  if (out_caps != NULL)
    {
      memset(out_caps, 0, sizeof(*out_caps));
    }

  if (os_typed_in_bad_thread_context())
    {
      return uart_res(OS_INVALID_CONTEXT);
    }

  if (dev == NULL || out_handle == NULL || out_caps == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  res = os_uart_open_device(dev, &uart);
  if (res.code != OS_OK)
    {
      return res;
    }

  memset(&uinfo, 0, sizeof(uinfo));
  res = os_uart_get_info(uart, &uinfo);
  if (res.code != OS_OK)
    {
      (void)os_uart_close(uart, os_typed_deadline_after_ms(200u));
      return res;
    }

  memset(&st, 0, sizeof(st));
  if (os_uart_get_state(uart, &st).code == OS_OK &&
      st.actual_line.baudrate != 0u)
    {
      out_caps->baudrate = st.actual_line.baudrate;
    }
  else
    {
      out_caps->baudrate = uinfo.initial_line.baudrate;
    }

  out_caps->rx_enabled = uinfo.rx_enabled;
  *out_handle = uart.v;
  return OS_RESULT_OK;
}

static os_result uart_console_close(uint32_t handle, os_deadline deadline)
{
  return os_uart_close((os_uart){ handle }, deadline);
}

static os_result uart_console_write(uint32_t handle,
                                    const uint8_t *buf,
                                    uint32_t len,
                                    os_deadline deadline,
                                    uint32_t *out_sent)
{
  return os_uart_send((os_uart){ handle }, buf, len, deadline, out_sent);
}

static os_result uart_console_read(uint32_t handle,
                                   uint8_t *buf,
                                   uint32_t len,
                                   os_deadline deadline,
                                   uint32_t *out_read)
{
  os_uart uart = { handle };
  os_uart_rx_mode rx_mode = OS_UART_RX_DISABLED;
  os_transport_mode rx_transport = OS_TRANSPORT_POLL;
  uint32_t start_abort_seq = 0u;
  os_uart_rx_info info;
  os_result res;

  if (out_read != NULL)
    {
      *out_read = 0u;
    }

  if (os_typed_in_bad_thread_context())
    {
      return uart_res(OS_INVALID_CONTEXT);
    }

  if (buf == NULL || len == 0u || out_read == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  res = os_uart_internal_query_rx_mode(uart, &rx_mode, &rx_transport,
                                       &start_abort_seq);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (rx_mode != OS_UART_RX_DISABLED && rx_transport == OS_TRANSPORT_POLL)
    {
      if (rx_mode == OS_UART_RX_DELIMITED)
        {
          /* Immediate probe in delimited polling mode would consume and
           * discard an incomplete line before its delimiter arrives.
           */
          if (deadline.monotonic_ns == 0u)
            {
              return uart_res(OS_TIMEOUT);
            }
        }
      else if (deadline.monotonic_ns != 0u)
        {
          /* Cooperative 1 ms wait-queue pacing avoids 100% CPU busy-wait
           * inside backend rx_poll while waking immediately on abort/close.
           */
          for (; ; )
            {
              memset(&info, 0, sizeof(info));
              res = os_uart_read(uart, buf, len, OS_DEADLINE_IMMEDIATE, &info);
              if (res.code == OS_OK)
                {
                  *out_read = info.bytes_read;
                  return OS_RESULT_OK;
                }
              if (res.code != OS_TIMEOUT)
                {
                  return res;
                }
              if (os_typed_deadline_expired(deadline))
                {
                  return uart_res(OS_TIMEOUT);
                }

              res = os_uart_internal_poll_sleep(uart, start_abort_seq,
                                                deadline);
              if (res.code != OS_OK && res.code != OS_TIMEOUT)
                {
                  return res;
                }
            }
        }
    }

  memset(&info, 0, sizeof(info));
  res = os_uart_read(uart, buf, len, deadline, &info);
  if (res.code == OS_OK)
    {
      *out_read = info.bytes_read;
    }

  return res;
}

static os_result uart_console_drain(uint32_t handle, os_deadline deadline)
{
  return os_uart_drain((os_uart){ handle }, deadline);
}

static os_result uart_console_set_rx_listener(
  uint32_t handle,
  os_console_rx_listener *listener)
{
  return os_uart_internal_set_console_rx_listener(
    (os_uart){ handle }, listener, uart_console_on_uart_event);
}

const os_console_transport_ops g_os_uart_console_ops =
{
  .open_device     = uart_console_open_device,
  .close           = uart_console_close,
  .write           = uart_console_write,
  .read            = uart_console_read,
  .drain           = uart_console_drain,
  .set_rx_listener = uart_console_set_rx_listener
};
