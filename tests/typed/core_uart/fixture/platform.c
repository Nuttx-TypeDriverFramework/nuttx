/* Declarative const platform boot descriptor on the 9-header Typed SDK */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/init.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/provider.h>
#include <nuttx/typed/uart.h>

/* Direct SoC hardware config payloads passed via `os_device_resource.config` */

static const uint32_t k_clk_cfg_uart0   = 1u;
static const uint32_t k_clk_cfg_uart1   = 2u;
static const uint32_t k_clk_cfg_spi0    = 3u;
static const uint32_t k_clk_cfg_spi_bad = 4u;

static const uint32_t k_pin_cfg_uart0   = 10u;
static const uint32_t k_pin_cfg_uart1   = 20u;
static const uint32_t k_pin_cfg_spi0    = 30u;
static const uint32_t k_pin_cfg_spi_bad = 40u;

static const uint32_t k_irq_cfg_uart0   = 37u;
static const uint32_t k_irq_cfg_uart1   = 38u;
static const uint32_t k_irq_cfg_spi0    = 35u;
static const uint32_t k_irq_cfg_spi_bad = 36u;

static const uint32_t k_dma_hw_cfg      = 41u;

/* Channel ID 0u explicitly exercises 0-based DMA1.Stream0 indexing */
const os_dma_link_desc g_n1_uart0_rx_dma_link =
{
  .provider_device_id = 103u,
  .master_id = 2u,
  .allow_bounce = 1u,
  .address_align = 4u,
  .length_granule = 1u,
  .max_transfer_bytes = 64u,
  .channel_id = 0u,
  .hw_config = &k_dma_hw_cfg
};

static const os_device_resource k_uart0_res[] =
{
  { .kind = OS_RESOURCE_CLOCK, .provider_device_id = 100u, .config = &k_clk_cfg_uart0 },
  { .kind = OS_RESOURCE_PIN,   .provider_device_id = 101u, .config = &k_pin_cfg_uart0 },
  { .kind = OS_RESOURCE_IRQ,   .provider_device_id = 102u, .config = &k_irq_cfg_uart0 }
};

static const os_device_resource k_uart1_res[] =
{
  { .kind = OS_RESOURCE_CLOCK, .provider_device_id = 100u, .config = &k_clk_cfg_uart1 },
  { .kind = OS_RESOURCE_PIN,   .provider_device_id = 101u, .config = &k_pin_cfg_uart1 },
  { .kind = OS_RESOURCE_IRQ,   .provider_device_id = 102u, .config = &k_irq_cfg_uart1 }
};

static const os_device_resource k_spi0_res[] =
{
  { .kind = OS_RESOURCE_CLOCK, .provider_device_id = 100u, .config = &k_clk_cfg_spi0 },
  { .kind = OS_RESOURCE_PIN,   .provider_device_id = 101u, .config = &k_pin_cfg_spi0 },
  { .kind = OS_RESOURCE_IRQ,   .provider_device_id = 102u, .config = &k_irq_cfg_spi0 }
};

/* spi1-bad also declares Clock + Pin + IRQ to verify:
 * 1) Clock & Pin enabled BEFORE probe and rolled back on probe failure
 * 2) IRQ NEVER enabled when probe fails!
 */
static const os_device_resource k_spi_bad_res[] =
{
  { .kind = OS_RESOURCE_CLOCK, .provider_device_id = 100u, .config = &k_clk_cfg_spi_bad },
  { .kind = OS_RESOURCE_PIN,   .provider_device_id = 101u, .config = &k_pin_cfg_spi_bad },
  { .kind = OS_RESOURCE_IRQ,   .provider_device_id = 102u, .config = &k_irq_cfg_spi_bad }
};

