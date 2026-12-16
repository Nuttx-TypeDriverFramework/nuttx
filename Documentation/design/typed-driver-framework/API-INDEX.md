# Typed Driver Framework Public C API Index

> Auto-generated from `nuttx/include/nuttx/typed/**/*.h` by `nuttx/tools/generate_typed_api_index.py`.
> Do not hand-edit; regenerate via `python nuttx/tools/generate_typed_api_index.py`.

## Header Summary

| Include Path | Role |
|---|---|
| `<nuttx/typed/adc.h>` | Public typed adc API (`os_adc`, `os_adc_alias`, `os_adc_input_mode`). |
| `<nuttx/typed/adc_stream.h>` | Public typed adc stream API (`os_adc_stream`, `os_adc_stream_alias`, `os_adc_stream_flags`). |
| `<nuttx/typed/block.h>` | Public typed block API (`os_block`, `os_block_alias`, `os_block_media_kind`). |
| `<nuttx/typed/can.h>` | Public typed can API (`os_can`, `os_can_alias`, `os_can_frame_flags`). |
| `<nuttx/typed/console.h>` | Public typed console API (`os_console_early_initialize`, `os_console_late_initialize`). |
| `<nuttx/typed/crc.h>` | Public typed crc API (`os_crc`, `os_crc_alias`, `os_crc_caps`). |
| `<nuttx/typed/dac.h>` | Public typed dac API (`os_dac`, `os_dac_alias`, `os_dac_output_mode`). |
| `<nuttx/typed/display.h>` | Public typed display API (`os_display`, `os_display_alias`, `os_display_power_state`). |
| `<nuttx/typed/dma.h>` | Public typed dma API (`os_dma_dir`, `os_dma_heap_tier`, `os_dma_alloc_policy`). |
| `<nuttx/typed/driver.h>` | Public typed driver API (`os_driver`). |
| `<nuttx/typed/eth.h>` | Public typed eth API (`os_eth`, `os_eth_alias`, `os_eth_event_mask`). |
| `<nuttx/typed/gfx2d.h>` | Public typed gfx2d API (`os_gfx2d`, `os_gfx2d_alias`, `os_gfx2d_caps`). |
| `<nuttx/typed/gpio.h>` | Public typed gpio API (`os_gpio`, `os_gpio_alias`, `os_gpio_level`). |
| `<nuttx/typed/i2c.h>` | Public typed i2c API (`os_i2c`, `os_i2c_alias`, `os_i2c_slave_config`). |
| `<nuttx/typed/input.h>` | Public typed input API (`os_input`, `os_input_alias`, `os_input_kind`). |
| `<nuttx/typed/jpeg.h>` | Public typed jpeg API (`os_jpeg`, `os_jpeg_alias`, `os_jpeg_chroma`). |
| `<nuttx/typed/mtd.h>` | Public typed mtd API (`os_mtd`, `os_mtd_alias`, `os_mtd_caps`). |
| `<nuttx/typed/platform.h>` | Public typed platform API (`os_dtb_bytes`, `os_boot_flags`, `os_dtb_field_kind`). |
| `<nuttx/typed/provider.h>` | Public typed provider API (`os_resource_kind`, `os_provider`, `os_resource`). |
| `<nuttx/typed/pwm.h>` | Public typed pwm API (`os_pwm`, `os_pwm_alias`, `os_pwm_polarity`). |
| `<nuttx/typed/rng.h>` | Public typed rng API (`os_rng`, `os_rng_alias`, `os_rng_caps`). |
| `<nuttx/typed/rtc.h>` | Public typed rtc API (`os_rtc`, `os_rtc_alias`, `os_rtc_caps`). |
| `<nuttx/typed/spi.h>` | Public typed spi API (`os_spi`, `os_spi_alias`, `os_spi_mode`). |
| `<nuttx/typed/surface.h>` | Public typed surface API (`os_pixel_format`, `os_surface_flags`, `os_surface_map_mode`). |
| `<nuttx/typed/timer.h>` | Public typed timer API (`os_timer`, `os_timer_alias`, `os_timer_caps`). |
| `<nuttx/typed/types.h>` | Public typed types API (`os_status_code`, `os_error_domain`, `os_init_level`). |
| `<nuttx/typed/uart.h>` | Public typed uart API (`os_uart`, `os_uart_alias`, `os_uart_parity`). |
| `<nuttx/typed/usb_bulk.h>` | Public typed usb bulk API (`os_usb_bulk`, `os_usb_bulk_alias`, `os_usb_bulk_tx_flags`). |
| `<nuttx/typed/usb_dev.h>` | Public typed usb dev API (`os_usb_dev`, `os_usb_dev_alias`, `os_usb_dev_event_mask`). |
| `<nuttx/typed/usb_msc.h>` | Public typed usb msc API (`os_usb_msc`, `os_usb_msc_alias`, `os_usb_msc_event_mask`). |
| `<nuttx/typed/usb_net.h>` | Public typed usb net API (`os_usb_net`, `os_usb_net_alias`, `os_usb_net_event_mask`). |
| `<nuttx/typed/usb_serial.h>` | Public typed usb serial API (`os_usb_serial`, `os_usb_serial_alias`, `os_usb_serial_parity`). |
| `<nuttx/typed/usb_spec.h>` | Public typed usb spec API (`os_usb_speed`, `os_usb_ep_type`, `os_usb_dir`). |
| `<nuttx/typed/waitset.h>` | Strongly-typed zero-heap O(1) I/O multiplexing engine (os_waitset). |
| `<nuttx/typed/waitset_adapters.h>` | Header-only static inline adapters binding all 17 event-producing typed families to os_waitset. |
| `<nuttx/typed/wdt.h>` | Public typed wdt API (`os_wdt`, `os_wdt_alias`, `os_wdt_caps`). |
| `<nuttx/typed/backend/adc.h>` | Backend contract for adc (`os_adc_family_config_t`, `os_adc_dev`, `os_adc_backend`). |
| `<nuttx/typed/backend/adc_stream.h>` | Backend contract for adc stream (`os_adc_stream_family_config_t`, `os_adc_stream_dev`, `os_adc_stream_backend`). |
| `<nuttx/typed/backend/block.h>` | Backend contract for block (`os_block_family_config_t`, `os_block_port`, `os_block_backend`). |
| `<nuttx/typed/backend/can.h>` | Backend contract for can (`os_can_family_config_t`, `os_can_dev`, `os_can_backend`). |
| `<nuttx/typed/backend/console_transport.h>` | Transport-agnostic byte-stream contract for /dev/console (zero void*). |
| `<nuttx/typed/backend/crc.h>` | Backend contract for crc (`os_crc_dev`, `os_crc_backend`, `os_crc_family_config_t`). |
| `<nuttx/typed/backend/dac.h>` | Backend contract for dac (`os_dac_dev`, `os_dac_backend`, `os_dac_family_config_t`). |
| `<nuttx/typed/backend/display.h>` | Backend contract for display (`os_display_dev`, `os_display_backend`, `os_display_family_config_t`). |
| `<nuttx/typed/backend/eth.h>` | Backend contract for eth (`os_eth_family_config_t`, `os_eth_dev`, `os_eth_backend`). |
| `<nuttx/typed/backend/gfx2d.h>` | Backend contract for gfx2d (`os_gfx2d_dev`, `os_gfx2d_backend`, `os_gfx2d_family_config_t`). |
| `<nuttx/typed/backend/gpio.h>` | Backend contract for gpio (`os_gpio_phys_edge`, `os_gpio_family_config_t`, `os_gpio_dev`). |
| `<nuttx/typed/backend/i2c.h>` | Backend contract for i2c (`os_i2c_family_config_t`, `os_i2c_step_flags`, `os_i2c_step_desc`). |
| `<nuttx/typed/backend/input.h>` | Backend contract for input (`os_input_dev`, `os_input_backend`, `os_input_error_event`). |
| `<nuttx/typed/backend/irq_smp.h>` | Backend contract for irq smp (`os_irq_smp_slot`). |
| `<nuttx/typed/backend/jpeg.h>` | Backend contract for jpeg (`os_jpeg_dev`, `os_jpeg_backend`, `os_jpeg_family_config_t`). |
| `<nuttx/typed/backend/mtd.h>` | Backend contract for mtd (`os_mtd_family_config_t`, `os_mtd_port`, `os_mtd_backend`). |
| `<nuttx/typed/backend/netdev_bridge.h>` | Backend contract for netdev bridge (`os_netdev_bridge_wq`, `os_netdev_bridge`, `os_netdev_bridge_ops`). |
| `<nuttx/typed/backend/pwm.h>` | Backend contract for pwm (`os_pwm_family_config_t`, `os_pwm_dev`, `os_pwm_backend`). |
| `<nuttx/typed/backend/rng.h>` | Backend contract for rng (`os_rng_dev`, `os_rng_backend`, `os_rng_family_config_t`). |
| `<nuttx/typed/backend/rtc.h>` | Backend contract for rtc (`os_rtc_family_config_t`, `os_rtc_backend`, `os_rtc_backend_ops`). |
| `<nuttx/typed/backend/sdmmc.h>` | Backend contract for sdmmc (`os_sdmmc_bus_width`, `os_sdmmc_timing`, `os_sdmmc_media_policy`). |
| `<nuttx/typed/backend/spi.h>` | Backend contract for spi (`os_spi_family_config_t`, `os_spi_bus`, `os_spi_backend`). |
| `<nuttx/typed/backend/surface.h>` | Backend contract for surface (`os_surface_cpu_addr_uptr`, `os_surface_effective_align`, `os_surface_format_align`). |
| `<nuttx/typed/backend/sync.h>` | Backend contract for sync (`os_typed_cpu_relax`, `os_typed_abort_requested`, `os_typed_sem_wait_deadline`). |
| `<nuttx/typed/backend/timer.h>` | Backend contract for timer (`os_timer_dev`, `os_timer_backend`, `os_timer_family_config_t`). |
| `<nuttx/typed/backend/uart.h>` | Backend contract for uart (`os_uart_rx_mode`, `os_uart_delimiter`, `os_uart_family_config_t`). |
| `<nuttx/typed/backend/usb_dev.h>` | Backend contract for usb dev (`os_usb_dev_family_config_t`, `os_usb_dev_port`, `os_usb_udc_backend`). |
| `<nuttx/typed/backend/wdt.h>` | Backend contract for wdt (`os_wdt_family_config_t`, `os_wdt_hw_timing`, `os_wdt_backend_ops`). |
| `<nuttx/typed/backend/adc_storage.h>` | Runtime device layout definition `struct os_adc_dev` (restricted to generated `typed_firmware.c` and ADC family runtime). |
| `<nuttx/typed/backend/adc_stream_storage.h>` | Runtime device layout definition `struct os_adc_stream_dev` (restricted to generated `typed_firmware.c` and ADC_STREAM family runtime). |
| `<nuttx/typed/backend/block_storage.h>` | Runtime device layout definition `struct os_block_port` (restricted to generated `typed_firmware.c` and BLOCK family runtime). |
| `<nuttx/typed/backend/can_storage.h>` | Runtime device layout definition `struct os_can_dev` (restricted to generated `typed_firmware.c` and CAN family runtime). |
| `<nuttx/typed/backend/crc_storage.h>` | Runtime device layout definition `struct os_crc_dev` (restricted to generated `typed_firmware.c` and CRC family runtime). |
| `<nuttx/typed/backend/dac_storage.h>` | Runtime device layout definition `struct os_dac_dev` (restricted to generated `typed_firmware.c` and DAC family runtime). |
| `<nuttx/typed/backend/display_storage.h>` | Runtime device layout definition `os_display_slot_op` (restricted to generated `typed_firmware.c` and DISPLAY family runtime). |
| `<nuttx/typed/backend/eth_storage.h>` | Runtime device layout definition `struct os_eth_dev` (restricted to generated `typed_firmware.c` and ETH family runtime). |
| `<nuttx/typed/backend/gfx2d_storage.h>` | Runtime device layout definition `struct os_gfx2d_dev` (restricted to generated `typed_firmware.c` and GFX2D family runtime). |
| `<nuttx/typed/backend/gpio_storage.h>` | Runtime device layout definition `struct os_gpio_dev` (restricted to generated `typed_firmware.c` and GPIO family runtime). |
| `<nuttx/typed/backend/i2c_storage.h>` | Runtime device layout definition `struct os_i2c_bus` (restricted to generated `typed_firmware.c` and I2C family runtime). |
| `<nuttx/typed/backend/input_storage.h>` | Runtime device layout definition `struct os_input_dev` (restricted to generated `typed_firmware.c` and INPUT family runtime). |
| `<nuttx/typed/backend/jpeg_storage.h>` | Runtime device layout definition `struct os_jpeg_dev` (restricted to generated `typed_firmware.c` and JPEG family runtime). |
| `<nuttx/typed/backend/mtd_storage.h>` | Runtime device layout definition `struct os_mtd_port` (restricted to generated `typed_firmware.c` and MTD family runtime). |
| `<nuttx/typed/backend/pwm_storage.h>` | Runtime device layout definition `struct os_pwm_dev` (restricted to generated `typed_firmware.c` and PWM family runtime). |
| `<nuttx/typed/backend/rng_storage.h>` | Runtime device layout definition `struct os_rng_dev` (restricted to generated `typed_firmware.c` and RNG family runtime). |
| `<nuttx/typed/backend/rtc_storage.h>` | Runtime device layout definition `os_rtc_dev` (restricted to generated `typed_firmware.c` and RTC family runtime). |
| `<nuttx/typed/backend/spi_storage.h>` | Runtime device layout definition `struct os_spi_bus` (restricted to generated `typed_firmware.c` and SPI family runtime). |
| `<nuttx/typed/backend/timer_storage.h>` | Runtime device layout definition `struct os_timer_dev` (restricted to generated `typed_firmware.c` and TIMER family runtime). |
| `<nuttx/typed/backend/uart_storage.h>` | Runtime device layout definition `struct os_uart_port` (restricted to generated `typed_firmware.c` and UART family runtime). |
| `<nuttx/typed/backend/usb_bulk_storage.h>` | Runtime device layout definition `os_usb_bulk_family_config_t` (restricted to generated `typed_firmware.c` and USB_BULK family runtime). |
| `<nuttx/typed/backend/usb_dev_storage.h>` | Runtime device layout definition `os_usb_dev_phase` (restricted to generated `typed_firmware.c` and USB_DEV family runtime). |
| `<nuttx/typed/backend/usb_msc_storage.h>` | Runtime device layout definition `os_usb_msc_family_config_t` (restricted to generated `typed_firmware.c` and USB_MSC family runtime). |
| `<nuttx/typed/backend/usb_net_storage.h>` | Runtime device layout definition `os_usb_net_family_config_t` (restricted to generated `typed_firmware.c` and USB_NET family runtime). |
| `<nuttx/typed/backend/usb_serial_storage.h>` | Runtime device layout definition `os_usb_serial_family_config_t` (restricted to generated `typed_firmware.c` and USB_SERIAL family runtime). |
| `<nuttx/typed/backend/wdt_storage.h>` | Runtime device layout definition `struct os_wdt_dev` (restricted to generated `typed_firmware.c` and WDT family runtime). |

## `<nuttx/typed/adc.h>`

Public typed adc API (`os_adc`, `os_adc_alias`, `os_adc_input_mode`).

- **Types**: `os_adc`, `os_adc_alias`, `os_adc_input_mode`, `os_adc_internal_kind`, `os_adc_info`, `os_adc_state`
- **Macros**: `OS_ADC_INVALID`
- **Functions**:
  - `os_adc_open(const os_adc_alias *alias, os_adc *out)`
  - `os_adc_open_path(const char *path, os_adc *out)`
  - `os_adc_open_device(const struct os_device_desc *dev, os_adc *out)`
  - `os_adc_close(os_adc adc, os_deadline deadline)`
  - `os_adc_get_info(os_adc adc, os_adc_info *out)`
  - `os_adc_get_state(os_adc adc, os_adc_state *out)`
  - `os_adc_abort(os_adc adc)`
  - `os_adc_read_raw(os_adc adc, int32_t *out_raw, os_deadline deadline)`
  - `os_adc_read_uv(os_adc adc, int32_t *out_uv, os_deadline deadline)`
  - `os_adc_sample_group_raw(os_adc adc, int32_t *out_raw, uint32_t count, os_deadline deadline)`
  - `os_adc_read_vref_uv(os_adc vrefint_adc, uint32_t *out_vref_uv, os_deadline deadline)`
  - `os_adc_read_temp_mc(os_adc temp_adc, uint32_t vref_uv, int32_t *out_mc, os_deadline deadline)`
  - `os_adc_calibrate(os_adc adc, os_deadline deadline)`

