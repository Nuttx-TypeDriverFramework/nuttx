#include <nuttx/config.h>

#include <drivers/typed/core/internal.h>

#include <ctype.h>
#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef OS_CONSOLE_HOST_TEST
#  include <drivers/typed/tests/console_host_shims.h>
#else
#  include <fcntl.h>
#  include <poll.h>
#  include <termios.h>
#  include <nuttx/arch.h>
#  include <nuttx/ascii.h>
#  include <nuttx/compiler.h>
#  include <nuttx/fs/fs.h>
#  include <nuttx/fs/ioctl.h>
#  include <nuttx/init.h>
#  include <nuttx/irq.h>
#  include <nuttx/mutex.h>
#  include <nuttx/sched.h>
#  include <nuttx/semaphore.h>
#  include <nuttx/serial/tioctl.h>
#  include <nuttx/signal.h>
#  include <nuttx/spinlock.h>
#  include <nuttx/syslog/syslog.h>
#endif
#include <nuttx/typed/backend/console_transport.h>
#include <nuttx/typed/console.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>

#ifndef CONFIG_OS_CONSOLE_MAX_POLLWAITERS
#  define CONFIG_OS_CONSOLE_MAX_POLLWAITERS 4
#endif

#define CONSOLE_MAX_POLLWAITERS CONFIG_OS_CONSOLE_MAX_POLLWAITERS
#define CONSOLE_TX_BUF_BYTES    256u
#define CONSOLE_RX_BUF_BYTES    64u
#define CONSOLE_ECHO_BUF_BYTES  64u
#define CONSOLE_TX_TIMEOUT_MS   1000u

struct os_console_state
{
  mutex_t            tx_lock;
  mutex_t            rx_lock;
  spinlock_t         poll_lock;
  sem_t              rx_sem;
  struct termios     tc;
  uint8_t            escape;
  bool               early_registered;
  bool               handed_off;
  FAR struct pollfd              *fds[CONSOLE_MAX_POLLWAITERS];
#ifdef CONFIG_OS_CONSOLE
  const os_console_transport_ops *ops;
  uint32_t                        handle;
  os_console_rx_listener          rx_listener;
  uint8_t                         tx_buf[CONSOLE_TX_BUF_BYTES];
  uint8_t                         rx_buf[CONSOLE_RX_BUF_BYTES];
  uint8_t                         src_span_bits[(CONSOLE_TX_BUF_BYTES + 7u) / 8u];
  uint32_t                        rx_len;
  uint32_t                        rx_offset;
  bool                            rx_disabled;
  bool                            rx_has_listener;
  bool                            rx_blocking_read;
#endif
};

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

