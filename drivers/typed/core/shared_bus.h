#ifndef __DRIVERS_TYPED_CORE_SHARED_BUS_H
#define __DRIVERS_TYPED_CORE_SHARED_BUS_H

#include <drivers/typed/core/multi_session.h>
#include <stdbool.h>
#include <stdint.h>

struct os_typed_shared_bus;

typedef struct os_typed_shared_bus_ops
{
  os_result (*on_first_open)(struct os_typed_shared_bus *bus,
                             os_typed_msess_node *first_session);
  void      (*on_last_close)(struct os_typed_shared_bus *bus);
  os_result (*can_open_locked)(struct os_typed_shared_bus *bus,
                               const os_typed_msess_node *cand);
  void      (*hw_abort_xfer)(struct os_typed_shared_bus *bus);
  void      (*on_reset_destroy)(struct os_typed_shared_bus *bus);
} os_typed_shared_bus_ops;

typedef struct os_typed_shared_bus
{
  os_typed_msess_dev             msess;         /* First member; carries initialized */
  os_typed_fifo_gate             gate;          /* Fair FIFO gate (tag = (uintptr_t)sess) */
  sem_t                          xfer_done_sem; /* SEM_PRIO_NONE; pinned via msess.lifecycle_ref */
  const os_typed_shared_bus_ops *bus_ops;
  os_result                      xfer_status;
  bool                           xfer_active;   /* true only during IRQ/DMA step */
  volatile bool                  poll_abort;    /* __atomic_store/load; const volatile bool* ABI */
} os_typed_shared_bus;

static inline const volatile bool *os_typed_shared_bus_poll_abort_ptr(
  const os_typed_shared_bus *bus)
{
  return bus != NULL ? &bus->poll_abort : NULL;
}

os_result os_typed_shared_bus_register_or_update(
  os_typed_msess_registry *reg,
  os_typed_shared_bus *bus,
  const os_typed_shared_bus_ops *bus_ops,
  uint32_t max_sessions,
  uint8_t domain,
  os_typed_msess_update_fn update_locked_fn,
  os_typed_msess_reg_ctx *ctx);

os_result os_typed_shared_bus_acquire_gate(os_typed_shared_bus *bus,
                                           os_typed_msess_node *sess,
                                           uint32_t start_abort_seq,
                                           os_deadline deadline,
                                           uint8_t domain);

void os_typed_shared_bus_release_gate(os_typed_shared_bus *bus);

os_result os_typed_shared_bus_begin_step(os_typed_shared_bus *bus,
                                         os_typed_msess_node *sess,
                                         uint32_t start_abort_seq);

void os_typed_shared_bus_cancel_step(os_typed_shared_bus *bus);

os_result os_typed_shared_bus_wait_step(os_typed_shared_bus *bus,
                                        os_typed_msess_node *sess,
                                        uint32_t start_abort_seq,
                                        os_deadline deadline);

os_result os_typed_shared_bus_begin_poll(os_typed_shared_bus *bus,
                                         os_typed_msess_node *sess,
                                         uint32_t start_abort_seq);

os_result os_typed_shared_bus_finish_poll(os_typed_shared_bus *bus,
                                          const os_typed_msess_node *sess,
                                          uint32_t start_abort_seq,
                                          os_result poll_res);

bool os_typed_shared_bus_is_aborted(os_typed_shared_bus *bus,
                                    const os_typed_msess_node *sess,
                                    uint32_t start_abort_seq);

void os_typed_shared_bus_xfer_done(os_typed_shared_bus *bus, os_result status);

#endif /* __DRIVERS_TYPED_CORE_SHARED_BUS_H */
