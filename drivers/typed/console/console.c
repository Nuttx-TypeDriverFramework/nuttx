#include <nuttx/config.h>

#include "drivers/typed/core/internal.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <termios.h>

#include <nuttx/arch.h>
#include <nuttx/ascii.h>
#include <nuttx/compiler.h>
#include <nuttx/fs/fs.h>
#include <nuttx/fs/ioctl.h>
#include <nuttx/init.h>
#include <nuttx/irq.h>
#include <nuttx/mutex.h>
#include <nuttx/sched.h>
#include <nuttx/semaphore.h>
#include <nuttx/serial/tioctl.h>
#include <nuttx/syslog/syslog.h>
#include <nuttx/typed/console.h>
#include <nuttx/typed/init.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/request.h>
#ifdef CONFIG_OS_UART
#  include <nuttx/typed/uart.h>
#endif

#define CONSOLE_MAX_POLLWAITERS 4
#define CONSOLE_TX_BUF_BYTES    256u
#define CONSOLE_ECHO_BUF_BYTES  64u
#define CONSOLE_TX_TIMEOUT_MS   1000u

struct os_console_state
{
  mutex_t          tx_lock;
  mutex_t          rx_lock;
  mutex_t          poll_lock;
  sem_t            rx_sem;
  struct termios   tc;
  uint8_t          escape;
  bool             early_registered;
  volatile bool    handed_off;
  FAR struct pollfd *fds[CONSOLE_MAX_POLLWAITERS];
#ifdef CONFIG_OS_UART
  os_uart_session  *uart;
  os_subscription  *rx_sub;
  os_uart_rx_lease *rx_lease;
  os_uart_rx_view   rx_view;
  uint32_t          rx_offset;
#endif
};

/* 32-byte cache-line aligned static TX staging buffer in AXI SRAM so every
 * Stage-60 console/syslog batch hits the zero-copy DMA fast path.
 */
#if defined(CONFIG_OS_UART)
static uint8_t g_console_tx_buf[CONSOLE_TX_BUF_BYTES] aligned_data(32);
#endif

static struct os_console_state g_console =
{
  .tx_lock = NXMUTEX_INITIALIZER,
  .rx_lock = NXMUTEX_INITIALIZER,
  .poll_lock = NXMUTEX_INITIALIZER,
  .rx_sem = SEM_INITIALIZER(0),
  .tc =
    {
      .c_iflag = ICRNL,
      .c_oflag = OPOST | ONLCR,
      .c_cflag = CS8 | CREAD | CLOCAL,
      .c_lflag = ECHO | ICANON,
      .c_speed = B115200
    }
};

static void console_lowputc_raw(const char *buf, size_t len)
{
#ifdef CONFIG_ARCH_LOWPUTC
  irqstate_t flags;
  size_t i;

  if (len == 0u)
    {
      return;
    }

  flags = up_irq_save();
  for (i = 0u; i < len; i++)
    {
      up_putc((unsigned char)buf[i]);
    }

  up_irq_restore(flags);
#else
  (void)buf;
  (void)len;
#endif
}

#if defined(CONFIG_OS_UART)
static bool console_irqs_disabled(void)
{
#  if defined(CONFIG_IRQCOUNT)
  FAR const struct tcb_s *rtcb = nxsched_self();
  if (rtcb != NULL && rtcb->irqcount > 0)
    {
      return true;
    }
#  endif

#  if defined(CONFIG_ARCH_ARMV7M) || defined(CONFIG_ARCH_ARMV8M_MAIN) || \
      defined(CONFIG_ARCH_ARMV8M_BASE)
  if (getbasepri() != 0u || (getprimask() & 1u) != 0u)
    {
      return true;
    }
#  elif defined(CONFIG_ARCH_ARMV6M)
  if ((getprimask() & 1u) != 0u)
    {
      return true;
    }
#  elif defined(CONFIG_ARCH_SIM)
  if (up_irq_flags() != 0)
    {
      return true;
    }
#  endif

  return false;
}

