#include "session_private.h"
#include "../config/internal.h"
#include "../platform/memory_internal.h"
#include "../platform/resource_internal.h"
#include "../../../fs/inode/fs_typed_namespace.h"
#include "registry_epoch.h"
#include "publication_internal.h"
#include "registry_layout.h"

#include <string.h>
#include <limits.h>
#include <errno.h>
#include <nuttx/irq.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/diagnostics.h>
#include <nuttx/typed/namespace.h>
#include <nuttx/typed/platform.h>
#include <generated/typed/product_profile.h>

#define TYPED_DEVICE_COUNT OS_CFG_CORE_DYNAMIC_DEVICES

#if TYPED_DEVICE_COUNT > 0
static struct typed_registry_node g_nodes[TYPED_DEVICE_COUNT];
#else
#define g_nodes ((struct typed_registry_node *)NULL)
#endif
#if OS_CFG_CORE_BINDING_REFS > 0
static struct typed_gate_blocker g_blockers[OS_CFG_CORE_BINDING_REFS];
static struct os_device_binding_ref g_binding_refs[OS_CFG_CORE_BINDING_REFS];
#else
#define g_blockers ((struct typed_gate_blocker *)NULL)
#define g_binding_refs ((struct os_device_binding_ref *)NULL)
#endif
static os_device_id g_next_dynamic_device = 0x8000000000000001ull;
static os_descriptor_id g_next_dynamic_descriptor = 0x80000000u;
static bool g_gate_closed;
static os_epoch g_current_epoch;
static sem_t g_gate_changed = SEM_INITIALIZER(0);
static sem_t g_retired_changed = SEM_INITIALIZER(0);
static os_result typed_info(const struct typed_registry_node *node,
                            os_device_info *out);
static os_result typed_session_runtime_locked(
    struct os_session_core *session,
    const struct os_typed_registry_instance **instance,
    struct typed_publication_device_runtime **runtime);

static os_result typed_inode_claim_result(int error)
{
  os_result result;

  result = os_typed_result(error == -ENOMEM ? OS_NO_MEMORY :
                           error == -EINVAL ? OS_INVALID_ARGUMENT :
                           OS_CONFIG_CONFLICT);
  result.detail = (uint32_t)-error;
  return result;
}
static const uint16_t g_family_domains[] =
{
  0, OS_DOMAIN_CAN, OS_DOMAIN_SPI, OS_DOMAIN_I2C, OS_DOMAIN_UART,
  OS_DOMAIN_GPIO, OS_DOMAIN_TIMER, OS_DOMAIN_PWM, OS_DOMAIN_ADC,
  OS_DOMAIN_DAC, OS_DOMAIN_STORAGE, OS_DOMAIN_STORAGE,
  OS_DOMAIN_STORAGE, OS_DOMAIN_MEMORY, OS_DOMAIN_MEMORY, OS_DOMAIN_NET,
  OS_DOMAIN_USB, OS_DOMAIN_USB, OS_DOMAIN_USB, OS_DOMAIN_USB,
  OS_DOMAIN_DISPLAY, OS_DOMAIN_CAMERA, OS_DOMAIN_AUDIO,
  OS_DOMAIN_SENSOR, OS_DOMAIN_RTC, OS_DOMAIN_WDT, OS_DOMAIN_ENTROPY,
  OS_DOMAIN_CRC
};

os_result os_typed_registry_pool_placement_check(void)
{
  os_result result;
#if TYPED_DEVICE_COUNT > 0
  result = os_typed_internal_range_check(g_nodes, sizeof(g_nodes));
  if (result.code != OS_OK)
    {
      return result;
    }
#endif

#if OS_CFG_CORE_BINDING_REFS > 0
  result = os_typed_internal_range_check(g_blockers,
                                          sizeof(g_blockers));
  if (result.code != OS_OK)
    {
      return result;
    }
  result = os_typed_internal_range_check(g_binding_refs,
                                          sizeof(g_binding_refs));
  if (result.code != OS_OK)
    {
      return result;
    }
#endif

  result = os_typed_internal_range_check(&g_gate_changed,
                                          sizeof(g_gate_changed));
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_internal_range_check(&g_retired_changed,
                                          sizeof(g_retired_changed));
  if (result.code != OS_OK)
    {
      return result;
    }

  return os_typed_publication_pool_placement_check();
}
_Static_assert(OS_FAMILY_CAN == 1 && OS_FAMILY_CRC == 27,
               "family catalog must match core02");

static struct typed_registry_node *typed_find_id(os_device_id id)
{
  uint32_t i;

  for (i = 0; i < TYPED_DEVICE_COUNT; i++)
    {
      if (g_nodes[i].used && g_nodes[i].active &&
          g_nodes[i].data.device_id == id)
        {
          return &g_nodes[i];
        }
    }

  return NULL;
}

static struct typed_registry_node *typed_find_any_id(os_device_id id)
{
  uint32_t i;
  for (i = 0; i < TYPED_DEVICE_COUNT; i++)
    {
      if (g_nodes[i].used && g_nodes[i].data.device_id == id)
        {
          return &g_nodes[i];
        }
    }

  return NULL;
}

static bool typed_path_valid_internal(const char *path, bool allow_repeats)
{
  uint32_t length = 0;
  uint32_t part = 0;
  uint32_t offset;
  uint8_t lead;
  uint8_t next;
  uint32_t trail;

  if (path == NULL || path[0] != '/')
    {
      return false;
    }

  while (path[length] != '\0')
    {
      if (length == 255)
        {
          return false;
        }

      if (path[length] == '/')
        {
          if (!allow_repeats && length != 0 &&
              path[length - 1] == '/')
            {
              return false;
            }

          if ((length - part == 1 && path[part] == '.') ||
              (length - part == 2 && path[part] == '.' &&
               path[part + 1] == '.'))
            {
              return false;
            }

          part = length + 1;
        }

      length++;
    }

  if (length <= 1 || path[length - 1] == '/' ||
      (length - part == 1 && path[part] == '.') ||
      (length - part == 2 && path[part] == '.' &&
       path[part + 1] == '.'))
    {
      return false;
    }

  for (offset = 0; offset < length; offset++)
    {
      lead = (uint8_t)path[offset];
      if (lead < 0x80)
        {
          continue;
        }

      trail = lead >= 0xc2 && lead <= 0xdf ? 1 :
              lead >= 0xe0 && lead <= 0xef ? 2 :
              lead >= 0xf0 && lead <= 0xf4 ? 3 : 0;
      if (trail == 0 || offset + trail >= length)
        {
          return false;
        }

      next = (uint8_t)path[offset + 1];
      if ((next & 0xc0) != 0x80 ||
          (lead == 0xe0 && next < 0xa0) ||
          (lead == 0xed && next > 0x9f) ||
          (lead == 0xf0 && next < 0x90) ||
          (lead == 0xf4 && next > 0x8f))
        {
          return false;
        }

      while (trail-- > 0)
        {
          if (((uint8_t)path[++offset] & 0xc0) != 0x80)
            {
              return false;
            }
        }
    }

  return true;
}

static bool typed_path_valid(const char *path)
{
  return typed_path_valid_internal(path, false);
}

static bool typed_lookup_path_valid(const char *path)
{
  return typed_path_valid_internal(path, true);
}

bool os_typed_registry_path_valid(const char *path, bool allow_root)
{
  return (allow_root && path != NULL && path[0] == '/' &&
          path[1] == '\0') || typed_path_valid(path);
}

bool os_typed_registry_lookup_path_valid(const char *path, bool allow_root)
{
  return (allow_root && path != NULL && path[0] == '/' &&
          path[1] == '\0') || typed_lookup_path_valid(path);
}

os_result os_registry_dynamic_reserve(const os_dynamic_device_desc *description,
                                      os_device_info *out)
{
  os_platform_binding_entry binding;
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *parent;
  const os_platform_snapshot *snapshot;
  struct typed_registry_node *slot = NULL;
  os_epoch source_epoch;
  irqstate_t flags;
  os_result result;
  uint32_t i;

  if (description == NULL || out == NULL ||
      description->abi.abi_size < sizeof(*description) ||
      description->abi.abi_major != 1 ||
      out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1 ||
      description->parent_device_id == 0 ||
      description->family_id == 0 || description->binding_id == 0 ||
      description->family_id >= sizeof(g_family_domains) /
                                sizeof(g_family_domains[0]) ||
      description->flags != 0)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  binding.abi.abi_size = sizeof(binding);
  binding.abi.abi_major = 1;
  binding.abi.abi_minor = 0;
  result = os_platform_binding_get(description->binding_id, &binding);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (binding.family_id != description->family_id)
    {
      return os_typed_result(OS_TYPE_MISMATCH);
    }

  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_find_device(frame,
      description->parent_device_id, 0, &parent);
  if (result.code != OS_OK || parent->state != OS_DEVICE_STATE_READY)
    {
      os_typed_publication_release(frame);
      return os_typed_result(OS_UNAVAILABLE);
    }

  snapshot = os_typed_publication_snapshot(frame);
  source_epoch = os_typed_publication_epoch(frame);
  result = os_typed_snapshot_retain(snapshot);
  if (result.code != OS_OK)
    {
      os_typed_publication_release(frame);
      return result;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (g_gate_closed || g_current_epoch != source_epoch)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_platform_snapshot_release((os_platform_snapshot *)snapshot);
      os_typed_publication_release(frame);
      return os_typed_result(OS_UNAVAILABLE);
    }

  if (g_next_dynamic_device >= UINT64_MAX ||
      g_next_dynamic_descriptor == UINT32_MAX)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_platform_snapshot_release((os_platform_snapshot *)snapshot);
      os_typed_publication_release(frame);
      return os_typed_result(OS_NO_MEMORY);
    }

  for (i = 0; i < TYPED_DEVICE_COUNT; i++)
    {
      if (!g_nodes[i].used)
        {
          slot = &g_nodes[i];
          break;
        }
    }

  if (slot == NULL)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_platform_snapshot_release((os_platform_snapshot *)snapshot);
      os_typed_publication_release(frame);
      return os_typed_result(OS_NO_MEMORY);
    }

  memset(slot, 0, sizeof(*slot));
  slot->used = true;
  slot->active = false;
  slot->snapshot = snapshot;
  slot->data.device_id = g_next_dynamic_device++;
  slot->data.parent_device_id = description->parent_device_id;
  slot->data.descriptor_id = g_next_dynamic_descriptor++;
  slot->data.generation = 1;
  slot->data.epoch = source_epoch;
  slot->data.family_id = description->family_id;
  slot->data.binding_id = description->binding_id;
  slot->data.role = description->role;
  slot->data.state = OS_DEVICE_STATE_INITIALIZING;
  slot->diagnostics.device = slot->data.device_id;
  slot->diagnostics.epoch = slot->data.epoch;
  result = typed_info(slot, out);
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  os_typed_publication_release(frame);
  return result;
}

