/* Compare only facts an old pinned Device can still execute against. */
#include "resource_internal.h"
#include "memory_internal.h"
#include "../config/internal.h"
#include "../core/publication_internal.h"

#include <nuttx/typed/memory.h>
#include <nuttx/typed/platform.h>
#include <nuttx/mutex.h>
#include <generated/typed/product_profile.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>

#define RESULT(c) ((os_result){(c), OS_DOMAIN_PLATFORM, 0, 0})
#define NONZERO(n) ((n) == 0 ? 1 : (n))

/* Bounded one-call reachability scratch, never a second published graph. */
static mutex_t g_projection_lock = NXMUTEX_INITIALIZER;
static bool g_projection_mark[NONZERO(OS_CFG_RESOURCES_NODES)];

static bool same_key(os_resource_key a, os_resource_key b)
{
  return a.kind == b.kind && a.id == b.id;
}

static int graph_node(const struct os_resource_graph_view *graph,
                       os_resource_key key)
{
  uint32_t i;
  for (i = 0; i < graph->node_count; i++)
    {
      if (same_key(graph->nodes[i].key, key))
        {
          return (int)i;
        }
    }

  return -1;
}

static bool edge_in(const struct os_resource_graph_view *graph,
                    os_resource_key child, os_resource_key parent,
                    uint32_t constraint)
{
  uint32_t i;
  for (i = 0; i < graph->edge_count; i++)
    {
      const struct os_resource_graph_edge_view *edge = &graph->edges[i];
      if (same_key(graph->nodes[edge->child].key, child) &&
          same_key(graph->nodes[edge->parent].key, parent) &&
          edge->constraint_index == constraint)
        {
          return true;
        }
    }

  return false;
}

static os_result ancestor_projection_equal(
    const os_typed_publication_frame *old_frame,
    const struct os_resource_graph_view *new_graph,
    const os_platform_snapshot *new_snapshot,
    os_device_id device_id, bool *equal)
{
  const struct os_resource_graph_view *old_graph =
      os_typed_publication_graph(old_frame);
  const os_platform_resource_ref *refs;
  const os_platform_snapshot *old_snapshot =
      os_typed_publication_snapshot(old_frame);
  os_result rc;
  uint32_t ref_count;
  uint32_t i;
  bool changed;
  int locked;

  *equal = false;
  if (old_graph == NULL || new_graph == NULL ||
      old_graph->lifecycle != OS_RESOURCE_GRAPH_PUBLISHED ||
      (new_graph->lifecycle != OS_RESOURCE_GRAPH_PUBLISHED &&
       new_graph->lifecycle != OS_RESOURCE_GRAPH_STAGED) ||
      old_graph->node_count > OS_CFG_RESOURCES_NODES ||
      new_graph->node_count > OS_CFG_RESOURCES_NODES ||
      old_graph->edge_count > OS_CFG_RESOURCES_EDGES ||
      new_graph->edge_count > OS_CFG_RESOURCES_EDGES)
    {
      return RESULT(OS_CONFIG_CONFLICT);
    }

  rc = os_typed_config_snapshot_resource_refs(old_snapshot, &refs,
                                               &ref_count);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  do
    {
      locked = nxmutex_lock(&g_projection_lock);
    }
  while (locked == -EINTR);
  if (locked < 0)
    {
      return RESULT(OS_BUSY);
    }

  memset(g_projection_mark, 0, sizeof(g_projection_mark));
  for (i = 0; i < ref_count; i++)
    {
      os_resource_key key;
      int index;
      if (refs[i].device_id != device_id)
        {
          continue;
        }

      key.kind = refs[i].kind;
      key.id = refs[i].resource_id;
      index = graph_node(old_graph, key);
      if (index < 0)
        {
          goto different;
        }

      g_projection_mark[index] = true;
    }

  do
    {
      changed = false;
      for (i = 0; i < old_graph->edge_count; i++)
        {
          const struct os_resource_graph_edge_view *edge =
              &old_graph->edges[i];
          if (g_projection_mark[edge->child] &&
              !g_projection_mark[edge->parent])
            {
              g_projection_mark[edge->parent] = true;
              changed = true;
            }
        }
    }
  while (changed);

  for (i = 0; i < old_graph->node_count; i++)
    {
      int peer;
      bool same;
      if (!g_projection_mark[i])
        {
          continue;
        }

      peer = graph_node(new_graph, old_graph->nodes[i].key);
      if (peer < 0 ||
          old_graph->nodes[i].flags != new_graph->nodes[peer].flags)
        {
          goto different;
        }

      rc = os_typed_config_resource_semantic_equal(old_snapshot,
          new_snapshot, old_graph->nodes[i].key.kind,
          old_graph->nodes[i].key.id, &same);
      if (rc.code != OS_OK)
        {
          nxmutex_unlock(&g_projection_lock);
          return rc;
        }

      if (!same)
        {
          goto different;
        }
    }

  for (i = 0; i < old_graph->edge_count; i++)
    {
      const struct os_resource_graph_edge_view *edge =
          &old_graph->edges[i];
      if (g_projection_mark[edge->child] &&
          !edge_in(new_graph, old_graph->nodes[edge->child].key,
                   old_graph->nodes[edge->parent].key,
                   edge->constraint_index))
        {
          goto different;
        }
    }

  for (i = 0; i < new_graph->edge_count; i++)
    {
      const struct os_resource_graph_edge_view *edge =
          &new_graph->edges[i];
      int old_child = graph_node(old_graph,
                                 new_graph->nodes[edge->child].key);
      if (old_child >= 0 && g_projection_mark[old_child] &&
          !edge_in(old_graph, new_graph->nodes[edge->child].key,
                   new_graph->nodes[edge->parent].key,
                   edge->constraint_index))
        {
          goto different;
        }
    }

  *equal = true;
different:
  nxmutex_unlock(&g_projection_lock);
  return RESULT(OS_OK);
}