static bool console_can_use_typed_tx(void)
{
#  ifdef CONFIG_ENABLE_ALL_SIGNALS
  FAR const struct tcb_s *rtcb = nxsched_self();
  if (rtcb != NULL && rtcb->sigdeliver != NULL)
    {
      return false;
    }
#  endif

  return g_console.handed_off &&
         g_console.uart != NULL &&
         OSINIT_OS_READY() &&
         !OSINIT_IS_PANIC() &&
         !up_interrupt_context() &&
         !console_irqs_disabled() &&
         !sched_idletask() &&
         !os_typed_in_dispatcher() &&
         !os_typed_in_engine() &&
         !nxmutex_is_hold(&g_console.tx_lock);
}

static int console_send_typed_locked(const uint8_t *bytes, uint32_t len)
{
  uint32_t offset = 0u;

  while (offset < len)
    {
      uint32_t chunk = len - offset;
      os_result res;

      if (chunk > CONSOLE_TX_BUF_BYTES)
        {
          chunk = CONSOLE_TX_BUF_BYTES;
        }

      if (bytes != g_console_tx_buf)
        {
          memcpy(g_console_tx_buf, bytes + offset, chunk);
        }

      res = os_uart_send(g_console.uart, g_console_tx_buf, chunk,
                         OS_DEADLINE_MS(CONSOLE_TX_TIMEOUT_MS), NULL);
      if (res.code != OS_OK)
        {
          console_lowputc_raw((const char *)(bytes + offset), len - offset);
          return -EIO;
        }

      offset += chunk;
    }

  return 0;
}
#endif

static ssize_t console_write_formatted(const char *buffer, size_t buflen,
                                       tcflag_t oflag)
{
  size_t i;

  if (buflen == 0u)
    {
      return 0;
    }

#if defined(CONFIG_OS_UART)
  if (console_can_use_typed_tx())
    {
      uint32_t batch = 0u;
      int ret = nxmutex_lock(&g_console.tx_lock);
      if (ret < 0)
        {
          return (ssize_t)ret;
        }

      for (i = 0u; i < buflen; i++)
        {
          char ch = buffer[i];
          if ((oflag & OPOST) != 0u)
            {
              if (ch == '\r' && (oflag & OCRNL) != 0u)
                {
                  ch = '\n';
                }

              if (ch == '\n' && (oflag & (ONLCR | ONLRET)) != 0u)
                {
                  if (batch >= CONSOLE_TX_BUF_BYTES)
                    {
                      (void)console_send_typed_locked(g_console_tx_buf, batch);
                      batch = 0u;
                    }

                  g_console_tx_buf[batch++] = '\r';
                }
            }

          if (batch >= CONSOLE_TX_BUF_BYTES)
            {
              (void)console_send_typed_locked(g_console_tx_buf, batch);
              batch = 0u;
            }

          g_console_tx_buf[batch++] = (uint8_t)ch;
        }

      if (batch > 0u)
        {
          (void)console_send_typed_locked(g_console_tx_buf, batch);
        }

      nxmutex_unlock(&g_console.tx_lock);
      return (ssize_t)buflen;
    }
#endif

  for (i = 0u; i < buflen; i++)
    {
      char ch = buffer[i];
      if ((oflag & OPOST) != 0u)
        {
          if (ch == '\r' && (oflag & OCRNL) != 0u)
            {
              ch = '\n';
            }

          if (ch == '\n' && (oflag & (ONLCR | ONLRET)) != 0u)
            {
              console_lowputc_raw("\r", 1u);
            }
        }

      console_lowputc_raw(&ch, 1u);
    }

  return (ssize_t)buflen;
}

#if defined(CONFIG_OS_UART)
static void console_echo_raw(const char *buf, size_t len)
{
  if (len == 0u)
    {
      return;
    }

  if (console_can_use_typed_tx())
    {
      if (nxmutex_lock(&g_console.tx_lock) >= 0)
        {
          (void)console_send_typed_locked((const uint8_t *)buf, (uint32_t)len);
          nxmutex_unlock(&g_console.tx_lock);
          return;
        }
    }

  console_lowputc_raw(buf, len);
}