## `<nuttx/typed/adc_stream.h>`

Public typed adc stream API (`os_adc_stream`, `os_adc_stream_alias`, `os_adc_stream_flags`).

- **Types**: `os_adc_stream`, `os_adc_stream_alias`, `os_adc_stream_flags`, `os_adc_stream_rx_info`, `os_adc_stream_event_mask`, `os_adc_stream_listener`, `os_adc_stream_info`, `os_adc_stream_state`
- **Macros**: `OS_ADC_STREAM_INVALID`, `OS_ADC_STREAM_EV_ALL`
- **Functions**:
  - `os_adc_stream_open(const os_adc_stream_alias *alias, os_adc_stream *out)`
  - `os_adc_stream_open_path(const char *path, os_adc_stream *out)`
  - `os_adc_stream_open_device(const struct os_device_desc *dev, os_adc_stream *out)`
  - `os_adc_stream_close(os_adc_stream stream, os_deadline deadline)`
  - `os_adc_stream_get_info(os_adc_stream stream, os_adc_stream_info *out)`
  - `os_adc_stream_get_state(os_adc_stream stream, os_adc_stream_state *out)`
  - `os_adc_stream_set_listener(os_adc_stream stream, os_adc_stream_listener *listener, uint32_t event_mask)`
  - `os_adc_stream_read(os_adc_stream stream, uint16_t *samples, uint32_t sample_cap, os_deadline deadline, os_adc_stream_rx_info *out_info)`
  - `os_adc_stream_abort(os_adc_stream stream)`

## `<nuttx/typed/block.h>`

Public typed block API (`os_block`, `os_block_alias`, `os_block_media_kind`).

- **Types**: `os_block`, `os_block_alias`, `os_block_media_kind`, `os_block_flags`, `os_block_info`, `os_block_event_mask`, `os_block_state`, `os_block_listener`, `os_block_media_state`, `os_block_automount_info`
- **Macros**: `OS_BLOCK_INVALID`, `OS_BLOCK_EV_ALL`
- **Functions**:
  - `os_block_open(const os_block_alias *alias, os_block *out)`
  - `os_block_open_path(const char *path, os_block *out)`
  - `os_block_open_device(const struct os_device_desc *dev, os_block *out)`
  - `os_block_close(os_block blk, os_deadline deadline)`
  - `os_block_get_info(os_block blk, os_block_info *out)`
  - `os_block_get_state(os_block blk, os_block_state *out)`
  - `os_block_read(os_block blk, uint64_t start_lba, uint8_t *buf, uint32_t sector_count, os_deadline deadline)`
  - `os_block_write(os_block blk, uint64_t start_lba, const uint8_t *buf, uint32_t sector_count, os_deadline deadline)`
  - `os_block_sync(os_block blk, os_deadline deadline)`
  - `os_block_trim(os_block blk, uint64_t start_lba, uint64_t sector_count, os_deadline deadline)`
  - `os_block_abort(os_block blk)`
  - `os_block_set_listener(os_block blk, os_block_listener *listener, uint32_t event_mask)`
  - `os_block_watch_media(const os_block_alias *alias, os_block_listener *listener, uint32_t event_mask, os_block_media_state *out_initial_state)`
  - `os_block_watch_media_path(const char *path, os_block_listener *listener, uint32_t event_mask, os_block_media_state *out_initial_state)`
  - `os_block_watch_media_device(const struct os_device_desc *dev, os_block_listener *listener, uint32_t event_mask, os_block_media_state *out_initial_state)`
  - `os_block_unwatch_media(const os_block_alias *alias, os_block_listener *listener)`
  - `os_block_unwatch_media_path(const char *path, os_block_listener *listener)`
  - `os_block_unwatch_media_device(const struct os_device_desc *dev, os_block_listener *listener)`
  - `os_block_automount_start(const os_block_alias *alias, const char *mount_point, const char *fstype)`
  - `os_block_automount_start_path(const char *path, const char *mount_point, const char *fstype)`
  - `os_block_automount_stop_all(void)`
  - `os_block_automount_stop_alias(const os_block_alias *alias)`
  - `os_block_automount_stop_path(const char *path)`
  - `os_block_automount_suspend(const os_block_alias *alias, bool force)`
  - `os_block_automount_resume(const os_block_alias *alias)`
  - `os_block_automount_suspend_path(const char *path, bool force)`
  - `os_block_automount_resume_path(const char *path)`
  - `os_block_automount_get_info_alias(const os_block_alias *alias, os_block_automount_info *out, char *dev_path_buf, size_t dev_path_buf_size, char *mount_point_buf, size_t mount_point_buf_size)`
  - `os_block_automount_get_info_path(const char *path, os_block_automount_info *out, char *dev_path_buf, size_t dev_path_buf_size, char *mount_point_buf, size_t mount_point_buf_size)`
  - `os_block_automount_count(void)`
  - `os_block_automount_get_info_at(uint32_t index, os_block_automount_info *out, char *dev_path_buf, size_t dev_path_buf_size, char *mount_point_buf, size_t mount_point_buf_size)`

## `<nuttx/typed/can.h>`

Public typed can API (`os_can`, `os_can_alias`, `os_can_frame_flags`).

- **Types**: `os_can`, `os_can_alias`, `os_can_frame_flags`, `os_can_frame`, `os_can_mode`, `os_can_id_type`, `os_can_filter_kind`, `os_can_filter_action`, `os_can_filter`, `os_can_non_match_policy`, `os_can_global_filter`, `os_can_bus_state`, `os_can_lec`, `os_can_error_detail`, `os_can_info`, `os_can_state`, `os_can_event_mask`, `os_can_listener`
- **Macros**: `OS_CAN_MAX_DATA_LEN`, `OS_CAN_CLASSIC_MAX_LEN`, `OS_CAN_STD_ID_MAX`, `OS_CAN_EXT_ID_MAX`, `OS_CAN_FILTER_IDX_NONE`, `OS_CAN_INVALID`, `OS_CAN_EV_ALL`
- **Functions**:
  - `os_can_dlc_to_len(uint8_t dlc, bool is_fd)`
  - `os_can_len_to_dlc(uint8_t len, bool is_fd, uint8_t *out_dlc)`
  - `os_can_result_detail(os_result res)`
  - `os_can_open(const os_can_alias *alias, os_can *out)`
  - `os_can_open_path(const char *path, os_can *out)`
  - `os_can_open_device(const struct os_device_desc *dev, os_can *out)`
  - `os_can_close(os_can can, os_deadline deadline)`
  - `os_can_send(os_can can, const os_can_frame *frame, os_deadline deadline)`
  - `os_can_drain(os_can can, os_deadline deadline)`
  - `os_can_read(os_can can, os_can_frame *out_frame, os_deadline deadline)`
  - `os_can_read_batch(os_can can, os_can_frame *out_frames, uint32_t max_frames, os_deadline deadline, uint32_t *out_count)`
  - `os_can_abort(os_can can)`
  - `os_can_set_listener(os_can can, os_can_listener *listener, uint32_t event_mask)`
  - `os_can_set_filters(os_can can, const os_can_filter *filters, uint32_t count, const os_can_global_filter *global_policy)`
  - `os_can_set_mode(os_can can, os_can_mode mode)`
  - `os_can_recover_bus_off(os_can can, os_deadline deadline)`
  - `os_can_get_info(os_can can, os_can_info *out)`
  - `os_can_get_state(os_can can, os_can_state *out)`

## `<nuttx/typed/console.h>`

Public typed console API (`os_console_early_initialize`, `os_console_late_initialize`).

- **Functions**:
  - `os_console_early_initialize(void)`
  - `os_console_late_initialize(void)`

## `<nuttx/typed/crc.h>`

Public typed crc API (`os_crc`, `os_crc_alias`, `os_crc_caps`).

- **Types**: `os_crc`, `os_crc_alias`, `os_crc_caps`, `os_crc_preset`, `os_crc_error_detail`, `os_crc_config`, `os_crc_stream`, `os_crc_info`, `os_crc_state`
- **Macros**: `OS_CRC_INVALID`, `OS_CRC_WIDTH_BIT(bits)`
- **Functions**:
  - `os_crc_result_detail(os_result res)`
  - `os_crc_open(const os_crc_alias *alias, os_crc *out)`
  - `os_crc_open_path(const char *path, os_crc *out)`
  - `os_crc_open_device(const struct os_device_desc *dev, os_crc *out)`
  - `os_crc_close(os_crc crc, os_deadline deadline)`
  - `os_crc_abort(os_crc crc)`
  - `os_crc_get_info(os_crc crc, os_crc_info *out)`
  - `os_crc_get_state(os_crc crc, os_crc_state *out)`
  - `os_crc_config_from_preset(os_crc_preset preset, os_crc_config *out_cfg)`
  - `os_crc_stream_init(os_crc_stream *stream, const os_crc_config *cfg)`
  - `os_crc_stream_finish(const os_crc_stream *stream, uint32_t *out_crc)`
  - `os_crc_stream_update_timed(os_crc crc, os_crc_stream *stream, const uint8_t *data, size_t len, os_deadline deadline)`
  - `os_crc_compute_timed(os_crc crc, const os_crc_config *cfg, const uint8_t *data, size_t len, uint32_t *out_crc, os_deadline deadline)`
  - `os_crc_stream_update(os_crc crc, os_crc_stream *stream, const uint8_t *data, size_t len)`
  - `os_crc_compute(os_crc crc, const os_crc_config *cfg, const uint8_t *data, size_t len, uint32_t *out_crc)`

## `<nuttx/typed/dac.h>`

Public typed dac API (`os_dac`, `os_dac_alias`, `os_dac_output_mode`).

- **Types**: `os_dac`, `os_dac_alias`, `os_dac_output_mode`, `os_dac_stream_mode`, `os_dac_stream_state`, `os_dac_caps`, `os_dac_event_mask`, `os_dac_error_detail`, `os_dac_listener`, `os_dac_info`, `os_dac_state`
- **Macros**: `OS_DAC_INVALID`, `OS_DAC_MAX_CHANNELS`, `OS_DAC_EV_ALL`
- **Functions**:
  - `os_dac_result_detail(os_result res)`
  - `os_dac_pack_dual_u16(uint16_t ch0_code, uint16_t ch1_code)`
  - `os_dac_pack_dual_12b(uint16_t ch0_code, uint16_t ch1_code)`
  - `os_dac_open(const os_dac_alias *alias, os_dac *out)`
  - `os_dac_open_path(const char *path, os_dac *out)`
  - `os_dac_open_device(const struct os_device_desc *dev, os_dac *out)`
  - `os_dac_close(os_dac dac, os_deadline deadline)`
  - `os_dac_abort(os_dac dac)`
  - `os_dac_get_info(os_dac dac, os_dac_info *out)`
  - `os_dac_get_state(os_dac dac, os_dac_state *out)`
  - `os_dac_write_raw(os_dac dac, uint8_t channel, uint32_t raw_code)`
  - `os_dac_write_mv(os_dac dac, uint8_t channel, uint32_t millivolts)`
  - `os_dac_write_dual_raw(os_dac dac, uint32_t raw0, uint32_t raw1)`
  - `os_dac_write_dual_mv(os_dac dac, uint32_t mv0, uint32_t mv1)`
  - `os_dac_read_output_raw(os_dac dac, uint8_t channel, uint32_t *out_raw)`
  - `os_dac_calibrate(os_dac dac, os_deadline deadline)`
  - `os_dac_stream_set_listener(os_dac dac, os_dac_listener *listener, uint32_t event_mask)`
  - `os_dac_stream_start_u16(os_dac dac, uint8_t channel, const uint16_t *samples, uint32_t sample_count, os_dac_stream_mode mode)`
  - `os_dac_stream_start_dual(os_dac dac, const uint32_t *packed_samples, uint32_t frame_count, os_dac_stream_mode mode)`
  - `os_dac_stream_commit_region(os_dac dac, uint32_t sample_offset, uint32_t sample_count)`
  - `os_dac_stream_stop(os_dac dac, os_deadline deadline)`
  - `os_dac_stream_alloc_u16(os_dac dac, uint32_t sample_count, uint16_t **out_buf)`
  - `os_dac_stream_alloc_dual(os_dac dac, uint32_t frame_count, uint32_t **out_buf)`
  - `os_dac_stream_free_u16(uint16_t *buf)`
  - `os_dac_stream_free_dual(uint32_t *buf)`

## `<nuttx/typed/display.h>`

Public typed display API (`os_display`, `os_display_alias`, `os_display_power_state`).

- **Types**: `os_display`, `os_display_alias`, `os_display_power_state`, `os_display_caps`, `os_display_blend_mode`, `os_display_layer_cfg`, `os_display_present_mode`, `os_display_event_mask`, `os_display_listener`, `os_display_info`, `os_display_state`
- **Macros**: `OS_DISPLAY_INVALID`, `OS_DISPLAY_MAX_LAYERS_ABI`, `OS_DISPLAY_EV_ALL`, `OS_DISPLAY_BRIGHTNESS_MAX_PPM`
- **Functions**:
  - `os_display_open(const os_display_alias *alias, os_display *out)`
  - `os_display_open_path(const char *path, os_display *out)`
  - `os_display_open_device(const struct os_device_desc *dev, os_display *out)`
  - `os_display_close(os_display disp, os_deadline deadline)`
  - `os_display_abort(os_display disp)`
  - `os_display_get_info(os_display disp, os_display_info *out)`
  - `os_display_get_state(os_display disp, os_display_state *out)`
  - `os_display_set_power(os_display disp, os_display_power_state state, os_deadline deadline)`
  - `os_display_set_brightness(os_display disp, uint32_t brightness_ppm)`
  - `os_display_fb_alloc(os_display disp, const os_surface_spec *spec, os_surface *out_fb)`
  - `os_display_fb_free(os_display disp, os_surface *fb)`
  - `os_display_fb_wrap(os_display disp, uint8_t *cpu_addr, uint32_t size_bytes, uint32_t stride_bytes, const os_surface_spec *spec, os_surface *out_fb)`
  - `os_display_fb_in_use(os_display disp, const os_surface *fb)`
  - `os_display_commit(os_display disp, const os_display_layer_cfg *layers, uint32_t layer_count, os_display_present_mode mode, os_deadline deadline)`
  - `os_display_present(os_display disp, os_surface *fb, const os_rect *dirty_rects, uint32_t dirty_count, os_display_present_mode mode, os_deadline deadline)`
  - `os_display_wait_vsync(os_display disp, uint64_t *out_vsync_seq, os_deadline deadline)`
  - `os_display_set_listener(os_display disp, os_display_listener *listener, uint32_t event_mask)`

## `<nuttx/typed/dma.h>`

Public typed dma API (`os_dma_dir`, `os_dma_heap_tier`, `os_dma_alloc_policy`).

