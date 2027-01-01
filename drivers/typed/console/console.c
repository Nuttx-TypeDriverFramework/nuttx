#include <nuttx/config.h>

#include <drivers/typed/platform/platform_internal.h>

#include <ctype.h>
#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <fcntl.h>
#include <poll.h>
#include <termios.h>
#include <nuttx/arch.h>
#include <nuttx/ascii.h>
#include <nuttx/clock.h>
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
#include <nuttx/typed/backend/console_transport.h>
#include <nuttx/typed/console.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>

#ifndef CONFIG_OS_CONSOLE_MAX_POLLWAITERS
#  define CONFIG_OS_CONSOLE_MAX_POLLWAITERS 4
#endif

_Static_assert(CONFIG_OS_CONSOLE_MAX_POLLWAITERS > 0,
               "CONFIG_OS_CONSOLE_MAX_POLLWAITERS must be positive");

#define CONSOLE_TX_BUF_BYTES     256u
#define CONSOLE_RX_BUF_BYTES     64u
#define CONSOLE_ECHO_BUF_BYTES   64u
#define CONSOLE_FLUSH_MAX_CHUNKS 256u
#define CONSOLE_TX_TIMEOUT_MS             1000u
#define CONSOLE_CLOSE_TIMEOUT_MS          200u
#define CONSOLE_SYSLOG_TX_LOCK_TIMEOUT_MS 50u
#define CONSOLE_DEFAULT_OFLAG    (OPOST | ONLCR)
#define CONSOLE_DEFAULT_TERMIOS \
  { .c_iflag = ICRNL, .c_oflag = CONSOLE_DEFAULT_OFLAG, \
    .c_cflag = CS8 | CREAD | CLOCAL, .c_lflag = ECHO | ICANON, \
    .c_speed = B115200 }

/* Lock order: tx_lock -> rx_lock -> enter_critical_section() -> lowputc_lock.
 * Invariant: handed_off == true (release/acquire) guarantees ops != NULL,
 * required ops (open_device, close, write, read) != NULL, and handle != 0u
 * while holding tx_lock or rx_lock (permanently after handoff on NuttX).
 */
struct os_console_state
{
  mutex_t            tx_lock;
  mutex_t            rx_lock;
  spinlock_t         lowputc_lock;
  sem_t              rx_sem;
  struct termios     tc;
  tcflag_t           oflag;
  bool               handed_off;
  uint8_t            escape;
  bool               early_registered;
  FAR struct pollfd *fds[CONFIG_OS_CONSOLE_MAX_POLLWAITERS];
#ifdef CONFIG_OS_CONSOLE
  const os_console_transport_ops *ops;
  uint32_t                        handle;
  uint32_t                        session_epoch;
  os_console_rx_listener          rx_listener;
  os_console_transport_ctx        transport_ctx;
  uint8_t                         tx_buf[CONSOLE_TX_BUF_BYTES];
  uint8_t                         rx_buf[CONSOLE_RX_BUF_BYTES];
  uint8_t                         src_span_bits[(CONSOLE_TX_BUF_BYTES + 7u) / 8u];
  uint32_t                        rx_len;
  uint32_t                        rx_offset;
  bool                            rx_disabled;
  bool                            rx_has_listener;
  bool                            rx_blocking_read;
  bool                            rx_maybe_more;
  bool                            handoff_in_progress;
#endif
};

#ifdef CONFIG_OS_CONSOLE
static void console_on_rx_ready(os_console_rx_listener *self);
#endif

static struct os_console_state g_console =
{
  .tx_lock      = OS_TYPED_MUTEX_STATIC_INIT,
  .rx_lock      = OS_TYPED_MUTEX_STATIC_INIT,
  .lowputc_lock = OS_TYPED_SPINLOCK_STATIC_INIT,
  .rx_sem       = OS_TYPED_SEM_STATIC_INIT(0, SEM_PRIO_NONE),
  .tc           = CONSOLE_DEFAULT_TERMIOS,
  .oflag        = CONSOLE_DEFAULT_OFLAG,
  .handed_off   = false,
#ifdef CONFIG_OS_CONSOLE
  .rx_listener  = { .on_rx_ready = console_on_rx_ready },
#endif
};

#if defined(CONFIG_OS_CONSOLE) || defined(CONFIG_ARCH_LOWPUTC)
static inline bool console_format_tx_char(char *ch, tcflag_t oflag)
{
  if (*ch == '\r' && (oflag & OCRNL) != 0u)
    {
      *ch = '\n';
    }
  return *ch == '\n' && (oflag & ONLCR) != 0u;
}
#endif