static const os_platform_device *device_for(
    const os_platform_device *rows, uint32_t count, os_device_id id)
{
  uint32_t i;
  for (i = 0; i < count; i++)
    {
      if (rows[i].device_id == id)
        {
          return &rows[i];
        }
    }

  return NULL;
}

static const os_transport_path_desc *path_for(
    const os_platform_report_view *report, os_transport_path_id id)
{
  uint32_t i;
  for (i = 0; i < report->path_count; i++)
    {
      if (report->paths[i].id == id)
        {
          return &report->paths[i];
        }
    }

  return NULL;
}

static bool cpu_master(const os_platform_report_view *report,
                       os_master_id id)
{
  uint32_t i;
  for (i = 0; i < report->master_count; i++)
    {
      if (report->masters[i].id == id)
        {
          return report->masters[i].kind == OS_MASTER_CPU;
        }
    }

  return false;
}

static bool selected_master(const os_platform_report_view *report,
                            const os_transport_policy_options *policy,
                            os_master_id id)
{
  const os_transport_policy_entry *entries;
  uint32_t i;
  if (policy == NULL)
    {
      return false;
    }

  entries = (const os_transport_policy_entry *)
      ((const uint8_t *)policy + policy->entries_offset);
  for (i = 0; i < policy->entries_count; i++)
    {
      const os_transport_path_desc *path =
          path_for(report, entries[i].path_id);
      if (path != NULL && path->master_id == id)
        {
          return true;
        }
    }

  return false;
}