static void console_flush_rx_locked(void)
{
  os_uart_rx_lease *lease = NULL;

  if (g_console.rx_lease != NULL)
    {
      (void)os_uart_release_rx(g_console.rx_lease);
      g_console.rx_lease = NULL;
      memset(&g_console.rx_view, 0, sizeof(g_console.rx_view));
      g_console.rx_offset = 0u;
    }

  if (g_console.uart != NULL)
    {
      while (os_uart_try_receive(g_console.uart, &lease).code == OS_OK &&
             lease != NULL)
        {
          (void)os_uart_release_rx(lease);
          lease = NULL;
        }
    }

  g_console.escape = 0u;
}

static bool console_try_fill_lease_locked(void)
{
  while (g_console.rx_lease == NULL ||
         g_console.rx_offset >= g_console.rx_view.length)
    {
      os_uart_rx_lease *lease = NULL;
      os_uart_rx_view view;

      if (g_console.rx_lease != NULL)
        {
          (void)os_uart_release_rx(g_console.rx_lease);
          g_console.rx_lease = NULL;
          g_console.rx_offset = 0u;
        }

      if (!g_console.handed_off || g_console.uart == NULL)
        {
          return false;
        }

      if (os_uart_try_receive(g_console.uart, &lease).code != OS_OK ||
          lease == NULL)
        {
          return false;
        }

      memset(&view, 0, sizeof(view));
      if (os_uart_rx_get_view(lease, &view).code != OS_OK ||
          view.bytes == NULL || view.length == 0u)
        {
          (void)os_uart_release_rx(lease);
          continue;
        }

      g_console.rx_lease = lease;
      g_console.rx_view = view;
      g_console.rx_offset = 0u;
      return true;
    }

  return true;
}
#endif

/* VFS /dev/console character driver operations */

static int console_open(FAR struct file *filep)
{
  (void)filep;
  return 0;
}

static int console_close(FAR struct file *filep)
{
  /* Never close persistent g_console.uart when child tasks close fd 0/1/2 */
  (void)filep;
  return 0;
}