static void console_lowputc(const char *buf, size_t len,
                            tcflag_t oflag, bool crlf_dedup)
{
#ifdef CONFIG_ARCH_LOWPUTC
  irqstate_t flags = 0u;
  bool panic;
  bool per_char_lock;
  char prev = '\0';

  if (buf == NULL || len == 0u)
    {
      return;
    }

  panic = OSINIT_IS_PANIC();
  per_char_lock = !panic && !up_interrupt_context();
  if (panic)
    {
      flags = up_irq_save();
    }
  else if (!per_char_lock)
    {
      flags = spin_lock_irqsave(&g_console.lowputc_lock);
#  ifdef CONFIG_OS_CONSOLE
      if (__atomic_load_n(&g_console.handoff_in_progress, __ATOMIC_ACQUIRE))
        {
          spin_unlock_irqrestore(&g_console.lowputc_lock, flags);
          return;
        }
#  endif
    }

  for (size_t i = 0u; i < len; i++)
    {
      char ch = buf[i];
      bool cr = crlf_dedup ? (ch == '\n' && prev != '\r')
                           : ((oflag & OPOST) != 0u &&
                              console_format_tx_char(&ch, oflag));
      if (per_char_lock)
        {
          flags = spin_lock_irqsave(&g_console.lowputc_lock);
#  ifdef CONFIG_OS_CONSOLE
          if (__atomic_load_n(&g_console.handoff_in_progress, __ATOMIC_ACQUIRE))
            {
              spin_unlock_irqrestore(&g_console.lowputc_lock, flags);
              return;
            }
#  endif
        }
      if (cr)
        {
          up_putc((unsigned char)'\r');
        }
      up_putc((unsigned char)ch);
      if (per_char_lock)
        {
          spin_unlock_irqrestore(&g_console.lowputc_lock, flags);
        }
      prev = ch;
    }

  if (panic)
    {
      up_irq_restore(flags);
    }
  else if (!per_char_lock)
    {
      spin_unlock_irqrestore(&g_console.lowputc_lock, flags);
    }
#else
  (void)buf;
  (void)len;
  (void)oflag;
  (void)crlf_dedup;
#endif
}

#ifdef CONFIG_OS_CONSOLE
static inline bool console_is_handed_off(void)
{
  return __atomic_load_n(&g_console.handed_off, __ATOMIC_ACQUIRE);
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
  return console_is_handed_off() &&
         OSINIT_OS_READY() &&
         !OSINIT_IS_PANIC() &&
         !os_typed_in_bad_thread_context() &&
         sched_lockcount() == 0 &&
         !sched_idletask() &&
         !nxmutex_is_hold(&g_console.tx_lock);
}

static int map_os_tx_error(uint32_t code)
{
  switch (code)
    {
      case OS_TIMEOUT:          return -ETIMEDOUT;
      case OS_CANCELLED:        return -ECANCELED;
      case OS_BUSY:             return -EBUSY;
      case OS_INVALID_ARGUMENT: return -EINVAL;
      default:                  return -EIO;
    }
}

static int console_send_typed_locked(const uint8_t *bytes, uint32_t len,
                                     uint32_t *out_sent)
{
  uint32_t offset = 0u;

  if (out_sent != NULL)
    {
      *out_sent = 0u;
    }
  if (!console_is_handed_off())
    {
      return -ENODEV;
    }

  while (offset < len)
    {
      uint32_t chunk = (len - offset) > CONSOLE_TX_BUF_BYTES
                         ? CONSOLE_TX_BUF_BYTES : (len - offset);
      uint32_t sent = 0u;
      os_result res = g_console.ops->write(
          &g_console.transport_ctx, g_console.handle, bytes + offset, chunk,
          os_typed_deadline_after_ms(CONSOLE_TX_TIMEOUT_MS), &sent);

      if (sent > chunk)
        {
          sent = chunk;
        }
      offset += sent;
      if (out_sent != NULL)
        {
          *out_sent = offset;
        }
      if (res.code != OS_OK)
        {
          return map_os_tx_error(res.code);
        }
      if (sent == 0u)
        {
          return -EIO;
        }
    }
  return 0;
}

static int console_tx_flush_locked(uint32_t *batch, size_t *confirmed_src,
                                   bool lowputc_fallback)
{
  uint32_t n = *batch;
  uint32_t sent = 0u;
  int rc;

  if (n == 0u)
    {
      return 0;
    }

  *batch = 0u;
  rc = console_send_typed_locked(g_console.tx_buf, n, &sent);
  if (confirmed_src != NULL)
    {
      for (uint32_t k = 0u; k < sent; k++)
        {
          *confirmed_src +=
              (size_t)((g_console.src_span_bits[k >> 3u] >> (k & 7u)) & 1u);
        }
    }
  else if (lowputc_fallback && rc < 0 && sent < n)
    {
      console_lowputc((const char *)(g_console.tx_buf + sent),
                      (size_t)(n - sent), 0u, false);
    }
  return rc;
}