- **Types**: `os_dma_dir`, `os_dma_heap_tier`, `os_dma_alloc_policy`, `os_dma_sync_op`, `os_memory_access`, `os_cache_policy`, `os_memory_window`, `os_cache_ops`, `os_transport_mode`, `os_family_dma_caps`, `os_dma_heap_desc`, `os_onchip_heap_entry`, `os_onchip_heap_table_header`, `os_memory_topology`, `os_dma_mapping`, `os_dma_mapping_info`, `os_dma_stream`, `os_dma_heap_info`
- **Macros**: `OS_DMA_MASTER_CPU`, `OS_CACHE_ALIGNED(n)`, `OS_ONCHIP_HEAP_TABLE_MAGIC`, `OS_ONCHIP_HEAP_TABLE_VERSION`, `OS_ONCHIP_HEAPS_ATTR`, `OS_DMA_MAPPING_ACTIVE_MAGIC`, `OS_DMA_MAPPING_NONE`
- **Functions**:
  - `os_onchip_heap_table_entries(const os_onchip_heap_table_header *hdr)`
  - `os_dma_mapping_is_active(const os_dma_mapping *mapping)`
  - `os_dma_reset(void)`
  - `os_dma_set_memory_topology(const os_memory_topology *topo)`
  - `os_dma_get_memory_topology(void)`
  - `os_dma_cache_line_bytes(void)`
  - `os_dma_max_bounce_block(uint8_t master_id)`
  - `os_dma_validate_onchip_heap_table(const os_onchip_heap_table_header *hdr)`
  - `os_dma_apply_onchip_heaps(const os_onchip_heap_table_header *hdr)`
  - `os_dma_register_heap(const os_dma_heap_desc *desc)`
  - `os_dma_unregister_heap(const char *heap_name)`
  - `os_dma_alloc(uint8_t master_id, os_dma_alloc_policy policy, size_t bytes, size_t align, uint8_t **out_cpu_addr, uintptr_t *out_dma_addr)`
  - `os_dma_resolve_range(uint8_t master_id, uintptr_t cpu_addr, size_t len, uint8_t req_access, uintptr_t *out_dma_addr)`
  - `os_dma_check_cpu_access(uintptr_t addr, size_t len, uint8_t req_access)`
  - `os_dma_sync_range(uintptr_t cpu_addr, size_t len, os_dma_sync_op op)`
  - `os_dma_alloc_from_heap(const char *heap_name, size_t bytes, size_t align, uint8_t **out_cpu_addr, uintptr_t *out_dma_addr)`
  - `os_dma_free(uint8_t *cpu_addr)`
  - `os_dma_update_window_policy(uintptr_t cpu_base, size_t size, uint8_t access, os_cache_policy cache_policy, uint16_t cache_line_bytes)`
  - `os_dma_heap_count(void)`
  - `os_dma_get_heap_info(uint32_t index, os_dma_heap_info *out, char *name_buf, size_t name_buf_size)`
  - `os_dma_reset_heaps(void)`
  - `os_dma_prepare_tx(uint8_t master_id, const uint8_t *buf, uint32_t len, uint16_t align_bytes, bool allow_bounce, os_dma_mapping *out_mapping)`
  - `os_dma_prepare_rx(uint8_t master_id, uint8_t *buf, uint32_t len, uint16_t align_bytes, bool allow_bounce, os_dma_mapping *out_mapping)`
  - `os_dma_mapping_get_info(const os_dma_mapping *mapping, os_dma_mapping_info *out)`
  - `os_dma_mapping_complete(os_dma_mapping *mapping, uint32_t valid_bytes, bool hardware_quiesced)`
  - `os_dma_mapping_release(os_dma_mapping *mapping)`
  - `os_dma_stream_init_tx(os_dma_stream *stream, uint8_t master_id, const uint8_t *buf, uint32_t len, uint16_t align_bytes, uint32_t max_step_bytes, bool allow_bounce)`
  - `os_dma_stream_init_rx(os_dma_stream *stream, uint8_t master_id, uint8_t *buf, uint32_t len, uint16_t align_bytes, uint32_t max_step_bytes, bool allow_bounce)`
  - `os_dma_stream_next(os_dma_stream *stream, os_dma_mapping_info *out_seg)`
  - `os_dma_stream_complete_step(os_dma_stream *stream, uint32_t valid_bytes, bool hardware_quiesced)`
  - `os_dma_stream_close(os_dma_stream *stream)`
  - `os_dma_prepare_circular_rx(uint8_t master_id, uint8_t *ring_cpu, uint32_t ring_bytes, uint16_t align_bytes, uint32_t max_step_bytes, uintptr_t *out_bus_addr)`
  - `os_dma_invalidate_circular_range(const uint8_t *ring_cpu, uint32_t ring_bytes, uint32_t offset, uint32_t count)`
  - `os_dma_prepare_fixed_byte(uint8_t master_id, os_dma_dir dir, uint8_t *local_line, uint32_t local_bytes, uint8_t fill_byte, uint16_t align_bytes, uintptr_t *out_bus_addr, os_dma_mapping *out_fallback_mapping)`

## `<nuttx/typed/driver.h>`

Public typed driver API (`os_driver`).

- **Types**: `os_driver`
- **Macros**: `OS_DRIVER_FLAG_NO_OVERLAY`, `OS_DRIVER_CONFIG_TYPE(sym, cfg_type)`, `OS_DRIVER_DECLARE(sym, cfg_type)`, `OS_DRIVER_DECLARE_NO_CONFIG(sym)`, `OS_DRIVER(sym, cfg_type, probe_fn)`, `OS_DRIVER_NO_CONFIG(sym, probe_fn)`, `OS_DRIVER_WITH_PRIV(sym, cfg_type, priv_type, probe_fn)`, `OS_DRIVER_NO_MMIO_EX(sym, cfg_type, probe_fn, flags_val, max_irqs_val)`, `OS_DRIVER_EX(sym, cfg_type, probe_fn, flags_val, max_irqs_val, mmio_fn)`, `OS_DRIVER_WITH_PRIV_NO_MMIO_EX(sym, cfg_type, priv_type, probe_fn, flags_val, max_irqs_val)`, `OS_DRIVER_WITH_PRIV_EX(sym, cfg_type, priv_type, probe_fn, flags_val, max_irqs_val, mmio_fn)`

## `<nuttx/typed/eth.h>`

Public typed eth API (`os_eth`, `os_eth_alias`, `os_eth_event_mask`).

- **Types**: `os_eth`, `os_eth_alias`, `os_eth_event_mask`, `os_eth_listener`, `os_eth_info`, `os_eth_state`
- **Macros**: `OS_ETH_INVALID`, `OS_ETH_EV_ALL`
- **Functions**:
  - `os_eth_open(const os_eth_alias *alias, os_eth *out)`
  - `os_eth_open_path(const char *path, os_eth *out)`
  - `os_eth_open_device(const struct os_device_desc *dev, os_eth *out)`
  - `os_eth_close(os_eth eth, os_deadline deadline)`
  - `os_eth_get_info(os_eth eth, os_eth_info *out)`
  - `os_eth_get_state(os_eth eth, os_eth_state *out)`
  - `os_eth_set_listener(os_eth eth, os_eth_listener *listener, uint32_t event_mask)`
  - `os_eth_phy_read(os_eth eth, uint8_t reg, uint16_t *out_val)`
  - `os_eth_phy_write(os_eth eth, uint8_t reg, uint16_t val)`

## `<nuttx/typed/gfx2d.h>`

Public typed gfx2d API (`os_gfx2d`, `os_gfx2d_alias`, `os_gfx2d_caps`).

- **Types**: `os_gfx2d`, `os_gfx2d_alias`, `os_gfx2d_caps`, `os_gfx2d_op`, `os_gfx2d_alpha_mode`, `os_gfx2d_error_detail`, `os_gfx2d_cmd_fill`, `os_gfx2d_cmd_fill_blend`, `os_gfx2d_cmd_blit`, `os_gfx2d_cmd_blend`, `os_gfx2d_cmd_blend_bg`, `os_gfx2d_cmd_mask_blend`, `os_gfx2d_cmd`, `os_gfx2d_info`, `os_gfx2d_state`
- **Macros**: `OS_GFX2D_INVALID`
- **Functions**:
  - `os_gfx2d_result_detail(os_result res)`
  - `os_gfx2d_open(const os_gfx2d_alias *alias, os_gfx2d *out)`
  - `os_gfx2d_open_path(const char *path, os_gfx2d *out)`
  - `os_gfx2d_open_device(const struct os_device_desc *dev, os_gfx2d *out)`
  - `os_gfx2d_close(os_gfx2d gfx, os_deadline deadline)`
  - `os_gfx2d_abort(os_gfx2d gfx)`
  - `os_gfx2d_get_info(os_gfx2d gfx, os_gfx2d_info *out)`
  - `os_gfx2d_get_state(os_gfx2d gfx, os_gfx2d_state *out)`
  - `os_gfx2d_surface_alloc(os_gfx2d gfx, const os_surface_spec *spec, os_dma_alloc_policy policy, os_surface *out_surf)`
  - `os_gfx2d_surface_wrap(os_gfx2d gfx, uint8_t *cpu_addr, uint32_t size_bytes, uint32_t stride_bytes, const os_surface_spec *spec, os_surface *out_surf)`
  - `os_gfx2d_submit_batch(os_gfx2d gfx, const os_gfx2d_cmd *cmds, uint32_t count, uint32_t *out_completed, os_deadline deadline)`
  - `os_gfx2d_submit(os_gfx2d gfx, const os_gfx2d_cmd *cmd, os_deadline deadline)`
  - `os_gfx2d_fill(os_gfx2d gfx, os_surface *dst, os_rect rect, uint32_t color_argb8888, os_deadline deadline)`
  - `os_gfx2d_fill_blend(os_gfx2d gfx, os_surface *dst, os_rect rect, uint32_t color_argb8888, os_deadline deadline)`
  - `os_gfx2d_blit(os_gfx2d gfx, os_surface *dst, uint16_t dst_x, uint16_t dst_y, os_surface *src, os_rect src_rect, os_deadline deadline)`
  - `os_gfx2d_blend(os_gfx2d gfx, os_surface *dst, uint16_t dst_x, uint16_t dst_y, os_surface *fg, os_rect fg_rect, uint8_t opacity, os_deadline deadline)`
  - `os_gfx2d_blend_bg(os_gfx2d gfx, os_surface *dst, uint16_t dst_x, uint16_t dst_y, os_surface *fg, os_rect fg_rect, uint32_t bg_color_argb8888, uint8_t opacity, os_deadline deadline)`
  - `os_gfx2d_draw_mask(os_gfx2d gfx, os_surface *dst, uint16_t dst_x, uint16_t dst_y, os_surface *mask, os_rect mask_rect, uint32_t color_argb8888, os_deadline deadline)`

## `<nuttx/typed/gpio.h>`

Public typed gpio API (`os_gpio`, `os_gpio_alias`, `os_gpio_level`).

- **Types**: `os_gpio`, `os_gpio_alias`, `os_gpio_level`, `os_gpio_direction`, `os_gpio_drive`, `os_gpio_pull`, `os_gpio_edge`, `os_gpio_caps`, `os_gpio_event`, `os_gpio_listener`, `os_gpio_info`, `os_gpio_state`
- **Macros**: `OS_GPIO_INVALID`, `OS_GPIO_EV_ALL`
- **Functions**:
  - `os_gpio_open(const os_gpio_alias *alias, os_gpio *out)`
  - `os_gpio_open_path(const char *path, os_gpio *out)`
  - `os_gpio_open_device(const struct os_device_desc *dev, os_gpio *out)`
  - `os_gpio_close(os_gpio gpio, os_deadline deadline)`
  - `os_gpio_read(os_gpio gpio, os_gpio_level *out_level)`
  - `os_gpio_write(os_gpio gpio, os_gpio_level level)`
  - `os_gpio_toggle(os_gpio gpio)`
  - `os_gpio_get_info(os_gpio gpio, os_gpio_info *out)`
  - `os_gpio_get_state(os_gpio gpio, os_gpio_state *out)`
  - `os_gpio_set_listener(os_gpio gpio, os_gpio_listener *listener, uint32_t edge_mask)`
  - `os_gpio_wait_edge(os_gpio gpio, uint32_t edge_mask, os_gpio_event *out_event, os_deadline deadline)`
  - `os_gpio_abort(os_gpio gpio)`

## `<nuttx/typed/i2c.h>`

Public typed i2c API (`os_i2c`, `os_i2c_alias`, `os_i2c_slave_config`).

- **Types**: `os_i2c`, `os_i2c_alias`, `os_i2c_slave_config`, `os_i2c_msg_dir`, `os_i2c_msg_flags`, `os_i2c_msg`, `os_i2c_error_detail`, `os_i2c_info`, `os_i2c_state`
- **Macros**: `OS_I2C_INVALID`
- **Functions**:
  - `os_i2c_result_detail(os_result res)`
  - `os_i2c_open(const os_i2c_alias *alias, const os_i2c_slave_config *slave, os_i2c *out)`
  - `os_i2c_open_path(const char *path, const os_i2c_slave_config *slave, os_i2c *out)`
  - `os_i2c_open_device(const struct os_device_desc *bus_dev, const os_i2c_slave_config *slave, os_i2c *out)`
  - `os_i2c_close(os_i2c i2c, os_deadline deadline)`
  - `os_i2c_probe(os_i2c i2c, os_deadline deadline)`
  - `os_i2c_write(os_i2c i2c, const uint8_t *tx_buf, uint32_t len, os_deadline deadline)`
  - `os_i2c_read(os_i2c i2c, uint8_t *rx_buf, uint32_t len, os_deadline deadline)`
  - `os_i2c_write_read(os_i2c i2c, const uint8_t *tx_buf, uint32_t tx_len, uint8_t *rx_buf, uint32_t rx_len, os_deadline deadline)`
  - `os_i2c_transfer(os_i2c i2c, const os_i2c_msg *msgs, uint32_t msg_count, os_deadline deadline)`
  - `os_i2c_recover_bus(os_i2c i2c, os_deadline deadline)`
  - `os_i2c_abort(os_i2c i2c)`
  - `os_i2c_get_info(os_i2c i2c, os_i2c_info *out)`
  - `os_i2c_get_state(os_i2c i2c, os_i2c_state *out)`

## `<nuttx/typed/input.h>`

Public typed input API (`os_input`, `os_input_alias`, `os_input_kind`).

- **Types**: `os_input`, `os_input_alias`, `os_input_kind`, `os_input_action`, `os_input_event_flags`, `os_input_transform_flags`, `os_input_power_state`, `os_input_caps`, `os_input_event_mask`, `os_input_error_detail`, `os_input_rel_axis`, `os_input_event`, `os_input_touch_point`, `os_input_touch_snapshot`, `os_input_transform`, `os_input_info`, `os_input_state`, `os_input_listener`
- **Macros**: `OS_INPUT_INVALID`, `OS_INPUT_MAX_TOUCH_POINTS`, `OS_INPUT_KIND_BIT(k)`, `OS_INPUT_XFORM_MASK`, `OS_INPUT_EV_ALL`
- **Functions**:
  - `os_input_result_detail(os_result res)`
  - `os_input_open(const os_input_alias *alias, os_input *out)`
  - `os_input_open_path(const char *path, os_input *out)`
  - `os_input_open_device(const struct os_device_desc *dev, os_input *out)`
  - `os_input_close(os_input input, os_deadline deadline)`
  - `os_input_abort(os_input input)`
  - `os_input_read(os_input input, os_input_event *events, uint32_t capacity, uint32_t *out_count, os_deadline deadline)`
  - `os_input_get_touch_state(os_input input, os_input_touch_snapshot *out)`
  - `os_input_flush(os_input input)`
  - `os_input_get_info(os_input input, os_input_info *out)`
  - `os_input_get_state(os_input input, os_input_state *out)`
  - `os_input_get_transform(os_input input, os_input_transform *out)`
  - `os_input_set_transform(os_input input, const os_input_transform *transform)`
  - `os_input_set_power(os_input input, os_input_power_state state)`
  - `os_input_hw_reset(os_input input)`
  - `os_input_set_listener(os_input input, os_input_listener *listener, uint32_t event_mask)`

## `<nuttx/typed/jpeg.h>`

Public typed jpeg API (`os_jpeg`, `os_jpeg_alias`, `os_jpeg_chroma`).

- **Types**: `os_jpeg`, `os_jpeg_alias`, `os_jpeg_chroma`, `os_jpeg_caps`, `os_jpeg_error_detail`, `os_jpeg_image_info`, `os_jpeg_decode_opts`, `os_jpeg_encode_opts`, `os_jpeg_info`, `os_jpeg_state`
- **Macros**: `OS_JPEG_INVALID`
- **Functions**:
  - `os_jpeg_result_detail(os_result res)`
  - `os_jpeg_open(const os_jpeg_alias *alias, os_jpeg *out)`
  - `os_jpeg_open_path(const char *path, os_jpeg *out)`
  - `os_jpeg_open_device(const struct os_device_desc *dev, os_jpeg *out)`
  - `os_jpeg_close(os_jpeg jpeg, os_deadline deadline)`
  - `os_jpeg_abort(os_jpeg jpeg)`
  - `os_jpeg_get_info(os_jpeg jpeg, os_jpeg_info *out)`
  - `os_jpeg_get_state(os_jpeg jpeg, os_jpeg_state *out)`
  - `os_jpeg_surface_alloc(os_jpeg jpeg, const os_surface_spec *spec, os_dma_alloc_policy policy, os_surface *out_surf)`
  - `os_jpeg_surface_wrap(os_jpeg jpeg, uint8_t *cpu_addr, uint32_t size_bytes, uint32_t stride_bytes, const os_surface_spec *spec, os_surface *out_surf)`
  - `os_jpeg_probe(os_jpeg jpeg, const uint8_t *src, size_t src_len, os_jpeg_image_info *out_info)`
  - `os_jpeg_decode(os_jpeg jpeg, const uint8_t *src, size_t src_len, os_surface *dst, const os_jpeg_decode_opts *opts, os_deadline deadline)`
  - `os_jpeg_encode(os_jpeg jpeg, os_surface *src, uint8_t *dst, size_t dst_cap, size_t *out_len, const os_jpeg_encode_opts *opts, os_deadline deadline)`

