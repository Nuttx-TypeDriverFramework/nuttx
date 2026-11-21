#include "host_compat.h"

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <windows.h>
#include "../../../fs/inode/fs_typed_namespace.h"
#include "../../../drivers/typed/core/internal.h"

static INIT_ONCE g_once = INIT_ONCE_STATIC_INIT;
static CRITICAL_SECTION g_namespace_lock;
static os_typed_namespace_claim_token *g_stage_claim;
static const char *g_conflict_path;

static BOOL CALLBACK initialize_lock(PINIT_ONCE once, PVOID context,
                                      PVOID *unused)
{
  (void)once;
  (void)context;
  (void)unused;
  InitializeCriticalSection(&g_namespace_lock);
  return TRUE;
}

static void lock_namespace(void)
{
  InitOnceExecuteOnce(&g_once, initialize_lock, NULL, NULL);
  EnterCriticalSection(&g_namespace_lock);
}

static bool overlap(const char *a, const char *b)
{
  size_t al = strlen(a);
  size_t bl = strlen(b);
  size_t n = al < bl ? al : bl;
  return memcmp(a, b, n) == 0 &&
         (al == bl || (al < bl && b[n] == '/') ||
          (bl < al && a[n] == '/'));
}

static bool direct_child(const char *directory, const char *path)
{
  size_t n = strlen(directory);
  const char *name;
  if (n == 1 && directory[0] == '/')
    {
      name = path + 1;
    }
  else
    {
      if (strncmp(directory, path, n) != 0 || path[n] != '/')
        {
          return false;
        }

      name = path + n + 1;
    }

  return *name != '\0' && strchr(name, '/') == NULL;
}

static int pseudo_kind(const char *path)
{
  if (strcmp(path, "/") == 0 || strcmp(path, "/dev") == 0)
    {
      return 1;
    }

  return g_conflict_path != NULL && strcmp(path, g_conflict_path) == 0 ?
         2 : -ENOENT;
}

/* Test-only injection of an OS pseudo child; typed devices stay Core-owned. */
void n1_host_namespace_conflict(const char *path)
{
  lock_namespace();
  g_conflict_path = path;
  LeaveCriticalSection(&g_namespace_lock);
}

bool os_typed_namespace_stage_active(void)
{
  bool active;
  lock_namespace();
  active = g_stage_claim != NULL;
  LeaveCriticalSection(&g_namespace_lock);
  return active;
}

/* Helpers below run with the namespace lock held by their caller. */
bool os_typed_namespace_stage_reserved(const char *path)
{
  uint32_t i;
  if (g_stage_claim == NULL)
    {
      return false;
    }

  if (!os_typed_registry_path_valid(path, false))
    {
      return true;
    }

  for (i = 0; i < g_stage_claim->count; i++)
    {
      if (overlap(path, g_stage_claim->paths[i]))
        {
          return true;
        }
    }

  return false;
}

int os_typed_namespace_claim_check(const char *path)
{
  const char *pseudo[] = { "/", "/dev", g_conflict_path };
  const char *last;
  char parent[256];
  size_t parent_length;
  int kind;
  uint32_t i;
  if (!os_typed_registry_path_valid(path, false))
    {
      return -EINVAL;
    }

  if (os_typed_namespace_stage_reserved(path))
    {
      return -EEXIST;
    }

  for (i = 0; i < 3; i++)
    {
      if (pseudo[i] != NULL && overlap(path, pseudo[i]) &&
          (strcmp(path, pseudo[i]) == 0 || pseudo_kind(pseudo[i]) == 2))
        {
          return strcmp(path, pseudo[i]) == 0 ? -EEXIST : -ENOTDIR;
        }
    }

  last = strrchr(path, '/');
  parent_length = last == path ? 1u : (size_t)(last - path);
  if (parent_length >= sizeof(parent))
    {
      return -EINVAL;
    }

  memcpy(parent, path, parent_length);
  parent[parent_length] = '\0';
  kind = pseudo_kind(parent);
  if (kind == 2 || os_typed_registry_path_reserved(parent))
    {
      return -ENOTDIR;
    }

  return kind == 1 || os_typed_registry_has_descendant(parent) ?
         0 : -EINVAL;
}

int os_typed_namespace_claim_begin(const char *path)
{
  int result;
  lock_namespace();
  result = os_typed_namespace_claim_check(path);
  if (result < 0)
    {
      LeaveCriticalSection(&g_namespace_lock);
    }

  return result;
}