static ssize_t console_tx_stream_locked(const char *buf, size_t len,
                                        tcflag_t oflag, bool crlf_dedup)
{
  size_t confirmed_src = 0u;
  size_t *src_out = crlf_dedup ? NULL : &confirmed_src;
  uint32_t batch = 0u;
  char prev = '\0';
  int rc;

  for (size_t i = 0u; i < len; i++)
    {
      char ch = buf[i];
      bool cr = crlf_dedup ? (ch == '\n' && prev != '\r')
                           : console_format_tx_char(&ch, oflag);

      if (batch + (cr ? 2u : 1u) > CONSOLE_TX_BUF_BYTES)
        {
          rc = console_tx_flush_locked(&batch, src_out, crlf_dedup);
          if (!crlf_dedup && rc < 0)
            {
              return confirmed_src > 0u ? (ssize_t)confirmed_src : (ssize_t)rc;
            }
        }
      if (cr)
        {
          g_console.tx_buf[batch] = (uint8_t)'\r';
          g_console.src_span_bits[batch >> 3u] &=
              (uint8_t)~(1u << (batch & 7u));
          batch++;
        }
      g_console.tx_buf[batch] = (uint8_t)ch;
      g_console.src_span_bits[batch >> 3u] |= (uint8_t)(1u << (batch & 7u));
      batch++;
      prev = ch;
    }

  rc = console_tx_flush_locked(&batch, src_out, crlf_dedup);
  if (!crlf_dedup)
    {
      return (rc < 0 && confirmed_src == 0u) ? (ssize_t)rc
                                             : (ssize_t)confirmed_src;
    }
  return (ssize_t)len;
}

static void console_echo_raw(const char *buf, size_t len)
{
  if (buf == NULL || len == 0u)
    {
      return;
    }
  if (console_can_use_typed_tx() && nxmutex_lock(&g_console.tx_lock) >= 0)
    {
      bool ok = console_is_handed_off();
      if (ok)
        {
          (void)console_send_typed_locked((const uint8_t *)buf,
                                          (uint32_t)len, NULL);
        }
      (void)nxmutex_unlock(&g_console.tx_lock);
      if (ok)
        {
          return;
        }
    }
  console_lowputc(buf, len, 0u, false);
}

static void console_signal_rx_sem(void)
{
  int sval = 0;

  if (nxsem_get_value(&g_console.rx_sem, &sval) == 0 && sval <= 0)
    {
      (void)nxsem_post(&g_console.rx_sem);
    }
}

static void console_wake_rx_waiters(struct os_console_state *con)
{
  irqstate_t flags;

  console_signal_rx_sem();
  flags = enter_critical_section();
  sched_lock();
  poll_notify(con->fds, CONFIG_OS_CONSOLE_MAX_POLLWAITERS, POLLIN);
  sched_unlock();
  leave_critical_section(flags);
}

static void console_on_rx_ready(os_console_rx_listener *self)
{
  console_wake_rx_waiters(
      OS_CONTAINER_OF(self, struct os_console_state, rx_listener));
}

static void console_flush_rx_locked(void)
{
  g_console.rx_len = 0u;
  g_console.rx_offset = 0u;
  g_console.rx_maybe_more = false;
  g_console.escape = 0u;
  if (console_is_handed_off() &&
      !g_console.rx_disabled && !g_console.rx_blocking_read)
    {
      for (uint32_t i = 0u; i < CONSOLE_FLUSH_MAX_CHUNKS; i++)
        {
          uint32_t got = 0u;
          os_result res = g_console.ops->read(
              &g_console.transport_ctx, g_console.handle, g_console.rx_buf,
              CONSOLE_RX_BUF_BYTES, OS_DEADLINE_IMMEDIATE, &got);
          if (res.code != OS_OK || got == 0u)
            {
              break;
            }
        }
    }
}

static bool console_try_fill_rx_locked(void)
{
  uint32_t got = 0u;
  os_result res;

  if (g_console.rx_offset < g_console.rx_len)
    {
      return true;
    }

  g_console.rx_len = 0u;
  g_console.rx_offset = 0u;
  g_console.rx_maybe_more = false;
  if (g_console.rx_blocking_read || !console_is_handed_off() ||
      g_console.rx_disabled)
    {
      return false;
    }

  res = g_console.ops->read(&g_console.transport_ctx, g_console.handle,
                            g_console.rx_buf, CONSOLE_RX_BUF_BYTES,
                            OS_DEADLINE_IMMEDIATE, &got);
  if (res.code != OS_OK || got == 0u)
    {
      return false;
    }

  g_console.rx_maybe_more = (got >= CONSOLE_RX_BUF_BYTES);
  g_console.rx_len = got > CONSOLE_RX_BUF_BYTES ? CONSOLE_RX_BUF_BYTES : got;
  return true;
}

