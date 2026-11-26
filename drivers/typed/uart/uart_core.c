#include "drivers/typed/uart/uart_internal.h"

#include <string.h>

const os_interface_id OS_INTERFACE_UART =
{
  {
    0x6e, 0x75, 0x74, 0x74, 0x78, 0x2e, 0x74, 0x79,
    0x70, 0x65, 0x64, 0x00, 0x00, 0x00, 0x00, 0x04
  }
};

static spinlock_t g_uart_reg_lock = SP_UNLOCKED;
static struct os_uart_port g_uart_ports[OS_CFG_UARTS_COUNT];

static void uart_drain_sem_tokens(sem_t *sem)
{
  while (nxsem_trywait(sem) == 0)
    {
    }
}

static os_result uart_sys_reset(const struct os_platform_boot_desc *boot)
{
  irqstate_t flags;
  uint32_t i;

  (void)boot;
  for (i = 0u; i < OS_CFG_UARTS_COUNT; i++)
    {
      if (g_uart_ports[i].in_use)
        {
          (void)nxsem_destroy(&g_uart_ports[i].rx_sem);
          (void)nxsem_destroy(&g_uart_ports[i].drain_sem);
        }
    }

  flags = spin_lock_irqsave(&g_uart_reg_lock);
  memset(g_uart_ports, 0, sizeof(g_uart_ports));
  spin_unlock_irqrestore(&g_uart_reg_lock, flags);
  return OS_RESULT_OK;
}
OS_SYS_INIT(os_uart_core_reset, uart_sys_reset, OS_INIT_LEVEL_SOC_CORE, 00);

struct os_uart_port *uart_find_port(os_device_id device_id)
{
  uint32_t i;
  if (device_id == 0u)
    {
      return NULL;
    }

  for (i = 0u; i < OS_CFG_UARTS_COUNT; i++)
    {
      if (g_uart_ports[i].in_use && g_uart_ports[i].device_id == device_id)
        {
          return &g_uart_ports[i];
        }
    }

  return NULL;
}

os_result uart_resolve_session(os_uart_session *uart,
                               struct os_session_core **out_session,
                               struct os_uart_port **out_port)
{
  void *ctx = NULL;
  os_result res = os_typed_handle_resolve(uart, (uint16_t)OS_FAMILY_UART,
                                          out_session, &ctx);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (ctx == NULL)
    {
      return uart_res(OS_UNAVAILABLE);
    }

  if (out_port != NULL)
    {
      *out_port = ctx;
    }

  return OS_RESULT_OK;
}

static void uart_sub_deliver(void *user_cb, void *user_ctx,
                             const void *event_bytes)
{
  os_uart_callback cb = (os_uart_callback)user_cb;
  if (cb != NULL)
    {
      cb(user_ctx, (const os_uart_event *)event_bytes);
    }
}

void uart_publish_event(struct os_uart_port *port, const os_uart_event *ev)
{
  struct os_session_core *session;
  irqstate_t flags;

  if (port == NULL || ev == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&port->lock);
  session = port->session;
  spin_unlock_irqrestore(&port->lock, flags);

  if (session != NULL)
    {
      os_typed_subscription_publish(session, uart_event_bit(ev->kind),
                                    ev, sizeof(*ev));
    }
}

void uart_set_state(struct os_uart_port *port, uint32_t new_state)
{
  os_uart_event ev;
  irqstate_t flags = spin_lock_irqsave(&port->lock);
  bool changed = port->state.state != new_state;

  port->state.state = new_state;
  memset(&ev, 0, sizeof(ev));
  ev.kind = OS_UART_EVENT_STATE;
  ev.data.state = port->state;
  spin_unlock_irqrestore(&port->lock, flags);

  if (changed)
    {
      uart_publish_event(port, &ev);
    }
}

