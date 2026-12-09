#include <nuttx/config.h>

#include <drivers/typed/core/internal.h>

#include <ctype.h>
#include <errno.h>
#include <stdatomic.h>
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

_Static_assert(CONFIG_OS_CONSOLE_MAX_POLLWAITERS > 0,
               "CONFIG_OS_CONSOLE_MAX_POLLWAITERS must be positive");

#define CONSOLE_TX_BUF_BYTES     256u
#define CONSOLE_RX_BUF_BYTES     64u
#define CONSOLE_ECHO_BUF_BYTES   64u
#define CONSOLE_TX_TIMEOUT_MS    1000u
#define CONSOLE_CLOSE_TIMEOUT_MS 200u
#define CONSOLE_DEFAULT_OFLAG    (OPOST | ONLCR)
#define CONSOLE_DEFAULT_TERMIOS \
  { .c_iflag = ICRNL, .c_oflag = CONSOLE_DEFAULT_OFLAG, \
    .c_cflag = CS8 | CREAD | CLOCAL, .c_lflag = ECHO | ICANON, \
    .c_speed = B115200 }

/* Lock order: tx_lock -> rx_lock -> poll_lock.
 * Invariant: handed_off == true (release/acquire) guarantees ops != NULL,
 * required ops (open_device, close, write, read) != NULL, and handle != 0u
 * while holding tx_lock or rx_lock (permanently after handoff on NuttX).
 */
