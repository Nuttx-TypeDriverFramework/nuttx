#ifndef __FS_DRIVER_FS_TYPED_STORAGE_H
#define __FS_DRIVER_FS_TYPED_STORAGE_H

#include <nuttx/config.h>
#include <nuttx/fs/fs.h>
#include <stdbool.h>
#include <stdint.h>

struct fs_typed_storage;

int fs_typed_storage_acquire(const char *source, const char *fstype,
                             unsigned long mountflags,
                             struct fs_typed_storage **out);
struct inode *fs_typed_storage_inode(struct fs_typed_storage *storage);
void fs_typed_storage_bound(struct fs_typed_storage *storage, void *handle);
void fs_typed_storage_published(struct fs_typed_storage *storage,
                                struct inode *mountpoint);
int fs_typed_storage_prepare_unmount(struct fs_typed_storage *storage,
                                     unsigned int flags);
void fs_typed_storage_unbound(struct fs_typed_storage *storage);
int fs_typed_storage_cleanup(struct fs_typed_storage *storage);
void fs_typed_storage_inode_free(struct inode *inode);
struct fs_typed_storage *fs_typed_storage_from_inode(struct inode *inode);
struct fs_typed_storage *fs_typed_storage_from_handle(void *handle);
struct fs_typed_storage *fs_typed_storage_from_placeholder(struct inode *inode);
void fs_typed_storage_unmount_abort(struct fs_typed_storage *storage);
void fs_typed_storage_cleanup_failed(struct fs_typed_storage *storage);
int fs_typed_storage_service_register(uint32_t service_id,
    const uint64_t *boot_consumers, uint32_t consumer_count);
bool fs_typed_storage_transition_active(void);
int fs_typed_storage_unmount_claim(struct fs_typed_storage *storage);

#endif
