/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
#ifndef __GENERATED_TYPED_PROFILE_CAPACITY_H
#define __GENERATED_TYPED_PROFILE_CAPACITY_H
#include <stddef.h>
#include <stdint.h>
#include <nuttx/typed/types.h>

typedef struct os_crc_capacity {
  os_abi_header abi;
  uint32_t context_slots;
  uint32_t request_slots;
} os_crc_capacity;
_Static_assert(sizeof(os_crc_capacity) == 16u, "capacity size");
_Static_assert(offsetof(os_crc_capacity, context_slots) == 8u, "capacity field offset");
_Static_assert(offsetof(os_crc_capacity, request_slots) == 12u, "capacity field offset");

typedef struct os_gpio_capacity {
  os_abi_header abi;
  uint32_t subscription_slots;
  uint32_t edge_queue_depth;
} os_gpio_capacity;
_Static_assert(sizeof(os_gpio_capacity) == 16u, "capacity size");
_Static_assert(offsetof(os_gpio_capacity, subscription_slots) == 8u, "capacity field offset");
_Static_assert(offsetof(os_gpio_capacity, edge_queue_depth) == 12u, "capacity field offset");

typedef struct os_qspi_capacity {
  os_abi_header abi;
  uint32_t mapped_lease_slots;
  uint32_t max_command_bytes;
} os_qspi_capacity;
_Static_assert(sizeof(os_qspi_capacity) == 16u, "capacity size");
_Static_assert(offsetof(os_qspi_capacity, mapped_lease_slots) == 8u, "capacity field offset");
_Static_assert(offsetof(os_qspi_capacity, max_command_bytes) == 12u, "capacity field offset");

typedef struct os_spi_capacity {
  os_abi_header abi;
  uint32_t max_segments;
  uint32_t max_words_per_segment;
} os_spi_capacity;
_Static_assert(sizeof(os_spi_capacity) == 16u, "capacity size");
_Static_assert(offsetof(os_spi_capacity, max_segments) == 8u, "capacity field offset");
_Static_assert(offsetof(os_spi_capacity, max_words_per_segment) == 12u, "capacity field offset");

typedef struct os_dac_capacity {
  os_abi_header abi;
  uint32_t max_finite_frames;
  uint32_t period_slots;
  uint32_t frames_per_period;
} os_dac_capacity;

typedef struct os_uart_capacity {
  os_abi_header abi;
  uint32_t rx_ring_bytes;
  uint32_t rx_chunk_slots;
  uint32_t rx_chunk_bytes;
  uint32_t packet_pool_count;
  uint32_t max_packet_bytes;
  uint32_t metadata_receivers_max;
} os_uart_capacity;

typedef struct os_can_capacity {
  os_abi_header abi;
  uint32_t rx_frames_per_session;
  uint32_t filter_slots;
  uint32_t tx_receipt_slots;
} os_can_capacity;

typedef struct os_i2c_capacity {
  os_abi_header abi;
  uint32_t max_messages;
  uint32_t max_bytes_per_message;
} os_i2c_capacity;

typedef struct os_mtd_capacity {
  os_abi_header abi;
  uint32_t page_work_slots;
  uint32_t max_page_bytes;
} os_mtd_capacity;

typedef struct os_block_capacity {
  os_abi_header abi;
  uint32_t max_blocks_per_request;
  uint32_t mapping_slots;
} os_block_capacity;

typedef struct os_display_capacity {
  os_abi_header abi;
  uint32_t surface_slots;
  uint32_t max_surface_bytes;
} os_display_capacity;

typedef struct os_audio_capacity {
  os_abi_header abi;
  uint32_t period_slots;
  uint32_t frames_per_period;
} os_audio_capacity;

typedef struct os_entropy_capacity {
  os_abi_header abi;
  uint32_t max_request_bytes;
} os_entropy_capacity;

typedef struct os_ethernet_capacity {
  os_abi_header abi;
  uint32_t tx_packets;
  uint32_t rx_packets;
  uint32_t max_frame_bytes;
} os_ethernet_capacity;

typedef struct os_sdmmc_capacity {
  os_abi_header abi;
  uint32_t metadata_bytes;
  uint32_t media_events;
} os_sdmmc_capacity;

typedef struct os_sensor_capacity {
  os_abi_header abi;
  uint32_t batch_frames;
  uint32_t event_slots;
} os_sensor_capacity;

typedef struct os_timer_capacity {
  os_abi_header abi;
  uint32_t event_slots;
  uint32_t capture_slots;
} os_timer_capacity;

typedef struct os_rtc_capacity {
  os_abi_header abi;
  uint32_t alarm_slots;
} os_rtc_capacity;

typedef struct os_adc_capacity {
  os_abi_header abi;
  uint32_t batch_requests;
  uint32_t batch_frames;
  uint32_t period_frames;
  uint32_t periods;
  uint32_t channels;
  uint32_t native_storage_bytes;
  uint32_t capture_raw_stride_bytes;
  uint32_t raw_alignment;
  uint32_t normalize_required;
  uint32_t public_code_buffers;
} os_adc_capacity;

typedef struct os_usb_host_capacity {
  os_abi_header abi;
  uint32_t devices;
  uint32_t interfaces;
  uint32_t endpoints;
  uint32_t descriptor_bytes;
  uint32_t descriptor_bytes_per_device;
  uint32_t queue_per_endpoint;
  uint32_t requests;
  uint32_t iso_requests;
  uint32_t iso_packets_per_request;
  uint32_t ports;
  uint64_t enumeration_timeout_ns;
  uint64_t attach_delay_ns;
  uint64_t periodic_budget_ns;
} os_usb_host_capacity;

typedef struct os_usb_device_capacity {
  os_abi_header abi;
  uint32_t descriptor_bytes;
  uint32_t endpoints;
  uint32_t requests;
  uint32_t queue_per_endpoint;
  uint32_t control_tokens;
  uint32_t setup_reports;
} os_usb_device_capacity;

typedef struct os_camera_capacity {
  os_abi_header abi;
  uint32_t frames;
  uint32_t max_stride_bytes;
  uint32_t max_height;
  uint32_t hardware_captures;
  uint32_t consumers;
  uint32_t capture_requests;
} os_camera_capacity;

typedef struct os_console_capacity {
  os_abi_header abi;
  uint32_t queue_count;
  uint32_t packet_bytes;
  uint32_t packet_leases;
  uint32_t read_descriptions;
  uint32_t write_descriptions;
  uint32_t shell_workers;
  uint32_t shell_commands;
  uint32_t shell_argv;
  uint32_t shell_line_bytes;
  uint32_t poll_waiters;
  uint32_t shell_instances;
  uint32_t shell_worker_stack_bytes;
  uint32_t shell_worker_priority;
} os_console_capacity;

#endif
