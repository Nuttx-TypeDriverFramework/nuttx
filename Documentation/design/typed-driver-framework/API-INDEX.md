# Typed Driver Framework Public C API Index

> Auto-generated from `nuttx/include/nuttx/typed/**/*.h` by `nuttx/tools/generate_typed_api_index.py`.
> Do not hand-edit; regenerate via `python nuttx/tools/generate_typed_api_index.py`.

## Header Summary

| Include Path | Role |
|---|---|
| `<nuttx/typed/block.h>` | Managed block storage session API (`os_block`, `os_block_get_info`, `os_block_read`, `os_block_write`, `os_block_sync`, `os_block_trim`, `os_block_abort`, `os_block_listener`). |
| `<nuttx/typed/console.h>` | Early-to-late `/dev/console` handoff lifecycle hooks. |
| `<nuttx/typed/dma.h>` | Multi-master memory topology, D-Cache maintenance hooks (`clean`/`invalidate`/`clean_invalidate`), `os_transport_mode` (`Poll`/`Irq`/`Dma`), `os_family_dma_caps`, Cache-Line-aligned bounce pools, circular RX helpers, and segmented `os_dma_stream` API. |
| `<nuttx/typed/driver.h>` | Typed driver descriptor and `OS_DRIVER` / `OS_DRIVER_DECLARE` registration macros. |
| `<nuttx/typed/mtd.h>` | NOR/NAND flash MTD storage session API (`os_mtd_get_info`, `os_mtd_read`, `os_mtd_write`, `os_mtd_erase`). |
| `<nuttx/typed/platform.h>` | Standard FDT (`0xd00dfeed`) validation, `os_device_desc`, `os_platform_boot` / `os_platform_boot_partition` / `os_platform_boot_late`, SoC lifecycle hooks, `os_board_late_hook`, alias/path resolution, and resource helpers. |
| `<nuttx/typed/provider.h>` | Shared infrastructure resource providers (`CLOCK`, `PIN`, `IRQ`, `DMA`) and declaration macros. |
| `<nuttx/typed/spi.h>` | Multi-slave SPI bus session API with per-transaction bus arbitration and `keep_cs_active` sequences. |
| `<nuttx/typed/types.h>` | Status codes, error domains, init levels, deadlines, and intrusive container recovery. |
| `<nuttx/typed/uart.h>` | Point-to-point exclusive UART session API (`open -> send / read -> close`), single kernel RX ring, `os_uart_listener`, and diagnostics. |
| `<nuttx/typed/backend/block.h>` | Intrusive `os_block_backend` contract, `os_block_family_config_t` (`vfs_path`, sector bounce slice, `os_family_dma_caps`), and media event notification helpers. |
| `<nuttx/typed/backend/mtd.h>` | Intrusive `os_mtd_backend` contract for flash/storage device drivers. |
| `<nuttx/typed/backend/sdmmc.h>` | Chip-independent SD v2.0 / eMMC v4.51/v5.1 protocol core (`os_sdmmc_slot`, `os_sdmmc_cmd`, `os_sdmmc_bus_config`, `os_sdmmc_slot_caps`, `os_sdmmc_hc_backend_ops`, ISR callbacks). |
| `<nuttx/typed/backend/spi.h>` | Intrusive `os_spi_backend` contract with split `xfer_poll`/`xfer_irq`/`xfer_dma` primitive slots, `OS_SPI_POLL_FASTPATH_BYTES`, and ISR completion callback. |
| `<nuttx/typed/backend/sync.h>` | Kernel/backend semaphore deadline helpers (`os_typed_sem_wait_deadline`, `os_typed_sem_drain`, restricted to kernel families/protocols and SoC drivers). |
| `<nuttx/typed/backend/uart.h>` | Intrusive `os_uart_backend` contract with split `tx_poll`/`tx_irq`/`tx_dma` and `rx_poll`/`rx_start_irq`/`rx_start_dma` primitive slots plus ISR callbacks. |
| `<nuttx/typed/backend/block_storage.h>` | Static storage definition `os_block_dev` (restricted to generated `typed_firmware.c` and block family runtime). |
| `<nuttx/typed/backend/mtd_storage.h>` | Static storage definition `os_mtd_dev` (restricted to generated `typed_firmware.c` and MTD family runtime). |
| `<nuttx/typed/backend/spi_storage.h>` | Static storage definition `os_spi_dev` (restricted to generated `typed_firmware.c` and SPI family runtime). |
| `<nuttx/typed/backend/uart_storage.h>` | Static storage definition `os_uart_dev` (restricted to generated `typed_firmware.c` and UART family runtime). |