static bool console_pop_rx_byte_locked(char *out_ch)
{
  if (g_console.rx_offset >= g_console.rx_len && !console_try_fill_rx_locked())
    {
      return false;
    }

  *out_ch = (char)g_console.rx_buf[g_console.rx_offset++];
  if (g_console.rx_offset >= g_console.rx_len)
    {
      g_console.rx_len = 0u;
      g_console.rx_offset = 0u;
    }
  return true;
}

/* Unlock rx_lock, echo buffered bytes (+ optional suffix), and relock.
 * Signals rx_sem on relock failure so peer readers drain remaining rx_buf.
 */
static int console_flush_echo_locked(char *echo_buf, size_t *echo_len,
                                     const char *suffix, size_t suffix_len)
{
  int ret;

  (void)nxmutex_unlock(&g_console.rx_lock);
  if (*echo_len > 0u)
    {
      console_echo_raw(echo_buf, *echo_len);
      *echo_len = 0u;
    }
  if (suffix != NULL && suffix_len > 0u)
    {
      console_echo_raw(suffix, suffix_len);
    }

  ret = nxmutex_lock(&g_console.rx_lock);
  if (ret < 0)
    {
      console_signal_rx_sem();
    }
  return ret;
}

/* Blocking read for transports without an RX listener.
 * Returns true with rx_lock HELD; false with rx_lock UNLOCKED and *out_err.
 * Invariant: rx_buf stays empty while rx_blocking_read is true, so all bytes
 * copy into g_console.rx_buf without stack residue or truncation.
 */
