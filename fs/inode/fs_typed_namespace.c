#include <nuttx/config.h>

#ifdef CONFIG_TYPED_DRIVER_FRAMEWORK
#include <errno.h>
#include <assert.h>
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "inode.h"
#include "fs_typed_namespace.h"

static os_typed_namespace_claim_token *g_stage_claim;

static bool typed_paths_overlap(const char *left, const char *right)
{
  size_t left_length = strlen(left);
  size_t right_length = strlen(right);
  size_t common = left_length < right_length ? left_length : right_length;

  return memcmp(left, right, common) == 0 &&
         (left_length == right_length ||
          (left_length < right_length && right[common] == '/') ||
          (right_length < left_length && left[common] == '/'));
}

bool os_typed_namespace_stage_active(void)
{
  return g_stage_claim != NULL;
}

/* Caller holds inode_lock. The stage owns every path string until end. */
bool os_typed_namespace_stage_reserved(const char *path)
{
  uint32_t i;

  if (g_stage_claim == NULL || g_stage_claim->count == 0)
    {
      return false;
    }

  if (!os_typed_registry_path_valid(path, false))
    {
      return true;
    }

  for (i = 0; i < g_stage_claim->count; i++)
    {
      if (typed_paths_overlap(path, g_stage_claim->paths[i]))
        {
          return true;
        }
    }

  return false;
}

/* Called with inode_lock held, before the typed registry publishes paths. */
int os_typed_namespace_claim_check(const char *path)
{
  struct inode_search_s search;
  int ret;

  if (!os_typed_registry_path_valid(path, false))
    {
      return -EINVAL;
    }

  if (os_typed_namespace_stage_reserved(path))
    {
      return -EEXIST;
    }

  SETUP_SEARCH(&search, path, false);
  ret = inode_search(&search);
  if (ret == -ENOENT && search.buffer != NULL)
    {
      ret = -EINVAL;
    }

  if (ret == -ENOENT && search.parent != NULL &&
      !INODE_IS_PSEUDODIR(search.parent))
    {
      ret = -ENOTDIR;
    }

  RELEASE_SEARCH(&search);
  return ret >= 0 ? -EEXIST : ret == -ENOENT ? 0 : ret;
}

int os_typed_namespace_stage_claim_begin(const char *const *paths,
    uint32_t count, os_typed_namespace_claim_token *token)
{
  uint32_t i;
  uint32_t j;
  int ret = 0;

  if (token == NULL || (count != 0 && paths == NULL))
    {
      return -EINVAL;
    }

  inode_lock();
  if (g_stage_claim != NULL || token->active)
    {
      ret = -EBUSY;
      goto out;
    }

  for (i = 0; i < count; i++)
    {
      if (paths[i] == NULL)
        {
          ret = -EINVAL;
          goto out;
        }

      ret = os_typed_namespace_claim_check(paths[i]);
      if (ret < 0)
        {
          goto out;
        }

      for (j = 0; j < i; j++)
        {
          if (typed_paths_overlap(paths[i], paths[j]))
            {
              ret = -EEXIST;
              goto out;
            }
        }
    }

  token->paths = paths;
  token->count = count;
  token->active = true;
  g_stage_claim = token;

out:
  inode_unlock();
  return ret;
}

