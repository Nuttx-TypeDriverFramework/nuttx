#ifndef __DRIVERS_TYPED_CONSOLE_HOST_HOOKS_H
#define __DRIVERS_TYPED_CONSOLE_HOST_HOOKS_H

/* Host-only test hooks included strictly when OS_CONSOLE_HOST_TEST is set.
 * Keeps production console.c free of test teardown/capture code while
 * typed_console_transport links console.c directly.
 */

void os_console_host_set_lowputc(void (*fn)(uint8_t ch));
ssize_t os_console_host_syslog_write(const char *buf, size_t buflen);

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
      spin_lock_init(&g_console.poll_lock);
      (void)nxsem_init(&g_console.rx_sem, 0, 0);
      (void)nxsem_set_protocol(&g_console.rx_sem, SEM_PRIO_NONE);
      s_sync_inited = true;
    }

#ifdef CONFIG_OS_CONSOLE
  console_tx_lock_force();
#else
  os_typed_mutex_lock_force(&g_console.tx_lock);
#endif
  os_typed_mutex_lock_force(&g_console.rx_lock);

#ifdef CONFIG_OS_CONSOLE
  (void)atomic_fetch_add_explicit(&g_host_session_epoch, 1u,
                                  memory_order_release);
  if (console_is_handed_off())
    {
      old_ops = g_console.ops;
      old_handle = g_console.handle;
      old_has_listener = g_console.rx_has_listener;
    }
  atomic_store_explicit(&g_console.handed_off, false, memory_order_release);
  g_console.ops = NULL;
  g_console.handle = 0u;
  g_console.rx_len = 0u;
  g_console.rx_offset = 0u;
  g_console.rx_disabled = false;
  g_console.rx_has_listener = false;
  g_console.rx_blocking_read = false;
  memset(g_console.tx_buf, 0, sizeof(g_console.tx_buf));
  memset(g_console.rx_buf, 0, sizeof(g_console.rx_buf));
  memset(g_console.src_span_bits, 0, sizeof(g_console.src_span_bits));
#else
  atomic_store_explicit(&g_console.handed_off, false, memory_order_release);
#endif
  g_console.tc = k_default_termios;
  atomic_store_explicit(&g_console.oflag, k_default_termios.c_oflag,
                        memory_order_release);
  g_console.escape = 0u;
  g_console.early_registered = false;
  atomic_store_explicit(&g_host_lowputc, NULL, memory_order_release);

  flags = spin_lock_irqsave(&g_console.poll_lock);
  memset(g_console.fds, 0, sizeof(g_console.fds));
  spin_unlock_irqrestore(&g_console.poll_lock, flags);

  while (nxsem_trywait(&g_console.rx_sem) == 0)
    {
    }
  (void)nxmutex_unlock(&g_console.rx_lock);

#ifdef CONFIG_OS_CONSOLE
  console_tx_unlock();
  if (old_ops != NULL && old_handle != 0u)
    {
      if (old_has_listener && old_ops->set_rx_listener != NULL)
        {
          (void)old_ops->set_rx_listener(old_handle, NULL);
        }
      if (old_ops->close != NULL)
        {
          (void)old_ops->close(
              old_handle,
              os_typed_deadline_after_ms(CONSOLE_CLOSE_TIMEOUT_MS));
        }
      while (nxsem_trywait(&g_console.rx_sem) == 0)
        {
        }
    }
#else
  (void)nxmutex_unlock(&g_console.tx_lock);
#endif
}

const struct file_operations *os_console_host_fops(void)
{
  return &g_console_fops;
}

void os_console_host_set_lowputc(void (*fn)(uint8_t ch))
{
  atomic_store_explicit(&g_host_lowputc, fn, memory_order_release);
}

ssize_t os_console_host_syslog_write(const char *buf, size_t buflen)
{
#ifdef CONFIG_OS_CONSOLE
  return console_syslog_write_bytes(buf, buflen);
#else
  (void)buf;
  (void)buflen;
  return -ENODEV;
#endif
}

#endif /* __DRIVERS_TYPED_CONSOLE_HOST_HOOKS_H */
