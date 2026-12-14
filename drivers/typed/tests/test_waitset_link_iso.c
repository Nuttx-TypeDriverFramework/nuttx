/* WS-T12: Partial-family link isolation test.
 * Links ONLY core.c + waitset.c + platform/{dtb_decode,boot,dma_*}.c + uart.c + timer.c
 * (explicitly EXCLUDING all other 15 event-producing family .c files),
 * while including <nuttx/typed/waitset_adapters.h> in full to prove
 * zero undefined symbols and zero compiler warnings from unused families.
 */

#define OS_TYPED_ALLOW_STORAGE_HEADERS 1

#include <drivers/typed/core/internal.h>
#include <nuttx/typed/backend/timer.h>
#include <nuttx/typed/backend/timer_storage.h>
#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/backend/uart_storage.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/waitset_adapters.h>

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define TEST_CHECK(cond) \
  do \
    { \
      if (!(cond)) \
        { \
          fprintf(stderr, "FAIL: %s (%s:%d)\n", #cond, __FILE__, __LINE__); \
          return 1; \
        } \
    } \
  while (0)

/* ---- Minimal Mock UART ---- */

typedef struct iso_uart_hw
{
  os_uart_backend base;
  os_uart_port   *port;
} iso_uart_hw;

static os_result iso_uart_configure(os_uart_backend *hw,
                                    const os_uart_line *line,
                                    os_uart_line *actual)
{
  (void)hw;
  if (actual != NULL && line != NULL)
    {
      *actual = *line;
    }
  return OS_RESULT_OK;
}

static os_result iso_uart_rx_start_irq(os_uart_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static os_result iso_uart_rx_stop(os_uart_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static os_result iso_uart_shutdown(os_uart_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static const os_uart_backend_ops g_iso_uart_ops =
{
  .configure    = iso_uart_configure,
  .rx_start_irq = iso_uart_rx_start_irq,
  .rx_stop      = iso_uart_rx_stop,
  .shutdown     = iso_uart_shutdown
};

/* ---- Minimal Mock Timer ---- */

typedef struct iso_timer_hw
{
  os_timer_backend base;
  bool             running;
} iso_timer_hw;

static os_result iso_timer_open(os_timer_backend *hw)
{
  (void)hw;
  return OS_RESULT_OK;
}

static os_result iso_timer_close(os_timer_backend *hw)
{
  iso_timer_hw *m = OS_CONTAINER_OF(hw, iso_timer_hw, base);
  m->running = false;
  return OS_RESULT_OK;
}

static os_result iso_timer_start(os_timer_backend *hw,
                                 os_timer_mode mode,
                                 uint64_t period_ns,
                                 uint64_t *out_actual_period_ns)
{
  iso_timer_hw *m = OS_CONTAINER_OF(hw, iso_timer_hw, base);
  (void)mode;
  m->running = true;
  if (out_actual_period_ns != NULL)
    {
      *out_actual_period_ns = period_ns;
    }
  return OS_RESULT_OK;
}

static os_result iso_timer_stop(os_timer_backend *hw)
{
  iso_timer_hw *m = OS_CONTAINER_OF(hw, iso_timer_hw, base);
  m->running = false;
  return OS_RESULT_OK;
}

static os_result iso_timer_get_counter(os_timer_backend *hw,
                                       uint64_t *out_ticks,
                                       uint64_t *out_ns)
{
  (void)hw;
  if (out_ticks != NULL)
    {
      *out_ticks = 0u;
    }
  if (out_ns != NULL)
    {
      *out_ns = 0u;
    }
  return OS_RESULT_OK;
}

static os_result iso_timer_set_period(os_timer_backend *hw,
                                      uint64_t period_ns,
                                      uint64_t *out_actual_period_ns)
{
  (void)hw;
  if (out_actual_period_ns != NULL)
    {
      *out_actual_period_ns = period_ns;
    }
  return OS_RESULT_OK;
}

static const os_timer_backend_ops g_iso_timer_ops =
{
  .open          = iso_timer_open,
  .close         = iso_timer_close,
  .start         = iso_timer_start,
  .stop          = iso_timer_stop,
  .get_counter   = iso_timer_get_counter,
  .set_period_ns = iso_timer_set_period
};

static uint8_t                  g_uart_rx_ring[64];
static os_uart_port             g_uart_storage;
static os_uart_family_config_t  g_uart_fcfg;
static os_device_desc           g_uart_dev;
static iso_uart_hw              g_uart_hw;

static os_timer_dev             g_timer_storage;
static os_timer_family_config_t g_timer_fcfg;
static os_device_desc           g_timer_dev;
static iso_timer_hw             g_timer_hw;

int main(void)
{
  os_waitset ws;
  os_waitset_uart w_uart;
  os_waitset_timer w_timer;
  os_waitset_event evs[4];
  os_waitset_state wst;
  os_uart uart_h = OS_UART_INVALID;
  os_timer timer_h = OS_TIMER_INVALID;
  uint32_t cnt = 0u;
  const uint8_t payload[3] = { 'o', 'k', '!' };

  os_uart_family_reset();
  os_timer_family_reset();

  memset(&g_uart_storage, 0, sizeof(g_uart_storage));
  memset(&g_uart_fcfg, 0, sizeof(g_uart_fcfg));
  memset(&g_uart_dev, 0, sizeof(g_uart_dev));
  memset(&g_uart_hw, 0, sizeof(g_uart_hw));
  g_uart_fcfg.initial_line.baudrate = 115200u;
  g_uart_fcfg.initial_line.data_bits = 8u;
  g_uart_fcfg.initial_line.parity = OS_UART_PARITY_NONE;
  g_uart_fcfg.initial_line.stop_half_bits = 2u;
  g_uart_fcfg.rx_ring = g_uart_rx_ring;
  g_uart_fcfg.rx_ring_bytes = sizeof(g_uart_rx_ring);
  g_uart_fcfg.rx_mode = OS_UART_RX_RAW;
  g_uart_fcfg.dma.tx_mode = OS_TRANSPORT_POLL;
  g_uart_fcfg.dma.rx_mode = OS_TRANSPORT_IRQ;
  g_uart_dev.name = "uart_iso";
  g_uart_dev.family = OS_FAMILY_UART;
  g_uart_dev.state = OS_DEVICE_STATE_READY;
  g_uart_dev.family_config = (uint8_t *)&g_uart_fcfg;
  g_uart_dev.runtime = (uint8_t *)&g_uart_storage;
  g_uart_hw.base.ops = &g_iso_uart_ops;
  TEST_CHECK(os_uart_register_device(&g_uart_dev, &g_uart_hw.base).code == OS_OK);
  g_uart_hw.port = g_uart_hw.base.owner;
  TEST_CHECK(g_uart_hw.port != NULL);

  memset(&g_timer_storage, 0, sizeof(g_timer_storage));
  memset(&g_timer_fcfg, 0, sizeof(g_timer_fcfg));
  memset(&g_timer_dev, 0, sizeof(g_timer_dev));
  memset(&g_timer_hw, 0, sizeof(g_timer_hw));
  g_timer_fcfg.mode = OS_TIMER_MODE_PERIODIC;
  g_timer_fcfg.initial_period_ns = UINT64_C(10000000);
  g_timer_fcfg.period_mutable = true;
  g_timer_dev.name = "timer_iso";
  g_timer_dev.family = OS_FAMILY_TIMER;
  g_timer_dev.state = OS_DEVICE_STATE_READY;
  g_timer_dev.family_config = (uint8_t *)&g_timer_fcfg;
  g_timer_dev.runtime = (uint8_t *)&g_timer_storage;
  g_timer_hw.base.ops = &g_iso_timer_ops;
  g_timer_hw.base.info.caps = OS_TIMER_CAP_PERIODIC | OS_TIMER_CAP_WIDTH_32BIT;
  g_timer_hw.base.info.default_mode = OS_TIMER_MODE_PERIODIC;
  g_timer_hw.base.info.timer_clk_hz = 1000000u;
  g_timer_hw.base.info.tick_hz = 1000000u;
  g_timer_hw.base.info.counter_bits = 32u;
  g_timer_hw.base.info.period_mutable = true;
  TEST_CHECK(os_timer_register_device(&g_timer_dev, &g_timer_hw.base).code == OS_OK);

  TEST_CHECK(os_uart_open_device(&g_uart_dev, &uart_h).code == OS_OK);
  TEST_CHECK(os_timer_open_device(&g_timer_dev, &timer_h).code == OS_OK);

  TEST_CHECK(os_waitset_init(&ws).code == OS_OK);
  memset(&w_uart, 0, sizeof(w_uart));
  memset(&w_timer, 0, sizeof(w_timer));
  TEST_CHECK(os_waitset_uart_bind(&ws, &w_uart, uart_h,
                                  OS_UART_EV_RX_READY, 10u,
                                  OS_WAITSET_FLAG_NONE).code == OS_OK);
  TEST_CHECK(os_waitset_timer_bind(&ws, &w_timer, timer_h,
                                   OS_TIMER_EV_EXPIRE, 20u,
                                   OS_WAITSET_FLAG_NONE).code == OS_OK);
  TEST_CHECK(os_timer_start_periodic(timer_h, UINT64_C(10000000)).code == OS_OK);

  os_uart_backend_rx_push(g_uart_hw.port, payload, sizeof(payload), 0u);
  os_timer_hw_notify_expire(&g_timer_hw.base, false);

  TEST_CHECK(os_waitset_wait(&ws, evs, 4u, &cnt, OS_DEADLINE_IMMEDIATE).code == OS_OK);
  TEST_CHECK(cnt == 2u);
  TEST_CHECK(evs[0].source_kind == OS_FAMILY_UART);
  TEST_CHECK(evs[0].user_key == 10u);
  TEST_CHECK((evs[0].events & OS_UART_EV_RX_READY) != 0u);
  TEST_CHECK(evs[1].source_kind == OS_FAMILY_TIMER);
  TEST_CHECK(evs[1].user_key == 20u);
  TEST_CHECK((evs[1].events & OS_TIMER_EV_EXPIRE) != 0u);

  TEST_CHECK(os_waitset_uart_unbind(&w_uart).code == OS_OK);
  TEST_CHECK(os_waitset_timer_unbind(&w_timer).code == OS_OK);
  TEST_CHECK(os_waitset_get_state(&ws, &wst).code == OS_OK);
  TEST_CHECK(wst.bound_count == 0u && wst.active_waiters == 0u);
  TEST_CHECK(os_waitset_destroy(&ws).code == OS_OK);

  TEST_CHECK(os_timer_close(timer_h, OS_DEADLINE_MS(500u)).code == OS_OK);
  TEST_CHECK(os_uart_close(uart_h, OS_DEADLINE_MS(500u)).code == OS_OK);

  printf("PASS: WS-T12 typed_waitset_link_iso\n");
  return 0;
}
