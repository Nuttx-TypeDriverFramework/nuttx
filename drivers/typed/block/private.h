#ifndef __DRIVERS_TYPED_BLOCK_PRIVATE_H
#define __DRIVERS_TYPED_BLOCK_PRIVATE_H

#include <nuttx/typed/block.h>
#include <nuttx/typed/backend/block.h>
#include <nuttx/typed/memory.h>
#include <nuttx/typed/resource.h>
#include <nuttx/spinlock.h>
#include <nuttx/wdog.h>

#include "../core/internal.h"

#include <stdbool.h>

#define BLOCK_READ_OPERATION    ((OS_DOMAIN_STORAGE << 16) | 0x0201u)
#define BLOCK_WRITE_OPERATION   ((OS_DOMAIN_STORAGE << 16) | 0x0202u)
#define BLOCK_FLUSH_OPERATION   ((OS_DOMAIN_STORAGE << 16) | 0x0203u)
#define BLOCK_DISCARD_OPERATION ((OS_DOMAIN_STORAGE << 16) | 0x0204u)

#define BLOCK_CAP_READ    (1u << 0)
#define BLOCK_CAP_WRITE   (1u << 1)
#define BLOCK_CAP_FLUSH   (1u << 2)
#define BLOCK_CAP_DISCARD (1u << 3)

struct block_adapter;

struct block_transfer
{
  struct block_transfer *next;
  struct block_adapter *adapter;
  os_request *request;
  os_block_backend_plan plan;
  os_block_progress progress;
  os_block_completion completion;
  void *completion_context;
  os_dma_mapping *mapping;
  os_resource_group *channel;
  uint8_t *owned_tx;
  uint64_t sequence;
  uint32_t count;
  uint32_t buffer_policy;
  bool submitted_mapping;
  bool completed;
  bool quiesced;
  bool finishing;
  bool started;
  bool queued;
  os_result operation_result;
};

struct block_adapter
{
  const os_block_backend_ops *ops;
  void *context;
  void (*retire_context)(void *context);
  os_descriptor_id descriptor;
  os_epoch epoch;
  os_block_caps caps;
  os_block_geometry geometry;
  struct block_transfer *head;
  struct block_transfer *tail;
  uint32_t opened;
  bool initialized;
  bool shutting_down;
  bool forwarded;
  bool cleanup_waiting;
  struct wdog_s cleanup_wdog;
  uint64_t next_sequence;
  uint64_t failed_write_sequence;
  os_result write_error;
  spinlock_t lock;
};

os_result block_result(uint32_t code);
os_result block_backend_register_forwarded(os_descriptor_id descriptor,
    const os_block_backend_ops *ops, void *context,
    void (*retire_context)(void *context));
void block_transfer_destroy(void *context);
void block_start_worker(void *context);
void block_finish_worker(void *context);
os_result block_submit(os_block_session *block, uint32_t operation,
                       uint64_t lba, uint32_t count, uint8_t *bytes,
                       uint32_t buffer_bytes,
                       const os_submit_options *options,
                       os_block_completion completion, void *context,
                       os_request **out);
os_result block_sync(os_block_session *block, uint32_t operation,
                     uint64_t lba, uint32_t count, uint8_t *bytes,
                     uint32_t buffer_bytes, os_deadline deadline,
                     os_block_progress *out);

#endif
