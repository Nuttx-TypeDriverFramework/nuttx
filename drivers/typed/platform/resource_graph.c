#include <nuttx/config.h>
#include <nuttx/irq.h>
#include <nuttx/mutex.h>
#include <nuttx/typed/resource.h>
#include <string.h>
#include <assert.h>
#include <errno.h>

#include "resource_internal.h"
#include "resource_layout.h"
#include "../core/internal.h"
#include "../core/publication_internal.h"
#include "../core/registry_epoch.h"
#include "../config/internal.h"
#include "../providers/provider_internal.h"
#include "arch_critical_internal.h"
#include <generated/typed/product_profile.h>

#define NONZERO(n) ((n) == 0 ? 1 : (n))

/* These arrays live in internal RAM; none of the graph or undo ledger is
 * materialized on the small boot or resource-worker stack. */
static mutex_t g_lock = NXMUTEX_INITIALIZER;
static void resource_lock_nofail(void);
/* Bounded work rows are rebuilt from the pinned frame for one serialized
 * resource operation.  They are never a published or retained graph. */
static struct graph_node g_nodes[NONZERO(OS_CFG_RESOURCES_NODES)];
static struct stable_resource_entity
  g_entities[NONZERO(OS_CFG_RESOURCES_NODES)];
static struct graph_edge g_edges[NONZERO(OS_CFG_RESOURCES_EDGES)];
static struct os_resource_group g_groups[NONZERO(OS_CFG_RESOURCES_GROUPS)];
static struct os_resource_lease g_leases[NONZERO(OS_CFG_RESOURCES_LEASES)];
static struct fault_record g_faults[NONZERO(OS_CFG_RESOURCES_FAULT_RECORDS)];
static struct ledger_entry
  g_group_entries[NONZERO(OS_CFG_RESOURCES_GROUPS)]
                 [NONZERO(OS_CFG_RESOURCES_CLAIMS_PER_GROUP)];
static struct ledger_entry
  g_fault_entries[NONZERO(OS_CFG_RESOURCES_FAULT_RECORDS)]
                 [NONZERO(OS_CFG_RESOURCES_CLAIMS_PER_GROUP)];
static uint32_t g_node_count;
static uint32_t g_edge_count;
static os_epoch g_work_epoch;
static bool g_boot_active;
static bool g_boot_clock_scope;
/* Borrowed only while the sole BootReady coordinator invokes the BSP FMC
 * callback.  The held source frame prevents publication retirement. */
static os_typed_publication_stage *g_boot_fmc_stage;
static os_typed_publication_frame *g_boot_fmc_source;
static const struct os_resource_graph_view *g_boot_fmc_graph;
static os_epoch g_boot_fmc_epoch;
static bool g_busy;
static bool g_stage_busy;
static struct os_provider_transaction g_transaction;
static os_result result(uint32_t code);

static os_result dma_group_channel_locked(os_resource_group *group,
    os_resource_id channel_group, os_dma_channel_info *out)
{
  const struct os_resource_graph_view *graph;
  uint32_t i;
  if (group == NULL || !group->used || group->releasing ||
      group->frame == NULL || group->epoch == 0)
    {
      return result(OS_INVALID_CONTEXT);
    }
  graph = os_typed_publication_graph(group->frame);
  if (graph == NULL || graph->epoch != group->epoch)
    {
      return result(OS_CONFIG_CONFLICT);
    }
  for (i = 0; i < group->entry_count; i++)
    {
      const struct ledger_entry *entry = &group->entries[i];
      if (entry->node_index >= graph->node_count ||
          graph->nodes[entry->node_index].key.kind != OS_RESOURCE_DMA_ROUTE ||
          graph->nodes[entry->node_index].key.id != channel_group)
        {
          continue;
        }
      if (entry->state != LEDGER_ACQUIRED || entry->dma_token == NULL ||
          entry->dma_info.epoch != group->epoch ||
          entry->dma_info.channel_group != channel_group)
        {
          return result(OS_INVALID_CONTEXT);
        }
      *out = entry->dma_info;
      return result(OS_OK);
    }
  return result(OS_NOT_FOUND);
}

os_result os_dma_resource_group_get_channel(os_resource_group *group,
    os_resource_id channel_group, os_dma_channel_info *out)
{
  os_result rc;
  uint32_t i;
  if (group == NULL || channel_group == 0 || out == NULL ||
      out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1u)
    {
      return result(OS_INVALID_ARGUMENT);
    }
  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return result(OS_INVALID_CONTEXT);
    }
  resource_lock_nofail();
  for (i = 0; i < OS_CFG_RESOURCES_GROUPS; i++)
    {
      if (&g_groups[i] == group)
        {
          break;
        }
    }
  rc = i == OS_CFG_RESOURCES_GROUPS ? result(OS_INVALID_ARGUMENT) :
       dma_group_channel_locked(group, channel_group, out);
  nxmutex_unlock(&g_lock);
  return rc;
}

os_result os_dma_resource_lease_get_channel(os_resource_lease *lease,
    os_dma_channel_info *out)
{
  os_result rc;
  uint32_t i;
  if (lease == NULL || out == NULL ||
      out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1u)
    {
      return result(OS_INVALID_ARGUMENT);
    }
  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      return result(OS_INVALID_CONTEXT);
    }
  resource_lock_nofail();
  for (i = 0; i < OS_CFG_RESOURCES_LEASES; i++)
    {
      if (&g_leases[i] == lease)
        {
          break;
        }
    }
  if (i == OS_CFG_RESOURCES_LEASES || !lease->used ||
      lease->group == NULL)
    {
      rc = result(OS_INVALID_CONTEXT);
    }
  else
    {
      os_resource_id channel_group = 0;
      uint32_t j;
      for (j = 0; j < lease->group->entry_count; j++)
        {
          os_resource_id found =
              lease->group->entries[j].dma_info.channel_group;
          if (found != 0)
            {
              if (channel_group != 0)
                {
                  nxmutex_unlock(&g_lock);
                  return result(OS_CONFIG_CONFLICT);
                }
              channel_group = found;
            }
        }
      rc = channel_group == 0 ? result(OS_NOT_FOUND) :
           dma_group_channel_locked(lease->group, channel_group, out);
    }
  nxmutex_unlock(&g_lock);
  return rc;
}

static void resource_frame_release_nofail(os_typed_publication_frame *frame)
{
  if (os_typed_publication_release(frame).code != OS_OK)
    {
      PANIC();
    }
}

static bool invalid_context(void)
{
  return up_interrupt_context() || os_typed_in_dispatcher();
}

static void transaction_begin(uint32_t index, uint32_t stage)
{
  g_transaction.key = g_nodes[index].spec.key;
  g_transaction.epoch = g_work_epoch;
  g_transaction.provider = g_nodes[index].provider;
  g_transaction.stage = stage;
  g_transaction.active = true;
}

static void transaction_end(void)
{
  g_transaction.active = false;
}

static uint32_t total_refs(uint32_t index)
{
  uint64_t refs;
  resource_lock_nofail();
  refs = (uint64_t)g_nodes[index].entity->run_refs +
         g_nodes[index].entity->retention_refs;
  nxmutex_unlock(&g_lock);
  return refs > UINT32_MAX ? UINT32_MAX : (uint32_t)refs;
}

static struct ledger_entry *ledger_find(struct os_resource_group *group,
                                        uint32_t node_index)
{
  uint32_t i;
  for (i = 0; i < group->entry_count; i++)
    {
      if (group->entries[i].node_index == node_index)
        {
          return &group->entries[i];
        }
    }

  return NULL;
}

static struct ledger_entry *ledger_ensure(struct os_resource_group *group,
                                          uint32_t node_index)
{
  struct ledger_entry *entry = ledger_find(group, node_index);
  if (entry != NULL)
    {
      return entry;
    }

  if (group->entry_count == OS_CFG_RESOURCES_CLAIMS_PER_GROUP ||
      node_index > UINT16_MAX)
    {
      return NULL;
    }

  entry = &group->entries[group->entry_count++];
  memset(entry, 0, sizeof(*entry));
  entry->node_index = (uint16_t)node_index;
  return entry;
}

static void increment_ref(uint32_t index, uint32_t use)
{
  resource_lock_nofail();
  if (use == OS_RESOURCE_USE_RETENTION)
    {
      g_nodes[index].entity->retention_refs++;
    }
  else
    {
      g_nodes[index].entity->run_refs++;
    }

  nxmutex_unlock(&g_lock);
}

static void decrement_ref(uint32_t index, uint32_t use)
{
  resource_lock_nofail();
  if (use == OS_RESOURCE_USE_RETENTION)
    {
      g_nodes[index].entity->retention_refs--;
    }
  else
    {
      g_nodes[index].entity->run_refs--;
    }

  nxmutex_unlock(&g_lock);
}

static int node_at_order(uint32_t order)
{
  uint32_t i;
  for (i = 0; i < g_node_count; i++)
    {
      if (g_nodes[i].order == order)
        {
          return (int)i;
        }
    }

  return -1;
}

static void retain_ancestors(struct os_resource_group *group, uint32_t index)
{
  uint32_t i;
  bool changed;
  struct ledger_entry *root = ledger_find(group, index);
  if (root == NULL)
    {
      return;
    }

  root->retained = true;
  do
    {
      changed = false;
      for (i = 0; i < g_edge_count; i++)
        {
          struct ledger_entry *child =
              ledger_find(group, g_edges[i].child);
          struct ledger_entry *parent =
              ledger_find(group, g_edges[i].parent);
          if (child != NULL && parent != NULL && child->retained &&
              parent->state != LEDGER_EMPTY && !parent->retained)
            {
              parent->retained = true;
              changed = true;
            }
        }
    }
  while (changed);
}

static bool group_has_remainder(const struct os_resource_group *group)
{
  uint32_t i;
  for (i = 0; i < group->entry_count; i++)
    {
      if (group->entries[i].state == LEDGER_ACQUIRED ||
          group->entries[i].state == LEDGER_PENDING)
        {
          return true;
        }
    }

  return false;
}

static os_result observe_ready(uint32_t index)
{
  bool ready = false;
  os_result rc;
  if (g_nodes[index].spec.key.kind == OS_RESOURCE_DMA_ROUTE)
    {
      return result(total_refs(index) != 0 ? OS_OK : OS_UNAVAILABLE);
    }
  rc = g_nodes[index].ops->observe_ready(
      g_nodes[index].provider, g_nodes[index].spec.snapshot,
      g_nodes[index].spec.key, &ready);
  return rc.code == OS_OK && ready ? result(OS_OK) :
         rc.code == OS_OK ? result(OS_UNAVAILABLE) : rc;
}

static os_result observe_idle(uint32_t index)
{
  bool idle = false;
  os_result rc;
  if (g_nodes[index].spec.key.kind == OS_RESOURCE_DMA_ROUTE)
    {
      return result(total_refs(index) == 0 ? OS_OK : OS_BUSY);
    }
  if (g_nodes[index].spec.logical_always_on)
    {
      return result(OS_OK);
    }

  if (!g_nodes[index].ops->observe_idle)
    {
      return result(OS_UNSUPPORTED);
    }

  rc = g_nodes[index].ops->observe_idle(
      g_nodes[index].provider, g_nodes[index].spec.snapshot,
      g_nodes[index].spec.key, &idle);
  return rc.code == OS_OK && idle ? result(OS_OK) :
         rc.code == OS_OK ? result(OS_BUSY) : rc;
}

static os_result bring_up(uint32_t index, struct ledger_entry *entry,
                          struct os_resource_group *group)
{
  const struct os_resource_node_ops *ops = g_nodes[index].ops;
  struct os_provider *provider = g_nodes[index].provider;
  os_result rc;
  if (g_nodes[index].spec.key.kind == OS_RESOURCE_DMA_ROUTE)
    {
      if (total_refs(index) != 0)
        {
          return result(OS_BUSY);
        }
      entry->attempted |= 1u;
      return os_typed_dma_route_reserve(provider,
          g_nodes[index].spec.snapshot, g_nodes[index].spec.key,
          group->consumer, entry->constraint_index, g_work_epoch,
          &entry->dma_info, &entry->dma_token);
    }
  if (ops->preflight)
    {
      rc = ops->preflight(provider, g_nodes[index].spec.snapshot,
                          g_nodes[index].spec.key,
                          entry->constraint_index, entry->use);
      if (rc.code != OS_OK)
        {
          return rc;
        }
    }

