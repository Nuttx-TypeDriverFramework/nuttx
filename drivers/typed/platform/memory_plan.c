/* Desired placements claim real backing intervals before allocator mutation. */
#include "memory_plan.h"
#include "memory_plan_layout.h"
#include "memory_internal.h"
#include "../config/internal.h"

#include <generated/typed/product_profile.h>
#include <nuttx/mutex.h>
#include <nuttx/irq.h>
#include <assert.h>
#include <errno.h>
#include <string.h>

#define RESULT(c) ((os_result){(c), OS_DOMAIN_MEMORY, 0, 0})
#define NONZERO(n) ((n) == 0 ? 1 : (n))
#define CLAIM_ACTUAL 1u
#define CLAIM_STAGED 2u
#define CLAIM_COMMITTED 3u

/* platform01's closed desired-purpose encoding; actual OS_RES_* differs. */
#define PLACE_HEAP 1u
#define PLACE_DMA_POOL 2u
#define PLACE_FIRMWARE_RESERVED 3u
#define PLACE_EARLY_ARENA 4u
#define PLACE_SERVICE_BUFFER 5u

static mutex_t g_claim_lock = NXMUTEX_INITIALIZER;
static struct os_typed_memory_claim
  g_claims[NONZERO(OS_CFG_MEMORY_RESERVATIONS)];
static struct os_typed_memory_gap
  g_gaps[NONZERO(OS_CFG_MEMORY_RESERVATIONS)];
static os_device_id g_placement_owners[NONZERO(OS_CFG_MEMORY_RESERVATIONS)];
static os_memory_reservation
  g_merged_rows[NONZERO(OS_CFG_MEMORY_RESERVATIONS)];
static os_reservation_id g_plan_ids[NONZERO(OS_CFG_MEMORY_RESERVATIONS)];
static os_platform_report_view g_merged_view;
static struct os_typed_memory_plan g_plan;
static uint32_t g_claim_count;

static void claim_lock(void)
{
  int locked;
  do
    {
      locked = nxmutex_lock(&g_claim_lock);
    }
  while (locked == -EINTR);
  if (locked < 0)
    {
      PANIC();
    }
}

static const os_memory_region_desc *region_for(
    const os_platform_report_view *view, os_backing_id backing)
{
  uint32_t i;
  for (i = 0; i < view->region_count; i++)
    {
      if (view->regions[i].id == backing)
        {
          return &view->regions[i];
        }
    }

  return NULL;
}

static bool cpu_access(const os_platform_report_view *view,
                       os_master_id cpu, os_backing_id backing,
                       uint64_t first, uint64_t length)
{
  uint32_t i;
  uint32_t j;
  for (i = 0; i < view->view_count; i++)
    {
      const os_master_address_view *v = &view->views[i];
      if (v->master_id != cpu || v->backing_id != backing ||
          first < v->backing_offset ||
          first - v->backing_offset > v->length ||
          length > v->length - (first - v->backing_offset))
        {
          continue;
        }

      for (j = 0; j < view->edge_count; j++)
        {
          const os_master_region_edge *edge = &view->edges[j];
          if (edge->view_id == v->id && edge->master_id == cpu &&
              edge->known == 1 &&
              (edge->access & (OS_MEM_READ | OS_MEM_WRITE)) ==
                  (OS_MEM_READ | OS_MEM_WRITE))
            {
              return true;
            }
        }
    }

  return false;
}

static bool dma_access(const os_platform_report_view *view,
                       os_backing_id backing, uint64_t first,
                       uint64_t length)
{
  uint32_t i;
  uint32_t j;
  uint32_t k;
  for (i = 0; i < view->path_count; i++)
    {
      os_master_id master = view->paths[i].master_id;
      for (j = 0; j < view->view_count; j++)
        {
          const os_master_address_view *v = &view->views[j];
          if (v->master_id != master || v->backing_id != backing ||
              first < v->backing_offset ||
              first - v->backing_offset > v->length ||
              length > v->length - (first - v->backing_offset))
            {
              continue;
            }

          for (k = 0; k < view->edge_count; k++)
            {
              const os_master_region_edge *edge = &view->edges[k];
              if (edge->master_id == master && edge->view_id == v->id &&
                  edge->known == 1 &&
                  (edge->access & (OS_MEM_READ | OS_MEM_WRITE)) ==
                      (OS_MEM_READ | OS_MEM_WRITE))
                {
                  return true;
                }
            }
        }
    }

  return false;
}

