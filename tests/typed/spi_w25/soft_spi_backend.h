#ifndef N_SPI_SOFT_BACKEND_H
#define N_SPI_SOFT_BACKEND_H

#include <windows.h>
#include <nuttx/typed/backend/spi.h>

struct nspi_soft_spi
{
  SRWLOCK lock;
  os_descriptor_id controller;
  os_spi_backend_plan active_plan;
  os_spi_backend_progress last_progress;
  os_spi_config hardware_line;
  uint32_t active;
  uint32_t hold;
  uint32_t stop_requested;
  uint32_t cs_asserts;
  uint32_t cs_releases;
  uint32_t segment_count;
  uint32_t last_cs;
  uint32_t last_requested_frequency;
  uint32_t last_rate_goal;
  uint32_t last_hw_mode;
  uint32_t last_hw_frequency_hz;
  uint32_t wrong_line_attempts;
  os_epoch last_epoch;
  uint32_t engine_starts;
  uint32_t fault_config_once;
  uint32_t fault_rollback_once;
  uint32_t fault_invalid_once;
  uint32_t fault_invalid_rollback_once;
  uint32_t fault_mode1_once;
  uint32_t fault_transaction_once;
  uint32_t pause_transaction_fault_once;
  HANDLE config_fault_entered;
  HANDLE config_fault_continue;
  uint32_t control_quiesced;
  uint32_t shutdown_calls;
  uint32_t describe_calls;
};

extern const os_spi_backend_ops nspi_soft_spi_ops;
void nspi_soft_spi_init(struct nspi_soft_spi *spi,
                        os_descriptor_id controller);
os_result nspi_soft_spi_finish(struct nspi_soft_spi *spi);
void nspi_soft_spi_confirm_control_quiesced(struct nspi_soft_spi *spi);

#endif
