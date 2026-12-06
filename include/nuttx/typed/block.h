#ifndef __INCLUDE_NUTTX_TYPED_BLOCK_H
#define __INCLUDE_NUTTX_TYPED_BLOCK_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_block
{
  uint32_t v;  /* (generation << 16) | slot_index */
} os_block;

_Static_assert(sizeof(os_block) == 4u, "os_block must be 4 bytes");

#define OS_BLOCK_INVALID ((os_block){ 0u })

typedef struct os_block_alias
{
  const char *name;
  bool optional;
} os_block_alias;

typedef enum os_block_media_kind
{
  OS_BLOCK_MEDIA_UNKNOWN = 0u,
  OS_BLOCK_MEDIA_SDSC    = 1u,  /* SD v1.x / v2.0 Standard Capacity (<= 2 GB) */
  OS_BLOCK_MEDIA_SDHC    = 2u,  /* SD High Capacity (2 GB .. 32 GB) */
  OS_BLOCK_MEDIA_SDXC    = 3u,  /* SD Extended Capacity (32 GB .. 2 TB) */
  OS_BLOCK_MEDIA_EMMC    = 4u,  /* JEDEC Embedded MultiMediaCard */
  OS_BLOCK_MEDIA_OTHER   = 5u
} os_block_media_kind;

typedef enum os_block_flags
{
  OS_BLOCK_FLAG_NONE          = 0u,
  OS_BLOCK_FLAG_REMOVABLE     = 1u << 0, /* 具备热插拔卡槽语义 */
  OS_BLOCK_FLAG_MEDIA_PRESENT = 1u << 1, /* 当前物理介质在位且已完成识别 */
  OS_BLOCK_FLAG_READ_ONLY     = 1u << 2, /* 硬件 WP 写保护开关有效或 CSD 永久/临时写保护 */
  OS_BLOCK_FLAG_SUPPORTS_TRIM = 1u << 3, /* 支持 os_block_trim 擦除提示 */
  OS_BLOCK_FLAG_VFS_MOUNTED   = 1u << 4  /* 当前已被 NuttX VFS (如 FAT32) 独占打开 */
} os_block_flags;

typedef struct os_block_info
{
  uint64_t            sector_count;       /* 逻辑扇区总数（64 位支持 >2TB 容量） */
  uint32_t            sector_bytes;       /* 单逻辑扇区字节数（SD/eMMC 恒为 512u） */
  uint32_t            optimal_io_sectors; /* 推荐多块流式读写对齐扇区数（AU / Erase Group） */
  uint32_t            bus_hz;             /* 当前实际生效总线时钟频率 (Hz) */
  uint32_t            media_generation;   /* 单调递增介质代际号（每次重新枚举新卡 +1，非 0） */
  uint32_t            flags;              /* os_block_flags 位组合 */
  os_block_media_kind media_kind;         /* 识别出的物理介质类别 */
  uint8_t             bus_width;          /* 当前生效数据线位宽：1、4 或 8 */
  uint8_t             manufacturer_id;    /* CID MID 厂商标识 */
  char                product_name[8];    /* CID PNM 产品名（NUL 结尾 ASCII） */
} os_block_info;

typedef enum os_block_event_mask
{
  OS_BLOCK_EV_MEDIA_INSERTED = 1u << 0,
  OS_BLOCK_EV_MEDIA_REMOVED  = 1u << 1,
  OS_BLOCK_EV_IO_ERROR       = 1u << 2
} os_block_event_mask;

#define OS_BLOCK_EV_ALL \
  (OS_BLOCK_EV_MEDIA_INSERTED | OS_BLOCK_EV_MEDIA_REMOVED | \
   OS_BLOCK_EV_IO_ERROR)

typedef struct os_block_state
{
  uint64_t read_sectors;
  uint64_t write_sectors;
  uint64_t trim_sectors;
  uint32_t error_count;
  uint32_t media_generation;
  bool     open;
  bool     media_stale;
  bool     read_only;
  bool     vfs_mounted;
} os_block_state;

typedef struct os_block_listener
{
  void (*on_event)(struct os_block_listener *self, uint32_t events);
  struct os_block_listener *next; /* Framework-managed; zero-init before watch */
  uint32_t                  mask; /* Framework-managed */
} os_block_listener;