os_result os_typed_dynamic_pair_reserve(
    os_epoch expected_source, os_device_id ready_host_parent,
    const os_typed_dynamic_child_type *card_type,
    const os_typed_dynamic_child_type *block_type,
    os_device_info *card_out, os_device_info *block_out)
{
  os_platform_binding_entry binding;
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *parent;
  const struct os_typed_backend *host_backend;
  const os_platform_snapshot *snapshot;
  struct typed_registry_node *card = NULL;
  struct typed_registry_node *block = NULL;
  os_device_info card_info;
  os_device_info block_info;
  os_result result;
  irqstate_t flags;
  uint32_t i;

  if (expected_source == 0 || ready_host_parent == 0 ||
      card_type == NULL || block_type == NULL ||
      card_out == NULL || block_out == NULL ||
      card_out == block_out ||
      card_out->abi.abi_size < sizeof(*card_out) ||
      card_out->abi.abi_major != 1 ||
      block_out->abi.abi_size < sizeof(*block_out) ||
      block_out->abi.abi_major != 1 ||
      card_type->family_id != OS_FAMILY_NONE ||
      card_type->binding_id != 0 || card_type->role != 0 ||
      block_type->family_id != OS_FAMILY_BLOCK ||
      block_type->binding_id == 0 ||
      block_type->role != OS_DEVICE_ROLE_PRIMARY)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  binding.abi.abi_size = sizeof(binding);
  binding.abi.abi_major = 1;
  binding.abi.abi_minor = 0;
  result = os_platform_binding_get(block_type->binding_id, &binding);
  if (result.code != OS_OK || binding.family_id != OS_FAMILY_BLOCK)
    {
      return result.code == OS_OK ?
             os_typed_result(OS_TYPE_MISMATCH) : result;
    }

  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_find_device(frame, ready_host_parent, 0,
                                             &parent);
  if (result.code != OS_OK ||
      os_typed_publication_epoch(frame) != expected_source ||
      parent->state != OS_DEVICE_STATE_READY ||
      parent->family_id != OS_FAMILY_SD_HOST ||
      parent->role != OS_DEVICE_ROLE_PRIMARY ||
      os_typed_publication_backend(frame, parent->descriptor_id,
          OS_FAMILY_SD_HOST, &host_backend).code != OS_OK ||
      host_backend->context == NULL ||
      host_backend->descriptor_id != parent->descriptor_id ||
      host_backend->epoch != expected_source ||
      host_backend->binding_id != parent->binding_id ||
      host_backend->role != parent->role ||
      host_backend->metadata_child_factory == NULL ||
      host_backend->metadata_child_retire == NULL)
    {
      os_typed_publication_release(frame);
      return os_typed_result(OS_UNAVAILABLE);
    }

  snapshot = os_typed_publication_snapshot(frame);
  result = os_typed_snapshot_retain(snapshot);
  if (result.code != OS_OK)
    {
      os_typed_publication_release(frame);
      return result;
    }

  result = os_typed_snapshot_retain(snapshot);
  if (result.code != OS_OK)
    {
      os_platform_snapshot_release((os_platform_snapshot *)snapshot);
      os_typed_publication_release(frame);
      return result;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (g_gate_closed || g_current_epoch != expected_source ||
      g_next_dynamic_device > UINT64_MAX - 2 ||
      g_next_dynamic_descriptor > UINT32_MAX - 2)
    {
      result = os_typed_result(OS_BUSY);
      goto pair_fail;
    }

  for (i = 0; i < TYPED_DEVICE_COUNT; i++)
    {
      if (!g_nodes[i].used)
        {
          if (card == NULL)
            {
              card = &g_nodes[i];
            }
          else
            {
              block = &g_nodes[i];
              break;
            }
        }
    }

  if (block == NULL)
    {
      result = os_typed_result(OS_NO_MEMORY);
      goto pair_fail;
    }

  memset(card, 0, sizeof(*card));
  memset(block, 0, sizeof(*block));
  card->used = true;
  block->used = true;
  card->snapshot = snapshot;
  block->snapshot = snapshot;
  card->data.device_id = g_next_dynamic_device++;
  block->data.device_id = g_next_dynamic_device++;
  card->data.descriptor_id = g_next_dynamic_descriptor++;
  block->data.descriptor_id = g_next_dynamic_descriptor++;
  card->data.parent_device_id = ready_host_parent;
  block->data.parent_device_id = card->data.device_id;
  card->data.generation = 1;
  block->data.generation = 1;
  card->data.epoch = expected_source;
  block->data.epoch = expected_source;
  card->data.family_id = OS_FAMILY_NONE;
  block->data.family_id = OS_FAMILY_BLOCK;
  block->data.binding_id = block_type->binding_id;
  block->data.role = OS_DEVICE_ROLE_PRIMARY;
  card->data.state = OS_DEVICE_STATE_INITIALIZING;
  block->data.state = OS_DEVICE_STATE_INITIALIZING;
  card_info.abi = card_out->abi;
  block_info.abi = block_out->abi;
  typed_info(card, &card_info);
  typed_info(block, &block_info);
  *card_out = card_info;
  *block_out = block_info;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  os_typed_publication_release(frame);
  return os_typed_result(OS_OK);

pair_fail:
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  os_platform_snapshot_release((os_platform_snapshot *)snapshot);
  os_platform_snapshot_release((os_platform_snapshot *)snapshot);
  os_typed_publication_release(frame);
  return result;
}

os_result os_typed_registry_dynamic_rows_stage(
    os_epoch expected_source, const os_typed_dynamic_child_row *rows,
    const os_platform_snapshot *expected_snapshot,
    const char **stable_paths)
{
  struct typed_registry_node *card;
  struct typed_registry_node *block;
  irqstate_t flags;

  if (expected_source == 0 || rows == NULL ||
      expected_snapshot == NULL || stable_paths == NULL ||
      rows[0].path == NULL || rows[1].path == NULL ||
      !os_typed_registry_path_valid(rows[0].path, false) ||
      !os_typed_registry_path_valid(rows[1].path, false) ||
      strcmp(rows[0].path, rows[1].path) == 0)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  card = typed_find_any_id(rows[0].device_id);
  block = typed_find_any_id(rows[1].device_id);
  if (g_gate_closed || g_current_epoch != expected_source ||
      card == NULL || block == NULL || card == block ||
      card->active || block->active ||
      card->data.state != OS_DEVICE_STATE_INITIALIZING ||
      block->data.state != OS_DEVICE_STATE_INITIALIZING ||
      card->data.epoch != expected_source ||
      block->data.epoch != expected_source ||
      card->snapshot != expected_snapshot ||
      block->snapshot != expected_snapshot ||
      card->data.device_id != rows[0].device_id ||
      block->data.device_id != rows[1].device_id ||
      card->data.generation != rows[0].generation ||
      block->data.generation != rows[1].generation ||
      card->data.descriptor_id != rows[0].descriptor_id ||
      block->data.descriptor_id != rows[1].descriptor_id ||
      card->data.parent_device_id != rows[0].parent_device_id ||
      block->data.parent_device_id != rows[1].parent_device_id ||
      block->data.parent_device_id != card->data.device_id ||
      card->data.family_id != OS_FAMILY_NONE ||
      rows[0].family_id != OS_FAMILY_NONE ||
      rows[0].binding_id != 0 || rows[0].role != 0 ||
      block->data.family_id != OS_FAMILY_BLOCK ||
      rows[1].family_id != OS_FAMILY_BLOCK ||
      block->data.binding_id != rows[1].binding_id ||
      rows[1].role != OS_DEVICE_ROLE_PRIMARY)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_CONFIG_CONFLICT);
    }

  memcpy(card->path, rows[0].path, strlen(rows[0].path) + 1);
  memcpy(block->path, rows[1].path, strlen(rows[1].path) + 1);
  stable_paths[0] = card->path;
  stable_paths[1] = block->path;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