  if (total_refs(index) != 0)
    {
      return observe_ready(index);
    }

  if (ops->initialize)
    {
      entry->attempted |= 1;
      transaction_begin(index, OS_RESOURCE_TX_INITIALIZE);
      rc = ops->initialize(provider, g_nodes[index].spec.snapshot,
                            g_nodes[index].spec.key, &g_transaction);
      transaction_end();
      if (rc.code != OS_OK)
        {
          return rc;
        }
    }

  if (ops->enable)
    {
      entry->attempted |= 2;
      transaction_begin(index, OS_RESOURCE_TX_ENABLE);
      rc = ops->enable(provider, g_nodes[index].spec.snapshot,
                       g_nodes[index].spec.key, &g_transaction);
      transaction_end();
      if (rc.code != OS_OK)
        {
          return rc;
        }
    }

  return observe_ready(index);
}

static os_result bring_down(uint32_t index, struct ledger_entry *entry)
{
  const struct os_resource_node_ops *ops = g_nodes[index].ops;
  struct os_provider *provider = g_nodes[index].provider;
  os_result rc;
  if (g_nodes[index].spec.key.kind == OS_RESOURCE_DMA_ROUTE)
    {
      bool idle;
      if (entry->dma_token == NULL)
        {
          return entry->state == LEDGER_ACQUIRED ?
                 result(OS_CONFIG_CONFLICT) : result(OS_OK);
        }
      rc = os_typed_dma_route_observe_idle(provider, entry->dma_token,
                                            &idle);
      if (rc.code != OS_OK || !idle)
        {
          return rc.code == OS_OK ? result(OS_BUSY) : rc;
        }
      rc = os_typed_dma_route_release(provider, entry->dma_token);
      if (rc.code == OS_OK)
        {
          entry->dma_token = NULL;
          memset(&entry->dma_info, 0, sizeof(entry->dma_info));
        }
      return rc;
    }
  if (g_nodes[index].spec.logical_always_on)
    {
      return result(OS_OK);
    }

  if (ops->disable && (entry->state == LEDGER_ACQUIRED ||
                       (entry->attempted & 2)))
    {
      transaction_begin(index, OS_RESOURCE_TX_DISABLE);
      rc = ops->disable(provider, g_nodes[index].spec.snapshot,
                        g_nodes[index].spec.key, &g_transaction);
      transaction_end();
      if (rc.code != OS_OK)
        {
          return rc;
        }
    }

  rc = observe_idle(index);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  if (ops->shutdown && (entry->state == LEDGER_ACQUIRED ||
                        (entry->attempted & 1)))
    {
      transaction_begin(index, OS_RESOURCE_TX_SHUTDOWN);
      rc = ops->shutdown(provider, g_nodes[index].spec.snapshot,
                         g_nodes[index].spec.key, &g_transaction);
      transaction_end();
      if (rc.code != OS_OK)
        {
          return rc;
        }

      return observe_idle(index);
    }

  return result(OS_OK);
}

static os_result result(uint32_t code)
{
  os_result r = {code, OS_DOMAIN_PLATFORM, 0, 0};
  return r;
}

static bool same_key(os_resource_key a, os_resource_key b)
{
  return a.kind == b.kind && a.id == b.id;
}

static bool key_before(os_resource_key a, os_resource_key b)
{
  return a.kind < b.kind || (a.kind == b.kind && a.id < b.id);
}

static int find_node(os_resource_key key)
{
  uint32_t i;
  for (i = 0; i < g_node_count; i++)
    {
      if (same_key(g_nodes[i].spec.key, key))
        {
          return (int)i;
        }
    }

  return -1;
}

/* g_nodes/g_edges are a one-operation projection of the pinned frame, never
 * an independently published topology or epoch authority. */
static os_result load_work_graph_view(
    const struct os_resource_graph_view *graph,
    os_typed_publication_frame *frame, bool boot_stage)
{
  uint32_t i;
  if (graph == NULL ||
      (boot_stage && (graph->lifecycle != OS_RESOURCE_GRAPH_STAGED ||
                      graph->epoch != 0)) ||
      (!boot_stage &&
       (frame == NULL ||
        graph->lifecycle != OS_RESOURCE_GRAPH_PUBLISHED ||
        graph->epoch == 0 ||
        graph->epoch != os_typed_publication_epoch(frame))) ||
      graph->node_count > OS_CFG_RESOURCES_NODES ||
      graph->edge_count > OS_CFG_RESOURCES_EDGES)
    {
      return result(OS_CONFIG_CONFLICT);
    }

  g_node_count = graph->node_count;
  g_edge_count = graph->edge_count;
  g_work_epoch = graph->epoch;
  g_boot_active = boot_stage;
  for (i = 0; i < g_node_count; i++)
    {
      const struct os_resource_graph_node_view *row = &graph->nodes[i];
      struct graph_node *work = &g_nodes[i];
      struct stable_resource_entity *entity = NULL;
      memset(work, 0, sizeof(*work));
      work->spec.key = row->key;
      work->spec.snapshot = graph->snapshot;
      work->spec.enabled = (row->flags & 1) != 0;
      work->order = row->topo_order;
      if (work->spec.enabled)
        {
          if (row->entity_index >= OS_CFG_RESOURCES_NODES)
            {
              return result(OS_CONFIG_CONFLICT);
            }

          entity = &g_entities[row->entity_index];
          if (!entity->used || !same_key(entity->key, row->key) ||
              entity->frame_refs == 0 || entity->provider == NULL ||
              entity->ops == NULL)
            {
              return result(OS_CONFIG_CONFLICT);
            }

          work->entity = entity;
          work->provider = entity->provider;
          work->ops = entity->ops;
          work->spec.logical_always_on =
              (row->key.kind == OS_RESOURCE_CLOCK ||
               row->key.kind == OS_RESOURCE_POWER) &&
              !entity->ops->disable && !entity->ops->shutdown;
        }
    }

  for (i = 0; i < g_edge_count; i++)
    {
      if (graph->edges[i].child >= g_node_count ||
          graph->edges[i].parent >= g_node_count)
        {
          return result(OS_CONFIG_CONFLICT);
        }

      g_edges[i].child = graph->edges[i].child;
      g_edges[i].parent = graph->edges[i].parent;
      g_edges[i].constraint_index = graph->edges[i].constraint_index;
    }

  return result(OS_OK);
}

static os_result load_work_graph(os_typed_publication_frame *frame)
{
  return load_work_graph_view(os_typed_publication_graph(frame), frame,
                               false);
}

static void clear_work_graph(void)
{
  g_node_count = 0;
  g_edge_count = 0;
  g_work_epoch = 0;
  g_boot_active = false;
}

os_result os_resource_transaction_validate(
    const struct os_provider_transaction *transaction, os_resource_key key,
    os_epoch epoch, enum os_resource_transaction_stage stage)
{
  if (transaction != &g_transaction || !transaction->active ||
      !same_key(transaction->key, key) || transaction->epoch != epoch ||
      transaction->stage != stage)
    {
      return result(OS_PERMISSION_DENIED);
    }

  return result(OS_OK);
}

os_result os_resource_transaction_validate_provider(
    const struct os_provider_transaction *transaction,
    const struct os_provider *provider,
    enum os_resource_transaction_stage stage)
{
  if (transaction != &g_transaction || !transaction->active ||
      transaction->provider != provider || transaction->stage != stage ||
      (transaction->epoch == 0 &&
       !g_boot_active && !g_boot_clock_scope))
    {
      return result(OS_PERMISSION_DENIED);
    }

  return result(OS_OK);
}

os_result os_typed_resource_boot_clock_scope_begin(
    const os_registry_epoch_transition *transition,
    const os_platform_snapshot *snapshot)
{
  os_result rc = os_typed_registry_boot_token_validate(transition,
                                                        snapshot);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  resource_lock_nofail();
  if (g_busy || g_stage_busy || g_boot_clock_scope || g_transaction.active)
    {
      nxmutex_unlock(&g_lock);
      return result(OS_BUSY);
    }

  g_busy = true;
  g_boot_clock_scope = true;
  nxmutex_unlock(&g_lock);
  return result(OS_OK);
}

os_result os_typed_resource_boot_clock_scope_end(void)
{
  if (os_typed_arch_critical_retained())
    {
      return (os_result){OS_PARTIAL_FAILURE, OS_DOMAIN_PLATFORM,
                         OS_RESULT_CONTEXT_RETAINED, 0};
    }

  resource_lock_nofail();
  if (!g_boot_clock_scope || !g_busy || g_transaction.active)
    {
      nxmutex_unlock(&g_lock);
      PANIC();
    }

  g_boot_clock_scope = false;
  g_busy = false;
  nxmutex_unlock(&g_lock);
  return result(OS_OK);
}

bool os_typed_resource_boot_clock_scope_active(void)
{
  return g_boot_clock_scope && g_busy;
}

os_result os_typed_resource_boot_clock_apply(
    os_provider *provider, os_resource_key key,
    const os_clock_provider_ops *ops, os_clock_prepared_plan *plan)
{
  os_result rc;
  if (provider == NULL || ops == NULL || ops->apply == NULL ||
      plan == NULL || key.kind != OS_RESOURCE_CLOCK || key.id == 0 ||
      !os_typed_arch_critical_in_callback() ||
      !g_boot_clock_scope || !g_busy || g_transaction.active)
    {
      return result(OS_INVALID_CONTEXT);
    }

  g_transaction.key = key;
  g_transaction.epoch = 0;
  g_transaction.provider = provider;
  g_transaction.stage = OS_RESOURCE_TX_BOOT_CLOCK_APPLY;
  g_transaction.active = true;
  rc = ops->apply(provider, &g_transaction, plan);
  g_transaction.active = false;
  return rc;
}

static os_result graph_has_active_in_frame(os_typed_publication_frame *frame,
                                           os_resource_key key, bool *active)
{
  const struct os_resource_graph_view *graph =
      os_typed_publication_graph(frame);
  uint32_t i;
  if (graph == NULL || graph->lifecycle != OS_RESOURCE_GRAPH_PUBLISHED)
    {
      return result(OS_UNAVAILABLE);
    }

  for (i = 0; i < graph->node_count; i++)
    {
      uint16_t index;
      if (!same_key(graph->nodes[i].key, key))
        {
          continue;
        }

      if ((graph->nodes[i].flags & 1) == 0)
        {
          *active = false;
          return result(OS_OK);
        }

      index = graph->nodes[i].entity_index;
      if (index == UINT16_MAX)
        {
          *active = false;
          return result(OS_OK);
        }

      if (index >= OS_CFG_RESOURCES_NODES)
        {
          return result(OS_CONFIG_CONFLICT);
        }

      resource_lock_nofail();
      *active = g_entities[index].run_refs != 0 ||
                g_entities[index].retention_refs != 0;
      nxmutex_unlock(&g_lock);
      return result(OS_OK);
    }

  return result(OS_NOT_FOUND);
}

os_result os_resource_graph_has_active(os_resource_key key, bool *active)
{
  os_typed_publication_frame *frame;
  os_result rc;
  if (active == NULL)
    {
      return result(OS_INVALID_ARGUMENT);
    }

  rc = os_typed_publication_acquire(&frame);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  rc = graph_has_active_in_frame(frame, key, active);
  resource_frame_release_nofail(frame);
  return rc;
}