typedef struct os_block_media_state
{
  bool        present;
  bool        removable;
  bool        vfs_mounted;
  const char *vfs_path;
} os_block_media_state;

typedef struct os_block_automount_info
{
  const char *dev_path;
  size_t      dev_path_len;
  const char *mount_point;
  size_t      mount_point_len;
  bool        running;
  bool        present;
  bool        mounted;
  bool        suspended;
  uint32_t    insert_count;
  uint32_t    remove_count;
  uint32_t    mount_ok_count;
  uint32_t    mount_fail_count;
  int         last_mount_errno;
} os_block_automount_info;

os_result os_block_open(const os_block_alias *alias, os_block *out);
os_result os_block_open_path(const char *path, os_block *out);
os_result os_block_open_device(const struct os_device_desc *dev, os_block *out);
os_result os_block_close(os_block blk, os_deadline deadline);

os_result os_block_get_info(os_block blk, os_block_info *out);
os_result os_block_get_state(os_block blk, os_block_state *out);

os_result os_block_read(os_block blk,
                        uint64_t start_lba,
                        uint8_t *buf,
                        uint32_t sector_count,
                        os_deadline deadline);

os_result os_block_write(os_block blk,
                         uint64_t start_lba,
                         const uint8_t *buf,
                         uint32_t sector_count,
                         os_deadline deadline);

os_result os_block_sync(os_block blk, os_deadline deadline);

os_result os_block_trim(os_block blk,
                        uint64_t start_lba,
                        uint64_t sector_count,
                        os_deadline deadline);

os_result os_block_abort(os_block blk);

os_result os_block_set_listener(os_block blk,
                                os_block_listener *listener,
                                uint32_t event_mask);

os_result os_block_watch_media(const os_block_alias *alias,
                               os_block_listener *listener,
                               uint32_t event_mask,
                               os_block_media_state *out_initial_state);

os_result os_block_watch_media_path(const char *path,
                                    os_block_listener *listener,
                                    uint32_t event_mask,
                                    os_block_media_state *out_initial_state);

os_result os_block_watch_media_device(const struct os_device_desc *dev,
                                      os_block_listener *listener,
                                      uint32_t event_mask);

os_result os_block_unwatch_media(const os_block_alias *alias,
                                 os_block_listener *listener);

os_result os_block_unwatch_media_path(const char *path,
                                      os_block_listener *listener);

os_result os_block_unwatch_media_device(const struct os_device_desc *dev,
                                        os_block_listener *listener);

os_result os_block_automount_start(const os_block_alias *alias,
                                   const char *mount_point,
                                   const char *fstype);

os_result os_block_automount_start_path(const char *path,
                                        const char *mount_point,
                                        const char *fstype);

os_result os_block_automount_stop_all(void);

os_result os_block_automount_stop_alias(const os_block_alias *alias);

os_result os_block_automount_stop_path(const char *path);

os_result os_block_automount_suspend(const os_block_alias *alias, bool force);

os_result os_block_automount_resume(const os_block_alias *alias);

os_result os_block_automount_suspend_path(const char *path, bool force);

os_result os_block_automount_resume_path(const char *path);

/* Snapshot automount slot state. Copies NUL-terminated dev_path and
 * mount_point into caller-provided buffers (when non-NULL and size > 0),
 * setting out->dev_path / out->mount_point to those buffers (or NULL when
 * omitted) and recording untruncated lengths in dev_path_len / mount_point_len.
 */
os_result os_block_automount_get_info_alias(const os_block_alias *alias,
                                            os_block_automount_info *out,
                                            char *dev_path_buf,
                                            size_t dev_path_buf_size,
                                            char *mount_point_buf,
                                            size_t mount_point_buf_size);

os_result os_block_automount_get_info_path(const char *path,
                                           os_block_automount_info *out,
                                           char *dev_path_buf,
                                           size_t dev_path_buf_size,
                                           char *mount_point_buf,
                                           size_t mount_point_buf_size);

uint32_t os_block_automount_count(void);

os_result os_block_automount_get_info_at(uint32_t index,
                                         os_block_automount_info *out,
                                         char *dev_path_buf,
                                         size_t dev_path_buf_size,
                                         char *mount_point_buf,
                                         size_t mount_point_buf_size);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BLOCK_H */