static uint32_t actual_purpose(uint32_t desired)
{
  switch (desired)
    {
      case PLACE_HEAP:
        return OS_RES_HEAP;
      case PLACE_DMA_POOL:
        return OS_RES_DMA_POOL;
      case PLACE_EARLY_ARENA:
      case PLACE_SERVICE_BUFFER:
        return OS_RES_FIRMWARE;
      default:
        return 0;
    }
}

static bool purpose_matches(uint32_t desired, uint32_t actual)
{
  if (desired == PLACE_FIRMWARE_RESERVED)
    {
      return actual == OS_RES_CODE || actual == OS_RES_FIRMWARE;
    }

  return actual_purpose(desired) == actual;
}

static bool intervals_overlap(uint64_t a, uint64_t a_end,
                              uint64_t b, uint64_t b_end)
{
  return a < b_end && b < a_end;
}

static os_result subtract_claim(uint32_t *gap_count,
                                uint64_t claim_first,
                                uint64_t claim_end)
{
  uint32_t i = 0;
  while (i < *gap_count)
    {
      uint64_t first = g_gaps[i].first;
      uint64_t end = g_gaps[i].end;
      if (!intervals_overlap(first, end, claim_first, claim_end))
        {
          i++;
          continue;
        }

      if (claim_first <= first && claim_end >= end)
        {
          g_gaps[i] = g_gaps[--*gap_count];
          continue;
        }

      if (claim_first <= first)
        {
          g_gaps[i].first = claim_end;
        }
      else if (claim_end >= end)
        {
          g_gaps[i].end = claim_first;
        }
      else
        {
          if (*gap_count == OS_CFG_MEMORY_RESERVATIONS)
            {
              return RESULT(OS_NO_MEMORY);
            }

          g_gaps[*gap_count].first = claim_end;
          g_gaps[*gap_count].end = end;
          (*gap_count)++;
          g_gaps[i].end = claim_first;
        }

      i++;
    }

  return RESULT(OS_OK);
}

static void rollback_to(uint32_t count)
{
  while (g_claim_count > count)
    {
      g_claim_count--;
      memset(&g_claims[g_claim_count], 0,
             sizeof(g_claims[g_claim_count]));
    }
}

os_result os_typed_memory_plan_prepare(
    const os_platform_snapshot *snapshot,
    const os_platform_report_view *observed,
    struct os_typed_memory_plan **out)
{
  const os_platform_placement *placements;
  os_master_id cpu;
  os_result rc;
  uint32_t placement_count;
  uint32_t base;
  uint32_t i;
  uint32_t j;
  if (out == NULL || snapshot == NULL || observed == NULL ||
      observed->abi.abi_size < sizeof(*observed) ||
      observed->abi.abi_major != 1 ||
      observed->region_count == 0 ||
      observed->region_count > OS_CFG_MEMORY_REGIONS ||
      observed->reservation_count > OS_CFG_MEMORY_RESERVATIONS ||
      observed->view_count > OS_CFG_MEMORY_VIEWS ||
      observed->edge_count > OS_CFG_MEMORY_EDGES ||
      observed->path_count > OS_CFG_MEMORY_PATHS ||
      (observed->region_count != 0 && observed->regions == NULL) ||
      (observed->view_count != 0 && observed->views == NULL) ||
      (observed->edge_count != 0 && observed->edges == NULL) ||
      (observed->path_count != 0 && observed->paths == NULL) ||
      (observed->reservation_count != 0 &&
       observed->reservations == NULL))
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (up_interrupt_context())
    {
      return RESULT(OS_INVALID_CONTEXT);
    }

  rc = os_typed_config_snapshot_placements(snapshot, &placements,
                                            &placement_count);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  if (placement_count > OS_CFG_MEMORY_RESERVATIONS)
    {
      return RESULT(OS_NO_MEMORY);
    }

