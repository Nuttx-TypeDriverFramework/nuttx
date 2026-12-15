#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_SDMMC_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_SDMMC_H

#include <nuttx/typed/backend/block.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OS_SDMMC_SECTOR_BYTES 512u

typedef enum os_sdmmc_bus_width
{
  OS_SDMMC_BUS_WIDTH_1B = 1u,
  OS_SDMMC_BUS_WIDTH_4B = 4u,
  OS_SDMMC_BUS_WIDTH_8B = 8u
} os_sdmmc_bus_width;

typedef enum os_sdmmc_timing
{
  OS_SDMMC_TIMING_IDENT = 0u,  /* <= 400 kHz 初始化识别速率 */
  OS_SDMMC_TIMING_DS    = 1u,  /* 25 MHz (SD Default Speed) / 26 MHz (eMMC Legacy) */
  OS_SDMMC_TIMING_HS    = 2u   /* 50 MHz (SD 3.3V High Speed) / 52 MHz (eMMC HS SDR) */
} os_sdmmc_timing;

typedef enum os_sdmmc_media_policy
{
  OS_SDMMC_MEDIA_AUTO      = 0u,  /* 先试 SD (CMD8+ACMD41)，超时回退 eMMC (CMD1) */
  OS_SDMMC_MEDIA_SD_ONLY   = 1u,  /* 板载 TF/SD 卡槽专用 */
  OS_SDMMC_MEDIA_EMMC_ONLY = 2u   /* 板载焊接 eMMC 专用 */
} os_sdmmc_media_policy;

typedef enum os_sdmmc_resp_kind
{
  OS_SDMMC_RESP_NONE = 0u,  /* 无响应 (CMD0) */
  OS_SDMMC_RESP_R1   = 1u,  /* 48-bit 常规状态响应，硬件校验 CRC7 与命令号 */
  OS_SDMMC_RESP_R1B  = 2u,  /* 48-bit R1 + D0 忙信号 (CMD6, CMD7, CMD12, CMD38) */
  OS_SDMMC_RESP_R2   = 3u,  /* 136-bit CID/CSD 长响应，无命令号回显 */
  OS_SDMMC_RESP_R3   = 4u,  /* 48-bit OCR 响应 (ACMD41, CMD1)，硬件必须忽略 CCRCFAIL */
  OS_SDMMC_RESP_R6   = 5u,  /* 48-bit SD RCA 发布响应 (CMD3) */
  OS_SDMMC_RESP_R7   = 6u   /* 48-bit SD 接口电压校验响应 (CMD8 0x1AA) */
} os_sdmmc_resp_kind;

typedef enum os_sdmmc_cmd_flags
{
  OS_SDMMC_CMD_FLAG_NONE       = 0u,
  OS_SDMMC_CMD_FLAG_DATA_XFER  = 1u << 0, /* 带数据阶段命令（硬件控制器随命令原子置位数据启动标志） */
  OS_SDMMC_CMD_FLAG_ABORT_XFER = 1u << 1  /* 中止传输命令 CMD12（硬件控制器随命令原子置位传输中止标志） */
} os_sdmmc_cmd_flags;

typedef struct os_sdmmc_cmd
{
  uint8_t            cmd_index;
  os_sdmmc_resp_kind resp_kind;
  uint16_t           flags;
  uint32_t           arg;
  uint32_t           resp[4];  /* R1/R3/R6/R7 存于 resp[0]；R2 按大端高至低字存于 resp[0..3] */
} os_sdmmc_cmd;

typedef struct os_sdmmc_bus_config
{
  uint32_t           target_hz;
  os_sdmmc_bus_width width;
  os_sdmmc_timing    timing;
  bool               power_save;     /* 识别及活动会话阶段保持 false 以保障连续时钟；会话关闭由 release_bus_hw 断钟 */
  bool               open_drain_cmd; /* eMMC CMD1/CMD2/CMD3 识别阶段置 true，其余置 false */
} os_sdmmc_bus_config;