static os_result device_projection_compatible_against(
    const os_typed_publication_frame *old_frame,
    const os_platform_snapshot *new_snapshot,
    const os_platform_report *new_report,
    const struct os_resource_graph_view *new_graph,
    os_device_id device_id, bool *compatible)
{
  const os_platform_snapshot *old_snapshot;
  const os_platform_report *old_report;
  const os_platform_report_view *old_view;
  const os_platform_report_view *new_view;
  const os_platform_resource *resources;
  const os_platform_dependency *dependencies;
  const os_platform_device *devices;
  const os_platform_device *device;
  const os_transport_policy_options *old_policy = NULL;
  const os_transport_policy_options *new_policy = NULL;
  const os_transport_policy_entry *old_entries;
  const os_transport_policy_entry *new_entries;
  uint32_t resource_count;
  uint32_t dependency_count;
  uint32_t device_count;
  uint32_t i;
  bool same;
  bool full_report_same;
  os_result rc;
  os_result old_policy_rc;
  os_result new_policy_rc;

  if (old_frame == NULL || new_snapshot == NULL || new_report == NULL ||
      new_graph == NULL || device_id == 0 || compatible == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  *compatible = false;
  old_snapshot = os_typed_publication_snapshot(old_frame);
  old_report = os_typed_publication_report(old_frame);
  if (old_snapshot == NULL || new_snapshot == NULL ||
      old_report == NULL || new_report == NULL)
    {
      return RESULT(OS_UNAVAILABLE);
    }

  rc = os_typed_config_device_semantic_equal(old_snapshot, new_snapshot,
                                              device_id, &same);
  if (rc.code != OS_OK || !same)
    {
      return rc;
    }

  rc = ancestor_projection_equal(old_frame, new_graph, new_snapshot,
                                 device_id, &same);
  if (rc.code != OS_OK || !same)
    {
      return rc;
    }

  full_report_same = os_typed_report_content_equal(old_report, new_report);

  rc = os_typed_config_snapshot_tables(old_snapshot, &resources,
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
  device = device_for(devices, device_count, device_id);
  if (device == NULL)
    {
      return RESULT(OS_CONFIG_CONFLICT);
    }

  rc = os_typed_report_view_borrow(old_report, &old_view);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  rc = os_typed_report_view_borrow(new_report, &new_view);
  if (rc.code != OS_OK)
    {
      return rc;
    }

  old_policy_rc = os_typed_snapshot_transport_policy_get(old_snapshot,
      device->descriptor_id, &old_policy);
  new_policy_rc = os_typed_snapshot_transport_policy_get(new_snapshot,
      device->descriptor_id, &new_policy);
  if (old_policy_rc.code == OS_NOT_FOUND &&
      new_policy_rc.code == OS_NOT_FOUND)
    {
      old_policy = NULL;
      new_policy = NULL;
    }
  else if (old_policy_rc.code == OS_NOT_FOUND ||
           new_policy_rc.code == OS_NOT_FOUND)
    {
      return RESULT(OS_OK);
    }
  else if (old_policy_rc.code != OS_OK || new_policy_rc.code != OS_OK)
    {
      return old_policy_rc.code != OS_OK ? old_policy_rc : new_policy_rc;
    }

  if ((old_policy == NULL) != (new_policy == NULL) ||
      (old_policy != NULL &&
       old_policy->entries_count != new_policy->entries_count))
    {
      return RESULT(OS_OK);
    }

  if (old_policy != NULL)
    {
      old_entries = (const os_transport_policy_entry *)
          ((const uint8_t *)old_policy + old_policy->entries_offset);
      new_entries = (const os_transport_policy_entry *)
          ((const uint8_t *)new_policy + new_policy->entries_offset);
      for (i = 0; i < old_policy->entries_count; i++)
        {
          const os_transport_policy_entry *a = &old_entries[i];
          const os_transport_policy_entry *b = &new_entries[i];
          if (a->operation_class != b->operation_class ||
              a->direction != b->direction || a->mode != b->mode ||
              a->path_id != b->path_id ||
              a->allow_bounce != b->allow_bounce ||
              a->reserved != b->reserved ||
              (a->path_id != 0 &&
               !os_typed_report_path_equal(old_report, new_report,
                                           a->path_id)))
            {
              return RESULT(OS_OK);
            }
        }
    }

  if (full_report_same)
    {
      *compatible = true;
      return RESULT(OS_OK);
    }

  /* Preserve every old CPU-visible backing and every old selected DMA
   * master's backing. New unrelated backing rows are allowed. */
  for (i = 0; i < old_view->view_count; i++)
    {
      const os_master_address_view *view = &old_view->views[i];
      if ((cpu_master(old_view, view->master_id) ||
           selected_master(old_view, old_policy, view->master_id)) &&
          !os_typed_report_backing_equal(old_report, new_report,
                                          view->backing_id))
        {
          return RESULT(OS_OK);
        }
    }

  *compatible = true;
  return RESULT(OS_OK);
}

os_result os_typed_platform_device_projection_compatible(
    const os_typed_publication_frame *old_frame,
    const os_typed_publication_frame *new_frame,
    os_device_id device_id, bool *compatible)
{
  if (new_frame == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  return device_projection_compatible_against(old_frame,
      os_typed_publication_snapshot(new_frame),
      os_typed_publication_report(new_frame),
      os_typed_publication_graph(new_frame), device_id, compatible);
}

os_result os_typed_platform_device_stage_projection_compatible(
    const os_typed_publication_frame *old_frame,
    os_typed_publication_stage *stage,
    const os_platform_report *candidate_report,
    os_device_id device_id, bool *compatible)
{
  const struct os_resource_graph_view *graph;
  os_epoch epoch;
  os_result rc;

  if (old_frame == NULL || stage == NULL || candidate_report == NULL ||
      device_id == 0 ||
      compatible == NULL)
    {
      return RESULT(OS_INVALID_ARGUMENT);
    }

  *compatible = false;
  rc = os_typed_publication_stage_graph_readonly(stage, &graph);
  if (rc.code != OS_OK || graph == NULL ||
      graph->lifecycle != OS_RESOURCE_GRAPH_STAGED || graph->epoch != 0)
    {
      return rc.code == OS_OK ? RESULT(OS_UNAVAILABLE) : rc;
    }

  rc = os_typed_report_epoch(candidate_report, &epoch);
  if (rc.code != OS_OK || epoch != 0)
    {
      return rc.code == OS_OK ? RESULT(OS_CONFIG_CONFLICT) : rc;
    }

  return device_projection_compatible_against(old_frame,
      graph->snapshot, candidate_report, graph, device_id, compatible);
}
