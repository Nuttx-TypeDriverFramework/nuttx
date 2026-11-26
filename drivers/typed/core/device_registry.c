#include "drivers/typed/core/internal.h"

#include <string.h>
#include <time.h>

struct os_registry_slot
{
  const os_device_boot_desc *desc;
  os_result status;
  uint16_t state;
  bool in_use;
};

static spinlock_t g_reg_lock = SP_UNLOCKED;
static struct os_registry_slot g_devices[OS_CFG_MAX_DEVICES];
static uint32_t g_device_count;

uint64_t os_typed_now_ns(void)
{
  struct timespec ts;
  if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
    {
      return 0u;
    }

  return (uint64_t)ts.tv_sec * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec;
}

os_result os_typed_wait_sem(sem_t *sem, os_deadline deadline)
{
  struct timespec ts;
  int ret;

  if (sem == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  if (deadline.monotonic_ns == 0u)
    {
      ret = nxsem_trywait(sem);
      return os_core_res(ret == 0 ? OS_OK : OS_TIMEOUT);
    }

  if (deadline.monotonic_ns == UINT64_MAX)
    {
      do
        {
          ret = nxsem_wait_uninterruptible(sem);
        }
      while (ret == -EINTR);
      return os_core_res(ret == 0 ? OS_OK : OS_IO_ERROR);
    }

  ts.tv_sec = (time_t)(deadline.monotonic_ns / UINT64_C(1000000000));
  ts.tv_nsec = (long)(deadline.monotonic_ns % UINT64_C(1000000000));
  ret = nxsem_clockwait_uninterruptible(sem, CLOCK_MONOTONIC, &ts);
  if (ret == 0)
    {
      return os_core_res(OS_OK);
    }

  if (ret == -ETIMEDOUT)
    {
      return os_core_res(OS_TIMEOUT);
    }

  return os_core_res(OS_IO_ERROR);
}

bool os_typed_registry_path_valid(const char *path, bool allow_root)
{
  size_t len;
  size_t i;

  if (path == NULL || path[0] != '/')
    {
      return false;
    }

  len = strlen(path);
  if (len >= OS_DEVICE_PATH_MAX)
    {
      return false;
    }

  if (len == 1u)
    {
      return allow_root;
    }

  if (path[len - 1u] == '/')
    {
      return false;
    }

  for (i = 1u; i < len; i++)
    {
      if (path[i] == '/' && path[i - 1u] == '/')
        {
          return false;
        }

      if (path[i] == '.' && path[i - 1u] == '/' &&
          (path[i + 1u] == '\0' || path[i + 1u] == '/' ||
           (path[i + 1u] == '.' &&
            (path[i + 2u] == '\0' || path[i + 2u] == '/'))))
        {
          return false;
        }
    }

  return true;
}

static bool paths_overlap(const char *typed_path, const char *vfs_path)
{
  char norm[OS_DEVICE_PATH_MAX];
  size_t n = 0u;
  size_t i = 0u;
  size_t tlen;

  if (typed_path == NULL || vfs_path == NULL || vfs_path[0] == '\0')
    {
      return false;
    }

  norm[n++] = '/';
  while (vfs_path[i] == '/')
    {
      i++;
    }

  while (vfs_path[i] != '\0')
    {
      if (n + 1u >= sizeof(norm))
        {
          return false;
        }

      if (vfs_path[i] == '/')
        {
          while (vfs_path[i] == '/')
            {
              i++;
            }

          if (vfs_path[i] == '\0')
            {
              break;
            }

          norm[n++] = '/';
        }
      else
        {
          norm[n++] = vfs_path[i++];
        }
    }

  norm[n] = '\0';
  if (n == 1u)
    {
      return true;
    }

  tlen = strlen(typed_path);
  if (tlen == n && memcmp(typed_path, norm, n) == 0)
    {
      return true;
    }

  if (tlen > n && memcmp(typed_path, norm, n) == 0 && typed_path[n] == '/')
    {
      return true;
    }

  if (n > tlen && memcmp(typed_path, norm, tlen) == 0 && norm[tlen] == '/')
    {
      return true;
    }

  return false;
}

bool os_typed_registry_path_overlaps(const char *path)
{
  irqstate_t flags;
  uint32_t i;
  bool hit = false;

  if (path == NULL || path[0] == '\0')
    {
      return false;
    }

  flags = spin_lock_irqsave(&g_reg_lock);
  for (i = 0u; i < g_device_count; i++)
    {
      const os_device_boot_desc *d = g_devices[i].desc;
      if (g_devices[i].in_use && d != NULL && d->path != NULL &&
          paths_overlap(d->path, path))
        {
          hit = true;
          break;
        }
    }

  spin_unlock_irqrestore(&g_reg_lock, flags);
  return hit;
}

void os_typed_registry_reset(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_reg_lock);
  memset(g_devices, 0, sizeof(g_devices));
  g_device_count = 0u;
  spin_unlock_irqrestore(&g_reg_lock, flags);
}