  rc = os_typed_current_cpu_master_id(&cpu);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  for (i = 0; i < placement_count; i++)
    {
      rc = os_typed_config_snapshot_build_owner_resolve(
          snapshot, placements[i].owner_id, &g_placement_owners[i]);
      if (rc.code != OS_OK)
        {
          return rc;
        }
    }

  claim_lock();
  if (g_plan.used)
    {
      nxmutex_unlock(&g_claim_lock);
      return RESULT(OS_BUSY);
    }

  base = g_claim_count;
  for (i = 0; i < observed->reservation_count; i++)
    {
      const os_memory_reservation *row = &observed->reservations[i];
      const os_memory_region_desc *region =
          region_for(observed, row->backing_id);
      bool exists = false;
      if (row->id == 0 || row->length == 0 ||
          row->purpose < OS_RES_CODE ||
          row->purpose > OS_RES_FIRMWARE || region == NULL ||
          row->offset > region->length ||
          row->length > region->length - row->offset)
        {
          rc = RESULT(OS_CONFIG_CONFLICT);
          goto failed;
        }

      for (j = 0; j < g_claim_count; j++)
        {
          const os_memory_reservation *old = &g_claims[j].reservation;
          if (old->id == row->id &&
              old->backing_id == row->backing_id &&
              old->offset == row->offset &&
              old->length == row->length &&
              old->purpose == row->purpose &&
              old->owner_id == row->owner_id)
            {
              exists = true;
              break;
            }

          if (old->id == row->id ||
              (old->backing_id == row->backing_id &&
               intervals_overlap(old->offset,
                   old->offset + old->length,
                   row->offset, row->offset + row->length)))
            {
              rc = RESULT(OS_CONFIG_CONFLICT);
              goto failed;
            }
        }

      if (!exists)
        {
          if (g_claim_count == OS_CFG_MEMORY_RESERVATIONS)
            {
              rc = RESULT(OS_NO_MEMORY);
              goto failed;
            }

          g_claims[g_claim_count].reservation = *row;
          g_claims[g_claim_count].state = CLAIM_ACTUAL;
          g_claim_count++;
        }
    }

  for (i = 0; i < placement_count; i++)
    {
      const os_platform_placement *desired = &placements[i];
      const os_memory_region_desc *region =
          region_for(observed, desired->region_id);
      uint32_t gaps = 1;
      uint32_t purpose = actual_purpose(desired->purpose);
      if (desired->length == 0 || desired->alignment == 0 ||
          (desired->alignment & (desired->alignment - 1)) != 0 ||
          desired->offset % desired->alignment != 0 ||
          region == NULL ||
          desired->offset > region->length ||
          desired->length > region->length - desired->offset ||
          region->readiness != OS_MEMORY_READY ||
          (desired->purpose != PLACE_FIRMWARE_RESERVED &&
           region->kind != OS_MEMORY_RAM))
        {
          rc = RESULT(OS_CONFIG_CONFLICT);
          goto failed;
        }

      g_gaps[0].first = desired->offset;
      g_gaps[0].end = desired->offset + desired->length;
      for (j = 0; j < g_claim_count; j++)
        {
          const os_memory_reservation *claim =
              &g_claims[j].reservation;
          uint64_t end;
          if (claim->backing_id != desired->region_id)
            {
              continue;
            }

          end = claim->offset + claim->length;
          if (!intervals_overlap(desired->offset,
                                 desired->offset + desired->length,
                                 claim->offset, end))
            {
              continue;
            }

          if (claim->owner_id != g_placement_owners[i] ||
              !purpose_matches(desired->purpose, claim->purpose))
            {
              rc = RESULT(OS_CONFIG_CONFLICT);
              goto failed;
            }

          rc = subtract_claim(&gaps, claim->offset, end);
          if (rc.code != OS_OK)
            {
              goto failed;
            }
        }

      if (gaps != 0 && purpose == 0)
        {
          rc = RESULT(OS_CONFIG_CONFLICT);
          goto failed;
        }

      for (j = 0; j < gaps; j++)
        {
          struct os_typed_memory_claim *claim;
          uint64_t length = g_gaps[j].end - g_gaps[j].first;
          if (g_claim_count == OS_CFG_MEMORY_RESERVATIONS ||
              !cpu_access(observed, cpu, desired->region_id,
                          g_gaps[j].first, length) ||
              (purpose == OS_RES_DMA_POOL &&
               !dma_access(observed, desired->region_id,
                           g_gaps[j].first, length)))
            {
              rc = RESULT(g_claim_count == OS_CFG_MEMORY_RESERVATIONS ?
                          OS_NO_MEMORY : OS_UNAVAILABLE);
              goto failed;
            }

          claim = &g_claims[g_claim_count++];
          memset(claim, 0, sizeof(*claim));
          claim->reservation.backing_id = desired->region_id;
          claim->reservation.offset = g_gaps[j].first;
          claim->reservation.length = length;
          claim->reservation.purpose = purpose;
          claim->reservation.owner_id = g_placement_owners[i];
          claim->state = CLAIM_STAGED;
        }
    }

