#include <nuttx/config.h>

#include <drivers/typed/console/console_ctx_internal.h>
#include <drivers/typed/core/internal.h>
#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/uart.h>
#include <string.h>

#define UART_CONSOLE_CLOSE_TIMEOUT_MS 200u
#define UART_CONSOLE_POLL_SLICE_NS    UINT64_C(1000000)

typedef struct uart_console_ctx
{
  os_console_transport_base base;
  os_uart_listener          uart_listener;
  os_typed_wait_queue       poll_waitq;
  uint8_t                   rx_mode;
  uint8_t                   rx_transport;
} uart_console_ctx;

_Static_assert(offsetof(uart_console_ctx, base) == 0u,
               "uart_console_ctx.base must be first member");
_Static_assert(sizeof(uart_console_ctx) <=
                 sizeof(((os_console_transport_ctx *)0)->priv_storage),
               "os_console_transport_ctx.priv_storage too small for uart");
_Static_assert(_Alignof(uart_console_ctx) <= _Alignof(uint64_t),
               "uart_console_ctx alignment mismatch");

static inline os_result uart_con_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_UART, 0u, 0u);
}

static inline uart_console_ctx *uart_con_ctx(os_console_transport_ctx *ctx)
{
  return (uart_console_ctx *)(uintptr_t)ctx->priv_storage;
}

static void uart_console_on_uart_event(os_uart_listener *self, uint32_t events)
{
  uart_console_ctx *u = OS_CONTAINER_OF(self, uart_console_ctx, uart_listener);

  if ((events & (OS_UART_EV_RX_READY | OS_UART_EV_ERROR)) == 0u)
    {
      return;
    }
  os_console_ctx_dispatch_rx(&u->base, (uint8_t)OS_DOMAIN_UART);
}

static bool uart_console_poll_busy_locked(os_typed_wait_queue *q, uintptr_t arg)
{
  uart_console_ctx *u = OS_CONTAINER_OF(q, uart_console_ctx, poll_waitq);
  (void)arg;
  return u->base.bind_state == (uint8_t)OS_CONSOLE_BIND_BOUND;
}

static os_result uart_console_poll_sleep(uart_console_ctx *u,
                                         os_deadline deadline)
{
  os_deadline slice =
    os_typed_poll_slice_deadline(deadline, UART_CONSOLE_POLL_SLICE_NS);
  bool still_bound;
  irqstate_t flags;
  os_result res;

  flags = spin_lock_irqsave(&u->base.lock);
  if (u->base.bind_state != (uint8_t)OS_CONSOLE_BIND_BOUND)
    {
      spin_unlock_irqrestore(&u->base.lock, flags);
      return uart_con_res(OS_CANCELLED);
    }
  res = os_typed_wq_wait_deadline_locked(&u->poll_waitq, &u->base.lock, &flags,
                                         0u, uart_console_poll_busy_locked, 0u,
                                         slice, OS_DOMAIN_UART);
  still_bound = (u->base.bind_state == (uint8_t)OS_CONSOLE_BIND_BOUND);
  spin_unlock_irqrestore(&u->base.lock, flags);

  if (!still_bound)
    {
      return uart_con_res(OS_CANCELLED);
    }
  if (res.code == OS_NO_MEMORY)
    {
      os_typed_force_wait_backoff();
      return uart_con_res(OS_TIMEOUT);
    }
  return res;
}

