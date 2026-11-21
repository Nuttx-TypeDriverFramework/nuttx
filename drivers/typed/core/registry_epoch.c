#include "session_private.h"
#include "registry_epoch.h"
#include "publication_internal.h"
#include <generated/typed/product_source_extension.h>
#include "registry_epoch_layout.h"
#include "console_admission.h"
#include "service_private.h"
#include "../config/internal.h"
#include "../platform/memory_internal.h"
#include "../platform/resource_internal.h"
#include "../../../fs/inode/fs_typed_namespace.h"

#include <string.h>
#include <errno.h>
#include <nuttx/irq.h>
#include <nuttx/spinlock.h>
#include <generated/typed/product_profile.h>

#define TYPED_DEVICE_SLOTS (OS_CFG_CORE_STATIC_DEVICES + \
                            OS_CFG_CORE_DYNAMIC_DEVICES)

_Static_assert(OS_CFG_PLATFORM_PUBLICATION_FRAMES >= 1,
               "publication requires an active frame slot");
_Static_assert(OS_CFG_PLATFORM_REPORTS >= OS_CFG_PLATFORM_PUBLICATION_FRAMES,
               "every publication frame owns a distinct report slot");

static struct os_typed_publication_frame
    g_publication_frames[OS_CFG_PLATFORM_PUBLICATION_FRAMES];
static struct os_registry_epoch_transition g_transition;
#if OS_CFG_RESOURCES_NODES > 0
static bool g_transition_source_changed[OS_CFG_RESOURCES_NODES];
static bool g_transition_candidate_changed[OS_CFG_RESOURCES_NODES];
#endif
#if TYPED_DEVICE_SLOTS > 0
static os_device_id g_transition_affected[TYPED_DEVICE_SLOTS];
static struct typed_publication_device
    g_publication_devices[OS_CFG_PLATFORM_PUBLICATION_FRAMES]
        [TYPED_DEVICE_SLOTS];
static struct typed_publication_device_runtime
    g_publication_runtime[OS_CFG_PLATFORM_PUBLICATION_FRAMES]
        [TYPED_DEVICE_SLOTS];
#endif
#if OS_CFG_CORE_PUBLISHED_PATHS > 0
static struct typed_publication_path
    g_publication_paths[OS_CFG_PLATFORM_PUBLICATION_FRAMES]
        [OS_CFG_CORE_PUBLISHED_PATHS];
static const char *
    g_publication_claim_paths[OS_CFG_PLATFORM_PUBLICATION_FRAMES]
        [OS_CFG_CORE_PUBLISHED_PATHS];
#endif
#if OS_CFG_RESOURCES_NODES > 0
static struct os_resource_graph_node_view
    g_publication_graph_nodes[OS_CFG_PLATFORM_PUBLICATION_FRAMES]
        [OS_CFG_RESOURCES_NODES];
#endif
#if OS_CFG_RESOURCES_EDGES > 0
static struct os_resource_graph_edge_view
    g_publication_graph_edges[OS_CFG_PLATFORM_PUBLICATION_FRAMES]
        [OS_CFG_RESOURCES_EDGES];
#endif
static struct os_typed_publication_stage g_publication_stage;
static struct os_typed_publication_frame *g_publication_active;
static struct os_typed_publication_frame *g_publication_build;
static struct os_typed_publication_frame *g_publication_registration;
static os_epoch g_publication_last_epoch;
static os_result g_publication_retire_error;
static spinlock_t g_publication_lock = SP_UNLOCKED;
static bool typed_publication_slot(const os_typed_publication_frame *frame);
extern void bsp_typed_fatal_memory_loss(os_backing_id backing_id,
    os_epoch epoch, uint32_t reason) __attribute__((weak, noreturn));

void os_typed_publication_fail_irreversible(os_typed_publication_stage *stage,
                                             os_backing_id backing_id,
                                             uint32_t reason)
{
  os_epoch epoch = stage == NULL ? 0 : stage->reserved_epoch;
  /* The target's naked entry switches to its verified internal stack before
   * touching any potentially external caller state. Seal checks presence. */
  if (bsp_typed_fatal_memory_loss != NULL)
    {
      bsp_typed_fatal_memory_loss(backing_id, epoch, reason);
    }

  __builtin_trap();
  for (;;)
    {
    }
}

static os_result typed_publication_stage_error(
    os_typed_publication_stage *stage, os_result error, uint32_t reason)
{
  if (stage == &g_publication_stage && stage->used && stage->sealed)
    {
      os_typed_publication_fail_irreversible(stage, 0, reason);
    }

  return error;
}

