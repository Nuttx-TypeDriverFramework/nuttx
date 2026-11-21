#ifndef __FS_INODE_FS_TYPED_NAMESPACE_H
#define __FS_INODE_FS_TYPED_NAMESPACE_H

#include <nuttx/typed/namespace.h>
#include <dirent.h>
#include <sys/stat.h>
#include "inode.h"

#ifndef CONFIG_DISABLE_MOUNTPOINT
struct os_typed_mount_workspace
{
  struct inode_search_s search;
  struct dirent item;
  struct stat status;
  char relative[256];
};
#endif

typedef struct os_typed_namespace_claim_token
{
  const char *const *paths;
  uint32_t count;
  bool active;
} os_typed_namespace_claim_token;

/* The inode lock is the common namespace lock for pseudo-files and typed
 * device paths.  Every successful begin must end after registry publication. */
int os_typed_namespace_claim_begin(const char *path);
int os_typed_namespace_claim_check(const char *path);
void os_typed_namespace_claim_end(void);
int os_typed_namespace_stage_claim_begin(const char *const *paths,
    uint32_t count, os_typed_namespace_claim_token *token);
/* Successful commit_begin holds inode write lock until stage_claim_end. */
int os_typed_namespace_stage_claim_commit_begin(
    os_typed_namespace_claim_token *token);
void os_typed_namespace_stage_claim_end(
    os_typed_namespace_claim_token *token);
/* Cancel only after begin has unlocked and before commit_begin. */
void os_typed_namespace_stage_claim_cancel(
    os_typed_namespace_claim_token *token);
bool os_typed_namespace_stage_reserved(const char *path);
bool os_typed_namespace_stage_active(void);
int os_typed_namespace_existing_kind(const char *path);
int os_typed_namespace_snapshot_begin(const char *directory);
int os_typed_namespace_collect_pseudo_locked(
    const char *directory, os_namespace_entry *entries,
    uint32_t capacity, uint32_t *count, os_epoch epoch);
void os_typed_namespace_snapshot_end(void);
#ifndef CONFIG_DISABLE_MOUNTPOINT
int os_typed_namespace_collect_mount(const char *directory,
    os_namespace_entry *entries, uint32_t capacity, uint32_t *count,
    os_epoch epoch, struct os_typed_mount_workspace *workspace);
#endif

#endif