## `<nuttx/typed/mtd.h>`

Public typed mtd API (`os_mtd`, `os_mtd_alias`, `os_mtd_caps`).

- **Types**: `os_mtd`, `os_mtd_alias`, `os_mtd_caps`, `os_mtd_info`, `os_mtd_xip_view`, `os_mtd_state`
- **Macros**: `OS_MTD_INVALID`
- **Functions**:
  - `os_mtd_open(const os_mtd_alias *alias, os_mtd *out)`
  - `os_mtd_open_path(const char *path, os_mtd *out)`
  - `os_mtd_open_device(const struct os_device_desc *dev, os_mtd *out)`
  - `os_mtd_close(os_mtd mtd, os_deadline deadline)`
  - `os_mtd_get_info(os_mtd mtd, os_mtd_info *out)`
  - `os_mtd_get_state(os_mtd mtd, os_mtd_state *out)`
  - `os_mtd_read(os_mtd mtd, uint64_t offset, uint8_t *buf, uint32_t len, os_deadline deadline)`
  - `os_mtd_write(os_mtd mtd, uint64_t offset, const uint8_t *buf, uint32_t len, os_deadline deadline)`
  - `os_mtd_erase(os_mtd mtd, uint64_t offset, uint64_t len, os_deadline deadline)`
  - `os_mtd_xip_enter(os_mtd mtd, os_mtd_xip_view *out, os_deadline deadline)`
  - `os_mtd_xip_exit(os_mtd mtd)`

## `<nuttx/typed/platform.h>`

Public typed platform API (`os_dtb_bytes`, `os_boot_flags`, `os_dtb_field_kind`).

- **Types**: `os_dtb_bytes`, `os_boot_flags`, `os_dtb_field_kind`, `os_dtb_field_desc`, `os_family_entry`, `os_driver_entry`, `os_provider_entry`, `os_device_state`, `os_device_desc`, `os_device_alias`, `os_alias_entry`, `os_platform_boot_desc`
- **Macros**: `OS_DTB_FDT_MAGIC`, `OS_DTB_FORMAT_VERSION`, `OS_DTB_FINGERPRINT_BYTES`, `OS_DTB_CLOCK_HASH_BYTES`, `OS_DTB_BYTES_MAX_LEN`, `OS_PLATFORM_OVERLAY_MAX_BYTES`, `OS_PLATFORM_OVERLAY_MAX_DEVICES`, `OS_FAMILY_FLAG_SESSION_PARKED`, `OS_FAMILY_FLAG_CONSOLE_CAPABLE`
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
  - `os_platform_apply_dtb(const uint8_t *blob, uint32_t blob_bytes)`
  - `os_platform_memory_windows(uint32_t *out_count)`
  - `os_platform_note_boot_flags(uint32_t flags)`
  - `os_platform_get_boot_flags(void)`
  - `os_platform_board_name(void)`
  - `os_platform_system_clock_hz(void)`
  - `os_platform_current_boot_desc(void)`
  - `os_platform_device_count(void)`
  - `os_platform_device_at(uint32_t index)`
  - `os_platform_find_by_name(const char *name)`
  - `os_platform_alias_count(void)`
  - `os_platform_alias_at(uint32_t index, os_alias_entry *out_entry)`
  - `os_platform_find_family(os_family_kind family)`
  - `os_platform_chosen_console(void)`
  - `os_platform_chosen_console_ops(void)`
  - `os_platform_last_boot_error(void)`
  - `os_platform_last_overlay_error(char *buf, size_t cap)`
  - `os_device_state_load_acq(const os_device_desc *dev)`
  - `os_platform_resolve_alias(const char *alias_name, bool optional, os_family_kind expected_family, const os_device_desc **out_dev)`
  - `os_platform_resolve_path(const char *path, os_family_kind expected_family, const os_device_desc **out_dev)`
  - `os_platform_resolve_device_alias(const os_device_alias *alias, const char *expected_compatible, const os_device_desc **out_dev)`
  - `os_platform_resolve_device_path(const char *path, const char *expected_compatible, const os_device_desc **out_dev)`
  - `os_device_clock_enable(const os_device_desc *dev)`
  - `os_device_clock_disable(const os_device_desc *dev)`
  - `os_device_clock_rate_hz(const os_device_desc *dev, uint32_t index, uint64_t *out_hz)`
  - `os_device_pin_apply(const os_device_desc *dev)`
  - `os_device_pin_release(const os_device_desc *dev)`
  - `os_device_irq_attach(const os_device_desc *dev, uint32_t index, os_irq_listener *listener)`
  - `os_device_irq_detach(const os_device_desc *dev, uint32_t index)`
  - `os_device_irq_enable(const os_device_desc *dev)`
  - `os_device_irq_disable(const os_device_desc *dev)`
  - `os_device_irq_synchronize(const os_device_desc *dev, uint32_t index)`
  - `os_device_irq_synchronize_all(const os_device_desc *dev)`
  - `os_device_dma_reserve(const os_device_desc *dev)`
  - `os_device_dma_release(const os_device_desc *dev)`
  - `os_device_dma_token(const os_device_desc *dev, uint32_t index, os_dma_token *out_token)`

## `<nuttx/typed/provider.h>`

Public typed provider API (`os_resource_kind`, `os_provider`, `os_resource`).

- **Types**: `os_resource_kind`, `os_provider`, `os_resource`, `os_clock_provider`, `os_pin_provider`, `os_irq_listener`, `os_irq_provider`, `os_dma_token`, `os_dma_provider`
- **Macros**: `OS_PROVIDER_CONFIG_TYPE(sym, cfg_type)`, `OS_CLOCK_PROVIDER_DECLARE(sym, cfg_type)`, `OS_PIN_PROVIDER_DECLARE(sym, cfg_type)`, `OS_IRQ_PROVIDER_DECLARE(sym, cfg_type)`, `OS_DMA_PROVIDER_DECLARE(sym, cfg_type)`, `OS_CLOCK_PROVIDER(sym, cfg_type, enable_fn, disable_fn, rate_fn)`, `OS_CLOCK_PROVIDER_VALIDATE(sym, cfg_type, enable_fn, disable_fn, rate_fn, validate_fn)`, `OS_CLOCK_PROVIDER_EX(sym, cfg_type, enable_fn, disable_fn, rate_fn, validate_fn, conflicts_fn)`, `OS_PIN_PROVIDER(sym, cfg_type, apply_fn, release_fn)`, `OS_PIN_PROVIDER_EX(sym, cfg_type, apply_fn, release_fn, validate_fn, conflicts_fn)`, `OS_IRQ_PROVIDER(sym, cfg_type, enable_fn, disable_fn, attach_fn)`, `OS_IRQ_PROVIDER_EX(sym, cfg_type, enable_fn, disable_fn, attach_fn, validate_fn, conflicts_fn)`, `OS_IRQ_PROVIDER_SMP(sym, cfg_type, enable_fn, disable_fn, attach_fn, sync_fn)`, `OS_IRQ_PROVIDER_SMP_EX(sym, cfg_type, enable_fn, disable_fn, attach_fn, sync_fn, validate_fn, conflicts_fn)`, `OS_DMA_PROVIDER(sym, cfg_type, reserve_fn, release_fn)`, `OS_DMA_PROVIDER_EX(sym, cfg_type, reserve_fn, release_fn, validate_fn, conflicts_fn)`

## `<nuttx/typed/pwm.h>`

Public typed pwm API (`os_pwm`, `os_pwm_alias`, `os_pwm_polarity`).

- **Types**: `os_pwm`, `os_pwm_alias`, `os_pwm_polarity`, `os_pwm_idle_level`, `os_pwm_info`, `os_pwm_state`
- **Macros**: `OS_PWM_DUTY_PPM_MAX`, `OS_PWM_INVALID`
- **Functions**:
  - `os_pwm_open(const os_pwm_alias *alias, os_pwm *out)`
  - `os_pwm_open_path(const char *path, os_pwm *out)`
  - `os_pwm_open_device(const struct os_device_desc *dev, os_pwm *out)`
  - `os_pwm_close(os_pwm pwm, os_deadline deadline)`
  - `os_pwm_start(os_pwm pwm)`
  - `os_pwm_stop(os_pwm pwm)`
  - `os_pwm_set_duty_ppm(os_pwm pwm, uint32_t duty_ppm)`
  - `os_pwm_set_pulse_ns(os_pwm pwm, uint64_t pulse_ns)`
  - `os_pwm_set_period_duty(os_pwm pwm, uint64_t period_ns, uint32_t duty_ppm)`
  - `os_pwm_set_period_pulse(os_pwm pwm, uint64_t period_ns, uint64_t pulse_ns)`
  - `os_pwm_get_info(os_pwm pwm, os_pwm_info *out)`
  - `os_pwm_get_state(os_pwm pwm, os_pwm_state *out)`

## `<nuttx/typed/rng.h>`

Public typed rng API (`os_rng`, `os_rng_alias`, `os_rng_caps`).

- **Types**: `os_rng`, `os_rng_alias`, `os_rng_caps`, `os_rng_error_detail`, `os_rng_info`, `os_rng_state`
- **Macros**: `OS_RNG_INVALID`
- **Functions**:
  - `os_rng_result_detail(os_result res)`
  - `os_rng_open(const os_rng_alias *alias, os_rng *out)`
  - `os_rng_open_path(const char *path, os_rng *out)`
  - `os_rng_open_device(const struct os_device_desc *dev, os_rng *out)`
  - `os_rng_close(os_rng rng, os_deadline deadline)`
  - `os_rng_abort(os_rng rng)`
  - `os_rng_get_info(os_rng rng, os_rng_info *out)`
  - `os_rng_get_state(os_rng rng, os_rng_state *out)`
  - `os_rng_fill(os_rng rng, uint8_t *buf, size_t len, os_deadline deadline)`
  - `os_rng_read_u32(os_rng rng, uint32_t *out, os_deadline deadline)`
  - `os_rng_read_u64(os_rng rng, uint64_t *out, os_deadline deadline)`

## `<nuttx/typed/rtc.h>`

Public typed rtc API (`os_rtc`, `os_rtc_alias`, `os_rtc_caps`).

- **Types**: `os_rtc`, `os_rtc_alias`, `os_rtc_caps`, `os_rtc_clock_source`, `os_rtc_error_detail`, `os_rtc_time`, `os_rtc_alarm_mode`, `os_rtc_alarm_match_mask`, `os_rtc_alarm_config`, `os_rtc_event_mask`, `os_rtc_alarm_event`, `os_rtc_watcher`, `os_rtc_info`, `os_rtc_state`
- **Macros**: `OS_RTC_INVALID`, `OS_RTC_MAX_ALARMS`, `OS_RTC_EV_ALARM(id)`, `OS_RTC_EV_ALL_ALARMS`
- **Functions**:
  - `os_rtc_result_detail(os_result res)`
  - `os_rtc_open(const os_rtc_alias *alias, os_rtc *out)`
  - `os_rtc_open_path(const char *path, os_rtc *out)`
  - `os_rtc_open_device(const struct os_device_desc *dev, os_rtc *out)`
  - `os_rtc_close(os_rtc rtc, os_deadline deadline)`
  - `os_rtc_abort(os_rtc rtc)`
  - `os_rtc_get_info(os_rtc rtc, os_rtc_info *out)`
  - `os_rtc_get_state(os_rtc rtc, os_rtc_state *out)`
  - `os_rtc_get_time(os_rtc rtc, os_rtc_time *out, os_deadline deadline)`
  - `os_rtc_set_time(os_rtc rtc, const os_rtc_time *time, os_deadline deadline)`
  - `os_rtc_set_alarm(os_rtc rtc, uint8_t alarm_id, const os_rtc_alarm_config *cfg, os_deadline deadline)`
  - `os_rtc_cancel_alarm(os_rtc rtc, uint8_t alarm_id, os_deadline deadline)`
  - `os_rtc_wait_alarm(os_rtc rtc, uint32_t alarm_mask, os_rtc_alarm_event *out_event, os_deadline deadline)`
  - `os_rtc_add_watcher(os_rtc rtc, os_rtc_watcher *watcher, uint32_t alarm_mask)`
  - `os_rtc_remove_watcher(os_rtc rtc, os_rtc_watcher *watcher)`
  - `os_rtc_backup_read(os_rtc rtc, uint32_t index, uint32_t *out_value, os_deadline deadline)`
  - `os_rtc_backup_write(os_rtc rtc, uint32_t index, uint32_t value, os_deadline deadline)`
  - `os_rtc_set_calibration_ppb(os_rtc rtc, int32_t ppb, os_deadline deadline)`
  - `os_rtc_get_calibration_ppb(os_rtc rtc, int32_t *out_ppb, os_deadline deadline)`
  - `os_rtc_is_leap_year(uint16_t year)`
  - `os_rtc_days_in_month(uint16_t year, uint8_t month)`
  - `os_rtc_weekday(uint16_t year, uint8_t month, uint8_t day)`
  - `os_rtc_time_is_valid(const os_rtc_time *t)`
  - `os_rtc_time_to_unix(const os_rtc_time *t, int64_t *out_unix_sec, uint32_t *out_nsec)`
  - `os_rtc_unix_to_time(int64_t unix_sec, uint32_t nsec, os_rtc_time *out)`

## `<nuttx/typed/spi.h>`

Public typed spi API (`os_spi`, `os_spi_alias`, `os_spi_mode`).

- **Types**: `os_spi`, `os_spi_alias`, `os_spi_mode`, `os_spi_slave_config`, `os_spi_transfer_desc`, `os_spi_info`, `os_spi_state`
- **Macros**: `OS_SPI_INVALID`, `OS_SPI_CS_NONE`
- **Functions**:
  - `os_spi_open(const os_spi_alias *alias, const os_spi_slave_config *slave, os_spi *out)`
  - `os_spi_open_path(const char *path, const os_spi_slave_config *slave, os_spi *out)`
  - `os_spi_open_device(const struct os_device_desc *bus_dev, const os_spi_slave_config *slave, os_spi *out)`
  - `os_spi_close(os_spi spi, os_deadline deadline)`
  - `os_spi_get_info(os_spi spi, os_spi_info *out)`
  - `os_spi_get_state(os_spi spi, os_spi_state *out)`
  - `os_spi_transfer(os_spi spi, const uint8_t *tx_buf, uint8_t *rx_buf, uint32_t len, os_deadline deadline)`
  - `os_spi_transfer_seq(os_spi spi, const os_spi_transfer_desc *segs, uint32_t seg_count, os_deadline deadline)`
  - `os_spi_send(os_spi spi, const uint8_t *tx_buf, uint32_t len, os_deadline deadline)`
  - `os_spi_recv(os_spi spi, uint8_t *rx_buf, uint32_t len, os_deadline deadline)`
  - `os_spi_abort(os_spi spi)`

## `<nuttx/typed/surface.h>`

Public typed surface API (`os_pixel_format`, `os_surface_flags`, `os_surface_map_mode`).

- **Types**: `os_pixel_format`, `os_surface_flags`, `os_surface_map_mode`, `os_surface_domain`, `os_rect`, `os_surface_spec`, `os_surface`
- **Macros**: `OS_PIXEL_FMT_BIT(fmt)`
- **Functions**:
  - `os_pixel_format_bpp(os_pixel_format fmt)`
  - `os_pixel_format_natural_align(os_pixel_format fmt)`
  - `os_pixel_format_has_alpha(os_pixel_format fmt)`
  - `os_pixel_format_is_alpha_only(os_pixel_format fmt)`
  - `os_pixel_format_is_bgr(os_pixel_format fmt)`
  - `os_surface_domain_get(const os_surface *s)`
  - `os_surface_wrap_ro(const uint8_t *cpu_addr, uint32_t size_bytes, uint32_t stride_bytes, const os_surface_spec *spec, os_surface *out_surf)`
  - `os_surface_free(os_surface *surf)`
  - `os_surface_map_cpu(os_surface *surf, os_surface_map_mode mode, uint8_t **out_ptr)`
  - `os_surface_map_cpu_rect(os_surface *surf, os_rect rect, uint8_t **out_base_ptr)`
  - `os_surface_map_cpu_ro(os_surface *surf, const uint8_t **out_ptr)`
  - `os_surface_unmap_cpu(os_surface *surf)`