  memset(&g_plan, 0, sizeof(g_plan));
  g_plan.snapshot = snapshot;
  g_plan.base_count = base;
  g_plan.claim_count = g_claim_count;
  g_plan.used = true;
  *out = &g_plan;
  nxmutex_unlock(&g_claim_lock);
  return RESULT(OS_OK);

failed:
  rollback_to(base);
  nxmutex_unlock(&g_claim_lock);
  return rc;
}

os_result os_typed_memory_plan_mark_irreversible(
    struct os_typed_memory_plan *plan)
{
  claim_lock();
  if (plan != &g_plan || !g_plan.used || g_plan.irreversible)
    {
      nxmutex_unlock(&g_claim_lock);
      return RESULT(OS_INVALID_CONTEXT);
    }

  g_plan.irreversible = true;
  nxmutex_unlock(&g_claim_lock);
  return RESULT(OS_OK);
}

os_result os_typed_memory_plan_preinstall_view(
    struct os_typed_memory_plan *plan,
    const os_platform_report_view *observed,
    const os_platform_report_view **controlled)
{
  uint32_t count;
  uint32_t i;
  if (plan != &g_plan || observed == NULL || controlled == NULL ||
      observed->reservation_count > OS_CFG_MEMORY_RESERVATIONS ||
      (observed->reservation_count != 0 &&
       observed->reservations == NULL))
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  *controlled = NULL;
  claim_lock();
  if (!g_plan.used || g_plan.irreversible)
    {
      nxmutex_unlock(&g_claim_lock);
      return RESULT(OS_INVALID_CONTEXT);
    }

  count = observed->reservation_count;
  if (count != 0)
    {
      memcpy(g_merged_rows, observed->reservations,
             count * sizeof(*g_merged_rows));
    }

  for (i = 0; i < g_claim_count; i++)
    {
      if (g_claims[i].state != CLAIM_STAGED)
        {
          continue;
        }

      if (count == OS_CFG_MEMORY_RESERVATIONS)
        {
          nxmutex_unlock(&g_claim_lock);
          return RESULT(OS_NO_MEMORY);
        }

      g_merged_rows[count++] = g_claims[i].reservation;
    }

  g_merged_view = *observed;
  g_merged_view.reservations = count == 0 ? NULL : g_merged_rows;
  g_merged_view.reservation_count = count;
  *controlled = &g_merged_view;
  nxmutex_unlock(&g_claim_lock);
  return RESULT(OS_OK);
}