os_result os_typed_publication_stage_session_compatible(
    const os_typed_publication_stage *stage,
    struct os_session_core *session,
    const os_platform_report *candidate_report)
{
  if (stage == NULL || session == NULL || candidate_report == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  /* shortcut: live-session switch compatibility is deferred to its node. */
  return os_typed_result(OS_UNSUPPORTED);
}

static void typed_publication_assign_storage(os_typed_publication_frame *frame,
                                             uint32_t index)
{
  (void)index;
#if TYPED_DEVICE_SLOTS > 0
  frame->devices = g_publication_devices[index];
  frame->runtime = g_publication_runtime[index];
#else
  frame->devices = NULL;
  frame->runtime = NULL;
#endif
#if OS_CFG_CORE_PUBLISHED_PATHS > 0
  frame->paths = g_publication_paths[index];
  frame->claim_paths = g_publication_claim_paths[index];
#else
  frame->paths = NULL;
  frame->claim_paths = NULL;
#endif
#if OS_CFG_RESOURCES_NODES > 0
  frame->graph_node_view = g_publication_graph_nodes[index];
#else
  frame->graph_node_view = NULL;
#endif
#if OS_CFG_RESOURCES_EDGES > 0
  frame->graph_edge_view = g_publication_graph_edges[index];
#else
  frame->graph_edge_view = NULL;
#endif
}

static os_result typed_metadata_open(void *context,
    struct os_session_core *session, const os_device_open_options *options)
{
  (void)context;
  (void)session;
  return os_typed_result((options->flags & OS_OPEN_CONFIG_OWNER) != 0 ?
                         OS_TYPE_MISMATCH : OS_OK);
}

static os_result typed_metadata_stop(void *context, os_request_id request_id)
{
  (void)context;
  (void)request_id;
  return os_typed_result(OS_TYPE_MISMATCH);
}

static os_result typed_metadata_close(void *context,
                                      struct os_session_core *session)
{
  (void)context;
  (void)session;
  return os_typed_result(OS_OK);
}

static const struct os_compiled_interface_template_index *
typed_compiled_template(os_family_id family, uint32_t binding,
                        uint32_t role)
{
  const struct os_compiled_interface_template_index *indices;
  const struct os_compiled_interface_template_index *found = NULL;
  uint32_t count;
  uint32_t i;

  indices = os_typed_product_interface_template_indices(&count);
  for (i = 0; i < count; i++)
    {
      if (indices[i].primary_family_id == family &&
          indices[i].primary_binding_id == binding &&
          indices[i].primary_role == role)
        {
          if (found != NULL)
            {
              return NULL;
            }

          found = &indices[i];
        }
    }

  return found;
}

os_result os_typed_publication_register_instance(
    const os_platform_snapshot *snapshot,
    const struct os_typed_registry_instance *instance)
{
  const os_platform_device *devices;
  const os_platform_resource *resources;
  const os_platform_dependency *dependencies;
  const char *canonical_path;
  const char *const *aliases;
  os_typed_publication_frame *frame;
  os_result result;
  irqstate_t flags;
  uint32_t device_count;
  uint32_t resource_count;
  uint32_t dependency_count;
  uint32_t alias_count;
  uint32_t i;
  uint32_t j;
  uint32_t interface_count;
  uint32_t rom_count;
  const struct os_epoch_interface_entry *interface_entries;
  const struct os_compiled_interface_entry *rom_rows;
  const struct os_compiled_interface_template_index *selected;
  bool metadata;

  if (snapshot == NULL || instance == NULL || instance->device_id == 0 ||
      instance->descriptor_id == 0 || instance->generation == 0 ||
      ((instance->family_id == OS_FAMILY_NONE ||
        instance->binding_id == 0) &&
       !(instance->family_id == OS_FAMILY_NONE &&
         instance->binding_id == 0 && instance->role == 0 &&
         instance->interface_count == 0)) ||
      instance->family_id > OS_FAMILY_CRC ||
      instance->path == NULL ||
      (instance->interface_count != 0 &&
       (instance->interfaces == NULL ||
        instance->template_rows == NULL)) ||
      !os_typed_registry_path_valid(instance->path, false))
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_config_snapshot_tables(snapshot, &resources,
                                            &resource_count, &dependencies,
                                            &dependency_count, &devices,
                                            &device_count);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (device_count > TYPED_DEVICE_SLOTS ||
      resource_count > OS_CFG_RESOURCES_NODES ||
      dependency_count > OS_CFG_RESOURCES_EDGES)
    {
      return os_typed_result(OS_NO_MEMORY);
    }

  (void)dependencies;

  metadata = instance->family_id == OS_FAMILY_NONE;
  if (metadata)
    {
      for (i = 0; i < resource_count; i++)
        {
          if (resources[i].provider_device_id == instance->device_id)
            {
              break;
            }
        }

      if (i == resource_count)
        {
          return os_typed_result(OS_CONFIG_CONFLICT);
        }
    }

  for (i = 0; i < device_count; i++)
    {
      if (devices[i].device_id == instance->device_id)
        {
          break;
        }
    }

  if (i == device_count || !devices[i].enabled ||
      devices[i].descriptor_id != instance->descriptor_id ||
      devices[i].family_id != instance->family_id ||
      devices[i].binding_id != instance->binding_id ||
      devices[i].parent_device_id != instance->parent_device_id)
    {
      return os_typed_result(OS_CONFIG_CONFLICT);
    }

  result = os_typed_config_snapshot_interfaces_get(snapshot,
      instance->descriptor_id, &interface_entries, &interface_count,
      &rom_rows, &rom_count);
  if (result.code != OS_OK ||
      interface_entries != instance->interfaces ||
      rom_rows != instance->template_rows ||
      interface_count != instance->interface_count)
    {
      return result.code != OS_OK ? result :
             os_typed_result(OS_CONFIG_CONFLICT);
    }

  if (instance->family_id == OS_FAMILY_NONE)
    {
      if (interface_count != 0)
        {
          return os_typed_result(OS_CONFIG_CONFLICT);
        }
    }
  else
    {
      selected = typed_compiled_template(instance->family_id,
          instance->binding_id, instance->role);
      if (selected == NULL || selected->first > rom_count ||
          selected->count > rom_count - selected->first ||
          selected->count != interface_count ||
          rom_rows != os_typed_product_interface_entries(NULL))
        {
          return os_typed_result(OS_CONFIG_CONFLICT);
        }

      for (j = 0; j < interface_count; j++)
        {
          const struct os_compiled_interface_entry *row =
              &rom_rows[selected->first + j];
          if (interface_entries[j].template_index != selected->first + j ||
              row->family_id != instance->family_id ||
              row->binding_id != instance->binding_id ||
              row->binding_role != instance->role ||
              row->adapter_module_id != selected->module_id ||
              row->adapter_binding_id != instance->binding_id)
            {
              return os_typed_result(OS_CONFIG_CONFLICT);
            }
        }
    }

  result = os_typed_config_snapshot_string(snapshot, devices[i].path,
                                            &canonical_path);
  if (result.code != OS_OK ||
      strcmp(canonical_path, instance->path) != 0)
    {
      return os_typed_result(OS_CONFIG_CONFLICT);
    }

  result = os_typed_config_snapshot_alias_paths(snapshot,
                                                 instance->device_id,
                                                 &aliases, &alias_count);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (OS_CFG_CORE_PUBLISHED_PATHS == 0 ||
      alias_count >= OS_CFG_CORE_PUBLISHED_PATHS)
    {
      return os_typed_result(OS_NO_MEMORY);
    }

  for (i = 0; i < alias_count; i++)
    {
      if (!os_typed_registry_path_valid(aliases[i], false) ||
          strcmp(aliases[i], canonical_path) == 0)
        {
          return os_typed_result(OS_CONFIG_CONFLICT);
        }
    }

  frame = g_publication_build;
  if (frame == NULL)
    {
      result = os_typed_snapshot_retain(snapshot);
      if (result.code != OS_OK)
        {
          return result;
        }

      flags = spin_lock_irqsave(&g_publication_lock);
      for (i = 0; i < OS_CFG_PLATFORM_PUBLICATION_FRAMES; i++)
        {
          if (!g_publication_frames[i].used)
            {
              frame = &g_publication_frames[i];
              frame->used = true;
              frame->references = 1;
              frame->snapshot = snapshot;
              typed_publication_assign_storage(frame, i);
              g_publication_build = frame;
              break;
            }
        }

      spin_unlock_irqrestore(&g_publication_lock, flags);
      if (frame == NULL)
        {
          os_platform_snapshot_release((os_platform_snapshot *)snapshot);
          return os_typed_result(OS_NO_MEMORY);
        }
    }
  else if (frame->snapshot != snapshot)
    {
      return os_typed_result(OS_BUSY);
    }

  if (frame->device_count == TYPED_DEVICE_SLOTS ||
      frame->path_count > OS_CFG_CORE_PUBLISHED_PATHS - 1 - alias_count)
    {
      return os_typed_result(OS_NO_MEMORY);
    }

  for (i = 0; i < frame->device_count; i++)
    {
      if (frame->devices[i].identity.device_id == instance->device_id ||
          frame->devices[i].identity.descriptor_id ==
              instance->descriptor_id)
        {
          return os_typed_result(OS_CONFIG_CONFLICT);
        }
    }

  for (i = 0; i < frame->path_count; i++)
    {
      if (strcmp(frame->paths[i].path, canonical_path) == 0)
        {
          return os_typed_result(OS_CONFIG_CONFLICT);
        }

      for (j = 0; j < alias_count; j++)
        {
          if (strcmp(frame->paths[i].path, aliases[j]) == 0)
            {
              return os_typed_result(OS_CONFIG_CONFLICT);
            }
        }
    }

  i = frame->device_count++;
  memset(&frame->devices[i], 0, sizeof(frame->devices[i]));
  memset(&frame->runtime[i], 0, sizeof(frame->runtime[i]));
  frame->runtime[i].diagnostics.abi.abi_size =
      sizeof(os_device_diagnostics);
  frame->runtime[i].diagnostics.abi.abi_major = 1;
  frame->runtime[i].diagnostics.device = instance->device_id;
  frame->devices[i].identity = *instance;
  frame->devices[i].identity.epoch = 0;
  frame->devices[i].identity.path = canonical_path;
  frame->devices[i].identity.aliases = aliases;
  frame->devices[i].identity.alias_count = alias_count;
  if (metadata)
    {
      frame->devices[i].backend.descriptor_id = instance->descriptor_id;
      frame->devices[i].backend.family_id = OS_FAMILY_NONE;
      frame->devices[i].backend.open = typed_metadata_open;
      frame->devices[i].backend.request_stop = typed_metadata_stop;
      frame->devices[i].backend.close = typed_metadata_close;
      frame->devices[i].resolved_backend = &frame->devices[i].backend;
      frame->devices[i].backend_registered = true;
    }
  frame->paths[frame->path_count].path = canonical_path;
  frame->paths[frame->path_count].device_id = instance->device_id;
  frame->paths[frame->path_count].generation = instance->generation;
  frame->paths[frame->path_count].alias = false;
  frame->path_count++;
  for (j = 0; j < alias_count; j++)
    {
      frame->paths[frame->path_count].path = aliases[j];
      frame->paths[frame->path_count].device_id = instance->device_id;
      frame->paths[frame->path_count].generation = instance->generation;
      frame->paths[frame->path_count].alias = true;
      frame->path_count++;
    }

  return os_typed_result(OS_OK);
}

static os_result typed_publication_uncommitted_backends_retire(
    os_typed_publication_frame *frame)
{
  os_typed_publication_frame *source = g_publication_active;
  os_result result;
  uint32_t i;
  uint32_t j;

  for (i = 0; i < frame->device_count; i++)
    {
      if (!frame->devices[i].backend_registered ||
          frame->runtime[i].backend_retired ||
          frame->devices[i].backend.retire == NULL)
        {
          continue;
        }

      if (source != NULL)
        {
          for (j = 0; j < source->device_count; j++)
            {
              if (source->devices[j].identity.device_id ==
                    frame->devices[i].identity.device_id &&
                  source->devices[j].identity.generation ==
                    frame->devices[i].identity.generation &&
                  source->devices[j].identity.descriptor_id ==
                    frame->devices[i].identity.descriptor_id &&
                  source->devices[j].backend.context ==
                    frame->devices[i].backend.context)
                {
                  break;
                }
            }

          if (j != source->device_count)
            {
              continue;
            }
        }

      result = frame->devices[i].backend.retire(
          frame->devices[i].backend.context,
          frame->devices[i].identity.descriptor_id, 0);
      if (result.code != OS_OK)
        {
          return result;
        }

      frame->runtime[i].backend_retired = true;
    }

  return os_typed_result(OS_OK);
}

os_result os_typed_publication_build_discard(
    const os_platform_snapshot *snapshot)
{
  os_typed_publication_frame *frame = g_publication_build;
  os_result result;
  irqstate_t flags;

  if (snapshot == NULL || frame == NULL || frame->snapshot != snapshot ||
      frame->committed || g_publication_stage.used)
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  result = typed_publication_uncommitted_backends_retire(frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_platform_snapshot_release((os_platform_snapshot *)snapshot);
  if (result.code != OS_OK)
    {
      return result;
    }

  g_publication_build = NULL;
  frame->snapshot = NULL;
  frame->device_count = 0;
  frame->path_count = 0;
  frame->references = 0;
  flags = spin_lock_irqsave(&g_publication_lock);
  frame->used = false;
  spin_unlock_irqrestore(&g_publication_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_publication_registration_begin(
    const os_platform_snapshot *snapshot)
{
  irqstate_t flags;

  if (snapshot == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_publication_lock);
  if (g_publication_registration != NULL || g_publication_build == NULL ||
      g_publication_build->snapshot != snapshot ||
      g_publication_stage.used)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  g_publication_registration = g_publication_build;
  spin_unlock_irqrestore(&g_publication_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_publication_registration_end(
    const os_platform_snapshot *snapshot)
{
  irqstate_t flags;

  flags = spin_lock_irqsave(&g_publication_lock);
  if (snapshot == NULL || g_publication_registration == NULL ||
      g_publication_registration->snapshot != snapshot)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  g_publication_registration = NULL;
  spin_unlock_irqrestore(&g_publication_lock, flags);
  return os_typed_result(OS_OK);
}

bool os_typed_publication_registration_active(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_publication_lock);
  bool active = g_publication_registration != NULL;
  spin_unlock_irqrestore(&g_publication_lock, flags);
  return active;
}

os_result os_typed_registry_registration_info(
    os_descriptor_id descriptor_id, struct os_typed_registration_info *out)
{
  os_typed_publication_frame *frame;
  struct os_typed_registration_info info;
  irqstate_t flags;
  uint32_t i;

  if (descriptor_id == 0 || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_publication_lock);
  frame = g_publication_registration;
  if (frame == NULL || frame != g_publication_build || frame->committed)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  for (i = 0; i < frame->device_count; i++)
    {
      if (frame->devices[i].identity.descriptor_id == descriptor_id)
        {
          info.device_id = frame->devices[i].identity.device_id;
          info.generation = frame->devices[i].identity.generation;
          info.descriptor_id = descriptor_id;
          info.family_id = frame->devices[i].identity.family_id;
          info.binding_id = frame->devices[i].identity.binding_id;
          info.role = frame->devices[i].identity.role;
          info.snapshot = frame->snapshot;
          *out = info;
          spin_unlock_irqrestore(&g_publication_lock, flags);
          return os_typed_result(OS_OK);
        }
    }

  spin_unlock_irqrestore(&g_publication_lock, flags);
  return os_typed_result(OS_NOT_FOUND);
}

os_result os_typed_publication_registration_identity(
    os_descriptor_id descriptor_id, os_family_id family_id,
    uint32_t *binding_id, uint32_t *role)
{
  struct os_typed_registration_info info;
  os_result result;

  if (descriptor_id == 0 || family_id == 0 || binding_id == NULL ||
      role == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_registry_registration_info(descriptor_id, &info);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (info.family_id != family_id)
    {
      return os_typed_result(OS_TYPE_MISMATCH);
    }

  *binding_id = info.binding_id;
  *role = info.role;
  return os_typed_result(OS_OK);
}

os_result os_typed_publication_backend_register(
    const struct os_typed_backend *backend)
{
  os_typed_publication_frame *frame;
  const struct os_compiled_interface_template_index *selected;
  const struct os_typed_registry_instance *identity;
  const struct os_compiled_interface_entry *row;
  uint32_t i;
  uint32_t j;

  if (backend == NULL || backend->descriptor_id == 0 ||
      backend->family_id == 0 || backend->binding_id == 0 ||
      backend->open == NULL || backend->request_stop == NULL ||
      backend->close == NULL ||
      (backend->metadata_child_factory != NULL &&
       (backend->family_id != OS_FAMILY_SD_HOST ||
        backend->role != OS_DEVICE_ROLE_PRIMARY ||
        backend->metadata_child_retire == NULL)) ||
      (backend->metadata_child_factory == NULL &&
       backend->metadata_child_retire != NULL))
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  frame = g_publication_registration;
  if (frame == NULL || frame != g_publication_build ||
      frame->committed)
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  for (i = 0; i < frame->device_count; i++)
    {
      if (frame->devices[i].identity.descriptor_id ==
          backend->descriptor_id)
        {
          if (frame->devices[i].backend_registered)
            {
              return os_typed_result(OS_CONFIG_CONFLICT);
            }

          if (frame->devices[i].identity.family_id !=
              backend->family_id ||
              frame->devices[i].identity.binding_id !=
              backend->binding_id ||
              frame->devices[i].identity.role != backend->role)
            {
              return os_typed_result(OS_TYPE_MISMATCH);
            }

          identity = &frame->devices[i].identity;
          selected = typed_compiled_template(identity->family_id,
              identity->binding_id, identity->role);
          if (selected == NULL || selected->count !=
              identity->interface_count ||
              (backend->adapter_module_id != 0 &&
               backend->adapter_module_id != selected->module_id))
            {
              return os_typed_result(OS_CONFIG_CONFLICT);
            }

          for (j = 0; j < identity->interface_count; j++)
            {
              row = &identity->template_rows[
                  identity->interfaces[j].template_index];
              if (row->adapter_module_id != selected->module_id ||
                  row->adapter_binding_id != identity->binding_id)
                {
                  return os_typed_result(OS_CONFIG_CONFLICT);
                }
            }

          frame->devices[i].backend = *backend;
          frame->devices[i].backend.adapter_module_id =
              selected->module_id;
          frame->devices[i].backend.epoch = 0;
          frame->devices[i].resolved_backend =
              &frame->devices[i].backend;
          frame->devices[i].backend_registered = true;
          return os_typed_result(OS_OK);
        }
    }

  return os_typed_result(OS_NOT_FOUND);
}

os_result os_typed_publication_pool_placement_check(void)
{
  os_result result;

  result = os_typed_internal_range_check(g_publication_frames,
                                          sizeof(g_publication_frames));
  if (result.code != OS_OK)
    {
      return result;
    }

#if TYPED_DEVICE_SLOTS > 0
  result = os_typed_internal_range_check(g_publication_devices,
                                          sizeof(g_publication_devices));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(g_publication_runtime,
                                          sizeof(g_publication_runtime));
  if (result.code != OS_OK)
    {
      return result;
    }
#endif

#if OS_CFG_CORE_PUBLISHED_PATHS > 0
  result = os_typed_internal_range_check(g_publication_paths,
                                          sizeof(g_publication_paths));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(g_publication_claim_paths,
                                          sizeof(g_publication_claim_paths));
  if (result.code != OS_OK)
    {
      return result;
    }
#endif

#if OS_CFG_RESOURCES_NODES > 0
  result = os_typed_internal_range_check(g_publication_graph_nodes,
                                          sizeof(g_publication_graph_nodes));
  if (result.code != OS_OK)
    {
      return result;
    }
#endif

#if OS_CFG_RESOURCES_EDGES > 0
  result = os_typed_internal_range_check(g_publication_graph_edges,
                                          sizeof(g_publication_graph_edges));
  if (result.code != OS_OK)
    {
      return result;
    }
#endif

  result = os_typed_internal_range_check(&g_transition,
                                          sizeof(g_transition));
  if (result.code != OS_OK)
    {
      return result;
    }

#if OS_CFG_RESOURCES_NODES > 0
  result = os_typed_internal_range_check(g_transition_source_changed,
                                          sizeof(g_transition_source_changed));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(g_transition_candidate_changed,
                                          sizeof(g_transition_candidate_changed));
  if (result.code != OS_OK)
    {
      return result;
    }
#endif

#if TYPED_DEVICE_SLOTS > 0
  result = os_typed_internal_range_check(g_transition_affected,
                                          sizeof(g_transition_affected));
  if (result.code != OS_OK)
    {
      return result;
    }
#endif

  result = os_typed_internal_range_check(&g_publication_stage,
                                          sizeof(g_publication_stage));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_publication_active,
                                          sizeof(g_publication_active));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_publication_last_epoch,
                                          sizeof(g_publication_last_epoch));
  if (result.code != OS_OK)
    {
      return result;
    }

  return os_typed_internal_range_check(&g_publication_lock,
                                        sizeof(g_publication_lock));
}

os_result os_typed_publication_acquire(os_typed_publication_frame **out)
{
  irqstate_t flags;
  os_typed_publication_frame *frame;

  if (out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  flags = spin_lock_irqsave(&g_publication_lock);
  frame = g_publication_active;
  if (frame == NULL || !frame->committed)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      return os_typed_result(OS_UNAVAILABLE);
    }

  if (frame->references == UINT32_MAX)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      return os_typed_result(OS_NO_MEMORY);
    }

  frame->references++;
  *out = frame;
  spin_unlock_irqrestore(&g_publication_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_publication_acquire_epoch(os_epoch epoch,
    os_typed_publication_frame **out)
{
  irqstate_t flags;
  uint32_t i;

  if (epoch == 0 || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  flags = spin_lock_irqsave(&g_publication_lock);
  for (i = 0; i < OS_CFG_PLATFORM_PUBLICATION_FRAMES; i++)
    {
      if (g_publication_frames[i].used &&
          g_publication_frames[i].committed &&
          !g_publication_frames[i].retire_release_pending &&
          g_publication_frames[i].epoch == epoch)
        {
          if (g_publication_frames[i].references == UINT32_MAX)
            {
              spin_unlock_irqrestore(&g_publication_lock, flags);
              return os_typed_result(OS_NO_MEMORY);
            }

          g_publication_frames[i].references++;
          *out = &g_publication_frames[i];
          break;
        }
    }

  spin_unlock_irqrestore(&g_publication_lock, flags);
  return os_typed_result(*out == NULL ? OS_NOT_FOUND : OS_OK);
}

os_result os_typed_publication_retain(os_typed_publication_frame *frame)
{
  irqstate_t flags;

  if (!typed_publication_slot(frame))
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_publication_lock);
  if (!frame->used || !frame->committed || frame->references == 0 ||
      frame->references == UINT32_MAX ||
      frame->retire_release_pending)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  frame->references++;
  spin_unlock_irqrestore(&g_publication_lock, flags);
  return os_typed_result(OS_OK);
}

bool os_typed_publication_is_active(const os_typed_publication_frame *frame)
{
  irqstate_t flags = spin_lock_irqsave(&g_publication_lock);
  bool active = frame != NULL && frame == g_publication_active &&
                frame->committed;
  spin_unlock_irqrestore(&g_publication_lock, flags);
  return active;
}

bool os_typed_publication_gate_states_valid(
    const os_typed_publication_frame *frame)
{
  uint32_t i;

  if (frame == NULL || !frame->committed || frame->report == NULL ||
      frame->graph != &frame->graph_header ||
      frame->graph_header.epoch != frame->epoch ||
      frame->graph_header.lifecycle != OS_RESOURCE_GRAPH_PUBLISHED)
    {
      return false;
    }

  for (i = 0; i < frame->device_count; i++)
    {
      if ((frame->devices[i].identity.state != OS_DEVICE_STATE_REGISTERED &&
           frame->devices[i].identity.state != OS_DEVICE_STATE_INITIALIZING &&
           frame->devices[i].identity.state != OS_DEVICE_STATE_READY &&
           frame->devices[i].identity.state != OS_DEVICE_STATE_FAILED &&
           frame->devices[i].identity.state != OS_DEVICE_STATE_SUSPENDED &&
           frame->devices[i].identity.state != OS_DEVICE_STATE_REMOVED) ||
          (frame->devices[i].identity.state == OS_DEVICE_STATE_READY &&
           frame->devices[i].resolved_backend == NULL))
        {
          return false;
        }
    }

  return true;
}

os_epoch os_typed_publication_epoch(const os_typed_publication_frame *frame)
{
  return frame != NULL && frame->committed ? frame->epoch : 0;
}

const os_platform_report *os_typed_publication_report(
    const os_typed_publication_frame *frame)
{
  return frame != NULL && frame->committed ? frame->report : NULL;
}

const os_platform_snapshot *os_typed_publication_snapshot(
    const os_typed_publication_frame *frame)
{
  return frame != NULL && frame->committed ? frame->snapshot : NULL;
}

const void *os_typed_publication_graph(
    const os_typed_publication_frame *frame)
{
  return frame != NULL && frame->committed ? frame->graph : NULL;
}

os_result os_typed_publication_find_device(
    const os_typed_publication_frame *frame, os_device_id device_id,
    uint64_t generation, const struct os_typed_registry_instance **out)
{
  uint32_t i;
  bool id_found = false;

  if (frame == NULL || !frame->committed || out == NULL || device_id == 0)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  for (i = 0; i < frame->device_count; i++)
    {
      if (frame->devices[i].identity.device_id == device_id)
        {
          id_found = true;
          if (generation == 0 ||
              frame->devices[i].identity.generation == generation)
            {
              *out = &frame->devices[i].identity;
              return os_typed_result(OS_OK);
            }
        }
    }

  return os_typed_result(id_found ? OS_REMOVED : OS_NOT_FOUND);
}

os_result os_typed_publication_find_descriptor(
    const os_typed_publication_frame *frame,
    os_descriptor_id descriptor_id,
    const struct os_typed_registry_instance **out)
{
  uint32_t i;

  if (frame == NULL || !frame->committed || out == NULL ||
      descriptor_id == 0)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  for (i = 0; i < frame->device_count; i++)
    {
      if (frame->devices[i].identity.descriptor_id == descriptor_id)
        {
          *out = &frame->devices[i].identity;
          return os_typed_result(OS_OK);
        }
    }

  return os_typed_result(OS_NOT_FOUND);
}

os_result os_typed_publication_runtime(
    os_typed_publication_frame *frame, os_device_id device_id,
    uint64_t generation, struct typed_publication_device_runtime **out)
{
  uint32_t i;

  if (frame == NULL || !frame->committed || out == NULL || device_id == 0)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  for (i = 0; i < frame->device_count; i++)
    {
      if (frame->devices[i].identity.device_id == device_id &&
          frame->devices[i].identity.generation == generation)
        {
          *out = &frame->runtime[i];
          return os_typed_result(OS_OK);
        }
    }

  return os_typed_result(OS_REMOVED);
}

bool os_typed_publication_device_busy_other(
    const os_typed_publication_frame *frame, os_device_id device_id,
    uint64_t generation)
{
  irqstate_t flags = spin_lock_irqsave(&g_publication_lock);
  uint32_t i;
  uint32_t j;
  bool busy = false;

  for (i = 0; i < OS_CFG_PLATFORM_PUBLICATION_FRAMES && !busy; i++)
    {
      const os_typed_publication_frame *other = &g_publication_frames[i];
      if (!other->used || !other->committed || other == frame)
        {
          continue;
        }

      for (j = 0; j < other->device_count; j++)
        {
          if (other->devices[j].identity.device_id == device_id &&
              other->devices[j].identity.generation == generation &&
              (other->runtime[j].active_requests != 0 ||
               other->runtime[j].controls != 0))
            {
              busy = true;
              break;
            }
        }
    }

  spin_unlock_irqrestore(&g_publication_lock, flags);
  return busy;
}

bool os_typed_publication_dynamic_staged(os_device_id device_id,
                                         uint64_t generation)
{
  const os_typed_publication_frame *frame;
  irqstate_t flags = spin_lock_irqsave(&g_publication_lock);
  uint32_t i;
  bool staged = false;

  frame = g_publication_build != NULL ? g_publication_build :
          g_publication_stage.used ? g_publication_stage.frame : NULL;
  if (frame != NULL)
    {
      for (i = 0; i < frame->device_count; i++)
        {
          if (frame->devices[i].identity.device_id == device_id &&
              frame->devices[i].identity.generation == generation)
            {
              staged = true;
              break;
            }
        }
    }

  spin_unlock_irqrestore(&g_publication_lock, flags);
  return staged;
}

os_result os_typed_publication_find_path(
    const os_typed_publication_frame *frame, const char *path,
    const struct os_typed_registry_instance **out)
{
  uint32_t i;
  uint32_t j;
  const char *left;
  const char *right;
  bool same;

  if (frame == NULL || !frame->committed || path == NULL || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  for (i = 0; i < frame->path_count; i++)
    {
      left = path;
      right = frame->paths[i].path;
      same = true;
      while (*left != '\0' && *right != '\0')
        {
          if (*left == '/' && *right == '/')
            {
              do
                {
                  left++;
                }
              while (*left == '/');

              do
                {
                  right++;
                }
              while (*right == '/');
            }
          else if (*left++ != *right++)
            {
              same = false;
              break;
            }
        }

      if (!same || *left != '\0' || *right != '\0')
        {
          continue;
        }

      for (j = 0; j < frame->device_count; j++)
        {
          if (frame->devices[j].identity.device_id ==
              frame->paths[i].device_id &&
              frame->devices[j].identity.generation ==
              frame->paths[i].generation)
            {
              *out = &frame->devices[j].identity;
              return os_typed_result(OS_OK);
            }
        }

      return os_typed_result(OS_CONFIG_CONFLICT);
    }

  return os_typed_result(OS_NOT_FOUND);
}

bool os_typed_publication_has_descendant(
    const os_typed_publication_frame *frame, const char *directory)
{
  const char *left;
  const char *right;
  uint32_t i;

  if (frame == NULL || !frame->committed || directory == NULL)
    {
      return false;
    }

  for (i = 0; i < frame->path_count; i++)
    {
      if (directory[0] == '/' && directory[1] == '\0')
        {
          return true;
        }

      left = directory;
      right = frame->paths[i].path;
      while (*left != '\0' && *right != '\0')
        {
          if (*left == '/' && *right == '/')
            {
              do
                {
                  left++;
                }
              while (*left == '/');

              do
                {
                  right++;
                }
              while (*right == '/');
            }
          else if (*left == *right)
            {
              left++;
              right++;
            }
          else
            {
              break;
            }
        }

      if (*left == '\0' && *right == '/')
        {
          return true;
        }
    }

  return false;
}

os_result os_typed_publication_backend(
    const os_typed_publication_frame *frame,
    os_descriptor_id descriptor_id, os_family_id family_id,
    const struct os_typed_backend **out)
{
  uint32_t i;

  if (frame == NULL || !frame->committed || out == NULL ||
      descriptor_id == 0)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  for (i = 0; i < frame->device_count; i++)
    {
      if (frame->devices[i].identity.descriptor_id == descriptor_id)
        {
          if (frame->devices[i].identity.family_id != family_id)
            {
              return os_typed_result(OS_TYPE_MISMATCH);
            }

          if (frame->devices[i].resolved_backend != NULL)
            {
              *out = frame->devices[i].resolved_backend;
              return os_typed_result(OS_OK);
            }

          return os_typed_result(OS_NOT_FOUND);
        }
    }

  return os_typed_result(OS_NOT_FOUND);
}

os_result os_typed_publication_stage_graph_rows(
    os_typed_publication_stage *stage,
    struct os_resource_graph_node_view **nodes, uint32_t *node_capacity,
    struct os_resource_graph_edge_view **edges, uint32_t *edge_capacity)
{
  if (stage != &g_publication_stage || !stage->used || stage->sealed ||
      stage->frame == NULL || nodes == NULL || node_capacity == NULL ||
      edges == NULL || edge_capacity == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *nodes = stage->frame->graph_node_view;
  *node_capacity = OS_CFG_RESOURCES_NODES;
  *edges = stage->frame->graph_edge_view;
  *edge_capacity = OS_CFG_RESOURCES_EDGES;
  return os_typed_result(OS_OK);
}

os_result os_typed_publication_stage_graph_header(
    os_typed_publication_stage *stage,
    struct os_resource_graph_view **out)
{
  if (stage != &g_publication_stage || !stage->used || stage->sealed ||
      stage->frame == NULL || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = &stage->frame->graph_header;
  return os_typed_result(OS_OK);
}

os_result os_typed_publication_stage_graph_readonly(
    const os_typed_publication_stage *stage,
    const struct os_resource_graph_view **out)
{
  if (stage != &g_publication_stage || !stage->used ||
      stage->frame == NULL || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = &stage->frame->graph_header;
  return os_typed_result(OS_OK);
}

os_result os_typed_publication_stage_graph_counts(
    os_typed_publication_stage *stage, uint32_t node_count,
    uint32_t edge_count)
{
  if (stage != &g_publication_stage || !stage->used || stage->sealed ||
      stage->frame == NULL || node_count > OS_CFG_RESOURCES_NODES ||
      edge_count > OS_CFG_RESOURCES_EDGES)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  stage->frame->graph_node_count = node_count;
  stage->frame->graph_edge_count = edge_count;
  return os_typed_result(OS_OK);
}

uint32_t os_typed_publication_stage_kind(
    const os_typed_publication_stage *stage)
{
  return stage == &g_publication_stage && stage->used &&
         stage->frame != NULL ? stage->kind : 0;
}

os_result os_typed_publication_stage_source_validate(
    const os_typed_publication_stage *stage,
    const os_registry_epoch_transition *transition,
    os_epoch source_epoch)
{
  irqstate_t core_flags;
  irqstate_t publication_flags;
  bool valid;

  if (stage == NULL || transition == NULL || source_epoch == 0)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  core_flags = spin_lock_irqsave(&g_typed_core_lock);
  publication_flags = spin_lock_irqsave(&g_publication_lock);
  valid = os_typed_registry_gate_closed_locked() &&
          stage == &g_publication_stage && stage->used &&
          stage->kind == OS_TYPED_PUBLICATION_BOOT_READY &&
          stage->transition == transition &&
          stage->source_epoch == source_epoch &&
          stage->frame != NULL && !stage->frame->committed &&
          transition == &g_transition && transition->used &&
          transition->owner == NULL &&
          transition->source_epoch == source_epoch &&
          !transition->boot_ready_published &&
          transition->source_frame == g_publication_active &&
          g_publication_active != NULL &&
          g_publication_active->committed &&
          g_publication_active->epoch == source_epoch &&
          g_publication_active->snapshot == transition->candidate &&
          stage->frame->snapshot == transition->candidate;
  spin_unlock_irqrestore(&g_publication_lock, publication_flags);
  spin_unlock_irqrestore(&g_typed_core_lock, core_flags);
  return os_typed_result(valid ? OS_OK : OS_INVALID_CONTEXT);
}

os_result os_typed_publication_stage_set_graph(
    os_typed_publication_stage *stage, void *graph,
    void (*dispose)(void *))
{
  if (stage != &g_publication_stage || !stage->used || stage->sealed ||
      stage->frame == NULL || graph != &stage->frame->graph_header ||
      dispose == NULL ||
      stage->frame->graph != NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  stage->frame->graph = graph;
  stage->frame->graph_dispose = dispose;
  return os_typed_result(OS_OK);
}

os_platform_report *os_typed_publication_reserved_report(
    os_typed_publication_stage *stage)
{
  if (stage != &g_publication_stage || !stage->used)
    {
      return NULL;
    }

  if ((stage->kind == OS_TYPED_PUBLICATION_BOOT_ONLY && !stage->sealed) ||
      (stage->kind == OS_TYPED_PUBLICATION_BOOT_READY && stage->sealed) ||
      ((stage->kind == OS_TYPED_PUBLICATION_SWITCH ||
        stage->kind == OS_TYPED_PUBLICATION_RESTORE) &&
       stage->path_claim.active))
    {
      return stage->reserved_report;
    }

  return NULL;
}

static bool typed_publication_slot(const os_typed_publication_frame *frame)
{
  uintptr_t address = (uintptr_t)frame;
  uintptr_t base = (uintptr_t)g_publication_frames;
  return address >= base &&
         address - base < sizeof(g_publication_frames) &&
         (address - base) % sizeof(g_publication_frames[0]) == 0;
}

static bool typed_publication_backend_has_other_frame(
    const os_typed_publication_frame *frame, uint32_t row)
{
  const struct typed_publication_device *device = &frame->devices[row];
  irqstate_t flags = spin_lock_irqsave(&g_publication_lock);
  uint32_t i;
  uint32_t j;
  bool found = false;

  for (i = 0; i < OS_CFG_PLATFORM_PUBLICATION_FRAMES && !found; i++)
    {
      const os_typed_publication_frame *other = &g_publication_frames[i];
      if (!other->used || !other->committed || other == frame)
        {
          continue;
        }

      for (j = 0; j < other->device_count; j++)
        {
          if (other->devices[j].identity.device_id ==
                device->identity.device_id &&
              other->devices[j].identity.generation ==
                device->identity.generation &&
              other->devices[j].identity.descriptor_id ==
                device->identity.descriptor_id &&
              other->devices[j].backend.context ==
                device->backend.context)
            {
              found = true;
              break;
            }
        }
    }

  spin_unlock_irqrestore(&g_publication_lock, flags);
  return found;
}

static os_result typed_publication_dispose_pending(
    os_typed_publication_frame *frame)
{
  os_result result;
  irqstate_t flags;
  uint32_t i;

  flags = spin_lock_irqsave(&g_publication_lock);
  if (!frame->used || !frame->retired ||
      !frame->retire_release_pending || frame->disposing ||
      frame->references != 1 || frame == g_publication_active)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  frame->disposing = true;
  spin_unlock_irqrestore(&g_publication_lock, flags);

  for (i = 0; i < frame->device_count; i++)
    {
      if (!frame->runtime[i].backend_retired &&
          frame->devices[i].backend_registered &&
          frame->devices[i].backend.retire != NULL)
        {
          if (typed_publication_backend_has_other_frame(frame, i))
            {
              result = os_typed_result(OS_BUSY);
              goto retry;
            }

          result = frame->devices[i].backend.retire(
              frame->devices[i].backend.context,
              frame->devices[i].identity.descriptor_id, frame->epoch);
          if (result.code != OS_OK)
            {
              goto retry;
            }
        }

      frame->runtime[i].backend_retired = true;
      if (!frame->runtime[i].dma_retired)
        {
          result = os_typed_dma_diagnostics_retire(
              frame->devices[i].identity.device_id);
          if (result.code != OS_OK)
            {
              goto retry;
            }

          frame->runtime[i].dma_retired = true;
        }

      if (!frame->runtime[i].node_released &&
          (frame->devices[i].identity.device_id &
           0x8000000000000000ull) != 0)
        {
          result = os_typed_registry_dynamic_frame_drop(
              frame->devices[i].identity.device_id,
              frame->devices[i].identity.generation);
          if (result.code != OS_OK)
            {
              goto retry;
            }

          frame->runtime[i].node_released = true;
        }
    }

  if (frame->graph_dispose != NULL)
    {
      frame->graph_dispose(frame->graph);
      frame->graph_dispose = NULL;
      frame->graph = NULL;
    }

  if (frame->snapshot != NULL)
    {
      result = os_platform_snapshot_release(
          (os_platform_snapshot *)frame->snapshot);
      if (result.code != OS_OK)
        {
          goto retry;
        }

      frame->snapshot = NULL;
    }

  flags = spin_lock_irqsave(&g_publication_lock);
  result = frame->report == NULL ? os_typed_result(OS_OK) :
           os_typed_report_owner_drop(frame->report);
  if (result.code != OS_OK)
    {
      frame->disposing = false;
      spin_unlock_irqrestore(&g_publication_lock, flags);
      return result;
    }

  frame->report = NULL;
  frame->committed = false;
  frame->retired = false;
  frame->retire_release_pending = false;
  frame->disposing = false;
  frame->device_count = 0;
  frame->path_count = 0;
  frame->graph_node_count = 0;
  frame->graph_edge_count = 0;
  frame->epoch = 0;
  frame->references = 0;
  frame->used = false;
  spin_unlock_irqrestore(&g_publication_lock, flags);
  return os_typed_result(OS_OK);

retry:
  flags = spin_lock_irqsave(&g_publication_lock);
  frame->disposing = false;
  spin_unlock_irqrestore(&g_publication_lock, flags);
  return result;
}

static os_result typed_publication_release_one(
    os_typed_publication_frame *frame)
{
  irqstate_t flags;

  if (!typed_publication_slot(frame))
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_publication_lock);
  if (!frame->used || !frame->committed || frame->references == 0 ||
      (frame == g_publication_active && frame->references == 1) ||
      frame->retire_release_pending)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  frame->references--;
  if (frame->references != 0)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      return os_typed_result(OS_OK);
    }

  frame->references = 1;
  frame->retire_release_pending = true;
  spin_unlock_irqrestore(&g_publication_lock, flags);
  os_typed_registry_gate_wake();
  if (up_interrupt_context() || os_typed_in_dispatcher())
    {
      os_typed_engine_notify();
      return os_typed_result(OS_OK);
    }

  os_result result = typed_publication_dispose_pending(frame);
  if (result.code != OS_OK)
    {
      g_publication_retire_error = result;
      os_typed_engine_notify();
    }

  return os_typed_result(OS_OK);
}
os_result os_typed_publication_release(os_typed_publication_frame *frame)
{
  return typed_publication_release_one(frame);
}

os_result os_typed_publication_report_pin(const os_platform_report *report,
    os_typed_publication_frame **out)
{
  os_typed_publication_frame *frame = NULL;
  os_result result;
  irqstate_t flags;
  uint32_t i;

  if (report == NULL || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  flags = spin_lock_irqsave(&g_publication_lock);
  for (i = 0; i < OS_CFG_PLATFORM_PUBLICATION_FRAMES; i++)
    {
      if (g_publication_frames[i].used &&
          g_publication_frames[i].committed &&
          g_publication_frames[i].report == report)
        {
          if (g_publication_frames[i].retire_release_pending ||
              g_publication_frames[i].disposing)
            {
              spin_unlock_irqrestore(&g_publication_lock, flags);
              return os_typed_result(OS_BUSY);
            }

          frame = &g_publication_frames[i];
          break;
        }
    }

  if (frame != NULL && frame->references == UINT32_MAX)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      return os_typed_result(OS_NO_MEMORY);
    }

  result = os_typed_report_raw_retain_locked(report);
  if (result.code == OS_OK && frame != NULL)
    {
      frame->references++;
      *out = frame;
    }

  spin_unlock_irqrestore(&g_publication_lock, flags);
  return result;
}

os_result os_typed_publication_report_unpin(os_platform_report *report)
{
  os_typed_publication_frame *frame = NULL;
  os_result result;
  irqstate_t flags;
  uint32_t i;
  bool release_last = false;

  if (report == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_publication_lock);
  for (i = 0; i < OS_CFG_PLATFORM_PUBLICATION_FRAMES; i++)
    {
      if (g_publication_frames[i].used &&
          g_publication_frames[i].committed &&
          g_publication_frames[i].report == report)
        {
          frame = &g_publication_frames[i];
          break;
        }
    }

  if (frame != NULL && frame->references == 0)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      return os_typed_result(OS_CONFIG_CONFLICT);
    }

  result = os_typed_report_raw_release_locked(report);
  if (result.code != OS_OK)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      return result;
    }

  if (frame != NULL)
    {
      frame->references--;
      if (frame->retired && frame->references == 0)
        {
          frame->references = 1;
          release_last = true;
        }
    }

  spin_unlock_irqrestore(&g_publication_lock, flags);
  if (release_last)
    {
      return typed_publication_release_one(frame);
    }

  return os_typed_result(OS_OK);
}

static void typed_transition_assign_storage(
    struct os_registry_epoch_transition *transition)
{
#if OS_CFG_RESOURCES_NODES > 0
  transition->source_resource_changed = g_transition_source_changed;
  transition->candidate_resource_changed = g_transition_candidate_changed;
  memset(g_transition_source_changed, 0,
         sizeof(g_transition_source_changed));
  memset(g_transition_candidate_changed, 0,
         sizeof(g_transition_candidate_changed));
#else
  transition->source_resource_changed = NULL;
  transition->candidate_resource_changed = NULL;
#endif
#if TYPED_DEVICE_SLOTS > 0
  transition->affected = g_transition_affected;
  memset(g_transition_affected, 0, sizeof(g_transition_affected));
#else
  transition->affected = NULL;
#endif
}

static bool typed_affected(const struct os_registry_epoch_transition *t,
                           os_device_id id)
{
  uint32_t i;
  for (i = 0; i < t->affected_count; i++)
    {
      if (t->affected[i] == id)
        {
          return true;
        }
    }

  return false;
}

static os_result typed_affected_add(struct os_registry_epoch_transition *t,
                                    os_device_id id, bool *changed)
{
  if (id == 0 || typed_affected(t, id))
    {
      return os_typed_result(OS_OK);
    }

  if (t->affected_count == TYPED_DEVICE_SLOTS)
    {
      return os_typed_result(OS_NO_MEMORY);
    }

  t->affected[t->affected_count++] = id;
  *changed = true;
  return os_typed_result(OS_OK);
}

static const os_platform_device *typed_device_find(
    const os_platform_device *devices, uint32_t count, os_device_id id)
{
  uint32_t i;
  for (i = 0; i < count; i++)
    {
      if (devices[i].device_id == id)
        {
          return &devices[i];
        }
    }

  return NULL;
}

static bool typed_resource_marked(
    const struct os_registry_epoch_transition *t, uint32_t kind,
    os_platform_id resource_id)
{
  uint32_t i;

  if (resource_id == 0)
    {
      return false;
    }

  for (i = 0; i < t->source_resource_count; i++)
    {
      if (t->source_resource_changed[i] &&
          t->source_resources[i].id == resource_id &&
          t->source_resources[i].kind == kind)
        {
          return true;
        }
    }

  for (i = 0; i < t->candidate_resource_count; i++)
    {
      if (t->candidate_resource_changed[i] &&
          t->candidate_resources[i].id == resource_id &&
          t->candidate_resources[i].kind == kind)
        {
          return true;
        }
    }

  return false;
}

static void typed_resource_mark(struct os_registry_epoch_transition *t,
                                uint32_t kind, os_platform_id resource_id,
                                bool *changed)
{
  uint32_t i;

  if (resource_id == 0)
    {
      return;
    }

  for (i = 0; i < t->source_resource_count; i++)
    {
      if (t->source_resources[i].id == resource_id &&
          t->source_resources[i].kind == kind &&
          !t->source_resource_changed[i])
        {
          t->source_resource_changed[i] = true;
          *changed = true;
        }
    }

  for (i = 0; i < t->candidate_resource_count; i++)
    {
      if (t->candidate_resources[i].id == resource_id &&
          t->candidate_resources[i].kind == kind &&
          !t->candidate_resource_changed[i])
        {
          t->candidate_resource_changed[i] = true;
          *changed = true;
        }
    }
}

static bool typed_dependency_equal(const os_platform_dependency *a,
                                    const os_platform_dependency *b)
{
  return a->consumer_kind == b->consumer_kind &&
         a->consumer_resource_id == b->consumer_resource_id &&
         a->consumer_device_id == b->consumer_device_id &&
         a->provider_kind == b->provider_kind &&
         a->provider_resource_id == b->provider_resource_id &&
         a->provider_device_id == b->provider_device_id &&
         a->boot_stage == b->boot_stage && a->flags == b->flags;
}

static bool typed_dependency_exists(const os_platform_dependency *needle,
                                     const os_platform_dependency *haystack,
                                     uint32_t count)
{
  uint32_t i;
  for (i = 0; i < count; i++)
    {
      if (typed_dependency_equal(needle, &haystack[i]))
        {
          return true;
        }
    }

  return false;
}

static os_result typed_dependency_changed(
    struct os_registry_epoch_transition *t,
    const os_platform_dependency *edge, bool *changed)
{
  os_result result;

  result = typed_affected_add(t, edge->consumer_device_id, changed);
  if (result.code != OS_OK)
    {
      return result;
    }

  typed_resource_mark(t, edge->consumer_kind,
                      edge->consumer_resource_id, changed);
  return os_typed_result(OS_OK);
}

static os_result typed_closure_edge(
    struct os_registry_epoch_transition *t,
    const os_platform_dependency *edge, bool *changed)
{
  if (typed_affected(t, edge->provider_device_id) ||
      typed_resource_marked(t, edge->provider_kind,
                            edge->provider_resource_id))
    {
      os_result result = typed_affected_add(t, edge->consumer_device_id,
                                             changed);
      if (result.code != OS_OK)
        {
          return result;
        }

      typed_resource_mark(t, edge->consumer_kind,
                          edge->consumer_resource_id, changed);
    }

  return os_typed_result(OS_OK);
}

static os_result typed_closure_device(
    struct os_registry_epoch_transition *t,
    const os_platform_device *device, bool *changed)
{
  if (typed_affected(t, device->parent_device_id))
    {
      return typed_affected_add(t, device->device_id, changed);
    }

  return os_typed_result(OS_OK);
}

static os_result typed_closure_ref(
    struct os_registry_epoch_transition *t,
    const os_platform_resource_ref *ref, bool *changed)
{
  if (typed_resource_marked(t, ref->kind, ref->resource_id))
    {
      return typed_affected_add(t, ref->device_id, changed);
    }

  return os_typed_result(OS_OK);
}

static os_result typed_closure_resource_provider(
    struct os_registry_epoch_transition *t,
    const os_platform_resource *resource, bool *changed)
{
  if (typed_affected(t, resource->provider_device_id))
    {
      typed_resource_mark(t, resource->kind, resource->id, changed);
    }

  return os_typed_result(OS_OK);
}

static os_result typed_build_affected(struct os_registry_epoch_transition *t)
{
  bool changed;
  bool equal;
  uint32_t i;
  os_result result;

  for (i = 0; i < t->source_device_count; i++)
    {
      result = os_typed_config_device_semantic_equal(
          t->source, t->candidate, t->source_devices[i].device_id, &equal);
      if (result.code != OS_OK)
        {
          return result;
        }

      if (!equal)
        {
          changed = false;
          result = typed_affected_add(t, t->source_devices[i].device_id,
                                       &changed);
          if (result.code != OS_OK)
            {
              return result;
            }
        }
    }

  for (i = 0; i < t->candidate_device_count; i++)
    {
      if (typed_device_find(t->source_devices, t->source_device_count,
                            t->candidate_devices[i].device_id) == NULL)
        {
          changed = false;
          result = typed_affected_add(t,
                                      t->candidate_devices[i].device_id,
                                      &changed);
          if (result.code != OS_OK)
            {
              return result;
            }
        }
    }

  for (i = 0; i < t->source_resource_count; i++)
    {
      result = os_typed_config_resource_semantic_equal(
          t->source, t->candidate, t->source_resources[i].kind,
          t->source_resources[i].id, &equal);
      if (result.code != OS_OK)
        {
          return result;
        }

      if (!equal)
        {
          changed = false;
          typed_resource_mark(t, t->source_resources[i].kind,
                              t->source_resources[i].id, &changed);
        }
    }

  for (i = 0; i < t->candidate_resource_count; i++)
    {
      bool found = false;
      uint32_t j;
      for (j = 0; j < t->source_resource_count; j++)
        {
          if (t->candidate_resources[i].id == t->source_resources[j].id &&
              t->candidate_resources[i].kind ==
              t->source_resources[j].kind)
            {
              found = true;
              break;
            }
        }

      if (!found)
        {
          changed = false;
          typed_resource_mark(t, t->candidate_resources[i].kind,
                              t->candidate_resources[i].id, &changed);
        }
    }

  for (i = 0; i < t->source_dependency_count; i++)
    {
      if (!typed_dependency_exists(&t->source_dependencies[i],
                                   t->candidate_dependencies,
                                   t->candidate_dependency_count))
        {
          changed = false;
          result = typed_dependency_changed(t, &t->source_dependencies[i],
                                             &changed);
          if (result.code != OS_OK)
            {
              return result;
            }
        }
    }

  for (i = 0; i < t->candidate_dependency_count; i++)
    {
      if (!typed_dependency_exists(&t->candidate_dependencies[i],
                                   t->source_dependencies,
                                   t->source_dependency_count))
        {
          changed = false;
          result = typed_dependency_changed(t,
                                             &t->candidate_dependencies[i],
                                             &changed);
          if (result.code != OS_OK)
            {
              return result;
            }
        }
    }

  do
    {
      changed = false;
      for (i = 0; i < t->source_resource_count; i++)
        {
          typed_closure_resource_provider(t, &t->source_resources[i],
                                          &changed);
        }

      for (i = 0; i < t->candidate_resource_count; i++)
        {
          typed_closure_resource_provider(t, &t->candidate_resources[i],
                                          &changed);
        }

      for (i = 0; i < t->source_dependency_count; i++)
        {
          result = typed_closure_edge(t, &t->source_dependencies[i],
                                      &changed);
          if (result.code != OS_OK)
            {
              return result;
            }
        }

      for (i = 0; i < t->candidate_dependency_count; i++)
        {
          result = typed_closure_edge(t, &t->candidate_dependencies[i],
                                      &changed);
          if (result.code != OS_OK)
            {
              return result;
            }
        }

      for (i = 0; i < t->source_ref_count; i++)
        {
          result = typed_closure_ref(t, &t->source_refs[i], &changed);
          if (result.code != OS_OK)
            {
              return result;
            }
        }

      for (i = 0; i < t->candidate_ref_count; i++)
        {
          result = typed_closure_ref(t, &t->candidate_refs[i], &changed);
          if (result.code != OS_OK)
            {
              return result;
            }
        }

      for (i = 0; i < t->source_device_count; i++)
        {
          result = typed_closure_device(t, &t->source_devices[i], &changed);
          if (result.code != OS_OK)
            {
              return result;
            }
        }

      for (i = 0; i < t->candidate_device_count; i++)
        {
          result = typed_closure_device(t, &t->candidate_devices[i],
                                         &changed);
          if (result.code != OS_OK)
            {
              return result;
            }
        }

      if (t->source_frame != NULL)
        {
          for (i = 0; i < t->source_frame->device_count; i++)
            {
              const struct os_typed_registry_instance *item =
                  &t->source_frame->devices[i].identity;
              if ((item->device_id & 0x8000000000000000ull) != 0 &&
                  typed_affected(t, item->parent_device_id))
                {
                  result = typed_affected_add(t, item->device_id,
                                              &changed);
                  if (result.code != OS_OK)
                    {
                      return result;
                    }
                }
            }
        }
    }
  while (changed);

  return os_typed_result(OS_OK);
}

static void typed_transition_drop(struct os_registry_epoch_transition *t)
{
  os_platform_report *actual_report = t->actual_report;
  os_typed_publication_frame *source_frame = t->source_frame;
  const os_platform_snapshot *candidate = t->candidate;
  irqstate_t flags;

  flags = spin_lock_irqsave(&g_typed_core_lock);
  memset(t, 0, sizeof(*t));
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (actual_report != NULL)
    {
      os_platform_report_release(actual_report);
    }

  if (candidate != NULL)
    {
      os_platform_snapshot_release((os_platform_snapshot *)candidate);
    }

  if (source_frame != NULL)
    {
      os_typed_publication_release(source_frame);
    }
}

os_result os_typed_registry_boot_begin(const os_platform_snapshot *snapshot,
                                       os_registry_epoch_transition **out)
{
  struct os_registry_epoch_transition *t = &g_transition;
  os_result result;
  irqstate_t flags;
  uint32_t i;
  bool changed;

  if (snapshot == NULL || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (t->used)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  t->used = true;
  t->source_epoch = 0;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  typed_transition_assign_storage(t);

  result = os_typed_snapshot_retain(snapshot);
  if (result.code != OS_OK)
    {
      goto boot_fail;
    }

  t->candidate = snapshot;
  result = os_typed_config_snapshot_tables(snapshot, &t->candidate_resources,
      &t->candidate_resource_count, &t->candidate_dependencies,
      &t->candidate_dependency_count, &t->candidate_devices,
      &t->candidate_device_count);
  if (result.code != OS_OK)
    {
      goto boot_fail;
    }


  if (t->candidate_device_count > TYPED_DEVICE_SLOTS ||
      t->candidate_resource_count > OS_CFG_RESOURCES_NODES ||
      t->candidate_dependency_count > OS_CFG_RESOURCES_EDGES)
    {
      result = os_typed_result(OS_NO_MEMORY);
      goto boot_fail;
    }

  for (i = 0; i < t->candidate_device_count; i++)
    {
      if (t->candidate_devices[i].enabled)
        {
          changed = false;
          result = typed_affected_add(t,
              t->candidate_devices[i].device_id, &changed);
          if (result.code != OS_OK)
            {
              goto boot_fail;
            }
        }
    }

  result = os_typed_registry_gate_close(0);
  if (result.code != OS_OK)
    {
      goto boot_fail;
    }

  *out = t;
  return os_typed_result(OS_OK);

boot_fail:
  typed_transition_drop(t);
  return result;
}

os_result os_typed_registry_boot_token_validate(
    const os_registry_epoch_transition *transition,
    const os_platform_snapshot *snapshot)
{
  irqstate_t flags;
  bool valid;

  if (transition == NULL || snapshot == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  valid = transition == &g_transition && g_transition.used &&
          !g_transition.published && !g_transition.boot_ready_published &&
          g_transition.source_epoch == 0 &&
          g_transition.source_frame == NULL &&
          g_transition.candidate == snapshot;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (!valid)
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_publication_lock);
  valid = g_publication_active == NULL;
  spin_unlock_irqrestore(&g_publication_lock, flags);
  if (!valid || !os_typed_registry_gate_is_closed())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  return os_typed_result(OS_OK);
}

os_result os_typed_registry_boot_abort(
    os_registry_epoch_transition *transition, bool hardware_restored)
{
  os_result result;
  irqstate_t flags;
  bool valid;

  if (transition != &g_transition || !hardware_restored)
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  flags = spin_lock_irqsave(&g_publication_lock);
  valid = g_publication_active == NULL && !g_publication_stage.used &&
          g_publication_registration == NULL &&
          (g_publication_build == NULL ||
           g_publication_build->snapshot == transition->candidate);
  spin_unlock_irqrestore(&g_publication_lock, flags);
  if (!valid || !transition->used || transition->published ||
      transition->boot_ready_published || transition->source_epoch != 0 ||
      transition->source_frame != NULL || transition->owner != NULL ||
      !os_typed_registry_gate_is_closed())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  if (g_publication_build != NULL)
    {
      result = os_typed_publication_build_discard(transition->candidate);
      if (result.code != OS_OK)
        {
          return result;
        }
    }

  result = os_typed_registry_gate_reset_unpublished();
  if (result.code != OS_OK)
    {
      return result;
    }

  typed_transition_drop(transition);
  return os_typed_result(OS_OK);
}

static os_result typed_private_transition_begin(os_epoch expected_source,
    const os_device_id *affected, uint32_t count,
    os_registry_epoch_transition **out)
{
  os_registry_epoch_transition *transition = &g_transition;
  const os_platform_snapshot *snapshot;
  os_result result;
  irqstate_t flags;
  uint32_t i;
  bool changed;

  if (expected_source == 0 || out == NULL ||
      (count != 0 && affected == NULL) || count > TYPED_DEVICE_SLOTS)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (transition->used)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  transition->used = true;
  transition->source_epoch = expected_source;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  typed_transition_assign_storage(transition);

  result = os_typed_publication_acquire(&transition->source_frame);
  if (result.code != OS_OK ||
      os_typed_publication_epoch(transition->source_frame) != expected_source)
    {
      result = os_typed_result(OS_REMOVED);
      goto fail;
    }

  snapshot = os_typed_publication_snapshot(transition->source_frame);
  result = os_typed_snapshot_retain(snapshot);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  transition->source = snapshot;
  transition->candidate = snapshot;
  transition->source_report = (os_platform_report *)
      os_typed_publication_report(transition->source_frame);
  result = os_typed_config_snapshot_tables(snapshot,
      &transition->source_resources, &transition->source_resource_count,
      &transition->source_dependencies, &transition->source_dependency_count,
      &transition->source_devices, &transition->source_device_count);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  transition->candidate_resources = transition->source_resources;
  transition->candidate_resource_count = transition->source_resource_count;
  transition->candidate_dependencies = transition->source_dependencies;
  transition->candidate_dependency_count = transition->source_dependency_count;
  transition->candidate_devices = transition->source_devices;
  transition->candidate_device_count = transition->source_device_count;
  for (i = 0; i < count; i++)
    {
      changed = false;
      result = typed_affected_add(transition, affected[i], &changed);
      if (result.code != OS_OK || !changed)
        {
          result = os_typed_result(OS_CONFIG_CONFLICT);
          goto fail;
        }
    }

  result = os_typed_registry_gate_close(expected_source);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  *out = transition;
  return os_typed_result(OS_OK);

fail:
  typed_transition_drop(transition);
  return result;
}

static os_result typed_publication_clone_source(
    os_typed_publication_frame *source,
    const os_platform_snapshot *candidate, bool require_active)
{
  os_typed_publication_frame *frame = NULL;
  os_result result;
  irqstate_t flags;
  uint32_t i;
  uint32_t j;

  if (source == NULL || g_publication_build != NULL ||
      g_publication_stage.used)
    {
      return os_typed_result(OS_BUSY);
    }

  result = os_typed_snapshot_retain(candidate);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_publication_lock);
  if ((require_active && g_publication_active != source) ||
      !source->used || !source->committed ||
      source->snapshot != candidate)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      os_platform_snapshot_release((os_platform_snapshot *)candidate);
      return os_typed_result(OS_REMOVED);
    }

  for (i = 0; i < OS_CFG_PLATFORM_PUBLICATION_FRAMES; i++)
    {
      if (!g_publication_frames[i].used)
        {
          frame = &g_publication_frames[i];
          frame->used = true;
          frame->references = 1;
          frame->snapshot = candidate;
          frame->device_count = 0;
          frame->path_count = 0;
          typed_publication_assign_storage(frame, i);
          g_publication_build = frame;
          break;
        }
    }

  spin_unlock_irqrestore(&g_publication_lock, flags);
  if (frame == NULL)
    {
      os_platform_snapshot_release((os_platform_snapshot *)candidate);
      return os_typed_result(OS_NO_MEMORY);
    }

  memcpy(frame->devices, source->devices,
         source->device_count * sizeof(frame->devices[0]));
  memcpy(frame->runtime, source->runtime,
         source->device_count * sizeof(frame->runtime[0]));
  memcpy(frame->paths, source->paths,
         source->path_count * sizeof(frame->paths[0]));
  for (i = 0; i < source->device_count; i++)
    {
      for (j = 0; j < source->device_count; j++)
        {
          if (frame->devices[i].resolved_backend ==
              &source->devices[j].backend)
            {
              frame->devices[i].resolved_backend =
                  &frame->devices[j].backend;
              break;
            }
        }

      frame->runtime[i].backend_retired = false;
      frame->runtime[i].dma_retired = false;
      frame->runtime[i].node_released = false;
      frame->runtime[i].active_requests = 0;
      frame->runtime[i].controls = 0;
    }

  flags = spin_lock_irqsave(&g_publication_lock);
  frame->device_count = source->device_count;
  frame->path_count = source->path_count;
  spin_unlock_irqrestore(&g_publication_lock, flags);

  return os_typed_result(OS_OK);
}

os_result os_typed_dynamic_pair_registration_begin(
    os_epoch expected_source, const os_typed_dynamic_child_row *rows,
    uint32_t row_count, const os_sd_card_info *card_candidate,
    const os_platform_snapshot **snapshot_out)
{
  os_typed_publication_frame *source;
  os_typed_publication_frame *frame;
  const os_platform_snapshot *snapshot;
  const struct os_typed_registry_instance *host;
  const struct os_typed_backend *host_backend;
  const char *paths[2];
  os_result result;
  os_result cleanup;
  void *card_context = NULL;
  os_result (*card_retire)(void *, os_descriptor_id, os_epoch);
  uint32_t i;
  uint32_t slot;

  if (expected_source == 0 || rows == NULL || row_count != 2 ||
      card_candidate == NULL || snapshot_out == NULL ||
      card_candidate->card_id != rows[0].device_id ||
      card_candidate->media_generation == 0 ||
      card_candidate->block_count == 0 ||
      card_candidate->block_bytes != 512 ||
      card_candidate->write_protected > 1)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *snapshot_out = NULL;
  result = os_typed_publication_acquire(&source);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (os_typed_publication_epoch(source) != expected_source ||
      !os_typed_publication_is_active(source))
    {
      os_typed_publication_release(source);
      return os_typed_result(OS_REMOVED);
    }

  result = os_typed_publication_find_device(source,
      rows[0].parent_device_id, 0, &host);
  if (result.code != OS_OK || host->state != OS_DEVICE_STATE_READY ||
      host->family_id != OS_FAMILY_SD_HOST ||
      host->role != OS_DEVICE_ROLE_PRIMARY ||
      os_typed_publication_backend(source, host->descriptor_id,
          OS_FAMILY_SD_HOST, &host_backend).code != OS_OK ||
      host_backend->context == NULL ||
      host_backend->metadata_child_factory == NULL ||
      host_backend->metadata_child_retire == NULL ||
      host_backend->descriptor_id != host->descriptor_id ||
      host_backend->binding_id != host->binding_id ||
      host_backend->epoch != expected_source)
    {
      os_typed_publication_release(source);
      return os_typed_result(OS_UNAVAILABLE);
    }

  snapshot = os_typed_publication_snapshot(source);
  result = os_typed_registry_dynamic_rows_stage(expected_source, rows,
                                                 snapshot, paths);
  if (result.code != OS_OK)
    {
      os_typed_publication_release(source);
      return result;
    }

  result = typed_publication_clone_source(source, snapshot, true);
  if (result.code != OS_OK)
    {
      os_typed_publication_release(source);
      return result;
    }

  frame = g_publication_build;
  if (TYPED_DEVICE_SLOTS < 2 || OS_CFG_CORE_PUBLISHED_PATHS < 2 ||
      frame->device_count > TYPED_DEVICE_SLOTS - 2 ||
      frame->path_count > OS_CFG_CORE_PUBLISHED_PATHS - 2)
    {
      result = os_typed_result(OS_NO_MEMORY);
      goto fail;
    }

  for (i = 0; i < 2; i++)
    {
      slot = frame->device_count++;
      memset(&frame->devices[slot], 0, sizeof(frame->devices[slot]));
      memset(&frame->runtime[slot], 0, sizeof(frame->runtime[slot]));
      frame->devices[slot].identity.device_id = rows[i].device_id;
      frame->devices[slot].identity.parent_device_id =
          rows[i].parent_device_id;
      frame->devices[slot].identity.generation = rows[i].generation;
      frame->devices[slot].identity.descriptor_id = rows[i].descriptor_id;
      frame->devices[slot].identity.family_id = rows[i].family_id;
      frame->devices[slot].identity.binding_id = rows[i].binding_id;
      frame->devices[slot].identity.role = rows[i].role;
      frame->devices[slot].identity.state = OS_DEVICE_STATE_INITIALIZING;
      frame->devices[slot].identity.path = paths[i];
      frame->runtime[slot].diagnostics.abi.abi_size =
          sizeof(os_device_diagnostics);
      frame->runtime[slot].diagnostics.abi.abi_major = 1;
      frame->runtime[slot].diagnostics.device = rows[i].device_id;
      frame->paths[frame->path_count].path = paths[i];
      frame->paths[frame->path_count].device_id = rows[i].device_id;
      frame->paths[frame->path_count].generation = rows[i].generation;
      frame->paths[frame->path_count].alias = false;
      frame->path_count++;
    }

  frame->devices[frame->device_count - 2].backend.descriptor_id =
      rows[0].descriptor_id;
  frame->devices[frame->device_count - 2].backend.family_id = OS_FAMILY_NONE;
  frame->devices[frame->device_count - 2].backend.open =
      typed_metadata_open;
  frame->devices[frame->device_count - 2].backend.request_stop =
      typed_metadata_stop;
  frame->devices[frame->device_count - 2].backend.close =
      typed_metadata_close;
  frame->devices[frame->device_count - 2].resolved_backend =
      &frame->devices[frame->device_count - 2].backend;
  frame->devices[frame->device_count - 2].backend_registered = true;

  card_retire = host_backend->metadata_child_retire;

  result = host_backend->metadata_child_factory(host_backend->context,
      &rows[0], card_candidate, &card_context);
  if (result.code != OS_OK)
    {
      if (card_context != NULL)
        {
          frame->devices[frame->device_count - 2].backend.context =
              card_context;
          frame->devices[frame->device_count - 2].backend.retire =
              card_retire;
        }

      goto fail;
    }

  if (card_context == NULL)
    {
      result = os_typed_result(OS_CONFIG_CONFLICT);
      goto fail;
    }

  frame->devices[frame->device_count - 2].backend.context = card_context;
  frame->devices[frame->device_count - 2].backend.retire = card_retire;

  if (!os_typed_publication_is_active(source) ||
      os_typed_registry_published_epoch() != expected_source ||
      os_typed_registry_gate_is_closed())
    {
      result = os_typed_result(OS_REMOVED);
      goto fail;
    }

  result = os_typed_publication_registration_begin(snapshot);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  *snapshot_out = snapshot;
  os_typed_publication_release(source);
  return os_typed_result(OS_OK);

fail:
  cleanup = os_typed_publication_build_discard(snapshot);
  os_typed_publication_release(source);
  if (cleanup.code != OS_OK)
    {
      *snapshot_out = snapshot;
      cleanup.flags |= OS_RESULT_CONTEXT_RETAINED;
      return cleanup;
    }

  return result;
}

static os_result typed_private_transition_abort(
    os_registry_epoch_transition *transition)
{
  os_result result;

  if (g_publication_stage.used)
    {
      result = os_typed_publication_abort(&g_publication_stage, true);
      if (result.code != OS_OK)
        {
          return result;
        }
    }

  if (g_publication_build != NULL)
    {
      result = os_typed_publication_build_discard(transition->candidate);
      if (result.code != OS_OK)
        {
          return result;
        }
    }

  result = os_typed_registry_gate_open(transition->source_epoch);
  if (result.code != OS_OK)
    {
      return result;
    }

  typed_transition_drop(transition);
  return os_typed_result(OS_OK);
}

os_result os_typed_registry_private_abort(
    os_epoch expected_source, const os_device_id *affected,
    uint32_t affected_count, bool hardware_restored)
{
  uint32_t i;

  if (!hardware_restored || expected_source == 0 ||
      affected == NULL || affected_count == 0 ||
      !g_transition.used ||
      g_transition.owner != NULL || g_transition.source_epoch == 0 ||
      g_transition.source_epoch != expected_source ||
      g_transition.affected_count != affected_count ||
      g_transition.published || !os_typed_registry_gate_is_closed() ||
      (g_publication_stage.used &&
       g_publication_stage.transition != &g_transition))
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  for (i = 0; i < affected_count; i++)
    {
      if (g_transition.affected[i] != affected[i])
        {
          return os_typed_result(OS_INVALID_CONTEXT);
        }
    }

  return typed_private_transition_abort(&g_transition);
}

os_result os_typed_registry_device_state_publish(
    os_epoch expected_source, os_device_id device_id, uint16_t state,
    os_result reason, os_platform_report *actual_candidate,
    os_registry_publication_result *out)
{
  os_registry_epoch_transition *transition;
  os_typed_publication_stage *stage;
  const struct os_typed_registry_instance *old;
  os_registry_publish_state update;
  os_result result;

  if (device_id == 0 || actual_candidate == NULL || out == NULL ||
      out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1 ||
      (state != OS_DEVICE_STATE_READY && state != OS_DEVICE_STATE_FAILED))
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  result = typed_private_transition_begin(expected_source, &device_id, 1,
                                          &transition);
  if (result.code != OS_OK)
    {
      return result;
    }

  /* Private state publication has no SWITCH drain.  Close the admission
   * gate first, then honor startup blockers on this child before cloning. */
  if (os_typed_registry_affected_busy(transition->source_frame,
                                      &device_id, 1))
    {
      result = typed_private_transition_abort(transition);
      return result.code == OS_OK ? os_typed_result(OS_BUSY) : result;
    }

  result = os_typed_publication_find_device(transition->source_frame,
                                             device_id, 0, &old);
  if (result.code != OS_OK ||
      (old->state != OS_DEVICE_STATE_REGISTERED &&
       old->state != OS_DEVICE_STATE_INITIALIZING))
    {
      result = os_typed_result(OS_CONFIG_CONFLICT);
      goto fail;
    }

  result = typed_publication_clone_source(transition->source_frame,
                                          transition->candidate, true);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  update.device_id = device_id;
  update.state = state;
  update.reserved = 0;
  update.reason = reason;
  result = os_typed_publication_prepare(transition, NULL,
      transition->candidate, actual_candidate, &update, 1,
      OS_TYPED_PUBLICATION_DEVICE_STATE_UPDATE, &stage);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  result = os_typed_resource_graph_stage(transition->candidate, stage,
                                         &device_id, 1);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  result = os_registry_epoch_publish(transition, actual_candidate,
                                     &update, 1, out);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  return os_registry_epoch_finish(transition);

fail:
  return result;
}

os_result os_typed_dynamic_children_publish(
    os_epoch expected_source, enum os_typed_dynamic_change change,
    const os_typed_dynamic_child_row *rows, uint32_t row_count,
    os_platform_report *actual_candidate,
    os_registry_publication_result *out)
{
  os_registry_epoch_transition *transition;
  os_typed_publication_stage *stage;
  os_typed_publication_frame *frame;
  os_typed_publication_frame *source;
  const struct os_typed_registry_instance *instance;
  os_registry_publish_state states[2];
  os_device_id affected[2];
  os_result result;
  uint32_t i;
  uint32_t j;
  uint32_t kept;

  if (expected_source == 0 || rows == NULL || row_count != 2 ||
      actual_candidate == NULL || out == NULL ||
      out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1 ||
      (change != OS_TYPED_DYNAMIC_ADD &&
       change != OS_TYPED_DYNAMIC_REMOVE) ||
      rows[0].family_id != OS_FAMILY_NONE || rows[0].binding_id != 0 ||
      rows[0].role != 0 ||
      rows[1].family_id != OS_FAMILY_BLOCK ||
      rows[1].binding_id == 0 ||
      rows[1].role != OS_DEVICE_ROLE_PRIMARY ||
      rows[1].parent_device_id != rows[0].device_id ||
      rows[0].path == NULL || rows[1].path == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  affected[0] = rows[0].device_id;
  affected[1] = rows[1].device_id;
  for (i = 0; i < 2; i++)
    {
      states[i].device_id = rows[i].device_id;
      states[i].state = change == OS_TYPED_DYNAMIC_ADD ?
                        OS_DEVICE_STATE_READY : OS_DEVICE_STATE_REMOVED;
      states[i].reserved = 0;
      states[i].reason = os_typed_result(change == OS_TYPED_DYNAMIC_ADD ?
                                          OS_OK : OS_REMOVED);
    }

  if (os_typed_publication_registration_active())
    {
      return os_typed_result(OS_BUSY);
    }

  result = typed_private_transition_begin(expected_source, affected, 2,
                                          &transition);
  if (result.code != OS_OK)
    {
      return result;
    }

  source = transition->source_frame;
  if (change == OS_TYPED_DYNAMIC_ADD)
    {
      frame = g_publication_build;
      if (frame == NULL || frame->snapshot != transition->candidate ||
          frame->device_count < 2 || frame->path_count < 2)
        {
          result = os_typed_result(OS_INVALID_CONTEXT);
          goto fail;
        }

      for (i = 0; i < 2; i++)
        {
          const struct os_typed_registry_instance *candidate =
              &frame->devices[frame->device_count - 2 + i].identity;
          if (candidate->device_id != rows[i].device_id ||
              candidate->generation != rows[i].generation ||
              candidate->descriptor_id != rows[i].descriptor_id ||
              candidate->parent_device_id != rows[i].parent_device_id ||
              candidate->family_id != rows[i].family_id ||
              candidate->binding_id != rows[i].binding_id ||
              candidate->role != rows[i].role ||
              strcmp(candidate->path, rows[i].path) != 0 ||
              !frame->devices[frame->device_count - 2 + i]
                   .backend_registered ||
              (i == 0 &&
               (frame->devices[frame->device_count - 2].backend.context ==
                    NULL ||
                frame->devices[frame->device_count - 2].backend.retire ==
                    NULL)))
            {
              result = os_typed_result(OS_CONFIG_CONFLICT);
              goto fail;
            }
        }
    }
  else
    {
      if (os_typed_registry_affected_busy(source, affected, 2))
        {
          result = os_typed_result(OS_BUSY);
          goto fail;
        }

      result = os_typed_resource_affected_idle(source, affected, 2);
      if (result.code != OS_OK)
        {
          goto fail;
        }

      result = os_typed_resource_source_ledger_drained(source,
                                                       affected, 2);
      if (result.code != OS_OK)
        {
          goto fail;
        }

      for (i = 0; i < 2; i++)
        {
          result = os_typed_publication_find_device(source,
              rows[i].device_id, rows[i].generation, &instance);
          if (result.code != OS_OK ||
              instance->descriptor_id != rows[i].descriptor_id ||
              instance->parent_device_id != rows[i].parent_device_id ||
              instance->family_id != rows[i].family_id ||
              instance->binding_id != rows[i].binding_id ||
              instance->role != rows[i].role ||
              strcmp(instance->path, rows[i].path) != 0)
            {
              result = os_typed_result(OS_CONFIG_CONFLICT);
              goto fail;
            }
        }

      result = typed_publication_clone_source(source,
                                               transition->candidate, true);
      if (result.code != OS_OK)
        {
          goto fail;
        }

      frame = g_publication_build;
      kept = 0;
      for (i = 0; i < source->device_count; i++)
        {
          if (source->devices[i].identity.device_id == rows[0].device_id ||
              source->devices[i].identity.device_id == rows[1].device_id)
            {
              continue;
            }

          frame->devices[kept] = source->devices[i];
          frame->runtime[kept] = source->runtime[i];
          frame->runtime[kept].backend_retired = false;
          frame->runtime[kept].dma_retired = false;
          frame->runtime[kept].node_released = false;
          frame->runtime[kept].active_requests = 0;
          frame->runtime[kept].controls = 0;
          kept++;
        }

      frame->device_count = kept;
      for (i = 0; i < kept; i++)
        {
          for (j = 0; j < source->device_count; j++)
            {
              if (frame->devices[i].resolved_backend ==
                    &source->devices[j].backend)
                {
                  uint32_t k;
                  for (k = 0; k < kept; k++)
                    {
                      if (frame->devices[k].identity.device_id ==
                          source->devices[j].identity.device_id)
                        {
                          frame->devices[i].resolved_backend =
                              &frame->devices[k].backend;
                          break;
                        }
                    }
                }
            }
        }

      kept = 0;
      for (i = 0; i < source->path_count; i++)
        {
          if (source->paths[i].device_id != rows[0].device_id &&
              source->paths[i].device_id != rows[1].device_id)
            {
              frame->paths[kept++] = source->paths[i];
            }
        }

      frame->path_count = kept;
    }

  result = os_typed_publication_prepare(transition, NULL,
      transition->candidate, actual_candidate, states, 2,
      change == OS_TYPED_DYNAMIC_ADD ? OS_TYPED_PUBLICATION_DYNAMIC_ADD :
                                       OS_TYPED_PUBLICATION_DYNAMIC_REMOVE,
      &stage);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  result = os_typed_resource_graph_stage(transition->candidate, stage,
                                         affected, 2);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  result = os_registry_epoch_publish(transition, actual_candidate,
                                     states, 2, out);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  os_typed_registry_dynamic_pair_published(rows,
      change == OS_TYPED_DYNAMIC_ADD, out->effective_epoch);
  return os_typed_result(OS_OK);

fail:
  return result;
}

os_result os_typed_dynamic_publish_finish(
    os_epoch expected_source, os_device_id card_device_id,
    os_device_id block_device_id)
{
  if (expected_source == 0 || card_device_id == 0 ||
      block_device_id == 0 || !g_transition.used ||
      g_transition.owner != NULL || !g_transition.published ||
      g_transition.source_epoch != expected_source ||
      g_transition.affected_count != 2 ||
      g_transition.affected[0] != card_device_id ||
      g_transition.affected[1] != block_device_id ||
      g_publication_stage.used || !os_typed_registry_gate_is_closed())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  return os_registry_epoch_finish(&g_transition);
}

os_result os_registry_epoch_prepare(os_platform_config_owner *owner,
                                    const os_platform_snapshot *candidate,
                                    os_epoch expected_source,
                                    os_registry_epoch_transition **out)
{
  struct os_registry_epoch_transition *t = &g_transition;
  irqstate_t flags;
  os_epoch candidate_epoch;
  os_result result;

  if (out == NULL || candidate == NULL || expected_source == 0 ||
      !os_typed_config_owner_valid(owner))
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (t->used)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  t->used = true;
  t->owner = owner;
  t->source_epoch = expected_source;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  typed_transition_assign_storage(t);
  result = os_typed_publication_acquire(&t->source_frame);
  candidate_epoch = result.code == OS_OK ?
      os_typed_publication_epoch(t->source_frame) : 0;
  if (result.code != OS_OK || candidate_epoch != expected_source)
    {
      if (result.code == OS_OK)
        {
          result = os_typed_result(OS_REMOVED);
        }

      goto fail;
    }

  t->source = os_typed_publication_snapshot(t->source_frame);
  t->source_report = (os_platform_report *)
      os_typed_publication_report(t->source_frame);

  result = os_typed_snapshot_retain(candidate);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  t->candidate = candidate;
  result = os_typed_config_snapshot_tables(
      t->source, &t->source_resources, &t->source_resource_count,
      &t->source_dependencies, &t->source_dependency_count,
      &t->source_devices, &t->source_device_count);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  result = os_typed_config_snapshot_tables(
      candidate, &t->candidate_resources, &t->candidate_resource_count,
      &t->candidate_dependencies, &t->candidate_dependency_count,
      &t->candidate_devices, &t->candidate_device_count);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  if (t->source_device_count > TYPED_DEVICE_SLOTS ||
      t->candidate_device_count > TYPED_DEVICE_SLOTS ||
      t->source_resource_count > OS_CFG_RESOURCES_NODES ||
      t->candidate_resource_count > OS_CFG_RESOURCES_NODES ||
      t->source_dependency_count > OS_CFG_RESOURCES_EDGES ||
      t->candidate_dependency_count > OS_CFG_RESOURCES_EDGES)
    {
      result = os_typed_result(OS_NO_MEMORY);
      goto fail;
    }

  result = os_typed_config_snapshot_resource_refs(
      t->source, &t->source_refs, &t->source_ref_count);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  result = os_typed_config_snapshot_resource_refs(
      t->candidate, &t->candidate_refs, &t->candidate_ref_count);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  result = typed_build_affected(t);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  result = os_typed_registry_gate_close(expected_source);
  if (result.code != OS_OK)
    {
      goto fail;
    }

  if (os_typed_console_affected_busy(t->affected, t->affected_count))
    {
      result = os_typed_result(OS_BUSY);
      os_typed_registry_gate_open(expected_source);
      goto fail;
    }

  *out = t;
  return os_typed_result(OS_OK);

fail:
  typed_transition_drop(t);
  return result;
}

os_result os_registry_epoch_get_affected(
    os_registry_epoch_transition *transition,
    const os_device_id **devices, uint32_t *count)
{
  if (transition != &g_transition || !transition->used ||
      devices == NULL || count == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *devices = transition->affected;
  *count = transition->affected_count;
  return os_typed_result(OS_OK);
}

static const os_registry_publish_state *typed_publish_state_find(
    const os_registry_publish_state *states, uint32_t count,
    os_device_id device_id)
{
  uint32_t i;
  for (i = 0; i < count; i++)
    {
      if (states[i].device_id == device_id)
        {
          return &states[i];
        }
    }

  return NULL;
}

/* Called while the publication gate is held.  The transition owns the
 * candidate identity; Restore may only name the retained old snapshot. */
static bool typed_publication_transition_matches(
    const os_registry_epoch_transition *transition,
    const os_platform_snapshot *snapshot, uint32_t kind,
    const os_typed_publication_frame *active)
{
  if (transition != &g_transition || !transition->used)
    {
      return false;
    }

  if (kind == OS_TYPED_PUBLICATION_BOOT_ONLY)
    {
      return transition->owner == NULL &&
             transition->source_epoch == 0 &&
             transition->source_frame == NULL && active == NULL &&
             transition->candidate == snapshot;
    }

  if (kind == OS_TYPED_PUBLICATION_RESTORE)
    {
      if (transition->owner == NULL ||
          transition->source_frame == NULL ||
          transition->source != snapshot || active == NULL ||
          transition->source_frame->epoch != transition->source_epoch)
        {
          return false;
        }

      return transition->published ?
          active != transition->source_frame &&
          active->epoch == transition->effective_epoch &&
          active->snapshot == transition->candidate :
          active == transition->source_frame &&
          active->epoch == transition->source_epoch;
    }

  if (active == NULL || transition->source_frame != active ||
      transition->source_epoch != active->epoch)
    {
      return false;
    }

  if (kind == OS_TYPED_PUBLICATION_BOOT_READY)
    {
      return transition->owner == NULL &&
             transition->candidate == snapshot;
    }

  if (transition->owner == NULL)
    {
      return (kind == OS_TYPED_PUBLICATION_DYNAMIC_ADD ||
              kind == OS_TYPED_PUBLICATION_DYNAMIC_REMOVE ||
              kind == OS_TYPED_PUBLICATION_DEVICE_STATE_UPDATE) &&
             transition->candidate == snapshot &&
             transition->source == snapshot;
    }

  return kind == OS_TYPED_PUBLICATION_SWITCH &&
         transition->candidate == snapshot;
}

static os_result typed_publication_claim_error(int error)
{
  os_result result = os_typed_result(error == -ENOMEM ? OS_NO_MEMORY :
                                      error == -EINVAL ? OS_INVALID_ARGUMENT :
                                      OS_CONFIG_CONFLICT);
  result.detail = (uint32_t)-error;
  return result;
}

static os_result typed_publication_paths_prepare(
    os_typed_publication_stage *stage)
{
  os_typed_publication_frame *frame = stage->frame;
  os_typed_publication_frame *source = g_publication_active;
  uint32_t i;
  uint32_t j;
  int error;

  if (source != NULL)
    {
      for (i = 0; i < frame->path_count; i++)
        {
          for (j = 0; j < source->path_count; j++)
            {
              if (strcmp(frame->paths[i].path,
                         source->paths[j].path) != 0 ||
                  (frame->paths[i].device_id ==
                   source->paths[j].device_id &&
                   frame->paths[i].generation ==
                   source->paths[j].generation))
                {
                  continue;
                }

              if (stage->transition == NULL ||
                  !typed_affected(stage->transition,
                                  source->paths[j].device_id))
                {
                  return os_typed_result(OS_CONFIG_CONFLICT);
                }
            }
        }
    }

  for (i = 0; i < frame->path_count; i++)
    {
      frame->claim_paths[i] = frame->paths[i].path;
    }

  error = os_typed_namespace_stage_claim_begin(frame->claim_paths,
                                                frame->path_count,
                                                &stage->path_claim);
  return error < 0 ? typed_publication_claim_error(error) :
         os_typed_result(OS_OK);
}

static os_result typed_publication_copy_dynamic(
    const os_typed_publication_frame *source,
    os_typed_publication_frame *frame)
{
  uint32_t i;
  uint32_t j;
  uint32_t k;
  bool found;

  if (source == NULL)
    {
      return os_typed_result(OS_OK);
    }

  for (i = 0; i < source->device_count; i++)
    {
      const struct os_typed_registry_instance *old =
          &source->devices[i].identity;
      if ((old->device_id & 0x8000000000000000ull) == 0)
        {
          continue;
        }

      for (j = 0; j < frame->device_count; j++)
        {
          if (frame->devices[j].identity.device_id == old->device_id)
            {
              break;
            }
        }

      if (j != frame->device_count)
        {
          if (frame->devices[j].identity.generation != old->generation ||
              frame->devices[j].identity.descriptor_id !=
                  old->descriptor_id)
            {
              return os_typed_result(OS_CONFIG_CONFLICT);
            }

          continue;
        }

      if (frame->device_count == TYPED_DEVICE_SLOTS)
        {
          return os_typed_result(OS_NO_MEMORY);
        }

      frame->devices[j] = source->devices[i];
      frame->runtime[j] = source->runtime[i];
      frame->runtime[j].backend_retired = false;
      frame->runtime[j].dma_retired = false;
      frame->runtime[j].node_released = false;
      frame->runtime[j].active_requests = 0;
      frame->runtime[j].controls = 0;
      frame->device_count++;
    }

  for (i = 0; i < source->path_count; i++)
    {
      if ((source->paths[i].device_id & 0x8000000000000000ull) == 0)
        {
          continue;
        }

      for (j = 0; j < frame->path_count; j++)
        {
          if (frame->paths[j].device_id ==
                source->paths[i].device_id &&
              frame->paths[j].generation ==
                source->paths[i].generation &&
              strcmp(frame->paths[j].path, source->paths[i].path) == 0)
            {
              break;
            }
        }

      if (j != frame->path_count)
        {
          continue;
        }

      if (frame->path_count == OS_CFG_CORE_PUBLISHED_PATHS)
        {
          return os_typed_result(OS_NO_MEMORY);
        }

      frame->paths[frame->path_count++] = source->paths[i];
    }

  for (i = 0; i < frame->device_count; i++)
    {
      const struct os_typed_registry_instance *item =
          &frame->devices[i].identity;
      if ((item->device_id & 0x8000000000000000ull) == 0)
        {
          continue;
        }

      found = false;
      for (j = 0; j < frame->device_count; j++)
        {
          if (frame->devices[j].identity.device_id ==
              item->parent_device_id)
            {
              for (k = 0; k < source->device_count; k++)
                {
                  if (source->devices[k].identity.device_id ==
                        item->parent_device_id &&
                      source->devices[k].identity.generation ==
                        frame->devices[j].identity.generation &&
                      source->devices[k].identity.descriptor_id ==
                        frame->devices[j].identity.descriptor_id &&
                      source->devices[k].identity.family_id ==
                        frame->devices[j].identity.family_id &&
                      source->devices[k].identity.binding_id ==
                        frame->devices[j].identity.binding_id &&
                      source->devices[k].identity.role ==
                        frame->devices[j].identity.role &&
                      source->devices[k].identity.state ==
                        OS_DEVICE_STATE_READY)
                    {
                      found = true;
                      break;
                    }
                }

              break;
            }
        }

      if (!found)
        {
          return os_typed_result(OS_BUSY);
        }

      for (j = 0; j < source->device_count; j++)
        {
          if (source->devices[j].resolved_backend ==
              frame->devices[i].resolved_backend)
            {
              for (k = 0; k < frame->device_count; k++)
                {
                  if (frame->devices[k].identity.device_id ==
                      source->devices[j].identity.device_id &&
                      frame->devices[k].identity.generation ==
                      source->devices[j].identity.generation)
                    {
                      frame->devices[i].resolved_backend =
                          &frame->devices[k].backend;
                      break;
                    }
                }

              if (k == frame->device_count)
                {
                  return os_typed_result(OS_CONFIG_CONFLICT);
                }

              break;
            }
        }
    }

  return os_typed_result(OS_OK);
}

os_result os_typed_publication_prepare(os_registry_epoch_transition *transition,
    os_runtime_service_transition *services,
    const os_platform_snapshot *snapshot, os_platform_report *actual_candidate,
    const os_registry_publish_state *states, uint32_t state_count,
    uint32_t stage_kind, os_typed_publication_stage **out)
{
  os_typed_publication_frame *frame;
  os_typed_publication_frame *source;
  const os_platform_device *devices;
  const os_platform_resource *resources;
  const os_platform_dependency *dependencies;
  const os_registry_publish_state *status;
  const os_spi_target_connection *spi_connection;
  os_epoch report_epoch;
  os_result result;
  irqstate_t flags;
  uint32_t device_count;
  uint32_t resource_count;
  uint32_t dependency_count;
  uint32_t expected_states;
  uint32_t i;
  uint32_t j;
  bool had_actual = actual_candidate != NULL;
  bool transition_matches;

  if (out == NULL || snapshot == NULL ||
      (state_count != 0 && states == NULL) ||
      stage_kind < OS_TYPED_PUBLICATION_BOOT_ONLY ||
      stage_kind > OS_TYPED_PUBLICATION_DEVICE_STATE_UPDATE ||
      ((stage_kind == OS_TYPED_PUBLICATION_SWITCH ||
        stage_kind == OS_TYPED_PUBLICATION_RESTORE) &&
       actual_candidate == NULL))
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (g_publication_stage.used)
    {
      return os_typed_result(OS_BUSY);
    }

  flags = spin_lock_irqsave(&g_publication_lock);
  source = g_publication_active;
  transition_matches = typed_publication_transition_matches(
      transition, snapshot, stage_kind, source);
  spin_unlock_irqrestore(&g_publication_lock, flags);
  if (!transition_matches)
    {
      return os_typed_result(OS_CONFIG_CONFLICT);
    }

  if (stage_kind == OS_TYPED_PUBLICATION_SWITCH ||
      stage_kind == OS_TYPED_PUBLICATION_RESTORE)
    {
      result = stage_kind == OS_TYPED_PUBLICATION_RESTORE ?
          os_typed_services_transition_restore_ready(
              services, transition->source_frame, transition->affected,
              transition->affected_count) :
          os_typed_services_transition_frozen(
              services, transition->source_frame, transition->affected,
              transition->affected_count);
      if (result.code != OS_OK)
        {
          return result;
        }

      if (os_typed_registry_affected_busy(source,
                                          transition->affected,
                                          transition->affected_count))
        {
          return os_typed_result(OS_BUSY);
        }

      if (transition->affected_count != 0)
        {
          result = os_typed_dma_preflight_devices(
              transition->affected, transition->affected_count);
          if (result.code != OS_OK)
            {
              return result;
            }
        }

      result = os_typed_resource_affected_idle(source,
          transition->affected, transition->affected_count);
      if (result.code != OS_OK)
        {
          return result;
        }
    }

  result = os_typed_config_snapshot_tables(snapshot, &resources,
                                            &resource_count, &dependencies,
                                            &dependency_count, &devices,
                                            &device_count);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (device_count > TYPED_DEVICE_SLOTS ||
      resource_count > OS_CFG_RESOURCES_NODES ||
      dependency_count > OS_CFG_RESOURCES_EDGES)
    {
      return os_typed_result(OS_NO_MEMORY);
    }

  (void)resources;
  (void)dependencies;

  if (stage_kind == OS_TYPED_PUBLICATION_BOOT_READY &&
      g_publication_build == NULL && source != NULL)
    {
      result = typed_publication_clone_source(source, snapshot, true);
      if (result.code != OS_OK)
        {
          return result;
        }
    }

  if (stage_kind == OS_TYPED_PUBLICATION_RESTORE &&
      g_publication_build == NULL)
    {
      result = typed_publication_clone_source(
          transition->source_frame, snapshot, false);
      if (result.code != OS_OK)
        {
          return result;
        }
    }

  frame = g_publication_build;
  if (frame == NULL)
    {
      result = os_typed_snapshot_retain(snapshot);
      if (result.code != OS_OK)
        {
          return result;
        }

      flags = spin_lock_irqsave(&g_publication_lock);
      for (i = 0; i < OS_CFG_PLATFORM_PUBLICATION_FRAMES; i++)
        {
          if (!g_publication_frames[i].used)
            {
              frame = &g_publication_frames[i];
              frame->used = true;
              frame->references = 1;
              frame->snapshot = snapshot;
              typed_publication_assign_storage(frame, i);
              break;
            }
        }

      spin_unlock_irqrestore(&g_publication_lock, flags);
      if (frame == NULL)
        {
          os_platform_snapshot_release((os_platform_snapshot *)snapshot);
          return os_typed_result(OS_NO_MEMORY);
        }

      g_publication_build = frame;
    }

  if (frame->snapshot != snapshot)
    {
      return os_typed_result(OS_BUSY);
    }

  if (stage_kind == OS_TYPED_PUBLICATION_SWITCH ||
      stage_kind == OS_TYPED_PUBLICATION_RESTORE)
    {
      result = typed_publication_copy_dynamic(source, frame);
      if (result.code != OS_OK)
        {
          return result;
        }

      for (i = 0; i < frame->device_count; i++)
        {
          if ((frame->devices[i].identity.device_id &
               0x8000000000000000ull) != 0 &&
              typed_affected(transition,
                  frame->devices[i].identity.device_id))
            {
              return os_typed_result(OS_BUSY);
            }
        }
    }

  expected_states = 0;
  for (i = 0; i < device_count; i++)
    {
      bool found = false;
      if (!devices[i].enabled)
        {
          continue;
        }

      expected_states++;
      for (j = 0; j < frame->device_count; j++)
        {
          if (frame->devices[j].identity.device_id == devices[i].device_id)
            {
              found = true;
              break;
            }
        }

      if (!found)
        {
          return os_typed_result(OS_CONFIG_CONFLICT);
        }
    }

  if (expected_states > frame->device_count ||
      (stage_kind <= OS_TYPED_PUBLICATION_BOOT_READY &&
       expected_states != frame->device_count))
    {
      return os_typed_result(OS_CONFIG_CONFLICT);
    }

  flags = spin_lock_irqsave(&g_publication_lock);
  source = g_publication_active;
  if (!typed_publication_transition_matches(transition, snapshot,
                                             stage_kind, source) ||
      g_publication_last_epoch == UINT64_MAX)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      return os_typed_result(OS_CONFIG_CONFLICT);
    }

  spin_unlock_irqrestore(&g_publication_lock, flags);
  if (stage_kind == OS_TYPED_PUBLICATION_SWITCH ||
      stage_kind == OS_TYPED_PUBLICATION_RESTORE ||
      stage_kind == OS_TYPED_PUBLICATION_DYNAMIC_ADD ||
      stage_kind == OS_TYPED_PUBLICATION_DYNAMIC_REMOVE ||
      stage_kind == OS_TYPED_PUBLICATION_DEVICE_STATE_UPDATE)
    {
      if (transition != &g_transition || !transition->used ||
          !os_typed_registry_gate_is_closed())
        {
          return os_typed_result(OS_INVALID_CONTEXT);
        }

      expected_states = transition->affected_count;
    }
  else
    {
      expected_states = frame->device_count;
    }

  if (state_count != expected_states)
    {
      return os_typed_result(OS_CONFIG_CONFLICT);
    }

  for (i = 0; i < state_count; i++)
    {
      if (states[i].device_id == 0 || states[i].reserved != 0 ||
          (((stage_kind != OS_TYPED_PUBLICATION_BOOT_ONLY &&
             stage_kind != OS_TYPED_PUBLICATION_BOOT_READY) ||
            (states[i].state != OS_DEVICE_STATE_REGISTERED &&
             states[i].state != OS_DEVICE_STATE_INITIALIZING)) &&
           states[i].state != OS_DEVICE_STATE_READY &&
           states[i].state != OS_DEVICE_STATE_FAILED &&
           states[i].state != OS_DEVICE_STATE_SUSPENDED &&
           states[i].state != OS_DEVICE_STATE_REMOVED))
        {
          return os_typed_result(OS_CONFIG_CONFLICT);
        }

      for (j = i + 1; j < state_count; j++)
        {
          if (states[i].device_id == states[j].device_id)
            {
              return os_typed_result(OS_CONFIG_CONFLICT);
            }
        }

      if (transition != NULL && transition->used &&
          (stage_kind == OS_TYPED_PUBLICATION_SWITCH ||
           stage_kind == OS_TYPED_PUBLICATION_RESTORE ||
           stage_kind == OS_TYPED_PUBLICATION_DYNAMIC_ADD ||
           stage_kind == OS_TYPED_PUBLICATION_DYNAMIC_REMOVE ||
           stage_kind == OS_TYPED_PUBLICATION_DEVICE_STATE_UPDATE) &&
          !typed_affected(transition, states[i].device_id))
        {
          return os_typed_result(OS_CONFIG_CONFLICT);
        }
    }

  for (i = 0; i < frame->device_count; i++)
    {
      status = typed_publish_state_find(states, state_count,
          frame->devices[i].identity.device_id);
      if (status != NULL)
        {
          frame->devices[i].identity.state = status->state;
          frame->devices[i].reason = status->reason;
        }
      else if (source != NULL)
        {
          for (j = 0; j < source->device_count; j++)
            {
              if (source->devices[j].identity.device_id ==
                  frame->devices[i].identity.device_id &&
                  source->devices[j].identity.generation ==
                  frame->devices[i].identity.generation)
                {
                  frame->devices[i].identity.state =
                      source->devices[j].identity.state;
                  frame->devices[i].reason = source->devices[j].reason;
                  break;
                }
            }

          if (j == source->device_count)
            {
              return os_typed_result(OS_CONFIG_CONFLICT);
            }
        }
      else
        {
          return os_typed_result(OS_CONFIG_CONFLICT);
        }

      if (frame->devices[i].identity.state == OS_DEVICE_STATE_READY &&
          frame->devices[i].resolved_backend == NULL)
        {
          const struct os_typed_registry_instance *target =
              &frame->devices[i].identity;
          const struct os_compiled_interface_template_index *template;
          const struct os_compiled_interface_entry *row;

          template = typed_compiled_template(target->family_id,
              target->binding_id, target->role);
          if (target->family_id != OS_FAMILY_SPI ||
              target->binding_id != OS_BINDING_SPI_TARGET ||
              template == NULL || template->count != 1 ||
              target->interface_count != 1 ||
              target->interfaces == NULL || target->template_rows == NULL)
            {
              return os_typed_result(OS_UNAVAILABLE);
            }

          row = &target->template_rows[
              target->interfaces[0].template_index];
          if (row->adapter_module_id != template->module_id ||
              row->adapter_binding_id != target->binding_id)
            {
              return os_typed_result(OS_CONFIG_CONFLICT);
            }

          result = os_typed_snapshot_spi_target_connection_get(snapshot,
              frame->devices[i].identity.descriptor_id,
              &spi_connection);
          if (result.code != OS_OK || spi_connection == NULL ||
              spi_connection->controller_device_id == 0)
            {
              return result.code == OS_OK ?
                     os_typed_result(OS_CONFIG_CONFLICT) : result;
            }

          for (j = 0; j < frame->device_count; j++)
            {
              if (frame->devices[j].identity.device_id ==
                      spi_connection->controller_device_id &&
                  target->parent_device_id ==
                      frame->devices[j].identity.device_id &&
                  frame->devices[j].identity.family_id == OS_FAMILY_SPI &&
                  frame->devices[j].identity.binding_id ==
                      OS_BINDING_FAMILY_BASE + OS_FAMILY_SPI &&
                  frame->devices[j].backend.adapter_module_id ==
                      template->module_id &&
                  frame->devices[j].backend_registered)
                {
                  frame->devices[i].resolved_backend =
                      &frame->devices[j].backend;
                  break;
                }
            }

          if (j == frame->device_count)
            {
              return os_typed_result(OS_CONFIG_CONFLICT);
            }
        }
    }

  for (i = 0; i < frame->device_count; i++)
    {
      if ((frame->devices[i].identity.device_id &
           0x8000000000000000ull) == 0 ||
          frame->devices[i].identity.state != OS_DEVICE_STATE_READY)
        {
          continue;
        }

      for (j = 0; j < frame->device_count; j++)
        {
          if (frame->devices[j].identity.device_id ==
              frame->devices[i].identity.parent_device_id &&
              frame->devices[j].identity.state == OS_DEVICE_STATE_READY)
            {
              break;
            }
        }

      if (j == frame->device_count)
        {
          return os_typed_result(OS_CONFIG_CONFLICT);
        }
    }

  if (actual_candidate != NULL)
    {
      result = os_typed_report_epoch(actual_candidate, &report_epoch);
      if (result.code != OS_OK || report_epoch != 0)
        {
          return os_typed_result(OS_CONFIG_CONFLICT);
        }

      result = os_typed_report_stage_retain(actual_candidate);
    }
  else
    {
      result = os_typed_report_reserve_candidate(&actual_candidate);
    }

  if (result.code != OS_OK)
    {
      return result;
    }

  frame->report = actual_candidate;
  g_publication_stage.used = true;
  g_publication_stage.sealed = false;
  g_publication_stage.attached = had_actual;
  g_publication_stage.effects_started = false;
  g_publication_stage.reserved_epoch = 0;
  g_publication_stage.kind = stage_kind;
  g_publication_stage.transition = transition;
  g_publication_stage.services = services;
  g_publication_stage.frame = frame;
  g_publication_stage.source_epoch = source == NULL ? 0 : source->epoch;
  g_publication_stage.reserved_report = actual_candidate;
  g_publication_build = NULL;
  *out = &g_publication_stage;
  return os_typed_result(OS_OK);
}

os_result os_typed_publication_seal_irreversible(
    os_typed_publication_stage *stage)
{
  os_result result;
  irqstate_t flags;

  if (stage != &g_publication_stage || !stage->used || stage->sealed ||
      stage->kind != OS_TYPED_PUBLICATION_BOOT_READY ||
      stage->frame == NULL || !os_typed_registry_gate_is_closed())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  if (bsp_typed_fatal_memory_loss == NULL ||
      stage->reserved_report == NULL || stage->attached ||
      stage->frame->graph != &stage->frame->graph_header ||
      stage->frame->graph_header.lifecycle != OS_RESOURCE_GRAPH_STAGED)
    {
      return os_typed_result(OS_UNAVAILABLE);
    }

  result = os_typed_internal_range_check(&stage, sizeof(stage));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_pool_placement_check();
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_resource_boot_adopt_preflight(stage);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = typed_publication_paths_prepare(stage);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_publication_lock);
  if (!typed_publication_transition_matches(stage->transition,
                                             stage->frame->snapshot,
                                             stage->kind,
                                             g_publication_active) ||
      g_publication_last_epoch == UINT64_MAX ||
      stage->frame->references != 1 ||
      (g_publication_active == NULL ? 0 :
       g_publication_active->epoch) != stage->source_epoch)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      os_typed_namespace_stage_claim_cancel(&stage->path_claim);
      return os_typed_result(OS_CONFIG_CONFLICT);
    }

  stage->reserved_epoch = g_publication_last_epoch + 1;
  stage->sealed = true;
  spin_unlock_irqrestore(&g_publication_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_publication_mark_irreversible_effects(
    os_typed_publication_stage *stage)
{
  if (stage != &g_publication_stage || !stage->used || !stage->sealed ||
      stage->kind != OS_TYPED_PUBLICATION_BOOT_READY ||
      !stage->path_claim.active || stage->effects_started)
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  stage->effects_started = true;
  return os_typed_result(OS_OK);
}

os_result os_typed_publication_preflight_reversible(
    os_typed_publication_stage *stage)
{
  os_result result;
  irqstate_t flags;

  if (stage != &g_publication_stage || !stage->used || stage->sealed ||
      stage->frame == NULL || stage->path_claim.active ||
      !stage->attached || stage->reserved_report == NULL ||
      stage->frame->report != stage->reserved_report ||
      (stage->kind != OS_TYPED_PUBLICATION_SWITCH &&
       stage->kind != OS_TYPED_PUBLICATION_RESTORE) ||
      stage->frame->graph != &stage->frame->graph_header ||
      stage->frame->graph_header.lifecycle != OS_RESOURCE_GRAPH_STAGED ||
      !os_typed_registry_gate_is_closed())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  result = typed_publication_paths_prepare(stage);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_publication_lock);
  if (!typed_publication_transition_matches(stage->transition,
                                             stage->frame->snapshot,
                                             stage->kind,
                                             g_publication_active) ||
      g_publication_last_epoch == UINT64_MAX ||
      stage->frame->references != 1)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      os_typed_namespace_stage_claim_cancel(&stage->path_claim);
      return os_typed_result(OS_CONFIG_CONFLICT);
    }

  stage->reserved_epoch = g_publication_last_epoch + 1;
  spin_unlock_irqrestore(&g_publication_lock, flags);
  return os_typed_result(OS_OK);
}
os_result os_typed_publication_attach_actual(
    os_typed_publication_stage *stage,
    os_platform_report *actual_candidate)
{
  os_epoch epoch;
  os_result result;

  if (stage != &g_publication_stage || !stage->used ||
      (stage->kind != OS_TYPED_PUBLICATION_BOOT_ONLY &&
       stage->kind != OS_TYPED_PUBLICATION_BOOT_READY &&
       stage->kind != OS_TYPED_PUBLICATION_SWITCH &&
       stage->kind != OS_TYPED_PUBLICATION_RESTORE) ||
      (stage->kind == OS_TYPED_PUBLICATION_BOOT_READY && !stage->sealed) ||
      ((stage->kind == OS_TYPED_PUBLICATION_SWITCH ||
        stage->kind == OS_TYPED_PUBLICATION_RESTORE) &&
       !stage->path_claim.active) || stage->attached ||
      actual_candidate == NULL ||
      actual_candidate != stage->reserved_report)
    {
      return typed_publication_stage_error(stage,
          os_typed_result(OS_INVALID_ARGUMENT), 1);
    }

  result = os_typed_report_epoch(actual_candidate, &epoch);
  if (result.code != OS_OK || epoch != 0)
    {
      return typed_publication_stage_error(stage,
          os_typed_result(OS_CONFIG_CONFLICT), 2);
    }

  stage->frame->report = actual_candidate;
  stage->attached = true;
  return os_typed_result(OS_OK);
}

os_result os_typed_publication_commit(os_typed_publication_stage *stage,
    os_registry_publication_result *out)
{
  os_typed_publication_frame *old;
  os_typed_publication_frame *frame;
  os_typed_publication_frame *drain_source;
  os_result result;
  irqstate_t flags;
  os_epoch next_epoch;
  uint32_t report_refs;
  uint32_t i;
  int error;

  if (stage != &g_publication_stage || !stage->used ||
      stage->frame == NULL || !stage->attached ||
      stage->frame->graph != &stage->frame->graph_header ||
      stage->frame->graph_header.lifecycle != OS_RESOURCE_GRAPH_STAGED ||
      out == NULL || out->abi.abi_size < sizeof(*out) ||
      out->abi.abi_major != 1 ||
      !os_typed_registry_gate_is_closed())
    {
      return typed_publication_stage_error(stage,
          os_typed_result(OS_INVALID_CONTEXT), 3);
    }

  frame = stage->frame;
  if (stage->kind == OS_TYPED_PUBLICATION_BOOT_ONLY)
    {
      result = os_typed_resource_boot_adopt_preflight(stage);
      if (result.code != OS_OK)
        {
          return result;
        }
    }

  if (stage->kind == OS_TYPED_PUBLICATION_SWITCH ||
      stage->kind == OS_TYPED_PUBLICATION_RESTORE)
    {
      if (stage->transition == NULL)
        {
          return os_typed_result(OS_INVALID_CONTEXT);
        }

      drain_source = stage->kind == OS_TYPED_PUBLICATION_RESTORE ?
          g_publication_active : stage->transition->source_frame;
      result = stage->kind == OS_TYPED_PUBLICATION_RESTORE ?
          os_typed_services_transition_restore_ready(
              stage->services, stage->transition->source_frame,
              stage->transition->affected,
              stage->transition->affected_count) :
          os_typed_services_transition_frozen(
              stage->services, stage->transition->source_frame,
              stage->transition->affected,
              stage->transition->affected_count);
      if (result.code != OS_OK)
        {
          return result;
        }

      if (os_typed_registry_affected_busy(
              drain_source,
              stage->transition->affected,
              stage->transition->affected_count))
        {
          return os_typed_result(OS_BUSY);
        }

      result = os_typed_resource_source_ledger_drained(
          drain_source,
          stage->transition->affected,
          stage->transition->affected_count);
      if (result.code != OS_OK)
        {
          return result;
        }
    }

  flags = spin_lock_irqsave(&g_publication_lock);
  if (!typed_publication_transition_matches(stage->transition,
                                             frame->snapshot,
                                             stage->kind,
                                             g_publication_active) ||
      g_publication_last_epoch == UINT64_MAX ||
      (g_publication_active == NULL ? 0 :
       g_publication_active->epoch) != stage->source_epoch)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      return typed_publication_stage_error(stage,
          os_typed_result(OS_CONFIG_CONFLICT), 4);
    }

  next_epoch = g_publication_last_epoch + 1;
  spin_unlock_irqrestore(&g_publication_lock, flags);
  for (i = 0; i < frame->device_count; i++)
    {
      frame->devices[i].identity.epoch = next_epoch;
      frame->runtime[i].diagnostics.epoch = next_epoch;
      if (frame->devices[i].backend_registered)
        {
          frame->devices[i].backend.epoch = next_epoch;
        }
    }

  if (!stage->path_claim.active)
    {
      if (stage->kind == OS_TYPED_PUBLICATION_SWITCH ||
          stage->kind == OS_TYPED_PUBLICATION_RESTORE)
        {
          return os_typed_result(OS_INVALID_CONTEXT);
        }

      result = typed_publication_paths_prepare(stage);
      if (result.code != OS_OK)
        {
          return result;
        }
    }

  error = os_typed_namespace_stage_claim_commit_begin(&stage->path_claim);
  if (error < 0)
    {
      if (stage->sealed)
        {
          os_typed_publication_fail_irreversible(stage, 0, 5);
        }

      if (!stage->sealed)
        {
          os_typed_namespace_stage_claim_cancel(&stage->path_claim);
        }

      return typed_publication_claim_error(error);
    }

  flags = spin_lock_irqsave(&g_publication_lock);
  old = g_publication_active;
  if (!typed_publication_transition_matches(stage->transition,
                                             frame->snapshot,
                                             stage->kind, old) ||
      (old == NULL ? 0 : old->epoch) != stage->source_epoch ||
      g_publication_last_epoch == UINT64_MAX ||
      stage->reserved_epoch != 0 && stage->reserved_epoch !=
          g_publication_last_epoch + 1)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      if (stage->sealed)
        {
          os_typed_publication_fail_irreversible(stage, 0, 6);
        }

      os_typed_namespace_stage_claim_end(&stage->path_claim);
      return os_typed_result(OS_CONFIG_CONFLICT);
    }

  if (next_epoch != g_publication_last_epoch + 1)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      if (stage->sealed)
        {
          os_typed_publication_fail_irreversible(stage, 0, 7);
        }

      os_typed_namespace_stage_claim_end(&stage->path_claim);
      return os_typed_result(OS_BUSY);
    }

  if (frame->references != 1)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      if (stage->sealed)
        {
          os_typed_publication_fail_irreversible(stage, 0, 8);
        }

      os_typed_namespace_stage_claim_end(&stage->path_claim);
      return os_typed_result(OS_BUSY);
    }

  result = os_typed_report_stage_bind(frame->report, frame, next_epoch,
                                      &report_refs);
  if (result.code != OS_OK)
    {
      spin_unlock_irqrestore(&g_publication_lock, flags);
      if (stage->sealed)
        {
          os_typed_publication_fail_irreversible(stage, 0, 9);
        }

      os_typed_namespace_stage_claim_end(&stage->path_claim);
      return result;
    }

  if (report_refs > UINT32_MAX - frame->references)
    {
      /* Stage bind acquired the report/frame association. This is only
       * reachable if its reference-count invariant was violated. */
      spin_unlock_irqrestore(&g_publication_lock, flags);
      if (stage->sealed)
        {
          os_typed_publication_fail_irreversible(stage, 0, 10);
        }

      os_typed_namespace_stage_claim_end(&stage->path_claim);
      return os_typed_result(OS_CONFIG_CONFLICT);
    }

  frame->references += report_refs;
  frame->epoch = next_epoch;
  frame->graph_header.epoch = next_epoch;
  frame->graph_header.lifecycle = OS_RESOURCE_GRAPH_PUBLISHED;
  frame->committed = true;
  if (old != NULL)
    {
      for (i = 0; i < old->device_count; i++)
        {
          uint32_t j;
          for (j = 0; j < frame->device_count; j++)
            {
              if (old->devices[i].identity.device_id ==
                    frame->devices[j].identity.device_id &&
                  old->devices[i].identity.generation ==
                    frame->devices[j].identity.generation &&
                  old->devices[i].identity.descriptor_id ==
                    frame->devices[j].identity.descriptor_id &&
                  old->devices[i].backend.context ==
                    frame->devices[j].backend.context &&
                  frame->devices[j].backend_registered)
                {
                  old->runtime[i].backend_retired = true;
                  break;
                }
            }
        }

      old->retired = true;
    }

  /* All readers capture this one pointer under the same publication gate. */
  __atomic_store_n(&g_publication_active, frame, __ATOMIC_RELEASE);
  g_publication_last_epoch = next_epoch;
  if (stage->transition == &g_transition)
    {
      g_transition.published = true;
      g_transition.effective_epoch = next_epoch;
      if (stage->kind == OS_TYPED_PUBLICATION_BOOT_READY)
        {
          g_transition.boot_ready_published = true;
        }
    }

  if (stage->kind == OS_TYPED_PUBLICATION_BOOT_ONLY &&
      stage->transition == &g_transition)
    {
      g_transition.source_frame = frame;
      g_transition.source_epoch = next_epoch;
    }

  stage->used = false;
  spin_unlock_irqrestore(&g_publication_lock, flags);
  for (i = 0; i < frame->device_count; i++)
    {
      if ((frame->devices[i].identity.device_id &
           0x8000000000000000ull) != 0)
        {
          os_typed_registry_dynamic_frame_added(
              frame->devices[i].identity.device_id,
              frame->devices[i].identity.generation);
        }
    }

  os_typed_namespace_stage_claim_end(&stage->path_claim);
  if (stage->kind == OS_TYPED_PUBLICATION_BOOT_ONLY ||
      stage->kind == OS_TYPED_PUBLICATION_BOOT_READY)
    {
      os_typed_resource_boot_adopt(frame);
    }

  for (i = 0; i < frame->device_count; i++)
    {
      if (frame->devices[i].backend_registered &&
          frame->devices[i].backend.publication_committed != NULL)
        {
          frame->devices[i].backend.publication_committed(
              frame->devices[i].backend.context,
              frame->devices[i].identity.descriptor_id,
              frame->devices[i].identity.generation, next_epoch);
        }
    }

  out->effective_epoch = next_epoch;
  out->affected_count = stage->transition == NULL ? frame->device_count :
                        stage->transition->affected_count;
  out->reserved = 0;

  if (old != NULL &&
      !(stage->kind == OS_TYPED_PUBLICATION_BOOT_READY &&
        stage->transition == &g_transition &&
        g_transition.source_frame == old))
    {
      result = typed_publication_release_one(old);
      if (result.code != OS_OK)
        {
          /* The new frame is already authoritative. Keep the retired slot
           * and retry its disposal; never report a false pre-commit failure. */
          g_publication_retire_error = result;
        }
    }

  return os_typed_result(OS_OK);
}