## `<nuttx/typed/block.h>`

Managed block storage session API (`os_block`, `os_block_get_info`, `os_block_read`, `os_block_write`, `os_block_sync`, `os_block_trim`, `os_block_abort`, `os_block_listener`).

- **Types**: `os_block`, `os_block_alias`, `os_block_media_kind`, `os_block_flags`, `os_block_info`, `os_block_event_mask`, `os_block_listener`
- **Functions**:
  - `os_block_open(const os_block_alias *alias, os_block *out)`
  - `os_block_open_path(const char *path, os_block *out)`
  - `os_block_close(os_block blk, os_deadline deadline)`
  - `os_block_get_info(os_block blk, os_block_info *out)`
  - `os_block_read(os_block blk, uint64_t start_lba, uint8_t *buf, uint32_t sector_count, os_deadline deadline)`
  - `os_block_write(os_block blk, uint64_t start_lba, const uint8_t *buf, uint32_t sector_count, os_deadline deadline)`
  - `os_block_sync(os_block blk, os_deadline deadline)`
  - `os_block_trim(os_block blk, uint64_t start_lba, uint64_t sector_count, os_deadline deadline)`
  - `os_block_abort(os_block blk)`
  - `os_block_set_listener(os_block blk, os_block_listener *listener, uint32_t event_mask)`

## `<nuttx/typed/console.h>`

Early-to-late `/dev/console` handoff lifecycle hooks.

- **Functions**:
  - `os_console_early_initialize(void)`
  - `os_console_late_initialize(void)`

## `<nuttx/typed/dma.h>`

Multi-master memory topology, D-Cache maintenance hooks (`clean`/`invalidate`/`clean_invalidate`), `os_transport_mode` (`Poll`/`Irq`/`Dma`), `os_family_dma_caps`, Cache-Line-aligned bounce pools, circular RX helpers, and segmented `os_dma_stream` API.

- **Types**: `os_dma_dir`, `os_memory_access`, `os_cache_policy`, `os_memory_window`, `os_cache_ops`, `os_transport_mode`, `os_family_dma_caps`, `os_dma_bounce_pool`, `os_memory_topology`, `os_dma_mapping`, `os_dma_mapping_info`, `os_dma_stream`
- **Macros**: `OS_CACHE_ALIGNED(n)`, `OS_DMA_MAPPING_NONE`
- **Functions**:
  - `os_dma_reset(void)`
  - `os_dma_set_memory_topology(const os_memory_topology *topo)`
  - `os_dma_get_memory_topology(void)`
  - `os_dma_max_bounce_block(uint8_t master_id)`
  - `os_dma_prepare_tx(uint8_t master_id, const uint8_t *buf, uint32_t len, uint16_t align_bytes, bool allow_bounce, os_dma_mapping *out_mapping)`
  - `os_dma_prepare_rx(uint8_t master_id, uint8_t *buf, uint32_t len, uint16_t align_bytes, bool allow_bounce, os_dma_mapping *out_mapping)`
  - `os_dma_mapping_get_info(os_dma_mapping mapping, os_dma_mapping_info *out)`
  - `os_dma_mapping_complete(os_dma_mapping mapping, uint32_t valid_bytes, bool hardware_quiesced)`
  - `os_dma_mapping_release(os_dma_mapping mapping)`
  - `os_dma_stream_init_tx(os_dma_stream *stream, uint8_t master_id, const uint8_t *buf, uint32_t len, uint16_t align_bytes, uint32_t max_step_bytes, bool allow_bounce)`
  - `os_dma_stream_init_rx(os_dma_stream *stream, uint8_t master_id, uint8_t *buf, uint32_t len, uint16_t align_bytes, uint32_t max_step_bytes, bool allow_bounce)`
  - `os_dma_stream_next(os_dma_stream *stream, os_dma_mapping_info *out_seg)`
  - `os_dma_stream_complete_step(os_dma_stream *stream, uint32_t valid_bytes, bool hardware_quiesced)`
  - `os_dma_stream_close(os_dma_stream *stream)`
  - `os_dma_prepare_circular_rx(uint8_t master_id, uint8_t *ring_cpu, uint32_t ring_bytes, uint16_t align_bytes, uint32_t max_step_bytes, uintptr_t *out_bus_addr)`
  - `os_dma_rearm_circular_rx(const uint8_t *ring_cpu, uint32_t ring_bytes)`
  - `os_dma_invalidate_circular_range(const uint8_t *ring_cpu, uint32_t ring_bytes, uint32_t offset, uint32_t count)`
  - `os_dma_prepare_fixed_byte(uint8_t master_id, uint8_t dir, uint8_t *local_line, uint32_t local_bytes, uint8_t fill_byte, uint16_t align_bytes, uintptr_t *out_bus_addr, os_dma_mapping *out_fallback_mapping)`