static bool validate_line_config(const os_uart_capabilities *caps,
                                 const os_uart_config *cfg)
{
  if (cfg == NULL)
    {
      return false;
    }

  if (cfg->baudrate < caps->baudrate_min || cfg->baudrate > caps->baudrate_max)
    {
      return false;
    }

  if (cfg->data_bits < 5u || cfg->data_bits > 9u ||
      (caps->data_bits_mask & (UINT32_C(1) << cfg->data_bits)) == 0u)
    {
      return false;
    }

  if (cfg->parity > OS_UART_PARITY_ODD)
    {
      return false;
    }

  if (cfg->stop_half_bits != 2u && cfg->stop_half_bits != 3u &&
      cfg->stop_half_bits != 4u)
    {
      return false;
    }

  if (cfg->flow_control > OS_UART_FLOW_RTS_CTS ||
      (cfg->flow_control == OS_UART_FLOW_RTS_CTS &&
       (caps->flags & OS_UART_CAP_RTS_CTS) == 0u))
    {
      return false;
    }

  if (cfg->rs485_mode > OS_UART_RS485_HALF_DUPLEX ||
      (cfg->rs485_mode == OS_UART_RS485_HALF_DUPLEX &&
       (caps->flags & OS_UART_CAP_RS485) == 0u))
    {
      return false;
    }

  if (cfg->rs485_mode == OS_UART_RS485_OFF &&
      (cfg->de_assert_ns != 0u || cfg->de_release_ns != 0u))
    {
      return false;
    }

  if (cfg->rx_idle_us != 0u && (caps->flags & OS_UART_CAP_IDLE_DETECT) == 0u)
    {
      return false;
    }

  return true;
}

static os_result setup_port_buffers(struct os_uart_port *port,
                                    const os_uart_open_options *opts)
{
  const os_uart_port_config *port_cfg = uart_port_cfg(port->dev);
  const os_cfg_uart_capacity *cap_cfg = port_cfg != NULL ?
                                        &port_cfg->capacity : NULL;
  uint32_t max_ring = cap_cfg != NULL && cap_cfg->rx_ring_bytes != 0u ?
                      cap_cfg->rx_ring_bytes : OS_CFG_UART_RX_POOL_BYTES;
  uint32_t max_chunks = cap_cfg != NULL && cap_cfg->rx_chunk_slots != 0u ?
                        cap_cfg->rx_chunk_slots : OS_CFG_UART_MAX_CHUNKS;
  uint32_t ring_bytes;
  uint32_t chunk_bytes;
  uint32_t chunk_count;
  uint32_t i;

  if (max_ring > OS_CFG_UART_RX_POOL_BYTES)
    {
      max_ring = OS_CFG_UART_RX_POOL_BYTES;
    }

  if (max_chunks > OS_CFG_UART_MAX_CHUNKS)
    {
      max_chunks = OS_CFG_UART_MAX_CHUNKS;
    }

  ring_bytes = opts != NULL && opts->rx_ring_bytes != 0u ?
               opts->rx_ring_bytes : max_ring;
  chunk_bytes = opts != NULL && opts->rx_chunk_bytes != 0u ?
                opts->rx_chunk_bytes :
                (cap_cfg != NULL && cap_cfg->rx_chunk_bytes != 0u ?
                 cap_cfg->rx_chunk_bytes : 256u);

  if (chunk_bytes == 0u || ring_bytes < chunk_bytes ||
      ring_bytes > OS_CFG_UART_RX_POOL_BYTES ||
      ring_bytes > port->caps.rx_ring_max_bytes ||
      chunk_bytes > port->caps.rx_chunk_max_bytes)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  /* Keep RX DMA chunks 64B-aligned when using RX DMA on cached windows */
  if (uart_rx_mode(port->dev) == OS_TRANSPORT_MODE_DMA &&
      (chunk_bytes % 64u) != 0u && chunk_bytes >= 64u)
    {
      chunk_bytes = (chunk_bytes / 64u) * 64u;
    }

  chunk_count = ring_bytes / chunk_bytes;
  if (chunk_count > max_chunks)
    {
      chunk_count = max_chunks;
    }

  if (chunk_count < 2u)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  port->chunk_count = chunk_count;
  port->chunk_bytes = chunk_bytes;
  port->tx_quota = cap_cfg != NULL && cap_cfg->tx_request_quota != 0u &&
                   cap_cfg->tx_request_quota <= OS_CFG_UART_MAX_TX_REQUESTS ?
                   cap_cfg->tx_request_quota : OS_CFG_UART_MAX_TX_REQUESTS;
  if (port->tx_quota > port->caps.max_requests)
    {
      port->tx_quota = port->caps.max_requests;
    }

  port->tx_copy_quota = cap_cfg != NULL && cap_cfg->tx_copy_bytes != 0u &&
                        cap_cfg->tx_copy_bytes <= OS_CFG_UART_TX_COPY_BYTES ?
                        cap_cfg->tx_copy_bytes : OS_CFG_UART_TX_COPY_BYTES;

  memset(&port->profile, 0, sizeof(port->profile));
  if (opts != NULL)
    {
      port->profile = opts->rx_profile;
    }

  if (port->profile.mode == OS_UART_RX_RAW_CHUNK)
    {
      if (port->profile.delimiter != OS_UART_DELIMITER_NONE ||
          port->profile.max_packet_bytes != 0u ||
          port->profile.packet_pool_count != 0u)
        {
          return uart_res(OS_INVALID_ARGUMENT);
        }

      port->packet_count = 0u;
      port->packet_stride = 0u;
    }
  else if (port->profile.mode == OS_UART_RX_DELIMITED_PACKET)
    {
      uint32_t pcount = port->profile.packet_pool_count;
      uint32_t pmax = port->profile.max_packet_bytes;

      if (port->profile.delimiter < OS_UART_DELIMITER_CR ||
          port->profile.delimiter > OS_UART_DELIMITER_CRLF ||
          pcount == 0u || pmax == 0u ||
          pcount > OS_CFG_UART_MAX_PACKETS ||
          pcount > port->caps.packet_pool_max_count ||
          pmax > port->caps.max_packet_bytes ||
          (uint64_t)pcount * (uint64_t)pmax >
              (uint64_t)OS_CFG_UART_PACKET_POOL_BYTES)
        {
          return uart_res(OS_INVALID_ARGUMENT);
        }

      port->packet_count = pcount;
      port->packet_stride = pmax;
      for (i = 0u; i < pcount; i++)
        {
          port->packets[i].payload = port->packet_bytes + i * pmax;
          port->packets[i].capacity = pmax;
          port->packets[i].owner = UART_SLOT_FREE;
        }
    }
  else
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  port->asm_state.slot = UINT32_MAX;
  return OS_RESULT_OK;
}