static os_result typed_publication_final_states(
    os_typed_publication_stage *stage,
    const os_registry_publish_state *states, uint32_t count)
{
  os_typed_publication_frame *frame = stage->frame;
  const os_registry_publish_state *status;
  uint32_t expected = stage->kind == OS_TYPED_PUBLICATION_SWITCH ||
                      stage->kind == OS_TYPED_PUBLICATION_RESTORE ||
                      stage->kind == OS_TYPED_PUBLICATION_DYNAMIC_ADD ||
                      stage->kind == OS_TYPED_PUBLICATION_DYNAMIC_REMOVE ||
                      stage->kind == OS_TYPED_PUBLICATION_DEVICE_STATE_UPDATE ?
                      stage->transition->affected_count : frame->device_count;
  uint32_t i;
  uint32_t j;

  if (count != expected || (count != 0 && states == NULL))
    {
      return os_typed_result(OS_CONFIG_CONFLICT);
    }

  for (i = 0; i < count; i++)
    {
      if (states[i].device_id == 0 || states[i].reserved != 0 ||
          (((stage->kind != OS_TYPED_PUBLICATION_BOOT_ONLY &&
             stage->kind != OS_TYPED_PUBLICATION_BOOT_READY) ||
            (states[i].state != OS_DEVICE_STATE_REGISTERED &&
             states[i].state != OS_DEVICE_STATE_INITIALIZING)) &&
           states[i].state != OS_DEVICE_STATE_READY &&
           states[i].state != OS_DEVICE_STATE_FAILED &&
           states[i].state != OS_DEVICE_STATE_SUSPENDED &&
           states[i].state != OS_DEVICE_STATE_REMOVED))
        {
          return os_typed_result(OS_CONFIG_CONFLICT);
        }

      for (j = i + 1; j < count; j++)
        {
          if (states[i].device_id == states[j].device_id)
            {
              return os_typed_result(OS_CONFIG_CONFLICT);
            }
        }

      if ((stage->kind == OS_TYPED_PUBLICATION_SWITCH ||
           stage->kind == OS_TYPED_PUBLICATION_RESTORE ||
           stage->kind == OS_TYPED_PUBLICATION_DYNAMIC_ADD ||
           stage->kind == OS_TYPED_PUBLICATION_DYNAMIC_REMOVE ||
           stage->kind == OS_TYPED_PUBLICATION_DEVICE_STATE_UPDATE) &&
          !typed_affected(stage->transition, states[i].device_id))
        {
          return os_typed_result(OS_CONFIG_CONFLICT);
        }

      for (j = 0; j < frame->device_count; j++)
        {
          if (frame->devices[j].identity.device_id == states[i].device_id)
            {
              break;
            }
        }

      if (j == frame->device_count)
        {
          const struct os_typed_registry_instance *removed;
          const os_typed_publication_frame *previous =
              stage->kind == OS_TYPED_PUBLICATION_RESTORE ?
              g_publication_active : stage->transition->source_frame;
          if (states[i].state != OS_DEVICE_STATE_REMOVED ||
              stage->transition == NULL ||
              previous == NULL ||
              os_typed_publication_find_device(
                  previous, states[i].device_id,
                  0, &removed).code != OS_OK)
            {
              return os_typed_result(OS_CONFIG_CONFLICT);
            }
        }
      else if (states[i].state == OS_DEVICE_STATE_READY &&
               frame->devices[j].resolved_backend == NULL)
        {
          return os_typed_result(OS_CONFIG_CONFLICT);
        }
    }

  if (stage->kind == OS_TYPED_PUBLICATION_SWITCH ||
      stage->kind == OS_TYPED_PUBLICATION_RESTORE ||
      stage->kind == OS_TYPED_PUBLICATION_DYNAMIC_ADD ||
      stage->kind == OS_TYPED_PUBLICATION_DYNAMIC_REMOVE ||
      stage->kind == OS_TYPED_PUBLICATION_DEVICE_STATE_UPDATE)
    {
      for (i = 0; i < stage->transition->affected_count; i++)
        {
          if (typed_publish_state_find(states, count,
              stage->transition->affected[i]) == NULL)
            {
              return os_typed_result(OS_CONFIG_CONFLICT);
            }
        }
    }

  for (i = 0; i < frame->device_count; i++)
    {
      status = typed_publish_state_find(states, count,
          frame->devices[i].identity.device_id);
      if (status == NULL)
        {
          if (stage->kind == OS_TYPED_PUBLICATION_SWITCH ||
              stage->kind == OS_TYPED_PUBLICATION_RESTORE ||
              stage->kind == OS_TYPED_PUBLICATION_DYNAMIC_ADD ||
              stage->kind == OS_TYPED_PUBLICATION_DYNAMIC_REMOVE ||
              stage->kind == OS_TYPED_PUBLICATION_DEVICE_STATE_UPDATE)
            {
              continue;
            }

          return os_typed_result(OS_CONFIG_CONFLICT);
        }

      frame->devices[i].identity.state = status->state;
      frame->devices[i].reason = status->reason;
    }

  return os_typed_result(OS_OK);
}

