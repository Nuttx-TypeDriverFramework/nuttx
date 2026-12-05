#include <nuttx/config.h>

#include <drivers/typed/core/internal.h>

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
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
#include <nuttx/signal.h>
#include <nuttx/spinlock.h>
#include <nuttx/syslog/syslog.h>
#include <nuttx/typed/console.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#ifdef CONFIG_OS_UART
#  include <nuttx/typed/backend/uart.h>
#  include <nuttx/typed/uart.h>
#endif

#ifndef CONFIG_OS_CONSOLE_MAX_POLLWAITERS
#  define CONFIG_OS_CONSOLE_MAX_POLLWAITERS 4
#endif

#define CONSOLE_MAX_POLLWAITERS CONFIG_OS_CONSOLE_MAX_POLLWAITERS
#define CONSOLE_TX_BUF_BYTES    256u
#define CONSOLE_RX_BUF_BYTES    64u
#define CONSOLE_ECHO_BUF_BYTES  64u
#define CONSOLE_TX_TIMEOUT_MS   1000u

#if defined(CONFIG_OS_DCACHE_LINE_BYTES)
#  define CONSOLE_DMA_ALIGN CONFIG_OS_DCACHE_LINE_BYTES
#elif defined(CONFIG_DCACHE_LINESIZE)
#  define CONSOLE_DMA_ALIGN CONFIG_DCACHE_LINESIZE
#elif defined(CONFIG_ARMV7M_DCACHE_LINESIZE)
#  define CONSOLE_DMA_ALIGN CONFIG_ARMV7M_DCACHE_LINESIZE
#else
#  define CONSOLE_DMA_ALIGN 32
#endif

struct os_console_state
{
  mutex_t            tx_lock;
  mutex_t            rx_lock;
  spinlock_t         poll_lock;
  sem_t              rx_sem;
  struct termios     tc;
  uint8_t            escape;
  bool               early_registered;
  volatile bool      handed_off;
  FAR struct pollfd *fds[CONSOLE_MAX_POLLWAITERS];
#ifdef CONFIG_OS_UART
  os_uart            uart;
  os_uart_listener   rx_listener;
  uint8_t            rx_buf[CONSOLE_RX_BUF_BYTES];
  uint8_t            src_span_bits[(CONSOLE_TX_BUF_BYTES + 7u) / 8u];
  uint32_t           rx_len;
  uint32_t           rx_offset;
  bool               rx_disabled;
  bool               rx_poll_mode;
  bool               rx_poll_delim;
#endif
};

#if defined(CONFIG_OS_UART)
static uint8_t g_console_tx_buf[CONSOLE_TX_BUF_BYTES]
    aligned_data(CONSOLE_DMA_ALIGN);
#endif