static ssize_t console_read(FAR struct file *filep, FAR char *buffer,
                            size_t buflen)
{
#if defined(CONFIG_OS_UART)
  char echo_buf[CONSOLE_ECHO_BUF_BYTES];
  size_t echo_len = 0u;
  size_t recvd = 0u;
  bool file_nonblock;
  int ret;

  if (buffer == NULL)
    {
      return -EINVAL;
    }

  if (buflen == 0u)
    {
      return 0;
    }

  file_nonblock = (filep->f_oflags & O_NONBLOCK) != 0;
  ret = nxmutex_lock(&g_console.rx_lock);
  if (ret < 0)
    {
      return (ssize_t)ret;
    }

  while (recvd < buflen)
    {
      tcflag_t iflag = g_console.tc.c_iflag;
      tcflag_t oflag = g_console.tc.c_oflag;
      tcflag_t lflag = g_console.tc.c_lflag;
      bool canonical = (lflag & ICANON) != 0u;
      char ch;

      if (!console_try_fill_lease_locked())
        {
          if (echo_len > 0u)
            {
              nxmutex_unlock(&g_console.rx_lock);
              console_echo_raw(echo_buf, echo_len);
              echo_len = 0u;
              ret = nxmutex_lock(&g_console.rx_lock);
              if (ret < 0)
                {
                  return recvd > 0u ? (ssize_t)recvd : (ssize_t)ret;
                }

              continue;
            }

          if ((!canonical && recvd > 0u) || file_nonblock)
            {
              nxmutex_unlock(&g_console.rx_lock);
              return recvd > 0u ? (ssize_t)recvd : (ssize_t)-EAGAIN;
            }

          nxmutex_unlock(&g_console.rx_lock);
          ret = nxsem_wait(&g_console.rx_sem);
          if (ret < 0)
            {
              return recvd > 0u ? (ssize_t)recvd : (ssize_t)ret;
            }

          ret = nxmutex_lock(&g_console.rx_lock);
          if (ret < 0)
            {
              return recvd > 0u ? (ssize_t)recvd : (ssize_t)ret;
            }

          continue;
        }

      ch = (char)g_console.rx_view.bytes[g_console.rx_offset++];
      if (g_console.rx_offset >= g_console.rx_view.length)
        {
          (void)os_uart_release_rx(g_console.rx_lease);
          g_console.rx_lease = NULL;
          g_console.rx_offset = 0u;
        }

      if ((iflag & (INLCR | IGNCR | ICRNL)) != 0u)
        {
          if (ch == '\n' && (iflag & INLCR) != 0u)
            {
              ch = '\r';
            }
          else if (ch == '\r' && (iflag & ICRNL) != 0u)
            {
              ch = '\n';
            }

          if (ch == '\r' && (iflag & IGNCR) != 0u)
            {
              continue;
            }
        }

      if (canonical && (ch == ASCII_BS || ch == ASCII_DEL))
        {
          if (recvd > 0u)
            {
              recvd--;
              buffer[recvd] = '\0';
              if ((lflag & ECHO) != 0u)
                {
                  nxmutex_unlock(&g_console.rx_lock);
                  if (echo_len > 0u)
                    {
                      console_echo_raw(echo_buf, echo_len);
                      echo_len = 0u;
                    }

                  console_echo_raw("\b \b", 3u);
                  ret = nxmutex_lock(&g_console.rx_lock);
                  if (ret < 0)
                    {
                      return recvd > 0u ? (ssize_t)recvd : (ssize_t)ret;
                    }
                }
            }

          continue;
        }

      buffer[recvd++] = ch;

      if ((lflag & ECHO) != 0u)
        {
          bool suppress_echo = false;

          if (ch == ASCII_ESC)
            {
              g_console.escape = 2u;
              suppress_echo = true;
            }
          else if (g_console.escape == 2u && ch != ASCII_LBRACKET)
            {
              g_console.escape = 0u;
            }
          else if (g_console.escape > 0u)
            {
              g_console.escape--;
              suppress_echo = true;
            }

          if (!suppress_echo && g_console.escape == 0u &&
              (!iscntrl((unsigned char)ch) || ch == '\n'))
            {
              if (echo_len + 2u > sizeof(echo_buf))
                {
                  nxmutex_unlock(&g_console.rx_lock);
                  console_echo_raw(echo_buf, echo_len);
                  echo_len = 0u;
                  ret = nxmutex_lock(&g_console.rx_lock);
                  if (ret < 0)
                    {
                      return (ssize_t)recvd;
                    }
                }

              if (ch == '\n' &&
                  ((oflag & OPOST) == 0u || (oflag & ONLCR) != 0u))
                {
                  echo_buf[echo_len++] = '\r';
                }

              echo_buf[echo_len++] = ch;
              if (canonical)
                {
                  nxmutex_unlock(&g_console.rx_lock);
                  console_echo_raw(echo_buf, echo_len);
                  echo_len = 0u;
                  if (ch == '\n')
                    {
                      return (ssize_t)recvd;
                    }

                  ret = nxmutex_lock(&g_console.rx_lock);
                  if (ret < 0)
                    {
                      return (ssize_t)recvd;
                    }

                  continue;
                }
            }
        }

      if (canonical && ch == '\n')
        {
          break;
        }
    }

  nxmutex_unlock(&g_console.rx_lock);
  if (echo_len > 0u)
    {
      console_echo_raw(echo_buf, echo_len);
    }

  return (ssize_t)recvd;
#else
  (void)filep;
  (void)buffer;
  (void)buflen;
  return -ENODEV;
#endif
}

static ssize_t console_write(FAR struct file *filep, FAR const char *buffer,
                             size_t buflen)
{
  (void)filep;
  if (buffer == NULL)
    {
      return -EINVAL;
    }

  return console_write_formatted(buffer, buflen, g_console.tc.c_oflag);
}