struct os_console_state
{
  mutex_t            tx_lock;
  mutex_t            rx_lock;
  spinlock_t         poll_lock;
  sem_t              rx_sem;
  struct termios     tc;
  _Atomic tcflag_t   oflag;
  _Atomic bool       handed_off;
  uint8_t            escape;
  bool               early_registered;
  FAR struct pollfd *fds[CONFIG_OS_CONSOLE_MAX_POLLWAITERS];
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

#ifdef CONFIG_OS_CONSOLE
static void console_on_rx_ready(os_console_rx_listener *self);
#endif

static struct os_console_state g_console =
{
  .tx_lock    = NXMUTEX_INITIALIZER,
  .rx_lock    = NXMUTEX_INITIALIZER,
  .poll_lock  = SP_UNLOCKED,
#ifdef NXSEM_INITIALIZER
  .rx_sem     = NXSEM_INITIALIZER(0, SEM_PRIO_NONE),
#else
  .rx_sem     = SEM_INITIALIZER(0),
#endif
  .tc         = CONSOLE_DEFAULT_TERMIOS,
  .oflag      = CONSOLE_DEFAULT_OFLAG,
  .handed_off = false,
#ifdef CONFIG_OS_CONSOLE
  .rx_listener = { .on_rx_ready = console_on_rx_ready },
#endif
};

#ifdef OS_CONSOLE_HOST_TEST
typedef void (*console_host_lowputc_fn)(uint8_t ch);
static _Atomic console_host_lowputc_fn g_host_lowputc;
#  ifdef CONFIG_OS_CONSOLE
static _Atomic uint32_t                g_host_session_epoch;
static _Thread_local bool              g_host_holds_tx_lock;
#  endif
#endif

#if defined(CONFIG_OS_CONSOLE) || defined(CONFIG_ARCH_LOWPUTC) || \
    defined(OS_CONSOLE_HOST_TEST)
static inline bool console_format_tx_char(char *ch, tcflag_t oflag)
{
  if (*ch == '\r' && (oflag & OCRNL) != 0u)
    {
      *ch = '\n';
    }
  return *ch == '\n' && (oflag & (ONLCR | ONLRET)) != 0u;
}
#endif

static void console_lowputc(const char *buf, size_t len,
                            tcflag_t oflag, bool crlf_dedup)
{
#if defined(CONFIG_ARCH_LOWPUTC) || defined(OS_CONSOLE_HOST_TEST)
  irqstate_t flags;
  char prev = '\0';
#  ifdef CONFIG_ARCH_LOWPUTC
#    define CONSOLE_PUTC(c) up_putc((unsigned char)(c))
#  else
  console_host_lowputc_fn fn =
      atomic_load_explicit(&g_host_lowputc, memory_order_acquire);
#    define CONSOLE_PUTC(c) fn((uint8_t)(c))
  if (fn == NULL)
    {
      return;
    }
#  endif

  if (buf == NULL || len == 0u)
    {
      return;
    }

  flags = up_irq_save();
  for (size_t i = 0u; i < len; i++)
    {
      char ch = buf[i];
      bool cr = crlf_dedup ? (ch == '\n' && prev != '\r')
                           : ((oflag & OPOST) != 0u &&
                              console_format_tx_char(&ch, oflag));
      if (cr)
        {
          CONSOLE_PUTC('\r');
        }
      CONSOLE_PUTC(ch);
      prev = ch;
    }
  up_irq_restore(flags);
#  undef CONSOLE_PUTC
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
  return atomic_load_explicit(&g_console.handed_off, memory_order_acquire);
}

#  ifdef OS_CONSOLE_HOST_TEST
static inline int console_tx_lock(void)
{
  int ret = nxmutex_lock(&g_console.tx_lock);
  if (ret == 0)
    {
      g_host_holds_tx_lock = true;
    }
  return ret;
}

static inline void console_tx_lock_force(void)
{
  os_typed_mutex_lock_force(&g_console.tx_lock);
  g_host_holds_tx_lock = true;
}

static inline void console_tx_unlock(void)
{
  g_host_holds_tx_lock = false;
  (void)nxmutex_unlock(&g_console.tx_lock);
}
#    define console_tx_self_held() (g_host_holds_tx_lock)
#  else
#    define console_tx_lock()       nxmutex_lock(&g_console.tx_lock)
#    define console_tx_lock_force() os_typed_mutex_lock_force(&g_console.tx_lock)
#    define console_tx_unlock()     ((void)nxmutex_unlock(&g_console.tx_lock))
#    define console_tx_self_held()  nxmutex_is_hold(&g_console.tx_lock)
#  endif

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
         !console_tx_self_held();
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
          g_console.handle, bytes + offset, chunk,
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
  if (console_can_use_typed_tx() && console_tx_lock() >= 0)
    {
      bool ok = console_is_handed_off();
      if (ok)
        {
          (void)console_send_typed_locked((const uint8_t *)buf,
                                          (uint32_t)len, NULL);
        }
      console_tx_unlock();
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
  flags = spin_lock_irqsave(&con->poll_lock);
  poll_notify(con->fds, CONFIG_OS_CONSOLE_MAX_POLLWAITERS, POLLIN);
  spin_unlock_irqrestore(&con->poll_lock, flags);
}

static void console_on_rx_ready(os_console_rx_listener *self)
{
  console_wake_rx_waiters(
      OS_CONTAINER_OF(self, struct os_console_state, rx_listener));
}

static void console_flush_rx_locked(void)
{
  uint32_t got = 0u;

  g_console.rx_len = 0u;
  g_console.rx_offset = 0u;
  g_console.escape = 0u;
  if (console_is_handed_off() &&
      !g_console.rx_disabled && !g_console.rx_blocking_read)
    {
      while (g_console.ops->read(g_console.handle, g_console.rx_buf,
                                 CONSOLE_RX_BUF_BYTES,
                                 OS_DEADLINE_IMMEDIATE, &got).code == OS_OK &&
             got > 0u)
        {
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
  if (g_console.rx_blocking_read || !console_is_handed_off() ||
      g_console.rx_disabled)
    {
      return false;
    }

  res = g_console.ops->read(g_console.handle, g_console.rx_buf,
                            CONSOLE_RX_BUF_BYTES, OS_DEADLINE_IMMEDIATE, &got);
  if (res.code != OS_OK || got == 0u)
    {
      return false;
    }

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
  uint32_t got = 0u;
#  ifdef OS_CONSOLE_HOST_TEST
  uint32_t epoch = atomic_load_explicit(&g_host_session_epoch,
                                        memory_order_acquire);
#  endif
  bool same;
  os_result rres;

  g_console.rx_blocking_read = true;
  (void)nxmutex_unlock(&g_console.rx_lock);
  rres = ops->read(handle, read_buf, CONSOLE_RX_BUF_BYTES,
                   OS_DEADLINE_INFINITE, &got);

  os_typed_mutex_lock_force(&g_console.rx_lock);
  same = console_is_handed_off() &&
         g_console.ops == ops && g_console.handle == handle;
#  ifdef OS_CONSOLE_HOST_TEST
  same = same && atomic_load_explicit(&g_host_session_epoch,
                                      memory_order_acquire) == epoch;
#  endif
  if (same)
    {
      g_console.rx_blocking_read = false;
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
                  ((oflag & OPOST) == 0u || (oflag & ONLCR) != 0u))
                {
                  echo_buf[echo_len++] = '\r';
                }
              echo_buf[echo_len++] = ch;
              if (canonical && ch != '\n' && recvd < buflen)
                {
                  if (console_flush_echo_locked(echo_buf, &echo_len,
                                                NULL, 0u) < 0)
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

  if (g_console.rx_offset < g_console.rx_len)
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
      int ret = console_tx_lock();
      if (ret < 0)
        {
          return (ssize_t)ret;
        }
      if (console_is_handed_off())
        {
          ssize_t out;
          oflag = atomic_load_explicit(&g_console.oflag, memory_order_acquire);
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
                  uint32_t step = (buflen - off) > CONSOLE_TX_BUF_BYTES
                                    ? CONSOLE_TX_BUF_BYTES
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
          console_tx_unlock();
          return out;
        }
      console_tx_unlock();
    }
#endif

  oflag = atomic_load_explicit(&g_console.oflag, memory_order_acquire);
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
              ret = console_tx_lock();
              if (ret < 0)
                {
                  return ret;
                }
              held_tx = true;
              if (console_is_handed_off() && g_console.ops->drain != NULL)
                {
                  (void)g_console.ops->drain(
                      g_console.handle,
                      os_typed_deadline_after_ms(CONSOLE_TX_TIMEOUT_MS));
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
              atomic_store_explicit(&g_console.oflag, in->c_oflag,
                                    memory_order_release);
              (void)nxmutex_unlock(&g_console.rx_lock);
            }
#ifdef CONFIG_OS_CONSOLE
          if (held_tx)
            {
              console_tx_unlock();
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

  flags = spin_lock_irqsave(&g_console.poll_lock);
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
      spin_unlock_irqrestore(&g_console.poll_lock, flags);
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
      spin_unlock_irqrestore(&g_console.poll_lock, flags);
      return -EBUSY;
    }
  spin_unlock_irqrestore(&g_console.poll_lock, flags);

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
  .open = console_open, .close = console_close,
  .read = console_read, .write = console_write,
  .ioctl = console_ioctl, .poll = console_poll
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
        }
    }
}

#if defined(CONFIG_OS_CONSOLE) && \
    (defined(CONFIG_SYSLOG_REGISTER) || defined(OS_CONSOLE_HOST_TEST))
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
  if (console_can_use_typed_tx() && console_tx_lock() >= 0)
    {
      if (console_is_handed_off())
        {
          ssize_t n = console_tx_stream_locked(buf, buflen, 0u, true);
          console_tx_unlock();
          return n;
        }
      console_tx_unlock();
    }