static void uart_release_session_dma(struct os_uart_port *port)
{
#ifdef CONFIG_OS_DMA
  const os_dma_link_desc *rx_dma = uart_rx_dma_link(port->dev);
  const os_dma_link_desc *tx_dma = uart_tx_dma_link(port->dev);

  if (port->rx_dma_token != NULL)
    {
      if (rx_dma != NULL)
        {
          (void)os_dma_channel_release(rx_dma->provider_device_id,
                                       port->rx_dma_token);
        }

      port->rx_dma_token = NULL;
    }

  if (port->tx_dma_token != NULL)
    {
      if (tx_dma != NULL)
        {
          (void)os_dma_channel_release(tx_dma->provider_device_id,
                                       port->tx_dma_token);
        }

      port->tx_dma_token = NULL;
    }
#else
  (void)port;
#endif
}

static os_result uart_reserve_session_dma(struct os_uart_port *port)
{
  uint8_t rx_mode = uart_rx_mode(port->dev);
  uint8_t tx_mode = uart_tx_mode(port->dev);

  if (rx_mode != OS_TRANSPORT_MODE_DMA && tx_mode != OS_TRANSPORT_MODE_DMA)
    {
      return OS_RESULT_OK;
    }

#ifdef CONFIG_OS_DMA
  if (rx_mode == OS_TRANSPORT_MODE_DMA)
    {
      const os_dma_link_desc *rx_dma = uart_rx_dma_link(port->dev);
      os_result res;
      if (rx_dma == NULL)
        {
          return uart_res(OS_CONFIG_CONFLICT);
        }

      res = os_dma_channel_reserve(rx_dma, &port->rx_dma_token);
      if (res.code != OS_OK)
        {
          return res;
        }
    }

  if (tx_mode == OS_TRANSPORT_MODE_DMA)
    {
      const os_dma_link_desc *tx_dma = uart_tx_dma_link(port->dev);
      os_result res;
      if (tx_dma == NULL)
        {
          uart_release_session_dma(port);
          return uart_res(OS_CONFIG_CONFLICT);
        }

      res = os_dma_channel_reserve(tx_dma, &port->tx_dma_token);
      if (res.code != OS_OK)
        {
          uart_release_session_dma(port);
          return res;
        }
    }

  return OS_RESULT_OK;
#else
  return uart_res(OS_UNSUPPORTED);
#endif
}