os_result os_resource_graph_has_active_epoch(os_resource_key key,
                                             os_epoch epoch, bool *active)
{
  os_typed_publication_frame *frame;
  os_result rc;
  if (active == NULL || epoch == 0)
    {
      return result(OS_INVALID_ARGUMENT);
    }

  rc = os_typed_publication_acquire_epoch(epoch, &frame);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  rc = graph_has_active_in_frame(frame, key, active);
  resource_frame_release_nofail(frame);
  return rc;
}
static os_result reverse_release(struct os_resource_group *group,
                                 bool precheck)
{
  uint32_t order;
  uint32_t i;
  int index;
  struct ledger_entry *entry;
  os_result rc;
  bool failure = false;
  bool retryable_dma_busy = false;

  if (precheck)
    {
      for (i = 0; i < g_node_count; i++)
        {
          entry = ledger_find(group, i);
          if (entry != NULL && entry->state == LEDGER_ACQUIRED &&
              !entry->retained &&
              g_nodes[i].ops->can_release)
            {
              rc = g_nodes[i].ops->can_release(
                  g_nodes[i].provider, g_nodes[i].spec.snapshot,
                  g_nodes[i].spec.key);
              if (rc.code != OS_OK)
                {
                  return result(OS_BUSY);
                }
            }
          if (entry != NULL && entry->state == LEDGER_ACQUIRED &&
              g_nodes[i].spec.key.kind == OS_RESOURCE_DMA_ROUTE &&
              entry->dma_token != NULL)
            {
              bool idle;
              rc = os_typed_dma_route_observe_idle(g_nodes[i].provider,
                                                    entry->dma_token, &idle);
              if (rc.code != OS_OK || !idle)
                {
                  return rc.code == OS_OK ? result(OS_BUSY) : rc;
                }
            }
        }
    }

  for (order = g_node_count; order > 0; order--)
    {
      index = node_at_order(order - 1);
      entry = ledger_find(group, index);
      if (entry == NULL || (entry->state != LEDGER_PENDING &&
           entry->state != LEDGER_ACQUIRED) || entry->retained)
        {
          continue;
        }

      if (entry->state == LEDGER_PENDING)
        {
          if (entry->attempted)
            {
              /* An error return may follow a real hardware write. */
              rc = bring_down(index, entry);

              if (rc.code != OS_OK)
                {
                  increment_ref(index, entry->use);
                  entry->state = LEDGER_ACQUIRED;
                  retain_ancestors(group, index);
                  failure = true;
                  continue;
                }
            }

          entry->state = LEDGER_RELEASED;
          continue;
        }

      if (total_refs(index) == 1)
        {
          rc = bring_down(index, entry);
          if (rc.code != OS_OK)
            {
              retain_ancestors(group, index);
              if (precheck &&
                  g_nodes[index].spec.key.kind == OS_RESOURCE_DMA_ROUTE &&
                  rc.code == OS_BUSY)
                {
                  retryable_dma_busy = true;
                }
              else
                {
                  failure = true;
                }
              continue;
            }
        }

      decrement_ref(index, entry->use);
      entry->state = LEDGER_RELEASED;
    }

  if (retryable_dma_busy && !failure)
    {
      for (i = 0; i < group->entry_count; i++)
        {
          group->entries[i].retained = false;
        }
      return result(OS_BUSY);
    }
  return failure || group_has_remainder(group) ? result(OS_IO_ERROR) :
         result(OS_OK);
}

static os_result expand_claims(const os_resource_group_description *description,
                               struct os_resource_group *group)
{
  uint32_t i;
  uint32_t j;
  int index;
  bool changed;
  os_result rc;
  const os_resource_claim *claim;
  struct ledger_entry *entry;
  struct ledger_entry *parent_entry;

  for (i = 0; i < description->claim_count; i++)
    {
      claim = &description->claims[i];
      if (claim->abi.abi_size != sizeof(*claim) ||
          claim->abi.abi_major != 1 || claim->consumer == 0 ||
          (claim->use != OS_RESOURCE_USE_RUN &&
           claim->use != OS_RESOURCE_USE_RETENTION) ||
          claim->epoch != g_work_epoch ||
          claim->consumer != group->consumer)
        {
          return result(OS_INVALID_ARGUMENT);
        }

      index = find_node(claim->resource);
      if (index < 0 || !g_nodes[index].spec.enabled)
        {
          return result(OS_UNAVAILABLE);
        }

      entry = ledger_find(group, index);
      if (entry != NULL)
        {
          if (entry->constraint_index != claim->constraint_index ||
              entry->use != claim->use)
            {
              return result(OS_CONFIG_CONFLICT);
            }

          continue;
        }

      entry = ledger_ensure(group, index);
      if (entry == NULL)
        {
          return result(OS_NO_MEMORY);
        }

      entry->state = LEDGER_PENDING;
      entry->use = (uint8_t)claim->use;
      entry->constraint_index = claim->constraint_index;
    }

  do
    {
      changed = false;
      for (j = 0; j < g_edge_count; j++)
        {
          entry = ledger_find(group, g_edges[j].child);
          if (entry == NULL || entry->state == LEDGER_EMPTY)
            {
              continue;
            }

          index = g_edges[j].parent;
          if (!g_nodes[index].spec.enabled)
            {
              return result(OS_UNAVAILABLE);
            }

          parent_entry = ledger_find(group, index);
          if (parent_entry == NULL)
            {
              parent_entry = ledger_ensure(group, index);
              if (parent_entry == NULL)
                {
                  return result(OS_NO_MEMORY);
                }

              parent_entry->state = LEDGER_PENDING;
              parent_entry->use = OS_RESOURCE_USE_RUN;
              parent_entry->constraint_index = g_edges[j].constraint_index;
              changed = true;
            }
          else if (parent_entry->constraint_index !=
                   g_edges[j].constraint_index)
            {
              return result(OS_CONFIG_CONFLICT);
            }
        }
    }
  while (changed);

  for (i = 0; i < group->entry_count; i++)
    {
      index = group->entries[i].node_index;
      if (group->entries[i].state != LEDGER_EMPTY &&
          (!g_nodes[index].provider || !g_nodes[index].ops))
        {
          return result(OS_UNAVAILABLE);
        }

      if (group->entries[i].state != LEDGER_EMPTY &&
          total_refs(index) == UINT32_MAX)
        {
          return result(OS_NO_MEMORY);
        }
    }

  rc = os_typed_registry_current_generation(group->consumer,
                                             g_work_epoch,
                                             &group->generation);
  return rc;
}

os_result os_resource_group_acquire(
    const os_resource_group_description *description, os_deadline deadline,
    os_resource_group **out)
{
  struct os_resource_group *group = NULL;
  struct fault_record *fault = NULL;
  os_typed_publication_frame *frame;
  void *blocker = NULL;
  os_result rc;
  uint32_t i;
  int index;
  struct ledger_entry *entry;
  bool frame_transferred = false;
  (void)deadline;
  if (out)
    {
      *out = NULL;
    }

  if (!out || !description || !description->claims ||
      description->abi.abi_size != sizeof(*description) ||
      description->abi.abi_major != 1 || description->reserved2 ||
      !description->claim_count ||
      description->claim_count > OS_CFG_RESOURCES_CLAIMS_PER_GROUP)
    {
      return result(OS_INVALID_ARGUMENT);
    }

  if (invalid_context())
    {
      return result(OS_INVALID_CONTEXT);
    }

  rc = os_typed_publication_acquire(&frame);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  rc = os_typed_registry_gate_enter(description->claims[0].consumer,
      os_typed_publication_epoch(frame), OS_TYPED_GATE_PREPARED, &blocker);
  if (rc.code != OS_OK)
    {
      resource_frame_release_nofail(frame);
      return rc;
    }

  resource_lock_nofail();
  if (g_busy)
    {
      rc = result(OS_BUSY);
      goto unlock;
    }

  g_busy = true;
  rc = load_work_graph(frame);
  if (rc.code != OS_OK)
    {
      clear_work_graph();
      g_busy = false;
      goto unlock;
    }

  for (i = 0; i < OS_CFG_RESOURCES_GROUPS; i++)
    {
      if (!g_groups[i].used)
        {
          group = &g_groups[i];
          break;
        }
    }

  for (i = 0; i < OS_CFG_RESOURCES_FAULT_RECORDS; i++)
    {
      if (!g_faults[i].used)
        {
          fault = &g_faults[i];
          break;
        }
    }

  if (!group || !fault)
    {
      rc = result(OS_NO_MEMORY);
      clear_work_graph();
      g_busy = false;
      goto unlock;
    }

  memset(group, 0, sizeof(*group));
  group->entries = g_group_entries[group - g_groups];
  memset(group->entries, 0,
         OS_CFG_RESOURCES_CLAIMS_PER_GROUP * sizeof(*group->entries));
  group->frame = frame;
  group->blocker = blocker;
  group->consumer = description->claims[0].consumer;
  group->epoch = g_work_epoch;
  group->used = true;
  memset(fault, 0, sizeof(*fault));
  fault->ledger.entries = g_fault_entries[fault - g_faults];
  memset(fault->ledger.entries, 0,
         OS_CFG_RESOURCES_CLAIMS_PER_GROUP *
         sizeof(*fault->ledger.entries));
  fault->used = true;
  nxmutex_unlock(&g_lock);

  rc = expand_claims(description, group);
  if (rc.code != OS_OK)
    {
      goto failed_without_effect;
    }

  for (i = 0; i < g_node_count; i++)
    {
      index = node_at_order(i);
      entry = ledger_find(group, index);
      if (entry == NULL || entry->state == LEDGER_EMPTY)
        {
          continue;
        }

      rc = os_typed_registry_validate_device(group->consumer,
                                              group->generation,
                                              g_work_epoch);
      if (rc.code != OS_OK)
        {
          break;
        }

      rc = bring_up(index, entry, group);
      if (rc.code != OS_OK)
        {
          break;
        }

      increment_ref(index, entry->use);
      entry->state = LEDGER_ACQUIRED;
    }

  if (rc.code == OS_OK)
    {
      resource_lock_nofail();
      fault->used = false;
      clear_work_graph();
      g_busy = false;
      *out = group;
      nxmutex_unlock(&g_lock);
      frame_transferred = true;
      return result(OS_OK);
    }

  fault->cause = rc;
  fault->rollback_error = reverse_release(group, false);
  if (group_has_remainder(group))
    {
      struct ledger_entry *fault_rows = fault->ledger.entries;
      fault->ledger = *group;
      fault->ledger.entries = fault_rows;
      memcpy(fault_rows, group->entries,
             group->entry_count * sizeof(*fault_rows));
      frame_transferred = true;
    }
  else
    {
      fault->used = false;
    }

failed_without_effect:
  resource_lock_nofail();
  memset(group, 0, sizeof(*group));
  if (!fault->ledger.used)
    {
      fault->used = false;
    }

  clear_work_graph();
  g_busy = false;
  nxmutex_unlock(&g_lock);
  if (!frame_transferred)
    {
      if (os_typed_registry_gate_leave(blocker).code != OS_OK)
        {
          PANIC();
        }

      resource_frame_release_nofail(frame);
    }

  return rc;

unlock:
  nxmutex_unlock(&g_lock);
  if (os_typed_registry_gate_leave(blocker).code != OS_OK)
    {
      PANIC();
    }

  resource_frame_release_nofail(frame);
  return rc;
}

os_result os_resource_group_release(os_resource_group *group)
{
  os_result rc;
  os_typed_publication_frame *frame;
  void *blocker;
  uint32_t i;
  if (!group)
    {
      return result(OS_INVALID_ARGUMENT);
    }

  if (invalid_context())
    {
      return result(OS_INVALID_CONTEXT);
    }

  resource_lock_nofail();
  for (i = 0; i < OS_CFG_RESOURCES_GROUPS; i++)
    {
      if (&g_groups[i] == group && group->used)
        {
          break;
        }
    }

  if (i == OS_CFG_RESOURCES_GROUPS || g_busy || group->frame == NULL)
    {
      nxmutex_unlock(&g_lock);
      return result(OS_BUSY);
    }

  g_busy = true;
  rc = load_work_graph(group->frame);
  if (rc.code != OS_OK)
    {
      clear_work_graph();
      g_busy = false;
      nxmutex_unlock(&g_lock);
      return rc;
    }

  group->releasing = true;
  nxmutex_unlock(&g_lock);
  rc = reverse_release(group, true);
  resource_lock_nofail();
  frame = group->frame;
  blocker = group->blocker;
  if (rc.code == OS_OK)
    {
      memset(group, 0, sizeof(*group));
    }
  else
    {
      group->releasing = false;
    }

  clear_work_graph();
  g_busy = false;
  nxmutex_unlock(&g_lock);
  if (rc.code == OS_OK)
    {
      if (blocker != NULL &&
          os_typed_registry_gate_leave(blocker).code != OS_OK)
        {
          PANIC();
        }

      resource_frame_release_nofail(frame);
      os_typed_engine_notify();
    }

  return rc;
}

