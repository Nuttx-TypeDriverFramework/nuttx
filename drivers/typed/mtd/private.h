#ifndef __DRIVERS_TYPED_MTD_PRIVATE_H
#define __DRIVERS_TYPED_MTD_PRIVATE_H

#include "../core/internal.h"

#include <nuttx/spinlock.h>
#include <nuttx/typed/mtd.h>
#include <nuttx/typed/backend/mtd.h>
#include <stdbool.h>
#include <stdint.h>

#define MTD_READ_OPERATION    ((OS_DOMAIN_STORAGE << 16) | 0x0301u)
#define MTD_PROGRAM_OPERATION ((OS_DOMAIN_STORAGE << 16) | 0x0302u)
#define MTD_ERASE_OPERATION   ((OS_DOMAIN_STORAGE << 16) | 0x0303u)
#define MTD_SYNC_OPERATION    ((OS_DOMAIN_STORAGE << 16) | 0x0304u)

#define MTD_CAP_PROGRAM  (1u << 0)
#define MTD_CAP_ERASE    (1u << 1)
#define MTD_CAP_BAD_QUERY (1u << 2)
#define MTD_CAP_BAD_MARK  (1u << 3)
#define MTD_CAP_ECC       (1u << 4)
#define MTD_CAP_SYNC      (1u << 5)
#define MTD_CAP_UNIFORM   (1u << 6)

struct mtd_adapter;

struct mtd_transfer
{
  struct mtd_transfer *next;
  struct mtd_adapter *adapter;
  os_request *request;
  os_mtd_backend_plan plan;
  os_mtd_progress progress;
  os_mtd_completion completion;
  void *completion_context;
  uint8_t *owned_tx;
  uint8_t *bytes;
  uint64_t offset;
  uint64_t count;
  uint64_t cursor;
  uint64_t sequence;
  uint64_t chunk_serial;
  uint64_t chunk_units;
  uint32_t operation;
  uint32_t unit_kind;
  uint32_t buffer_policy;
  bool queued;
  bool started;
  bool chunk_started;
  bool chunk_completed;
  bool chunk_quiesced;
  bool finishing;
  bool schedule_failed;
  bool ecc_reported;
  os_result operation_result;
};

struct mtd_adapter
{
  const os_mtd_backend_ops *ops;
  void *context;
  os_descriptor_id descriptor;
  os_device_id device_id;
  uint64_t generation;
  uint32_t binding_id;
  os_mtd_caps caps;
  os_mtd_geometry geometry;
  struct mtd_transfer *head;
  struct mtd_transfer *tail;
  uint64_t next_sequence;
  uint64_t failed_write_sequence;
  os_result failed_write_result;
  uint32_t opened;
  bool initialized;
  bool initializing;
  bool initialize_attempted;
  bool retiring;
  bool cleanup_running;
  bool shutdown_running;
  bool shutdown_done;
  bool stop_new_writes;
  bool maintenance;
  bool forwarded;
  spinlock_t lock;
};

os_result mtd_result(uint32_t code);
os_result os_typed_mtd_start_device(os_descriptor_id descriptor);
os_result os_typed_mtd_cleanup_failed_device(
    os_descriptor_id descriptor, os_device_id expected_child_device,
    uint64_t expected_generation, os_deadline deadline);
bool mtd_geometry_valid(const os_mtd_caps *caps,
                        const os_mtd_geometry *geometry);
os_result mtd_view_adapter(os_mtd_session *mtd, struct mtd_adapter **out);
os_result mtd_submit(os_mtd_session *mtd, uint32_t operation,
                     uint64_t offset, uint64_t count, uint8_t *bytes,
                     const os_submit_options *options,
                     os_mtd_completion completion, void *context,
                     os_request **out);
os_result mtd_sync_operation(os_mtd_session *mtd, uint32_t operation,
                             uint64_t offset, uint64_t count, uint8_t *bytes,
                             os_deadline deadline, os_mtd_progress *out);
void mtd_worker(void *context);
void mtd_transfer_destroy(void *context);

#endif