static struct os_console_state g_console =
{
  .tx_lock   = NXMUTEX_INITIALIZER,
  .rx_lock   = NXMUTEX_INITIALIZER,
  .poll_lock = SP_UNLOCKED,
  .rx_sem    = SEM_INITIALIZER(0),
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

#  if defined(CONFIG_ARCH_ARMV7M) || defined(CONFIG_ARCH_ARMV8M_MAIN)
  if (getbasepri() != 0u || (getprimask() & 1u) != 0u)
    {
      return true;
    }
#  elif defined(CONFIG_ARCH_ARMV6M) || defined(CONFIG_ARCH_ARMV8M_BASE)
  if ((getprimask() & 1u) != 0u)
    {
      return true;
    }
#  elif defined(__NuttX__)
  /* Portable fallback for non-ARM-M NuttX architectures (ARM64, RISC-V,
   * ARMv7-A/R, Xtensa, x86, SIM): up_irq_save() returns the prior IRQ mask
   * and disables interrupts; a second up_irq_save() returns the disabled mask.
   * When IRQs were already masked (spinlock / critical section), prev == disabled.
   */
  {
    irqstate_t prev = up_irq_save();
    irqstate_t disabled = up_irq_save();
    up_irq_restore(prev);
    if (prev == disabled)
      {
        return true;
      }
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
         g_console.uart.v != 0u &&
         OSINIT_OS_READY() &&
         !OSINIT_IS_PANIC() &&
         !up_interrupt_context() &&
         !console_irqs_disabled() &&
         sched_lockcount() == 0 &&
         !sched_idletask() &&
         !nxmutex_is_hold(&g_console.tx_lock);
}

static int map_os_tx_error(uint32_t code)
{
  switch (code)
    {
      case OS_TIMEOUT:
        return -ETIMEDOUT;
      case OS_CANCELLED:
        return -ECANCELED;
      case OS_BUSY:
        return -EBUSY;
      case OS_INVALID_ARGUMENT:
        return -EINVAL;
      default:
        return -EIO;
    }
}

static int console_send_typed_locked(const uint8_t *bytes,
                                     uint32_t len,
                                     uint32_t *out_sent)
{
  uint32_t offset = 0u;

  if (out_sent != NULL)
    {
      *out_sent = 0u;
    }

  while (offset < len)
    {
      uint32_t chunk = len - offset;
      uint32_t chunk_sent = 0u;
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
                         OS_DEADLINE_MS(CONSOLE_TX_TIMEOUT_MS), &chunk_sent);
      offset += chunk_sent;
      if (out_sent != NULL)
        {
          *out_sent = offset;
        }

      if (res.code != OS_OK)
        {
          return map_os_tx_error(res.code);
        }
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
      size_t confirmed_src = 0u;
      int ret = nxmutex_lock(&g_console.tx_lock);
      if (ret < 0)
        {
          return (ssize_t)ret;
        }

      for (i = 0u; i < buflen; i++)
        {
          char ch = buffer[i];
          bool insert_cr = false;

          if ((oflag & OPOST) != 0u)
            {
              if (ch == '\r' && (oflag & OCRNL) != 0u)
                {
                  ch = '\n';
                }

              if (ch == '\n' && (oflag & (ONLCR | ONLRET)) != 0u)
                {
                  insert_cr = true;
                }
            }

          if (batch + (insert_cr ? 2u : 1u) > CONSOLE_TX_BUF_BYTES)
            {
              uint32_t wire_sent = 0u;
              uint32_t k;
              int rc = console_send_typed_locked(g_console_tx_buf, batch,
                                                 &wire_sent);
              for (k = 0u; k < wire_sent && k < batch; k++)
                {
                  confirmed_src +=
                      (size_t)((g_console.src_span_bits[k >> 3u] >>
                                (k & 7u)) & 1u);
                }
              batch = 0u;
              if (rc < 0)
                {
                  nxmutex_unlock(&g_console.tx_lock);
                  return confirmed_src > 0u ? (ssize_t)confirmed_src :
                                              (ssize_t)rc;
                }
            }

          if (insert_cr)
            {
              g_console_tx_buf[batch] = '\r';
              g_console.src_span_bits[batch >> 3u] &=
                  (uint8_t)~(1u << (batch & 7u));
              batch++;
            }

          g_console_tx_buf[batch] = (uint8_t)ch;
          g_console.src_span_bits[batch >> 3u] |=
              (uint8_t)(1u << (batch & 7u));
          batch++;
        }

      if (batch > 0u)
        {
          uint32_t wire_sent = 0u;
          uint32_t k;
          int rc = console_send_typed_locked(g_console_tx_buf, batch,
                                             &wire_sent);
          for (k = 0u; k < wire_sent && k < batch; k++)
            {
              confirmed_src +=
                  (size_t)((g_console.src_span_bits[k >> 3u] >>
                            (k & 7u)) & 1u);
            }
          if (rc < 0)
            {
              nxmutex_unlock(&g_console.tx_lock);
              return confirmed_src > 0u ? (ssize_t)confirmed_src : (ssize_t)rc;
            }
        }

      nxmutex_unlock(&g_console.tx_lock);
      return (ssize_t)confirmed_src;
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
          (void)console_send_typed_locked((const uint8_t *)buf,
                                          (uint32_t)len, NULL);
          nxmutex_unlock(&g_console.tx_lock);
          return;
        }
    }

  console_lowputc_raw(buf, len);
}