static os_result uart_family_open(struct os_session_core *session,
                                  const void *open_opts)
{
  struct os_uart_port *port = NULL;
  const os_uart_port_config *port_cfg;
  const os_uart_default_options *defaults;
  const os_uart_open_options *eff_open = open_opts;
  os_result res;

  port = uart_find_port(os_typed_session_device_id(session));
  if (port == NULL)
    {
      return uart_res(OS_NOT_FOUND);
    }

  port_cfg = uart_port_cfg(port->dev);
  defaults = port_cfg != NULL ? &port_cfg->defaults : NULL;
  if (eff_open == NULL && defaults != NULL)
    {
      eff_open = &defaults->open;
    }

  res = port->ops->describe(port->backend_ctx, &port->caps);
  if (res.code != OS_OK)
    {
      return res;
    }

  memset(port->chunks, 0, sizeof(port->chunks));
  memset(port->packets, 0, sizeof(port->packets));
  memset(&port->asm_state, 0, sizeof(port->asm_state));
  memset(port->transfers, 0, sizeof(port->transfers));
  memset(&port->state, 0, sizeof(port->state));
  memset(&port->config, 0, sizeof(port->config));

  port->tx_head = NULL;
  port->tx_tail = NULL;
  port->tx_used = 0u;
  port->tx_copy_used = 0u;
  port->tx_active = false;
  port->rs485_tx_wait = false;
  port->rx_active = false;
  port->rx_starting = false;
  port->rx_quiesced = true;
  port->rx_stop_requested = false;
  port->rx_stop_sent = false;
  port->rx_final_seen = false;
  port->rx_dma_token = NULL;
  port->tx_dma_token = NULL;
  port->configuring = false;
  port->configured = false;
  port->closing = false;

  res = setup_port_buffers(port, eff_open);
  if (res.code != OS_OK)
    {
      return res;
    }

  res = uart_reserve_session_dma(port);
  if (res.code != OS_OK)
    {
      return res;
    }

  uart_drain_sem_tokens(&port->rx_sem);
  uart_drain_sem_tokens(&port->drain_sem);
  port->session = session;
  port->opened = true;
  port->state.state = OS_UART_STATE_READY;

  if (defaults != NULL && defaults->initial_line.baudrate != 0u)
    {
      os_uart_config actual;
      if (!validate_line_config(&port->caps, &defaults->initial_line))
        {
          uart_release_session_dma(port);
          port->opened = false;
          port->session = NULL;
          return uart_res(OS_CONFIG_CONFLICT);
        }

      memset(&actual, 0, sizeof(actual));
      res = port->ops->configure(port->backend_ctx, &defaults->initial_line,
                                 &actual);
      if (res.code != OS_OK)
        {
          uart_release_session_dma(port);
          port->opened = false;
          port->session = NULL;
          return res;
        }

      port->config = actual;
      port->configured = true;
      port->state.actual_baudrate = actual.baudrate;
      port->state.config_generation = 1u;
      res = uart_rx_start(port);
      if (res.code != OS_OK)
        {
          (void)port->ops->shutdown(port->backend_ctx);
          uart_release_session_dma(port);
          port->configured = false;
          port->opened = false;
          port->session = NULL;
          return res;
        }
    }

  return OS_RESULT_OK;
}

static void uart_family_request_close(struct os_session_core *session)
{
  struct os_uart_port *port = uart_find_port(os_typed_session_device_id(session));
  irqstate_t flags;

  if (port == NULL)
    {
      return;
    }

  flags = spin_lock_irqsave(&port->lock);
  port->closing = true;
  port->state.state = OS_UART_STATE_CLOSING;
  spin_unlock_irqrestore(&port->lock, flags);

  uart_rx_request_stop(port);
  nxsem_post(&port->rx_sem);
  nxsem_post(&port->drain_sem);
  (void)os_typed_session_schedule_producer(session);
}

static bool uart_family_can_finalize_close(struct os_session_core *session)
{
  struct os_uart_port *port = uart_find_port(os_typed_session_device_id(session));
  irqstate_t flags;
  bool ready;

  if (port == NULL)
    {
      return true;
    }

  flags = spin_lock_irqsave(&port->lock);
  ready = !port->configuring && !port->rx_starting && !port->rx_active &&
          port->rx_quiesced && port->rx_preparing_count == 0u &&
          !port->tx_active && port->tx_head == NULL;
  spin_unlock_irqrestore(&port->lock, flags);
  return ready;
}

