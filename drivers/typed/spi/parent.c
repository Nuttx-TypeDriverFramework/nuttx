#include "../core/internal.h"
#include "../core/publication_internal.h"

#include <nuttx/irq.h>
#include <nuttx/typed/backend/spi.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/platform.h>

#include <assert.h>
#include <stdint.h>
#include <string.h>

static os_result spi_parent_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_SPI, 0, 0};
  return result;
}

os_result os_spi_parent_open_for_child(
    os_descriptor_id child_descriptor, os_device_id expected_child_device,
    uint64_t expected_child_generation, os_device_id expected_spi_target,
    os_spi_session **out_spi, os_epoch *out_active_epoch)
{
  struct os_typed_startup_claim claim;
  const struct os_typed_backend *backend;
  const os_platform_snapshot *session_snapshot;
  struct os_session_core *session;
  os_device_open_options options;
  os_spi_session *opened = NULL;
  os_epoch session_epoch = 0;
  os_result result;
  os_result invariant;

  if (out_spi != NULL)
    {
      *out_spi = NULL;
    }

  if (out_active_epoch != NULL)
    {
      *out_active_epoch = 0;
    }

  if (child_descriptor == 0 || expected_child_device == 0 ||
      expected_child_generation == 0 || expected_spi_target == 0 ||
      out_spi == NULL || out_active_epoch == NULL)
    {
      return spi_parent_result(OS_INVALID_ARGUMENT);
    }

  if (up_interrupt_context() || os_typed_in_dispatcher() ||
      os_typed_in_engine())
    {
      return spi_parent_result(OS_INVALID_CONTEXT);
    }

  result = os_typed_registry_startup_claim_enter(child_descriptor,
      expected_child_device, expected_child_generation, OS_FAMILY_MTD, 0,
      expected_spi_target, &claim);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (claim.child->role != OS_DEVICE_ROLE_PRIMARY ||
      claim.parent->family_id != OS_FAMILY_SPI ||
      claim.parent->binding_id != OS_BINDING_SPI_TARGET ||
      claim.parent->role != OS_DEVICE_ROLE_PRIMARY ||
      claim.parent->interface_count == 0)
    {
      result = spi_parent_result(OS_TYPE_MISMATCH);
      goto release_claim;
    }

  result = os_typed_publication_backend(claim.frame,
      claim.parent->descriptor_id, OS_FAMILY_SPI, &backend);
  if (result.code != OS_OK || backend == NULL)
    {
      result = spi_parent_result(OS_UNAVAILABLE);
      goto release_claim;
    }

  memset(&options, 0, sizeof(options));
  options.abi.abi_size = sizeof(options);
  options.abi.abi_major = 1;
  options.flags = OS_OPEN_SHARED;
  options.deadline.monotonic_ns = UINT64_MAX;
  result = os_typed_parent_open(expected_spi_target,
      os_typed_publication_epoch(claim.frame), OS_FAMILY_SPI, &options,
      (void **)&opened);
  if (result.code != OS_OK)
    {
      goto release_claim;
    }

  /* Both blockers prevent related publications from advancing.  Unrelated
   * epochs may advance, so report the epoch of the delivered Session. */
  invariant = os_typed_registry_startup_claim_validate(&claim, NULL);
  if (invariant.code == OS_OK)
    {
      invariant = os_typed_view_session(opened, OS_FAMILY_SPI, &session);
    }

  if (invariant.code == OS_OK)
    {
      invariant = os_typed_session_snapshot(session, &session_snapshot,
                                             &session_epoch);
    }

  DEBUGASSERT(invariant.code == OS_OK && session_epoch != 0);
  if (invariant.code != OS_OK || session_epoch == 0)
    {
      /* A publisher bypassed Core's blocker invariant.  Halting retains
       * the Owned parent rather than dropping it after Close-Busy. */
      PANIC();
    }

  (void)session_snapshot;
  *out_spi = opened;
  *out_active_epoch = session_epoch;
  result = spi_parent_result(OS_OK);

release_claim:
  os_typed_registry_startup_claim_leave(&claim);
  return result;
}