static void console_flush_rx_locked(void)
{
  os_uart_rx_info info;

  g_console.rx_len = 0u;
  g_console.rx_offset = 0u;
  g_console.escape = 0u;

  if (g_console.handed_off && g_console.uart.v != 0u &&
      !g_console.rx_disabled && !g_console.rx_poll_delim)
    {
      while (os_uart_read(g_console.uart, g_console.rx_buf,
                          sizeof(g_console.rx_buf),
                          OS_DEADLINE_IMMEDIATE, &info).code == OS_OK &&
             info.bytes_read > 0u)
        {
        }
    }
}

static bool console_try_fill_rx_locked(void)
{
  os_uart_rx_info info;
  os_result res;

  if (g_console.rx_offset < g_console.rx_len)
    {
      return true;
    }

  g_console.rx_len = 0u;
  g_console.rx_offset = 0u;

  if (!g_console.handed_off || g_console.uart.v == 0u ||
      g_console.rx_disabled || g_console.rx_poll_delim)
    {
      return false;
    }

  memset(&info, 0, sizeof(info));
  res = os_uart_read(g_console.uart, g_console.rx_buf,
                     sizeof(g_console.rx_buf),
                     OS_DEADLINE_IMMEDIATE, &info);
  if (res.code != OS_OK || info.bytes_read == 0u)
    {
      return false;
    }

  g_console.rx_len = info.bytes_read;
  g_console.rx_offset = 0u;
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

      if (!console_try_fill_rx_locked())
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

          if (g_console.handed_off && g_console.rx_disabled)
            {
              nxmutex_unlock(&g_console.rx_lock);
              return recvd > 0u ? (ssize_t)recvd : (ssize_t)-ENOTSUP;
            }

          if ((!canonical && recvd > 0u) || file_nonblock)
            {
              nxmutex_unlock(&g_console.rx_lock);
              return recvd > 0u ? (ssize_t)recvd : (ssize_t)-EAGAIN;
            }

          if (g_console.handed_off && g_console.uart.v != 0u &&
              g_console.rx_poll_mode)
            {
              if (g_console.rx_poll_delim)
                {
                  uint8_t poll_buf[CONSOLE_RX_BUF_BYTES];
                  os_uart_rx_info info;
                  os_result pres;

                  nxmutex_unlock(&g_console.rx_lock);
                  memset(&info, 0, sizeof(info));
                  pres = os_uart_read(g_console.uart, poll_buf,
                                      sizeof(poll_buf), OS_DEADLINE_INFINITE,
                                      &info);
                  if (pres.code != OS_OK)
                    {
                      if (pres.code == OS_BUSY)
                        {
                          ret = nxsig_usleep(1000);
                          if (ret < 0)
                            {
                              return recvd > 0u ? (ssize_t)recvd :
                                                  (ssize_t)ret;
                            }
                        }
                      else
                        {
                          return recvd > 0u ? (ssize_t)recvd :
                                              (ssize_t)map_os_tx_error(
                                                  pres.code);
                        }
                    }

                  ret = nxmutex_lock(&g_console.rx_lock);
                  if (ret < 0)
                    {
                      return recvd > 0u ? (ssize_t)recvd : (ssize_t)ret;
                    }

                  if (pres.code == OS_OK && info.bytes_read > 0u)
                    {
                      uint32_t ncopy = info.bytes_read;
                      if (ncopy > sizeof(g_console.rx_buf))
                        {
                          ncopy = sizeof(g_console.rx_buf);
                        }
                      memcpy(g_console.rx_buf, poll_buf, ncopy);
                      g_console.rx_len = ncopy;
                      g_console.rx_offset = 0u;
                    }
                  continue;
                }

              nxmutex_unlock(&g_console.rx_lock);
              ret = nxsig_usleep(1000);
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

      ch = (char)g_console.rx_buf[g_console.rx_offset++];
      if (g_console.rx_offset >= g_console.rx_len)
        {
          g_console.rx_len = 0u;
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
          if (console_try_fill_rx_locked())
            {
              avail = (int)(g_console.rx_len - g_console.rx_offset);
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
  irqstate_t flags;
  int i;

  (void)filep;
  if (fds == NULL)
    {
      return -ENOSYS;
    }

  flags = spin_lock_irqsave(&g_console.poll_lock);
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
          spin_unlock_irqrestore(&g_console.poll_lock, flags);
          return -EBUSY;
        }
    }
  else if (fds->priv != NULL)
    {
      FAR struct pollfd **slot = (FAR struct pollfd **)fds->priv;
      *slot = NULL;
      fds->priv = NULL;
      spin_unlock_irqrestore(&g_console.poll_lock, flags);
      return 0;
    }
  else
    {
      spin_unlock_irqrestore(&g_console.poll_lock, flags);
      return 0;
    }

  spin_unlock_irqrestore(&g_console.poll_lock, flags);

  eventset |= POLLOUT;
#if defined(CONFIG_OS_UART)
  if (nxmutex_lock(&g_console.rx_lock) >= 0)
    {
      if (console_try_fill_rx_locked())
        {
          eventset |= POLLIN;
        }

      nxmutex_unlock(&g_console.rx_lock);
    }
#endif

  flags = spin_lock_irqsave(&g_console.poll_lock);
  poll_notify(&g_console.fds[slot_idx], 1, eventset);
  spin_unlock_irqrestore(&g_console.poll_lock, flags);

  return 0;
}

static const struct file_operations g_console_fops =
{
  .open  = console_open,
  .close = console_close,
  .read  = console_read,
  .write = console_write,
  .ioctl = console_ioctl,
  .poll  = console_poll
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
  uint32_t batch = 0u;
  char prev = '\0';
  size_t i;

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

  for (i = 0u; i < buflen; i++)
    {
      char ch = buf[i];
      if (ch == '\n' && prev != '\r')
        {
          if (batch >= CONSOLE_TX_BUF_BYTES)
            {
              if (console_send_typed_locked(g_console_tx_buf, batch, NULL) < 0)
                {
                  console_lowputc_raw((const char *)g_console_tx_buf, batch);
                }
              batch = 0u;
            }

          g_console_tx_buf[batch++] = '\r';
        }

      if (batch >= CONSOLE_TX_BUF_BYTES)
        {
          if (console_send_typed_locked(g_console_tx_buf, batch, NULL) < 0)
            {
              console_lowputc_raw((const char *)g_console_tx_buf, batch);
            }
          batch = 0u;
        }

      g_console_tx_buf[batch++] = (uint8_t)ch;
      prev = ch;
    }

  if (batch > 0u)
    {
      if (console_send_typed_locked(g_console_tx_buf, batch, NULL) < 0)
        {
          console_lowputc_raw((const char *)g_console_tx_buf, batch);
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
  .sc_putc        = console_syslog_putc,
  .sc_force       = console_syslog_putc_force,
  .sc_flush       = NULL,
  .sc_write       = console_syslog_write,
  .sc_write_force = console_syslog_write_force,
  .sc_close       = NULL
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

/* §6.5 U9: Non-blocking ISR-safe wakeup callback using OS_CONTAINER_OF */
static void console_wake_rx_waiters(struct os_console_state *con)
{
  irqstate_t flags;
  int sval = 0;

  if (nxsem_get_value(&con->rx_sem, &sval) == 0 && sval <= 0)
    {
      (void)nxsem_post(&con->rx_sem);
    }

  flags = spin_lock_irqsave(&con->poll_lock);
  poll_notify(con->fds, CONSOLE_MAX_POLLWAITERS, POLLIN);
  spin_unlock_irqrestore(&con->poll_lock, flags);
}

static void console_on_uart_event(os_uart_listener *self, uint32_t events)
{
  struct os_console_state *con =
      OS_CONTAINER_OF(self, struct os_console_state, rx_listener);

  if ((events & (OS_UART_EV_RX_READY | OS_UART_EV_ERROR)) != 0u)
    {
      console_wake_rx_waiters(con);
    }
}

#endif /* CONFIG_OS_UART && CONFIG_OS_CONSOLE */

os_result os_console_late_initialize(void)
{
#if defined(CONFIG_OS_UART) && defined(CONFIG_OS_CONSOLE)
  const os_uart_family_config_t *fcfg;
  const os_device_desc *dev;
  char path[64];
  os_uart_state st;
  os_result res;
  int n;

  if (g_console.handed_off && g_console.uart.v != 0u)
    {
      os_platform_release_console_boot_clock();
      return OS_RESULT_OK;
    }

  dev = os_platform_chosen_console();
  if (dev == NULL || dev->name == NULL)
    {
      os_platform_release_console_boot_clock();
      return OS_RESULT_OK;
    }

  if (dev->family != OS_FAMILY_UART)
    {
      os_platform_release_console_boot_clock();
      return os_typed_res(OS_CONFIG_CONFLICT, OS_DOMAIN_PLATFORM, 0u, 0u);
    }

  fcfg = (const os_uart_family_config_t *)(uintptr_t)dev->family_config;
  g_console.rx_disabled =
      (fcfg != NULL && fcfg->rx_mode == OS_UART_RX_DISABLED);
  g_console.rx_poll_mode =
      (fcfg != NULL && fcfg->rx_mode != OS_UART_RX_DISABLED &&
       fcfg->dma.rx_mode == OS_TRANSPORT_POLL);
  g_console.rx_poll_delim =
      (g_console.rx_poll_mode && fcfg->rx_mode == OS_UART_RX_DELIMITED);

  n = snprintf(path, sizeof(path), "/dev/typed/%s", dev->name);
  if (n <= 0 || (size_t)n >= sizeof(path))
    {
      os_platform_release_console_boot_clock();
      return os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_PLATFORM, 0u, 0u);
    }

  res = os_uart_open_path(path, &g_console.uart);
  if (res.code != OS_OK)
    {
      os_platform_release_console_boot_clock();
      return res;
    }

  /* Console UART session now holds its own clock reference (1 -> 2 -> 1);
   * release the boot-handoff reference cleanly.
   */
  os_platform_release_console_boot_clock();

  g_console.rx_listener.on_event = console_on_uart_event;
  res = os_uart_set_listener(g_console.uart, &g_console.rx_listener,
                             OS_UART_EV_RX_READY | OS_UART_EV_ERROR);
  if (res.code != OS_OK)
    {
      (void)os_uart_close(g_console.uart, OS_DEADLINE_MS(200));
      g_console.uart.v = 0u;
      return res;
    }

  memset(&st, 0, sizeof(st));
  if (os_uart_get_state(g_console.uart, &st).code == OS_OK &&
      st.actual_line.baudrate != 0u)
    {
      g_console.tc.c_speed = (speed_t)st.actual_line.baudrate;
    }

  g_console.handed_off = true;

#  if defined(CONFIG_SYSLOG_REGISTER)
  (void)syslog_channel_register(&g_console_syslog_channel);
#  endif

  console_wake_rx_waiters(&g_console);
  return OS_RESULT_OK;
#else
  os_platform_release_console_boot_clock();
  return OS_RESULT_OK;
#endif
}