## `<nuttx/typed/timer.h>`

Public typed timer API (`os_timer`, `os_timer_alias`, `os_timer_caps`).

- **Types**: `os_timer`, `os_timer_alias`, `os_timer_caps`, `os_timer_mode`, `os_timer_trgo`, `os_timer_encoder_scale`, `os_timer_dir`, `os_timer_capture_mode`, `os_timer_capture_edge`, `os_timer_event_mask`, `os_timer_error_detail`, `os_timer_event`, `os_timer_listener`, `os_timer_encoder_sample`, `os_timer_capture_sample`, `os_timer_info`, `os_timer_state`
- **Macros**: `OS_TIMER_DUTY_PPM_MAX`, `OS_TIMER_INVALID`, `OS_TIMER_CAP_ALL_MASK`, `OS_TIMER_EV_ALL`
- **Functions**:
  - `os_timer_result_detail(os_result res)`
  - `os_timer_open(const os_timer_alias *alias, os_timer *out)`
  - `os_timer_open_path(const char *path, os_timer *out)`
  - `os_timer_open_device(const struct os_device_desc *dev, os_timer *out)`
  - `os_timer_close(os_timer timer, os_deadline deadline)`
  - `os_timer_abort(os_timer timer)`
  - `os_timer_get_info(os_timer timer, os_timer_info *out)`
  - `os_timer_get_state(os_timer timer, os_timer_state *out)`
  - `os_timer_set_listener(os_timer timer, os_timer_listener *listener, uint32_t event_mask)`
  - `os_timer_start(os_timer timer)`
  - `os_timer_stop(os_timer timer)`
  - `os_timer_get_counter(os_timer timer, uint64_t *out_ticks, uint64_t *out_ns)`
  - `os_timer_start_periodic(os_timer timer, uint64_t period_ns)`
  - `os_timer_start_oneshot(os_timer timer, uint64_t delay_ns)`
  - `os_timer_set_period_ns(os_timer timer, uint64_t period_ns)`
  - `os_timer_wait(os_timer timer, os_timer_event *out_event, os_deadline deadline)`
  - `os_timer_encoder_read(os_timer timer, os_timer_encoder_sample *out)`
  - `os_timer_encoder_reset(os_timer timer, int64_t initial_position)`
  - `os_timer_capture_read(os_timer timer, os_timer_capture_sample *out)`
  - `os_timer_capture_wait(os_timer timer, os_timer_capture_sample *out, os_deadline deadline)`

## `<nuttx/typed/types.h>`

Public typed types API (`os_status_code`, `os_error_domain`, `os_init_level`).

- **Types**: `os_status_code`, `os_error_domain`, `os_init_level`, `os_family_kind`, `os_result`, `os_deadline`, `os_watcher_node`
- **Macros**: `OS_RESULT_OK`, `OS_TRY(expr)`, `OS_DEADLINE_INFINITE`, `OS_DEADLINE_IMMEDIATE`, `OS_DEADLINE_MS(ms)`, `OS_CONTAINER_OF(ptr, type, member)`
- **Functions**:
  - `os_typed_now_ns(void)`
  - `os_typed_sleep_us(uint32_t us)`
  - `os_typed_freq_hz_to_period_ns(uint64_t hz)`
  - `os_typed_deadline_after_ms(uint32_t ms)`
  - `os_typed_deadline_expired(os_deadline dl)`

## `<nuttx/typed/uart.h>`

Public typed uart API (`os_uart`, `os_uart_alias`, `os_uart_parity`).

- **Types**: `os_uart`, `os_uart_alias`, `os_uart_parity`, `os_uart_line`, `os_uart_rx_flags`, `os_uart_rx_info`, `os_uart_event_mask`, `os_uart_listener`, `os_uart_info`, `os_uart_state`
- **Macros**: `OS_UART_INVALID`, `OS_UART_EV_ALL`
- **Functions**:
  - `os_uart_open(const os_uart_alias *alias, os_uart *out)`
  - `os_uart_open_path(const char *path, os_uart *out)`
  - `os_uart_open_device(const struct os_device_desc *dev, os_uart *out)`
  - `os_uart_close(os_uart uart, os_deadline deadline)`
  - `os_uart_configure(os_uart uart, const os_uart_line *line)`
  - `os_uart_set_listener(os_uart uart, os_uart_listener *listener, uint32_t event_mask)`
  - `os_uart_send(os_uart uart, const uint8_t *buf, uint32_t len, os_deadline deadline, uint32_t *sent)`
  - `os_uart_drain(os_uart uart, os_deadline deadline)`
  - `os_uart_read(os_uart uart, uint8_t *buf, uint32_t cap, os_deadline deadline, os_uart_rx_info *out)`
  - `os_uart_abort(os_uart uart)`
  - `os_uart_get_info(os_uart uart, os_uart_info *out)`
  - `os_uart_get_state(os_uart uart, os_uart_state *out)`

## `<nuttx/typed/usb_bulk.h>`

Public typed usb bulk API (`os_usb_bulk`, `os_usb_bulk_alias`, `os_usb_bulk_tx_flags`).

- **Types**: `os_usb_bulk`, `os_usb_bulk_alias`, `os_usb_bulk_tx_flags`, `os_usb_bulk_event_mask`, `os_usb_bulk_info`, `os_usb_bulk_state`, `os_usb_bulk_listener`
- **Macros**: `OS_USB_BULK_INVALID`, `OS_USB_BULK_EV_ALL`
- **Functions**:
  - `os_usb_bulk_open(const os_usb_bulk_alias *alias, os_usb_bulk *out)`
  - `os_usb_bulk_open_path(const char *path, os_usb_bulk *out)`
  - `os_usb_bulk_open_device(const struct os_device_desc *dev, os_usb_bulk *out)`
  - `os_usb_bulk_close(os_usb_bulk bulk, os_deadline deadline)`
  - `os_usb_bulk_send_packet(os_usb_bulk bulk, const uint8_t *buf, uint32_t len, uint32_t flags, os_deadline deadline, uint32_t *out_sent)`
  - `os_usb_bulk_recv_packet(os_usb_bulk bulk, uint8_t *buf, uint32_t cap, os_deadline deadline, uint32_t *out_len)`
  - `os_usb_bulk_abort(os_usb_bulk bulk)`
  - `os_usb_bulk_get_info(os_usb_bulk bulk, os_usb_bulk_info *out)`
  - `os_usb_bulk_get_state(os_usb_bulk bulk, os_usb_bulk_state *out)`
  - `os_usb_bulk_set_listener(os_usb_bulk bulk, os_usb_bulk_listener *listener, uint32_t event_mask)`

## `<nuttx/typed/usb_dev.h>`

Public typed usb dev API (`os_usb_dev`, `os_usb_dev_alias`, `os_usb_dev_event_mask`).

- **Types**: `os_usb_dev`, `os_usb_dev_alias`, `os_usb_dev_event_mask`, `os_usb_dev_info`, `os_usb_dev_state_info`, `os_usb_dev_listener`
- **Macros**: `OS_USB_DEV_INVALID`, `OS_USB_DEV_EV_ALL`
- **Functions**:
  - `os_usb_dev_open(const os_usb_dev_alias *alias, os_usb_dev *out)`
  - `os_usb_dev_open_path(const char *path, os_usb_dev *out)`
  - `os_usb_dev_open_device(const struct os_device_desc *dev, os_usb_dev *out)`
  - `os_usb_dev_close(os_usb_dev dev, os_deadline deadline)`
  - `os_usb_dev_get_info(os_usb_dev dev, os_usb_dev_info *out)`
  - `os_usb_dev_connect(os_usb_dev dev)`
  - `os_usb_dev_disconnect(os_usb_dev dev)`
  - `os_usb_dev_set_serial_string(os_usb_dev dev, const char *ascii_serial)`
  - `os_usb_dev_get_state(const os_usb_dev_alias *alias, os_usb_dev_state_info *out)`
  - `os_usb_dev_get_state_path(const char *path, os_usb_dev_state_info *out)`
  - `os_usb_dev_get_state_device(const struct os_device_desc *dev, os_usb_dev_state_info *out)`
  - `os_usb_dev_watch(const os_usb_dev_alias *alias, os_usb_dev_listener *listener, uint32_t event_mask, os_usb_dev_state_info *out_initial)`
  - `os_usb_dev_watch_path(const char *path, os_usb_dev_listener *listener, uint32_t event_mask, os_usb_dev_state_info *out_initial)`
  - `os_usb_dev_watch_device(const struct os_device_desc *dev, os_usb_dev_listener *listener, uint32_t event_mask, os_usb_dev_state_info *out_initial)`
  - `os_usb_dev_unwatch(const os_usb_dev_alias *alias, os_usb_dev_listener *listener)`
  - `os_usb_dev_unwatch_path(const char *path, os_usb_dev_listener *listener)`
  - `os_usb_dev_unwatch_device(const struct os_device_desc *dev, os_usb_dev_listener *listener)`
  - `os_usb_dev_wait_event(const os_usb_dev_alias *alias, uint32_t event_mask, uint32_t *inout_seq, os_deadline deadline, uint32_t *out_events)`
  - `os_usb_dev_wait_event_path(const char *path, uint32_t event_mask, uint32_t *inout_seq, os_deadline deadline, uint32_t *out_events)`
  - `os_usb_dev_wait_event_device(const struct os_device_desc *dev, uint32_t event_mask, uint32_t *inout_seq, os_deadline deadline, uint32_t *out_events)`

## `<nuttx/typed/usb_msc.h>`

Public typed usb msc API (`os_usb_msc`, `os_usb_msc_alias`, `os_usb_msc_event_mask`).

- **Types**: `os_usb_msc`, `os_usb_msc_alias`, `os_usb_msc_event_mask`, `os_usb_msc_info`, `os_usb_msc_state`, `os_usb_msc_listener`, `os_usb_msc_service_config`
- **Macros**: `OS_USB_MSC_INVALID`, `OS_USB_MSC_EV_ALL`
- **Functions**:
  - `os_usb_msc_open(const os_usb_msc_alias *alias, os_usb_msc *out)`
  - `os_usb_msc_open_path(const char *path, os_usb_msc *out)`
  - `os_usb_msc_open_device(const struct os_device_desc *dev, os_usb_msc *out)`
  - `os_usb_msc_close(os_usb_msc msc, os_deadline deadline)`
  - `os_usb_msc_attach_media(os_usb_msc msc, const os_block_alias *block_alias, bool read_only)`
  - `os_usb_msc_attach_media_path(os_usb_msc msc, const char *block_path, bool read_only)`
  - `os_usb_msc_detach_media(os_usb_msc msc, os_deadline deadline)`
  - `os_usb_msc_poll_step(os_usb_msc msc, os_deadline deadline)`
  - `os_usb_msc_abort(os_usb_msc msc)`
  - `os_usb_msc_service_start(os_usb_msc msc, const os_usb_msc_service_config *cfg)`
  - `os_usb_msc_service_stop(os_usb_msc msc, os_deadline deadline)`
  - `os_usb_msc_get_info(os_usb_msc msc, os_usb_msc_info *out)`
  - `os_usb_msc_get_state(os_usb_msc msc, os_usb_msc_state *out)`
  - `os_usb_msc_set_listener(os_usb_msc msc, os_usb_msc_listener *listener, uint32_t event_mask)`
  - `os_usb_msc_wait_event(os_usb_msc msc, uint32_t event_mask, os_deadline deadline, uint32_t *out_events)`

## `<nuttx/typed/usb_net.h>`

Public typed usb net API (`os_usb_net`, `os_usb_net_alias`, `os_usb_net_event_mask`).

- **Types**: `os_usb_net`, `os_usb_net_alias`, `os_usb_net_event_mask`, `os_usb_net_info`, `os_usb_net_state`, `os_usb_net_listener`
- **Macros**: `OS_USB_NET_INVALID`, `OS_USB_NET_EV_ALL`
- **Functions**:
  - `os_usb_net_open(const os_usb_net_alias *alias, os_usb_net *out)`
  - `os_usb_net_open_path(const char *path, os_usb_net *out)`
  - `os_usb_net_open_device(const struct os_device_desc *dev, os_usb_net *out)`
  - `os_usb_net_close(os_usb_net net, os_deadline deadline)`
  - `os_usb_net_get_info(os_usb_net net, os_usb_net_info *out)`
  - `os_usb_net_get_state(os_usb_net net, os_usb_net_state *out)`
  - `os_usb_net_set_listener(os_usb_net net, os_usb_net_listener *listener, uint32_t event_mask)`

## `<nuttx/typed/usb_serial.h>`

Public typed usb serial API (`os_usb_serial`, `os_usb_serial_alias`, `os_usb_serial_parity`).

- **Types**: `os_usb_serial`, `os_usb_serial_alias`, `os_usb_serial_parity`, `os_usb_serial_line_coding`, `os_usb_serial_event_mask`, `os_usb_serial_info`, `os_usb_serial_state`, `os_usb_serial_listener`
- **Macros**: `OS_USB_SERIAL_INVALID`, `OS_USB_SERIAL_EV_ALL`
- **Functions**:
  - `os_usb_serial_open(const os_usb_serial_alias *alias, os_usb_serial *out)`
  - `os_usb_serial_open_path(const char *path, os_usb_serial *out)`
  - `os_usb_serial_open_device(const struct os_device_desc *dev, os_usb_serial *out)`
  - `os_usb_serial_close(os_usb_serial ser, os_deadline deadline)`
  - `os_usb_serial_read(os_usb_serial ser, uint8_t *buf, uint32_t cap, os_deadline deadline, uint32_t *out_read)`
  - `os_usb_serial_write(os_usb_serial ser, const uint8_t *buf, uint32_t len, os_deadline deadline, uint32_t *out_written)`
  - `os_usb_serial_drain(os_usb_serial ser, os_deadline deadline)`
  - `os_usb_serial_abort(os_usb_serial ser)`
  - `os_usb_serial_get_info(os_usb_serial ser, os_usb_serial_info *out)`
  - `os_usb_serial_get_state(os_usb_serial ser, os_usb_serial_state *out)`
  - `os_usb_serial_set_listener(os_usb_serial ser, os_usb_serial_listener *listener, uint32_t event_mask)`

## `<nuttx/typed/usb_spec.h>`

Public typed usb spec API (`os_usb_speed`, `os_usb_ep_type`, `os_usb_dir`).