static noinline_function bool console_read_blocking_locked(int *out_err)
{
  uint8_t read_buf[CONSOLE_RX_BUF_BYTES];
  const os_console_transport_ops *ops = g_console.ops;
  uint32_t handle = g_console.handle;
  uint32_t epoch = g_console.session_epoch;
  uint32_t got = 0u;
  bool same;
  os_result rres;

  g_console.rx_blocking_read = true;
  (void)nxmutex_unlock(&g_console.rx_lock);
  rres = ops->read(&g_console.transport_ctx, handle, read_buf,
                   CONSOLE_RX_BUF_BYTES, OS_DEADLINE_INFINITE, &got);

  os_typed_mutex_lock_force(&g_console.rx_lock);
  same = console_is_handed_off() &&
         g_console.ops == ops && g_console.handle == handle &&
         g_console.session_epoch == epoch;
  if (same)
    {
      g_console.rx_blocking_read = false;
      g_console.rx_maybe_more = (got >= CONSOLE_RX_BUF_BYTES);
      if (got > 0u)
        {
          if (got > CONSOLE_RX_BUF_BYTES)
            {
              got = CONSOLE_RX_BUF_BYTES;
            }
          memcpy(g_console.rx_buf, read_buf, got);
          g_console.rx_offset = 0u;
          g_console.rx_len = got;
        }
    }

  console_signal_rx_sem();
  if (!same)
    {
      (void)nxmutex_unlock(&g_console.rx_lock);
      *out_err = -ECANCELED;
      return false;
    }

  if (rres.code == OS_OK || rres.code == OS_TIMEOUT || rres.code == OS_BUSY)
    {
      int ret;
      if (got > 0u)
        {
          return true;
        }
      (void)nxmutex_unlock(&g_console.rx_lock);
      ret = nxsig_usleep(1000);
      if (ret == 0)
        {
          ret = nxmutex_lock(&g_console.rx_lock);
          if (ret == 0)
            {
              return true;
            }
          console_signal_rx_sem();
        }
      *out_err = ret;
      return false;
    }

  (void)nxmutex_unlock(&g_console.rx_lock);
  *out_err = map_os_tx_error(rres.code);
  return false;
}
#endif /* CONFIG_OS_CONSOLE */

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
  size_t echo_len = 0u;
  size_t recvd = 0u;
  bool nonblock;
  int ret = 0;

  if (buffer == NULL)
    {
      return -EINVAL;
    }
  if (buflen == 0u)
    {
      return 0;
    }

  nonblock = filep != NULL && (filep->f_oflags & O_NONBLOCK) != 0;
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

      if (!console_pop_rx_byte_locked(&ch))
        {
          if (echo_len > 0u)
            {
              ret = console_flush_echo_locked(echo_buf, &echo_len, NULL, 0u);
              if (ret < 0)
                {
                  return recvd > 0u ? (ssize_t)recvd : (ssize_t)ret;
                }
              continue;
            }
          if (console_is_handed_off() && g_console.rx_disabled)
            {
              ret = -ENOTSUP;
              break;
            }
          if ((!canonical && recvd > 0u) || nonblock)
            {
              ret = -EAGAIN;
              break;
            }
          if (console_is_handed_off() &&
              !g_console.rx_has_listener && !g_console.rx_blocking_read)
            {
              if (!console_read_blocking_locked(&ret))
                {
                  return recvd > 0u ? (ssize_t)recvd : (ssize_t)ret;
                }
              continue;
            }

          (void)nxmutex_unlock(&g_console.rx_lock);
          ret = nxsem_wait(&g_console.rx_sem);
          if (ret == 0)
            {
              ret = nxmutex_lock(&g_console.rx_lock);
              if (ret == 0)
                {
                  continue;
                }
              console_signal_rx_sem();
            }
          return recvd > 0u ? (ssize_t)recvd : (ssize_t)ret;
        }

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

      if (canonical && (ch == ASCII_BS || ch == ASCII_DEL))
        {
          if (recvd > 0u)
            {
              buffer[--recvd] = '\0';
              if ((lflag & ECHO) != 0u)
                {
                  ret = console_flush_echo_locked(echo_buf, &echo_len,
                                                  "\b \b", 3u);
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
          bool suppress = false;
          if (ch == ASCII_ESC)
            {
              g_console.escape = 2u;
              suppress = true;
            }
          else if (g_console.escape == 2u && ch != ASCII_LBRACKET)
            {
              g_console.escape = 0u;
            }
          else if (g_console.escape > 0u)
            {
              g_console.escape--;
              suppress = true;
            }

          if (!suppress && g_console.escape == 0u &&
              (!iscntrl((unsigned char)ch) || ch == '\n'))
            {
              if (echo_len + 2u > sizeof(echo_buf) &&
                  console_flush_echo_locked(echo_buf, &echo_len, NULL, 0u) < 0)
                {
                  return (ssize_t)recvd;
                }
              if (ch == '\n' &&
                  (oflag & OPOST) != 0u && (oflag & ONLCR) != 0u)
                {
                  echo_buf[echo_len++] = '\r';
                }
              echo_buf[echo_len++] = ch;
            }
        }

      if (canonical && ch == '\n')
        {
          break;
        }
    }

  if (g_console.rx_offset < g_console.rx_len || g_console.rx_maybe_more)
    {
      console_signal_rx_sem();
    }
  (void)nxmutex_unlock(&g_console.rx_lock);
  console_echo_raw(echo_buf, echo_len);
  return recvd > 0u ? (ssize_t)recvd : (ssize_t)ret;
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
  tcflag_t oflag;

  (void)filep;
  if (buffer == NULL)
    {
      return -EINVAL;
    }
  if (buflen == 0u)
    {
      return 0;
    }

#ifdef CONFIG_OS_CONSOLE
  if (console_can_use_typed_tx())
    {
      int ret = nxmutex_lock(&g_console.tx_lock);
      if (ret < 0)
        {
          return (ssize_t)ret;
        }
      if (console_is_handed_off())
        {
          ssize_t out;
          oflag = __atomic_load_n(&g_console.oflag, __ATOMIC_ACQUIRE);
          if ((oflag & OPOST) != 0u)
            {
              out = console_tx_stream_locked(buffer, buflen, oflag, false);
            }
          else
            {
              size_t off = 0u;
              int rc = 0;
              while (off < buflen)
                {
                  uint32_t step = (buflen - off) > (size_t)UINT32_MAX
                                    ? UINT32_MAX
                                    : (uint32_t)(buflen - off);
                  uint32_t sent = 0u;
                  rc = console_send_typed_locked(
                      (const uint8_t *)(buffer + off), step, &sent);
                  off += (size_t)sent;
                  if (rc < 0)
                    {
                      break;
                    }
                }
              out = (rc < 0 && off == 0u) ? (ssize_t)rc : (ssize_t)off;
            }
          (void)nxmutex_unlock(&g_console.tx_lock);
          return out;
        }
      (void)nxmutex_unlock(&g_console.tx_lock);
    }
#endif

  oflag = __atomic_load_n(&g_console.oflag, __ATOMIC_ACQUIRE);
  console_lowputc(buffer, buflen, oflag, false);
  return (ssize_t)buflen;
}

