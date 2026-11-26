/****************************************************************************
 * fs/inode/fs_typed_namespace.h
 *
 * SPDX-License-Identifier: Apache-2.0
 ****************************************************************************/

#ifndef __FS_INODE_FS_TYPED_NAMESPACE_H
#define __FS_INODE_FS_TYPED_NAMESPACE_H

#include <nuttx/config.h>
#include <nuttx/compiler.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

bool os_typed_namespace_blocks_vfs_path(FAR const char *path);
bool os_typed_namespace_vfs_conflicts(FAR const char *path);

#ifdef __cplusplus
}
#endif

#endif /* __FS_INODE_FS_TYPED_NAMESPACE_H */