- **Types**: `os_usb_speed`, `os_usb_ep_type`, `os_usb_dir`, `os_usb_device_state`, `os_usb_setup_packet`
- **Macros**: `OS_USB_REQ_DIR_MASK`, `OS_USB_REQ_DIR_OUT`, `OS_USB_REQ_DIR_IN`, `OS_USB_REQ_TYPE_MASK`, `OS_USB_REQ_TYPE_STANDARD`, `OS_USB_REQ_TYPE_CLASS`, `OS_USB_REQ_TYPE_VENDOR`, `OS_USB_REQ_RECIP_MASK`, `OS_USB_REQ_RECIP_DEVICE`, `OS_USB_REQ_RECIP_INTERFACE`, `OS_USB_REQ_RECIP_ENDPOINT`, `OS_USB_REQ_RECIP_OTHER`, `OS_USB_REQ_GET_STATUS`, `OS_USB_REQ_CLEAR_FEATURE`, `OS_USB_REQ_SET_FEATURE`, `OS_USB_REQ_SET_ADDRESS`, `OS_USB_REQ_GET_DESCRIPTOR`, `OS_USB_REQ_SET_DESCRIPTOR`, `OS_USB_REQ_GET_CONFIGURATION`, `OS_USB_REQ_SET_CONFIGURATION`, `OS_USB_REQ_GET_INTERFACE`, `OS_USB_REQ_SET_INTERFACE`, `OS_USB_REQ_SYNCH_FRAME`, `OS_USB_FEAT_ENDPOINT_HALT`, `OS_USB_FEAT_DEVICE_REMOTE_WAKEUP`, `OS_USB_FEAT_TEST_MODE`, `OS_USB_DESC_DEVICE`, `OS_USB_DESC_CONFIGURATION`, `OS_USB_DESC_STRING`, `OS_USB_DESC_INTERFACE`, `OS_USB_DESC_ENDPOINT`, `OS_USB_DESC_DEVICE_QUALIFIER`, `OS_USB_DESC_OTHER_SPEED_CONFIGURATION`, `OS_USB_DESC_INTERFACE_POWER`, `OS_USB_DESC_OTG`, `OS_USB_DESC_DEBUG`, `OS_USB_DESC_IAD`, `OS_USB_DESC_BOS`, `OS_USB_DESC_DEVICE_CAPABILITY`, `OS_USB_DESC_CS_INTERFACE`, `OS_USB_DESC_CS_ENDPOINT`, `OS_USB_DESC_OFF_LENGTH`, `OS_USB_DESC_OFF_TYPE`, `OS_USB_DEV_DESC_LEN`, `OS_USB_DEV_DESC_OFF_ISERIAL`, `OS_USB_DEV_QUAL_DESC_LEN`, `OS_USB_CFG_DESC_LEN`, `OS_USB_CFG_DESC_OFF_TOTLEN`, `OS_USB_IF_DESC_LEN`, `OS_USB_EP_DESC_LEN`, `OS_USB_IAD_DESC_LEN`, `OS_USB_BOS_DESC_HDR_LEN`, `OS_USB_EP0_MPS`, `OS_USB_FS_BULK_MPS`, `OS_USB_HS_BULK_MPS`, `OS_USB_INT_DEFAULT_MPS`, `OS_USB_CLASS_CDC`, `OS_USB_CLASS_MSC`, `OS_USB_CLASS_CDC_DATA`, `OS_USB_CLASS_MISC`, `OS_USB_CLASS_VENDOR`, `OS_USB_SUBCLASS_ACM`, `OS_USB_SUBCLASS_NCM`, `OS_USB_SUBCLASS_SCSI`, `OS_USB_PROTOCOL_BOT`, `OS_USB_PROTOCOL_NTB`, `OS_USB_CDC_REQ_SET_LINE_CODING`, `OS_USB_CDC_REQ_GET_LINE_CODING`, `OS_USB_CDC_REQ_SET_CONTROL_LINE_STATE`, `OS_USB_CDC_REQ_SEND_BREAK`, `OS_USB_CDC_REQ_SET_ETH_PACKET_FILTER`, `OS_USB_CDC_REQ_GET_NTB_PARAMETERS`, `OS_USB_CDC_REQ_GET_NET_ADDRESS`, `OS_USB_CDC_REQ_SET_NET_ADDRESS`, `OS_USB_CDC_REQ_GET_NTB_FORMAT`, `OS_USB_CDC_REQ_SET_NTB_FORMAT`, `OS_USB_CDC_REQ_GET_NTB_INPUT_SIZE`, `OS_USB_CDC_REQ_SET_NTB_INPUT_SIZE`, `OS_USB_CDC_REQ_GET_MAX_DATAGRAM_SIZE`, `OS_USB_CDC_REQ_SET_MAX_DATAGRAM_SIZE`, `OS_USB_CDC_NOTIF_NETWORK_CONNECTION`, `OS_USB_CDC_NOTIF_SERIAL_STATE`, `OS_USB_CDC_NOTIF_CONN_SPEED_CHANGE`, `OS_USB_CDC_CLS_DTR`, `OS_USB_CDC_CLS_RTS`, `OS_USB_NCM_NTH16_SIG`, `OS_USB_NCM_NDP16_NOCRC_SIG`, `OS_USB_NCM_NDP16_CRC_SIG`, `OS_USB_NCM_NTH16_LEN`, `OS_USB_NCM_NDP16_MIN_LEN`, `OS_USB_NCM_NTB_PARAMS_LEN`, `OS_USB_NCM_FS_LINK_BPS`, `OS_USB_NCM_HS_LINK_BPS`, `OS_USB_MSC_REQ_GET_MAX_LUN`, `OS_USB_MSC_REQ_BOT_RESET`, `OS_USB_MSC_CBW_SIG`, `OS_USB_MSC_CSW_SIG`, `OS_USB_MSC_CBW_LEN`, `OS_USB_MSC_CSW_LEN`, `OS_USB_MSC_CBW_FLAG_DATA_IN`, `OS_USB_MSC_CSW_STATUS_PASSED`, `OS_USB_MSC_CSW_STATUS_FAILED`, `OS_USB_MSC_CSW_STATUS_PHASE_ERROR`, `OS_USB_SCSI_TEST_UNIT_READY`, `OS_USB_SCSI_REQUEST_SENSE`, `OS_USB_SCSI_INQUIRY`, `OS_USB_SCSI_MODE_SENSE_6`, `OS_USB_SCSI_START_STOP_UNIT`, `OS_USB_SCSI_PREVENT_ALLOW_REMOVAL`, `OS_USB_SCSI_READ_FORMAT_CAPACITIES`, `OS_USB_SCSI_READ_CAPACITY_10`, `OS_USB_SCSI_READ_10`, `OS_USB_SCSI_WRITE_10`, `OS_USB_SCSI_VERIFY_10`, `OS_USB_SCSI_SYNCHRONIZE_CACHE_10`, `OS_USB_SCSI_MODE_SENSE_10`, `OS_USB_SCSI_REPORT_LUNS`, `OS_USB_SCSI_SENSE_NO_SENSE`, `OS_USB_SCSI_SENSE_NOT_READY`, `OS_USB_SCSI_SENSE_MEDIUM_ERROR`, `OS_USB_SCSI_SENSE_HARDWARE_ERROR`, `OS_USB_SCSI_SENSE_ILLEGAL_REQUEST`, `OS_USB_SCSI_SENSE_UNIT_ATTENTION`, `OS_USB_SCSI_SENSE_DATA_PROTECT`, `OS_USB_SCSI_ASC_WRITE_ERROR`, `OS_USB_SCSI_ASC_UNRECOVERED_READ`, `OS_USB_SCSI_ASC_INVALID_CMD`, `OS_USB_SCSI_ASC_LBA_OUT_OF_RANGE`, `OS_USB_SCSI_ASC_INVALID_FIELD_IN_CDB`, `OS_USB_SCSI_ASC_WRITE_PROTECTED`, `OS_USB_SCSI_ASC_MEDIUM_CHANGED`, `OS_USB_SCSI_ASC_MEDIUM_NOT_PRESENT`, `OS_USB_MSOS20_INDEX_GET_DESC_SET`, `OS_USB_MSOS20_INDEX_SET_ALT_ENUM`, `OS_USB_MSOS20_SET_HEADER_DESC`, `OS_USB_MSOS20_SUBSET_HEADER_CONFIG`, `OS_USB_MSOS20_SUBSET_HEADER_FUNCTION`, `OS_USB_MSOS20_FEATURE_COMPATIBLE_ID`, `OS_USB_MSOS20_FEATURE_REG_PROPERTY`, `OS_USB_MSOS20_REG_MULTI_SZ`, `OS_USB_MSOS20_WIN_VER_BLUE`
- **Functions**:
  - `os_usb_ep_num(uint8_t ep_addr)`
  - `os_usb_ep_is_in(uint8_t ep_addr)`
  - `os_usb_ep_addr_in(uint8_t ep_num)`
  - `os_usb_ep_addr_out(uint8_t ep_num)`
  - `os_usb_get_le16(const uint8_t *p)`
  - `os_usb_get_le32(const uint8_t *p)`
  - `os_usb_put_le16(uint8_t *p, uint16_t v)`
  - `os_usb_put_le32(uint8_t *p, uint32_t v)`
  - `os_usb_get_be16(const uint8_t *p)`
  - `os_usb_get_be32(const uint8_t *p)`
  - `os_usb_put_be16(uint8_t *p, uint16_t v)`
  - `os_usb_put_be32(uint8_t *p, uint32_t v)`
  - `os_usb_parse_setup(const uint8_t raw[8], os_usb_setup_packet *out)`

## `<nuttx/typed/waitset.h>`

Strongly-typed zero-heap O(1) I/O multiplexing engine (os_waitset).

- **Types**: `os_waitset_source_kind`, `os_waitset_wake_event`, `os_waitset_flags`, `os_waitset`, `os_waitset_entry`, `os_waitset_event`, `os_waitset_state`
- **Macros**: `OS_WAITSET_STORAGE_WORDS`, `OS_WAITSET_ENTRY_STORAGE_WORDS`, `OS_WAITSET_FLAG_ALL`
- **Functions**:
  - `os_waitset_init(os_waitset *ws)`
  - `os_waitset_destroy(os_waitset *ws)`
  - `os_waitset_attach(os_waitset *ws, os_waitset_entry *entry, uint32_t source_kind, uint64_t user_key, uint32_t flags)`
  - `os_waitset_detach(os_waitset_entry *entry)`
  - `os_waitset_signal(os_waitset_entry *entry, uint32_t events)`
  - `os_waitset_rearm(os_waitset_entry *entry)`
  - `os_waitset_wait(os_waitset *ws, os_waitset_event *out_events, uint32_t max_events, uint32_t *out_count, os_deadline deadline)`
  - `os_waitset_wake(os_waitset *ws)`
  - `os_waitset_abort(os_waitset *ws)`
  - `os_waitset_reset_abort(os_waitset *ws)`
  - `os_waitset_get_state(os_waitset *ws, os_waitset_state *out)`
  - `os_waitset_attach_signal(os_waitset *ws, os_waitset_entry *entry, uint64_t user_key, uint32_t flags)`
  - `os_waitset_user_signal(os_waitset_entry *entry, uint32_t events)`

## `<nuttx/typed/waitset_adapters.h>`

Header-only static inline adapters binding all 17 event-producing typed families to os_waitset.

- **Types**: `os_waitset_wdt_event_mask`, `os_waitset_target_kind`, `os_waitset_uart`, `os_waitset_can`, `os_waitset_adc_stream`, `os_waitset_input`, `os_waitset_usb_serial`, `os_waitset_usb_bulk`, `os_waitset_rtc`, `os_waitset_gpio`, `os_waitset_timer`, `os_waitset_wdt`, `os_waitset_dac`, `os_waitset_display`, `os_waitset_eth`, `os_waitset_usb_net`, `os_waitset_usb_msc`, `os_waitset_usb_dev_watch`, `os_waitset_block`, `os_waitset_block_watch`
- **Functions**:
  - `os_waitset_uart_bind(os_waitset *ws, os_waitset_uart *w, os_uart uart, uint32_t event_mask, uint64_t user_key, uint32_t flags)`
  - `os_waitset_uart_unbind(os_waitset_uart *w)`
  - `os_waitset_can_bind(os_waitset *ws, os_waitset_can *w, os_can can, uint32_t event_mask, uint64_t user_key, uint32_t flags)`
  - `os_waitset_can_unbind(os_waitset_can *w)`
  - `os_waitset_adc_stream_bind(os_waitset *ws, os_waitset_adc_stream *w, os_adc_stream stream, uint32_t event_mask, uint64_t user_key, uint32_t flags)`
  - `os_waitset_adc_stream_unbind(os_waitset_adc_stream *w)`
  - `os_waitset_input_bind(os_waitset *ws, os_waitset_input *w, os_input input, uint32_t event_mask, uint64_t user_key, uint32_t flags)`
  - `os_waitset_input_unbind(os_waitset_input *w)`
  - `os_waitset_usb_serial_bind(os_waitset *ws, os_waitset_usb_serial *w, os_usb_serial ser, uint32_t event_mask, uint64_t user_key, uint32_t flags)`
  - `os_waitset_usb_serial_unbind(os_waitset_usb_serial *w)`
  - `os_waitset_usb_bulk_bind(os_waitset *ws, os_waitset_usb_bulk *w, os_usb_bulk bulk, uint32_t event_mask, uint64_t user_key, uint32_t flags)`
  - `os_waitset_usb_bulk_unbind(os_waitset_usb_bulk *w)`
  - `os_waitset_rtc_bind(os_waitset *ws, os_waitset_rtc *w, os_rtc rtc, uint32_t event_mask, uint64_t user_key, uint32_t flags)`
  - `os_waitset_rtc_unbind(os_waitset_rtc *w)`
  - `os_waitset_gpio_bind(os_waitset *ws, os_waitset_gpio *w, os_gpio gpio, uint32_t event_mask, uint64_t user_key, uint32_t flags)`
  - `os_waitset_gpio_unbind(os_waitset_gpio *w)`
  - `os_waitset_timer_bind(os_waitset *ws, os_waitset_timer *w, os_timer timer, uint32_t event_mask, uint64_t user_key, uint32_t flags)`
  - `os_waitset_timer_unbind(os_waitset_timer *w)`
  - `os_waitset_wdt_bind(os_waitset *ws, os_waitset_wdt *w, os_wdt wdt, uint64_t user_key, uint32_t flags)`
  - `os_waitset_wdt_unbind(os_waitset_wdt *w)`
  - `os_waitset_dac_bind(os_waitset *ws, os_waitset_dac *w, os_dac dac, uint32_t event_mask, uint64_t user_key, uint32_t flags)`
  - `os_waitset_dac_unbind(os_waitset_dac *w)`
  - `os_waitset_display_bind(os_waitset *ws, os_waitset_display *w, os_display disp, uint32_t event_mask, uint64_t user_key, uint32_t flags)`
  - `os_waitset_display_unbind(os_waitset_display *w)`
  - `os_waitset_eth_bind(os_waitset *ws, os_waitset_eth *w, os_eth eth, uint32_t event_mask, uint64_t user_key, uint32_t flags)`
  - `os_waitset_eth_unbind(os_waitset_eth *w)`
  - `os_waitset_usb_net_bind(os_waitset *ws, os_waitset_usb_net *w, os_usb_net net, uint32_t event_mask, uint64_t user_key, uint32_t flags)`
  - `os_waitset_usb_net_unbind(os_waitset_usb_net *w)`
  - `os_waitset_usb_msc_bind(os_waitset *ws, os_waitset_usb_msc *w, os_usb_msc msc, uint32_t event_mask, uint64_t user_key, uint32_t flags)`
  - `os_waitset_usb_msc_unbind(os_waitset_usb_msc *w)`
  - `os_waitset_usb_dev_watch_bind(os_waitset *ws, os_waitset_usb_dev_watch *w, const os_usb_dev_alias *alias, uint32_t event_mask, uint64_t user_key, uint32_t flags, os_usb_dev_state_info *out_initial)`
  - `os_waitset_usb_dev_watch_bind_path(os_waitset *ws, os_waitset_usb_dev_watch *w, const char *path, uint32_t event_mask, uint64_t user_key, uint32_t flags, os_usb_dev_state_info *out_initial)`
  - `os_waitset_usb_dev_watch_bind_device(os_waitset *ws, os_waitset_usb_dev_watch *w, const struct os_device_desc *dev, uint32_t event_mask, uint64_t user_key, uint32_t flags, os_usb_dev_state_info *out_initial)`
  - `os_waitset_usb_dev_watch_unbind(os_waitset_usb_dev_watch *w)`
  - `os_waitset_block_bind(os_waitset *ws, os_waitset_block *w, os_block blk, uint32_t event_mask, uint64_t user_key, uint32_t flags)`
  - `os_waitset_block_unbind(os_waitset_block *w)`
  - `os_waitset_block_watch_bind(os_waitset *ws, os_waitset_block_watch *w, const os_block_alias *alias, uint32_t event_mask, uint64_t user_key, uint32_t flags, os_block_media_state *out_initial)`
  - `os_waitset_block_watch_bind_path(os_waitset *ws, os_waitset_block_watch *w, const char *path, uint32_t event_mask, uint64_t user_key, uint32_t flags, os_block_media_state *out_initial)`
  - `os_waitset_block_watch_bind_device(os_waitset *ws, os_waitset_block_watch *w, const struct os_device_desc *dev, uint32_t event_mask, uint64_t user_key, uint32_t flags, os_block_media_state *out_initial)`
  - `os_waitset_block_watch_unbind(os_waitset_block_watch *w)`

## `<nuttx/typed/wdt.h>`

Public typed wdt API (`os_wdt`, `os_wdt_alias`, `os_wdt_caps`).