static int console_ioctl(FAR struct file *filep, int cmd, unsigned long arg)
{
  int ret;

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
          (void)nxmutex_unlock(&g_console.rx_lock);
          return 0;
        }

      case TCSETS:
      case TCSETSW:
      case TCSETSF:
        {
          FAR const struct termios *in =
              (FAR const struct termios *)(uintptr_t)arg;
#ifdef CONFIG_OS_CONSOLE
          bool held_tx = false;
#endif
          if (in == NULL)
            {
              return -EINVAL;
            }
#ifdef CONFIG_OS_CONSOLE
          if ((cmd == TCSETSW || cmd == TCSETSF) && console_can_use_typed_tx())
            {
              ret = nxmutex_lock(&g_console.tx_lock);
              if (ret < 0)
                {
                  return ret;
                }
              held_tx = true;
              if (console_is_handed_off() && g_console.ops->drain != NULL)
                {
                  os_result dres = g_console.ops->drain(
                      &g_console.transport_ctx, g_console.handle,
                      os_typed_deadline_after_ms(CONSOLE_TX_TIMEOUT_MS));
                  if (dres.code != OS_OK)
                    {
                      (void)nxmutex_unlock(&g_console.tx_lock);
                      return map_os_tx_error(dres.code);
                    }
                }
            }
#endif
          ret = nxmutex_lock(&g_console.rx_lock);
          if (ret == 0)
            {
#ifdef CONFIG_OS_CONSOLE
              if (cmd == TCSETSF)
                {
                  console_flush_rx_locked();
                }
#endif
              g_console.tc = *in;
              __atomic_store_n(&g_console.oflag, in->c_oflag,
                               __ATOMIC_RELEASE);
              (void)nxmutex_unlock(&g_console.rx_lock);
            }
#ifdef CONFIG_OS_CONSOLE
          if (held_tx)
            {
              (void)nxmutex_unlock(&g_console.tx_lock);
            }
#endif
          return ret;
        }

      case TCFLSH:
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
            (void)nxmutex_unlock(&g_console.rx_lock);
          }
#endif
        return 0;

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
          (void)nxmutex_unlock(&g_console.rx_lock);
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
  pollevent_t eventset = POLLOUT;
  int slot_idx = -1;
  irqstate_t flags;

  (void)filep;
  if (fds == NULL)
    {
      return -ENOSYS;
    }

  flags = enter_critical_section();
  sched_lock();
  if (!setup)
    {
      if (fds->priv != NULL)
        {
          for (int i = 0; i < CONFIG_OS_CONSOLE_MAX_POLLWAITERS; i++)
            {
              if (fds->priv == (FAR void *)&g_console.fds[i] &&
                  g_console.fds[i] == fds)
                {
                  g_console.fds[i] = NULL;
                  break;
                }
            }
          fds->priv = NULL;
        }
      sched_unlock();
      leave_critical_section(flags);
      return 0;
    }

  for (int i = 0; i < CONFIG_OS_CONSOLE_MAX_POLLWAITERS; i++)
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
      sched_unlock();
      leave_critical_section(flags);
      return -EBUSY;
    }
  sched_unlock();
  leave_critical_section(flags);

#ifdef CONFIG_OS_CONSOLE
  if (nxmutex_lock(&g_console.rx_lock) >= 0)
    {
      if (console_try_fill_rx_locked())
        {
          eventset |= POLLIN;
        }
      (void)nxmutex_unlock(&g_console.rx_lock);
    }
#endif

  flags = enter_critical_section();
  sched_lock();
  if (g_console.fds[slot_idx] == fds)
    {
      poll_notify(&g_console.fds[slot_idx], 1, eventset);
    }
  sched_unlock();
  leave_critical_section(flags);
  return 0;
}

static const struct file_operations g_console_fops =
{
  .open = console_open, .close = console_close,
  .read = console_read, .write = console_write,
  .ioctl = console_ioctl, .poll = console_poll
};

static void console_quiesce(void);

static const os_platform_console_ops g_console_platform_ops =
{
  .handoff = os_console_late_initialize,
  .quiesce = console_quiesce
};

void os_console_early_initialize(void)
{
  if (!g_console.early_registered)
    {
      (void)nxsem_set_protocol(&g_console.rx_sem, SEM_PRIO_NONE);
      if (register_driver("/dev/console", &g_console_fops, 0666,
                          &g_console) == 0)
        {
          g_console.early_registered = true;
          os_platform_set_console_ops(&g_console_platform_ops);
#ifdef CONFIG_OS_CONSOLE
          os_platform_set_console_boot_clock_hold(true);
#endif
        }
    }
}