static os_result typed_registry_epoch_publish_stage(
    os_registry_epoch_transition *transition,
    const os_platform_report *actual_report,
    const os_registry_publish_state *states, uint32_t count,
    os_registry_publication_result *out, uint32_t kind)
{
  os_typed_publication_stage *stage = &g_publication_stage;
  os_result result;

  if (transition != &g_transition || !transition->used ||
      actual_report == NULL || !stage->used ||
      stage->transition != transition || stage->kind != kind)
    {
      return typed_publication_stage_error(stage,
          os_typed_result(OS_INVALID_CONTEXT), 13);
    }

  result = typed_publication_final_states(stage, states, count);
  if (result.code != OS_OK)
    {
      return typed_publication_stage_error(stage, result, 11);
    }

  if (!stage->attached)
    {
      result = os_typed_publication_attach_actual(
          stage, (os_platform_report *)actual_report);
      if (result.code != OS_OK)
        {
          return result;
        }
    }
  else if (stage->frame->report != actual_report)
    {
      return typed_publication_stage_error(stage,
          os_typed_result(OS_CONFIG_CONFLICT), 12);
    }

  return os_typed_publication_commit(stage, out);
}

os_result os_registry_epoch_publish(os_registry_epoch_transition *transition,
                                    const os_platform_report *actual_report,
                                    const os_registry_publish_state *states,
                                    uint32_t count,
                                    os_registry_publication_result *out)
{
  uint32_t kind = g_publication_stage.kind;
  if (kind == OS_TYPED_PUBLICATION_RESTORE)
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  return typed_registry_epoch_publish_stage(transition, actual_report,
                                            states, count, out, kind);
}