- **Types**: `os_wdt`, `os_wdt_alias`, `os_wdt_caps`, `os_wdt_error_detail`, `os_wdt_config`, `os_wdt_info`, `os_wdt_state`, `os_wdt_pretimeout_event`, `os_wdt_pretimeout_listener`
- **Macros**: `OS_WDT_INVALID`, `OS_WDT_CAP_ALL_MASK`
- **Functions**:
  - `os_wdt_result_detail(os_result res)`
  - `os_wdt_open(const os_wdt_alias *alias, os_wdt *out)`
  - `os_wdt_open_path(const char *path, os_wdt *out)`
  - `os_wdt_open_device(const struct os_device_desc *dev, os_wdt *out)`
  - `os_wdt_close(os_wdt wdt, os_deadline deadline)`
  - `os_wdt_get_info(os_wdt wdt, os_wdt_info *out)`
  - `os_wdt_get_state(os_wdt wdt, os_wdt_state *out)`
  - `os_wdt_start(os_wdt wdt, const os_wdt_config *cfg)`
  - `os_wdt_feed(os_wdt wdt)`
  - `os_wdt_stop(os_wdt wdt)`
  - `os_wdt_set_pretimeout_listener(os_wdt wdt, os_wdt_pretimeout_listener *listener)`

## `<nuttx/typed/backend/adc.h>`

Backend contract for adc (`os_adc_family_config_t`, `os_adc_dev`, `os_adc_backend`).

- **Types**: `os_adc_family_config_t`, `os_adc_dev`, `os_adc_backend`, `os_adc_backend_ops`
- **Functions**:
  - `os_adc_register_device(const os_device_desc *dev, os_adc_backend *hw)`
  - `os_adc_family_reset(void)`
  - `os_adc_backend_is_cancelled(const os_adc_backend *hw)`

## `<nuttx/typed/backend/adc_stream.h>`

Backend contract for adc stream (`os_adc_stream_family_config_t`, `os_adc_stream_dev`, `os_adc_stream_backend`).

- **Types**: `os_adc_stream_family_config_t`, `os_adc_stream_dev`, `os_adc_stream_backend`, `os_adc_stream_backend_ops`
- **Functions**:
  - `os_adc_stream_register_device(const os_device_desc *dev, os_adc_stream_backend *hw)`
  - `os_adc_stream_family_reset(void)`
  - `os_adc_stream_backend_notify_half(os_adc_stream_dev *dev, bool is_second_half)`
  - `os_adc_stream_backend_notify_error(os_adc_stream_dev *dev, uint32_t flags)`

## `<nuttx/typed/backend/block.h>`

Backend contract for block (`os_block_family_config_t`, `os_block_port`, `os_block_backend`).

- **Types**: `os_block_family_config_t`, `os_block_port`, `os_block_backend`, `os_block_backend_ops`, `os_block_reset_hook`
- **Functions**:
  - `os_block_register_device(const os_device_desc *dev, os_block_backend *hw)`
  - `os_block_backend_notify_event(os_block_port *port, uint32_t events)`
  - `os_block_register_reset_hook(os_block_reset_hook *hook)`
  - `os_block_unregister_reset_hook(os_block_reset_hook *hook)`
  - `os_block_family_reset(void)`
  - `os_block_automount_boot(void)`
  - `os_block_posix_bridge_path(const os_device_desc *dev)`

## `<nuttx/typed/backend/can.h>`

Backend contract for can (`os_can_family_config_t`, `os_can_dev`, `os_can_backend`).

- **Types**: `os_can_family_config_t`, `os_can_dev`, `os_can_backend`, `os_can_hw_state`, `os_can_backend_ops`
- **Functions**:
  - `os_can_register_device(const os_device_desc *dev, os_can_backend *hw)`
  - `os_can_family_reset(void)`
  - `os_can_backend_notify_rx(os_can_dev *dev, const os_can_frame *frame)`
  - `os_can_backend_notify_tx_space(os_can_dev *dev, uint32_t completed_count)`
  - `os_can_backend_notify_event(os_can_dev *dev, uint32_t events)`

## `<nuttx/typed/backend/console_transport.h>`

Transport-agnostic byte-stream contract for /dev/console (zero void*).

- **Types**: `os_console_rx_listener`, `os_console_transport_caps`, `os_console_transport_ctx`, `os_console_transport_ops`

## `<nuttx/typed/backend/crc.h>`

Backend contract for crc (`os_crc_dev`, `os_crc_backend`, `os_crc_family_config_t`).

- **Types**: `os_crc_dev`, `os_crc_backend`, `os_crc_family_config_t`, `os_crc_backend_ops`
- **Functions**:
  - `os_crc_register_device(const os_device_desc *dev, os_crc_backend *backend)`
  - `os_crc_family_reset(void)`

## `<nuttx/typed/backend/dac.h>`

Backend contract for dac (`os_dac_dev`, `os_dac_backend`, `os_dac_family_config_t`).

- **Types**: `os_dac_dev`, `os_dac_backend`, `os_dac_family_config_t`, `os_dac_backend_ops`
- **Functions**:
  - `os_dac_unpack_output_mode(uint32_t packed, uint8_t ch)`
  - `os_dac_register_device(const os_device_desc *dev, os_dac_backend *hw)`
  - `os_dac_family_reset(void)`
  - `os_dac_backend_notify_stream_event(os_dac_dev *dev, uint32_t events)`

## `<nuttx/typed/backend/display.h>`

Backend contract for display (`os_display_dev`, `os_display_backend`, `os_display_family_config_t`).

- **Types**: `os_display_dev`, `os_display_backend`, `os_display_family_config_t`, `os_display_layer_hw`, `os_display_backend_ops`
- **Functions**:
  - `os_display_register_device(const os_device_desc *dev, os_display_backend *backend)`
  - `os_display_family_reset(void)`
  - `os_display_backend_on_vsync(os_display_backend *backend)`
  - `os_display_backend_on_reload_done(os_display_backend *backend)`
  - `os_display_backend_on_error(os_display_backend *backend, bool underrun, bool transfer_error)`

## `<nuttx/typed/backend/eth.h>`

Backend contract for eth (`os_eth_family_config_t`, `os_eth_dev`, `os_eth_backend`).

- **Types**: `os_eth_family_config_t`, `os_eth_dev`, `os_eth_backend`, `os_phy_backend`, `os_phy_link_status`, `os_phy_info`, `os_phy_backend_ops`, `os_eth_backend_ops`
- **Functions**:
  - `os_eth_register_device(const os_device_desc *dev, os_eth_backend *hw)`
  - `os_eth_find_by_device(const os_device_desc *dev)`
  - `os_eth_mdio_read(os_eth_dev *eth_dev, uint8_t phy_addr, uint8_t reg, uint16_t *out_val)`
  - `os_eth_mdio_write(os_eth_dev *eth_dev, uint8_t phy_addr, uint8_t reg, uint16_t val)`
  - `os_eth_attach_phy(os_eth_dev *eth_dev, os_phy_backend *phy, const os_phy_info *info)`
  - `os_eth_family_reset(void)`
  - `os_eth_backend_notify_rx(os_eth_dev *dev)`
  - `os_eth_backend_notify_tx_done(os_eth_dev *dev, uint32_t completed_count)`
  - `os_eth_backend_record_rx_drop(os_eth_dev *dev)`
  - `os_eth_backend_record_tx_error(os_eth_dev *dev)`

## `<nuttx/typed/backend/gfx2d.h>`

Backend contract for gfx2d (`os_gfx2d_dev`, `os_gfx2d_backend`, `os_gfx2d_family_config_t`).

- **Types**: `os_gfx2d_dev`, `os_gfx2d_backend`, `os_gfx2d_family_config_t`, `os_gfx2d_hw_op`, `os_gfx2d_backend_ops`
- **Functions**:
  - `os_gfx2d_register_device(const os_device_desc *dev, os_gfx2d_backend *backend)`
  - `os_gfx2d_family_reset(void)`
  - `os_gfx2d_backend_on_done(os_gfx2d_backend *backend, os_result status)`

## `<nuttx/typed/backend/gpio.h>`

Backend contract for gpio (`os_gpio_phys_edge`, `os_gpio_family_config_t`, `os_gpio_dev`).

- **Types**: `os_gpio_phys_edge`, `os_gpio_family_config_t`, `os_gpio_dev`, `os_gpio_backend`, `os_gpio_backend_ops`
- **Functions**:
  - `os_gpio_register_device(const os_device_desc *dev, os_gpio_backend *hw)`
  - `os_gpio_backend_irq_event(os_gpio_dev *line, os_gpio_phys_edge latched_edge, bool current_phys_high)`
  - `os_gpio_family_reset(void)`

## `<nuttx/typed/backend/i2c.h>`

Backend contract for i2c (`os_i2c_family_config_t`, `os_i2c_step_flags`, `os_i2c_step_desc`).

- **Types**: `os_i2c_family_config_t`, `os_i2c_step_flags`, `os_i2c_step_desc`, `os_i2c_bus`, `os_i2c_backend`, `os_i2c_backend_ops`
- **Macros**: `OS_I2C_DMA_MIN_BYTES`
- **Functions**:
  - `os_i2c_register_device(const os_device_desc *dev, os_i2c_backend *hw)`
  - `os_i2c_backend_step_done(os_i2c_bus *bus, os_result status)`
  - `os_i2c_family_reset(void)`

## `<nuttx/typed/backend/input.h>`

Backend contract for input (`os_input_dev`, `os_input_backend`, `os_input_error_event`).

- **Types**: `os_input_dev`, `os_input_backend`, `os_input_error_event`, `os_input_family_config_t`, `os_input_raw_touch_point`, `os_input_raw_touch_frame`, `os_input_backend_ops`
- **Functions**:
  - `os_input_register_device(const os_device_desc *dev, os_input_backend *backend)`
  - `os_input_family_reset(void)`
  - `os_input_backend_submit_touch_frame(os_input_dev *dev, const os_input_raw_touch_frame *frame)`
  - `os_input_backend_cancel_all_touches(os_input_dev *dev, uint64_t ts_us)`
  - `os_input_backend_submit_event(os_input_dev *dev, const os_input_event *event)`
  - `os_input_backend_report_error(os_input_dev *dev, os_input_error_event event)`

## `<nuttx/typed/backend/irq_smp.h>`

Backend contract for irq smp (`os_irq_smp_slot`).

- **Types**: `os_irq_smp_slot`
- **Functions**:
  - `os_irq_smp_attach(os_irq_smp_slot *slot, os_irq_listener *listener)`
  - `os_irq_smp_enable(os_irq_smp_slot *slot)`
  - `os_irq_smp_disable(os_irq_smp_slot *slot)`
  - `os_irq_smp_dispatch(os_irq_smp_slot *slot)`
  - `os_irq_smp_synchronize(os_irq_smp_slot *slot)`
  - `os_irq_smp_detach(os_irq_smp_slot *slot)`

## `<nuttx/typed/backend/jpeg.h>`

Backend contract for jpeg (`os_jpeg_dev`, `os_jpeg_backend`, `os_jpeg_family_config_t`).

- **Types**: `os_jpeg_dev`, `os_jpeg_backend`, `os_jpeg_family_config_t`, `os_jpeg_backend_mode`, `os_jpeg_mcu_consumer`, `os_jpeg_mcu_producer`, `os_jpeg_decode_mcu_req`, `os_jpeg_encode_mcu_req`, `os_jpeg_decode_rgb_req`, `os_jpeg_encode_rgb_req`, `os_jpeg_backend_ops`
- **Functions**:
  - `os_jpeg_register_device(const os_device_desc *dev, os_jpeg_backend *backend)`
  - `os_jpeg_family_reset(void)`
  - `os_jpeg_backend_is_cancelled(const os_jpeg_backend *backend)`

## `<nuttx/typed/backend/mtd.h>`

Backend contract for mtd (`os_mtd_family_config_t`, `os_mtd_port`, `os_mtd_backend`).

- **Types**: `os_mtd_family_config_t`, `os_mtd_port`, `os_mtd_backend`, `os_mtd_backend_ops`
- **Functions**:
  - `os_mtd_register_device(const os_device_desc *dev, os_mtd_backend *hw)`
  - `os_mtd_backend_is_closing(const os_mtd_port *port)`
  - `os_mtd_family_reset(void)`

## `<nuttx/typed/backend/netdev_bridge.h>`

Backend contract for netdev bridge (`os_netdev_bridge_wq`, `os_netdev_bridge`, `os_netdev_bridge_ops`).

- **Types**: `os_netdev_bridge_wq`, `os_netdev_bridge`, `os_netdev_bridge_ops`, `os_netdev_bridge_config`, `os_netdev_bridge_state`
- **Macros**: `CONFIG_OS_NETDEV_BRIDGE_MAX_TX_SLOTS`, `OS_NETDEV_BRIDGE_MAX_TX_SLOTS`, `OS_NETDEV_BRIDGE_MAX_RX_QUOTA`
- **Functions**:
  - `os_netdev_bridge_is_valid_prefix(const char *prefix)`
  - `os_netdev_bridge_is_registered(const os_netdev_bridge *bridge)`
  - `os_netdev_bridge_register(os_netdev_bridge *bridge, const os_netdev_bridge_ops *ops, const os_netdev_bridge_config *cfg)`
  - `os_netdev_bridge_unregister(os_netdev_bridge *bridge)`
  - `os_netdev_bridge_set_carrier(os_netdev_bridge *bridge, bool up)`
  - `os_netdev_bridge_rxready(os_netdev_bridge *bridge)`
  - `os_netdev_bridge_txdone(os_netdev_bridge *bridge)`
  - `os_netdev_bridge_txdone_n(os_netdev_bridge *bridge, uint32_t count)`

## `<nuttx/typed/backend/pwm.h>`

Backend contract for pwm (`os_pwm_family_config_t`, `os_pwm_dev`, `os_pwm_backend`).

- **Types**: `os_pwm_family_config_t`, `os_pwm_dev`, `os_pwm_backend`, `os_pwm_backend_ops`
- **Functions**:
  - `os_pwm_register_device(const os_device_desc *dev, os_pwm_backend *hw)`
  - `os_pwm_family_reset(void)`

## `<nuttx/typed/backend/rng.h>`

Backend contract for rng (`os_rng_dev`, `os_rng_backend`, `os_rng_family_config_t`).

- **Types**: `os_rng_dev`, `os_rng_backend`, `os_rng_family_config_t`, `os_rng_slice_diag`, `os_rng_backend_ops`
- **Functions**:
  - `os_rng_register_device(const os_device_desc *dev, os_rng_backend *backend)`
  - `os_rng_family_reset(void)`

## `<nuttx/typed/backend/rtc.h>`

Backend contract for rtc (`os_rtc_family_config_t`, `os_rtc_backend`, `os_rtc_backend_ops`).

- **Types**: `os_rtc_family_config_t`, `os_rtc_backend`, `os_rtc_backend_ops`
- **Functions**:
  - `os_rtc_register_device(const os_device_desc *dev, os_rtc_backend *backend)`
  - `os_rtc_family_reset(void)`
  - `os_rtc_post_boot(void)`
  - `os_rtc_backend_on_alarm(os_rtc_backend *backend, uint8_t alarm_id)`

## `<nuttx/typed/backend/sdmmc.h>`

Backend contract for sdmmc (`os_sdmmc_bus_width`, `os_sdmmc_timing`, `os_sdmmc_media_policy`).

- **Types**: `os_sdmmc_bus_width`, `os_sdmmc_timing`, `os_sdmmc_media_policy`, `os_sdmmc_resp_kind`, `os_sdmmc_cmd_flags`, `os_sdmmc_cmd`, `os_sdmmc_bus_config`, `os_sdmmc_slot_caps`, `os_sdmmc_slot`, `os_sdmmc_hc_backend`, `os_sdmmc_hc_backend_ops`
- **Macros**: `OS_SDMMC_SECTOR_BYTES`
- **Functions**:
  - `os_sdmmc_slot_init(os_sdmmc_slot *slot, const os_device_desc *dev, os_sdmmc_hc_backend *hc, const os_sdmmc_slot_caps *caps)`
  - `os_sdmmc_hc_notify_xfer_done(os_sdmmc_slot *slot, os_result status)`
  - `os_sdmmc_hc_notify_card_detect(os_sdmmc_slot *slot, bool inserted)`
  - `os_sdmmc_reset_all(void)`

## `<nuttx/typed/backend/spi.h>`

Backend contract for spi (`os_spi_family_config_t`, `os_spi_bus`, `os_spi_backend`).