os_result os_typed_registry_add(const os_device_boot_desc *dev)
{
  irqstate_t flags;
  uint32_t i;

  if (dev == NULL || dev->device_id == 0u ||
      (dev->path != NULL && !os_typed_registry_path_valid(dev->path, false)))
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  flags = spin_lock_irqsave(&g_reg_lock);
  if (g_device_count >= OS_CFG_MAX_DEVICES)
    {
      spin_unlock_irqrestore(&g_reg_lock, flags);
      return os_core_res(OS_NO_MEMORY);
    }

  for (i = 0u; i < g_device_count; i++)
    {
      const os_device_boot_desc *existing = g_devices[i].desc;
      if (existing->device_id == dev->device_id)
        {
          spin_unlock_irqrestore(&g_reg_lock, flags);
          return os_core_res(OS_ALREADY_EXISTS);
        }

      if (existing->path != NULL && dev->path != NULL &&
          paths_overlap(existing->path, dev->path))
        {
          spin_unlock_irqrestore(&g_reg_lock, flags);
          return os_core_res(OS_ALREADY_EXISTS);
        }
    }

  g_devices[g_device_count].desc = dev;
  g_devices[g_device_count].state = OS_DEVICE_STATE_REGISTERED;
  g_devices[g_device_count].status = os_core_res(OS_PENDING);
  g_devices[g_device_count].in_use = true;
  g_device_count++;
  spin_unlock_irqrestore(&g_reg_lock, flags);
  return OS_RESULT_OK;
}

os_result os_typed_registry_set_state(os_device_id device_id, uint16_t state,
                                      os_result status)
{
  irqstate_t flags = spin_lock_irqsave(&g_reg_lock);
  uint32_t i;

  for (i = 0u; i < g_device_count; i++)
    {
      if (g_devices[i].in_use && g_devices[i].desc->device_id == device_id)
        {
          g_devices[i].state = state;
          g_devices[i].status = status;
          spin_unlock_irqrestore(&g_reg_lock, flags);
          return OS_RESULT_OK;
        }
    }

  spin_unlock_irqrestore(&g_reg_lock, flags);
  return os_core_res(OS_NOT_FOUND);
}

os_result os_typed_registry_get_state(os_device_id device_id,
                                      uint16_t *out_state,
                                      os_result *out_status)
{
  irqstate_t flags = spin_lock_irqsave(&g_reg_lock);
  uint32_t i;

  for (i = 0u; i < g_device_count; i++)
    {
      if (g_devices[i].in_use && g_devices[i].desc->device_id == device_id)
        {
          if (out_state != NULL)
            {
              *out_state = g_devices[i].state;
            }

          if (out_status != NULL)
            {
              *out_status = g_devices[i].status;
            }

          spin_unlock_irqrestore(&g_reg_lock, flags);
          return OS_RESULT_OK;
        }
    }

  spin_unlock_irqrestore(&g_reg_lock, flags);
  return os_core_res(OS_NOT_FOUND);
}