typedef struct os_sdmmc_slot_caps
{
  os_sdmmc_bus_width    max_bus_width;          /* 硬件布线最大位宽：1、4 或 8 */
  os_sdmmc_media_policy media_policy;           /* AUTO / SD_ONLY / EMMC_ONLY */
  uint32_t              max_data_bytes;         /* 单次硬件数据长度上限，必须严格为 512B 整数倍（例如 0x01FFFE00u = 65535u * 512u） */
  bool                  removable;              /* 是否为可插拔卡槽 */
  bool                  has_card_detect;        /* 是否具备硬件 CD 电平检测脚 */
  bool                  has_card_detect_irq;    /* CD 脚是否已挂接双边沿异步中断（无中断轮询脚为 false，需配 CMD13 活体换卡复核） */
  bool                  has_write_protect;      /* 是否具备硬件 WP 检测脚 */
  bool                  supports_1v8_signaling; /* 是否具备外置 1.8V 电平转换器（无则严禁发 S18R/CMD11） */
} os_sdmmc_slot_caps;

typedef struct os_sdmmc_slot os_sdmmc_slot;
typedef struct os_sdmmc_hc_backend os_sdmmc_hc_backend;

typedef struct os_sdmmc_hc_backend_ops
{
  /* 总线硬件生命周期所有权：
   * acquire_bus_hw: 开启 os_device_clock_enable(dev)，非 Poll 模式再调 os_device_irq_enable(dev)（失败回滚关时钟）；
   *   若此前 abort_halt() 曾返回 false，acquire_bus_hw 必须持续 fail-closed 直到硬件 DPSM/DMA 确凿停机（上层会在 acquire_bus_hw 返回 OS_OK 后清除 DMA_UNQUIESCED 锁存）。
   * release_bus_hw: 先执行 abort_halt + power_off，再逆序配对 os_device_irq_disable(dev) +
   *   os_device_irq_synchronize_all(dev)（SMP 契约，见 platform.h）+ os_device_clock_disable(dev)。 */
  os_result (*acquire_bus_hw)(os_sdmmc_hc_backend *hc);
  void      (*release_bus_hw)(os_sdmmc_hc_backend *hc);

  os_result (*set_bus)(os_sdmmc_hc_backend *hc,
                       const os_sdmmc_bus_config *cfg,
                       uint32_t *out_actual_hz);
  os_result (*power_up_clocks)(os_sdmmc_hc_backend *hc);
  void      (*power_off)(os_sdmmc_hc_backend *hc);

  os_result (*get_slot_signals)(os_sdmmc_hc_backend *hc,
                                bool *out_card_present,
                                bool *out_write_protected);

  /* Poll loops in exec_cmd / wait_busy / xfer_poll MUST check abort_flag via
   * os_typed_abort_requested(abort_flag) (<nuttx/typed/backend/sync.h>) for
   * SMP acquire visibility.
   */
  os_result (*exec_cmd)(os_sdmmc_hc_backend *hc,
                        os_sdmmc_cmd *cmd,
                        os_deadline deadline,
                        const volatile bool *abort_flag);

  os_result (*wait_busy)(os_sdmmc_hc_backend *hc,
                         os_deadline deadline,
                         const volatile bool *abort_flag);

  /* 三态原子数据命令原语（tx_buf 与 rx_buf 互斥非空，未支持槽位填 NULL） */
  os_result (*xfer_poll)(os_sdmmc_hc_backend *hc,
                         os_sdmmc_cmd *cmd,
                         const uint8_t *tx_buf,
                         uint8_t *rx_buf,
                         uint32_t byte_len,
                         uint8_t block_size_log2,
                         uint32_t data_timeout_ms,
                         os_deadline deadline,
                         const volatile bool *abort_flag);

  os_result (*xfer_irq)(os_sdmmc_hc_backend *hc,
                        os_sdmmc_cmd *cmd,
                        const uint8_t *tx_buf,
                        uint8_t *rx_buf,
                        uint32_t byte_len,
                        uint8_t block_size_log2,
                        uint32_t data_timeout_ms,
                        os_deadline deadline);

  os_result (*xfer_dma)(os_sdmmc_hc_backend *hc,
                        os_sdmmc_cmd *cmd,
                        uintptr_t safe_dma_addr,
                        bool is_rx,
                        uint32_t byte_len,
                        uint8_t block_size_log2,
                        uint32_t data_timeout_ms,
                        os_deadline deadline);

  /* SMP Backend IRQ-Quiesce & DMA-Stop Contract (see platform.h):
   * - abort_halt / release_bus_hw / deinit_hw (thread context only): MUST mask
   *   affected hardware interrupt source(s) and invoke
   *   os_device_irq_synchronize_all(dev) before returning (deinit_hw MUST also
   *   quiesce idle-slot card-detect IRQ even when was_acquired == false).
   * - abort_halt returns true iff hardware DPSM/DMA is provably stopped and
   *   safe for DMA unmapping/buffer reuse; returning false instructs the common
   *   layer to fail closed and withhold DMA mapping release to prevent DMA UAF,
   *   and requires acquire_bus_hw() to fail closed until hardware is provably
   *   idle (common open clears DMA_UNQUIESCED once acquire_bus_hw returns OS_OK).
   * - wake_waiters (ISR-callable / spinlock-safe): strictly non-blocking; MUST
   *   NOT invoke os_device_irq_synchronize_all(dev).
   */
  bool      (*abort_halt)(os_sdmmc_hc_backend *hc);
  void      (*wake_waiters)(os_sdmmc_hc_backend *hc);
  void      (*deinit_hw)(os_sdmmc_hc_backend *hc);
} os_sdmmc_hc_backend_ops;