## `<nuttx/typed/driver.h>`

Typed driver descriptor and `OS_DRIVER` / `OS_DRIVER_DECLARE` registration macros.

- **Types**: `os_driver`
- **Macros**: `OS_DRIVER_CONFIG_TYPE(sym, cfg_type)`, `OS_DRIVER_DECLARE(sym, cfg_type)`, `OS_DRIVER(sym, cfg_type, probe_fn)`

## `<nuttx/typed/mtd.h>`

NOR/NAND flash MTD storage session API (`os_mtd_get_info`, `os_mtd_read`, `os_mtd_write`, `os_mtd_erase`).

- **Types**: `os_mtd`, `os_mtd_alias`, `os_mtd_info`
- **Functions**:
  - `os_mtd_open(const os_mtd_alias *alias, os_mtd *out)`
  - `os_mtd_open_path(const char *path, os_mtd *out)`
  - `os_mtd_close(os_mtd mtd, os_deadline deadline)`
  - `os_mtd_get_info(os_mtd mtd, os_mtd_info *out)`
  - `os_mtd_read(os_mtd mtd, uint64_t offset, uint8_t *buf, uint32_t len, os_deadline deadline)`
  - `os_mtd_write(os_mtd mtd, uint64_t offset, const uint8_t *buf, uint32_t len, os_deadline deadline)`
  - `os_mtd_erase(os_mtd mtd, uint64_t offset, uint64_t len, os_deadline deadline)`

## `<nuttx/typed/platform.h>`

Standard FDT (`0xd00dfeed`) validation, `os_device_desc`, `os_platform_boot` / `os_platform_boot_partition` / `os_platform_boot_late`, SoC lifecycle hooks, `os_board_late_hook`, alias/path resolution, and resource helpers.