int os_typed_namespace_stage_claim_commit_begin(
    os_typed_namespace_claim_token *token)
{
  inode_lock();
  if (token == NULL || g_stage_claim != token || !token->active)
    {
      inode_unlock();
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
  inode_unlock();
}

void os_typed_namespace_stage_claim_cancel(
    os_typed_namespace_claim_token *token)
{
  inode_lock();
  if (token != NULL && g_stage_claim == token && token->active)
    {
      g_stage_claim = NULL;
      token->active = false;
      token->paths = NULL;
      token->count = 0;
    }

  inode_unlock();
}

int os_typed_namespace_claim_begin(const char *path)
{
  int ret;

  inode_lock();
  ret = os_typed_namespace_claim_check(path);
  if (ret < 0)
    {
      inode_unlock();
    }

  return ret;
}

void os_typed_namespace_claim_end(void)
{
  inode_unlock();
}

int os_typed_namespace_existing_kind(const char *path)
{
  struct inode_search_s search;
  int ret;

  inode_rlock();
  SETUP_SEARCH(&search, path, false);
  ret = inode_search(&search);
  if (ret >= 0)
    {
      ret = INODE_IS_PSEUDODIR(search.node) ||
            INODE_IS_MOUNTPT(search.node) ? 1 : 2;
    }

  RELEASE_SEARCH(&search);
  inode_runlock();
  return ret;
}

int os_typed_namespace_snapshot_begin(const char *directory)
{
  struct inode_search_s search;
  int ret;

  inode_rlock();
  SETUP_SEARCH(&search, directory, false);
  ret = inode_search(&search);
  if (ret < 0)
    {
      RELEASE_SEARCH(&search);
      if (os_typed_registry_has_descendant(directory))
        {
          return 0;
        }

      inode_runlock();
      return -ENOENT;
    }

#ifndef CONFIG_DISABLE_MOUNTPOINT
  if (INODE_IS_MOUNTPT(search.node))
    {
      RELEASE_SEARCH(&search);
      inode_runlock();
      return -EXDEV;
    }
#endif

  if (!INODE_IS_PSEUDODIR(search.node))
    {
      RELEASE_SEARCH(&search);
      inode_runlock();
      return -ENOTDIR;
    }

  RELEASE_SEARCH(&search);
  return 0;
}

int os_typed_namespace_collect_pseudo_locked(
    const char *directory, os_namespace_entry *entries,
    uint32_t capacity, uint32_t *count, os_epoch epoch)
{
  struct inode_search_s search;
  struct inode *child;
  size_t directory_length;
  size_t name_length;
  struct stat status;
  int ret;

  SETUP_SEARCH(&search, directory, false);
  ret = inode_search(&search);
  if (ret < 0)
    {
      RELEASE_SEARCH(&search);
      return os_typed_registry_has_descendant(directory) ? 0 : ret;
    }

  directory_length = strlen(directory);
  for (child = search.node->i_child; child != NULL; child = child->i_peer)
    {
      if (*count == capacity)
        {
          RELEASE_SEARCH(&search);
          return -ENOMEM;
        }

      name_length = strlen(child->i_name);
      if (name_length == 0 || name_length >= sizeof(entries[0].name) ||
          directory_length + name_length + 2 > sizeof(entries[0].path))
        {
          RELEASE_SEARCH(&search);
          return -ENAMETOOLONG;
        }

      memset(&entries[*count], 0, sizeof(entries[*count]));
      entries[*count].abi.abi_size = sizeof(os_namespace_entry);
      entries[*count].abi.abi_major = 1;
      entries[*count].name[0] = '\0';
      memcpy(entries[*count].name, child->i_name, name_length + 1);
      if (directory_length == 1 && directory[0] == '/')
        {
          entries[*count].path[0] = '/';
          memcpy(entries[*count].path + 1, child->i_name,
                 name_length + 1);
        }
      else
        {
          memcpy(entries[*count].path, directory, directory_length);
          entries[*count].path[directory_length] = '/';
          memcpy(entries[*count].path + directory_length + 1,
                 child->i_name, name_length + 1);
        }

      entries[*count].snapshot_epoch = epoch;
      entries[*count].node_kind =
          INODE_IS_PSEUDODIR(child) || INODE_IS_MOUNTPT(child) ?
          OS_NAMESPACE_NODE_DIRECTORY : OS_NAMESPACE_NODE_FILE;
      (*count)++;
    }

  RELEASE_SEARCH(&search);
  return 0;
}

void os_typed_namespace_snapshot_end(void)
{
  inode_runlock();
}

#ifndef CONFIG_DISABLE_MOUNTPOINT
int os_typed_namespace_collect_mount(const char *directory,
    os_namespace_entry *entries, uint32_t capacity, uint32_t *count,
    os_epoch epoch, struct os_typed_mount_workspace *workspace)
{
  struct inode_search_s *search = &workspace->search;
  struct inode *mountpt;
  struct fs_dirent_s *stream = NULL;
  struct dirent *item = &workspace->item;
  struct stat *status = &workspace->status;
  char *relative = workspace->relative;
  size_t directory_length = strlen(directory);
  size_t relative_length;
  size_t name_length;
  int ret;
  int close_ret;

  /* Resolve and pin one mount instance before calling its operations. */
  inode_rlock();
  SETUP_SEARCH(search, directory, false);
  ret = inode_search(search);
  if (ret < 0 || !INODE_IS_MOUNTPT(search->node))
    {
      RELEASE_SEARCH(search);
      inode_runlock();
      return ret < 0 ? ret : -ENOTDIR;
    }

  mountpt = search->node;
  relative_length = strlen(search->relpath);
  if (relative_length >= sizeof(workspace->relative) ||
      mountpt->u.i_mops == NULL ||
      mountpt->u.i_mops->opendir == NULL ||
      mountpt->u.i_mops->readdir == NULL ||
      mountpt->u.i_mops->stat == NULL)
    {
      RELEASE_SEARCH(search);
      inode_runlock();
      return relative_length >= sizeof(workspace->relative) ?
             -ENAMETOOLONG : -ENOSYS;
    }

  memcpy(relative, search->relpath, relative_length + 1);
  inode_addref(mountpt);
  atomic_fetch_add(&mountpt->i_typed_mount_pins, 1);
  RELEASE_SEARCH(search);
  inode_runlock();

  ret = mountpt->u.i_mops->opendir(mountpt, relative, &stream);
  if (ret < 0)
    {
      goto out_unpin;
    }

  for (;;)
    {
      ret = mountpt->u.i_mops->readdir(mountpt, stream, item);
      if (ret == -ENOENT)
        {
          ret = 0;
          break;
        }

      if (ret < 0)
        {
          break;
        }

      if (strcmp(item->d_name, ".") == 0 ||
          strcmp(item->d_name, "..") == 0)
        {
          continue;
        }

      name_length = strlen(item->d_name);
      if (*count == capacity ||
          name_length >= sizeof(entries[0].name) ||
          directory_length + (directory_length == 1 ? 0 : 1) +
          name_length + 1 > sizeof(entries[0].path) ||
          relative_length + (relative_length == 0 ? 0 : 1) +
          name_length + 1 > sizeof(workspace->relative))
        {
          ret = *count == capacity ? -ENOMEM : -ENAMETOOLONG;
          break;
        }

      memset(&entries[*count], 0, sizeof(entries[*count]));
      entries[*count].abi.abi_size = sizeof(os_namespace_entry);
      entries[*count].abi.abi_major = 1;
      memcpy(entries[*count].name, item->d_name, name_length + 1);
      memcpy(entries[*count].path, directory, directory_length);
      if (directory_length != 1)
        {
          entries[*count].path[directory_length] = '/';
          memcpy(entries[*count].path + directory_length + 1,
                 item->d_name, name_length + 1);
        }
      else
        {
          memcpy(entries[*count].path + 1, item->d_name,
                 name_length + 1);
        }

      if (relative_length != 0)
        {
          relative[relative_length] = '/';
          memcpy(relative + relative_length + 1,
                 item->d_name, name_length + 1);
        }
      else
        {
          memcpy(relative, item->d_name, name_length + 1);
        }

      ret = mountpt->u.i_mops->stat(mountpt, relative, status);
      relative[relative_length] = '\0';
      if (ret < 0)
        {
          break;
        }

      entries[*count].snapshot_epoch = epoch;
      entries[*count].node_kind = S_ISDIR(status->st_mode) ?
          OS_NAMESPACE_NODE_DIRECTORY : OS_NAMESPACE_NODE_FILE;
      (*count)++;
    }

  close_ret = mountpt->u.i_mops->closedir != NULL ?
              mountpt->u.i_mops->closedir(mountpt, stream) : 0;
  if (ret == 0 && close_ret < 0)
    {
      ret = close_ret;
    }

out_unpin:
  atomic_fetch_sub(&mountpt->i_typed_mount_pins, 1);
  inode_release(mountpt);
  return ret;
}
#endif
#endif
