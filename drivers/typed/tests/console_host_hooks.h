#ifndef __DRIVERS_TYPED_TESTS_CONSOLE_HOST_HOOKS_H
#define __DRIVERS_TYPED_TESTS_CONSOLE_HOST_HOOKS_H

/* Host-only test hooks compiled strictly through tests/console_host_tu.c so
 * production console.c contains zero host-test scaffolding.
 */

#include <drivers/typed/tests/console_host_api.h>

typedef void (*console_host_lowputc_fn)(uint8_t ch);

static console_host_lowputc_fn g_host_lowputc;
static FAR syslog_channel_t *g_host_syslog_channel;

int up_putc(int ch)
{
  console_host_lowputc_fn fn =
    __atomic_load_n(&g_host_lowputc, __ATOMIC_ACQUIRE);

  if (fn != NULL)
    {
      fn((uint8_t)ch);
    }
  return ch;
}

int syslog_channel_register(FAR syslog_channel_t *channel)
{
  __atomic_store_n(&g_host_syslog_channel, channel, __ATOMIC_RELEASE);
  return 0;
}

int syslog_channel_unregister(FAR syslog_channel_t *channel)
{
  FAR syslog_channel_t *expected = channel;
  (void)__atomic_compare_exchange_n(&g_host_syslog_channel, &expected, NULL,
                                    false, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED);
  return 0;
}

void os_console_host_set_lowputc(void (*fn)(uint8_t ch))
{
  __atomic_store_n(&g_host_lowputc, fn, __ATOMIC_RELEASE);
}

void os_console_host_reset(void)
{
  static const struct termios k_default_termios = CONSOLE_DEFAULT_TERMIOS;
  static bool s_sync_inited;
#ifdef CONFIG_OS_CONSOLE
  const os_console_transport_ops *old_ops = NULL;
  uint32_t old_handle = 0u;
  bool old_has_listener = false;
#endif
  irqstate_t flags;

  /* Initialize locks/sem once; never destroy or memset live primitives. */
  if (!s_sync_inited)
    {
      (void)nxmutex_init(&g_console.tx_lock);
      (void)nxmutex_init(&g_console.rx_lock);
      spin_lock_init(&g_console.lowputc_lock);
      (void)nxsem_init(&g_console.rx_sem, 0, 0);
      (void)nxsem_set_protocol(&g_console.rx_sem, SEM_PRIO_NONE);
      s_sync_inited = true;
    }

  os_typed_mutex_lock_force(&g_console.tx_lock);
  os_typed_mutex_lock_force(&g_console.rx_lock);

#ifdef CONFIG_OS_CONSOLE
  g_console.session_epoch++;
  if (console_is_handed_off())
    {
      old_ops = g_console.ops;
      old_handle = g_console.handle;
      old_has_listener = g_console.rx_has_listener;
    }
  __atomic_store_n(&g_console.handed_off, false, __ATOMIC_RELEASE);
  __atomic_store_n(&g_console.handoff_in_progress, false, __ATOMIC_RELEASE);
  g_console.ops = NULL;
  g_console.handle = 0u;
  g_console.rx_len = 0u;
  g_console.rx_offset = 0u;
  g_console.rx_disabled = false;
  g_console.rx_has_listener = false;
  g_console.rx_blocking_read = false;
  g_console.rx_maybe_more = false;
  memset(g_console.tx_buf, 0, sizeof(g_console.tx_buf));
  memset(g_console.rx_buf, 0, sizeof(g_console.rx_buf));
  memset(g_console.src_span_bits, 0, sizeof(g_console.src_span_bits));
#else
  __atomic_store_n(&g_console.handed_off, false, __ATOMIC_RELEASE);
#endif
  g_console.tc = k_default_termios;
  __atomic_store_n(&g_console.oflag, k_default_termios.c_oflag,
                   __ATOMIC_RELEASE);
  flags = spin_lock_irqsave(&g_console.lowputc_lock);
  g_console.escape = 0u;
  spin_unlock_irqrestore(&g_console.lowputc_lock, flags);
  g_console.early_registered = false;
  os_console_host_set_lowputc(NULL);
  __atomic_store_n(&g_host_syslog_channel, NULL, __ATOMIC_RELEASE);

  flags = enter_critical_section();
  memset(g_console.fds, 0, sizeof(g_console.fds));
  leave_critical_section(flags);

  while (nxsem_trywait(&g_console.rx_sem) == 0)
    {
    }
  (void)nxmutex_unlock(&g_console.rx_lock);
  (void)nxmutex_unlock(&g_console.tx_lock);

#ifdef CONFIG_OS_CONSOLE
  if (old_ops != NULL && old_handle != 0u)
    {
      if (old_has_listener && old_ops->set_rx_listener != NULL)
        {
          (void)old_ops->set_rx_listener(&g_console.transport_ctx, old_handle,
                                         NULL);
        }
      if (old_ops->close != NULL)
        {
          (void)old_ops->close(
            &g_console.transport_ctx, old_handle,
            os_typed_deadline_after_ms(CONSOLE_CLOSE_TIMEOUT_MS));
        }
      while (nxsem_trywait(&g_console.rx_sem) == 0)
        {
        }
    }
  memset(&g_console.transport_ctx, 0, sizeof(g_console.transport_ctx));
#endif
}

const struct file_operations *os_console_host_fops(void)
{
  return &g_console_fops;
}

ssize_t os_console_host_syslog_write(const char *buf, size_t buflen)
{
#if defined(CONFIG_OS_CONSOLE) && defined(CONFIG_SYSLOG_REGISTER)
  FAR syslog_channel_t *ch =
    __atomic_load_n(&g_host_syslog_channel, __ATOMIC_ACQUIRE);

  if (ch != NULL && ch->sc_ops != NULL && ch->sc_ops->sc_write != NULL)
    {
      return ch->sc_ops->sc_write(ch, buf, buflen);
    }
  return console_syslog_write_bytes(buf, buflen);
#else
  (void)buf;
  (void)buflen;
  return -ENODEV;
#endif
}

bool os_console_host_syslog_registered(void)
{
  return __atomic_load_n(&g_host_syslog_channel, __ATOMIC_ACQUIRE) != NULL;
}

#endif /* __DRIVERS_TYPED_TESTS_CONSOLE_HOST_HOOKS_H */