#if defined(CONFIG_OS_CONSOLE) && defined(CONFIG_SYSLOG_REGISTER)
static bool console_tx_lock_holder_debug_frozen(void)
{
#  ifdef __NuttX__
  irqstate_t flags;
  pid_t holder;
  bool frozen = false;

  flags = enter_critical_section();
  holder = nxmutex_get_holder(&g_console.tx_lock);
  if (holder >= 0)
    {
      FAR struct tcb_s *htcb = nxsched_get_tcb(holder);
      if (htcb != NULL && htcb->task_state == TSTATE_TASK_DEBUG_FROZEN)
        {
          frozen = true;
        }
    }
  leave_critical_section(flags);
  return frozen;
#  else
  return false;
#  endif
}

static ssize_t console_syslog_write_bytes(FAR const char *buf, size_t buflen)
{
  if (buflen == 0u)
    {
      return 0;
    }
  if (buf == NULL)
    {
      return -EINVAL;
    }
  if (console_can_use_typed_tx() &&
      !console_tx_lock_holder_debug_frozen() &&
      nxmutex_ticklock(
          &g_console.tx_lock,
          (uint32_t)MSEC2TICK(CONSOLE_SYSLOG_TX_LOCK_TIMEOUT_MS)) >= 0)
    {
      if (console_is_handed_off())
        {
          ssize_t n = console_tx_stream_locked(buf, buflen, 0u, true);
          (void)nxmutex_unlock(&g_console.tx_lock);
          return n;
        }
      (void)nxmutex_unlock(&g_console.tx_lock);
    }

  console_lowputc(buf, buflen, 0u, true);
  return (ssize_t)buflen;
}

static ssize_t console_syslog_write_force(FAR syslog_channel_t *channel,
                                          FAR const char *buf, size_t buflen)
{
  (void)channel;
  console_lowputc(buf, buflen, 0u, true);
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
  (void)channel;
  return console_syslog_write_bytes(buf, buflen);
}

static int console_syslog_putc(FAR syslog_channel_t *channel, int ch)
{
  char c = (char)ch;
  (void)channel;
  (void)console_syslog_write_bytes(&c, 1u);
  return ch;
}

static const struct syslog_channel_ops_s g_console_syslog_ops =
{
  .sc_putc = console_syslog_putc, .sc_force = console_syslog_putc_force,
  .sc_flush = NULL, .sc_write = console_syslog_write,
  .sc_write_force = console_syslog_write_force, .sc_close = NULL
};

static syslog_channel_t g_console_syslog_channel =
{
  .sc_ops = &g_console_syslog_ops
#  ifdef CONFIG_SYSLOG_IOCTL
  , .sc_name = "typed-console"
#  endif
#  if defined(CONFIG_SYSLOG_IOCTL) || defined(CONFIG_SYSLOG_CRLF)
  , .sc_state = SYSLOG_CHANNEL_DISABLE_CRLF
#  endif
};
#endif /* CONFIG_OS_CONSOLE && CONFIG_SYSLOG_REGISTER */

