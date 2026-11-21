#ifndef __DRIVERS_TYPED_SPI_PRIVATE_H
#define __DRIVERS_TYPED_SPI_PRIVATE_H

#include <nuttx/typed/spi.h>
#include <nuttx/typed/backend/spi.h>
#include <nuttx/typed/resource.h>

#include <stdbool.h>

struct os_control_call_guard;
struct os_session_core;
struct spi_transfer;

struct spi_target
{
  os_descriptor_id descriptor;
  os_spi_config config;
  os_spi_config observed;
  os_spi_state state;
  uint32_t opened;
  bool owner_open;
  bool recover_ready;
  bool recover_confirmed;
  struct spi_target *next;
};

struct spi_adapter
{
  const os_spi_backend_ops *ops;
  void *context;
  os_descriptor_id controller;
  os_spi_capabilities caps;
  uint32_t opened;
  bool shutting_down;
  bool busy;
  bool control_busy;
  bool unavailable;
  bool recovery_attempting;
  struct os_control_call_guard *recovery_guard;
  struct os_session_core *recovery_session;
  struct spi_transfer *fault_transfer;
  bool fault_retrying;
  struct spi_target *targets;
};

os_result spi_claim_controller(struct spi_adapter *adapter,
                               os_descriptor_id target,
                               uint64_t expected_config_epoch);
void spi_release_controller(struct spi_adapter *adapter,
                             os_descriptor_id target);
os_result spi_target_snapshot(struct spi_adapter *adapter,
                              os_descriptor_id descriptor,
                              os_spi_config *config,
                              os_spi_capabilities *caps,
                              uint32_t *configured_frequency_hz,
                              uint64_t *config_epoch);
os_result os_spi_validate_default_config(const os_spi_config *source,
                                          uint32_t source_bytes);
os_result spi_prepare_config(struct spi_adapter *adapter,
                              os_descriptor_id descriptor,
                              const os_spi_config *desired,
                              const os_spi_capabilities *caps,
                              os_spi_config *resolved);
os_result spi_apply_prepared(struct spi_adapter *adapter,
                              os_descriptor_id descriptor,
                              const os_spi_config *desired,
                              const os_spi_config *resolved,
                              os_spi_config *actual, bool *observed);
os_result spi_transfer_fault_begin(struct spi_transfer *transfer,
                                    const os_spi_config *observation,
                                    bool observed, os_result reason);
os_result spi_transfer_fault_retry(struct spi_adapter *adapter,
                                    os_request_id marker);
bool spi_transfer_fault_pending(struct spi_adapter *adapter);
void spi_transfer_fault_clear(struct spi_transfer *transfer);

#define SPI_TRANSFER_OPERATION ((OS_DOMAIN_SPI << 16) | 1u)

struct spi_transfer
{
  os_spi_progress result;
  os_request *request;
  struct spi_adapter *adapter;
  os_spi_backend_plan plan;
  os_spi_capabilities caps;
  os_spi_config resolved;
  os_spi_config actual;
  os_result fault_reason;
  /* The lower configuration error is separate from Core's first stop. */
  os_result configure_error;
  os_spi_backend_progress reported;
  os_spi_backend_segment *segments;
  uint8_t **owned_tx;
  uint8_t **rx_buffers;
  os_dma_mapping **tx_mappings;
  os_dma_mapping **rx_mappings;
  uint8_t *tx_mapping_done;
  uint8_t *rx_mapping_done;
  uint8_t *tx_mapping_submitted;
  uint8_t *rx_mapping_submitted;
  os_resource_group *dma_channels;
  uint32_t segment_count;
  os_descriptor_id controller;
  bool report_seen;
  bool settled;
  bool start_attempted;
  bool profile_slot;
  os_spi_completion completion;
  void *completion_context;
};

void spi_transfer_worker(void *context);
void spi_finish_report(void *context);
os_result spi_reject_started(struct spi_transfer *transfer, os_result reason);

#endif