os_result os_resource_lease_acquire(const os_resource_claim *claim,
                                    os_deadline deadline,
                                    os_resource_lease **out)
{
  os_resource_group_description description;
  struct os_resource_lease *lease = NULL;
  os_result rc;
  uint32_t i;
  if (out)
    {
      *out = NULL;
    }

  if (!claim || !out)
    {
      return result(OS_INVALID_ARGUMENT);
    }

  resource_lock_nofail();
  for (i = 0; i < OS_CFG_RESOURCES_LEASES; i++)
    {
      if (!g_leases[i].used)
        {
          lease = &g_leases[i];
          lease->used = true;
          break;
        }
    }

  nxmutex_unlock(&g_lock);
  if (!lease)
    {
      return result(OS_NO_MEMORY);
    }

  description.abi.abi_size = sizeof(description);
  description.abi.abi_major = 1;
  description.abi.abi_minor = 0;
  description.claims = claim;
  description.claim_count = 1;
  description.reserved2 = 0;
  rc = os_resource_group_acquire(&description, deadline, &lease->group);
  if (rc.code != OS_OK)
    {
      resource_lock_nofail();
      lease->used = false;
      nxmutex_unlock(&g_lock);
      return rc;
    }

  *out = lease;
  return result(OS_OK);
}

os_result os_resource_lease_release(os_resource_lease *lease)
{
  os_result rc;
  uint32_t i;
  if (!lease)
    {
      return result(OS_INVALID_ARGUMENT);
    }

  resource_lock_nofail();
  for (i = 0; i < OS_CFG_RESOURCES_LEASES; i++)
    {
      if (&g_leases[i] == lease && lease->used)
        {
          break;
        }
    }

  nxmutex_unlock(&g_lock);
  if (i == OS_CFG_RESOURCES_LEASES)
    {
      return result(OS_INVALID_ARGUMENT);
    }

  rc = os_resource_group_release(lease->group);
  if (rc.code == OS_OK)
    {
      resource_lock_nofail();
      lease->group = NULL;
      lease->used = false;
      nxmutex_unlock(&g_lock);
    }

  return rc;
}

os_result os_resource_graph_fault_retry(os_resource_key key)
{
  struct fault_record *fault = NULL;
  os_typed_publication_frame *frame;
  void *blocker;
  const struct os_resource_graph_view *graph;
  os_result rc;
  uint32_t i;
  uint32_t j;
  if (invalid_context())
    {
      return result(OS_INVALID_CONTEXT);
    }

  resource_lock_nofail();
  if (g_busy)
    {
      nxmutex_unlock(&g_lock);
      return result(OS_BUSY);
    }

  for (i = 0; i < OS_CFG_RESOURCES_FAULT_RECORDS; i++)
    {
      if (!g_faults[i].used)
        {
          continue;
        }

      graph = g_faults[i].ledger.frame != NULL ?
              os_typed_publication_graph(g_faults[i].ledger.frame) :
              g_faults[i].ledger.staged_graph;
      if (graph == NULL)
        {
          continue;
        }

      for (j = 0; j < graph->node_count; j++)
        {
          struct ledger_entry *entry =
              ledger_find(&g_faults[i].ledger, j);
          if (same_key(graph->nodes[j].key, key) &&
              entry != NULL &&
              (entry->state == LEDGER_ACQUIRED ||
               entry->state == LEDGER_PENDING))
            {
              fault = &g_faults[i];
              break;
            }
        }

      if (fault != NULL)
        {
          break;
        }
    }

  if (fault == NULL)
    {
      nxmutex_unlock(&g_lock);
      return result(OS_NOT_FOUND);
    }

  g_busy = true;
  frame = fault->ledger.frame;
  rc = frame != NULL ? load_work_graph(frame) :
       load_work_graph_view(fault->ledger.staged_graph, NULL, true);
  if (rc.code != OS_OK)
    {
      clear_work_graph();
      g_busy = false;
      nxmutex_unlock(&g_lock);
      return rc;
    }

  nxmutex_unlock(&g_lock);
  for (j = 0; j < fault->ledger.entry_count; j++)
    {
      fault->ledger.entries[j].retained = false;
    }

  rc = reverse_release(&fault->ledger, true);
  resource_lock_nofail();
  blocker = fault->ledger.blocker;
  if (rc.code == OS_OK)
    {
      memset(fault, 0, sizeof(*fault));
    }

  clear_work_graph();
  g_busy = false;
  nxmutex_unlock(&g_lock);
  if (rc.code == OS_OK && frame != NULL)
    {
      if (blocker != NULL &&
          os_typed_registry_gate_leave(blocker).code != OS_OK)
        {
          PANIC();
        }

      resource_frame_release_nofail(frame);
      os_typed_engine_notify();
    }

  return rc;
}
/* Publication topology is stored only in the Core-owned frame.  These
 * entities retain hardware/provider identity across old and new frames. */
static bool g_stage_selected[NONZERO(OS_CFG_RESOURCES_NODES)];
static bool g_stage_emitted[NONZERO(OS_CFG_RESOURCES_NODES)];
static uint16_t g_stage_row[NONZERO(OS_CFG_RESOURCES_NODES)];
static uint16_t g_stage_indegree[NONZERO(OS_CFG_RESOURCES_NODES)];

static void resource_lock_nofail(void)
{
  int lock_result;
  do
    {
      lock_result = nxmutex_lock(&g_lock);
    }
  while (lock_result == -EINTR);

  if (lock_result < 0)
    {
      PANIC();
    }
}

static int stage_resource_find(const os_platform_resource *resources,
                               uint32_t count, os_resource_key key)
{
  uint32_t i;
  for (i = 0; i < count; i++)
    {
      if (resources[i].kind == key.kind && resources[i].id == key.id)
        {
          return (int)i;
        }
    }

  return -1;
}

static bool stage_enabled(const os_platform_resource *resource,
                          const os_platform_device *devices,
                          uint32_t device_count)
{
  uint32_t i;
  if (resource->provider_device_id == 0)
    {
      return true;
    }

  for (i = 0; i < device_count; i++)
    {
      if (devices[i].device_id == resource->provider_device_id)
        {
          return devices[i].enabled != 0;
        }
    }

  return false;
}

static os_result stage_entity_attach(
    os_resource_key key, bool enabled,
    const os_platform_snapshot *snapshot,
    uint16_t *out_index)
{
  struct stable_resource_entity *entity = NULL;
  struct stable_resource_entity *free_entity = NULL;
  struct os_provider *provider = NULL;
  const struct os_resource_node_ops *ops = NULL;
  os_result rc;
  uint32_t i;

  resource_lock_nofail();
  for (i = 0; i < OS_CFG_RESOURCES_NODES; i++)
    {
      if (g_entities[i].used && same_key(g_entities[i].key, key))
        {
          entity = &g_entities[i];
          break;
        }

      if (free_entity == NULL && !g_entities[i].used)
        {
          free_entity = &g_entities[i];
        }
    }

  if (entity == NULL)
    {
      entity = free_entity;
      if (entity != NULL)
        {
          memset(entity, 0, sizeof(*entity));
          entity->key = key;
          entity->used = true;
        }
    }

  if (entity == NULL || entity->frame_refs == UINT32_MAX)
    {
      nxmutex_unlock(&g_lock);
      return result(OS_NO_MEMORY);
    }

  entity->frame_refs++;
  i = (uint32_t)(entity - g_entities);
  nxmutex_unlock(&g_lock);

  if (!enabled)
    {
      *out_index = (uint16_t)i;
      return result(OS_OK);
    }

  rc = os_typed_provider_stage_acquire(key, snapshot, &provider, &ops);
  if (rc.code == OS_OK && (provider == NULL || ops == NULL ||
                            ops->observe_ready == NULL))
    {
      rc = result(OS_CONFIG_CONFLICT);
    }

  resource_lock_nofail();
  entity = &g_entities[i];
  if (rc.code == OS_OK && entity->provider_refs != 0 &&
      (entity->provider != provider || entity->ops != ops))
    {
      rc = result(OS_BUSY);
    }

  if (rc.code == OS_OK)
    {
      entity->provider = provider;
      entity->ops = ops;
      entity->provider_refs++;
      *out_index = (uint16_t)i;
    }
  else
    {
      entity->frame_refs--;
      if (entity->frame_refs == 0 && entity->run_refs == 0 &&
          entity->retention_refs == 0)
        {
          memset(entity, 0, sizeof(*entity));
        }
    }

  nxmutex_unlock(&g_lock);
  if (rc.code != OS_OK && provider != NULL)
    {
      os_typed_provider_stage_release(provider);
    }

  return rc;
}

static void staged_graph_dispose(void *opaque)
{
  struct os_resource_graph_view *graph = opaque;
  uint32_t i;
  if (graph == NULL || graph->lifecycle == OS_RESOURCE_GRAPH_DISPOSED)
    {
      return;
    }

  for (i = 0; i < graph->node_count; i++)
    {
      uint16_t index = graph->nodes[i].entity_index;
      struct os_provider *provider;
      struct stable_resource_entity *entity;
      if (index == UINT16_MAX || index >= OS_CFG_RESOURCES_NODES)
        {
          continue;
        }

      resource_lock_nofail();
      entity = &g_entities[index];
      if (entity->frame_refs == 0 ||
          ((graph->nodes[i].flags & 1) != 0 &&
           (entity->provider == NULL || entity->provider_refs == 0)))
        {
          nxmutex_unlock(&g_lock);
          PANIC();
        }

      provider = (graph->nodes[i].flags & 1) != 0 ?
                 entity->provider : NULL;
      if (provider != NULL && entity->provider_refs != 0)
        {
          entity->provider_refs--;
          if (entity->provider_refs == 0)
            {
              entity->provider = NULL;
              entity->ops = NULL;
            }
        }

      if (entity->frame_refs != 0)
        {
          entity->frame_refs--;
        }

      if (entity->frame_refs == 0 && entity->run_refs == 0 &&
          entity->retention_refs == 0)
        {
          memset(entity, 0, sizeof(*entity));
        }

      nxmutex_unlock(&g_lock);
      if (provider != NULL)
        {
          os_typed_provider_stage_release(provider);
        }

      graph->nodes[i].entity_index = UINT16_MAX;
    }

  graph->lifecycle = OS_RESOURCE_GRAPH_DISPOSED;
}