os_result os_console_late_initialize(void)
{
  os_result res = OS_RESULT_OK;
#ifdef CONFIG_OS_CONSOLE
  const os_device_desc *dev;
  const os_console_transport_ops *ops;
  os_console_transport_caps caps;
  uint32_t handle = 0u;
  bool rx_has_listener = false;

  if (os_typed_in_bad_thread_context())
    {
      return os_plat_res(OS_INVALID_CONTEXT);
    }
  if (__atomic_exchange_n(&g_console.handoff_in_progress, true,
                          __ATOMIC_ACQ_REL))
    {
      return os_plat_res(OS_BUSY);
    }
  if (console_is_handed_off() || (dev = os_platform_chosen_console()) == NULL)
    {
      goto out;
    }

  ops = os_platform_chosen_console_ops();
  if (ops == NULL || ops->open_device == NULL || ops->close == NULL ||
      ops->write == NULL || ops->read == NULL)
    {
      res = os_plat_res(OS_CONFIG_CONFLICT);
      goto out;
    }

  /* Quiesce any peer-CPU console_lowputc() currently outputting via up_putc()
   * before opening the typed console transport; subsequent console_lowputc()
   * acquisitions observe handoff_in_progress == true inside lowputc_lock.
   */
  {
    irqstate_t flags = spin_lock_irqsave(&g_console.lowputc_lock);
    spin_unlock_irqrestore(&g_console.lowputc_lock, flags);
  }

  memset(&caps, 0, sizeof(caps));
  memset(&g_console.transport_ctx, 0, sizeof(g_console.transport_ctx));
  res = ops->open_device(&g_console.transport_ctx, dev, &handle, &caps);
  if (res.code != OS_OK)
    {
      goto out;
    }
  if (handle == 0u)
    {
      res = os_plat_res(OS_IO_ERROR);
      goto out;
    }

  if (caps.rx_enabled && ops->set_rx_listener != NULL)
    {
      res = ops->set_rx_listener(&g_console.transport_ctx, handle,
                                 &g_console.rx_listener);
      if (res.code == OS_OK)
        {
          rx_has_listener = true;
        }
      else if (res.code == OS_UNSUPPORTED)
        {
          res = OS_RESULT_OK;
        }
      else
        {
          (void)ops->close(&g_console.transport_ctx, handle,
                           os_typed_deadline_after_ms(CONSOLE_CLOSE_TIMEOUT_MS));
          goto out;
        }
    }

  os_typed_mutex_lock_force(&g_console.tx_lock);
  os_typed_mutex_lock_force(&g_console.rx_lock);

  g_console.ops = ops;
  g_console.handle = handle;
  g_console.session_epoch++;
  g_console.rx_len = 0u;
  g_console.rx_offset = 0u;
  g_console.rx_disabled = !caps.rx_enabled;
  g_console.rx_has_listener = rx_has_listener;
  g_console.rx_blocking_read = false;
  g_console.rx_maybe_more = false;
  if (caps.baudrate != 0u)
    {
      g_console.tc.c_speed = (speed_t)caps.baudrate;
    }
  __atomic_store_n(&g_console.handed_off, true, __ATOMIC_RELEASE);
  (void)nxmutex_unlock(&g_console.rx_lock);
  (void)nxmutex_unlock(&g_console.tx_lock);

#  ifdef CONFIG_SYSLOG_REGISTER
  (void)syslog_channel_register(&g_console_syslog_channel);
#  endif
  console_wake_rx_waiters(&g_console);

out:
  os_platform_release_console_boot_clock();
  __atomic_store_n(&g_console.handoff_in_progress, false, __ATOMIC_RELEASE);
#else
  os_platform_release_console_boot_clock();
#endif
  return res;
}

static void console_quiesce(void)
{
#ifdef CONFIG_OS_CONSOLE
  const os_console_transport_ops *ops = NULL;
  uint32_t handle = 0u;
  bool had_rx_listener = false;

  if (os_typed_in_bad_thread_context())
    {
      return;
    }

  while (__atomic_exchange_n(&g_console.handoff_in_progress, true,
                             __ATOMIC_ACQ_REL))
    {
      os_typed_force_wait_backoff();
    }

  os_typed_mutex_lock_force(&g_console.tx_lock);

  if (console_is_handed_off())
    {
      if (g_console.ops != NULL && g_console.ops->drain != NULL)
        {
          (void)g_console.ops->drain(
              &g_console.transport_ctx, g_console.handle,
              os_typed_deadline_after_ms(CONSOLE_CLOSE_TIMEOUT_MS));
        }

#  ifdef CONFIG_SYSLOG_REGISTER
      (void)syslog_channel_unregister(&g_console_syslog_channel);
#  endif

      os_typed_mutex_lock_force(&g_console.rx_lock);

      ops = g_console.ops;
      handle = g_console.handle;
      had_rx_listener = g_console.rx_has_listener;

      g_console.ops = NULL;
      g_console.handle = 0u;
      g_console.session_epoch++;
      g_console.rx_len = 0u;
      g_console.rx_offset = 0u;
      g_console.rx_disabled = false;
      g_console.rx_has_listener = false;
      g_console.rx_blocking_read = false;
      g_console.rx_maybe_more = false;
      __atomic_store_n(&g_console.handed_off, false, __ATOMIC_RELEASE);

      (void)nxmutex_unlock(&g_console.rx_lock);
    }

  (void)nxmutex_unlock(&g_console.tx_lock);

  if (ops != NULL && handle != 0u)
    {
      console_wake_rx_waiters(&g_console);
      if (had_rx_listener && ops->set_rx_listener != NULL)
        {
          (void)ops->set_rx_listener(&g_console.transport_ctx, handle, NULL);
        }

      {
        irqstate_t flags = spin_lock_irqsave(&g_console.lowputc_lock);
        spin_unlock_irqrestore(&g_console.lowputc_lock, flags);
      }

      if (ops->close != NULL)
        {
          (void)ops->close(&g_console.transport_ctx, handle,
                           os_typed_deadline_after_ms(CONSOLE_CLOSE_TIMEOUT_MS));
        }
    }

  __atomic_store_n(&g_console.handoff_in_progress, false, __ATOMIC_RELEASE);
#endif
}