os_result os_typed_memory_plan_heap_extent(
    struct os_typed_memory_plan *plan,
    const os_platform_report_view *observed, uint32_t index,
    os_backing_id *backing, uintptr_t *cpu_base, size_t *length)
{
  os_master_id cpu;
  os_result rc;
  uint32_t i;
  uint32_t j;
  uint32_t ordinal = 0;
  if (plan != &g_plan || observed == NULL || backing == NULL ||
      cpu_base == NULL || length == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  rc = os_typed_current_cpu_master_id(&cpu);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  claim_lock();
  if (!g_plan.used || g_plan.irreversible)
    {
      nxmutex_unlock(&g_claim_lock);
      return RESULT(OS_INVALID_CONTEXT);
    }

  for (i = 0; i < g_claim_count; i++)
    {
      const os_memory_reservation *claim = &g_claims[i].reservation;
      if (g_claims[i].state != CLAIM_STAGED ||
          claim->purpose != OS_RES_HEAP)
        {
          continue;
        }

      if (ordinal++ != index)
        {
          continue;
        }

      for (j = 0; j < observed->view_count; j++)
        {
          const os_master_address_view *view = &observed->views[j];
          uint64_t relative;
          uint64_t address;
          if (view->master_id != cpu ||
              view->backing_id != claim->backing_id ||
              claim->offset < view->backing_offset)
            {
              continue;
            }

          relative = claim->offset - view->backing_offset;
          if (relative > view->length ||
              claim->length > view->length - relative ||
              view->address_base > UINT64_MAX - relative ||
              claim->length > SIZE_MAX)
            {
              continue;
            }

          address = view->address_base + relative;
          if (address > UINTPTR_MAX ||
              claim->length > UINTPTR_MAX - address)
            {
              continue;
            }

          *backing = claim->backing_id;
          *cpu_base = (uintptr_t)address;
          *length = (size_t)claim->length;
          nxmutex_unlock(&g_claim_lock);
          return RESULT(OS_OK);
        }

      nxmutex_unlock(&g_claim_lock);
      return RESULT(OS_UNAVAILABLE);
    }

  nxmutex_unlock(&g_claim_lock);
  return RESULT(OS_NOT_FOUND);
}

os_result os_typed_memory_plan_merge_final(
    struct os_typed_memory_plan *plan,
    const os_platform_report_view *observed,
    const os_platform_report_view **merged)
{
  uint32_t out_count;
  uint32_t next_id = 0;
  uint32_t i;
  uint32_t j;
  if (plan != &g_plan || merged == NULL || observed == NULL ||
      observed->abi.abi_size < sizeof(*observed) ||
      observed->abi.abi_major != 1 ||
      observed->reservation_count > OS_CFG_MEMORY_RESERVATIONS ||
      (observed->reservation_count != 0 &&
       observed->reservations == NULL) ||
      observed->region_count > OS_CFG_MEMORY_REGIONS ||
      (observed->region_count != 0 && observed->regions == NULL))
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  *merged = NULL;
  claim_lock();
  if (!g_plan.used || !g_plan.irreversible || g_plan.verified)
    {
      nxmutex_unlock(&g_claim_lock);
      return RESULT(OS_INVALID_CONTEXT);
    }

  out_count = observed->reservation_count;
  memset(g_plan_ids, 0, sizeof(g_plan_ids));
  for (i = 0; i < out_count; i++)
    {
      const os_memory_reservation *row = &observed->reservations[i];
      if (row->id == 0 || row->id == UINT32_MAX)
        {
          nxmutex_unlock(&g_claim_lock);
          return RESULT(OS_CONFIG_CONFLICT);
        }

      g_merged_rows[i] = *row;
      if (row->id > next_id)
        {
          next_id = row->id;
        }
    }

  for (i = 0; i < g_claim_count; i++)
    {
      const os_memory_reservation *claim = &g_claims[i].reservation;
      const os_memory_region_desc *region;
      if (g_claims[i].state == CLAIM_COMMITTED &&
          claim->id > next_id)
        {
          next_id = claim->id;
        }

      if (g_claims[i].state != CLAIM_STAGED)
        {
          continue;
        }

      region = region_for(observed, claim->backing_id);
      if (region == NULL || region->kind != OS_MEMORY_RAM ||
          region->readiness != OS_MEMORY_READY ||
          (claim->purpose == OS_RES_HEAP &&
           region->allocator_eligible != 1))
        {
          nxmutex_unlock(&g_claim_lock);
          return RESULT(OS_UNAVAILABLE);
        }

      if (claim->purpose != OS_RES_HEAP)
        {
          continue;
        }

      for (j = 0; j < observed->reservation_count; j++)
        {
          const os_memory_reservation *actual =
              &observed->reservations[j];
          if (actual->backing_id == claim->backing_id &&
              actual->owner_id == claim->owner_id &&
              actual->purpose == OS_RES_HEAP &&
              actual->offset <= claim->offset &&
              claim->offset - actual->offset <= actual->length &&
              claim->length <= actual->length -
                  (claim->offset - actual->offset))
            {
              g_plan_ids[i] = actual->id;
              break;
            }
        }

      if (j == observed->reservation_count)
        {
          nxmutex_unlock(&g_claim_lock);
          return RESULT(OS_UNAVAILABLE);
        }
    }

  for (i = 0; i < g_claim_count; i++)
    {
      os_memory_reservation *claim = &g_claims[i].reservation;
      bool present = false;
      if (claim->purpose != OS_RES_DMA_POOL ||
          (g_claims[i].state != CLAIM_STAGED &&
           g_claims[i].state != CLAIM_COMMITTED))
        {
          continue;
        }

      for (j = 0; j < out_count; j++)
        {
          const os_memory_reservation *actual = &g_merged_rows[j];
          if (actual->id == claim->id && claim->id != 0 &&
              actual->backing_id == claim->backing_id &&
              actual->offset == claim->offset &&
              actual->length == claim->length &&
              actual->purpose == claim->purpose &&
              actual->owner_id == claim->owner_id)
            {
              present = true;
              break;
            }

          if (actual->backing_id == claim->backing_id &&
              intervals_overlap(actual->offset,
                  actual->offset + actual->length,
                  claim->offset, claim->offset + claim->length))
            {
              nxmutex_unlock(&g_claim_lock);
              return RESULT(OS_CONFIG_CONFLICT);
            }
        }

      if (present)
        {
          continue;
        }

      if (out_count == OS_CFG_MEMORY_RESERVATIONS)
        {
          nxmutex_unlock(&g_claim_lock);
          return RESULT(OS_NO_MEMORY);
        }

      if (claim->id == 0)
        {
          if (next_id == UINT32_MAX - 1)
            {
              nxmutex_unlock(&g_claim_lock);
              return RESULT(OS_NO_MEMORY);
            }

          g_plan_ids[i] = ++next_id;
        }

      g_merged_rows[out_count] = *claim;
      if (g_plan_ids[i] != 0)
        {
          g_merged_rows[out_count].id = g_plan_ids[i];
        }

      out_count++;
    }

  for (i = 0; i < g_claim_count; i++)
    {
      if (g_claims[i].state == CLAIM_STAGED && g_plan_ids[i] != 0)
        {
          g_claims[i].reservation.id = g_plan_ids[i];
        }
    }

  g_merged_view = *observed;
  g_merged_view.reservations = out_count == 0 ? NULL : g_merged_rows;
  g_merged_view.reservation_count = out_count;
  g_plan.verified = true;
  *merged = &g_merged_view;
  nxmutex_unlock(&g_claim_lock);
  return RESULT(OS_OK);
}

os_result os_typed_memory_plan_commit(struct os_typed_memory_plan *plan)
{
  uint32_t i;
  claim_lock();
  if (plan != &g_plan || !g_plan.used || !g_plan.verified)
    {
      nxmutex_unlock(&g_claim_lock);
      return RESULT(OS_INVALID_CONTEXT);
    }

  for (i = g_plan.base_count; i < g_claim_count; i++)
    {
      if (g_claims[i].state == CLAIM_STAGED)
        {
          g_claims[i].state = CLAIM_COMMITTED;
        }
    }

  memset(&g_plan, 0, sizeof(g_plan));
  nxmutex_unlock(&g_claim_lock);
  return RESULT(OS_OK);
}

os_result os_typed_memory_plan_discard(struct os_typed_memory_plan *plan,
                                       bool hardware_unchanged)
{
  claim_lock();
  if (plan != &g_plan || !g_plan.used)
    {
      nxmutex_unlock(&g_claim_lock);
      return RESULT(OS_INVALID_CONTEXT);
    }

  if (g_plan.irreversible && !hardware_unchanged)
    {
      nxmutex_unlock(&g_claim_lock);
      return (os_result){OS_PARTIAL_FAILURE, OS_DOMAIN_MEMORY,
                         OS_RESULT_CONTEXT_RETAINED, 0};
    }

  rollback_to(g_plan.base_count);
  memset(&g_plan, 0, sizeof(g_plan));
  nxmutex_unlock(&g_claim_lock);
  return RESULT(OS_OK);
}