- **Types**: `os_boot_flags`, `os_dtb_field_kind`, `os_dtb_field_desc`, `os_family_entry`, `os_storage_pool_desc`, `os_driver_entry`, `os_provider_entry`, `os_device_state`, `os_device_desc`, `os_alias_entry`, `os_platform_boot_desc`
- **Macros**: `OS_DTB_FDT_MAGIC`, `OS_DTB_FORMAT_VERSION`, `OS_DTB_FINGERPRINT_BYTES`, `OS_BOOT_FALLBACK_DTB`, `OS_BOOT_FINGERPRINT_MISMATCH`
- **Functions**:
  - `os_dtb_valid(const uint8_t *blob, uint32_t max_bytes, const uint8_t expected_fingerprint[OS_DTB_FINGERPRINT_BYTES])`
  - `os_dtb_check(const uint8_t *blob, uint32_t max_bytes, const uint8_t expected_fingerprint[OS_DTB_FINGERPRINT_BYTES], uint32_t *out_boot_flags)`
  - `os_platform_boot(const uint8_t *blob, uint32_t blob_bytes, const os_platform_boot_desc *boot_desc)`
  - `os_platform_boot_partition(const uint8_t *partition_blob, uint32_t partition_bytes, const os_platform_boot_desc *boot_desc)`
  - `os_platform_set_memory_init_hook(os_platform_memory_init_fn fn)`
  - `os_platform_set_memory_sync_hook(os_platform_memory_sync_fn fn)`
  - `os_platform_set_console_handoff_hook(os_platform_console_handoff_fn fn)`
  - `os_platform_set_early_retire_hook(os_platform_early_retire_fn fn)`
  - `os_platform_set_board_late_hook(os_platform_board_late_fn fn)`
  - `os_board_late_hook(void)`
  - `os_platform_boot_late(const uint8_t *partition_blob, uint32_t partition_bytes, const os_platform_boot_desc *boot_desc)`
  - `os_platform_memory_windows(uint32_t *out_count)`
  - `os_platform_note_boot_flags(uint32_t flags)`
  - `os_platform_get_boot_flags(void)`
  - `os_platform_board_name(void)`
  - `os_platform_system_clock_hz(void)`
  - `os_platform_current_boot_desc(void)`
  - `os_platform_device_count(void)`
  - `os_platform_device_at(uint32_t index)`
  - `os_platform_find_by_name(const char *name)`
  - `os_platform_chosen_console(void)`
  - `os_platform_last_boot_error(void)`
  - `os_platform_resolve_alias(const char *alias_name, bool optional, os_family_kind expected_family, const os_device_desc **out_dev)`
  - `os_platform_resolve_path(const char *path, os_family_kind expected_family, const os_device_desc **out_dev)`
  - `os_device_clock_enable(const os_device_desc *dev)`
  - `os_device_clock_disable(const os_device_desc *dev)`
  - `os_device_clock_rate_hz(const os_device_desc *dev, uint32_t index, uint64_t *out_hz)`
  - `os_device_pin_apply(const os_device_desc *dev)`
  - `os_device_pin_release(const os_device_desc *dev)`
  - `os_device_irq_attach(const os_device_desc *dev, uint32_t index, os_irq_listener *listener)`
  - `os_device_irq_enable(const os_device_desc *dev)`
  - `os_device_irq_disable(const os_device_desc *dev)`
  - `os_device_dma_reserve(const os_device_desc *dev)`
  - `os_device_dma_release(const os_device_desc *dev)`
  - `os_device_dma_token(const os_device_desc *dev, uint32_t index, os_dma_token *out_token)`

## `<nuttx/typed/provider.h>`

Shared infrastructure resource providers (`CLOCK`, `PIN`, `IRQ`, `DMA`) and declaration macros.

- **Types**: `os_resource_kind`, `os_provider`, `os_resource`, `os_clock_provider`, `os_pin_provider`, `os_irq_listener`, `os_irq_provider`, `os_dma_token`, `os_dma_provider`
- **Macros**: `OS_PROVIDER_CONFIG_TYPE(sym, cfg_type)`, `OS_CLOCK_PROVIDER_DECLARE(sym, cfg_type)`, `OS_PIN_PROVIDER_DECLARE(sym, cfg_type)`, `OS_IRQ_PROVIDER_DECLARE(sym, cfg_type)`, `OS_DMA_PROVIDER_DECLARE(sym, cfg_type)`, `OS_CLOCK_PROVIDER(sym, cfg_type, enable_fn, disable_fn, rate_fn)`, `OS_PIN_PROVIDER(sym, cfg_type, apply_fn, release_fn)`, `OS_IRQ_PROVIDER(sym, cfg_type, enable_fn, disable_fn, attach_fn)`, `OS_DMA_PROVIDER(sym, cfg_type, reserve_fn, release_fn)`

## `<nuttx/typed/spi.h>`

Multi-slave SPI bus session API with per-transaction bus arbitration and `keep_cs_active` sequences.