static os_uart_port_config g_uart0_cfg =
{
  .defaults =
  {
    .open =
    {
      .rx_ring_bytes = 16u,
      .rx_chunk_bytes = 8u,
      .rx_profile =
      {
        .mode = OS_UART_RX_DELIMITED_PACKET,
        .delimiter = OS_UART_DELIMITER_CRLF,
        .max_packet_bytes = 16u,
        .packet_pool_count = 2u
      }
    },
    .initial_line =
    {
      .baudrate = 115200u,
      .data_bits = 8u,
      .parity = OS_UART_PARITY_NONE,
      .stop_half_bits = 2u
    }
  },
  .capacity =
  {
    .rx_ring_bytes = 16u,
    .rx_chunk_slots = 2u,
    .rx_chunk_bytes = 8u,
    .packet_pool_count = 2u,
    .max_packet_bytes = 16u,
    .tx_request_quota = 2u,
    .tx_copy_bytes = 64u
  },
  .rx_mode = OS_TRANSPORT_MODE_PIO,
  .tx_mode = OS_TRANSPORT_MODE_PIO,
  .rx_dma = NULL,
  .tx_dma = NULL
};

static const os_uart_port_config k_uart1_cfg =
{
  .defaults =
  {
    .open =
    {
      .rx_ring_bytes = 32u,
      .rx_chunk_bytes = 16u,
      .rx_profile =
      {
        .mode = OS_UART_RX_RAW_CHUNK
      }
    },
    .initial_line =
    {
      .baudrate = 115200u,
      .data_bits = 8u,
      .parity = OS_UART_PARITY_NONE,
      .stop_half_bits = 2u
    }
  },
  .rx_mode = OS_TRANSPORT_MODE_PIO,
  .tx_mode = OS_TRANSPORT_MODE_PIO,
  .rx_dma = NULL,
  .tx_dma = NULL
};

static os_device_boot_desc g_devices[] =
{
  /* Stage 30 (BUS): Primary test UART0 + auxiliary UART1 */
  {
    .device_id = 1u,
    .family_id = OS_FAMILY_UART,
    .path = "/dev/uart-test",
    .compatible = "n1,soft-uart",
    .resources = k_uart0_res,
    .resource_count = 3u,
    .family_config = &g_uart0_cfg
  },
  {
    .device_id = 2u,
    .family_id = OS_FAMILY_UART,
    .path = "/dev/uart-aux",
    .compatible = "n1,soft-uart",
    .resources = k_uart1_res,
    .resource_count = 3u,
    .family_config = &k_uart1_cfg
  },

  /* Stage 30 (BUS) -> Stage 40 (EXTERNAL): Healthy parent bus + child flash */
  {
    .device_id = 10u,
    .family_id = OS_FAMILY_SPI,
    .path = "/dev/spi0",
    .compatible = "n1,mock-spi",
    .resources = k_spi0_res,
    .resource_count = 3u
  },
  {
    .device_id = 11u,
    .parent_device_id = 10u,
    .family_id = OS_FAMILY_MTD,
    .path = "/dev/w25q0",
    .compatible = "n1,mock-flash"
  },

  /* Stage 30 (BUS) -> Stage 40 (EXTERNAL): Failing parent bus blocks child! */
  {
    .device_id = 20u,
    .family_id = OS_FAMILY_SPI,
    .path = "/dev/spi1-bad",
    .compatible = "n1,mock-spi-fail",
    .resources = k_spi_bad_res,
    .resource_count = 3u
  },
  {
    .device_id = 21u,
    .parent_device_id = 20u,
    .family_id = OS_FAMILY_MTD,
    .path = "/dev/w25q1-blocked",
    .compatible = "n1,mock-flash"
  }
};

/* Board-owned 32B-aligned DMA bounce pool (2 x 64B blocks in cached SRAM) */
extern os_dma_bounce_pool g_n1_board_bounce_pool;

static os_result register_n1_board_bounce_pool(
    const os_platform_boot_desc *boot)
{
  (void)boot;
  return os_dma_register_bounce_pool(&g_n1_board_bounce_pool);
}
OS_SYS_INIT(n1_board_bounce_pool, register_n1_board_bounce_pool,
            OS_INIT_LEVEL_SOC_CORE, 20);

const os_platform_boot_desc g_os_platform_boot_desc =
{
  .board_name = "n1-hosted-verification-board",
  .devices = g_devices,
  .device_count = sizeof(g_devices) / sizeof(g_devices[0])
};

void n1_fixture_select_rx_dma(void)
{
  g_uart0_cfg.rx_mode = OS_TRANSPORT_MODE_DMA;
  g_uart0_cfg.rx_dma = &g_n1_uart0_rx_dma_link;
}