os_result os_typed_resource_graph_stage(
    const os_platform_snapshot *snapshot, os_typed_publication_stage *stage,
    const os_device_id *affected_devices, uint32_t affected_count)
{
  const os_platform_resource *resources;
  const os_platform_dependency *dependencies;
  const os_platform_device *devices;
  const os_platform_boot_action *actions;
  struct os_resource_graph_node_view *nodes;
  struct os_resource_graph_edge_view *edges;
  struct os_resource_graph_view *graph;
  uint32_t resource_count;
  uint32_t dependency_count;
  uint32_t device_count;
  uint32_t action_count;
  uint32_t node_capacity;
  uint32_t edge_capacity;
  uint32_t node_count = 0;
  uint32_t edge_count = 0;
  uint32_t kind;
  uint32_t i;
  uint32_t j;
  uint32_t produced;
  int child;
  int parent;
  int best;
  bool changed;
  os_result rc;

  if (snapshot == NULL || stage == NULL ||
      (affected_count != 0 && affected_devices == NULL))
    {
      return result(OS_INVALID_ARGUMENT);
    }

  kind = os_typed_publication_stage_kind(stage);
  if (kind == 0)
    {
      return result(OS_INVALID_CONTEXT);
    }

  rc = os_typed_config_snapshot_tables(snapshot, &resources,
      &resource_count, &dependencies, &dependency_count,
      &devices, &device_count);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  rc = os_typed_config_snapshot_boot_actions(snapshot, &actions,
                                              &action_count);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  for (i = 0; i < action_count; i++)
    {
      if (actions[i].stage < OS_BOOT_STAGE_SAFE_INTERNAL ||
          actions[i].stage > OS_BOOT_STAGE_APPLICATION ||
          actions[i].operation < OS_BOOT_OPERATION_PREPARE_PROVIDER ||
          actions[i].operation >
              OS_BOOT_OPERATION_RELEASE_BOOT_RESERVATION ||
          (actions[i].operation !=
               OS_BOOT_OPERATION_RELEASE_BOOT_RESERVATION &&
           (actions[i].provider.kind == 0 ||
            actions[i].provider.id == 0)) ||
          (actions[i].operation ==
               OS_BOOT_OPERATION_RELEASE_BOOT_RESERVATION &&
           actions[i].reservation_id == 0))
        {
          return result(OS_CONFIG_CONFLICT);
        }
    }

  rc = os_typed_publication_stage_graph_rows(stage, &nodes, &node_capacity,
                                               &edges, &edge_capacity);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  rc = os_typed_publication_stage_graph_header(stage, &graph);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  if (resource_count > OS_CFG_RESOURCES_NODES ||
      resource_count > node_capacity || resource_count > UINT16_MAX ||
      dependency_count > OS_CFG_RESOURCES_EDGES)
    {
      return result(OS_NO_MEMORY);
    }

  if (graph->lifecycle != OS_RESOURCE_GRAPH_DISPOSED)
    {
      return result(OS_BUSY);
    }

  resource_lock_nofail();
  if (g_stage_busy)
    {
      nxmutex_unlock(&g_lock);
      return result(OS_BUSY);
    }

  g_stage_busy = true;
  nxmutex_unlock(&g_lock);
  memset(graph, 0, sizeof(*graph));
  graph->nodes = nodes;
  graph->edges = edges;
  graph->snapshot = snapshot;
  graph->lifecycle = OS_RESOURCE_GRAPH_STAGED;
  memset(g_stage_selected, 0, sizeof(g_stage_selected));
  memset(g_stage_emitted, 0, sizeof(g_stage_emitted));
  memset(g_stage_indegree, 0, sizeof(g_stage_indegree));

  for (i = 0; i < resource_count; i++)
    {
      os_resource_key key = {resources[i].kind, resources[i].id};
      if (key.kind == 0 || key.id == 0 ||
          stage_resource_find(resources, i, key) >= 0)
        {
          rc = result(OS_CONFIG_CONFLICT);
          goto failed;
        }

      g_stage_selected[i] = kind != OS_TYPED_PUBLICATION_BOOT_ONLY;
    }

  if (kind == OS_TYPED_PUBLICATION_BOOT_ONLY)
    {
      for (i = 0; i < action_count; i++)
        {
          if (actions[i].stage >= OS_BOOT_STAGE_EXTERNAL_MEMORY ||
              actions[i].operation ==
                  OS_BOOT_OPERATION_RELEASE_BOOT_RESERVATION ||
              actions[i].provider.kind == 0)
            {
              continue;
            }

          child = stage_resource_find(resources, resource_count,
                                       actions[i].provider);
          if (child < 0)
            {
              rc = result(OS_CONFIG_CONFLICT);
              goto failed;
            }

          g_stage_selected[child] = true;
        }

      for (i = 0; i < dependency_count; i++)
        {
          os_resource_key key;
          if (dependencies[i].boot_stage < OS_BOOT_STAGE_SAFE_INTERNAL ||
              dependencies[i].boot_stage >= OS_BOOT_STAGE_EXTERNAL_MEMORY)
            {
              continue;
            }

          key.kind = dependencies[i].consumer_kind != 0 ?
                     dependencies[i].consumer_kind :
                     dependencies[i].provider_kind;
          key.id = dependencies[i].consumer_kind != 0 ?
                   dependencies[i].consumer_resource_id :
                   dependencies[i].provider_resource_id;
          if (key.kind != 0)
            {
              child = stage_resource_find(resources, resource_count, key);
              if (child < 0)
                {
                  rc = result(OS_CONFIG_CONFLICT);
                  goto failed;
                }

              g_stage_selected[child] = true;
            }
        }

      do
        {
          changed = false;
          for (i = 0; i < dependency_count; i++)
            {
              os_resource_key child_key;
              os_resource_key parent_key;
              if (dependencies[i].consumer_kind == 0 ||
                  dependencies[i].provider_kind == 0)
                {
                  continue;
                }

              child_key.kind = dependencies[i].consumer_kind;
              child_key.id = dependencies[i].consumer_resource_id;
              parent_key.kind = dependencies[i].provider_kind;
              parent_key.id = dependencies[i].provider_resource_id;
              child = stage_resource_find(resources, resource_count,
                                           child_key);
              parent = stage_resource_find(resources, resource_count,
                                            parent_key);
              if (child < 0 || parent < 0)
                {
                  rc = result(OS_CONFIG_CONFLICT);
                  goto failed;
                }

              if (g_stage_selected[child] && !g_stage_selected[parent])
                {
                  g_stage_selected[parent] = true;
                  changed = true;
                }
            }
        }
      while (changed);
    }

  for (i = 0; i < resource_count; i++)
    {
      if (!g_stage_selected[i])
        {
          g_stage_row[i] = UINT16_MAX;
          continue;
        }

      g_stage_row[i] = (uint16_t)node_count;
      nodes[node_count].key.kind = resources[i].kind;
      nodes[node_count].key.id = resources[i].id;
      nodes[node_count].topo_order = 0;
      nodes[node_count].entity_index = UINT16_MAX;
      nodes[node_count].flags =
          stage_enabled(&resources[i], devices, device_count) ? 1 : 0;
      node_count++;
    }

  graph->node_count = node_count;
  if (kind == OS_TYPED_PUBLICATION_BOOT_ONLY)
    {
      for (i = 0; i < action_count; i++)
        {
          if (actions[i].stage >= OS_BOOT_STAGE_EXTERNAL_MEMORY ||
              actions[i].operation ==
                  OS_BOOT_OPERATION_RELEASE_BOOT_RESERVATION ||
              actions[i].provider.kind == 0)
            {
              continue;
            }

          child = stage_resource_find(resources, resource_count,
                                       actions[i].provider);
          if (child < 0 || g_stage_row[child] == UINT16_MAX ||
              (nodes[g_stage_row[child]].flags & 1) == 0)
            {
              rc = result(OS_CONFIG_CONFLICT);
              goto failed;
            }
        }

      for (i = 0; i < dependency_count; i++)
        {
          os_resource_key key;
          if (dependencies[i].boot_stage < OS_BOOT_STAGE_SAFE_INTERNAL ||
              dependencies[i].boot_stage >= OS_BOOT_STAGE_EXTERNAL_MEMORY ||
              dependencies[i].consumer_kind == 0)
            {
              continue;
            }

          key.kind = dependencies[i].consumer_kind;
          key.id = dependencies[i].consumer_resource_id;
          child = stage_resource_find(resources, resource_count, key);
          if (child < 0 || g_stage_row[child] == UINT16_MAX ||
              (nodes[g_stage_row[child]].flags & 1) == 0)
            {
              rc = result(OS_CONFIG_CONFLICT);
              goto failed;
            }
        }
    }

  for (i = 0; i < dependency_count; i++)
    {
      os_resource_key child_key;
      os_resource_key parent_key;
      if (dependencies[i].consumer_kind == 0 ||
          dependencies[i].provider_kind == 0)
        {
          continue;
        }

      child_key.kind = dependencies[i].consumer_kind;
      child_key.id = dependencies[i].consumer_resource_id;
      parent_key.kind = dependencies[i].provider_kind;
      parent_key.id = dependencies[i].provider_resource_id;
      child = stage_resource_find(resources, resource_count, child_key);
      parent = stage_resource_find(resources, resource_count, parent_key);
      if (child < 0 || parent < 0 || child == parent)
        {
          rc = result(OS_CONFIG_CONFLICT);
          goto failed;
        }

      if (!g_stage_selected[child])
        {
          continue;
        }

      if (!g_stage_selected[parent])
        {
          rc = result(OS_CONFIG_CONFLICT);
          goto failed;
        }

      for (j = 0; j < edge_count; j++)
        {
          if (edges[j].child == g_stage_row[child] &&
              edges[j].parent == g_stage_row[parent])
            {
              break;
            }
        }

      if (j == edge_count)
        {
          if (edge_count == edge_capacity)
            {
              rc = result(OS_NO_MEMORY);
              goto failed;
            }

          edges[edge_count].child = g_stage_row[child];
          edges[edge_count].parent = g_stage_row[parent];
          edges[edge_count].constraint_index = 0;
          g_stage_indegree[g_stage_row[child]]++;
          edge_count++;
        }
    }

  graph->edge_count = edge_count;
  if (kind == OS_TYPED_PUBLICATION_BOOT_ONLY)
    {
      for (i = 0; i < edge_count; i++)
        {
          if ((nodes[edges[i].child].flags & 1) != 0 &&
              (nodes[edges[i].parent].flags & 1) == 0)
            {
              rc = result(OS_CONFIG_CONFLICT);
              goto failed;
            }
        }
    }

  for (produced = 0; produced < node_count; produced++)
    {
      best = -1;
      for (i = 0; i < node_count; i++)
        {
          if (!g_stage_emitted[i] && g_stage_indegree[i] == 0 &&
              (best < 0 || key_before(nodes[i].key, nodes[best].key)))
            {
              best = (int)i;
            }
        }

      if (best < 0)
        {
          rc = result(OS_CONFIG_CONFLICT);
          goto failed;
        }

      g_stage_emitted[best] = true;
      nodes[best].topo_order = produced;
      for (i = 0; i < edge_count; i++)
        {
          if (edges[i].parent == best)
            {
              g_stage_indegree[edges[i].child]--;
            }
        }
    }

  for (i = 0; i < node_count; i++)
    {
      rc = stage_entity_attach(nodes[i].key,
                               (nodes[i].flags & 1) != 0,
                               snapshot, &nodes[i].entity_index);
      if (rc.code != OS_OK)
        {
          goto failed;
        }
    }

  rc = os_typed_publication_stage_graph_counts(stage, node_count,
                                                 edge_count);
  if (rc.code == OS_OK)
    {
      rc = os_typed_publication_stage_set_graph(stage, graph,
                                                staged_graph_dispose);
    }

  if (rc.code != OS_OK)
    {
      goto failed;
    }

  resource_lock_nofail();
  g_stage_busy = false;
  nxmutex_unlock(&g_lock);
  return result(OS_OK);

failed:
  staged_graph_dispose(graph);
  resource_lock_nofail();
  g_stage_busy = false;
  nxmutex_unlock(&g_lock);
  return rc;
}

static bool affected_id(const os_device_id *ids, uint32_t count,
                        os_device_id candidate)
{
  uint32_t i;
  for (i = 0; i < count; i++)
    {
      if (ids[i] == candidate)
        {
          return true;
        }
    }

  return false;
}