- **Types**: `os_spi`, `os_spi_alias`, `os_spi_mode`, `os_spi_slave_config`, `os_spi_transfer_desc`
- **Macros**: `OS_SPI_CS_NONE`
- **Functions**:
  - `os_spi_open(const os_spi_alias *alias, const os_spi_slave_config *slave, os_spi *out)`
  - `os_spi_open_path(const char *path, const os_spi_slave_config *slave, os_spi *out)`
  - `os_spi_open_device(const struct os_device_desc *bus_dev, const os_spi_slave_config *slave, os_spi *out)`
  - `os_spi_close(os_spi spi, os_deadline deadline)`
  - `os_spi_transfer(os_spi spi, const uint8_t *tx_buf, uint8_t *rx_buf, uint32_t len, os_deadline deadline)`
  - `os_spi_transfer_seq(os_spi spi, const os_spi_transfer_desc *segs, uint32_t seg_count, os_deadline deadline)`
  - `os_spi_send(os_spi spi, const uint8_t *tx_buf, uint32_t len, os_deadline deadline)`
  - `os_spi_recv(os_spi spi, uint8_t *rx_buf, uint32_t len, os_deadline deadline)`
  - `os_spi_abort(os_spi spi)`

## `<nuttx/typed/types.h>`

Status codes, error domains, init levels, deadlines, and intrusive container recovery.

- **Types**: `os_status_code`, `os_error_domain`, `os_init_level`, `os_family_kind`, `os_result`, `os_deadline`
- **Macros**: `OS_RESULT_OK`, `OS_TRY(expr)`, `OS_DEADLINE_INFINITE`, `OS_DEADLINE_IMMEDIATE`, `OS_DEADLINE_MS(ms)`, `OS_CONTAINER_OF(ptr, type, member)`
- **Functions**:
  - `os_typed_now_ns(void)`
  - `os_typed_sleep_us(uint32_t us)`

## `<nuttx/typed/uart.h>`

Point-to-point exclusive UART session API (`open -> send / read -> close`), single kernel RX ring, `os_uart_listener`, and diagnostics.

- **Types**: `os_uart`, `os_uart_alias`, `os_uart_parity`, `os_uart_line`, `os_uart_rx_flags`, `os_uart_rx_info`, `os_uart_event_mask`, `os_uart_listener`, `os_uart_state`
- **Functions**:
  - `os_uart_open(const os_uart_alias *alias, os_uart *out)`
  - `os_uart_open_path(const char *path, os_uart *out)`
  - `os_uart_close(os_uart uart, os_deadline deadline)`
  - `os_uart_configure(os_uart uart, const os_uart_line *line)`
  - `os_uart_set_listener(os_uart uart, os_uart_listener *listener, uint32_t event_mask)`
  - `os_uart_send(os_uart uart, const uint8_t *buf, uint32_t len, os_deadline deadline, uint32_t *sent)`
  - `os_uart_drain(os_uart uart, os_deadline deadline)`
  - `os_uart_read(os_uart uart, uint8_t *buf, uint32_t cap, os_deadline deadline, os_uart_rx_info *out)`
  - `os_uart_abort(os_uart uart)`
  - `os_uart_get_state(os_uart uart, os_uart_state *out)`

## `<nuttx/typed/backend/block.h>`

Intrusive `os_block_backend` contract, `os_block_family_config_t` (`vfs_path`, sector bounce slice, `os_family_dma_caps`), and media event notification helpers.

- **Types**: `os_block_family_config_t`, `os_block_port`, `os_block_backend`, `os_block_backend_ops`
- **Functions**:
  - `os_block_backend_register(const os_device_desc *dev, os_block_backend *hw)`
  - `os_block_backend_notify_event(os_block_port *port, uint32_t events)`
  - `os_block_family_reset(void)`

## `<nuttx/typed/backend/mtd.h>`

Intrusive `os_mtd_backend` contract for flash/storage device drivers.

- **Types**: `os_mtd_family_config_t`, `os_mtd_port`, `os_mtd_backend`, `os_mtd_backend_ops`
- **Functions**:
  - `os_mtd_backend_register(const os_device_desc *dev, os_mtd_backend *hw)`
  - `os_mtd_family_reset(void)`

## `<nuttx/typed/backend/sdmmc.h>`

Chip-independent SD v2.0 / eMMC v4.51/v5.1 protocol core (`os_sdmmc_slot`, `os_sdmmc_cmd`, `os_sdmmc_bus_config`, `os_sdmmc_slot_caps`, `os_sdmmc_hc_backend_ops`, ISR callbacks).

