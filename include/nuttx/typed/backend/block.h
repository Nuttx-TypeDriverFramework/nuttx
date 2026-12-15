#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_BLOCK_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_BLOCK_H

#include <nuttx/typed/block.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_block_family_config_t
{
  const char        *vfs_path;      /* 如 "/dev/sd0"；不导出 VFS 块节点时为 "" */
  uint8_t           *bounce_buf;    /* 可选静态多扇区对齐回弹池切片 (CRefStorage) */
  uint32_t           bounce_bytes;  /* 0 或 512B 的整数倍 */
  uint32_t           max_hz;        /* 设备树配置的最高总线频率 (Hz) */
  os_family_dma_caps dma;           /* Poll / Irq / Dma 三态与主控能力描述 */
} os_block_family_config_t;

typedef struct os_block_port os_block_port;
typedef struct os_block_backend os_block_backend;

typedef struct os_block_backend_ops
{
  /* SMP Backend IRQ-Quiesce Contract (see platform.h):
   * - close() (and protocol reset hooks; thread context only): MUST mask
   *   affected hardware IRQ source(s) and invoke
   *   os_device_irq_synchronize_all(dev) before returning.
   * - abort() (ISR-callable / spinlock-safe): strictly non-blocking; MUST NOT
   *   invoke os_device_irq_synchronize_all(dev) (cross-CPU IRQ quiesce is
   *   performed by thread-context close() and protocol reset hooks).
   */
  os_result (*open)(os_block_backend *hw,
                    os_deadline deadline,
                    uint32_t *out_media_gen);
  void      (*close)(os_block_backend *hw);
  void      (*abort)(os_block_backend *hw);
  void      (*clear_abort)(os_block_backend *hw);
  os_result (*probe_media)(os_block_backend *hw,
                           bool allow_bus_xfer,
                           os_deadline deadline,
                           bool *out_present,
                           bool *out_read_only,
                           uint32_t *out_media_gen);
  os_result (*query_presence)(os_block_backend *hw, bool *out_present);
  os_result (*get_info)(os_block_backend *hw, os_block_info *out);
  os_result (*read)(os_block_backend *hw,
                    uint64_t start_lba,
                    uint8_t *buf,
                    uint32_t sector_count,
                    os_deadline deadline);
  os_result (*write)(os_block_backend *hw,
                     uint64_t start_lba,
                     const uint8_t *buf,
                     uint32_t sector_count,
                     os_deadline deadline);
  os_result (*sync)(os_block_backend *hw, os_deadline deadline);
  os_result (*trim)(os_block_backend *hw,
                    uint64_t start_lba,
                    uint64_t sector_count,
                    os_deadline deadline);
} os_block_backend_ops;

struct os_block_backend
{
  const os_block_backend_ops *ops;
  os_block_port              *owner;
};

/* Data-driven family reset hooks (idempotent intrusive list, zero static cap).
 * Allows protocol backends to register teardown callbacks invoked by
 * os_block_family_reset() without block core coupling to concrete protocols.
 */
typedef struct os_block_reset_hook
{
  struct os_block_reset_hook *next;
  void (*on_reset)(void);
} os_block_reset_hook;

os_result os_block_register_device(const os_device_desc *dev,
                                   os_block_backend *hw);
void os_block_backend_notify_event(os_block_port *port, uint32_t events);
void os_block_register_reset_hook(os_block_reset_hook *hook);
void os_block_unregister_reset_hook(os_block_reset_hook *hook);
void os_block_family_reset(void);
void os_block_automount_boot(void);
const char *os_block_posix_bridge_path(const os_device_desc *dev);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_BLOCK_H */