const os_device_boot_desc *os_typed_registry_find_by_id(os_device_id device_id)
{
  irqstate_t flags = spin_lock_irqsave(&g_reg_lock);
  const os_device_boot_desc *found = NULL;
  uint32_t i;

  for (i = 0u; i < g_device_count; i++)
    {
      if (g_devices[i].in_use && g_devices[i].desc->device_id == device_id)
        {
          found = g_devices[i].desc;
          break;
        }
    }

  spin_unlock_irqrestore(&g_reg_lock, flags);
  return found;
}

const os_device_boot_desc *os_typed_registry_find_by_path(const char *path,
                                                          uint16_t *out_state)
{
  irqstate_t flags;
  const os_device_boot_desc *found = NULL;
  uint32_t i;

  if (path == NULL || path[0] == '\0')
    {
      return NULL;
    }

  flags = spin_lock_irqsave(&g_reg_lock);
  for (i = 0u; i < g_device_count; i++)
    {
      const os_device_boot_desc *d = g_devices[i].desc;
      if (g_devices[i].in_use && d != NULL && d->path != NULL &&
          strcmp(d->path, path) == 0)
        {
          found = d;
          if (out_state != NULL)
            {
              *out_state = g_devices[i].state;
            }

          break;
        }
    }

  spin_unlock_irqrestore(&g_reg_lock, flags);
  return found;
}

uint32_t os_typed_registry_count(void)
{
  irqstate_t flags = spin_lock_irqsave(&g_reg_lock);
  uint32_t count = g_device_count;
  spin_unlock_irqrestore(&g_reg_lock, flags);
  return count;
}

const os_device_boot_desc *os_typed_registry_at(uint32_t index,
                                                uint16_t *out_state)
{
  irqstate_t flags = spin_lock_irqsave(&g_reg_lock);
  const os_device_boot_desc *d = NULL;

  if (index < g_device_count && g_devices[index].in_use)
    {
      d = g_devices[index].desc;
      if (out_state != NULL)
        {
          *out_state = g_devices[index].state;
        }
    }

  spin_unlock_irqrestore(&g_reg_lock, flags);
  return d;
}

static void fill_device_info(const os_device_boot_desc *d, uint16_t state,
                             os_device_info *out)
{
  memset(out, 0, sizeof(*out));
  out->device_id = d->device_id;
  out->parent_device_id = d->parent_device_id;
  out->family_id = d->family_id;
  out->state = state;
  out->path = d->path;
  out->compatible = d->compatible;
}

os_result os_device_lookup(const char *path, os_device_info *out)
{
  const os_device_boot_desc *d;
  uint16_t state = 0u;

  if (path == NULL || out == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  d = os_typed_registry_find_by_path(path, &state);
  if (d == NULL)
    {
      return os_core_res(OS_NOT_FOUND);
    }

  fill_device_info(d, state, out);
  return OS_RESULT_OK;
}

os_result os_device_get_info(os_device_id device_id, os_device_info *out)
{
  const os_device_boot_desc *d;
  uint16_t state = 0u;

  if (device_id == 0u || out == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  d = os_typed_registry_find_by_id(device_id);
  if (d == NULL ||
      os_typed_registry_get_state(device_id, &state, NULL).code != OS_OK)
    {
      return os_core_res(OS_NOT_FOUND);
    }

  fill_device_info(d, state, out);
  return OS_RESULT_OK;
}

os_result os_device_get_status(os_device_id device_id, os_result *out)
{
  if (device_id == 0u || out == NULL)
    {
      return os_core_res(OS_INVALID_ARGUMENT);
    }

  return os_typed_registry_get_state(device_id, NULL, out);
}