- **Types**: `os_sdmmc_bus_width`, `os_sdmmc_timing`, `os_sdmmc_media_policy`, `os_sdmmc_resp_kind`, `os_sdmmc_cmd_flags`, `os_sdmmc_cmd`, `os_sdmmc_bus_config`, `os_sdmmc_slot_caps`, `os_sdmmc_slot`, `os_sdmmc_hc_backend`, `os_sdmmc_hc_backend_ops`
- **Macros**: `OS_SDMMC_SECTOR_BYTES`
- **Functions**:
  - `os_sdmmc_slot_init(os_sdmmc_slot *slot, const os_device_desc *dev, os_sdmmc_hc_backend *hc, const os_sdmmc_slot_caps *caps)`
  - `os_sdmmc_hc_notify_xfer_done(os_sdmmc_slot *slot, os_result status)`
  - `os_sdmmc_hc_notify_card_detect(os_sdmmc_slot *slot, bool inserted)`
  - `os_sdmmc_reset_all(void)`

## `<nuttx/typed/backend/spi.h>`

Intrusive `os_spi_backend` contract with split `xfer_poll`/`xfer_irq`/`xfer_dma` primitive slots, `OS_SPI_POLL_FASTPATH_BYTES`, and ISR completion callback.

- **Types**: `os_spi_family_config_t`, `os_spi_bus`, `os_spi_backend`, `os_spi_backend_ops`
- **Macros**: `OS_SPI_POLL_FASTPATH_BYTES`
- **Functions**:
  - `os_spi_backend_register(const os_device_desc *dev, os_spi_backend *hw)`
  - `os_spi_backend_transfer_done(os_spi_bus *bus, os_result status)`
  - `os_spi_family_reset(void)`

## `<nuttx/typed/backend/sync.h>`

Kernel/backend semaphore deadline helpers (`os_typed_sem_wait_deadline`, `os_typed_sem_drain`, restricted to kernel families/protocols and SoC drivers).

- **Functions**:
  - `os_typed_sem_wait_deadline(sem_t *sem, os_deadline deadline, uint8_t domain)`
  - `os_typed_sem_drain(sem_t *sem)`

## `<nuttx/typed/backend/uart.h>`

Intrusive `os_uart_backend` contract with split `tx_poll`/`tx_irq`/`tx_dma` and `rx_poll`/`rx_start_irq`/`rx_start_dma` primitive slots plus ISR callbacks.

- **Types**: `os_uart_rx_mode`, `os_uart_delimiter`, `os_uart_family_config_t`, `os_uart_port`, `os_uart_backend`, `os_uart_backend_ops`
- **Functions**:
  - `os_uart_backend_register(const os_device_desc *dev, os_uart_backend *hw)`
  - `os_uart_backend_rx_free_space(const os_uart_port *port)`
  - `os_uart_backend_rx_push(os_uart_port *port, const uint8_t *data, uint32_t len, uint32_t flags)`
  - `os_uart_backend_rx_event(os_uart_port *port, uint32_t flags)`
  - `os_uart_backend_rx_drop(os_uart_port *port, uint32_t dropped_bytes)`
  - `os_uart_backend_tx_done(os_uart_port *port)`
  - `os_uart_backend_tx_error(os_uart_port *port, uint32_t sent_bytes)`
  - `os_uart_family_reset(void)`

## `<nuttx/typed/backend/block_storage.h>`

Static storage definition `os_block_dev` (restricted to generated `typed_firmware.c` and block family runtime).

- **Types**: `struct os_block_port`, `os_block_dev`

## `<nuttx/typed/backend/mtd_storage.h>`

Static storage definition `os_mtd_dev` (restricted to generated `typed_firmware.c` and MTD family runtime).

- **Types**: `struct os_mtd_port`, `os_mtd_dev`

## `<nuttx/typed/backend/spi_storage.h>`

Static storage definition `os_spi_dev` (restricted to generated `typed_firmware.c` and SPI family runtime).

- **Types**: `os_spi_session_slot`, `struct os_spi_bus`, `os_spi_dev`
- **Macros**: `OS_SPI_MAX_SLAVE_SESSIONS`, `OS_SPI_DMA_DUMMY_BYTES`

## `<nuttx/typed/backend/uart_storage.h>`

Static storage definition `os_uart_dev` (restricted to generated `typed_firmware.c` and UART family runtime).

- **Types**: `struct os_uart_port`, `os_uart_dev`