static int console_ioctl(FAR struct file *filep, int cmd, unsigned long arg)
{
  int ret = 0;

  (void)filep;
  switch (cmd)
    {
      case TCGETS:
        {
          FAR struct termios *out = (FAR struct termios *)(uintptr_t)arg;
          if (out == NULL)
            {
              return -EINVAL;
            }

          ret = nxmutex_lock(&g_console.rx_lock);
          if (ret < 0)
            {
              return ret;
            }

          *out = g_console.tc;
          nxmutex_unlock(&g_console.rx_lock);
          return 0;
        }

      case TCSETS:
      case TCSETSW:
      case TCSETSF:
        {
          FAR const struct termios *in =
              (FAR const struct termios *)(uintptr_t)arg;
          if (in == NULL)
            {
              return -EINVAL;
            }

#if defined(CONFIG_OS_UART)
          if ((cmd == TCSETSW || cmd == TCSETSF) && console_can_use_typed_tx())
            {
              (void)os_uart_drain(g_console.uart,
                                  OS_DEADLINE_MS(CONSOLE_TX_TIMEOUT_MS));
            }
#endif

          ret = nxmutex_lock(&g_console.rx_lock);
          if (ret < 0)
            {
              return ret;
            }

#if defined(CONFIG_OS_UART)
          if (cmd == TCSETSF)
            {
              console_flush_rx_locked();
            }
#endif
          g_console.tc = *in;
          nxmutex_unlock(&g_console.rx_lock);
          return 0;
        }

      case TCFLSH:
        {
          if (arg != TCIFLUSH && arg != TCOFLUSH && arg != TCIOFLUSH)
            {
              return -EINVAL;
            }

#if defined(CONFIG_OS_UART)
          if (arg == TCIFLUSH || arg == TCIOFLUSH)
            {
              ret = nxmutex_lock(&g_console.rx_lock);
              if (ret < 0)
                {
                  return ret;
                }

              console_flush_rx_locked();
              nxmutex_unlock(&g_console.rx_lock);
            }
#endif
          return 0;
        }

      case FIONREAD:
      case TIOCINQ:
        {
          FAR int *count = (FAR int *)(uintptr_t)arg;
          int avail = 0;

          if (count == NULL)
            {
              return -EINVAL;
            }

          ret = nxmutex_lock(&g_console.rx_lock);
          if (ret < 0)
            {
              return ret;
            }

#if defined(CONFIG_OS_UART)
          if (console_try_fill_lease_locked() && g_console.rx_lease != NULL)
            {
              avail = (int)(g_console.rx_view.length - g_console.rx_offset);
            }
#endif
          nxmutex_unlock(&g_console.rx_lock);
          *count = avail;
          return 0;
        }

      default:
        return -ENOTTY;
    }
}

static int console_poll(FAR struct file *filep, FAR struct pollfd *fds,
                        bool setup)
{
  pollevent_t eventset = 0;
  int slot_idx = -1;
  int ret;
  int i;

  (void)filep;
  if (fds == NULL)
    {
      return -ENOSYS;
    }

  ret = nxmutex_lock(&g_console.poll_lock);
  if (ret < 0)
    {
      return ret;
    }

  if (setup)
    {
      for (i = 0; i < CONSOLE_MAX_POLLWAITERS; i++)
        {
          if (g_console.fds[i] == NULL)
            {
              g_console.fds[i] = fds;
              fds->priv = &g_console.fds[i];
              slot_idx = i;
              break;
            }
        }

      if (slot_idx < 0)
        {
          fds->priv = NULL;
          nxmutex_unlock(&g_console.poll_lock);
          return -EBUSY;
        }
    }
  else if (fds->priv != NULL)
    {
      FAR struct pollfd **slot = (FAR struct pollfd **)fds->priv;
      *slot = NULL;
      fds->priv = NULL;
      nxmutex_unlock(&g_console.poll_lock);
      return 0;
    }
  else
    {
      nxmutex_unlock(&g_console.poll_lock);
      return 0;
    }

  nxmutex_unlock(&g_console.poll_lock);

  eventset |= POLLOUT;
#if defined(CONFIG_OS_UART)
  if (nxmutex_lock(&g_console.rx_lock) >= 0)
    {
      if (console_try_fill_lease_locked())
        {
          eventset |= POLLIN;
        }

      nxmutex_unlock(&g_console.rx_lock);
    }
#endif

  if (nxmutex_lock(&g_console.poll_lock) >= 0)
    {
      poll_notify(&g_console.fds[slot_idx], 1, eventset);
      nxmutex_unlock(&g_console.poll_lock);
    }

  return 0;
}