static os_result uart_console_open_device(os_console_transport_ctx *ctx,
                                          const os_device_desc *dev,
                                          uint32_t *out_handle,
                                          os_console_transport_caps *out_caps)
{
  uart_console_ctx *u;
  const os_uart_family_config_t *fcfg;
  os_uart uart = OS_UART_INVALID;
  os_uart_info uinfo;
  os_uart_state st;
  os_uart_rx_mode rx_mode;
  os_transport_mode rx_transport;
  irqstate_t flags;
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
      return uart_con_res(OS_INVALID_CONTEXT);
    }

  if (ctx == NULL || dev == NULL || out_handle == NULL || out_caps == NULL)
    {
      return uart_con_res(OS_INVALID_ARGUMENT);
    }

  u = uart_con_ctx(ctx);
  res = os_console_ctx_begin_open(&u->base, (uint8_t)OS_DOMAIN_UART);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_uart_open_device(dev, &uart);
  if (res.code != OS_OK)
    {
      os_console_ctx_abort_open(&u->base);
      return res;
    }

  memset(&uinfo, 0, sizeof(uinfo));
  res = os_uart_get_info(uart, &uinfo);
  if (res.code != OS_OK || dev->family_config == NULL)
    {
      (void)os_uart_close(
        uart, os_typed_deadline_after_ms(UART_CONSOLE_CLOSE_TIMEOUT_MS));
      os_console_ctx_abort_open(&u->base);
      return res.code != OS_OK ? res : uart_con_res(OS_UNAVAILABLE);
    }

  fcfg = (const os_uart_family_config_t *)(uintptr_t)dev->family_config;
  rx_mode = fcfg->rx_mode;
  rx_transport = fcfg->dma.rx_mode;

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

  flags = spin_lock_irqsave(&u->base.lock);
  memset(&u->base + 1, 0, sizeof(*u) - sizeof(u->base));
  u->uart_listener.on_event = uart_console_on_uart_event;
  os_typed_wq_init(&u->poll_waitq);
  u->rx_mode = (uint8_t)rx_mode;
  u->rx_transport = (uint8_t)rx_transport;
  os_console_ctx_commit_open_locked(&u->base, (uint8_t)OS_DOMAIN_UART, uart.v);
  spin_unlock_irqrestore(&u->base.lock, flags);

  out_caps->rx_enabled = uinfo.rx_enabled;
  *out_handle = uart.v;
  return OS_RESULT_OK;
}

static os_result uart_console_close(os_console_transport_ctx *ctx,
                                    uint32_t handle,
                                    os_deadline deadline)
{
  uart_console_ctx *u;
  os_uart uart = { handle };
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return uart_con_res(OS_INVALID_CONTEXT);
    }
  if (ctx == NULL)
    {
      return uart_con_res(OS_INVALID_ARGUMENT);
    }

  u = uart_con_ctx(ctx);
  res = os_console_ctx_begin_close(&u->base, (uint8_t)OS_DOMAIN_UART, handle,
                                   &u->poll_waitq);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_uart_close(uart, deadline);
  if (res.code != OS_OK && res.code != OS_NOT_FOUND &&
      res.code != OS_UNAVAILABLE)
    {
      os_console_ctx_cancel_close(&u->base);
      return res;
    }

  if (res.code == OS_NOT_FOUND || res.code == OS_UNAVAILABLE)
    {
      (void)os_uart_set_listener(uart, NULL, 0u);
    }

  os_console_ctx_drain_and_finish_close(&u->base);
  return res;
}

static os_result uart_console_write(os_console_transport_ctx *ctx,
                                    uint32_t handle,
                                    const uint8_t *buf,
                                    uint32_t len,
                                    os_deadline deadline,
                                    uint32_t *out_sent)
{
  uart_console_ctx *u;
  os_result res;

  if (out_sent != NULL)
    {
      *out_sent = 0u;
    }
  if (os_typed_in_bad_thread_context())
    {
      return uart_con_res(OS_INVALID_CONTEXT);
    }
  if (ctx == NULL)
    {
      return uart_con_res(OS_INVALID_ARGUMENT);
    }

  u = uart_con_ctx(ctx);
  res = os_console_ctx_enter_op(&u->base, (uint8_t)OS_DOMAIN_UART, handle);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_uart_send((os_uart){ handle }, buf, len, deadline, out_sent);
  os_console_ctx_leave_op(&u->base);
  return res;
}