void os_typed_registry_dynamic_frame_added(os_device_id device_id,
                                           uint64_t generation)
{
  struct typed_registry_node *node;
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  node = typed_find_any_id(device_id);
  if (node != NULL && node->data.generation == generation)
    {
      node->frame_refs++;
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
}

os_result os_typed_registry_dynamic_frame_drop(os_device_id device_id,
                                               uint64_t generation)
{
  struct typed_registry_node *node;
  const os_platform_snapshot *snapshot = NULL;
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  node = typed_find_any_id(device_id);
  if (node == NULL || node->data.generation != generation)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_OK);
    }

  if (node->frame_refs == 0 || node->reaping ||
      (node->retired && node->frame_refs == 1 &&
       (node->blockers != 0 || node->binding_refs != 0 ||
        node->active_requests != 0 || node->controls != 0)))
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  if (node->retired && node->frame_refs == 1)
    {
      node->reaping = true;
      snapshot = node->snapshot;
    }
  else
    {
      node->frame_refs--;
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (snapshot != NULL)
    {
      os_result result = os_platform_snapshot_release(
          (os_platform_snapshot *)snapshot);
      flags = spin_lock_irqsave(&g_typed_core_lock);
      if (result.code == OS_OK)
        {
          memset(node, 0, sizeof(*node));
        }
      else
        {
          node->reaping = false;
        }

      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return result;
    }

  return os_typed_result(OS_OK);
}