static os_result resource_affected_check(
    const os_typed_publication_frame *source_frame,
    const os_device_id *affected_devices, uint32_t affected_count,
    bool observe_safe_idle)
{
  const os_platform_resource *resources;
  const os_platform_dependency *dependencies;
  const os_platform_device *devices;
  os_typed_publication_frame *held_frame;
  uint32_t resource_count;
  uint32_t dependency_count;
  uint32_t device_count;
  os_result rc;
  uint32_t i;
  uint32_t j;
  int index;

  if (source_frame == NULL ||
      (affected_count != 0 && affected_devices == NULL))
    {
      return result(OS_INVALID_ARGUMENT);
    }

  if (invalid_context())
    {
      return result(OS_INVALID_CONTEXT);
    }

  if (affected_count == 0)
    {
      return result(OS_OK);
    }

  held_frame = (os_typed_publication_frame *)source_frame;
  rc = os_typed_publication_retain(held_frame);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  rc = os_typed_config_snapshot_tables(
      os_typed_publication_snapshot(held_frame), &resources,
      &resource_count, &dependencies, &dependency_count,
      &devices, &device_count);
  if (rc.code != OS_OK)
    {
      goto release_frame;
    }

  (void)dependencies;
  (void)dependency_count;
  (void)devices;
  (void)device_count;
  resource_lock_nofail();
  if (g_busy)
    {
      nxmutex_unlock(&g_lock);
      rc = result(OS_BUSY);
      goto release_frame;
    }

  g_busy = true;
  rc = load_work_graph(held_frame);
  if (rc.code != OS_OK)
    {
      clear_work_graph();
      g_busy = false;
      nxmutex_unlock(&g_lock);
      goto release_frame;
    }

  for (i = 0; i < OS_CFG_RESOURCES_GROUPS; i++)
    {
      if (!g_groups[i].used || g_groups[i].frame != held_frame)
        {
          continue;
        }

      if (affected_id(affected_devices, affected_count,
                      g_groups[i].consumer))
        {
          rc = result(OS_BUSY);
          goto unlock_work;
        }

      for (j = 0; j < g_groups[i].entry_count; j++)
        {
          uint32_t k;
          struct ledger_entry *entry = &g_groups[i].entries[j];
          if (entry->state != LEDGER_PENDING &&
              entry->state != LEDGER_ACQUIRED)
            {
              continue;
            }

          for (k = 0; k < resource_count; k++)
            {
              os_resource_key key = {resources[k].kind, resources[k].id};
              if (same_key(key, g_nodes[entry->node_index].spec.key) &&
                  affected_id(affected_devices, affected_count,
                              resources[k].provider_device_id))
                {
                  rc = result(OS_BUSY);
                  goto unlock_work;
                }
            }
        }
    }

  for (i = 0; i < OS_CFG_RESOURCES_FAULT_RECORDS; i++)
    {
      if (!g_faults[i].used || g_faults[i].ledger.frame != held_frame)
        {
          continue;
        }

      if (affected_id(affected_devices, affected_count,
                      g_faults[i].ledger.consumer))
        {
          rc = result(OS_BUSY);
          goto unlock_work;
        }

      for (j = 0; j < g_node_count; j++)
        {
          uint32_t k;
          struct ledger_entry *entry =
              ledger_find(&g_faults[i].ledger, j);
          if (entry == NULL ||
              (entry->state != LEDGER_PENDING &&
               entry->state != LEDGER_ACQUIRED))
            {
              continue;
            }

          for (k = 0; k < resource_count; k++)
            {
              os_resource_key key = {resources[k].kind, resources[k].id};
              if (same_key(key, g_nodes[j].spec.key) &&
                  affected_id(affected_devices, affected_count,
                              resources[k].provider_device_id))
                {
                  rc = result(OS_BUSY);
                  goto unlock_work;
                }
            }
        }
    }

  nxmutex_unlock(&g_lock);
  if (!observe_safe_idle)
    {
      rc = result(OS_OK);
      goto end_work;
    }

  for (i = 0; i < resource_count; i++)
    {
      bool ready_to_check;
      os_resource_key key = {resources[i].kind, resources[i].id};
      if (!affected_id(affected_devices, affected_count,
                       resources[i].provider_device_id))
        {
          continue;
        }

      index = find_node(key);
      if (index < 0 || !g_nodes[index].spec.enabled)
        {
          continue;
        }

      resource_lock_nofail();
      ready_to_check = g_nodes[index].entity != NULL &&
          g_nodes[index].entity->run_refs == 0 &&
          g_nodes[index].entity->retention_refs == 0;
      nxmutex_unlock(&g_lock);
      if (!ready_to_check)
        {
          rc = result(OS_BUSY);
          goto end_work;
        }

      if (observe_safe_idle && !g_nodes[index].spec.logical_always_on)
        {
          rc = observe_idle((uint32_t)index);
          if (rc.code != OS_OK)
            {
              goto end_work;
            }
        }
    }

  rc = result(OS_OK);
end_work:
  resource_lock_nofail();
unlock_work:
  clear_work_graph();
  g_busy = false;
  nxmutex_unlock(&g_lock);
release_frame:
  resource_frame_release_nofail(held_frame);
  return rc;
}

os_result os_typed_resource_affected_idle(
    const os_typed_publication_frame *source_frame,
    const os_device_id *affected_devices, uint32_t affected_count)
{
  return resource_affected_check(source_frame, affected_devices,
                                  affected_count, true);
}

os_result os_typed_resource_source_ledger_drained(
    const os_typed_publication_frame *source_frame,
    const os_device_id *affected_devices, uint32_t affected_count)
{
  return resource_affected_check(source_frame, affected_devices,
                                  affected_count, false);
}

static bool boot_action_in_stage(uint32_t publication_kind,
                                  uint32_t boot_stage,
                                  uint32_t selected_stage)
{
  if (publication_kind == OS_TYPED_PUBLICATION_BOOT_ONLY)
    {
      return boot_stage >= OS_BOOT_STAGE_SAFE_INTERNAL &&
             boot_stage < OS_BOOT_STAGE_EXTERNAL_MEMORY;
    }

  return publication_kind == OS_TYPED_PUBLICATION_BOOT_READY &&
         boot_stage == selected_stage;
}

static os_result boot_expand_ancestors(struct os_resource_group *group)
{
  uint32_t i;
  bool changed;
  do
    {
      changed = false;
      for (i = 0; i < g_edge_count; i++)
        {
          struct ledger_entry *child =
              ledger_find(group, g_edges[i].child);
          struct ledger_entry *parent;
          if (child == NULL || child->state == LEDGER_EMPTY)
            {
              continue;
            }

          if (!g_nodes[g_edges[i].parent].spec.enabled)
            {
              return result(OS_UNAVAILABLE);
            }

          parent = ledger_find(group, g_edges[i].parent);
          if (parent == NULL)
            {
              parent = ledger_ensure(group, g_edges[i].parent);
              if (parent == NULL)
                {
                  return result(OS_NO_MEMORY);
                }

              parent->state = LEDGER_PENDING;
              parent->use = OS_RESOURCE_USE_RUN;
              parent->constraint_index = g_edges[i].constraint_index;
              changed = true;
            }
          else if (parent->constraint_index != g_edges[i].constraint_index)
            {
              return result(OS_CONFIG_CONFLICT);
            }
        }
    }
  while (changed);

  for (i = 0; i < group->entry_count; i++)
    {
      uint32_t index = group->entries[i].node_index;
      if (!g_nodes[index].spec.enabled || g_nodes[index].entity == NULL ||
          g_nodes[index].provider == NULL || g_nodes[index].ops == NULL)
        {
          return result(OS_UNAVAILABLE);
        }

      if (total_refs(index) == UINT32_MAX)
        {
          return result(OS_NO_MEMORY);
        }
    }

  return result(OS_OK);
}

static os_result boot_fmc_provider_roots(
    const os_platform_snapshot *snapshot,
    struct os_resource_group *group, bool *have_root)
{
  const os_platform_resource *resources;
  const os_platform_dependency *dependencies;
  const os_platform_device *devices;
  uint32_t resource_count;
  uint32_t dependency_count;
  uint32_t device_count;
  uint32_t i;
  os_result rc = os_typed_config_snapshot_tables(snapshot, &resources,
      &resource_count, &dependencies, &dependency_count,
      &devices, &device_count);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  (void)resources;
  (void)dependencies;
  (void)resource_count;
  (void)dependency_count;
  for (i = 0; i < device_count; i++)
    {
      const os_platform_resource_ref *refs;
      os_platform_binding_entry binding;
      uint32_t ref_count;
      uint32_t binding_id;
      uint32_t j;
      if (!devices[i].enabled ||
          devices[i].family_id != OS_FAMILY_FMC ||
          devices[i].parent_device_id == 0)
        {
          continue;
        }

      rc = os_typed_config_snapshot_device_claim_refs(snapshot,
          devices[i].descriptor_id, &refs, &ref_count, &binding_id);
      if (rc.code != OS_OK || binding_id != devices[i].binding_id)
        {
          return rc.code == OS_OK ? result(OS_CONFIG_CONFLICT) : rc;
        }

      memset(&binding, 0, sizeof(binding));
      binding.abi.abi_size = sizeof(binding);
      binding.abi.abi_major = 1;
      rc = os_platform_binding_get(binding_id, &binding);
      if (rc.code != OS_OK ||
          binding.binding_major != devices[i].binding_major ||
          binding.binding_minor < devices[i].binding_minor)
        {
          return rc.code == OS_OK ? result(OS_VERSION_MISMATCH) : rc;
        }

      for (j = 0; j < ref_count; j++)
        {
          const struct os_typed_claim_role *role =
              os_typed_claim_role_find(binding_id, refs[j].role);
          struct ledger_entry *entry;
          uint32_t constraint_index;
          int index;
          if (role == NULL || role->resource_kind != refs[j].kind)
            {
              return result(OS_CONFIG_CONFLICT);
            }

          if (role->phase != OS_TYPED_CLAIM_PHASE_PROVIDER_ACTIVE)
            {
              continue;
            }

          if (role->claim_use != OS_TYPED_CLAIM_USE_RUN ||
              role->constraint_source !=
                  OS_TYPED_CLAIM_SOURCE_FRAME_TARGET)
            {
              return result(OS_CONFIG_CONFLICT);
            }

          rc = os_typed_snapshot_frame_target_index(snapshot,
              (os_resource_key){refs[j].kind, refs[j].resource_id},
              OS_RESOURCE_USE_RUN, refs[j].parameter,
              &constraint_index);
          if (rc.code != OS_OK)
            {
              return rc;
            }

          *have_root = true;
          if (group == NULL)
            {
              continue;
            }

          index = find_node((os_resource_key){refs[j].kind,
                                               refs[j].resource_id});
          if (index < 0 || !g_nodes[index].spec.enabled)
            {
              return result(OS_CONFIG_CONFLICT);
            }

          entry = ledger_ensure(group, (uint32_t)index);
          if (entry == NULL)
            {
              return result(OS_NO_MEMORY);
            }

          if (entry->state == LEDGER_EMPTY)
            {
              entry->state = LEDGER_PENDING;
              entry->use = OS_RESOURCE_USE_RUN;
              entry->constraint_index = constraint_index;
            }
          else if (entry->use != OS_RESOURCE_USE_RUN ||
                   entry->constraint_index != constraint_index)
            {
              return result(OS_CONFIG_CONFLICT);
            }
        }
    }

  return result(OS_OK);
}