static os_result uart_console_read(os_console_transport_ctx *ctx,
                                   uint32_t handle,
                                   uint8_t *buf,
                                   uint32_t len,
                                   os_deadline deadline,
                                   uint32_t *out_read)
{
  uart_console_ctx *u;
  os_uart uart = { handle };
  os_uart_rx_mode rx_mode;
  os_transport_mode rx_transport;
  os_uart_rx_info info;
  irqstate_t flags = 0u;
  os_result res;

  if (out_read != NULL)
    {
      *out_read = 0u;
    }
  if (os_typed_in_bad_thread_context())
    {
      return uart_con_res(OS_INVALID_CONTEXT);
    }
  if (ctx == NULL || buf == NULL || len == 0u || out_read == NULL)
    {
      return uart_con_res(OS_INVALID_ARGUMENT);
    }

  u = uart_con_ctx(ctx);
  res = os_console_ctx_enter_op_locked(&u->base, (uint8_t)OS_DOMAIN_UART,
                                       handle, &flags);
  if (res.code != OS_OK)
    {
      return res;
    }
  rx_mode = (os_uart_rx_mode)u->rx_mode;
  rx_transport = (os_transport_mode)u->rx_transport;
  spin_unlock_irqrestore(&u->base.lock, flags);

  if (rx_mode != OS_UART_RX_DISABLED && rx_transport == OS_TRANSPORT_POLL)
    {
      if (rx_mode == OS_UART_RX_DELIMITED)
        {
          if (deadline.monotonic_ns == 0u)
            {
              res = uart_con_res(OS_TIMEOUT);
              goto out_release;
            }
        }
      else if (deadline.monotonic_ns != 0u)
        {
          for (; ; )
            {
              memset(&info, 0, sizeof(info));
              res = os_uart_read(uart, buf, len, OS_DEADLINE_IMMEDIATE, &info);
              if (res.code == OS_OK)
                {
                  *out_read = info.bytes_read;
                  goto out_release;
                }
              if (res.code != OS_TIMEOUT)
                {
                  goto out_release;
                }
              if (os_typed_deadline_expired(deadline))
                {
                  res = uart_con_res(OS_TIMEOUT);
                  goto out_release;
                }

              res = uart_console_poll_sleep(u, deadline);
              if (res.code != OS_OK && res.code != OS_TIMEOUT)
                {
                  goto out_release;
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

out_release:
  os_console_ctx_leave_op(&u->base);
  return res;
}

static os_result uart_console_drain(os_console_transport_ctx *ctx,
                                    uint32_t handle,
                                    os_deadline deadline)
{
  uart_console_ctx *u;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return uart_con_res(OS_INVALID_CONTEXT);
    }
  if (ctx == NULL)
    {
      return uart_con_res(OS_INVALID_ARGUMENT);
    }

  u = uart_con_ctx(ctx);
  res = os_console_ctx_enter_op(&u->base, (uint8_t)OS_DOMAIN_UART, handle);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = os_uart_drain((os_uart){ handle }, deadline);
  os_console_ctx_leave_op(&u->base);
  return res;
}

static os_result uart_console_set_rx_listener(
  os_console_transport_ctx *ctx,
  uint32_t handle,
  os_console_rx_listener *listener)
{
  uart_console_ctx *u;
  os_uart uart = { handle };
  os_console_rx_listener *old_rx = NULL;
  irqstate_t flags = 0u;
  os_result res;

  if (os_typed_in_bad_thread_context())
    {
      return uart_con_res(OS_INVALID_CONTEXT);
    }
  if (ctx == NULL || (listener != NULL && listener->on_rx_ready == NULL))
    {
      return uart_con_res(OS_INVALID_ARGUMENT);
    }

  u = uart_con_ctx(ctx);
  res = os_console_ctx_enter_op_ex_locked(&u->base, (uint8_t)OS_DOMAIN_UART,
                                          handle, listener == NULL, &flags);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (listener != NULL)
    {
      if (u->rx_mode == (uint8_t)OS_UART_RX_DISABLED ||
          u->rx_transport == (uint8_t)OS_TRANSPORT_POLL)
        {
          spin_unlock_irqrestore(&u->base.lock, flags);
          res = uart_con_res(OS_UNSUPPORTED);
          goto out_release;
        }
      old_rx = u->base.console_rx;
      u->base.console_rx = listener;
      spin_unlock_irqrestore(&u->base.lock, flags);

      res = os_uart_set_listener(uart, &u->uart_listener,
                                 OS_UART_EV_RX_READY | OS_UART_EV_ERROR);
      if (res.code != OS_OK)
        {
          flags = spin_lock_irqsave(&u->base.lock);
          if (u->base.console_rx == listener)
            {
              u->base.console_rx = old_rx;
            }
          spin_unlock_irqrestore(&u->base.lock, flags);
        }
      goto out_release;
    }

  spin_unlock_irqrestore(&u->base.lock, flags);
  res = os_uart_set_listener(uart, NULL, 0u);
  if (res.code == OS_OK || res.code == OS_CANCELLED ||
      res.code == OS_UNAVAILABLE || res.code == OS_NOT_FOUND)
    {
      flags = spin_lock_irqsave(&u->base.lock);
      u->base.console_rx = NULL;
      spin_unlock_irqrestore(&u->base.lock, flags);
    }

out_release:
  os_console_ctx_leave_op(&u->base);
  return res;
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