void os_typed_registry_dynamic_pair_published(
    const os_typed_dynamic_child_row *rows, bool added,
    os_epoch effective_epoch)
{
  struct typed_registry_node *node;
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  uint32_t i;

  for (i = 0; i < 2; i++)
    {
      node = typed_find_any_id(rows[i].device_id);
      if (node != NULL && node->data.generation == rows[i].generation)
        {
          node->active = added;
          node->retired = !added;
          node->data.epoch = effective_epoch;
          node->data.state = added ? OS_DEVICE_STATE_READY :
                                     OS_DEVICE_STATE_REMOVED;
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
}

os_result os_registry_dynamic_discard(os_device_id device_id,
                                      uint64_t generation)
{
  struct typed_registry_node *node;
  const os_platform_snapshot *snapshot;
  irqstate_t flags;

  flags = spin_lock_irqsave(&g_typed_core_lock);
  node = typed_find_any_id(device_id);
  if (node == NULL || node->data.generation != generation)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(node == NULL ? OS_NOT_FOUND : OS_REMOVED);
    }

  if (node->data.state != OS_DEVICE_STATE_INITIALIZING ||
      node->blockers != 0 ||
      node->binding_refs != 0 ||
      os_typed_publication_dynamic_staged(device_id, generation))
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  snapshot = node->snapshot;
  memset(node, 0, sizeof(*node));
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_platform_snapshot_release((os_platform_snapshot *)snapshot);
}

os_result os_registry_descriptor_acquire(os_descriptor_id descriptor_id,
                                        os_epoch expected_epoch,
                                        os_family_id expected_family,
                                        uint32_t expected_binding_id,
                                        uint32_t expected_role,
                                        os_device_binding_ref **out)
{
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *instance;
  const struct os_typed_backend *backend;
  os_result result;
  irqstate_t flags;
  uint32_t i;

  if (out == NULL || descriptor_id == 0 || expected_epoch == 0 ||
      ((expected_family == OS_FAMILY_NONE || expected_binding_id == 0) &&
       !(expected_family == OS_FAMILY_NONE && expected_binding_id == 0 &&
         expected_role == 0)))
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (os_typed_publication_epoch(frame) != expected_epoch)
    {
      os_typed_publication_release(frame);
      return os_typed_result(OS_REMOVED);
    }

  result = os_typed_publication_find_descriptor(frame, descriptor_id,
                                                 &instance);
  if (result.code != OS_OK)
    {
      os_typed_publication_release(frame);
      return result;
    }

  if (instance->state != OS_DEVICE_STATE_READY ||
      instance->family_id != expected_family ||
      instance->binding_id != expected_binding_id ||
      instance->role != expected_role)
    {
      os_typed_publication_release(frame);
      return os_typed_result(OS_TYPE_MISMATCH);
    }

  result = os_typed_publication_backend(frame, descriptor_id,
                                        expected_family, &backend);
  if (result.code != OS_OK)
    {
      os_typed_publication_release(frame);
      return result;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (g_gate_closed)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_publication_release(frame);
      return os_typed_result(OS_BUSY);
    }

  for (i = 0; i < OS_CFG_CORE_BINDING_REFS; i++)
    {
      if (!g_binding_refs[i].used)
        {
          g_binding_refs[i].used = true;
          g_binding_refs[i].node = NULL;
          g_binding_refs[i].frame = frame;
          g_binding_refs[i].backend = backend;
          g_binding_refs[i].frozen.abi.abi_size =
              sizeof(os_device_binding_info);
          g_binding_refs[i].frozen.abi.abi_major = 1;
          g_binding_refs[i].frozen.abi.abi_minor = 0;
          g_binding_refs[i].frozen.device_id = instance->device_id;
          g_binding_refs[i].frozen.generation = instance->generation;
          g_binding_refs[i].frozen.configuration_epoch = expected_epoch;
          g_binding_refs[i].frozen.descriptor_id = descriptor_id;
          g_binding_refs[i].frozen.family_id = instance->family_id;
          g_binding_refs[i].frozen.binding_id = instance->binding_id;
          g_binding_refs[i].frozen.role = instance->role;
          *out = &g_binding_refs[i];
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_OK);
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  os_typed_publication_release(frame);
  return os_typed_result(OS_NO_MEMORY);
}

os_result os_registry_descriptor_get_info(os_device_binding_ref *binding,
                                          os_device_binding_info *out)
{
  irqstate_t flags;

  if (binding == NULL || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return os_typed_result(OS_VERSION_MISMATCH);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (!binding->used)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = binding->frozen;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_registry_descriptor_release(os_device_binding_ref *binding)
{
  os_typed_publication_frame *frame;
  irqstate_t flags;
  bool wake;

  if (binding == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (!binding->used)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  frame = binding->frame;
  wake = false;
  if (binding->node != NULL)
    {
      binding->node->binding_refs--;
      wake = binding->node->retired &&
             binding->node->binding_refs == 0;
    }

  memset(binding, 0, sizeof(*binding));
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (frame != NULL)
    {
      os_typed_publication_release(frame);
    }

  if (wake)
    {
      nxsem_post(&g_retired_changed);
    }

  return os_typed_result(OS_OK);
}

os_result os_typed_binding_backend(os_device_binding_ref *binding,
                                   const struct os_typed_backend **out)
{
  irqstate_t flags;

  if (binding == NULL || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (!binding->used || binding->backend == NULL)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_UNAVAILABLE);
    }

  *out = binding->backend;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_typed_publication_frame *os_typed_binding_frame(
    os_device_binding_ref *binding)
{
  return binding != NULL && binding->used ? binding->frame : NULL;
}

os_result os_typed_registry_reap_wait(os_deadline deadline)
{
  return os_typed_wait_changed(&g_retired_changed, deadline);
}

os_result os_typed_registry_reap_retired(void)
{
  return os_typed_publication_reap_retired();
}
bool os_typed_registry_path_reserved(const char *path)
{
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *instance;
  bool reserved;

  if (path == NULL ||
      os_typed_publication_acquire(&frame).code != OS_OK)
    {
      return false;
    }

  reserved = os_typed_publication_find_path(frame, path,
                                            &instance).code == OS_OK;
  os_typed_publication_release(frame);
  return reserved;
}

bool os_typed_registry_has_descendant(const char *directory)
{
  os_typed_publication_frame *frame;
  bool found;

  if (directory == NULL)
    {
      return false;
    }

  if (os_typed_publication_acquire(&frame).code != OS_OK)
    {
      return false;
    }

  found = os_typed_publication_has_descendant(frame, directory);
  os_typed_publication_release(frame);
  return found;
}

static os_result typed_namespace_add_path(
    const char *directory, const char *path, uint32_t kind,
    const struct os_typed_registry_instance *instance, os_epoch epoch,
    os_namespace_entry *entries,
    uint32_t capacity, uint32_t *count)
{
  const char *tail;
  const char *slash;
  size_t base_length = strlen(directory);
  size_t name_length;
  uint32_t i;

  if (base_length == 1 && directory[0] == '/')
    {
      base_length = 0;
    }

  if (strncmp(path, directory, base_length) != 0 ||
      path[base_length] != '/')
    {
      return os_typed_result(OS_OK);
    }

  tail = path + base_length + 1;
  slash = strchr(tail, '/');
  name_length = slash == NULL ? strlen(tail) : (size_t)(slash - tail);
  if (name_length == 0 || name_length >= sizeof(entries[0].name) ||
      base_length + name_length + 2 > sizeof(entries[0].path))
    {
      return os_typed_result(OS_CONFIG_CONFLICT);
    }

  for (i = 0; i < *count; i++)
    {
      if (strlen(entries[i].name) == name_length &&
          memcmp(entries[i].name, tail, name_length) == 0)
        {
          if (slash != NULL &&
              entries[i].node_kind == OS_NAMESPACE_NODE_DIRECTORY)
            {
              return os_typed_result(OS_OK);
            }

          return os_typed_result(OS_CONFIG_CONFLICT);
        }
    }

  if (*count == capacity)
    {
      return os_typed_result(OS_NO_MEMORY);
    }

  memset(&entries[*count], 0, sizeof(entries[*count]));
  entries[*count].abi.abi_size = sizeof(os_namespace_entry);
  entries[*count].abi.abi_major = 1;
  memcpy(entries[*count].name, tail, name_length);
  if (base_length == 0)
    {
      entries[*count].path[0] = '/';
      memcpy(entries[*count].path + 1, tail, name_length);
    }
  else
    {
      memcpy(entries[*count].path, directory, base_length);
      entries[*count].path[base_length] = '/';
      memcpy(entries[*count].path + base_length + 1, tail, name_length);
    }

  entries[*count].snapshot_epoch = epoch;
  if (slash == NULL)
    {
      entries[*count].device_id = instance->device_id;
      entries[*count].generation = instance->generation;
      entries[*count].node_kind = kind;
      entries[*count].state = instance->state;
      entries[*count].family_domain =
          g_family_domains[instance->family_id];
      entries[*count].interface_count = instance->interface_count;
    }
  else
    {
      entries[*count].node_kind = OS_NAMESPACE_NODE_DIRECTORY;
    }

  (*count)++;
  return os_typed_result(OS_OK);
}

os_result os_typed_registry_collect_namespace_locked(
    const os_typed_publication_frame *frame,
    const char *directory, os_namespace_entry *entries,
    uint32_t capacity, uint32_t *count)
{
  const struct os_typed_registry_instance *instance;
  os_result result;
  uint32_t i;

  if (frame == NULL || directory == NULL || entries == NULL ||
      count == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  for (i = 0; i < frame->path_count; i++)
    {
      result = os_typed_publication_find_device(frame,
          frame->paths[i].device_id, frame->paths[i].generation,
          &instance);
      if (result.code != OS_OK)
        {
          return result;
        }

      result = typed_namespace_add_path(directory, frame->paths[i].path,
          frame->paths[i].alias ? OS_NAMESPACE_NODE_ALIAS :
                                 OS_NAMESPACE_NODE_TYPED_DEVICE,
          instance, os_typed_publication_epoch(frame),
          entries, capacity, count);
      if (result.code != OS_OK)
        {
          return result;
        }
    }

  return os_typed_result(OS_OK);
}

static os_result typed_info(const struct typed_registry_node *node,
                            os_device_info *out)
{
  os_device_info info;

  if (out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return os_typed_result(OS_VERSION_MISMATCH);
    }

  memset(&info, 0, sizeof(info));
  info.abi = out->abi;
  info.device_id = node->data.device_id;
  info.generation = node->data.generation;
  info.descriptor_id = node->data.descriptor_id;
  info.family_domain = g_family_domains[node->data.family_id];
  info.state = node->data.state;
  info.configuration_epoch = node->data.epoch;
  info.interface_count = node->data.interface_count;
  info.alias_count = node->data.alias_count;
  *out = info;
  return os_typed_result(OS_OK);
}

static os_result typed_frame_info(
    const struct os_typed_registry_instance *instance,
    os_epoch epoch, os_device_info *out)
{
  os_device_info info;

  if (instance == NULL || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return os_typed_result(OS_VERSION_MISMATCH);
    }

  memset(&info, 0, sizeof(info));
  info.abi = out->abi;
  info.device_id = instance->device_id;
  info.generation = instance->generation;
  info.descriptor_id = instance->descriptor_id;
  info.family_domain = g_family_domains[instance->family_id];
  info.state = instance->state;
  info.configuration_epoch = epoch;
  info.interface_count = instance->interface_count;
  info.alias_count = instance->alias_count;
  *out = info;
  return os_typed_result(OS_OK);
}

os_result os_typed_registry_register_static(
    const struct os_typed_registry_instance *instance,
    const struct os_platform_snapshot *snapshot)
{
  os_platform_binding_entry binding;
  os_result result;

  if (instance == NULL || snapshot == NULL ||
      instance->device_id == 0 || instance->generation == 0 ||
      instance->descriptor_id == 0 || instance->path == NULL ||
      ((instance->family_id == OS_FAMILY_NONE ||
        instance->binding_id == 0) &&
       !(instance->family_id == OS_FAMILY_NONE &&
         instance->binding_id == 0 && instance->role == 0 &&
         instance->interface_count == 0)) ||
      !os_typed_registry_path_valid(instance->path, false))
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (instance->family_id != OS_FAMILY_NONE)
    {
      binding.abi.abi_size = sizeof(binding);
      binding.abi.abi_major = 1;
      binding.abi.abi_minor = 0;
      result = os_platform_binding_get(instance->binding_id, &binding);
      if (result.code != OS_OK)
        {
          return result;
        }

      if (binding.family_id != instance->family_id)
        {
          return os_typed_result(OS_TYPE_MISMATCH);
        }
    }

  /* The unpublished F frame is the only candidate registry map. Path and
   * ordinary-inode conflicts are checked under the FS stage reservation at
   * publication, after all aliases and compiled interfaces are projected. */
  return os_typed_publication_register_instance(snapshot, instance);
}
static void typed_diag_inc(uint64_t *counter)
{
  if (*counter != UINT64_MAX)
    {
      (*counter)++;
    }
}

/* Caller holds the Session/core gate. The binding reference pins the exact
 * epoch frame, so diagnostics never move to a later generation. */
static os_device_diagnostics *typed_diag_session_locked(
    struct os_session_core *session)
{
  const struct os_typed_registry_instance *instance;
  struct typed_publication_device_runtime *runtime;
  if (typed_session_runtime_locked(session, &instance,
                                   &runtime).code != OS_OK)
    {
      return NULL;
    }

  return &runtime->diagnostics;
}

void os_typed_diag_request_admitted(struct os_session_core *session,
                                    uint32_t callback_count)
{
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  os_typed_diag_request_admitted_locked(session, callback_count);
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
}

void os_typed_diag_request_admitted_locked(struct os_session_core *session,
                                           uint32_t callback_count)
{
  os_device_diagnostics *diagnostics = typed_diag_session_locked(session);
  if (diagnostics == NULL)
    {
      return;
    }

  typed_diag_inc(&diagnostics->accepted_requests);
  if (diagnostics->request_slots_used != UINT32_MAX)
    {
      diagnostics->request_slots_used++;
    }

  if (diagnostics->request_slots_high_water <
      diagnostics->request_slots_used)
    {
      diagnostics->request_slots_high_water =
          diagnostics->request_slots_used;
    }

  while (callback_count-- > 0)
    {
      typed_diag_inc(&diagnostics->callback_pending);
    }
}

void os_typed_diag_callback_added_locked(struct os_session_core *session)
{
  os_device_diagnostics *diagnostics = typed_diag_session_locked(session);
  if (diagnostics != NULL)
    {
      typed_diag_inc(&diagnostics->callback_pending);
    }
}

void os_typed_diag_request_terminal(struct os_session_core *session)
{
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  os_device_diagnostics *diagnostics = typed_diag_session_locked(session);
  if (diagnostics != NULL)
    {
      typed_diag_inc(&diagnostics->completed_requests);
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
}

void os_typed_diag_request_released(struct os_session_core *session)
{
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  os_device_diagnostics *diagnostics = typed_diag_session_locked(session);
  if (diagnostics != NULL && diagnostics->request_slots_used != 0)
    {
      diagnostics->request_slots_used--;
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
}

void os_typed_diag_callback_done(struct os_session_core *session)
{
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  os_device_diagnostics *diagnostics = typed_diag_session_locked(session);
  if (diagnostics != NULL && diagnostics->callback_pending != 0)
    {
      diagnostics->callback_pending--;
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
}

void os_typed_diag_rx_overflow(os_device_id device_id, os_epoch epoch)
{
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *instance;
  struct typed_publication_device_runtime *runtime;
  irqstate_t flags;
  if (os_typed_publication_acquire_epoch(epoch, &frame).code != OS_OK)
    {
      return;
    }

  if (os_typed_publication_find_device(frame, device_id, 0,
                                        &instance).code == OS_OK &&
      os_typed_publication_runtime(frame, device_id,
                                    instance->generation,
                                    &runtime).code == OS_OK)
    {
      flags = spin_lock_irqsave(&g_typed_core_lock);
      typed_diag_inc(&runtime->diagnostics.rx_overflow);
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
    }

  os_typed_publication_release(frame);
}

os_result os_device_get_diagnostics(os_device_id device,
                                   os_device_diagnostics *out)
{
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *instance;
  struct typed_publication_device_runtime *runtime;
  os_result result;
  irqstate_t flags;

  if (out == NULL || device == 0)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return os_typed_result(OS_VERSION_MISMATCH);
    }

  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_find_device(frame, device, 0, &instance);
  if (result.code == OS_OK)
    {
      result = os_typed_publication_runtime(frame, device,
                                             instance->generation,
                                             &runtime);
    }

  if (result.code == OS_OK)
    {
      flags = spin_lock_irqsave(&g_typed_core_lock);
      *out = runtime->diagnostics;
      out->abi.abi_size = sizeof(*out);
      out->abi.abi_major = 1;
      out->abi.abi_minor = 0;
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
    }

  os_typed_publication_release(frame);
  return result;
}
os_result os_typed_registry_binding_info(os_descriptor_id descriptor_id,
                                         os_device_id *device_id,
                                         os_epoch *epoch,
                                         os_family_id *family_id,
                                         uint32_t *binding_id,
                                         uint32_t *role,
                                         uint64_t *generation)
{
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *instance;
  os_result result;

  if (device_id == NULL || epoch == NULL || family_id == NULL ||
      binding_id == NULL ||
      role == NULL || generation == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_find_descriptor(frame, descriptor_id,
                                                 &instance);
  if (result.code == OS_OK)
    {
      *device_id = instance->device_id;
      *epoch = os_typed_publication_epoch(frame);
      *family_id = instance->family_id;
      *binding_id = instance->binding_id;
      *role = instance->role;
      *generation = instance->generation;
    }

  os_typed_publication_release(frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  return os_typed_result(OS_OK);
}

os_result os_typed_registry_validate(os_descriptor_id descriptor_id,
                                     os_epoch epoch, os_family_id family_id,
                                     uint32_t role, uint64_t *generation)
{
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *instance;
  os_result result;

  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_find_descriptor(frame, descriptor_id,
                                                 &instance);
  if (result.code != OS_OK)
    {
      os_typed_publication_release(frame);
      return result;
    }

  if (os_typed_publication_epoch(frame) != epoch ||
      instance->state == OS_DEVICE_STATE_REMOVED)
    {
      result = os_typed_result(OS_REMOVED);
    }
  else if (instance->family_id != family_id || instance->role != role)
    {
      result = os_typed_result(OS_TYPE_MISMATCH);
    }
  else if (os_typed_registry_gate_is_closed() ||
           instance->state != OS_DEVICE_STATE_READY)
    {
      result = os_typed_result(OS_UNAVAILABLE);
    }
  else
    {
      if (generation != NULL)
        {
          *generation = instance->generation;
        }

      result = os_typed_result(OS_OK);
    }

  os_typed_publication_release(frame);
  return result;
}

os_result os_typed_registry_current_generation(os_device_id device_id,
                                               os_epoch epoch,
                                               uint64_t *generation)
{
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *instance;
  os_result result;

  if (generation == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_publication_acquire_epoch(epoch, &frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_find_device(frame, device_id, 0,
                                             &instance);
  if (result.code == OS_OK &&
      instance->state == OS_DEVICE_STATE_REMOVED)
    {
      result = os_typed_result(OS_REMOVED);
    }

  if (result.code == OS_OK)
    {
      *generation = instance->generation;
    }

  os_typed_publication_release(frame);
  return result;
}

os_result os_typed_registry_validate_device(os_device_id device_id,
                                            uint64_t generation,
                                            os_epoch epoch)
{
  uint64_t actual;
  os_result result = os_typed_registry_current_generation(device_id,
                                                           epoch, &actual);
  if (result.code != OS_OK)
    {
      return result;
    }

  return os_typed_result(actual == generation ? OS_OK : OS_REMOVED);
}

os_result os_typed_backend_register(const struct os_typed_backend *backend)
{
  if (!os_typed_publication_registration_active())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  return os_typed_publication_backend_register(backend);
}

os_result os_typed_backend_register_descriptor(
    os_descriptor_id descriptor_id, os_family_id family_id, void *context,
    os_result (*open)(void *, struct os_session_core *,
                      const os_device_open_options *),
    os_result (*request_stop)(void *, os_request_id),
    os_result (*preclose)(void *, struct os_session_core *),
    os_result (*close)(void *, struct os_session_core *),
    os_result (*retire)(void *, os_descriptor_id, os_epoch))
{
  struct os_typed_backend backend;
  os_result result;

  if (!os_typed_publication_registration_active())
    {
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  memset(&backend, 0, sizeof(backend));
  result = os_typed_publication_registration_identity(
      descriptor_id, family_id, &backend.binding_id, &backend.role);
  if (result.code != OS_OK)
    {
      return result;
    }

  backend.descriptor_id = descriptor_id;
  backend.epoch = 0;
  backend.family_id = family_id;
  backend.context = context;
  backend.open = open;
  backend.request_stop = request_stop;
  backend.preclose = preclose;
  backend.close = close;
  backend.retire = retire;
  return os_typed_publication_backend_register(&backend);
}
os_result os_device_lookup(const char *path, os_device_info *out)
{
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *instance;
  os_result result;
  int existing;

  if (!typed_lookup_path_valid(path) || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_find_path(frame, path, &instance);
  if (result.code == OS_OK)
    {
      result = typed_frame_info(instance,
          os_typed_publication_epoch(frame), out);
    }

  os_typed_publication_release(frame);
  if (result.code == OS_NOT_FOUND)
    {
      existing = os_typed_namespace_existing_kind(path);
      if (existing < 0 && existing != -ENOENT)
        {
          return typed_inode_claim_result(existing);
        }

      if (existing > 0 || os_typed_registry_has_descendant(path))
        {
          return os_typed_result(OS_TYPE_MISMATCH);
        }
    }

  return result;
}

os_result os_device_get_info(os_device_id device_id, uint64_t generation,
                             os_device_info *out)
{
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *instance;
  os_result result;

  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_find_device(frame, device_id,
                                             generation, &instance);
  if (result.code == OS_OK)
    {
      result = typed_frame_info(instance,
          os_typed_publication_epoch(frame), out);
    }

  os_typed_publication_release(frame);
  return result;
}

os_result os_typed_registry_get_info_epoch(os_device_id device_id,
                                            uint64_t generation,
                                            os_epoch epoch,
                                            os_device_info *out)
{
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *instance;
  os_result result;

  result = os_typed_publication_acquire_epoch(epoch, &frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_find_device(frame, device_id,
                                             generation, &instance);
  if (result.code == OS_OK)
    {
      result = typed_frame_info(instance, epoch, out);
    }

  os_typed_publication_release(frame);
  return result;
}

os_result os_typed_registry_get_interface_epoch(
    os_device_id device_id, uint64_t generation, os_epoch epoch,
    uint32_t index, os_device_interface_info *out)
{
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *instance;
  os_device_interface_info info;
  os_result result;

  if (out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return os_typed_result(OS_VERSION_MISMATCH);
    }

  result = os_typed_publication_acquire_epoch(epoch, &frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_find_device(frame, device_id,
                                             generation, &instance);
  if (result.code != OS_OK || index >= instance->interface_count)
    {
      os_typed_publication_release(frame);
      return result.code != OS_OK ? result :
             os_typed_result(OS_INVALID_ARGUMENT);
    }

  memset(&info, 0, sizeof(info));
  info.abi = out->abi;
  const struct os_compiled_interface_entry *row =
      &instance->template_rows[instance->interfaces[index].template_index];
  info.interface_id = row->interface_id;
  info.interface_major = row->interface_major;
  info.interface_minor = row->interface_minor;
  *out = info;
  os_typed_publication_release(frame);
  return os_typed_result(OS_OK);
}

os_result os_device_get_interface(os_device_id device_id,
                                  uint64_t generation, uint32_t index,
                                  os_device_interface_info *out)
{
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *instance;
  os_device_interface_info info;
  os_result result;

  if (out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return os_typed_result(OS_VERSION_MISMATCH);
    }

  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_find_device(frame, device_id,
                                             generation, &instance);
  if (result.code != OS_OK || index >= instance->interface_count)
    {
      os_typed_publication_release(frame);
      return result.code != OS_OK ? result :
             os_typed_result(OS_INVALID_ARGUMENT);
    }

  memset(&info, 0, sizeof(info));
  info.abi = out->abi;
  const struct os_compiled_interface_entry *row =
      &instance->template_rows[instance->interfaces[index].template_index];
  info.interface_id = row->interface_id;
  info.interface_major = row->interface_major;
  info.interface_minor = row->interface_minor;
  *out = info;
  os_typed_publication_release(frame);
  return os_typed_result(OS_OK);
}

os_result os_device_get_alias(os_device_id device_id, uint64_t generation,
                              uint32_t index, char *utf8, uint32_t capacity,
                              uint32_t *out_required)
{
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *instance;
  os_result result;
  uint32_t required;

  if (out_required == NULL || (capacity != 0 && utf8 == NULL))
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_find_device(frame, device_id,
                                             generation, &instance);
  if (result.code != OS_OK || index >= instance->alias_count)
    {
      os_typed_publication_release(frame);
      return result.code != OS_OK ? result :
             os_typed_result(OS_INVALID_ARGUMENT);
    }

  required = strlen(instance->aliases[index]) + 1;
  if (capacity != 0 && capacity < required)
    {
      os_typed_publication_release(frame);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (capacity != 0)
    {
      memcpy(utf8, instance->aliases[index], required);
    }

  *out_required = required;
  os_typed_publication_release(frame);
  return os_typed_result(OS_OK);
}

os_result os_typed_registry_path_reserve(const char *path,
                                         os_family_id expected_family,
                                         os_device_id expected_device,
                                         uint64_t expected_generation,
                                         struct os_typed_open_claim *out)
{
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *instance;
  os_result result;
  irqstate_t flags;
  uint32_t i;
  int existing;

  if (out == NULL || !typed_lookup_path_valid(path))
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_find_path(frame, path, &instance);
  if (result.code != OS_OK)
    {
      os_typed_publication_release(frame);
      existing = os_typed_namespace_existing_kind(path);
      if (existing < 0 && existing != -ENOENT)
        {
          return typed_inode_claim_result(existing);
        }

      if (existing > 0 || os_typed_registry_has_descendant(path))
        {
          return os_typed_result(OS_TYPE_MISMATCH);
        }

      return os_typed_result(expected_device != 0 ? OS_REMOVED :
                             OS_NOT_FOUND);
    }

  if ((expected_device != 0 && instance->device_id != expected_device) ||
      (expected_generation != 0 &&
       instance->generation != expected_generation))
    {
      os_typed_publication_release(frame);
      return os_typed_result(OS_REMOVED);
    }

  if (expected_family != 0 && instance->family_id != expected_family)
    {
      os_typed_publication_release(frame);
      return os_typed_result(OS_TYPE_MISMATCH);
    }

  if (instance->state != OS_DEVICE_STATE_READY)
    {
      os_typed_publication_release(frame);
      return os_typed_result(OS_UNAVAILABLE);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (g_gate_closed || g_current_epoch != os_typed_publication_epoch(frame))
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_publication_release(frame);
      return os_typed_result(OS_UNAVAILABLE);
    }

  for (i = 0; i < OS_CFG_CORE_BINDING_REFS; i++)
    {
      if (!g_blockers[i].used)
        {
          g_blockers[i].used = true;
          g_blockers[i].frame = frame;
          g_blockers[i].device_id = instance->device_id;
          g_blockers[i].generation = instance->generation;
          g_blockers[i].epoch = os_typed_publication_epoch(frame);
          g_blockers[i].stage = OS_TYPED_GATE_PREPARED;
          out->descriptor_id = instance->descriptor_id;
          out->device_id = instance->device_id;
          out->parent_device_id = instance->parent_device_id;
          out->epoch = os_typed_publication_epoch(frame);
          out->family_id = instance->family_id;
          out->binding_id = instance->binding_id;
          out->role = instance->role;
          out->generation = instance->generation;
          out->blocker = &g_blockers[i];
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_OK);
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  os_typed_publication_release(frame);
  return os_typed_result(OS_NO_MEMORY);
}

os_result os_typed_session_open_path(const char *path,
                                     os_family_id expected_family,
                                     const os_device_open_options *options,
                                     struct os_session_core **out)
{
  struct os_typed_open_claim claim;
  os_result result;

  if (out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  result = os_typed_registry_path_reserve(path, expected_family, 0, 0,
                                           &claim);
  if (result.code != OS_OK)
    {
      return result;
    }

  return os_typed_session_open_claimed(&claim, options, out);
}

os_result os_typed_parent_open(os_device_id device_id, os_epoch epoch,
                               os_family_id expected_family,
                               const os_device_open_options *options,
                               void **view)
{
  os_typed_publication_frame *source;
  const struct os_typed_registry_instance *parent;
  struct os_typed_open_claim open_claim;
  os_result result;

  if (view == NULL || device_id == 0 || epoch == 0 || options == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *view = NULL;
  result = os_typed_publication_acquire_epoch(epoch, &source);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_find_device(source, device_id, 0, &parent);
  if (result.code == OS_OK &&
      (parent->family_id != expected_family ||
       parent->state != OS_DEVICE_STATE_READY))
    {
      result = os_typed_result(OS_TYPE_MISMATCH);
    }

  if (result.code == OS_OK)
    {
      result = os_typed_registry_path_reserve(parent->path,
          expected_family, device_id, parent->generation, &open_claim);
    }

  if (result.code == OS_OK &&
      (open_claim.descriptor_id != parent->descriptor_id ||
       open_claim.parent_device_id != parent->parent_device_id ||
       open_claim.binding_id != parent->binding_id ||
       open_claim.role != parent->role))
    {
      os_typed_registry_gate_leave(open_claim.blocker);
      result = os_typed_result(OS_REMOVED);
    }

  if (result.code == OS_OK)
    {
      /* The current-frame claim carries the exact parent token into the
       * Session factory.  A compatible unrelated epoch may have advanced. */
      result = os_typed_view_open_claimed(&open_claim, options, view);
    }

  os_typed_publication_release(source);
  return result;
}

os_result os_typed_registry_startup_claim_enter(
    os_descriptor_id child_descriptor, os_device_id expected_child_id,
    uint64_t expected_child_generation, os_family_id expected_child_family,
    uint16_t required_child_state, os_device_id expected_parent_id,
    struct os_typed_startup_claim *claim)
{
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *child;
  const struct os_typed_registry_instance *parent = NULL;
  os_result result;
  irqstate_t flags;
  uint32_t child_slot = UINT32_MAX;
  uint32_t parent_slot = UINT32_MAX;
  uint32_t i;

  if (claim == NULL || child_descriptor == 0 || expected_child_family == 0 ||
      (required_child_state != 0 &&
       required_child_state != OS_DEVICE_STATE_INITIALIZING &&
       required_child_state != OS_DEVICE_STATE_READY))
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  memset(claim, 0, sizeof(*claim));
  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_find_descriptor(frame, child_descriptor,
                                                &child);
  if (result.code != OS_OK || child->family_id != expected_child_family ||
      (expected_child_id != 0 && child->device_id != expected_child_id) ||
      (expected_child_generation != 0 &&
       child->generation != expected_child_generation) ||
      (required_child_state == 0 ?
       (child->state != OS_DEVICE_STATE_INITIALIZING &&
        child->state != OS_DEVICE_STATE_READY) :
       child->state != required_child_state))
    {
      os_typed_publication_release(frame);
      return result.code != OS_OK ? result : os_typed_result(OS_REMOVED);
    }

  if (expected_parent_id != 0)
    {
      if (child->parent_device_id != expected_parent_id)
        {
          os_typed_publication_release(frame);
          return os_typed_result(OS_CONFIG_CONFLICT);
        }

      result = os_typed_publication_find_device(frame, expected_parent_id,
                                                0, &parent);
      if (result.code != OS_OK || parent->state != OS_DEVICE_STATE_READY)
        {
          os_typed_publication_release(frame);
          return result.code != OS_OK ? result :
                 os_typed_result(OS_UNAVAILABLE);
        }

      result = os_typed_publication_retain(frame);
      if (result.code != OS_OK)
        {
          os_typed_publication_release(frame);
          return result;
        }
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (g_gate_closed || g_current_epoch != frame->epoch)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      if (parent != NULL)
        {
          os_typed_publication_release(frame);
        }

      os_typed_publication_release(frame);
      return os_typed_result(OS_UNAVAILABLE);
    }

  for (i = 0; i < OS_CFG_CORE_BINDING_REFS; i++)
    {
      if (!g_blockers[i].used)
        {
          if (child_slot == UINT32_MAX)
            {
              child_slot = i;
            }
          else if (parent != NULL)
            {
              parent_slot = i;
              break;
            }
        }
    }

  if (child_slot == UINT32_MAX ||
      (parent != NULL && parent_slot == UINT32_MAX))
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      if (parent != NULL)
        {
          os_typed_publication_release(frame);
        }

      os_typed_publication_release(frame);
      return os_typed_result(OS_NO_MEMORY);
    }

  g_blockers[child_slot].used = true;
  g_blockers[child_slot].frame = frame;
  g_blockers[child_slot].device_id = child->device_id;
  g_blockers[child_slot].generation = child->generation;
  g_blockers[child_slot].epoch = frame->epoch;
  g_blockers[child_slot].stage = OS_TYPED_GATE_PREPARED;
  if (parent != NULL)
    {
      g_blockers[parent_slot].used = true;
      g_blockers[parent_slot].frame = frame;
      g_blockers[parent_slot].device_id = parent->device_id;
      g_blockers[parent_slot].generation = parent->generation;
      g_blockers[parent_slot].epoch = frame->epoch;
      g_blockers[parent_slot].stage = OS_TYPED_GATE_PREPARED;
      claim->parent_blocker = &g_blockers[parent_slot];
    }

  claim->frame = frame;
  claim->child = child;
  claim->parent = parent;
  claim->child_blocker = &g_blockers[child_slot];
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

static bool typed_startup_identity_same(
    const struct os_typed_registry_instance *source,
    const struct os_typed_registry_instance *current)
{
  return source->device_id == current->device_id &&
         source->parent_device_id == current->parent_device_id &&
         source->generation == current->generation &&
         source->descriptor_id == current->descriptor_id &&
         source->family_id == current->family_id &&
         source->binding_id == current->binding_id &&
         source->role == current->role &&
         source->state == current->state &&
         strcmp(source->path, current->path) == 0;
}

os_result os_typed_registry_startup_claim_validate(
    const struct os_typed_startup_claim *claim, os_epoch *active_epoch)
{
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *child;
  const struct os_typed_registry_instance *parent;
  os_result result;

  if (claim == NULL || claim->child_blocker == NULL ||
      claim->child == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_find_descriptor(frame,
      claim->child->descriptor_id, &child);
  if (result.code == OS_OK &&
      !typed_startup_identity_same(claim->child, child))
    {
      result = os_typed_result(OS_REMOVED);
    }

  if (result.code == OS_OK && claim->parent != NULL)
    {
      result = os_typed_publication_find_device(frame,
          claim->parent->device_id, claim->parent->generation, &parent);
      if (result.code == OS_OK &&
          !typed_startup_identity_same(claim->parent, parent))
        {
          result = os_typed_result(OS_REMOVED);
        }
    }

  if (result.code == OS_OK && active_epoch != NULL)
    {
      *active_epoch = frame->epoch;
    }

  os_typed_publication_release(frame);
  return result;
}

void os_typed_registry_startup_claim_leave(
    struct os_typed_startup_claim *claim)
{
  if (claim == NULL)
    {
      return;
    }

  if (claim->parent_blocker != NULL)
    {
      os_typed_registry_gate_leave(claim->parent_blocker);
    }

  if (claim->child_blocker != NULL)
    {
      os_typed_registry_gate_leave(claim->child_blocker);
    }

  memset(claim, 0, sizeof(*claim));
}

os_result os_typed_registry_gate_enter(os_device_id device_id,
                                       os_epoch epoch, uint32_t stage,
                                       void **blocker)
{
  os_typed_publication_frame *frame;
  const struct os_typed_registry_instance *instance;
  os_result result;
  irqstate_t flags;
  uint32_t i;

  if (blocker == NULL || (stage != OS_TYPED_GATE_PREPARED &&
                          stage != OS_TYPED_GATE_SUBMITTED))
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *blocker = NULL;
  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_publication_find_device(frame, device_id, 0,
                                             &instance);
  if (result.code != OS_OK ||
      os_typed_publication_epoch(frame) != epoch ||
      instance->state != OS_DEVICE_STATE_READY)
    {
      os_typed_publication_release(frame);
      return os_typed_result(OS_UNAVAILABLE);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (g_gate_closed || g_current_epoch != epoch)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_publication_release(frame);
      return os_typed_result(OS_UNAVAILABLE);
    }

  for (i = 0; i < OS_CFG_CORE_BINDING_REFS; i++)
    {
      if (!g_blockers[i].used)
        {
          g_blockers[i].used = true;
          g_blockers[i].frame = frame;
          g_blockers[i].device_id = device_id;
          g_blockers[i].generation = instance->generation;
          g_blockers[i].epoch = epoch;
          g_blockers[i].stage = stage;
          *blocker = &g_blockers[i];
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_OK);
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  os_typed_publication_release(frame);
  return os_typed_result(OS_NO_MEMORY);
}

os_result os_typed_registry_gate_upgrade(void *blocker, uint32_t stage)
{
  struct typed_gate_blocker *item = blocker;
  const struct os_typed_registry_instance *instance;
  os_result result;
  irqstate_t flags;

  if (item == NULL || stage != OS_TYPED_GATE_SUBMITTED)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  result = item->frame == NULL ? os_typed_result(OS_UNAVAILABLE) :
      os_typed_publication_find_device(item->frame, item->device_id,
                                        item->generation, &instance);
  if (!item->used || item->stage != OS_TYPED_GATE_PREPARED ||
      result.code != OS_OK || item->epoch != g_current_epoch ||
      g_gate_closed)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_UNAVAILABLE);
    }

  item->stage = stage;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_registry_gate_leave(void *blocker)
{
  struct typed_gate_blocker *item = blocker;
  struct typed_registry_node *node;
  os_typed_publication_frame *frame;
  irqstate_t flags;
  bool wake = false;

  if (item == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (!item->used)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  frame = item->frame;
  node = frame == NULL ? typed_find_id(item->device_id) : NULL;
  if (node != NULL)
    {
      node->blockers--;
      wake = node->retired && node->blockers == 0;
    }

  memset(item, 0, sizeof(*item));
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (frame != NULL)
    {
      os_typed_publication_release(frame);
    }

  nxsem_post(&g_gate_changed);
  if (wake)
    {
      nxsem_post(&g_retired_changed);
    }

  return os_typed_result(OS_OK);
}

os_result os_typed_registry_gate_close(os_epoch source_epoch)
{
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);
  if (g_gate_closed || source_epoch != g_current_epoch)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_BUSY);
    }

  g_gate_closed = true;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_registry_gate_reset_unpublished(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_typed_core_lock);

  if (!g_gate_closed || g_current_epoch != 0)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  g_gate_closed = false;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_typed_registry_gate_wait(os_deadline deadline)
{
  os_typed_publication_frame *frame;
  irqstate_t flags;
  uint32_t i;
  bool busy;
  os_result result;

  for (;;)
    {
      result = os_typed_publication_acquire(&frame);
      if (result.code != OS_OK)
        {
          return result;
        }

      flags = spin_lock_irqsave(&g_typed_core_lock);
      busy = false;
      for (i = 0; i < OS_CFG_CORE_BINDING_REFS; i++)
        {
          busy |= g_blockers[i].used;
        }

      for (i = 0; i < TYPED_DEVICE_COUNT; i++)
        {
          busy |= g_nodes[i].used && g_nodes[i].active_requests != 0;
        }

      for (i = 0; i < frame->device_count; i++)
        {
          busy |= frame->runtime[i].active_requests != 0 ||
                  frame->runtime[i].controls != 0;
        }

      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_publication_release(frame);
      if (!busy)
        {
          return os_typed_result(OS_OK);
        }

      result = os_typed_wait_changed(&g_gate_changed, deadline);
      if (result.code != OS_OK)
        {
          return result;
        }
    }
}

bool os_typed_registry_affected_busy(
    const os_typed_publication_frame *source,
    const os_device_id *devices, uint32_t count)
{
  irqstate_t flags;
  uint32_t i;
  uint32_t j;
  uint32_t k;
  bool busy = false;

  if (source == NULL || (count != 0 && devices == NULL))
    {
      return true;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  busy = os_typed_sessions_affected_busy_locked(devices, count);
  for (i = 0; i < OS_CFG_CORE_BINDING_REFS && !busy; i++)
    {
      if (!g_blockers[i].used)
        {
          continue;
        }

      for (j = 0; j < count; j++)
        {
          if (g_blockers[i].device_id != devices[j])
            {
              continue;
            }

          /* A blocker may pin an older, still compatible frame after an
           * unrelated publication advanced the epoch.  Match the full
           * affected device token, not that frame's numeric epoch. */
          for (k = 0; k < source->device_count; k++)
            {
              if (source->devices[k].identity.device_id == devices[j] &&
                  source->devices[k].identity.generation ==
                      g_blockers[i].generation)
                {
                  busy = true;
                  break;
                }
            }

          if (busy)
            {
              break;
            }
        }
    }

  for (i = 0; i < source->device_count && !busy; i++)
    {
      if (source->runtime[i].active_requests == 0 &&
          source->runtime[i].controls == 0)
        {
          continue;
        }

      for (j = 0; j < count; j++)
        {
          if (source->devices[i].identity.device_id == devices[j])
            {
              busy = true;
              break;
            }
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return busy;
}

os_result os_typed_registry_gate_open(os_epoch effective_epoch)
{
  os_typed_publication_frame *frame;
  os_result result;
  irqstate_t flags;

  if (effective_epoch == 0)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (os_typed_publication_epoch(frame) != effective_epoch ||
      !os_typed_publication_gate_states_valid(frame))
    {
      os_typed_publication_release(frame);
      return os_typed_result(OS_UNAVAILABLE);
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (!g_gate_closed)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_publication_release(frame);
      return os_typed_result(OS_INVALID_CONTEXT);
    }

  g_current_epoch = effective_epoch;
  g_gate_closed = false;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  os_typed_publication_release(frame);
  nxsem_post(&g_retired_changed);
  return os_typed_result(OS_OK);
}

os_result os_typed_registry_gate_validate_closed(os_epoch source_epoch)
{
  irqstate_t flags;
  bool valid;

  flags = spin_lock_irqsave(&g_typed_core_lock);
  valid = g_gate_closed && source_epoch == g_current_epoch;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(valid ? OS_OK : OS_INVALID_CONTEXT);
}

bool os_typed_registry_gate_is_closed(void)
{
  irqstate_t flags;
  bool closed;

  flags = spin_lock_irqsave(&g_typed_core_lock);
  closed = g_gate_closed;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return closed;
}

bool os_typed_registry_gate_closed_locked(void)
{
  return g_gate_closed;
}

os_result os_typed_registry_active_snapshot_acquire(
    const struct os_platform_snapshot **snapshot, os_epoch *epoch)
{
  os_typed_publication_frame *frame;
  const os_platform_snapshot *candidate;
  os_result result;

  if (snapshot == NULL || epoch == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *snapshot = NULL;
  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  candidate = os_typed_publication_snapshot(frame);
  *epoch = os_typed_publication_epoch(frame);
  result = os_typed_snapshot_retain(candidate);
  os_typed_publication_release(frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  *snapshot = candidate;
  return os_typed_result(OS_OK);
}

os_epoch os_typed_registry_published_epoch(void)
{
  os_typed_publication_frame *frame;
  os_epoch epoch = 0;

  if (os_typed_publication_acquire(&frame).code == OS_OK)
    {
      epoch = os_typed_publication_epoch(frame);
      os_typed_publication_release(frame);
    }

  return epoch;
}

static os_result typed_session_runtime_locked(
    struct os_session_core *session,
    const struct os_typed_registry_instance **instance,
    struct typed_publication_device_runtime **runtime)
{
  os_typed_publication_frame *frame;
  os_result result;

  if (session == NULL || session->binding_ref == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  frame = os_typed_binding_frame(session->binding_ref);
  if (frame == NULL || os_typed_publication_epoch(frame) != session->epoch)
    {
      return os_typed_result(OS_REMOVED);
    }

  result = os_typed_publication_find_device(frame, session->device_id,
                                             session->generation, instance);
  if (result.code != OS_OK)
    {
      return result;
    }

  return os_typed_publication_runtime(frame, session->device_id,
                                       session->generation, runtime);
}

static bool typed_device_blocked_locked(os_device_id device_id,
                                        os_epoch epoch)
{
  uint32_t i;
  for (i = 0; i < OS_CFG_CORE_BINDING_REFS; i++)
    {
      if (g_blockers[i].used &&
          g_blockers[i].device_id == device_id &&
          g_blockers[i].epoch == epoch)
        {
          return true;
        }
    }

  return false;
}

os_result os_typed_session_execution_acquire(
    struct os_session_core *session,
    os_typed_publication_frame **out_frame, os_epoch *out_epoch)
{
  os_typed_publication_frame *frame;
  os_typed_publication_frame *frozen;
  const struct os_typed_registry_instance *current;
  const struct os_typed_registry_instance *original;
  os_result result;
  irqstate_t flags;
  uint32_t i;
  bool compatible = false;
  os_device_id projection_device;
  const struct os_typed_backend *active_backend;

  if (session == NULL || out_frame == NULL || out_epoch == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out_frame = NULL;
  *out_epoch = 0;
  result = os_typed_publication_acquire(&frame);
  if (result.code != OS_OK)
    {
      return result;
    }

  frozen = os_typed_binding_frame(session->binding_ref);
  result = os_typed_publication_find_device(frame, session->device_id,
                                             session->generation, &current);
  if (frozen == NULL || result.code != OS_OK ||
      current->state != OS_DEVICE_STATE_READY ||
      os_typed_publication_find_device(frozen, session->device_id,
          session->generation, &original).code != OS_OK ||
      original->state != OS_DEVICE_STATE_READY ||
      current->parent_device_id != original->parent_device_id ||
      current->descriptor_id != original->descriptor_id ||
      current->family_id != original->family_id ||
      current->binding_id != original->binding_id ||
      current->role != original->role ||
      current->path == NULL || original->path == NULL ||
      strcmp(current->path, original->path) != 0 ||
      current->alias_count != original->alias_count ||
      current->interface_count != original->interface_count)
    {
      os_typed_publication_release(frame);
      return os_typed_result(OS_REMOVED);
    }

  for (i = 0; i < current->alias_count; i++)
    {
      if (current->aliases == NULL || original->aliases == NULL ||
          current->aliases[i] == NULL || original->aliases[i] == NULL ||
          strcmp(current->aliases[i], original->aliases[i]) != 0)
        {
          os_typed_publication_release(frame);
          return os_typed_result(OS_REMOVED);
        }
    }

  for (i = 0; i < current->interface_count; i++)
    {
      const struct os_epoch_interface_entry *next;
      const struct os_epoch_interface_entry *prev;
      const struct os_compiled_interface_entry *next_row;
      const struct os_compiled_interface_entry *prev_row;
      os_typed_source_key key;
      const void *next_profile;
      const void *prev_profile;
      uint32_t next_bytes;
      uint32_t prev_bytes;

      if (current->interfaces == NULL || original->interfaces == NULL ||
          current->template_rows == NULL || original->template_rows == NULL)
        {
          os_typed_publication_release(frame);
          return os_typed_result(OS_REMOVED);
        }

      next = &current->interfaces[i];
      prev = &original->interfaces[i];
      next_row = &current->template_rows[next->template_index];
      prev_row = &original->template_rows[prev->template_index];
      if (memcmp(next_row->interface_id.bytes, prev_row->interface_id.bytes,
                 sizeof(next_row->interface_id.bytes)) != 0 ||
          next_row->interface_major != prev_row->interface_major ||
          next_row->interface_minor != prev_row->interface_minor ||
          next_row->adapter_module_id != prev_row->adapter_module_id ||
          next_row->adapter_binding_id != prev_row->adapter_binding_id ||
          next_row->profile_binding_id != prev_row->profile_binding_id ||
          next_row->profile_role != prev_row->profile_role ||
          next_row->profile_namespace_binding_id !=
              prev_row->profile_namespace_binding_id ||
          next_row->profile_record_id != prev_row->profile_record_id)
        {
          os_typed_publication_release(frame);
          return os_typed_result(OS_REMOVED);
        }

      if (next_row->profile_binding_id == 0)
        {
          if (next->profile_default_index != UINT32_MAX ||
              prev->profile_default_index != UINT32_MAX)
            {
              os_typed_publication_release(frame);
              return os_typed_result(OS_REMOVED);
            }

          continue;
        }

      key.namespace_binding_id =
          next_row->profile_namespace_binding_id;
      key.record_id = next_row->profile_record_id;
      if (os_typed_config_snapshot_typed_get(
              os_typed_publication_snapshot(frame),
              next->profile_default_index, next_row->profile_binding_id,
              key, &next_profile, &next_bytes).code != OS_OK ||
          os_typed_config_snapshot_typed_get(
              os_typed_publication_snapshot(frozen),
              prev->profile_default_index, prev_row->profile_binding_id,
              key, &prev_profile, &prev_bytes).code != OS_OK ||
          next_bytes != prev_bytes ||
          memcmp(next_profile, prev_profile, next_bytes) != 0)
        {
          os_typed_publication_release(frame);
          return os_typed_result(OS_REMOVED);
        }
    }

  if ((session->device_id & 0x8000000000000000ull) != 0 &&
      (os_typed_publication_backend(frame, current->descriptor_id,
          current->family_id, &active_backend).code != OS_OK ||
       session->backend == NULL ||
       active_backend->context != session->backend->context))
    {
      os_typed_publication_release(frame);
      return os_typed_result(OS_REMOVED);
    }

  projection_device = session->device_id;
  while ((projection_device & 0x8000000000000000ull) != 0)
    {
      const struct os_typed_registry_instance *new_parent;
      const struct os_typed_registry_instance *old_parent;
      os_device_id parent_id = current->parent_device_id;
      if (parent_id == 0 ||
          os_typed_publication_find_device(frame, parent_id, 0,
              &new_parent).code != OS_OK ||
          os_typed_publication_find_device(frozen, parent_id, 0,
              &old_parent).code != OS_OK ||
          new_parent->state != OS_DEVICE_STATE_READY ||
          old_parent->state != OS_DEVICE_STATE_READY ||
          new_parent->generation != old_parent->generation ||
          new_parent->descriptor_id != old_parent->descriptor_id ||
          new_parent->family_id != old_parent->family_id ||
          new_parent->binding_id != old_parent->binding_id ||
          new_parent->role != old_parent->role ||
          new_parent->parent_device_id != old_parent->parent_device_id)
        {
          os_typed_publication_release(frame);
          return os_typed_result(OS_REMOVED);
        }

      projection_device = parent_id;
      current = new_parent;
    }

  result = os_typed_platform_device_projection_compatible(frozen, frame,
      projection_device, &compatible);
  if (result.code != OS_OK || !compatible)
    {
      os_typed_publication_release(frame);
      return result.code == OS_OK ? os_typed_result(OS_REMOVED) : result;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  compatible = !g_gate_closed &&
      g_current_epoch == os_typed_publication_epoch(frame) &&
      (session->state == TYPED_SESSION_OPEN ||
       session->state == TYPED_SESSION_OPENING) &&
      os_typed_binding_frame(session->binding_ref) == frozen;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (!compatible)
    {
      os_typed_publication_release(frame);
      return os_typed_result(OS_BUSY);
    }

  *out_epoch = os_typed_publication_epoch(frame);
  *out_frame = frame;
  return os_typed_result(OS_OK);
}

os_result os_typed_registry_control_claim_locked(
    struct os_session_core *session,
    os_typed_publication_frame *execution_frame)
{
  struct typed_publication_device_runtime *runtime;
  os_result result;

  if (g_gate_closed || execution_frame == NULL ||
      os_typed_publication_epoch(execution_frame) != g_current_epoch)
    {
      return os_typed_result(OS_UNAVAILABLE);
    }

  result = os_typed_publication_runtime(execution_frame,
      session->device_id, session->generation, &runtime);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (runtime->controls != 0 || runtime->active_requests != 0 ||
      os_typed_publication_device_busy_other(execution_frame,
          session->device_id, session->generation) ||
      typed_device_blocked_locked(session->device_id, g_current_epoch))
    {
      return os_typed_result(OS_BUSY);
    }

  runtime->controls++;
  return os_typed_result(OS_OK);
}

void os_typed_registry_control_leave_locked(
    struct os_session_core *session,
    os_typed_publication_frame *execution_frame)
{
  struct typed_publication_device_runtime *runtime;
  if (execution_frame != NULL &&
      os_typed_publication_runtime(execution_frame, session->device_id,
          session->generation, &runtime).code == OS_OK &&
      runtime->controls != 0)
    {
      runtime->controls--;
    }
}

os_result os_typed_registry_request_allowed_locked(
    struct os_session_core *session,
    os_typed_publication_frame *execution_frame,
    os_epoch expected_epoch)
{
  struct typed_publication_device_runtime *runtime;
  os_result result;

  if (expected_epoch != 0 && expected_epoch != g_current_epoch)
    {
      return os_typed_result(OS_REMOVED);
    }

  if (g_gate_closed || execution_frame == NULL ||
      os_typed_publication_epoch(execution_frame) != g_current_epoch)
    {
      return os_typed_result(OS_UNAVAILABLE);
    }

  result = os_typed_publication_runtime(execution_frame,
      session->device_id, session->generation, &runtime);
  if (result.code == OS_OK)
    {
      result = os_typed_result(
          runtime->controls == 0 &&
          !os_typed_publication_device_busy_other(execution_frame,
              session->device_id, session->generation) ? OS_OK : OS_BUSY);
    }

  return result;
}

os_result os_typed_registry_request_claim_locked(
    struct os_session_core *session,
    os_typed_publication_frame *execution_frame)
{
  struct typed_publication_device_runtime *runtime;
  os_result result;

  if (g_gate_closed || execution_frame == NULL ||
      os_typed_publication_epoch(execution_frame) != g_current_epoch)
    {
      return os_typed_result(OS_UNAVAILABLE);
    }

  result = os_typed_publication_runtime(execution_frame,
      session->device_id, session->generation, &runtime);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (runtime->controls != 0 ||
      os_typed_publication_device_busy_other(execution_frame,
          session->device_id, session->generation))
    {
      return os_typed_result(OS_BUSY);
    }

  if (runtime->active_requests == UINT32_MAX)
    {
      return os_typed_result(OS_NO_MEMORY);
    }

  runtime->active_requests++;
  return os_typed_result(OS_OK);
}

void os_typed_registry_request_done_locked(
    struct os_session_core *session,
    os_typed_publication_frame *execution_frame)
{
  struct typed_publication_device_runtime *runtime;
  if (execution_frame != NULL &&
      os_typed_publication_runtime(execution_frame,
          session->device_id, session->generation, &runtime).code == OS_OK &&
      runtime->active_requests != 0)
    {
      runtime->active_requests--;
    }
}

void os_typed_registry_gate_wake(void)
{
  nxsem_post(&g_gate_changed);
  nxsem_post(&g_retired_changed);
}