static const struct file_operations g_console_fops =
{
  .open = console_open,
  .close = console_close,
  .read = console_read,
  .write = console_write,
  .ioctl = console_ioctl,
  .poll = console_poll
};

void os_console_early_initialize(void)
{
  if (!g_console.early_registered)
    {
      (void)register_driver("/dev/console", &g_console_fops, 0666, &g_console);
      g_console.early_registered = true;
    }
}

#if defined(CONFIG_OS_UART) && defined(CONFIG_OS_CONSOLE)

#  if defined(CONFIG_SYSLOG_REGISTER)
static void console_lowputc_crlf(const char *buf, size_t len)
{
#    ifdef CONFIG_ARCH_LOWPUTC
  irqstate_t flags;
  size_t i;
  char prev = '\0';

  if (len == 0u)
    {
      return;
    }

  flags = up_irq_save();
  for (i = 0u; i < len; i++)
    {
      char ch = buf[i];
      if (ch == '\n' && prev != '\r')
        {
          up_putc('\r');
        }

      up_putc((unsigned char)ch);
      prev = ch;
    }

  up_irq_restore(flags);
#    else
  (void)buf;
  (void)len;
#    endif
}

static ssize_t console_syslog_write_force(FAR syslog_channel_t *channel,
                                          FAR const char *buf, size_t buflen)
{
  (void)channel;
  console_lowputc_crlf(buf, buflen);
  return (ssize_t)buflen;
}

static int console_syslog_putc_force(FAR syslog_channel_t *channel, int ch)
{
  char c = (char)ch;
  (void)console_syslog_write_force(channel, &c, 1u);
  return ch;
}

static ssize_t console_syslog_write(FAR syslog_channel_t *channel,
                                    FAR const char *buf, size_t buflen)
{
  if (buflen == 0u)
    {
      return 0;
    }

  if (!console_can_use_typed_tx())
    {
      return console_syslog_write_force(channel, buf, buflen);
    }

  if (nxmutex_lock(&g_console.tx_lock) < 0)
    {
      return console_syslog_write_force(channel, buf, buflen);
    }

  {
    uint32_t batch = 0u;
    char prev = '\0';
    size_t i;

    for (i = 0u; i < buflen; i++)
      {
        char ch = buf[i];
        if (ch == '\n' && prev != '\r')
          {
            if (batch >= CONSOLE_TX_BUF_BYTES)
              {
                (void)console_send_typed_locked(g_console_tx_buf, batch);
                batch = 0u;
              }

            g_console_tx_buf[batch++] = '\r';
          }

        if (batch >= CONSOLE_TX_BUF_BYTES)
          {
            (void)console_send_typed_locked(g_console_tx_buf, batch);
            batch = 0u;
          }

        g_console_tx_buf[batch++] = (uint8_t)ch;
        prev = ch;
      }

    if (batch > 0u)
      {
        (void)console_send_typed_locked(g_console_tx_buf, batch);
      }
  }

  nxmutex_unlock(&g_console.tx_lock);
  return (ssize_t)buflen;
}

static int console_syslog_putc(FAR syslog_channel_t *channel, int ch)
{
  char c = (char)ch;
  (void)console_syslog_write(channel, &c, 1u);
  return ch;
}

static const struct syslog_channel_ops_s g_console_syslog_ops =
{
  .sc_putc = console_syslog_putc,
  .sc_force = console_syslog_putc_force,
  .sc_flush = NULL,
  .sc_write = console_syslog_write,
  .sc_write_force = console_syslog_write_force,
  .sc_close = NULL
};