static os_result boot_run(os_typed_publication_stage *stage,
                          bool ancestors_only, uint32_t selected_stage)
{
  struct os_resource_graph_view *graph;
  const os_platform_boot_action *actions;
  struct os_resource_group *group = NULL;
  struct fault_record *fault = NULL;
  uint32_t action_count;
  uint32_t kind;
  uint32_t i;
  int index;
  bool have_root = false;
  os_result rc;

  if (stage == NULL || invalid_context())
    {
      return result(stage == NULL ? OS_INVALID_ARGUMENT :
                    OS_INVALID_CONTEXT);
    }

  kind = os_typed_publication_stage_kind(stage);
  if (kind != OS_TYPED_PUBLICATION_BOOT_ONLY &&
      kind != OS_TYPED_PUBLICATION_BOOT_READY)
    {
      return result(OS_INVALID_CONTEXT);
    }

  if (ancestors_only && kind != OS_TYPED_PUBLICATION_BOOT_ONLY)
    {
      return result(OS_INVALID_CONTEXT);
    }

  rc = os_typed_publication_stage_graph_header(stage, &graph);
  if (rc.code != OS_OK || graph == NULL)
    {
      return rc.code == OS_OK ? result(OS_CONFIG_CONFLICT) : rc;
    }

  rc = os_typed_config_snapshot_boot_actions(graph->snapshot, &actions,
                                              &action_count);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  for (i = 0; i < action_count; i++)
    {
      if (boot_action_in_stage(kind, actions[i].stage, selected_stage) &&
          (ancestors_only ?
           (actions[i].operation == OS_BOOT_OPERATION_PREPARE_PROVIDER &&
            actions[i].provider.kind == OS_RESOURCE_CLOCK) :
           actions[i].operation == OS_BOOT_OPERATION_ACTIVATE_PROVIDER) &&
          actions[i].provider.kind != 0)
        {
          have_root = true;
          break;
        }
    }

  if (!ancestors_only && kind == OS_TYPED_PUBLICATION_BOOT_READY &&
      selected_stage == OS_BOOT_STAGE_EXTERNAL_MEMORY)
    {
      rc = boot_fmc_provider_roots(graph->snapshot, NULL, &have_root);
      if (rc.code != OS_OK)
        {
          return rc;
        }
    }

  if (!have_root)
    {
      return result(OS_OK);
    }

  resource_lock_nofail();
  if (g_busy || g_stage_busy)
    {
      nxmutex_unlock(&g_lock);
      return result(OS_BUSY);
    }

  for (i = 0; i < OS_CFG_RESOURCES_GROUPS; i++)
    {
      if (g_groups[i].used && g_groups[i].boot_private &&
          g_groups[i].staged_graph == graph)
        {
          if (ancestors_only || group != NULL)
            {
              nxmutex_unlock(&g_lock);
              return result(OS_BUSY);
            }

          group = &g_groups[i];
        }
    }

  g_busy = true;
  rc = load_work_graph_view(graph, NULL, true);
  if (rc.code != OS_OK)
    {
      clear_work_graph();
      g_busy = false;
      nxmutex_unlock(&g_lock);
      return rc;
    }

  if (group == NULL)
    {
      for (i = 0; i < OS_CFG_RESOURCES_GROUPS; i++)
        {
          if (!g_groups[i].used)
            {
              group = &g_groups[i];
              break;
            }
        }
    }

  for (i = 0; i < OS_CFG_RESOURCES_FAULT_RECORDS; i++)
    {
      if (!g_faults[i].used)
        {
          fault = &g_faults[i];
          break;
        }
    }

  if (group == NULL || fault == NULL)
    {
      clear_work_graph();
      g_busy = false;
      nxmutex_unlock(&g_lock);
      return result(OS_NO_MEMORY);
    }

  if (!group->used)
    {
      memset(group, 0, sizeof(*group));
      group->entries = g_group_entries[group - g_groups];
      memset(group->entries, 0,
             OS_CFG_RESOURCES_CLAIMS_PER_GROUP * sizeof(*group->entries));
      group->used = true;
      group->boot_private = true;
      group->staged_graph = graph;
    }
  memset(fault, 0, sizeof(*fault));
  fault->ledger.entries = g_fault_entries[fault - g_faults];
  memset(fault->ledger.entries, 0,
         OS_CFG_RESOURCES_CLAIMS_PER_GROUP *
         sizeof(*fault->ledger.entries));
  fault->used = true;
  nxmutex_unlock(&g_lock);

  for (i = 0; i < action_count; i++)
    {
      struct ledger_entry *entry;
      if (!boot_action_in_stage(kind, actions[i].stage, selected_stage) ||
          (ancestors_only ?
           (actions[i].operation != OS_BOOT_OPERATION_PREPARE_PROVIDER ||
            actions[i].provider.kind != OS_RESOURCE_CLOCK) :
           actions[i].operation != OS_BOOT_OPERATION_ACTIVATE_PROVIDER) ||
          actions[i].provider.kind == 0)
        {
          continue;
        }

      index = find_node(actions[i].provider);
      if (index < 0 || !g_nodes[index].spec.enabled)
        {
          rc = result(OS_CONFIG_CONFLICT);
          goto boot_failure;
        }

      if (ancestors_only)
        {
          uint32_t edge_index;
          for (edge_index = 0; edge_index < g_edge_count; edge_index++)
            {
              if (g_edges[edge_index].child != index)
                {
                  continue;
                }

              entry = ledger_ensure(group, g_edges[edge_index].parent);
              if (entry == NULL)
                {
                  rc = result(OS_NO_MEMORY);
                  goto boot_failure;
                }

              if (entry->state == LEDGER_EMPTY)
                {
                  entry->state = LEDGER_PENDING;
                  entry->use = OS_RESOURCE_USE_RUN;
                  entry->constraint_index =
                      g_edges[edge_index].constraint_index;
                }
            }
        }
      else
        {
          entry = ledger_ensure(group, index);
          if (entry == NULL)
            {
              rc = result(OS_NO_MEMORY);
              goto boot_failure;
            }

          if (entry->state == LEDGER_EMPTY)
            {
              entry->state = LEDGER_PENDING;
              entry->use = OS_RESOURCE_USE_RUN;
            }
        }
    }

  if (!ancestors_only && kind == OS_TYPED_PUBLICATION_BOOT_READY &&
      selected_stage == OS_BOOT_STAGE_EXTERNAL_MEMORY)
    {
      rc = boot_fmc_provider_roots(graph->snapshot, group, &have_root);
      if (rc.code != OS_OK)
        {
          goto boot_failure;
        }
    }

  rc = boot_expand_ancestors(group);
  if (rc.code != OS_OK)
    {
      goto boot_failure;
    }

  for (i = 0; i < g_node_count; i++)
    {
      struct ledger_entry *entry;
      index = node_at_order(i);
      entry = ledger_find(group, index);
      if (entry == NULL || entry->state != LEDGER_PENDING)
        {
          continue;
        }

      rc = bring_up(index, entry, group);
      if (rc.code != OS_OK)
        {
          break;
        }

      increment_ref(index, entry->use);
      entry->state = LEDGER_ACQUIRED;
    }

  if (rc.code == OS_OK)
    {
      resource_lock_nofail();
      fault->used = false;
      clear_work_graph();
      g_busy = false;
      nxmutex_unlock(&g_lock);
      return result(OS_OK);
    }

boot_failure:
  fault->cause = rc;
  fault->rollback_error = reverse_release(group, false);
  if (group_has_remainder(group))
    {
      struct ledger_entry *fault_rows = fault->ledger.entries;
      fault->ledger = *group;
      fault->ledger.entries = fault_rows;
      memcpy(fault_rows, group->entries,
             group->entry_count * sizeof(*fault_rows));
    }
  else
    {
      fault->used = false;
    }

  resource_lock_nofail();
  memset(group, 0, sizeof(*group));
  if (!fault->ledger.used)
    {
      fault->used = false;
    }

  clear_work_graph();
  g_busy = false;
  nxmutex_unlock(&g_lock);
  return rc;
}

os_result os_typed_resource_boot_prepare_clock_ancestors(
    os_typed_publication_stage *stage)
{
  return boot_run(stage, true, OS_BOOT_STAGE_CORE_CLOCKS);
}

os_result os_typed_resource_boot_execute(os_typed_publication_stage *stage)
{
  return boot_run(stage, false, OS_BOOT_STAGE_EXTERNAL_MEMORY);
}

os_result os_typed_resource_boot_execute_devices(
    os_typed_publication_stage *stage)
{
  if (stage == NULL || os_typed_publication_stage_kind(stage) !=
                       OS_TYPED_PUBLICATION_BOOT_READY)
    {
      return result(OS_INVALID_CONTEXT);
    }
  return boot_run(stage, false, OS_BOOT_STAGE_DEVICES);
}

os_result os_typed_resource_boot_reset_pulse(
    os_typed_publication_stage *stage, os_resource_key reset_key,
    const os_fmc_target_desc *targets, uint32_t target_count)
{
  const struct os_resource_graph_view *graph;
  struct os_resource_group *group = NULL;
  struct ledger_entry *entry;
  os_platform_report *report;
  os_platform_report_view actual;
  os_epoch epoch;
  os_result rc;
  uint32_t i;
  int index;

  if (stage == NULL || reset_key.kind != OS_RESOURCE_RESET ||
      reset_key.id == 0 || targets == NULL || target_count == 0 ||
      invalid_context() ||
      os_typed_publication_stage_kind(stage) !=
          OS_TYPED_PUBLICATION_BOOT_READY)
    {
      return result(OS_INVALID_ARGUMENT);
    }

  rc = os_typed_publication_stage_graph_readonly(stage, &graph);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  rc = os_platform_report_acquire(&report);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  memset(&actual, 0, sizeof(actual));
  actual.abi.abi_size = sizeof(actual);
  actual.abi.abi_major = 1;
  rc = os_platform_report_get_view(report, &actual, &epoch);
  if (rc.code == OS_OK)
    {
      uint32_t target_index;
      for (target_index = 0; target_index < target_count; target_index++)
        {
          bool found = false;
          if (targets[target_index].backing_id == 0)
            {
              rc = result(OS_CONFIG_CONFLICT);
              break;
            }

          for (i = 0; i < actual.region_count; i++)
            {
              if (actual.regions[i].id == targets[target_index].backing_id)
                {
                  found = true;
                  if (actual.regions[i].readiness != OS_MEMORY_NOT_READY ||
                      actual.regions[i].allocator_eligible != 0)
                    {
                      rc = result(OS_BUSY);
                    }

                  break;
                }
            }

          if (!found)
            {
              rc = result(OS_CONFIG_CONFLICT);
            }

          if (rc.code != OS_OK)
            {
              break;
            }
        }
    }

  if (os_platform_report_release(report).code != OS_OK)
    {
      PANIC();
    }

  if (rc.code != OS_OK)
    {
      return rc;
    }

  resource_lock_nofail();
  if (g_busy || g_stage_busy)
    {
      nxmutex_unlock(&g_lock);
      return result(OS_BUSY);
    }

  g_busy = true;
  rc = load_work_graph_view(graph, NULL, true);
  if (rc.code != OS_OK)
    {
      clear_work_graph();
      g_busy = false;
      nxmutex_unlock(&g_lock);
      return rc;
    }

  index = find_node(reset_key);
  if (index < 0 || !g_nodes[index].spec.enabled ||
      g_nodes[index].entity == NULL)
    {
      rc = result(OS_CONFIG_CONFLICT);
      goto pulse_unlock;
    }

  for (i = 0; i < OS_CFG_RESOURCES_GROUPS; i++)
    {
      if (g_groups[i].used && g_groups[i].boot_private &&
          g_groups[i].staged_graph == graph)
        {
          group = &g_groups[i];
          break;
        }
    }

  entry = group == NULL ? NULL : ledger_find(group, (uint32_t)index);
  if (entry == NULL || entry->state != LEDGER_ACQUIRED ||
      g_nodes[index].entity->run_refs != 1 ||
      g_nodes[index].entity->retention_refs != 0 ||
      group->frame != NULL)
    {
      rc = result(OS_BUSY);
      goto pulse_unlock;
    }

  nxmutex_unlock(&g_lock);
  transaction_begin((uint32_t)index, OS_RESOURCE_TX_BOOT_PULSE);
  rc = os_typed_reset_boot_pulse(g_nodes[index].provider,
      g_nodes[index].spec.snapshot, reset_key, &g_transaction);
  transaction_end();
  if (rc.code == OS_OK)
    {
      rc = observe_ready((uint32_t)index);
    }

  resource_lock_nofail();
  if (rc.code != OS_OK)
    {
      entry->retained = true;
      retain_ancestors(group, (uint32_t)index);
      rc.flags |= OS_RESULT_CONTEXT_RETAINED;
    }

pulse_unlock:
  clear_work_graph();
  g_busy = false;
  nxmutex_unlock(&g_lock);
  return rc;
}