void os_typed_namespace_claim_end(void)
{
  LeaveCriticalSection(&g_namespace_lock);
}

int os_typed_namespace_stage_claim_begin(const char *const *paths,
    uint32_t count, os_typed_namespace_claim_token *token)
{
  uint32_t i;
  uint32_t j;
  int result = 0;
  if (token == NULL || (count != 0 && paths == NULL))
    {
      return -EINVAL;
    }

  lock_namespace();
  if (g_stage_claim != NULL || token->active)
    {
      result = -EBUSY;
      goto done;
    }

  for (i = 0; i < count; i++)
    {
      if (paths[i] == NULL)
        {
          result = -EINVAL;
          goto done;
        }

      result = os_typed_namespace_claim_check(paths[i]);
      if (result < 0)
        {
          goto done;
        }

      for (j = 0; j < i; j++)
        {
          if (overlap(paths[i], paths[j]))
            {
              result = -EEXIST;
              goto done;
            }
        }
    }

  token->paths = paths;
  token->count = count;
  token->active = true;
  g_stage_claim = token;

done:
  LeaveCriticalSection(&g_namespace_lock);
  return result;
}

int os_typed_namespace_stage_claim_commit_begin(
    os_typed_namespace_claim_token *token)
{
  lock_namespace();
  if (token == NULL || g_stage_claim != token || !token->active)
    {
      LeaveCriticalSection(&g_namespace_lock);
      return -EINVAL;
    }

  return 0;
}

void os_typed_namespace_stage_claim_end(
    os_typed_namespace_claim_token *token)
{
  DEBUGASSERT(token != NULL && g_stage_claim == token && token->active);
  g_stage_claim = NULL;
  token->active = false;
  token->paths = NULL;
  token->count = 0;
  LeaveCriticalSection(&g_namespace_lock);
}

void os_typed_namespace_stage_claim_cancel(
    os_typed_namespace_claim_token *token)
{
  lock_namespace();
  if (token != NULL && g_stage_claim == token && token->active)
    {
      g_stage_claim = NULL;
      token->active = false;
      token->paths = NULL;
      token->count = 0;
    }

  LeaveCriticalSection(&g_namespace_lock);
}

int os_typed_namespace_existing_kind(const char *path)
{
  int kind;
  lock_namespace();
  kind = pseudo_kind(path);
  LeaveCriticalSection(&g_namespace_lock);
  return kind;
}

int os_typed_namespace_snapshot_begin(const char *directory)
{
  int kind;
  lock_namespace();
  kind = pseudo_kind(directory);
  if (kind == 1 || (kind == -ENOENT &&
                    os_typed_registry_has_descendant(directory)))
    {
      return 0;
    }

  LeaveCriticalSection(&g_namespace_lock);
  return kind == 2 ? -ENOTDIR : -ENOENT;
}

int os_typed_namespace_collect_pseudo_locked(
    const char *directory, os_namespace_entry *entries,
    uint32_t capacity, uint32_t *count, os_epoch epoch)
{
  const char *pseudo[] = { "/dev", g_conflict_path };
  uint32_t i;
  for (i = 0; i < 2; i++)
    {
      const char *path = pseudo[i];
      const char *name;
      size_t length;
      if (path == NULL || !direct_child(directory, path))
        {
          continue;
        }

      if (*count == capacity)
        {
          return -ENOMEM;
        }

      name = strrchr(path, '/') + 1;
      length = strlen(name);
      if (length >= sizeof(entries[*count].name) ||
          strlen(path) >= sizeof(entries[*count].path))
        {
          return -ENAMETOOLONG;
        }

      memset(&entries[*count], 0, sizeof(entries[*count]));
      entries[*count].abi.abi_size = sizeof(entries[*count]);
      entries[*count].abi.abi_major = 1;
      entries[*count].snapshot_epoch = epoch;
      entries[*count].node_kind = pseudo_kind(path) == 1 ?
                                  OS_NAMESPACE_NODE_DIRECTORY :
                                  OS_NAMESPACE_NODE_FILE;
      memcpy(entries[*count].name, name, length + 1);
      memcpy(entries[*count].path, path, strlen(path) + 1);
      (*count)++;
    }

  return 0;
}

void os_typed_namespace_snapshot_end(void)
{
  LeaveCriticalSection(&g_namespace_lock);
}