os_result os_registry_epoch_restore(os_registry_epoch_transition *transition,
                                    const os_platform_report *actual_report,
                                    const os_registry_publish_state *states,
                                    uint32_t count,
                                    os_registry_publication_result *out)
{
  return typed_registry_epoch_publish_stage(transition, actual_report,
                                            states, count, out,
                                            OS_TYPED_PUBLICATION_RESTORE);
}

os_result os_registry_epoch_finish(os_registry_epoch_transition *transition)
{
  os_typed_publication_frame *active;
  os_epoch effective_epoch;
  os_result result;
  irqstate_t flags;

  if (transition != &g_transition || !transition->used ||
      g_publication_stage.used)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (transition->owner == NULL && transition->source == NULL &&
      !transition->boot_ready_published)
    {
      return os_typed_result(OS_BUSY);
    }

  flags = spin_lock_irqsave(&g_publication_lock);
  active = g_publication_active;
  effective_epoch = active == NULL ? 0 : active->epoch;
  spin_unlock_irqrestore(&g_publication_lock, flags);
  if (effective_epoch == 0 ||
      (transition->published &&
       effective_epoch != transition->effective_epoch))
    {
      return os_typed_result(OS_BUSY);
    }

  result = os_typed_registry_gate_open(effective_epoch);
  if (result.code != OS_OK)
    {
      return result;
    }

  typed_transition_drop(transition);
  return os_typed_result(OS_OK);
}