struct os_sdmmc_hc_backend
{
  const os_sdmmc_hc_backend_ops *ops;
};

struct os_sdmmc_slot
{
  os_block_backend     block_hw;
  const os_device_desc *dev;
  os_block_port        *block_port;
  os_sdmmc_hc_backend  *hc;
  os_sdmmc_slot_caps    caps;
  os_block_info         info;
  uint32_t              rca;
  bool                  card_initialized;
  bool                  high_capacity_lba;  /* true: 扇区寻址 (SDHC/SDXC/eMMC Sector)；false: 字节寻址 (SDSC) */
  bool                  supports_cmd23;     /* SCR CMD23 位或 eMMC 原生支持 */
  bool                  emmc_supports_trim; /* EXT_CSD SEC_FEATURE_SUPPORT bit 4 */
  volatile bool         abort_requested;
  _Alignas(uint64_t) uint64_t sync_storage[sizeof(uintptr_t) == 4u ? 16u : 22u];
  _Alignas(64) uint8_t  ctrl_scratch[512];  /* 64B 对齐控制面缓冲（SCR 8B / CMD6 64B / EXT_CSD 512B） */
};

_Static_assert(sizeof(((struct os_sdmmc_slot *)0)->ctrl_scratch) ==
               OS_SDMMC_SECTOR_BYTES,
               "os_sdmmc_slot.ctrl_scratch must be exactly 512 bytes");
_Static_assert(_Alignof(struct os_sdmmc_slot) >= 64u,
               "os_sdmmc_slot must be at least 64-byte aligned");
_Static_assert((offsetof(struct os_sdmmc_slot, ctrl_scratch) % 64u) == 0u,
               "os_sdmmc_slot.ctrl_scratch must be 64-byte aligned");
_Static_assert(sizeof(((struct os_sdmmc_slot *)0)->sync_storage) ==
               (sizeof(uintptr_t) == 4u ? 16u : 22u) * sizeof(uint64_t),
               "os_sdmmc_slot.sync_storage size mismatch");
_Static_assert((offsetof(struct os_sdmmc_slot, sync_storage) %
                _Alignof(uint64_t)) == 0u,
               "os_sdmmc_slot.sync_storage must be uint64_t aligned");

os_result os_sdmmc_slot_init(os_sdmmc_slot *slot,
                             const os_device_desc *dev,
                             os_sdmmc_hc_backend *hc,
                             const os_sdmmc_slot_caps *caps);

void os_sdmmc_hc_notify_xfer_done(os_sdmmc_slot *slot, os_result status);
void os_sdmmc_hc_notify_card_detect(os_sdmmc_slot *slot, bool inserted);
void os_sdmmc_reset_all(void);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_SDMMC_H */