- **Types**: `os_spi_family_config_t`, `os_spi_bus`, `os_spi_backend`, `os_spi_backend_ops`
- **Macros**: `OS_SPI_POLL_FASTPATH_BYTES`
- **Functions**:
  - `os_spi_register_device(const os_device_desc *dev, os_spi_backend *hw)`
  - `os_spi_backend_transfer_done(os_spi_bus *bus, os_result status)`
  - `os_spi_family_reset(void)`

## `<nuttx/typed/backend/surface.h>`

Backend contract for surface (`os_surface_cpu_addr_uptr`, `os_surface_effective_align`, `os_surface_format_align`).

- **Macros**: `OS_SURFACE_MAP_STATE_NONE`, `OS_SURFACE_MAP_STATE_RW`, `OS_SURFACE_MAP_STATE_RO`, `OS_SURFACE_VALID_FLAGS`, `OS_PIXEL_FMT_KNOWN_MASK`
- **Functions**:
  - `os_surface_cpu_addr_uptr(const os_surface *s)`
  - `os_surface_effective_align(uint32_t hw_align_bytes)`
  - `os_surface_format_align(uint32_t hw_align_bytes, os_pixel_format fmt)`
  - `os_surface_alloc_for_master(uint8_t master_id, os_dma_alloc_policy policy, uint16_t hw_align_bytes, const os_surface_spec *spec, uint8_t extra_flags, uint8_t domain, os_surface *out_surf)`
  - `os_surface_wrap_for_master(uint8_t master_id, uint16_t hw_align_bytes, uint8_t *cpu_addr, uint32_t size_bytes, uint32_t stride_bytes, const os_surface_spec *spec, uint8_t extra_flags, uint8_t domain, os_surface *out_surf)`
  - `os_surface_free_internal(os_surface *s, uint8_t domain)`
  - `os_surface_desc_valid(const os_surface *s, uintptr_t *out_cpu_base, uint32_t *out_bpp, uint32_t *out_used_bytes)`
  - `os_surface_resolve_bus_region(uint8_t master_id, const os_surface *s, os_rect region, uint32_t req_align, bool is_write, uint8_t domain, uintptr_t *out_bus_base, uintptr_t *out_pixel_addr)`
  - `os_surface_prepare_hw_write(os_surface *s, uint16_t y0, uint16_t y1, uint8_t domain)`
  - `os_surface_prepare_hw_read(os_surface *s, uint16_t y0, uint16_t y1, uint8_t domain)`
  - `os_surface_sync_for_cpu_read(os_surface *s, uint16_t y0, uint16_t y1, uint8_t domain)`
  - `os_surface_clean_cpu_band(os_surface *s, const os_rect *dirty_rects, uint32_t dirty_count, uint32_t coalesce_threshold, uint8_t domain)`

## `<nuttx/typed/backend/sync.h>`

Backend contract for sync (`os_typed_cpu_relax`, `os_typed_abort_requested`, `os_typed_sem_wait_deadline`).

- **Functions**:
  - `os_typed_cpu_relax(void)`
  - `os_typed_abort_requested(const volatile bool *flag)`
  - `os_typed_sem_wait_deadline(sem_t *sem, os_deadline deadline, uint8_t domain)`
  - `os_typed_sem_drain(sem_t *sem)`

## `<nuttx/typed/backend/timer.h>`

Backend contract for timer (`os_timer_dev`, `os_timer_backend`, `os_timer_family_config_t`).

- **Types**: `os_timer_dev`, `os_timer_backend`, `os_timer_family_config_t`, `os_timer_backend_ops`
- **Functions**:
  - `os_timer_register_device(const os_device_desc *dev, os_timer_backend *hw)`
  - `os_timer_family_reset(void)`
  - `os_timer_hw_notify_expire(os_timer_backend *hw, bool oneshot_stopped)`
  - `os_timer_hw_notify_overflow(os_timer_backend *hw, uint64_t raw_cnt)`
  - `os_timer_hw_notify_capture(os_timer_backend *hw, const os_timer_capture_sample *sample, bool overcaptured)`
  - `os_timer_hw_notify_overcapture(os_timer_backend *hw)`

## `<nuttx/typed/backend/uart.h>`

Backend contract for uart (`os_uart_rx_mode`, `os_uart_delimiter`, `os_uart_family_config_t`).

- **Types**: `os_uart_rx_mode`, `os_uart_delimiter`, `os_uart_family_config_t`, `os_uart_port`, `os_uart_backend`, `os_uart_backend_ops`
- **Functions**:
  - `os_uart_register_device(const os_device_desc *dev, os_uart_backend *hw)`
  - `os_uart_backend_rx_free_space(const os_uart_port *port)`
  - `os_uart_backend_rx_push(os_uart_port *port, const uint8_t *data, uint32_t len, uint32_t flags)`
  - `os_uart_backend_rx_event(os_uart_port *port, uint32_t flags)`
  - `os_uart_backend_rx_drop(os_uart_port *port, uint32_t dropped_bytes)`
  - `os_uart_backend_tx_done(os_uart_port *port)`
  - `os_uart_backend_tx_error(os_uart_port *port, uint32_t sent_bytes)`
  - `os_uart_family_reset(void)`

## `<nuttx/typed/backend/usb_dev.h>`

Backend contract for usb dev (`os_usb_dev_family_config_t`, `os_usb_dev_port`, `os_usb_udc_backend`).

- **Types**: `os_usb_dev_family_config_t`, `os_usb_dev_port`, `os_usb_udc_backend`, `os_usb_function`, `os_usb_udc_backend_ops`, `os_usb_function_ops`
- **Macros**: `CONFIG_OS_USB_DEV_MAX_FUNCTIONS`, `CONFIG_OS_USB_DEV_MAX_SERIAL_LEN`, `OS_USB_DEV_MAX_ENDPOINTS`, `OS_USB_DEV_MAX_FUNCTIONS`, `OS_USB_DEV_MAX_SERIAL_LEN`, `OS_USB_SETUP_PKT_BYTES`
- **Functions**:
  - `os_usb_dev_register_device(const os_device_desc *dev, os_usb_udc_backend *hw)`
  - `os_usb_udc_on_reset(os_usb_dev_port *port, os_usb_speed speed)`
  - `os_usb_udc_on_disconnect(os_usb_dev_port *port)`
  - `os_usb_udc_on_suspend(os_usb_dev_port *port)`
  - `os_usb_udc_on_resume(os_usb_dev_port *port)`
  - `os_usb_udc_on_setup(os_usb_dev_port *port, const uint8_t setup_8b[OS_USB_SETUP_PKT_BYTES])`
  - `os_usb_udc_on_setup_dma(os_usb_dev_port *port, uintptr_t setup_bus_addr)`
  - `os_usb_udc_on_ep_in_done(os_usb_dev_port *port, uint8_t ep_in, uint32_t xferred)`
  - `os_usb_udc_on_ep_out_done(os_usb_dev_port *port, uint8_t ep_out, uint32_t xferred)`
  - `os_usb_dev_family_reset(void)`
  - `os_usb_serial_family_reset(void)`
  - `os_usb_bulk_family_reset(void)`
  - `os_usb_msc_family_reset(void)`
  - `os_usb_net_family_reset(void)`
  - `os_usb_dev_port_from_device(const os_device_desc *dev)`
  - `os_usb_dev_register_function(os_usb_dev_port *port, os_usb_function *fn)`
  - `os_usb_dev_unregister_function(os_usb_dev_port *port, os_usb_function *fn)`
  - `os_usb_dev_get_speed(const os_usb_dev_port *port)`
  - `os_usb_dev_is_configured(const os_usb_dev_port *port)`
  - `os_usb_dev_uses_dma(const os_usb_dev_port *port)`
  - `os_usb_dev_ep_open(os_usb_dev_port *port, os_usb_function *owner, uint8_t ep_addr, os_usb_ep_type type, uint16_t mps, uint32_t *out_ep_gen)`
  - `os_usb_dev_ep_close(os_usb_dev_port *port, uint8_t ep_addr, uint32_t ep_gen)`
  - `os_usb_dev_ep_tx(os_usb_dev_port *port, uint8_t ep_in, uint32_t ep_gen, const uint8_t *buf, uint32_t len)`
  - `os_usb_dev_ep_rx(os_usb_dev_port *port, uint8_t ep_out, uint32_t ep_gen, uint8_t *buf, uint32_t max_len)`
  - `os_usb_dev_ep_stall(os_usb_dev_port *port, uint8_t ep_addr, uint32_t ep_gen, bool stall)`
  - `os_usb_dev_ep_abort(os_usb_dev_port *port, uint8_t ep_addr, uint32_t ep_gen)`

## `<nuttx/typed/backend/wdt.h>`

Backend contract for wdt (`os_wdt_family_config_t`, `os_wdt_hw_timing`, `os_wdt_backend_ops`).

- **Types**: `os_wdt_family_config_t`, `os_wdt_hw_timing`, `os_wdt_backend_ops`, `os_wdt_backend`
- **Functions**:
  - `os_wdt_register_device(const os_device_desc *dev, os_wdt_backend *backend)`
  - `os_wdt_family_reset(void)`
  - `os_wdt_backend_on_pretimeout(os_wdt_backend *backend)`

## `<nuttx/typed/backend/adc_storage.h>`

Runtime device layout definition `struct os_adc_dev` (restricted to generated `typed_firmware.c` and ADC family runtime).

- **Types**: `struct os_adc_dev`

## `<nuttx/typed/backend/adc_stream_storage.h>`

Runtime device layout definition `struct os_adc_stream_dev` (restricted to generated `typed_firmware.c` and ADC_STREAM family runtime).

- **Types**: `struct os_adc_stream_dev`

## `<nuttx/typed/backend/block_storage.h>`

Runtime device layout definition `struct os_block_port` (restricted to generated `typed_firmware.c` and BLOCK family runtime).

- **Types**: `struct os_block_port`, `os_block_dev`

## `<nuttx/typed/backend/can_storage.h>`

Runtime device layout definition `struct os_can_dev` (restricted to generated `typed_firmware.c` and CAN family runtime).

- **Types**: `struct os_can_dev`

## `<nuttx/typed/backend/crc_storage.h>`

Runtime device layout definition `struct os_crc_dev` (restricted to generated `typed_firmware.c` and CRC family runtime).

- **Types**: `struct os_crc_dev`
- **Macros**: `CONFIG_OS_CRC_SLICE_BYTES`

## `<nuttx/typed/backend/dac_storage.h>`

Runtime device layout definition `struct os_dac_dev` (restricted to generated `typed_firmware.c` and DAC family runtime).

- **Types**: `struct os_dac_dev`

## `<nuttx/typed/backend/display_storage.h>`

Runtime device layout definition `os_display_slot_op` (restricted to generated `typed_firmware.c` and DISPLAY family runtime).

- **Types**: `os_display_slot_op`, `os_display_layer_slot`, `os_display_layer_state`, `struct os_display_dev`

## `<nuttx/typed/backend/eth_storage.h>`

Runtime device layout definition `struct os_eth_dev` (restricted to generated `typed_firmware.c` and ETH family runtime).

- **Types**: `struct os_eth_dev`

## `<nuttx/typed/backend/gfx2d_storage.h>`

Runtime device layout definition `struct os_gfx2d_dev` (restricted to generated `typed_firmware.c` and GFX2D family runtime).

- **Types**: `struct os_gfx2d_dev`
- **Macros**: `CONFIG_OS_GFX2D_BATCH_CHUNK`

## `<nuttx/typed/backend/gpio_storage.h>`

Runtime device layout definition `struct os_gpio_dev` (restricted to generated `typed_firmware.c` and GPIO family runtime).

- **Types**: `struct os_gpio_dev`

## `<nuttx/typed/backend/i2c_storage.h>`

Runtime device layout definition `struct os_i2c_bus` (restricted to generated `typed_firmware.c` and I2C family runtime).

- **Types**: `struct os_i2c_bus`, `os_i2c_dev`

## `<nuttx/typed/backend/input_storage.h>`

Runtime device layout definition `struct os_input_dev` (restricted to generated `typed_firmware.c` and INPUT family runtime).

- **Types**: `struct os_input_dev`
- **Macros**: `OS_INPUT_SYNC_STORAGE_WORDS`

## `<nuttx/typed/backend/jpeg_storage.h>`

Runtime device layout definition `struct os_jpeg_dev` (restricted to generated `typed_firmware.c` and JPEG family runtime).

- **Types**: `struct os_jpeg_dev`

## `<nuttx/typed/backend/mtd_storage.h>`

Runtime device layout definition `struct os_mtd_port` (restricted to generated `typed_firmware.c` and MTD family runtime).

- **Types**: `struct os_mtd_port`, `os_mtd_dev`
- **Macros**: `OS_MTD_SYNC_STORAGE_WORDS`

## `<nuttx/typed/backend/pwm_storage.h>`

Runtime device layout definition `struct os_pwm_dev` (restricted to generated `typed_firmware.c` and PWM family runtime).

- **Types**: `struct os_pwm_dev`

## `<nuttx/typed/backend/rng_storage.h>`

Runtime device layout definition `struct os_rng_dev` (restricted to generated `typed_firmware.c` and RNG family runtime).

- **Types**: `struct os_rng_dev`
- **Macros**: `CONFIG_OS_RNG_SLICE_BYTES`

## `<nuttx/typed/backend/rtc_storage.h>`

Runtime device layout definition `os_rtc_dev` (restricted to generated `typed_firmware.c` and RTC family runtime).

- **Types**: `os_rtc_dev`

## `<nuttx/typed/backend/spi_storage.h>`

Runtime device layout definition `struct os_spi_bus` (restricted to generated `typed_firmware.c` and SPI family runtime).

- **Types**: `struct os_spi_bus`, `os_spi_dev`

## `<nuttx/typed/backend/timer_storage.h>`

Runtime device layout definition `struct os_timer_dev` (restricted to generated `typed_firmware.c` and TIMER family runtime).

- **Types**: `struct os_timer_dev`
- **Macros**: `OS_TIMER_SYNC_STORAGE_WORDS`

## `<nuttx/typed/backend/uart_storage.h>`

Runtime device layout definition `struct os_uart_port` (restricted to generated `typed_firmware.c` and UART family runtime).

- **Types**: `struct os_uart_port`, `os_uart_dev`

## `<nuttx/typed/backend/usb_bulk_storage.h>`

Runtime device layout definition `os_usb_bulk_family_config_t` (restricted to generated `typed_firmware.c` and USB_BULK family runtime).

- **Types**: `os_usb_bulk_family_config_t`, `struct os_usb_bulk_port`, `os_usb_bulk_instance`

## `<nuttx/typed/backend/usb_dev_storage.h>`

Runtime device layout definition `os_usb_dev_phase` (restricted to generated `typed_firmware.c` and USB_DEV family runtime).

- **Types**: `os_usb_dev_phase`, `os_usb_ep0_stage`, `os_usb_ep_slot`, `struct os_usb_dev_port`, `os_usb_dev_instance`

## `<nuttx/typed/backend/usb_msc_storage.h>`

Runtime device layout definition `os_usb_msc_family_config_t` (restricted to generated `typed_firmware.c` and USB_MSC family runtime).

- **Types**: `os_usb_msc_family_config_t`, `struct os_usb_msc_port`, `os_usb_msc_instance`

## `<nuttx/typed/backend/usb_net_storage.h>`

Runtime device layout definition `os_usb_net_family_config_t` (restricted to generated `typed_firmware.c` and USB_NET family runtime).

- **Types**: `os_usb_net_family_config_t`, `os_usb_net_rx_dgram`, `struct os_usb_net_port`, `os_usb_net_instance`
- **Macros**: `CONFIG_OS_USB_NET_MAX_RX_DATAGRAMS`, `OS_USB_NET_MAX_RX_DATAGRAMS`

## `<nuttx/typed/backend/usb_serial_storage.h>`

Runtime device layout definition `os_usb_serial_family_config_t` (restricted to generated `typed_firmware.c` and USB_SERIAL family runtime).

- **Types**: `os_usb_serial_family_config_t`, `struct os_usb_serial_port`, `os_usb_serial_instance`

## `<nuttx/typed/backend/wdt_storage.h>`

Runtime device layout definition `struct os_wdt_dev` (restricted to generated `typed_firmware.c` and WDT family runtime).

- **Types**: `struct os_wdt_dev`, `os_wdt_dev`
- **Macros**: `OS_WDT_SYNC_STORAGE_WORDS`