os_result os_typed_publication_reap_retired(void)
{
  os_typed_publication_frame *frame;
  os_result result;
  irqstate_t flags;
  uint32_t i;

  for (i = 0; i < OS_CFG_PLATFORM_PUBLICATION_FRAMES; i++)
    {
      flags = spin_lock_irqsave(&g_publication_lock);
      frame = &g_publication_frames[i];
      if (!frame->used || !frame->retired ||
          !frame->retire_release_pending ||
          frame->references != 1)
        {
          spin_unlock_irqrestore(&g_publication_lock, flags);
          continue;
        }

      spin_unlock_irqrestore(&g_publication_lock, flags);
      result = typed_publication_dispose_pending(frame);
      if (result.code != OS_OK)
        {
          g_publication_retire_error = result;
          return result;
        }
    }

  g_publication_retire_error = os_typed_result(OS_OK);
  return os_typed_result(OS_OK);
}

bool os_typed_publication_retire_pending(os_deadline *next_due)
{
  irqstate_t flags;
  uint64_t now;
  uint32_t i;
  bool pending = false;

  if (next_due == NULL)
    {
      return false;
    }

  flags = spin_lock_irqsave(&g_publication_lock);
  for (i = 0; i < OS_CFG_PLATFORM_PUBLICATION_FRAMES; i++)
    {
      if (g_publication_frames[i].used &&
          g_publication_frames[i].retired &&
          g_publication_frames[i].retire_release_pending)
        {
          pending = true;
          break;
        }
    }

  spin_unlock_irqrestore(&g_publication_lock, flags);
  if (pending)
    {
      now = os_typed_now_ns();
      next_due->monotonic_ns =
          now > UINT64_MAX - OS_CFG_DEVICE_MANAGEMENT_TIMEOUT_NS ?
          UINT64_MAX : now + OS_CFG_DEVICE_MANAGEMENT_TIMEOUT_NS;
    }

  return pending;
}