static void uart_family_finalize_close(struct os_session_core *session)
{
  struct os_uart_port *port = uart_find_port(os_typed_session_device_id(session));
  irqstate_t flags;

  if (port == NULL)
    {
      return;
    }

  uart_rx_cleanup_all(port);
  (void)port->ops->shutdown(port->backend_ctx);
  uart_release_session_dma(port);

  flags = spin_lock_irqsave(&port->lock);
  port->opened = false;
  port->configured = false;
  port->closing = false;
  port->session = NULL;
  spin_unlock_irqrestore(&port->lock, flags);
}

static const os_family_backend_ops k_uart_family_ops =
{
  .open = uart_family_open,
  .request_close = uart_family_request_close,
  .can_finalize_close = uart_family_can_finalize_close,
  .finalize_close = uart_family_finalize_close,
  .pump_producer = uart_rx_pump
};

os_result os_uart_backend_register(os_device_id device_id,
                                   const os_uart_backend_ops *ops,
                                   void *context)
{
  const os_device_boot_desc *dev;
  os_uart_capabilities caps;
  struct os_uart_port *port = NULL;
  irqstate_t flags;
  os_result res;
  uint32_t i;

  if (device_id == 0u || ops == NULL ||
      ops->describe == NULL || ops->configure == NULL ||
      ops->start_tx == NULL || ops->request_stop_tx == NULL ||
      ops->start_rx == NULL || ops->request_stop_rx == NULL ||
      ops->shutdown == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  dev = os_platform_find_device(device_id);
  if (dev == NULL || dev->family_id != OS_FAMILY_UART)
    {
      return uart_res(OS_CONFIG_CONFLICT);
    }

  memset(&caps, 0, sizeof(caps));
  res = ops->describe(context, &caps);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (caps.baudrate_min == 0u || caps.baudrate_max < caps.baudrate_min ||
      caps.data_bits_mask == 0u || caps.rx_ring_max_bytes == 0u ||
      caps.rx_chunk_max_bytes == 0u || caps.max_tx_bytes == 0u ||
      caps.max_requests == 0u)
    {
      return uart_res(OS_CONFIG_CONFLICT);
    }

  flags = spin_lock_irqsave(&g_uart_reg_lock);
  for (i = 0u; i < OS_CFG_UARTS_COUNT; i++)
    {
      if (g_uart_ports[i].in_use && g_uart_ports[i].device_id == device_id)
        {
          spin_unlock_irqrestore(&g_uart_reg_lock, flags);
          return uart_res(OS_ALREADY_EXISTS);
        }

      if (!g_uart_ports[i].in_use && port == NULL)
        {
          port = &g_uart_ports[i];
        }
    }

  if (port == NULL)
    {
      spin_unlock_irqrestore(&g_uart_reg_lock, flags);
      return uart_res(OS_NO_MEMORY);
    }

  memset(port, 0, sizeof(*port));
  port->lock = (spinlock_t)SP_UNLOCKED;
  port->device_id = device_id;
  port->dev = dev;
  port->ops = ops;
  port->backend_ctx = context;
  port->caps = caps;
  port->in_use = true;
  spin_unlock_irqrestore(&g_uart_reg_lock, flags);

  (void)nxsem_init(&port->rx_sem, 0, 0);
  (void)nxsem_init(&port->drain_sem, 0, 0);

  res = os_typed_family_register(device_id, OS_FAMILY_UART, &OS_INTERFACE_UART,
                                 &k_uart_family_ops, port);
  if (res.code != OS_OK)
    {
      (void)nxsem_destroy(&port->rx_sem);
      (void)nxsem_destroy(&port->drain_sem);
      flags = spin_lock_irqsave(&g_uart_reg_lock);
      memset(port, 0, sizeof(*port));
      spin_unlock_irqrestore(&g_uart_reg_lock, flags);
    }

  return res;
}

/* Public UART session & control-plane APIs */

os_result os_uart_open(const char *path, const os_uart_open_options *options,
                       os_uart_session **out)
{
  uint32_t flags = options != NULL && options->flags != 0u ?
                   options->flags : OS_OPEN_CONFIG_OWNER;
  return os_typed_family_open_handle(path, OS_FAMILY_UART, flags,
                                     OS_DEADLINE_INFINITE, options,
                                     (uint16_t)OS_FAMILY_UART, (void **)out);
}

os_result os_uart_close(os_uart_session *uart, os_deadline deadline)
{
  return os_typed_handle_close(uart, (uint16_t)OS_FAMILY_UART, deadline);
}

os_result os_uart_retain(os_uart_session *uart)
{
  return os_typed_handle_retain(uart, (uint16_t)OS_FAMILY_UART);
}

os_result os_uart_release(os_uart_session *uart)
{
  return os_typed_handle_release(uart, (uint16_t)OS_FAMILY_UART);
}

os_result os_uart_get_session_id(os_uart_session *uart, os_session_id *out)
{
  struct os_session_core *session = NULL;
  os_result res;

  if (out == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  res = uart_resolve_session(uart, &session, NULL);
  if (res.code != OS_OK)
    {
      return res;
    }

  *out = os_typed_session_id(session);
  return OS_RESULT_OK;
}

os_result os_uart_configure(os_uart_session *owner,
                            const os_uart_config *config)
{
  struct os_session_core *session = NULL;
  struct os_uart_port *port = NULL;
  os_uart_config prev_cfg;
  os_uart_config actual;
  irqstate_t flags;
  os_result res;
  bool was_configured;

  if (up_interrupt_context() || os_typed_in_dispatcher() ||
      os_typed_in_engine())
    {
      return uart_res(OS_INVALID_CONTEXT);
    }

  res = uart_resolve_session(owner, &session, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  if ((os_typed_session_open_flags(session) & OS_OPEN_CONFIG_OWNER) == 0u)
    {
      return uart_res(OS_PERMISSION_DENIED);
    }

  if (!validate_line_config(&port->caps, config))
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&port->lock);
  if (port->closing || port->configuring || port->tx_active ||
      port->tx_head != NULL || port->state.state == OS_UART_STATE_UNAVAILABLE)
    {
      spin_unlock_irqrestore(&port->lock, flags);
      return uart_res(OS_BUSY);
    }

  was_configured = port->configured;
  prev_cfg = port->config;
  port->configuring = true;
  spin_unlock_irqrestore(&port->lock, flags);

  res = uart_rx_stop_and_wait(port, OS_DEADLINE_INFINITE);
  if (res.code != OS_OK)
    {
      flags = spin_lock_irqsave(&port->lock);
      port->configuring = false;
      spin_unlock_irqrestore(&port->lock, flags);
      os_typed_session_notify_close_progress(session);
      return res;
    }

  flags = spin_lock_irqsave(&port->lock);
  if (port->closing)
    {
      port->configuring = false;
      spin_unlock_irqrestore(&port->lock, flags);
      os_typed_session_notify_close_progress(session);
      return uart_res(OS_BUSY);
    }

  spin_unlock_irqrestore(&port->lock, flags);

  memset(&actual, 0, sizeof(actual));
  res = port->ops->configure(port->backend_ctx, config, &actual);
  if (res.code != OS_OK)
    {
      bool closing_now;
      flags = spin_lock_irqsave(&port->lock);
      closing_now = port->closing;
      spin_unlock_irqrestore(&port->lock, flags);

      if (!closing_now && was_configured)
        {
          os_uart_config restored;
          memset(&restored, 0, sizeof(restored));
          if (port->ops->configure(port->backend_ctx, &prev_cfg,
                                   &restored).code == OS_OK)
            {
              bool restart_rx;
              flags = spin_lock_irqsave(&port->lock);
              port->config = restored;
              port->state.actual_baudrate = restored.baudrate;
              port->configuring = false;
              restart_rx = port->opened && !port->closing;
              spin_unlock_irqrestore(&port->lock, flags);
              os_typed_session_notify_close_progress(session);
              if (restart_rx)
                {
                  (void)uart_rx_start(port);
                }

              return res;
            }

          flags = spin_lock_irqsave(&port->lock);
          closing_now = !port->opened || port->closing;
          spin_unlock_irqrestore(&port->lock, flags);
          if (!closing_now)
            {
              uart_set_state(port, OS_UART_STATE_UNAVAILABLE);
            }
        }

      flags = spin_lock_irqsave(&port->lock);
      port->configuring = false;
      spin_unlock_irqrestore(&port->lock, flags);
      os_typed_session_notify_close_progress(session);
      return res;
    }

  flags = spin_lock_irqsave(&port->lock);
  if (!port->opened || port->closing)
    {
      port->configuring = false;
      spin_unlock_irqrestore(&port->lock, flags);
      os_typed_session_notify_close_progress(session);
      return uart_res(OS_BUSY);
    }

  {
    os_uart_event state_ev;

    port->config = actual;
    port->configured = true;
    port->configuring = false;
    port->state.actual_baudrate = actual.baudrate;
    port->state.config_generation++;
    if (port->state.config_generation == 0u)
      {
        port->state.config_generation = 1u;
      }

    port->state.state = OS_UART_STATE_READY;
    memset(&state_ev, 0, sizeof(state_ev));
    state_ev.kind = OS_UART_EVENT_STATE;
    state_ev.data.state = port->state;
    spin_unlock_irqrestore(&port->lock, flags);

    os_typed_session_notify_close_progress(session);
    os_typed_subscription_publish(session,
                                  uart_event_bit(OS_UART_EVENT_STATE),
                                  &state_ev, sizeof(state_ev));
  }

  res = uart_rx_start(port);
  if (res.code != OS_OK)
    {
      bool mark_unavail;
      flags = spin_lock_irqsave(&port->lock);
      mark_unavail = port->opened && !port->closing;
      spin_unlock_irqrestore(&port->lock, flags);
      if (mark_unavail)
        {
          uart_set_state(port, OS_UART_STATE_UNAVAILABLE);
        }

      return res;
    }

  return OS_RESULT_OK;
}

os_result os_uart_drain(os_uart_session *uart, os_deadline deadline)
{
  struct os_session_core *session = NULL;
  struct os_uart_port *port = NULL;
  os_result res;

  if (up_interrupt_context() || os_typed_in_dispatcher() ||
      os_typed_in_engine())
    {
      return uart_res(OS_INVALID_CONTEXT);
    }

  res = uart_resolve_session(uart, &session, &port);
  if (res.code != OS_OK)
    {
      return res;
    }

  for (;;)
    {
      irqstate_t flags = spin_lock_irqsave(&port->lock);
      bool empty = !port->tx_active && port->tx_head == NULL;
      bool closing = port->closing;
      spin_unlock_irqrestore(&port->lock, flags);

      if (empty)
        {
          return OS_RESULT_OK;
        }

      if (closing)
        {
          return uart_res(OS_UNAVAILABLE);
        }

      res = os_typed_wait_sem(&port->drain_sem, deadline);
      if (res.code != OS_OK)
        {
          return res;
        }
    }
}

os_result os_uart_get_capabilities(os_uart_session *uart,
                                   os_uart_capabilities *out)
{
  struct os_uart_port *port = NULL;
  os_result res;

  if (out == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  res = uart_resolve_session(uart, NULL, &port);
  if (res.code == OS_OK)
    {
      *out = port->caps;
    }

  return res;
}

os_result os_uart_get_rx_profile(os_uart_session *uart,
                                 os_uart_rx_profile *out)
{
  struct os_uart_port *port = NULL;
  os_result res;

  if (out == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  res = uart_resolve_session(uart, NULL, &port);
  if (res.code == OS_OK)
    {
      irqstate_t flags = spin_lock_irqsave(&port->lock);
      *out = port->profile;
      spin_unlock_irqrestore(&port->lock, flags);
    }

  return res;
}

os_result os_uart_get_state(os_uart_session *uart, os_uart_state *out)
{
  struct os_uart_port *port = NULL;
  os_result res;

  if (out == NULL)
    {
      return uart_res(OS_INVALID_ARGUMENT);
    }

  res = uart_resolve_session(uart, NULL, &port);
  if (res.code == OS_OK)
    {
      irqstate_t flags = spin_lock_irqsave(&port->lock);
      *out = port->state;
      spin_unlock_irqrestore(&port->lock, flags);
    }

  return res;
}

os_result os_uart_subscribe(os_uart_session *uart, uint32_t mask,
                            os_uart_callback callback, void *context,
                            os_subscription **out)
{
  struct os_session_core *session = NULL;
  uint32_t valid_mask = (OS_UART_EVENT_BIT(OS_UART_EVENT_RX_DISCARD) << 1u) - 1u;
  os_result res;

  if ((mask & ~valid_mask) != 0u)
    {
      if (out != NULL)
        {
          *out = NULL;
        }

      return uart_res(OS_INVALID_ARGUMENT);
    }

  res = uart_resolve_session(uart, &session, NULL);
  if (res.code != OS_OK)
    {
      if (out != NULL)
        {
          *out = NULL;
        }

      return res;
    }

  return os_typed_subscription_create(session, mask, uart_sub_deliver,
                                      (void *)callback, context, out);
}