#ifdef CONFIG_OS_CONSOLE
static bool console_can_use_typed_tx(void)
{
#  ifdef CONFIG_ENABLE_ALL_SIGNALS
  FAR const struct tcb_s *rtcb = nxsched_self();
  if (rtcb != NULL && rtcb->sigdeliver != NULL)
    {
      return false;
    }
#  endif

  return __atomic_load_n(&g_console.handed_off, __ATOMIC_ACQUIRE) &&
         g_console.ops != NULL &&
         g_console.ops->write != NULL &&
         g_console.handle != 0u &&
         OSINIT_OS_READY() &&
         !OSINIT_IS_PANIC() &&
         !up_interrupt_context() &&
         !os_typed_irqs_disabled() &&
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

  if (g_console.ops == NULL || g_console.ops->write == NULL ||
      g_console.handle == 0u)
    {
      return -ENODEV;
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

      res = g_console.ops->write(
          g_console.handle, bytes + offset, chunk,
          os_typed_deadline_after_ms(CONSOLE_TX_TIMEOUT_MS),
          &chunk_sent);
      offset += chunk_sent;
      if (out_sent != NULL)
        {
          *out_sent = offset;
        }

      if (res.code != OS_OK)
        {
          return map_os_tx_error(res.code);
        }

      if (chunk_sent == 0u)
        {
          return -EIO;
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

#ifdef CONFIG_OS_CONSOLE
  if (console_can_use_typed_tx())
    {
      uint32_t batch = 0u;
      size_t confirmed_src = 0u;
      int ret = nxmutex_lock(&g_console.tx_lock);
      if (ret < 0)
        {
          return (ssize_t)ret;
        }

      if ((oflag & OPOST) == 0u)
        {
          size_t off = 0u;

          while (off < buflen)
            {
              uint32_t step = (buflen - off) > CONSOLE_TX_BUF_BYTES
                                ? CONSOLE_TX_BUF_BYTES
                                : (uint32_t)(buflen - off);
              uint32_t sent = 0u;
              int rc = console_send_typed_locked(
                  (const uint8_t *)(buffer + off), step, &sent);

              confirmed_src += (size_t)sent;
              off += (size_t)sent;
              if (rc < 0)
                {
                  nxmutex_unlock(&g_console.tx_lock);
                  return confirmed_src > 0u ? (ssize_t)confirmed_src :
                                              (ssize_t)rc;
                }
            }

          nxmutex_unlock(&g_console.tx_lock);
          return (ssize_t)confirmed_src;
        }

      for (i = 0u; i < buflen; i++)
        {
          char ch = buffer[i];
          bool insert_cr = false;

          if (ch == '\r' && (oflag & OCRNL) != 0u)
            {
              ch = '\n';
            }

          if (ch == '\n' && (oflag & (ONLCR | ONLRET)) != 0u)
            {
              insert_cr = true;
            }

          if (batch + (insert_cr ? 2u : 1u) > CONSOLE_TX_BUF_BYTES)
            {
              uint32_t wire_sent = 0u;
              uint32_t k;
              int rc = console_send_typed_locked(g_console.tx_buf, batch,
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
              g_console.tx_buf[batch] = '\r';
              g_console.src_span_bits[batch >> 3u] &=
                  (uint8_t)~(1u << (batch & 7u));
              batch++;
            }

          g_console.tx_buf[batch] = (uint8_t)ch;
          g_console.src_span_bits[batch >> 3u] |=
              (uint8_t)(1u << (batch & 7u));
          batch++;
        }

      if (batch > 0u)
        {
          uint32_t wire_sent = 0u;
          uint32_t k;
          int rc = console_send_typed_locked(g_console.tx_buf, batch,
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

#ifdef CONFIG_OS_CONSOLE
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
  uint32_t bytes_read = 0u;

  g_console.rx_len = 0u;
  g_console.rx_offset = 0u;
  g_console.escape = 0u;

  if (__atomic_load_n(&g_console.handed_off, __ATOMIC_ACQUIRE) &&
      g_console.ops != NULL &&
      g_console.ops->read != NULL && g_console.handle != 0u &&
      !g_console.rx_disabled && !g_console.rx_blocking_read)
    {
      while (g_console.ops->read(g_console.handle, g_console.rx_buf,
                                 sizeof(g_console.rx_buf),
                                 OS_DEADLINE_IMMEDIATE,
                                 &bytes_read).code == OS_OK &&
             bytes_read > 0u)
        {
        }
    }
}

static bool console_try_fill_rx_locked(void)
{
  uint32_t bytes_read = 0u;
  os_result res;

  if (g_console.rx_offset < g_console.rx_len)
    {
      return true;
    }

  g_console.rx_len = 0u;
  g_console.rx_offset = 0u;

  if (g_console.rx_blocking_read ||
      !__atomic_load_n(&g_console.handed_off, __ATOMIC_ACQUIRE) ||
      g_console.ops == NULL ||
      g_console.ops->read == NULL || g_console.handle == 0u ||
      g_console.rx_disabled)
    {
      return false;
    }

  res = g_console.ops->read(g_console.handle, g_console.rx_buf,
                            sizeof(g_console.rx_buf),
                            OS_DEADLINE_IMMEDIATE, &bytes_read);
  if (res.code != OS_OK || bytes_read == 0u)
    {
      return false;
    }

  if (bytes_read > sizeof(g_console.rx_buf))
    {
      bytes_read = sizeof(g_console.rx_buf);
    }

  g_console.rx_len = bytes_read;
  g_console.rx_offset = 0u;
  return true;
}

static void console_rx_spill_local_locked(const uint8_t *local_buf,
                                          uint32_t *local_off,
                                          uint32_t *local_len)
{
  uint32_t existing;
  uint32_t rem;
  uint32_t avail;

  if (*local_off >= *local_len)
    {
      return;
    }

  existing = g_console.rx_len - g_console.rx_offset;
  if (existing > 0u && g_console.rx_offset > 0u)
    {
      memmove(g_console.rx_buf,
              g_console.rx_buf + g_console.rx_offset,
              existing);
    }
  g_console.rx_len = existing;
  g_console.rx_offset = 0u;

  rem = *local_len - *local_off;
  avail = (uint32_t)sizeof(g_console.rx_buf) - existing;
  if (rem > avail)
    {
      rem = avail;
    }
  if (rem > 0u)
    {
      memcpy(g_console.rx_buf + existing, local_buf + *local_off, rem);
      g_console.rx_len += rem;
      *local_off += rem;
    }
  if (*local_off >= *local_len)
    {
      *local_off = 0u;
      *local_len = 0u;
    }
}

static void console_signal_rx_sem(void)
{
  int sval = 0;

  if (nxsem_get_value(&g_console.rx_sem, &sval) == 0 && sval <= 0)
    {
      (void)nxsem_post(&g_console.rx_sem);
    }
}

static void console_rx_finish_locked(const uint8_t *local_buf,
                                     uint32_t *local_off,
                                     uint32_t *local_len)
{
  console_rx_spill_local_locked(local_buf, local_off, local_len);
  if (g_console.rx_offset < g_console.rx_len)
    {
      console_signal_rx_sem();
    }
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
#ifdef CONFIG_OS_CONSOLE
  char echo_buf[CONSOLE_ECHO_BUF_BYTES];
  uint8_t read_buf[CONSOLE_RX_BUF_BYTES];
  uint32_t local_off = 0u;
  uint32_t local_len = 0u;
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

      if (g_console.rx_offset < g_console.rx_len)
        {
          ch = (char)g_console.rx_buf[g_console.rx_offset++];
          if (g_console.rx_offset >= g_console.rx_len)
            {
              g_console.rx_len = 0u;
              g_console.rx_offset = 0u;
            }
        }
      else if (local_off < local_len)
        {
          ch = (char)read_buf[local_off++];
          if (local_off >= local_len)
            {
              local_off = 0u;
              local_len = 0u;
            }
        }
      else if (console_try_fill_rx_locked())
        {
          ch = (char)g_console.rx_buf[g_console.rx_offset++];
          if (g_console.rx_offset >= g_console.rx_len)
            {
              g_console.rx_len = 0u;
              g_console.rx_offset = 0u;
            }
        }
      else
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

          if (__atomic_load_n(&g_console.handed_off, __ATOMIC_ACQUIRE) &&
              g_console.rx_disabled)
            {
              console_rx_finish_locked(read_buf, &local_off, &local_len);
              nxmutex_unlock(&g_console.rx_lock);
              return recvd > 0u ? (ssize_t)recvd : (ssize_t)-ENOTSUP;
            }

          if ((!canonical && recvd > 0u) || file_nonblock)
            {
              console_rx_finish_locked(read_buf, &local_off, &local_len);
              nxmutex_unlock(&g_console.rx_lock);
              return recvd > 0u ? (ssize_t)recvd : (ssize_t)-EAGAIN;
            }

          if (__atomic_load_n(&g_console.handed_off, __ATOMIC_ACQUIRE) &&
              g_console.ops != NULL &&
              g_console.ops->read != NULL && g_console.handle != 0u &&
              !g_console.rx_has_listener && !g_console.rx_blocking_read)
            {
              const os_console_transport_ops *ops = g_console.ops;
              uint32_t handle = g_console.handle;
              uint32_t bytes_read = 0u;
              os_result rres;

              g_console.rx_blocking_read = true;
              nxmutex_unlock(&g_console.rx_lock);
              rres = ops->read(handle, read_buf,
                               sizeof(read_buf),
                               OS_DEADLINE_INFINITE,
                               &bytes_read);

              ret = nxmutex_lock(&g_console.rx_lock);
              if (ret < 0)
                {
                  g_console.rx_blocking_read = false;
                  console_signal_rx_sem();
                  return recvd > 0u ? (ssize_t)recvd : (ssize_t)ret;
                }

              g_console.rx_blocking_read = false;
              if (rres.code == OS_OK && bytes_read > 0u)
                {
                  if (bytes_read > sizeof(read_buf))
                    {
                      bytes_read = sizeof(read_buf);
                    }
                  local_off = 0u;
                  local_len = bytes_read;
                  console_rx_spill_local_locked(read_buf,
                                                &local_off, &local_len);
                }
              console_signal_rx_sem();

              if (rres.code != OS_OK)
                {
                  nxmutex_unlock(&g_console.rx_lock);
                  if (rres.code == OS_TIMEOUT || rres.code == OS_BUSY)
                    {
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
                  return recvd > 0u ? (ssize_t)recvd :
                                      (ssize_t)map_os_tx_error(rres.code);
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
                  console_rx_spill_local_locked(read_buf,
                                                &local_off, &local_len);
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
                  console_rx_spill_local_locked(read_buf,
                                                &local_off, &local_len);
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
                  if (ch == '\n')
                    {
                      console_rx_finish_locked(read_buf,
                                               &local_off, &local_len);
                      nxmutex_unlock(&g_console.rx_lock);
                      console_echo_raw(echo_buf, echo_len);
                      return (ssize_t)recvd;
                    }

                  console_rx_spill_local_locked(read_buf,
                                                &local_off, &local_len);
                  nxmutex_unlock(&g_console.rx_lock);
                  console_echo_raw(echo_buf, echo_len);
                  echo_len = 0u;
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

  console_rx_finish_locked(read_buf, &local_off, &local_len);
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

#ifdef CONFIG_OS_CONSOLE
          if ((cmd == TCSETSW || cmd == TCSETSF) &&
              console_can_use_typed_tx() &&
              g_console.ops->drain != NULL)
            {
              (void)g_console.ops->drain(
                  g_console.handle,
                  os_typed_deadline_after_ms(CONSOLE_TX_TIMEOUT_MS));
            }
#endif

          ret = nxmutex_lock(&g_console.rx_lock);
          if (ret < 0)
            {
              return ret;
            }

#ifdef CONFIG_OS_CONSOLE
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

#ifdef CONFIG_OS_CONSOLE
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

#ifdef CONFIG_OS_CONSOLE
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
#ifdef CONFIG_OS_CONSOLE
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
  if (g_console.fds[slot_idx] == fds)
    {
      poll_notify(&g_console.fds[slot_idx], 1, eventset);
    }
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

#ifdef CONFIG_OS_CONSOLE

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
              if (console_send_typed_locked(g_console.tx_buf, batch, NULL) < 0)
                {
                  console_lowputc_raw((const char *)g_console.tx_buf, batch);
                }
              batch = 0u;
            }

          g_console.tx_buf[batch++] = '\r';
        }

      if (batch >= CONSOLE_TX_BUF_BYTES)
        {
          if (console_send_typed_locked(g_console.tx_buf, batch, NULL) < 0)
            {
              console_lowputc_raw((const char *)g_console.tx_buf, batch);
            }
          batch = 0u;
        }

      g_console.tx_buf[batch++] = (uint8_t)ch;
      prev = ch;
    }

  if (batch > 0u)
    {
      if (console_send_typed_locked(g_console.tx_buf, batch, NULL) < 0)
        {
          console_lowputc_raw((const char *)g_console.tx_buf, batch);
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

static void console_on_rx_ready(os_console_rx_listener *self)
{
  struct os_console_state *con =
      OS_CONTAINER_OF(self, struct os_console_state, rx_listener);

  console_wake_rx_waiters(con);
}

#endif /* CONFIG_OS_CONSOLE */

os_result os_console_late_initialize(void)
{
#ifdef CONFIG_OS_CONSOLE
  const os_device_desc *dev;
  const os_console_transport_ops *ops;
  os_console_transport_caps caps;
  uint32_t handle = 0u;
  os_result res;

  bool rx_has_listener = false;

  if (__atomic_load_n(&g_console.handed_off, __ATOMIC_ACQUIRE) &&
      g_console.ops != NULL && g_console.handle != 0u)
    {
      os_platform_release_console_boot_clock();
      return OS_RESULT_OK;
    }

  dev = os_platform_chosen_console();
  if (dev == NULL)
    {
      os_platform_release_console_boot_clock();
      return OS_RESULT_OK;
    }

  ops = os_platform_chosen_console_ops();
  if (ops == NULL || ops->open_device == NULL || ops->close == NULL ||
      ops->write == NULL || ops->read == NULL)
    {
      os_platform_release_console_boot_clock();
      return os_typed_res(OS_CONFIG_CONFLICT, OS_DOMAIN_PLATFORM, 0u, 0u);
    }

  memset(&caps, 0, sizeof(caps));
  res = ops->open_device(dev, &handle, &caps);
  if (res.code != OS_OK)
    {
      os_platform_release_console_boot_clock();
      return res;
    }

  /* Console transport session now holds its own hardware/clock reference;
   * release the boot-handoff reference cleanly.
   */
  os_platform_release_console_boot_clock();

  if (ops->set_rx_listener != NULL)
    {
      g_console.rx_listener.on_rx_ready = console_on_rx_ready;
      res = ops->set_rx_listener(handle, &g_console.rx_listener);
      if (res.code == OS_OK)
        {
          rx_has_listener = true;
        }
      else if (res.code != OS_UNSUPPORTED)
        {
          (void)ops->close(handle, os_typed_deadline_after_ms(200u));
          return res;
        }
    }

  (void)nxmutex_lock(&g_console.tx_lock);
  (void)nxmutex_lock(&g_console.rx_lock);
  g_console.ops = ops;
  g_console.handle = handle;
  g_console.rx_len = 0u;
  g_console.rx_offset = 0u;
  g_console.rx_disabled = !caps.rx_enabled;
  g_console.rx_has_listener = rx_has_listener;
  g_console.rx_blocking_read = false;
  if (caps.baudrate != 0u)
    {
      g_console.tc.c_speed = (speed_t)caps.baudrate;
    }
  __atomic_store_n(&g_console.handed_off, true, __ATOMIC_RELEASE);
  nxmutex_unlock(&g_console.rx_lock);
  nxmutex_unlock(&g_console.tx_lock);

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

#ifdef OS_CONSOLE_HOST_TEST
void os_console_host_reset(void)
{
  static bool s_sync_inited;

  if (__atomic_load_n(&g_console.handed_off, __ATOMIC_ACQUIRE) &&
      g_console.ops != NULL && g_console.handle != 0u)
    {
      if (g_console.rx_has_listener && g_console.ops->set_rx_listener != NULL)
        {
          (void)g_console.ops->set_rx_listener(g_console.handle, NULL);
        }
      if (g_console.ops->close != NULL)
        {
          (void)g_console.ops->close(g_console.handle,
                                     os_typed_deadline_after_ms(200u));
        }
    }

  if (s_sync_inited)
    {
      (void)nxmutex_destroy(&g_console.tx_lock);
      (void)nxmutex_destroy(&g_console.rx_lock);
      (void)nxsem_destroy(&g_console.rx_sem);
    }

  memset(&g_console, 0, sizeof(g_console));
  (void)nxmutex_init(&g_console.tx_lock);
  (void)nxmutex_init(&g_console.rx_lock);
  spin_lock_init(&g_console.poll_lock);
  (void)nxsem_init(&g_console.rx_sem, 0, 0);
  g_console.tc.c_iflag = ICRNL;
  g_console.tc.c_oflag = OPOST | ONLCR;
  g_console.tc.c_cflag = CS8 | CREAD | CLOCAL;
  g_console.tc.c_lflag = ECHO | ICANON;
  g_console.tc.c_speed = B115200;
  s_sync_inited = true;
}

const struct file_operations *os_console_host_fops(void)
{
  return &g_console_fops;
}
#endif