static syslog_channel_t g_console_syslog_channel =
{
  .sc_ops = &g_console_syslog_ops
#    ifdef CONFIG_SYSLOG_IOCTL
  , .sc_name = "typed-console"
#    endif
#    if defined(CONFIG_SYSLOG_IOCTL) || defined(CONFIG_SYSLOG_CRLF)
  , .sc_state = SYSLOG_CHANNEL_DISABLE_CRLF
#    endif
};
#  endif /* CONFIG_SYSLOG_REGISTER */

static void console_wake_rx_waiters(void)
{
  int sval = 0;

  if (nxsem_get_value(&g_console.rx_sem, &sval) == 0 && sval <= 0)
    {
      (void)nxsem_post(&g_console.rx_sem);
    }

  if (nxmutex_lock(&g_console.poll_lock) >= 0)
    {
      poll_notify(g_console.fds, CONSOLE_MAX_POLLWAITERS, POLLIN);
      nxmutex_unlock(&g_console.poll_lock);
    }
}

static void console_uart_event_cb(void *context, const os_uart_event *event)
{
  (void)context;
  if (event == NULL)
    {
      return;
    }

  if (event->kind == OS_UART_EVENT_RX_AVAILABLE ||
      event->kind == OS_UART_EVENT_RX_IDLE ||
      event->kind == OS_UART_EVENT_RX_ERROR)
    {
      console_wake_rx_waiters();
    }
}

#endif /* CONFIG_OS_UART && CONFIG_OS_CONSOLE */

static os_result os_console_sys_init(const os_platform_boot_desc *boot)
{
#if defined(CONFIG_OS_UART) && defined(CONFIG_OS_CONSOLE)
  const os_device_boot_desc *dev;
  os_uart_open_options opts;
  os_uart_state st;
  os_result res;
  uint32_t ev_mask;

  if (boot == NULL || boot->console_device_id == 0u)
    {
      return OS_RESULT_OK;
    }

  if (g_console.handed_off && g_console.uart != NULL)
    {
      return OS_RESULT_OK;
    }

  dev = os_platform_find_device(boot->console_device_id);
  if (dev == NULL || dev->path == NULL || dev->family_id != OS_FAMILY_UART)
    {
      return os_plat_res(OS_CONFIG_CONFLICT);
    }

  memset(&opts, 0, sizeof(opts));
  opts.flags = OS_OPEN_CONFIG_OWNER;
  opts.rx_profile.mode = OS_UART_RX_RAW_CHUNK;

  res = os_uart_open(dev->path, &opts, &g_console.uart);
  if (res.code != OS_OK)
    {
      return res;
    }

  ev_mask = OS_UART_EVENT_BIT(OS_UART_EVENT_RX_AVAILABLE) |
            OS_UART_EVENT_BIT(OS_UART_EVENT_RX_IDLE) |
            OS_UART_EVENT_BIT(OS_UART_EVENT_RX_ERROR);
  res = os_uart_subscribe(g_console.uart, ev_mask, console_uart_event_cb,
                          &g_console, &g_console.rx_sub);
  if (res.code != OS_OK)
    {
      (void)os_uart_close(g_console.uart, OS_DEADLINE_MS(200));
      (void)os_uart_release(g_console.uart);
      g_console.uart = NULL;
      return res;
    }

  memset(&st, 0, sizeof(st));
  if (os_uart_get_state(g_console.uart, &st).code == OS_OK &&
      st.actual_baudrate != 0u)
    {
      g_console.tc.c_speed = (speed_t)st.actual_baudrate;
    }

  g_console.handed_off = true;

#  if defined(CONFIG_SYSLOG_REGISTER)
  (void)syslog_channel_register(&g_console_syslog_channel);
#  endif

  console_wake_rx_waiters();
  return OS_RESULT_OK;
#else
  (void)boot;
  return OS_RESULT_OK;
#endif
}
OS_SYS_INIT(os_console_service, os_console_sys_init,
            OS_INIT_LEVEL_SERVICE, 10);