  console_lowputc(buf, buflen, 0u, true);
  return (ssize_t)buflen;
}

#  ifdef CONFIG_SYSLOG_REGISTER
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
#    ifdef CONFIG_SYSLOG_IOCTL
  , .sc_name = "typed-console"
#    endif
#    if defined(CONFIG_SYSLOG_IOCTL) || defined(CONFIG_SYSLOG_CRLF)
  , .sc_state = SYSLOG_CHANNEL_DISABLE_CRLF
#    endif
};
#  endif /* CONFIG_SYSLOG_REGISTER */
#endif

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

  memset(&caps, 0, sizeof(caps));
  res = ops->open_device(dev, &handle, &caps);
  if (res.code != OS_OK)
    {
      goto out;
    }
  if (handle == 0u)
    {
      res = os_plat_res(OS_IO_ERROR);
      goto out;
    }

  if (ops->set_rx_listener != NULL)
    {
      res = ops->set_rx_listener(handle, &g_console.rx_listener);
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
          (void)ops->close(handle,
                           os_typed_deadline_after_ms(CONSOLE_CLOSE_TIMEOUT_MS));
          goto out;
        }
    }

  console_tx_lock_force();
  os_typed_mutex_lock_force(&g_console.rx_lock);
  if (console_is_handed_off())
    {
      (void)nxmutex_unlock(&g_console.rx_lock);
      console_tx_unlock();
      if (rx_has_listener && ops->set_rx_listener != NULL)
        {
          (void)ops->set_rx_listener(handle, NULL);
        }
      (void)ops->close(handle,
                       os_typed_deadline_after_ms(CONSOLE_CLOSE_TIMEOUT_MS));
      goto out;
    }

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
  atomic_store_explicit(&g_console.handed_off, true, memory_order_release);
  (void)nxmutex_unlock(&g_console.rx_lock);
  console_tx_unlock();

#  ifdef CONFIG_SYSLOG_REGISTER
  (void)syslog_channel_register(&g_console_syslog_channel);
#  endif
  console_wake_rx_waiters(&g_console);

out:
#endif
  os_platform_release_console_boot_clock();
  return res;
}

#ifdef OS_CONSOLE_HOST_TEST
#  include "console_host_hooks.h"
#endif