os_result os_typed_resource_boot_fmc_scope_begin(
    os_typed_publication_stage *stage,
    os_registry_epoch_transition *transition, os_epoch source_epoch)
{
  const struct os_resource_graph_view *graph;
  os_typed_publication_frame *source;
  uint32_t i;
  bool found = false;
  os_result rc;

  if (stage == NULL || transition == NULL || source_epoch == 0 ||
      invalid_context() ||
      os_typed_publication_stage_kind(stage) !=
          OS_TYPED_PUBLICATION_BOOT_READY)
    {
      return result(OS_INVALID_ARGUMENT);
    }

  rc = os_typed_publication_stage_graph_readonly(stage, &graph);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  rc = os_typed_publication_stage_source_validate(stage, transition,
                                                   source_epoch);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  rc = os_typed_publication_acquire(&source);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  if (!os_typed_publication_is_active(source) ||
      os_typed_publication_epoch(source) != source_epoch ||
      os_typed_publication_snapshot(source) != graph->snapshot)
    {
      resource_frame_release_nofail(source);
      return result(OS_CONFIG_CONFLICT);
    }

  resource_lock_nofail();
  if (g_busy || g_stage_busy || g_boot_fmc_stage != NULL)
    {
      nxmutex_unlock(&g_lock);
      resource_frame_release_nofail(source);
      return result(OS_BUSY);
    }

  for (i = 0; i < OS_CFG_RESOURCES_GROUPS; i++)
    {
      if (g_groups[i].used && g_groups[i].boot_private &&
          g_groups[i].staged_graph == graph && g_groups[i].frame == NULL)
        {
          found = true;
          break;
        }
    }

  if (found)
    {
      g_boot_fmc_stage = stage;
      g_boot_fmc_source = source;
      g_boot_fmc_graph = graph;
      g_boot_fmc_epoch = source_epoch;
    }

  nxmutex_unlock(&g_lock);
  if (!found)
    {
      resource_frame_release_nofail(source);
      return result(OS_UNAVAILABLE);
    }

  return result(OS_OK);
}

void os_typed_resource_boot_fmc_scope_end(void)
{
  os_typed_publication_frame *source;
  resource_lock_nofail();
  source = g_boot_fmc_source;
  if (g_boot_fmc_stage == NULL || source == NULL || g_busy)
    {
      nxmutex_unlock(&g_lock);
      PANIC();
    }

  g_boot_fmc_stage = NULL;
  g_boot_fmc_source = NULL;
  g_boot_fmc_graph = NULL;
  g_boot_fmc_epoch = 0;
  nxmutex_unlock(&g_lock);
  resource_frame_release_nofail(source);
}

os_result os_typed_resource_boot_fmc_provider_ready(
    os_resource_key key, os_epoch source_epoch)
{
  const struct os_resource_graph_view *graph;
  struct os_resource_group *group = NULL;
  struct ledger_entry *entry;
  os_result rc;
  uint32_t i;
  int index;

  if (key.kind == 0 || key.id == 0 || source_epoch == 0 ||
      invalid_context())
    {
      return result(OS_INVALID_ARGUMENT);
    }

  resource_lock_nofail();
  if (g_boot_fmc_stage == NULL)
    {
      nxmutex_unlock(&g_lock);
      return result(OS_INVALID_CONTEXT);
    }

  if (g_busy || g_stage_busy || g_boot_fmc_source == NULL ||
      g_boot_fmc_epoch != source_epoch)
    {
      nxmutex_unlock(&g_lock);
      return result(OS_BUSY);
    }

  /* The stage cannot retire while its sole callback scope is held. */
  graph = g_boot_fmc_graph;
  group = NULL;
  for (i = 0; i < OS_CFG_RESOURCES_GROUPS; i++)
    {
      if (g_groups[i].used && g_groups[i].boot_private &&
          g_groups[i].staged_graph == graph &&
          g_groups[i].frame == NULL)
        {
          group = &g_groups[i];
          break;
        }
    }

  if (group == NULL || graph == NULL)
    {
      nxmutex_unlock(&g_lock);
      return result(OS_UNAVAILABLE);
    }

  g_busy = true;
  rc = load_work_graph_view(graph, NULL, true);
  if (rc.code != OS_OK)
    {
      goto fmc_ready_unlock;
    }

  index = find_node(key);
  if (index < 0 || !g_nodes[index].spec.enabled)
    {
      rc = result(OS_CONFIG_CONFLICT);
      goto fmc_ready_unlock;
    }

  entry = ledger_find(group, (uint32_t)index);
  if (entry == NULL || entry->state != LEDGER_ACQUIRED ||
      entry->use != OS_RESOURCE_USE_RUN || entry->retained ||
      g_nodes[index].entity == NULL ||
      g_nodes[index].entity->run_refs == 0)
    {
      rc = result(OS_UNAVAILABLE);
      goto fmc_ready_unlock;
    }

  nxmutex_unlock(&g_lock);
  rc = observe_ready((uint32_t)index);
  resource_lock_nofail();

fmc_ready_unlock:
  clear_work_graph();
  g_busy = false;
  nxmutex_unlock(&g_lock);
  return rc;
}

os_result os_typed_resource_boot_verify(os_typed_publication_stage *stage)
{
  const struct os_resource_graph_view *graph;
  const os_platform_boot_action *actions;
  uint32_t action_count;
  uint32_t kind;
  uint32_t i;
  int index;
  os_result rc;
  if (stage == NULL || invalid_context())
    {
      return result(stage == NULL ? OS_INVALID_ARGUMENT :
                    OS_INVALID_CONTEXT);
    }

  kind = os_typed_publication_stage_kind(stage);
  if (kind != OS_TYPED_PUBLICATION_BOOT_ONLY &&
      kind != OS_TYPED_PUBLICATION_BOOT_READY)
    {
      return result(OS_INVALID_CONTEXT);
    }

  rc = os_typed_publication_stage_graph_readonly(stage, &graph);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  rc = os_typed_config_snapshot_boot_actions(graph->snapshot, &actions,
                                              &action_count);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  resource_lock_nofail();
  if (g_busy || g_stage_busy)
    {
      nxmutex_unlock(&g_lock);
      return result(OS_BUSY);
    }

  g_busy = true;
  rc = load_work_graph_view(graph, NULL, true);
  nxmutex_unlock(&g_lock);
  if (rc.code != OS_OK)
    {
      resource_lock_nofail();
      clear_work_graph();
      g_busy = false;
      nxmutex_unlock(&g_lock);
      return rc;
    }

  for (i = 0; i < action_count; i++)
    {
      if ((!boot_action_in_stage(kind, actions[i].stage,
                                 OS_BOOT_STAGE_EXTERNAL_MEMORY) &&
           !boot_action_in_stage(kind, actions[i].stage,
                                 OS_BOOT_STAGE_DEVICES)) ||
          actions[i].operation != OS_BOOT_OPERATION_VERIFY_READY)
        {
          continue;
        }

      index = find_node(actions[i].provider);
      if (index < 0 || !g_nodes[index].spec.enabled)
        {
          rc = result(OS_CONFIG_CONFLICT);
          break;
        }

      rc = observe_ready((uint32_t)index);
      if (rc.code != OS_OK)
        {
          break;
        }
    }

  resource_lock_nofail();
  clear_work_graph();
  g_busy = false;
  nxmutex_unlock(&g_lock);
  return rc;
}

os_result os_typed_resource_boot_adopt_preflight(
    os_typed_publication_stage *stage)
{
  const struct os_resource_graph_view *graph;
  os_result rc;
  uint32_t i;
  rc = os_typed_publication_stage_graph_readonly(stage, &graph);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  resource_lock_nofail();
  if (g_busy)
    {
      nxmutex_unlock(&g_lock);
      return result(OS_BUSY);
    }

  for (i = 0; i < OS_CFG_RESOURCES_GROUPS; i++)
    {
      uint32_t j;
      if (!g_groups[i].used || !g_groups[i].boot_private ||
          g_groups[i].staged_graph != graph || g_groups[i].frame != NULL)
        {
          continue;
        }

      for (j = 0; j < g_groups[i].entry_count; j++)
        {
          if (g_groups[i].entries[j].state != LEDGER_ACQUIRED ||
              g_groups[i].entries[j].retained)
            {
              nxmutex_unlock(&g_lock);
              return result(OS_BUSY);
            }
        }
    }

  for (i = 0; i < OS_CFG_RESOURCES_FAULT_RECORDS; i++)
    {
      if (g_faults[i].used &&
          g_faults[i].ledger.staged_graph == graph &&
          g_faults[i].ledger.frame == NULL)
        {
          nxmutex_unlock(&g_lock);
          return result(OS_BUSY);
        }
    }

  nxmutex_unlock(&g_lock);
  return result(OS_OK);
}

os_result os_typed_resource_boot_abort_preflight(
    os_typed_publication_stage *stage)
{
  const struct os_resource_graph_view *graph;
  os_result rc;
  uint32_t i;
  rc = os_typed_publication_stage_graph_readonly(stage, &graph);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  resource_lock_nofail();
  if (g_busy)
    {
      nxmutex_unlock(&g_lock);
      return result(OS_BUSY);
    }

  for (i = 0; i < OS_CFG_RESOURCES_GROUPS; i++)
    {
      if (g_groups[i].used && g_groups[i].boot_private &&
          g_groups[i].staged_graph == graph)
        {
          nxmutex_unlock(&g_lock);
          return result(OS_BUSY);
        }
    }

  for (i = 0; i < OS_CFG_RESOURCES_FAULT_RECORDS; i++)
    {
      if (g_faults[i].used &&
          g_faults[i].ledger.staged_graph == graph)
        {
          nxmutex_unlock(&g_lock);
          return result(OS_BUSY);
        }
    }

  nxmutex_unlock(&g_lock);
  return result(OS_OK);
}

void os_typed_resource_boot_adopt(os_typed_publication_frame *frame)
{
  const struct os_resource_graph_view *graph =
      os_typed_publication_graph(frame);
  uint32_t i;
  if (frame == NULL || graph == NULL ||
      graph->lifecycle != OS_RESOURCE_GRAPH_PUBLISHED)
    {
      PANIC();
    }

  for (i = 0; i < OS_CFG_RESOURCES_GROUPS; i++)
    {
      resource_lock_nofail();
      bool match = g_groups[i].used && g_groups[i].boot_private &&
                   g_groups[i].staged_graph == graph &&
                   g_groups[i].frame == NULL;
      nxmutex_unlock(&g_lock);
      if (match)
        {
          if (os_typed_publication_retain(frame).code != OS_OK)
            {
              PANIC();
            }

          resource_lock_nofail();
          g_groups[i].frame = frame;
          nxmutex_unlock(&g_lock);
        }
    }
}

os_result os_typed_resource_boot_undo(os_typed_publication_stage *stage)
{
  const struct os_resource_graph_view *graph;
  struct os_resource_group *group = NULL;
  os_result rc;
  uint32_t i;
  rc = os_typed_publication_stage_graph_readonly(stage, &graph);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  resource_lock_nofail();
  if (g_busy)
    {
      nxmutex_unlock(&g_lock);
      return result(OS_BUSY);
    }

  for (i = 0; i < OS_CFG_RESOURCES_GROUPS; i++)
    {
      if (g_groups[i].used && g_groups[i].boot_private &&
          g_groups[i].staged_graph == graph && g_groups[i].frame == NULL)
        {
          group = &g_groups[i];
          break;
        }
    }

  if (group == NULL)
    {
      nxmutex_unlock(&g_lock);
      return result(OS_NOT_FOUND);
    }

  g_busy = true;
  rc = load_work_graph_view(graph, NULL, true);
  nxmutex_unlock(&g_lock);
  if (rc.code == OS_OK)
    {
      rc = reverse_release(group, true);
    }

  resource_lock_nofail();
  if (rc.code == OS_OK)
    {
      memset(group, 0, sizeof(*group));
    }

  clear_work_graph();
  g_busy = false;
  nxmutex_unlock(&g_lock);
  return rc;
}