os_result os_typed_publication_abort(os_typed_publication_stage *stage,
    bool hardware_unchanged)
{
  os_typed_publication_frame *frame;
  os_result result;
  irqstate_t flags;

  if (stage != &g_publication_stage || !stage->used ||
      stage->frame == NULL || !hardware_unchanged ||
      stage->effects_started)
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  result = os_typed_resource_boot_abort_preflight(stage);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (stage->path_claim.active)
    {
      os_typed_namespace_stage_claim_cancel(&stage->path_claim);
    }

  frame = stage->frame;
  result = typed_publication_uncommitted_backends_retire(frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (frame->graph_dispose != NULL)
    {
      frame->graph_dispose(frame->graph);
      frame->graph_dispose = NULL;
      frame->graph = NULL;
    }

  if (frame->report != NULL)
    {
      result = os_typed_report_stage_discard(frame->report);
      if (result.code != OS_OK)
        {
          return result;
        }

      frame->report = NULL;
    }

  result = os_platform_snapshot_release(
      (os_platform_snapshot *)frame->snapshot);
  if (result.code != OS_OK)
    {
      return result;
    }

  frame->snapshot = NULL;
  frame->report = NULL;
  frame->graph = NULL;
  frame->graph_dispose = NULL;
  frame->device_count = 0;
  frame->path_count = 0;
  frame->graph_node_count = 0;
  frame->graph_edge_count = 0;
  flags = spin_lock_irqsave(&g_publication_lock);
  frame->references = 0;
  frame->used = false;
  stage->used = false;
  spin_unlock_irqrestore(&g_publication_lock, flags);
  return os_typed_result(OS_OK);
}
